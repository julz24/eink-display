/*
 * CadreEink — InkyPi-style e-ink frame, 100 % on an ESP32-S3 (no server, no API key)
 * Hardware: ESP32-S3-DevKitC-1 N16R8 + Waveshare 7.5" V2 HAT (800x480, black/white)
 *
 * Slides: weather (Open-Meteo), countdown with holiday themes, "On this day" (Wikipedia),
 *         stocks (Yahoo Finance), sports NHL/MLB/NFL/EPL (ESPN), CFL (official CFL API), F1 (Jolpica),
 *         local photos (uploaded through the web page) or web photos (JPEG/PNG),
 *         NASA and Wikipedia picture of the day, comics, newspaper front pages (like InkyPi),
 *         notes (hand drawing or typed text sent from the web page).
 * Screen and web page in French or English (FR/EN toggle in the web page).
 * Web page: http://cadre-eink.local (or the frame's IP address, shown in the web page and on the weather slide)
 *
 * ---------- Libraries (Library Manager) ----------
 *   GxEPD2 (ZinggJM) · Adafruit GFX Library · U8g2_for_Adafruit_GFX (olikraus)
 *   ArduinoJson 7.x (Benoit Blanchon) · JPEGDEC (bitbank2) · PNGdec (bitbank2)
 *   The build_opt.h file (in this folder) enlarges the PNGdec buffer: it is required for wide PNGs.
 *   (WebServer, FFat, ESPmDNS, HTTPClient come with the esp32 core 3.x)
 *
 * ---------- Board settings (Tools menu) ----------
 *   Board: ESP32S3 Dev Module
 *   Flash Size: 16MB
 *   Partition Scheme: 16M Flash (3MB APP/9.9MB FATFS)
 *   PSRAM: OPI PSRAM
 *   USB CDC On Boot: Enabled
 *   The sketch folder must be named "CadreEink" and contain webui.h and build_opt.h
 *
 * ---------- Wiring HAT -> ESP32-S3 (HAT switches: Display Config "B", Interface Config "0") ----------
 *   VCC->3V3  PWR->3V3  GND->GND  DIN->GPIO11  CLK->GPIO12  CS->GPIO10  DC->GPIO9  RST->GPIO14  BUSY->GPIO13
 *
 * ---------- OTA update (after a first USB flash of this version) ----------
 *   1) Arduino IDE: Tools > Port > "cadre-eink at x.x.x.x" (network port), then Upload.
 *   2) Web page: Sketch > Export Compiled Binary, then send
 *      CadreEink.ino.bin in "Firmware update". Settings, photos and notes are kept.
 *   Always keep the same Partition Scheme, otherwise the FFat storage is erased.
 *
 * First boot without WiFi configured: connect to the "Cadre-Eink-Setup" network,
 * then open http://192.168.4.1 to enter your WiFi.
 */

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <FFat.h>
#include <ArduinoJson.h>
#include <time.h>
#include <SPI.h>
#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <JPEGDEC.h>
#include <PNGdec.h>
#include <esp_heap_caps.h>
#include <vector>
#include <map>
#include <stdarg.h>
#include <algorithm>
#include <initializer_list>
#include "webui.h"

// Types used in function signatures: they must be defined before
// the prototypes that the Arduino IDE generates automatically.
struct Game { time_t t = 0; String away, home, as, hs, st, det; int wk = 0; };
struct GrayImg { uint8_t* px = nullptr; int w = 0, h = 0, stride = 0; };   // grayscale image
struct LogoBmp { uint8_t* bits = nullptr; int w = 0, h = 0; uint32_t failAt = 0; };   // 1-bit league logo
struct NcaaRow { String ab, id, name, full, conf, overall; int rank = 0, prev = 0, group = 0; };   // NCAA standings row; name: short (screen), full: "Georgia Bulldogs" (web page, logos)
String sportsLeague;   // current sports slide (set by slideSports)
bool   listMultiDay = false;           // multi-day list (NFL/CFL week): the day is added to the time

// ======================= Defaults =======================
// Optional: put your WiFi here to skip setup mode on first boot.
#define DEF_WIFI_SSID ""
#define DEF_WIFI_PASS ""
#define HOSTNAME      "cadre-eink"
#define FW_VERSION    "2.3.0"
#define OTA_PASS      ""      // OTA password for the Arduino IDE (empty = none)
#define AP_SSID       "Cadre-Eink-Setup"

#define EPD_CLK  12
#define EPD_MOSI 11
#define EPD_CS   10
#define EPD_DC    9
#define EPD_RST  14
#define EPD_BUSY 13

#define W 800
#define H 480
#define BIN_SIZE (W * H / 8)   // 48000 bytes, local photo format

static const char* UA_BOT     = "CadreEink/1.0 (ESP32-S3; personal project)";
static const char* UA_BROWSER = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0 Safari/537.36";

// ======================= Global objects =======================
GxEPD2_BW<GxEPD2_750_T7, GxEPD2_750_T7::HEIGHT> display(GxEPD2_750_T7(EPD_CS, EPD_DC, EPD_RST, EPD_BUSY));
GFXcanvas1* cv = nullptr;          // everything is drawn here (1 = black), then pushed to the display
U8G2_FOR_ADAFRUIT_GFX u8g2;
WebServer server(80);
JPEGDEC jpeg;

// ArduinoJson -> PSRAM for large responses
struct SpiRamAllocator : ArduinoJson::Allocator {
  void* allocate(size_t n) override { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
  void deallocate(void* p) override { heap_caps_free(p); }
  void* reallocate(void* p, size_t n) override { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
};
static SpiRamAllocator psAlloc;

JsonDocument cfg;
bool     apMode      = false;
bool     fsOk        = false;
int      curSlide    = -1;
String   curLabel;
uint32_t nextSwitch  = 0;
uint32_t renderCount = 0;
String lastUpd = "";   // time of the last screen refresh (HH:MM)
int      pendingShow = -1;
bool     pendingNext = false;
uint32_t rebootAt    = 0;

// WiFi watchdog: the frame reconnects by itself, no need to unplug it
volatile bool wifiDropped    = false;   // set by the WiFi event handler
volatile int  wifiDropReason = 0;       // last disconnect reason (esp_wifi reason code)
uint32_t wifiLostAt   = 0;              // millis() when the link dropped (0 = connected)
uint32_t wifiRetryAt  = 0;              // next manual reconnect attempt
uint16_t wifiRetries  = 0;              // manual attempts during the current outage
uint32_t wifiDrops    = 0;              // outages since boot (shown in /api/status)
bool     bootNoWifi   = false;          // saved network not found at boot: setup AP + background retries
RTC_NOINIT_ATTR uint32_t rtcMagic;      // survives ESP.restart() (not a power cut)
RTC_NOINIT_ATTR uint32_t rtcWdRestarts; // restarts done by the WiFi watchdog
#define WIFI_GRACE_MS    15000UL        // let the built-in auto-reconnect try first
#define WIFI_RESTART_MS  600000UL       // still down after 10 min -> clean restart
String   lastError;
int      slidePage   = 0;     // page shown (game lists too long for one screen)
int      slidePages  = 1;     // number of pages of the slide shown
int      renderingSlide = -1; // slide being rendered (pagination cache)
int      fontStep    = 0;     // text size of the current slide: 0 normal, 1 large, 2 extra large

// Ring log, visible in the web page (ⓘ menu)
#define LOG_N 60
String logBuf[LOG_N];
int logHead = 0, logCount = 0;
void logMsg(const char* fmt, ...) {
  char b[300];
  va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof(b), fmt, ap); va_end(ap);
  Serial.println(b);
  char ts[10] = "--:--:--";
  struct tm t;
  if (getLocalTime(&t, 0)) strftime(ts, sizeof(ts), "%H:%M:%S", &t);
  logBuf[logHead] = String(ts) + " " + b;
  logHead = (logHead + 1) % LOG_N;
  if (logCount < LOG_N) logCount++;
}
volatile bool otaBusy = false;
uint32_t photoIdx    = 0;
uint32_t webPhotoIdx = 0;

static const char* JOURS[]    = {"dimanche","lundi","mardi","mercredi","jeudi","vendredi","samedi"};
static const char* JOURS_C[]  = {"dim.","lun.","mar.","mer.","jeu.","ven.","sam."};
static const char* JOURS_CAP[]= {"Dim.","Lun.","Mar.","Mer.","Jeu.","Ven.","Sam."};
static const char* MOIS[]     = {"janvier","février","mars","avril","mai","juin","juillet","août","septembre","octobre","novembre","décembre"};
static const char* MOIS_C[]   = {"janv.","févr.","mars","avr.","mai","juin","juil.","août","sept.","oct.","nov.","déc."};
static const char* DAYS_EN[]   = {"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
static const char* DAYS_EN_S[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
static const char* MONTHS_EN[] = {"January","February","March","April","May","June","July","August","September","October","November","December"};
static const char* MONTHS_EN_S[] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};

// Screen language (config "lang": "fr" or "en")
bool EN = false;
const char* LG(const char* fr, const char* en) { return EN ? en : fr; }
const char* dayName(int i)    { return EN ? DAYS_EN[i] : JOURS[i]; }
const char* dayShort(int i)   { return EN ? DAYS_EN_S[i] : JOURS_C[i]; }
const char* dayCap(int i)     { return EN ? DAYS_EN_S[i] : JOURS_CAP[i]; }
const char* monthName(int i)  { return EN ? MONTHS_EN[i] : MOIS[i]; }
const char* monthShort(int i) { return EN ? MONTHS_EN_S[i] : MOIS_C[i]; }
// "mercredi 28 octobre" / "Wednesday, October 28" (year appended when y > 0)
String fmtDayMonth(int wd, int d, int m0, int y) {
  char b[64];
  if (EN) { if (y > 0) snprintf(b, sizeof(b), "%s, %s %d, %d", DAYS_EN[wd], MONTHS_EN[m0], d, y); else snprintf(b, sizeof(b), "%s, %s %d", DAYS_EN[wd], MONTHS_EN[m0], d); }
  else    { if (y > 0) snprintf(b, sizeof(b), "%s %d %s %d", JOURS[wd], d, MOIS[m0], y); else snprintf(b, sizeof(b), "%s %d %s", JOURS[wd], d, MOIS[m0]); }
  return b;
}

// =====================================================================
// Text / time helpers
// =====================================================================

// Converts UTF-8 to what the Latin-1 fonts can display
String toLatin(const char* s) {
  static const char EXTA[] =               // U+0100..U+017F -> base letter
    "AaAaAa" "CcCcCcCc" "DdDd" "EeEeEeEeEe" "GgGgGgGg" "HhHh" "IiIiIiIiIi" "Jj" "Jj" "Kkk"
    "LlLlLlLlLl" "NnNnNnn" "Nn" "OoOoOo" "Oo" "RrRrRr" "SsSsSsSs" "TtTtTt" "UuUuUuUuUuUu"
    "Ww" "YyY" "ZzZzZz" "s";
  String out;
  if (!s) return out;
  out.reserve(strlen(s));
  const uint8_t* p = (const uint8_t*)s;
  while (*p) {
    uint32_t cp; int n;
    if (*p < 0x80) { cp = *p; n = 1; }
    else if ((*p & 0xE0) == 0xC0 && p[1]) { cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); n = 2; }
    else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) { cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); n = 3; }
    else if ((*p & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) { cp = ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F); n = 4; }
    else { p++; continue; }
    p += n;
    if (cp == 0xA0 || cp == 0x202F || cp == 0x2009 || cp == 0x2002 || cp == 0x2003) out += ' ';
    else if (cp < 0x80) out += (char)cp;
    else if (cp <= 0xFF) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
    else if (cp == 0x152) out += "OE";
    else if (cp == 0x153) out += "oe";
    else if (cp >= 0x100 && cp <= 0x17F) out += EXTA[cp - 0x100];
    else if (cp == 0x2018 || cp == 0x2019 || cp == 0x2032) out += '\'';
    else if (cp == 0x201C || cp == 0x201D || cp == 0x201E) out += '"';
    else if (cp == 0x2013 || cp == 0x2014 || cp == 0x2212) out += '-';
    else if (cp == 0x2026) out += "...";
    // other characters: ignored
  }
  return out;
}

int64_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (int64_t)era * 146097 + (int64_t)doe - 719468;
}
int weekdayOf(int y, int m, int d) { return (int)(((daysFromCivil(y, m, d) % 7) + 7 + 4) % 7); }

// "2026-10-28T23:00Z" / "2026-11-08T17:00:00Z" / "2026-11-08" -> epoch UTC
time_t parseIsoUTC(const char* s) {
  int y = 0, mo = 0, d = 0, h = 0, mi = 0, se = 0;
  if (!s) return 0;
  int n = sscanf(s, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se);
  if (n < 3) return 0;
  if (n < 5) { h = 0; mi = 0; }
  if (n < 6) se = 0;
  return (time_t)(daysFromCivil(y, mo, d) * 86400LL + h * 3600 + mi * 60 + se);
}

String fmtHM(int h, int m) {
  char b[12];
  if (EN) snprintf(b, sizeof(b), "%d:%02d %s", h % 12 == 0 ? 12 : h % 12, m, h < 12 ? "AM" : "PM");
  else    snprintf(b, sizeof(b), "%d h %02d", h, m);
  return b;
}
String fmtLocalHM(time_t t) { struct tm lt; localtime_r(&t, &lt); return fmtHM(lt.tm_hour, lt.tm_min); }
String fmtLocalDate(time_t t) {
  struct tm lt; localtime_r(&t, &lt);
  char b[40];
  if (EN) snprintf(b, sizeof(b), "%s, %s %d", DAYS_EN_S[lt.tm_wday], MONTHS_EN_S[lt.tm_mon], lt.tm_mday);
  else    snprintf(b, sizeof(b), "%s %d %s", JOURS_C[lt.tm_wday], lt.tm_mday, MOIS_C[lt.tm_mon]);
  return b;
}
// "2026-10-26T07:22" (Open-Meteo local time) -> "7 h 22" / "7:22 AM"
String fmtShortDate(time_t t) {   // "26 oct." / "Oct 26" (large text)
  struct tm lt; localtime_r(&t, &lt);
  char b[24];
  if (EN) snprintf(b, sizeof(b), "%s %d", MONTHS_EN_S[lt.tm_mon], lt.tm_mday);
  else    snprintf(b, sizeof(b), "%d %s", lt.tm_mday, MOIS_C[lt.tm_mon]);
  return b;
}
String fmtDateAuto(time_t t) { return fontStep ? fmtShortDate(t) : fmtLocalDate(t); }
String isoHM(const char* s) {
  int y, mo, d, h, mi;
  if (!s || sscanf(s, "%d-%d-%dT%d:%d", &y, &mo, &d, &h, &mi) != 5) return "--";
  return fmtHM(h, mi);
}
String nowHM() { struct tm t; if (!getLocalTime(&t, 10)) return "--"; return fmtHM(t.tm_hour, t.tm_min); }

// 12345.678 -> "12 345,68" (FR) / "12,345.68" (EN)
String fmtNum(double v, int dec) {
  char b[32]; snprintf(b, sizeof(b), "%.*f", dec, fabs(v));
  String s = b; int dot = s.indexOf('.');
  String ip = dot < 0 ? s : s.substring(0, dot);
  String fp = dot < 0 ? "" : s.substring(dot + 1);
  String g; int c = 0;
  for (int i = ip.length() - 1; i >= 0; i--) {
    g = String(ip[i]) + g;
    if (++c % 3 == 0 && i > 0) g = String(EN ? "," : " ") + g;
  }
  String r = v < 0 ? "-" : "";
  r += g;
  if (dec > 0) { r += EN ? "." : ","; r += fp; }
  return r;
}

String urlEnc(const String& s) {
  String o; char b[4];
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '.' || c == '_') o += c;
    else { snprintf(b, sizeof(b), "%%%02X", (uint8_t)c); o += b; }
  }
  return o;
}

// =====================================================================
// Drawing
// =====================================================================
// Per-slide text size: every font moves up fontStep steps (0 normal, 1 large, 2 extra large).
// Fonts outside the ladder (big logisoso digits) do not change.
static const uint8_t* const LAD_R[] = {u8g2_font_helvR10_tf, u8g2_font_helvR12_tf, u8g2_font_helvR14_tf, u8g2_font_helvR18_tf,
                                       u8g2_font_helvR24_tf, u8g2_font_fur30_tf, u8g2_font_fur35_tf, u8g2_font_fur42_tf};
static const uint8_t* const LAD_B[] = {u8g2_font_helvB10_tf, u8g2_font_helvB12_tf, u8g2_font_helvB14_tf, u8g2_font_helvB18_tf,
                                       u8g2_font_helvB24_tf, u8g2_font_fub30_tf, u8g2_font_fub35_tf, u8g2_font_fub42_tf};
const uint8_t* scaledFont(const uint8_t* f, int step) {
  if (step <= 0) return f;
  for (int i = 0; i < 8; i++) {
    if (LAD_R[i] == f) return LAD_R[std::min(7, i + step)];
    if (LAD_B[i] == f) return LAD_B[std::min(7, i + step)];
  }
  return f;
}
void SF(const uint8_t* f) { u8g2.setFont(scaledFont(f, fontStep)); }               // scaled font
void SFc(const uint8_t* f, int cap) { u8g2.setFont(scaledFont(f, std::min(fontStep, cap))); }   // capped scaling
void SF0(const uint8_t* f) { u8g2.setFont(f); }                                     // fixed size (headers)
int  FH() { return u8g2.getFontAscent() - u8g2.getFontDescent(); }                 // height of the active font
int  TW(const String& s) { return u8g2.getUTF8Width(s.c_str()); }
void T(int x, int y, const String& s) { u8g2.setCursor(x, y); u8g2.print(s.c_str()); }
void TR(int xr, int y, const String& s) { T(xr - TW(s), y, s); }
void TC(int xc, int y, const String& s) { T(xc - TW(s) / 2, y, s); }

String fitText(String s, int maxW) {
  if (TW(s) <= maxW) return s;
  while (s.length() > 1 && TW(s + "...") > maxW) s.remove(s.length() - 1);
  return s + "...";
}

std::vector<String> wrapText(const String& s, int maxW) {
  std::vector<String> lines; String line, word;
  auto flush = [&]() {
    if (!word.length()) return;
    String cand = line.length() ? line + " " + word : word;
    if (TW(cand) <= maxW) line = cand;
    else { if (line.length()) lines.push_back(line); line = word; }
    word = "";
  };
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == ' ' || c == '\n') flush(); else word += c;
  }
  flush();
  if (line.length()) lines.push_back(line);
  return lines;
}

void clearCanvas() { cv->fillScreen(0); }

void tl(int x0, int y0, int x1, int y1, int w) {   // thick line
  bool horiz = abs(x1 - x0) >= abs(y1 - y0);
  for (int o = -w / 2; o <= w / 2; o++) {
    if (horiz) cv->drawLine(x0, y0 + o, x1, y1 + o, 1);
    else       cv->drawLine(x0 + o, y0, x1 + o, y1, 1);
  }
}

void header(const String& title) {
  SF0(u8g2_font_helvB24_tf); T(24, 44, fitText(title, 470));
  struct tm t;
  if (getLocalTime(&t, 10)) {
    SF0(u8g2_font_helvB18_tf); TR(776, 28, fmtDayMonth(t.tm_wday, t.tm_mday, t.tm_mon, 0));
  }
  cv->fillRect(24, 60, 752, 3, 1);
}

// ---------- Vector weather icons (k = 1 -> ~200 px) ----------
enum { W_CLEAR, W_PARTLY, W_CLOUD, W_FOG, W_DRIZZLE, W_RAIN, W_SHOWER, W_SNOW, W_THUNDER };

void icSun(int cx, int cy, float k) {
  int r = max(4, (int)(48 * k)); cv->fillCircle(cx, cy, r, 1);
  int w = max(2, r / 7);
  for (int i = 0; i < 8; i++) {
    float a = i * PI / 4.0f;
    tl(cx + cosf(a) * r * 1.35f, cy + sinf(a) * r * 1.35f, cx + cosf(a) * r * 1.85f, cy + sinf(a) * r * 1.85f, w);
  }
}
void icMoon(int cx, int cy, float k) {
  int r = max(4, (int)(62 * k));
  cv->fillCircle(cx, cy, r, 1);
  cv->fillCircle(cx + r * 0.45f, cy - r * 0.3f, r * 0.85f, 0);
}
void cloudShape(int cx, int cy, float k, int g, uint16_t col) {
  cv->fillCircle(cx - 48 * k, cy + 12 * k, max(1, (int)(28 * k) + g), col);
  cv->fillCircle(cx - 10 * k, cy - 14 * k, max(1, (int)(40 * k) + g), col);
  cv->fillCircle(cx + 34 * k, cy - 2 * k,  max(1, (int)(30 * k) + g), col);
  cv->fillCircle(cx + 55 * k, cy + 16 * k, max(1, (int)(22 * k) + g), col);
  int x0 = cx - 48 * k - g, x1 = cx + 55 * k + g, y0 = cy + 12 * k, y1 = cy + 40 * k + g;
  if (x1 > x0 && y1 > y0) cv->fillRect(x0, y0, x1 - x0, y1 - y0, col);
}
void icCloud(int cx, int cy, float k, bool halo) {
  if (halo) cloudShape(cx, cy, k, max(3, (int)(10 * k)), 0);
  cloudShape(cx, cy, k, 0, 1);
  cloudShape(cx, cy, k, -max(2, (int)(7 * k)), 0);
}
void icRain(int cx, int y0, float k, bool heavy) {
  int xs[] = {-54, -18, 18, 54}; int len = 40 * k, w = max(2, (int)(6 * k));
  for (int i = 0; i < 4; i++) {
    tl(cx + xs[i] * k, y0, cx + xs[i] * k - 10 * k, y0 + len, w);
    if (heavy) tl(cx + (xs[i] + 18) * k, y0 + 14 * k, cx + (xs[i] + 8) * k, y0 + 14 * k + len, w);
  }
}
void icDrizzle(int cx, int y0, float k) {
  int xs[] = {-45, 0, 45}; int w = max(2, (int)(5 * k));
  for (int i = 0; i < 3; i++) tl(cx + xs[i] * k, y0, cx + xs[i] * k - 5 * k, y0 + 18 * k, w);
}
void icBolt(int cx, int cy, float k) {
  int P[6][2] = {{10, 15}, {-16, 58}, {2, 58}, {-8, 92}, {22, 48}, {4, 48}};
  int X[6], Y[6];
  for (int i = 0; i < 6; i++) { X[i] = cx + P[i][0] * k; Y[i] = cy + P[i][1] * k; }
  cv->fillTriangle(X[0], Y[0], X[1], Y[1], X[2], Y[2], 1);
  cv->fillTriangle(X[0], Y[0], X[2], Y[2], X[5], Y[5], 1);
  cv->fillTriangle(X[2], Y[2], X[3], Y[3], X[4], Y[4], 1);
  cv->fillTriangle(X[2], Y[2], X[4], Y[4], X[5], Y[5], 1);
}
void icFlake(int x, int y, int r, int w) {
  for (int i = 0; i < 3; i++) {
    float a = i * PI / 3.0f;
    tl(x - cosf(a) * r, y - sinf(a) * r, x + cosf(a) * r, y + sinf(a) * r, w);
  }
}
void icSnow(int cx, int y0, float k) {
  int r = max(3, (int)(14 * k)), r2 = max(3, (int)(11 * k)), w = max(1, (int)(3 * k));
  icFlake(cx - 45 * k, y0 + 8 * k, r, w); icFlake(cx, y0 + 30 * k, r, w); icFlake(cx + 45 * k, y0 + 8 * k, r, w);
  icFlake(cx - 22 * k, y0 + 56 * k, r2, w); icFlake(cx + 22 * k, y0 + 56 * k, r2, w);
}
void icFog(int cx, int cy, float k) {
  for (int i = 0; i < 5; i++) {
    int wd = ((i % 2 == 0) ? 150 : 110) * k, h = max(2, (int)(10 * k));
    cv->fillRoundRect(cx - wd / 2, cy - 55 * k + i * 28 * k, wd, h, h / 2, 1);
  }
}
void drawIcon(int cat, bool night, int cx, int cy, float k) {
  switch (cat) {
    case W_CLEAR:   if (night) icMoon(cx, cy, k); else icSun(cx, cy, k); break;
    case W_PARTLY:
      if (night) icMoon(cx - 35 * k, cy - 35 * k, 0.65f * k); else icSun(cx - 35 * k, cy - 35 * k, 0.7f * k);
      icCloud(cx + 10 * k, cy + 15 * k, k, true); break;
    case W_FOG:     icFog(cx, cy, k); break;
    case W_DRIZZLE: icCloud(cx, cy - 30 * k, 1.15f * k, false); icDrizzle(cx, cy + 30 * k, k); break;
    case W_RAIN:    icCloud(cx, cy - 35 * k, 1.15f * k, false); icRain(cx, cy + 25 * k, k, false); break;
    case W_SHOWER:  icCloud(cx, cy - 35 * k, 1.15f * k, false); icRain(cx, cy + 25 * k, k, true); break;
    case W_SNOW:    icCloud(cx, cy - 40 * k, 1.15f * k, false); icSnow(cx, cy + 22 * k, k); break;
    case W_THUNDER: icCloud(cx, cy - 45 * k, 1.15f * k, false); icBolt(cx, cy + 10 * k, k); break;
    default:        icCloud(cx, cy, 1.25f * k, false); break;
  }
}
int wmoCat(int c) {
  if (c == 0) return W_CLEAR;
  if (c <= 2) return W_PARTLY;
  if (c == 3) return W_CLOUD;
  if (c == 45 || c == 48) return W_FOG;
  if (c >= 51 && c <= 57) return W_DRIZZLE;
  if (c >= 61 && c <= 67) return W_RAIN;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return W_SNOW;
  if (c >= 80 && c <= 82) return W_SHOWER;
  if (c >= 95) return W_THUNDER;
  return W_CLOUD;
}
const char* wmoDesc(int c) {
  switch (c) {
    case 0: return LG("Ciel dégagé", "Clear sky");                 case 1: return LG("Généralement dégagé", "Mainly clear");
    case 2: return LG("Partiellement nuageux", "Partly cloudy");    case 3: return LG("Couvert", "Overcast");
    case 45: case 48: return LG("Brouillard", "Fog");
    case 51: case 53: case 55: return LG("Bruine", "Drizzle");
    case 56: case 57: return LG("Bruine verglaçante", "Freezing drizzle");
    case 61: return LG("Pluie faible", "Light rain");   case 63: return LG("Pluie", "Rain");     case 65: return LG("Forte pluie", "Heavy rain");
    case 66: case 67: return LG("Pluie verglaçante", "Freezing rain");
    case 71: return LG("Neige faible", "Light snow");   case 73: return LG("Neige", "Snow");     case 75: return LG("Forte neige", "Heavy snow");
    case 77: return LG("Grains de neige", "Snow grains");
    case 80: return LG("Averses faibles", "Light showers"); case 81: return LG("Averses", "Showers"); case 82: return LG("Fortes averses", "Heavy showers");
    case 85: case 86: return LG("Averses de neige", "Snow showers");
    case 95: return LG("Orage", "Thunderstorm");        case 96: case 99: return LG("Orage avec grêle", "Thunderstorm with hail");
    default: return "--";
  }
}

void bigTemp(int x, int base, float t) {
  int r = lroundf(t); char b[8]; snprintf(b, sizeof(b), "%d", abs(r));
  SF(u8g2_font_logisoso92_tn);
  if (r < 0) { cv->fillRect(x, base - 52, 34, 11, 1); x += 46; }
  T(x, base, b);
  x += TW(b) + 8;
  cv->fillCircle(x + 16, base - 74, 16, 1);
  cv->fillCircle(x + 16, base - 74, 8, 0);
}

// =====================================================================
// HTTP
// =====================================================================
// HTTP body reader for ArduinoJson:
//  - idle timeout handled here (15 s without a byte), independent of the Stream timeout
//  - decodes "chunked" if the server forces it despite the HTTP/1.0 request
//  - counts received bytes to prove a truncated response in the log
class BodyStream : public Stream {
 public:
  BodyStream(Client& c, bool chunked, int32_t len) : c_(c), chunked_(chunked), left_(len) {}
  int available() override { return (pos_ < fill_) ? (fill_ - pos_) : c_.available(); }
  int peek() override { return -1; }
  int read() override { return next(); }
  size_t readBytes(char* buf, size_t n) {   // (virtual depending on the core version)
    size_t k = 0;
    while (k < n) { int c = next(); if (c < 0) break; buf[k++] = (char)c; }
    return k;
  }
  size_t write(uint8_t) override { return 0; }
  uint32_t body() const { return body_; }
  bool timedOut() const { return timedOut_; }
  bool closed() const { return closed_; }

 private:
  Client& c_;
  bool chunked_;
  int32_t left_;                       // -1 = unknown size
  uint8_t buf_[1024];
  int pos_ = 0, fill_ = 0;
  uint32_t body_ = 0, chunkLeft_ = 0;
  bool eof_ = false, timedOut_ = false, closed_ = false, chunkEnd_ = false, needCrlf_ = false;

