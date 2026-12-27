# BlackBD WiFi CSI Ghost Radar

<p align="center">
  <img src="BlackBD.gif" alt="BlackBD Wi-Fi CSI 3D Observatory" width="800">
</p>

An ESP32-S3 Wi-Fi CSI (Channel State Information) experiment with a Python UDP receiver and a browser-based 3D visualization dashboard.

**Project status:** Experimental / research prototype. This repository contains the source files supplied for the BlackBD project, with basic packaging and setup documentation.

## What is included

```text
BlackBD-WiFi-CSI-Ghost-Radar/
├── firmware/
│   └── BlackBD_WiFi_CSI.ino
├── dashboard/
│   ├── server.py
│   └── index.html
├── BlackBD.gif
├── README.md
├── requirements.txt
└── .gitignore
```

## Hardware

- ESP32-S3 development board (the supplied project was described as N17R8)
- 2.4 GHz Wi-Fi access point/router
- Computer running Windows or Linux
- USB data cable

The dashboard and firmware expect the ESP32 and computer to be reachable on the same local network.

## Software

- Arduino IDE
- Espressif Arduino-ESP32 board package with CSI APIs available
- Python 3.9 or newer (standard library only)
- A modern browser with WebGL enabled
- Internet access for the Three.js library loaded from a CDN in `index.html`

No third-party Python packages are required.

## 1. Configure and flash the ESP32-S3

1. Open `firmware/BlackBD_WiFi_CSI.ino` in Arduino IDE.
2. Replace `YOUR_WIFI_NAME` and `YOUR_WIFI_PASSWORD` with your own **2.4 GHz** Wi-Fi credentials.
3. Select the correct ESP32-S3 board and serial port.
4. Compile and upload the sketch.
5. Open Serial Monitor at **115200 baud**.

Do not commit your personal Wi-Fi credentials. Before publishing, restore the two placeholders in the source file.

## 2. Start the dashboard receiver

Open a terminal in the `dashboard` folder and run:

```bash
python server.py
```

Then open:

```text
http://127.0.0.1:8080
```

The Python receiver listens for ESP32 UDP traffic on port **5555**. The browser dashboard is served on `127.0.0.1:8080`.

## 3. Network and firewall

- Keep the ESP32-S3 and computer on the same LAN/subnet.
- Allow the Python process to receive UDP traffic on port **5555** in your computer's firewall.
- The dashboard HTTP server is bound to localhost by default; it is not exposed to other LAN devices.
- If using a VirtualBox VM, the VM network mode must allow the ESP32 to reach the VM's UDP port. Bridged networking is often easier for this type of LAN experiment; configure it carefully for your network.
- Do not expose UDP port 5555 or the dashboard to the public internet.

## Dashboard indicators: read carefully

- **RSSI:** received signal strength reported with the CSI packet.
- **Variance / Motion:** heuristic values calculated from recent subcarrier-amplitude samples.
- **Confidence:** in this implementation, this is a packet-rate-derived display value. It is **not** a validated probability or detection accuracy.
- **Presence (ACTIVE/IDLE):** a simple threshold on the calculated variance. It is an experimental motion heuristic, not a reliable human-presence or occupancy detector.
- **3D human figure / RF field:** visualization elements. They do not reconstruct a real person, identify anyone, or produce an image of the room.

The firmware currently forwards up to 32 amplitude values derived from CSI bytes. The Python code computes variance across a rolling history. Thresholds are environment-dependent and have not been calibrated as a validated sensing model.

## Troubleshooting

### Dashboard says `WAITING ESP32...`
- Confirm the ESP32 joined the correct 2.4 GHz Wi-Fi network.
- Check Serial Monitor for `WiFi Connected!` and `BlackBD Auto-Discovery CSI Ready!`.
- Confirm the computer and ESP32 are on the same subnet.
- Allow inbound UDP port 5555 through the computer firewall.
- Check that the Python server is running and that the UDP port is not already in use.

### Dashboard opens but values stay at zero
- Confirm CSI callbacks are being received by the ESP32.
- Confirm the router/AP and ESP32 use a compatible channel and configuration.
- Check Serial Monitor and Python terminal output.
- Test with a controlled, repeatable setup and collect a baseline before interpreting motion values.

### Port already in use
Close the other process using UDP 5555 or HTTP 8080, then restart the server.

## Privacy and safety

Use only your own router/network and conduct experiments in spaces where participants know about and consent to the test. This project is an educational Wi-Fi sensing experiment, not a covert surveillance tool. Do not use it to monitor people without their knowledge or permission.

## Credits and third-party components

The 3D visualization loads Three.js r128 from cdnjs at runtime. Three.js is a third-party library and remains subject to its own license. See the Three.js project for details.

## License

No open-source license has been granted in this repository. Unless the project owner adds a license, all rights are reserved; public visibility on GitHub does not automatically grant permission to reuse, modify, or redistribute the code.
