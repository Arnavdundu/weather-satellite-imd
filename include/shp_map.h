#ifndef SHP_MAP_H
#define SHP_MAP_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int width;
    int height;
    unsigned char *bgr; /* bottom-up or top-down 24-bit BGR buffer (3 bytes/px) */
    int loaded;
    int shapeCount;
    double minLon, maxLon, minLat, maxLat;
} ShpMapCanvas_t;

int shp_map_load_and_render(ShpMapCanvas_t *canvas,
                            const char *shp_path,
                            int width,
                            int height,
                            int mode); /* 0=AAI, 1=Pins, 2=Monsoon, 3=Triptych */

int shp_map_save_bmp(const ShpMapCanvas_t *canvas, const char *bmp_path);

void shp_map_blit(HDC hdc, const ShpMapCanvas_t *canvas, RECT dst);

void shp_map_free(ShpMapCanvas_t *canvas);

#ifdef __cplusplus
}
#endif

#endif /* SHP_MAP_H */
