// GATEWAY v4 (ESP32 on laptop USB). Receives packets, prints one JSON line each.
// New: receives the PERSON PROFILE sent by each node, and reports its own position to the dashboard.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdarg.h>
#define PKT_MAGIC  0xA5
#define PROF_MAGIC 0xA7

// ===== GATEWAY POSITION (fixed, shown as the GW marker on the dashboard) =====
#define GW_LAT 10.000000          // <- CHANGE to your latitude
#define GW_LON 76.300000          // <- CHANGE to your longitude
// 1 = pins are placed near the gateway (gateway position + the offsets below)
// 0 = pins use the coordinates each node sends (use this when the nodes have real GPS)
#define USE_GW_POSITION 1
// nodes that have a real GPS module: a node n is listed by the bit (1 << n). Node 2 -> (1 << 2).
// For these nodes the gateway keeps the node's own position when the node reports a good fix (fix = 1).
// When the node reports fix = 3 (GPS signal not good) it gets the dummy position near the gateway, as before.
#define REAL_GPS_NODES (1 << 2)
// offset of each node from the gateway in degrees (0.0001 deg is about 11 m). index = node id
const double NODE_DLAT[] = {0.0,  0.0004, -0.0003,  0.0006, -0.0005};
const double NODE_DLON[] = {0.0,  0.0003,  0.0005, -0.0004, -0.0002};

enum PktType : uint8_t { T_SOS = 1, T_UPDATE = 2, T_CANCEL = 3, T_PROFILE = 4 };
typedef struct __attribute__((packed)) {
  uint8_t  magic, type, node;
  uint16_t seq;
  uint8_t  kind, flags, n;
  uint8_t  battery, msg, fix;
  int32_t  lat_e6, lon_e6;
  uint8_t  crc;
} Pkt;
typedef struct __attribute__((packed)) {      // person details stored on the node
  uint8_t magic, type, node, age, sex;
  char serial[16], name[24], blood[6], phone[20], address[48], notes[48], contact[32];
  uint8_t crc;
} Prof;
inline uint8_t crcBytes(const uint8_t *b, size_t n) {
  uint8_t c = 0;
  for (size_t i = 0; i < n; i++) c ^= b[i];
  return c;
}
inline uint8_t pktCrc(const Pkt *p) { return crcBytes((const uint8_t *)p, sizeof(Pkt) - 1); }

// ===== radio: ESP-NOW (shown as "LoRa 433 MHz, emulated" on the dashboard) =====
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>

void onLoRa(const uint8_t *d, int len, int rssi);
static void onRecv(const uint8_t *src, const uint8_t *data, int len) { onLoRa(data, len, 0); }

bool radioBegin() {
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb((esp_now_recv_cb_t)onRecv);
  Serial.println("[LoRa 433 MHz SF7 BW125 - emulated over ESP-NOW] ready");
  return true;
}

// ---- one JSON line is built in a buffer and written in a single call ----
static char line[640];
static size_t ln = 0;
static void put(const char *s) { while (*s && ln < sizeof(line) - 2) line[ln++] = *s++; }
static void putf(const char *fmt, ...) {
  va_list ap; va_start(ap, fmt);
  int r = vsnprintf(line + ln, sizeof(line) - 2 - ln, fmt, ap);
  va_end(ap);
  if (r > 0) { size_t room = sizeof(line) - 2 - ln; ln += ((size_t)r < room) ? (size_t)r : room - 1; }
}
static void putJ(const char *s, size_t maxLen) {   // JSON-escaped ASCII text
  for (size_t i = 0; i < maxLen && s[i] && ln < sizeof(line) - 4; i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { line[ln++] = '\\'; line[ln++] = c; }
    else if ((uint8_t)c >= 32 && (uint8_t)c < 127) line[ln++] = c;
  }
}
static void sendLine() { line[ln++] = '\n'; Serial.write((const uint8_t *)line, ln); ln = 0; }

const char *KINDS[] = {"medical", "trapped", "supplies"};
const char *FLAGN[] = {"child", "injured", "pregnant", "elderly"};
const char *TYPES[] = {"", "sos", "update", "cancel"};

