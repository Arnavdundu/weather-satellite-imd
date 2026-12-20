#ifndef INDIA_CARTOGRAPHY_H
#define INDIA_CARTOGRAPHY_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "weather_record.h"
#include "shp_map.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    INDIA_MAP_TERRITORIAL  = 0, /* Territorial zones + Aridity Anomaly tint */
    INDIA_MAP_TOPOGRAPHY   = 1, /* Physical reliefs + elevation bands */
    INDIA_MAP_MONSOON      = 2, /* Basins + animated SW/NE isolines */
    INDIA_MAP_TRIPTYCH     = 3, /* Actual / Normal / Anomaly side-by-side */
    INDIA_MAP_PHYSIOGRAPHY = 4  /* Major physiographic divisions of India */
} IndiaMapMode_t;

typedef enum {
    MONSOON_OVERLAY_NONE       = 0, /* Default wind streamlines */
    MONSOON_OVERLAY_WITHDRAWAL = 1, /* Image 2: Withdrawal of Southwest Monsoon */
    MONSOON_OVERLAY_ONSET      = 2  /* Image 3: Advance / Onset of Southwest Monsoon */
} MonsoonOverlayMode_t;

typedef enum {
    RADAR_OVERLAY_NONE    = 0,
    RADAR_OVERLAY_WEATHER = 1, /* Animated cloud cover + weather status */
    RADAR_OVERLAY_RAIN    = 2, /* Rainy clouds from live rainfall report */
    RADAR_OVERLAY_WIND    = 3, /* Animated wind radar streamlines */
    RADAR_OVERLAY_TEMP    = 4  /* Animated temperature heatmap */
} RadarOverlayMode_t;

typedef enum {
    PHYSIO_NORTHERN_MOUNTAINS = 0,
    PHYSIO_NORTHERN_PLAINS    = 1,
    PHYSIO_PENINSULAR_PLATEAU = 2,
    PHYSIO_INDIAN_DESERT      = 3,
    PHYSIO_COASTAL_PLAINS     = 4,
    PHYSIO_ISLANDS            = 5,
    PHYSIO_COUNT              = 6
} IndiaPhysiographicDivision_t;

typedef struct {
    const char *name;
    const char *stationId;
    double lat;
    double lon;
    WeatherRecord_t rec;
    int valid;
} IndiaStationOverlay_t;

typedef struct {
    IndiaMapMode_t mode;
    int animPhase;
    int showLabels;
    int showPhysiography; /* Physiographic division styling flag */
    MonsoonOverlayMode_t monsoonOverlay; /* Active only for Weather Services CTA */
    RadarOverlayMode_t radarOverlay;     /* Active only for Weather Radar CTA */
    int selectedYear;                    /* Driven by Period dropdown (e.g. 2026, 2025) */
    const ShpMapCanvas_t *shpCanvas; /* Uses your existing shp_map.h / shp_map.c */
    HFONT fontTitle;
    HFONT fontLabel;
    HFONT fontSmall;
} IndiaMapStyle_t;

void india_map_render_panel(HDC hdc,
                            RECT panelRect,
                            const IndiaMapStyle_t *style,
                            const IndiaStationOverlay_t *stations,
                            int stationCount);

void india_map_draw_physiographic_divisions(HDC hdc,
                                            RECT rc,
                                            const IndiaMapStyle_t *style,
                                            double minLon,
                                            double maxLon,
                                            double minLat,
                                            double maxLat);

/* Builds a 0/1 pixel mask (w * h) of India's mainland polygon for localRect (0,0,w,h).
 * Caller must free() the returned buffer. Returns NULL on allocation failure. */
unsigned char *india_map_build_land_mask(HDC refDc,
                                           RECT localRect,
                                           double minLon,
                                           double maxLon,
                                           double minLat,
                                           double maxLat);

#ifdef __cplusplus
}
#endif
#endif /* INDIA_CARTOGRAPHY_H */