  int raw() {
    if (pos_ < fill_) return buf_[pos_++];
    if (eof_) return -1;
    uint32_t t0 = millis();
    for (;;) {
      int a = c_.available();
      if (a > 0) {
        int r = c_.read(buf_, std::min(a, (int)sizeof(buf_)));
        if (r > 0) { fill_ = r; pos_ = 0; return buf_[pos_++]; }
      } else if (!c_.connected()) {
        closed_ = true; eof_ = true; return -1;
      }
      if (millis() - t0 > 15000) { timedOut_ = true; eof_ = true; return -1; }
      delay(1);
    }
  }

  int next() {
    if (!chunked_) {
      if (left_ == 0) return -1;
      int c = raw();
      if (c >= 0) { body_++; if (left_ > 0) left_--; }
      return c;
    }
    if (chunkLeft_ == 0) {
      if (chunkEnd_) return -1;
      if (needCrlf_) { raw(); raw(); needCrlf_ = false; }
      uint32_t sz = 0; bool ext = false; int c;
      while ((c = raw()) >= 0 && c != '\n') {
        if (ext || c == '\r') continue;
        if (c == ';') { ext = true; continue; }
        int v = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
        if (v >= 0) sz = sz * 16 + v;
      }
      if (c < 0) return -1;
      if (sz == 0) { chunkEnd_ = true; return -1; }
      chunkLeft_ = sz; needCrlf_ = true;
    }
    int c = raw();
    if (c >= 0) { chunkLeft_--; body_++; }
    return c;
  }
};

bool httpJson(const String& url, JsonDocument& doc, JsonDocument* filter, String& err, const char* ua) {
  int hs = url.indexOf("//"), he = url.indexOf('/', hs + 2);
  String host = url.substring(hs + 2, he > 0 ? he : url.length());
  if (WiFi.status() != WL_CONNECTED) { err = LG("WiFi déconnecté", "WiFi disconnected"); return false; }
  uint32_t t0 = millis();
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http;
  http.useHTTP10(true);
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setTimeout(20000);
  http.setUserAgent(ua);
  const char* hk[] = {"Transfer-Encoding", "Content-Encoding"};
  http.collectHeaders(hk, 2);
  if (!http.begin(client, url)) { err = LG("URL invalide", "invalid URL"); return false; }
  http.addHeader("Accept", "application/json");
  http.addHeader("Accept-Encoding", "identity");
  int code = http.GET();
  if (code != 200) {
    err = "HTTP " + String(code);
    if (code < 0) err += " (" + http.errorToString(code) + ")";
    logMsg("[http] %s -> %s", host.c_str(), err.c_str());
    http.end(); return false;
  }
  int32_t clen = http.getSize();
  bool chunked = http.header("Transfer-Encoding").indexOf("chunked") >= 0;
  String enc = http.header("Content-Encoding");
  if (enc.length() && enc != "identity") {
    err = String(LG("réponse compressée (", "compressed response (")) + enc + ")";
    logMsg("[http] %s -> %s", host.c_str(), err.c_str());
    http.end(); return false;
  }
  BodyStream bs(client, chunked, chunked ? -1 : clen);
  DeserializationError e;
  if (filter) e = deserializeJson(doc, bs, DeserializationOption::Filter(*filter), DeserializationOption::NestingLimit(30));
  else        e = deserializeJson(doc, bs, DeserializationOption::NestingLimit(30));
  http.end();
  if (e) {
    err = String("JSON ") + e.c_str() + " (" + String(bs.body());
    if (clen > 0) { err += "/"; err += String(clen); }
    err += LG(" octets", " bytes");
    if (bs.timedOut()) err += LG(", délai dépassé", ", timed out");
    else if (bs.closed()) err += LG(", connexion fermée", ", connection closed");
    err += ")";
    logMsg("[http] %s -> %s, %lu ms", host.c_str(), err.c_str(), millis() - t0);
    return false;
  }
  logMsg(LG("[http] %s -> 200, %u octets%s, %lu ms", "[http] %s -> 200, %u bytes%s, %lu ms"), host.c_str(), (unsigned)bs.body(), chunked ? " (chunked)" : "", millis() - t0);
  return true;
}

// Full download into PSRAM (images, RSS feeds). Handles "chunked", turns http into https,
// ends the buffer with a \0 (handy for text) and logs size/type/duration.
uint8_t* httpDownload(String url, size_t& len, String& err, size_t maxLen) {
  len = 0;
  url.trim();
  if (url.startsWith("http://")) url = "https://" + url.substring(7);
  int hs = url.indexOf("//"), he = url.indexOf('/', hs + 2);
  String host = url.substring(hs + 2, he > 0 ? he : url.length());
  if (WiFi.status() != WL_CONNECTED) { err = LG("WiFi déconnecté", "WiFi disconnected"); return nullptr; }
  bool wiki = host.endsWith("wikimedia.org") || host.endsWith("wikipedia.org");
  uint32_t t0 = millis();
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http;
  http.useHTTP10(true);
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setTimeout(20000);
  http.setUserAgent(wiki ? UA_BOT : UA_BROWSER);     // Wikimedia requires an identifiable User-Agent
  const char* hk[] = {"Transfer-Encoding", "Content-Type", "Content-Encoding"};
  http.collectHeaders(hk, 3);
  if (!http.begin(client, url)) { err = LG("URL invalide", "invalid URL"); return nullptr; }
  http.addHeader("Accept-Encoding", "identity");
  int code = http.GET();
  if (code != 200) {
    err = "HTTP " + String(code);
    if (code < 0) err += " (" + http.errorToString(code) + ")";
    logMsg("[http] %s -> %s", host.c_str(), err.c_str());
    http.end(); return nullptr;
  }
  int32_t clen = http.getSize();
  bool chunked = http.header("Transfer-Encoding").indexOf("chunked") >= 0;
  String ctype = http.header("Content-Type");
  String enc = http.header("Content-Encoding");
  if (enc.length() && enc != "identity") { err = String(LG("réponse compressée (", "compressed response (")) + enc + ")"; http.end(); return nullptr; }
  if (clen > (int32_t)maxLen) { err = String(LG("fichier trop gros (", "file too large (")) + String(clen / 1024) + LG(" Ko)", " KB)"); logMsg("[http] %s -> %s", host.c_str(), err.c_str()); http.end(); return nullptr; }
  size_t cap = clen > 0 ? (size_t)clen : maxLen;
  uint8_t* buf = (uint8_t*)heap_caps_malloc(cap + 1, MALLOC_CAP_SPIRAM);
  if (!buf) { err = LG("PSRAM insuffisante", "not enough PSRAM"); http.end(); return nullptr; }
  BodyStream bs(client, chunked, chunked ? -1 : clen);
  len = bs.readBytes((char*)buf, cap);
  bool more = (clen <= 0 && len == cap && bs.read() >= 0);
  http.end();
  buf[len] = 0;
  if (more) { free(buf); err = String(LG("fichier trop gros (> ", "file too large (> ")) + String(maxLen / 1024) + LG(" Ko)", " KB)"); return nullptr; }
  if (clen > 0 && (int32_t)len != clen) {
    free(buf);
    err = String(LG("téléchargement incomplet (", "incomplete download (")) + String((unsigned)len) + "/" + String(clen) + LG(" octets", " bytes") + (bs.timedOut() ? LG(", délai dépassé", ", timed out") : "") + ")";
    logMsg("[http] %s -> %s", host.c_str(), err.c_str());
    return nullptr;
  }
  logMsg(LG("[http] %s -> 200, %u octets, %s, %lu ms", "[http] %s -> 200, %u bytes, %s, %lu ms"), host.c_str(), (unsigned)len, ctype.length() ? ctype.c_str() : "type ?", millis() - t0);
  if (len < 16) { free(buf); err = LG("réponse vide", "empty response"); return nullptr; }
  return buf;
}

// =====================================================================
// Slide: weather (Open-Meteo, no key)
// =====================================================================
bool slideWeather(JsonObject sl, String& err) {
  double lat = cfg["lat"] | 45.38, lon = cfg["lon"] | -73.75;
  char url[480];
  snprintf(url, sizeof(url),
    "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
    "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m,wind_gusts_10m,is_day"
    "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,sunrise,sunset"
    "&timezone=auto&forecast_days=5", lat, lon);
  JsonDocument doc(&psAlloc);
  if (!httpJson(url, doc, nullptr, err, UA_BOT)) return false;
  JsonObject c = doc["current"], d = doc["daily"];
  if (c.isNull() || d.isNull()) { err = LG("réponse Open-Meteo incomplète", "incomplete Open-Meteo response"); return false; }

  float temp = c["temperature_2m"] | 0.0f, feels = c["apparent_temperature"] | 0.0f;
  float wind = c["wind_speed_10m"] | 0.0f, gust = c["wind_gusts_10m"] | 0.0f;
  int hum = c["relative_humidity_2m"] | 0, code = c["weather_code"] | 3;
  bool night = (c["is_day"] | 1) == 0;

  String title = LG("Météo", "Weather");
  String city = toLatin(cfg["city"] | "");
  if (city.length()) title += " · " + city;
  header(title);

  char b[64];
  if (fontStep >= 3) {   // Large / Extra large: current conditions only, in big text
    drawIcon(wmoCat(code), night, 140, 175, 0.72f);
    bigTemp(270, 220, temp);
    int x = 590, y = 74;
    auto item = [&](const char* lab, const String& val) {
      SFc(u8g2_font_helvR14_tf, 2); y += FH(); T(x, y, fitText(lab, 186));
      SFc(u8g2_font_helvB18_tf, 3); y += FH() + 2; T(x, y, fitText(val, 186));
      y += 12;
    };
    snprintf(b, sizeof(b), "%d %%", hum); item(LG("Humidité", "Humidity"), b);
    item(LG("Vent (km/h)", "Wind (km/h)"), String((int)lroundf(wind)));   // unit in the label: the value stays large
    cv->fillRect(24, 262, 752, 2, 1);
    SF(u8g2_font_helvB24_tf); int yy = 268 + u8g2.getFontAscent(); T(24, yy, fitText(wmoDesc(code), 752));
    SF(u8g2_font_helvR18_tf); yy += FH() + 4;
    snprintf(b, sizeof(b), LG("Ressenti %d°", "Feels like %d°"), (int)lroundf(feels)); T(24, yy, fitText(b, 752));
    yy += FH() + 4;
    if (yy <= 476 && d["temperature_2m_max"].size() > 0) {
      snprintf(b, sizeof(b), "Max %d° · Min %d°", (int)lroundf(d["temperature_2m_max"][0] | 0.0f), (int)lroundf(d["temperature_2m_min"][0] | 0.0f));
      T(24, yy, fitText(b, 752));
    }
    return true;
  }
  drawIcon(wmoCat(code), night, 150, 195, 0.85f);
  bigTemp(290, 235, temp);
  SF(u8g2_font_helvB24_tf); T(290, 282, fitText(wmoDesc(code), 300));
  snprintf(b, sizeof(b), LG("Ressenti %d°", "Feels like %d°"), (int)lroundf(feels));
  SF(u8g2_font_helvR18_tf); T(290, std::min(328, 282 + FH() + 8), fitText(b, 300));

  int x = 600, y = 100;
  auto item = [&](const char* lab, const String& val) {
    SF(u8g2_font_helvR14_tf); T(x, y, fitText(lab, 176)); int a = FH();
    SF(u8g2_font_helvB18_tf); T(x, y + FH() + 4, fitText(val, 176));
    y += a + FH() + 16;
  };
  snprintf(b, sizeof(b), "%d %%", hum); item(LG("Humidité", "Humidity"), b);
  String w = String((int)lroundf(wind)) + " km/h";
  if (gust > wind + 10 && !fontStep) w += String(LG(" (raf. ", " (gusts ")) + String((int)lroundf(gust)) + ")";
  item(LG("Vent", "Wind"), w);
  if (!fontStep) {                                   // large text: keep the essentials
    item(LG("Lever du soleil", "Sunrise"), isoHM(d["sunrise"][0] | ""));
    item(LG("Coucher du soleil", "Sunset"), isoHM(d["sunset"][0] | ""));
  }

  cv->fillRect(24, 335, 752, 2, 1);
  JsonArray dt = d["time"];
  int n = std::min(5, (int)dt.size());
  for (int i = 0; i < n; i++) {
    int cx = 99 + i * 150;
    int yy = 0, mm = 0, dd = 0;
    sscanf(dt[i] | "", "%d-%d-%d", &yy, &mm, &dd);
    const char* nm = i == 0 ? LG("Auj.", "Today") : dayCap(weekdayOf(yy, mm, dd));
    SFc(u8g2_font_helvB18_tf, 1); TC(cx, 362, nm);
    drawIcon(wmoCat(d["weather_code"][i] | 3), false, cx, fontStep ? 398 : 402, fontStep ? 0.26f : 0.32f);
    snprintf(b, sizeof(b), "%d° / %d°", (int)lroundf(d["temperature_2m_max"][i] | 0.0f), (int)lroundf(d["temperature_2m_min"][i] | 0.0f));
    SFc(u8g2_font_helvB18_tf, 2); TC(cx, fontStep ? 456 : 452, fitText(b, 146));
    int pp = d["precipitation_probability_max"][i] | -1;
    if (pp >= 0 && !fontStep) { snprintf(b, sizeof(b), "%d %%", pp); SF(u8g2_font_helvR12_tf); TC(cx, 474, b); }
  }
  return true;
}

// =====================================================================
// Slide: countdown (poster style) + holidays + drawn decorations
// =====================================================================

// ---------- Drawing primitives for the decorations (c = color: 1 black, 0 white) ----------
// Polygon fill (even-odd rule), float vertices
void fillPolyF(const float* xs, const float* ys, int n, uint16_t c) {
  if (n < 3) return;
  float miny = 1e9f, maxy = -1e9f;
  for (int i = 0; i < n; i++) { miny = std::min(miny, ys[i]); maxy = std::max(maxy, ys[i]); }
  int y0 = std::max(0, (int)ceilf(miny - 0.5f)), y1 = std::min(H - 1, (int)floorf(maxy - 0.5f));
  float xi[96];
  for (int y = y0; y <= y1; y++) {
    float sy = y + 0.5f; int k = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) {
      float ya = ys[i], yb = ys[j];
      if ((ya <= sy && yb > sy) || (yb <= sy && ya > sy)) { if (k < 96) xi[k++] = xs[i] + (sy - ya) * (xs[j] - xs[i]) / (yb - ya); }
    }
    std::sort(xi, xi + k);
    for (int m = 0; m + 1 < k; m += 2) {
      int a = std::max(0, (int)ceilf(xi[m] - 0.5f)), b = std::min(W - 1, (int)floorf(xi[m + 1] - 0.5f));
      if (b >= a) cv->drawFastHLine(a, y, b - a + 1, c);
    }
  }
}

// Thick line with round caps
void thick(float x0, float y0, float x1, float y1, float w, uint16_t c) {
  float dx = x1 - x0, dy = y1 - y0, L = sqrtf(dx * dx + dy * dy);
  float r = w / 2;
  if (L > 0.01f && w > 1.5f) {
    float nx = -dy / L * r, ny = dx / L * r;
    float xs[4] = {x0 + nx, x1 + nx, x1 - nx, x0 - nx}, ys[4] = {y0 + ny, y1 + ny, y1 - ny, y0 - ny};
    fillPolyF(xs, ys, 4, c);
  } else cv->drawLine(lroundf(x0), lroundf(y0), lroundf(x1), lroundf(y1), c);
  if (w > 2.5f) { cv->fillCircle(lroundf(x0), lroundf(y0), (int)r, c); cv->fillCircle(lroundf(x1), lroundf(y1), (int)r, c); }
}

// Filled ellipse (optionally rotated, angle in radians)
void fillEll(float cx, float cy, float rx, float ry, float ang, uint16_t c) {
  float R = std::max(rx, ry), ca = cosf(ang), sa = sinf(ang);
  int x0 = std::max(0, (int)(cx - R - 1)), x1 = std::min(W - 1, (int)(cx + R + 1));
  int y0 = std::max(0, (int)(cy - R - 1)), y1 = std::min(H - 1, (int)(cy + R + 1));
  for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
    float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
    float u = (dx * ca + dy * sa) / rx, v = (-dx * sa + dy * ca) / ry;
    if (u * u + v * v <= 1.0f) cv->drawPixel(x, y, c);
  }
}

// Polygon defined in a 0..100 box, centered on (50,50), scaled (s = box size in px)
void polyBox(const int8_t* p, int n, float cx, float cy, float s, bool mirror, uint16_t c) {
  float xs[64], ys[64];
  n = std::min(n, 64);
  for (int i = 0; i < n; i++) {
    float x = (p[2 * i] - 50) / 100.0f, y = (p[2 * i + 1] - 50) / 100.0f;
    xs[i] = cx + (mirror ? -x : x) * s; ys[i] = cy + y * s;
  }
  fillPolyF(xs, ys, n, c);
}

// Fleur-de-lis (built from curves; s px box)
static const uint8_t FDL_N[] = {22,41,41,4,22,21,21};
static const int8_t FDL_P[] = {50,0,54,5,58,10,61,16,62,22,64,28,64,35,63,41,62,48,59,54,56,60,44,60,41,54,38,48,37,41,36,35,36,28,38,22,39,16,42,10,46,5,50,0,43,60,42,52,40,45,38,38,36,32,33,27,30,22,26,19,23,16,19,15,15,15,12,16,9,18,6,20,4,24,3,28,2,32,2,36,2,41,3,47,5,52,6,48,7,45,8,42,9,39,11,37,13,35,15,34,17,33,19,32,22,33,24,34,26,36,28,39,30,41,31,44,33,48,34,51,35,55,36,58,37,62,63,62,64,58,65,55,66,51,67,48,69,44,70,41,72,39,74,36,76,34,78,33,81,32,83,33,85,34,87,35,89,37,91,39,92,42,93,45,94,48,95,52,97,47,98,41,98,36,98,32,97,28,96,24,94,20,91,18,88,16,85,15,81,15,77,16,74,19,70,22,67,27,64,32,62,38,60,45,58,52,57,60,28,58,72,58,72,69,28,69,44,69,56,69,56,72,56,75,56,79,56,82,55,85,55,88,54,91,53,93,51,96,50,99,49,96,47,93,46,91,45,88,45,85,44,82,44,79,44,75,44,72,44,69,45,70,41,70,37,71,34,72,30,73,27,75,24,77,21,80,18,83,15,86,13,90,16,88,19,87,23,86,26,85,29,84,32,84,35,83,39,83,42,83,45,83,55,83,58,83,61,83,65,83,68,84,71,84,74,85,77,86,81,87,84,88,87,90,85,86,82,83,79,80,76,77,73,75,70,73,66,72,63,71,59,70,55,70};
void fleurDeLys(float cx, float cy, float s, uint16_t c) {
  const int8_t* p = FDL_P;
  for (uint8_t n : FDL_N) { polyBox(p, n, cx, cy, s, false, c); p += 2 * n; }
}

// 5-pointed star
void star5(float cx, float cy, float R, uint16_t c) {
  float xs[10], ys[10];
  for (int i = 0; i < 10; i++) {
    float a = -PI / 2 + i * PI / 5, r = (i & 1) ? R * 0.42f : R;
    xs[i] = cx + cosf(a) * r; ys[i] = cy + sinf(a) * r;
  }
  fillPolyF(xs, ys, 10, c);
}

// Heart (s = approximate width)
void heart(float cx, float cy, float s, uint16_t c) {
  float xs[48], ys[48];
  for (int i = 0; i < 48; i++) {
    float t = i * 2 * PI / 48, st = sinf(t);
    xs[i] = cx + 16 * st * st * st * s / 34;
    ys[i] = cy - (13 * cosf(t) - 5 * cosf(2 * t) - 2 * cosf(3 * t) - cosf(4 * t)) * s / 34;
  }
  fillPolyF(xs, ys, 48, c);
}
void heartOutline(float cx, float cy, float s, float w) { heart(cx, cy, s, 1); heart(cx, cy + w * 0.15f, s - 2.2f * w, 0); }

// 6-armed snowflake with branches
void flake(float cx, float cy, float r, float w, uint16_t c) {
  for (int i = 0; i < 6; i++) {
    float a = i * PI / 3, ca = cosf(a), sa = sinf(a);
    thick(cx, cy, cx + ca * r, cy + sa * r, w, c);
    for (float f : {0.45f, 0.72f}) {
      float bx = cx + ca * r * f, by = cy + sa * r * f, L = r * (f < 0.5f ? 0.32f : 0.22f);
      for (int sgn = -1; sgn <= 1; sgn += 2) {
        float b = a + sgn * PI / 4;
        thick(bx, by, bx + cosf(b) * L, by + sinf(b) * L, std::max(1.0f, w * 0.8f), c);
      }
    }
  }
}

// Fixed pseudo-random generator: the decoration does not "jump" from one refresh to the next
static uint32_t decoSeed = 1;
float drnd() { decoSeed = decoSeed * 1664525u + 1013904223u; return (decoSeed >> 8) / 16777216.0f; }

// Areas reserved for text (the decoration avoids them)
struct DRect { int x0, y0, x1, y1; };
static std::vector<DRect> decoKeep;
bool decoFree(float x, float y, float r) {
  for (auto& k : decoKeep) if (x + r > k.x0 && x - r < k.x1 && y + r > k.y0 && y - r < k.y1) return false;
  return true;
}
void snowDots(int n, float rmin, float rmax) {
  for (int i = 0; i < n; i++) {
    float x = drnd() * W, y = drnd() * H, r = rmin + drnd() * (rmax - rmin);
    if (decoFree(x, y, r + 4)) cv->fillCircle(x, y, (int)r, 1);
  }
}

// ---------- Decoration elements ----------
void xmasTree(float cx, float base, float h) {
  float tw = h * 0.12f;
  cv->fillRect(cx - tw / 2, base - h * 0.12f, tw, h * 0.12f, 1);
  const float tiers[3][3] = {{0.10f, 0.42f, 0.50f}, {0.26f, 0.66f, 0.74f}, {0.44f, 0.90f, 1.00f}};   // top, bottom, width
  for (auto& t : tiers) {
    float top = base - h + t[0] * h, bot = base - h + t[1] * h, hw = t[2] * h / 2;
    float xs[5] = {cx, cx + hw, cx + hw * 0.5f, cx - hw * 0.5f, cx - hw}, ys[5] = {top, bot, bot - h * 0.03f, bot - h * 0.03f, bot};
    fillPolyF(xs, ys, 5, 1);
  }
  // garlands (white dots) and baubles
  for (auto& t : tiers) {
    float top = base - h + t[0] * h, bot = base - h + t[1] * h, hw = t[2] * h / 2;
    float yA = top + (bot - top) * 0.55f;
    for (float f = 0.0f; f <= 1.0f; f += 0.09f) {
      float y = yA + (bot - yA) * 0.75f * f, half = hw * (y - top) / (bot - top);
      float x = cx - half * 0.9f + 1.8f * half * 0.9f * f;
      cv->fillCircle(x, y, std::max(1, (int)(h * 0.012f)), 0);
    }
    cv->fillCircle(cx + hw * 0.35f, bot - h * 0.06f, std::max(2, (int)(h * 0.025f)), 0);
    cv->fillCircle(cx - hw * 0.45f, top + (bot - top) * 0.45f, std::max(2, (int)(h * 0.022f)), 0);
  }
  star5(cx, base - h + h * 0.06f, h * 0.075f, 1);
}

void pumpkin(float cx, float cy, float r, bool face) {
  fillEll(cx - r * 0.42f, cy, r * 0.62f, r * 0.8f, 0, 1);
  fillEll(cx + r * 0.42f, cy, r * 0.62f, r * 0.8f, 0, 1);
  fillEll(cx, cy, r * 0.52f + 2.5f, r * 0.84f + 2.5f, 0, 0);        // grooves
  fillEll(cx, cy, r * 0.52f, r * 0.84f, 0, 1);
  thick(cx, cy - r * 0.8f, cx + r * 0.12f, cy - r * 1.05f, r * 0.16f, 1);   // stem
  thick(cx + r * 0.12f, cy - r * 1.05f, cx + r * 0.3f, cy - r * 1.1f, r * 0.12f, 1);
  if (!face) return;
  float e = r * 0.2f;
  float ex[3] = {cx - r * 0.5f, cx - r * 0.5f + e * 2, cx - r * 0.5f + e}, ey[3] = {cy - r * 0.08f, cy - r * 0.08f, cy - r * 0.38f};
  fillPolyF(ex, ey, 3, 0);
  for (int i = 0; i < 3; i++) ex[i] = 2 * cx - ex[i];
  fillPolyF(ex, ey, 3, 0);
  float nx[3] = {cx - e * 0.5f, cx + e * 0.5f, cx}, ny[3] = {cy + r * 0.12f, cy + r * 0.12f, cy - r * 0.04f};
  fillPolyF(nx, ny, 3, 0);
  float mx[12], my[12];                                               // zigzag mouth
  const float mxf[12] = {-0.62f, -0.4f, -0.3f, -0.18f, 0.0f, 0.18f, 0.3f, 0.4f, 0.62f, 0.3f, 0.0f, -0.3f};
  const float myf[12] = {0.25f, 0.33f, 0.24f, 0.34f, 0.25f, 0.34f, 0.24f, 0.33f, 0.25f, 0.55f, 0.6f, 0.55f};
  for (int i = 0; i < 12; i++) { mx[i] = cx + mxf[i] * r; my[i] = cy + myf[i] * r; }
  fillPolyF(mx, my, 12, 0);
}

static const int8_t BAT_P[] = {50,40, 52,34, 54,40, 58,41, 66,34, 78,30, 92,32, 100,40, 92,44, 86,50, 80,46, 74,54, 66,50, 58,58, 50,62,
                               42,58, 34,50, 26,54, 20,46, 14,50, 8,44, 0,40, 8,32, 22,30, 34,34, 42,41, 46,40, 48,34};
void bat(float cx, float cy, float s) { polyBox(BAT_P, sizeof(BAT_P) / 2, cx, cy, s, false, 1); }

void ghost(float cx, float cy, float s) {
  for (int pass = 0; pass < 2; pass++) {                             // black outline, then white body
    float g = pass ? 0 : 3; uint16_t c = pass ? 0 : 1;
    cv->fillCircle(cx, cy - s * 0.2f, s * 0.42f + g, c);
    cv->fillRect(cx - s * 0.42f - g, cy - s * 0.2f, s * 0.84f + 2 * g, s * 0.62f + g, c);
    for (int k = 0; k < 3; k++) cv->fillCircle(cx - s * 0.28f + k * s * 0.28f, cy + s * 0.42f, s * 0.14f + g, c);
  }
  fillEll(cx - s * 0.14f, cy - s * 0.24f, s * 0.06f, s * 0.1f, 0, 1);
  fillEll(cx + s * 0.14f, cy - s * 0.24f, s * 0.06f, s * 0.1f, 0, 1);
  fillEll(cx, cy, s * 0.08f, s * 0.11f, 0, 1);
}

void spiderWeb(float r) {   // in the top-left corner
  const int N = 7;
  for (int i = 0; i < N; i++) { float a = i * (PI / 2) / (N - 1); thick(0, 0, cosf(a) * r, sinf(a) * r, 2, 1); }
  for (float f = 0.25f; f <= 1.0f; f += 0.25f) {
    for (int i = 0; i < N - 1; i++) {
      float a0 = i * (PI / 2) / (N - 1), a1 = (i + 1) * (PI / 2) / (N - 1), rr = r * f;
      float x0 = cosf(a0) * rr, y0 = sinf(a0) * rr, x1 = cosf(a1) * rr, y1 = sinf(a1) * rr;
      float mx = (x0 + x1) / 2 * 0.95f, my = (y0 + y1) / 2 * 0.95f;   // thread sagging toward the center
      thick(x0, y0, mx, my, 1.5f, 1); thick(mx, my, x1, y1, 1.5f, 1);
    }
  }
}
void spider(float x, float y, float s) {
  cv->drawFastVLine(x, 0, y, 1);
  fillEll(x, y + s * 0.5f, s * 0.42f, s * 0.55f, 0, 1);
  cv->fillCircle(x, y - s * 0.1f, s * 0.28f, 1);
  for (int k = 0; k < 4; k++) for (int sg = -1; sg <= 1; sg += 2) {
    float yy = y + s * (0.1f + k * 0.22f);
    thick(x, yy, x + sg * s * 0.9f, yy - s * 0.35f + k * s * 0.12f, 2, 1);
    thick(x + sg * s * 0.9f, yy - s * 0.35f + k * s * 0.12f, x + sg * s * 1.15f, yy + s * 0.25f + k * s * 0.1f, 2, 1);
  }
}

