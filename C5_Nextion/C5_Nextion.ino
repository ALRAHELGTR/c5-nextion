// ESP32-C5 (XH-C5E) + Nextion NX3224T024
// Faisal - لوحة الشبكة: حالة الاتصال + الشبكات القريبة 2.4/5GHz
#include <WiFi.h>

#define NEX_RX 4    // يروح على TX مال الشاشة (الأزرق)
#define NEX_TX 5    // يروح على RX مال الشاشة (الأصفر)

const char* WIFI_SSID = "WIFI_NAME";
const char* WIFI_PASS = "WIFI_PASS";

HardwareSerial nex(1);

#define C_WHITE  65535
#define C_GREEN  2016
#define C_YELLOW 65504
#define C_RED    63488
#define C_CYAN   2047
#define C_ORANGE 64512

void nexCmd(const String &c) {
  nex.print(c);
  nex.write(0xFF); nex.write(0xFF); nex.write(0xFF);
}

// يكتب سطر على الشاشة بدون ما تحتاج تصميم
void nexLine(int y, String txt, uint16_t color) {
  txt.replace("\"", "'");
  nexCmd("xstr 5," + String(y) + ",310,24,0," + String(color) + ",0,0,1,1,\"" + txt + "\"");
}

void drawStatus() {
  bool ok = WiFi.status() == WL_CONNECTED;
  nexLine(28, ok ? "WiFi: CONNECTED" : "WiFi: NOT CONNECTED", ok ? C_GREEN : C_RED);
  nexLine(54, "IP: " + (ok ? WiFi.localIP().toString() : String("-")), C_WHITE);
  if (ok) {
    int ch = WiFi.channel();
    String band = ch > 14 ? "5G" : "2.4G";
    nexLine(80, "RSSI: " + String(WiFi.RSSI()) + " dBm  CH" + String(ch) + " " + band, C_WHITE);
  } else {
    nexLine(80, "RSSI: -", C_WHITE);
  }
}

void drawScan(int n) {
  nexLine(106, "Nearby: " + String(n < 0 ? 0 : n) + " networks", C_YELLOW);
  for (int i = 0; i < 4; i++) {
    int y = 132 + i * 26;
    if (i < n) {
      int ch = WiFi.channel(i);
      String band = ch > 14 ? "5G  " : "2.4G";
      String name = WiFi.SSID(i);
      if (name.length() == 0) name = "(hidden)";
      if (name.length() > 18) name = name.substring(0, 18);
      int rssi = WiFi.RSSI(i);
      uint16_t col = rssi > -60 ? C_GREEN : (rssi > -75 ? C_ORANGE : C_RED);
      nexLine(y, band + " " + String(rssi) + " " + name, col);
    } else {
      nexLine(y, " ", C_WHITE);
    }
  }
}

void setup() {
  Serial.begin(115200);
  nex.begin(9600, SERIAL_8N1, NEX_RX, NEX_TX);
  delay(500);

  // اختبار: الشاشة تظلم وترجع تضوي
  nexCmd("dim=10");
  delay(700);
  nexCmd("dim=100");

  nexCmd("cls 0");
  nexLine(2, "3DCRAFT C5 Net Panel", C_CYAN);
  nexLine(28, "WiFi: connecting...", C_YELLOW);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
}

unsigned long lastStatus = 0;
unsigned long lastScan = 0;
bool scanning = false;

void loop() {
  // حالة الاتصال كل ثانيتين
  if (millis() - lastStatus > 2000) {
    lastStatus = millis();
    drawStatus();
  }

  // سكان للشبكات القريبة كل 15 ثانية (بالخلفية)
  if (!scanning && millis() - lastScan > 15000) {
    WiFi.scanNetworks(true);
    scanning = true;
  }
  if (scanning) {
    int n = WiFi.scanComplete();
    if (n >= 0) {
      drawScan(n);
      WiFi.scanDelete();
      scanning = false;
      lastScan = millis();
    } else if (n == WIFI_SCAN_FAILED) {
      scanning = false;
      lastScan = millis();
    }
  }

  // قراءة اللمس من الشاشة
  while (nex.available()) {
    byte b = nex.read();
    Serial.printf("%02X ", b);
    if (b == 0xFF) Serial.println();
  }
}
