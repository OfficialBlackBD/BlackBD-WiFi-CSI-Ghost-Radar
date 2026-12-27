#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_wifi.h>
#include <math.h>

// শুধুমাত্র আপনার 2.4 GHz রাউটারের নাম ও পাসওয়ার্ড দিন
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";

const uint16_t UDP_PORT = 5555;

WiFiUDP udp;
uint8_t routerBSSID[6] = {0};

IPAddress pcIP;
bool pcFound = false;
unsigned long lastHello = 0;
unsigned long lastServerSeen = 0;

volatile bool packetReady = false;
volatile int8_t latestRssi = 0;
volatile uint16_t subAmps[32];
volatile uint8_t subCount = 0;
unsigned long lastPing = 0;

void csiCallback(void *ctx, wifi_csi_info_t *info) {
  if (!info || !info->buf || info->len < 16) return;
  if (memcmp(info->mac, routerBSSID, 6) != 0) return;
  if (packetReady) return;

  int start = info->first_word_invalid ? 4 : 0;
  int count = 0;

  for (int i = start; i + 1 < info->len && count < 32; i += 2) {
    float imag = (float)info->buf[i];
    float real = (float)info->buf[i + 1];
    subAmps[count] = (uint16_t)sqrtf(real * real + imag * imag);
    count++;
  }

  latestRssi = info->rx_ctrl.rssi;
  subCount = count;
  packetReady = true;
}

IPAddress getBroadcastIP() {
  IPAddress bcast = WiFi.localIP();
  IPAddress mask = WiFi.subnetMask();
  for (int i = 0; i < 4; i++) {
    bcast[i] = bcast[i] | (~mask[i] & 0xFF);
  }
  return bcast;
}

void setup() {
  Serial.begin(115200);
  delay(500);

  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_11dBm); // ব্রাউনআউট রিসেট আটকানোর জন্য
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected! ESP IP: " + WiFi.localIP().toString());

  udp.begin(UDP_PORT);

  uint8_t* bssid = WiFi.BSSID();
  if (bssid) memcpy(routerBSSID, bssid, 6);

  esp_wifi_set_promiscuous(true);
  wifi_csi_config_t csi_config = {
    .lltf_en = true,
    .htltf_en = true,
    .stbc_htltf2_en = true,
    .ltf_merge_en = true,
    .channel_filter_en = true,
    .manu_scale = false,
    .shift = 0
  };
  esp_wifi_set_csi_config(&csi_config);
  esp_wifi_set_csi_rx_cb(&csiCallback, NULL);
  esp_wifi_set_csi(true);

  Serial.println("BlackBD Auto-Discovery CSI Ready!");
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) return;
  unsigned long now = millis();

  // ল্যাপটপের উত্তর চেক করা
  int pktSize = udp.parsePacket();
  if (pktSize > 0) {
    char buf[32];
    int len = udp.read(buf, sizeof(buf) - 1);
    if (len > 0) {
      buf[len] = '\0';
      String reply = String(buf);
      if (reply.startsWith("BLACKBD_")) {
        pcIP = udp.remoteIP();
        if (!pcFound) Serial.println("BlackBD Server Found: " + pcIP.toString());
        pcFound = true;
        lastServerSeen = now;
      }
    }
  }

  // ৮ সেকেন্ড সাড়া না পেলে আবার নতুন IP খুঁজবে
  if (pcFound && (now - lastServerSeen > 8000)) {
    pcFound = false;
    Serial.println("Server timeout, searching again...");
  }

  // ল্যাপটপ খুঁজে না পাওয়া পর্যন্ত প্রতি ২ সেকেন্ডে ব্রডকাস্ট
  if (!pcFound) {
    if (now - lastHello >= 2000) {
      lastHello = now;
      udp.beginPacket(getBroadcastIP(), UDP_PORT);
      udp.print("HELLO_BLACKBD");
      udp.endPacket();
      Serial.println("Searching for BlackBD Server...");
    }
    packetReady = false;
    return;
  }

  // রাউটার থেকে CSI পাওয়ার জন্য নিয়মিত পিং
  if (now - lastPing >= 45) {
    lastPing = now;
    udp.beginPacket(WiFi.gatewayIP(), 3333);
    udp.write((uint8_t)'B');
    udp.endPacket();
  }

  // খুঁজে পাওয়া পিসির IP-তে CSI ডেটা পাঠানো
  if (packetReady) {
    String msg = "CSI," + String(latestRssi);
    for (int i = 0; i < subCount; i++) {
      msg += "," + String(subAmps[i]);
    }
    udp.beginPacket(pcIP, UDP_PORT);
    udp.print(msg);
    udp.endPacket();
    packetReady = false;
  }
}
