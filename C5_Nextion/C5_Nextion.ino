// ESP32-C5 (XH-C5E) + Nextion NX3224T024 - لوحة تحكم باللمس
// Faisal - 3DCRAFT C5 Net Panel
#include <WiFi.h>

#define NEX_RX 4      // يروح على TX مال الشاشة (الأزرق)
#define NEX_TX 5      // يروح على RX مال الشاشة (الأصفر)
#define RELAY_PIN 6   // مخرج للريلاي أو LED

const char* WIFI_SSID = "WIFI_NAME";
const char* WIFI_PASS = "WIFI_PASS";

HardwareSerial nex(1);

// ألوان
#define C_BLACK  0
#define C_WHITE  65535
#define C_GREEN  2016
#define C_YELLOW 65504
#define C_RED    63488
#define C_ORANGE 64512
#define C_HEAD   4228
#define C_BTN    12710
#define C_ON     1472
#define C_DANGER 34816

enum Page { HOME, LIST };
Page page = HOME;

bool relayOn = false;
int dimVal = 100;
int scanCount = -1;
bool scanning = false;
unsigned long lastScan = 0, lastStatus = 0, lastTouch = 0;

struct Btn { int x, y, w, h; };
const Btn HB[6] = {
  {5, 122, 98, 52}, {111, 122, 98, 52}, {217, 122, 98, 52},
  {5, 180, 98, 52}, {111, 180, 98, 52}, {217, 180, 98, 52}
};
const Btn LB[2] = { {5, 188, 150, 46}, {165, 188, 150, 46} };

// ---------- أوامر الشاشة ----------
void nexCmd(const String &c) {
  nex.print(c);
  nex.write(0xFF); nex.write(0xFF); nex.write(0xFF);
}

void txt(int x, int y, int w, int h, uint16_t fg, uint16_t bg, int xc, String s) {
  s.replace("\"", "'");
  nexCmd("xstr " + String(x) + "," + String(y) + "," + String(w) + "," + String(h) +
         ",0," + String(fg) + "," + String(bg) + "," + String(xc) + ",1,1,\"" + s + "\"");
}

void btn(const Btn &b, String label, uint16_t bg) {
  txt(b.x, b.y, b.w, b.h, C_WHITE, bg, 1, label);
  nexCmd("draw " + String(b.x) + "," + String(b.y) + "," +
         String(b.x + b.w - 1) + "," + String(b.y + b.h - 1) + "," + String(C_WHITE));
}

bool hit(const Btn &b, int x, int y) {
  return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h;
}

void header(String t) { txt(0, 0, 320, 26, C_WHITE, C_HEAD, 1, t); }

// ---------- الصفحة الرئيسية ----------
void drawHomeStatus() {
  bool ok = WiFi.status() == WL_CONNECTED;
  txt(5, 30, 310, 22, ok ? C_GREEN : C_RED, C_BLACK, 0, ok ? "WiFi: CONNECTED" : "WiFi: NOT CONNECTED");
  txt(5, 52, 310, 22, C_WHITE, C_BLACK, 0, "IP: " + (ok ? WiFi.localIP().toString() : String("-")));
  String r = "RSSI: -";
  if (ok) {
    int ch = WiFi.channel();
    r = "RSSI: " + String(WiFi.RSSI()) + " dBm  CH" + String(ch) + (ch > 14 ? " 5G" : " 2.4G");
  }
  txt(5, 74, 310, 22, C_WHITE, C_BLACK, 0, r);
  String n = scanning ? "scanning..." : (scanCount < 0 ? "-" : String(scanCount));
  txt(5, 96, 310, 22, C_YELLOW, C_BLACK, 0, "Nearby: " + n);
}

void drawRelayBtn() {
  btn(HB[2], relayOn ? "RELAY ON" : "RELAY OFF", relayOn ? C_ON : C_BTN);
}

void drawHome() {
  page = HOME;
  nexCmd("cls 0");
  header("3DCRAFT C5 Net Panel");
  drawHomeStatus();
  btn(HB[0], "NETWORKS", C_BTN);
  btn(HB[1], "SCAN", C_BTN);
  drawRelayBtn();
  btn(HB[3], "DIM -", C_BTN);
  btn(HB[4], "DIM +", C_BTN);
  btn(HB[5], "RESTART", C_DANGER);
}

