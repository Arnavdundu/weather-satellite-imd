#ifndef MONSOON_OVERLAY_H
#define MONSOON_OVERLAY_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MONSOON_VIEW_NONE = 0,
    MONSOON_VIEW_WITHDRAWAL = 1, /* Image 2: Withdrawal of Southwest Monsoon */
    MONSOON_VIEW_ONSET      = 2  /* Image 3: Advance / Onset of Southwest Monsoon */
} MonsoonViewMode_t;

typedef struct {
    double lon;
    double lat;
} MonsoonPt_t;

typedef struct {
    const char *label;       /* e.g. "20 Sept", "08-11 Oct", "16-17 May" */
    int isActual;            /* 0 = Normal (Red), 1 = Actual (Blue) */
    int count;
    const MonsoonPt_t *pts;
} MonsoonIsochrone_t;

/* Renders the Withdrawal or Onset/Advance isochrones (Red = Normal, Blue = Actual),
 * cloud-flow directional arrows, summary banner, and legend onto your existing India map.
 * Supports year == 2026 (exact image data) as well as previous years (e.g. 2025, 2024, 2023). */
void monsoon_overlay_draw(
    HDC hdc,
    RECT mapRect,
    double minLon, double maxLon,
    double minLat, double maxLat,
    int selectedYear,
    MonsoonViewMode_t mode,
    int animPhase
);

#ifdef __cplusplus
}
#endif

#endif /* MONSOON_OVERLAY_H */
