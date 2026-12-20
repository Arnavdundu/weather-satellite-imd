#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shp_map.h"
#include "india_cartography.h"
#include "live_weather.h"

#define IDC_BTN_PROB          101
#define IDC_BTN_TOPO          102
#define IDC_BTN_SPI           103
#define IDC_BTN_TRIPTYCH      104
#define IDC_BTN_ZOOM_IN       105
#define IDC_BTN_ZOOM_OUT      106
#define IDC_BTN_RESET         107
#define IDC_BTN_LOAD_SHP      108
#define IDC_BTN_SAVE_BMP      109
#define IDC_BTN_PHYSIO        110
#define IDC_BTN_MONSOON_WD    111
#define IDC_BTN_MONSOON_ONSET 112
#define IDC_BTN_RADAR_WEATHER 113
#define IDC_BTN_RADAR_RAIN    114
#define IDC_BTN_RADAR_WIND    115
#define IDC_BTN_RADAR_TEMP    116

#define IDC_NAV_HOME       151
#define IDC_NAV_HAZARD     152
#define IDC_NAV_VULN       153
#define IDC_NAV_EBOOK      154
#define IDC_NAV_ABOUT      155
#define IDC_NAV_SUMMARY    156

#define IDC_CMB_PERIOD     170
#define IDC_CMB_MONTH      171
#define IDC_CMB_STATION    172

#define IDC_CTA_BASE       200
#define CTA_COUNT          10

#define IDT_UI_TICK_1S     1001
#define IDT_API_SYNC_120S  1002
#define WM_LIVE_WEATHER    (WM_APP + 42)
#define LIVE_SYNC_SEC      120

#define SIDEBAR_W          236
#define TELEMETRY_W        292
#define TOPBAR_H           74

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    int id;
    const char *label;
    COLORREF bg;
    int targetMode;
    const char *hazardCode;
    const char *severity;
    const char *note;
} CtaDef_t;

typedef struct {
    const char *name;
    double lon;
    double lat;
    double tempC;
    double tempMinC;
    double tempMaxC;
    double humidityPct;
    double windKmh;
    double windFromDeg;
    int weatherCode;
    double ppm;
    double co2Ppm;
    double coPpm;
    double rainfallMm;
    const char *dayType;
    int liveValid;
} StationTelemetry_t;

static const CtaDef_t g_ctaDefs[CTA_COUNT] = {
    { IDC_CTA_BASE + 0, "Extreme Rainfall",      RGB(24, 118, 178), 3, "RAIN", "LIVE", "Precipitation observation" },
    { IDC_CTA_BASE + 1, "Weather Services",      RGB(59, 130, 246), 2, "WSVC", "LIVE", "SW Monsoon Onset & Withdrawal" },
    { IDC_CTA_BASE + 2, "Dust Storm",            RGB(186, 134, 24), 1, "DUST", "LIVE", "Particulate & wind check" },
    { IDC_CTA_BASE + 3, "HailStorm",             RGB(217, 119, 6),  0, "HAIL", "LIVE", "Hail-core WMO code check" },
    { IDC_CTA_BASE + 4, "Fog",                   RGB(120, 130, 145), 2, "FOG",  "LIVE", "Humidity & visibility check" },
    { IDC_CTA_BASE + 5, "Drought (AAI)",         RGB(46, 125, 50),  1, "DRGT", "LIVE", "Moisture deficit check" },
    { IDC_CTA_BASE + 6, "Weather Radar",         RGB(15, 76, 129),  2, "RADR", "LIVE", "Weather / Rain / Wind / Temp" },
    { IDC_CTA_BASE + 7, "Climate Vulnerability", RGB(15, 118, 110), 3, "VULN", "LIVE", "Current station exposure" },
    { IDC_CTA_BASE + 8, "AWS / ARG Network",     RGB(63, 157, 207), 2, "AWS",  "LIVE", "Automated station feed" },
    { IDC_CTA_BASE + 9, "SASCOF / RCC",          RGB(204, 153, 0),  0, "SAS",  "LIVE", "Current regional summary" }
};

static const char *g_periods[] = {
    "2026", "2025", "1961-2020", "1901-2019", "1951-2019",
    "2011-2020", "2001-2010", "1991-2000", "1981-1990", "1971-1980"
};

static const char *g_months[] = {
    "Current (Dec)", "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December"
};

double g_viewZoom   = 1.0;
double g_viewPanLon = 0.0;
double g_viewPanLat = 0.0;

void shp_map_set_view(double zoom, double panLon, double panLat) {
    g_viewZoom   = zoom;
    g_viewPanLon = panLon;
    g_viewPanLat = panLat;
}

void shp_map_reset_view(void) {
    g_viewZoom   = 1.0;
    g_viewPanLon = 0.0;
    g_viewPanLat = 0.0;
}

typedef struct {
    ShpMapCanvas_t canvas;
    HBITMAP fallbackBmp;
    int fallbackW;
    int fallbackH;
    int mode;
    int activeCta;
    int activeNav;
    int selectedStation;
    MonsoonOverlayMode_t monsoonOverlay;
    RadarOverlayMode_t radarOverlay;
    HWND btnMonsoonWd;
    HWND btnMonsoonOnset;
    HWND btnRadarWeather;
    HWND btnRadarRain;
    HWND btnRadarWind;
    HWND btnRadarTemp;
    char period[32];
    char month[24];
    double zoom;
    double panLon;
    double panLat;
    int dirty;
    int lastOk;
    HFONT fontTitle;
    HFONT fontSmall;
    HFONT fontCta;
    HFONT fontMono;
    HWND ctaButtons[CTA_COUNT];
    HWND cmbPeriod;
    HWND cmbMonth;
    HWND cmbStation;
    StationTelemetry_t baseTelemetry[LIVE_STATION_COUNT];
    IndiaStationOverlay_t stations[LIVE_STATION_COUNT];
    int stationCount;
    char shpPath[MAX_PATH];
    char statusMsg[512];
    int animPhase;
    int secUntilSync;
    LiveWeatherSnapshot_t liveSnap;
} GuiApp_t;

