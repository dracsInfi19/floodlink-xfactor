// NODE 1 (ESP32). Gestures:
//   IDLE      : HOLD 3 s            -> arms SOS (a quick tap does nothing)
//   COUNTDOWN : HOLD 2 s            -> cancel (false alarm, nothing is sent). Otherwise SOS is sent after 10 s
//   ACTIVE    : 1 click / 2 / 3     -> follow-up message: 1 medical, 2 trapped, 3 food & water
//   ACTIVE    : HOLD 2 s            -> cancel after sending
#include <Preferences.h>
#include <HardwareSerial.h>
#include <stdint.h>
#include <stddef.h>
#include <Wire.h>
#include <math.h>
#define PKT_MAGIC 0xA5
#define PROF_MAGIC 0xA7
enum PktType : uint8_t { T_SOS = 1, T_UPDATE = 2, T_CANCEL = 3, T_PROFILE = 4 };
typedef struct __attribute__((packed)) {
  uint8_t  magic, type, node;
  uint16_t seq;
  uint8_t  kind, flags, n;
  uint8_t  battery, msg, fix;
  int32_t  lat_e6, lon_e6;
  uint8_t  crc;
} Pkt;
inline uint8_t pktCrc(const Pkt *p) {
  uint8_t c = 0; const uint8_t *b = (const uint8_t *)p;
  for (size_t i = 0; i < sizeof(Pkt) - 1; i++) c ^= b[i];
  return c;
}
typedef struct __attribute__((packed)) {      // person details stored on this node
  uint8_t magic, type, node, age, sex;
  char serial[16], name[24], blood[6], phone[20], address[48], notes[48], contact[32];
  uint8_t crc;
} Prof;

// ===== radio: ESP-NOW (shown as "LoRa 433 MHz, emulated" on the dashboard) =====
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
static const uint8_t BC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

bool radioBegin() {
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) return false;
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, BC, 6); peer.channel = 0; peer.encrypt = false;
  esp_now_add_peer(&peer);
  Serial.println("[LoRa 433 MHz SF7 BW125 - emulated over ESP-NOW] ready");
  return true;
}
bool radioSend(const uint8_t *d, int len) {
  bool ok = true;
  for (int i = 0; i < 2; i++) { ok &= (esp_now_send(BC, d, len) == ESP_OK); delay(30); }
  Serial.printf("[LoRa-EMU] TX %d bytes %s\n", len, ok ? "ok" : "FAILED");
  return ok;
}

// ===== PERSON DETAILS stored on this node (plain ASCII, keep short) =====
// limits: serial 15, name 23, blood 5, phone 19, address 47, notes 47, contact 31 characters
#define P_SERIAL  "SOS-2401-7347"
#define P_NAME    "Demo User A"
#define P_AGE     20
#define P_SEX     'M'
#define P_BLOOD   "B+"
#define P_PHONE   "+91 00000 00001"
#define P_ADDRESS "House 13, Ward 2, Riverside Colony"
#define P_NOTES   "Asthma, carries inhaler"
#define P_CONTACT "Demo Contact A"
// ===== SET PER DEVICE =====
#define NODE_ID       1        // <- NODE 1
#define DEFAULT_KIND  0        // 0 medical
#define FLAGS         0
// ===== PINS =====
#define BTN_PIN 4              // button to GND
#define LED_PIN 2              // onboard LED
#define EXT_LED_PIN 25         // external LED via 220 ohm. -1 = none
#define BUZ_PIN -1             // no buzzer
#define GPS_RX  16             // ESP32 RX2  <- GPS module TX
#define GPS_TX  17             // ESP32 TX2  -> GPS module RX
// ===== POSITION =====
#define USE_GPS 0              // 0 = send the coordinates below. 1 = real GPS module (needs open sky)
#define FALLBACK_LAT 10.000000 // CHANGE to your venue
#define FALLBACK_LON 76.300000 // CHANGE to your venue
// ===== FALL DETECTION (MPU-6050 on I2C) =====
#define USE_FALL        1      // 1 = a fall starts the SOS like the button does. 0 = off
#define MPU_SDA         21     // MPU SDA -> GPIO21
#define MPU_SCL         22     // MPU SCL -> GPIO22
#define MPU_ADDR        0x68   // AD0 to GND (or unconnected) = 0x68, AD0 to 3V3 = 0x69
#define FF_G            0.60   // below this total acceleration (in g) = free fall
#define FF_MIN_MS       30     // free fall must last at least this long (a 2 cm drop lasts about 60 ms)
#define IMPACT_G        1.8    // after the free fall, a hit above this (in g) = fall confirmed
#define IMPACT_WINDOW_MS 400   // the hit must come within this time after the free fall
#define FALL_LOCKOUT_MS 5000   // ignore falls for this long after a cancel and after power-up
#define FALL_SKIP_COUNTDOWN 0  // 0 = a fall arms the 10 s cancel window first, 1 = send the SOS immediately
#define FALL_DEBUG      1      // 1 = print free-fall and impact values (helps tuning)
// ===== TIMING (ms) =====
#define ARM_HOLD_MS       3000
#define CANCEL_HOLD_MS    2000
#define CANCEL_WINDOW_MS  10000
#define CLICK_GAP_MS      700
#define BEACON_MS         15000