// Patterned Easter egg (pat 0..3), tilted by ang
void egg(float cx, float cy, float rx, float ry, float ang, int pat) {
  float R = std::max(rx, ry) * 1.25f, ca = cosf(ang), sa = sinf(ang);
  for (int y = std::max(0, (int)(cy - R)); y <= std::min(H - 1, (int)(cy + R)); y++)
    for (int x = std::max(0, (int)(cx - R)); x <= std::min(W - 1, (int)(cx + R)); x++) {
      float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      float u = dx * ca + dy * sa, v = (-dx * sa + dy * ca) / ry;
      float rr = rx * (1 + 0.16f * v);                               // wider at the bottom
      float d = v * v + (u / rr) * (u / rr);
      if (d > 1) continue;
      float uu = u / rx;
      bool b;
      if (d > 0.82f) b = true;                                        // outline
      else if (pat == 0) { float z = fabsf(fmodf(uu * 3 + 10, 1.0f) - 0.5f) * 0.3f; b = fabsf(v - 0.05f - z) < 0.09f || fabsf(v + 0.45f) < 0.05f || fabsf(v - 0.5f) < 0.05f; }
      else if (pat == 1) b = fmodf(v + 2, 0.36f) < 0.13f;
      else if (pat == 2) { float gx = fmodf(uu * 3.2f + 10, 1.0f) - 0.5f, gy = fmodf(v * 3.2f + 10 + (int)(uu * 3.2f + 10) * 0.5f, 1.0f) - 0.5f; b = gx * gx + gy * gy < 0.06f; }
      else { float z = fabsf(fmodf(uu * 2.5f + 10, 1.0f) - 0.5f) * 0.35f; b = !(fabsf(v - z + 0.08f) < 0.1f); }
      if (b) cv->drawPixel(x, y, 1);
    }
}

void bunny(float cx, float cy, float s) {    // sitting bunny, facing left
  fillEll(cx, cy, s * 0.55f, s * 0.45f, 0, 1);
  cv->fillCircle(cx - s * 0.42f, cy - s * 0.42f, s * 0.27f, 1);
  fillEll(cx - s * 0.5f, cy - s * 0.95f, s * 0.09f, s * 0.36f, -0.25f, 1);
  fillEll(cx - s * 0.28f, cy - s * 0.92f, s * 0.09f, s * 0.36f, 0.3f, 1);
  fillEll(cx - s * 0.18f, cy + s * 0.36f, s * 0.3f, s * 0.11f, 0, 1);    // paw
  cv->fillCircle(cx + s * 0.58f, cy + s * 0.05f, s * 0.15f, 1);          // tail: white circle with outline
  cv->fillCircle(cx + s * 0.58f, cy + s * 0.05f, s * 0.15f - 3, 0);
  cv->fillCircle(cx - s * 0.5f, cy - s * 0.46f, std::max(2.0f, s * 0.04f), 0);   // eye
}

void grass(int x0, int x1, int base, int hmin, int hmax) {
  for (int x = x0; x < x1; x += 5) {
    float h = hmin + drnd() * (hmax - hmin), lean = (drnd() - 0.5f) * 10;
    if (!decoFree(x, base - h / 2, h / 2)) continue;
    float xs[3] = {(float)x - 3, (float)x + 3, x + lean}, ys[3] = {(float)base, (float)base, base - h};
    fillPolyF(xs, ys, 3, 1);
  }
}

void snowman(float cx, float base, float s) {
  float r1 = s * 0.25f, r2 = s * 0.18f, r3 = s * 0.13f;
  float y1 = base - r1, y2 = y1 - r1 - r2 + s * 0.03f, y3 = y2 - r2 - r3 + s * 0.02f;
  thick(cx - r2 * 0.8f, y2 - r2 * 0.2f, cx - r2 * 2.2f, y2 - r2 * 1.0f, 4, 1);    // arms
  thick(cx - r2 * 1.8f, y2 - r2 * 0.75f, cx - r2 * 2.1f, y2 - r2 * 1.35f, 3, 1);
  thick(cx + r2 * 0.8f, y2 - r2 * 0.2f, cx + r2 * 2.2f, y2 - r2 * 0.9f, 4, 1);
  thick(cx + r2 * 1.85f, y2 - r2 * 0.7f, cx + r2 * 2.25f, y2 - r2 * 1.3f, 3, 1);
  for (int pass = 0; pass < 2; pass++) {
    float g = pass ? 0 : 4; uint16_t c = pass ? 0 : 1;
    cv->fillCircle(cx, y1, r1 + g, c); cv->fillCircle(cx, y2, r2 + g, c); cv->fillCircle(cx, y3, r3 + g, c);
  }
  cv->fillRect(cx - r3 * 1.25f, y3 - r3 * 0.85f, r3 * 2.5f, r3 * 0.25f, 1);       // hat
  cv->fillRect(cx - r3 * 0.8f, y3 - r3 * 1.9f, r3 * 1.6f, r3 * 1.1f, 1);
  cv->fillCircle(cx - r3 * 0.38f, y3 - r3 * 0.15f, std::max(2.0f, r3 * 0.12f), 1);
  cv->fillCircle(cx + r3 * 0.38f, y3 - r3 * 0.15f, std::max(2.0f, r3 * 0.12f), 1);
  float nx[3] = {cx, cx, cx - r3 * 1.1f}, ny[3] = {y3 + r3 * 0.05f, y3 + r3 * 0.3f, y3 + r3 * 0.25f};
  fillPolyF(nx, ny, 3, 1);                                                      // carrot
  cv->fillRect(cx - r2 * 0.95f, y2 - r2 * 0.95f, r2 * 1.9f, r2 * 0.28f, 1);       // scarf
  cv->fillRect(cx + r2 * 0.3f, y2 - r2 * 0.75f, r2 * 0.3f, r2 * 0.75f, 1);
  for (int k = 0; k < 3; k++) cv->fillCircle(cx, y2 - r2 * 0.1f + k * r2 * 0.4f, std::max(2.0f, r2 * 0.09f), 1);
}

void mountain(float cx, float base, float w, float h) {
  float xs[3] = {cx - w / 2, cx + w / 2, cx}, ys[3] = {base, base, base - h};
  fillPolyF(xs, ys, 3, 1);
  float k = 0.32f;                                                                 // jagged snow cap
  float sx[7] = {cx, cx + w / 2 * k, cx + w / 2 * k * 0.55f, cx + w / 2 * k * 0.15f, cx - w / 2 * k * 0.3f, cx - w / 2 * k * 0.6f, cx - w / 2 * k};
  float sy[7] = {base - h, base - h + h * k, base - h + h * k * 0.8f, base - h + h * k * 1.05f, base - h + h * k * 0.82f, base - h + h * k * 1.0f, base - h + h * k};
  fillPolyF(sx, sy, 7, 0);
}

void sun(float cx, float cy, float r, int rays) {
  cv->fillCircle(cx, cy, r, 1);
  for (int i = 0; i < rays; i++) {
    float a = i * 2 * PI / rays;
    thick(cx + cosf(a) * r * 1.3f, cy + sinf(a) * r * 1.3f, cx + cosf(a) * r * 1.75f, cy + sinf(a) * r * 1.75f, std::max(3.0f, r * 0.12f), 1);
  }
}

// Quebec flag: field (blue -> black), white cross, 4 white fleurs-de-lis
void flagQc(float x, float y, float w) {
  float h = w * 2 / 3, t = h * 0.2f;
  cv->fillRect(x, y, w, h, 1);
  cv->fillRect(x + w / 2 - t / 2, y, t, h, 0);
  cv->fillRect(x, y + h / 2 - t / 2, w, t, 0);
  float qw = (w - t) / 2, qh = (h - t) / 2, s = std::min(qw, qh) * 0.78f;
  for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++)
    fleurDeLys(x + qw / 2 + i * (qw + t), y + qh / 2 + j * (qh + t) + s * 0.02f, s, 0);
}

void palm(float bx, float base, float h) {
  float tx = bx + h * 0.3f, ty = base - h;
  for (int i = 0; i < 9; i++) {                                                     // curved trunk in segments
    float f0 = i / 9.0f, f1 = (i + 1) / 9.0f;
    float x0 = bx + (tx - bx) * f0 * f0, y0 = base - h * f0, x1 = bx + (tx - bx) * f1 * f1, y1 = base - h * f1;
    thick(x0, y0, x1, y1 + 2, h * (0.085f - 0.03f * f0), 1);
    thick(x1 - h * 0.04f, y1 + 2, x1 + h * 0.04f, y1 + 2, 1.5f, 0);
  }
  const float ang[7] = {-2.9f, -2.4f, -1.9f, -1.25f, -0.7f, -0.2f, 0.25f};
  for (float a : ang) {                                                             // crescent-shaped fronds
    float L = h * 0.62f, xs[24], ys[24];
    for (int i = 0; i < 12; i++) {
      float f = i / 11.0f, droop = f * f * L * 0.45f, w = sinf(f * PI) * h * 0.07f;
      float px = tx + cosf(a) * L * f, py = ty + sinf(a) * L * f + droop;
      float nx = -sinf(a), ny = cosf(a);
      xs[i] = px + nx * w; ys[i] = py + ny * w;
      xs[23 - i] = px - nx * w * 0.4f; ys[23 - i] = py - ny * w * 0.4f;
    }
    fillPolyF(xs, ys, 24, 1);
  }
  for (int k = 0; k < 3; k++) cv->fillCircle(tx - h * 0.04f + k * h * 0.045f, ty + h * 0.05f + (k == 1) * h * 0.03f, h * 0.032f, 1);
}

void waves(int y, int amp, int period, int w) {
  for (int x = 0; x < W; x += 2) {
    float a = y + sinf(x * 2 * PI / period) * amp, b = y + sinf((x + 2) * 2 * PI / period) * amp;
    if (decoFree(x, a, w + 2)) thick(x, a, x + 2, b, w, 1);
  }
}

void sailboat(float cx, float base, float s) {
  float hx[4] = {cx - s * 0.5f, cx + s * 0.5f, cx + s * 0.36f, cx - s * 0.38f}, hy[4] = {base - s * 0.18f, base - s * 0.18f, base, base};
  fillPolyF(hx, hy, 4, 1);
  thick(cx, base - s * 0.18f, cx, base - s * 1.1f, 3, 1);
  float ax[3] = {cx + 4, cx + 4, cx + s * 0.45f}, ay[3] = {base - s * 1.05f, base - s * 0.26f, base - s * 0.26f};
  fillPolyF(ax, ay, 3, 1);
  float bx[3] = {cx - 4, cx - 4, cx - s * 0.36f}, by[3] = {base - s * 0.9f, base - s * 0.26f, base - s * 0.26f};
  fillPolyF(bx, by, 3, 1);
  bx[0] += -5; by[0] += 14; bx[1] += -5; by[1] -= 6; bx[2] += 12; by[2] -= 6;
  fillPolyF(bx, by, 3, 0);                                                          // front sail as an outline
}

void gull(float cx, float cy, float s) {
  for (int sg = -1; sg <= 1; sg += 2) {
    float px = cx, py = cy;
    for (int i = 1; i <= 8; i++) {
      float f = i / 8.0f, x = cx + sg * s * f, y = cy - sinf(f * PI) * s * 0.35f;
      thick(px, py, x, y, 3, 1); px = x; py = y;
    }
  }
}

void arrow(float x0, float y0, float x1, float y1) {
  thick(x0, y0, x1, y1, 4, 1);
  float a = atan2f(y1 - y0, x1 - x0), L = 22;
  float xs[3] = {x1 + cosf(a) * 8, x1 - cosf(a - 0.45f) * L, x1 - cosf(a + 0.45f) * L};
  float ys[3] = {y1 + sinf(a) * 8, y1 - sinf(a - 0.45f) * L, y1 - sinf(a + 0.45f) * L};
  fillPolyF(xs, ys, 3, 1);
  for (int k = 0; k < 3; k++) {
    float fx = x0 + cosf(a) * k * 9, fy = y0 + sinf(a) * k * 9;
    thick(fx, fy, fx - cosf(a - 0.7f) * 16, fy - sinf(a - 0.7f) * 16, 3, 1);
    thick(fx, fy, fx - cosf(a + 0.7f) * 16, fy - sinf(a + 0.7f) * 16, 3, 1);
  }
}

// ---------- Full decorations ----------
void decoNoel() {
  snowDots(170, 1.5f, 4.0f);
  flake(92, 92, 52, 5, 1); flake(712, 84, 64, 6, 1); flake(612, 40, 20, 3, 1); flake(200, 40, 16, 3, 1);
  for (int x = 0; x < W; x += 3) { float y = 466 - sinf(x * PI / W) * 8; if (decoFree(x, y, 3)) thick(x, y, x + 3, y, 2.5f, 1); }
  xmasTree(70, 470, 210); xmasTree(170, 472, 140); xmasTree(722, 470, 200);
}
void decoHalloween() {
  spiderWeb(170); spider(150, 120, 22);
  cv->fillCircle(705, 90, 58, 1); cv->fillCircle(730, 72, 52, 0);
  bat(640, 70, 90); bat(745, 190, 70); bat(250, 50, 55);
  pumpkin(85, 412, 62, true); pumpkin(178, 438, 38, false);
  ghost(612, 400, 92); pumpkin(725, 418, 56, true);
}
void decoValentin() {
  heart(110, 120, 150, 1); arrow(20, 205, 205, 40);
  heartOutline(700, 95, 110, 7); if (decoFree(615, 55, 22)) heart(615, 55, 40, 1);
  heart(75, 400, 90, 1); heartOutline(170, 430, 64, 6); heart(720, 405, 120, 1); heartOutline(615, 440, 52, 5);
  for (int i = 0; i < 24; i++) {
    float x = drnd() * W, y = drnd() * H, s = 16 + drnd() * 14;
    if (decoFree(x, y, s)) { if (i & 1) heart(x, y, s, 1); else heartOutline(x, y, s + 4, 3); }
  }
}
void decoPaques() {
  grass(0, W, 480, 14, 34);
  egg(70, 415, 40, 52, -0.25f, 0); egg(160, 432, 32, 42, 0.3f, 1); egg(240, 452, 22, 28, -0.1f, 2);
  egg(95, 95, 42, 54, 0.35f, 3); egg(710, 90, 36, 47, -0.3f, 2); egg(620, 52, 20, 26, 0.2f, 0);
  bunny(700, 405, 120);
}
void decoRelache() {
  sun(90, 85, 34, 12);
  flake(668, 58, 32, 4, 1); flake(762, 40, 20, 3, 1); flake(772, 132, 14, 3, 1);
  snowDots(60, 1.5f, 3.0f);
  mountain(95, 480, 260, 200); mountain(200, 480, 180, 120);
  snowman(705, 474, 260);
}
void decoStJean() {
  // bunting at the top
  for (int x = 10; x < W; x += 46) {
    float y = 8 + sinf(x * PI / W) * 14, xs[3] = {(float)x, x + 40.0f, x + 20.0f}, ys[3] = {y, y, y + 34};
    if (!decoFree(x + 20, y + 17, 18)) continue;
    fillPolyF(xs, ys, 3, 1);
    if ((x / 46) & 1) { float ix[3] = {x + 6.0f, x + 34.0f, x + 20.0f}, iy[3] = {y + 4, y + 4, y + 26}; fillPolyF(ix, iy, 3, 0); }
  }
  fleurDeLys(95, 150, 120, 1); fleurDeLys(705, 150, 120, 1);
  thick(40, 470, 40, 280, 6, 1); cv->fillCircle(40, 276, 7, 1); flagQc(43, 284, 140);
  thick(760, 470, 760, 280, 6, 1); cv->fillCircle(760, 276, 7, 1); flagQc(617, 284, 140);
}
void decoVacances() {
  sun(700, 88, 42, 14);
  for (auto& g : {DRect{100, 60, 34, 0}, DRect{175, 95, 24, 0}, DRect{620, 170, 20, 0}, DRect{560, 60, 18, 0}}) if (decoFree(g.x0, g.y0, g.x1)) gull(g.x0, g.y0, g.x1);
  cv->fillCircle(100, 560, 150, 1);                                             // island
  palm(60, 432, 200);
  waves(450, 6, 70, 4); waves(468, 5, 56, 3);
  sailboat(690, 436, 110);
}

// Party: balloons with strings, party hats, confetti and stars
void balloon(float cx, float cy, float r, bool solid, float sx, float sy) {
  float ky = cy + r * 1.18f, px = cx, py = ky + 6;
  for (int i = 1; i <= 28; i++) {                                    // wavy string down to (sx, sy)
    float t = i / 28.0f, x = cx + (sx - cx) * t + sinf(t * 3 * PI) * 8 * (1 - t), y = ky + 6 + (sy - ky - 6) * t;
    thick(px, py, x, y, 1.8f, 1); px = x; py = y;
  }
  fillEll(cx, cy, r, r * 1.18f, 0, 1);
  if (!solid) fillEll(cx, cy, r - 5, r * 1.18f - 5, 0, 0);
  float xs[3] = {cx - 7, cx + 7, cx}, ys[3] = {ky + 9, ky + 9, ky - 3}; fillPolyF(xs, ys, 3, 1);   // knot
  fillEll(cx - r * 0.4f, cy - r * 0.45f, r * 0.12f, r * 0.26f, 0.45f, solid ? 0 : 1);              // shine
}
void partyHat(float cx, float base, float h, float w, float tilt) {
  float ca = cosf(tilt), sa = sinf(tilt);
  auto P = [&](float x, float y, float& ox, float& oy) { ox = cx + x * ca - y * sa; oy = base + x * sa + y * ca; };
  float xs[3], ys[3]; P(-w / 2, 0, xs[0], ys[0]); P(w / 2, 0, xs[1], ys[1]); P(0, -h, xs[2], ys[2]);
  fillPolyF(xs, ys, 3, 1);
  for (int k = 1; k <= 3; k++) {                                     // white stripes across the cone
    float f = k / 4.0f, hw = w / 2 * (1 - f), y = -h * f, b = 4.5f;
    float qx[4], qy[4]; P(-hw - 1, y + b, qx[0], qy[0]); P(hw + 1, y + b, qx[1], qy[1]); P(hw * 0.92f + 1, y - b, qx[2], qy[2]); P(-hw * 0.92f - 1, y - b, qx[3], qy[3]);
    fillPolyF(qx, qy, 4, 0);
  }
  float tx, ty; P(0, -h - 8, tx, ty); star5(tx, ty, 14, 1);      // star on top
  float bx, by; P(0, 0, bx, by); fillEll(bx, by, w / 2 + 6, 7, tilt, 1);
}
void decoFete() {
  // confetti everywhere around the text
  for (int i = 0; i < 140; i++) {
    float x = drnd() * W, y = drnd() * H, s = 7 + drnd() * 7, a = drnd() * PI;
    if (!decoFree(x, y, s + 6)) continue;
    float c = cosf(a), n = sinf(a);
    switch (i % 4) {
      case 0: { float hx = s / 2, hy = s * 0.22f, xs[4] = {x - hx * c + hy * n, x + hx * c + hy * n, x + hx * c - hy * n, x - hx * c - hy * n},
                ys[4] = {y - hx * n - hy * c, y + hx * n - hy * c, y + hx * n + hy * c, y - hx * n + hy * c}; fillPolyF(xs, ys, 4, 1); break; }
      case 1: cv->fillCircle(x, y, (int)(s * 0.32f), 1); break;
      case 2: { float xs[3] = {x + c * s * 0.5f, x - c * s * 0.3f - n * s * 0.4f, x - c * s * 0.3f + n * s * 0.4f},
                ys[3] = {y + n * s * 0.5f, y - n * s * 0.3f + c * s * 0.4f, y - n * s * 0.3f - c * s * 0.4f}; fillPolyF(xs, ys, 3, 1); break; }
      default: { float px = x - c * s, py = y - n * s;                 // little curly streamer
                 for (int k = 1; k <= 8; k++) { float t = k / 8.0f, qx = x - c * s + c * 2 * s * t - n * sinf(t * 2 * PI) * 4, qy = y - n * s + n * 2 * s * t + c * sinf(t * 2 * PI) * 4;
                   thick(px, py, qx, qy, 2.2f, 1); px = qx; py = qy; } }
    }
  }
  // balloons: left and right bunches
  balloon(68, 118, 42, true, 112, 470);  balloon(132, 62, 28, false, 116, 470); balloon(52, 262, 30, false, 108, 470);
  balloon(732, 112, 40, false, 688, 470); balloon(668, 62, 28, true, 684, 470); balloon(750, 250, 32, true, 692, 470);
  for (int sx : {112, 688}) { float xs[4] = {sx - 9.0f, sx + 9.0f, sx + 4.0f, sx - 4.0f}, ys[4] = {462, 462, 476, 476}; fillPolyF(xs, ys, 4, 1); }
  partyHat(210, 470, 110, 74, -0.18f);
  partyHat(585, 470, 90, 60, 0.2f);
  for (auto& g : {DRect{30, 380, 16, 0}, DRect{770, 380, 18, 0}, DRect{250, 40, 12, 0}, DRect{560, 30, 14, 0}}) if (decoFree(g.x0, g.y0, g.x1)) star5(g.x0, g.y0, g.x1, 1);
}

// ---------- Holidays ----------
static const char* const FETE_ID[]   = {"halloween", "noel", "stvalentin", "paques", "relache", "stjean", "vacances"};
static const char* const FETE_NOM[]  = {"Halloween", "Noël", "Saint-Valentin", "Pâques", "Relâche scolaire", "St-Jean-Baptiste", "Vacances"};
static const char* const FETE_BON[]  = {"Joyeuse Halloween !", "Joyeux Noël !", "Joyeuse Saint-Valentin !", "Joyeuses Pâques !", "Bonne relâche !", "Bonne Saint-Jean !", "Bonnes vacances !"};
static const char* const FETE_NAME[] = {"Halloween", "Christmas", "Valentine's Day", "Easter", "March Break", "St-Jean-Baptiste Day", "Vacation"};
static const char* const FETE_WISH[] = {"Happy Halloween!", "Merry Christmas!", "Happy Valentine's Day!", "Happy Easter!", "Happy March Break!", "Happy St-Jean!", "Enjoy your vacation!"};
const char* feteName(int i) { return EN ? FETE_NAME[i] : FETE_NOM[i]; }
const char* feteWish(int i) { return EN ? FETE_WISH[i] : FETE_BON[i]; }
int feteIndex(const String& id) {
  for (int i = 0; i < 7; i++) if (id == FETE_ID[i]) return i;
  return -1;
}
// Decoration index: the 7 holidays, 7 = party ("fete"), -1 = none
int decorIndex(const String& id) { return id == "fete" ? 7 : feteIndex(id); }
// Holiday added in the web page: config "fetes" = [{id, name, date YYYY-MM-DD, yearly, decor}], slide fete = "c:<id>"
JsonObject customFete(const String& fid) {
  if (fid.startsWith("c:"))
    for (JsonObject f : cfg["fetes"].as<JsonArray>()) if (fid.substring(2) == (const char*)(f["id"] | "")) return f;
  return JsonObject();
}
void easterDate(int y, int& m, int& d) {   // Meeus/Jones/Butcher algorithm
  int a = y % 19, b = y / 100, c = y % 100, dd = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
  int h = (19 * a + b - dd - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7;
  int mm = (a + 11 * h + 22 * l) / 451;
  m = (h + l - 7 * mm + 114) / 31; d = ((h + l - 7 * mm + 114) % 31) + 1;
}
// Automatic date of a holiday for a year (false = no automatic date: vacation)
bool feteDate(int idx, int y, int& m, int& d) {
  switch (idx) {
    case 0: m = 10; d = 31; return true;
    case 1: m = 12; d = 25; return true;
    case 2: m = 2;  d = 14; return true;
    case 3: easterDate(y, m, d); return true;
    case 4: m = 3; d = 1 + (8 - weekdayOf(y, 3, 1)) % 7; return true;   // 1st Monday of March (can be changed)
    case 5: m = 6;  d = 24; return true;
  }
  return false;
}

// Uppercase (ASCII + Latin-1 accented letters in UTF-8)
String upperFr(const String& s) {
  String o; o.reserve(s.length());
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = s[i];
    if (c == 0xC3 && i + 1 < s.length()) {
      uint8_t n = s[i + 1];
      if (n >= 0xA0 && n <= 0xBE && n != 0xB7) n -= 0x20;
      o += (char)c; o += (char)n; i++;
    } else o += (char)toupper(c);
  }
  return o;
}
// Letter-spaced text (letter by letter, UTF-8)
int spacedW(const String& s, int sp) {
  int w = 0, n = 0;
  for (size_t i = 0; i < s.length();) {
    size_t l = ((uint8_t)s[i] >= 0xC0) ? 2 : 1;
    w += TW(s.substring(i, i + l)); n++; i += l;
  }
  return w + std::max(0, n - 1) * sp;
}
void spacedC(int cx, int y, const String& s, int sp) {
  int x = cx - spacedW(s, sp) / 2;
  for (size_t i = 0; i < s.length();) {
    size_t l = ((uint8_t)s[i] >= 0xC0) ? 2 : 1;
    String ch = s.substring(i, i + l);
    T(x, y, ch); x += TW(ch) + sp; i += l;
  }
}

// Enlarged digits (k > 1): crisp render, then bilinear enlargement with threshold (smooth edges)
void bigNumber(const String& s, float k, int cx, int base) { bigText(s, u8g2_font_logisoso92_tn, k, cx, base, false); }
// Enlarged text (k > 1): centered on cx, or left-aligned at cx if left
void bigText(const String& s, const uint8_t* font, float k, int cx, int base, bool left) {
  SF0(font);
  if (k < 1.05f) { if (left) T(cx, base, s); else TC(cx, base, s); return; }
  // margin above (capital accents) and below (descenders: p, g, q)
  int asc = u8g2.getFontAscent(), top = asc / 3 + 3, w = TW(s) + 6, h = top + asc - u8g2.getFontDescent() + 3;
  GFXcanvas1* t = new GFXcanvas1(w, h);
  if (!t || !t->getBuffer()) { delete t; if (left) T(cx, base, s); else TC(cx, base, s); return; }
  t->fillScreen(0);
  u8g2.begin(*t); T(3, top + asc, s); u8g2.begin(*cv);
  int W2 = (int)(w * k), H2 = (int)(h * k), x0 = left ? cx - (int)(3 * k) : cx - W2 / 2, y0 = base - (int)((top + asc) * k);
  auto P = [&](int a, int b) -> float { return (a >= 0 && b >= 0 && a < w && b < h && t->getPixel(a, b)) ? 1.0f : 0.0f; };
  for (int y = 0; y < H2; y++) {
    float sy = (y + 0.5f) / k - 0.5f; int iy = (int)floorf(sy); float fy = sy - iy;
    for (int x = 0; x < W2; x++) {
      float sx = (x + 0.5f) / k - 0.5f; int ix = (int)floorf(sx); float fx = sx - ix;
      float v = P(ix, iy) * (1 - fx) * (1 - fy) + P(ix + 1, iy) * fx * (1 - fy) + P(ix, iy + 1) * (1 - fx) * fy + P(ix + 1, iy + 1) * fx * fy;
      if (v >= 0.5f) cv->drawPixel(x0 + x, y0 + y, 1);
    }
  }
  delete t;
}