static int fileExists(const char *path) {
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

static void freeFallbackBmp(GuiApp_t *app) {
    if (app && app->fallbackBmp) {
        DeleteObject(app->fallbackBmp);
        app->fallbackBmp = NULL;
        app->fallbackW = 0;
        app->fallbackH = 0;
    }
}

static void saveHbitmapAsBmp(HBITMAP hbmp, const char *path) {
    if (!hbmp || !path) return;
    BITMAP bm;
    if (GetObjectA(hbmp, sizeof(bm), &bm) != sizeof(bm)) return;

    HDC hdc = GetDC(NULL);
    if (!hdc) return;

    BITMAPINFOHEADER bi;
    memset(&bi, 0, sizeof(bi));
    bi.biSize = sizeof(bi);
    bi.biWidth = bm.bmWidth;
    bi.biHeight = -bm.bmHeight;
    bi.biPlanes = 1;
    bi.biBitCount = 24;
    bi.biCompression = BI_RGB;

    DWORD rowBytes = (DWORD)(((bm.bmWidth * 3 + 3) / 4) * 4);
    DWORD imgSize = rowBytes * (DWORD)bm.bmHeight;
    unsigned char *pixels = (unsigned char *)malloc(imgSize);
    if (!pixels) { ReleaseDC(NULL, hdc); return; }

    if (GetDIBits(hdc, hbmp, 0, (UINT)bm.bmHeight, pixels, (BITMAPINFO *)&bi, DIB_RGB_COLORS)) {
        FILE *fp = fopen(path, "wb");
        if (fp) {
            BITMAPFILEHEADER bf;
            memset(&bf, 0, sizeof(bf));
            bf.bfType = 0x4D42;
            bf.bfOffBits = sizeof(bf) + sizeof(BITMAPINFOHEADER);
            bf.bfSize = bf.bfOffBits + imgSize;
            fwrite(&bf, 1, sizeof(bf), fp);
            fwrite(&bi, 1, sizeof(bi), fp);
            fwrite(pixels, 1, imgSize, fp);
            fclose(fp);
        }
    }
    free(pixels);
    ReleaseDC(NULL, hdc);
}

static const char *classifyDayFromLive(const StationTelemetry_t *st) {
    if (st->weatherCode >= 95) return "Thunderstorm";
    if (st->weatherCode == 45 || st->weatherCode == 48 || st->humidityPct >= 92.0) return "Fog / Mist";
    if (st->rainfallMm >= 15.0) return "Heavy Rain";
    if (st->rainfallMm > 0.2) return "Light Rain";
    if (st->windKmh >= 35.0) return "Windy / Gusty";
    if (st->tempC >= 35.0) return "Hot / Dry";
    if (st->tempC <= 18.0) return "Cool / Clear";
    return "Fair / Observed";
}

static void buildCtaStatusFromLive(int ctaIdx, const StationTelemetry_t *st,
                                    char *outStatus, size_t statusCap,
                                    char *outAdvisory, size_t advCap) {
    int hasHail      = (st->weatherCode == 96 || st->weatherCode == 99);
    int hasExtremeRn = (st->rainfallMm >= 64.5);
    int hasFog       = (st->weatherCode == 45 || st->weatherCode == 48 || (st->humidityPct >= 92.0 && st->windKmh < 8.0));
    int hasDust      = (st->ppm >= 250.0 && st->windKmh >= 25.0);

    switch (ctaIdx) {
        case 0:
            snprintf(outStatus, statusCap, "%s", hasExtremeRn ? "ALERT" : "NO EXTREME RAIN");
            snprintf(outAdvisory, advCap, "%.1f mm observed", st->rainfallMm);
            break;
        case 1:
            snprintf(outStatus, statusCap, "ACTIVE");
            snprintf(outAdvisory, advCap, "SW Monsoon Onset & Withdrawal");
            break;
        case 2:
            snprintf(outStatus, statusCap, "%s", hasDust ? "ALERT" : "NO DUST STORM");
            snprintf(outAdvisory, advCap, "PM %.0f / Wind %.1f", st->ppm, st->windKmh);
            break;
        case 3:
            snprintf(outStatus, statusCap, "%s", hasHail ? "ALERT" : "NO HAILSTORM");
            snprintf(outAdvisory, advCap, hasHail ? "Hail code %d" : "No hail reported", st->weatherCode);
            break;
        case 4:
            snprintf(outStatus, statusCap, "%s", hasFog ? "PRESENT" : "NO DENSE FOG");
            snprintf(outAdvisory, advCap, "RH %.0f%% / Wind %.1f", st->humidityPct, st->windKmh);
            break;
        case 5:
            snprintf(outStatus, statusCap, "%s", (st->rainfallMm < 0.5 && st->humidityPct < 35.0) ? "DRY" : "NORMAL");
            snprintf(outAdvisory, advCap, "Rain %.1f mm / RH %.0f%%", st->rainfallMm, st->humidityPct);
            break;
        case 6:
            snprintf(outStatus, statusCap, "LIVE RADAR");
            snprintf(outAdvisory, advCap, "Clouds / Rain / Wind / Temp");
            break;
        default:
            snprintf(outStatus, statusCap, "LIVE");
            snprintf(outAdvisory, advCap, "Live obs (WMO %d)", st->weatherCode);
            break;
    }
}

static void initStations(GuiApp_t *app) {
    static const StationTelemetry_t seed[LIVE_STATION_COUNT] = {
        /* Tier 1 */
        { "New Delhi",          77.2090, 28.6139, 16.7,  9.4, 22.8, 68.0, 11.2, 270.0, 0, 248.0, 512.0, 1.4, 0.0, "Cool / Clear",    0 },
        { "Mumbai",             72.8777, 19.0760, 30.8, 23.5, 33.1, 74.0, 18.6, 290.0, 1, 112.0, 438.0, 0.8, 0.0, "Fair / Observed", 0 },
        { "Bengaluru",          77.5946, 12.9716, 24.5, 16.2, 27.9, 58.0, 12.4, 110.0, 1,  84.0, 412.0, 0.5, 0.0, "Fair / Observed", 0 },
        { "Hyderabad",          78.4867, 17.3850, 26.8, 17.4, 30.2, 50.0, 10.6, 140.0, 0, 104.0, 428.0, 0.6, 0.0, "Fair / Observed", 0 },
        { "Chennai",            80.2707, 13.0827, 28.9, 22.9, 30.6, 79.0, 21.4,  65.0, 2,  88.0, 415.0, 0.5, 0.0, "Fair / Observed", 0 },
        { "Kolkata",            88.3639, 22.5726, 20.1, 14.6, 25.7, 71.0,  9.8, 310.0, 0, 184.0, 476.0, 1.1, 0.0, "Fair / Observed", 0 },
        { "Pune",               73.8567, 18.5204, 27.3, 15.2, 30.4, 52.0, 14.0, 260.0, 0,  96.0, 421.0, 0.6, 0.0, "Fair / Observed", 0 },
        { "Ahmedabad",          72.5714, 23.0225, 25.4, 13.8, 29.8, 44.0, 11.5, 300.0, 0, 138.0, 445.0, 0.9, 0.0, "Fair / Observed", 0 },
        /* Tier 2 */
        { "Jaipur",             75.7873, 26.9124, 21.2, 10.5, 25.6, 48.0, 10.2, 290.0, 0, 162.0, 458.0, 1.0, 0.0, "Fair / Observed", 0 },
        { "Surat",              72.8311, 21.1702, 28.6, 18.4, 32.1, 61.0, 13.8, 270.0, 0, 118.0, 434.0, 0.7, 0.0, "Fair / Observed", 0 },
        { "Lucknow",            80.9462, 26.8467, 17.8,  9.2, 23.4, 69.0,  8.6, 280.0, 0, 210.0, 488.0, 1.2, 0.0, "Cool / Clear",    0 },
        { "Kanpur",             80.3319, 26.4499, 18.1,  9.6, 23.9, 67.0,  9.1, 285.0, 0, 224.0, 496.0, 1.3, 0.0, "Fair / Observed", 0 },
        { "Nagpur",             79.0882, 21.1458, 24.9, 14.1, 28.8, 51.0,  9.4, 320.0, 0, 112.0, 430.0, 0.7, 0.0, "Fair / Observed", 0 },
        { "Indore",             75.8577, 22.7196, 23.4, 12.2, 27.6, 46.0, 11.8, 265.0, 0, 106.0, 424.0, 0.6, 0.0, "Fair / Observed", 0 },
        { "Bhopal",             77.4126, 23.2599, 22.6, 11.8, 26.9, 53.0, 10.1, 275.0, 0, 118.0, 432.0, 0.7, 0.0, "Fair / Observed", 0 },
        { "Patna",              85.1376, 25.5941, 18.9, 11.4, 24.2, 72.0,  8.2, 300.0, 0, 236.0, 502.0, 1.3, 0.0, "Fair / Observed", 0 },
        { "Vadodara",           73.1812, 22.3072, 26.2, 14.6, 30.4, 49.0, 10.9, 295.0, 0, 122.0, 438.0, 0.7, 0.0, "Fair / Observed", 0 },
        { "Coimbatore",         76.9558, 11.0168, 26.4, 19.2, 30.1, 68.0, 14.2,  80.0, 1,  78.0, 408.0, 0.4, 0.0, "Fair / Observed", 0 },
        { "Kochi",              76.2673,  9.9312, 29.1, 23.8, 32.0, 78.0, 12.5, 240.0, 1,  68.0, 404.0, 0.4, 0.0, "Fair / Observed", 0 },
        { "Visakhapatnam",      83.2185, 17.6868, 27.6, 21.4, 30.2, 73.0, 16.4,  60.0, 1,  94.0, 418.0, 0.5, 0.0, "Fair / Observed", 0 },
        { "Chandigarh",         76.7794, 30.7333, 15.6,  8.1, 21.4, 64.0,  9.5, 310.0, 0, 156.0, 452.0, 0.9, 0.0, "Cool / Clear",    0 },
        { "Bhubaneswar",        85.8245, 20.2961, 24.8, 16.9, 28.9, 68.0, 11.2,  45.0, 0, 114.0, 428.0, 0.6, 0.0, "Fair / Observed", 0 },
        { "Thiruvananthapuram", 76.9366,  8.5241, 28.8, 23.6, 31.8, 79.0, 13.0, 220.0, 1,  64.0, 402.0, 0.4, 0.0, "Fair / Observed", 0 },
        { "Guwahati",           91.7362, 26.1445, 19.4, 12.8, 24.6, 76.0,  7.4,  90.0, 1, 128.0, 440.0, 0.7, 0.0, "Fair / Observed", 0 },
        { "Ranchi",             85.3096, 23.3441, 19.8, 11.2, 24.8, 62.0,  9.0, 305.0, 0, 124.0, 436.0, 0.7, 0.0, "Fair / Observed", 0 },
        { "Raipur",             81.6296, 21.2514, 24.1, 14.5, 28.2, 55.0,  8.8,  40.0, 0, 132.0, 442.0, 0.8, 0.0, "Fair / Observed", 0 },
        { "Dehradun",           78.0322, 30.3165, 15.2,  7.4, 21.0, 66.0,  7.8, 320.0, 0, 108.0, 422.0, 0.6, 0.0, "Cool / Clear",    0 },
        { "Amritsar",           74.8723, 31.6340, 14.4,  6.8, 20.6, 70.0,  8.9, 315.0, 0, 196.0, 474.0, 1.1, 0.0, "Cool / Clear",    0 },
        { "Varanasi",           82.9739, 25.3176, 18.4, 10.1, 23.8, 70.0,  8.5, 290.0, 0, 218.0, 492.0, 1.2, 0.0, "Fair / Observed", 0 },
        { "Agra",               78.0081, 27.1767, 17.6,  8.9, 23.2, 66.0,  9.8, 285.0, 0, 204.0, 482.0, 1.1, 0.0, "Cool / Clear",    0 },
        { "Nashik",             73.7898, 19.9975, 25.1, 13.4, 29.0, 50.0, 12.2, 270.0, 0,  92.0, 418.0, 0.5, 0.0, "Fair / Observed", 0 },
        { "Madurai",            78.1198,  9.9252, 28.4, 21.8, 31.9, 72.0, 15.1,  55.0, 1,  82.0, 410.0, 0.5, 0.0, "Fair / Observed", 0 },
        { "Mysuru",             76.6394, 12.2958, 24.8, 16.8, 28.4, 60.0, 11.4, 105.0, 0,  76.0, 408.0, 0.4, 0.0, "Fair / Observed", 0 },
        { "Vijayawada",         80.6480, 16.5062, 27.9, 20.6, 31.2, 69.0, 13.2,  70.0, 1, 102.0, 424.0, 0.6, 0.0, "Fair / Observed", 0 },
        { "Srinagar",           74.7973, 34.0837,  5.4, -1.2, 10.8, 74.0,  6.2, 330.0, 0,  72.0, 406.0, 0.4, 0.0, "Cool / Clear",    0 }
    };

    app->stationCount = LIVE_STATION_COUNT;
    for (int i = 0; i < LIVE_STATION_COUNT; i++) {
        app->baseTelemetry[i] = seed[i];
        memset(&app->stations[i], 0, sizeof(app->stations[i]));
        app->stations[i].name = seed[i].name;
        app->stations[i].lon = seed[i].lon;
        app->stations[i].lat = seed[i].lat;
        app->stations[i].rec.tempMaxC = seed[i].tempMaxC;
        app->stations[i].rec.rainfallMm = seed[i].rainfallMm;
        app->stations[i].valid = 1;
    }
}

static void applyLiveSnapshotToStations(GuiApp_t *app) {
    live_weather_get_snapshot(&app->liveSnap);
    for (int i = 0; i < app->stationCount && i < LIVE_STATION_COUNT; i++) {
        const LiveStationData_t *ls = &app->liveSnap.stations[i];
        if (!ls->valid) continue;
        for (int j = 0; j < app->stationCount; j++) {
            if (_stricmp(app->baseTelemetry[j].name, ls->name) == 0) {
                app->baseTelemetry[j].tempC = ls->tempC;
                app->baseTelemetry[j].tempMinC = ls->tempC - 3.5;
                app->baseTelemetry[j].tempMaxC = ls->tempC + 3.0;
                app->baseTelemetry[j].humidityPct = ls->humidityPct;
                app->baseTelemetry[j].windKmh = ls->windKmh;
                app->baseTelemetry[j].rainfallMm = ls->rainMm;
                app->baseTelemetry[j].weatherCode = ls->weatherCode;
                app->baseTelemetry[j].liveValid = 1;
                app->baseTelemetry[j].dayType = classifyDayFromLive(&app->baseTelemetry[j]);
                break;
            }
        }
    }
}

static StationTelemetry_t computeActiveTelemetry(const GuiApp_t *app, int idx) {
    StationTelemetry_t st = app->baseTelemetry[idx];
    st.dayType = classifyDayFromLive(&st);
    return st;
}

static void syncStationOverlays(GuiApp_t *app) {
    for (int i = 0; i < app->stationCount; i++) {
        StationTelemetry_t st = computeActiveTelemetry(app, i);
        app->stations[i].rec.tempMaxC = st.tempC;
        app->stations[i].rec.rainfallMm = st.rainfallMm;
    }
}

static IndiaMapMode_t mapModeFromGuiMode(int guiMode) {
    switch (guiMode) {
        case 1:  return INDIA_MAP_TOPOGRAPHY;
        case 2:  return INDIA_MAP_MONSOON;
        case 3:  return INDIA_MAP_TRIPTYCH;
        case 4:  return INDIA_MAP_PHYSIOGRAPHY;
        default: return INDIA_MAP_TERRITORIAL;
    }
}

static void resolveShpPath(char *out, size_t outCap) {
    static const char *candidates[] = {
        "india_boundary.shp",
        "data\\india_boundary.shp",
        "data\\india_states.shp",
        "data\\india_districts.shp",
        "data\\india.shp",
        "..\\data\\india_boundary.shp",
    };
    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        if (fileExists(candidates[i])) {
            snprintf(out, outCap, "%s", candidates[i]);
            return;
        }
    }
    snprintf(out, outCap, "data\\india_boundary.shp");
}