// ---------- صفحة الشبكات ----------
void drawList() {
  page = LIST;
  nexCmd("cls 0");
  header("Networks (" + String(scanCount < 0 ? 0 : scanCount) + ")");
  if (scanning) {
    txt(5, 40, 310, 24, C_YELLOW, C_BLACK, 0, "Scanning...");
  } else {
    for (int i = 0; i < 6; i++) {
      int y = 30 + i * 26;
      if (i < scanCount) {
        int ch = WiFi.channel(i);
        String band = ch > 14 ? "5G  " : "2.4G";
        String name = WiFi.SSID(i);
        if (name.length() == 0) name = "(hidden)";
        if (name.length() > 16) name = name.substring(0, 16);
        int rssi = WiFi.RSSI(i);
        uint16_t col = rssi > -60 ? C_GREEN : (rssi > -75 ? C_ORANGE : C_RED);
        txt(5, y, 310, 24, col, C_BLACK, 0, band + " " + String(rssi) + " CH" + String(ch) + " " + name);
      }
    }
  }
  btn(LB[0], "< BACK", C_BTN);
  btn(LB[1], "RESCAN", C_BTN);
}

// ---------- السكان ----------
void startScan() {
  if (scanning) return;
  WiFi.scanDelete();
  WiFi.scanNetworks(true);
  scanning = true;
  if (page == HOME) drawHomeStatus(); else drawList();
}

void checkScan() {
  if (!scanning) return;
  int n = WiFi.scanComplete();
  if (n >= 0 || n == WIFI_SCAN_FAILED) {
    scanCount = n < 0 ? 0 : n;
    scanning = false;
    lastScan = millis();
    if (page == HOME) drawHomeStatus(); else drawList();
  }
}

// ---------- اللمس ----------
void onTouch(int x, int y) {
  Serial.printf("Touch x=%d y=%d\n", x, y);
  if (page == HOME) {
    if (hit(HB[0], x, y)) drawList();
    else if (hit(HB[1], x, y)) startScan();
    else if (hit(HB[2], x, y)) {
      relayOn = !relayOn;
      digitalWrite(RELAY_PIN, relayOn ? HIGH : LOW);
      drawRelayBtn();
    }
    else if (hit(HB[3], x, y)) { dimVal -= 20; if (dimVal < 10) dimVal = 10; nexCmd("dim=" + String(dimVal)); }
    else if (hit(HB[4], x, y)) { dimVal += 20; if (dimVal > 100) dimVal = 100; nexCmd("dim=" + String(dimVal)); }
    else if (hit(HB[5], x, y)) {
      txt(5, 96, 310, 22, C_RED, C_BLACK, 0, "Restarting...");
      delay(300);
      ESP.restart();
    }
  } else {
    if (hit(LB[0], x, y)) drawHome();
    else if (hit(LB[1], x, y)) startScan();
  }
}

uint8_t buf[16];
int blen = 0;

void readNex() {
  while (nex.available()) {
    uint8_t b = nex.read();
    if (blen < 16) buf[blen++] = b; else blen = 0;

    if (buf[0] == 0x67) {            // حدث لمس بالإحداثيات
      if (blen == 9) {
        if (buf[6] == 0xFF && buf[7] == 0xFF && buf[8] == 0xFF) {
          int x = (buf[1] << 8) | buf[2];
          int y = (buf[3] << 8) | buf[4];
          if (buf[5] == 1 && millis() - lastTouch > 250) {
            lastTouch = millis();
            onTouch(x, y);
          }
        }
        blen = 0;
      }
    } else if (blen >= 3 && buf[blen - 1] == 0xFF && buf[blen - 2] == 0xFF && buf[blen - 3] == 0xFF) {
      blen = 0;                      // أي رسالة ثانية نتجاهلها
    }
  }
}

// ---------- التشغيل ----------
void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  nex.begin(9600, SERIAL_8N1, NEX_RX, NEX_TX);
  delay(500);
  nexCmd("");          // تنظيف أي أمر ناقص
  nexCmd("bkcmd=0");   // بدون ردود من الشاشة
  nexCmd("sendxy=1");  // الشاشة ترسل مكان اللمس
  nexCmd("dim=100");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  drawHome();
  lastScan = millis() - 27000;   // أول سكان بعد 3 ثواني
}

void loop() {
  readNex();
  checkScan();

  if (page == HOME && millis() - lastStatus > 2000) {
    lastStatus = millis();
    drawHomeStatus();
  }

  if (!scanning && millis() - lastScan > 30000) startScan();
}