bool slideCountdown(JsonObject sl, String& err) {
  struct tm t;
  if (!getLocalTime(&t, 50)) { err = LG("heure non synchronisée", "time not synchronized"); return false; }
  const int ty = t.tm_year + 1900;
  const int64_t today = daysFromCivil(ty, t.tm_mon + 1, t.tm_mday);
  const String fid = sl["fete"] | "";
  const int fi = feteIndex(fid);
  JsonObject cf = customFete(fid);
  if (fid.startsWith("c:") && cf.isNull()) { err = LG("cette fête a été supprimée de la liste", "this holiday was removed from the list"); return false; }

  // Date: the one entered, otherwise the next occurrence of the holiday
  int y = 0, m = 0, d = 0;
  String ds = sl["date"] | "";
  ds.trim();
  bool hasDate = ds.length() && sscanf(ds.c_str(), "%d-%d-%d", &y, &m, &d) == 3 && m >= 1 && m <= 12 && d >= 1 && d <= 31;
  if (!hasDate && !cf.isNull()) {                                     // added holiday: its date, every year if "yearly"
    String cd = cf["date"] | "";
    if (sscanf(cd.c_str(), "%d-%d-%d", &y, &m, &d) != 3 || m < 1 || m > 12 || d < 1 || d > 31) { err = LG("date de la fête invalide", "invalid holiday date"); return false; }
    if (cf["yearly"] | true) { y = ty; if (daysFromCivil(y, m, d) < today) y++; }
    hasDate = true;
  }
  if (!hasDate) {
    if (fi < 0 || !feteDate(fi, ty, m, d)) { err = fi == 6 ? LG("date des vacances à choisir (AAAA-MM-JJ)", "pick the vacation date (YYYY-MM-DD)") : LG("date invalide (AAAA-MM-JJ)", "invalid date (YYYY-MM-DD)"); return false; }
    y = ty;
    int span = fi == 4 ? 4 : 0;                                       // March Break lasts the whole week
    if (daysFromCivil(y, m, d) + span < today) { y++; feteDate(fi, y, m, d); }
  }
  long diff = (long)(daysFromCivil(y, m, d) - today);
  bool fete = fi >= 0 && (diff == 0 || (fi == 4 && diff < 0 && diff >= -4));

  String title = toLatin(sl["title"] | "");
  title.trim();
  if (!title.length() && fi >= 0) title = feteName(fi);
  if (!title.length() && !cf.isNull()) title = toLatin(cf["name"] | "");   // added holiday without a name: no title

  // Decoration: auto = the holiday's own
  String dec = sl["decor"] | "auto";
  int di = dec != "auto" ? decorIndex(dec) : !cf.isNull() ? decorIndex(cf["decor"] | "") : fi;
  const bool inv = sl["invert"] | false;

  // --- Text layout (computed first so the decoration can avoid it) ---
  const int st = constrain(fontStep - 2, 0, 2);
  static const uint8_t* const TF[] = {u8g2_font_fub35_tf, u8g2_font_fub42_tf, u8g2_font_fub42_tf};
  static const uint8_t* const DF[] = {u8g2_font_helvR24_tf, u8g2_font_helvR24_tf, u8g2_font_helvR24_tf};
  static const uint8_t* const LF[] = {u8g2_font_helvB24_tf, u8g2_font_helvB24_tf, u8g2_font_fub25_tf};
  const float NK[] = {1.3f, 1.6f, 1.9f};
  const int maxW = di >= 0 ? 470 : 740;                               // with a decoration: center column

  String T1 = upperFr(title);
  // Title: largest font that fits on 1 line, otherwise on 2 lines, otherwise shrink
  static const uint8_t* const TALL[] = {u8g2_font_fub42_tf, u8g2_font_fub35_tf, u8g2_font_fub30_tf, u8g2_font_fub25_tf, u8g2_font_helvB24_tf, u8g2_font_helvB18_tf};
  int fi0 = 0;
  while (TALL[fi0] != TF[st]) fi0++;
  const uint8_t* tfont = TF[st];
  std::vector<String> tl;
  if (T1.length()) {
    bool done = false;
    for (int pass = 0; pass < 2 && !done; pass++)
      for (int k = fi0; k < 6 && !done; k++) {
        SF0(TALL[k]);
        auto ls = wrapText(T1, maxW);
        bool ok = (int)ls.size() <= pass + 1;
        for (auto& l : ls) if (TW(l) > maxW) ok = false;
        if (pass == 0 && k > fi0 + 1) break;                         // 1 line: shrink by at most 2 steps
        if (ok) { tl = ls; tfont = TALL[k]; done = true; }
      }
    if (!done) { tfont = u8g2_font_helvB18_tf; SF0(tfont); tl = wrapText(T1, maxW); if (tl.size() > 2) tl.resize(2); for (auto& l : tl) l = fitText(l, maxW); }
  }
  SF0(tfont);
  const int tAsc = u8g2.getFontAscent(), tLH = tAsc + 10;

  char db[64];
  snprintf(db, sizeof(db), "%s", fmtDayMonth(weekdayOf(y, m, d), d, m - 1, y).c_str());
  SF0(DF[st]); const int dAsc = u8g2.getFontAscent();

  long a = labs(diff);
  String num = String(a), lab, msg;
  if (fete) msg = feteWish(fi);
  else if (diff == 0) msg = LG("C'est aujourd'hui !", "It's today!");
  else lab = diff > 0 ? (a == 1 ? LG("JOUR RESTANT", "DAY LEFT") : LG("JOURS RESTANTS", "DAYS LEFT"))
                      : (a == 1 ? LG("JOUR DEPUIS", "DAY AGO") : LG("JOURS DEPUIS", "DAYS AGO"));

  SF0(u8g2_font_logisoso92_tn); const int nH = (int)(u8g2.getFontAscent() * NK[st]);
  SF0(LF[st]); const int lAsc = u8g2.getFontAscent();
  std::vector<String> ml;
  int mAsc = 0;
  if (msg.length()) { SF0(u8g2_font_fub42_tf); ml = wrapText(upperFr(msg), maxW + 40); mAsc = u8g2.getFontAscent(); }

  const int tH = tl.empty() ? 0 : (int)tl.size() * tLH - 10;
  const int body = msg.length() ? (int)ml.size() * (mAsc + 14) - 14 : nH + 26 + lAsc;
  const int total = tH + (tH ? 14 : 0) + dAsc + 32 + body;
  int top = (H - total) / 2 - (di >= 0 ? 6 : 0);
  top = std::max(top, di == 5 ? 72 : 8);                             // St-Jean: below the bunting

  int yT = top, yD = top + tH + (tH ? 14 : 0) + dAsc, yB = yD + 32;
  decoKeep.clear();
  auto keep = [&](int cx, int base, int w, int asc) { decoKeep.push_back({cx - w / 2 - 14, base - asc - 12, cx + w / 2 + 14, base + 12}); };
  SF0(tfont);
  for (size_t i = 0; i < tl.size(); i++) keep(400, yT + tAsc + i * tLH, TW(tl[i]), tAsc);
  SF0(DF[st]); String dbs = fitText(db, maxW + 40); keep(400, yD, TW(dbs), dAsc);
  if (msg.length()) { SF0(u8g2_font_fub42_tf); for (size_t i = 0; i < ml.size(); i++) keep(400, yB + mAsc + i * (mAsc + 14), TW(ml[i]), mAsc); }
  else {
    SF0(u8g2_font_logisoso92_tn); keep(400, yB + nH, (int)(TW(num) * NK[st]), nH);
    SF0(LF[st]); keep(400, yB + nH + 26 + lAsc, spacedW(lab, 4), lAsc);
  }

  // --- Decoration ---
  clearCanvas();
  decoSeed = 12345 + di * 7919;
  switch (di) {
    case 0: decoHalloween(); break;
    case 1: decoNoel(); break;
    case 2: decoValentin(); break;
    case 3: decoPaques(); break;
    case 4: decoRelache(); break;
    case 5: decoStJean(); break;
    case 6: decoVacances(); break;
    case 7: decoFete(); break;
  }
  for (auto& k : decoKeep) cv->fillRect(k.x0 + 6, k.y0 + 6, k.x1 - k.x0 - 12, k.y1 - k.y0 - 12, 0);   // clean background under the text

  // --- Text ---
  SF0(tfont);
  for (size_t i = 0; i < tl.size(); i++) TC(400, yT + tAsc + i * tLH, tl[i]);
  SF0(DF[st]); TC(400, yD, dbs);
  if (msg.length()) {
    SF0(u8g2_font_fub42_tf);
    for (size_t i = 0; i < ml.size(); i++) TC(400, yB + mAsc + i * (mAsc + 14), ml[i]);
  } else {
    bigNumber(num, NK[st], 400, yB + nH);
    SF0(LF[st]); spacedC(400, yB + nH + 26 + lAsc, lab, 4);
  }
  if (inv) { uint8_t* b = cv->getBuffer(); for (int i = 0; i < W * H / 8; i++) b[i] ^= 0xFF; }
  return true;
}

// =====================================================================
// Slide: On this day (Wikipedia REST, no key)
// =====================================================================
bool slideOnThisDay(JsonObject sl, String& err) {
  struct tm t;
  if (!getLocalTime(&t, 50)) { err = LG("heure non synchronisée", "time not synchronized"); return false; }
  String lang = EN ? "en" : "fr";  // content follows the screen language
  char path[8]; snprintf(path, sizeof(path), "%02d/%02d", t.tm_mon + 1, t.tm_mday);

  JsonDocument filter;
  filter["selected"][0]["text"] = true; filter["selected"][0]["year"] = true;
  filter["events"][0]["text"] = true;   filter["events"][0]["year"] = true;

  struct Ev { int y; String txt; };
  std::vector<Ev> ev;
  String lastErr;
  for (const char* kind : {"selected", "events"}) {
    if (ev.size() >= 4) break;
    JsonDocument doc(&psAlloc);
    String url = "https://" + lang + ".wikipedia.org/api/rest_v1/feed/onthisday/" + kind + "/" + path;
    if (!httpJson(url, doc, &filter, lastErr, UA_BOT)) continue;
    for (JsonObject o : doc[kind].as<JsonArray>()) {
      String tx = toLatin(o["text"] | "");
      if (tx.length() > 10) ev.push_back({o["year"] | 0, tx});
    }
  }
  if (ev.empty()) { err = lastErr.length() ? lastErr : String(LG("aucun événement", "no events")); return false; }

  // Random pick of what fits on the screen
  for (size_t i = ev.size() - 1; i > 0; i--) std::swap(ev[i], ev[esp_random() % (i + 1)]);
  SF(u8g2_font_helvB18_tf);
  const int TX = 24 + TW(lang == "en" ? "2026 BC" : "2026 av.") + 14;
  SF(u8g2_font_helvR18_tf);
  const int LH = FH() + 4, GAP = 14, TOP = 52 + FH(), BOTTOM = 472, TWID = 776 - TX;
  struct Pick { int y; std::vector<String> lines; };
  std::vector<Pick> pick;
  int used = 0;
  for (auto& e : ev) {
    auto lines = wrapText(e.txt, TWID);
    if (lines.empty() || (int)lines.size() > (fontStep ? 7 : 5)) continue;
    int need = (int)lines.size() * LH + GAP;
    if (TOP + used + (int)(lines.size() - 1) * LH > BOTTOM) continue;
    pick.push_back({e.y, lines});
    used += need;
    if (TOP + used > BOTTOM) break;
  }
  std::sort(pick.begin(), pick.end(), [](const Pick& a, const Pick& b) { return a.y < b.y; });

  // discreet title (no header bar): "Ce jour-là, 28 octobre" / "On this day, October 28"
  String title = lang == "en" ? String("On this day, ") + MONTHS_EN[t.tm_mon] + " " + String(t.tm_mday) : String("Ce jour-là, ") + String(t.tm_mday) + " " + MOIS[t.tm_mon];
  SF0(u8g2_font_helvB24_tf); T(24, 32, title);
  int y = TOP;
  for (auto& p : pick) {
    SF(u8g2_font_helvB18_tf);
    T(24, y, p.y < 0 ? String(-p.y) + (lang == "en" ? " BC" : " av.") : String(p.y));
    SF(u8g2_font_helvR18_tf);
    for (auto& l : p.lines) { T(TX, y, l); y += LH; }
    y += GAP;
  }
  return true;
}

// =====================================================================
// Slide: stocks (Yahoo Finance chart, no key)
// =====================================================================
void sparkline(const std::vector<float>& p, double ref, int x, int y, int w, int h) {
  if (p.size() < 2) return;
  float lo = ref, hi = ref;
  for (float v : p) { lo = std::min(lo, v); hi = std::max(hi, v); }
  if (hi - lo < 1e-6f) { hi += 1; lo -= 1; }
  auto Y = [&](float v) { return y + h - (int)((v - lo) / (hi - lo) * h); };
  int ry = Y(ref);
  for (int xx = x; xx < x + w; xx += 6) cv->drawFastHLine(xx, ry, 3, 1);
  int n = p.size();
  for (int i = 0; i < n - 1; i++) {
    int x0 = x + i * (w - 1) / (n - 1), x1 = x + (i + 1) * (w - 1) / (n - 1);
    cv->drawLine(x0, Y(p[i]), x1, Y(p[i + 1]), 1);
    cv->drawLine(x0, Y(p[i]) - 1, x1, Y(p[i + 1]) - 1, 1);
  }
}

// Stocks icon (original drawing): rounded bars + rising arrow
void stocksIcon(int x, int y, int w, int h) {
  const float hh[4] = {0.42f, 0.68f, 0.5f, 0.6f};
  int base = y + h - 2, bw = w / 5, gap = (w - 4 * bw) / 5;
  for (int i = 0; i < 4; i++) {
    int bx = x + gap + i * (bw + gap), bh = (int)(hh[i] * h), by = base - bh;
    cv->fillRoundRect(bx, by, bw, bh + 3, 4, 1);
  }
  thick(x, base + 1, x + w, base + 1, 3, 1);                          // baseline
  float px[5] = {(float)x + 2, x + w * 0.3f, x + w * 0.52f, x + w * 0.66f, x + w - 6.0f};
  float py[5] = {y + h * 0.42f, y + h * 0.16f, y + h * 0.34f, y + h * 0.2f, (float)y + 4};
  for (int i = 0; i < 4; i++) thick(px[i], py[i], px[i + 1], py[i + 1], 4, 1);
  float ax[3] = {x + w + 1.0f, x + w - 14.0f, x + w - 3.0f}, ay[3] = {(float)y, (float)y + 2, (float)y + 13};
  fillPolyF(ax, ay, 3, 1);                                            // arrow head
}

// Readable name of a ticker: common names for indexes and cryptos, otherwise the cleaned Yahoo name
String stockFriendly(const String& sym) {
  static const char* const M[][2] = {
    {"^GSPC", "S&P 500"}, {"^GSPTSE", "TSX"}, {"^DJI", "Dow Jones"}, {"^IXIC", "Nasdaq"}, {"^NDX", "Nasdaq 100"},
    {"^RUT", "Russell 2000"}, {"^VIX", "VIX"}, {"^FTSE", "FTSE 100"}, {"^GDAXI", "DAX"}, {"^FCHI", "CAC 40"}, {"^N225", "Nikkei"},
    {"BTC-USD", "Bitcoin"}, {"ETH-USD", "Ethereum"}, {"BTC-CAD", "Bitcoin CAD"}, {"ETH-CAD", "Ethereum CAD"},
    {"CAD=X", "USD/CAD"}, {"USDCAD=X", "USD/CAD"}, {"CADUSD=X", "CAD/USD"}, {"EURCAD=X", "EUR/CAD"},
    {"RY.TO", "RBC"}, {"TD.TO", "TD"}, {"BNS.TO", "Scotiabank"}, {"BMO.TO", "BMO"}, {"CM.TO", "CIBC"}, {"NA.TO", "National Bank"},
    {"GOOGL", "Google"}, {"GOOG", "Google"}, {"META", "Meta"}, {"BRK-B", "Berkshire"}, {"AI.PA", "Air Liquide"},
    {"GC=F", "Gold"}, {"SI=F", "Silver"}, {"CL=F", "WTI Oil"}, {"NG=F", "Natural gas"}};
  static const char* const FR[][2] = {{"BNS.TO", "Banque Scotia"}, {"NA.TO", "Banque Nationale"}, {"BTC-CAD", "Bitcoin ($ CA)"}, {"ETH-CAD", "Ethereum ($ CA)"},
    {"GC=F", "Or"}, {"SI=F", "Argent"}, {"CL=F", "Pétrole WTI"}, {"NG=F", "Gaz naturel"}};
  if (!EN) for (auto& m : FR) if (sym == m[0]) return m[1];
  for (auto& m : M) if (sym == m[0]) return m[1];
  return "";
}
String cleanStockName(String n) {
  n.trim();
  bool lower = false;
  for (size_t i = 0; i < n.length(); i++) if (islower((unsigned char)n[i])) lower = true;
  if (!lower) {                                         // "SHOPIFY INC" -> "Shopify Inc" (short acronyms kept: BCE, TD)
    String o; int sp = 0;
    while (sp <= (int)n.length()) {
      int e = n.indexOf(' ', sp); if (e < 0) e = n.length();
      String w = n.substring(sp, e), lw = w; lw.toLowerCase();
      if (lw == "of" || lw == "and" || lw == "the" || lw == "de" || lw == "du" || lw == "la" || lw == "et") w = lw;
      else if (w.length() > 3) { w = lw; for (size_t j = 0; j < w.length(); j++) if (j == 0 || w[j - 1] == '-') w.setCharAt(j, toupper((unsigned char)w[j])); }
      if (o.length()) o += " ";
      o += w; sp = e + 1;
    }
    n = o;
  }
  static const char* const SUF[] = {", Inc.", ", Inc", " Inc.", " Inc", " Incorporated", " Corporation", " Corp.", " Corp", " Ltd.", " Ltd",
                                    " Limited", " plc", " PLC", " N.V.", " NV", " S.A.", " SA", " SE", " AG", " Co.", " Holdings", " Class A", " Class B"};
  for (int pass = 0; pass < 3; pass++)
    for (const char* s : SUF) {
      String ln = n, ls = s; ln.toLowerCase(); ls.toLowerCase();
      if (ln.endsWith(ls)) { n.remove(n.length() - ls.length()); n.trim(); }
    }
  while (n.endsWith(",") || n.endsWith(".")) n.remove(n.length() - 1);
  n.trim();
  return n;
}

bool slideStocks(JsonObject sl, String& err) {
  String raw = sl["symbols"] | "^GSPC";
  std::vector<String> syms, custom;                   // "AAPL:Apple": name chosen by the user
  int start = 0;
  while (start <= (int)raw.length() && syms.size() < 6) {
    int c = raw.indexOf(',', start); if (c < 0) c = raw.length();
    String s = raw.substring(start, c), nm;
    int k = s.indexOf(':');
    if (k >= 0) { nm = s.substring(k + 1); nm.trim(); s = s.substring(0, k); }
    s.trim(); s.toUpperCase();
    if (s.length()) { syms.push_back(s); custom.push_back(toLatin(nm.c_str())); }
    start = c + 1;
  }
  const bool showNames = sl["names"] | true;
  if (syms.empty()) { err = LG("aucun symbole", "no symbols"); return false; }

  JsonDocument filter;
  filter["chart"]["result"][0]["meta"]["regularMarketPrice"] = true;
  filter["chart"]["result"][0]["meta"]["chartPreviousClose"] = true;
  filter["chart"]["result"][0]["meta"]["previousClose"] = true;
  filter["chart"]["result"][0]["meta"]["shortName"] = true;
  filter["chart"]["result"][0]["meta"]["longName"] = true;
  filter["chart"]["result"][0]["indicators"]["quote"][0]["close"] = true;

  struct Q { String sym, name; double price = 0, prev = 0; std::vector<float> pts; bool ok = false; };
  std::vector<Q> qs;
  int okCount = 0;
  for (size_t si = 0; si < syms.size(); si++) {
    const String& s = syms[si];
    Q q; q.sym = s;
    JsonDocument doc(&psAlloc); String e;
    String url = "https://query1.finance.yahoo.com/v8/finance/chart/" + urlEnc(s) + "?range=1d&interval=15m";
    if (httpJson(url, doc, &filter, e, UA_BROWSER)) {
      JsonObject res = doc["chart"]["result"][0];
      JsonObject meta = res["meta"];
      q.price = meta["regularMarketPrice"] | 0.0;
      q.prev  = meta["previousClose"] | (meta["chartPreviousClose"] | 0.0);
      q.name  = cleanStockName(toLatin(meta["shortName"] | (meta["longName"] | "")));
      for (JsonVariant v : res["indicators"]["quote"][0]["close"].as<JsonArray>())
        if (!v.isNull()) q.pts.push_back(v.as<float>());
      q.ok = q.price > 0;
      if (q.ok) okCount++;
    } else {
      err = s + " : " + e;
    }
    String fr = stockFriendly(s);
    if (custom[si].length()) q.name = custom[si]; else if (fr.length()) q.name = fr;
    qs.push_back(q);
  }
  if (!okCount) return false;
  err = "";

  // Header bar: icon + title, quote time on the right
  stocksIcon(24, 6, 58, 50);
  SF0(u8g2_font_fub25_tf); T(24 + 58 + 16, 44, LG("Bourse", "Stocks"));
  SF0(u8g2_font_helvB18_tf); TR(776, 42, nowHM());
  cv->drawFastHLine(24, 60, 752, 1);
  int n = qs.size(), rh = std::min(90, 406 / n), top = 66 + std::max(0, (406 - n * rh) / 2);
  // Normal size: detailed rows (company name + intraday mini chart).
  // Large / Extra large: big numbers only.
  const int savedStep = fontStep;
  if (fontStep <= 2) fontStep = 0;
  for (int i = 0; i < n; i++) {
    Q& q = qs[i];
    int y0 = top + i * rh, mid = y0 + rh / 2;
    String label = q.sym, sub = q.name;
    if (showNames && q.name.length()) { label = q.name; sub = q.sym; }      // name in large text, ticker small underneath
    bool two = rh >= 60 && sub.length() && !fontStep;
    const int priceR = fontStep >= 4 ? 470 : fontStep ? 500 : 410, arrowX = priceR + 16;   // large text: no mini chart
    SF(u8g2_font_helvB24_tf); int fh = FH();
    String dsym = label; if (fontStep && dsym.startsWith("^")) dsym.remove(0, 1);   // the ^ of indexes looks bad in a large font
    int pwid = 170;
    if (q.ok) {   // real width of the price so it does not overlap the name
      int dd = q.sym.endsWith("=X") ? (fontStep >= 3 ? 3 : 4) : (q.price >= (fontStep >= 3 ? 1000 : 10000) ? 0 : (q.price >= 1 ? 2 : 4));
      pwid = TW(fmtNum(q.price, dd)) + 20;
    }
    T(24, two ? mid + 2 : mid + fh / 2 - 2, fitText(dsym, priceR - 24 - pwid));
    if (two) { SF(u8g2_font_helvR14_tf); T(24, mid + 26, fitText(sub, priceR - 24 - pwid)); }
    if (!q.ok) { SF(u8g2_font_helvR18_tf); T(280, mid + 8, LG("indisponible", "unavailable")); }
    else {
      double ch = q.price - q.prev, pct = q.prev > 0 ? ch / q.prev * 100.0 : 0;
      int dec = q.sym.endsWith("=X") ? (fontStep >= 3 ? 3 : 4) : (q.price >= (fontStep >= 3 ? 1000 : 10000) ? 0 : (q.price >= 1 ? 2 : 4));
      SF(u8g2_font_helvB24_tf); TR(priceR, mid + fh / 2 - 2, fmtNum(q.price, dec));
      if (ch >= 0) cv->fillTriangle(arrowX, mid + 6, arrowX + 22, mid + 6, arrowX + 11, mid - 12, 1);
      else         cv->fillTriangle(arrowX, mid - 12, arrowX + 22, mid - 12, arrowX + 11, mid + 6, 1);
      SF(fontStep ? u8g2_font_helvB18_tf : u8g2_font_helvB24_tf);
      String ps = String(pct >= 0 ? "+" : "") + fmtNum(pct, fontStep >= 3 ? 1 : 2) + " %";
      if (fontStep) TR(776, mid + FH() / 2 - 2, ps);
      else { TR(606, mid + FH() / 2 - 2, ps); sparkline(q.pts, q.prev, 628, y0 + 10, 148, rh - 20); }   // intraday mini chart
    }
    if (i < n - 1) for (int xx = 24; xx < 776; xx += 4) cv->drawPixel(xx, y0 + rh, 1);
  }
  fontStep = savedStep;
  return true;
}

// =====================================================================
// Slide: sports — NHL/MLB/NFL/EPL (ESPN), CFL (official CFL API), F1 (Jolpica). No key.
// =====================================================================
String scoreStr(JsonVariant s) {
  if (s.is<JsonObject>()) return String((const char*)(s["displayValue"] | ""));
  if (s.is<const char*>()) return String(s.as<const char*>());
  if (s.is<int>() || s.is<float>()) return String(s.as<int>());
  return "";
}

bool isNumber(const String& s) {
  if (!s.length()) return false;
  for (size_t i = 0; i < s.length(); i++) if (!isdigit((unsigned char)s[i])) return false;
  return true;
}

bool fetchEspn(const String& url, std::vector<Game>& v, String& err) {
  JsonDocument filter;
  filter["events"][0]["date"] = true;
  filter["events"][0]["status"]["type"]["state"] = true;
  filter["events"][0]["status"]["type"]["shortDetail"] = true;
  filter["events"][0]["competitions"][0]["status"]["type"]["state"] = true;
  filter["events"][0]["competitions"][0]["status"]["type"]["shortDetail"] = true;
  filter["events"][0]["competitions"][0]["competitors"][0]["homeAway"] = true;
  filter["events"][0]["competitions"][0]["competitors"][0]["team"]["abbreviation"] = true;
  filter["events"][0]["competitions"][0]["competitors"][0]["score"] = true;
  JsonDocument doc(&psAlloc);
  if (!httpJson(url, doc, &filter, err, UA_BOT)) return false;
  JsonArray evs = doc["events"];
  if (evs.isNull()) { err = LG("réponse ESPN sans 'events'", "ESPN response without 'events'"); return false; }
  for (JsonObject ev : evs) {
    Game g;
    g.t = parseIsoUTC(ev["date"] | "");
    JsonObject c = ev["competitions"][0].as<JsonObject>();
    JsonObject ty = c["status"]["type"].as<JsonObject>();
    if (ty.isNull() || !ty["state"].is<const char*>()) ty = ev["status"]["type"].as<JsonObject>();
    g.st = (const char*)(ty["state"] | "pre");
    g.det = toLatin(ty["shortDetail"] | "");
    for (JsonObject p : c["competitors"].as<JsonArray>()) {
      String ha = p["homeAway"] | "";
      String ab = p["team"]["abbreviation"] | "?";
      String sc = scoreStr(p["score"]);
      if (ha == "home") { g.home = ab; g.hs = sc; } else { g.away = ab; g.as = sc; }
    }
    if (g.t) v.push_back(g);
  }
  return true;
}

bool espnLeague(const String& lg, String& sport, String& league) {
  if (lg == "nhl") { sport = "hockey";   league = "nhl";   return true; }
  if (lg == "mlb") { sport = "baseball"; league = "mlb";   return true; }
  if (lg == "nfl") { sport = "football"; league = "nfl";   return true; }
  if (lg == "epl") { sport = "soccer";   league = "eng.1"; return true; }
  if (lg == "ncaa") { sport = "football"; league = "college-football"; return true; }
  return false;
}
String leagueName(const String& lg) {
  if (lg == "epl") return "Premier League";
  if (lg == "ncaa") return LG("NCAA football", "NCAA football");
  if (lg == "f1") return LG("Formule 1", "Formula 1");
  String u = lg; u.toUpperCase(); return u;
}

// Abbreviation (ARS) -> ESPN ID (359), cached in RAM
std::map<String, String> espnIds;
bool espnResolveTeam(const String& base, const String& code, String& id, String& err) {
  String want = code; want.toUpperCase();
  String key = base + "|" + want;
  auto it = espnIds.find(key);
  if (it != espnIds.end()) { id = it->second; return true; }
  JsonDocument filter;
  filter["sports"][0]["leagues"][0]["teams"][0]["team"]["id"] = true;
  filter["sports"][0]["leagues"][0]["teams"][0]["team"]["abbreviation"] = true;
  JsonDocument doc(&psAlloc);
  if (!httpJson(base + "/teams", doc, &filter, err, UA_BOT)) return false;
  String codes;
  id = "";
  for (JsonObject t : doc["sports"][0]["leagues"][0]["teams"].as<JsonArray>()) {
    String ab = t["team"]["abbreviation"] | ""; ab.toUpperCase();
    JsonVariant iv = t["team"]["id"];
    String tid = iv.is<const char*>() ? String(iv.as<const char*>()) : String(iv.as<long>());
    if (!ab.length()) continue;
    espnIds[base + "|" + ab] = tid;
    if (codes.length()) codes += " ";
    codes += ab;
    if (ab == want) id = tid;
  }
  if (id.length()) return true;
  err = String(LG("équipe inconnue : ", "unknown team: ")) + want + " (codes: " + codes + ")";
  return false;
}

// Live game detail (ESPN, in English) -> short French
//   "End of 2nd" -> "Fin 2e", "08:14 - 2nd" -> "2e 8:14", "Bot 7th" -> "Fin 7e", "Top 7th" -> "Début 7e"
String ordFr(const String& w) {                       // "1st" -> "1re", "7th" -> "7e", "OT" -> "Prol."
  String l = w; l.toLowerCase();
  if (l == "ot") return "Prol.";
  if (l == "so") return "TB";
  int k = 0; while (k < (int)l.length() && isdigit((unsigned char)l[k])) k++;
  if (k > 0 && l.substring(k) == "ot") return l.substring(0, k) + "e prol.";
  if (k > 0 && (l.substring(k) == "st" || l.substring(k) == "nd" || l.substring(k) == "rd" || l.substring(k) == "th"))
    return l.substring(0, k) + (l.substring(0, k) == "1" ? "re" : "e");
  return w;
}
// English: same parsing, keeps ESPN wording but puts the period first ("2nd 8:14", "End 2nd", "Bot 7th")
String enStatus(String d) {
  d.trim();
  String l = d; l.toLowerCase();
  if (!l.length()) return "Live";
  if (l == "halftime" || l == "ht" || l.startsWith("half")) return "Halftime";
  if (l.indexOf("rain") >= 0) return "Rain delay";
  if (l.indexOf("delay") >= 0) return "Delayed";
  if (l.indexOf("suspend") >= 0) return "Suspended";
  String clock, rest = d;
  int dash = d.indexOf(" - ");
  if (dash > 0) {
    String a = d.substring(0, dash), b = d.substring(dash + 3); a.trim(); b.trim();
    if (a.indexOf(':') >= 0) { clock = a; rest = b; } else if (b.indexOf(':') >= 0) { clock = b; rest = a; }
  }
  if (clock.startsWith("0") && clock.length() > 3 && clock[1] != ':') clock.remove(0, 1);
  const char* rep[][2] = {{"End of the ", "End "}, {"End of ", "End "}, {"Bottom of the ", "Bot "}, {"Bottom ", "Bot "}, {"Top of the ", "Top "},
                          {"Middle of the ", "Mid "}, {"Start of the ", "Start "}, {"Start of ", "Start "}, {" Intermission", " Int."},
                          {" Period", ""}, {" Quarter", ""}, {" Inning", ""}};
  for (auto& r : rep) rest.replace(r[0], r[1]);
  rest.trim();
  String out = rest;
  if (clock.length()) { if (out.length()) out += " "; out += clock; }
  return out.length() ? out : d;
}

