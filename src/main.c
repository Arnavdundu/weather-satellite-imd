#ifndef LIVE_WEATHER_H
#define LIVE_WEATHER_H

#include <windows.h>
#include "weather_types.h"

#define LIVE_STATION_COUNT 35

typedef struct {
    const char *name;
    double lat;
    double lon;
    double tempC;
    double humidityPct;
    double windKmh;
    double rainMm;
    double pressureHpa;
    int weatherCode;
    int valid;
    char modelTime[32];
} LiveStationData_t;

typedef struct {
    LiveStationData_t stations[LIVE_STATION_COUNT];
    ULONGLONG lastSyncTickMs;
    int syncInFlight;
    int lastHttpStatus;
    char statusText[96];
} LiveWeatherSnapshot_t;

/* Initialize mutex + station list. Call once in WM_CREATE. */
void live_weather_init(HWND notifyHwnd, UINT notifyMsg);

/* Free resources. Call once in WM_DESTROY. */
void live_weather_shutdown(void);

/* Spawns a background WinHTTP fetch if one is not already running. */
void live_weather_trigger_sync(void);

/* Thread-safe copy of the latest readings for WM_PAINT / 1s tick. */
void live_weather_get_snapshot(LiveWeatherSnapshot_t *out);

/* Synchronous single-station fetch for the CLI (src/main.c option 8). */
Status_t fetchLiveWeatherRecord(double lat, double lon,
                                const char *stationId,
                                const char *city,
                                WeatherRecord_t *outRec);

#endif /* LIVE_WEATHER_H */