Preferences prefs;
HardwareSerial gps(2);
enum State { IDLE, COUNTDOWN, ACTIVE };
State st = IDLE;
uint16_t seq = 0; uint8_t curKind = DEFAULT_KIND, curMsg = 0, updates = 0;
unsigned long cdStart = 0, lastBeacon = 0, pressT = 0, lastRelease = 0, lastBeep = 0;
bool down = false, holdDone = false; uint8_t clicks = 0;
double curLat = 0, curLon = 0; bool haveFix = false; unsigned long lastFixMs = 0; String nm;

uint8_t batteryPct() { return 100; }
void led(bool v) { digitalWrite(LED_PIN, v); if (EXT_LED_PIN >= 0) digitalWrite(EXT_LED_PIN, v); }
void beep(int ms) { if (BUZ_PIN >= 0) { digitalWrite(BUZ_PIN, HIGH); delay(ms); digitalWrite(BUZ_PIN, LOW); } }
void blinkN(int n) { for (int i = 0; i < n; i++) { led(true); beep(60); delay(120); led(false); delay(150); } }

// ---- tiny NMEA parser ($GPRMC / $GNRMC) ----
double dm2deg(const String &s) { double v = s.toDouble(); int d = (int)(v / 100); return d + (v - d * 100) / 60.0; }
void parseNmea(String &l) {
  if (!(l.startsWith("$GPRMC") || l.startsWith("$GNRMC"))) return;
  String f[8]; int k = 0, s0 = 0;
  for (int i = 0; i <= (int)l.length() && k < 8; i++) if (i == (int)l.length() || l[i] == ',') { f[k++] = l.substring(s0, i); s0 = i + 1; }
  if (k < 7 || f[2] != "A" || f[3].length() < 4 || f[5].length() < 4) return;
  double lat = dm2deg(f[3]); if (f[4] == "S") lat = -lat;
  double lon = dm2deg(f[5]); if (f[6] == "W") lon = -lon;
  curLat = lat; curLon = lon; haveFix = true; lastFixMs = millis();
}
void gpsPoll() {
#if USE_GPS
  while (gps.available()) { char c = gps.read(); if (c == '\n') { parseNmea(nm); nm = ""; } else if (c != '\r' && nm.length() < 100) nm += c; }
#endif
}
void fillPos(Pkt &p) {
#if USE_GPS
  if (haveFix) { p.lat_e6 = (int32_t)(curLat * 1e6); p.lon_e6 = (int32_t)(curLon * 1e6); p.fix = (millis() - lastFixMs < 30000UL) ? 1 : 2; }
  else { p.lat_e6 = (int32_t)(FALLBACK_LAT * 1e6); p.lon_e6 = (int32_t)(FALLBACK_LON * 1e6); p.fix = 0; }
#else
  p.lat_e6 = (int32_t)(FALLBACK_LAT * 1e6); p.lon_e6 = (int32_t)(FALLBACK_LON * 1e6); p.fix = 1;
#endif
}
void tx(uint8_t type, uint8_t msg) {
  Pkt p = {}; p.magic = PKT_MAGIC; p.type = type; p.node = NODE_ID; p.seq = seq;
  p.kind = curKind; p.flags = FLAGS; p.n = updates; p.battery = batteryPct(); p.msg = msg;
  fillPos(p); p.crc = pktCrc(&p);
  radioSend((uint8_t *)&p, sizeof(p));
}