String frStatus(String d) {
  if (EN) return enStatus(d);
  d.trim();
  String l = d; l.toLowerCase();
  if (!l.length()) return "En cours";
  if (l == "halftime" || l == "ht" || l.startsWith("half")) return "Mi-temps";
  if (l.indexOf("rain") >= 0) return "Pluie";
  if (l.indexOf("delay") >= 0) return "Retardé";
  if (l.indexOf("suspend") >= 0) return "Suspendu";
  if (l == "shootout" || l == "so") return "Tirs de barrage";
  // Clock and period, in either order: "08:14 - 2nd" / "2nd - 08:14"
  String clock, rest = d;
  int dash = d.indexOf(" - ");
  if (dash > 0) {
    String a = d.substring(0, dash), b = d.substring(dash + 3); a.trim(); b.trim();
    if (a.indexOf(':') >= 0) { clock = a; rest = b; } else if (b.indexOf(':') >= 0) { clock = b; rest = a; }
  }
  if (clock.startsWith("0") && clock.length() > 3 && clock[1] != ':') clock.remove(0, 1);   // 08:14 -> 8:14
  String pre, low = rest; low.toLowerCase();
  auto cut = [&](const char* p, const char* fr) { size_t n = strlen(p); if (low.startsWith(p)) { pre = fr; rest = rest.substring(n); low = low.substring(n); return true; } return false; };
  bool inter = low.indexOf("intermission") >= 0;
  if (inter) { int i = low.indexOf("intermission"); rest = rest.substring(0, i); rest.trim(); low = rest; low.toLowerCase(); pre = "Fin "; }
  else if (cut("end of the ", "Fin ") || cut("end of ", "Fin ") || cut("start of the ", "Début ") || cut("start of ", "Début ")) {}
  else if (cut("bottom of the ", "Fin ") || cut("bottom ", "Fin ") || cut("bot ", "Fin ")) {}
  else if (cut("top of the ", "Début ") || cut("top ", "Début ")) {}
  else if (cut("middle of the ", "Mi-") || cut("mid ", "Mi-")) {}
  else if (cut("end ", "Après ")) {}                                  // baseball: inning completed
  rest.trim();
  String per;
  int sp = 0;
  while (sp <= (int)rest.length()) {                                  // translate each word (ordinal, OT...)
    int e = rest.indexOf(' ', sp); if (e < 0) e = rest.length();
    String w = rest.substring(sp, e);
    if (w.length()) { String lw = w; lw.toLowerCase(); if (lw != "period" && lw != "quarter" && lw != "inning" && lw != "half") { if (per.length()) per += " "; per += ordFr(w); } }
    sp = e + 1;
  }
  String out = pre + per;
  if (clock.length()) { if (out.length()) out += " "; out += clock; }
  out.trim();
  return out.length() ? out : d;
}

String statusText(const Game& g) {
  if (g.st == "post") {
    String d = g.det; d.toUpperCase();
    if (d.indexOf("POSTPONED") >= 0) return LG("Reporté", "Postponed");
    if (d.indexOf("CANCEL") >= 0) return LG("Annulé", "Canceled");
    if (d.indexOf("/SO") >= 0) return LG("Final (TB)", "Final (SO)");
    if (d.indexOf("OT") >= 0) return LG("Final (Pr.)", "Final (OT)");
    return "Final";
  }
  if (g.st == "in") return frStatus(g.det);
  return fmtLocalHM(g.t);
}

// Short status when the column is too narrow (large text)
String shortStatus(const String& s) {
  if (s == "Final (Pr.)") return "F/Pr.";
  if (s == "Final (TB)") return "F/TB";
  if (s == "Reporté") return "Rep.";
  if (s == "Annulé") return "Ann.";
  if (s == "Final (OT)") return "F/OT";
  if (s == "Final (SO)") return "F/SO";
  if (s == "Postponed") return "PPD";
  if (s == "Canceled") return "Canc.";
  String t = s; t.replace(" h ", "h");               // "17 h 27" -> "17h27", "7:30 PM" -> "7:30PM"
  t.replace(" PM", "PM"); t.replace(" AM", "AM");
  if (t == "En cours") t = "Live";
  if (t.startsWith("Début ")) t = "Déb. " + t.substring(7);
  if (t == "Tirs de barrage") t = "TB";
  return t;
}
String fitStatus(const String& s, int maxW) { return TW(s) <= maxW ? s : fitText(shortStatus(s), maxW); }
// Status: normal font, otherwise short form, otherwise 1 or 2 sizes smaller, and only as a last resort truncated
void drawStatus(const String& s, int x, int y, int maxW, bool bold, bool right) {
  const uint8_t* base = bold ? u8g2_font_helvB18_tf : u8g2_font_helvR18_tf;
  String sh = shortStatus(s);
  for (int d = 0; d <= 2; d++) {
    u8g2.setFont(scaledFont(base, std::max(0, fontStep - d)));
    String c = TW(s) <= maxW ? s : sh;
    if (TW(c) <= maxW || d == 2) { c = fitText(c, maxW); if (right) TR(x, y, c); else T(x, y, c); return; }
  }
}
// withDate = team view (date on the left, status on the right); otherwise list view (status on the left)
void gameRow(const Game& g, int y, bool withDate) {
  String stx = statusText(g);
  SF(u8g2_font_helvB18_tf);
  const int cx = fontStep ? (withDate ? 440 : 470) : 450;   // columns computed from the active font
  const int half = TW("88 - 88") / 2 + 10, abbr = TW("WWW");
  const int awayR = cx - half, homeL = cx + half;
  if (withDate) {
    SF(u8g2_font_helvR18_tf); T(24, y, fitText(fmtDateAuto(g.t), awayR - abbr - 36));
    drawStatus(stx, 776, y, 776 - homeL - abbr - 14, g.st == "in", true);
  } else {
    drawStatus(stx, 24, y, awayR - abbr - 36, g.st == "in", false);
  }
  SF(u8g2_font_helvB18_tf);
  TR(awayR, y, g.away);
  T(homeL, y, g.home);
  if (g.st == "pre") { SF(u8g2_font_helvR18_tf); TC(cx, y, "@"); }
  else TC(cx, y, g.as + " - " + g.hs);
}
int rowPitch() { SF(u8g2_font_helvB18_tf); return FH() + 8; }   // 31 px at normal size

void sortGames(std::vector<Game>& g) {
  std::sort(g.begin(), g.end(), [](const Game& a, const Game& b) { return a.t < b.t; });
  g.erase(std::unique(g.begin(), g.end(), [](const Game& a, const Game& b) { return a.t == b.t && a.home == b.home; }), g.end());
}

void splitGames(std::vector<Game>& g, std::vector<Game>& past, std::vector<Game>& up) {
  sortGames(g);
  for (auto& x : g) { if (x.st == "post") past.push_back(x); else up.push_back(x); }
  std::reverse(past.begin(), past.end());   // most recent first
  if (past.size() > 3) past.resize(3);
}

// Compact row from the followed team's point of view: date | @ opponent | result or time
void teamRow(const Game& g, int y, const String& me) {
  bool home = g.home == me;
  String opp = String(home ? "vs " : "@ ") + (home ? g.away : g.home);
  SF(u8g2_font_helvR18_tf); const int dw = TW("30 sept.") + 22;
  T(24, y, fitText(fmtShortDate(g.t), dw - 12));
  SF(u8g2_font_helvB18_tf); T(24 + dw, y, opp);
  String r;
  if (g.st == "pre") r = shortStatus(fmtLocalHM(g.t));
  else {
    String us = home ? g.hs : g.as, them = home ? g.as : g.hs;
    r = us + "-" + them;
    if (g.st == "post") {
      int a = us.toInt(), b = them.toInt();
      String d = g.det; d.toUpperCase();
      bool so = d.indexOf("/SO") >= 0, ot = !so && d.indexOf("OT") >= 0;
      // Overtime / shootout: V/P, D/P, V/TB, D/TB (FR) - OTW, OTL, SOW, SOL (EN)
      if (a > b)      r += so ? LG(" V/TB", " SOW") : ot ? LG(" V/P", " OTW") : LG(" V", " W");
      else if (a < b) r += so ? LG(" D/TB", " SOL") : ot ? LG(" D/P", " OTL") : LG(" D", " L");
      else            r += LG(" N", " T");
    }
  }
  SF(g.st == "in" ? u8g2_font_helvB18_tf : u8g2_font_helvR18_tf);
  TR(776, y, fitText(r, 776 - (24 + dw + TW("vs WWW") + 16)));
}

void drawTeamSchedule(std::vector<Game>& past, std::vector<Game>& up, const String& me) {
  const int top = leagueBar(me, "");
  auto row = [&](const Game& g, int yy) {
    if (fontStep >= 3 && (g.home == me || g.away == me)) teamRow(g, yy, me); else gameRow(g, yy, true);
  };
  const int P = rowPitch();
  SF(u8g2_font_helvB18_tf); const int asc = u8g2.getFontAscent();
  int y = top + 12 + asc;
  if (past.empty() && up.empty()) { SF(u8g2_font_helvB24_tf); TC(400, 270, LG("Aucun match trouvé (hors saison ?)", "No games found (off-season?)")); return; }
  // chronological order: latest results, dotted line, upcoming games
  int np = std::min((int)past.size(), fontStep >= 3 ? 2 : 3);
  for (int k = np - 1; k >= 0; k--) { row(past[k], y); y += P; }
  if (np && !up.empty()) {
    int ly = y - asc - (P - FH()) / 2 - 2;
    for (int xx = 24; xx < 776; xx += 6) cv->drawFastHLine(xx, ly, 3, 1);
    y += 6;
  }
  for (auto& x : up) { if (y > 474) break; row(x, y); y += P; }
}

// ---------- List of all games, paginated (one page per pass) ----------
std::vector<Game> listCache;
String   listSub;
int      listCacheSlide = -1;
uint32_t listCacheAt = 0;

bool listCached() {
  return slidePage > 0 && renderingSlide >= 0 && listCacheSlide == renderingSlide && millis() - listCacheAt < 1800000UL;
}
void listStore(std::vector<Game>& g, const String& sub) {
  listCache = g; listSub = sub; listCacheSlide = renderingSlide; listCacheAt = millis();
}

void drawGameList(const String& sub, const std::vector<Game>& g) {
  const int P = rowPitch();
  SF(u8g2_font_helvB18_tf); const int asc = u8g2.getFontAscent();
  SF0(u8g2_font_helvB18_tf); const int DH = FH() + 12;            // day subheading (multi-day lists)
  const int top = 66, bottom = 480;
  const int n = g.size();
  listMultiDay = false;
  for (int k = 1; k < n; k++) if (fmtShortDate(g[k].t) != fmtShortDate(g[0].t)) listMultiDay = true;
  // Pagination based on the real space (subheadings take height)
  std::vector<int> starts;
  int y = top; String last;
  for (int k = 0; k < n; k++) {
    String day = fmtShortDate(g[k].t);
    int need = (listMultiDay && day != last ? DH : 0) + P;
    if (starts.empty() || y + need > bottom) { starts.push_back(k); y = top; need = (listMultiDay ? DH : 0) + P; }
    y += need; last = day;
  }
  int pages = std::max(1, (int)starts.size());
  int page = slidePage % pages;
  slidePage = page; slidePages = pages;
  String pg;
  if (pages > 1) { pg = String(page + 1); pg += "/"; pg += String(pages); }
  leagueBar(sub, pg);
  if (!n) { SF(u8g2_font_helvB24_tf); TC(400, 270, LG("Aucun match", "No games")); return; }
  y = top; last = "";
  int end = page + 1 < pages ? starts[page + 1] : n;
  for (int k = starts[page]; k < end; k++) {
    String day = fmtShortDate(g[k].t);
    if (listMultiDay && day != last) {
      struct tm lt; localtime_r(&g[k].t, &lt);
      String b = fmtDayMonth(lt.tm_wday, lt.tm_mday, lt.tm_mon, 0);
      SF0(u8g2_font_helvB18_tf); T(24, y + 22, b);
      for (int xx = 24 + TW(b) + 12; xx < 776; xx += 6) cv->drawFastHLine(xx, y + 15, 3, 1);
      y += DH;
    }
    gameRow(g[k], y + asc + 4, false);
    y += P; last = day;
  }
}

bool espnAll(const String& lg, const String& base, String& err) {
  if (!listCached()) {
    std::vector<Game> g;
    String sub;
    if (lg == "nfl") {
      if (!fetchEspn(base + "/scoreboard", g, err)) return false;   // ESPN returns the current week
      sortGames(g);
      sub = g.empty() ? String(LG("Aucun match", "No games")) : fmtShortDate(g.front().t);
      if (!g.empty() && fmtShortDate(g.back().t) != sub) sub += String(LG(" au ", " to ")) + fmtShortDate(g.back().t);
    } else {
      time_t now = time(nullptr);
      for (int d = 0; d < 7 && g.empty(); d++) {                    // today, otherwise the next day with games
        time_t tt = now + (time_t)d * 86400;
        struct tm lt; localtime_r(&tt, &lt);
        char ds[12]; strftime(ds, sizeof(ds), "%Y%m%d", &lt);
        if (!fetchEspn(base + "/scoreboard?dates=" + String(ds), g, err)) return false;
        if (!g.empty()) sub = fmtDayMonth(lt.tm_wday, lt.tm_mday, lt.tm_mon, 0);
      }
      if (g.empty()) sub = LG("Aucun match d'ici 7 jours", "No games in the next 7 days");
    }
    sortGames(g);
    listStore(g, sub);
  }
  drawGameList(listSub, listCache);
  return true;
}

// ---------- CFL: official API (echo.pims.cfl.ca), no key ----------
static const char* CFL_API = "https://echo.pims.cfl.ca/api";
std::map<int, String> cflTeams;   // ID -> abbreviation
int cflSeasonId = 0, cflSeasonYear = 0;

String cflName(int id) {
  auto it = cflTeams.find(id);
  if (it != cflTeams.end()) return it->second;
  return String("#") + String(id);
}

bool cflMeta(int year, String& err) {
  if (cflTeams.empty()) {
    JsonDocument f; JsonObject o = f.add<JsonObject>(); o["ID"] = true; o["abbreviation"] = true;
    JsonDocument doc(&psAlloc);
    if (!httpJson(String(CFL_API) + "/teams", doc, &f, err, UA_BOT)) return false;
    for (JsonObject t : doc.as<JsonArray>()) {
      int id = t["ID"] | 0;
      String ab = t["abbreviation"] | "";
      ab.toUpperCase();
      if (id && ab.length()) cflTeams[id] = ab;
    }
    if (cflTeams.empty()) { err = LG("liste d'équipes CFL vide", "empty CFL team list"); return false; }
  }
  if (cflSeasonYear != year) {
    JsonDocument f; JsonObject o = f.add<JsonObject>(); o["ID"] = true; o["year"] = true;
    JsonDocument doc(&psAlloc);
    if (!httpJson(String(CFL_API) + "/seasons", doc, &f, err, UA_BOT)) return false;
    for (JsonObject s : doc.as<JsonArray>()) {
      if ((s["year"] | 0) == year) { cflSeasonId = s["ID"] | 0; cflSeasonYear = year; break; }
    }
    if (cflSeasonYear != year) { err = String(LG("saison CFL introuvable : ", "CFL season not found: ")) + String(year); return false; }
  }
  return true;
}

bool slideCFL(const String& team, String& err) {
  time_t now = time(nullptr);
  struct tm lt; localtime_r(&now, &lt);
  String want = team; want.trim(); want.toUpperCase();
  bool allMode = want.length() == 0;
  if (allMode && listCached()) { drawGameList(listSub, listCache); return true; }
  if (!cflMeta(lt.tm_year + 1900, err)) return false;
  if (!allMode) {
    bool known = false; String codes;
    for (auto& kv : cflTeams) { if (codes.length()) codes += " "; codes += kv.second; if (kv.second == want) known = true; }
    if (!known) { err = String(LG("équipe CFL inconnue : ", "unknown CFL team: ")) + want + " (codes: " + codes + ")"; return false; }
  }
  JsonDocument f; JsonObject o = f.add<JsonObject>();
  o["start_at"] = true; o["game_status"] = true; o["week"] = true;
  o["home_team_id"] = true; o["away_team_id"] = true; o["home_team_score"] = true; o["away_team_score"] = true;
  JsonDocument doc(&psAlloc);
  if (!httpJson(String(CFL_API) + "/seasons/" + String(cflSeasonId) + "/fixtures?limit=100&page=1", doc, &f, err, UA_BOT)) return false;

  std::vector<Game> all;
  for (JsonObject x : doc.as<JsonArray>()) {
    Game g;
    g.t = parseIsoUTC(x["start_at"] | "");        // e.g. 2026-10-24T19:00:00+00:00 (UTC)
    if (!g.t) continue;
    g.away = cflName(x["away_team_id"] | 0);
    g.home = cflName(x["home_team_id"] | 0);
    g.wk = x["week"] | 0;
    bool hasScore = !x["home_team_score"].isNull();
    if (hasScore) { g.as = String(x["away_team_score"].as<int>()); g.hs = String(x["home_team_score"].as<int>()); }
    const char* gs = x["game_status"] | "";
    if (strstr(gs, "Finished")) g.st = "post";
    else if (hasScore && now >= g.t) g.st = (now - g.t > 5 * 3600) ? "post" : "in";
    else g.st = "pre";
    all.push_back(g);
  }
  sortGames(all);

  if (!allMode) {
    std::vector<Game> mine, past, up;
    for (auto& g : all) if (g.away == want || g.home == want) mine.push_back(g);
    splitGames(mine, past, up);
    drawTeamSchedule(past, up, want);
    return true;
  }
  int wk = -1;
  for (auto& g : all) if (g.st != "post") { wk = g.wk; break; }   // current / next week
  if (wk < 0 && !all.empty()) wk = all.back().wk;                 // season over: last week
  std::vector<Game> week;
  for (auto& g : all) if (g.wk == wk) week.push_back(g);
  String sub = LG("Aucun match", "No games");
  if (wk >= 0) { sub = LG("Semaine ", "Week "); sub += String(wk); }
  listStore(week, sub);
  drawGameList(listSub, listCache);
  return true;
}

// ---------- F1 (Jolpica) ----------
bool slideF1(String& err) {
  JsonDocument next(&psAlloc), stand(&psAlloc), last(&psAlloc);
  String e1, e2, e3;
  bool okN = httpJson("https://api.jolpi.ca/ergast/f1/current/next.json", next, nullptr, e1, UA_BOT);
  bool okS = httpJson("https://api.jolpi.ca/ergast/f1/current/driverStandings.json?limit=10", stand, nullptr, e2, UA_BOT);
  bool okL = httpJson("https://api.jolpi.ca/ergast/f1/current/last/results.json?limit=10", last, nullptr, e3, UA_BOT);
  if (!okN && !okS && !okL) { err = e1; return false; }
  if (!okS) lastError = "[" + nowHM() + "] " + LG("F1 classement : ", "F1 standings: ") + e2;

  JsonObject race = next["MRData"]["RaceTable"]["Races"][0].as<JsonObject>();
  JsonObject lr = last["MRData"]["RaceTable"]["Races"][0].as<JsonObject>();
  time_t now = time(nullptr), lrt = 0;
  if (okL && !lr.isNull()) {
    String iso = String((const char*)(lr["date"] | "")) + "T" + String((const char*)(lr["time"] | "00:00:00Z"));
    lrt = parseIsoUTC(iso.c_str());
  }
  bool fresh = lrt && now >= lrt && now - lrt < 3 * 86400;   // Grand Prix finished less than 3 days ago

  leagueBar(fresh ? LG("Résultat", "Result") : LG("Prochaine course", "Next race"), "");
  cv->drawFastVLine(420, 72, 395, 1);

  if (fresh) {
    // --- Full result of the last Grand Prix ---
    int y = 66;
    SF(u8g2_font_helvB24_tf);
    String rn = toLatin(lr["raceName"] | "");
    if (fontStep >= 3) rn.replace("Grand Prix", "GP");
    auto lines = wrapText(rn, 380);
    for (size_t k = 0; k < lines.size() && k < 2; k++) { y += FH() + 2; T(24, y, lines[k]); }
    y += 8;
    SF(u8g2_font_helvB14_tf); const int nx = 24 + TW("10") + 12;
    for (JsonObject r : lr["Results"].as<JsonArray>()) {
      SF(u8g2_font_helvR14_tf); y += FH() + 7;
      if (y > 470) break;
      SF(u8g2_font_helvB14_tf); T(24, y, String((const char*)(r["position"] | "?")));
      SF(u8g2_font_helvR14_tf);
      if (fontStep >= 2) T(nx, y, fitText(toLatin(r["Driver"]["familyName"] | ""), 400 - nx));
      else {
        T(nx, y, fitText(toLatin(r["Driver"]["familyName"] | ""), 150));
        T(nx + 160, y, fitText(toLatin(r["Constructor"]["name"] | ""), 400 - nx - 160));
      }
    }
  } else {
    // --- Next race ---
    int y = 66;
    if (!okN || race.isNull()) {
      SF(u8g2_font_helvR18_tf); y += FH() + 8; T(24, y, okN ? LG("Saison terminée", "Season over") : LG("Indisponible", "Unavailable"));
      y += 16;
    } else {
      SF(u8g2_font_helvB24_tf);
      int nl = 0;
      String rn = toLatin(race["raceName"] | "");
      if (fontStep >= 3) rn.replace("Grand Prix", "GP");
      for (auto& l : wrapText(rn, 380)) { if (++nl > (fontStep >= 3 ? 2 : 3)) break; y += FH() + 4; T(24, y, l); }
      if (fontStep < 3) {                                   // very large text: skip circuit and city
        SF(u8g2_font_helvR14_tf);
        y += FH() + 8; T(24, y, fitText(toLatin(race["Circuit"]["circuitName"] | ""), 380));
        String loc = toLatin(race["Circuit"]["Location"]["locality"] | "");
        String co  = toLatin(race["Circuit"]["Location"]["country"] | "");
        if (co.length()) loc += ", " + co;
        y += FH() + 6; T(24, y, fitText(loc, 380));
      }
      y += 10;
      SF(u8g2_font_helvB14_tf); const int vx = 24 + std::max(TW(LG("Course", "Race")), std::max(TW(LG("Qualif", "Quali")), TW("Sprint"))) + 12;
      auto sess = [&](const char* lab, JsonObject s) {
        if (s.isNull()) return;
        String iso = String((const char*)(s["date"] | "")) + "T" + String((const char*)(s["time"] | "00:00:00Z"));
        time_t tt = parseIsoUTC(iso.c_str());
        SF(u8g2_font_helvB14_tf); int ny = y + FH() + 8;
        if (ny > 474) return;                               // no room left: do not draw off screen
        y = ny; T(24, y, lab);
        SF(u8g2_font_helvR14_tf); T(vx, y, fitText(fmtDateAuto(tt) + (fontStep ? " " : " · ") + shortStatus(fmtLocalHM(tt)), 404 - vx));
      };
      if (fontStep >= 3) {   // very large text: race date only, no label
        String iso = String((const char*)(race["date"] | "")) + "T" + String((const char*)(race["time"] | "00:00:00Z"));
        time_t tt = parseIsoUTC(iso.c_str());
        SF(u8g2_font_helvR14_tf); int ny = y + FH() + 8;
        if (ny <= 474) { y = ny; T(24, y, fitText(fmtShortDate(tt) + " · " + shortStatus(fmtLocalHM(tt)), 380)); }
      } else {
        sess(LG("Course", "Race"), race);
        sess(LG("Qualif", "Quali"), race["Qualifying"].as<JsonObject>());
        sess("Sprint", race["Sprint"].as<JsonObject>());
      }
    }
    // --- Last podium ---
    SF(u8g2_font_helvB18_tf); int hh = FH();
    SF(u8g2_font_helvR14_tf); int rh = FH() + 6;
    int need = hh + 8 + 3 * rh;                                   // space needed for the podium
    if (okL && !lr.isNull() && y + 14 + need <= 474) {
      y = std::max(y + 14, 474 - need);
      SF(u8g2_font_helvB18_tf); y += hh; T(24, y, fitText(fontStep >= 3 ? "Podium" : LG("Dernier podium", "Last podium"), 390)); y += 8;
      SF(u8g2_font_helvR14_tf);
      int k = 0;
      for (JsonObject r : lr["Results"].as<JsonArray>()) {
        if (k++ >= 3) break;
        String s = String((const char*)(r["position"] | "?")) + ". " + toLatin(r["Driver"]["familyName"] | "");
        if (fontStep < 2) s += " (" + toLatin(r["Constructor"]["name"] | "") + ")";
        y += rh; T(24, y, fitText(s, 380));
      }
    }
  }

  // --- Driver standings (always) ---
  JsonArray ds = stand["MRData"]["StandingsTable"]["StandingsLists"][0]["DriverStandings"];
  int yy = 66;
  if (!okS || ds.isNull()) {
    SF(u8g2_font_helvR14_tf);
    for (auto& l : wrapText(String(LG("Indisponible : ", "Unavailable: ")) + toLatin(e2.length() ? e2.c_str() : LG("réponse vide", "empty response")), 330)) { yy += FH() + 6; T(444, yy, l); }
  } else {
    SF(u8g2_font_helvB18_tf);
    const bool noPos = fontStep >= 3;                 // very large text: the order is enough, keep the room for the name
    const int nx = noPos ? 444 : 444 + TW("10") + 12, pw = TW("888") + 12;
    for (JsonObject d : ds) {
      SF(u8g2_font_helvB18_tf); yy += FH() + 10;
      if (yy > 472) break;
      if (!noPos) T(444, yy, String((const char*)(d["position"] | "?")));
      TR(776, yy, String((const char*)(d["points"] | "0")));
      SF(u8g2_font_helvR18_tf); T(nx, yy, fitText(toLatin(d["Driver"]["familyName"] | ""), 776 - pw - nx));
    }
  }
  return true;
}

// ---------- NCAA football (ESPN college-football): conference, favourite team, 3 views ----------
// Slide options: conf = acc | b12 | b10 | sec | p12 | top25 | autres (other FBS teams)
//                view = day (this week's games) | team (favourite team: results + upcoming) | stand (standings / Top 25)
//                team = ESPN abbreviation, tid = ESPN team id (filled by the web page)
struct NcaaConf { const char* id; int group; const char* name; };
static const NcaaConf NCAA_CONF[] = {{"acc", 1, "ACC"}, {"b12", 4, "Big 12"}, {"b10", 5, "Big Ten"}, {"sec", 8, "SEC"}, {"p12", 9, "Pac-12"},
                                     {"top25", 0, "Top 25"}, {"autres", 80, "FBS"}};
static const int NCAA_NCONF = sizeof(NCAA_CONF) / sizeof(NCAA_CONF[0]);
int ncaaConfIdx(const String& c) { for (int i = 0; i < NCAA_NCONF; i++) if (c == NCAA_CONF[i].id) return i; return 5; }
static const char* NCAA_BASE = "https://site.api.espn.com/apis/site/v2/sports/football/college-football";

struct NcaaCache { std::vector<NcaaRow> rows; uint32_t at = 0; };
std::map<String, NcaaCache> ncaaCache;   // "g<group>" (standings) or "poll" (Top 25)

