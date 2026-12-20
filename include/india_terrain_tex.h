#ifndef INDIA_TERRAIN_TEX_H
#define INDIA_TERRAIN_TEX_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef enum {
    TERRAIN_BIOME_OCEAN = 0,
    TERRAIN_BIOME_SHELF,
    TERRAIN_BIOME_COASTAL_PLAIN,
    TERRAIN_BIOME_DESERT,
    TERRAIN_BIOME_ALLUVIAL_PLAIN,
    TERRAIN_BIOME_PLATEAU,
    TERRAIN_BIOME_GHATS,
    TERRAIN_BIOME_HIMALAYA,
    TERRAIN_BIOME_SNOW_PEAK
} TerrainBiome_t;

typedef struct {
    int width;
    int height;
    unsigned char *rgb;      /* 3 bytes/pixel, top-down RGB */
    float *elevation;          /* normalized [-1..1]: <0 ocean, >0 land */
    int loadedFromFile;
} TerrainTexture_t;

typedef struct {
    const char *name;
    double lon;
    double lat;
    double windSpeedKmh;
    double windFromDeg;        /* meteorological: direction wind blows FROM */
    double tempC;
    double rainMm;
} WindStation_t;

int  terrain_tex_load_or_generate(TerrainTexture_t *tex, const char *bmpPath, int genW, int genH);
void terrain_tex_free(TerrainTexture_t *tex);
int  terrain_tex_save_bmp(const TerrainTexture_t *tex, const char *bmpPath);

/* Blits shaded terrain + graticule + scale bar + compass + legend into target rect */
void terrain_tex_render_atlas(
    HDC hdc,
    RECT dst,
    const TerrainTexture_t *tex,
    double zoom,
    double panLon,
    double panLat,
    int animPhase,
    int showWind,
    int showGrid,
    int showLegend,
    const char *atlasTitle,
    const WindStation_t *stations,
    int stationCount
);
#endif