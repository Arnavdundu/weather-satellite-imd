#include "live_weather.h"
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static CRITICAL_SECTION g_lock;
static int g_inited = 0;
static HWND g_notifyHwnd = NULL;
static UINT g_notifyMsg = 0;
static LiveWeatherSnapshot_t g_snap;

static const struct { const char *name; double lat; double lon; } kStations[LIVE_STATION_COUNT] = {
    /* Tier 1 */
    { "New Delhi",          28.6139, 77.2090 },
    { "Mumbai",             19.0760, 72.8777 },
    { "Bengaluru",          12.9716, 77.5946 },
    { "Hyderabad",          17.3850, 78.4867 },
    { "Chennai",            13.0827, 80.2707 },
    { "Kolkata",            22.5726, 88.3639 },
    { "Pune",               18.5204, 73.8567 },
    { "Ahmedabad",          23.0225, 72.5714 },
    /* Tier 2 */
    { "Jaipur",             26.9124, 75.7873 },
    { "Surat",              21.1702, 72.8311 },
    { "Lucknow",            26.8467, 80.9462 },
    { "Kanpur",             26.4499, 80.3319 },
    { "Nagpur",             21.1458, 79.0882 },
    { "Indore",             22.7196, 75.8577 },
    { "Bhopal",             23.2599, 77.4126 },
    { "Patna",              25.5941, 85.1376 },
    { "Vadodara",           22.3072, 73.1812 },
    { "Coimbatore",         11.0168, 76.9558 },
    { "Kochi",               9.9312, 76.2673 },
    { "Visakhapatnam",      17.6868, 83.2185 },
    { "Chandigarh",         30.7333, 76.7794 },
    { "Bhubaneswar",        20.2961, 85.8245 },
    { "Thiruvananthapuram",  8.5241, 76.9366 },
    { "Guwahati",           26.1445, 91.7362 },
    { "Ranchi",             23.3441, 85.3096 },
    { "Raipur",             21.2514, 81.6296 },
    { "Dehradun",           30.3165, 78.0322 },
    { "Amritsar",           31.6340, 74.8723 },
    { "Varanasi",           25.3176, 82.9739 },
    { "Agra",               27.1767, 78.0081 },
    { "Nashik",             19.9975, 73.7898 },
    { "Madurai",             9.9252, 78.1198 },
    { "Mysuru",             12.2958, 76.6394 },
    { "Vijayawada",         16.5062, 80.6480 },
    { "Srinagar",           34.0837, 74.7973 }
};

static void reset_station_table(void) {
    memset(&g_snap, 0, sizeof(g_snap));
    for (int i = 0; i < LIVE_STATION_COUNT; i++) {
        g_snap.stations[i].name = kStations[i].name;
        g_snap.stations[i].lat  = kStations[i].lat;
        g_snap.stations[i].lon  = kStations[i].lon;
    }
    snprintf(g_snap.statusText, sizeof(g_snap.statusText), "Waiting for initial sync...");
}

/* Extracts a double after `"key":` inside a JSON slice [start, end). */
static int json_extract_double(const char *start, const char *end, const char *key, double *out) {
    const char *p = start;
    size_t klen = strlen(key);
    while (p < end) {
        const char *hit = strstr(p, key);
        if (!hit || hit >= end) return 0;
        const char *colon = hit + klen;
        while (colon < end && (*colon == ' ' || *colon == '\t' || *colon == '"')) colon++;
        if (colon < end && *colon == ':') {
            colon++;
            while (colon < end && (*colon == ' ' || *colon == '\t')) colon++;
            char *next = NULL;
            double v = strtod(colon, &next);
            if (next != colon) {
                *out = v;
                return 1;
            }
        }
        p = hit + klen;
    }
    return 0;
}

/* Extracts a quoted string value after `"key":` inside [start, end). */
static int json_extract_str(const char *start, const char *end, const char *key, char *out, size_t outCap) {
    const char *hit = strstr(start, key);
    if (!hit || hit >= end) return 0;
    const char *colon = strchr(hit + strlen(key), ':');
    if (!colon || colon >= end) return 0;
    const char *q1 = strchr(colon + 1, '"');
    if (!q1 || q1 >= end) return 0;
    const char *q2 = strchr(q1 + 1, '"');
    if (!q2 || q2 > end) return 0;
    size_t n = (size_t)(q2 - (q1 + 1));
    if (n >= outCap) n = outCap - 1;
    memcpy(out, q1 + 1, n);
    out[n] = '\0';
    return 1;
}