int recPct(const String& r) {   // "8-1" -> win percentage x1000 (for sorting)
  int w = r.toInt(), d = r.indexOf('-'), l = d > 0 ? r.substring(d + 1).toInt() : 0;
  return w + l ? w * 1000 / (w + l) : 0;
}
void ncaaStandEntries(JsonArray entries, int group, std::vector<NcaaRow>& v) {
  for (JsonObject e : entries) {
    NcaaRow r;
    r.ab = (const char*)(e["team"]["abbreviation"] | ""); r.ab.toUpperCase();
    JsonVariant iv = e["team"]["id"]; r.id = iv.is<const char*>() ? String(iv.as<const char*>()) : String(iv.as<long>());
    r.name = toLatin(e["team"]["shortDisplayName"] | (const char*)(e["team"]["displayName"] | ""));
    r.full = (const char*)(e["team"]["displayName"] | (const char*)(e["team"]["shortDisplayName"] | ""));
    r.group = group;
    for (JsonObject st : e["stats"].as<JsonArray>()) {
      String n = st["name"] | "";
      if (n == "overall") r.overall = (const char*)(st["summary"] | (const char*)(st["displayValue"] | ""));
      else if (n == "vs. Conf.") r.conf = (const char*)(st["summary"] | (const char*)(st["displayValue"] | ""));
    }
    if (r.ab.length()) v.push_back(r);
  }
}
// Standings of an ESPN group (conference, or 80 = all FBS split into conferences), cached 30 min
bool ncaaStandings(int group, std::vector<NcaaRow>*& out, String& err, bool skipP5) {
  String key = "g" + String(group) + (skipP5 ? "x" : "");
  NcaaCache& c = ncaaCache[key];
  if (c.at && millis() - c.at < 1800000UL && !c.rows.empty()) { out = &c.rows; return true; }
  JsonDocument f;
  for (JsonObject o : {f["standings"]["entries"][0].to<JsonObject>(), f["children"][0]["standings"]["entries"][0].to<JsonObject>()}) {
    o["team"]["id"] = true; o["team"]["abbreviation"] = true; o["team"]["shortDisplayName"] = true; o["team"]["displayName"] = true;
    o["stats"][0]["name"] = true; o["stats"][0]["summary"] = true; o["stats"][0]["displayValue"] = true;
  }
  f["children"][0]["id"] = true;
  JsonDocument doc(&psAlloc);
  if (!httpJson("https://site.api.espn.com/apis/v2/sports/football/college-football/standings?group=" + String(group), doc, &f, err, UA_BOT)) return false;
  std::vector<NcaaRow> v;
  ncaaStandEntries(doc["standings"]["entries"].as<JsonArray>(), group, v);
  for (JsonObject ch : doc["children"].as<JsonArray>()) {
    JsonVariant iv = ch["id"]; int gid = iv.is<const char*>() ? atoi(iv.as<const char*>()) : iv.as<int>();
    if (skipP5 && (gid == 1 || gid == 4 || gid == 5 || gid == 8 || gid == 9)) continue;   // ACC, Big 12, Big Ten, SEC, Pac-12
    ncaaStandEntries(ch["standings"]["entries"].as<JsonArray>(), gid ? gid : group, v);
  }
  if (v.empty()) { err = LG("classement NCAA vide", "empty NCAA standings"); return false; }
  if (group != 80) std::stable_sort(v.begin(), v.end(), [](const NcaaRow& a, const NcaaRow& b) {
    int pa = recPct(a.conf), pb = recPct(b.conf); if (pa != pb) return pa > pb; return recPct(a.overall) > recPct(b.overall); });
  c.rows = v; c.at = millis(); out = &c.rows;
  return true;
}
// AP Top 25 (or the first poll published), cached 30 min
bool ncaaPoll(std::vector<NcaaRow>*& out, String& err) {
  NcaaCache& c = ncaaCache["poll"];
  if (c.at && millis() - c.at < 1800000UL && !c.rows.empty()) { out = &c.rows; return true; }
  JsonDocument f;
  f["rankings"][0]["type"] = true;
  JsonObject r = f["rankings"][0]["ranks"][0].to<JsonObject>();
  r["current"] = true; r["previous"] = true; r["recordSummary"] = true;
  r["team"]["id"] = true; r["team"]["abbreviation"] = true; r["team"]["location"] = true; r["team"]["name"] = true; r["team"]["nickname"] = true;
  JsonDocument doc(&psAlloc);
  if (!httpJson(String(NCAA_BASE) + "/rankings", doc, &f, err, UA_BOT)) return false;
  JsonArray polls = doc["rankings"].as<JsonArray>();
  JsonObject poll;
  for (JsonObject p : polls) if (String((const char*)(p["type"] | "")) == "ap") { poll = p; break; }
  if (poll.isNull() && polls.size()) poll = polls[0];
  std::vector<NcaaRow> v;
  for (JsonObject k : poll["ranks"].as<JsonArray>()) {
    NcaaRow x;
    x.rank = k["current"] | 0; x.prev = k["previous"] | 0;
    x.overall = (const char*)(k["recordSummary"] | "");
    x.ab = (const char*)(k["team"]["abbreviation"] | ""); x.ab.toUpperCase();
    JsonVariant iv = k["team"]["id"]; x.id = iv.is<const char*>() ? String(iv.as<const char*>()) : String(iv.as<long>());
    x.name = toLatin(k["team"]["location"] | (const char*)(k["team"]["nickname"] | ""));
    x.full = (const char*)(k["team"]["location"] | (const char*)(k["team"]["nickname"] | ""));
    String nn = k["team"]["name"] | ""; if (nn.length()) x.full += " " + nn;
    if (x.ab.length()) v.push_back(x);
  }
  if (v.empty()) { err = LG("classement Top 25 indisponible (hors saison ?)", "Top 25 not available (off-season?)"); return false; }
  c.rows = v; c.at = millis(); out = &c.rows;
  return true;
}
// Team list of a conference choice (web page team picker and id lookup)
bool ncaaTeams(int ci, std::vector<NcaaRow>*& out, String& err) {
  const NcaaConf& C = NCAA_CONF[ci];
  if (C.group == 0) return ncaaPoll(out, err);
  return ncaaStandings(C.group, out, err, C.group == 80);
}

// Paginated table: rank | team | 2 columns (standings: conference, overall / Top 25: record, movement)
void drawNcaaTable(const String& title, const std::vector<NcaaRow>& rows, const String& fav, bool poll) {
  const int P = rowPitch();
  SF(u8g2_font_helvB18_tf); const int asc = u8g2.getFontAscent();
  const int top = 66, head = FH() + 6, per = std::max(1, (480 - top - head) / P);
  const int n = rows.size(), pages = std::max(1, (n + per - 1) / per);
  int page = slidePage % pages; slidePage = page; slidePages = pages;
  String pg; if (pages > 1) { pg = String(page + 1); pg += "/"; pg += String(pages); }
  leagueBar(title, pg);
  SF(u8g2_font_helvR18_tf);
  const int c2 = 776, c1 = c2 - std::max(TW("88-88"), TW(LG("Total", "Overall"))) - 40;
  int y = top + asc + 4;
  TR(c1, y, poll ? LG("Bilan", "Record") : "Conf."); TR(c2, y, poll ? LG("Var.", "Move") : LG("Total", "Overall"));
  for (int xx = 24; xx < 776; xx += 6) cv->drawFastHLine(xx, y + 7, 3, 1);
  y += head;
  for (int k = page * per; k < std::min(n, (page + 1) * per); k++) {
    const NcaaRow& r = rows[k];
    bool me = fav.length() && r.ab == fav;
    if (me) { cv->fillRect(16, y - asc - 5, 768, P - 2, 1); u8g2.setForegroundColor(0); }
    SF(me ? u8g2_font_helvB18_tf : u8g2_font_helvR18_tf);
    TR(78, y, String(poll ? r.rank : k + 1));
    SF(u8g2_font_helvB18_tf);
    T(96, y, fitText(r.name.length() ? r.name : r.ab, c1 - TW("88-88") - 120));
    SF(me ? u8g2_font_helvB18_tf : u8g2_font_helvR18_tf);
    if (poll) {
      TR(c1, y, r.overall);
      String mv = !r.prev || r.prev > 25 ? String(LG("nouv.", "new")) : r.prev == r.rank ? String("=") : String(r.prev > r.rank ? "+" : "-") + String(abs(r.prev - r.rank));
      TR(c2, y, mv);
    } else { TR(c1, y, r.conf); TR(c2, y, r.overall); }
    if (me) u8g2.setForegroundColor(1);
    y += P;
  }
}

bool slideNCAA(JsonObject sl, String& err) {
  const int ci = ncaaConfIdx(sl["conf"] | "top25");
  const NcaaConf& C = NCAA_CONF[ci];
  String view = sl["view"] | "day", team = sl["team"] | "", tid = sl["tid"] | "";
  team.trim(); team.toUpperCase();
  const String confName = ci == 6 ? String(LG("Autres FBS", "Other FBS")) : String(C.name);

  if (view == "stand") {
    std::vector<NcaaRow>* rows = nullptr;
    if (C.group == 0) { if (!ncaaPoll(rows, err)) return false; drawNcaaTable(LG("Top 25 (AP)", "Top 25 (AP)"), *rows, team, true); return true; }
    int group = C.group;
    if (group == 80) {                                     // other FBS: standings of the favourite team's conference
      std::vector<NcaaRow>* all = nullptr;
      if (!team.length() || !ncaaStandings(80, all, err, true)) { if (!ncaaPoll(rows, err)) return false; drawNcaaTable(LG("Top 25 (AP)", "Top 25 (AP)"), *rows, team, true); return true; }
      for (auto& r : *all) if (r.ab == team) group = r.group;
      if (group == 80) { err = String(LG("conférence introuvable pour ", "conference not found for ")) + team; return false; }
    }
    if (!ncaaStandings(group, rows, err, false)) return false;
    drawNcaaTable(confName + LG(" · classement", " · standings"), *rows, team, false);
    return true;
  }

  if (view == "team" && team.length()) {
    if (!tid.length()) {                                   // id not saved by the page: look it up in the conference list
      std::vector<NcaaRow>* rows = nullptr;
      if (ncaaTeams(ci, rows, err)) for (auto& r : *rows) if (r.ab == team) tid = r.id;
      if (!tid.length()) { if (!err.length()) err = String(LG("équipe inconnue : ", "unknown team: ")) + team; return false; }
    }
    std::vector<Game> g, past, up;
    if (!fetchEspn(String(NCAA_BASE) + "/teams/" + tid + "/schedule", g, err)) return false;
    splitGames(g, past, up);
    drawTeamSchedule(past, up, team);
    return true;
  }

  // view == "day": this week's games of the conference (Top 25: ESPN's default scoreboard)
  if (!listCached()) {
    std::vector<Game> g;
    String url = String(NCAA_BASE) + "/scoreboard" + (C.group ? "?groups=" + String(C.group) + "&limit=200" : String(""));
    if (!fetchEspn(url, g, err)) return false;
    sortGames(g);
    if (C.group == 80 && team.length())                    // other FBS: the favourite team's games first
      std::stable_partition(g.begin(), g.end(), [&](const Game& x) { return x.home == team || x.away == team; });
    String sub = confName;
    if (!g.empty()) { sub += " · " + fmtShortDate(g.front().t); if (fmtShortDate(g.back().t) != fmtShortDate(g.front().t)) sub += String(LG(" au ", " to ")) + fmtShortDate(g.back().t); }
    listStore(g, sub);
  }
  drawGameList(listSub, listCache);
  return true;
}

bool slideSports(JsonObject sl, String& err) {
  String lg = sl["league"] | "nhl"; lg.toLowerCase();
  sportsLeague = lg;
  if (lg == "f1") return slideF1(err);
  String team = sl["team"] | ""; team.trim();
  if (lg == "cfl") return slideCFL(team, err);
  if (lg == "ncaa") return slideNCAA(sl, err);
  String sport, league;
  if (!espnLeague(lg, sport, league)) { err = String(LG("ligue inconnue : ", "unknown league: ")) + lg; return false; }
  String base = "https://site.api.espn.com/apis/site/v2/sports/" + sport + "/" + league;

  if (!team.length()) return espnAll(lg, base, err);              // no team: all games

  String tid = team; tid.toLowerCase();
  if (lg == "epl" && !isNumber(tid)) {                            // soccer: ESPN wants the numeric ID
    if (!espnResolveTeam(base, team, tid, err)) return false;
  }
  std::vector<Game> g, past, up;
  if (!fetchEspn(base + "/teams/" + tid + "/schedule", g, err)) return false;
  if (lg == "epl") { String e2; fetchEspn(base + "/teams/" + tid + "/schedule?fixture=true", g, e2); }   // upcoming games
  splitGames(g, past, up);
  String tu = team; tu.toUpperCase();
  drawTeamSchedule(past, up, tu);
  return true;
}

// =====================================================================
// Slide: photo (local .bin or web JPEG/PNG)
// =====================================================================
// ---------- Image decoding (JPEG + PNG) into a gray buffer, then onto the screen ----------
enum { FIT_COVER = 0, FIT_CONTAIN = 1, FIT_TOP = 2 };
int fitMode(JsonObject sl, int def) {
  String f = sl["fit"] | "";
  if (f == "cover") return FIT_COVER;
  if (f == "contain") return FIT_CONTAIN;
  if (f == "top") return FIT_TOP;
  return def;
}
int imgAreaH = H;   // height available for the image (reduced when a caption is reserved)
// Display scale factor (screen / image) for a fit mode
float fitScale(int fit, int iw, int ih) {
  float fw = (float)W / iw, fh = (float)imgAreaH / ih;
  if (fit == FIT_CONTAIN) return std::min(fw, fh);
  if (fit == FIT_TOP) return fw;
  return std::max(fw, fh);
}

static uint8_t* jg = nullptr;
static int jgw = 0, jgh = 0, jmaxx = 0, jmaxy = 0;

int jpegCb(JPEGDRAW* p) {
  const uint8_t* src = (const uint8_t*)p->pPixels;
  for (int y = 0; y < p->iHeight; y++) {
    int yy = p->y + y; if (yy >= jgh) break;
    const uint8_t* row = src + y * p->iWidth;
    for (int x = 0; x < p->iWidth; x++) {
      int xx = p->x + x; if (xx >= jgw) break;
      jg[yy * jgw + xx] = row[x];
    }
  }
  jmaxx = std::max(jmaxx, std::min(jgw, p->x + p->iWidth));    // size actually delivered
  jmaxy = std::max(jmaxy, std::min(jgh, p->y + p->iHeight));
  return 1;
}

// JPEG -> gray. JPEGDEC can only decode a progressive JPEG at 1/8 (and does not say so):
// we detect it and measure the size actually delivered instead of assuming it.
bool decodeJpegGray(uint8_t* buf, size_t len, int fit, GrayImg& out, String& err) {
  if (!jpeg.openRAM(buf, len, jpegCb)) { err = LG("JPEG invalide", "invalid JPEG"); return false; }
  int iw = jpeg.getWidth(), ih = jpeg.getHeight();
  bool prog = jpeg.getJPEGType() == JPEG_MODE_PROGRESSIVE;
  if (iw <= 0 || ih <= 0) { jpeg.close(); err = LG("dimensions JPEG invalides", "invalid JPEG size"); return false; }
  float f = fitScale(fit, iw, ih);
  int s = 1;
  if (prog) s = 8;
  else if (8 * f <= 1.0f) s = 8; else if (4 * f <= 1.0f) s = 4; else if (2 * f <= 1.0f) s = 2;
  int opt = s == 8 ? JPEG_SCALE_EIGHTH : s == 4 ? JPEG_SCALE_QUARTER : s == 2 ? JPEG_SCALE_HALF : 0;
  jgw = (iw + s - 1) / s + 16; jgh = (ih + s - 1) / s + 16;
  jg = (uint8_t*)heap_caps_malloc((size_t)jgw * jgh, MALLOC_CAP_SPIRAM);
  if (!jg) { jpeg.close(); err = String(LG("PSRAM insuffisante (", "not enough PSRAM (")) + String(iw) + "x" + String(ih) + ")"; return false; }
  memset(jg, 255, (size_t)jgw * jgh);
  jmaxx = jmaxy = 0;
  jpeg.setPixelType(EIGHT_BIT_GRAYSCALE);
  int rc = jpeg.decode(0, 0, opt);
  int jerr = jpeg.getLastError();
  jpeg.close();
  if (!rc || jmaxx < 8 || jmaxy < 8) {
    free(jg); jg = nullptr;
    err = String(LG("décodage JPEG échoué (code ", "JPEG decoding failed (code ")) + String(jerr) + ")";
    return false;
  }
  out.px = jg; out.stride = jgw;
  out.w = std::min(jmaxx, (iw + s - 1) / s);     // ignore the padding of the last block
  out.h = std::min(jmaxy, (ih + s - 1) / s);
  jg = nullptr;
  logMsg("[image] JPEG %dx%d%s -> %dx%d", iw, ih, prog ? LG(" progressif (1/8 seulement)", " progressive (1/8 only)") : "", out.w, out.h);
  return true;
}

static GrayImg* pngDst = nullptr;
static uint16_t* pngLine = nullptr;
int pngCb(PNGDRAW* p) {
  PNG* png = (PNG*)p->pUser;
  png->getLineAsRGB565(p, pngLine, PNG_RGB565_LITTLE_ENDIAN, 0x00ffffff);   // transparency blended on white (0xffffffff = no background -> black)
  if (p->y >= pngDst->h) return 1;
  uint8_t* row = pngDst->px + (size_t)p->y * pngDst->stride;
  int n = std::min(p->iWidth, pngDst->w);
  for (int x = 0; x < n; x++) {
    uint16_t c = pngLine[x];
    int r5 = c >> 11, g6 = (c >> 5) & 63, b5 = c & 31;              // 5/6 bits -> 0..255 (white = exactly 255)
    int r = (r5 << 3) | (r5 >> 2), g = (g6 << 2) | (g6 >> 4), b = (b5 << 3) | (b5 >> 2);
    row[x] = (uint8_t)((r * 77 + g * 150 + b * 29) >> 8);
  }
  return 1;
}

// PNG -> gray (full size). PNG_MAX_BUFFERED_PIXELS is raised in build_opt.h.
bool decodePngGray(uint8_t* buf, size_t len, GrayImg& out, String& err) {
  PNG* png = new PNG();                                  // ~70 KB: allocated in PSRAM by malloc
  if (!png) { err = LG("mémoire insuffisante (PNG)", "out of memory (PNG)"); return false; }
  int rc = png->openRAM(buf, len, pngCb);
  if (rc != PNG_SUCCESS) {
    err = rc == PNG_TOO_BIG ? String(LG("PNG trop large (build_opt.h absent ?)", "PNG too wide (build_opt.h missing?)")) : String(LG("PNG invalide (code ", "invalid PNG (code ")) + String(rc) + ")";
    delete png; return false;
  }
  int iw = png->getWidth(), ih = png->getHeight();
  if ((long)iw * ih > 12000000L) { png->close(); delete png; err = String(LG("PNG trop grand (", "PNG too large (")) + String(iw) + "x" + String(ih) + ")"; return false; }
  out.w = iw; out.h = ih; out.stride = iw;
  out.px = (uint8_t*)heap_caps_malloc((size_t)iw * ih, MALLOC_CAP_SPIRAM);
  pngLine = (uint16_t*)heap_caps_malloc((size_t)iw * 2 + 16, MALLOC_CAP_SPIRAM);
  if (!out.px || !pngLine) {
    if (out.px) free(out.px); if (pngLine) free(pngLine);
    out.px = nullptr; pngLine = nullptr; png->close(); delete png;
    err = "PSRAM insuffisante (" + String(iw) + "x" + String(ih) + ")"; return false;
  }
  memset(out.px, 255, (size_t)iw * ih);
  pngDst = &out;
  rc = png->decode(png, 0);
  png->close(); delete png;
  free(pngLine); pngLine = nullptr; pngDst = nullptr;
  if (rc != PNG_SUCCESS) { free(out.px); out.px = nullptr; err = String(LG("décodage PNG échoué (code ", "PNG decoding failed (code ")) + String(rc) + ")"; return false; }
  logMsg("[image] PNG %dx%d", iw, ih);
  return true;
}

void ditherToCanvas(uint8_t* g, bool autoContrast) {
  if (autoContrast) {   // auto-contrast (1 % / 99 %)
    uint32_t hist[256] = {0};
    for (int i = 0; i < W * H; i++) hist[g[i]]++;
    int lo = 0, hi = 255; uint32_t acc = 0, lim = W * H / 100;
    while (lo < 254 && (acc += hist[lo]) < lim) lo++;
    acc = 0;
    while (hi > 1 && (acc += hist[hi]) < lim) hi--;
    if (hi - lo > 16) for (int i = 0; i < W * H; i++) { int v = (g[i] - lo) * 255 / (hi - lo); g[i] = v < 0 ? 0 : v > 255 ? 255 : v; }
  }
  // Floyd-Steinberg
  clearCanvas();
  int16_t* e1 = (int16_t*)calloc(W + 2, sizeof(int16_t));
  int16_t* e2 = (int16_t*)calloc(W + 2, sizeof(int16_t));
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) {
      int v = g[y * W + x] + e1[x + 1];
      int o = v < 128 ? 0 : 255;
      if (!o) cv->drawPixel(x, y, 1);
      int er = v - o;
      e1[x + 2] += er * 7 / 16; e2[x] += er * 3 / 16; e2[x + 1] += er * 5 / 16; e2[x + 2] += er / 16;
    }
    std::swap(e1, e2);
    memset(e2, 0, (W + 2) * sizeof(int16_t));
  }
  free(e1); free(e2);
}

// Scales the image to the screen (area average when shrinking: thin lines are kept), white background.
bool grayToCanvas(GrayImg& im, int fit, bool autoContrast, String& err) {
  uint8_t* g = (uint8_t*)heap_caps_malloc(W * H, MALLOC_CAP_SPIRAM);
  if (!g) { err = LG("PSRAM insuffisante", "not enough PSRAM"); return false; }
  memset(g, 255, W * H);
  float f = fitScale(fit, im.w, im.h);
  int dw = std::max(1, (int)lroundf(im.w * f)), dh = std::max(1, (int)lroundf(im.h * f));
  const int AH = imgAreaH;
  int ox = (W - dw) / 2, oy = fit == FIT_TOP ? (dh < AH ? (AH - dh) / 2 : 0) : (AH - dh) / 2;
  if (f > 1.0f) {   // enlarging: bilinear interpolation (avoids big blocks, e.g. progressive JPEG at 1/8)
    for (int y = 0; y < AH; y++) {
      int dy = y - oy; if (dy < 0 || dy >= dh) continue;
      float fy = std::max(0.0f, (dy + 0.5f) / f - 0.5f); int y0 = std::min((int)fy, im.h - 1), y1 = std::min(y0 + 1, im.h - 1); float ty = fy - y0;
      for (int x = 0; x < W; x++) {
        int dx = x - ox; if (dx < 0 || dx >= dw) continue;
        float fx = std::max(0.0f, (dx + 0.5f) / f - 0.5f); int x0 = std::min((int)fx, im.w - 1), x1 = std::min(x0 + 1, im.w - 1); float tx = fx - x0;
        const uint8_t* r0 = im.px + (size_t)y0 * im.stride; const uint8_t* r1 = im.px + (size_t)y1 * im.stride;
        float v = (r0[x0] * (1 - tx) + r0[x1] * tx) * (1 - ty) + (r1[x0] * (1 - tx) + r1[x1] * tx) * ty;
        g[y * W + x] = (uint8_t)(v + 0.5f);
      }
    }
    ditherToCanvas(g, autoContrast);
    free(g);
    return true;
  }
  for (int y = 0; y < AH; y++) {
    int dy = y - oy; if (dy < 0 || dy >= dh) continue;
    int sy0 = (int)(dy / f), sy1 = std::max(sy0 + 1, std::min(im.h, (int)((dy + 1) / f)));
    if (sy0 >= im.h) continue;
    for (int x = 0; x < W; x++) {
      int dx = x - ox; if (dx < 0 || dx >= dw) continue;
      int sx0 = (int)(dx / f), sx1 = std::max(sx0 + 1, std::min(im.w, (int)((dx + 1) / f)));
      if (sx0 >= im.w) continue;
      uint32_t sum = 0, n = 0;
      for (int yy = sy0; yy < sy1; yy++) {
        const uint8_t* row = im.px + (size_t)yy * im.stride;
        for (int xx = sx0; xx < sx1; xx++) { sum += row[xx]; n++; }
      }
      g[y * W + x] = n ? sum / n : 255;
    }
  }
  ditherToCanvas(g, autoContrast);
  free(g);
  return true;
}

// Detects the format from its signature, decodes and displays
bool decodeGray(uint8_t* buf, size_t len, int fit, GrayImg& im, String& err) {
  if (len < 16) { err = LG("fichier vide", "empty file"); return false; }
  bool ok;
  if (buf[0] == 0xFF && buf[1] == 0xD8) ok = decodeJpegGray(buf, len, fit, im, err);
  else if (buf[0] == 0x89 && buf[1] == 'P' && buf[2] == 'N' && buf[3] == 'G') ok = decodePngGray(buf, len, im, err);
  else if (!memcmp(buf, "GIF8", 4)) { err = LG("format GIF non supporté (JPEG ou PNG seulement)", "GIF not supported (JPEG or PNG only)"); return false; }
  else if (!memcmp(buf, "RIFF", 4) && !memcmp(buf + 8, "WEBP", 4)) { err = LG("format WebP non supporté (JPEG ou PNG seulement)", "WebP not supported (JPEG or PNG only)"); return false; }
  else {
    size_t k = 0; while (k < len && k < 64 && isspace(buf[k])) k++;
    if (k < len && buf[k] == '<') err = LG("l'adresse renvoie une page web, pas une image (prends le lien direct du fichier)", "the address returns a web page, not an image (use the direct file link)");
    else err = LG("format d'image inconnu (JPEG ou PNG seulement)", "unknown image format (JPEG or PNG only)");
    return false;
  }
  return ok;
}

bool imageToCanvas(uint8_t* buf, size_t len, int fit, bool autoContrast, String& err) {
  GrayImg im;
  bool ok = decodeGray(buf, len, fit, im, err);
  if (!ok) return false;
  ok = grayToCanvas(im, fit, autoContrast, err);
  free(im.px);
  return ok;
}

// Caption bar at the bottom of the screen
int captionH() { SF(u8g2_font_helvB14_tf); return FH() + 16; }   // 34 px at normal size
void drawCaption(const String& text) {
  if (!text.length()) return;
  int ch = captionH();
  cv->fillRect(0, H - ch, W, ch, 0);
  cv->drawFastHLine(0, H - ch - 1, W, 1);
  SF(u8g2_font_helvB14_tf);
  TC(W / 2, H - 8 + u8g2.getFontDescent(), fitText(text, W - 30));
}

// reserveCaption: in "whole image" / "top" mode, the image stops above the caption bar
bool showImageUrl(const String& url, int fit, bool autoContrast, String& err, bool reserveCaption) {
  imgAreaH = (reserveCaption && fit != FIT_COVER) ? H - captionH() - 1 : H;
  size_t len = 0;
  uint8_t* buf = httpDownload(url, len, err, 5 * 1024 * 1024);
  if (!buf) { imgAreaH = H; return false; }
  bool ok = imageToCanvas(buf, len, fit, autoContrast, err);
  free(buf);
  imgAreaH = H;
  return ok;
}

// =====================================================================
// League logos (B&W) for the sports header bar
// =====================================================================
std::map<String, LogoBmp> logoCache;
const int LOGO_W = 210, LOGO_H = 50;

// Official logo address from the ESPN API (leagues[0].logos, "default" variant for a light background)
String espnLogoUrl(const String& lg, String& err) {
  String base;
  if (lg == "f1") base = "https://site.api.espn.com/apis/site/v2/sports/racing/f1";
  else {
    String sport, league;
    if (!espnLeague(lg, sport, league)) { err = String(LG("pas de logo ESPN pour ", "no ESPN logo for ")) + leagueName(lg); return ""; }
    base = "https://site.api.espn.com/apis/site/v2/sports/" + sport + "/" + league;
  }
  JsonDocument f;
  f["leagues"][0]["logos"][0]["href"] = true;
  f["leagues"][0]["logos"][0]["rel"] = true;
  JsonDocument doc(&psAlloc);
  if (!httpJson(base + "/scoreboard", doc, &f, err, UA_BOT)) return "";
  String first;
  for (JsonObject l : doc["leagues"][0]["logos"].as<JsonArray>()) {
    String href = l["href"] | "";
    if (!href.length()) continue;
    if (!first.length()) first = href;
    bool dark = false;
    for (JsonVariant r : l["rel"].as<JsonArray>()) if (String((const char*)(r | "")) == "dark") dark = true;
    if (!dark) return href;
  }
  if (!first.length()) err = LG("aucun logo dans la réponse ESPN", "no logo in the ESPN response");
  return first;
}

// Downloads, trims the margins, shrinks and converts to black and white (threshold); kept in memory until reboot
LogoBmp* leagueLogo(const String& lg) {
  LogoBmp& L = logoCache[lg];
  if (L.bits) return &L;
  if (L.failAt && millis() - L.failAt < 3600000UL) return nullptr;   // recent failure: retry in 1 h
  String err, url = espnLogoUrl(lg, err);
  uint8_t* buf = nullptr; size_t len = 0;
  GrayImg g;
  bool ok = url.length() && (buf = httpDownload(url, len, err, 3 * 1024 * 1024)) && decodeGray(buf, len, 1, g, err);
  if (buf) free(buf);
  int x0 = g.w, y0 = g.h, x1 = -1, y1 = -1;
  if (ok) {
    for (int y = 0; y < g.h; y++) for (int x = 0; x < g.w; x++)
      if (g.px[(size_t)y * g.stride + x] < 200) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    if (x1 < 0) { ok = false; err = LG("logo vide (tout blanc ?)", "empty logo (all white?)"); }
  }
  if (!ok) {
    if (g.px) free(g.px);
    L.failAt = millis() | 1;
    logMsg("[logo] %s : %s", leagueName(lg).c_str(), err.c_str());
    return nullptr;
  }
  int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
  float f = std::min((float)LOGO_W / bw, (float)LOGO_H / bh);
  int w = std::max(1, (int)lroundf(bw * f)), h = std::max(1, (int)lroundf(bh * f)), rb = (w + 7) / 8;
  L.bits = (uint8_t*)heap_caps_calloc((size_t)rb * h, 1, MALLOC_CAP_SPIRAM);
  if (!L.bits) { free(g.px); L.failAt = millis() | 1; return nullptr; }
  for (int y = 0; y < h; y++) {
    int sy0 = y0 + (int)(y / f), sy1 = std::max(sy0 + 1, std::min(y1 + 1, y0 + (int)((y + 1) / f)));
    for (int x = 0; x < w; x++) {
      int sx0 = x0 + (int)(x / f), sx1 = std::max(sx0 + 1, std::min(x1 + 1, x0 + (int)((x + 1) / f)));
      uint32_t sum = 0, n = 0;
      for (int yy = sy0; yy < sy1 && yy < g.h; yy++) for (int xx = sx0; xx < sx1 && xx < g.w; xx++) { sum += g.px[(size_t)yy * g.stride + xx]; n++; }
      if (n && sum / n < 150) L.bits[y * rb + x / 8] |= 0x80 >> (x & 7);
    }
  }
  free(g.px);
  L.w = w; L.h = h; L.failAt = 0;
  logMsg("[logo] %s : %dx%d", leagueName(lg).c_str(), w, h);
  return &L;
}