static void pickShpFile(HWND hwnd, GuiApp_t *app) {
    char buf[MAX_PATH] = {0};
    snprintf(buf, sizeof(buf), "%s", app->shpPath);

    OPENFILENAMEA ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = "Shapefiles (*.shp)\0*.shp\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;

    if (GetOpenFileNameA(&ofn)) {
        snprintf(app->shpPath, sizeof(app->shpPath), "%s", buf);
        app->dirty = 1;
    }
}

static void layoutSidebar(GuiApp_t *app, HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int availH = (rc.bottom - rc.top) - (TOPBAR_H + 54);
    if (availH < 240) availH = 240;

    int gap = 5;
    int btnH = (availH - gap * (CTA_COUNT - 1)) / CTA_COUNT;
    if (btnH < 26) btnH = 26;
    if (btnH > 44) btnH = 44;

    for (int i = 0; i < CTA_COUNT; i++) {
        if (app->ctaButtons[i]) {
            int y = TOPBAR_H + 28 + i * (btnH + gap);
            MoveWindow(app->ctaButtons[i], 12, y, SIDEBAR_W - 20, btnH, TRUE);
        }
    }
}

static void renderFallbackCartography(GuiApp_t *app, HWND hwnd, int w, int h) {
    freeFallbackBmp(app);
    syncStationOverlays(app);

    HDC hdc = GetDC(hwnd);
    if (!hdc) return;

    HDC memDc = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    if (!memDc || !bmp) {
        if (memDc) DeleteDC(memDc);
        if (bmp) DeleteObject(bmp);
        ReleaseDC(hwnd, hdc);
        return;
    }

    HGDIOBJ oldBmp = SelectObject(memDc, bmp);
    RECT panel = { 0, 0, w, h };

    IndiaMapStyle_t style;
    memset(&style, 0, sizeof(style));
    style.mode = mapModeFromGuiMode(app->mode);
    style.showLabels = 1;
    style.showPhysiography = 0; /* Keep landform text labels hidden */
    style.monsoonOverlay = (app->activeCta == 1) ? app->monsoonOverlay : MONSOON_OVERLAY_NONE;
    style.radarOverlay   = (app->activeCta == 6) ? app->radarOverlay   : RADAR_OVERLAY_NONE;
    int yr = atoi(app->period);
    style.selectedYear = (yr >= 1900 && yr <= 2100) ? yr : 2026;
    style.animPhase = app->animPhase;
    style.fontLabel = app->fontTitle;
    style.fontSmall = app->fontSmall;
    style.shpCanvas = NULL;

    india_map_render_panel(memDc, panel, &style, app->stations, app->stationCount);

    SelectObject(memDc, oldBmp);
    DeleteDC(memDc);
    ReleaseDC(hwnd, hdc);

    app->fallbackBmp = bmp;
    app->fallbackW = w;
    app->fallbackH = h;
}