/* Parses Open-Meteo multi-location JSON array ([{...,"current":{...}}, ...]). */
static int parse_open_meteo_response(const char *json, LiveStationData_t outStations[LIVE_STATION_COUNT]) {
    const char *cursor = json;
    int updated = 0;

    for (int i = 0; i < LIVE_STATION_COUNT; i++) {
        const char *curKey = strstr(cursor, "\"current\"");
        if (!curKey) break;
        const char *braceOpen = strchr(curKey, '{');
        if (!braceOpen) break;
        const char *braceClose = strchr(braceOpen, '}');
        if (!braceClose) break;

        double temp = 0.0, hum = 0.0, wind = 0.0, rain = 0.0, press = 0.0, wcode = 0.0;
        int okTemp = json_extract_double(braceOpen, braceClose, "\"temperature_2m\"", &temp);
        json_extract_double(braceOpen, braceClose, "\"relative_humidity_2m\"", &hum);
        json_extract_double(braceOpen, braceClose, "\"wind_speed_10m\"", &wind);
        json_extract_double(braceOpen, braceClose, "\"precipitation\"", &rain);
        json_extract_double(braceOpen, braceClose, "\"pressure_msl\"", &press);
        json_extract_double(braceOpen, braceClose, "\"weather_code\"", &wcode);
        json_extract_str(braceOpen, braceClose, "\"time\"",
                         outStations[i].modelTime, sizeof(outStations[i].modelTime));

        if (okTemp) {
            outStations[i].tempC       = temp;
            outStations[i].humidityPct = hum;
            outStations[i].windKmh     = wind;
            outStations[i].rainMm      = rain;
            outStations[i].pressureHpa = press;
            outStations[i].weatherCode = (int)wcode;
            outStations[i].valid       = 1;
            updated++;
        }
        cursor = braceClose + 1;
    }
    return updated;
}