// Minimal sports header bar: league logo (or name), info in the middle, info on the right. Returns the top of the content.
int leagueBar(const String& mid, const String& right) {
  int x = 24;
  LogoBmp* L = leagueLogo(sportsLeague);   // falls back to the league name (e.g. CFL: no ESPN logo)
  if (L) {
    int oy = 6 + (LOGO_H - L->h) / 2, rb = (L->w + 7) / 8;
    for (int y = 0; y < L->h; y++) for (int i = 0; i < L->w; i++)
      if (L->bits[y * rb + i / 8] & (0x80 >> (i & 7))) cv->drawPixel(x + i, oy + y, 1);
    x += L->w + 18;
  } else {
    SF0(u8g2_font_fub25_tf); T(24, 44, leagueName(sportsLeague)); x += TW(leagueName(sportsLeague)) + 18;
  }
  int rw = 0;
  if (right.length()) { SF0(u8g2_font_helvB18_tf); rw = TW(right) + 16; TR(776, 42, right); }
  if (mid.length()) { SF0(u8g2_font_fub25_tf); T(x, 44, fitText(mid, 776 - rw - x)); }
  cv->drawFastHLine(24, 60, 752, 1);
  return 62;
}

bool validName(const String& n) {
  if (!n.length() || n.length() > 60 || !n.endsWith(".bin") || n.indexOf("..") >= 0) return false;
  for (size_t i = 0; i < n.length(); i++) {
    char c = n[i];
    if (!(isalnum((unsigned char)c) || c == '_' || c == '-' || c == '.')) return false;
  }
  return true;
}

std::vector<String> listPhotos() {
  std::vector<String> v;
  File dir = FFat.open("/photos");
  if (!dir) return v;
  File f = dir.openNextFile();
  while (f) {
    String n = f.name();
    int sl = n.lastIndexOf('/'); if (sl >= 0) n = n.substring(sl + 1);
    if (!f.isDirectory() && n.endsWith(".bin")) v.push_back(n);
    f = dir.openNextFile();
  }
  std::sort(v.begin(), v.end(), [](const String& a, const String& b) { return a < b; });
  return v;
}

bool slidePhoto(JsonObject sl, String& err) {
  String src = sl["source"] | "local";
  if (src == "web") {
    std::vector<String> urls;                         // several images = rotation on every pass
    for (JsonVariant v : sl["urls"].as<JsonArray>()) { String u = v | ""; u.trim(); if (u.length()) urls.push_back(u); }
    if (urls.empty()) { String u = sl["url"] | ""; u.trim(); if (u.length()) urls.push_back(u); }
    if (urls.empty()) { err = LG("aucune image web choisie", "no web image selected"); return false; }
    String url = urls[webPhotoIdx++ % urls.size()];
    logMsg("[photo] %s", url.c_str());
    return showImageUrl(url, fitMode(sl, FIT_COVER), true, err, false);
  }
  auto names = listPhotos();
  if (names.empty()) { err = LG("aucune photo locale", "no local photos"); return false; }
  String n = names[photoIdx++ % names.size()];
  File f = FFat.open("/photos/" + n);
  if (!f || f.size() != BIN_SIZE) { err = String(LG("fichier invalide : ", "invalid file: ")) + n; if (f) f.close(); return false; }
  f.read(cv->getBuffer(), BIN_SIZE);
  f.close();
  return true;
}

// =====================================================================
// Slide: note (hand drawing sent by the browser, or text laid out here)
// =====================================================================
// Text: the largest font where everything fits (paragraphs separated by line breaks)
bool slideNote(JsonObject sl, String& err) {
  String mode = sl["mode"] | "draw";
  const bool inv = sl["invert"] | false;
  if (mode == "draw") {
    String n = sl["img"] | "";
    if (!validName(n)) { err = LG("note vide : dessine quelque chose puis enregistre", "empty note: draw something, then save"); return false; }
    File f = FFat.open("/notes/" + n);
    if (!f || f.size() != BIN_SIZE) { err = String(LG("dessin introuvable : ", "drawing not found: ")) + n; if (f) f.close(); return false; }
    f.read(cv->getBuffer(), BIN_SIZE);
    f.close();
  } else {
    String body = toLatin(sl["body"] | "");
    body.replace("\r", "");
    body.trim();
    if (!body.length()) { err = LG("note vide", "empty note"); return false; }
    const bool left = String((const char*)(sl["align"] | "center")) == "left";
    static const uint8_t* const NF[] = {u8g2_font_fub42_tf, u8g2_font_fub35_tf, u8g2_font_fub30_tf, u8g2_font_fub25_tf, u8g2_font_helvB24_tf,
                                        u8g2_font_helvB18_tf, u8g2_font_helvB14_tf, u8g2_font_helvR14_tf, u8g2_font_helvR12_tf, u8g2_font_helvR10_tf};
    const int maxW = 752, maxH = 448;
    std::vector<String> lines;
    int fi = 0, lh = 0, asc = 0;
    for (fi = 0; fi < 10; fi++) {
      SF0(NF[fi]);
      asc = u8g2.getFontAscent(); lh = FH() + std::max(6, FH() / 4);
      lines.clear();
      bool ok = true;
      int start = 0;
      while (start <= (int)body.length()) {                  // paragraph by paragraph
        int e = body.indexOf('\n', start); if (e < 0) e = body.length();
        String para = body.substring(start, e); para.trim();
        if (!para.length()) lines.push_back("");
        else for (auto& l : wrapText(para, maxW)) { if (TW(l) > maxW) ok = false; lines.push_back(l); }
        start = e + 1;
      }
      if (ok && (int)lines.size() * lh - (lh - FH()) <= maxH) break;
      if (fi == 9) { while ((int)lines.size() * lh > maxH && !lines.empty()) lines.pop_back(); for (auto& l : lines) l = fitText(l, maxW); }
    }
    if (fi > 9) fi = 9;
    SF0(NF[fi]);
    int total = (int)lines.size() * lh - (lh - FH());
    // Short note: enlarge the biggest font up to 2.2x to fill the screen
    float k = 1;
    if (fi == 0) {
      int mw = 1; for (auto& l : lines) mw = std::max(mw, TW(l));
      k = std::min(2.2f, std::min((float)maxW / mw, (float)maxH / total));
      if (k < 1.1f) k = 1;
    }
    int y = (H - (int)(total * k)) / 2 + (int)(asc * k);
    for (auto& l : lines) { if (l.length()) bigText(l, NF[fi], k, left ? 24 : 400, y, left); y += (int)(lh * k); }
  }
  if (inv) { uint8_t* b = cv->getBuffer(); for (int i = 0; i < BIN_SIZE; i++) b[i] ^= 0xFF; }
  return true;
}

// Deletes note drawings that are no longer used by any slide
void pruneNotes() {
  if (!fsOk) return;
  std::vector<String> used, gone;
  for (JsonObject s : cfg["slides"].as<JsonArray>()) if (String((const char*)(s["type"] | "")) == "note") used.push_back(s["img"] | "");
  File dir = FFat.open("/notes");
  if (!dir || !dir.isDirectory()) return;
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    String n = f.name(); int k = n.lastIndexOf('/'); if (k >= 0) n = n.substring(k + 1);
    if (std::find(used.begin(), used.end(), n) == used.end()) gone.push_back(n);
    f.close();
  }
  dir.close();
  for (auto& n : gone) { FFat.remove("/notes/" + n); logMsg(LG("[note] dessin supprimé : %s", "[note] drawing deleted: %s"), n.c_str()); }
}

// =====================================================================
// InkyPi-style image sources (no key): NASA APOD, Wikipedia picture of the day,
// comics, newspaper front pages (Freedom Forum)
// =====================================================================
String stripCdata(String s) {
  s.replace("<![CDATA[", ""); s.replace("]]>", "");
  s.replace("&amp;", "&"); s.replace("&quot;", "\""); s.replace("&#39;", "'"); s.replace("&lt;", "<"); s.replace("&gt;", ">");
  s.trim();
  return s;
}

// First <item> (or <entry>) of an RSS/Atom feed: title + 1st image (CDATA or escaped HTML)
bool rssFirstImage(const char* s, String& url, String& title) {
  const char* it = strstr(s, "<item");
  if (!it) it = strstr(s, "<entry");
  if (!it) it = s;
  const char* t = strstr(it, "<title");
  if (t && (t = strchr(t, '>'))) {
    t++;
    const char* e = strstr(t, "</title>");
    if (e) title = stripCdata(String(t, e - t));
  }
  const char* im = strstr(it, "<img");
  const char* im2 = strstr(it, "&lt;img");
  if (!im || (im2 && im2 < im)) im = im2;
  if (!im) return false;
  const char* p = strstr(im, "src=");
  if (!p) return false;
  p += 4;
  if (!strncmp(p, "&quot;", 6)) p += 6; else if (!strncmp(p, "&#34;", 5)) p += 5; else if (*p == '"' || *p == '\'') p++;
  const char* e = p;
  while (*e && *e != '"' && *e != '\'' && *e != '>' && *e != ' ' && strncmp(e, "&quot;", 6) && strncmp(e, "&#34;", 5)) e++;
  url = String(p, e - p);
  url.replace("&amp;", "&");
  return url.startsWith("http");
}

// ---------- NASA: astronomy picture of the day ----------
bool slideApod(JsonObject sl, String& err) {
  JsonDocument f; JsonObject o = f.add<JsonObject>();
  o["media_type"] = true; o["hdurl"] = true; o["url"] = true; o["title"] = true; o["date"] = true;
  JsonDocument doc(&psAlloc);
  if (!httpJson("https://science.nasa.gov/wp-json/wp/v2/apod-basic?per_page=7", doc, &f, err, UA_BOT)) return false;
  for (JsonObject a : doc.as<JsonArray>()) {                 // the most recent one that is an image (not a video)
    if (String((const char*)(a["media_type"] | "")) != "image") continue;
    String u = a["hdurl"] | "";
    if (!u.length()) u = a["url"] | "";
    if (!u.length()) continue;
    if (!showImageUrl(u, fitMode(sl, FIT_COVER), true, err, sl["caption"] | true)) return false;
    if (sl["caption"] | true) drawCaption(toLatin(a["title"] | "") + "  ·  NASA");
    return true;
  }
  err = LG("aucune image APOD récente (seulement des vidéos)", "no recent APOD image (videos only)");
  return false;
}

// ---------- Wikipedia: picture of the day ----------
bool slideWpotd(JsonObject sl, String& err) {
  String lang = EN ? "en" : "fr";  // content follows the screen language
  JsonDocument f;
  f["image"]["title"] = true;
  f["image"]["thumbnail"]["source"] = true;
  f["image"]["image"]["source"] = true;
  f["image"]["image"]["width"] = true;
  f["image"]["description"]["text"] = true;
  time_t now = time(nullptr);
  for (int back = 0; back < 3; back++) {                     // the picture of the day may not be published early in the morning
    time_t t = now - (time_t)back * 86400;
    struct tm lt; localtime_r(&t, &lt);
    char d[16]; strftime(d, sizeof(d), "%Y/%m/%d", &lt);
    for (int k = 0; k < 2; k++) {
      String wl = k == 0 ? lang : String("en");
      if (k == 1 && lang == "en") break;
      JsonDocument doc(&psAlloc);
      String e;
      if (!httpJson("https://" + wl + ".wikipedia.org/api/rest_v1/feed/featured/" + d, doc, &f, e, UA_BOT)) { err = e; continue; }
      JsonObject im = doc["image"];
      if (im.isNull()) { err = LG("pas d'image du jour", "no picture of the day"); continue; }
      String src = im["thumbnail"]["source"] | "";
      int ow = im["image"]["width"] | 0;
      int p = src.lastIndexOf("px-"), q = p > 0 ? src.lastIndexOf('/', p) : -1;
      if (q > 0 && ow >= 1280) src = src.substring(0, q + 1) + "1280" + src.substring(p);   // 1280 px thumbnail
      if (!src.length()) src = im["image"]["source"] | "";
      if (!src.length()) { err = LG("image du jour sans fichier", "picture of the day without a file"); continue; }
      if (!showImageUrl(src, fitMode(sl, FIT_COVER), true, err, sl["caption"] | true)) return false;
      if (sl["caption"] | true) {
        String cap = toLatin(im["description"]["text"] | "");
        if (!cap.length()) { cap = toLatin(im["title"] | ""); cap.replace("File:", ""); cap.replace("Fichier:", ""); }
        drawCaption(cap);
      }
      return true;
    }
  }
  return false;
}

// ---------- Comics (like InkyPi) ----------
struct ComicSrc { const char* id; const char* name; const char* feed; };
static const ComicSrc COMICS[] = {
  {"xkcd", "XKCD", "https://xkcd.com/info.0.json"},
  {"smbc", "SMBC", "https://www.smbc-comics.com/comic/rss"},
  {"pbf",  "Perry Bible Fellowship", "https://pbfcomics.com/feed/"},
  {"qc",   "Questionable Content", "https://www.questionablecontent.net/QCRSS.xml"},
  {"cnh",  "Cyanide & Happiness", "https://explosm-1311.appspot.com/"},
};

bool slideComic(JsonObject sl, String& err) {
  String id = sl["comic"] | "xkcd";
  const ComicSrc* c = &COMICS[0];
  for (auto& x : COMICS) if (id == x.id) c = &x;
  String url, title;
  if (!strcmp(c->id, "xkcd")) {
    JsonDocument f; f["img"] = true; f["safe_title"] = true; f["num"] = true;
    JsonDocument doc;
    if (!httpJson(c->feed, doc, &f, err, UA_BOT)) return false;
    url = doc["img"] | "";
    title = "XKCD " + String(doc["num"] | 0) + " : " + toLatin(doc["safe_title"] | "");
  } else {
    size_t len = 0;
    uint8_t* buf = httpDownload(c->feed, len, err, 1024 * 1024);
    if (!buf) return false;
    String t;
    bool ok = rssFirstImage((const char*)buf, url, t);   // httpDownload ends the buffer with a \0
    free(buf);
    if (!ok) { err = String(LG("image introuvable dans le flux ", "no image found in the feed ")) + String(c->name); return false; }
    title = c->name;
    if (t.length()) { title += " : "; title += toLatin(t.c_str()); }
  }
  if (!url.length()) { err = LG("adresse d'image vide", "empty image address"); return false; }
  logMsg("[comic] %s", url.c_str());
  if (!showImageUrl(url, fitMode(sl, FIT_CONTAIN), false, err, sl["caption"] | true)) return false;
  if (sl["caption"] | true) drawCaption(title);
  return true;
}

// ---------- Newspaper front page (Freedom Forum, like InkyPi) ----------
bool slideNewspaper(JsonObject sl, String& err) {
  String slug = sl["paper"] | "CAN_MG";
  slug.trim(); slug.toUpperCase();
  if (!slug.length()) { err = LG("aucun journal choisi", "no newspaper selected"); return false; }
  time_t now = time(nullptr);
  for (int d : {1, 0, -1, -2}) {                             // time zones: tomorrow, today, yesterday, the day before
    time_t t = now + (time_t)d * 86400;
    struct tm lt; localtime_r(&t, &lt);
    String url = "https://cdn.freedomforum.org/dfp/jpg" + String(lt.tm_mday) + "/lg/" + slug + ".jpg";
    String e;
    if (showImageUrl(url, fitMode(sl, FIT_TOP), true, e, false)) return true;
    err = e;
  }
  err = String(LG("une introuvable (", "front page not found (")) + err + ")";
  return false;
}

// =====================================================================
// Display
// =====================================================================
// Screen refresh, inspired by E-Ink Studio: an identical image is not redrawn, a small change uses the fast partial
// refresh (~1.6 s, no flashing) from the last image shown, and a full refresh (~4.2 s) cleans the screen regularly.
// The controller loses its memory in deep sleep, so the previous image is rewritten from PSRAM before each partial.
#define PARTIAL_MAX        6                    // full refresh after 6 partials in a row
#define PARTIAL_MAX_AGE    3600000UL            // ... or 1 h after the last full refresh
#define PARTIAL_MAX_CHANGE (W * H * 3 / 10)     // full refresh if more than 30 % of the pixels change
#define PARTIAL_MAX_WEAR   (W * H)              // ... or if the partials changed 100 % of the screen in total
uint8_t* prevFrame   = nullptr;   // last image shown (PSRAM, 1 = black like the canvas)
bool     prevValid   = false;     // false = screen content unknown (boot): next refresh is full
bool     prevPhoto   = false;     // last image was a photo (dithered): next refresh is full
bool     framePhoto  = false;     // image being pushed is a photo (set by showSlide)
uint8_t  partialRun  = 0;         // partials since the last full refresh
uint32_t partialWear = 0;         // pixels changed by these partials
uint32_t lastFullAt  = 0;
uint32_t renderMs    = 0;         // time to fetch and draw the slide (set by showSlide)
uint32_t nFull = 0, nPartial = 0, nSkip = 0;
struct PushInfo { char kind = 0; uint32_t data = 0, write = 0, epd = 0, changed = 0; String why; } lastPush;   // kind: F full, P partial, S skipped

void pushFrame(bool allowPartial) {
  const size_t N = (size_t)W * H / 8;
  const uint8_t* buf = cv->getBuffer();
  if (!prevFrame) prevFrame = (uint8_t*)heap_caps_malloc(N, MALLOC_CAP_SPIRAM);
  const bool known = prevValid && prevFrame;
  uint32_t changed = 0;
  if (known) {
    const uint32_t* a = (const uint32_t*)buf; const uint32_t* b = (const uint32_t*)prevFrame;
    for (size_t i = 0; i < N / 4; i++) changed += __builtin_popcount(a[i] ^ b[i]);
  }
  lastPush.data = renderMs; renderMs = 0;
  lastPush.changed = changed;
  if (known && allowPartial && changed == 0) {                 // identical image: nothing to redraw
    lastPush.kind = 'S'; lastPush.write = lastPush.epd = 0; lastPush.why = "";
    nSkip++;
    logMsg(LG("[écran] image identique, pas de rafraîchissement", "[screen] same image, no refresh"));
    return;
  }
  const char* why = nullptr;                                   // reason for a full refresh (nullptr = partial allowed)
  if (!allowPartial)                                       why = LG("affichage demandé", "requested");
  else if (!(cfg["fast"] | true))                          why = LG("rapide désactivé", "fast refresh off");
  else if (!known)                                         why = LG("écran inconnu", "unknown screen");
  else if (framePhoto || prevPhoto)                        why = LG("photo", "photo");
  else if (partialRun >= PARTIAL_MAX)                      why = LG("nettoyage (6 partiels)", "cleanup (6 partials)");
  else if (millis() - lastFullAt >= PARTIAL_MAX_AGE)       why = LG("nettoyage (1 h)", "cleanup (1 h)");
  else if (changed > (uint32_t)PARTIAL_MAX_CHANGE)         why = LG("gros changement", "large change");
  else if (partialWear + changed > (uint32_t)PARTIAL_MAX_WEAR) why = LG("nettoyage (usure)", "cleanup (wear)");
  uint32_t t1 = millis();
  if (why) {                                                   // same sequence as GxEPD2_BW::display(false)
    display.epd2.writeImageForFullRefresh(buf, 0, 0, W, H, true);
    lastPush.write = millis() - t1; t1 = millis();
    display.epd2.refresh(false);
    lastPush.epd = millis() - t1;
    lastPush.kind = 'F'; lastPush.why = why;
    partialRun = 0; partialWear = 0; lastFullAt = millis(); nFull++;
  } else {
    display.epd2.writeImageToPrevious(prevFrame, 0, 0, W, H, true);   // what the screen shows now
    display.epd2.writeImage(buf, 0, 0, W, H, true);                   // the new image
    lastPush.write = millis() - t1; t1 = millis();
    display.epd2.refresh(true);
    lastPush.epd = millis() - t1;
    lastPush.kind = 'P'; lastPush.why = "";
    partialRun++; partialWear += changed; nPartial++;
  }
  display.hibernate();
  if (prevFrame) { memcpy(prevFrame, buf, N); prevValid = true; }
  prevPhoto = framePhoto;
  renderCount++;
  lastUpd = nowHM();   // shown in the web UI settings (footer toggle)
  logMsg(LG("[écran] %s%s%s : données %lu ms, envoi %lu ms, écran %lu ms, %lu %% des pixels changés",
            "[screen] %s%s%s: data %lu ms, send %lu ms, screen %lu ms, %lu %% of pixels changed"),
         why ? LG("complet", "full") : LG("partiel", "partial"), why ? " (" : "", why ? (String(why) + ")").c_str() : "",
         (unsigned long)lastPush.data, (unsigned long)lastPush.write, (unsigned long)lastPush.epd,
         known ? (unsigned long)(changed * 100UL / ((uint32_t)W * H)) : 100UL);
}
void pushCanvas() { framePhoto = false; pushFrame(false); }   // status and error screens: always a full refresh

void statusScreen(const String& big, const String& msg, const String& foot) {
  clearCanvas();
  header(LG("Cadre e-ink", "E-ink frame"));
  SF(u8g2_font_helvB24_tf); TC(400, 160, big);
  SF(u8g2_font_helvR18_tf);
  int y = 215;
  for (auto& l : wrapText(toLatin(msg.c_str()), 700)) { if (y > 400) break; TC(400, y, l); y += 30; }
  SF(u8g2_font_helvB18_tf); TC(400, 440, foot);
}

String slideLabel(JsonObject s) {
  String t = s["type"] | "";
  if (t == "photo") { String src = s["source"] | "local"; if (src != "local" && src != "web") t = src; }   // image sources of the Photo slide
  String l = t == "weather" ? LG("Météo", "Weather") : t == "countdown" ? LG("Compte à rebours", "Countdown") : t == "onthisday" ? LG("Ce jour-là", "On this day") :
             t == "stocks" ? LG("Bourse", "Stocks") : t == "sports" ? "Sports" : t == "photo" ? "Photo" :
             t == "apod" ? LG("NASA, image du jour", "NASA picture of the day") : t == "wpotd" ? LG("Wikipédia, image du jour", "Wikipedia picture of the day") :
             t == "comic" ? LG("Bande dessinée", "Comic") : t == "newspaper" ? LG("Une du journal", "Newspaper front page") : t == "note" ? "Note" : t;
  if (t == "sports") {
    String lg = s["league"] | ""; l += " " + leagueName(lg);
    String tm = s["team"] | ""; tm.toUpperCase();
    if (lg != "f1") { if (tm.length()) { l += " "; l += tm; } else l += LG(" (tous)", " (all)"); }
  }
  if (t == "countdown") {
    String tt = s["title"] | ""; int fi = feteIndex(s["fete"] | "");
    if (!tt.length() && fi >= 0) tt = feteName(fi);
    if (!tt.length()) { JsonObject cf = customFete(s["fete"] | ""); if (!cf.isNull()) tt = (const char*)(cf["name"] | ""); }
    l += ": " + tt;
  }
  if (t == "photo") l += String((const char*)(s["source"] | "local")) == "web" ? " (web)" : LG(" (locales)", " (local)");
  if (t == "comic") { String c = s["comic"] | "xkcd"; c.toUpperCase(); l += " " + c; }
  if (t == "newspaper") { String c = s["paper"] | ""; c.toUpperCase(); l += " " + c; }
  return l;
}

bool renderSlide(JsonObject s, String& err) {
  String t = s["type"] | "";
  if (t == "photo") { String src = s["source"] | "local"; if (src == "apod" || src == "wpotd" || src == "comic" || src == "newspaper") t = src; }
  clearCanvas();
  if (t == "weather")   return slideWeather(s, err);
  if (t == "countdown") return slideCountdown(s, err);
  if (t == "onthisday") return slideOnThisDay(s, err);
  if (t == "stocks")    return slideStocks(s, err);
  if (t == "sports")    return slideSports(s, err);
  if (t == "photo")     return slidePhoto(s, err);
  if (t == "apod")      return slideApod(s, err);
  if (t == "wpotd")     return slideWpotd(s, err);
  if (t == "comic")     return slideComic(s, err);
  if (t == "newspaper") return slideNewspaper(s, err);
  if (t == "note")      return slideNote(s, err);
  err = String(LG("type inconnu : ", "unknown type: ")) + t;
  return false;
}

String ipStr() { return apMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString(); }

// skipOnFail = normal rotation (inactive/failing slides are skipped)
// otherwise = "Show now": shows the requested slide or the error on screen
// page = slide page (long game lists), only applies to the 1st slide tried
void showSlide(int start, bool skipOnFail, int page) {
  JsonArray sl = cfg["slides"];
  int n = sl.size();
  slidePage = 0; slidePages = 1;
  if (n == 0) {
    statusScreen(LG("Aucune diapo", "No slides"), LG("Ajoute des diapos dans l'interface web.", "Add slides in the web page."), "http://" + ipStr());
    pushCanvas(); curSlide = -1; nextSwitch = millis() + 600000UL; return;
  }
  if (start < 0) start = 0;
  start %= n;
  int tried = 0;
  for (int a = 0; a < n; a++) {
    int i = (start + a) % n;
    JsonObject s = sl[i];
    if (skipOnFail && !(s["on"] | true)) continue;
    tried++;
    String err;
    uint32_t t0 = millis();
    slidePage = (a == 0) ? page : 0;
    slidePages = 1;
    renderingSlide = i;
    fontStep = 2 + constrain((int)(s["text"] | 0), 0, 2);   // 0 normal (+2 steps), 1 large (+3), 2 extra large (+4)
    bool ok = renderSlide(s, err);
    fontStep = 0;                                     // status and error screens always at normal size
    renderingSlide = -1;
    if (ok) {
      renderMs = millis() - t0;
      framePhoto = String((const char*)(s["type"] | "")) == "photo";   // photos (all sources) are dithered: full refresh
      pushFrame(skipOnFail);                            // rotation: partial allowed; "Show now": full refresh
      curSlide = i; curLabel = slideLabel(s);
      if (slidePages > 1) curLabel += " (" + String(slidePage + 1) + "/" + String(slidePages) + ")";
      int d = s["dur"] | 10;
      uint32_t ms = (uint32_t)std::max(1, d) * 60000UL;
      if (slidePages > 1) ms = std::max<uint32_t>(120000, ms / slidePages);   // duration shared between the pages
      nextSwitch = millis() + ms;
      logMsg(LG("[diapo] %d %s OK (%lu ms)", "[slide] %d %s OK (%lu ms)"), i + 1, curLabel.c_str(), millis() - t0);
      return;
    }
    slidePage = 0; slidePages = 1;
    lastError = "[" + nowHM() + "] " + slideLabel(s) + " : " + err;
    logMsg(LG("[diapo] %d ERREUR %s", "[slide] %d ERROR %s"), i + 1, lastError.c_str());
    if (!skipOnFail) {
      statusScreen(LG("Erreur", "Error"), slideLabel(s) + " : " + err, "http://" + ipStr());
      pushCanvas(); curSlide = i; curLabel = slideLabel(s); nextSwitch = millis() + 120000UL;
      return;
    }
  }
  if (tried == 0) statusScreen(LG("Aucune diapo active", "No active slides"), LG("Active au moins une diapo dans l'interface web.", "Turn on at least one slide in the web page."), "http://" + ipStr());
  else            statusScreen(LG("Aucune diapo n'a pu s'afficher", "No slide could be displayed"), lastError, "http://" + ipStr());
  pushCanvas();
  curSlide = start; curLabel = LG("erreur", "error");
  nextSwitch = millis() + 300000UL;   // retry in 5 min
}

// =====================================================================
// Configuration
// =====================================================================
void defaultConfig() {
  cfg.clear();
  cfg["wifi_ssid"] = DEF_WIFI_SSID;
  cfg["wifi_pass"] = DEF_WIFI_PASS;
  cfg["city"] = "Châteauguay";
  cfg["lat"] = 45.38;
  cfg["lon"] = -73.75;
  cfg["tz"] = "EST5EDT,M3.2.0,M11.1.0";
  cfg["footer"] = true;
  cfg["fast"] = true;
  JsonArray s = cfg["slides"].to<JsonArray>();
  JsonObject o;
  o = s.add<JsonObject>(); o["type"] = "weather";   o["on"] = true;  o["dur"] = 10;
  o = s.add<JsonObject>(); o["type"] = "countdown"; o["on"] = true;  o["dur"] = 5;  o["fete"] = "noel";
  o = s.add<JsonObject>(); o["type"] = "onthisday"; o["on"] = true;  o["dur"] = 10; o["lang"] = "fr";
  o = s.add<JsonObject>(); o["type"] = "stocks";    o["on"] = true;  o["dur"] = 5;  o["symbols"] = "^GSPC,^GSPTSE,AAPL,BTC-USD";
  o = s.add<JsonObject>(); o["type"] = "sports";    o["on"] = true;  o["dur"] = 10; o["league"] = "nhl"; o["team"] = "mtl";
  o = s.add<JsonObject>(); o["type"] = "sports";    o["on"] = true;  o["dur"] = 10; o["league"] = "f1";  o["team"] = "";
  o = s.add<JsonObject>(); o["type"] = "photo";     o["on"] = true;  o["dur"] = 15; o["source"] = "web"; o["url"] = "https://picsum.photos/800/480";
  o = s.add<JsonObject>(); o["type"] = "photo";     o["on"] = false; o["dur"] = 15; o["source"] = "local"; o["url"] = "";
}