static void rebuildMap(GuiApp_t *app, HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int mapLeft = SIDEBAR_W + 12;
    int mapRight = rc.right - TELEMETRY_W - 18;
    int w = mapRight - mapLeft;
    int h = (rc.bottom - rc.top) - (TOPBAR_H + 34);
    if (w < 240) w = 240;
    if (h < 200) h = 200;

    syncStationOverlays(app);
    shp_map_set_view(app->zoom, app->panLon, app->panLat);

    int useReliefDirect = (app->mode == 1 || app->mode == 4 ||
                           (app->activeCta == 1 && app->monsoonOverlay != MONSOON_OVERLAY_NONE) ||
                           (app->activeCta == 6 && app->radarOverlay != RADAR_OVERLAY_NONE));
    if (!useReliefDirect && fileExists(app->shpPath)) {
        app->lastOk = shp_map_load_and_render(&app->canvas, app->shpPath, w, h, app->mode);
    } else {
        app->lastOk = 0;
    }
    app->dirty = 0;

    const CtaDef_t *cta = &g_ctaDefs[(app->activeCta >= 0 && app->activeCta < CTA_COUNT) ? app->activeCta : 0];
    StationTelemetry_t st = computeActiveTelemetry(app, app->selectedStation);

    char ctaStatus[32], advisory[96];
    buildCtaStatusFromLive(app->activeCta, &st, ctaStatus, sizeof(ctaStatus), advisory, sizeof(advisory));

    SYSTEMTIME nowSt;
    GetLocalTime(&nowSt);
    ULONGLONG nowMs = GetTickCount64();
    unsigned long ageSec = app->liveSnap.lastSyncTickMs
        ? (unsigned long)((nowMs - app->liveSnap.lastSyncTickMs) / 1000ULL)
        : 0UL;

    snprintf(app->statusMsg, sizeof(app->statusMsg),
             "LIVE %04u-%02u-%02u %02u:%02u:%02u (%s, age %lus, next %ds) | [%s: %s] %s: %.1fC | RH %.0f%% | Wind %.1f km/h | Rain %.1fmm | %s",
             nowSt.wYear, nowSt.wMonth, nowSt.wDay, nowSt.wHour, nowSt.wMinute, nowSt.wSecond,
             app->liveSnap.statusText, ageSec, app->secUntilSync,
             cta->label, ctaStatus, st.name, st.tempC, st.humidityPct, st.windKmh, st.rainfallMm, advisory);

    if (useReliefDirect || !(app->lastOk && app->canvas.loaded)) {
        renderFallbackCartography(app, hwnd, w, h);
    } else {
        freeFallbackBmp(app);
    }
}