static DWORD WINAPI fetch_worker(LPVOID unused) {
    (void)unused;

    static const wchar_t *kHost = L"api.open-meteo.com";

    char pathA[2048];
    size_t pos = (size_t)snprintf(pathA, sizeof(pathA), "/v1/forecast?latitude=");
    for (int i = 0; i < LIVE_STATION_COUNT && pos < sizeof(pathA) - 32; i++) {
        pos += (size_t)snprintf(pathA + pos, sizeof(pathA) - pos, "%s%.4f",
                                (i > 0) ? "," : "", kStations[i].lat);
    }
    pos += (size_t)snprintf(pathA + pos, sizeof(pathA) - pos, "&longitude=");
    for (int i = 0; i < LIVE_STATION_COUNT && pos < sizeof(pathA) - 32; i++) {
        pos += (size_t)snprintf(pathA + pos, sizeof(pathA) - pos, "%s%.4f",
                                (i > 0) ? "," : "", kStations[i].lon);
    }
    snprintf(pathA + pos, sizeof(pathA) - pos,
             "&current=temperature_2m,relative_humidity_2m,precipitation,weather_code,pressure_msl,wind_speed_10m"
             "&timezone=Asia%%2FKolkata");

    wchar_t pathW[2048];
    MultiByteToWideChar(CP_UTF8, 0, pathA, -1, pathW, 2048);

    char *buf = NULL;
    size_t len = 0, cap = 0;
    DWORD statusCode = 0;
    int updatedCount = 0;

    HINTERNET hSession = WinHttpOpen(L"IMD-HazardAtlas-Viewer/1.0",
                                     WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                     WINHTTP_NO_PROXY_NAME,
                                     WINHTTP_NO_PROXY_BYPASS, 0);
    if (hSession) {
        WinHttpSetTimeouts(hSession, 5000, 5000, 10000, 10000);
        HINTERNET hConnect = WinHttpConnect(hSession, kHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (hConnect) {
            HINTERNET hReq = WinHttpOpenRequest(hConnect, L"GET", pathW, NULL,
                                                WINHTTP_NO_REFERER,
                                                WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                WINHTTP_FLAG_SECURE);
            if (hReq) {
                if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                       WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                    WinHttpReceiveResponse(hReq, NULL)) {

                    DWORD sz = sizeof(statusCode);
                    WinHttpQueryHeaders(hReq,
                                        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                        WINHTTP_HEADER_NAME_BY_INDEX,
                                        &statusCode, &sz, WINHTTP_NO_HEADER_INDEX);

                    DWORD avail = 0;
                    while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
                        if (len + avail + 1 > cap) {
                            size_t nextCap = (cap == 0) ? 16384 : cap * 2;
                            while (nextCap < len + avail + 1) nextCap *= 2;
                            char *tmp = (char *)realloc(buf, nextCap);
                            if (!tmp) break;
                            buf = tmp;
                            cap = nextCap;
                        }
                        DWORD read = 0;
                        if (!WinHttpReadData(hReq, buf + len, avail, &read) || read == 0) break;
                        len += read;
                    }
                    if (buf) buf[len] = '\0';
                }
                WinHttpCloseHandle(hReq);
            }
            WinHttpCloseHandle(hConnect);
        }
        WinHttpCloseHandle(hSession);
    }

    EnterCriticalSection(&g_lock);
    g_snap.lastHttpStatus = (int)statusCode;
    if (buf && statusCode == 200) {
        updatedCount = parse_open_meteo_response(buf, g_snap.stations);
        if (updatedCount > 0) {
            g_snap.lastSyncTickMs = GetTickCount64();
            snprintf(g_snap.statusText, sizeof(g_snap.statusText),
                     "LIVE (%d/%d stations)", updatedCount, LIVE_STATION_COUNT);
        } else {
            snprintf(g_snap.statusText, sizeof(g_snap.statusText), "Parse error");
        }
    } else if (statusCode == 429) {
        snprintf(g_snap.statusText, sizeof(g_snap.statusText), "Rate limited (HTTP 429)");
    } else if (statusCode > 0) {
        snprintf(g_snap.statusText, sizeof(g_snap.statusText), "HTTP %lu", (unsigned long)statusCode);
    } else {
        snprintf(g_snap.statusText, sizeof(g_snap.statusText), "Offline / timeout");
    }
    g_snap.syncInFlight = 0;
    LeaveCriticalSection(&g_lock);

    free(buf);

    if (g_notifyHwnd && g_notifyMsg) {
        PostMessageA(g_notifyHwnd, g_notifyMsg, (WPARAM)updatedCount, (LPARAM)statusCode);
    }
    return 0;
}

void live_weather_init(HWND notifyHwnd, UINT notifyMsg) {
    if (!g_inited) {
        InitializeCriticalSection(&g_lock);
        g_inited = 1;
    }
    EnterCriticalSection(&g_lock);
    g_notifyHwnd = notifyHwnd;
    g_notifyMsg  = notifyMsg;
    reset_station_table();
    LeaveCriticalSection(&g_lock);
}

void live_weather_shutdown(void) {
    if (!g_inited) return;
    EnterCriticalSection(&g_lock);
    g_notifyHwnd = NULL;
    g_notifyMsg  = 0;
    LeaveCriticalSection(&g_lock);
    DeleteCriticalSection(&g_lock);
    g_inited = 0;
}

void live_weather_trigger_sync(void) {
    if (!g_inited) return;
    EnterCriticalSection(&g_lock);
    if (g_snap.syncInFlight) {
        LeaveCriticalSection(&g_lock);
        return;
    }
    g_snap.syncInFlight = 1;
    snprintf(g_snap.statusText, sizeof(g_snap.statusText), "Syncing...");
    LeaveCriticalSection(&g_lock);

    HANDLE th = CreateThread(NULL, 0, fetch_worker, NULL, 0, NULL);
    if (th) {
        CloseHandle(th);
    } else {
        EnterCriticalSection(&g_lock);
        g_snap.syncInFlight = 0;
        snprintf(g_snap.statusText, sizeof(g_snap.statusText), "Thread error");
        LeaveCriticalSection(&g_lock);
    }
}

void live_weather_get_snapshot(LiveWeatherSnapshot_t *out) {
    if (!out || !g_inited) return;
    EnterCriticalSection(&g_lock);
    *out = g_snap;
    LeaveCriticalSection(&g_lock);
}