void saveConfig();
bool loadConfig() {
  File f = FFat.open("/config.json");
  if (!f) return false;
  DeserializationError e = deserializeJson(cfg, f);
  f.close();
  if (e || !cfg["slides"].is<JsonArray>()) return false;
  // 2.0: NASA, Wikipedia, comic and newspaper are sources of the Photo slide
  bool mig = false;
  for (JsonObject s : cfg["slides"].as<JsonArray>()) {
    String t = s["type"] | "";
    if (t == "apod" || t == "wpotd" || t == "comic" || t == "newspaper") { s["type"] = "photo"; s["source"] = t; mig = true; }
  }
  if (mig) { saveConfig(); Serial.println("[cfg] image slides moved into Photo"); }
  return true;
}

void saveConfig() {
  File f = FFat.open("/config.json", FILE_WRITE);
  if (!f) { Serial.println("[cfg] write failed"); return; }
  serializeJson(cfg, f);
  f.close();
}

void applyTz() {
  configTzTime(cfg["tz"] | "EST5EDT,M3.2.0,M11.1.0", "ca.pool.ntp.org", "time.cloudflare.com", "pool.ntp.org");
}

// =====================================================================
// Web server
// =====================================================================
void sendJson(int code, JsonDocument& d) { String s; serializeJson(d, s); server.send(code, "application/json", s); }

void hConfigGet() {
  JsonDocument d = cfg;
  d["wifi_pass"] = "";
  sendJson(200, d);
}

void hConfigPost() {
  JsonDocument in;
  if (deserializeJson(in, server.arg("plain")) || !in["slides"].is<JsonArray>()) {
    server.send(400, "text/plain", LG("JSON invalide", "invalid JSON")); return;
  }
  String newPass = in["wifi_pass"] | "";
  if (!newPass.length()) in["wifi_pass"] = String((const char*)(cfg["wifi_pass"] | ""));
  for (JsonObject s : in["slides"].as<JsonArray>()) {
    int d = s["dur"] | 10;
    s["dur"] = constrain(d, 1, 1440);
    if (!s["on"].is<bool>()) s["on"] = true;
  }
  bool wifiChanged = String((const char*)(in["wifi_ssid"] | "")) != String((const char*)(cfg["wifi_ssid"] | "")) ||
                     String((const char*)(in["wifi_pass"] | "")) != String((const char*)(cfg["wifi_pass"] | ""));
  bool tzChanged = String((const char*)(in["tz"] | "")) != String((const char*)(cfg["tz"] | ""));
  cfg = in;
  EN = String((const char*)(cfg["lang"] | "fr")) == "en";
  saveConfig();
  if (tzChanged && !apMode) applyTz();
  if (wifiChanged) rebootAt = millis() + 1500;
  if (curSlide >= (int)cfg["slides"].size()) curSlide = -1;
  listCacheSlide = -1;
  logMsg(LG("[config] enregistrée : %d diapos", "[config] saved: %d slides"), (int)cfg["slides"].size());
  pruneNotes();
  server.send(200, "application/json", wifiChanged ? "{\"ok\":true,\"reboot\":true}" : "{\"ok\":true}");
}

void hStatus() {
  JsonDocument d;
  d["slide"] = curSlide;
  d["label"] = curLabel;
  d["next_s"] = nextSwitch ? std::max(0L, (long)(int32_t)(nextSwitch - millis()) / 1000) : 0;
  d["renders"] = renderCount;
  d["upd"] = lastUpd;
  d["ip"] = ipStr();
  d["ap"] = apMode;
  d["rssi"] = apMode ? 0 : WiFi.RSSI();
  d["wifiDrops"] = wifiDrops;
  d["wdRestarts"] = rtcWdRestarts;
  d["heap"] = ESP.getFreeHeap();
  d["psram"] = ESP.getFreePsram();
  d["fs_used"] = fsOk ? (uint32_t)FFat.usedBytes() : 0;
  d["fs_total"] = fsOk ? (uint32_t)FFat.totalBytes() : 0;
  d["error"] = lastError;
  d["uptime"] = millis() / 1000;
  d["fw"] = FW_VERSION;
  d["page"] = slidePage + 1;
  d["pages"] = slidePages;
  d["ota"] = otaBusy;
  if (lastPush.kind) {                                 // last screen refresh (ⓘ menu)
    JsonObject p = d["push"].to<JsonObject>();
    p["k"] = String(lastPush.kind); p["why"] = lastPush.why;
    p["data"] = lastPush.data; p["write"] = lastPush.write; p["epd"] = lastPush.epd;
    p["chg"] = prevValid ? (uint32_t)(lastPush.changed * 1000ULL / ((uint32_t)W * H)) : 1000;   // per mille
    p["nF"] = nFull; p["nP"] = nPartial; p["nS"] = nSkip;
  }
  struct tm t;
  if (getLocalTime(&t, 5)) { char b[24]; strftime(b, sizeof(b), "%Y-%m-%d %H:%M:%S", &t); d["time"] = b; }
  sendJson(200, d);
}

// Team list of a league, from the same source as the firmware (codes guaranteed valid)
std::map<String, String> teamsCache;   // league -> JSON [{c:code, n:name}]
void hTeams() {
  String lg = server.arg("league"); lg.toLowerCase();
  if (lg == "ncaa") {                                      // NCAA: teams of one conference choice, with ESPN ids
    String err; std::vector<NcaaRow>* rows = nullptr;
    if (!ncaaTeams(ncaaConfIdx(server.arg("conf")), rows, err)) { server.send(502, "text/plain", err); return; }
    std::vector<NcaaRow> v = *rows;
    std::sort(v.begin(), v.end(), [](const NcaaRow& a, const NcaaRow& b) { return a.full < b.full; });
    JsonDocument out; JsonArray a = out.to<JsonArray>();
    for (auto& r : v) { JsonObject e = a.add<JsonObject>(); e["c"] = r.ab; e["n"] = r.full; e["i"] = r.id; }
    String js; serializeJson(out, js);
    server.send(200, "application/json", js);
    return;
  }
  auto it = teamsCache.find(lg);
  if (it != teamsCache.end()) { server.send(200, "application/json", it->second); return; }
  std::vector<std::pair<String, String>> list;   // name, code
  String err;
  if (lg == "cfl") {
    JsonDocument f; JsonObject o = f.add<JsonObject>();
    o["abbreviation"] = true; o["name"] = true; o["clubname"] = true;
    JsonDocument doc(&psAlloc);
    if (!httpJson(String(CFL_API) + "/teams", doc, &f, err, UA_BOT)) { server.send(502, "text/plain", err); return; }
    for (JsonObject t : doc.as<JsonArray>()) {
      String ab = t["abbreviation"] | ""; ab.toUpperCase();
      String club = t["clubname"] | "", nm = t["name"] | "";
      if (!ab.length()) continue;
      String full = nm;
      if (club.length() && club.indexOf(nm) < 0) full = club + " " + nm;
      else if (club.length()) full = club;
      list.push_back({full, ab});
    }
  } else {
    String sport, league;
    if (!espnLeague(lg, sport, league)) { server.send(400, "text/plain", LG("ligue inconnue", "unknown league")); return; }
    JsonDocument filter;
    filter["sports"][0]["leagues"][0]["teams"][0]["team"]["abbreviation"] = true;
    filter["sports"][0]["leagues"][0]["teams"][0]["team"]["displayName"] = true;
    JsonDocument doc(&psAlloc);
    String url = "https://site.api.espn.com/apis/site/v2/sports/" + sport + "/" + league + "/teams?limit=100";
    if (!httpJson(url, doc, &filter, err, UA_BOT)) { server.send(502, "text/plain", err); return; }
    for (JsonObject t : doc["sports"][0]["leagues"][0]["teams"].as<JsonArray>()) {
      String ab = t["team"]["abbreviation"] | ""; ab.toUpperCase();
      String nm = toLatin(t["team"]["displayName"] | "");
      if (ab.length()) list.push_back({nm.length() ? nm : ab, ab});
    }
  }
  if (list.empty()) { server.send(502, "text/plain", LG("liste d'équipes vide", "empty team list")); return; }
  std::sort(list.begin(), list.end(), [](const std::pair<String, String>& a, const std::pair<String, String>& b) { return a.first < b.first; });
  JsonDocument out; JsonArray a = out.to<JsonArray>();
  for (auto& t : list) { JsonObject e = a.add<JsonObject>(); e["c"] = t.second; e["n"] = t.first; }
  String js; serializeJson(out, js);
  teamsCache[lg] = js;
  server.send(200, "application/json", js);
}

void hLogs() {
  JsonDocument d;
  JsonArray a = d.to<JsonArray>();
  for (int k = 0; k < logCount; k++) a.add(logBuf[(logHead - logCount + k + LOG_N) % LOG_N]);
  sendJson(200, d);
}

void hPhotos() {
  JsonDocument d;
  JsonArray a = d["files"].to<JsonArray>();
  for (auto& n : listPhotos()) { JsonObject o = a.add<JsonObject>(); o["name"] = n; }
  sendJson(200, d);
}

void hPhotoGet() {
  String n = server.arg("name");
  if (!validName(n)) { server.send(400, "text/plain", LG("nom invalide", "invalid name")); return; }
  File f = FFat.open(String(server.uri() == "/api/note" ? "/notes/" : "/photos/") + n);
  if (!f) { server.send(404, "text/plain", LG("introuvable", "not found")); return; }
  server.streamFile(f, "application/octet-stream");
  f.close();
}

void hPhotoDel() {
  String n = server.arg("name");
  if (!validName(n)) { server.send(400, "text/plain", LG("nom invalide", "invalid name")); return; }
  FFat.remove("/photos/" + n);
  server.send(200, "application/json", "{\"ok\":true}");
}

File upFile; String upPath, upErr; bool upOk = false;
void hUploadData() {
  HTTPUpload& u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    upOk = false; upErr = "";
    String n = u.filename;
    const bool isNote = server.uri() == "/api/note";
    if (!validName(n)) n = String(isNote ? "note_" : "photo_") + String(millis()) + ".bin";
    upPath = String(isNote ? "/notes/" : "/photos/") + n;
    upFile = FFat.open(upPath, FILE_WRITE);
    if (!upFile) upErr = LG("écriture impossible (stockage plein ?)", "write failed (storage full?)");
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (upFile) upFile.write(u.buf, u.currentSize);
  } else if (u.status == UPLOAD_FILE_END) {
    if (upFile) {
      upFile.close();
      if (u.totalSize != BIN_SIZE) { FFat.remove(upPath); upErr = String(LG("taille invalide (", "invalid size (")) + String(u.totalSize) + LG(" octets)", " bytes)"); }
      else upOk = true;
    }
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    if (upFile) { upFile.close(); FFat.remove(upPath); }
    upErr = LG("envoi annulé", "upload aborted");
  }
}
void hUploadDone() {
  if (upOk) server.send(200, "application/json", "{\"ok\":true}");
  else server.send(400, "text/plain", upErr.length() ? upErr : String(LG("échec", "failed")));
}

void hBmp() {   // screen preview (1-bit BMP)
  const uint32_t rowB = W / 8, img = rowB * H, off = 62, fsz = off + img;
  uint8_t h[62] = {0};
  auto le32 = [&](int o, uint32_t v) { h[o] = v; h[o + 1] = v >> 8; h[o + 2] = v >> 16; h[o + 3] = v >> 24; };
  h[0] = 'B'; h[1] = 'M'; le32(2, fsz); le32(10, off);
  le32(14, 40); le32(18, W); le32(22, H); h[26] = 1; h[28] = 1;
  le32(34, img); le32(38, 2835); le32(42, 2835); le32(46, 2); le32(50, 2);
  h[54] = 0xFF; h[55] = 0xFF; h[56] = 0xFF;          // index 0 = white, index 1 = black
  server.setContentLength(fsz);
  server.send(200, "image/bmp", "");
  server.sendContent((const char*)h, 62);
  static uint8_t chunk[W / 8 * 20];
  const uint8_t* buf = cv->getBuffer();
  for (int y = H - 1; y >= 0; ) {
    int k = 0;
    while (k < 20 && y >= 0) { memcpy(chunk + k * rowB, buf + y * rowB, rowB); k++; y--; }
    server.sendContent((const char*)chunk, k * rowB);
  }
}

// ---------- OTA through the web page ----------
String otaErr; bool otaOk = false;
void hOtaData() {
  HTTPUpload& u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    otaOk = false; otaErr = ""; otaBusy = true;
    String n = u.filename; n.toLowerCase();
    Serial.printf("[ota] web: %s\n", u.filename.c_str());
    if (!n.endsWith(".bin") || n.indexOf("merged") >= 0 || n.indexOf("bootloader") >= 0 || n.indexOf("partitions") >= 0) {
      otaErr = LG("mauvais fichier : envoie CadreEink.ino.bin", "wrong file: send CadreEink.ino.bin"); return;
    }
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) otaErr = String("begin : ") + Update.errorString();
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (!otaErr.length() && Update.write(u.buf, u.currentSize) != u.currentSize)
      otaErr = String(LG("écriture : ", "write: ")) + Update.errorString();   // e.g. "Magic byte is wrong" = not an ESP32 firmware
  } else if (u.status == UPLOAD_FILE_END) {
    if (otaErr.length()) Update.abort();
    else if (Update.end(true)) { otaOk = true; Serial.printf("[ota] web OK: %u bytes\n", u.totalSize); }
    else otaErr = String("validation : ") + Update.errorString();
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    Update.abort(); otaErr = LG("envoi annulé", "upload aborted");
  }
}
void hOtaDone() {
  if (otaOk) { server.send(200, "application/json", "{\"ok\":true}"); rebootAt = millis() + 1500; }
  else {
    otaBusy = false;
    lastError = "[" + nowHM() + "] OTA web : " + (otaErr.length() ? otaErr : String(LG("échec", "failed")));
    server.send(400, "text/plain", otaErr.length() ? otaErr : String(LG("échec", "failed")));
  }
}

// ---------- OTA through the Arduino IDE (network port) ----------
void setupArduinoOTA() {
  ArduinoOTA.setHostname(HOSTNAME);
  if (strlen(OTA_PASS)) ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.setMdnsEnabled(false);   // mDNS handled below (avoids a double MDNS.begin)
  ArduinoOTA.onStart([]() { otaBusy = true; Serial.println("[ota] IDE: start"); });
  ArduinoOTA.onEnd([]() { Serial.println("[ota] IDE: done, rebooting"); });
  ArduinoOTA.onProgress([](unsigned int p, unsigned int t) {
    static int last = -1; int pc = t ? (int)((uint64_t)p * 100 / t) : 0;
    if (pc / 10 != last) { last = pc / 10; Serial.printf("[ota] %d %%\n", pc); }
  });
  ArduinoOTA.onError([](ota_error_t e) {
    otaBusy = false;
    const char* m = e == OTA_AUTH_ERROR ? LG("mot de passe", "password") : e == OTA_BEGIN_ERROR ? "begin" : e == OTA_CONNECT_ERROR ? LG("connexion", "connection") :
                    e == OTA_RECEIVE_ERROR ? LG("réception", "receive") : e == OTA_END_ERROR ? "validation" : LG("inconnue", "unknown");
    lastError = "[" + nowHM() + "] OTA IDE: " + LG("erreur ", "error ") + String(m);
    Serial.println(lastError);
  });
  ArduinoOTA.begin();
  if (MDNS.begin(HOSTNAME)) {
    MDNS.enableArduino(3232, strlen(OTA_PASS) > 0);   // makes the network port show up in the IDE
    MDNS.addService("http", "tcp", 80);
  }
}

void setupWeb() {
  server.on("/", HTTP_GET, []() { server.send(200, "text/html; charset=utf-8", INDEX_HTML); });
  // Icons + manifest: "Install app" / "Add to home screen" in Chrome gets the same icon as the Android app
  auto icon = [](const char* path, const uint8_t* data, size_t len) {
    server.on(path, HTTP_GET, [data, len]() {
      server.sendHeader("Cache-Control", "max-age=604800");
      server.send_P(200, "image/png", (const char*)data, len);
    });
  };
  icon("/favicon.png",            ICO_FAVICON,           sizeof(ICO_FAVICON));
  icon("/favicon.ico",            ICO_FAVICON,           sizeof(ICO_FAVICON));
  icon("/apple-touch-icon.png",   ICO_APPLE_TOUCH_ICON,  sizeof(ICO_APPLE_TOUCH_ICON));
  icon("/icon-192.png",           ICO_ICON_192,          sizeof(ICO_ICON_192));
  icon("/icon-512.png",           ICO_ICON_512,          sizeof(ICO_ICON_512));
  icon("/icon-maskable-192.png",  ICO_ICON_MASKABLE_192, sizeof(ICO_ICON_MASKABLE_192));
  icon("/icon-maskable-512.png",  ICO_ICON_MASKABLE_512, sizeof(ICO_ICON_MASKABLE_512));
  icon("/teamlogos/nhl.png",       TEAMLOGO_NHL,          sizeof(TEAMLOGO_NHL));
  icon("/teamlogos/mlb.png",       TEAMLOGO_MLB,          sizeof(TEAMLOGO_MLB));
  icon("/teamlogos/nfl.png",       TEAMLOGO_NFL,          sizeof(TEAMLOGO_NFL));
  icon("/teamlogos/cfl.png",       TEAMLOGO_CFL,          sizeof(TEAMLOGO_CFL));
  icon("/teamlogos/epl.png",       TEAMLOGO_EPL,          sizeof(TEAMLOGO_EPL));
  icon("/teamlogos/ncaa.png",      TEAMLOGO_NCAA,         sizeof(TEAMLOGO_NCAA));
  server.on("/manifest.webmanifest", HTTP_GET, []() {
    String m = String("{\"name\":\"") + LG("Cadre e-ink", "E-ink frame") + "\",\"short_name\":\"" + LG("Cadre", "E-ink") +
      "\",\"id\":\"/\",\"start_url\":\"/\",\"scope\":\"/\",\"display\":\"standalone\","
      "\"background_color\":\"#121212\",\"theme_color\":\"#121212\",\"icons\":["
      "{\"src\":\"/icon-192.png\",\"sizes\":\"192x192\",\"type\":\"image/png\",\"purpose\":\"any\"},"
      "{\"src\":\"/icon-512.png\",\"sizes\":\"512x512\",\"type\":\"image/png\",\"purpose\":\"any\"},"
      "{\"src\":\"/icon-maskable-192.png\",\"sizes\":\"192x192\",\"type\":\"image/png\",\"purpose\":\"maskable\"},"
      "{\"src\":\"/icon-maskable-512.png\",\"sizes\":\"512x512\",\"type\":\"image/png\",\"purpose\":\"maskable\"}]}";
    server.send(200, "application/manifest+json", m);
  });
  server.on("/api/config", HTTP_GET, hConfigGet);
  server.on("/api/config", HTTP_POST, hConfigPost);
  server.on("/api/status", HTTP_GET, hStatus);
  server.on("/api/logs", HTTP_GET, hLogs);
  server.on("/api/teams", HTTP_GET, hTeams);
  server.on("/api/show", HTTP_POST, []() { pendingShow = server.arg("i").toInt(); server.send(200, "application/json", "{\"ok\":true}"); });
  server.on("/api/next", HTTP_POST, []() { pendingNext = true; server.send(200, "application/json", "{\"ok\":true}"); });
  server.on("/api/photos", HTTP_GET, hPhotos);
  server.on("/api/photo", HTTP_GET, hPhotoGet);
  server.on("/api/photo", HTTP_DELETE, hPhotoDel);
  server.on("/api/upload", HTTP_POST, hUploadDone, hUploadData);
  server.on("/api/note", HTTP_POST, hUploadDone, hUploadData);   // note drawing (same 800x480 1-bit format)
  server.on("/api/note", HTTP_GET, hPhotoGet);
  server.on("/api/reboot", HTTP_POST, []() { rebootAt = millis() + 1000; server.send(200, "application/json", "{\"ok\":true}"); });
  server.on("/screen.bmp", HTTP_GET, hBmp);
  server.on("/api/ota", HTTP_POST, hOtaDone, hOtaData);
  server.onNotFound([]() { server.send(404, "text/plain", "introuvable"); });
  server.begin();
}

// =====================================================================
// WiFi / setup / loop
// =====================================================================
bool connectWiFi() {
  String ssid = cfg["wifi_ssid"] | "";
  String pass = cfg["wifi_pass"] | "";
  if (!ssid.length()) return false;
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);   // modem sleep causes drops on some routers; the frame is on USB power anyway
  static bool evOn = false;
  if (!evOn) {
    evOn = true;
    WiFi.onEvent([](arduino_event_id_t e, arduino_event_info_t info) {
      wifiDropReason = info.wifi_sta_disconnected.reason;
      wifiDropped = true;
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  }
  WiFi.begin(ssid.c_str(), pass.c_str());
  Serial.print("WiFi");
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 30000) { delay(500); Serial.print("."); }
  Serial.println();
  if (WiFi.status() != WL_CONNECTED) return false;
  logMsg("WiFi OK: %s (%d dBm)", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  return true;
}

void startAP() {
  apMode = true;
  // A network is saved but was not found (e.g. router still booting after a power cut):
  // keep the setup AP *and* keep trying the saved network in the background.
  bootNoWifi = String((const char*)(cfg["wifi_ssid"] | "")).length() > 0;
  WiFi.mode(bootNoWifi ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(AP_SSID);
  wifiRetryAt = millis() + 30000;
  Serial.printf("Setup mode: WiFi \"%s\", http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
}

// ---------- WiFi watchdog ----------
// 1) Link lost: give the core's auto-reconnect 15 s, then disconnect/begin again
//    (15 s, 30 s, 45 s, then every 60 s). Still down after 10 min: clean restart.
// 2) Saved network missing at boot (setup AP shown): retry every 30 s and restart once it's back.
void wifiWatch() {
  if (wifiDropped) {
    wifiDropped = false;
    if (!apMode && !wifiLostAt) logMsg(LG("WiFi perdu (raison %d)", "WiFi lost (reason %d)"), wifiDropReason);
  }
  static uint32_t lastChk = 0;
  if (millis() - lastChk < 1000) return;
  lastChk = millis();
  String ssid = cfg["wifi_ssid"] | "";
  String pass = cfg["wifi_pass"] | "";

  if (bootNoWifi) {
    if (WiFi.status() == WL_CONNECTED) {
      logMsg(LG("WiFi « %s » retrouvé, redémarrage", "WiFi \"%s\" found, restarting"), ssid.c_str());
      delay(300);
      ESP.restart();
    }
    if ((int32_t)(millis() - wifiRetryAt) >= 0) {
      wifiRetryAt = millis() + 30000;
      WiFi.begin(ssid.c_str(), pass.c_str());
    }
    return;
  }
  if (apMode || !ssid.length()) return;

  if (WiFi.status() == WL_CONNECTED) {
    if (wifiLostAt) {
      logMsg(LG("WiFi reconnecté après %lu s (%u essai(s)) %s", "WiFi reconnected after %lu s (%u attempt(s)) %s"),
             (millis() - wifiLostAt) / 1000, wifiRetries, WiFi.localIP().toString().c_str());
      wifiLostAt = 0; wifiRetries = 0; wifiDrops++;
      if (curSlide >= 0) pendingShow = curSlide;   // redraw now (replaces a possible error screen)
    }
    return;
  }
  if (!wifiLostAt) {
    wifiLostAt = millis();
    wifiRetryAt = millis() + WIFI_GRACE_MS;
    return;
  }
  if (millis() - wifiLostAt > WIFI_RESTART_MS) {
    logMsg(LG("WiFi absent depuis 10 min, redémarrage", "WiFi down for 10 min, restarting"));
    rtcWdRestarts++;
    delay(300);
    ESP.restart();
  }
  if ((int32_t)(millis() - wifiRetryAt) >= 0) {
    wifiRetries++;
    logMsg(LG("WiFi : nouvel essai %u", "WiFi: reconnect attempt %u"), wifiRetries);
    WiFi.disconnect(false, false);
    delay(100);
    WiFi.begin(ssid.c_str(), pass.c_str());
    wifiRetryAt = millis() + std::min<uint32_t>(WIFI_GRACE_MS * wifiRetries, 60000UL);
  }
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== CadreEink " FW_VERSION " ===");
  if (rtcMagic != 0xCADE1E1Bu) { rtcMagic = 0xCADE1E1Bu; rtcWdRestarts = 0; }

  bool psOk = psramFound();
  if (!psOk) Serial.println("ERROR: no PSRAM -> Tools > PSRAM > OPI PSRAM");
  fsOk = FFat.begin(true);
  if (!fsOk) Serial.println("ERROR: FFat -> Tools > Partition Scheme > 16M Flash (3MB APP/9.9MB FATFS)");
  else { FFat.mkdir("/photos"); FFat.mkdir("/notes"); }

  if (!fsOk || !loadConfig()) { defaultConfig(); if (fsOk) saveConfig(); }
  EN = String((const char*)(cfg["lang"] | "fr")) == "en";

  cv = new GFXcanvas1(W, H);
  u8g2.begin(*cv);
  u8g2.setFontMode(1);
  u8g2.setFontDirection(0);
  u8g2.setForegroundColor(1);
  u8g2.setBackgroundColor(0);

  SPI.begin(EPD_CLK, -1, EPD_MOSI, -1);
  display.epd2.selectSPI(SPI, SPISettings(4000000, MSBFIRST, SPI_MODE0));
  display.init(0, true, 2, false);

  if (connectWiFi()) {
    applyTz();
    struct tm t; uint32_t t0 = millis();
    while (!getLocalTime(&t, 500) && millis() - t0 < 20000) {}
    setupArduinoOTA();
    esp_reset_reason_t rr = esp_reset_reason();
    const char* rs = rr == ESP_RST_POWERON ? LG("mise sous tension", "power on") : rr == ESP_RST_SW ? LG("redémarrage logiciel", "software restart") :
                     rr == ESP_RST_PANIC ? LG("plantage", "crash") : rr == ESP_RST_BROWNOUT ? LG("baisse de tension", "brownout") :
                     (rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT) ? "watchdog" : LG("autre", "other");
    logMsg(LG("Démarrage : %s. Redémarrages par le chien de garde WiFi : %u", "Boot: %s. WiFi watchdog restarts: %u"), rs, (unsigned)rtcWdRestarts);
  } else {
    startAP();
  }
  setupWeb();

  if (!psOk || !fsOk) {
    statusScreen(LG("Configuration de la carte incorrecte", "Wrong board settings"),
                 String(!psOk ? LG("PSRAM absente : choisis OPI PSRAM. ", "No PSRAM: select OPI PSRAM. ") : "") +
                 String(!fsOk ? LG("Stockage FFat absent : choisis la partition 16M Flash (3MB APP/9.9MB FATFS).", "No FFat storage: select the 16M Flash (3MB APP/9.9MB FATFS) partition.") : ""),
                 "");
    pushCanvas();
    nextSwitch = millis() + 600000UL;
  } else if (bootNoWifi) {
    // Saved network not reachable (router still starting, outage...): retries in the background
    String ss = cfg["wifi_ssid"] | "";
    statusScreen(LG("WiFi introuvable", "WiFi not found"),
                 String(LG("Le réseau « ", "The network \"")) + ss + LG(" » ne répond pas. Nouvel essai automatique toutes les 30 s. "
                 "Pour changer de réseau : connecte-toi à « " AP_SSID " » puis ouvre http://192.168.4.1.",
                 "\" isn't answering. Retrying automatically every 30 s. "
                 "To change network: connect to \"" AP_SSID "\", then open http://192.168.4.1."),
                 "http://192.168.4.1");
    pushCanvas();
  } else if (apMode) {
    // No WiFi yet: the language may not be chosen, so this screen is bilingual
    statusScreen("Configuration WiFi / WiFi setup",
                 "Connecte-toi au réseau « " AP_SSID " » puis ouvre http://192.168.4.1. "
                 "Connect to the \"" AP_SSID "\" network, then open http://192.168.4.1.",
                 "http://192.168.4.1");
    pushCanvas();
  } else {
    showSlide(0, true, 0);
  }
}

void loop() {
  server.handleClient();
  if (!apMode) ArduinoOTA.handle();
  if (rebootAt && (int32_t)(millis() - rebootAt) >= 0) ESP.restart();
  if (!otaBusy) wifiWatch();
  if (apMode || otaBusy) { delay(2); return; }   // no refresh during an update
  if (WiFi.status() != WL_CONNECTED) { delay(2); return; }   // WiFi down: keep the last image, no error screens

  if (pendingShow >= 0) { int i = pendingShow; pendingShow = -1; showSlide(i, false, 0); }
  else if (pendingNext) { pendingNext = false; showSlide(curSlide + 1, true, 0); }
  else if (nextSwitch && (int32_t)(millis() - nextSwitch) >= 0) {
    if (curSlide >= 0 && slidePage + 1 < slidePages) showSlide(curSlide, true, slidePage + 1);   // next page
    else showSlide(curSlide + 1, true, 0);
  }
  delay(2);
}