void sendProfile() {
  Prof f; memset(&f, 0, sizeof(f));
  f.magic = PROF_MAGIC; f.type = T_PROFILE; f.node = NODE_ID; f.age = P_AGE; f.sex = P_SEX;
  strncpy(f.serial, P_SERIAL, sizeof(f.serial) - 1);   strncpy(f.name, P_NAME, sizeof(f.name) - 1);
  strncpy(f.blood, P_BLOOD, sizeof(f.blood) - 1);      strncpy(f.phone, P_PHONE, sizeof(f.phone) - 1);
  strncpy(f.address, P_ADDRESS, sizeof(f.address) - 1); strncpy(f.notes, P_NOTES, sizeof(f.notes) - 1);
  strncpy(f.contact, P_CONTACT, sizeof(f.contact) - 1);
  uint8_t c = 0; const uint8_t *b = (const uint8_t *)&f;
  for (size_t i = 0; i < sizeof(f) - 1; i++) c ^= b[i];
  f.crc = c;
  radioSend((uint8_t *)&f, sizeof(f));
}

// ---- MPU-6050 fall detection (no library needed) ----
bool mpuOk = false; unsigned long fallLockUntil = FALL_LOCKOUT_MS, lastImuUs = 0, ffStart = 0, impactDeadline = 0;
bool inFF = false, waitImpact = false; float ffMinG = 9, ffMs = 0;
bool mpuWrite(uint8_t reg, uint8_t val) { Wire.beginTransmission(MPU_ADDR); Wire.write(reg); Wire.write(val); return Wire.endTransmission() == 0; }
bool mpuInit() {
  Wire.begin(MPU_SDA, MPU_SCL); Wire.setClock(400000);
  if (!mpuWrite(0x6B, 0x00)) return false;      // wake up
  delay(50);
  mpuWrite(0x1C, 0x10);                         // accelerometer range +-8 g (4096 counts per g)
  mpuWrite(0x1A, 0x00);                         // no low-pass filter, so the short impact spike is kept
  uint8_t who = 0; Wire.beginTransmission(MPU_ADDR); Wire.write(0x75); Wire.endTransmission(false);
  if (Wire.requestFrom(MPU_ADDR, 1) == 1) who = Wire.read();
  Serial.printf("MPU-6050 found (WHO_AM_I=0x%02X). Fall detection ON.\n", who);
  return true;
}
bool mpuRead(float &g) {                        // total acceleration in g (orientation does not matter)
  Wire.beginTransmission(MPU_ADDR); Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU_ADDR, 6) != 6) return false;
  uint8_t b[6]; for (int i = 0; i < 6; i++) b[i] = Wire.read();
  float x = (int16_t)((b[0] << 8) | b[1]) / 4096.0f, y = (int16_t)((b[2] << 8) | b[3]) / 4096.0f, z = (int16_t)((b[4] << 8) | b[5]) / 4096.0f;
  g = sqrtf(x * x + y * y + z * z);
  return true;
}
// free fall (short weightlessness) followed by an impact = fall. Called often from loop().
bool fallDetected() {
  if (!mpuOk) return false;
  unsigned long us = micros();
  if (us - lastImuUs < 2000) return false;      // read the sensor about every 2 ms
  lastImuUs = us;
  float g; if (!mpuRead(g)) return false;
  unsigned long now = millis();
  if (g < FF_G) {
    if (!inFF) { inFF = true; ffStart = now; ffMinG = g; }
    if (g < ffMinG) ffMinG = g;
    waitImpact = false;
  } else {
    if (inFF) {
      inFF = false; ffMs = now - ffStart;
      if (ffMs >= FF_MIN_MS) { waitImpact = true; impactDeadline = now + IMPACT_WINDOW_MS; }
#if FALL_DEBUG
      Serial.printf("[fall] free fall %.0f ms, min %.2f g %s\n", ffMs, ffMinG, ffMs >= FF_MIN_MS ? "-> waiting for impact" : "(too short, ignored)");
#endif
    }
    if (waitImpact) {
      if (g >= IMPACT_G) {
        waitImpact = false;
#if FALL_DEBUG
        Serial.printf("[fall] impact %.2f g\n", g);
#endif
        return true;
      }
      if (now > impactDeadline) {
        waitImpact = false;
#if FALL_DEBUG
        Serial.println("[fall] no impact after the free fall, ignored");
#endif
      }
    }
  }
  return false;
}