static void drawMapViewport(HDC frameDc, RECT dst, const GuiApp_t *app) {
    int w = dst.right - dst.left;
    int h = dst.bottom - dst.top;
    if (w <= 16 || h <= 16) return;

    HBRUSH borderBr = CreateSolidBrush(RGB(203, 213, 225));
    FrameRect(frameDc, &dst, borderBr);
    DeleteObject(borderBr);

    RECT inner = { dst.left + 1, dst.top + 1, dst.right - 1, dst.bottom - 1 };
    int forceFallback = (app->mode == 1 || app->mode == 4 ||
                         (app->activeCta == 1 && app->monsoonOverlay != MONSOON_OVERLAY_NONE) ||
                         (app->activeCta == 6 && app->radarOverlay != RADAR_OVERLAY_NONE));
    if (!forceFallback && app->lastOk && app->canvas.loaded) {
        shp_map_blit(frameDc, &app->canvas, inner);
    } else if (app->fallbackBmp) {
        double zoom = (app->zoom > 0.1) ? app->zoom : 1.0;
        int sw = (int)(app->fallbackW / zoom);
        int sh = (int)(app->fallbackH / zoom);
        if (sw < 16) sw = 16;
        if (sh < 16) sh = 16;

        double uPan = app->panLon / (99.0 - 66.0);
        double vPan = -app->panLat / (38.0 - 6.0);
        int sx = (int)((app->fallbackW - sw) * 0.5 + uPan * app->fallbackW);
        int sy = (int)((app->fallbackH - sh) * 0.5 + vPan * app->fallbackH);
        if (sx < 0) sx = 0;
        if (sy < 0) sy = 0;
        if (sx + sw > app->fallbackW) sx = app->fallbackW - sw;
        if (sy + sh > app->fallbackH) sy = app->fallbackH - sh;

        HDC memDc = CreateCompatibleDC(frameDc);
        HGDIOBJ oldBmp = SelectObject(memDc, app->fallbackBmp);
        StretchBlt(frameDc, inner.left, inner.top, inner.right - inner.left, inner.bottom - inner.top,
                   memDc, sx, sy, sw, sh, SRCCOPY);
        SelectObject(memDc, oldBmp);
        DeleteDC(memDc);
    }

    const CtaDef_t *cta = &g_ctaDefs[(app->activeCta >= 0 && app->activeCta < CTA_COUNT) ? app->activeCta : 0];
    RECT badge = { inner.left + 10, inner.top + 10, inner.left + 330, inner.top + 36 };
    if (badge.right > inner.right - 10) badge.right = inner.right - 10;
    HBRUSH bb = CreateSolidBrush(RGB(15, 23, 42));
    FillRect(frameDc, &badge, bb);
    DeleteObject(bb);

    SetBkMode(frameDc, TRANSPARENT);
    SelectObject(frameDc, app->fontSmall ? app->fontSmall : GetStockObject(DEFAULT_GUI_FONT));
    SetTextColor(frameDc, RGB(255, 255, 255));
    char info[128];
    const char *modeName = (app->mode == 4) ? "Physiography" : ((app->mode == 1) ? "Land / Topo 2D" : cta->label);
    snprintf(info, sizeof(info), "%s | Zoom %.2fx | %s LIVE", modeName, app->zoom, app->period);
    RECT tr = { badge.left + 8, badge.top, badge.right - 8, badge.bottom };
    DrawTextA(frameDc, info, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void drawTelemetryPanel(HDC hdc, RECT panel, const GuiApp_t *app) {
    const CtaDef_t *cta = &g_ctaDefs[(app->activeCta >= 0 && app->activeCta < CTA_COUNT) ? app->activeCta : 0];
    StationTelemetry_t st = computeActiveTelemetry(app, app->selectedStation);

    char ctaStatus[32], advisory[96];
    buildCtaStatusFromLive(app->activeCta, &st, ctaStatus, sizeof(ctaStatus), advisory, sizeof(advisory));

    HBRUSH cardBg = CreateSolidBrush(RGB(255, 255, 255));
    HPEN border = CreatePen(PS_SOLID, 2, RGB(27, 54, 93));
    HGDIOBJ ob = SelectObject(hdc, cardBg);
    HGDIOBJ op = SelectObject(hdc, border);
    Rectangle(hdc, panel.left, panel.top, panel.right, panel.bottom);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(cardBg);
    DeleteObject(border);

    RECT hdr = { panel.left + 2, panel.top + 2, panel.right - 2, panel.top + 30 };
    HBRUSH hb = CreateSolidBrush(RGB(27, 54, 93));
    FillRect(hdc, &hdr, hb);
    DeleteObject(hb);

    SetBkMode(hdc, TRANSPARENT);
    if (app->fontTitle) {
        SelectObject(hdc, app->fontTitle);
        SetTextColor(hdc, RGB(255, 255, 255));
        char title[96];
        snprintf(title, sizeof(title), "Live Weather (%s)", app->period);
        DrawTextA(hdc, title, -1, &hdr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    char rows[12][128];
    snprintf(rows[0],  sizeof(rows[0]),  "Station:        %s", st.name);
    snprintf(rows[1],  sizeof(rows[1]),  "Temperature:    %.1f C", st.tempC);
    snprintf(rows[2],  sizeof(rows[2]),  "Min / Max Temp: %.1f / %.1f C", st.tempMinC, st.tempMaxC);
    snprintf(rows[3],  sizeof(rows[3]),  "Humidity:       %.1f %%", st.humidityPct);
    snprintf(rows[4],  sizeof(rows[4]),  "Wind Speed:     %.1f km/h", st.windKmh);
    snprintf(rows[5],  sizeof(rows[5]),  "Rainfall:       %.1f mm", st.rainfallMm);
    snprintf(rows[6],  sizeof(rows[6]),  "Particulate:    %.0f PPM", st.ppm);
    snprintf(rows[7],  sizeof(rows[7]),  "CO2 Level:      %.0f ppm", st.co2Ppm);
    snprintf(rows[8],  sizeof(rows[8]),  "CO Level:       %.1f ppm", st.coPpm);
    snprintf(rows[9],  sizeof(rows[9]),  "Type of Day:    %s", st.dayType);
    snprintf(rows[10], sizeof(rows[10]), "%-10s %s", cta->hazardCode, ctaStatus);
    snprintf(rows[11], sizeof(rows[11]), "Obs Check:      %s", advisory);

    int y = panel.top + 38;
    for (int i = 0; i < 12; i++) {
        RECT r = { panel.left + 8, y, panel.right - 8, y + 32 };
        COLORREF rowFill = (i == 10) ? RGB(224, 242, 254) : ((i % 2 == 0) ? RGB(248, 250, 252) : RGB(241, 245, 249));
        HBRUSH rb = CreateSolidBrush(rowFill);
        FillRect(hdc, &r, rb);
        DeleteObject(rb);
        FrameRect(hdc, &r, (HBRUSH)GetStockObject(GRAY_BRUSH));

        SelectObject(hdc, app->fontMono ? app->fontMono : app->fontSmall);
        SetTextColor(hdc, (i == 9) ? RGB(15, 118, 110) : ((i == 10) ? RGB(27, 54, 93) : RGB(15, 23, 42)));
        RECT tr = { r.left + 6, r.top, r.right - 6, r.bottom };
        DrawTextA(hdc, rows[i], -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        y += 37;
    }
}

static void drawOwnerCtaButton(const DRAWITEMSTRUCT *dis, const GuiApp_t *app) {
    int idx = (int)(dis->CtlID - IDC_CTA_BASE);
    if (idx < 0 || idx >= CTA_COUNT) return;

    COLORREF bg = g_ctaDefs[idx].bg;
    if (idx == app->activeCta) bg = RGB(15, 23, 42);
    if (dis->itemState & ODS_SELECTED) {
        bg = RGB((GetRValue(bg) * 4) / 5, (GetGValue(bg) * 4) / 5, (GetBValue(bg) * 4) / 5);
    }

    HBRUSH br = CreateSolidBrush(bg);
    FillRect(dis->hDC, &dis->rcItem, br);
    DeleteObject(br);

    if (idx == app->activeCta) {
        RECT accent = { dis->rcItem.left, dis->rcItem.top, dis->rcItem.left + 5, dis->rcItem.bottom };
        HBRUSH ab = CreateSolidBrush(RGB(250, 204, 21));
        FillRect(dis->hDC, &accent, ab);
        DeleteObject(ab);
    }

    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, RGB(255, 255, 255));
    HGDIOBJ oldFont = app->fontCta ? SelectObject(dis->hDC, app->fontCta) : NULL;

    RECT textRc = dis->rcItem;
    textRc.left += 12;
    textRc.right -= 8;
    DrawTextA(dis->hDC, g_ctaDefs[idx].label, -1, &textRc,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    if (oldFont) SelectObject(dis->hDC, oldFont);
}

static void showRadarSubButtons(GuiApp_t *app, int show) {
    int cmd = show ? SW_SHOW : SW_HIDE;
    ShowWindow(app->btnRadarWeather, cmd);
    ShowWindow(app->btnRadarRain,    cmd);
    ShowWindow(app->btnRadarWind,    cmd);
    ShowWindow(app->btnRadarTemp,    cmd);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    GuiApp_t *app = (GuiApp_t *)GetWindowLongPtrA(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_CREATE: {
            app = (GuiApp_t *)calloc(1, sizeof(GuiApp_t));
            if (!app) return -1;
            app->mode = 1;
            app->activeCta = 5; /* Default to Drought (AAI) or 0 */
            app->activeNav = 1;
            app->selectedStation = 0;
            app->monsoonOverlay = MONSOON_OVERLAY_NONE;
            app->radarOverlay = RADAR_OVERLAY_NONE;
            snprintf(app->period, sizeof(app->period), "%s", g_periods[0]);
            snprintf(app->month, sizeof(app->month), "%s", g_months[0]);
            app->zoom = 1.0;
            app->panLon = 0.0;
            app->panLat = 0.0;
            app->dirty = 1;
            app->animPhase = 0;
            app->secUntilSync = LIVE_SYNC_SEC;
            shp_map_reset_view();
            initStations(app);
            resolveShpPath(app->shpPath, sizeof(app->shpPath));

            app->fontTitle = CreateFontA(-14, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
            app->fontSmall = CreateFontA(-12, 0, 0, 0, FW_NORMAL,   0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
            app->fontCta   = CreateFontA(-13, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
            app->fontMono  = CreateFontA(-12, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Consolas");

            SetWindowLongPtrA(hwnd, GWLP_USERDATA, (LONG_PTR)app);

            CreateWindowA("BUTTON", "Home",           WS_CHILD|WS_VISIBLE,  12, 8,  68, 24, hwnd, (HMENU)IDC_NAV_HOME, NULL, NULL);
            CreateWindowA("BUTTON", "Climate Hazard", WS_CHILD|WS_VISIBLE,  86, 8, 118, 24, hwnd, (HMENU)IDC_NAV_HAZARD, NULL, NULL);
            CreateWindowA("BUTTON", "Climate Vuln.",  WS_CHILD|WS_VISIBLE, 210, 8, 116, 24, hwnd, (HMENU)IDC_NAV_VULN, NULL, NULL);
            CreateWindowA("BUTTON", "e-Book",         WS_CHILD|WS_VISIBLE, 332, 8,  72, 24, hwnd, (HMENU)IDC_NAV_EBOOK, NULL, NULL);
            CreateWindowA("BUTTON", "About Atlas",    WS_CHILD|WS_VISIBLE, 410, 8,  98, 24, hwnd, (HMENU)IDC_NAV_ABOUT, NULL, NULL);
            CreateWindowA("BUTTON", "Summary",        WS_CHILD|WS_VISIBLE, 514, 8,  82, 24, hwnd, (HMENU)IDC_NAV_SUMMARY, NULL, NULL);

            app->cmbPeriod = CreateWindowA("COMBOBOX", NULL, WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST,
                                           612, 8, 114, 200, hwnd, (HMENU)IDC_CMB_PERIOD, NULL, NULL);
            for (size_t i = 0; i < sizeof(g_periods)/sizeof(g_periods[0]); i++) {
                SendMessageA(app->cmbPeriod, CB_ADDSTRING, 0, (LPARAM)g_periods[i]);
            }
            SendMessageA(app->cmbPeriod, CB_SETCURSEL, 0, 0);

            app->cmbMonth = CreateWindowA("COMBOBOX", NULL, WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST,
                                          732, 8, 116, 240, hwnd, (HMENU)IDC_CMB_MONTH, NULL, NULL);
            for (size_t i = 0; i < sizeof(g_months)/sizeof(g_months[0]); i++) {
                SendMessageA(app->cmbMonth, CB_ADDSTRING, 0, (LPARAM)g_months[i]);
            }
            SendMessageA(app->cmbMonth, CB_SETCURSEL, 0, 0);

            app->cmbStation = CreateWindowA("COMBOBOX", NULL, WS_CHILD|WS_VISIBLE|WS_VSCROLL|CBS_DROPDOWNLIST,
                                            854, 8, 156, 420, hwnd, (HMENU)IDC_CMB_STATION, NULL, NULL);
            for (int i = 0; i < app->stationCount; i++) {
                SendMessageA(app->cmbStation, CB_ADDSTRING, 0, (LPARAM)app->baseTelemetry[i].name);
            }
            SendMessageA(app->cmbStation, CB_SETCURSEL, 0, 0);

            int topX = SIDEBAR_W + 12;
            CreateWindowA("BUTTON", "Prob Rain",    WS_CHILD|WS_VISIBLE, topX +   0, 40, 84, 26, hwnd, (HMENU)IDC_BTN_PROB, NULL, NULL);
            CreateWindowA("BUTTON", "Land/Topo",    WS_CHILD|WS_VISIBLE, topX +  90, 40, 84, 26, hwnd, (HMENU)IDC_BTN_TOPO, NULL, NULL);
            CreateWindowA("BUTTON", "SPI/AAI",      WS_CHILD|WS_VISIBLE, topX + 180, 40, 84, 26, hwnd, (HMENU)IDC_BTN_SPI, NULL, NULL);
            CreateWindowA("BUTTON", "Triptych",     WS_CHILD|WS_VISIBLE, topX + 270, 40, 84, 26, hwnd, (HMENU)IDC_BTN_TRIPTYCH, NULL, NULL);
            CreateWindowA("BUTTON", "Physiography", WS_CHILD|WS_VISIBLE, topX + 360, 40, 96, 26, hwnd, (HMENU)IDC_BTN_PHYSIO, NULL, NULL);
            CreateWindowA("BUTTON", "Zoom +",       WS_CHILD|WS_VISIBLE, topX + 464, 40, 66, 26, hwnd, (HMENU)IDC_BTN_ZOOM_IN, NULL, NULL);
            CreateWindowA("BUTTON", "Zoom -",       WS_CHILD|WS_VISIBLE, topX + 536, 40, 66, 26, hwnd, (HMENU)IDC_BTN_ZOOM_OUT, NULL, NULL);
            CreateWindowA("BUTTON", "Reset",        WS_CHILD|WS_VISIBLE, topX + 608, 40, 66, 26, hwnd, (HMENU)IDC_BTN_RESET, NULL, NULL);
            CreateWindowA("BUTTON", "Load .SHP",    WS_CHILD|WS_VISIBLE, topX + 680, 40, 82, 26, hwnd, (HMENU)IDC_BTN_LOAD_SHP, NULL, NULL);
            CreateWindowA("BUTTON", "Save BMP",     WS_CHILD|WS_VISIBLE, topX + 768, 40, 82, 26, hwnd, (HMENU)IDC_BTN_SAVE_BMP, NULL, NULL);

            app->btnMonsoonWd = CreateWindowA("BUTTON", "Withdrawal of SW Monsoon",
                                              WS_CHILD | BS_PUSHBUTTON,
                                              topX + 858, 40, 185, 26, hwnd, (HMENU)IDC_BTN_MONSOON_WD, NULL, NULL);
            app->btnMonsoonOnset = CreateWindowA("BUTTON", "Onset of SW Monsoon",
                                                 WS_CHILD | BS_PUSHBUTTON,
                                                 topX + 1049, 40, 165, 26, hwnd, (HMENU)IDC_BTN_MONSOON_ONSET, NULL, NULL);

            app->btnRadarWeather = CreateWindowA("BUTTON", "Weather Radar",
                                                 WS_CHILD | BS_PUSHBUTTON,
                                                 topX + 858, 40, 110, 26, hwnd, (HMENU)IDC_BTN_RADAR_WEATHER, NULL, NULL);
            app->btnRadarRain    = CreateWindowA("BUTTON", "Rain Radar",
                                                 WS_CHILD | BS_PUSHBUTTON,
                                                 topX + 972, 40, 92, 26, hwnd, (HMENU)IDC_BTN_RADAR_RAIN, NULL, NULL);
            app->btnRadarWind    = CreateWindowA("BUTTON", "Wind Radar",
                                                 WS_CHILD | BS_PUSHBUTTON,
                                                 topX + 1068, 40, 92, 26, hwnd, (HMENU)IDC_BTN_RADAR_WIND, NULL, NULL);
            app->btnRadarTemp    = CreateWindowA("BUTTON", "Temp Radar",
                                                 WS_CHILD | BS_PUSHBUTTON,
                                                 topX + 1164, 40, 92, 26, hwnd, (HMENU)IDC_BTN_RADAR_TEMP, NULL, NULL);

            for (int i = 0; i < CTA_COUNT; i++) {
                app->ctaButtons[i] = CreateWindowA(
                    "BUTTON", g_ctaDefs[i].label,
                    WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                    12, TOPBAR_H + 28 + i * 38, SIDEBAR_W - 20, 34,
                    hwnd, (HMENU)(INT_PTR)g_ctaDefs[i].id, NULL, NULL
                );
            }
            layoutSidebar(app, hwnd);

            live_weather_init(hwnd, WM_LIVE_WEATHER);
            applyLiveSnapshotToStations(app);
            SetTimer(hwnd, IDT_UI_TICK_1S, 1000, NULL);
            SetTimer(hwnd, IDT_API_SYNC_120S, LIVE_SYNC_SEC * 1000, NULL);
            live_weather_trigger_sync();
            return 0;
        }
        case WM_TIMER: {
            if (!app) break;
            if (wParam == IDT_UI_TICK_1S) {
                app->animPhase++;
                if (app->secUntilSync > 0) app->secUntilSync--;
                if (app->mode == 2) app->dirty = 1;
                RECT clientRc;
                GetClientRect(hwnd, &clientRc);
                RECT statusRc = { 12, clientRc.bottom - 26, clientRc.right - 12, clientRc.bottom };
                InvalidateRect(hwnd, &statusRc, FALSE);
                if (app->mode == 2) {
                    RECT mapRc = { SIDEBAR_W + 12, TOPBAR_H, clientRc.right - TELEMETRY_W - 18, clientRc.bottom - 28 };
                    InvalidateRect(hwnd, &mapRc, FALSE);
                }
                return 0;
            }
            if (wParam == IDT_API_SYNC_120S) {
                app->secUntilSync = LIVE_SYNC_SEC;
                live_weather_trigger_sync();
                return 0;
            }
            break;
        }
        case WM_LIVE_WEATHER: {
            if (!app) break;
            app->secUntilSync = LIVE_SYNC_SEC;
            applyLiveSnapshotToStations(app);
            app->dirty = 1;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case WM_DRAWITEM: {
            const DRAWITEMSTRUCT *dis = (const DRAWITEMSTRUCT *)lParam;
            if (app && dis && dis->CtlID >= IDC_CTA_BASE && dis->CtlID < IDC_CTA_BASE + CTA_COUNT) {
                drawOwnerCtaButton(dis, app);
                return TRUE;
            }
            break;
        }
        case WM_COMMAND: {
            if (!app) break;
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);

            if (id == IDC_CMB_PERIOD && code == CBN_SELCHANGE) {
                int sel = (int)SendMessageA(app->cmbPeriod, CB_GETCURSEL, 0, 0);
                if (sel >= 0) snprintf(app->period, sizeof(app->period), "%s", g_periods[sel]);
                app->dirty = 1;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (id == IDC_CMB_MONTH && code == CBN_SELCHANGE) {
                int sel = (int)SendMessageA(app->cmbMonth, CB_GETCURSEL, 0, 0);
                if (sel >= 0) snprintf(app->month, sizeof(app->month), "%s", g_months[sel]);
                app->dirty = 1;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (id == IDC_CMB_STATION && code == CBN_SELCHANGE) {
                int sel = (int)SendMessageA(app->cmbStation, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < app->stationCount) app->selectedStation = sel;
                app->dirty = 1;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            if (id >= IDC_CTA_BASE && id < IDC_CTA_BASE + CTA_COUNT) {
                int prevActive = app->activeCta;
                int idx = id - IDC_CTA_BASE;
                app->activeCta = idx;
                app->mode = g_ctaDefs[idx].targetMode;
                if (idx == 1) {
                    if (app->monsoonOverlay == MONSOON_OVERLAY_NONE) {
                        app->monsoonOverlay = MONSOON_OVERLAY_WITHDRAWAL;
                    }
                    app->radarOverlay = RADAR_OVERLAY_NONE;
                    ShowWindow(app->btnMonsoonWd, SW_SHOW);
                    ShowWindow(app->btnMonsoonOnset, SW_SHOW);
                    showRadarSubButtons(app, 0);
                } else if (idx == 6) {
                    if (app->radarOverlay == RADAR_OVERLAY_NONE) {
                        app->radarOverlay = RADAR_OVERLAY_WEATHER;
                    }
                    app->monsoonOverlay = MONSOON_OVERLAY_NONE;
                    ShowWindow(app->btnMonsoonWd, SW_HIDE);
                    ShowWindow(app->btnMonsoonOnset, SW_HIDE);
                    showRadarSubButtons(app, 1);
                } else {
                    app->monsoonOverlay = MONSOON_OVERLAY_NONE;
                    app->radarOverlay = RADAR_OVERLAY_NONE;
                    ShowWindow(app->btnMonsoonWd, SW_HIDE);
                    ShowWindow(app->btnMonsoonOnset, SW_HIDE);
                    showRadarSubButtons(app, 0);
                }
                app->dirty = 1;
                if (prevActive >= 0 && prevActive < CTA_COUNT && app->ctaButtons[prevActive])
                    InvalidateRect(app->ctaButtons[prevActive], NULL, FALSE);
                if (app->ctaButtons[idx])
                    InvalidateRect(app->ctaButtons[idx], NULL, FALSE);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            int prevActive = app->activeCta;
            switch (id) {
                case IDC_NAV_HOME:    app->activeNav = 0; app->activeCta = 8; app->mode = 0; app->dirty = 1; break;
                case IDC_NAV_HAZARD:  app->activeNav = 1; app->activeCta = 5; app->mode = 1; app->dirty = 1; break;
                case IDC_NAV_VULN:    app->activeNav = 2; app->activeCta = 7; app->mode = 3; app->dirty = 1; break;
                case IDC_NAV_EBOOK:   app->activeNav = 3; snprintf(app->statusMsg, sizeof(app->statusMsg), "IMD Hazard Atlas e-Book (2026)"); break;
                case IDC_NAV_ABOUT:   app->activeNav = 4; snprintf(app->statusMsg, sizeof(app->statusMsg), "CAUI Group, IMD Pune-05 (2026)"); break;
                case IDC_NAV_SUMMARY: app->activeNav = 5; app->activeCta = 0; app->mode = 3; app->dirty = 1; break;

                case IDC_BTN_PROB:     app->mode = 0; app->dirty = 1; break;
                case IDC_BTN_TOPO:     app->mode = 1; app->dirty = 1; break;
                case IDC_BTN_SPI:      app->mode = 2; app->dirty = 1; break;
                case IDC_BTN_TRIPTYCH: app->mode = 3; app->dirty = 1; break;
                case IDC_BTN_PHYSIO:   app->mode = 4; app->dirty = 1; break;
                case IDC_BTN_MONSOON_WD:
                    app->activeCta = 1;
                    app->mode = 2;
                    app->monsoonOverlay = MONSOON_OVERLAY_WITHDRAWAL;
                    app->radarOverlay = RADAR_OVERLAY_NONE;
                    app->dirty = 1;
                    break;
                case IDC_BTN_MONSOON_ONSET:
                    app->activeCta = 1;
                    app->mode = 2;
                    app->monsoonOverlay = MONSOON_OVERLAY_ONSET;
                    app->radarOverlay = RADAR_OVERLAY_NONE;
                    app->dirty = 1;
                    break;
                case IDC_BTN_RADAR_WEATHER:
                    app->activeCta = 6;
                    app->mode = 2;
                    app->radarOverlay = RADAR_OVERLAY_WEATHER;
                    app->monsoonOverlay = MONSOON_OVERLAY_NONE;
                    app->dirty = 1;
                    break;
                case IDC_BTN_RADAR_RAIN:
                    app->activeCta = 6;
                    app->mode = 2;
                    app->radarOverlay = RADAR_OVERLAY_RAIN;
                    app->monsoonOverlay = MONSOON_OVERLAY_NONE;
                    app->dirty = 1;
                    break;
                case IDC_BTN_RADAR_WIND:
                    app->activeCta = 6;
                    app->mode = 2;
                    app->radarOverlay = RADAR_OVERLAY_WIND;
                    app->monsoonOverlay = MONSOON_OVERLAY_NONE;
                    app->dirty = 1;
                    break;
                case IDC_BTN_RADAR_TEMP:
                    app->activeCta = 6;
                    app->mode = 2;
                    app->radarOverlay = RADAR_OVERLAY_TEMP;
                    app->monsoonOverlay = MONSOON_OVERLAY_NONE;
                    app->dirty = 1;
                    break;
                case IDC_BTN_ZOOM_IN:  app->zoom *= 1.25; if (app->zoom > 8.0) app->zoom = 8.0; app->dirty = 1; break;
                case IDC_BTN_ZOOM_OUT: app->zoom /= 1.25; if (app->zoom < 0.6) app->zoom = 0.6; app->dirty = 1; break;
                case IDC_BTN_RESET:
                    app->zoom = 1.0; app->panLon = 0.0; app->panLat = 0.0;
                    shp_map_reset_view();
                    app->dirty = 1;
                    break;
                case IDC_BTN_LOAD_SHP: pickShpFile(hwnd, app); break;
                case IDC_BTN_SAVE_BMP:
                    if (app->mode != 1 && app->mode != 4 && app->lastOk && app->canvas.loaded)
                        shp_map_save_bmp(&app->canvas, "imd_map_export.bmp");
                    else if (app->fallbackBmp)
                        saveHbitmapAsBmp(app->fallbackBmp, "imd_map_export.bmp");
                    break;
            }
            if (prevActive >= 0 && prevActive < CTA_COUNT && app->ctaButtons[prevActive])
                InvalidateRect(app->ctaButtons[prevActive], NULL, FALSE);
            if (app->activeCta >= 0 && app->activeCta < CTA_COUNT && app->ctaButtons[app->activeCta])
                InvalidateRect(app->ctaButtons[app->activeCta], NULL, FALSE);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            if (!app) break;
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (delta > 0) app->zoom *= 1.2;
            else if (delta < 0) app->zoom /= 1.2;
            if (app->zoom < 0.6) app->zoom = 0.6;
            if (app->zoom > 8.0) app->zoom = 8.0;
            app->dirty = 1;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case WM_KEYDOWN: {
            if (!app) break;
            double step = 2.0 / app->zoom;
            if (wParam == VK_LEFT)  { app->panLon -= step; app->dirty = 1; }
            if (wParam == VK_RIGHT) { app->panLon += step; app->dirty = 1; }
            if (wParam == VK_UP)    { app->panLat += step; app->dirty = 1; }
            if (wParam == VK_DOWN)  { app->panLat -= step; app->dirty = 1; }
            if (app->dirty) InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case WM_SIZE: {
            if (app) { layoutSidebar(app, hwnd); app->dirty = 1; }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;

            HDC frameDc = CreateCompatibleDC(hdc);
            HBITMAP frameBmp = CreateCompatibleBitmap(hdc, w > 0 ? w : 1, h > 0 ? h : 1);
            HGDIOBJ oldFrameBmp = SelectObject(frameDc, frameBmp);

            HBRUSH bg = CreateSolidBrush(RGB(241, 245, 249));
            FillRect(frameDc, &rc, bg);
            DeleteObject(bg);

            if (app) {
                RECT topStrip = { 0, 0, rc.right, 38 };
                HBRUSH tsb = CreateSolidBrush(RGB(20, 48, 86));
                FillRect(frameDc, &topStrip, tsb);
                DeleteObject(tsb);

                RECT sideHdr = { 12, TOPBAR_H, SIDEBAR_W - 8, TOPBAR_H + 24 };
                HBRUSH shb = CreateSolidBrush(RGB(27, 54, 93));
                FillRect(frameDc, &sideHdr, shb);
                DeleteObject(shb);
                if (app->fontTitle) {
                    SelectObject(frameDc, app->fontTitle);
                    SetBkMode(frameDc, TRANSPARENT);
                    SetTextColor(frameDc, RGB(255, 255, 255));
                    DrawTextA(frameDc, "Hazard Atlas CTAs (2026)", -1, &sideHdr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }

                if (app->dirty || (!app->canvas.loaded && !app->fallbackBmp)) {
                    rebuildMap(app, hwnd);
                }

                RECT dst = { SIDEBAR_W + 12, TOPBAR_H, rc.right - TELEMETRY_W - 18, rc.bottom - 28 };
                if (dst.right < dst.left + 200) dst.right = dst.left + 200;
                drawMapViewport(frameDc, dst, app);

                RECT telePanel = { rc.right - TELEMETRY_W - 10, TOPBAR_H, rc.right - 10, rc.bottom - 28 };
                drawTelemetryPanel(frameDc, telePanel, app);

                SYSTEMTIME nowSt;
                GetLocalTime(&nowSt);
                ULONGLONG nowMs = GetTickCount64();
                unsigned long ageSec = app->liveSnap.lastSyncTickMs
                    ? (unsigned long)((nowMs - app->liveSnap.lastSyncTickMs) / 1000ULL)
                    : 0UL;
                const CtaDef_t *cta = &g_ctaDefs[(app->activeCta >= 0 && app->activeCta < CTA_COUNT) ? app->activeCta : 0];
                StationTelemetry_t st = computeActiveTelemetry(app, app->selectedStation);
                char ctaStatus[32], advisory[96];
                buildCtaStatusFromLive(app->activeCta, &st, ctaStatus, sizeof(ctaStatus), advisory, sizeof(advisory));

                char liveStatus[512];
                snprintf(liveStatus, sizeof(liveStatus),
                         "LIVE %04u-%02u-%02u %02u:%02u:%02u (%s, age %lus, next %ds) | [%s: %s] %s: %.1fC | RH %.0f%% | Wind %.1f km/h | Rain %.1fmm",
                         nowSt.wYear, nowSt.wMonth, nowSt.wDay, nowSt.wHour, nowSt.wMinute, nowSt.wSecond,
                         app->liveSnap.statusText, ageSec, app->secUntilSync,
                         cta->label, ctaStatus, st.name, st.tempC, st.humidityPct, st.windKmh, st.rainfallMm);

                RECT statusRc = { 12, rc.bottom - 22, rc.right - 12, rc.bottom - 4 };
                SelectObject(frameDc, app->fontSmall ? app->fontSmall : GetStockObject(DEFAULT_GUI_FONT));
                SetBkMode(frameDc, TRANSPARENT);
                SetTextColor(frameDc, RGB(30, 41, 59));
                DrawTextA(frameDc, liveStatus, -1, &statusRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }

            BitBlt(hdc, 0, 0, w, h, frameDc, 0, 0, SRCCOPY);
            SelectObject(frameDc, oldFrameBmp);
            DeleteObject(frameBmp);
            DeleteDC(frameDc);

            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_DESTROY: {
            KillTimer(hwnd, IDT_UI_TICK_1S);
            KillTimer(hwnd, IDT_API_SYNC_120S);
            live_weather_shutdown();
            if (app) {
                shp_map_free(&app->canvas);
                freeFallbackBmp(app);
                if (app->fontTitle) DeleteObject(app->fontTitle);
                if (app->fontSmall) DeleteObject(app->fontSmall);
                if (app->fontCta)   DeleteObject(app->fontCta);
                if (app->fontMono)  DeleteObject(app->fontMono);
                free(app);
                SetWindowLongPtrA(hwnd, GWLP_USERDATA, 0);
            }
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;

    WNDCLASSA wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "ImdCartographyGui";
    RegisterClassA(&wc);

    HWND hwnd = CreateWindowA(
        "ImdCartographyGui",
        "IMD Pune - Hazard Atlas of India Viewer (2026 Live)",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, 1560, 860,
        NULL, NULL, hInstance, NULL
    );
    if (!hwnd) return 1;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return (int)msg.wParam;
}