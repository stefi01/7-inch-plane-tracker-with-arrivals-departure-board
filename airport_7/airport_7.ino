 /*
  ISS SUN ADDED 22 Sep 2026 3:16 PM — live NTP sun + curved night on ISS.
  Home Field Scope — 7 in. Matches adsb_iss_weather_esp32_dev home + JOIN WIFI.
  JOIN WIFI PAGE IS COMPLETE. Do not change drawWifi / scan arrows / keyboard /
  SAVE / RESET / FACTORY / BACK layout. No phone hotspot.
  CLOCK PAGE IS COMPLETE except weather graphic + current temp.
  ISS PAGE IS LOCKED. Do not change drawIss / drawEarth /
  fetchIssMap / path / LOOK / sun / day-night. Perfect on glass.
  openIss draws first then nets — do not put HTTP back on the tap.
  NIGHT SKY: extra viewable object + sky clear/cloud/rain line.
  Keeps rings, crosshair, sweep.
  Live Esri map, live planes, ZOOM, LIST, DETAIL, spinning sweep,
  live NIGHT SKY, live ISS, today's launches.
  Do not edit the complete reference file.
  Fallback: hfs_7in_page1/backups — do not overwrite backups.
  ESP32-S3-Touch-LCD-7 plane tracker. Same pages, this board's screen pins.
  SD card and screen saver are not in this copy.
  ABOUT update: CHECK / INSTALL from GitHub.
  Set HFS_GH_USER to your GitHub name before a buyer uses CHECK.
*/

#include <Arduino_GFX_Library.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <Preferences.h>
#include "esp_ota_ops.h"
#include <Wire.h>
#include <ArduinoJson.h>
#include <TJpg_Decoder.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "iss_world.h"
#include "usa_map.h"
#include "world_map.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define PW 800
#define PH 480
#define TOUCH_SDA 8
#define TOUCH_SCL 9
#define TOUCH_INT 4
#define GT911_ADDR 0x5D
#define CH422_WR_SET 0x24
#define CH422_WR_IO 0x38
#define EXIO_TP_RST 1
#define EXIO_LCD_BL 2
#define EXIO_LCD_RST 3
#define EXIO_SD_CS 4
#define EXIO_USB_SEL 5

#define HFS_VER "3.70"
#define MAX_PLANES 100
#define RANGE_MAX 250
#ifndef HFS_GH_USER
#define HFS_GH_USER "stefi01"
#endif
#ifndef HFS_GH_REPO
#define HFS_GH_REPO "7-inch-plane-tracker-with-arrivals-departure-board"
#endif

enum {
  PG_SCOPE = 0,
  PG_WIFI,
  PG_LIST,
  PG_DETAIL,
  PG_WX,
  PG_FIELD,
  PG_SKY,
  PG_CLOCK,
  PG_LAUNCH,
  PG_NIGHT,
  PG_ISS,
  PG_SETTINGS,
  PG_ABOUT,
  PG_QUAKES,
  PG_QUSA,
  PG_QWORLD,
  PG_QFACT,
  PG_BOARD
};

Arduino_ESP32RGBPanel *rgbBus = nullptr;
Arduino_RGB_Display *gfx = nullptr;
Preferences prefs;
int page = PG_SCOPE;

char wifiSsid[64] = "";
char wifiPass[64] = "";
char wifiScan[16][33];
int nWifiScan = 0;
int wifiScanTop = 0;
int wifiFocus = 0;
bool wifiShift = false;
bool wifiSym = false;
bool wifiScanBusy = false;
char wifiMsg[28] = "";
uint32_t lastTouch = 0;
bool homeIgnore = false;

float homeLat = 36.7762f;
float homeLon = -119.7181f;
char homeIcao[8] = "KFAT";
int rangeNm = 25;
bool mapOn = true;
bool mapOk = false;
bool mapFresh = false;
int mapStyle = 1;
bool dayMode = false;
bool cloudsOn = false;
bool stormOn = false;
bool stormHeld = false;
bool jpgSrcClean = false;
uint32_t lastStorm = 0;
bool unitsF = true;
bool showMarks = true;
int blLevel = 2;
uint8_t ch422Io = 0;
int setPane = 1;
int fieldPick = 0;
int hist[8];
int nHist = 0;
float pinchDist = 0;
int geoEdit = 0;
char geoBuf[18] = "";
char placeQ[28] = "";
char placeMsg[40] = "";
struct ZipHit {
  char icao[8];
  char city[18];
  float lat, lon;
};
ZipHit zipHits[4];
int nZipHits = 0;
int mapHaveStyle = -1;
int mapNm = 50;
uint32_t zoomNeed = 0;
bool wifiOk = false;
uint16_t *mapFb = nullptr;
int mapShade = 8;
uint16_t *jpgSrc = nullptr;
uint16_t *issFb = nullptr;
uint16_t *issShade = nullptr;
bool issMapOk = false;
uint32_t lastIssMapTry = 0;
uint32_t lastFetch = 0;
enum { NET_NONE = 0, NET_PLANES, NET_MAP, NET_ISS_MAP, NET_FACTS, NET_WX, NET_LAUNCH, NET_OTA, NET_STORM, NET_QUAKE, NET_FIND };
uint8_t otaKind = 0;
char otaLatest[12] = "";
char otaMsg[44] = "";
volatile int otaPct = -1;
volatile bool otaBusy = false;
bool otaNewer = false;
uint32_t lastOtaDraw = 0;
volatile int netJob = NET_NONE;
volatile int netDoneJob = NET_NONE;
volatile bool netBusy = false;
volatile bool netDone = false;
volatile int netPend = NET_NONE;
uint32_t lastFactsTry = 0;
uint8_t factsTries = 0;
uint32_t lastPlanesAt = 0;
char planesErr[20] = "";
uint32_t lastWx = 0;
int sunDay = -1;
uint32_t lastSweep = 0;
uint32_t lastIssPos = 0;
uint32_t lastIssTry = 0;
uint32_t lastAstro = 0;
uint32_t lastLaunch = 0;
uint32_t lastLaunchTry = 0;
uint32_t lastPassAt = 0;
uint32_t lastMapTry = 0;
uint32_t lastTle = 0;
uint32_t lastClock = 0;
uint32_t lastHomeClock = 0;
int sunPaintDay = -1;
char clockFace[16] = "";
char clockStamp[96] = "";
float sweepDeg = 0;
float prevSweepDeg = 0;
float issLat = 0, issLon = 0, issAltKm = 420;
float sunLat = 0, sunLon = 0;
bool sunOk = false;
bool issOk = false;
bool issVisibleNow = false;
int issAz = 0, issEl = 0;
char issLook[4] = "";
uint32_t lastMap = 0;
bool launchOk = false;
time_t issNextPass = 0;
uint32_t issPathAt = 0;
bool wxOk = false;
char metarRaw[220] = "";
int wxDir = 0, wxKt = 0, wxT = 0, wxCode = 0, wxAqi = 0, wxRh = 0, wxFeel = 0;
int wxHi = 0, wxLo = 0, wxPop = 0;
float wxPress = 0;
char sunUp[8] = "--:--";
char sunDn[8] = "--:--";

struct HomeField {
  const char *icao, *city, *twr, *atis;
  float lat, lon;
};
static const HomeField homeFields[] = {
    {"KFAT", "Fresno", "118.20", "119.65", 36.7762f, -119.7181f},
    {"KSFO", "San Francisco", "120.50", "118.85", 37.6189f, -122.3750f},
    {"KOAK", "Oakland", "118.30", "128.50", 37.7213f, -122.2208f},
    {"KSJC", "San Jose", "124.00", "124.52", 37.3626f, -121.9290f},
    {"KLAX", "Los Angeles", "119.80", "133.80", 33.9425f, -118.4081f},
    {"KBUR", "Burbank", "118.70", "135.20", 34.2007f, -118.3585f},
    {"KSNA", "Santa Ana", "119.90", "126.00", 33.6757f, -117.8682f},
    {"KSAN", "San Diego", "118.30", "134.80", 32.7338f, -117.1933f},
    {"KLAS", "Las Vegas", "119.90", "132.40", 36.0840f, -115.1537f},
    {"KPSP", "Palm Springs", "118.70", "118.25", 33.8297f, -116.5067f},
    {"KPHX", "Phoenix", "118.70", "127.55", 33.4342f, -112.0116f},
    {"KSMF", "Sacramento", "125.70", "125.75", 38.6954f, -121.5908f},
    {"KRNO", "Reno", "118.70", "135.80", 39.4991f, -119.7681f},
    {"KSEA", "Seattle", "119.90", "127.70", 47.4502f, -122.3088f},
    {"KSLC", "Salt Lake", "118.30", "125.75", 40.7899f, -111.9791f},
    {"KDEN", "Denver", "128.75", "125.60", 39.8561f, -104.6737f},
    {"KDFW", "Dallas", "124.15", "134.90", 32.8998f, -97.0403f},
    {"KORD", "Chicago", "120.75", "135.40", 41.9742f, -87.9073f},
    {"KATL", "Atlanta", "119.50", "119.65", 33.6407f, -84.4277f},
    {"KJFK", "New York", "119.10", "128.72", 40.6413f, -73.7781f},
    {"KPDX", "Portland", "118.70", "128.35", 45.5898f, -122.5951f},
    {"KGEG", "Spokane", "118.30", "124.32", 47.6199f, -117.5338f},
    {"KBOI", "Boise", "118.10", "123.90", 43.5644f, -116.2228f},
    {"KONT", "Ontario", "120.60", "121.00", 34.0560f, -117.6012f},
    {"KLGB", "Long Beach", "119.40", "127.75", 33.8177f, -118.1516f},
    {"KTUS", "Tucson", "118.30", "123.80", 32.1161f, -110.9410f},
    {"KABQ", "Albuquerque", "118.30", "118.00", 35.0402f, -106.6092f},
    {"KELP", "El Paso", "118.30", "120.10", 31.8072f, -106.3776f},
    {"KCOS", "Colo Springs", "119.90", "125.00", 38.8058f, -104.7008f},
    {"KBIL", "Billings", "118.30", "119.05", 45.8077f, -108.5429f},
    {"KMSO", "Missoula", "118.40", "126.65", 46.9163f, -114.0906f},
    {"KDAL", "Dallas Love", "118.70", "120.15", 32.8471f, -96.8518f},
    {"KIAH", "Houston", "118.10", "124.05", 29.9844f, -95.3414f},
    {"KHOU", "Houston Hobby", "118.70", "135.10", 29.6454f, -95.2789f},
    {"KAUS", "Austin", "121.00", "124.40", 30.1945f, -97.6699f},
    {"KSAT", "San Antonio", "119.80", "118.40", 29.5337f, -98.4698f},
    {"KMSY", "New Orleans", "119.50", "127.55", 29.9934f, -90.2580f},
    {"KOKC", "Oklahoma City", "119.35", "125.85", 35.3931f, -97.6007f},
    {"KTUL", "Tulsa", "118.70", "125.70", 36.1984f, -95.8881f},
    {"KLIT", "Little Rock", "118.70", "125.85", 34.7294f, -92.2243f},
    {"KMEM", "Memphis", "118.30", "127.75", 35.0424f, -89.9767f},
    {"KBNA", "Nashville", "118.60", "135.10", 36.1245f, -86.6782f},
    {"KBHM", "Birmingham", "119.90", "119.40", 33.5629f, -86.7535f},
    {"KHSV", "Huntsville", "127.60", "121.25", 34.6372f, -86.7751f},
    {"KTYS", "Knoxville", "121.20", "128.35", 35.8110f, -83.9940f},
    {"KMCO", "Orlando", "118.45", "121.25", 28.4294f, -81.3090f},
    {"KMIA", "Miami", "118.30", "133.67", 25.7959f, -80.2870f},
    {"KFLL", "Ft Lauderdale", "120.20", "135.00", 26.0726f, -80.1527f},
    {"KTPA", "Tampa", "119.50", "126.45", 27.9755f, -82.5332f},
    {"KPBI", "West Palm", "119.10", "123.75", 26.6832f, -80.0956f},
    {"KRSW", "Fort Myers", "128.75", "124.65", 26.5362f, -81.7552f},
    {"KJAX", "Jacksonville", "118.30", "125.85", 30.4941f, -81.6878f},
    {"KCLT", "Charlotte", "118.10", "132.10", 35.2140f, -80.9431f},
    {"KRDU", "Raleigh", "119.30", "123.80", 35.8776f, -78.7875f},
    {"KCHS", "Charleston", "126.00", "124.75", 32.8986f, -80.0405f},
    {"KSAV", "Savannah", "119.10", "126.37", 32.1276f, -81.2021f},
    {"KMDW", "Chicago Midway", "118.70", "132.87", 41.7868f, -87.7522f},
    {"KMSP", "Minneapolis", "126.70", "120.82", 44.8820f, -93.2218f},
    {"KMKE", "Milwaukee", "119.10", "126.40", 42.9472f, -87.8966f},
    {"KSTL", "St Louis", "118.50", "125.02", 38.7487f, -90.3700f},
    {"KMCI", "Kansas City", "128.20", "128.37", 39.2976f, -94.7139f},
    {"KDSM", "Des Moines", "118.30", "119.55", 41.5340f, -93.6631f},
    {"KOMA", "Omaha", "118.30", "120.40", 41.3032f, -95.8940f},
    {"KICT", "Wichita", "118.20", "125.15", 37.6499f, -97.4331f},
    {"KIND", "Indianapolis", "120.90", "134.25", 39.7173f, -86.2944f},
    {"KCVG", "Cincinnati", "118.30", "126.37", 39.0488f, -84.6678f},
    {"KCLE", "Cleveland", "124.50", "127.20", 41.4117f, -81.8498f},
    {"KCMH", "Columbus", "132.70", "124.60", 39.9980f, -82.8919f},
    {"KDTW", "Detroit", "118.40", "118.37", 42.2124f, -83.3534f},
    {"KSDF", "Louisville", "124.20", "118.72", 38.1744f, -85.7360f},
    {"KGRR", "Grand Rapids", "124.60", "118.55", 42.8808f, -85.5228f},
    {"KLGA", "LaGuardia", "118.70", "127.05", 40.7772f, -73.8726f},
    {"KEWR", "Newark", "118.30", "134.02", 40.6895f, -74.1745f},
    {"KPHL", "Philadelphia", "118.50", "133.40", 39.8721f, -75.2411f},
    {"KBOS", "Boston", "128.80", "135.00", 42.3656f, -71.0096f},
    {"KBDL", "Hartford", "120.30", "118.15", 41.9389f, -72.6832f},
    {"KPVD", "Providence", "120.70", "124.20", 41.7240f, -71.4282f},
    {"KPWM", "Portland ME", "120.90", "119.05", 43.6462f, -70.3087f},
    {"KALB", "Albany", "119.50", "120.85", 42.7483f, -73.8017f},
    {"KBUF", "Buffalo", "120.45", "134.47", 42.9405f, -78.7302f},
    {"KROC", "Rochester", "118.50", "124.85", 43.1189f, -77.6724f},
    {"KPIT", "Pittsburgh", "119.10", "127.25", 40.4915f, -80.2329f},
    {"KBWI", "Baltimore", "119.40", "127.80", 39.1754f, -76.6683f},
    {"KIAD", "Dulles", "120.10", "134.85", 38.9531f, -77.4565f},
    {"KDCA", "Reagan", "119.10", "132.65", 38.8512f, -77.0402f},
    {"KRIC", "Richmond", "121.10", "119.15", 37.5052f, -77.3197f},
    {"KORF", "Norfolk", "120.95", "128.65", 36.8946f, -76.2012f},
    {"KJAN", "Jackson", "119.05", "119.25", 32.3112f, -90.0759f},
    {"KMOB", "Mobile", "118.30", "119.82", 30.6914f, -88.2428f},
    {"KFAR", "Fargo", "120.40", "119.40", 46.9207f, -96.8158f},
    {"KFSD", "Sioux Falls", "118.30", "126.60", 43.5851f, -96.7411f},
    {"PHNL", "Honolulu", "118.10", "127.90", 21.3187f, -157.9224f},
    {"PHOG", "Kahului", "120.20", "128.60", 20.8986f, -156.4305f},
    {"PANC", "Anchorage", "118.30", "135.50", 61.1744f, -149.9963f},
    {nullptr, nullptr, nullptr, nullptr, 0, 0}};

struct Plane {
  char hex[8];
  char call[10];
  char type[8];
  char reg[10];
  char typeName[22];
  char mfr[16];
  char orig[6];
  char dest[6];
  char origCity[18];
  char destCity[18];
  char airline[18];
  char owner[20];
  char engines[18];
  char dep[10];
  char arr[10];
  int seats, cruise, fl;
  float lat, lon;
  int alt, gs, hdg, vs, squawk;
  int maxAlt, maxGs, durMin;
  bool routeOk, factsOk, timesOk;
};
Plane planes[MAX_PLANES];
Plane keepStore[MAX_PLANES];
Plane inboundPlanes[MAX_PLANES];
int nPlanes = 0;
int boardSide = 0;
uint32_t lastBoardLook = 0;
char boardMissCall[16][10];
uint32_t boardMissAt[16];
char boardDepKey[MAX_PLANES][10];
char boardDepTim[MAX_PLANES][8];
bool trailOn = false;
int filtAlt = 0;
int filtSq = 0;
char filtAir[4] = "";
char filtType[8] = "";
struct Crumb {
  char hex[8];
  float lat[16];
  float lon[16];
  uint8_t n;
};
Crumb *crumbs = nullptr;
int selected = -1;
char selHex[8] = "";
Plane factHold;
bool factHoldOk = false;
int listTop = 0;
int fieldTop = 0;
bool listLive = false;
bool listHead = false;
bool fieldLive = false;
bool fieldHead = false;
bool fieldNext = false;
char fieldNearShown[56] = "";
struct PlaneMark {
  int idx, x, y, bx, by, bw, bh;
};
PlaneMark marks[MAX_PLANES];
int nMarks = 0;

struct QuakeItem {
  char place[48];
  char status[16];
  char magType[8];
  char alert[12];
  float mag, lat, lon, depth;
  int felt, nst;
  time_t when;
  bool tsunami;
};
struct QDot { int x, y, i; };
QuakeItem quakes[6];
QuakeItem worldQ[16];
QuakeItem usaQ[20];
QDot qDots[32];
int nQuakes = 0, nWorld = 0, nUsa = 0, nQDots = 0, qPick = -1;
void qReadExtra(QuakeItem &q, const char *from, const char *until);
int parseQuakes(const char *src, QuakeItem *dest, int maxn);
void dotOne(bool usa, int y0, int h, QuakeItem &q, int id);
uint32_t lastQuake = 0;
time_t quakeHomeMute = 0;
bool quakeAlerts = false;
uint16_t *usaFb = nullptr;
uint16_t *worldFb = nullptr;
int stillW = 800, stillH = 200;
uint16_t *stillDest = nullptr;
bool usaTried = false, worldTried = false;

struct SkyObj {
  char name[12];
  char look[4];
  char note[16];
  char hours[22];
  int az, el;
};
SkyObj skyVis[24];
int nSkyVis = 0;
int nightPage = 0;

struct SkyCand {
  char name[12];
  char note[16];
  char hours[22];
  int az, el, score;
};

struct Launch {
  char day[10];
  char when[8];
  char rocket[18];
  char payload[24];
  char pad[20];
  char agency[16];
};
Launch launches[6];
int nLaunch = 0;
Launch usaNext[4];
int nUsaNext = 0;

struct IssPass {
  char line[48];
  char from[4];
  time_t when;
  int durSec;
};
IssPass issPasses[5];
int nIssPass = 0;

struct IssTle {
  bool ok;
  double epochJd, n, e, inc, raan, argp, m0;
};
IssTle issTle;
float issTrackLat[72];
float issTrackLon[72];
int nIssTrack = 0;

uint16_t COL_BG = RGB565(232, 226, 214);
uint16_t COL_DIM = RGB565(210, 202, 186);
uint16_t COL_MID = RGB565(90, 94, 102);
uint16_t COL_TXT = RGB565(28, 30, 34);
uint16_t COL_YEL = RGB565(176, 120, 8);
uint16_t COL_WHT = RGB565(255, 255, 255);
uint16_t COL_GRY = RGB565(100, 104, 110);
uint16_t COL_HOT = RGB565(176, 120, 8);
uint16_t COL_MAG = RGB565(180, 40, 110);
uint16_t COL_AMB = RGB565(196, 100, 16);
uint16_t COL_CYN = RGB565(0, 90, 180);
const uint16_t COL_BLK = RGB565(0, 0, 0);
uint16_t COL_PATH = RGB565(0, 40, 130);

uint16_t COL_FIELD = RGB565(236, 230, 218);
uint16_t COL_ROW0 = RGB565(224, 218, 206);
uint16_t COL_ROW1 = RGB565(214, 208, 196);
uint16_t COL_IN = RGB565(186, 210, 186);
uint16_t COL_OUT = RGB565(220, 198, 176);

bool fetchIssMap();
bool fetchMap();
bool fetchPlanes();
void waitNetIdle();
void askNet(int job);
void tickSweepIfDue();
void strokeSweep(float deg);
void drawScope();
void drawList();
void drawField();
void drawIss();
void drawSettings();
void drawAbout();
void drawOtaStatus();
void tapAbout(int x, int y);
void runOtaJob();
void drawClock();
void drawWeather();
void drawSky();
void drawLaunch();
void drawNight();
void drawWifi();
void drawWifiField(int focus, const char *raw, const char *empty, int y);
void pushHist();
void openIss();
void openLaunch();
void openWifi();
void connectWifi();
void refreshScopeTraffic();
void takeNetResult();
void paintPage(int pg);
void bakeMapLook();
void goHome();
void goBack();
void netTask(void *pv);
void fetchAircraft(Plane &p);
void finishTowns(Plane &p);
bool fieldLL(const char *icao, float &lat, float &lon);
bool acceptRoute(Plane &p, float oLat, float oLon, float dLat, float dLon);
bool liveClock(time_t *out);
bool icaoMatch(const char *a, const char *b);
void jsonKey(const char *s, const char *lim, const char *key, char *out, int n);
const char *placeName(const char *icao, const char *city);

int shadeNum() {
  if (blLevel <= 0) return 5;
  if (blLevel == 1) return 6;
  return 8;
}

uint16_t shade565(uint16_t c) {
  int num = shadeNum();
  if (num >= 8) return c;
  int r = ((c >> 11) & 31) * num / 8;
  int g = ((c >> 5) & 63) * num / 8;
  int b = (c & 31) * num / 8;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

void cols() {
  if (dayMode) {
    COL_BG = RGB565(232, 226, 214);
    COL_DIM = RGB565(210, 202, 186);
    COL_MID = RGB565(90, 94, 102);
    COL_HOT = RGB565(196, 132, 8);
    COL_TXT = RGB565(28, 30, 34);
    COL_WHT = RGB565(255, 255, 255);
    COL_AMB = RGB565(196, 100, 16);
    COL_CYN = RGB565(0, 90, 180);
    COL_YEL = RGB565(176, 120, 8);
    COL_MAG = RGB565(180, 40, 110);
    COL_GRY = RGB565(100, 104, 110);
    COL_PATH = RGB565(0, 40, 130);
    COL_ROW0 = RGB565(224, 218, 206);
    COL_ROW1 = RGB565(214, 208, 196);
    COL_FIELD = RGB565(236, 230, 218);
    COL_IN = RGB565(186, 210, 186);
    COL_OUT = RGB565(220, 198, 176);
  } else {
    COL_BG = RGB565(18, 22, 28);
    COL_DIM = RGB565(32, 40, 52);
    COL_MID = RGB565(200, 210, 220);
    COL_HOT = RGB565(255, 210, 40);
    COL_TXT = RGB565(250, 250, 250);
    COL_WHT = RGB565(255, 255, 255);
    COL_AMB = RGB565(255, 170, 40);
    COL_CYN = RGB565(40, 220, 255);
    COL_YEL = RGB565(255, 230, 60);
    COL_MAG = RGB565(255, 70, 180);
    COL_GRY = RGB565(210, 215, 220);
    COL_PATH = RGB565(0, 56, 168);
    COL_ROW0 = RGB565(16, 24, 40);
    COL_ROW1 = RGB565(12, 18, 30);
    COL_FIELD = RGB565(10, 16, 24);
    COL_IN = RGB565(18, 40, 28);
    COL_OUT = RGB565(40, 28, 16);
  }
  COL_BG = shade565(COL_BG);
  COL_DIM = shade565(COL_DIM);
  COL_MID = shade565(COL_MID);
  COL_HOT = shade565(COL_HOT);
  COL_TXT = shade565(COL_TXT);
  COL_WHT = shade565(COL_WHT);
  COL_AMB = shade565(COL_AMB);
  COL_CYN = shade565(COL_CYN);
  COL_YEL = shade565(COL_YEL);
  COL_MAG = shade565(COL_MAG);
  COL_GRY = shade565(COL_GRY);
  COL_PATH = shade565(COL_PATH);
  COL_ROW0 = shade565(COL_ROW0);
  COL_ROW1 = shade565(COL_ROW1);
  COL_FIELD = shade565(COL_FIELD);
  COL_IN = shade565(COL_IN);
  COL_OUT = shade565(COL_OUT);
}

const int CX = 400, CY = 176, RR = 160;
const int MAP_H = 352;
const int SRC_W = PW, SRC_H = MAP_H;
const int ISS_Y0 = 64;
const int ISS_H = 200;
const int ISS_SRC_W = 320;
const int ISS_SRC_H = 119;
int mapSrcW = SRC_W, mapSrcH = SRC_H;
const int ZOOM_Y = 352;
const int MENU_Y = 400;
const int KW = 80;

void centre(const char *s, int cx, int y) {
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  gfx->setCursor(cx - (int)w / 2, y);
  gfx->print(s);
}

bool hit(int x, int y, int x0, int y0, int x1, int y1) {
  return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}

void chip(int x, int y, int w, int h, const char *t, bool on) {
  gfx->fillRoundRect(x, y, w, h, 6, on ? COL_HOT : COL_DIM);
  gfx->setTextColor(on ? COL_BG : COL_TXT, on ? COL_HOT : COL_DIM);
  gfx->setTextSize(2);
  centre(t, x + w / 2, y + (h / 2) - 8);
}

void compassPill(int x, int y, const char *t) {
  gfx->fillRect(x - 14, y - 4, 28, 22, COL_BLK);
  gfx->setTextColor(COL_YEL, COL_BLK);
  gfx->setTextSize(2);
  centre(t, x, y);
}

void drawCompass() {
  compassPill(CX, 16, "N");
  compassPill(CX, MAP_H - 28, "S");
  compassPill(24, CY - 8, "W");
  compassPill(PW - 24, CY - 8, "E");
}

void statusLine(const char *s) {
  gfx->fillRect(80, 150, PW - 160, 36, COL_BG);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setTextSize(2);
  centre(s, CX, 168);
  Serial.println(s);
}

void applyHomeTz() {
  const char *tz = "EST5EDT,M3.2.0,M11.1.0";
  float la = homeLat, lo = homeLon;
  if (la >= 18.5f && la <= 22.5f && lo <= -154.5f && lo >= -160.5f)
    tz = "HST10";
  else if (la >= 51.0f && lo < -169.5f)
    tz = "HST10";
  else if (la >= 51.0f && lo <= -130.0f)
    tz = "AKST9AKDT,M3.2.0,M11.1.0";
  else if (la >= 17.5f && la <= 18.6f && lo >= -67.6f && lo <= -64.5f)
    tz = "AST4";
  else if (la >= 31.3f && la <= 37.0f && lo >= -114.85f && lo <= -109.04f)
    tz = "MST7";
  else if (la >= 42.0f && la <= 45.6f && lo >= -117.3f && lo < -114.0f)
    tz = "MST7MDT,M3.2.0,M11.1.0";
  else if (la >= 29.6f && la <= 31.1f && lo >= -87.7f && lo <= -85.0f)
    tz = "CST6CDT,M3.2.0,M11.1.0";
  else if (lo <= -115.0f && lo > -130.0f && la < 51.0f)
    tz = "PST8PDT,M3.2.0,M11.1.0";
  else if (lo <= -102.5f && la >= 25.0f)
    tz = "MST7MDT,M3.2.0,M11.1.0";
  else if (lo <= -86.6f && la >= 24.0f)
    tz = "CST6CDT,M3.2.0,M11.1.0";
  else if (lo > -130.0f && lo <= -67.0f && la >= 24.0f && la < 72.0f)
    tz = "EST5EDT,M3.2.0,M11.1.0";
  else {
    static char off[12];
    int h = (int)lroundf(-lo / 15.0f);
    if (h > 12) h = 12;
    if (h < -12) h = -12;
    snprintf(off, sizeof(off), "LCL%d", h);
    tz = off;
  }
  setenv("TZ", tz, 1);
  tzset();
}

void syncFieldPick();
void applyBl();

void loadPrefs() {
  prefs.begin("board", true);
  homeLat = prefs.getFloat("lat", 36.7762f);
  homeLon = prefs.getFloat("lon", -119.7181f);
  rangeNm = prefs.getInt("nm", 25);
  strlcpy(homeIcao, prefs.getString("icao", "KFAT").c_str(), sizeof(homeIcao));
  strlcpy(wifiSsid, prefs.getString("ssid", "").c_str(), sizeof(wifiSsid));
  strlcpy(wifiPass, prefs.getString("pass", "").c_str(), sizeof(wifiPass));
  mapOn = prefs.getBool("map", true);
  mapStyle = prefs.getInt("mapst", 1);
  cloudsOn = prefs.getBool("cloud", false);
  stormOn = prefs.getBool("storm", false);
  unitsF = prefs.getBool("units", true);
  showMarks = prefs.getBool("marks", true);
  dayMode = prefs.getBool("dayv", false);
  blLevel = prefs.getInt("bl", 2);
  quakeHomeMute = (time_t)prefs.getULong("qmute", 0);
  quakeAlerts = prefs.getBool("qalert", false);
  trailOn = prefs.getBool("trail", false);
  filtAlt = prefs.getInt("falt", 0);
  filtSq = prefs.getInt("fsq", 0);
  strlcpy(filtAir, prefs.getString("fair", "").c_str(), sizeof(filtAir));
  strlcpy(filtType, prefs.getString("ftyp", "").c_str(), sizeof(filtType));
  if (blLevel < 0 || blLevel > 2) blLevel = 2;
  prefs.end();
  if (rangeNm < 5) rangeNm = 5;
  if (rangeNm > RANGE_MAX) rangeNm = RANGE_MAX;
  if (filtAlt < 0 || filtAlt > 3) filtAlt = 0;
  if (filtSq < 0 || filtSq > 2) filtSq = 0;
  syncFieldPick();
  cols();
  applyHomeTz();
  if (gfx) applyBl();
}

void writeScopeSettings() {
  prefs.putFloat("lat", homeLat);
  prefs.putFloat("lon", homeLon);
  prefs.putInt("nm", rangeNm);
  prefs.putString("icao", homeIcao);
  prefs.putBool("map", mapOn);
  prefs.putInt("mapst", mapStyle);
  prefs.putBool("cloud", cloudsOn);
  prefs.putBool("storm", stormOn);
  prefs.putBool("units", unitsF);
  prefs.putBool("marks", showMarks);
  prefs.putBool("dayv", dayMode);
  prefs.putInt("bl", blLevel);
  prefs.putULong("qmute", (uint32_t)quakeHomeMute);
  prefs.putBool("qalert", quakeAlerts);
  prefs.putBool("trail", trailOn);
  prefs.putInt("falt", filtAlt);
  prefs.putInt("fsq", filtSq);
  prefs.putString("fair", filtAir);
  prefs.putString("ftyp", filtType);
}

void saveWifi() {
  prefs.begin("board", false);
  prefs.putString("ssid", wifiSsid);
  prefs.putString("pass", wifiPass);
  writeScopeSettings();
  prefs.end();
}

void saveRange() {
  savePrefs();
}

void savePrefs() {
  prefs.begin("board", false);
  writeScopeSettings();
  prefs.end();
}

void clearWifi() {
  wifiSsid[0] = 0;
  wifiPass[0] = 0;
  prefs.begin("board", false);
  prefs.remove("ssid");
  prefs.remove("pass");
  prefs.end();
}

void factoryReset() {
  prefs.begin("board", false);
  prefs.clear();
  prefs.end();
}

float distNm(const Plane &p) {
  float dLat = (p.lat - homeLat) * 60.0f;
  float dLon = (p.lon - homeLon) * 60.0f * cosf(homeLat * 0.0174533f);
  return hypotf(dLat, dLon);
}

float nmBetween(float lat1, float lon1, float lat2, float lon2) {
  float dLat = (lat2 - lat1) * 60.0f;
  float dLon = (lon2 - lon1) * 60.0f * cosf(((lat1 + lat2) * 0.5f) * 0.0174533f);
  return hypotf(dLat, dLon);
}

float brgDeg(float lat1, float lon1, float lat2, float lon2) {
  float r1 = lat1 * 0.0174533f;
  float r2 = lat2 * 0.0174533f;
  float dL = (lon2 - lon1) * 0.0174533f;
  float y = sinf(dL) * cosf(r2);
  float x = cosf(r1) * sinf(r2) - sinf(r1) * cosf(r2) * cosf(dL);
  float d = atan2f(y, x) * 57.29578f;
  if (d < 0) d += 360.0f;
  return d;
}

bool headingToward(const Plane &p, float lat, float lon) {
  float brg = brgDeg(p.lat, p.lon, lat, lon);
  float d = fabsf((float)p.hdg - brg);
  if (d > 180.0f) d = 360.0f - d;
  return d <= 40.0f;
}

bool routeFitsPlane(const Plane &p, float oLat, float oLon, float dLat, float dLon) {
  if ((oLat == 0 && oLon == 0) || (dLat == 0 && dLon == 0)) return false;
  if (p.lat == 0 && p.lon == 0) return false;
  float dOD = nmBetween(oLat, oLon, dLat, dLon);
  if (dOD < 30.0f) return false;
  float scale = cosf(((oLat + dLat) * 0.5f) * 0.0174533f);
  float vx = (dLon - oLon) * 60.0f * scale;
  float vy = (dLat - oLat) * 60.0f;
  float px = (p.lon - oLon) * 60.0f * scale;
  float py = (p.lat - oLat) * 60.0f;
  float vlen = sqrtf(vx * vx + vy * vy);
  if (vlen < 1.0f) return false;
  float along = (px * vx + py * vy) / vlen;
  float cross = (px * vy - py * vx) / vlen;
  if (along < -40.0f || along > dOD + 40.0f) return false;
  return fabsf(cross) <= 80.0f;
}

bool routeMissesPlane(const Plane &p, float oLat, float oLon, float dLat, float dLon) {
  if ((oLat == 0 && oLon == 0) || (dLat == 0 && dLon == 0)) return false;
  if (p.lat == 0 && p.lon == 0) return false;
  float dOD = nmBetween(oLat, oLon, dLat, dLon);
  if (dOD < 30.0f) return false;
  float scale = cosf(((oLat + dLat) * 0.5f) * 0.0174533f);
  float vx = (dLon - oLon) * 60.0f * scale;
  float vy = (dLat - oLat) * 60.0f;
  float px = (p.lon - oLon) * 60.0f * scale;
  float py = (p.lat - oLat) * 60.0f;
  float vlen = sqrtf(vx * vx + vy * vy);
  if (vlen < 1.0f) return false;
  float along = (px * vx + py * vy) / vlen;
  float cross = (px * vy - py * vx) / vlen;
  if (along < -80.0f || along > dOD + 80.0f) return true;
  return fabsf(cross) > 120.0f;
}

void clearRoute(Plane &p) {
  p.orig[0] = 0;
  p.dest[0] = 0;
  p.origCity[0] = 0;
  p.destCity[0] = 0;
  p.airline[0] = 0;
  p.routeOk = false;
}

int findHomeField(const char *icao) {
  for (int i = 0; homeFields[i].icao; i++)
    if (!strcasecmp(homeFields[i].icao, icao)) return i;
  return -1;
}

void syncFieldPick() {
  int i = findHomeField(homeIcao);
  if (i >= 0) fieldPick = i;
}

void useHomeField(int i) {
  if (i < 0) return;
  int n = 0;
  while (homeFields[n].icao) n++;
  if (i >= n) i = 0;
  fieldPick = i;
  strlcpy(homeIcao, homeFields[i].icao, sizeof(homeIcao));
  homeLat = homeFields[i].lat;
  homeLon = homeFields[i].lon;
  lastPassAt = 0;
  applyHomeTz();
}

void bumpIcaoLetter(int i) {
  if (i < 0 || i > 3) return;
  char c = homeIcao[i];
  if (c < 'A' || c > 'Z') c = 'A';
  else if (++c > 'Z') c = 'A';
  homeIcao[i] = c;
  homeIcao[4] = 0;
  int hit = findHomeField(homeIcao);
  if (hit >= 0) useHomeField(hit);
}

void refreshGeo() {
  mapOk = false;
  mapNm = 0;
  lastMap = 0;
  lastMapTry = 0;
  lastFetch = 0;
  lastWx = 0;
  lastAstro = 0;
  lastPassAt = 0;
  applyHomeTz();
  nPlanes = 0;
  if (mapOn) {
    askNet(NET_MAP);
    if (!netPend) netPend = NET_PLANES;
  } else
    askNet(NET_PLANES);
}

int bearingTo(const Plane &p) {
  float dLat = (p.lat - homeLat) * 60.0f;
  float dLon = (p.lon - homeLon) * 60.0f * cosf(homeLat * 0.0174533f);
  int brg = (int)(atan2f(dLon, dLat) * 57.2958f);
  if (brg < 0) brg += 360;
  return brg;
}

void sortField(int *ord, int n) {
  for (int i = 0; i < n; i++) ord[i] = i;
  for (int i = 0; i < n; i++)
    for (int j = i + 1; j < n; j++)
      if (distNm(planes[ord[j]]) < distNm(planes[ord[i]])) {
        int t = ord[i];
        ord[i] = ord[j];
        ord[j] = t;
      }
}

bool wifiLinked() { return WiFi.status() == WL_CONNECTED; }

int ktMph(int kt) { return (int)(kt * 1.15078f + 0.5f); }

void drawWifiChip() {
  bool on = wifiLinked();
  wifiOk = on;
  int cx = 764, cy = 34;
  uint16_t c = on ? COL_YEL : COL_GRY;
  gfx->fillCircle(cx, cy, 3, c);
  for (int r = 10; r <= 22; r += 6) {
    for (int a = -55; a <= 55; a++) {
      float rad = a * 0.0174533f;
      int x = cx + (int)(sinf(rad) * r);
      int y = cy - (int)(cosf(rad) * r);
      gfx->drawPixel(x, y, c);
      gfx->drawPixel(x, y + 1, c);
    }
  }
  if (!on) gfx->drawLine(cx - 18, cy - 22, cx + 18, cy + 6, COL_TXT);
}

float nmPerPx() { return (float)RR / (float)rangeNm; }

void llToXY(float lat, float lon, float &x, float &y) {
  float dLat = (lat - homeLat) * 60.0f;
  float dLon = (lon - homeLon) * 60.0f * cosf(homeLat * 0.0174533f);
  x = CX + dLon * nmPerPx();
  y = CY - dLat * nmPerPx();
}

uint16_t planeColor(int alt) {
  if (alt >= 20000) return COL_CYN;
  if (alt >= 5000) return COL_WHT;
  return COL_AMB;
}

static const char *HFS_UA =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/122.0.0.0 Safari/537.36";

void *psAlloc(size_t n) {
  size_t bytes = (n + 63u) & ~63u;
  bytes += 1024;
  void *p = heap_caps_aligned_alloc(64, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = ps_malloc(bytes);
  return p;
}

void hfsHttp(HTTPClient &http, uint16_t timeout) {
  http.setTimeout(timeout);
  http.setConnectTimeout(4000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setReuse(false);
  http.setUserAgent(HFS_UA);
}

SemaphoreHandle_t httpMu = nullptr;

void httpLockInit() {
  if (!httpMu) httpMu = xSemaphoreCreateMutex();
}

bool httpLock() {
  if (!httpMu) return true;
  return xSemaphoreTake(httpMu, pdMS_TO_TICKS(25000)) == pdTRUE;
}

void httpUnlock() {
  if (httpMu) xSemaphoreGive(httpMu);
}

void requestZoomRefresh() { zoomNeed = millis() ? millis() : 1; }

bool httpGet(const char *url, String &out, uint16_t timeout = 7000) {
  if (WiFi.status() != WL_CONNECTED) return false;
  if (!httpLock()) return false;
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient http;
  hfsHttp(http, timeout);
  bool ok = false;
  if (http.begin(c, url)) {
    http.addHeader("Accept", "application/json,*/*");
    int code = http.GET();
    if (code == 200) {
      out = http.getString();
      ok = true;
    }
    http.end();
  }
  c.stop();
  httpUnlock();
  return ok;
}

bool httpGetBin(const char *url, uint8_t **out, int *outLen) {
  *out = nullptr;
  *outLen = 0;
  if (WiFi.status() != WL_CONNECTED) return false;
  if (!httpLock()) return false;
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient http;
  hfsHttp(http, 10000);
  http.setConnectTimeout(4000);
  bool ok = false;
  if (http.begin(c, url)) {
    http.addHeader("Accept", "image/jpeg,*/*");
    int code = http.GET();
    if (code == 200) {
      int hint = http.getSize();
      const int CAP = 520000;
      int cap = (hint > 400 && hint < CAP) ? hint : CAP;
      uint8_t *buf = (uint8_t *)psAlloc(cap);
      if (!buf) buf = (uint8_t *)malloc(cap);
      if (buf) {
        int got = 0;
        uint32_t t0 = millis();
        while (got < cap && millis() - t0 < 10000UL) {
          int n = http.getStream().available();
          if (n > 0) {
            if (n > 1024) n = 1024;
            if (got + n > cap) n = cap - got;
            int r = http.getStream().readBytes(buf + got, n);
            if (r <= 0) break;
            got += r;
            delay(3);
            continue;
          }
          if (!http.connected()) break;
          delay(2);
        }
        if (got >= 400) {
          *out = buf;
          *outLen = got;
          ok = true;
        } else
          free(buf);
      }
    }
    http.end();
  }
  c.stop();
  httpUnlock();
  return ok;
}

bool httpGetFile(const char *url, uint8_t **out, int *outLen, int cap, uint16_t timeout) {
  *out = nullptr;
  *outLen = 0;
  if (!url || strncmp(url, "http://", 7) != 0) return false;
  if (WiFi.status() != WL_CONNECTED) return false;
  const char *slash = strchr(url + 7, '/');
  if (!slash) return false;
  char host[96];
  int hlen = (int)(slash - (url + 7));
  if (hlen < 1 || hlen >= (int)sizeof(host)) return false;
  memcpy(host, url + 7, hlen);
  host[hlen] = 0;
  if (!httpLock()) return false;
  WiFiClient c;
  c.setTimeout(200);
  bool ok = false;
  uint8_t *buf = nullptr;
  if (c.connect(host, 80, (int32_t)timeout)) {
    c.printf("GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: %s\r\nAccept: image/png,*/*\r\nConnection: close\r\n\r\n",
             slash, host, HFS_UA);
    buf = (uint8_t *)psAlloc(cap);
    if (!buf) buf = (uint8_t *)malloc(cap);
    int got = 0;
    uint32_t t1 = millis();
    if (buf) {
      while (got < cap - 1 && millis() - t1 < timeout) {
        int n = c.available();
        if (n > 0) {
          if (n > 1024) n = 1024;
          if (got + n > cap - 1) n = cap - 1 - got;
          int r = c.read(buf + got, n);
          if (r <= 0) break;
          got += r;
          delay(3);
          continue;
        }
        if (!c.connected()) break;
        delay(2);
      }
    }
    if (buf && got > 40) {
      buf[got] = 0;
      char *body = strstr((char *)buf, "\r\n\r\n");
      if (body && strncmp((char *)buf, "HTTP/1.", 7) == 0 && strstr((char *)buf, " 200 ")) {
        body += 4;
        int n = got - (int)(body - (char *)buf);
        if (n > 40) {
          memmove(buf, body, n);
          *out = buf;
          *outLen = n;
          ok = true;
          buf = nullptr;
        }
      }
    }
  }
  if (buf) free(buf);
  c.stop();
  httpUnlock();
  return ok;
}

bool httpGetSmall(const char *url, char *out, int outn, uint16_t timeout) {
  if (!out || outn < 8) return false;
  out[0] = 0;
  if (WiFi.status() != WL_CONNECTED) return false;
  if (!httpLock()) return false;
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient http;
  hfsHttp(http, timeout);
  bool ok = false;
  if (http.begin(c, url)) {
    http.addHeader("Accept", "application/json,*/*");
    http.addHeader("User-Agent", "Mozilla/5.0");
    int code = http.GET();
    if (code == 200) {
      int got = 0;
      uint32_t t0 = millis();
      while (got < outn - 1 && millis() - t0 < timeout) {
        int n = http.getStream().available();
        if (n > 0) {
          if (n > 1024) n = 1024;
          if (got + n > outn - 1) n = outn - 1 - got;
          int r = http.getStream().readBytes(out + got, n);
          if (r <= 0) break;
          got += r;
          delay(3);
          continue;
        }
        if (!http.connected()) break;
        delay(2);
      }
      out[got] = 0;
      ok = got > 0;
    }
    http.end();
  }
  c.stop();
  httpUnlock();
  return ok;
}

bool httpGetPlain(const char *url, char *out, int outn, uint16_t timeout) {
  if (!out || outn < 8) return false;
  out[0] = 0;
  if (WiFi.status() != WL_CONNECTED) return false;
  if (strncmp(url, "http://", 7) != 0) return false;
  const char *slash = strchr(url + 7, '/');
  if (!slash) return false;
  char host[96];
  int hlen = (int)(slash - (url + 7));
  if (hlen < 1 || hlen >= (int)sizeof(host)) return false;
  memcpy(host, url + 7, hlen);
  host[hlen] = 0;
  int port = 80;
  char *colon = strchr(host, ':');
  if (colon) {
    *colon = 0;
    port = atoi(colon + 1);
    if (port <= 0) port = 80;
  }
  if (!httpLock()) return false;
  WiFiClient c;
  c.setTimeout(200);
  bool ok = false;
  if (c.connect(host, (uint16_t)port, (int32_t)timeout)) {
    c.printf("GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: %s\r\nAccept: */*\r\nConnection: close\r\n\r\n",
             slash, host, HFS_UA);
    int got = 0;
    uint32_t t1 = millis();
    while (got < outn - 1 && millis() - t1 < timeout) {
      int n = c.available();
      if (n > 0) {
        if (n > 256) n = 256;
        if (got + n > outn - 1) n = outn - 1 - got;
        int r = c.read((uint8_t *)out + got, n);
        if (r <= 0) break;
        got += r;
        continue;
      }
      if (!c.connected()) break;
      delay(2);
    }
    out[got] = 0;
    char *body = strstr(out, "\r\n\r\n");
    if (body && strncmp(out, "HTTP/1.", 7) == 0 && strstr(out, " 200 ")) {
      body += 4;
      int n = (int)strlen(body);
      memmove(out, body, n + 1);
      ok = n > 20;
    } else
      out[0] = 0;
  }
  c.stop();
  httpUnlock();
  return ok;
}

bool jpgPlot(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t *bitmap) {
  if (!jpgSrc) return 0;
  for (uint16_t j = 0; j < h; j++) {
    int yy = y + j;
    if (yy < 0 || yy >= SRC_H) continue;
    for (uint16_t i = 0; i < w; i++) {
      int xx = x + i;
      if (xx < 0 || xx >= SRC_W) continue;
      jpgSrc[yy * SRC_W + xx] = bitmap[j * w + i];
    }
    if ((yy & 7) == 7) delay(1);
  }
  return 1;
}

bool ensureJpgSrc() {
  if (jpgSrc) return true;
  jpgSrc = (uint16_t *)ps_malloc((size_t)SRC_W * SRC_H * 2);
  return jpgSrc != nullptr;
}

bool ensureMapFb() {
  if (mapFb) return true;
  mapFb = (uint16_t *)ps_malloc((size_t)PW * MAP_H * 2);
  return mapFb != nullptr;
}

void scaleMapUp() {
  if (!jpgSrc || !mapFb) return;
  int sw = mapSrcW > 0 ? mapSrcW : SRC_W;
  int sh = mapSrcH > 0 ? mapSrcH : SRC_H;
  for (int y = 0; y < MAP_H; y++) {
    int sy = y * sh / MAP_H;
    if (sy >= sh) sy = sh - 1;
    for (int x = 0; x < PW; x++) {
      int sx = x * sw / PW;
      if (sx >= sw) sx = sw - 1;
      mapFb[y * PW + x] = shade565(jpgSrc[sy * SRC_W + sx]);
    }
    if ((y & 7) == 7) delay(1);
  }
  mapShade = shadeNum();
}

int mapSpanNm() {
  int span = rangeNm * (PW / 2) / RR + 35;
  if (span < 1) span = 1;
  return span;
}

void bbox(float &minLon, float &minLat, float &maxLon, float &maxLat) {
  float c = cosf(homeLat * 0.0174533f);
  if (c < 0.3f) c = 0.3f;
  float nm = (float)mapSpanNm();
  float dLon = nm / (60.0f * c);
  float aspect = (float)PW / (float)MAP_H;
  float dLat = dLon * c / aspect;
  minLon = homeLon - dLon;
  maxLon = homeLon + dLon;
  minLat = homeLat - dLat;
  maxLat = homeLat + dLat;
}

bool fetchJpegMap(const char *url) {
  if (!ensureJpgSrc() || !ensureMapFb()) return false;
  const uint16_t SENT = 0x0001;
  for (int y = 0; y < SRC_H; y++) {
    for (int x = 0; x < SRC_W; x++) jpgSrc[y * SRC_W + x] = SENT;
    if ((y & 7) == 7) delay(1);
  }
  uint8_t *buf = nullptr;
  int got = 0;
  if (!httpGetBin(url, &buf, &got)) return false;
  TJpgDec.setJpgScale(1);
  TJpgDec.setCallback(jpgPlot);
  TJpgDec.setSwapBytes(false);
  bool ok = TJpgDec.drawJpg(0, 0, buf, (uint32_t)got) == 0;
  if (!ok) {
    TJpgDec.setSwapBytes(true);
    ok = TJpgDec.drawJpg(0, 0, buf, (uint32_t)got) == 0;
  }
  free(buf);
  if (!ok) return false;
  int filled = 0;
  for (int i = 0; i < SRC_W * SRC_H; i++)
    if (jpgSrc[i] != SENT) filled++;
  if (filled < (SRC_W * SRC_H) / 20) return false;
  jpgSrcClean = true;
  scaleMapUp();
  return true;
}

const char *mapService() {
  if (mapStyle) return "World_Imagery";
  if (!dayMode) return "Canvas/World_Dark_Gray_Base";
  return "World_Street_Map";
}

bool fetchMap() {
  lastMapTry = millis();
  if (!mapOn || !wifiLinked()) return false;
  float minLon, minLat, maxLon, maxLat;
  bbox(minLon, minLat, maxLon, maxLat);
  mapSrcW = SRC_W;
  mapSrcH = SRC_H;
  char url[420];
  const char *trySvc[2];
  trySvc[0] = mapService();
  trySvc[1] = (!dayMode && !mapStyle) ? "World_Imagery" : (mapStyle ? "World_Street_Map" : "World_Imagery");
  for (int k = 0; k < 2; k++) {
    if (k && !strcmp(trySvc[0], trySvc[1])) continue;
    snprintf(url, sizeof(url),
             "https://server.arcgisonline.com/ArcGIS/rest/services/%s/MapServer/export"
             "?bbox=%.5f,%.5f,%.5f,%.5f&bboxSR=4326&imageSR=4326&size=%d,%d&format=jpg&f=image",
             trySvc[k], minLon, minLat, maxLon, maxLat, mapSrcW, mapSrcH);
    if (fetchJpegMap(url)) {
      mapOk = true;
      mapFresh = true;
      mapHaveStyle = mapStyle;
      mapNm = mapSpanNm();
      bakeMapLook();
      if (stormOn) paintStormOnMap();
      lastMap = millis();
      return true;
    }
  }
  return false;
}

extern "C" {
size_t tinfl_decompress_mem_to_mem(void *pOut_buf, size_t out_buf_len, const void *pSrc_buf,
                                   size_t src_buf_len, int flags);
}

uint32_t be32(const uint8_t *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

int paeth(int a, int b, int c) {
  int p = a + b - c;
  int pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
  if (pa <= pb && pa <= pc) return a;
  if (pb <= pc) return b;
  return c;
}

bool pngRgba(const uint8_t *png, int len, uint8_t **pix, int *w, int *h) {
  *pix = nullptr;
  *w = 0;
  *h = 0;
  if (!png || len < 32) return false;
  static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
  if (memcmp(png, sig, 8) != 0) return false;
  int width = 0, height = 0, bpp = 0;
  uint8_t *idat = nullptr;
  int idn = 0, idCap = 0;
  int p = 8;
  while (p + 12 <= len) {
    uint32_t n = be32(png + p);
    if (n > 200000 || p + 12 + (int)n > len) break;
    const uint8_t *typ = png + p + 4;
    const uint8_t *data = png + p + 8;
    if (!memcmp(typ, "IHDR", 4) && n >= 13) {
      width = (int)be32(data);
      height = (int)be32(data + 4);
      if (data[8] != 8 || data[12] != 0) break;
      if (data[9] == 6) bpp = 4;
      else if (data[9] == 2) bpp = 3;
      else break;
    } else if (!memcmp(typ, "IDAT", 4) && n > 0) {
      if (idn + (int)n > 180000) break;
      if (idn + (int)n > idCap) {
        int nc = idn + (int)n + 1024;
        uint8_t *grow = (uint8_t *)psAlloc(nc);
        if (!grow) break;
        if (idat && idn) memcpy(grow, idat, idn);
        if (idat) free(idat);
        idat = grow;
        idCap = nc;
      }
      memcpy(idat + idn, data, n);
      idn += (int)n;
    } else if (!memcmp(typ, "IEND", 4))
      break;
    p += 12 + (int)n;
  }
  bool ok = false;
  uint8_t *raw = nullptr;
  uint8_t *out = nullptr;
  if (idat && bpp && width >= 8 && height >= 8 && width <= 640 && height <= 480) {
    size_t rawLen = (size_t)height * (width * bpp + 1);
    if (rawLen > 0 && rawLen < 400000) {
      raw = (uint8_t *)psAlloc(rawLen);
      size_t got = raw ? tinfl_decompress_mem_to_mem(raw, rawLen, idat, (size_t)idn, 1 | 4) : (size_t)-1;
      if (raw && got != (size_t)-1 && got >= rawLen) {
        out = (uint8_t *)psAlloc((size_t)width * height * 4);
        if (out) {
          int stride = width * bpp;
          uint8_t *prev = (uint8_t *)calloc(stride, 1);
          uint8_t *row = (uint8_t *)malloc(stride);
          if (prev && row) {
            for (int y = 0; y < height; y++) {
              const uint8_t *src = raw + y * (stride + 1);
              uint8_t ft = src[0];
              src++;
              for (int x = 0; x < stride; x++) {
                int left = x >= bpp ? row[x - bpp] : 0;
                int up = prev[x];
                int ul = x >= bpp ? prev[x - bpp] : 0;
                int v = src[x];
                if (ft == 1) v += left;
                else if (ft == 2) v += up;
                else if (ft == 3) v += (left + up) / 2;
                else if (ft == 4) v += paeth(left, up, ul);
                row[x] = (uint8_t)v;
              }
              memcpy(prev, row, stride);
              uint8_t *dst = out + y * width * 4;
              for (int x = 0; x < width; x++) {
                const uint8_t *s = row + x * bpp;
                dst[x * 4] = s[0];
                dst[x * 4 + 1] = s[1];
                dst[x * 4 + 2] = s[2];
                dst[x * 4 + 3] = bpp == 4 ? s[3] : 255;
              }
            }
            *pix = out;
            *w = width;
            *h = height;
            ok = true;
            out = nullptr;
          }
          if (prev) free(prev);
          if (row) free(row);
        }
      }
    }
  }
  if (out) free(out);
  if (raw) free(raw);
  if (idat) free(idat);
  return ok;
}

bool blendStorm(const uint8_t *pix, int sw, int sh) {
  if (!stormOn || !pix || !mapFb || sw < 1 || sh < 1) return false;
  for (int y = 0; y < MAP_H; y++) {
    if (!stormOn) return false;
    int sy = y * sh / MAP_H;
    if (sy >= sh) sy = sh - 1;
    const uint8_t *row = pix + sy * sw * 4;
    for (int x = 0; x < PW; x++) {
      int sx = x * sw / PW;
      if (sx >= sw) sx = sw - 1;
      const uint8_t *s = row + sx * 4;
      int a = s[3];
      if (a < 24) continue;
      uint16_t src = shade565((uint16_t)(((s[0] >> 3) << 11) | ((s[1] >> 2) << 5) | (s[2] >> 3)));
      if (a > 230) {
        mapFb[y * PW + x] = src;
        continue;
      }
      uint16_t dst = mapFb[y * PW + x];
      int dr = (dst >> 11) & 31, dg = (dst >> 5) & 63, db = dst & 31;
      int sr = (src >> 11) & 31, sg = (src >> 5) & 63, sb = src & 31;
      dr += (sr - dr) * a / 255;
      dg += (sg - dg) * a / 255;
      db += (sb - db) * a / 255;
      mapFb[y * PW + x] = (uint16_t)((dr << 11) | (dg << 5) | db);
    }
  }
  return stormOn;
}

void rebuildMapFb();

void paintStormOnMap() {
  if (!stormOn || !mapFb || !wifiLinked()) return;
  float minLon, minLat, maxLon, maxLat;
  bbox(minLon, minLat, maxLon, maxLat);
  char url[360];
  snprintf(url, sizeof(url),
           "http://mesonet.agron.iastate.edu/cgi-bin/wms/nexrad/n0q.cgi?SERVICE=WMS&REQUEST=GetMap"
           "&VERSION=1.1.1&LAYERS=nexrad-n0q-900913&FORMAT=image/png&TRANSPARENT=TRUE&SRS=EPSG:4326"
           "&BBOX=%.5f,%.5f,%.5f,%.5f&WIDTH=%d&HEIGHT=%d",
           minLon, minLat, maxLon, maxLat, 320, 176);
  uint8_t *file = nullptr;
  int flen = 0;
  uint8_t *pix = nullptr;
  int sw = 0, sh = 0;
  bool got = httpGetFile(url, &file, &flen, 160000, 8000) && pngRgba(file, flen, &pix, &sw, &sh);
  if (file) free(file);
  bool painted = got && stormOn && blendStorm(pix, sw, sh);
  if (pix) free(pix);
  if (!stormOn) {
    if (jpgSrcClean) rebuildMapFb();
    lastStorm = millis();
    return;
  }
  lastStorm = millis() - (painted ? 0 : 240000UL);
}

void rebuildMapFb() {
  if (!jpgSrcClean || !mapFb) return;
  scaleMapUp();
  bakeMapLook();
}

void fetchStorm() {
  if (!stormOn || !mapOn || !mapOk || !wifiLinked()) return;
  if (!jpgSrcClean) {
    fetchMap();
    return;
  }
  scaleMapUp();
  bakeMapLook();
  paintStormOnMap();
  mapFresh = true;
}

bool ensureIssFb() {
  if (issFb) return true;
  issFb = (uint16_t *)ps_malloc((size_t)PW * ISS_H * 2);
  return issFb != nullptr;
}

bool fetchIssMap() {
  lastIssMapTry = millis();
  if (issMapOk) return true;
  if (!ensureJpgSrc() || !ensureIssFb()) return false;
  jpgSrcClean = false;
  const uint16_t SENT = 0x0001;
  for (int y = 0; y < SRC_H; y++) {
    for (int x = 0; x < SRC_W; x++) jpgSrc[y * SRC_W + x] = SENT;
    if ((y & 7) == 7) delay(1);
  }
  TJpgDec.setJpgScale(1);
  TJpgDec.setCallback(jpgPlot);
  TJpgDec.setSwapBytes(false);
  bool ok = TJpgDec.drawJpg(0, 0, ISS_WORLD_JPG, ISS_WORLD_JPG_LEN) == 0;
  if (!ok) {
    TJpgDec.setSwapBytes(true);
    ok = TJpgDec.drawJpg(0, 0, ISS_WORLD_JPG, ISS_WORLD_JPG_LEN) == 0;
  }
  TJpgDec.setSwapBytes(false);
  if (!ok) return false;
  int filled = 0;
  for (int i = 0; i < ISS_SRC_W * ISS_SRC_H; i++) {
    int x = i % ISS_SRC_W, y = i / ISS_SRC_W;
    if (jpgSrc[y * SRC_W + x] != SENT) filled++;
  }
  if (filled < (ISS_SRC_W * ISS_SRC_H) / 20) return false;
  for (int y = 0; y < ISS_H; y++) {
    int sy = y * ISS_SRC_H / ISS_H;
    if (sy >= ISS_SRC_H) sy = ISS_SRC_H - 1;
    for (int x = 0; x < PW; x++) {
      int sx = x * ISS_SRC_W / PW;
      if (sx >= ISS_SRC_W) sx = ISS_SRC_W - 1;
      issFb[y * PW + x] = jpgSrc[sy * SRC_W + sx];
    }
  }
  issMapOk = true;
  return true;
}

void copyCall(char *dst, size_t n, const char *a, const char *b) {
  const char *src = a ? a : "";
  while (*src == ' ') src++;
  if (!*src) {
    src = b ? b : "";
    while (*src == ' ') src++;
  }
  if (!*src) src = "----";
  strlcpy(dst, src, n);
  for (char *s = dst; *s; ++s) {
    if (*s == ' ') {
      *s = 0;
      break;
    }
  }
}

void tagGeom(int ix, int iy, const char *call, int &bx, int &by, int &bw, int &bh) {
  const char *tag = (call && call[0]) ? call : "----";
  int tw = (int)strlen(tag) * 12;
  bw = tw + 10;
  bh = 22;
  bx = ix + 8;
  by = iy - 24;
  if (bx + bw + 2 > PW - 4) bx = ix - bw - 6;
  if (bx < 4) bx = 4;
  if (by < 4) by = iy + 8;
  if (by + bh > MAP_H) by = iy - 24;
}

void planeArrow(int ix, int iy, float hdg, uint16_t pc) {
  float h = hdg * 0.0174533f;
  int tipx = ix + (int)(sinf(h) * 16);
  int tipy = iy - (int)(cosf(h) * 16);
  int bxx = ix - (int)(sinf(h) * 7);
  int byy = iy + (int)(cosf(h) * 7);
  int px = (int)(cosf(h) * 9);
  int py = (int)(sinf(h) * 9);
  gfx->fillTriangle(tipx, tipy, bxx - px, byy - py, bxx + px, byy + py, pc);
}

void planeTag(int idx, int ix, int iy, const char *call, uint16_t pc) {
  char tag[10];
  strlcpy(tag, (call && call[0]) ? call : "----", sizeof(tag));
  int bx, by, bw, bh;
  tagGeom(ix, iy, tag, bx, by, bw, bh);
  gfx->setTextSize(2);
  gfx->fillRoundRect(bx, by, bw, bh, 3, COL_BLK);
  gfx->drawRoundRect(bx, by, bw, bh, 3, pc);
  gfx->setTextColor(COL_YEL, COL_BLK);
  gfx->setCursor(bx + 5, by + 3);
  gfx->print(tag);
  if (nMarks < MAX_PLANES) {
    marks[nMarks].idx = idx;
    marks[nMarks].x = ix;
    marks[nMarks].y = iy;
    marks[nMarks].bx = bx;
    marks[nMarks].by = by;
    marks[nMarks].bw = bw;
    marks[nMarks].bh = bh;
    nMarks++;
  }
}

int findPlane(const char *hex, const char *call) {
  if (hex && hex[0]) {
    for (int i = 0; i < nPlanes; i++) {
      if (planes[i].hex[0] && !strcasecmp(planes[i].hex, hex)) return i;
    }
  }
  if (call && call[0] && call[0] != '-') {
    for (int i = 0; i < nPlanes; i++) {
      if (planes[i].call[0] && !strcasecmp(planes[i].call, call)) return i;
    }
  }
  return -1;
}

void rememberSel() {
  selHex[0] = 0;
  if (selected >= 0 && selected < nPlanes && planes[selected].hex[0])
    strlcpy(selHex, planes[selected].hex, sizeof(selHex));
}

void restoreSel() {
  if (selHex[0]) {
    int i = findPlane(selHex, nullptr);
    if (i >= 0) {
      selected = i;
      return;
    }
  }
  if (selected >= nPlanes) selected = nPlanes ? 0 : -1;
}

void copyFacts(Plane &p, const Plane &k, bool routeToo) {
  if (routeToo && k.routeOk) {
    p.routeOk = true;
    strlcpy(p.orig, k.orig, sizeof(p.orig));
    strlcpy(p.dest, k.dest, sizeof(p.dest));
    strlcpy(p.origCity, k.origCity, sizeof(p.origCity));
    strlcpy(p.destCity, k.destCity, sizeof(p.destCity));
    strlcpy(p.airline, k.airline, sizeof(p.airline));
    acceptRoute(p, 0, 0, 0, 0);
  }
  if (k.factsOk) {
    p.factsOk = true;
    strlcpy(p.typeName, k.typeName, sizeof(p.typeName));
    strlcpy(p.mfr, k.mfr, sizeof(p.mfr));
    strlcpy(p.owner, k.owner, sizeof(p.owner));
    strlcpy(p.engines, k.engines, sizeof(p.engines));
    p.seats = k.seats;
    p.cruise = k.cruise;
    p.fl = k.fl;
  }
  if (k.timesOk) {
    p.timesOk = true;
    strlcpy(p.dep, k.dep, sizeof(p.dep));
    strlcpy(p.arr, k.arr, sizeof(p.arr));
    p.durMin = k.durMin;
  }
  p.maxAlt = k.maxAlt;
  p.maxGs = k.maxGs;
  if (p.alt > p.maxAlt) p.maxAlt = p.alt;
  if (p.gs > p.maxGs) p.maxGs = p.gs;
}

void applyKeep(Plane &p, const Plane *keep, int nKeep) {
  int hexHit = -1, callHit = -1;
  for (int i = 0; i < nKeep; i++) {
    if (hexHit < 0 && p.hex[0] && keep[i].hex[0] && !strcasecmp(p.hex, keep[i].hex))
      hexHit = i;
    if (callHit < 0 && p.call[0] && p.call[0] != '-' && keep[i].call[0] &&
        !strcasecmp(p.call, keep[i].call))
      callHit = i;
  }
  if (hexHit >= 0)
    copyFacts(p, keep[hexHit], true);
  else if (callHit >= 0)
    copyFacts(p, keep[callHit], false);
  else {
    if (p.alt > p.maxAlt) p.maxAlt = p.alt;
    if (p.gs > p.maxGs) p.maxGs = p.gs;
  }
}

void applyFactHold(Plane &p) {
  if (!factHoldOk) return;
  if (p.hex[0] && factHold.hex[0] && !strcasecmp(p.hex, factHold.hex))
    copyFacts(p, factHold, true);
}

void stashFacts(const Plane &p) {
  if (p.routeOk || p.factsOk || p.timesOk) {
    factHold = p;
    factHoldOk = true;
  }
}

bool airportCode(const char *s) {
  if (!s || !s[0] || s[0] == '-' || isdigit((unsigned char)s[0])) return false;
  int n = 0;
  while (s[n] && isalnum((unsigned char)s[n])) n++;
  return n >= 3 && n <= 4;
}

void applyRouteCodes(Plane &p, const char *o, const char *d) {
  if (airportCode(o)) {
    char code[8] = {0};
    int n = 0;
    while (o[n] && n < (int)sizeof(code) - 1 && isalnum((unsigned char)o[n])) {
      code[n] = (char)toupper((unsigned char)o[n]);
      n++;
    }
    if (strcasecmp(p.orig, code)) {
      strlcpy(p.orig, code, sizeof(p.orig));
      p.origCity[0] = 0;
    }
  }
  if (airportCode(d)) {
    char code[8] = {0};
    int n = 0;
    while (d[n] && n < (int)sizeof(code) - 1 && isalnum((unsigned char)d[n])) {
      code[n] = (char)toupper((unsigned char)d[n]);
      n++;
    }
    if (strcasecmp(p.dest, code)) {
      strlcpy(p.dest, code, sizeof(p.dest));
      p.destCity[0] = 0;
    }
  }
  if (p.orig[0] || p.dest[0]) {
    p.routeOk = true;
    const char *fn = placeName(p.orig, p.origCity);
    const char *tn = placeName(p.dest, p.destCity);
    if (fn[0]) strlcpy(p.origCity, fn, sizeof(p.origCity));
    if (tn[0]) strlcpy(p.destCity, tn, sizeof(p.destCity));
  }
}

void applyRouteStr(Plane &p, const char *route) {
  if (!route || !route[0]) return;
  char a[8] = {0}, b[8] = {0};
  while (*route && !isalpha((unsigned char)*route)) route++;
  int i = 0;
  while (route[i] && isalnum((unsigned char)route[i]) && i < 4) {
    a[i] = (char)toupper((unsigned char)route[i]);
    i++;
  }
  const char *r = route + i;
  while (*r && !isalpha((unsigned char)*r)) r++;
  i = 0;
  while (r[i] && isalnum((unsigned char)r[i]) && i < 4) {
    b[i] = (char)toupper((unsigned char)r[i]);
    i++;
  }
  if (strlen(a) >= 3 && strlen(b) >= 3) applyRouteCodes(p, a, b);
}

int snapshotKeep() {
  int nKeep = nPlanes;
  if (nKeep > MAX_PLANES) nKeep = MAX_PLANES;
  if (nKeep > 0) memcpy(keepStore, planes, sizeof(Plane) * nKeep);
  return nKeep;
}

void considerPlane(Plane &tmp, int &nBuild) {
  if (tmp.lat == 0.0f && tmp.lon == 0.0f) return;
  float d = nmBetween(tmp.lat, tmp.lon, homeLat, homeLon);
  if (d > (float)rangeNm + 8.0f) return;
  if (nBuild < MAX_PLANES) {
    inboundPlanes[nBuild++] = tmp;
    return;
  }
  int far = 0;
  float farD = nmBetween(inboundPlanes[0].lat, inboundPlanes[0].lon, homeLat, homeLon);
  for (int i = 1; i < nBuild; i++) {
    float di = nmBetween(inboundPlanes[i].lat, inboundPlanes[i].lon, homeLat, homeLon);
    if (di > farD) {
      farD = di;
      far = i;
    }
  }
  if (d < farD) inboundPlanes[far] = tmp;
}

bool planePasses(int i) {
  if (i < 0 || i >= nPlanes) return false;
  Plane &p = planes[i];
  if (filtAlt == 1 && p.alt >= 1000) return false;
  if (filtAlt == 2 && (p.alt < 1000 || p.alt >= 18000)) return false;
  if (filtAlt == 3 && p.alt < 18000) return false;
  if (filtSq == 1 && p.squawk != 1200) return false;
  if (filtSq == 2 && p.squawk != 7500 && p.squawk != 7600 && p.squawk != 7700) return false;
  if (filtAir[0]) {
    char pre[4];
    int n = 0;
    for (int k = 0; p.call[k] && n < 3; k++) {
      if (!isalpha((unsigned char)p.call[k])) break;
      pre[n++] = (char)toupper((unsigned char)p.call[k]);
    }
    pre[n] = 0;
    if (n < 3 || strcasecmp(pre, filtAir)) return false;
  }
  if (filtType[0] && strcasecmp(p.type, filtType)) return false;
  return true;
}

int passingCount() {
  int n = 0;
  for (int i = 0; i < nPlanes; i++)
    if (planePasses(i)) n++;
  return n;
}

int passingAt(int nth) {
  int seen = 0;
  for (int i = 0; i < nPlanes; i++) {
    if (!planePasses(i)) continue;
    if (seen == nth) return i;
    seen++;
  }
  return -1;
}

int keepPassing(int *ord, int n) {
  int w = 0;
  for (int i = 0; i < n; i++)
    if (planePasses(ord[i])) ord[w++] = ord[i];
  return w;
}

void trailPush(int i) {
  if (!crumbs || i < 0 || i >= nPlanes || !planes[i].hex[0]) return;
  int slot = -1, blank = -1;
  for (int c = 0; c < MAX_PLANES; c++) {
    if (!crumbs[c].hex[0]) {
      if (blank < 0) blank = c;
      continue;
    }
    if (!strcasecmp(crumbs[c].hex, planes[i].hex)) {
      slot = c;
      break;
    }
  }
  if (slot < 0) {
    if (blank < 0) {
      for (int c = 0; c < MAX_PLANES && blank < 0; c++) {
        bool live = false;
        for (int p = 0; p < nPlanes; p++)
          if (planes[p].hex[0] && !strcasecmp(planes[p].hex, crumbs[c].hex)) live = true;
        if (!live) blank = c;
      }
    }
    if (blank < 0) return;
    slot = blank;
    memset(&crumbs[slot], 0, sizeof(crumbs[slot]));
    strlcpy(crumbs[slot].hex, planes[i].hex, sizeof(crumbs[slot].hex));
  }
  Crumb &c = crumbs[slot];
  if (c.n > 0) {
    float d = nmBetween(c.lat[c.n - 1], c.lon[c.n - 1], planes[i].lat, planes[i].lon);
    if (d < 0.15f) return;
  }
  if (c.n >= 16) {
    memmove(c.lat, c.lat + 1, sizeof(float) * 15);
    memmove(c.lon, c.lon + 1, sizeof(float) * 15);
    c.n = 15;
  }
  c.lat[c.n] = planes[i].lat;
  c.lon[c.n] = planes[i].lon;
  c.n++;
}

void trailRemember() {
  for (int i = 0; i < nPlanes; i++) trailPush(i);
}

void drawTrails() {
  if (!trailOn || !crumbs) return;
  for (int c = 0; c < MAX_PLANES; c++) {
    if (crumbs[c].n < 2 || !crumbs[c].hex[0]) continue;
    int ix = -1;
    for (int i = 0; i < nPlanes; i++) {
      if (planes[i].hex[0] && !strcasecmp(planes[i].hex, crumbs[c].hex)) {
        ix = i;
        break;
      }
    }
    if (ix < 0 || !planePasses(ix)) continue;
    float x0, y0, x1, y1;
    llToXY(crumbs[c].lat[0], crumbs[c].lon[0], x0, y0);
    for (int k = 1; k < crumbs[c].n; k++) {
      llToXY(crumbs[c].lat[k], crumbs[c].lon[k], x1, y1);
      bool a = x0 >= 0 && x0 < PW && y0 >= 0 && y0 < MAP_H;
      bool b = x1 >= 0 && x1 < PW && y1 >= 0 && y1 < MAP_H;
      if (a && b) gfx->drawLine((int)x0, (int)y0, (int)x1, (int)y1, COL_CYN);
      x0 = x1;
      y0 = y1;
    }
  }
}

void cyclePick(char *cur, int cap, bool useType) {
  char bag[24][8];
  int n = 0;
  for (int i = 0; i < nPlanes && n < 24; i++) {
    char tok[8];
    tok[0] = 0;
    if (useType) {
      if (planes[i].type[0]) strlcpy(tok, planes[i].type, sizeof(tok));
    } else {
      int k = 0;
      for (int p = 0; planes[i].call[p] && k < 3; p++) {
        if (!isalpha((unsigned char)planes[i].call[p])) break;
        tok[k++] = (char)toupper((unsigned char)planes[i].call[p]);
      }
      tok[k] = 0;
      if (k < 3) tok[0] = 0;
    }
    if (!tok[0]) continue;
    bool seen = false;
    for (int j = 0; j < n; j++)
      if (!strcasecmp(bag[j], tok)) seen = true;
    if (!seen) strlcpy(bag[n++], tok, sizeof(bag[0]));
  }
  if (!cur[0]) {
    if (n) strlcpy(cur, bag[0], cap);
    return;
  }
  int at = -1;
  for (int j = 0; j < n; j++)
    if (!strcasecmp(bag[j], cur)) at = j;
  if (at < 0 || at + 1 >= n) cur[0] = 0;
  else strlcpy(cur, bag[at + 1], cap);
}

void commitPlanes(int nBuild) {
  if (nBuild > 0) memcpy(planes, inboundPlanes, sizeof(Plane) * (size_t)nBuild);
  nPlanes = nBuild;
  trailRemember();
}

void fillTypeFacts(Plane &p) {
  struct Row {
    const char *icao, *name, *mfr, *eng;
    int seats, cruise, fl;
  };
  static const Row rows[] = {
      {"B738", "737-800", "Boeing", "2x CFM56-7B", 189, 453, 410},
      {"B737", "737-700", "Boeing", "2x CFM56-7B", 143, 450, 410},
      {"B739", "737-900", "Boeing", "2x CFM56-7B", 189, 453, 410},
      {"B38M", "737 MAX 8", "Boeing", "2x LEAP-1B", 189, 453, 410},
      {"A320", "A320", "Airbus", "2x CFM56/V2500", 180, 447, 390},
      {"A321", "A321", "Airbus", "2x CFM/IAE", 220, 447, 390},
      {"A21N", "A321neo", "Airbus", "2x LEAP/PW1100", 220, 450, 390},
      {"A20N", "A320neo", "Airbus", "2x LEAP/PW1100", 180, 450, 390},
      {"A319", "A319", "Airbus", "2x CFM56", 156, 447, 390},
      {"B77W", "777-300ER", "Boeing", "2x GE90-115B", 396, 490, 431},
      {"B772", "777-200", "Boeing", "2x GE90/Trent", 314, 490, 431},
      {"B788", "787-8", "Boeing", "2x GEnx/Trent", 242, 488, 430},
      {"B789", "787-9", "Boeing", "2x GEnx/Trent", 296, 488, 430},
      {"A333", "A330-300", "Airbus", "2x Trent/PW", 335, 470, 411},
      {"E75L", "E175", "Embraer", "2x CF34-8E", 76, 430, 410},
      {"E190", "E190", "Embraer", "2x CF34-10E", 100, 447, 410},
      {"CRJ9", "CRJ-900", "Bombardier", "2x CF34-8C", 76, 447, 410},
      {"CRJ7", "CRJ-700", "Bombardier", "2x CF34-8C", 70, 447, 410},
      {"BCS3", "A220-300", "Airbus", "2x PW1500G", 160, 447, 410},
      {nullptr, nullptr, nullptr, nullptr, 0, 0, 0}};
  for (int i = 0; rows[i].icao; i++) {
    if (!strcasecmp(p.type, rows[i].icao)) {
      strlcpy(p.typeName, rows[i].name, sizeof(p.typeName));
      strlcpy(p.mfr, rows[i].mfr, sizeof(p.mfr));
      strlcpy(p.engines, rows[i].eng, sizeof(p.engines));
      p.seats = rows[i].seats;
      p.cruise = rows[i].cruise;
      p.fl = rows[i].fl;
      p.factsOk = true;
      return;
    }
  }
  if (!p.typeName[0] && p.type[0]) strlcpy(p.typeName, p.type, sizeof(p.typeName));
}

void fmtLocalClock(time_t t, char *out, int n) {
  if (t < 1700000000) {
    out[0] = 0;
    return;
  }
  struct tm ti;
  localtime_r(&t, &ti);
  int hr = ti.tm_hour % 12;
  if (!hr) hr = 12;
  snprintf(out, n, "%d:%02d%s", hr, ti.tm_min, ti.tm_hour >= 12 ? "PM" : "AM");
}

bool planeNearHome(const Plane &p) {
  return p.alt < 8000 && nmBetween(p.lat, p.lon, homeLat, homeLon) <= 15.0f;
}

void pinHomeEnd(Plane &p) {
  if (!planeNearHome(p)) return;
  if (icaoMatch(p.orig, homeIcao) || icaoMatch(p.dest, homeIcao)) return;
  if (p.gs < 80 || headingToward(p, homeLat, homeLon)) {
    strlcpy(p.dest, homeIcao, sizeof(p.dest));
    p.destCity[0] = 0;
  } else {
    strlcpy(p.orig, homeIcao, sizeof(p.orig));
    p.origCity[0] = 0;
  }
}

bool acceptRoute(Plane &p, float oLat, float oLon, float dLat, float dLon) {
  if ((oLat == 0 && oLon == 0) || (dLat == 0 && dLon == 0)) {
    float a = 0, b = 0, c = 0, e = 0;
    if (fieldLL(p.orig, a, b)) {
      oLat = a;
      oLon = b;
    }
    if (fieldLL(p.dest, c, e)) {
      dLat = c;
      dLon = e;
    }
  }
  if (routeMissesPlane(p, oLat, oLon, dLat, dLon)) {
    clearRoute(p);
    return false;
  }
  finishTowns(p);
  return p.orig[0] || p.dest[0] || p.origCity[0] || p.destCity[0];
}

bool applyAdsbdb(Plane &p, JsonDocument &doc) {
  JsonObject a = doc["response"]["aircraft"];
  if (!a.isNull()) {
    if (!p.type[0]) strlcpy(p.type, a["icao_type"] | "", sizeof(p.type));
    strlcpy(p.typeName, a["type"] | p.typeName, sizeof(p.typeName));
    strlcpy(p.mfr, a["manufacturer"] | p.mfr, sizeof(p.mfr));
    strlcpy(p.owner, a["registered_owner"] | p.owner, sizeof(p.owner));
    if (!p.reg[0]) strlcpy(p.reg, a["registration"] | "", sizeof(p.reg));
    fillTypeFacts(p);
    p.factsOk = true;
  }
  JsonObject fr = doc["response"]["flightroute"];
  if (fr.isNull()) return false;
  JsonObject o = fr["origin"];
  JsonObject d = fr["destination"];
  if (o.isNull() && d.isNull()) return false;
  strlcpy(p.orig, o["icao_code"] | "", sizeof(p.orig));
  strlcpy(p.dest, d["icao_code"] | "", sizeof(p.dest));
  strlcpy(p.origCity, o["municipality"] | o["iata_code"] | p.orig, sizeof(p.origCity));
  strlcpy(p.destCity, d["municipality"] | d["iata_code"] | p.dest, sizeof(p.destCity));
  strlcpy(p.airline, fr["airline"]["name"] | "", sizeof(p.airline));
  p.routeOk = p.orig[0] || p.dest[0] || p.origCity[0] || p.destCity[0];
  float oLat = o["latitude"] | 0.0f;
  float oLon = o["longitude"] | 0.0f;
  float dLat = d["latitude"] | 0.0f;
  float dLon = d["longitude"] | 0.0f;
  return acceptRoute(p, oLat, oLon, dLat, dLon);
}

bool findIcaoAfter(const char *s, const char *key, char *out, int n) {
  if (!s || !key || n < 4) return false;
  const char *h = strstr(s, key);
  if (!h) return false;
  h += strlen(key);
  while (*h && !isalpha((unsigned char)*h)) h++;
  int i = 0;
  while (h[i] && isalnum((unsigned char)h[i]) && i < n - 1 && i < 4) {
    out[i] = (char)toupper((unsigned char)h[i]);
    i++;
  }
  out[i] = 0;
  return i >= 3;
}

void pullRouteFromBody(Plane &p, const char *s) {
  if (!s) return;
  char o[8] = {0}, d[8] = {0};
  findIcaoAfter(s, "\"origin\"", o, sizeof(o));
  if (!o[0]) findIcaoAfter(s, "\"icao_code\"", o, sizeof(o));
  const char *second = s;
  if (o[0]) {
    const char *hit = strstr(s, o);
    if (hit) second = hit + strlen(o);
  }
  findIcaoAfter(second, "\"destination\"", d, sizeof(d));
  if (!d[0]) findIcaoAfter(second, "\"icao_code\"", d, sizeof(d));
  if (o[0] || d[0]) {
    applyRouteCodes(p, o, d);
    return;
  }
  const char *rte = strstr(s, "\"route\"");
  if (rte) applyRouteStr(p, rte);
  else applyRouteStr(p, s);
}

bool haveTowns(const Plane &p) {
  return p.origCity[0] && p.destCity[0];
}

void finishTowns(Plane &p) {
  const char *t = placeName(p.orig, p.origCity);
  if (t[0]) strlcpy(p.origCity, t, sizeof(p.origCity));
  else if (!p.origCity[0] && p.orig[0]) strlcpy(p.origCity, p.orig, sizeof(p.origCity));
  t = placeName(p.dest, p.destCity);
  if (t[0]) strlcpy(p.destCity, t, sizeof(p.destCity));
  else if (!p.destCity[0] && p.dest[0]) strlcpy(p.destCity, p.dest, sizeof(p.destCity));
  p.routeOk = p.orig[0] || p.dest[0] || p.origCity[0] || p.destCity[0];
}

float jsonNumAfter(const char *s, const char *lim, const char *key) {
  if (!s || !key) return 0;
  const char *h = strstr(s, key);
  if (!h || (lim && h >= lim)) return 0;
  h += strlen(key);
  while (*h && (*h == '"' || *h == ':' || *h == ' ' || *h == '\t')) h++;
  return (float)atof(h);
}

void pullTownsFromBody(Plane &p, const char *s) {
  if (!s || haveTowns(p)) return;
  const char *org = strstr(s, "\"origin\"");
  const char *dst = strstr(s, "\"destination\"");
  if (!org) return;
  const char *limO = dst ? dst : org + 2000;
  jsonKey(org, limO, "\"municipality\":", p.origCity, sizeof(p.origCity));
  if (!p.orig[0]) jsonKey(org, limO, "\"icao_code\":", p.orig, sizeof(p.orig));
  if (dst) {
    jsonKey(dst, dst + 2000, "\"municipality\":", p.destCity, sizeof(p.destCity));
    if (!p.dest[0]) jsonKey(dst, dst + 2000, "\"icao_code\":", p.dest, sizeof(p.dest));
  }
  float oLat = jsonNumAfter(org, limO, "\"latitude\"");
  float oLon = jsonNumAfter(org, limO, "\"longitude\"");
  float dLat = 0, dLon = 0;
  if (dst) {
    dLat = jsonNumAfter(dst, dst + 2000, "\"latitude\"");
    dLon = jsonNumAfter(dst, dst + 2000, "\"longitude\"");
  }
  acceptRoute(p, oLat, oLon, dLat, dLon);
}

bool fieldLL(const char *icao, float &lat, float &lon) {
  if (!icao || !icao[0]) return false;
  for (int i = 0; homeFields[i].icao; i++) {
    if (icaoMatch(icao, homeFields[i].icao)) {
      lat = homeFields[i].lat;
      lon = homeFields[i].lon;
      return true;
    }
  }
  static const struct {
    const char *id;
    float la, lo;
  } extraLL[] = {{"EGLL", 51.4700f, -0.4543f},  {"EGKK", 51.1537f, -0.1821f},
                 {"EGSS", 51.8850f, 0.2350f},   {"EGPH", 55.9500f, -3.3725f},
                 {"EGCC", 53.3537f, -2.2750f},  {"LFPG", 49.0097f, 2.5479f},
                 {"EHAM", 52.3105f, 4.7683f},   {"EDDF", 50.0379f, 8.5622f},
                 {"EDDM", 48.3538f, 11.7861f},  {"LEMD", 40.4983f, -3.5676f},
                 {"LIRF", 41.8003f, 12.2389f},  {"RJTT", 35.5494f, 139.7798f},
                 {"RJAA", 35.7647f, 140.3864f}, {"VHHH", 22.3080f, 113.9185f},
                 {"OMDB", 25.2532f, 55.3657f},  {"OTHH", 25.2731f, 51.6081f},
                 {"YSSY", -33.9399f, 151.1753f},{"YMML", -37.6733f, 144.8433f},
                 {"CYYZ", 43.6772f, -79.6306f}, {"CYVR", 49.1947f, -123.1840f},
                 {"CYUL", 45.4706f, -73.7408f}, {"MMMX", 19.4363f, -99.0721f},
                 {"WSSS", 1.3644f, 103.9915f},  {"VTBS", 13.6811f, 100.7475f},
                 {"ZBAA", 40.0799f, 116.6031f}, {"VABB", 19.0896f, 72.8656f},
                 {nullptr, 0, 0}};
  for (int n = 0; extraLL[n].id; n++) {
    if (icaoMatch(icao, extraLL[n].id)) {
      lat = extraLL[n].la;
      lon = extraLL[n].lo;
      return true;
    }
  }
  return false;
}

bool altCallsign(const char *call, char *out, int n) {
  static const struct {
    const char *icao, *iata;
  } map[] = {{"AAL", "AA"}, {"UAL", "UA"}, {"DAL", "DL"}, {"SWA", "WN"}, {"ASA", "AS"},
             {"JBU", "B6"}, {"NKS", "NK"}, {"FFT", "F9"}, {"SKW", "OO"}, {"EDV", "9E"},
             {"RPA", "YX"}, {"ENY", "MQ"}, {"ASH", "YV"}, {"HAL", "HA"}, {"QXE", "QX"},
             {"CPZ", "CP"}, {"GJS", "G7"}, {"AWI", "ZW"}, {nullptr, nullptr}};
  if (!call || !out || n < 6) return false;
  for (int i = 0; map[i].icao; i++) {
    int a = (int)strlen(map[i].icao);
    int b = (int)strlen(map[i].iata);
    if (!strncmp(call, map[i].icao, a) && isdigit((unsigned char)call[a])) {
      snprintf(out, n, "%s%s", map[i].iata, call + a);
      return true;
    }
    if (!strncmp(call, map[i].iata, b) && isdigit((unsigned char)call[b])) {
      snprintf(out, n, "%s%s", map[i].icao, call + b);
      return true;
    }
  }
  return false;
}

bool fetchCallsignRoute(Plane &p, char *body, int CAP, const char *call) {
  if (!call || !call[0] || call[0] == '-') return false;
  char url[200];
  snprintf(url, sizeof(url), "https://api.adsbdb.com/v0/callsign/%s", call);
  if (!httpGetSmall(url, body, CAP, 5000)) return false;
  bool saw = false;
  JsonDocument doc;
  if (!deserializeJson(doc, body)) {
    saw = !doc["response"]["flightroute"].isNull();
    applyAdsbdb(p, doc);
  }
  if (!haveTowns(p) && !saw) pullTownsFromBody(p, body);
  return haveTowns(p);
}

void fetchHexdbRoute(Plane &p, char *body, int CAP, const char *call) {
  if (!call || !call[0] || call[0] == '-') return;
  char url[200];
  snprintf(url, sizeof(url), "https://hexdb.net/callsign-route-api?callsign=%s", call);
  if (!httpGetSmall(url, body, CAP, 3000)) return;
  const char *rte = strstr(body, "\"route\"");
  if (!rte) rte = strstr(body, "\"Route\"");
  if (rte) {
    rte = strchr(rte + 7, '"');
    if (rte) applyRouteStr(p, rte + 1);
  } else if (airportCode(body))
    applyRouteStr(p, body);
  acceptRoute(p, 0, 0, 0, 0);
}

bool sameToken(const char *a, const char *b) {
  if (!a || !b || !a[0] || !b[0]) return false;
  while (*a && *b) {
    while (*a == ' ') a++;
    while (*b == ' ') b++;
    if (!*a || !*b) break;
    if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) return false;
    a++;
    b++;
  }
  while (*a == ' ') a++;
  while (*b == ' ') b++;
  return !*a && !*b;
}

bool takeFr24Live(Plane &p, JsonObject det, char *bestO, char *bestD, float &bestNm, bool &got) {
  if (det.isNull()) return false;
  const char *from = det["schd_from"] | "";
  const char *to = det["schd_to"] | "";
  if (!airportCode(from) || !airportCode(to)) return false;
  const char *cs = det["callsign"] | "";
  const char *rg = det["reg"] | "";
  bool idOk = sameToken(cs, p.call) || (p.reg[0] && sameToken(rg, p.reg));
  if (!idOk) return false;
  float lat = det["lat"] | 0.0f;
  float lon = det["lon"] | 0.0f;
  if ((lat == 0 && lon == 0) || (p.lat == 0 && p.lon == 0)) return false;
  float dist = nmBetween(p.lat, p.lon, lat, lon);
  if (dist > 150.0f) return false;
  if (!got || dist < bestNm) {
    strlcpy(bestO, from, 8);
    strlcpy(bestD, to, 8);
    bestNm = dist;
    got = true;
  }
  return true;
}

bool fetchFr24LiveRoute(Plane &p, char *body, int CAP, const char *qraw) {
  if (!qraw || !qraw[0] || qraw[0] == '-') return false;
  char q[12] = {0};
  int n = 0;
  for (const char *s = qraw; *s && n < 10; s++) {
    if (*s != ' ' && *s != '-') q[n++] = *s;
  }
  if (n < 3) return false;
  char url[220];
  snprintf(url, sizeof(url),
           "https://www.flightradar24.com/v1/search/web/find?query=%s&limit=8", q);
  if (!httpGetSmall(url, body, CAP, 5000)) return false;
  char bestO[8] = {0}, bestD[8] = {0};
  float bestNm = 9999.0f;
  bool got = false;
  JsonDocument doc;
  if (!deserializeJson(doc, body) && doc["results"].is<JsonArray>()) {
    for (JsonObject r : doc["results"].as<JsonArray>()) {
      if (strcmp(r["type"] | "", "live")) continue;
      takeFr24Live(p, r["detail"], bestO, bestD, bestNm, got);
    }
  }
  if (!got) return false;
  applyRouteCodes(p, bestO, bestD);
  return acceptRoute(p, 0, 0, 0, 0);
}

void fetchOpenskyRoute(Plane &p, char *body, int CAP) {
  if (!body || !p.hex[0]) return;
  time_t now = 0;
  if (!liveClock(&now) || now < 1700000000) return;
  char hex[12];
  strlcpy(hex, p.hex, sizeof(hex));
  for (char *s = hex; *s; ++s) *s = (char)tolower((unsigned char)*s);
  char url[220];
  snprintf(url, sizeof(url),
           "https://opensky-network.org/api/flights/aircraft?icao24=%s&begin=%lu&end=%lu", hex,
           (unsigned long)(now - 28800UL), (unsigned long)now);
  if (!httpGetSmall(url, body, CAP, 4000)) return;
  const char *dep = nullptr;
  for (const char *scan = body; (scan = strstr(scan, "\"estDepartureAirport\"")); scan += 20)
    dep = scan;
  if (!dep) return;
  const char *arr = strstr(dep, "\"estArrivalAirport\"");
  char o[8] = {0}, d[8] = {0};
  const char *q = strchr(dep, ':');
  if (q) {
    q = strchr(q, '"');
    if (q && q[1] && q[1] != '"' && strncmp(q + 1, "null", 4)) {
      q++;
      int i = 0;
      while (q[i] && q[i] != '"' && i < 4) {
        o[i] = (char)toupper((unsigned char)q[i]);
        i++;
      }
    }
  }
  if (arr) {
    q = strchr(arr, ':');
    if (q) {
      q = strchr(q, '"');
      if (q && q[1] && q[1] != '"' && strncmp(q + 1, "null", 4)) {
        q++;
        int i = 0;
        while (q[i] && q[i] != '"' && i < 4) {
          d[i] = (char)toupper((unsigned char)q[i]);
          i++;
        }
      }
    }
  }
  if (!o[0] && !d[0]) return;
  if (o[0] && d[0])
    applyRouteCodes(p, o, d);
  else if (o[0]) {
    applyRouteCodes(p, o, "");
  }
  acceptRoute(p, 0, 0, 0, 0);
}

void fetchAircraft(Plane &p) {
  if (!p.hex[0] && !p.reg[0] && !(p.call[0] && p.call[0] != '-')) return;
  const int CAP = 12000;
  char *body = (char *)ps_malloc(CAP);
  if (!body) body = (char *)malloc(CAP);
  if (!body) return;
  clearRoute(p);
  if (p.call[0] && p.call[0] != '-') {
    fetchCallsignRoute(p, body, CAP, p.call);
    if (!haveTowns(p)) {
      char alt[12];
      if (altCallsign(p.call, alt, sizeof(alt))) fetchCallsignRoute(p, body, CAP, alt);
    }
  }
  if (!haveTowns(p) && p.call[0] && p.call[0] != '-') {
    fetchFr24LiveRoute(p, body, CAP, p.call);
    if (!haveTowns(p)) {
      char alt[12];
      if (altCallsign(p.call, alt, sizeof(alt))) fetchFr24LiveRoute(p, body, CAP, alt);
    }
  }
  if (!haveTowns(p) && p.reg[0]) fetchFr24LiveRoute(p, body, CAP, p.reg);
  if (!haveTowns(p)) fetchOpenskyRoute(p, body, CAP);
  if (!p.orig[0] && !p.dest[0]) clearRoute(p);
  else finishTowns(p);
  free(body);
  fillTypeFacts(p);
  stashFacts(p);
}

bool parsePlanes(JsonDocument &doc) {
  if (doc["error"].is<const char*>()) return false;
  if (!doc["ac"].is<JsonArray>()) return false;
  JsonArray ac = doc["ac"].as<JsonArray>();
  int nKeep = snapshotKeep();
  rememberSel();
  int nBuild = 0;
  for (JsonObject o : ac) {
    if (o["lat"].isNull() || o["lon"].isNull()) continue;
    Plane p;
    memset(&p, 0, sizeof(p));
    p.lat = o["lat"].as<float>();
    p.lon = o["lon"].as<float>();
    if (o["alt_baro"].is<const char*>()) p.alt = 0;
    else {
      p.alt = (int)o["alt_baro"].as<float>();
      if (p.alt > 60000) p.alt = 0;
    }
    p.gs = (int)(o["gs"] | 0);
    p.hdg = (int)(o["track"] | 0);
    p.vs = (int)(o["baro_rate"] | 0);
    p.squawk = atoi(o["squawk"] | "0");
    strlcpy(p.hex, o["hex"] | "", sizeof(p.hex));
    copyCall(p.call, sizeof(p.call), o["flight"] | "", o["r"] | "");
    strlcpy(p.reg, o["r"] | "", sizeof(p.reg));
    strlcpy(p.type, o["t"] | "", sizeof(p.type));
    applyKeep(p, keepStore, nKeep);
    applyFactHold(p);
    fillTypeFacts(p);
    stashFacts(p);
    considerPlane(p, nBuild);
  }
  commitPlanes(nBuild);
  restoreSel();
  lastPlanesAt = millis();
  return true;
}

bool jsonFind(const char *s, const char *lim, const char *key, const char **val) {
  const char *hit = strstr(s, key);
  if (!hit || hit >= lim) return false;
  *val = hit + strlen(key);
  return true;
}

void copyQuoted(const char *v, char *dst, int n) {
  dst[0] = 0;
  if (!v || n < 2) return;
  while (*v == ' ') v++;
  if (*v != '"') return;
  v++;
  int i = 0;
  while (i < n - 1 && v[i] && v[i] != '"') {
    dst[i] = v[i];
    i++;
  }
  dst[i] = 0;
}

bool parsePlanesRaw(char *buf, int n) {
  if (!buf || n < 8) return false;
  if (!strstr(buf, "\"ac\"")) return false;
  int nKeep = snapshotKeep();
  rememberSel();
  int nBuild = 0;
  char *p = buf;
  char *end = buf + n;
  for (;;) {
    char *hex = strstr(p, "\"hex\":");
    if (!hex || hex >= end) break;
    char *next = strstr(hex + 6, "\"hex\":");
    char *lim = (next && next < hex + 2400) ? next : hex + 2400;
    if (lim > end) lim = end;
    const char *v = nullptr;
    if (!jsonFind(hex, lim, "\"lat\":", &v) || *v == '"') {
      p = hex + 6;
      continue;
    }
    float lat = atof(v);
    if (!jsonFind(hex, lim, "\"lon\":", &v)) {
      p = hex + 6;
      continue;
    }
    float lon = atof(v);
    Plane pl;
    memset(&pl, 0, sizeof(pl));
    pl.lat = lat;
    pl.lon = lon;
    if (jsonFind(hex, lim, "\"alt_baro\":", &v)) {
      if (*v == '"') pl.alt = 0;
      else {
        pl.alt = (int)atof(v);
        if (pl.alt > 60000) pl.alt = 0;
      }
    }
    if (jsonFind(hex, lim, "\"gs\":", &v)) pl.gs = (int)atof(v);
    if (jsonFind(hex, lim, "\"track\":", &v)) pl.hdg = (int)atof(v);
    if (jsonFind(hex, lim, "\"baro_rate\":", &v)) pl.vs = (int)atof(v);
    char flight[12] = "", reg[12] = "";
    if (jsonFind(hex, lim, "\"hex\":", &v)) copyQuoted(v, pl.hex, sizeof(pl.hex));
    if (jsonFind(hex, lim, "\"flight\":", &v)) copyQuoted(v, flight, sizeof(flight));
    if (jsonFind(hex, lim, "\"r\":", &v)) copyQuoted(v, reg, sizeof(reg));
    if (jsonFind(hex, lim, "\"t\":", &v)) copyQuoted(v, pl.type, sizeof(pl.type));
    if (jsonFind(hex, lim, "\"squawk\":", &v)) {
      if (*v == '"') pl.squawk = atoi(v + 1);
      else pl.squawk = atoi(v);
    }
    copyCall(pl.call, sizeof(pl.call), flight, reg);
    strlcpy(pl.reg, reg, sizeof(pl.reg));
    applyKeep(pl, keepStore, nKeep);
    applyFactHold(pl);
    fillTypeFacts(pl);
    stashFacts(pl);
    considerPlane(pl, nBuild);
    p = hex + 6;
  }
  commitPlanes(nBuild);
  restoreSel();
  lastPlanesAt = millis();
  return true;
}

bool fetchPlanesUrl(const char *fmt) {
  char url[220];
  snprintf(url, sizeof(url), fmt, homeLat, homeLon, rangeNm);
  if (!httpLock()) return false;
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient http;
  hfsHttp(http, 12000);
  http.setConnectTimeout(5000);
  http.begin(c, url);
  http.addHeader("Accept", "application/json");
  int code = http.GET();
  if (code != 200) {
    snprintf(planesErr, sizeof(planesErr), "HTTP %d", code);
    http.end();
    c.stop();
    httpUnlock();
    return false;
  }
  const int CAP = 250000;
  char *buf = (char *)psAlloc(CAP);
  if (!buf) buf = (char *)malloc(CAP);
  if (!buf) {
    strlcpy(planesErr, "NO MEM", sizeof(planesErr));
    http.end();
    c.stop();
    httpUnlock();
    return false;
  }
  WiFiClient &stream = http.getStream();
  int got = 0;
  int expect = http.getSize();
  uint32_t t0 = millis();
  while (got < CAP - 1 && millis() - t0 < 12000) {
    if (expect > 0 && got >= expect) break;
    int n = stream.available();
    if (n > 0) {
      if (n > 1024) n = 1024;
      if (got + n > CAP - 1) n = CAP - 1 - got;
      int r = stream.readBytes(buf + got, (size_t)n);
      if (r <= 0) break;
      got += r;
      delay(3);
      continue;
    }
    if (!http.connected()) break;
    delay(2);
  }
  buf[got] = 0;
  http.end();
  c.stop();
  httpUnlock();
  if (got < 8) {
    free(buf);
    strlcpy(planesErr, "EMPTY", sizeof(planesErr));
    return false;
  }
  bool ok = parsePlanesRaw(buf, got);
  free(buf);
  if (!ok) {
    strlcpy(planesErr, "JSON", sizeof(planesErr));
    return false;
  }
  planesErr[0] = 0;
  return true;
}

bool fetchOpensky() {
  float c = cosf(homeLat * 0.0174533f);
  if (c < 0.3f) c = 0.3f;
  float dLat = rangeNm / 60.0f;
  float dLon = rangeNm / (60.0f * c);
  char url[220];
  snprintf(url, sizeof(url),
           "https://opensky-network.org/api/states/all?lamin=%.3f&lomin=%.3f&lamax=%.3f&lomax=%.3f",
           homeLat - dLat, homeLon - dLon, homeLat + dLat, homeLon + dLon);
  if (!httpLock()) return false;
  WiFiClientSecure csec;
  csec.setInsecure();
  HTTPClient http;
  hfsHttp(http, 12000);
  http.begin(csec, url);
  http.addHeader("Accept", "application/json");
  int code = http.GET();
  if (code != 200) {
    snprintf(planesErr, sizeof(planesErr), "HTTP %d", code);
    http.end();
    csec.stop();
    httpUnlock();
    return false;
  }
  const int CAP = 160000;
  char *buf = (char *)psAlloc(CAP);
  if (!buf) buf = (char *)malloc(CAP);
  if (!buf) {
    strlcpy(planesErr, "NO MEM", sizeof(planesErr));
    http.end();
    csec.stop();
    httpUnlock();
    return false;
  }
  WiFiClient &stream = http.getStream();
  int got = 0;
  int expect = http.getSize();
  uint32_t t0 = millis();
  while (got < CAP - 1 && millis() - t0 < 12000) {
    if (expect > 0 && got >= expect) break;
    int n = stream.available();
    if (n > 0) {
      if (n > 1024) n = 1024;
      if (got + n > CAP - 1) n = CAP - 1 - got;
      int r = stream.readBytes(buf + got, (size_t)n);
      if (r <= 0) break;
      got += r;
      delay(3);
      continue;
    }
    if (!http.connected()) break;
    delay(2);
  }
  buf[got] = 0;
  http.end();
  csec.stop();
  httpUnlock();
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, buf);
  free(buf);
  if (err || !doc["states"].is<JsonArray>()) {
    strlcpy(planesErr, "JSON", sizeof(planesErr));
    return false;
  }
  int nKeep = snapshotKeep();
  rememberSel();
  int nBuild = 0;
  for (JsonArray s : doc["states"].as<JsonArray>()) {
    if (s[5].isNull() || s[6].isNull()) continue;
    Plane p;
    memset(&p, 0, sizeof(p));
    p.lon = s[5].as<float>();
    p.lat = s[6].as<float>();
    p.alt = s[8].as<bool>() ? 0 : (int)(s[7].as<float>() * 3.28084f);
    p.gs = (int)(s[9].as<float>() * 1.94384f);
    p.hdg = (int)s[10].as<float>();
    p.vs = (int)(s[11].as<float>() * 196.85f);
    strlcpy(p.hex, s[0] | "", sizeof(p.hex));
    copyCall(p.call, sizeof(p.call), s[1] | "", "");
    p.squawk = atoi(s[14] | "0");
    applyKeep(p, keepStore, nKeep);
    applyFactHold(p);
    fillTypeFacts(p);
    stashFacts(p);
    considerPlane(p, nBuild);
  }
  commitPlanes(nBuild);
  restoreSel();
  lastPlanesAt = millis();
  planesErr[0] = 0;
  return true;
}

bool fetchPlanes() {
  if (WiFi.status() != WL_CONNECTED) return false;
  if (fetchPlanesUrl("https://opendata.adsb.fi/api/v3/lat/%.4f/lon/%.4f/dist/%d"))
    return true;
  if (fetchPlanesUrl("https://api.adsb.lol/v2/lat/%.4f/lon/%.4f/dist/%d"))
    return true;
  return fetchOpensky();
}

const char *wxWord(int code) {
  if (code >= 199) return "tornado";
  if (code >= 95) return "thunder";
  if ((code >= 71 && code < 80) || (code >= 85 && code < 95)) return "snow";
  if (code >= 51) return "rain";
  if (code >= 45) return "fog";
  if (code >= 3) return "cloudy";
  if (wxKt >= 32) return "windy";
  if (code == 0) return "clear";
  return "partly cloudy";
}

const char *clockWxWord(int code, bool night) {
  const char *w = wxWord(code);
  if (!strcmp(w, "clear") && !night) return "sunny";
  return w;
}

const char *aqiWord(int a) {
  if (a <= 50) return "good";
  if (a <= 100) return "moderate";
  if (a <= 150) return "bad";
  if (a <= 200) return "unhealthy";
  if (a <= 300) return "severe";
  return "hazardous";
}

void copyHm(const char *s, char *dst) {
  const char *t = s ? strchr(s, 'T') : nullptr;
  if (!t || strlen(t) < 6) return;
  dst[0] = t[1];
  dst[1] = t[2];
  dst[2] = ':';
  dst[3] = t[4];
  dst[4] = t[5];
  dst[5] = 0;
}

bool clockNeedsWx() { return !wxOk || !sunUp[0] || sunUp[0] == '-'; }

void fetchMetar() {
  if (!wifiLinked()) return;
  bool filling = clockNeedsWx();
  char url[420];
  char *body = (char *)malloc(8000);
  if (!body) {
    lastWx = millis();
    return;
  }
  snprintf(url, sizeof(url),
           "http://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,weather_code,wind_speed_10m,wind_direction_10m,"
           "visibility,surface_pressure,relative_humidity_2m,apparent_temperature"
           "&daily=sunrise,sunset,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
           "&temperature_unit=fahrenheit&wind_speed_unit=kn&timezone=auto",
           homeLat, homeLon);
  if (httpGetPlain(url, body, 8000, 6000)) {
    JsonDocument doc;
    if (!deserializeJson(doc, body) && !doc["current"]["temperature_2m"].isNull()) {
      wxT = (int)(doc["current"]["temperature_2m"].as<float>());
      wxCode = doc["current"]["weather_code"] | 0;
      wxKt = (int)(doc["current"]["wind_speed_10m"].as<float>());
      wxDir = (int)(doc["current"]["wind_direction_10m"].as<float>());
      wxPress = doc["current"]["surface_pressure"].as<float>();
      wxRh = (int)(doc["current"]["relative_humidity_2m"].as<float>());
      wxFeel = (int)(doc["current"]["apparent_temperature"].as<float>());
      wxHi = (int)(doc["daily"]["temperature_2m_max"][0].as<float>());
      wxLo = (int)(doc["daily"]["temperature_2m_min"][0].as<float>());
      wxPop = (int)(doc["daily"]["precipitation_probability_max"][0].as<float>());
      copyHm(doc["daily"]["sunrise"][0] | "", sunUp);
      copyHm(doc["daily"]["sunset"][0] | "", sunDn);
      wxOk = true;
    }
  }
  lastWx = millis();
  if (filling || !wxOk) {
    free(body);
    return;
  }
  snprintf(url, sizeof(url),
           "http://aviationweather.gov/api/data/metar?ids=%s&format=raw", homeIcao);
  if (httpGetPlain(url, body, 8000, 4000)) {
    char *w = strstr(body, "KT");
    if (w && w - body >= 5) {
      char blk[8] = {0};
      strncpy(blk, w - 5, 5);
      wxDir = atoi(blk);
      wxKt = atoi(blk + 3);
      strlcpy(metarRaw, body, sizeof(metarRaw));
    }
  }
  snprintf(url, sizeof(url),
           "http://air-quality-api.open-meteo.com/v1/air-quality?latitude=%.4f&longitude=%.4f"
           "&current=us_aqi",
           homeLat, homeLon);
  if (httpGetPlain(url, body, 8000, 4000)) {
    JsonDocument aq;
    if (!deserializeJson(aq, body)) wxAqi = (int)(aq["current"]["us_aqi"].as<float>());
  }
  free(body);
}

bool liveClock(time_t *out) {
  time_t now = time(nullptr);
  if (now < 1700000000) return false;
  if (out) *out = now;
  return true;
}

bool wxDue() {
  if ((uint32_t)(millis() - lastWx) >= 6UL * 3600UL * 1000UL) return true;
  time_t now;
  if (!liveClock(&now)) return false;
  struct tm t;
  localtime_r(&now, &t);
  if (sunDay < 0) {
    sunDay = t.tm_yday;
    return false;
  }
  if (t.tm_yday == sunDay) return false;
  sunDay = t.tm_yday;
  return true;
}

const char *lookWord(int az) {
  static const char *d[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  int i = (az + 22) / 45;
  return d[i & 7];
}

void wrap360(double &a) {
  while (a < 0) a += 360;
  while (a >= 360) a -= 360;
}

double unixToJd(time_t t) { return 2440587.5 + (double)t / 86400.0; }

void azelFromRaDec(double raRad, double dec, time_t t, int *az, int *el) {
  double jd = unixToJd(t);
  double gmst = 280.46061837 + 360.98564736629 * (jd - 2451545.0);
  wrap360(gmst);
  double lst = (gmst + homeLon) * 0.01745329252;
  double ha = lst - raRad;
  double lat = homeLat * 0.01745329252;
  double alt = asin(sin(lat) * sin(dec) + cos(lat) * cos(dec) * cos(ha));
  double azi = atan2(-cos(dec) * sin(ha), sin(dec) * cos(lat) - cos(dec) * sin(lat) * cos(ha));
  *el = (int)(alt * 57.2957795);
  int a = (int)(azi * 57.2957795);
  if (a < 0) a += 360;
  *az = a;
}

void sunAlt(time_t t, float *altOut) {
  double jd = unixToJd(t);
  double T = (jd - 2451545.0) / 36525.0;
  double L = 280.460 + 36000.770 * T;
  double M = 357.528 + 35999.050 * T;
  wrap360(L);
  wrap360(M);
  double Mr = M * 0.01745329252;
  double lam = L + 1.915 * sin(Mr) + 0.020 * sin(2 * Mr);
  double eps = 23.439 - 0.013 * T;
  double lr = lam * 0.01745329252, er = eps * 0.01745329252;
  double ra = atan2(cos(er) * sin(lr), cos(lr));
  double dec = asin(sin(er) * sin(lr));
  int az, el;
  azelFromRaDec(ra, dec, t, &az, &el);
  if (altOut) *altOut = (float)el;
}

void planetRaDec(double L, double er, double *ra, double *dec) {
  double lr = L * 0.01745329252;
  *ra = atan2(cos(er) * sin(lr), cos(lr));
  *dec = asin(sin(er) * sin(lr));
}

void helioLam(double L, double a, double Ls, double *lam) {
  double lr = L * 0.01745329252, sr = Ls * 0.01745329252;
  double x = a * cos(lr) + cos(sr);
  double y = a * sin(lr) + sin(sr);
  double t = atan2(y, x) * 57.2957795;
  if (t < 0) t += 360;
  *lam = t;
}

void bestNightAzEl(double ra, double dec, const time_t *s, int n, int *az, int *el) {
  *el = -99;
  *az = 0;
  for (int i = 0; i < n; i++) {
    int a, e;
    azelFromRaDec(ra, dec, s[i], &a, &e);
    if (e > *el) {
      *el = e;
      *az = a;
    }
  }
}

void skyHours(double ra, double dec, time_t now, char *hrs) {
  char rs[6] = "", ss[6] = "";
  int prev = -99;
  for (int m = 0; m <= 24 * 60; m += 20) {
    int az, el;
    azelFromRaDec(ra, dec, now + m * 60, &az, &el);
    if (prev < 0 && el >= 0 && !rs[0]) {
      struct tm ti;
      time_t t = now + m * 60;
      localtime_r(&t, &ti);
      snprintf(rs, 6, "%02d:%02d", ti.tm_hour, ti.tm_min);
    }
    if (prev >= 0 && el < 0 && !ss[0]) {
      struct tm ti;
      time_t t = now + m * 60;
      localtime_r(&t, &ti);
      snprintf(ss, 6, "%02d:%02d", ti.tm_hour, ti.tm_min);
    }
    prev = el;
  }
  if (rs[0] && ss[0]) snprintf(hrs, 22, "rise %s  set %s", rs, ss);
  else strlcpy(hrs, "tonight", 22);
}

int skyCandCmp(const void *a, const void *b) {
  return ((const SkyCand *)b)->score - ((const SkyCand *)a)->score;
}

void addSky(const char *name, int az, int el, const char *note, const char *hours) {
  if (nSkyVis >= 24) return;
  SkyObj &o = skyVis[nSkyVis++];
  strlcpy(o.name, name, sizeof(o.name));
  strlcpy(o.look, lookWord(az), sizeof(o.look));
  strlcpy(o.note, note, sizeof(o.note));
  strlcpy(o.hours, hours ? hours : "", sizeof(o.hours));
  o.az = az;
  o.el = el;
}

void pushSky(SkyCand *c, int *n, const char *name, const char *note, int az, int el, int score,
             const char *hrs) {
  if (*n >= 24 || el < 8) return;
  SkyCand &o = c[(*n)++];
  strlcpy(o.name, name, sizeof(o.name));
  strlcpy(o.note, note, sizeof(o.note));
  strlcpy(o.hours, hrs, sizeof(o.hours));
  o.az = az;
  o.el = el;
  o.score = score + el / 2;
}

int moonIllum() {
  time_t now;
  if (!liveClock(&now)) return -1;
  double days = ((double)now - 947182440.0) / 86400.0;
  double syn = 29.53058867;
  double phase = days / syn - floor(days / syn);
  int pct = (int)(50.0 * (1.0 - cos(2.0 * 3.14159265 * phase)) + 0.5);
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return pct;
}

void computeAstro() {
  nSkyVis = 0;
  time_t now = time(nullptr);
  if (now < 1700000000) return;
  float sunNow = 0;
  sunAlt(now, &sunNow);
  time_t t0 = (sunNow > -6) ? now + 4 * 3600 : now;
  time_t samples[4];
  for (int i = 0; i < 4; i++) samples[i] = t0 + i * 7200;
  double jd = unixToJd(t0);
  double T = (jd - 2451545.0) / 36525.0;
  double er = 23.439 * 0.01745329252;
  double Ls = 280.460 + 36000.770 * T;
  wrap360(Ls);
  SkyCand c[24];
  int nc = 0;
  char hrs[22];
  double Lp = 218.316 + 481267.881 * T;
  double Mp = 134.963 + 477198.868 * T;
  wrap360(Lp);
  wrap360(Mp);
  double mlam = Lp + 6.289 * sin(Mp * 0.01745329252);
  double ra, dec;
  planetRaDec(mlam, er, &ra, &dec);
  int az, el;
  bestNightAzEl(ra, dec, samples, 4, &az, &el);
  double age = fmod(Lp - Ls + 360.0, 360.0);
  const char *phase = "waxing";
  if (age < 20 || age > 340) phase = "new";
  else if (age > 70 && age < 110) phase = "first qtr";
  else if (age > 160 && age < 200) phase = "full moon";
  else if (age > 250 && age < 290) phase = "last qtr";
  else if (age > 200) phase = "waning";
  if (strcmp(phase, "new") && el >= 5) {
    skyHours(ra, dec, now, hrs);
    pushSky(c, &nc, "Moon", phase, az, el, 95, hrs);
  }
  struct P {
    const char *n;
    double L0, Ld, a;
    int score;
  };
  const P ps[] = {{"Mercury", 252.25, 4.09233, 0.387, 84},
                  {"Venus", 181.98, 1.60213, 0.723, 86},
                  {"Mars", 355.43, 0.52402, 1.524, 72},
                  {"Jupiter", 34.35, 0.08309, 5.203, 91},
                  {"Saturn", 50.08, 0.03346, 9.537, 90},
                  {"Uranus", 314.05, 0.01173, 19.22, 68},
                  {"Neptune", 304.35, 0.00602, 30.07, 64}};
  for (int i = 0; i < 7; i++) {
    double L = ps[i].L0 + ps[i].Ld * (jd - 2451545.0);
    wrap360(L);
    double lam;
    helioLam(L, ps[i].a, Ls, &lam);
    double elong = fabs(lam - Ls);
    if (elong > 180) elong = 360 - elong;
    if (elong < 8) continue;
    double raP, decP;
    planetRaDec(lam, er, &raP, &decP);
    bestNightAzEl(raP, decP, samples, 4, &az, &el);
    if (el < 10) continue;
    skyHours(raP, decP, now, hrs);
    pushSky(c, &nc, ps[i].n, "planet", az, el, ps[i].score, hrs);
  }
  struct Dso {
    const char *n;
    const char *note;
    double raH, decD;
    int score, minEl;
  };
  const Dso ds[] = {{"M45", "open cluster", 3.792, 24.12, 76, 15},
                    {"M42", "nebula", 5.588, -5.39, 80, 15},
                    {"Albireo", "double star", 19.512, 27.96, 78, 18},
                    {"M13", "globular", 16.695, 36.46, 73, 20},
                    {"Double", "open cluster", 2.317, 57.13, 74, 20},
                    {"M31", "galaxy", 0.712, 41.27, 71, 18},
                    {"M44", "open cluster", 8.667, 19.67, 64, 20},
                    {"Sirius", "bright star", 6.752, -16.72, 88, 10}};
  for (int i = 0; i < 8; i++) {
    double raD = ds[i].raH * 15.0 * 0.01745329252;
    double decD = ds[i].decD * 0.01745329252;
    bestNightAzEl(raD, decD, samples, 4, &az, &el);
    if (el < ds[i].minEl) continue;
    skyHours(raD, decD, now, hrs);
    pushSky(c, &nc, ds[i].n, ds[i].note, az, el, ds[i].score, hrs);
  }
  if (nc > 1) qsort(c, nc, sizeof(SkyCand), skyCandCmp);
  for (int i = 0; i < nc; i++) addSky(c[i].name, c[i].az, c[i].el, c[i].note, c[i].hours);
  lastAstro = millis();
}

void llToAzEl(float lat, float lon, float altKm, int *az, int *el) {
  float dLat = (lat - homeLat) * 0.0174533f;
  float dLon = (lon - homeLon) * 0.0174533f;
  float rlat = homeLat * 0.0174533f;
  float a = sinf(dLat / 2) * sinf(dLat / 2) +
            cosf(rlat) * cosf(lat * 0.0174533f) * sinf(dLon / 2) * sinf(dLon / 2);
  float c = 2 * atan2f(sqrtf(a), sqrtf(1 - a));
  float R = 6371.0f;
  float h = altKm;
  float elev = atan2f((R + h) * cosf(c) - R, (R + h) * sinf(c));
  *el = (int)lroundf(elev * 57.2958f);
  float y = sinf(dLon) * cosf(lat * 0.0174533f);
  float x = cosf(rlat) * sinf(lat * 0.0174533f) - sinf(rlat) * cosf(lat * 0.0174533f) * cosf(dLon);
  int brg = (int)(atan2f(y, x) * 57.2958f);
  if (brg < 0) brg += 360;
  *az = brg;
}

void fetchIssNow() {
  if (!wifiLinked()) return;
  lastIssTry = millis();
  String body;
  if (!httpGet("https://api.wheretheiss.at/v1/satellites/25544", body, 6000)) return;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return;
  issLat = doc["latitude"].as<float>();
  issLon = doc["longitude"].as<float>();
  issAltKm = doc["altitude"].as<float>();
  lastIssPos = millis();
  issOk = true;
  llToAzEl(issLat, issLon, issAltKm, &issAz, &issEl);
  strlcpy(issLook, lookWord(issAz), sizeof(issLook));
  time_t now;
  float sunA = 0;
  if (liveClock(&now)) sunAlt(now, &sunA);
  issVisibleNow = (issEl >= 15 && sunA < -4);
  if (issTle.ok) {
    buildIssOrbitPath();
    alignIssPathToLive();
  }
}

time_t utcYmd(int y, int mo, int d, int h, int mi, int se) {
  if (mo <= 2) {
    y--;
    mo += 12;
  }
  int A = y / 100;
  int B = 2 - A + A / 4;
  double jd = floor(365.25 * (y + 4716)) + floor(30.6001 * (mo + 1)) + d + B - 1524.5 +
              (h + mi / 60.0 + se / 3600.0) / 24.0;
  return (time_t)((jd - 2440587.5) * 86400.0);
}

bool issPosAt(time_t t, float *lat, float *lon, float *altKm) {
  if (!issTle.ok) return false;
  double dt = unixToJd(t) - issTle.epochJd;
  double n = issTle.n * 2.0 * M_PI;
  double M = issTle.m0 * 0.01745329252 + n * dt;
  double e = issTle.e;
  double E = M;
  for (int i = 0; i < 7; i++) E = M + e * sin(E);
  double nu = 2 * atan2(sqrt(1 + e) * sin(E / 2), sqrt(1 - e) * cos(E / 2));
  double ns = issTle.n * 2.0 * M_PI / 86400.0;
  double a = pow(398600.4418 / (ns * ns), 1.0 / 3.0);
  double r = a * (1 - e * cos(E));
  double inc = issTle.inc * 0.01745329252;
  double j2 = 1.08263e-3, re = 6378.137;
  double cosi = cos(inc);
  double raanDot = -1.5 * ns * j2 * (re / a) * (re / a) * cosi / pow(1 - e * e, 2);
  double raan = issTle.raan * 0.01745329252 + raanDot * dt * 86400.0;
  double arg = issTle.argp * 0.01745329252 + nu;
  double x = r * cos(arg), y = r * sin(arg);
  double ecix = x * cos(raan) - y * cosi * sin(raan);
  double eciy = x * sin(raan) + y * cosi * cos(raan);
  double eciz = y * sin(inc);
  double gmst = 280.46061837 + 360.98564736629 * (unixToJd(t) - 2451545.0);
  wrap360(gmst);
  double g = gmst * 0.01745329252;
  double ex = ecix * cos(g) + eciy * sin(g);
  double ey = -ecix * sin(g) + eciy * cos(g);
  *lon = (float)(atan2(ey, ex) * 57.2957795);
  *lat = (float)(atan2(eciz, sqrt(ex * ex + ey * ey)) * 57.2957795);
  *altKm = (float)(sqrt(ex * ex + ey * ey + eciz * eciz) - 6371.0);
  return true;
}

void buildIssOrbitPath() {
  nIssTrack = 0;
  if (!issTle.ok) return;
  time_t now;
  if (!liveClock(&now)) return;
  double period = 86400.0 / issTle.n;
  for (int i = 0; i < 72; i++) {
    float la, lo, al;
    time_t t = now + (time_t)(period * i / 72.0);
    if (!issPosAt(t, &la, &lo, &al)) break;
    issTrackLat[nIssTrack] = la;
    issTrackLon[nIssTrack] = lo;
    nIssTrack++;
  }
  issPathAt = millis();
}

void alignIssPathToLive() {
  if (!nIssTrack) return;
  float dlat = issLat - issTrackLat[0];
  float dlon = issLon - issTrackLon[0];
  while (dlon > 180) dlon -= 360;
  while (dlon < -180) dlon += 360;
  for (int i = 0; i < nIssTrack; i++) {
    issTrackLat[i] += dlat;
    issTrackLon[i] += dlon;
    if (issTrackLon[i] > 180) issTrackLon[i] -= 360;
    if (issTrackLon[i] < -180) issTrackLon[i] += 360;
  }
}

static const int ISS_MIN_EL = 10;
static const int ISS_SEARCH_MIN = 10 * 24 * 60;

bool issViewAt(time_t t, int *az, int *el) {
  float la, lo, al;
  if (!issPosAt(t, &la, &lo, &al)) return false;
  llToAzEl(la, lo, al, az, el);
  float sunA = 0;
  sunAlt(t, &sunA);
  return *el >= ISS_MIN_EL && sunA < -4;
}

void fmtIssDur(int sec, char *out, int n) {
  if (sec < 0) sec = 0;
  int m = sec / 60;
  int s = sec % 60;
  if (m && s)
    snprintf(out, n, "%d min %d sec", m, s);
  else if (m)
    snprintf(out, n, "%d min", m);
  else
    snprintf(out, n, "%d sec", s);
}

void recordIssPass(time_t start, time_t end, const char *from) {
  if (nIssPass >= 5) return;
  int dur = (int)(end - start);
  if (dur < 30) return;
  struct tm ti;
  localtime_r(&start, &ti);
  char durS[18];
  fmtIssDur(dur, durS, sizeof(durS));
  IssPass &P = issPasses[nIssPass++];
  P.when = start;
  P.durSec = dur;
  strlcpy(P.from, from, sizeof(P.from));
  snprintf(P.line, sizeof(P.line), "%02d/%02d %02d:%02d  from %s  %s", ti.tm_mon + 1,
           ti.tm_mday, ti.tm_hour, ti.tm_min, P.from, durS);
}

void closeIssPass(time_t start, time_t lastVis, const char *from) {
  int az = 0, el = 0;
  time_t t0 = start;
  char rise[4];
  strlcpy(rise, from, sizeof(rise));
  while (t0 > start - 480) {
    if (!issViewAt(t0 - 10, &az, &el)) break;
    t0 -= 10;
    strlcpy(rise, lookWord(az), sizeof(rise));
  }
  time_t t1 = lastVis;
  while (issViewAt(t1 + 10, &az, &el)) t1 += 10;
  recordIssPass(t0, t1, rise);
}

void buildIssTrackAndPasses() {
  nIssPass = 0;
  issVisibleNow = false;
  issNextPass = 0;
  time_t now;
  if (!liveClock(&now)) return;
  if (!issTle.ok) return;
  if (!issPathAt || millis() - issPathAt > 900000UL) buildIssOrbitPath();
  float la, lo, al;
  bool haveLive = lastIssPos && (millis() - lastIssPos < 120000UL);
  if (haveLive) {
    llToAzEl(issLat, issLon, issAltKm, &issAz, &issEl);
  } else if (issPosAt(now, &la, &lo, &al)) {
    issLat = la;
    issLon = lo;
    issAltKm = al;
    llToAzEl(la, lo, al, &issAz, &issEl);
  }
  strlcpy(issLook, lookWord(issAz), sizeof(issLook));
  float sunA = 0;
  sunAlt(now, &sunA);
  issVisibleNow = issEl >= ISS_MIN_EL && sunA < -4;
  bool inPass = false;
  time_t start = 0, lastVis = 0;
  char riseD[4] = "";
  for (int s = 0; s < ISS_SEARCH_MIN && nIssPass < 5; s += 1) {
    if ((s & 127) == 0) vTaskDelay(pdMS_TO_TICKS(1));
    time_t t = now + s * 60;
    int az = 0, el = 0;
    bool vis = issViewAt(t, &az, &el);
    if (vis && !inPass) {
      inPass = true;
      start = t;
      lastVis = t;
      strlcpy(riseD, lookWord(az), sizeof(riseD));
    } else if (vis && inPass) {
      lastVis = t;
    } else if (!vis && inPass) {
      closeIssPass(start, lastVis, riseD);
      inPass = false;
      s += 8;
    }
  }
  if (inPass) closeIssPass(start, lastVis, riseD);
  if (nIssPass) issNextPass = issPasses[0].when;
  lastPassAt = millis();
}

void fetchIssTle() {
  if (!wifiLinked()) return;
  String body;
  if (!httpGet("https://celestrak.org/NORAD/elements/gp.php?CATNR=25544&FORMAT=JSON", body, 8000))
    return;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return;
  JsonObject o = doc[0];
  if (o.isNull()) return;
  const char *ep = o["EPOCH"] | "";
  int y = 0, mo = 0, d = 0, h = 0, mi = 0;
  float se = 0;
  if (sscanf(ep, "%d-%d-%dT%d:%d:%f", &y, &mo, &d, &h, &mi, &se) < 5) return;
  double epochJd = unixToJd(utcYmd(y, mo, d, h, mi, (int)se));
  if (o["MEAN_MOTION"].isNull() || o["INCLINATION"].isNull() ||
      o["RA_OF_ASC_NODE"].isNull() || o["ARG_OF_PERICENTER"].isNull() ||
      o["MEAN_ANOMALY"].isNull() || o["ECCENTRICITY"].isNull())
    return;
  double n = o["MEAN_MOTION"].as<double>();
  if (n < 1) return;
  issTle.epochJd = epochJd;
  issTle.n = n;
  issTle.e = o["ECCENTRICITY"].as<double>();
  issTle.inc = o["INCLINATION"].as<double>();
  issTle.raan = o["RA_OF_ASC_NODE"].as<double>();
  issTle.argp = o["ARG_OF_PERICENTER"].as<double>();
  issTle.m0 = o["MEAN_ANOMALY"].as<double>();
  issTle.ok = true;
  lastTle = millis();
  lastPassAt = 0;
}

static bool hasIgnoreCase(const char *hay, const char *ndl) {
  if (!hay || !ndl || !ndl[0]) return false;
  const size_t n = strlen(ndl);
  for (const char *p = hay; *p; p++) {
    size_t i = 0;
    while (i < n && p[i] && (tolower((unsigned char)p[i]) == tolower((unsigned char)ndl[i]))) i++;
    if (i == n) return true;
  }
  return false;
}

void launchSite(const char *loc, const char *pad, char *out, int n) {
  char blob[140];
  snprintf(blob, sizeof(blob), "%s %s", loc ? loc : "", pad ? pad : "");
  struct {
    const char *key;
    const char *name;
  } sites[] = {{"vandenberg", "Vandenberg"},
               {"cape canaveral", "Cape Canaveral"},
               {"canaveral", "Cape Canaveral"},
               {"kennedy", "Kennedy"},
               {"starbase", "Starbase"},
               {"boca chica", "Starbase"},
               {"wallops", "Wallops"},
               {"jiuquan", "Jiuquan"},
               {"taiyuan", "Taiyuan"},
               {"xichang", "Xichang"},
               {"wenchang", "Wenchang"},
               {"baikonur", "Baikonur"},
               {"plesetsk", "Plesetsk"},
               {"vostochny", "Vostochny"},
               {"kourou", "Kourou"},
               {"guiana", "Kourou"},
               {"mahia", "Mahia"},
               {"kodiak", "Kodiak"},
               {"pacific spaceport", "Kodiak"},
               {"tanegashima", "Tanegashima"},
               {"uchinoura", "Uchinoura"},
               {"sriharikota", "Sriharikota"},
               {"satish dhawan", "Sriharikota"},
               {"semnan", "Semnan"},
               {"alcantara", "Alcantara"},
               {"palmachim", "Palmachim"},
               {nullptr, nullptr}};
  for (int i = 0; sites[i].key; i++) {
    if (hasIgnoreCase(blob, sites[i].key)) {
      strlcpy(out, sites[i].name, n);
      return;
    }
  }
  const char *s = (loc && loc[0]) ? loc : pad;
  if (!s || !s[0]) {
    out[0] = 0;
    return;
  }
  int i = 0;
  while (s[i] && s[i] != ',' && i < n - 1) {
    out[i] = s[i];
    i++;
  }
  out[i] = 0;
}

bool isUsaLaunch(const char *loc, const char *pad) {
  char blob[140];
  snprintf(blob, sizeof(blob), "%s %s", loc ? loc : "", pad ? pad : "");
  return hasIgnoreCase(blob, "united states") || hasIgnoreCase(blob, "usa") ||
         hasIgnoreCase(blob, "vandenberg") || hasIgnoreCase(blob, "canaveral") ||
         hasIgnoreCase(blob, "kennedy") || hasIgnoreCase(blob, "starbase") ||
         hasIgnoreCase(blob, "boca chica") || hasIgnoreCase(blob, "wallops") ||
         hasIgnoreCase(blob, "kodiak") || hasIgnoreCase(blob, "pacific spaceport") ||
         hasIgnoreCase(blob, "spaceport america") || hasIgnoreCase(blob, "midland") ||
         hasIgnoreCase(blob, "brownsville") || hasIgnoreCase(blob, "virginia") ||
         hasIgnoreCase(blob, "florida") || hasIgnoreCase(blob, "california") ||
         hasIgnoreCase(blob, "texas") || hasIgnoreCase(blob, "alaska");
}

void jsonKey(const char *s, const char *lim, const char *key, char *out, int n) {
  out[0] = 0;
  if (!s || !lim || s >= lim) return;
  const char *h = strstr(s, key);
  if (!h || h >= lim) return;
  h += strlen(key);
  while (h < lim && *h && *h != '"') h++;
  if (h >= lim || *h != '"') return;
  h++;
  int i = 0;
  while (h < lim && *h && *h != '"' && i < n - 1) out[i++] = *h++;
  out[i] = 0;
}

void fillLaunchStr(Launch &L, time_t t, bool today, const char *name, const char *locn,
                   const char *pad, const char *lsp) {
  struct tm loc;
  localtime_r(&t, &loc);
  if (today)
    strlcpy(L.day, "TODAY", sizeof(L.day));
  else {
    static const char *mo[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                               "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    snprintf(L.day, sizeof(L.day), "%d %s", loc.tm_mday, mo[loc.tm_mon]);
  }
  snprintf(L.when, sizeof(L.when), "%02d:%02d", loc.tm_hour, loc.tm_min);
  const char *bar = name ? strstr(name, " | ") : nullptr;
  if (bar) {
    int n = (int)(bar - name);
    if (n > 17) n = 17;
    strncpy(L.rocket, name, n);
    L.rocket[n] = 0;
    strlcpy(L.payload, bar + 3, sizeof(L.payload));
  } else
    strlcpy(L.rocket, name ? name : "", sizeof(L.rocket));
  launchSite(locn ? locn : "", pad ? pad : "", L.pad, sizeof(L.pad));
  strlcpy(L.agency, lsp ? lsp : "", sizeof(L.agency));
}

void fetchLaunches() {
  lastLaunchTry = millis();
  if (!wifiLinked()) return;
  time_t now = 0;
  liveClock(&now);
  struct tm today;
  localtime_r(&now, &today);
  const int CAP = 64000;
  char *buf = (char *)ps_malloc(CAP);
  if (!buf) return;
  if (!httpGetSmall("https://ll.thespacedevs.com/2.2.0/launch/upcoming/?limit=20&mode=list", buf, CAP,
                    20000)) {
    free(buf);
    return;
  }
  nLaunch = 0;
  nUsaNext = 0;
  char *p = buf;
  while (*p && (nLaunch < 6 || nUsaNext < 4)) {
    char *netp = strstr(p, "\"net\":");
    if (!netp) break;
    char *next = strstr(netp + 6, "\"net\":");
    char *lim = next ? next : netp + 2000;
    char net[32] = "", name[64] = "", locn[64] = "", pad[48] = "", lsp[32] = "";
    jsonKey(netp, lim, "\"net\":", net, sizeof(net));
    jsonKey(netp, lim, "\"name\":", name, sizeof(name));
    jsonKey(netp, lim, "\"location\":", locn, sizeof(locn));
    if (!locn[0] || !strcmp(locn, "id") || !strcmp(locn, "url") || !strcmp(locn, "name")) {
      const char *lh = strstr(netp, "\"location\"");
      if (lh && lh < lim) jsonKey(lh, lim, "\"name\":", locn, sizeof(locn));
    }
    jsonKey(netp, lim, "\"pad\":", pad, sizeof(pad));
    if (!pad[0] || !strcmp(pad, "id") || !strcmp(pad, "name")) {
      const char *ph = strstr(netp, "\"pad\"");
      if (ph && ph < lim) jsonKey(ph, lim, "\"name\":", pad, sizeof(pad));
    }
    jsonKey(netp, lim, "\"lsp_name\":", lsp, sizeof(lsp));
    int y = 0, mo = 0, d = 0, h = 0, mi = 0;
    float sec = 0;
    if (sscanf(net, "%d-%d-%dT%d:%d:%f", &y, &mo, &d, &h, &mi, &sec) >= 5) {
      time_t t = utcYmd(y, mo, d, h, mi, (int)sec);
      if (t >= now - 3600) {
        struct tm loc;
        localtime_r(&t, &loc);
        int dayDiff = (loc.tm_yday + loc.tm_year * 366) - (today.tm_yday + today.tm_year * 366);
        if (dayDiff <= 0 && nLaunch < 6) {
          fillLaunchStr(launches[nLaunch], t, true, name, locn, pad, lsp);
          nLaunch++;
        }
        if (nUsaNext < 4) {
          fillLaunchStr(usaNext[nUsaNext], t, dayDiff <= 0, name, locn, pad, lsp);
          nUsaNext++;
        }
      }
    }
    p = netp + 6;
  }
  free(buf);
  lastLaunch = millis();
  launchOk = true;
}

void drawHomeMenu() {
  const char *lab[] = {"WX", "LIST", "FIELD", "BOARD", "QUAKE", "SETUP"};
  const int bw = PW / 6;
  const int bh = PH - MENU_Y;
  gfx->fillRect(0, MENU_Y, PW, bh, COL_BG);
  gfx->setTextSize(2);
  for (int i = 0; i < 6; i++) {
    int x = i * bw;
    gfx->fillRect(x, MENU_Y, bw, bh, COL_MID);
    gfx->fillRect(x + 2, MENU_Y + 2, bw - 4, bh - 4, COL_DIM);
    gfx->setTextColor(COL_TXT, COL_DIM);
    centre(lab[i], x + bw / 2, MENU_Y + 28);
  }
}

void drawZoomBar() {
  gfx->fillRect(0, ZOOM_Y, PW, MENU_Y - ZOOM_Y, COL_BG);
  gfx->fillRoundRect(16, ZOOM_Y + 8, 160, 32, 6, COL_DIM);
  gfx->fillRoundRect(PW - 176, ZOOM_Y + 8, 160, 32, 6, COL_DIM);
  gfx->setTextColor(COL_TXT, COL_DIM);
  gfx->setTextSize(2);
  centre("ZOOM -", 96, ZOOM_Y + 16);
  centre("ZOOM +", PW - 96, ZOOM_Y + 16);
  gfx->setTextColor(COL_YEL, COL_BG);
  char t[28];
  snprintf(t, sizeof(t), "ZOOM  %dNM", rangeNm);
  centre(t, CX, ZOOM_Y + 16);
}

uint16_t mapPix(uint16_t c) {
  if (dayMode || mapStyle) return c;
  int r = ((c >> 11) & 31) * 19 / 24;
  int g = ((c >> 5) & 63) * 19 / 24;
  int b = (c & 31) * 19 / 24;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

void bakeMapLook() {
  if (!mapFb || dayMode || mapStyle) return;
  for (int y = 0; y < MAP_H; y++) {
    for (int x = 0; x < PW; x++) mapFb[y * PW + x] = mapPix(mapFb[y * PW + x]);
    if ((y & 7) == 7) delay(1);
  }
}

void reshadeMap() {
  if (!mapFb || !mapOk) return;
  int num = shadeNum();
  if (num == mapShade || mapShade < 1) return;
  for (int y = 0; y < MAP_H; y++) {
    for (int x = 0; x < PW; x++) {
      uint16_t c = mapFb[y * PW + x];
      int r = ((c >> 11) & 31) * num / mapShade;
      int g = ((c >> 5) & 63) * num / mapShade;
      int b = (c & 31) * num / mapShade;
      if (r > 31) r = 31;
      if (g > 63) g = 63;
      if (b > 31) b = 31;
      mapFb[y * PW + x] = (uint16_t)((r << 11) | (g << 5) | b);
    }
    if ((y & 7) == 7) delay(1);
  }
  mapShade = num;
}

static int mapSX = 256, mapSY = 256;
static int mapScaleKey = -999999;

static int photoRange() {
  int span = mapNm > 35 ? mapNm - 35 : mapNm;
  int r = span * RR / (PW / 2);
  if (r < 1) r = 1;
  return r;
}

static void prepMapScale() {
  int rr = photoRange();
  int key = mapNm * 500 + rr + (int)(homeLat * 10.0f);
  if (key == mapScaleKey) return;
  mapScaleKey = key;
  if (mapNm <= 0) {
    mapSX = 256;
    mapSY = 256;
    return;
  }
  float nm = (float)mapNm;
  float halfH = nm * (float)MAP_H / (float)PW;
  float ring = (float)RR / (float)rr;
  float sX = ((float)PW * 0.5f) / (nm * ring);
  float sY = ((float)MAP_H * 0.5f) / (halfH * ring);
  if (sX < 0.05f) sX = 0.05f;
  if (sY < 0.05f) sY = 0.05f;
  mapSX = (int)(sX * 256.0f + 0.5f);
  mapSY = (int)(sY * 256.0f + 0.5f);
  if (mapSX < 1) mapSX = 1;
  if (mapSY < 1) mapSY = 1;
}

static int mapSrcCoord(int v, int origin, int scale, int limit) {
  int d = v - origin;
  int s = origin + (int)(((long)d * scale + (d < 0 ? -128 : 128)) / 256);
  if (s < 0 || s >= limit) return -1;
  return s;
}

void blitMap() {
  if (!mapOn || !mapOk || !mapFb) {
    gfx->fillRect(0, 0, PW, MAP_H, COL_BG);
    return;
  }
  prepMapScale();
  if (mapSX == 256 && mapSY == 256) {
    gfx->draw16bitRGBBitmap(0, 0, mapFb, PW, MAP_H);
    return;
  }
  uint16_t row[PW];
  for (int y = 0; y < MAP_H; y++) {
    int sy = mapSrcCoord(y, CY, mapSY, MAP_H);
    for (int x = 0; x < PW; x++) {
      int sx = mapSrcCoord(x, CX, mapSX, PW);
      row[x] = (sy < 0 || sx < 0) ? COL_BG : mapFb[sy * PW + sx];
    }
    gfx->draw16bitRGBBitmap(0, y, row, PW, 1);
  }
}

void restoreRect(int x, int y, int w, int h) {
  if (x < 0) {
    w += x;
    x = 0;
  }
  if (y < 0) {
    h += y;
    y = 0;
  }
  if (x + w > PW) w = PW - x;
  if (y + h > MAP_H) h = MAP_H - y;
  if (w <= 0 || h <= 0) return;
  if (!mapOn || !mapOk || !mapFb) {
    gfx->fillRect(x, y, w, h, COL_BG);
    return;
  }
  prepMapScale();
  if (mapSX == 256 && mapSY == 256) {
    for (int row = 0; row < h; row++)
      gfx->draw16bitRGBBitmap(x, y + row, &mapFb[(y + row) * PW + x], w, 1);
    return;
  }
  uint16_t line[PW];
  for (int yy = 0; yy < h; yy++) {
    int sy = mapSrcCoord(y + yy, CY, mapSY, MAP_H);
    for (int xx = 0; xx < w; xx++) {
      int sx = mapSrcCoord(x + xx, CX, mapSX, PW);
      line[xx] = (sy < 0 || sx < 0) ? COL_BG : mapFb[sy * PW + sx];
    }
    gfx->draw16bitRGBBitmap(x, y + yy, line, w, 1);
  }
}

void erasePlaneMarks() {
  for (int i = 0; i < nMarks; i++) {
    restoreRect(marks[i].x - 20, marks[i].y - 22, 42, 44);
    restoreRect(marks[i].bx - 1, marks[i].by - 1, marks[i].bw + 2, marks[i].bh + 2);
  }
  nMarks = 0;
  restoreRect(6, 4, 228, 52);
  restoreRect(CX - 70, CY + 8, 140, 22);
  restoreRect(730, 4, 70, 50);
  restoreRect(CX - 8, CY - 8, 16, 16);
}

void ringInk(uint16_t &ring, uint16_t &outer) {
  if (dayMode) {
    ring = shade565(RGB565(36, 38, 42));
    outer = shade565(RGB565(210, 170, 28));
  } else {
    ring = shade565(RGB565(210, 216, 222));
    outer = shade565(RGB565(255, 214, 56));
  }
}

void drawRings() {
  uint16_t ring, outer;
  ringInk(ring, outer);
  for (int r = rangeNm / 3; r <= rangeNm; r += max(1, rangeNm / 3))
    gfx->drawCircle(CX, CY, (int)(r * nmPerPx()), ring);
  gfx->drawCircle(CX, CY, RR, outer);
  gfx->drawLine(CX, 8, CX, MAP_H - 8, ring);
  gfx->drawLine(8, CY, PW - 8, CY, ring);
}

void patchRings(float deg) {
  uint16_t ring, outer;
  ringInk(ring, outer);
  for (int d = -10; d <= 10; d++) {
    float a = (deg + d) * 0.0174533f;
    int x = CX + (int)(sinf(a) * RR);
    int y = CY - (int)(cosf(a) * RR);
    if ((unsigned)x < (unsigned)PW && (unsigned)y < (unsigned)MAP_H) gfx->drawPixel(x, y, outer);
    for (int r = rangeNm / 3; r <= rangeNm; r += max(1, rangeNm / 3)) {
      int rr = (int)(r * nmPerPx());
      int ix = CX + (int)(sinf(a) * rr);
      int iy = CY - (int)(cosf(a) * rr);
      if ((unsigned)ix < (unsigned)PW && (unsigned)iy < (unsigned)MAP_H) gfx->drawPixel(ix, iy, ring);
    }
  }
  gfx->drawLine(CX, 8, CX, MAP_H - 8, ring);
  gfx->drawLine(8, CY, PW - 8, CY, ring);
}

void drawPlaneDots() {
  nMarks = 0;
  drawTrails();
  for (int i = 0; i < nPlanes; i++) {
    if (!planePasses(i)) continue;
    float x, y;
    llToXY(planes[i].lat, planes[i].lon, x, y);
    if (x < 8 || x > PW - 8 || y < 8 || y > MAP_H - 8) continue;
    int ix = (int)x, iy = (int)y;
    uint16_t pc = planeColor(planes[i].alt);
    if (showMarks) {
      if (i == selected) gfx->drawCircle(ix, iy, 12, COL_MAG);
      planeArrow(ix, iy, planes[i].hdg, pc);
      if (nMarks < MAX_PLANES) {
        marks[nMarks].idx = i;
        marks[nMarks].x = ix;
        marks[nMarks].y = iy;
        marks[nMarks].bx = ix - 18;
        marks[nMarks].by = iy - 20;
        marks[nMarks].bw = 36;
        marks[nMarks].bh = 40;
        nMarks++;
      }
    } else {
      if (i == selected) gfx->drawCircle(ix, iy, 10, COL_MAG);
      gfx->fillCircle(ix, iy, 5, pc);
      float h = planes[i].hdg * 0.0174533f;
      gfx->drawLine(ix, iy, ix + (int)(sinf(h) * 14), iy - (int)(cosf(h) * 14), pc);
      planeTag(i, ix, iy, planes[i].call, pc);
    }
  }
  gfx->fillCircle(CX, CY, 5, COL_MAG);
}

void sunHm(double utcMin, int offMin, char *dst) {
  int m = (int)(utcMin + (utcMin >= 0 ? 0.5 : -0.5)) + offMin;
  m %= 1440;
  if (m < 0) m += 1440;
  snprintf(dst, 8, "%02d:%02d", m / 60, m % 60);
}

void fillSunTimes(time_t now) {
  if (now < 1700000000L) return;
  struct tm loc, g;
  localtime_r(&now, &loc);
  gmtime_r(&now, &g);
  int off = (loc.tm_hour - g.tm_hour) * 60 + (loc.tm_min - g.tm_min);
  int dayDelta = loc.tm_yday - g.tm_yday;
  if (dayDelta > 1) dayDelta = -1;
  if (dayDelta < -1) dayDelta = 1;
  off += dayDelta * 1440;
  const double RAD = PI / 180.0;
  double gamma = 2.0 * PI / 365.0 * ((double)loc.tm_yday + ((double)loc.tm_hour - 12.0) / 24.0);
  double eqtime = 229.18 * (0.000075 + 0.001868 * cos(gamma) - 0.032077 * sin(gamma)
                  - 0.014615 * cos(2.0 * gamma) - 0.040849 * sin(2.0 * gamma));
  double decl = 0.006918 - 0.399912 * cos(gamma) + 0.070257 * sin(gamma)
              - 0.006758 * cos(2.0 * gamma) + 0.000907 * sin(2.0 * gamma)
              - 0.002697 * cos(3.0 * gamma) + 0.00148 * sin(3.0 * gamma);
  double lat = (double)homeLat * RAD;
  double denom = cos(lat) * cos(decl);
  double c = 2.0;
  if (denom > 0.000001 || denom < -0.000001)
    c = cos(90.833 * RAD) / denom - tan(lat) * tan(decl);
  if (c < -1.0 || c > 1.0) {
    strlcpy(sunUp, "--:--", sizeof(sunUp));
    strlcpy(sunDn, "--:--", sizeof(sunDn));
    return;
  }
  double ha = acos(c) * 180.0 / PI;
  double rise = 720.0 - 4.0 * ((double)homeLon + ha) - eqtime;
  double setm = 720.0 - 4.0 * ((double)homeLon - ha) - eqtime;
  sunHm(rise, off, sunUp);
  sunHm(setm, off, sunDn);
}

void sun12(const char *hm, char *out, int n) {
  if (!hm || hm[0] < '0' || hm[2] != ':') {
    strlcpy(out, "--:--", n);
    return;
  }
  int h = (hm[0] - '0') * 10 + (hm[1] - '0');
  int hr = h % 12;
  if (!hr) hr = 12;
  snprintf(out, n, "%d:%c%c%s", hr, hm[3], hm[4], h >= 12 ? "p" : "a");
}

void drawHomeClock() {
  time_t now;
  if (!liveClock(&now)) return;
  fillSunTimes(now);
  struct tm ti;
  localtime_r(&now, &ti);
  static const char *mo[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                             "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  int hr = ti.tm_hour % 12;
  if (!hr) hr = 12;
  char line[28];
  snprintf(line, sizeof(line), "%d:%02d %s  %s %d", hr, ti.tm_min,
           ti.tm_hour >= 12 ? "PM" : "AM", mo[ti.tm_mon], ti.tm_mday);
  char up[8], dn[8], sun[28];
  sun12(sunUp, up, sizeof(up));
  sun12(sunDn, dn, sizeof(dn));
  snprintf(sun, sizeof(sun), "UP %s  DN %s", up, dn);
  gfx->fillRoundRect(482, 6, 240, 40, 4, COL_BLK);
  gfx->setTextColor(COL_YEL, COL_BLK);
  gfx->setTextSize(2);
  centre(line, 602, 12);
  gfx->setTextSize(1);
  centre(sun, 602, 30);
}

void drawLiveHud() {
  drawWifiChip();
  char live[28];
  if (lastPlanesAt) {
    uint32_t ag = (millis() - lastPlanesAt) / 1000UL;
    if (nPlanes)
      snprintf(live, sizeof(live), "%s %lus %d", HFS_VER, (unsigned long)ag, nPlanes);
    else
      snprintf(live, sizeof(live), "LIVE %lus  none", (unsigned long)ag);
  } else if (wifiLinked())
    snprintf(live, sizeof(live), "%s", (mapOn && !mapOk) ? "MAP ..." : (planesErr[0] ? planesErr : "TRAFFIC ..."));
  else
    snprintf(live, sizeof(live), "NO WIFI");
  gfx->fillRoundRect(8, 6, 220, 32, 4, COL_BLK);
  gfx->setTextColor(COL_YEL, COL_BLK);
  gfx->setTextSize(2);
  gfx->setCursor(16, 12);
  gfx->print(live);
  if (!nPlanes && lastPlanesAt) {
    gfx->setTextColor(COL_YEL);
    gfx->setTextSize(1);
    gfx->setCursor(12, 42);
    gfx->print("none in range");
  }
  int known = findHomeField(homeIcao);
  gfx->setTextColor(COL_YEL);
  gfx->setTextSize(1);
  centre(known >= 0 ? homeFields[known].city : homeIcao, CX, CY + 18);
  drawHomeClock();
}

int homeQuake() {
  int best = -1;
  for (int i = 0; i < nQuakes; i++) {
    if (!quakes[i].when || quakes[i].when <= quakeHomeMute) continue;
    if (milesBetween(quakes[i].lat, quakes[i].lon) > 150) continue;
    if (best < 0 || quakes[i].when > quakes[best].when) best = i;
  }
  return best;
}

void drawHomeQuake() {
  if (!quakeAlerts) return;
  int q = homeQuake();
  if (q < 0) return;
  gfx->fillRoundRect(90, 48, 560, 36, 6, COL_AMB);
  gfx->setTextColor(COL_BG, COL_AMB);
  gfx->setTextSize(2);
  char line[48];
  int mi = milesBetween(quakes[q].lat, quakes[q].lon);
  snprintf(line, sizeof(line), "M%.1f  %d mi %s", quakes[q].mag, mi,
           compassWord(quakes[q].lat, quakes[q].lon));
  centre(line, 370, 56);
}

void paintOverlays() {
  drawRings();
  drawPlaneDots();
  drawLiveHud();
  gfx->fillCircle(CX, CY, 5, COL_MAG);
  drawCompass();
  drawHomeQuake();
}

void paintRadar() {
  blitMap();
  paintOverlays();
}

void refreshScopeTraffic() {
  if (page != PG_SCOPE) return;
  if (trailOn) {
    paintRadar();
    return;
  }
  erasePlaneMarks();
  drawRings();
  drawPlaneDots();
  drawLiveHud();
  gfx->fillCircle(CX, CY, 5, COL_MAG);
  drawCompass();
  drawHomeQuake();
}

bool onCompass(int x, int y) {
  if (x >= CX - 18 && x <= CX + 18 && y >= 6 && y <= 40) return true;
  if (x >= CX - 18 && x <= CX + 18 && y >= MAP_H - 40 && y <= MAP_H - 6) return true;
  if (x >= 6 && x <= 52 && y >= CY - 18 && y <= CY + 18) return true;
  if (x >= PW - 52 && x <= PW - 6 && y >= CY - 18 && y <= CY + 18) return true;
  if (x >= 6 && x <= 232 && y >= 4 && y <= 40) return true;
  return false;
}

void mapPut(int x, int y) {
  if ((unsigned)x >= (unsigned)PW || (unsigned)y >= (unsigned)MAP_H) return;
  if (onCompass(x, y)) return;
  uint16_t c = COL_BG;
  if (mapOk && mapFb) {
    prepMapScale();
    if (mapSX == 256 && mapSY == 256)
      c = mapFb[y * PW + x];
    else {
      int sx = mapSrcCoord(x, CX, mapSX, PW);
      int sy = mapSrcCoord(y, CY, mapSY, MAP_H);
      if (sx >= 0 && sy >= 0) c = mapFb[sy * PW + sx];
    }
  }
  gfx->drawPixel(x, y, c);
}

void restoreSweep(float deg) {
  float rad = deg * 0.0174533f;
  int x0 = CX, y0 = CY;
  int x1 = CX + (int)(sinf(rad) * RR);
  int y1 = CY - (int)(cosf(rad) * RR);
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    mapPut(x0, y0);
    mapPut(x0 + 1, y0);
    mapPut(x0 - 1, y0);
    mapPut(x0 + 2, y0);
    mapPut(x0 - 2, y0);
    mapPut(x0, y0 + 1);
    mapPut(x0, y0 - 1);
    mapPut(x0, y0 + 2);
    mapPut(x0, y0 - 2);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

void strokeSweep(float deg) {
  float rad = deg * 0.0174533f;
  int x0 = CX, y0 = CY;
  int x1 = CX + (int)(sinf(rad) * RR);
  int y1 = CY - (int)(cosf(rad) * RR);
  uint16_t ink = shade565(dayMode ? RGB565(90, 48, 0) : RGB565(255, 210, 40));
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    if (!onCompass(x0, y0) && (unsigned)x0 < (unsigned)PW && (unsigned)y0 < (unsigned)MAP_H) {
      gfx->drawPixel(x0, y0, ink);
      gfx->drawPixel(x0 + 1, y0, ink);
      gfx->drawPixel(x0, y0 + 1, ink);
      if (dayMode) {
        gfx->drawPixel(x0 - 1, y0, ink);
        gfx->drawPixel(x0, y0 - 1, ink);
      }
    }
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

void tickSweep() {
  restoreSweep(prevSweepDeg);
  patchRings(prevSweepDeg);
  prevSweepDeg = sweepDeg;
  patchRings(sweepDeg);
  strokeSweep(sweepDeg);
  gfx->fillCircle(CX, CY, 5, COL_MAG);
}

void drawOneMark(int m) {
  if (m < 0 || m >= nMarks) return;
  int i = marks[m].idx;
  if (i < 0 || i >= nPlanes) return;
  int ix = marks[m].x, iy = marks[m].y;
  uint16_t pc = planeColor(planes[i].alt);
  if (showMarks) {
    if (i == selected) gfx->drawCircle(ix, iy, 12, COL_MAG);
    planeArrow(ix, iy, planes[i].hdg, pc);
    return;
  }
  if (i == selected) gfx->drawCircle(ix, iy, 10, COL_MAG);
  gfx->fillCircle(ix, iy, 5, pc);
  float h = planes[i].hdg * 0.0174533f;
  gfx->drawLine(ix, iy, ix + (int)(sinf(h) * 14), iy - (int)(cosf(h) * 14), pc);
  char tag[10];
  strlcpy(tag, planes[i].call[0] ? planes[i].call : "----", sizeof(tag));
  gfx->setTextSize(2);
  gfx->fillRoundRect(marks[m].bx, marks[m].by, marks[m].bw, marks[m].bh, 3, COL_BLK);
  gfx->drawRoundRect(marks[m].bx, marks[m].by, marks[m].bw, marks[m].bh, 3, pc);
  gfx->setTextColor(COL_YEL, COL_BLK);
  gfx->setCursor(marks[m].bx + 5, marks[m].by + 3);
  gfx->print(tag);
}

bool markNearSweep(int m, float deg) {
  if (m < 0 || m >= nMarks) return false;
  int ix = marks[m].x, iy = marks[m].y;
  float ang = atan2f((float)(ix - CX), (float)(CY - iy)) * 57.2958f;
  if (ang < 0) ang += 360.0f;
  float d = fabsf(ang - deg);
  if (d > 180.0f) d = 360.0f - d;
  if (d < 24.0f) return true;
  int bx = marks[m].bx, by = marks[m].by;
  float ang2 = atan2f((float)(bx + marks[m].bw / 2 - CX), (float)(CY - (by + marks[m].bh / 2))) * 57.2958f;
  if (ang2 < 0) ang2 += 360.0f;
  float d2 = fabsf(ang2 - deg);
  if (d2 > 180.0f) d2 = 360.0f - d2;
  return d2 < 24.0f;
}

void redrawMarksOnSweep(float deg) {
  for (int m = 0; m < nMarks; m++)
    if (markNearSweep(m, deg)) drawOneMark(m);
}

void redrawPlaneOverlays() {
  if (page != PG_SCOPE) return;
  for (int m = 0; m < nMarks; m++) drawOneMark(m);
  patchRings(sweepDeg);
  gfx->fillCircle(CX, CY, 5, COL_MAG);
}

void tickSweepIfDue() {
  return;
  if (page != PG_SCOPE) return;
  if (millis() - lastSweep <= 80UL) return;
  lastSweep = millis();
  float oldDeg = prevSweepDeg;
  sweepDeg = fmodf(sweepDeg + 8.0f, 360.0f);
  tickSweep();
  redrawMarksOnSweep(oldDeg);
  redrawMarksOnSweep(sweepDeg);
}

int verPack(const char *s) {
  if (!s || !s[0]) return 0;
  int a = 0, b = 0;
  while (*s && !isdigit((unsigned char)*s)) s++;
  while (*s && isdigit((unsigned char)*s)) a = a * 10 + (*s++ - '0');
  if (*s == '.') s++;
  while (*s && isdigit((unsigned char)*s)) b = b * 10 + (*s++ - '0');
  return a * 100 + b;
}

void trimWord(char *s) {
  if (!s) return;
  char *a = s;
  while (*a && isspace((unsigned char)*a)) a++;
  char *e = a + strlen(a);
  while (e > a && isspace((unsigned char)e[-1])) e--;
  *e = 0;
  if (a != s) memmove(s, a, (size_t)(e - a) + 1);
}

bool otaSlotOk() { return esp_ota_get_next_update_partition(NULL) != nullptr; }

void otaNote(const char *s) {
  strlcpy(otaMsg, s ? s : "", sizeof(otaMsg));
}

void drawOtaStatus() {
  if (page != PG_ABOUT) return;
  gfx->fillRect(20, 392, 760, 80, COL_BG);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setTextSize(2);
  if (otaMsg[0]) centre(otaMsg, CX, 400);
  if (otaPct >= 0) {
    int w = (720 * constrain(otaPct, 0, 100)) / 100;
    gfx->drawRect(40, 436, 720, 22, COL_DIM);
    if (w > 0) gfx->fillRect(40, 436, w, 22, COL_HOT);
  }
}

void otaProgress(int cur, int tot) {
  if (tot > 0) otaPct = (int)((cur * 100L) / tot);
}

void otaCheckGithub() {
  otaNewer = false;
  otaLatest[0] = 0;
  otaMsg[0] = 0;
  if (!HFS_GH_USER[0] || !strcmp(HFS_GH_USER, "YOUR_GITHUB")) {
    otaNote("set HFS_GH_USER");
    return;
  }
  if (!wifiLinked()) {
    otaNote("join wifi first");
    return;
  }
  char url[220];
  snprintf(url, sizeof(url), "https://raw.githubusercontent.com/%s/%s/main/ota/version_ws.txt",
           HFS_GH_USER, HFS_GH_REPO);
  char body[64];
  if (!httpGetSmall(url, body, sizeof(body), 6000)) {
    otaNote("version_ws.txt not on github");
    return;
  }
  trimWord(body);
  if (!body[0] || strlen(body) > 10) {
    otaNote("bad version file");
    return;
  }
  strlcpy(otaLatest, body, sizeof(otaLatest));
  if (verPack(otaLatest) > verPack(HFS_VER)) {
    otaNewer = true;
    otaNote("Tap INSTALL when you are ready.");
  } else if (verPack(otaLatest) == verPack(HFS_VER))
    otaNote("this is the latest");
  else
    snprintf(otaMsg, sizeof(otaMsg), "github has  %s", otaLatest);
}

void otaFlashGithub() {
  otaMsg[0] = 0;
  if (!HFS_GH_USER[0] || !strcmp(HFS_GH_USER, "YOUR_GITHUB")) {
    otaNote("set HFS_GH_USER");
    return;
  }
  if (!wifiLinked()) {
    otaNote("join wifi first");
    return;
  }
  if (!otaSlotOk()) {
    otaNote("USB once: 16M 3MB APP/OTA");
    return;
  }
  otaNote("downloading  do not unplug");
  otaPct = 0;
  char url[220];
  snprintf(url, sizeof(url), "https://raw.githubusercontent.com/%s/%s/main/ota/ws7.bin",
           HFS_GH_USER, HFS_GH_REPO);
  if (!httpLock()) {
    otaNote("net busy");
    return;
  }
  WiFiClientSecure c;
  c.setInsecure();
  HTTPUpdate u(180000);
  u.rebootOnUpdate(false);
  u.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  u.onProgress(otaProgress);
  t_httpUpdate_return r = u.update(
      c, url, "", [](HTTPClient *http) {
        if (!http) return;
        http->addHeader("Accept", "application/octet-stream");
        http->setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
        http->setTimeout(180000);
      });
  httpUnlock();
  if (r == HTTP_UPDATE_OK) {
    otaPct = 100;
    otaNote("done  rebooting");
    delay(800);
    ESP.restart();
  } else
    otaNote("download fail");
}

void runOtaJob() {
  otaBusy = true;
  if (otaKind == 1) otaCheckGithub();
  else if (otaKind == 2) otaFlashGithub();
  otaBusy = false;
  if (otaKind != 2) otaPct = -1;
  otaKind = 0;
}

void askOta(uint8_t kind) {
  if (otaBusy) return;
  otaKind = kind;
  otaPct = (kind == 1) ? -1 : 0;
  if (kind == 1) otaNote("checking github");
  else otaNote("starting update");
  askNet(NET_OTA);
}

void askNet(int job) {
  bool quiet = page == PG_WIFI || (page == PG_SETTINGS && setPane == 1);
  if (quiet && job != NET_FIND && job != NET_OTA) return;
  if (netBusy || netJob) {
    if (job == NET_OTA) netPend = NET_OTA;
    else if (job == NET_FACTS && netPend != NET_OTA) netPend = NET_FACTS;
    else if (job == NET_ISS_MAP && netPend != NET_FACTS && netPend != NET_OTA) netPend = NET_ISS_MAP;
    else if (job == NET_MAP && netPend != NET_FACTS && netPend != NET_ISS_MAP && netPend != NET_OTA)
      netPend = NET_MAP;
    else if (job == NET_PLANES && (netPend == NET_NONE || netPend == NET_WX))
      netPend = NET_PLANES;
    else if ((job == NET_QUAKE || job == NET_FIND) && (netPend == NET_NONE || netPend == NET_WX))
      netPend = job;
    else if (job == NET_WX && (netPend == NET_NONE || netPend == NET_WX))
      netPend = NET_WX;
    else if ((job == NET_LAUNCH || job == NET_STORM) && (!netPend || netPend == NET_PLANES))
      netPend = job;
    else if (!netPend) netPend = job;
    return;
  }
  if (job == NET_FACTS) {
    lastFactsTry = millis();
    if (factsTries < 8) factsTries++;
  }
  netJob = job;
}

void waitNetIdle() {
  while (netBusy || netJob) {
    tickSweepIfDue();
    delay(8);
  }
}

void netTask(void *pv) {
  (void)pv;
  for (;;) {
    int job = netJob;
    if (job) {
      netBusy = true;
      netJob = NET_NONE;
      if (job == NET_PLANES) fetchPlanes();
      else if (job == NET_MAP) fetchMap();
      else if (job == NET_ISS_MAP) {
        if (!issMapOk) fetchIssMap();
        if (!issTle.ok || !lastTle || millis() - lastTle > 86400000UL) fetchIssTle();
        if (!lastIssPos || millis() - lastIssPos > 60000UL) fetchIssNow();
        if (issTle.ok && (!lastPassAt || millis() - lastPassAt > 86400000UL)) buildIssTrackAndPasses();
      }
      else if (job == NET_FACTS && selected >= 0 && selected < nPlanes)
        fetchAircraft(planes[selected]);
      else if (job == NET_WX) fetchMetar();
      else if (job == NET_LAUNCH) fetchLaunches();
      else if (job == NET_OTA) runOtaJob();
      else if (job == NET_STORM) fetchStorm();
      else if (job == NET_QUAKE) pullQuakes();
      else if (job == NET_FIND) fetchPlace();
      netDoneJob = job;
      netDone = true;
      netBusy = false;
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void clockStampNow(char *dst, int n) {
  snprintf(dst, n, "%s|%s|%d|%d|%d|%d|%d|%d|%d|%d", sunUp, sunDn, wxT, wxHi, wxLo, wxFeel,
           wxRh, wxKt, wxDir, wxCode);
}

void boardCut(char *dst, const char *src, int n) {
  if (n < 1) return;
  if (!src) src = "";
  int i = 0;
  while (src[i] && i < n - 1) {
    dst[i] = src[i];
    i++;
  }
  dst[i] = 0;
}

bool boardSame(const char *a, const char *b) {
  if (!a || !b || !a[0] || !b[0]) return false;
  return strcasecmp(a, b) == 0;
}

bool boardCityOk(const char *city, const char *icao) {
  return city && city[0] && !boardSame(city, icao);
}

void boardClock(char *dst, int n, int addMin) {
  time_t t = time(nullptr);
  if (t < 1700000000L) {
    strlcpy(dst, "--:--", n);
    return;
  }
  t += (time_t)addMin * 60;
  struct tm ti;
  localtime_r(&t, &ti);
  snprintf(dst, n, "%02d:%02d", ti.tm_hour, ti.tm_min);
}

bool boardDepHeld(const char *key, char *tim, int n) {
  if (!key || !key[0] || !tim || n < 2) return false;
  for (int i = 0; i < MAX_PLANES; i++) {
    if (boardDepKey[i][0] && !strcasecmp(boardDepKey[i], key)) {
      strlcpy(tim, boardDepTim[i], n);
      return true;
    }
  }
  return false;
}

void boardDepKeep(const char *key, const char *tim) {
  if (!key || !key[0] || !tim || !tim[0] || !strcmp(tim, "--:--")) return;
  for (int i = 0; i < MAX_PLANES; i++) {
    if (boardDepKey[i][0] && !strcasecmp(boardDepKey[i], key)) return;
  }
  for (int i = 0; i < MAX_PLANES; i++) {
    if (!boardDepKey[i][0]) {
      strlcpy(boardDepKey[i], key, sizeof(boardDepKey[i]));
      strlcpy(boardDepTim[i], tim, sizeof(boardDepTim[i]));
      return;
    }
  }
}

bool boardMissed(const char *call) {
  if (!call || !call[0]) return false;
  for (int i = 0; i < 16; i++) {
    if (boardMissCall[i][0] && !strcmp(boardMissCall[i], call))
      return millis() - boardMissAt[i] < 180000UL;
  }
  return false;
}

void boardNoteMiss(const char *call) {
  if (!call || !call[0]) return;
  for (int i = 0; i < 16; i++) {
    if (!strcmp(boardMissCall[i], call)) {
      boardMissAt[i] = millis();
      return;
    }
  }
  int slot = 0;
  for (int i = 0; i < 16; i++) {
    if (!boardMissCall[i][0]) {
      slot = i;
      break;
    }
    if (boardMissAt[i] < boardMissAt[slot]) slot = i;
  }
  strlcpy(boardMissCall[slot], call, 10);
  boardMissAt[slot] = millis();
}

int boardKind(int i, char *st, int n) {
  if (i < 0 || i >= nPlanes) return 0;
  Plane &p = planes[i];
  if (!p.call[0]) return 0;
  float d = distNm(p);
  if (d > 30.0f) return 0;
  float rel = p.hdg - brgDeg(homeLat, homeLon, p.lat, p.lon);
  while (rel > 180.0f) rel -= 360.0f;
  while (rel < -180.0f) rel += 360.0f;
  bool away = fabsf(rel) < 75.0f;
  bool toward = fabsf(rel) > 105.0f;
  bool fromHere = icaoMatch(p.orig, homeIcao);
  bool toHere = icaoMatch(p.dest, homeIcao);
  if (!fromHere && !toHere) return 0;
  bool arrival = toHere && (!fromHere || toward);
  bool departure = fromHere && (!toHere || away);
  int alt = p.alt;
  int gs = p.gs;
  int vs = p.vs;
  if (arrival && alt < 800 && gs < 45 && d < 2.5f) {
    strlcpy(st, "LANDED", n);
    return 2;
  }
  if (departure && alt < 800 && gs < 30 && d < 2.2f) {
    strlcpy(st, "AT GATE", n);
    return 1;
  }
  if (departure && alt < 1000 && gs >= 30 && gs < 50 && d < 4.0f) {
    strlcpy(st, "TAXI", n);
    return 1;
  }
  if (arrival && vs < -250 && alt < 1800 && d < 8.0f) {
    strlcpy(st, "LANDING", n);
    return 2;
  }
  if (departure && vs > 250 && alt < 3000 && d < 12.0f) {
    strlcpy(st, "TAKEOFF", n);
    return 1;
  }
  if (arrival && vs < -150 && alt < 5000 && d < 20.0f) {
    strlcpy(st, "APPROACH", n);
    return 2;
  }
  if (arrival && alt > 800 && d < 30.0f) {
    strlcpy(st, "INBOUND", n);
    return 2;
  }
  if (departure && alt > 1500 && d < 30.0f) {
    strlcpy(st, "DEPARTED", n);
    return 1;
  }
  if (arrival) {
    strlcpy(st, "INBOUND", n);
    return 2;
  }
  if (departure) {
    strlcpy(st, "DEPARTED", n);
    return 1;
  }
  return 0;
}

int boardWant() {
  int best = -1;
  float bestD = 99.0f;
  char st[12];
  for (int i = 0; i < nPlanes; i++) {
    if (!planePasses(i)) continue;
    if (boardMissed(planes[i].call)) continue;
    int k = boardKind(i, st, sizeof(st));
    if (!k) {
      if (planes[i].call[0] && distNm(planes[i]) <= 30.0f && !planes[i].orig[0] && !planes[i].dest[0]) {
        float d = distNm(planes[i]);
        if (d < bestD) {
          bestD = d;
          best = i;
        }
      }
      continue;
    }
    const char *city = (k == 2) ? planes[i].origCity : planes[i].destCity;
    const char *icao = (k == 2) ? planes[i].orig : planes[i].dest;
    if (boardCityOk(city, icao)) continue;
    float d = distNm(planes[i]);
    if (d < bestD) {
      bestD = d;
      best = i;
    }
  }
  return best;
}

void boardTabs(int &x0, int &x1, int &x2, int &y0, int &y1) {
  if (PH >= 400) {
    x0 = 248;
    x1 = 408;
    x2 = 568;
    y0 = 50;
    y1 = 88;
  } else {
    x0 = 116;
    x1 = 226;
    x2 = 336;
    y0 = 28;
    y1 = 50;
  }
}

void boardTab(int x, int y, int w, int h, const char *t, bool on) {
  uint16_t bg = on ? COL_YEL : RGB565(22, 24, 28);
  gfx->fillRect(x, y, w, h, bg);
  gfx->setTextColor(on ? RGB565(24, 16, 0) : COL_YEL, bg);
  gfx->setTextSize(PH >= 400 ? 2 : 1);
  centre(t, x + w / 2, y + (h / 2) - (PH >= 400 ? 8 : 4));
}

void boardPaint(bool full);
void drawBoard();
void boardRefresh();
void boardClockOnly();

void boardPaint(bool full) {
  bool big = PH >= 400;
  uint16_t bg = RGB565(6, 8, 10);
  int tabEnd = big ? 88 : 50;
  int hy = tabEnd + 2;
  int top = hy + (big ? 18 : 12);
  int bot = big ? 44 : 28;
  int rows = big ? 8 : 6;
  int rh = (PH - top - bot) / rows;
  if (rh < 24) rh = 24;
  if (full) {
    gfx->fillScreen(bg);
    if (big) {
      chip(8, 8, 140, 36, "BACK", false);
      chip(652, 8, 140, 36, "HOME", false);
    } else {
      chip(5, 5, 84, 20, "BACK", false);
      chip(391, 5, 84, 20, "HOME", false);
    }
    int x0, x1, x2, y0, y1;
    boardTabs(x0, x1, x2, y0, y1);
    boardTab(x0, y0, x1 - x0 - 6, y1 - y0, "DEPARTURES", boardSide == 0);
    boardTab(x1, y0, x2 - x1 - 6, y1 - y0, "ARRIVALS", boardSide == 1);
    gfx->setTextSize(big ? 3 : 2);
    gfx->setTextColor(COL_YEL, bg);
    const char *code = homeIcao[0] ? homeIcao : "FIELD";
    centre(code, PW / 2, big ? 8 : 2);
    const char *town = placeName(homeIcao, "");
    if (town && town[0] && !boardSame(town, code)) {
      gfx->setTextSize(1);
      gfx->setTextColor(COL_AMB, bg);
      centre(town, PW / 2, big ? 34 : 18);
    }
  }
  char clk[8];
  boardClock(clk, sizeof(clk), 0);
  gfx->setTextSize(big ? 2 : 1);
  gfx->setTextColor(COL_YEL, bg);
  int cx = big ? 520 : 300;
  int cy = big ? 14 : 6;
  gfx->fillRect(cx, cy, big ? 96 : 50, big ? 20 : 12, bg);
  gfx->setCursor(cx, cy);
  gfx->print(clk);
  gfx->setTextSize(1);
  gfx->setTextColor(COL_AMB, bg);
  gfx->fillRect(8, hy, PW - 16, big ? 16 : 12, bg);
  gfx->setCursor(12, hy);
  gfx->print("TIME");
  gfx->setCursor(big ? 148 : 80, hy);
  gfx->print("FLIGHT");
  gfx->setCursor(big ? 330 : 176, hy);
  gfx->print(boardSide ? "FROM" : "TO");
  gfx->setCursor(big ? 590 : 340, hy);
  gfx->print("STATUS");

  struct Line {
    float d;
    bool eta;
    char tim[8];
    char flt[10];
    char city[16];
    char st[12];
  };
  Line line[16];
  char depKey[16][10];
  int n = 0;
  bool waiting = false;
  char st[12];
  for (int i = 0; i < nPlanes && n < 16; i++) {
    if (!planePasses(i)) continue;
    int k = boardKind(i, st, sizeof(st));
    if (!k) continue;
    if (boardSide == 0 && k != 1) continue;
    if (boardSide == 1 && k != 2) continue;
    const char *city = (k == 2) ? planes[i].origCity : planes[i].destCity;
    const char *icao = (k == 2) ? planes[i].orig : planes[i].dest;
    if (!boardCityOk(city, icao)) {
      waiting = true;
      continue;
    }
    int at = n++;
    line[at].d = distNm(planes[i]);
    line[at].eta = false;
    boardCut(line[at].flt, planes[i].call, sizeof(line[at].flt));
    boardCut(line[at].city, city, big ? 14 : 11);
    boardCut(line[at].st, st, sizeof(line[at].st));
    int add = 0;
    if (k == 2 && (strcmp(st, "INBOUND") == 0 || strcmp(st, "APPROACH") == 0) && planes[i].gs > 50) {
      add = (int)(line[at].d * 60.0f / (float)planes[i].gs);
      if (add < 1) add = 1;
      if (add > 90) add = 90;
      line[at].eta = true;
    }
    if (k == 1) {
      const char *key = planes[i].hex[0] ? planes[i].hex : planes[i].call;
      strlcpy(depKey[at], key, sizeof(depKey[at]));
      if (!boardDepHeld(key, line[at].tim, sizeof(line[at].tim))) {
        boardClock(line[at].tim, sizeof(line[at].tim), 0);
        boardDepKeep(key, line[at].tim);
      }
    } else {
      depKey[at][0] = 0;
      boardClock(line[at].tim, sizeof(line[at].tim), add);
    }
  }
  if (boardSide == 0) {
    for (int h = 0; h < MAX_PLANES; h++) {
      if (!boardDepKey[h][0]) continue;
      bool live = false;
      for (int r = 0; r < n; r++) {
        if (depKey[r][0] && !strcasecmp(boardDepKey[h], depKey[r])) {
          live = true;
          break;
        }
      }
      if (!live) {
        boardDepKey[h][0] = 0;
        boardDepTim[h][0] = 0;
      }
    }
  }
  for (int a = 1; a < n; a++) {
    Line key = line[a];
    int b = a - 1;
    while (b >= 0 && line[b].d > key.d) {
      line[b + 1] = line[b];
      b--;
    }
    line[b + 1] = key;
  }
  if (n > rows) n = rows;
  int gap = 4;
  int tw = big ? 120 : 64;
  int fw = big ? 170 : 90;
  int sw = big ? 190 : 108;
  int cw = PW - 16 - tw - fw - sw - gap * 3;
  int textSize = big ? 2 : 1;
  int textH = 8 * textSize;
  gfx->fillRect(0, top, PW, PH - top - bot, bg);
  for (int r = 0; r < n; r++) {
    int y = top + r * rh;
    int h = rh - 4;
    if (h < 16) h = 16;
    int x = 8;
    uint16_t flap = RGB565(12, 14, 16);
    int cellsX[4] = {x, x + tw + gap, x + tw + gap + fw + gap, x + tw + gap + fw + gap + cw + gap};
    int cellsW[4] = {tw, fw, cw, sw};
    const char *cellsT[4] = {line[r].tim, line[r].flt, line[r].city, line[r].st};
    gfx->setTextSize(textSize);
    for (int c = 0; c < 4; c++) {
      gfx->fillRect(cellsX[c], y, cellsW[c], h, flap);
      gfx->drawFastHLine(cellsX[c], y + h - 2, cellsW[c], RGB565(48, 32, 8));
      gfx->setTextColor((c == 0 && line[r].eta) ? COL_AMB : COL_YEL, flap);
      gfx->setCursor(cellsX[c] + 6, y + (h - textH) / 2);
      gfx->print(cellsT[c]);
    }
  }
  char now[48];
  if (n > 0) snprintf(now, sizeof(now), "NOW  %s  %s", line[0].flt, line[0].st);
  else if (waiting) snprintf(now, sizeof(now), "NOW  reading flights");
  else snprintf(now, sizeof(now), "NOW  quiet");
  int ny = PH - bot + 4;
  gfx->fillRect(0, PH - bot, PW, bot, bg);
  gfx->fillRect(8, ny, PW - 16, bot - 8, RGB565(18, 14, 6));
  gfx->setTextSize(big ? 2 : 1);
  gfx->setTextColor(COL_AMB, RGB565(18, 14, 6));
  gfx->setCursor(16, ny + (big ? 6 : 2));
  gfx->print(now);
}

void drawBoard() {
  page = PG_BOARD;
  boardPaint(true);
}

void boardRefresh() {
  if (page != PG_BOARD) return;
  boardPaint(false);
}

void boardClockOnly() {
  if (page != PG_BOARD) return;
  bool big = PH >= 400;
  uint16_t bg = RGB565(6, 8, 10);
  char clk[8];
  static char wasClk[8] = "";
  boardClock(clk, sizeof(clk), 0);
  if (!strcmp(clk, wasClk)) return;
  strlcpy(wasClk, clk, sizeof(wasClk));
  int cx = big ? 520 : 300;
  int cy = big ? 14 : 6;
  gfx->setTextSize(big ? 2 : 1);
  gfx->setTextColor(COL_YEL, bg);
  gfx->fillRect(cx, cy, big ? 96 : 50, big ? 20 : 12, bg);
  gfx->setCursor(cx, cy);
  gfx->print(clk);
}

void takeNetResult() {
  if (!netDone) return;
  netDone = false;
  int j = netDoneJob;
  if (j == NET_PLANES) {
    if (page == PG_SCOPE) refreshScopeTraffic();
    else if (page == PG_LIST) drawList();
    else if (page == PG_FIELD) drawField();
    else if (page == PG_BOARD) {
      static uint32_t lastBoardFull = 0;
      if (!lastBoardFull || millis() - lastBoardFull >= 60000UL) {
        lastBoardFull = millis();
        boardRefresh();
      } else {
        boardClockOnly();
      }
    }
  } else if (j == NET_FACTS && page == PG_BOARD) {
    bool draw = false;
    if (selected >= 0 && selected < nPlanes && planes[selected].call[0]) {
      char st[12];
      int k = boardKind(selected, st, sizeof(st));
      const char *city = (k == 2) ? planes[selected].origCity : planes[selected].destCity;
      const char *icao = (k == 2) ? planes[selected].orig : planes[selected].dest;
      if (!k || !boardCityOk(city, icao)) boardNoteMiss(planes[selected].call);
      else draw = true;
    }
    if (draw) boardRefresh();
  } else if (j == NET_FACTS && page == PG_DETAIL) {
    if (selected >= 0 && selected < nPlanes &&
        (planes[selected].origCity[0] || planes[selected].destCity[0] ||
         planes[selected].routeOk))
      drawDetail();
  } else if ((j == NET_MAP || j == NET_STORM) && page == PG_SCOPE) {
    if (mapFresh) {
      mapFresh = false;
      lcdResetPulse();
      lcdResetPulse();
    }
    drawScope();
  } else if (j == NET_ISS_MAP && page == PG_ISS) {
    drawIss();
  } else if (j == NET_WX && page == PG_WX) {
    drawWeather();
  } else if (j == NET_WX && page == PG_CLOCK) {
    char now[96];
    clockStampNow(now, sizeof(now));
    if (strcmp(now, clockStamp)) drawClock();
  } else if (j == NET_LAUNCH && page == PG_LAUNCH) {
    drawLaunch();
  } else if (j == NET_OTA && page == PG_ABOUT) {
    drawAbout();
  } else if (j == NET_FIND && geoEdit == 3) {
    drawPlacePad();
  } else if (j == NET_QUAKE) {
    if (page == PG_QUAKES) drawQuakes();
    else if (page == PG_QUSA) drawQuakeUsa();
    else if (page == PG_QWORLD) drawQuakeWorld();
    else if (page == PG_QFACT) drawQuakeFact();
    else if (page == PG_SCOPE) refreshScopeTraffic();
  }
  if (netPend && !netBusy && !netJob) {
    if (netPend == NET_FACTS && selected >= 0 && selected < nPlanes &&
        (haveTowns(planes[selected]) || planes[selected].origCity[0]))
      netPend = NET_NONE;
    else {
      int pend = netPend;
      netPend = NET_NONE;
      askNet(pend);
    }
  }
}

bool qCopyQuoted(const char *p, char *out, int n) {
  if (!p || !out || n < 2) return false;
  if (*p == '"') p++;
  int i = 0;
  while (*p && *p != '"' && i < n - 1) {
    if (*p == '\\' && p[1]) p++;
    out[i++] = *p++;
  }
  out[i] = 0;
  return i > 0;
}

void qReadExtra(QuakeItem &q, const char *from, const char *until) {
  const char *co = strstr(from, "\"coordinates\":[");
  if (co && (!until || co < until)) {
    const char *n = co + 15;
    while (*n == ' ') n++;
    q.lon = (float)atof(n);
    const char *c1 = strchr(n, ',');
    if (c1) {
      q.lat = (float)atof(c1 + 1);
      const char *c2 = strchr(c1 + 1, ',');
      if (c2) q.depth = (float)atof(c2 + 1);
    }
  }
  const char *st = strstr(from, "\"status\":\"");
  if (st && (!until || st < until)) qCopyQuoted(st + 10, q.status, sizeof(q.status));
  const char *mt = strstr(from, "\"magType\":\"");
  if (mt && (!until || mt < until)) qCopyQuoted(mt + 11, q.magType, sizeof(q.magType));
  const char *al = strstr(from, "\"alert\":\"");
  if (al && (!until || al < until)) qCopyQuoted(al + 9, q.alert, sizeof(q.alert));
  const char *fe = strstr(from, "\"felt\":");
  if (fe && (!until || fe < until) && fe[7] != 'n') q.felt = atoi(fe + 7);
  const char *ns = strstr(from, "\"nst\":");
  if (ns && (!until || ns < until) && ns[6] != 'n') q.nst = atoi(ns + 6);
  const char *ts = strstr(from, "\"tsunami\":");
  if (ts && (!until || ts < until)) q.tsunami = atoi(ts + 11) != 0;
}

int parseQuakes(const char *src, QuakeItem *dest, int maxn) {
  int n = 0;
  const char *p = src ? src : "";
  while (n < maxn) {
    const char *mg = strstr(p, "\"mag\":");
    if (!mg) break;
    const char *pl = strstr(mg, "\"place\":\"");
    const char *tm = strstr(mg, "\"time\":");
    if (!pl || !tm) break;
    QuakeItem &q = dest[n];
    q.mag = (float)atof(mg + 6);
    q.lat = 0;
    q.lon = 0;
    q.depth = -1;
    q.felt = -1;
    q.nst = -1;
    q.status[0] = q.magType[0] = q.alert[0] = 0;
    q.tsunami = false;
    qCopyQuoted(pl + 9, q.place, sizeof(q.place));
    q.when = (time_t)(atof(tm + 7) / 1000.0);
    const char *nextMag = strstr(pl + 9, "\"mag\":");
    qReadExtra(q, pl, nextMag);
    n++;
    p = pl + 9;
  }
  return n;
}

static char qStore[27000];
static const char *httpUa = nullptr;

bool httpGetStore(const char *url, char *buf, int cap, uint16_t timeout) {
  if (!buf || cap < 8) return false;
  buf[0] = 0;
  if (WiFi.status() != WL_CONNECTED) return false;
  if (!httpLock()) return false;
  WiFiClientSecure c;
  c.setInsecure();
  HTTPClient http;
  hfsHttp(http, timeout);
  if (httpUa && httpUa[0]) http.setUserAgent(httpUa);
  bool ok = false;
  if (http.begin(c, url)) {
    http.addHeader("Accept", "application/json,*/*");
    http.addHeader("Accept-Encoding", "identity");
    if (http.GET() == 200) {
      WiFiClient *s = http.getStreamPtr();
      int got = 0;
      uint32_t t0 = millis();
      while (got < cap - 1 && millis() - t0 < timeout) {
        int n = s->available();
        if (n > 0) {
          if (n > 1024) n = 1024;
          if (got + n > cap - 1) n = cap - 1 - got;
          int r = s->readBytes(buf + got, (size_t)n);
          if (r <= 0) break;
          got += r;
          delay(3);
          continue;
        }
        if (!s->connected()) break;
        delay(2);
      }
      buf[got] = 0;
      ok = got > 20;
    }
    http.end();
  }
  c.stop();
  httpUnlock();
  return ok;
}

static char placeStore[4096];

void rankAirports(float lat, float lon) {
  nZipHits = 0;
  for (int i = 0; homeFields[i].icao; i++) {
    float d = nmBetween(lat, lon, homeFields[i].lat, homeFields[i].lon);
    if (nZipHits == 4) {
      float worst = nmBetween(lat, lon, zipHits[3].lat, zipHits[3].lon);
      if (d >= worst) continue;
    }
    int pos = (nZipHits < 4) ? nZipHits : 3;
    if (nZipHits < 4) nZipHits++;
    while (pos > 0 && d < nmBetween(lat, lon, zipHits[pos - 1].lat, zipHits[pos - 1].lon)) {
      zipHits[pos] = zipHits[pos - 1];
      pos--;
    }
    strlcpy(zipHits[pos].icao, homeFields[i].icao, sizeof(zipHits[pos].icao));
    strlcpy(zipHits[pos].city, homeFields[i].city, sizeof(zipHits[pos].city));
    zipHits[pos].lat = homeFields[i].lat;
    zipHits[pos].lon = homeFields[i].lon;
  }
}

void foldPlace(const char *in, char *out, int n) {
  int j = 0;
  for (int i = 0; in[i] && j < n - 1; i++) {
    unsigned char c = (unsigned char)in[i];
    if (c == ' ') continue;
    out[j++] = (char)toupper(c);
  }
  out[j] = 0;
}

bool localPlace(const char *q) {
  char fold[28];
  foldPlace(q, fold, sizeof(fold));
  int n = (int)strlen(fold);
  if (n < 3) return false;
  bool letters = true;
  for (int i = 0; fold[i]; i++)
    if (!isalpha((unsigned char)fold[i])) letters = false;
  float lat = 0, lon = 0;
  bool hit = false;
  if (letters && n <= 4) {
    for (int i = 0; homeFields[i].icao; i++) {
      if (!icaoMatch(fold, homeFields[i].icao)) continue;
      lat = homeFields[i].lat;
      lon = homeFields[i].lon;
      hit = true;
      break;
    }
  }
  if (!hit) {
    for (int i = 0; homeFields[i].icao; i++) {
      char city[24];
      foldPlace(homeFields[i].city, city, sizeof(city));
      if (!city[0] || strcmp(fold, city)) continue;
      lat = homeFields[i].lat;
      lon = homeFields[i].lon;
      hit = true;
      break;
    }
  }
  if (!hit) return false;
  rankAirports(lat, lon);
  strlcpy(placeMsg, nZipHits ? "tap an airport" : "no saved airport near there", sizeof(placeMsg));
  return true;
}

void fetchPlace() {
  char q[28];
  strlcpy(q, placeQ, sizeof(q));
  if (localPlace(q)) return;
  int n = 0;
  bool digits = q[0] != 0;
  for (int i = 0; q[i]; i++) {
    if (isdigit((unsigned char)q[i])) n++;
    else if (q[i] != ' ') digits = false;
  }
  float lat = 0, lon = 0;
  bool got = false;
  if (digits && n == 5) {
    char z[8], url[64];
    int k = 0;
    for (int i = 0; q[i] && k < 5; i++)
      if (isdigit((unsigned char)q[i])) z[k++] = q[i];
    z[k] = 0;
    snprintf(url, sizeof(url), "https://api.zippopotam.us/us/%s", z);
    httpUa = "HomeFieldScope/1.0";
    bool zipOk = httpGetStore(url, placeStore, sizeof(placeStore), 8000);
    httpUa = nullptr;
    if (!zipOk) {
      strlcpy(placeMsg, "lookup failed", sizeof(placeMsg));
      nZipHits = 0;
      return;
    }
    const char *la = strstr(placeStore, "\"latitude\":");
    const char *lo = strstr(placeStore, "\"longitude\":");
    if (la && lo) {
      sscanf(la, "\"latitude\": \"%f\"", &lat);
      sscanf(lo, "\"longitude\": \"%f\"", &lon);
      got = !(lat == 0 && lon == 0);
    }
  } else if (q[0]) {
    char enc[80], url[220];
    int j = 0;
    for (int i = 0; q[i] && j < (int)sizeof(enc) - 4; i++) {
      char c = q[i];
      if (isalnum((unsigned char)c)) enc[j++] = c;
      else if (c == ' ') {
        enc[j++] = '%';
        enc[j++] = '2';
        enc[j++] = '0';
      }
    }
    enc[j] = 0;
    snprintf(url, sizeof(url),
             "https://nominatim.openstreetmap.org/search?q=%s&format=json&limit=1&countrycodes=us",
             enc);
    httpUa = "HomeFieldScope/1.0";
    bool cityOk = httpGetStore(url, placeStore, sizeof(placeStore), 8000);
    httpUa = nullptr;
    if (!cityOk) {
      strlcpy(placeMsg, "lookup failed", sizeof(placeMsg));
      nZipHits = 0;
      return;
    }
    const char *la = strstr(placeStore, "\"lat\":\"");
    const char *lo = la ? strstr(la, "\"lon\":\"" ) : nullptr;
    if (la && lo) {
      lat = (float)atof(la + 7);
      lon = (float)atof(lo + 7);
      got = !(lat == 0 && lon == 0);
    }
  }
  if (!got) {
    strlcpy(placeMsg, q[0] ? "no match" : "type a zip or a city", sizeof(placeMsg));
    nZipHits = 0;
    return;
  }
  rankAirports(lat, lon);
  strlcpy(placeMsg, nZipHits ? "tap an airport" : "no saved airport near there", sizeof(placeMsg));
}

void pullQuakes() {
  nQuakes = 0;
  char url[240];
  snprintf(url, sizeof(url),
           "https://earthquake.usgs.gov/fdsnws/event/1/query?format=geojson"
           "&latitude=%.4f&longitude=%.4f&maxradiuskm=800&minmagnitude=2.5&orderby=time&limit=6",
           homeLat, homeLon);
  if (httpGetStore(url, qStore, sizeof(qStore), 12000))
    nQuakes = parseQuakes(qStore, quakes, 6);
  nWorld = 0;
  if (httpGetStore("https://earthquake.usgs.gov/fdsnws/event/1/query?format=geojson"
                   "&minmagnitude=4.5&orderby=time&limit=16",
                   qStore, sizeof(qStore), 12000))
    nWorld = parseQuakes(qStore, worldQ, 16);
  nUsa = 0;
  snprintf(url, sizeof(url),
           "https://earthquake.usgs.gov/fdsnws/event/1/query?format=geojson"
           "&minlatitude=18&maxlatitude=72&minlongitude=-170&maxlongitude=-66"
           "&minmagnitude=2.5&orderby=time&limit=20");
  if (httpGetStore(url, qStore, sizeof(qStore), 12000))
    nUsa = parseQuakes(qStore, usaQ, 20);
  lastQuake = millis();
}

bool stillPlot(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t *bitmap) {
  if (!stillDest || !bitmap) return 0;
  for (uint16_t j = 0; j < h; j++) {
    int yy = y + j;
    if (yy < 0 || yy >= stillH) continue;
    for (uint16_t i = 0; i < w; i++) {
      int xx = x + i;
      if (xx < 0 || xx >= stillW) continue;
      stillDest[yy * stillW + xx] = shade565(bitmap[j * w + i]);
    }
    if ((yy & 7) == 7) delay(1);
  }
  return 1;
}

bool buildStill(uint16_t **fb, int h, const uint8_t *jpg, unsigned len) {
  if (*fb) return true;
  *fb = (uint16_t *)ps_malloc((size_t)800 * h * 2);
  if (!*fb) *fb = (uint16_t *)malloc((size_t)800 * h * 2);
  if (!*fb) return false;
  uint8_t *ram = (uint8_t *)ps_malloc(len);
  if (!ram) ram = (uint8_t *)malloc(len);
  if (!ram) {
    free(*fb);
    *fb = nullptr;
    return false;
  }
  memcpy_P(ram, jpg, len);
  stillDest = *fb;
  stillW = 800;
  stillH = h;
  memset(stillDest, 0, (size_t)800 * h * 2);
  TJpgDec.setJpgScale(1);
  TJpgDec.setCallback(stillPlot);
  TJpgDec.setSwapBytes(false);
  int rc = TJpgDec.drawJpg(0, 0, ram, len);
  if (rc != 0) {
    memset(stillDest, 0, (size_t)800 * h * 2);
    TJpgDec.setSwapBytes(true);
    rc = TJpgDec.drawJpg(0, 0, ram, len);
    TJpgDec.setSwapBytes(false);
  }
  free(ram);
  stillDest = nullptr;
  TJpgDec.setCallback(jpgPlot);
  if (rc != 0) {
    free(*fb);
    *fb = nullptr;
    return false;
  }
  return true;
}

void blitStill(uint16_t *fb, int y0, int h) {
  if (!fb) return;
  for (int y = 0; y < h; y += 8) {
    int rows = 8;
    if (y + rows > h) rows = h - y;
    gfx->draw16bitRGBBitmap(0, y0 + y, fb + (size_t)y * 800, 800, rows);
  }
}

bool usaLocal(float lat, float lon, int *sx, int *sy) {
  float ix, iy;
  if (lat >= 51.0f && lat <= 71.5f && lon >= -170.0f && lon <= -129.0f) {
    ix = 16.0f + (lon + 170.0f) / 41.0f * 152.0f;
    iy = 16.0f + (71.5f - lat) / 20.5f * 112.0f;
  } else if (lat >= 18.7f && lat <= 22.4f && lon >= -160.3f && lon <= -154.7f) {
    ix = 16.0f + (lon + 160.3f) / 5.6f * 152.0f;
    iy = 156.0f + (22.4f - lat) / 3.7f * 108.0f;
  } else if (lat >= 24.2f && lat <= 49.6f && lon >= -125.0f && lon <= -66.5f) {
    ix = 188.0f + (lon + 125.0f) / 58.5f * 604.0f;
    iy = 8.0f + (49.6f - lat) / 25.4f * 264.0f;
  } else return false;
  int x = (int)ix;
  int y = (int)iy;
  if (x < 4 || x >= PW - 4 || y < 0 || y >= 280) return false;
  *sx = x;
  *sy = y;
  return true;
}

int worldX(float lon) { return (int)((lon + 180.0f) * (PW / 360.0f)); }
int worldY(float lat, int h) { return (int)((72.0f - lat) * ((float)h / 134.0f)); }

void dotOne(bool usa, int y0, int h, QuakeItem &q, int id) {
  if (q.lat == 0 && q.lon == 0) return;
  int x, y;
  bool on;
  if (usa) on = usaLocal(q.lat, q.lon, &x, &y);
  else {
    x = worldX(q.lon);
    y = worldY(q.lat, h);
    on = y >= 0 && y < h;
  }
  if (!on) return;
  y += y0;
  uint16_t mc = q.mag >= 4 ? COL_AMB : COL_HOT;
  gfx->fillCircle(x, y, q.mag >= 5 ? 10 : 7, mc);
  gfx->drawCircle(x, y, q.mag >= 5 ? 14 : 11, COL_TXT);
  if (nQDots < 32) {
    qDots[nQDots].x = x;
    qDots[nQDots].y = y;
    qDots[nQDots].i = id;
    nQDots++;
  }
}

void plotQuakeDots(bool usa, int y0, int h) {
  nQDots = 0;
  int hx, hy;
  bool on;
  if (usa) on = usaLocal(homeLat, homeLon, &hx, &hy);
  else {
    hx = worldX(homeLon);
    hy = worldY(homeLat, h);
    on = hy >= 0 && hy < h;
  }
  if (on) gfx->fillCircle(hx, y0 + hy, 5, shade565(RGB565(255, 70, 180)));
  if (usa) {
    for (int i = 0; i < nUsa; i++) dotOne(true, y0, h, usaQ[i], 200 + i);
  } else {
    for (int i = 0; i < nQuakes; i++) dotOne(false, y0, h, quakes[i], i);
    for (int i = 0; i < nWorld; i++) dotOne(false, y0, h, worldQ[i], 100 + i);
  }
}

int dotAt(int x, int y) {
  int best = -1;
  int bestD = 36 * 36;
  for (int i = 0; i < nQDots; i++) {
    int dx = x - qDots[i].x;
    int dy = y - qDots[i].y;
    int d = dx * dx + dy * dy;
    if (d < bestD) {
      bestD = d;
      best = qDots[i].i;
    }
  }
  return best;
}

int milesBetween(float lat, float lon) {
  const float d = 0.0174532925f;
  float p1 = homeLat * d, p2 = lat * d;
  float dp = (lat - homeLat) * d, dl = (lon - homeLon) * d;
  float a = sinf(dp / 2) * sinf(dp / 2) + cosf(p1) * cosf(p2) * sinf(dl / 2) * sinf(dl / 2);
  float km = 6371.0f * 2 * atan2f(sqrtf(a), sqrtf(1 - a));
  return (int)(km * 0.621371f + 0.5f);
}

const char *compassWord(float lat, float lon) {
  float d = 0.0174532925f;
  float y = sinf((lon - homeLon) * d) * cosf(lat * d);
  float x = cosf(homeLat * d) * sinf(lat * d) - sinf(homeLat * d) * cosf(lat * d) * cosf((lon - homeLon) * d);
  int deg = (int)(atan2f(y, x) * 57.2957795f);
  if (deg < 0) deg += 360;
  const char *w[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return w[((deg + 22) / 45) & 7];
}

void qFactLine(int x, int y, const char *k, const char *v) {
  gfx->setTextSize(2);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setCursor(x, y);
  gfx->print(k);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setCursor(x + 150, y);
  gfx->print(v);
}

void drawQuakes() {
  page = PG_QUAKES;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  centre("QUAKES", CX, 12);
  chip(200, 52, 140, 40, "USA", false);
  chip(360, 52, 170, 40, "WORLD", false);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setCursor(16, 100);
  gfx->print("2.5 and higher");
  if (!nQuakes) {
    if (!lastQuake) centre("waiting", CX, 240);
    return;
  }
  time_t now = time(nullptr);
  for (int i = 0; i < nQuakes; i++) {
    int y = 128 + i * 52;
    gfx->fillRoundRect(16, y, 768, 46, 8, COL_DIM);
    gfx->fillCircle(46, y + 23, 14, quakes[i].mag >= 4 ? COL_AMB : COL_HOT);
    char line[72];
    int age = (int)((now - quakes[i].when) / 60);
    if (age < 0) age = 0;
    snprintf(line, sizeof(line), "%.1f", quakes[i].mag);
    gfx->setTextSize(1);
    gfx->setTextColor(COL_BG, quakes[i].mag >= 4 ? COL_AMB : COL_HOT);
    centre(line, 46, y + 16);
    snprintf(line, sizeof(line), "%s    %d min", quakes[i].place, age);
    gfx->setTextSize(2);
    gfx->setTextColor(COL_TXT, COL_DIM);
    gfx->setCursor(72, y + 14);
    gfx->print(line);
  }
}

void drawQuakeUsa() {
  page = PG_QUSA;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  chip(160, 52, 120, 40, "LIST", false);
  chip(300, 52, 150, 40, "WORLD", false);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  centre("USA", 540, 58);
  if (!usaFb && !netBusy) {
    usaTried = true;
    buildStill(&usaFb, 280, USA_MAP_JPG, USA_MAP_JPG_LEN);
  }
  if (usaFb) blitStill(usaFb, 100, 280);
  else {
    gfx->setTextSize(2);
    gfx->setTextColor(COL_MID, COL_BG);
    centre(netBusy ? "map waiting" : "map did not open", CX, 240);
  }
  plotQuakeDots(true, 100, 280);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setCursor(16, 400);
  gfx->print("2.5 and higher    tap a quake");
}

void drawQuakeWorld() {
  page = PG_QWORLD;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  chip(160, 52, 120, 40, "LIST", false);
  chip(300, 52, 120, 40, "USA", false);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  centre("WORLD", 540, 58);
  if (!worldFb && !netBusy) {
    worldTried = true;
    buildStill(&worldFb, 200, WORLD_MAP_JPG, WORLD_MAP_JPG_LEN);
  }
  if (worldFb) blitStill(worldFb, 140, 200);
  else {
    gfx->setTextSize(2);
    gfx->setTextColor(COL_MID, COL_BG);
    centre(netBusy ? "map waiting" : "map did not open", CX, 240);
  }
  plotQuakeDots(false, 140, 200);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setCursor(16, 360);
  gfx->print("4.5 and higher    tap a quake");
}

void drawQuakeFact() {
  page = PG_QFACT;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  gfx->setTextSize(3);
  gfx->setTextColor(COL_HOT, COL_BG);
  centre("QUAKE", CX, 12);
  QuakeItem *qp = nullptr;
  if (qPick >= 200 && qPick - 200 < nUsa) qp = &usaQ[qPick - 200];
  else if (qPick >= 100 && qPick - 100 < nWorld) qp = &worldQ[qPick - 100];
  else if (qPick >= 0 && qPick < nQuakes) qp = &quakes[qPick];
  if (!qp) {
    centre("pick a quake", CX, 220);
    return;
  }
  QuakeItem &q = *qp;
  char line[72];
  gfx->setTextSize(5);
  gfx->setTextColor(q.mag >= 4 ? COL_AMB : COL_HOT, COL_BG);
  gfx->setCursor(16, 64);
  snprintf(line, sizeof(line), "M%.1f", q.mag);
  gfx->print(line);
  if (q.magType[0]) {
    gfx->setTextSize(2);
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->print("  ");
    gfx->print(q.magType);
  }
  gfx->setTextSize(2);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setCursor(16, 120);
  gfx->print(q.place);
  time_t now = time(nullptr);
  int age = q.when ? (int)((now - q.when) / 60) : -1;
  if (age < 0) strlcpy(line, "time waiting", sizeof(line));
  else snprintf(line, sizeof(line), "%d min ago", age);
  gfx->setCursor(16, 148);
  gfx->print(line);
  snprintf(line, sizeof(line), "%.2f  %.2f", q.lat, q.lon);
  qFactLine(16, 190, "WHERE", line);
  if (q.depth >= 0) {
    const char *deep = q.depth < 70 ? "shallow" : (q.depth < 300 ? "mid" : "deep");
    snprintf(line, sizeof(line), "%.0f km %s", q.depth, deep);
  } else strlcpy(line, "--", sizeof(line));
  qFactLine(420, 190, "DEPTH", line);
  int mi = milesBetween(q.lat, q.lon);
  snprintf(line, sizeof(line), "%d mi %s", mi, compassWord(q.lat, q.lon));
  qFactLine(16, 224, "FROM YOU", line);
  int mins = (int)((mi * 1.60934f) / 3.5f / 60.0f + 0.5f);
  if (mins < 1) strlcpy(line, "under 1 min", sizeof(line));
  else snprintf(line, sizeof(line), "%d min", mins);
  qFactLine(420, 224, "WAVE", line);
  if (q.felt >= 0) snprintf(line, sizeof(line), "%d reports", q.felt);
  else strlcpy(line, "--", sizeof(line));
  qFactLine(16, 258, "FELT", line);
  if (q.nst >= 0) snprintf(line, sizeof(line), "%d stations", q.nst);
  else strlcpy(line, "--", sizeof(line));
  qFactLine(420, 258, "STATIONS", line);
  qFactLine(16, 292, "STATUS", q.status[0] ? q.status : "--");
  qFactLine(420, 292, "ALERT", q.alert[0] ? q.alert : "--");
  gfx->setTextSize(2);
  gfx->setTextColor(q.tsunami ? COL_AMB : COL_MID, COL_BG);
  gfx->setCursor(16, 336);
  gfx->print(q.tsunami ? "TSUNAMI FLAG" : "no tsunami flag");
}

void drawScope() {
  page = PG_SCOPE;
  paintRadar();
  drawZoomBar();
  drawHomeMenu();
}

void drawBackHome() {
  chip(8, 8, 140, 36, "< BACK", false);
  chip(652, 8, 140, 36, "HOME", true);
}

void drawList() {
  bool again = (page == PG_LIST && listLive);
  page = PG_LIST;
  if (!again) {
    gfx->fillScreen(COL_BG);
    drawBackHome();
    gfx->setTextColor(COL_HOT, COL_BG);
    gfx->setTextSize(3);
    centre("TRAFFIC", CX, 16);
    listLive = true;
    listHead = false;
  }
  int nShow = passingCount();
  gfx->fillRect(0, 70, PW, 370, COL_BG);
  if (!nShow) {
    gfx->fillRect(0, 446, PW, 28, COL_BG);
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setTextSize(2);
    centre(nPlanes ? "none match" : "none in range", CX, 200);
    return;
  }
  if (!listHead) {
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setTextSize(2);
    char head[48];
    snprintf(head, sizeof(head), "%-8s %-5s %5s %4s %4s", "CALL", "TYPE", "ALT", "KT", "MPH");
    gfx->setCursor(40, 48);
    gfx->print(head);
    gfx->setTextColor(COL_MID, COL_BG);
    centre("next page", CX, 450);
    listHead = true;
  }
  if (listTop < 0 || listTop >= nShow) listTop = 0;
  int rows = min(12, nShow - listTop);
  for (int i = 0; i < rows; i++) {
    int idx = passingAt(listTop + i);
    if (idx < 0) break;
    int y = 76 + i * 32;
    Plane &p = planes[idx];
    char line[48];
    snprintf(line, sizeof(line), "%-8s %-5s %5d %3dk %3dm", p.call, p.type, p.alt, p.gs, ktMph(p.gs));
    gfx->setTextColor(planeColor(p.alt), COL_BG);
    gfx->setCursor(40, y);
    gfx->print(line);
  }
}

bool icaoMatch(const char *a, const char *b) {
  if (!a || !b || !a[0] || !b[0]) return false;
  if (!strcasecmp(a, b)) return true;
  if (a[0] == 'K' && !strcasecmp(a + 1, b)) return true;
  if (b[0] == 'K' && !strcasecmp(b + 1, a)) return true;
  int na = (int)strlen(a), nb = (int)strlen(b);
  if (na == 4 && nb == 3 && !strcasecmp(a + 1, b)) return true;
  if (nb == 4 && na == 3 && !strcasecmp(b + 1, a)) return true;
  return false;
}

const char *placeName(const char *icao, const char *city) {
  const char *tryId[2];
  int nTry = 0;
  if (icao && icao[0]) tryId[nTry++] = icao;
  if (city && city[0]) {
    int n = 0;
    while (city[n] && isalpha((unsigned char)city[n])) n++;
    if (n >= 3 && n <= 4 && !city[n] && (!icao || !icao[0] || strcasecmp(city, icao)))
      tryId[nTry++] = city;
  }
  for (int pass = 0; pass < nTry; pass++) {
    const char *id = tryId[pass];
    for (int i = 0; homeFields[i].icao; i++)
      if (icaoMatch(id, homeFields[i].icao)) return homeFields[i].city;
    static const struct {
      const char *id, *town;
    } extra[] = {{"KDTW", "Detroit"},    {"KERI", "Erie"},      {"KLAS", "Las Vegas"},
                 {"KPHX", "Phoenix"},    {"KIAH", "Houston"},   {"KHOU", "Houston"},
                 {"KMIA", "Miami"},      {"KBOS", "Boston"},    {"KBWI", "Baltimore"},
                 {"KDCA", "Washington"}, {"KIAD", "Washington"},{"KCLT", "Charlotte"},
                 {"KMSP", "Minneapolis"},{"KPDX", "Portland"},  {"PHNL", "Honolulu"},
                 {"EGLL", "London"},     {"EGKK", "London"},    {"EGSS", "London"},
                 {"LFPG", "Paris"},      {"EHAM", "Amsterdam"}, {"EDDF", "Frankfurt"},
                 {"EDDM", "Munich"},     {"LEMD", "Madrid"},    {"LIRF", "Rome"},
                 {"RJTT", "Tokyo"},      {"RJAA", "Tokyo"},     {"VHHH", "Hong Kong"},
                 {"OMDB", "Dubai"},      {"OTHH", "Doha"},      {"OOMS", "Muscat"},
                 {"VTBS", "Bangkok"},    {"VTBD", "Bangkok"},   {"WSSS", "Singapore"},
                 {"YSSY", "Sydney"},     {"YMML", "Melbourne"}, {"CYYZ", "Toronto"},
                 {"CYVR", "Vancouver"},  {"CYUL", "Montreal"},  {"MMMX", "Mexico City"},
                 {"KSLC", "Salt Lake"},  {"KSEA", "Seattle"},   {"KDEN", "Denver"},
                 {"KFAT", "Fresno"},     {"KLAX", "Los Angeles"},{"KSFO", "San Francisco"},
                 {"KORD", "Chicago"},    {"KMDW", "Chicago"},   {"KATL", "Atlanta"},
                 {"KJFK", "New York"},   {"KLGA", "New York"},  {"KEWR", "Newark"},
                 {"KDFW", "Dallas"},     {"KDAL", "Dallas"},    {"KPHL", "Philadelphia"},
                 {"KDTW", "Detroit"},    {"KMCO", "Orlando"},   {"KTPA", "Tampa"},
                 {"KFLL", "Fort Lauderdale"},{"KRSW", "Fort Myers"},{"KMSY", "New Orleans"},
                 {"KAUS", "Austin"},     {"KSAT", "San Antonio"},{"KSTL", "St Louis"},
                 {"KMCI", "Kansas City"},{"KIND", "Indianapolis"},{"KCMH", "Columbus"},
                 {"KCVG", "Cincinnati"}, {"KBNA", "Nashville"}, {"KMEM", "Memphis"},
                 {"KRDU", "Raleigh"},    {"KRIC", "Richmond"},  {"KCLE", "Cleveland"},
                 {"KPIT", "Pittsburgh"}, {"KBDL", "Hartford"},  {"KPVD", "Providence"},
                 {"KMKE", "Milwaukee"},  {"KDSM", "Des Moines"},{"KOMA", "Omaha"},
                 {"KABQ", "Albuquerque"},{"KTUS", "Tucson"},    {"KELP", "El Paso"},
                 {"KOKC", "Oklahoma City"},{"KTUL", "Tulsa"},   {"KLIT", "Little Rock"},
                 {"KBHM", "Birmingham"}, {"KSDF", "Louisville"},{"KBUF", "Buffalo"},
                 {"KROC", "Rochester"},  {"KSYR", "Syracuse"},  {"KALB", "Albany"},
                 {"KSMF", "Sacramento"}, {"KOAK", "Oakland"},   {"KSJC", "San Jose"},
                 {"KSAN", "San Diego"},  {"KBUR", "Burbank"},   {"KSNA", "Santa Ana"},
                 {"KLGB", "Long Beach"}, {"KONT", "Ontario"},   {"KPSP", "Palm Springs"},
                 {"KBFL", "Bakersfield"},{"KVIS", "Visalia"},   {"KMCE", "Merced"},
                 {"KMAE", "Madera"},     {"KPRB", "Paso Robles"},{"KSBP", "San Luis Obispo"},
                 {"KSMX", "Santa Maria"},{"KSBA", "Santa Barbara"},{"KOXR", "Oxnard"},
                 {"KCMA", "Camarillo"},  {"KWVI", "Watsonville"},{"KMRY", "Monterey"},
                 {"KSNS", "Salinas"},    {"KRDD", "Redding"},   {"KACV", "Eureka"},
                 {"KCEC", "Crescent City"},{"KMOD", "Modesto"}, {"KSCK", "Stockton"},
                 {"KCCR", "Concord"},    {"KSTS", "Santa Rosa"},{"KTVL", "South Lake Tahoe"},
                 {"KRNO", "Reno"},       {"KBJC", "Denver"},    {"KAPA", "Denver"},
                 {"KCOS", "Colorado Springs"},{"KBOI", "Boise"},{"KGEG", "Spokane"},
                 {"KPDX", "Portland"},   {"KEUG", "Eugene"},    {"KMFR", "Medford"},
                 {"PANC", "Anchorage"},  {"PAFA", "Fairbanks"}, {"PHNL", "Honolulu"},
                 {"PHOG", "Kahului"},    {"PHKO", "Kona"},      {"PHLI", "Lihue"},
                 {"TJSJ", "San Juan"},   {"TNCM", "St Maarten"},{"MWCR", "Grand Cayman"},
                 {"KABQ", "Albuquerque"},{"KBIS", "Bismarck"},  {"KFAR", "Fargo"},
                 {"KDLH", "Duluth"},     {"KGRB", "Green Bay"}, {"KMSN", "Madison"},
                 {"KGRR", "Grand Rapids"},{"KFWA", "Fort Wayne"},{"KDAY", "Dayton"},
                 {"KCAK", "Akron"},      {"KMDT", "Harrisburg"},{"KAVP", "Scranton"},
                 {"KORF", "Norfolk"},    {"KGSO", "Greensboro"},{"KCHS", "Charleston"},
                 {"KSAV", "Savannah"},   {"KJAX", "Jacksonville"},{"KPNS", "Pensacola"},
                 {"KMOB", "Mobile"},     {"KGPT", "Gulfport"},  {"KBTR", "Baton Rouge"},
                 {"KSHV", "Shreveport"}, {"KCRP", "Corpus Christi"},{"KMAF", "Midland"},
                 {"KAMA", "Amarillo"},   {"KLBB", "Lubbock"},   {"KICT", "Wichita"},
                 {"KSPS", "Wichita Falls"},{"KABI", "Abilene"}, {"KACT", "Waco"},
                 {"KTYS", "Knoxville"},  {"KCHA", "Chattanooga"},{"KTRI", "Tri Cities"},
                 {"KLEX", "Lexington"},  {"KCRW", "Charleston"},{"KHTS", "Huntington"},
                 {"KBWI", "Baltimore"},  {"KIAD", "Washington"},{"KDCA", "Washington"},
                 {"KBOS", "Boston"},     {"KMHT", "Manchester"},{"KBTV", "Burlington"},
                 {"KPWM", "Portland ME"},{"KBGR", "Bangor"},    {"KSYR", "Syracuse"},
                 {"HNL", "Honolulu"}, {"OGG", "Kahului"},    {"KOA", "Kona"},
                 {"LIH", "Lihue"},    {"ANC", "Anchorage"},  {"FAI", "Fairbanks"},
                 {"LHR", "London"},   {"LGW", "London"},     {"STN", "London"},
                 {"CDG", "Paris"},    {"AMS", "Amsterdam"},  {"FRA", "Frankfurt"},
                 {"MUC", "Munich"},   {"MAD", "Madrid"},     {"FCO", "Rome"},
                 {"HND", "Tokyo"},    {"NRT", "Tokyo"},      {"HKG", "Hong Kong"},
                 {"DXB", "Dubai"},    {"DOH", "Doha"},       {"MCT", "Muscat"},
                 {"BKK", "Bangkok"},  {"SIN", "Singapore"},  {"SYD", "Sydney"},
                 {"MEL", "Melbourne"},{"MEX", "Mexico City"},{"SJU", "San Juan"},
                 {"SXM", "St Maarten"},{"GCM", "Grand Cayman"},
                 {"KBZN", "Bozeman"}, {"KGPI", "Kalispell"}, {"KGTF", "Great Falls"},
                 {"KHLN", "Helena"}, {"KJAC", "Jackson Hole"}, {"KCPR", "Casper"},
                 {"KRAP", "Rapid City"}, {"KCOD", "Cody"}, {"KRKS", "Rock Springs"},
                 {"KGJT", "Grand Junction"}, {"KMTJ", "Montrose"}, {"KDRO", "Durango"},
                 {"KASE", "Aspen"}, {"KEGE", "Eagle"}, {"KHDN", "Hayden"},
                 {"KGUC", "Gunnison"}, {"KPUB", "Pueblo"}, {"KSAF", "Santa Fe"},
                 {"KROW", "Roswell"}, {"KSGU", "St George"}, {"KCDC", "Cedar City"},
                 {"KPVU", "Provo"}, {"KOGD", "Ogden"}, {"KTWF", "Twin Falls"},
                 {"KPIH", "Pocatello"}, {"KIDA", "Idaho Falls"}, {"KSUN", "Hailey"},
                 {"KEKO", "Elko"}, {"KRDM", "Redmond"}, {"KOTH", "North Bend"},
                 {"KLMT", "Klamath Falls"}, {"KPDT", "Pendleton"}, {"KPSC", "Pasco"},
                 {"KBLI", "Bellingham"}, {"KYKM", "Yakima"}, {"KPUW", "Pullman"},
                 {"KALW", "Walla Walla"}, {"KEAT", "Wenatchee"}, {"KAPC", "Napa"},
                 {"KCIC", "Chico"}, {"KWJF", "Lancaster"}, {"KPMD", "Palmdale"},
                 {"KSBD", "San Bernardino"}, {"KRAL", "Riverside"}, {"KTRM", "Thermal"},
                 {"KIPL", "Imperial"}, {"KNYL", "Yuma"}, {"KFLG", "Flagstaff"},
                 {"KPRC", "Prescott"}, {"KGCN", "Grand Canyon"}, {"KIFP", "Bullhead"},
                 {"KIWA", "Mesa"}, {"KSDL", "Scottsdale"}, {"KCLL", "College Station"},
                 {"KGRK", "Killeen"}, {"KSJT", "San Angelo"}, {"KGGG", "Longview"},
                 {"KTYR", "Tyler"}, {"KTXK", "Texarkana"}, {"KLRD", "Laredo"},
                 {"KBRO", "Brownsville"}, {"KHRL", "Harlingen"}, {"KMFE", "McAllen"},
                 {"KLAW", "Lawton"}, {"KJLN", "Joplin"}, {"KSGF", "Springfield MO"},
                 {"KCOU", "Columbia MO"}, {"KXNA", "Bentonville"}, {"KFSM", "Fort Smith"},
                 {"KMLU", "Monroe"}, {"KAEX", "Alexandria"}, {"KLFT", "Lafayette"},
                 {"KMGM", "Montgomery"}, {"KDHN", "Dothan"}, {"KTCL", "Tuscaloosa"},
                 {"KVPS", "Destin"}, {"KECP", "Panama City"}, {"KTLH", "Tallahassee"},
                 {"KDAB", "Daytona Beach"}, {"KSFB", "Sanford"}, {"KMLB", "Melbourne FL"},
                 {"KSRQ", "Sarasota"}, {"KPGD", "Punta Gorda"}, {"KPIE", "St Pete"},
                 {"KGNV", "Gainesville"}, {"KEYW", "Key West"}, {"KAGS", "Augusta"},
                 {"KCSG", "Columbus GA"}, {"KABY", "Albany GA"}, {"KVLD", "Valdosta"},
                 {"KMYR", "Myrtle Beach"}, {"KCAE", "Columbia SC"}, {"KGSP", "Greenville"},
                 {"KAVL", "Asheville"}, {"KFAY", "Fayetteville"}, {"KILM", "Wilmington"},
                 {"KISO", "Kinston"}, {"KROA", "Roanoke"}, {"KCHO", "Charlottesville"},
                 {"KLYH", "Lynchburg"}, {"KPHF", "Newport News"}, {"KHPN", "White Plains"},
                 {"KISP", "Islip"}, {"KSWF", "Newburgh"}, {"KABE", "Allentown"},
                 {"KACY", "Atlantic City"}, {"KELM", "Elmira"}, {"KITH", "Ithaca"},
                 {"KBGM", "Binghamton"}, {"KYNG", "Youngstown"}, {"KTOL", "Toledo"},
                 {"KEVV", "Evansville"}, {"KPAH", "Paducah"}, {"KSBN", "South Bend"},
                 {"KLAN", "Lansing"}, {"KAZO", "Kalamazoo"}, {"KMBS", "Saginaw"},
                 {"KTVC", "Traverse City"}, {"KPLN", "Pellston"}, {"KATW", "Appleton"},
                 {"KCWA", "Wausau"}, {"KLSE", "La Crosse"}, {"KRST", "Rochester MN"},
                 {"KSTC", "St Cloud"}, {"KBRD", "Brainerd"}, {"KGFK", "Grand Forks"},
                 {"KMOT", "Minot"}, {"KISN", "Williston"}, {"KSUX", "Sioux City"},
                 {"KGRI", "Grand Island"}, {"KLNK", "Lincoln"}, {"KCID", "Cedar Rapids"},
                 {"KDBQ", "Dubuque"}, {"KMLI", "Moline"}, {"KBMI", "Bloomington"},
                 {"KPIA", "Peoria"}, {"KCMI", "Champaign"}, {"KSPI", "Springfield IL"},
                 {"KALO", "Waterloo"}, {"KACK", "Nantucket"}, {"KMVY", "Vineyard"},
                 {"KHYA", "Hyannis"}, {"PHTO", "Hilo"}, {"ITO", "Hilo"},
                 {"PAJN", "Juneau"}, {"JNU", "Juneau"}, {"PASI", "Sitka"},
                 {"SIT", "Sitka"}, {"PABE", "Bethel"}, {"BET", "Bethel"},
                 {"MMUN", "Cancun"}, {"CUN", "Cancun"}, {"MYNN", "Nassau"},
                 {"NAS", "Nassau"}, {"MKJS", "Montego Bay"}, {"MBJ", "Montego Bay"},
                 {"TNCA", "Aruba"}, {"AUA", "Aruba"}, {"MROC", "San Jose"},
                 {"SJO", "San Jose"}, {"MPTO", "Panama"}, {"PTY", "Panama"},
                 {"MMSD", "Los Cabos"}, {"SJD", "Los Cabos"}, {"MMPR", "Vallarta"},
                 {"PVR", "Vallarta"}, {"MMGL", "Guadalajara"}, {"GDL", "Guadalajara"},
                 {"CYYC", "Calgary"}, {"CYOW", "Ottawa"}, {"CYHZ", "Halifax"},
                 {"CYWG", "Winnipeg"}, {"CYEG", "Edmonton"},
                 {"KVNY", "Van Nuys"}, {"KAFW", "Fort Worth"}, {"KTMB", "Tamiami"},
                 {"KPDK", "DeKalb"}, {"KPTK", "Pontiac"}, {"KGVL", "Gainesville"},
                 {"KGKT", "Gatlinburg"}, {"KBRY", "Bardstown"}, {"KJKA", "Gulf Shores"},
                 {"GUF", "Gulf Shores"}, {"KMKY", "Marco Island"}, {"MRK", "Marco Island"},
                 {"KDJT", "West Palm"}, {"DJT", "West Palm"}, {"SKTL", "Tolu"},
                 {"TLU", "Tolu"},
                 {"KHKY", "Hickory"}, {"KFMY", "Fort Myers"}, {"KORL", "Orlando Exec"},
                 {"MMTO", "Toluca"}, {"TLC", "Toluca"}, {"KUES", "Waukesha"},
                 {"NHX", "Barin"}, {"KTEB", "Teterboro"}, {"KCDW", "Caldwell"},
                 {"KMPO", "Pocono"}, {"KAUG", "Augusta"}, {"RKSI", "Seoul"},
                 {"ICN", "Seoul"}, {"KSUS", "Chesterfield"}, {"KHEF", "Manassas"},
                 {"MNZ", "Manassas"}, {"KNEW", "Lakefront"}, {"KABR", "Aberdeen"},
                 {"KVGT", "N Las Vegas"}, {"KINT", "Winston-Salem"}, {"KPWK", "Wheeling"},
                 {"KONO", "Ontario OR"}, {"KMQS", "Coatesville"}, {"CTH", "Coatesville"},
                 {"KFRG", "Farmingdale"}, {"KBED", "Bedford"}, {"KBDR", "Bridgeport"},
                 {"KHVN", "New Haven"}, {"KGON", "Groton"}, {"KDXR", "Danbury"},
                 {"KHFD", "Brainard"}, {"KEWB", "New Bedford"}, {"KBID", "Block Island"},
                 {"KWST", "Westerly"}, {"KOWD", "Norwood"}, {"KBVY", "Beverly"},
                 {"KLWM", "Lawrence"}, {"KLEB", "Lebanon"}, {"KPSM", "Portsmouth"},
                 {"KBHB", "Bar Harbor"}, {"KPQI", "Presque Isle"}, {"KTTN", "Trenton"},
                 {"KILG", "Wilmington DE"}, {"KSBY", "Salisbury"}, {"KEWN", "New Bern"},
                 {"KOAJ", "Jacksonville NC"}, {"KECG", "Elizabeth City"}, {"KJQF", "Concord NC"},
                 {"KMCN", "Macon"}, {"KAHN", "Athens"}, {"KFTY", "Fulton Co"},
                 {"KAPF", "Naples"}, {"KSPG", "St Pete"}, {"KFXE", "Ft Laud Exec"},
                 {"KOPF", "Opa Locka"}, {"KVQQ", "Cecil"}, {"KSGJ", "St Augustine"},
                 {"KVRB", "Vero Beach"}, {"KISM", "Kissimmee"}, {"KBFM", "Mobile"},
                 {"KAUO", "Auburn"}, {"KHUM", "Houma"}, {"KPIB", "Hattiesburg"},
                 {"KMEI", "Meridian"}, {"KGTR", "Columbus MS"}, {"KPQL", "Pascagoula"},
                 {"KDTN", "Shreveport"}, {"KFNT", "Flint"}, {"KYIP", "Willow Run"},
                 {"KARB", "Ann Arbor"}, {"KMKG", "Muskegon"}, {"KRHI", "Rhinelander"},
                 {"KLBF", "North Platte"}, {"KOFK", "Norfolk NE"}, {"KBFF", "Scottsbluff"},
                 {"KSTJ", "St Joseph"}, {"KMWA", "Marion"}, {"KCPS", "Cahokia"},
                 {"KOWB", "Owensboro"}, {"KBWG", "Bowling Green"}, {"KMQY", "Smyrna"},
                 {"KRWI", "Rocky Mount"}, {"KPNE", "Philly NE"}, {"KRDG", "Reading"},
                 {"KLNS", "Lancaster PA"}, {"KIPT", "Williamsport"}, {"KRME", "Rome"},
                 {"KPOU", "Poughkeepsie"}, {"KMGJ", "Montgomery NY"}, {"KOXC", "Oxford"},
                 {"KCON", "Concord NH"}, {"KRUT", "Rutland"}, {"KMPV", "Montpelier"},
                 {"KRKD", "Rockland"},
                 {nullptr, nullptr}};
    for (int i = 0; extra[i].id; i++)
      if (icaoMatch(id, extra[i].id)) return extra[i].town;
  }
  if (city && city[0] && (!icao || !icaoMatch(city, icao)) && strlen(city) > 3) return city;
  return "";
}

void drawDetail() {
  page = PG_DETAIL;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  if (selected < 0 || selected >= nPlanes) {
    gfx->setTextColor(COL_HOT, COL_BG);
    gfx->setTextSize(2);
    centre("no aircraft", CX, 200);
    return;
  }
  Plane &p = planes[selected];
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(4);
  centre(p.call, CX, 52);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setTextSize(2);
  char line[64];
  snprintf(line, sizeof(line), "%s  %s  %s", p.mfr[0] ? p.mfr : "", p.typeName[0] ? p.typeName : (p.type[0] ? p.type : "----"),
           p.reg[0] ? p.reg : p.hex);
  centre(line, CX, 108);
  if (p.airline[0]) {
    gfx->setTextColor(COL_MID, COL_BG);
    centre(p.airline, CX, 138);
  }
  gfx->setTextColor(COL_CYN, COL_BG);
  const char *fromTown = placeName(p.orig, p.origCity);
  if (!fromTown[0]) fromTown = p.origCity[0] ? p.origCity : "----";
  const char *toTown = placeName(p.dest, p.destCity);
  if (!toTown[0]) toTown = p.destCity[0] ? p.destCity : "----";
  snprintf(line, sizeof(line), "departed from  %s", fromTown);
  centre(line, CX, 176);
  gfx->setTextColor(COL_TXT, COL_BG);
  snprintf(line, sizeof(line), "landing in  %s", toTown);
  centre(line, CX, 206);
  if (p.timesOk && p.dep[0]) {
    snprintf(line, sizeof(line), "OFF %s   LAND %s", p.dep, p.arr[0] ? p.arr : "----");
    centre(line, CX, 238);
    if (p.durMin > 0) {
      snprintf(line, sizeof(line), "DURATION  %dh %02dm", p.durMin / 60, p.durMin % 60);
      centre(line, CX, 268);
    }
  } else if (p.routeOk)
    centre("OFF ----   LAND enroute", CX, 238);
  else
    centre("OFF ----   LAND ----", CX, 238);
  snprintf(line, sizeof(line), "ALT %d    GS %d kt  %d mph  %03d", p.alt, p.gs, ktMph(p.gs), p.hdg);
  centre(line, CX, 300);
  snprintf(line, sizeof(line), "MAX %dkt %dmph   SQ %04d", p.maxGs ? p.maxGs : p.gs,
           ktMph(p.maxGs ? p.maxGs : p.gs), p.squawk);
  centre(line, CX, 330);
  if (p.engines[0]) {
    gfx->setTextColor(COL_MID, COL_BG);
    centre(p.engines, CX, 362);
  }
  if (p.seats || p.cruise) {
    snprintf(line, sizeof(line), "%d seats   cruise %dkt %dmph   FL%d", p.seats, p.cruise,
             ktMph(p.cruise), p.fl);
    gfx->setTextColor(COL_MID, COL_BG);
    centre(line, CX, 392);
  }
  if (p.owner[0]) {
    snprintf(line, sizeof(line), "owner  %s", p.owner);
    centre(line, CX, 422);
  }
}

void drawSoon(int pg, const char *title, const char *msg) {
  page = pg;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  chip(652, 8, 140, 36, "HOME", true);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  centre(title, CX, 140);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setTextSize(2);
  centre(msg, CX, 220);
}

void drawWeather() {
  page = PG_WX;
  if (mapOk && mapFb)
    gfx->draw16bitRGBBitmap(0, 0, mapFb, PW, MAP_H);
  else
    gfx->fillRect(0, 0, PW, MAP_H, RGB565(18, 28, 40));
  compassPill(CX, 16, "N");
  compassPill(CX, MAP_H - 28, "S");
  compassPill(24, CY - 8, "W");
  compassPill(PW - 24, CY - 8, "E");
  drawBackHome();
  chip(652, 8, 140, 36, "HOME", true);
  char line[56];
  gfx->fillRect(160, 8, 320, 28, COL_BLK);
  gfx->setTextColor(COL_HOT, COL_BLK);
  gfx->setTextSize(2);
  if (wxOk) {
    if (unitsF)
      snprintf(line, sizeof(line), "%s  %dF  %s", homeIcao, wxT, wxWord(wxCode));
    else
      snprintf(line, sizeof(line), "%s  %dC  %s", homeIcao, (int)((wxT - 32) * 5 / 9), wxWord(wxCode));
  } else
    snprintf(line, sizeof(line), "%s  waiting for live weather", homeIcao);
  gfx->setCursor(170, 12);
  gfx->print(line);
  gfx->fillRect(0, MENU_Y, PW, PH - MENU_Y, COL_BG);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setTextSize(2);
  snprintf(line, sizeof(line), "wind %d deg  %d kt  %d mph  hum %d%%", wxDir, wxKt, ktMph(wxKt), wxRh);
  gfx->setCursor(16, MENU_Y + 10);
  gfx->print(line);
  snprintf(line, sizeof(line), "air quality %d  %s", wxAqi, aqiWord(wxAqi));
  gfx->setCursor(16, MENU_Y + 40);
  gfx->print(line);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setTextSize(1);
  gfx->setCursor(16, MENU_Y + 68);
  gfx->print(metarRaw[0] ? metarRaw : "no weather yet");
}

void drawField() {
  bool again = (page == PG_FIELD && fieldLive);
  page = PG_FIELD;
  int known = findHomeField(homeIcao);
  int ord[MAX_PLANES];
  sortField(ord, nPlanes);
  int nShow = keepPassing(ord, nPlanes);
  char nearNow[56];
  if (nShow) {
    Plane &n = planes[ord[0]];
    snprintf(nearNow, sizeof(nearNow), "%s|%.1f|%d", n.call, distNm(n), n.alt);
  } else {
    snprintf(nearNow, sizeof(nearNow), "%s", nPlanes ? "none match" : "none in range");
  }
  if (!again) {
    gfx->fillScreen(COL_FIELD);
    drawBackHome();
    chip(652, 8, 140, 36, "HOME", true);
    gfx->setTextColor(COL_AMB, COL_FIELD);
    gfx->setTextSize(3);
    centre("FIELD", CX, 12);
    gfx->fillRoundRect(16, 56, 370, 90, 6, COL_DIM);
    gfx->setTextColor(COL_YEL, COL_DIM);
    gfx->setTextSize(4);
    gfx->setCursor(28, 68);
    gfx->print(homeIcao);
    gfx->setTextColor(COL_TXT, COL_DIM);
    gfx->setTextSize(2);
    gfx->setCursor(28, 116);
    gfx->print(known >= 0 ? homeFields[known].city : "home field");
    gfx->fillRoundRect(404, 56, 380, 90, 6, COL_DIM);
    gfx->setTextColor(COL_AMB, COL_DIM);
    gfx->setTextSize(2);
    gfx->setCursor(420, 64);
    gfx->print("NEAREST");
    char freq[48];
    snprintf(freq, sizeof(freq), "TWR %s   ATIS %s",
             known >= 0 ? homeFields[known].twr : "--",
             known >= 0 ? homeFields[known].atis : "--");
    gfx->setTextColor(COL_CYN, COL_FIELD);
    gfx->setTextSize(2);
    centre(freq, CX, 160);
    fieldLive = true;
    fieldHead = false;
    fieldNext = false;
    fieldNearShown[0] = 0;
  }
  if (strcmp(nearNow, fieldNearShown)) {
    gfx->fillRect(412, 88, 364, 50, COL_DIM);
    if (nShow) {
      Plane &n = planes[ord[0]];
      gfx->setTextColor(COL_HOT, COL_DIM);
      gfx->setTextSize(2);
      gfx->setCursor(420, 92);
      gfx->print(n.call);
      char line[40];
      snprintf(line, sizeof(line), "%.1fNM  %d", distNm(n), n.alt);
      gfx->setTextColor(COL_TXT, COL_DIM);
      gfx->setCursor(420, 120);
      gfx->print(line);
    } else {
      gfx->setTextColor(COL_MID, COL_DIM);
      gfx->setTextSize(2);
      gfx->setCursor(420, 100);
      gfx->print(nPlanes ? "none match" : "none in range");
    }
    strlcpy(fieldNearShown, nearNow, sizeof(fieldNearShown));
  }
  gfx->fillRect(0, 196, PW, 244, COL_FIELD);
  if (!nShow) {
    if (fieldNext) {
      gfx->fillRect(0, 446, PW, 28, COL_FIELD);
      fieldNext = false;
    }
    gfx->setTextColor(COL_MID, COL_FIELD);
    gfx->setTextSize(2);
    centre(nPlanes ? "none match" : "none in range", CX, 280);
    return;
  }
  if (!fieldHead) {
    gfx->setTextColor(COL_MID, COL_FIELD);
    gfx->setTextSize(2);
    char head[56];
    snprintf(head, sizeof(head), "%-8s %-5s %5s  %6s  %3s", "CALL", "TYPE", "ALT", "NM", "BRG");
    gfx->setCursor(24, 178);
    gfx->print(head);
    fieldHead = true;
  }
  if (fieldTop < 0 || fieldTop >= nShow) fieldTop = 0;
  int rows = min(7, nShow - fieldTop);
  for (int i = 0; i < rows; i++) {
    Plane &p = planes[ord[fieldTop + i]];
    int y = 196 + i * 32;
    uint16_t bg = (i % 2) ? COL_ROW1 : COL_ROW0;
    gfx->fillRect(0, y, PW, 32, bg);
    gfx->setTextColor(COL_TXT, bg);
    gfx->setTextSize(2);
    char line[56];
    snprintf(line, sizeof(line), "%-8s %-5s %5d  %4.1fNM  %03d", p.call, p.type, p.alt, distNm(p),
             bearingTo(p));
    gfx->setCursor(24, y + 6);
    gfx->print(line);
  }
  if (nShow > 7) {
    if (!fieldNext) {
      gfx->setTextColor(COL_MID, COL_FIELD);
      gfx->setTextSize(2);
      centre("next page", CX, 450);
      fieldNext = true;
    }
  } else if (fieldNext) {
    gfx->fillRect(0, 446, PW, 28, COL_FIELD);
    fieldNext = false;
  }
}

void drawSkyTile(int x, int y, int w, int h, const char *a, const char *b) {
  gfx->fillRoundRect(x, y, w, h, 8, COL_DIM);
  gfx->setTextColor(COL_HOT, COL_DIM);
  gfx->setTextSize(3);
  if (b && b[0]) {
    centre(a, x + w / 2, y + 48);
    centre(b, x + w / 2, y + 92);
  } else {
    centre(a, x + w / 2, y + 70);
  }
}

void drawSky() {
  page = PG_SKY;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  chip(652, 8, 140, 36, "HOME", true);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  centre("SKY", CX, 12);
  drawSkyTile(20, 72, 370, 176, "SKY/CLOCK", "");
  drawSkyTile(410, 72, 370, 176, "TODAY'S", "LAUNCHES");
  drawSkyTile(20, 270, 370, 176, "NIGHT SKY", "");
  drawSkyTile(410, 270, 370, 176, "ISS", "");
}

bool hhmmOk(const char *s) {
  return s && s[0] >= '0' && s[0] <= '2' && s[1] >= '0' && s[1] <= '9' && s[2] == ':' &&
         s[3] >= '0' && s[3] <= '5' && s[4] >= '0' && s[4] <= '9';
}

int hhmmMin(const char *s) {
  return (s[0] - '0') * 600 + (s[1] - '0') * 60 + (s[3] - '0') * 10 + (s[4] - '0');
}

bool clockIsNight(const struct tm &ti) {
  if (sunUp[0] >= '0' && sunUp[2] == ':' && sunDn[0] >= '0' && sunDn[2] == ':') {
    int nowM = ti.tm_hour * 60 + ti.tm_min;
    int up = hhmmMin(sunUp);
    int dn = hhmmMin(sunDn);
    if (up < dn) return nowM < up || nowM >= dn;
  }
  return ti.tm_hour >= 18 || ti.tm_hour < 6;
}

void drawMoon(int cx, int cy) {
  gfx->fillCircle(cx, cy, 16, COL_YEL);
  gfx->fillCircle(cx + 7, cy - 3, 13, COL_BG);
}

bool moonVisible() {
  int pct = moonIllum();
  if (pct < 0 || pct <= 5) return false;
  for (int i = 0; i < nSkyVis; i++)
    if (!strcmp(skyVis[i].name, "Moon")) return true;
  return nSkyVis == 0;
}

void drawWxIcon(int cx, int cy, int code, bool night) {
  const char *w = wxWord(code);
  bool moon = night && moonVisible() && !strcmp(w, "clear");
  if (!strcmp(w, "thunder")) {
    gfx->fillCircle(cx - 10, cy - 4, 16, COL_GRY);
    gfx->fillCircle(cx + 12, cy - 2, 14, COL_GRY);
    gfx->fillCircle(cx + 2, cy + 4, 14, COL_MID);
    gfx->fillTriangle(cx - 4, cy + 2, cx + 10, cy + 2, cx - 2, cy + 22, COL_YEL);
    gfx->fillTriangle(cx + 2, cy + 12, cx + 14, cy + 12, cx + 4, cy + 32, COL_YEL);
  } else if (!strcmp(w, "rain") || !strcmp(w, "snow")) {
    gfx->fillCircle(cx - 12, cy - 6, 14, COL_GRY);
    gfx->fillCircle(cx + 10, cy - 4, 16, COL_MID);
    gfx->fillCircle(cx, cy, 14, COL_GRY);
    uint16_t drop = !strcmp(w, "snow") ? COL_WHT : COL_CYN;
    for (int i = -16; i <= 16; i += 8)
      gfx->fillCircle(cx + i, cy + 20, 3, drop);
  } else if (!strcmp(w, "cloudy") || !strcmp(w, "fog")) {
    gfx->fillCircle(cx - 14, cy, 16, COL_GRY);
    gfx->fillCircle(cx + 4, cy - 6, 18, COL_MID);
    gfx->fillCircle(cx + 16, cy + 2, 14, COL_GRY);
  } else if (!strcmp(w, "windy")) {
    gfx->drawLine(cx - 22, cy - 8, cx + 22, cy - 8, COL_CYN);
    gfx->drawLine(cx - 18, cy, cx + 26, cy, COL_CYN);
    gfx->drawLine(cx - 22, cy + 8, cx + 18, cy + 8, COL_CYN);
    gfx->drawCircle(cx + 24, cy - 14, 8, COL_CYN);
    gfx->drawCircle(cx + 28, cy + 14, 7, COL_CYN);
  } else if (!strcmp(w, "partly cloudy")) {
    if (night && moonVisible())
      drawMoon(cx - 10, cy - 6);
    else if (!night)
      gfx->fillCircle(cx - 10, cy - 6, 16, COL_YEL);
    gfx->fillCircle(cx + 8, cy + 4, 16, COL_GRY);
    gfx->fillCircle(cx + 20, cy + 8, 12, COL_MID);
  } else if (night) {
    if (moon) drawMoon(cx, cy);
  } else {
    gfx->fillCircle(cx, cy, 16, COL_YEL);
    for (int a = 0; a < 8; a++) {
      float r = a * 0.785398f;
      int x0 = cx + (int)(sinf(r) * 22);
      int y0 = cy - (int)(cosf(r) * 22);
      int x1 = cx + (int)(sinf(r) * 30);
      int y1 = cy - (int)(cosf(r) * 30);
      gfx->drawLine(x0, y0, x1, y1, COL_YEL);
    }
  }
}

void drawClock() {
  page = PG_CLOCK;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  chip(652, 8, 140, 36, "HOME", true);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  centre("CLOCK", CX, 12);
  time_t now = 0;
  struct tm ti;
  memset(&ti, 0, sizeof(ti));
  bool clockLive = liveClock(&now);
  char line[48];
  if (!clockLive)
    strlcpy(line, "--:--", sizeof(line));
  else {
    localtime_r(&now, &ti);
    fillSunTimes(now);
    int hr = ti.tm_hour > 12 ? ti.tm_hour - 12 : (ti.tm_hour ? ti.tm_hour : 12);
    snprintf(line, sizeof(line), "%d:%02d %s", hr, ti.tm_min, ti.tm_hour >= 12 ? "PM" : "AM");
  }
  gfx->setTextColor(COL_YEL, COL_BG);
  gfx->setTextSize(4);
  centre(line, CX, 80);
  strlcpy(clockFace, line, sizeof(clockFace));
  gfx->fillRoundRect(40, 160, 340, 80, 6, COL_DIM);
  gfx->fillRoundRect(420, 160, 340, 80, 6, COL_DIM);
  gfx->setTextColor(COL_MID, COL_DIM);
  gfx->setTextSize(2);
  centre("SUN UP", 210, 172);
  centre("SUN DOWN", 590, 172);
  gfx->setTextColor(COL_YEL, COL_DIM);
  gfx->setTextSize(3);
  centre(sunUp, 210, 204);
  centre(sunDn, 590, 204);
  bool night = clockLive && clockIsNight(ti);
  drawWxIcon(90, 278, wxCode, night);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(2);
  centre(clockWxWord(wxCode, night), CX, 250);
  if (unitsF)
    snprintf(line, sizeof(line), "%dF", wxT);
  else
    snprintf(line, sizeof(line), "%dC", (int)((wxT - 32) * 5 / 9));
  gfx->setTextColor(COL_YEL, COL_BG);
  gfx->setTextSize(4);
  gfx->setCursor(620, 248);
  gfx->print(line);
  snprintf(line, sizeof(line), "high %d  low %d   %s", wxHi, wxLo, wxPop >= 40 ? "umbrella" : "dry");
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setTextSize(2);
  centre(line, CX, 318);
  snprintf(line, sizeof(line), "AIR %dF  feels %d  hum %d%%", wxT, wxFeel, wxRh);
  centre(line, CX, 354);
  snprintf(line, sizeof(line), "wind %d deg  %d kt  %d mph", wxDir, wxKt, ktMph(wxKt));
  gfx->setTextColor(COL_MID, COL_BG);
  centre(line, CX, 390);
  clockStampNow(clockStamp, sizeof(clockStamp));
}

void paintClockTime() {
  if (page != PG_CLOCK) return;
  time_t now = 0;
  char line[48];
  if (!liveClock(&now))
    strlcpy(line, "--:--", sizeof(line));
  else {
    struct tm ti;
    localtime_r(&now, &ti);
    int hr = ti.tm_hour > 12 ? ti.tm_hour - 12 : (ti.tm_hour ? ti.tm_hour : 12);
    snprintf(line, sizeof(line), "%d:%02d %s", hr, ti.tm_min, ti.tm_hour >= 12 ? "PM" : "AM");
  }
  if (!strcmp(line, clockFace)) return;
  strlcpy(clockFace, line, sizeof(clockFace));
  gfx->fillRect(180, 76, 440, 44, COL_BG);
  gfx->setTextColor(COL_YEL, COL_BG);
  gfx->setTextSize(4);
  centre(line, CX, 80);
}

void drawUsaCard(int y, const Launch &L) {
  gfx->fillRoundRect(16, y, PW - 32, 80, 6, COL_DIM);
  gfx->setTextColor(COL_YEL, COL_DIM);
  gfx->setTextSize(2);
  char line[56];
  snprintf(line, sizeof(line), "WHEN   %s", L.day);
  gfx->setCursor(28, y + 8);
  gfx->print(line);
  gfx->setTextColor(COL_HOT, COL_DIM);
  snprintf(line, sizeof(line), "WHERE  %s", L.pad[0] ? L.pad : "----");
  gfx->setCursor(28, y + 34);
  gfx->print(line);
  gfx->setTextColor(COL_TXT, COL_DIM);
  snprintf(line, sizeof(line), "TIME   %s    %s", L.when, L.agency);
  gfx->setCursor(28, y + 58);
  gfx->print(line);
}

void drawLaunch() {
  page = PG_LAUNCH;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  chip(652, 8, 140, 36, "HOME", true);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  centre("LAUNCHES", CX, 12);
  if (!wifiLinked() || !launchOk) {
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setTextSize(2);
    centre(liveClock(nullptr) ? "waiting for live launches" : "waiting for live clock", CX, 220);
    return;
  }
  if (!nUsaNext) {
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setTextSize(2);
    centre("no upcoming in the live list", CX, 220);
    return;
  }
  int y = 56;
  for (int i = 0; i < nUsaNext && i < 4; i++) {
    drawUsaCard(y, usaNext[i]);
    y += 86;
  }
}

void drawNight() {
  page = PG_NIGHT;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  chip(652, 8, 140, 36, "HOME", true);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  centre("NIGHT SKY", CX, 12);
  if (!lastAstro || millis() - lastAstro > 3600000UL) computeAstro();
  int moon = moonIllum();
  if (moon >= 0) {
    char ml[28];
    if (moon >= 95) snprintf(ml, sizeof(ml), "moon full  %d%%", moon);
    else if (moon <= 5) snprintf(ml, sizeof(ml), "moon new  %d%%", moon);
    else snprintf(ml, sizeof(ml), "moon  %d%%", moon);
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setTextSize(2);
    centre(ml, CX, 52);
  }
  {
    char sky[36];
    snprintf(sky, sizeof(sky), "sky  %s", wxOk ? wxWord(wxCode) : "waiting");
    gfx->setTextColor(COL_TXT, COL_BG);
    gfx->setTextSize(2);
    centre(sky, CX, moon >= 0 ? 76 : 52);
  }
  if (!nSkyVis) {
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setTextSize(2);
    centre(liveClock(nullptr) ? "none up tonight" : "waiting for live clock", CX, 220);
    return;
  }
  int nPlanet = 0, nOther = 0;
  for (int i = 0; i < nSkyVis; i++) {
    if (!strcmp(skyVis[i].note, "planet")) nPlanet++;
    else nOther++;
  }
  int show[6];
  int nShow = 0;
  int seenP = 0;
  for (int i = 0; i < nSkyVis && nShow < 6; i++) {
    bool planet = !strcmp(skyVis[i].note, "planet");
    if (nightPage == 0) {
      if (planet) show[nShow++] = i;
    } else if (planet) {
      seenP++;
      if (seenP > 6) show[nShow++] = i;
    } else
      show[nShow++] = i;
  }
  if (nOther || nPlanet > 6) chip(500, 44, 148, 36, nightPage ? "PAGE 1" : "PAGE 2", true);
  int y = moon >= 0 ? 104 : 80;
  for (int k = 0; k < nShow && y < 440; k++) {
    int i = show[k];
    uint16_t row = (k % 2) ? COL_ROW1 : COL_ROW0;
    gfx->fillRect(0, y, PW, 56, row);
    gfx->setTextColor(COL_YEL, row);
    gfx->setTextSize(2);
    gfx->setCursor(24, y + 8);
    gfx->print(skyVis[i].name);
    gfx->setTextColor(COL_CYN, row);
    gfx->setCursor(220, y + 8);
    gfx->print(skyVis[i].look);
    gfx->setTextColor(COL_TXT, row);
    char line[40];
    snprintf(line, sizeof(line), "%s  %ddeg", skyVis[i].note, skyVis[i].el);
    gfx->setCursor(300, y + 8);
    gfx->print(line);
    gfx->setTextColor(COL_MID, row);
    gfx->setCursor(24, y + 32);
    gfx->print(skyVis[i].hours);
    y += 56;
  }
}

int issMapX(float lon) { return (int)((lon + 180.0f) * (PW / 360.0f)); }
int issMapY(float lat) { return ISS_Y0 + (int)((72.0f - lat) * ((float)ISS_H / 134.0f)); }

void updateSunPos() {
  time_t t = 0;
  if (!liveClock(&t)) {
    sunOk = false;
    return;
  }
  double jd = unixToJd(t);
  double T = (jd - 2451545.0) / 36525.0;
  double L = 280.460 + 36000.770 * T;
  double M = 357.528 + 35999.050 * T;
  wrap360(L);
  wrap360(M);
  double Mr = M * 0.01745329252;
  double lam = L + 1.915 * sin(Mr) + 0.020 * sin(2 * Mr);
  double eps = 23.439 - 0.013 * T;
  double lr = lam * 0.01745329252, er = eps * 0.01745329252;
  double ra = atan2(cos(er) * sin(lr), cos(lr));
  double dec = asin(sin(er) * sin(lr));
  double gmst = 280.46061837 + 360.98564736629 * (jd - 2451545.0);
  wrap360(gmst);
  double raDeg = ra * 57.295779513;
  if (raDeg < 0) raDeg += 360.0;
  double gha = gmst - raDeg;
  wrap360(gha);
  sunLon = (float)(-gha);
  if (sunLon < -180.0f) sunLon += 360.0f;
  if (sunLon > 180.0f) sunLon -= 360.0f;
  sunLat = (float)(dec * 57.295779513);
  sunOk = true;
}

bool ensureIssShade() {
  if (issShade) return true;
  issShade = (uint16_t *)ps_malloc((size_t)PW * ISS_H * 2);
  return issShade != nullptr;
}

void blitIssSunNight() {
  if (!sunOk || !issMapOk || !issFb || !ensureIssShade()) return;
  const float deg = 0.01745329252f;
  const float sls = sinf(sunLat * deg);
  const float cls = cosf(sunLat * deg);
  static float slat[200];
  static float clat[200];
  static float cld[800];
  static bool latOk = false;
  if (!latOk) {
    for (int y = 0; y < ISS_H; y++) {
      float lat = (72.0f - (float)y * 134.0f / (float)ISS_H) * deg;
      slat[y] = sinf(lat);
      clat[y] = cosf(lat);
    }
    latOk = true;
  }
  for (int x = 0; x < PW; x++) {
    float lon = (float)x * 360.0f / (float)PW - 180.0f;
    cld[x] = cls * cosf((lon - sunLon) * deg);
  }
  for (int y = 0; y < ISS_H; y++) {
    float sy = slat[y], cy = clat[y];
    uint16_t *src = issFb + y * PW;
    uint16_t *dst = issShade + y * PW;
    for (int x = 0; x < PW; x++) {
      float c = sy * sls + cy * cld[x];
      uint16_t pix = src[x];
      int scale;
      if (c >= 0.20f)
        scale = 256;
      else if (c >= 0.0f)
        scale = 168 + (int)(c * 440.0f);
      else if (c >= -0.18f)
        scale = 140 + (int)((c + 0.18f) * 155.0f);
      else
        scale = 140;
      int r = ((pix >> 11) & 31) * scale >> 8;
      int g = ((pix >> 5) & 63) * scale >> 8;
      int b = (pix & 31) * scale >> 8;
      dst[x] = (uint16_t)((r << 11) | (g << 5) | b);
    }
    if ((y & 31) == 31) delay(0);
  }
  gfx->draw16bitRGBBitmap(0, ISS_Y0, issShade, PW, ISS_H);
}

void drawIssSun() {
  if (!sunOk) return;
  int x = issMapX(sunLon);
  int y = issMapY(sunLat);
  if (x < -9 || x >= PW + 9 || y < ISS_Y0 - 9 || y >= ISS_Y0 + ISS_H + 9) return;
  gfx->fillCircle(x, y, 9, RGB565(255, 196, 48));
  gfx->fillCircle(x, y, 4, COL_YEL);
}

void drawCoast(const int16_t *p, uint16_t edge) {
  int px = -999, py = -999;
  for (int i = 0; p[i] != -127; i += 2) {
    int x = issMapX((float)p[i]);
    int y = issMapY((float)p[i + 1]);
    if (px > -900) {
      gfx->drawLine(px, py, x, y, edge);
      gfx->drawLine(px, py + 1, x, y + 1, edge);
    }
    px = x;
    py = y;
  }
}

void drawEarth() {
  if (issMapOk && issFb) {
    gfx->draw16bitRGBBitmap(0, ISS_Y0, issFb, PW, ISS_H);
    return;
  }
  gfx->fillRect(0, ISS_Y0, PW, ISS_H, RGB565(12, 38, 72));
  static const int16_t na[] = {-168, 66, -155, 61, -141, 70, -130, 69, -125, 72, -105, 68, -95, 72, -88, 68, -80, 73, -70, 62, -66, 58, -56, 54, -68, 46, -75, 35, -81, 25, -90, 29, -97, 26, -105, 22, -111, 24, -117, 33, -125, 40, -125, 49, -135, 55, -154, 59, -168, 62, -127, 0};
  static const int16_t sa[] = {-81, 12, -70, 12, -62, 10, -51, 8, -35, 0, -35, -10, -40, -23, -48, -35, -55, -45, -62, -50, -71, -55, -75, -40, -77, -22, -80, 2, -127, 0};
  static const int16_t af[] = {-17, 32, -9, 37, 10, 37, 32, 31, 43, 11, 51, 12, 48, 0, 40, -26, 32, -30, 18, -35, 12, -18, 9, 4, -5, 5, -17, 16, -127, 0};
  static const int16_t eu[] = {-10, 36, -9, 44, -6, 51, 2, 59, 12, 61, 24, 70, 30, 60, 40, 48, 29, 41, 18, 40, 10, 38, -127, 0};
  static const int16_t as[] = {28, 36, 44, 40, 60, 50, 75, 55, 90, 62, 110, 68, 135, 71, 170, 66, 160, 50, 145, 42, 130, 38, 120, 30, 100, 20, 88, 22, 78, 28, 68, 25, 50, 25, 40, 36, -127, 0};
  static const int16_t au[] = {114, -22, 129, -14, 146, -16, 153, -28, 146, -36, 136, -35, 116, -34, -127, 0};
  static const int16_t gr[] = {-62, 76, -45, 83, -20, 80, -22, 70, -44, 60, -53, 67, -127, 0};
  static const int16_t uk[] = {-8, 58, 2, 58, 1, 50, -6, 50, -127, 0};
  static const int16_t jp[] = {131, 45, 145, 44, 142, 35, 131, 33, -127, 0};
  static const int16_t md[] = {43, -12, 50, -16, 47, -25, 43, -25, -127, 0};
  static const int16_t idn[] = {95, 6, 119, 5, 131, -3, 115, -8, 105, -6, -127, 0};
  const int16_t *sets[] = {na, sa, af, eu, as, au, gr, uk, jp, md, idn};
  uint16_t edge = RGB565(210, 210, 180);
  for (int s = 0; s < 11; s++) drawCoast(sets[s], edge);
}

void drawIss() {
  page = PG_ISS;
  gfx->fillScreen(COL_BG);
  chip(8, 8, 140, 36, "< BACK", false);
  time_t clockNow = 0;
  bool clockOk = liveClock(&clockNow);
  if (clockOk) {
    struct tm ti;
    localtime_r(&clockNow, &ti);
    int hr = ti.tm_hour % 12;
    if (!hr) hr = 12;
    char clk[16];
    snprintf(clk, sizeof(clk), "%d:%02d %s", hr, ti.tm_min, ti.tm_hour >= 12 ? "PM" : "AM");
    gfx->setTextColor(COL_YEL, COL_BG);
    gfx->setTextSize(3);
    centre(clk, CX, 12);
  } else {
    gfx->setTextColor(COL_HOT, COL_BG);
    gfx->setTextSize(3);
    centre("ISS", CX, 12);
  }
  drawEarth();
  updateSunPos();
  blitIssSunNight();
  int px = -999, py = -999;
  for (int i = 0; i < nIssTrack; i++) {
    int x = issMapX(issTrackLon[i]);
    int y = issMapY(issTrackLat[i]);
    if (x >= 0 && x < PW && y >= ISS_Y0 && y < ISS_Y0 + ISS_H) {
      gfx->fillCircle(x, y, 3, COL_PATH);
      if (px > -900 && abs(x - px) < 200) {
        gfx->drawLine(px, py - 1, x, y - 1, COL_PATH);
        gfx->drawLine(px, py, x, y, COL_PATH);
        gfx->drawLine(px, py + 1, x, y + 1, COL_PATH);
      }
    }
    px = x;
    py = y;
  }
  if (issOk || issTle.ok) {
    int x = issMapX(issLon);
    int y = issMapY(issLat);
    if (x >= 0 && x < PW && y >= ISS_Y0 && y < ISS_Y0 + ISS_H) {
      gfx->fillRect(x - 40, y - 6, 28, 10, COL_YEL);
      gfx->fillRect(x + 12, y - 6, 28, 10, COL_YEL);
      gfx->fillRect(x - 11, y - 10, 22, 20, COL_WHT);
      gfx->drawPixel(x, y - 12, COL_HOT);
    }
    gfx->fillCircle(issMapX(homeLon), issMapY(homeLat), 4, COL_MAG);
  }
  drawIssSun();
  time_t now = 0;
  bool soon = false;
  clockOk = liveClock(&now);
  if (clockOk)
    soon = issNextPass && issNextPass > now && (issNextPass - now) <= 20 * 60;
  if (issVisibleNow || soon) {
    gfx->fillRoundRect(16, 72, 300, 36, 4, COL_HOT);
    gfx->setTextColor(COL_BG, COL_HOT);
    gfx->setTextSize(2);
    char look[32];
    if (issVisibleNow)
      snprintf(look, sizeof(look), "LOOK %s  %ddeg", issLook, issEl);
    else {
      int sec = (int)(issNextPass - now);
      const char *from = nIssPass ? issPasses[0].from : issLook;
      snprintf(look, sizeof(look), "LOOK %s  %d:%02d", from, sec / 60, sec % 60);
    }
    centre(look, 166, 80);
  }
  gfx->fillRect(0, ISS_Y0 + ISS_H, PW, PH - (ISS_Y0 + ISS_H), COL_BG);
  gfx->setTextColor(COL_YEL, COL_BG);
  gfx->setTextSize(2);
  gfx->setCursor(24, 276);
  gfx->print("VISIBLE PASSES");
  if (!issTle.ok) {
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setCursor(24, 320);
    gfx->print("waiting for live ISS data");
  } else if (!clockOk) {
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setCursor(24, 320);
    gfx->print("waiting for live clock");
  } else if (!lastPassAt) {
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setCursor(24, 320);
    gfx->print("checking passes");
  } else if (!nIssPass) {
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setCursor(24, 320);
    gfx->print("none in the next 10 days");
  } else {
    int y = 312;
    for (int i = 0; i < nIssPass && y < 460; i++) {
      gfx->setTextColor(COL_TXT, COL_BG);
      gfx->setCursor(24, y);
      gfx->print(issPasses[i].line);
      y += 28;
    }
  }
  chip(652, 8, 140, 36, "HOME", true);
}

void openIss() {
  if (!issMapOk) fetchIssMap();
  drawIss();
  askNet(NET_ISS_MAP);
}

void openLaunch() {
  drawLaunch();
  if (!launchOk || millis() - lastLaunch > 60000UL) askNet(NET_LAUNCH);
}

SemaphoreHandle_t i2cLock = nullptr;

struct I2cHold {
  I2cHold() {
    if (i2cLock) xSemaphoreTake(i2cLock, portMAX_DELAY);
  }
  ~I2cHold() {
    if (i2cLock) xSemaphoreGive(i2cLock);
  }
};

void ch422Write(uint8_t addr, uint8_t val) {
  I2cHold hold;
  Wire.beginTransmission(addr);
  Wire.write(val);
  Wire.endTransmission();
}

void ch422Flush() { ch422Write(CH422_WR_IO, ch422Io); }

void ch422Bit(int bit, bool on) {
  I2cHold hold;
  if (on) ch422Io |= (uint8_t)(1u << bit);
  else ch422Io &= (uint8_t)~(1u << bit);
  Wire.beginTransmission(CH422_WR_IO);
  Wire.write(ch422Io);
  Wire.endTransmission();
}

void lcdResetPulse() {
  ch422Bit(EXIO_LCD_RST, false);
  delay(20);
  ch422Bit(EXIO_LCD_RST, true);
  delay(120);
}

void boardIoBegin() {
  Wire.begin(TOUCH_SDA, TOUCH_SCL);
  ch422Write(CH422_WR_SET, 0x01);
  delay(2);
  ch422Io = (uint8_t)((1u << EXIO_TP_RST) | (1u << EXIO_LCD_RST) | (1u << EXIO_SD_CS));
  ch422Flush();
  pinMode(TOUCH_INT, OUTPUT);
  digitalWrite(TOUCH_INT, LOW);
  ch422Bit(EXIO_TP_RST, false);
  delay(10);
  ch422Bit(EXIO_TP_RST, true);
  delay(50);
  pinMode(TOUCH_INT, INPUT);
  lcdResetPulse();
  lcdResetPulse();
}

void applyBl() {
  if (!i2cLock) i2cLock = xSemaphoreCreateMutex();
  ch422Bit(EXIO_LCD_BL, true);
  cols();
  reshadeMap();
}

void toolGeom(int row, int &x, int &y, int &w, int &h) {
  if (PH >= 400) {
    x = 24;
    w = 280;
    h = 40;
    y = 108 + row * 50;
  } else {
    x = 8;
    w = 168;
    h = 22;
    y = 56 + row * 26;
  }
}

void toolLabel(int row, char *out, int cap) {
  if (row == 0) snprintf(out, cap, trailOn ? "TRAIL ON" : "TRAIL OFF");
  else if (row == 1) {
    const char *a[] = {"ALT OFF", "ALT GND", "ALT LOW", "ALT HIGH"};
    int k = (filtAlt < 0 || filtAlt > 3) ? 0 : filtAlt;
    snprintf(out, cap, "%s", a[k]);
  } else if (row == 2) {
    const char *a[] = {"SQ OFF", "SQ 1200", "SQ EMG"};
    int k = (filtSq < 0 || filtSq > 2) ? 0 : filtSq;
    snprintf(out, cap, "%s", a[k]);
  } else if (row == 3) {
    if (filtAir[0]) snprintf(out, cap, "AIR %s", filtAir);
    else snprintf(out, cap, "AIR OFF");
  } else if (row == 4) {
    if (filtType[0]) snprintf(out, cap, "TYPE %s", filtType);
    else snprintf(out, cap, "TYPE OFF");
  } else snprintf(out, cap, "CLEAR");
}

void drawTools() {
  char lab[20];
  for (int row = 0; row < 6; row++) {
    int x, y, w, h;
    toolGeom(row, x, y, w, h);
    toolLabel(row, lab, sizeof(lab));
    bool on = false;
    if (row == 0) on = trailOn;
    else if (row == 1) on = filtAlt != 0;
    else if (row == 2) on = filtSq != 0;
    else if (row == 3) on = filtAir[0] != 0;
    else if (row == 4) on = filtType[0] != 0;
    chip(x, y, w, h, lab, on);
  }
  char line[40];
  snprintf(line, sizeof(line), "%d of %d planes", passingCount(), nPlanes);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setTextSize(PH >= 400 ? 2 : 1);
  centre(line, CX, PH >= 400 ? 420 : 232);
}

void tapTools(int x, int y) {
  for (int row = 0; row < 6; row++) {
    int rx, ry, rw, rh;
    toolGeom(row, rx, ry, rw, rh);
    if (!hit(x, y, rx, ry, rx + rw, ry + rh)) continue;
    if (row == 0) trailOn = !trailOn;
    else if (row == 1) filtAlt = (filtAlt + 1) % 4;
    else if (row == 2) filtSq = (filtSq + 1) % 3;
    else if (row == 3) cyclePick(filtAir, (int)sizeof(filtAir), false);
    else if (row == 4) cyclePick(filtType, (int)sizeof(filtType), true);
    else {
      filtAlt = 0;
      filtSq = 0;
      filtAir[0] = 0;
      filtType[0] = 0;
    }
    savePrefs();
    drawSettings();
    return;
  }
}

void drawSetTabs() {
  const char *lab[] = {"DISPLAY", "LOCATION", "TOOLS", "ABOUT"};
  for (int i = 0; i < 4; i++) {
    int x = 16 + i * 194;
    bool on = (page == PG_ABOUT && i == 3) || (page == PG_SETTINGS && setPane == i);
    chip(x, 52, 186, 36, lab[i], on);
  }
}

void tapSetTabs(int x, int y) {
  if (y < 52 || y > 88) return;
  if (x < 206) {
    page = PG_SETTINGS;
    setPane = 0;
    drawSettings();
  } else if (x < 400) {
    page = PG_SETTINGS;
    setPane = 1;
    drawSettings();
  } else if (x < 594) {
    page = PG_SETTINGS;
    setPane = 2;
    drawSettings();
  } else {
    drawAbout();
  }
}

void drawAbout() {
  page = PG_ABOUT;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  drawSetTabs();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  centre("HOME FIELD", CX, 112);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setTextSize(2);
  char ver[36];
  snprintf(ver, sizeof(ver), "firmware version  %s", HFS_VER);
  centre(ver, CX, 156);
  if (otaLatest[0]) {
    snprintf(ver, sizeof(ver), "github  %s", otaLatest);
    centre(ver, CX, 188);
  }
  gfx->setTextColor(COL_MID, COL_BG);
  centre("check for updates", CX, 220);
  chip(40, 252, 350, 48, "CHECK", false);
  chip(410, 252, 350, 48, "INSTALL", otaNewer);
  if (otaNewer) {
    gfx->setTextColor(COL_TXT, COL_BG);
    gfx->setTextSize(2);
    centre("A newer version is ready to install.", CX, 318);
    centre("The picture will jump and shift while it installs.", CX, 344);
    centre("Leave the power plugged in. It restarts by itself.", CX, 370);
  }
  drawOtaStatus();
}

void tapAbout(int x, int y) {
  if (y >= 52 && y <= 88) {
    tapSetTabs(x, y);
    return;
  }
  if (otaBusy) return;
  if (hit(x, y, 40, 252, 390, 300)) {
    askOta(1);
    drawAbout();
  } else if (hit(x, y, 410, 252, 760, 300)) {
    if (!otaNewer) otaNote("CHECK first");
    else askOta(2);
    drawAbout();
  }
}

void drawSettings() {
  page = PG_SETTINGS;
  gfx->fillScreen(COL_BG);
  drawBackHome();
  drawSetTabs();
  char line[48];
  if (setPane == 2) {
    drawTools();
    return;
  }
  if (setPane == 0) {
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setTextSize(2);
    gfx->setCursor(24, 118);
    gfx->print("RANGE");
    chip(200, 108, 80, 40, "-", false);
    snprintf(line, sizeof(line), "%d NM", rangeNm);
    gfx->setTextColor(COL_YEL, COL_BG);
    gfx->setTextSize(3);
    centre(line, CX, 116);
    chip(520, 108, 80, 40, "+", false);

    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setTextSize(2);
    gfx->setCursor(24, 168);
    gfx->print("MAP");
    chip(24, 196, 240, 40, "STREET", mapOn && mapStyle == 0);
    chip(280, 196, 240, 40, "SAT", mapOn && mapStyle == 1);
    chip(536, 196, 240, 40, "OFF", !mapOn);

    gfx->setCursor(24, 252);
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->print("MODE");
    chip(200, 244, 180, 36, "DARK", !dayMode);
    chip(400, 244, 180, 36, "DAY", dayMode);

    gfx->setCursor(24, 300);
    gfx->print("LIGHT");
    chip(200, 292, 150, 36, "LOW", blLevel == 0);
    chip(364, 292, 150, 36, "MED", blLevel == 1);
    chip(528, 292, 150, 36, "HIGH", blLevel == 2);

    chip(24, 340, 200, 36, "SATELLITE", mapOn && mapStyle == 1);
    chip(240, 340, 140, 36, "MAP", mapOn && mapStyle == 0);
    chip(400, 340, 140, 36, "F", unitsF);
    chip(560, 340, 140, 36, "C", !unitsF);

    chip(24, 384, 240, 36, "STORMS", stormOn);
    chip(280, 384, 240, 36, "ALERTS", quakeAlerts);

    chip(24, 424, 250, 40, "MARKERS", showMarks);
    chip(290, 424, 250, 40, "NUMBERS", !showMarks);
    chip(580, 424, 196, 40, "WIFI", false);
  } else {
    gfx->setTextColor(COL_MID, COL_BG);
    gfx->setTextSize(2);
    centre("AIRPORT CODE", 280, 108);
    chip(520, 96, 256, 40, "ZIP / CITY", false);
    for (int i = 0; i < 4; i++) {
      char ch[2] = {homeIcao[i] ? homeIcao[i] : '-', 0};
      chip(80 + i * 160, 140, 140, 52, ch, false);
    }
    int known = findHomeField(homeIcao);
    chip(24, 208, 100, 44, "<", false);
    gfx->setTextColor(COL_TXT, COL_BG);
    gfx->setTextSize(3);
    centre(known >= 0 ? homeFields[known].city : "custom", CX, 216);
    chip(676, 208, 100, 44, ">", false);

    snprintf(line, sizeof(line), "LAT  %.4f", homeLat);
    gfx->setTextColor(COL_TXT, COL_BG);
    gfx->setTextSize(2);
    gfx->setCursor(200, 276);
    gfx->print(line);
    chip(24, 268, 160, 44, "TYPE LAT", false);
    chip(480, 268, 140, 44, "N", false);
    chip(640, 268, 140, 44, "S", false);
    snprintf(line, sizeof(line), "LON  %.4f", homeLon);
    gfx->setCursor(200, 336);
    gfx->print(line);
    chip(24, 328, 160, 44, "TYPE LON", false);
    chip(480, 328, 140, 44, "W", false);
    chip(640, 328, 140, 44, "E", false);
    gfx->setTextColor(COL_MID, COL_BG);
    centre("planes / sky / weather / ISS use this", CX, 388);
    chip(220, 416, 360, 48, "APPLY FIELD", true);
  }
}

void paintLocationPick() {
  for (int i = 0; i < 4; i++) {
    char ch[2] = {homeIcao[i] ? homeIcao[i] : '-', 0};
    chip(80 + i * 160, 140, 140, 52, ch, false);
  }
  gfx->fillRect(128, 208, 544, 44, COL_BG);
  int known = findHomeField(homeIcao);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setTextSize(3);
  centre(known >= 0 ? homeFields[known].city : "custom", CX, 216);
  gfx->fillRect(200, 268, 270, 28, COL_BG);
  gfx->fillRect(200, 328, 270, 28, COL_BG);
  char line[32];
  snprintf(line, sizeof(line), "LAT  %.4f", homeLat);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setTextSize(2);
  gfx->setCursor(200, 276);
  gfx->print(line);
  snprintf(line, sizeof(line), "LON  %.4f", homeLon);
  gfx->setCursor(200, 336);
  gfx->print(line);
}

void tapSettings(int x, int y) {
  if (y >= 52 && y <= 88) {
    tapSetTabs(x, y);
    return;
  }
  if (setPane == 2) {
    tapTools(x, y);
    return;
  }
  if (setPane == 0) {
    if (hit(x, y, 200, 108, 280, 148)) {
      rangeNm = max(5, rangeNm - 5);
      savePrefs();
      requestZoomRefresh();
    } else if (hit(x, y, 520, 108, 600, 148)) {
      rangeNm = min(RANGE_MAX, rangeNm + 5);
      savePrefs();
      requestZoomRefresh();
    } else if (hit(x, y, 24, 196, 264, 236) || hit(x, y, 240, 340, 380, 376)) {
      mapOn = true;
      mapStyle = 0;
      savePrefs();
      mapOk = false;
      askNet(NET_MAP);
    } else if (hit(x, y, 280, 196, 520, 236) || hit(x, y, 24, 340, 224, 376)) {
      mapOn = true;
      mapStyle = 1;
      savePrefs();
      mapOk = false;
      askNet(NET_MAP);
    } else if (hit(x, y, 536, 196, 776, 236)) {
      mapOn = false;
      savePrefs();
    } else if (hit(x, y, 200, 244, 380, 280)) {
      dayMode = false;
      cols();
      savePrefs();
      if (mapOn) askNet(NET_MAP);
    } else if (hit(x, y, 400, 244, 580, 280)) {
      dayMode = true;
      cols();
      savePrefs();
      if (mapOn) askNet(NET_MAP);
    } else if (hit(x, y, 200, 292, 350, 328)) {
      blLevel = 0;
      applyBl();
      savePrefs();
      drawSettings();
    } else if (hit(x, y, 364, 292, 514, 328)) {
      blLevel = 1;
      applyBl();
      savePrefs();
      drawSettings();
    } else if (hit(x, y, 528, 292, 678, 328)) {
      blLevel = 2;
      applyBl();
      savePrefs();
      drawSettings();
    } else if (hit(x, y, 400, 340, 540, 376)) {
      unitsF = true;
      savePrefs();
    } else if (hit(x, y, 560, 340, 700, 376)) {
      unitsF = false;
      savePrefs();
    } else if (hit(x, y, 24, 384, 264, 420)) {
      stormOn = !stormOn;
      savePrefs();
      if (netPend == NET_STORM) netPend = NET_NONE;
      if (stormOn) {
        lastStorm = 0;
        if (mapOn && mapOk) askNet(NET_STORM);
        else if (mapOn) askNet(NET_MAP);
      } else if (mapOn && mapOk && jpgSrcClean)
        rebuildMapFb();
      else if (mapOn && mapOk)
        askNet(NET_MAP);
    } else if (hit(x, y, 280, 384, 520, 420)) {
      quakeAlerts = !quakeAlerts;
      savePrefs();
    } else if (hit(x, y, 24, 424, 274, 464)) {
      showMarks = true;
      savePrefs();
    } else if (hit(x, y, 290, 424, 540, 464)) {
      showMarks = false;
      savePrefs();
    } else if (hit(x, y, 580, 424, 776, 464)) {
      pushHist();
      openWifi();
      return;
    }
    drawSettings();
  } else {
    if (hit(x, y, 520, 96, 776, 136)) {
      geoEdit = 3;
      nZipHits = 0;
      placeMsg[0] = 0;
      drawPlacePad();
      return;
    }
    for (int i = 0; i < 4; i++) {
      if (hit(x, y, 80 + i * 160, 140, 220 + i * 160, 192)) {
        bumpIcaoLetter(i);
        savePrefs();
        paintLocationPick();
        return;
      }
    }
    int n = 0;
    while (homeFields[n].icao) n++;
    if (hit(x, y, 24, 208, 124, 252)) {
      useHomeField((fieldPick + n - 1) % n);
      savePrefs();
      paintLocationPick();
    } else if (hit(x, y, 676, 208, 776, 252)) {
      useHomeField((fieldPick + 1) % n);
      savePrefs();
      paintLocationPick();
    } else if (hit(x, y, 24, 268, 184, 312) || hit(x, y, 190, 268, 470, 312)) {
      openGeo(1);
    } else if (hit(x, y, 24, 328, 184, 372) || hit(x, y, 190, 328, 470, 372)) {
      openGeo(2);
    } else if (hit(x, y, 480, 268, 620, 312)) {
      homeLat = constrain(homeLat + 0.02f, -70.0f, 70.0f);
      lastPassAt = 0;
      applyHomeTz();
      savePrefs();
      drawSettings();
    } else if (hit(x, y, 640, 268, 780, 312)) {
      homeLat = constrain(homeLat - 0.02f, -70.0f, 70.0f);
      lastPassAt = 0;
      applyHomeTz();
      savePrefs();
      drawSettings();
    } else if (hit(x, y, 480, 328, 620, 372)) {
      homeLon = constrain(homeLon - 0.02f, -179.0f, 179.0f);
      lastPassAt = 0;
      applyHomeTz();
      savePrefs();
      drawSettings();
    } else if (hit(x, y, 640, 328, 780, 372)) {
      homeLon = constrain(homeLon + 0.02f, -179.0f, 179.0f);
      lastPassAt = 0;
      applyHomeTz();
      savePrefs();
      drawSettings();
    } else if (hit(x, y, 220, 416, 580, 464)) {
      savePrefs();
      gfx->fillScreen(COL_BG);
      gfx->setTextColor(COL_HOT, COL_BG);
      gfx->setTextSize(2);
      centre("saved", CX, 200);
      delay(400);
      lcdResetPulse();
      lcdResetPulse();
      ESP.restart();
    }
  }
}

void drawGeoPad() {
  gfx->fillScreen(COL_BG);
  chip(8, 8, 140, 36, "< BACK", false);
  chip(652, 8, 140, 36, "HOME", true);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(2);
  centre(geoEdit == 1 ? "TYPE LATITUDE" : "TYPE LONGITUDE", CX, 16);
  gfx->fillRoundRect(80, 64, 640, 56, 6, COL_DIM);
  gfx->setTextColor(COL_YEL, COL_DIM);
  gfx->setTextSize(3);
  centre(geoBuf[0] ? geoBuf : "0", CX, 80);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setTextSize(2);
  centre(geoEdit == 1 ? "example   36.7762     N is +   S is -" : "example   -119.7181    W is -   E is +", CX, 140);
  const char *r0 = "1234567890";
  int n = (int)strlen(r0);
  for (int i = 0; i < n; i++) {
    char t[2] = {r0[i], 0};
    chip(16 + i * 78, 200, 72, 56, t, false);
  }
  chip(16, 280, 180, 56, ".", false);
  chip(212, 280, 180, 56, "-", false);
  chip(408, 280, 180, 56, "DEL", false);
  chip(604, 280, 180, 56, "ENTER", true);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setTextSize(2);
  centre("then APPLY FIELD on location", CX, 400);
}

void drawPlacePad() {
  gfx->fillScreen(COL_BG);
  chip(8, 8, 140, 36, "< BACK", false);
  chip(652, 8, 140, 36, "HOME", true);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(2);
  centre("ZIP OR CITY", CX, 16);
  gfx->fillRoundRect(80, 56, 640, 48, 6, COL_DIM);
  gfx->setTextColor(COL_YEL, COL_DIM);
  gfx->setTextSize(3);
  centre(placeQ[0] ? placeQ : "-----", CX, 68);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setTextSize(2);
  centre(placeMsg[0] ? placeMsg : "zip, city, or airport code", CX, 116);
  if (nZipHits) {
    for (int i = 0; i < nZipHits && i < 4; i++) {
      char row[28];
      snprintf(row, sizeof(row), "%s  %s", zipHits[i].icao, zipHits[i].city);
      chip(40, 150 + i * 52, 520, 44, row, false);
    }
    chip(580, 150, 180, 44, "TYPE", false);
    chip(580, 202, 180, 44, "CLEAR", false);
    return;
  }
  const char *rows = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  for (int i = 0; i < 26; i++) {
    char ch[2] = {rows[i], 0};
    int col = i % 9, row = i / 9;
    chip(16 + col * 86, 148 + row * 52, 78, 44, ch, false);
  }
  for (int i = 0; i < 10; i++) {
    char ch[2] = {(char)('0' + i), 0};
    chip(16 + i * 56, 312, 50, 40, ch, false);
  }
  chip(16, 364, 140, 44, "SPACE", false);
  chip(168, 364, 120, 44, "DEL", false);
  chip(300, 364, 160, 44, "CLEAR", false);
  chip(472, 364, 300, 44, "FIND", true);
}

void placeAppend(char ch) {
  int L = (int)strlen(placeQ);
  if (L >= 24) return;
  placeQ[L] = ch;
  placeQ[L + 1] = 0;
}

void tapPlace(int x, int y) {
  if (nZipHits) {
    for (int i = 0; i < nZipHits && i < 4; i++) {
      if (hit(x, y, 40, 150 + i * 52, 560, 194 + i * 52)) {
        strlcpy(homeIcao, zipHits[i].icao, sizeof(homeIcao));
        homeLat = zipHits[i].lat;
        homeLon = zipHits[i].lon;
        lastPassAt = 0;
        applyHomeTz();
        savePrefs();
        geoEdit = 0;
        nZipHits = 0;
        drawSettings();
        return;
      }
    }
    if (hit(x, y, 580, 150, 760, 194)) {
      nZipHits = 0;
      placeMsg[0] = 0;
      drawPlacePad();
      return;
    }
    if (hit(x, y, 580, 202, 760, 246)) {
      placeQ[0] = 0;
      placeMsg[0] = 0;
      nZipHits = 0;
      drawPlacePad();
    }
    return;
  }
  const char *rows = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  for (int i = 0; i < 26; i++) {
    int col = i % 9, row = i / 9;
    int x0 = 16 + col * 86, y0 = 148 + row * 52;
    if (hit(x, y, x0, y0, x0 + 78, y0 + 44)) {
      placeAppend(rows[i]);
      drawPlacePad();
      return;
    }
  }
  for (int i = 0; i < 10; i++) {
    int x0 = 16 + i * 56;
    if (hit(x, y, x0, 312, x0 + 50, 352)) {
      placeAppend((char)('0' + i));
      drawPlacePad();
      return;
    }
  }
  if (hit(x, y, 16, 364, 156, 408)) {
    placeAppend(' ');
    drawPlacePad();
    return;
  }
  if (hit(x, y, 168, 364, 288, 408)) {
    int L = (int)strlen(placeQ);
    if (L) placeQ[L - 1] = 0;
    drawPlacePad();
    return;
  }
  if (hit(x, y, 300, 364, 460, 408)) {
    placeQ[0] = 0;
    placeMsg[0] = 0;
    nZipHits = 0;
    drawPlacePad();
    return;
  }
  if (hit(x, y, 472, 364, 772, 408)) {
    strlcpy(placeMsg, "looking", sizeof(placeMsg));
    nZipHits = 0;
    drawPlacePad();
    askNet(NET_FIND);
  }
}

void openGeo(int which) {
  geoEdit = which;
  if (which == 1)
    snprintf(geoBuf, sizeof(geoBuf), "%.4f", homeLat);
  else
    snprintf(geoBuf, sizeof(geoBuf), "%.4f", homeLon);
  drawGeoPad();
}

void geoAppend(char ch) {
  int L = (int)strlen(geoBuf);
  if (L >= 16) return;
  if (ch == '.' && strchr(geoBuf, '.')) return;
  if (ch == '-') {
    if (L) return;
  }
  geoBuf[L] = ch;
  geoBuf[L + 1] = 0;
}

void applyGeo() {
  if (!geoBuf[0] || geoBuf[0] == '-' || geoBuf[0] == '.') {
    drawGeoPad();
    return;
  }
  float v = atof(geoBuf);
  if (geoEdit == 1)
    homeLat = constrain(v, -70.0f, 70.0f);
  else
    homeLon = constrain(v, -179.0f, 179.0f);
  lastPassAt = 0;
  applyHomeTz();
  int known = findHomeField(homeIcao);
  if (known >= 0 &&
      (fabsf(homeLat - homeFields[known].lat) > 0.08f || fabsf(homeLon - homeFields[known].lon) > 0.08f))
    strlcpy(homeIcao, "CUST", sizeof(homeIcao));
  geoEdit = 0;
  savePrefs();
  drawSettings();
}

void tapGeo(int x, int y) {
  if (hit(x, y, 16, 280, 196, 336)) {
    geoAppend('.');
    drawGeoPad();
    return;
  }
  if (hit(x, y, 212, 280, 392, 336)) {
    if (geoBuf[0] == '-') {
      memmove(geoBuf, geoBuf + 1, strlen(geoBuf));
    } else if ((int)strlen(geoBuf) < 16) {
      memmove(geoBuf + 1, geoBuf, strlen(geoBuf) + 1);
      geoBuf[0] = '-';
    }
    drawGeoPad();
    return;
  }
  if (hit(x, y, 408, 280, 588, 336)) {
    int L = (int)strlen(geoBuf);
    if (L) geoBuf[L - 1] = 0;
    drawGeoPad();
    return;
  }
  if (hit(x, y, 604, 280, 784, 336)) {
    applyGeo();
    return;
  }
  if (y >= 200 && y < 256) {
    int i = (x - 16) / 78;
    if (i >= 0 && i <= 9) {
      geoAppend((char)('0' + ((i + 1) % 10)));
      drawGeoPad();
    }
  }
}

void wifiAppend(char ch) {
  char *d = wifiFocus ? wifiPass : wifiSsid;
  int n = wifiFocus ? (int)sizeof(wifiPass) : (int)sizeof(wifiSsid);
  int L = (int)strlen(d);
  if (L < n - 1) {
    d[L] = ch;
    d[L + 1] = 0;
  }
}

void wifiDel() {
  char *d = wifiFocus ? wifiPass : wifiSsid;
  int L = (int)strlen(d);
  if (L) d[L - 1] = 0;
}

void drawWifiField(int focus, const char *raw, const char *empty, int y) {
  bool on = wifiFocus == focus;
  gfx->fillRoundRect(120, y, 664, 40, 6, on ? COL_HOT : COL_DIM);
  gfx->setTextColor(on ? COL_BG : COL_TXT, on ? COL_HOT : COL_DIM);
  gfx->setTextSize(2);
  char shown[40];
  if (!raw[0]) {
    strlcpy(shown, empty, sizeof(shown));
  } else {
    int L = (int)strlen(raw);
    const char *p = raw;
    if (L > 36) p = raw + (L - 36);
    strlcpy(shown, p, sizeof(shown));
  }
  gfx->setCursor(132, y + 10);
  gfx->print(shown);
}

void drawKey(int x, int y, int w, int h, const char *t) {
  gfx->fillRoundRect(x, y, w, h, 4, COL_DIM);
  gfx->setTextColor(COL_TXT, COL_DIM);
  gfx->setTextSize(2);
  centre(t, x + w / 2, y + h / 2 - 8);
}

void drawRow(const char *s, int y) {
  int n = (int)strlen(s);
  for (int i = 0; i < n; i++) {
    char t[2] = {s[i], 0};
    drawKey(i * KW + 2, y, KW - 6, 40, t);
  }
}

bool hitRow(int x, int y, const char *s, int y0) {
  if (y < y0 || y >= y0 + 44) return false;
  int i = x / KW;
  int n = (int)strlen(s);
  if (i < 0 || i >= n) return false;
  wifiAppend(s[i]);
  if (wifiShift && s[i] >= 'A' && s[i] <= 'Z') wifiShift = false;
  return true;
}

void drawWifi() {
  /* JOIN WIFI PAGE COMPLETE — do not alter this layout or these chips. */
  page = PG_WIFI;
  gfx->fillScreen(COL_BG);
  chip(8, 8, 140, 36, "< BACK", false);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(2);
  centre("JOIN WIFI", CX, 16);
  chip(660, 8, 132, 36, "SCAN", wifiScanBusy);

  chip(8, 52, 56, 36, "<", false);
  chip(736, 52, 56, 36, ">", false);
  for (int i = 0; i < 2; i++) {
    int idx = wifiScanTop + i;
    if (idx >= nWifiScan) break;
    char shown[18];
    strlcpy(shown, wifiScan[idx], sizeof(shown));
    chip(72 + i * 328, 52, 320, 36, shown, !strcmp(wifiScan[idx], wifiSsid));
  }
  if (wifiMsg[0] && nWifiScan == 0) {
    gfx->setTextColor(COL_YEL, COL_BG);
    gfx->setTextSize(2);
    centre(wifiMsg, CX, 56);
  }

  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setTextSize(2);
  gfx->setCursor(16, 110);
  gfx->print("SSID");
  drawWifiField(0, wifiSsid, "tap net or type", 100);
  gfx->setTextColor(COL_MID, COL_BG);
  gfx->setCursor(16, 158);
  gfx->print("PASS");
  drawWifiField(1, wifiPass, "type password", 148);

  const char *r0 = "1234567890";
  const char *r1 = wifiSym ? "!@#$%^&*()" : (wifiShift ? "QWERTYUIOP" : "qwertyuiop");
  const char *r2 = wifiSym ? "-_=+[]{};'" : (wifiShift ? "ASDFGHJKL" : "asdfghjkl");
  const char *r3 = wifiSym ? ",.<>/?\\|~`" : (wifiShift ? "ZXCVBNM.@-" : "zxcvbnm.@-");
  drawRow(r0, 200);
  drawRow(r1, 248);
  drawRow(r2, 296);
  drawRow(r3, 344);
  drawKey(722, 296, 70, 40, "DEL");
  chip(8, 392, 120, 36, wifiShift ? "ABC" : "abc", wifiShift);
  chip(140, 392, 400, 36, "SPACE", false);
  chip(552, 392, 120, 36, wifiSym ? "ABC" : "!#", wifiSym);
  chip(8, 436, 252, 36, "SAVE", true);
  chip(274, 436, 252, 36, "RESET WIFI", false);
  chip(540, 436, 252, 36, "FACTORY", false);
}

void startWifiScan() {
  nWifiScan = 0;
  wifiScanTop = 0;
  wifiScanBusy = true;
  strlcpy(wifiMsg, "scanning", sizeof(wifiMsg));
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, false);
  WiFi.scanDelete();
  WiFi.scanNetworks(true, false);
}

void pollWifiScan() {
  if (!wifiScanBusy) return;
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return;
  wifiScanBusy = false;
  if (n < 0) n = 0;
  nWifiScan = 0;
  for (int i = 0; i < n && nWifiScan < 16; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;
    strlcpy(wifiScan[nWifiScan], s.c_str(), 33);
    nWifiScan++;
  }
  WiFi.scanDelete();
  wifiScanTop = 0;
  if (nWifiScan)
    wifiMsg[0] = 0;
  else
    strlcpy(wifiMsg, "none found  type name", sizeof(wifiMsg));
  if (page == PG_WIFI) drawWifi();
}

void applyWifiSave() {
  if (!wifiSsid[0]) {
    strlcpy(wifiMsg, "need wifi name", sizeof(wifiMsg));
    drawWifi();
    return;
  }
  saveWifi();
  prefs.begin("board", true);
  String got = prefs.getString("ssid", "");
  prefs.end();
  if (got != String(wifiSsid)) {
    strlcpy(wifiMsg, "save failed", sizeof(wifiMsg));
    drawWifi();
    return;
  }
  gfx->fillScreen(COL_BG);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(2);
  centre("saved", CX, 160);
  gfx->setTextColor(COL_TXT, COL_BG);
  centre(wifiSsid, CX, 200);
  centre("linking", CX, 240);
  delay(600);
  ESP.restart();
}

void openWifi() {
  wifiFocus = wifiSsid[0] ? 1 : 0;
  wifiMsg[0] = 0;
  startWifiScan();
  drawWifi();
}

void pushHist() {
  if (nHist && hist[nHist - 1] == page) return;
  if (nHist >= 8) {
    for (int i = 0; i < 7; i++) hist[i] = hist[i + 1];
    nHist = 7;
  }
  hist[nHist++] = page;
}

void paintPage(int pg) {
  if (pg == PG_SCOPE) drawScope();
  else if (pg == PG_LIST) drawList();
  else if (pg == PG_DETAIL) drawDetail();
  else if (pg == PG_WX) {
    drawWeather();
    if (wifiLinked() && millis() - lastWx > 1000UL) askNet(NET_WX);
  } else if (pg == PG_FIELD) drawField();
  else if (pg == PG_BOARD) drawBoard();
  else if (pg == PG_SKY) drawSky();
  else if (pg == PG_CLOCK) {
    drawClock();
    if (wifiLinked() && (clockNeedsWx() || millis() - lastWx > 60000UL)) askNet(NET_WX);
  }
  else if (pg == PG_LAUNCH) openLaunch();
  else if (pg == PG_NIGHT) drawNight();
  else if (pg == PG_ISS) openIss();
  else if (pg == PG_SETTINGS) drawSettings();
  else if (pg == PG_ABOUT) drawAbout();
  else if (pg == PG_WIFI) openWifi();
  else if (pg == PG_QUAKES) {
    drawQuakes();
    if (wifiLinked() && (!lastQuake || millis() - lastQuake > 600000UL)) askNet(NET_QUAKE);
  } else if (pg == PG_QUSA) drawQuakeUsa();
  else if (pg == PG_QWORLD) drawQuakeWorld();
  else if (pg == PG_QFACT) drawQuakeFact();
  else drawScope();
}

void openPage(int pg) {
  if (page != pg) pushHist();
  paintPage(pg);
}

void openDetail(int idx) {
  if (idx < 0 || idx >= nPlanes) return;
  selected = idx;
  fillTypeFacts(planes[idx]);
  factsTries = 0;
  lastFactsTry = millis();
  openPage(PG_DETAIL);
  if (wifiLinked()) askNet(NET_FACTS);
}

void goHome() {
  geoEdit = 0;
  nHist = 0;
  if (wifiSsid[0] && !wifiLinked()) {
    gfx->fillScreen(COL_BG);
    statusLine("linking");
    WiFi.mode(WIFI_STA);
    WiFi.begin(wifiSsid, wifiPass);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(50);
    wifiOk = wifiLinked();
    lcdResetPulse();
    lcdResetPulse();
  }
  wifiOk = wifiLinked();
  drawScope();
  if (wifiOk && (!lastQuake || millis() - lastQuake > 600000UL)) askNet(NET_QUAKE);
  if (wifiOk && !mapOk) askNet(NET_MAP);
  else if (wifiOk && millis() - lastFetch > 8000UL) {
    lastFetch = millis();
    askNet(NET_PLANES);
  }
}

void goBack() {
  if (nHist > 0) {
    paintPage(hist[--nHist]);
    return;
  }
  if (page == PG_CLOCK || page == PG_LAUNCH || page == PG_NIGHT || page == PG_ISS)
    drawSky();
  else if (page == PG_WIFI || page == PG_ABOUT)
    drawSettings();
  else
    goHome();
}

int planeAt(int x, int y) {
  for (int m = 0; m < nMarks; m++) {
    if (x >= marks[m].bx - 2 && x < marks[m].bx + marks[m].bw + 2 &&
        y >= marks[m].by - 2 && y < marks[m].by + marks[m].bh + 2)
      return marks[m].idx;
  }
  int best = -1;
  float bestD = 44;
  for (int i = 0; i < nPlanes; i++) {
    if (!planePasses(i)) continue;
    float px, py;
    llToXY(planes[i].lat, planes[i].lon, px, py);
    if (px < 0 || px > PW || py < 0 || py > MAP_H) continue;
    float d = hypotf(px - x, py - y);
    if (d < bestD) {
      bestD = d;
      best = i;
    }
  }
  return best;
}

bool bumpZoom(int dir) {
  int step = (rangeNm >= 25) ? 10 : 5;
  int n = constrain(rangeNm + dir * step, 5, RANGE_MAX);
  if (n == rangeNm) return false;
  rangeNm = n;
  saveRange();
  requestZoomRefresh();
  if (page == PG_SCOPE) drawZoomBar();
  return true;
}

void showPage(int pg) { openPage(pg); }

int gt911Touches(int *xs, int *ys, int maxN) {
  I2cHold hold;
  Wire.beginTransmission(GT911_ADDR);
  Wire.write(0x81);
  Wire.write(0x4E);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom((uint8_t)GT911_ADDR, (uint8_t)1) != 1) return 0;
  uint8_t st = Wire.read();
  if ((st & 0x80) == 0) return 0;
  int n = st & 0x0F;
  if (n == 0) {
    Wire.beginTransmission(GT911_ADDR);
    Wire.write(0x81);
    Wire.write(0x4E);
    Wire.write(0);
    Wire.endTransmission();
    return 0;
  }
  if (n > maxN) n = maxN;
  if (n > 2) n = 2;
  Wire.beginTransmission(GT911_ADDR);
  Wire.write(0x81);
  Wire.write(0x50);
  if (Wire.endTransmission(false) != 0) return 0;
  uint8_t want = (uint8_t)(n * 8);
  if (Wire.requestFrom((uint8_t)GT911_ADDR, want) != want) {
    Wire.beginTransmission(GT911_ADDR);
    Wire.write(0x81);
    Wire.write(0x4E);
    Wire.write(0);
    Wire.endTransmission();
    return 0;
  }
  uint8_t p[16];
  for (int i = 0; i < want; i++) p[i] = Wire.read();
  Wire.beginTransmission(GT911_ADDR);
  Wire.write(0x81);
  Wire.write(0x4E);
  Wire.write(0);
  Wire.endTransmission();
  for (int i = 0; i < n; i++) {
    int rx = p[i * 8] | (p[i * 8 + 1] << 8);
    int ry = p[i * 8 + 2] | (p[i * 8 + 3] << 8);
    xs[i] = constrain(rx, 0, PW - 1);
    ys[i] = constrain(ry, 0, PH - 1);
  }
  if (n >= 2) {
    int ax = p[4] | (p[5] << 8);
    int ay = p[6] | (p[7] << 8);
    int bx = p[8] | (p[9] << 8);
    int by = p[10] | (p[11] << 8);
    bool aOk = ax < PW && ay < PH && (abs(ax - xs[0]) > 10 || abs(ay - ys[0]) > 10);
    bool bOk = bx < PW && by < PH && (abs(bx - xs[0]) > 10 || abs(by - ys[0]) > 10);
    if (aOk && !bOk) {
      xs[1] = constrain(ax, 0, PW - 1);
      ys[1] = constrain(ay, 0, PH - 1);
    } else if (bOk) {
      xs[1] = constrain(bx, 0, PW - 1);
      ys[1] = constrain(by, 0, PH - 1);
    }
  }
  return n;
}

bool gt911Read(int &x, int &y) {
  int xs[2], ys[2];
  if (gt911Touches(xs, ys, 1) < 1) return false;
  x = xs[0];
  y = ys[0];
  return true;
}

void onTap(int x, int y) {
  if (otaBusy) return;
  if (geoEdit) {
    if (hit(x, y, 652, 8, 792, 44)) {
      geoEdit = 0;
      homeIgnore = true;
      goHome();
      return;
    }
    if (hit(x, y, 8, 8, 148, 44)) {
      geoEdit = 0;
      drawSettings();
      return;
    }
    if (geoEdit == 3) tapPlace(x, y);
    else tapGeo(x, y);
    return;
  }
  if (page != PG_SCOPE && page != PG_WIFI && hit(x, y, 652, 8, 792, 44)) {
    homeIgnore = true;
    goHome();
    return;
  }
  if (page != PG_SCOPE && hit(x, y, 8, 8, 148, 44)) {
    goBack();
    return;
  }
  if (page == PG_BOARD) {
    int x0, x1, x2, y0, y1;
    boardTabs(x0, x1, x2, y0, y1);
    if (hit(x, y, x0, y0, x1 - 8, y1)) {
      boardSide = 0;
      drawBoard();
      return;
    }
    if (hit(x, y, x1, y0, x2 - 8, y1)) {
      boardSide = 1;
      drawBoard();
      return;
    }
    return;
  }
  if (page == PG_SETTINGS) {
    tapSettings(x, y);
    return;
  }
  if (page == PG_ABOUT) {
    tapAbout(x, y);
    return;
  }
  if (page == PG_QUAKES || page == PG_QUSA || page == PG_QWORLD) {
    if (page == PG_QUAKES) {
      if (hit(x, y, 200, 52, 340, 92)) { openPage(PG_QUSA); return; }
      if (hit(x, y, 360, 52, 530, 92)) { openPage(PG_QWORLD); return; }
      if (y >= 128 && nQuakes) {
        int i = (y - 128) / 52;
        if (i >= 0 && i < nQuakes && y < 128 + i * 52 + 46) {
          qPick = i;
          openPage(PG_QFACT);
        }
      }
    } else if (page == PG_QUSA) {
      if (hit(x, y, 160, 52, 280, 92)) { openPage(PG_QUAKES); return; }
      if (hit(x, y, 300, 52, 450, 92)) { openPage(PG_QWORLD); return; }
      int q = dotAt(x, y);
      if (q >= 0) { qPick = q; openPage(PG_QFACT); }
    } else {
      if (hit(x, y, 160, 52, 280, 92)) { openPage(PG_QUAKES); return; }
      if (hit(x, y, 300, 52, 420, 92)) { openPage(PG_QUSA); return; }
      int q = dotAt(x, y);
      if (q >= 0) { qPick = q; openPage(PG_QFACT); }
    }
    return;
  }
  if (page == PG_SKY) {
    if (hit(x, y, 20, 72, 390, 248)) openPage(PG_CLOCK);
    else if (hit(x, y, 410, 72, 780, 248))
      openPage(PG_LAUNCH);
    else if (hit(x, y, 20, 270, 390, 446)) {
      nightPage = 0;
      openPage(PG_NIGHT);
    } else if (hit(x, y, 410, 270, 780, 446))
      openPage(PG_ISS);
    return;
  }
  if (page == PG_NIGHT) {
    if (hit(x, y, 500, 44, 648, 80)) {
      int nPlanet = 0, nOther = 0;
      for (int i = 0; i < nSkyVis; i++) {
        if (!strcmp(skyVis[i].note, "planet")) nPlanet++;
        else nOther++;
      }
      if (nOther || nPlanet > 6) {
        nightPage = nightPage ? 0 : 1;
        drawNight();
      }
    }
    return;
  }
  if (page == PG_SCOPE) {
    if (hit(x, y, 482, 6, 722, 46)) {
      openPage(PG_CLOCK);
      return;
    }
    int hq = homeQuake();
    if (quakeAlerts && hq >= 0 && hit(x, y, 90, 48, 650, 84)) {
      quakeHomeMute = quakes[hq].when;
      savePrefs();
      qPick = hq;
      openPage(PG_QFACT);
      return;
    }
    if (y >= ZOOM_Y && y < MENU_Y) {
      if (x < 176) bumpZoom(1);
      else if (x > PW - 176) bumpZoom(-1);
      return;
    }
    if (y >= MENU_Y) {
      int b = x / (PW / 6);
      if (b > 5) b = 5;
      if (b == 0) openPage(PG_WX);
      else if (b == 1) openPage(PG_LIST);
      else if (b == 2) openPage(PG_FIELD);
      else if (b == 3) openPage(PG_BOARD);
      else if (b == 4) openPage(PG_QUAKES);
      else {
        setPane = 1;
        openPage(PG_SETTINGS);
      }
      return;
    }
    int i = planeAt(x, y);
    if (i >= 0) openDetail(i);
    return;
  }
  if (page == PG_LIST) {
    if (y > 48 && y < 440 && passingCount()) {
      int row = (y - 56) / 32;
      int idx = passingAt(listTop + row);
      if (idx >= 0) openDetail(idx);
    } else if (y >= 440 && passingCount()) {
      listTop = (listTop + 12 < passingCount()) ? listTop + 12 : 0;
      drawList();
    }
    return;
  }
  if (page == PG_FIELD) {
    if (y >= 440 && passingCount() > 7) {
      fieldTop = (fieldTop + 7 < passingCount()) ? fieldTop + 7 : 0;
      drawField();
    }
    return;
  }
  if (page != PG_WIFI) return;

  if (hit(x, y, 660, 8, 792, 44)) {
    startWifiScan();
    drawWifi();
    return;
  }
  if (hit(x, y, 8, 52, 64, 88) && wifiScanTop > 0) {
    wifiScanTop -= 2;
    if (wifiScanTop < 0) wifiScanTop = 0;
    drawWifi();
    return;
  }
  if (hit(x, y, 736, 52, 792, 88) && wifiScanTop + 2 < nWifiScan) {
    wifiScanTop += 2;
    drawWifi();
    return;
  }
  for (int i = 0; i < 2; i++) {
    int idx = wifiScanTop + i;
    if (idx >= nWifiScan) break;
    if (hit(x, y, 72 + i * 328, 52, 392 + i * 328, 88)) {
      strlcpy(wifiSsid, wifiScan[idx], sizeof(wifiSsid));
      wifiFocus = 1;
      wifiMsg[0] = 0;
      drawWifi();
      return;
    }
  }
  if (hit(x, y, 120, 100, 784, 140)) {
    wifiFocus = 0;
    drawWifi();
    return;
  }
  if (hit(x, y, 120, 148, 784, 188)) {
    wifiFocus = 1;
    drawWifi();
    return;
  }
  if (hit(x, y, 8, 436, 260, 472)) {
    applyWifiSave();
    return;
  }
  if (hit(x, y, 274, 436, 526, 472)) {
    clearWifi();
    wifiSsid[0] = wifiPass[0] = 0;
    strlcpy(wifiMsg, "wifi cleared", sizeof(wifiMsg));
    drawWifi();
    return;
  }
  if (hit(x, y, 540, 436, 792, 472)) {
    factoryReset();
    delay(200);
    ESP.restart();
    return;
  }
  if (hit(x, y, 8, 392, 128, 428)) {
    wifiShift = !wifiShift;
    wifiSym = false;
    drawWifi();
    return;
  }
  if (hit(x, y, 140, 392, 540, 428)) {
    wifiAppend(' ');
    drawWifi();
    return;
  }
  if (hit(x, y, 552, 392, 672, 428)) {
    wifiSym = !wifiSym;
    drawWifi();
    return;
  }
  if (hit(x, y, 722, 296, 792, 336)) {
    wifiDel();
    drawWifi();
    return;
  }
  const char *r0 = "1234567890";
  const char *r1 = wifiSym ? "!@#$%^&*()" : (wifiShift ? "QWERTYUIOP" : "qwertyuiop");
  const char *r2 = wifiSym ? "-_=+[]{};'" : (wifiShift ? "ASDFGHJKL" : "asdfghjkl");
  const char *r3 = wifiSym ? ",.<>/?\\|~`" : (wifiShift ? "ZXCVBNM.@-" : "zxcvbnm.@-");
  if (hitRow(x, y, r0, 200) || hitRow(x, y, r1, 248) || hitRow(x, y, r2, 296) || hitRow(x, y, r3, 344)) {
    drawWifi();
  }
}

void connectWifi() {
  loadPrefs();
  if (wifiSsid[0] == 0) {
    openWifi();
    lcdResetPulse();
    lcdResetPulse();
    drawWifi();
    return;
  }

  gfx->fillScreen(COL_BG);
  statusLine("linking");
#if CONFIG_LWIP_IPV6
  WiFi.enableIPv6(false);
#endif
  WiFi.mode(WIFI_STA);
  WiFi.begin(wifiSsid, wifiPass);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(50);
  wifiOk = wifiLinked();
  if (!wifiOk) {
    lcdResetPulse();
    lcdResetPulse();
    drawScope();
    return;
  }
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  WiFi.setDNS(IPAddress(1, 1, 1, 1), IPAddress(8, 8, 8, 8));
  applyHomeTz();
  lastFetch = 0;
  lastMapTry = 0;
  lastWx = 0;
  lastLaunch = 0;
  lcdResetPulse();
  lcdResetPulse();
  drawScope();
  lcdResetPulse();
  lcdResetPulse();
  drawScope();
  askNet(NET_MAP);
  askNet(NET_PLANES);
  askNet(NET_WX);
}

void setup() {
  Serial.begin(115200);
  boardIoBegin();

  static uint8_t *screenGapBefore = nullptr;
  static uint8_t *screenGapAfter = nullptr;
  if (!screenGapBefore) screenGapBefore = (uint8_t *)psAlloc(1024);
  rgbBus = new Arduino_ESP32RGBPanel(
      5, 3, 46, 7,
      1, 2, 42, 41, 40,
      39, 0, 45, 48, 47, 21,
      14, 38, 18, 17, 10,
      0, 8, 4, 8,
      0, 8, 4, 8,
      1, 12500000, false, 0, 0, 800 * 10);
  gfx = new Arduino_RGB_Display(PW, PH, rgbBus, 0, true);
  if (!gfx->begin()) {
    Serial.println("gfx begin failed");
    return;
  }
  if (!screenGapAfter) screenGapAfter = (uint8_t *)psAlloc(1024);
  gfx->setTextWrap(false);
  applyBl();

  httpLockInit();
  lastTouch = millis();
  if (!crumbs) {
    crumbs = (Crumb *)ps_malloc(sizeof(Crumb) * MAX_PLANES);
    if (crumbs) memset(crumbs, 0, sizeof(Crumb) * MAX_PLANES);
  }
  xTaskCreatePinnedToCore(netTask, "hfsnet", 32768, nullptr, 1, nullptr, 0);
  connectWifi();
  applyBl();
}

void loop() {
  pollWifiScan();
  int xs[2], ys[2];
  int nTouch = gt911Touches(xs, ys, 2);
  if (nTouch >= 2 && page == PG_SCOPE && ys[0] < ZOOM_Y && ys[1] < ZOOM_Y) {
    float d = hypotf((float)(xs[1] - xs[0]), (float)(ys[1] - ys[0]));
    if (pinchDist < 1) pinchDist = d;
    else if (d > pinchDist + 48) {
      bumpZoom(-1);
      pinchDist = d;
    } else if (d < pinchDist - 48) {
      bumpZoom(1);
      pinchDist = d;
    }
  } else {
    pinchDist = 0;
    if (nTouch == 0) {
      stormHeld = false;
      homeIgnore = false;
    } else if (nTouch == 1 && !homeIgnore) {
      bool onStorm = page == PG_SETTINGS && setPane == 0 && hit(xs[0], ys[0], 24, 384, 264, 420);
      uint32_t wait = (page == PG_WIFI || page == PG_SKY || page == PG_CLOCK || page == PG_LAUNCH ||
                       page == PG_NIGHT || page == PG_ISS)
                          ? 110UL
                          : 180UL;
      if (!(onStorm && stormHeld) && millis() - lastTouch > wait) {
        if (onStorm) stormHeld = true;
        lastTouch = millis();
        onTap(xs[0], ys[0]);
      }
    }
  }
  tickSweepIfDue();
  takeNetResult();
  if (otaBusy) {
    if (page == PG_ABOUT && millis() - lastOtaDraw > 400UL) {
      lastOtaDraw = millis();
      drawOtaStatus();
    }
    delay(8);
    return;
  }
  if (!wifiLinked()) {
    wifiOk = false;
    delay(8);
    return;
  }
  wifiOk = true;
  if (zoomNeed && millis() - zoomNeed > 900UL) {
    zoomNeed = 0;
    lastFetch = millis();
    if (mapOn && (mapNm <= 0 || mapNm != mapSpanNm())) {
      lastMapTry = millis();
      askNet(NET_MAP);
    }
    askNet(NET_PLANES);
  } else if (page == PG_DETAIL && selected >= 0 && selected < nPlanes &&
             !haveTowns(planes[selected]) && factsTries < 6 &&
             millis() - lastFactsTry > 8000UL) {
    askNet(NET_FACTS);
  } else if (page == PG_ISS && !issMapOk && !zoomNeed && millis() - lastIssMapTry > 4000UL) {
    lastIssMapTry = millis();
    askNet(NET_ISS_MAP);
  } else if (page == PG_SCOPE && mapOn && !mapOk && !zoomNeed && millis() - lastMapTry > 8000UL) {
    lastMapTry = millis();
    askNet(NET_MAP);
  } else if (page != PG_DETAIL && page != PG_SKY && page != PG_CLOCK && page != PG_LAUNCH &&
             !zoomNeed && millis() - lastFetch > 10000UL) {
    lastFetch = millis();
    askNet(NET_PLANES);
  }
  if (page == PG_BOARD && !netBusy && !netJob && millis() - lastBoardLook > 4000UL) {
    lastBoardLook = millis();
    int ix = boardWant();
    if (ix >= 0) {
      selected = ix;
      factsTries = 0;
      lastFactsTry = millis();
      askNet(NET_FACTS);
    }
  }
  if (page == PG_ISS && millis() - lastIssTry > 60000UL) {
    lastIssTry = millis();
    askNet(NET_ISS_MAP);
  }
  if (page == PG_ISS && issOk && lastIssPos && millis() - lastIssPos > 180000UL) {
    issOk = false;
    drawIss();
  }
  if (page == PG_WX && millis() - lastWx > 600000UL) askNet(NET_WX);
  if (wifiLinked() && clockNeedsWx() && millis() - lastWx > 8000UL) askNet(NET_WX);
  else if (page == PG_CLOCK && wifiLinked() && millis() - lastWx > 60000UL) askNet(NET_WX);
  else if (wifiLinked() && wxDue()) askNet(NET_WX);
  if (page == PG_LAUNCH &&
      ((!launchOk && millis() - lastLaunchTry > 8000UL) ||
       (launchOk && millis() - lastLaunch > 60000UL)))
    askNet(NET_LAUNCH);
  if (page == PG_NIGHT && (!lastAstro || millis() - lastAstro > 3600000UL)) {
    computeAstro();
    drawNight();
  }
  if (page == PG_SCOPE && mapOn && mapOk && !zoomNeed && millis() - lastMap > 1800000UL) {
    lastMapTry = millis();
    askNet(NET_MAP);
  }
  if (stormOn && mapOn && mapOk && !zoomNeed && millis() - lastStorm > 300000UL) askNet(NET_STORM);
  if (page == PG_SCOPE && wifiLinked() && (!lastQuake || millis() - lastQuake > 600000UL))
    askNet(NET_QUAKE);
  if ((page == PG_QUAKES || page == PG_QUSA || page == PG_QWORLD || page == PG_QFACT) &&
      wifiLinked() && lastQuake && millis() - lastQuake > 600000UL)
    askNet(NET_QUAKE);
  if (page == PG_QUSA && !usaFb && !usaTried && !netBusy) drawQuakeUsa();
  if (page == PG_QWORLD && !worldFb && !worldTried && !netBusy) drawQuakeWorld();
  if (page == PG_ISS && !issMapOk && !zoomNeed && millis() - lastIssMapTry > 8000UL) {
    lastIssMapTry = millis();
    askNet(NET_ISS_MAP);
  }
  if (page == PG_CLOCK && millis() - lastClock > 10000UL) {
    lastClock = millis();
    time_t now = 0;
    if (liveClock(&now)) {
      struct tm ti;
      localtime_r(&now, &ti);
      if (sunPaintDay >= 0 && ti.tm_yday != sunPaintDay) {
        sunPaintDay = ti.tm_yday;
        drawClock();
      } else {
        sunPaintDay = ti.tm_yday;
        paintClockTime();
      }
    } else paintClockTime();
  }
  if (page == PG_SCOPE && millis() - lastHomeClock > 15000UL) {
    lastHomeClock = millis();
    drawHomeClock();
    drawHomeQuake();
  }
  delay(8);
}