void startCountdown() { st = COUNTDOWN; cdStart = millis(); lastBeep = 0; Serial.println("SOS ARMED - hold button 2 s to cancel within 10 s"); }
void cancelBeforeSend() { st = IDLE; fallLockUntil = millis() + FALL_LOCKOUT_MS; Serial.println("False alarm cancelled before sending. Nothing was sent."); blinkN(3); }
void sendInitial() {
  seq++; prefs.putUShort("seq", seq); updates = 0; curMsg = 0; curKind = DEFAULT_KIND;
  sendProfile();   // person details first, so the dashboard knows the name when the SOS arrives
  tx(T_SOS, 0); st = ACTIVE; lastBeacon = millis();
  Serial.printf("SOS SENT  id=EV-%02d-%04d\n", NODE_ID, seq);
}
void cancelAfterSend() { for (int i = 0; i < 3; i++) { tx(T_CANCEL, 0); delay(250); } st = IDLE; fallLockUntil = millis() + FALL_LOCKOUT_MS; Serial.println("SOS CANCELLED (CANCEL sent to gateway)"); blinkN(3); }
void handleClicks(uint8_t n) {
  if (n < 1 || n > 3) return;
  curMsg = n; curKind = n - 1; updates++;
  tx(T_UPDATE, curMsg); lastBeacon = millis();
  Serial.printf("UPDATE sent: msg=%d (%s)\n", n, n == 1 ? "need medical" : n == 2 ? "trapped" : "need food & water");
  blinkN(n);
}

void fallTrigger() {
  Serial.println("FALL DETECTED - starting SOS without the button");
#if FALL_SKIP_COUNTDOWN
  sendInitial();
#else
  startCountdown();
#endif
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN_PIN, INPUT_PULLUP); pinMode(LED_PIN, OUTPUT); if (EXT_LED_PIN >= 0) pinMode(EXT_LED_PIN, OUTPUT);
  if (BUZ_PIN >= 0) pinMode(BUZ_PIN, OUTPUT);
#if USE_GPS
  gps.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);
#endif
#if USE_FALL
  mpuOk = mpuInit();
  if (!mpuOk) Serial.println("MPU-6050 NOT found - check wiring (SDA->GPIO21, SCL->GPIO22, VCC->3V3, GND). Button still works.");
#endif
  prefs.begin("sos", false); seq = prefs.getUShort("seq", 0);
  if (!radioBegin()) { Serial.println("radio init failed"); while (1) delay(1000); }
  Serial.printf("Node %d ready. Hold button 3 s to arm SOS.\n", NODE_ID);
}

void loop() {
  gpsPoll();
  unsigned long now = millis();
#if USE_FALL
  if (st == IDLE) { if (now > fallLockUntil && fallDetected()) fallTrigger(); }
  else { inFF = false; waitImpact = false; }
#endif
  bool d = (digitalRead(BTN_PIN) == LOW);
  if (d && !down) { down = true; pressT = now; holdDone = false; }
  else if (!d && down) {
    down = false;
    if (!holdDone && now - pressT > 40 && now - pressT < 800) { clicks++; lastRelease = now; }
  }
  if (down && !holdDone) {
    unsigned long h = now - pressT;
    if (st == IDLE && h >= ARM_HOLD_MS) { holdDone = true; startCountdown(); }
    else if (st == COUNTDOWN && h >= CANCEL_HOLD_MS) { holdDone = true; cancelBeforeSend(); }
    else if (st == ACTIVE && h >= CANCEL_HOLD_MS) { holdDone = true; clicks = 0; cancelAfterSend(); }
  }
  if (st != ACTIVE) clicks = 0;
  if (clicks && !down && now - lastRelease > CLICK_GAP_MS) { handleClicks(clicks); clicks = 0; }

  if (st == COUNTDOWN) {
    led((now / 120) % 2);
    if (now - lastBeep >= 1000) { lastBeep = now; beep(40); }
    if (now - cdStart >= CANCEL_WINDOW_MS) sendInitial();
  } else if (st == ACTIVE) {
    led((now % 1500) < 150);
    if (now - lastBeacon >= BEACON_MS) { lastBeacon = now; sendProfile(); tx(updates ? T_UPDATE : T_SOS, curMsg); }
  } else led(false);
}