static void handleProfile(const uint8_t *d, int rssi) {
  Prof f; memcpy(&f, d, sizeof(f));
  if (f.magic != PROF_MAGIC || f.crc != crcBytes((const uint8_t *)&f, sizeof(f) - 1) || f.node < 1 || f.node > 99) return;
  f.serial[sizeof(f.serial) - 1] = 0; f.name[sizeof(f.name) - 1] = 0; f.blood[sizeof(f.blood) - 1] = 0;
  f.phone[sizeof(f.phone) - 1] = 0; f.address[sizeof(f.address) - 1] = 0; f.notes[sizeof(f.notes) - 1] = 0;
  f.contact[sizeof(f.contact) - 1] = 0;
  ln = 0;
  putf("{\"type\":\"profile\",\"node\":%d,\"age\":%d,\"sex\":\"", f.node, f.age);
  { char s[2] = {(char)f.sex, 0}; putJ(s, 1); }
  put("\",\"serial\":\"");  putJ(f.serial,  sizeof(f.serial));
  put("\",\"name\":\"");    putJ(f.name,    sizeof(f.name));
  put("\",\"blood\":\"");   putJ(f.blood,   sizeof(f.blood));
  put("\",\"phone\":\"");   putJ(f.phone,   sizeof(f.phone));
  put("\",\"address\":\""); putJ(f.address, sizeof(f.address));
  put("\",\"notes\":\"");   putJ(f.notes,   sizeof(f.notes));
  put("\",\"contact\":\""); putJ(f.contact, sizeof(f.contact));
  putf("\",\"rssi\":%d}", rssi);
  sendLine();
}

void onLoRa(const uint8_t *d, int len, int rssi) {
  if (len == (int)sizeof(Prof)) { handleProfile(d, rssi); return; }
  if (len != (int)sizeof(Pkt)) return;
  Pkt p; memcpy(&p, d, sizeof(p));
  if (p.magic != PKT_MAGIC || p.crc != pktCrc(&p) || p.type < 1 || p.type > 3 || p.kind > 2) return;
  double lat = p.lat_e6 / 1e6, lon = p.lon_e6 / 1e6;
#if USE_GW_POSITION
  bool realGps = (p.node < 16) && ((REAL_GPS_NODES >> p.node) & 1) && p.fix == 1;
  if (!realGps) { int i = p.node; double dla = (i >= 1 && i <= 4) ? NODE_DLAT[i] : 0.0003 * i;
    double dlo = (i >= 1 && i <= 4) ? NODE_DLON[i] : 0.0003 * i; lat = GW_LAT + dla; lon = GW_LON + dlo; }
#endif
  ln = 0;
  putf("{\"id\":\"EV-%02d-%04d\",\"type\":\"%s\",\"node\":%d,\"seq\":%d,\"kind\":\"%s\",\"flags\":[",
       p.node, p.seq, TYPES[p.type], p.node, p.seq, KINDS[p.kind]);
  bool first = true;
  for (int b = 0; b < 4; b++) if (p.flags & (1 << b)) { putf("%s\"%s\"", first ? "" : ",", FLAGN[b]); first = false; }
  putf("],\"n\":%d,\"battery\":%d,\"msg\":%d,\"fix\":%d,\"lat\":%.6f,\"lon\":%.6f,\"rssi\":%d}",
       p.n, p.battery, p.msg, p.fix, lat, lon, rssi);
  sendLine();
}

static void gatewayLine() {
  char b[96];
  int n = snprintf(b, sizeof(b), "{\"type\":\"gateway\",\"lat\":%.6f,\"lon\":%.6f}\n", GW_LAT, GW_LON);
  Serial.write((const uint8_t *)b, n);
}

void setup() {
  Serial.begin(115200);
  if (!radioBegin()) { Serial.println("radio init failed"); while (1) delay(1000); }
  Serial.println("Gateway ready");
  gatewayLine();
}
void loop() {
  static unsigned long t = 0;
  if (millis() - t >= 5000) { t = millis(); gatewayLine(); }   // keeps the GW marker alive on the dashboard
  delay(10);
}
