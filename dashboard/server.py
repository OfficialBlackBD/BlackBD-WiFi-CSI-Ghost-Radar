import json
import math
import socket
import threading
import time
from collections import deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

UDP_PORT = 5555
HTTP_PORT = 8080

lock = threading.Lock()
history = deque(maxlen=20)
pkt_times = deque(maxlen=40)
baseline_var = 1.5

latest_state = {
    "rssi": -50,
    "variance": 0.0,
    "motion": 0.0,
    "confidence": 0,
    "activity_level": 0,
    "presence": "IDLE",
    "wave": 0.0,
    "subcarriers": [0] * 32,
    "connected": False
}

def udp_reader():
    global latest_state
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    sock.bind(("0.0.0.0", UDP_PORT))
    sock.settimeout(2.5)
    print(f"[*] BlackBD Auto-Discovery listening on UDP Port {UDP_PORT}...")

    last_ack = 0

    while True:
        try:
            data, addr = sock.recvfrom(1024)
            line = data.decode("utf-8", errors="ignore").strip()

            if line == "HELLO_BLACKBD":
                sock.sendto(b"BLACKBD_HOST", addr)
                print(f"[+] Connected ESP32-S3 at {addr[0]}")
                continue

            if not line.startswith("CSI,"):
                continue

            now = time.time()
            if now - last_ack > 2.0:
                sock.sendto(b"BLACKBD_ACK", addr)
                last_ack = now

            parts = line.split(",")
            if len(parts) < 10:
                continue

            rssi = int(parts[1])
            amps = [int(x) for x in parts[2:34]]
            if len(amps) < 32:
                amps += [0] * (32 - len(amps))

            history.append(amps)
            pkt_times.append(now)

            # রিয়েল প্যাকেট রেট থেকে সিগন্যাল কনফিডেন্স %
            recent_pkts = sum(1 for t in pkt_times if now - t <= 1.0)
            confidence = min(99, max(15, int((recent_pkts / 18.0) * 100)))

            var_sum = 0.0
            if len(history) >= 5:
                n = len(history)
                for s in range(len(amps)):
                    vals = [frame[s] for frame in history]
                    mean = sum(vals) / n
                    var_sum += sum((v - mean) ** 2 for v in vals) / n
                avg_var = var_sum / len(amps)
            else:
                avg_var = 0.0

            net_var = max(0.0, avg_var - baseline_var)
            motion_score = min(1.0, net_var / 12.0)
            activity_level = min(6, int(motion_score * 6.5))
            presence = "ACTIVE" if net_var > 2.2 else "IDLE"

            mean_amp = sum(amps) / len(amps)
            wave_val = math.sin(now * 4.5) * (0.25 + motion_score * 1.4) + ((mean_amp % 5) * 0.05)

            with lock:
                latest_state = {
                    "rssi": rssi,
                    "variance": round(avg_var, 2),
                    "motion": round(motion_score, 3),
                    "confidence": confidence,
                    "activity_level": activity_level,
                    "presence": presence,
                    "wave": round(wave_val, 3),
                    "subcarriers": amps,
                    "connected": True
                }
        except socket.timeout:
            with lock:
                latest_state["connected"] = False
                latest_state["confidence"] = 0
        except Exception as e:
            print(f"[!] UDP Error: {e}")
            time.sleep(1)

class CSIHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        pass

    def do_GET(self):
        global baseline_var
        if self.path == "/":
            self.send_response(200)
            self.send_header("Content-type", "text/html")
            self.end_headers()
            with open("index.html", "rb") as f:
                self.wfile.write(f.read())

        elif self.path == "/calibrate":
            with lock:
                baseline_var = max(0.8, latest_state["variance"] * 1.15)
            self.send_response(200)
            self.send_header("Content-type", "application/json")
            self.end_headers()
            self.wfile.write(json.dumps({"baseline": round(baseline_var, 2)}).encode())

        elif self.path == "/events":
            self.send_response(200)
            self.send_header("Content-Type", "text/event-stream")
            self.send_header("Cache-Control", "no-cache")
            self.send_header("Connection", "keep-alive")
            self.end_headers()
            try:
                while True:
                    with lock:
                        payload = json.dumps(latest_state)
                    self.wfile.write(f"data: {payload}\n\n".encode())
                    self.wfile.flush()
                    time.sleep(0.05)
            except (BrokenPipeError, ConnectionResetError):
                pass
        else:
            self.send_response(404)
            self.end_headers()

if __name__ == "__main__":
    t = threading.Thread(target=udp_reader, daemon=True)
    t.start()
    print(f"[*] BlackBD 3D Observatory running at: http://localhost:{HTTP_PORT}")
    ThreadingHTTPServer(("0.0.0.0", HTTP_PORT), CSIHandler).serve_forever()
