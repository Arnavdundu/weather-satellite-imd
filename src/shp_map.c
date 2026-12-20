#include "shp_map.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Shared view transform defined in gui_main.c */
extern double g_viewZoom;
extern double g_viewPanLon;
extern double g_viewPanLat;

typedef struct {
    double lon;
    double lat;
} ShpPt_t;

typedef struct {
    int shapeType;
    int partCount;
    int pointCount;
    int *parts;
    ShpPt_t *pts;
} ShpRec_t;

typedef struct {
    const char *name;
    double lon;
    double lat;
    unsigned char r, g, b;
} ImdPin_t;

static const ImdPin_t g_imdPins[] = {
    { "New Delhi", 77.2090, 28.6139, 220,  38,  38 },
    { "Mumbai",    72.8777, 19.0760,  37,  99, 235 },
    { "Pune",      73.8567, 18.5204, 217, 119,   6 },
    { "Chennai",   80.2707, 13.0827,  13, 148, 136 },
    { "Kolkata",   88.3639, 22.5726, 147,  51, 234 },
};

static int readBE32(const unsigned char *p) {
    return (int)(((unsigned int)p[0] << 24) |
                 ((unsigned int)p[1] << 16) |
                 ((unsigned int)p[2] << 8)  |
                 ((unsigned int)p[3]));
}

static int readLE32(const unsigned char *p) {
    return (int)(((unsigned int)p[0])       |
                 ((unsigned int)p[1] << 8)  |
                 ((unsigned int)p[2] << 16) |
                 ((unsigned int)p[3] << 24));
}

static double readLE64(const unsigned char *p) {
    double v = 0.0;
    memcpy(&v, p, sizeof(double));
    return v;
}

static void freeRecords(ShpRec_t *recs, int count) {
    if (!recs) return;
    for (int i = 0; i < count; i++) {
        free(recs[i].pts);
        free(recs[i].parts);
    }
    free(recs);
}

static void setPx(unsigned char *bgr, int w, int h, int x, int y,
                  unsigned char r, unsigned char g, unsigned char b) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 3u;
    bgr[idx + 0] = b;
    bgr[idx + 1] = g;
    bgr[idx + 2] = r;
}

static void fillBox(unsigned char *bgr, int w, int h,
                    int x0, int y0, int x1, int y1,
                    unsigned char r, unsigned char g, unsigned char b) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            setPx(bgr, w, h, x, y, r, g, b);
        }
    }
}

static void drawLine(unsigned char *bgr, int w, int h,
                     int x0, int y0, int x1, int y1,
                     unsigned char r, unsigned char g, unsigned char b) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        setPx(bgr, w, h, x0, y0, r, g, b);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void drawThickLine(unsigned char *bgr, int w, int h,
                          int x0, int y0, int x1, int y1, int rad,
                          unsigned char r, unsigned char g, unsigned char b) {
    for (int oy = -rad; oy <= rad; oy++) {
        for (int ox = -rad; ox <= rad; ox++) {
            if (ox * ox + oy * oy <= rad * rad + 1) {
                drawLine(bgr, w, h, x0 + ox, y0 + oy, x1 + ox, y1 + oy, r, g, b);
            }
        }
    }
}

static void drawCircleOutline(unsigned char *bgr, int w, int h,
                              int cx, int cy, int rad,
                              unsigned char r, unsigned char g, unsigned char b) {
    int steps = rad * 12;
    if (steps < 24) steps = 24;
    for (int i = 0; i < steps; i++) {
        double a0 = (2.0 * M_PI * i) / steps;
        double a1 = (2.0 * M_PI * (i + 1)) / steps;
        int x0 = cx + (int)llround(cos(a0) * rad);
        int y0 = cy + (int)llround(sin(a0) * rad);
        int x1 = cx + (int)llround(cos(a1) * rad);
        int y1 = cy + (int)llround(sin(a1) * rad);
        drawLine(bgr, w, h, x0, y0, x1, y1, r, g, b);
    }
}

static void fillCircle(unsigned char *bgr, int w, int h,
                       int cx, int cy, int rad,
                       unsigned char r, unsigned char g, unsigned char b) {
    for (int dy = -rad; dy <= rad; dy++) {
        for (int dx = -rad; dx <= rad; dx++) {
            if (dx * dx + dy * dy <= rad * rad) {
                setPx(bgr, w, h, cx + dx, cy + dy, r, g, b);
            }
        }
    }
}

static void fillPolygonScanline(unsigned char *bgr, int w, int h,
                              const int *px, const int *py, int n,
                              unsigned char r, unsigned char g, unsigned char b) {
    if (n < 3) return;
    int minY = py[0], maxY = py[0];
    for (int i = 1; i < n; i++) {
        if (py[i] < minY) minY = py[i];
        if (py[i] > maxY) maxY = py[i];
    }
    if (minY < 0) minY = 0;
    if (maxY >= h) maxY = h - 1;

    int *nodes = (int *)malloc((size_t)n * sizeof(int));
    if (!nodes) return;

    for (int y = minY; y <= maxY; y++) {
        int count = 0, j = n - 1;
        for (int i = 0; i < n; i++) {
            double yi = (double)py[i], yj = (double)py[j];
            if ((yi < (double)y && yj >= (double)y) || (yj < (double)y && yi >= (double)y)) {
                double x = (double)px[i] + ((double)y - yi) / (yj - yi) * ((double)px[j] - (double)px[i]);
                nodes[count++] = (int)llround(x);
            }
            j = i;
        }
        for (int i = 0; i < count - 1; i++) {
            for (int k = i + 1; k < count; k++) {
                if (nodes[k] < nodes[i]) {
                    int t = nodes[i]; nodes[i] = nodes[k]; nodes[k] = t;
                }
            }
        }
        for (int i = 0; i + 1 < count; i += 2) {
            int x0 = nodes[i] < 0 ? 0 : nodes[i];
            int x1 = nodes[i + 1] >= w ? w - 1 : nodes[i + 1];
            for (int x = x0; x <= x1; x++) {
                setPx(bgr, w, h, x, y, r, g, b);
            }
        }
    }
    free(nodes);
}

static void geoToBoxPx(double lon, double lat,
                       int bx, int by, int bw, int bh,
                       double minLon, double maxLon, double minLat, double maxLat,
                       int *outX, int *outY) {
    double zoom = (g_viewZoom > 0.1) ? g_viewZoom : 1.0;
    double centerLon = 0.5 * (minLon + maxLon) + g_viewPanLon;
    double centerLat = 0.5 * (minLat + maxLat) + g_viewPanLat;
    double halfLon = 0.5 * (maxLon - minLon) / zoom;
    double halfLat = 0.5 * (maxLat - minLat) / zoom;

    double vMinLon = centerLon - halfLon;
    double vMaxLon = centerLon + halfLon;
    double vMinLat = centerLat - halfLat;
    double vMaxLat = centerLat + halfLat;

    double cosLat = cos(22.0 * M_PI / 180.0);
    double dLon = (vMaxLon - vMinLon) * cosLat;
    double dLat = (vMaxLat - vMinLat);
    double pad = 16.0;
    double sx = (bw - pad * 2.0) / (dLon > 1e-6 ? dLon : 1.0);
    double sy = (bh - pad * 2.0) / (dLat > 1e-6 ? dLat : 1.0);
    double sc = (sx < sy) ? sx : sy;
    double ox = bx + (bw - dLon * sc) * 0.5;
    double oy = by + (bh - dLat * sc) * 0.5;

    *outX = (int)llround(ox + (lon - vMinLon) * cosLat * sc);
    *outY = (int)llround(oy + (vMaxLat - lat) * sc);
}

static void zoneColor(int variant, double lon, double lat,
                      unsigned char *r, unsigned char *g, unsigned char *b) {
    int sector = (lat >= 24.0 ? 0 : (lat >= 17.0 ? 2 : 4)) + (lon >= 82.0 ? 1 : 0);

    if (variant == 1) {
        if (lat >= 32.8 && lon >= 74.5 && lon <= 80.5) {
            *r = 234; *g = 238; *b = 242; /* Trans-Himalaya */
        } else if (lat >= 28.5 || (lon >= 89.0 && lat >= 25.0)) {
            *r = 158; *g = 126; *b =  98; /* Great / Lesser Himalayas */
        } else if (lon < 74.2 && lat >= 24.2 && lat < 29.0) {
            *r = 244; *g = 216; *b = 132; /* Thar Desert */
        } else if (lat >= 24.5 && lat < 28.5) {
            *r = 188; *g = 214; *b = 152; /* Northern Plains */
        } else if (lon < 74.4 && lat < 21.0) {
            *r = 104; *g = 122; *b =  72; /* Western Ghats */
        } else if (lon >= 81.5 && lon <= 85.5 && lat >= 13.0 && lat <= 20.5) {
            *r = 138; *g = 114; *b =  78; /* Eastern Ghats */
        } else if (lat < 24.5 && lat >= 11.5) {
            *r = 232; *g = 196; *b = 152; /* Peninsular Plateau */
        } else {
            *r = 196; *g = 216; *b = 166; /* Coastal Plains */
        }
        return;
    }

    if (variant == 2) {
        static const unsigned char pal[6][3] = {
            { 186, 230, 253 }, { 125, 211, 252 },
            {  56, 189, 248 }, {  14, 165, 233 },
            { 125, 211, 252 }, {  37,  99, 235 },
        };
        *r = pal[sector][0]; *g = pal[sector][1]; *b = pal[sector][2];
        return;
    }

    if (variant == 3) {
        static const unsigned char pal[6][3] = {
            { 220, 252, 231 }, { 187, 247, 208 },
            { 134, 239, 172 }, {  74, 222, 128 },
            { 167, 243, 208 }, {  52, 211, 153 },
        };
        *r = pal[sector][0]; *g = pal[sector][1]; *b = pal[sector][2];
        return;
    }

    if (variant == 4) {
        static const unsigned char pal[6][3] = {
            { 254, 202, 202 }, { 191, 219, 254 },
            { 254, 240, 138 }, { 147, 197, 253 },
            { 253, 186, 116 }, {  96, 165, 250 },
        };
        *r = pal[sector][0]; *g = pal[sector][1]; *b = pal[sector][2];
        return;
    }

    static const unsigned char pal[6][3] = {
        { 250, 204, 21 }, { 134, 239, 172 },
        { 253, 224, 71 }, {  74, 222, 128 },
        { 254, 215, 170 }, { 167, 243, 208 },
    };
    *r = pal[sector][0]; *g = pal[sector][1]; *b = pal[sector][2];
}

static void drawColorBar(unsigned char *bgr, int w, int h, int variant) {
    int barH = 12;
    int y0 = h - barH - 6;
    int x0 = 18;
    int x1 = w - 18;
    if (x1 <= x0 || y0 <= 0) return;

    for (int x = x0; x < x1; x++) {
        double t = (double)(x - x0) / (double)(x1 - x0);
        unsigned char r = 200, g = 200, b = 200;
        if (variant == 4) {
            if (t < 0.5) {
                double u = t * 2.0;
                r = 220; g = (unsigned char)(60 + u * 195); b = (unsigned char)(60 + u * 195);
            } else {
                double u = (t - 0.5) * 2.0;
                r = (unsigned char)(255 - u * 218); g = (unsigned char)(255 - u * 156); b = 235;
            }
        } else if (variant == 1) {
            r = (unsigned char)(34 + t * 134);
            g = (unsigned char)(139 + sin(t * M_PI) * 70);
            b = (unsigned char)(50 + t * 115);
        } else {
            r = (unsigned char)(220 - t * 185);
            g = (unsigned char)(242 - t * 145);
            b = (unsigned char)(252 - t * 35);
        }
        for (int y = y0; y < y0 + barH; y++) {
            setPx(bgr, w, h, x, y, r, g, b);
        }
    }
}

static void drawIslandFrames(unsigned char *bgr, int w, int h,
                             int bx, int by, int bw, int bh) {
    int lx0 = bx + 14, ly0 = by + bh - 128, lx1 = bx + 98, ly1 = by + bh - 26;
    if (lx1 < bx + bw && ly1 < by + bh) {
        for (int x = lx0; x <= lx1; x++) {
            setPx(bgr, w, h, x, ly0, 51, 65, 85);
            setPx(bgr, w, h, x, ly1, 51, 65, 85);
        }
        for (int y = ly0; y <= ly1; y++) {
            setPx(bgr, w, h, lx0, y, 51, 65, 85);
            setPx(bgr, w, h, lx1, y, 51, 65, 85);
        }
    }

    int ax0 = bx + bw - 106, ay0 = by + bh - 178, ax1 = bx + bw - 18, ay1 = by + bh - 26;
    if (ax0 > bx && ay1 < by + bh) {
        for (int x = ax0; x <= ax1; x++) {
            setPx(bgr, w, h, x, ay0, 51, 65, 85);
            setPx(bgr, w, h, x, ay1, 51, 65, 85);
        }
        for (int y = ay0; y <= ay1; y++) {
            setPx(bgr, w, h, ax0, y, 51, 65, 85);
            setPx(bgr, w, h, ax1, y, 51, 65, 85);
        }
    }
}

static void renderSubPanel(unsigned char *bgr, int w, int h,
                           int bx, int by, int bw, int bh,
                           const ShpRec_t *recs, int recCount,
                           double minLon, double maxLon, double minLat, double maxLat,
                           int variant, int drawPins, int drawMonsoon) {
    fillBox(bgr, w, h, bx, by, bx + bw, by + bh, 207, 231, 247);

    for (double lon = 70.0; lon <= 95.0; lon += 5.0) {
        int x0, y0, x1, y1;
        geoToBoxPx(lon, maxLat, bx, by, bw, bh, minLon, maxLon, minLat, maxLat, &x0, &y0);
        geoToBoxPx(lon, minLat, bx, by, bw, bh, minLon, maxLon, minLat, maxLat, &x1, &y1);
        drawLine(bgr, w, h, x0, by + 4, x1, by + bh - 4, 175, 202, 224);
    }
    for (double lat = 10.0; lat <= 35.0; lat += 5.0) {
        int x0, y0, x1, y1;
        geoToBoxPx(minLon, lat, bx, by, bw, bh, minLon, maxLon, minLat, maxLat, &x0, &y0);
        geoToBoxPx(maxLon, lat, bx, by, bw, bh, minLon, maxLon, minLat, maxLat, &x1, &y1);
        drawLine(bgr, w, h, bx + 4, y0, bx + bw - 4, y1, 175, 202, 224);
    }

    for (int i = 0; i < recCount; i++) {
        const ShpRec_t *r = &recs[i];
        if (!r->parts || !r->pts) continue;

        double cLon = (minLon + maxLon) * 0.5;
        double cLat = (minLat + maxLat) * 0.5;
        if (r->pointCount > 0) {
            cLon = r->pts[0].lon;
            cLat = r->pts[0].lat;
        }
        unsigned char fr, fg, fb;
        zoneColor(variant, cLon, cLat, &fr, &fg, &fb);

        for (int p = 0; p < r->partCount; p++) {
            int start = r->parts[p];
            int end = (p + 1 < r->partCount) ? r->parts[p + 1] : r->pointCount;
            int n = end - start;
            if (n < 2 || start < 0 || end > r->pointCount) continue;

            int *px = (int *)malloc((size_t)n * sizeof(int));
            int *py = (int *)malloc((size_t)n * sizeof(int));
            if (!px || !py) { free(px); free(py); continue; }

            for (int k = 0; k < n; k++) {
                geoToBoxPx(r->pts[start + k].lon, r->pts[start + k].lat,
                           bx, by, bw, bh, minLon, maxLon, minLat, maxLat, &px[k], &py[k]);
            }
            if (r->shapeType == 5 && n >= 3) {
                fillPolygonScanline(bgr, w, h, px, py, n, fr, fg, fb);
            }
            for (int k = 0; k + 1 < n; k++) {
                drawLine(bgr, w, h, px[k], py[k], px[k + 1], py[k + 1], 15, 23, 42);
            }
            free(px);
            free(py);
        }
    }

    if (variant == 1) {
        drawIslandFrames(bgr, w, h, bx, by, bw, bh);
    }

    if (drawMonsoon) {
        static const double flows[3][6] = {
            { 69.0, 12.0, 74.5, 18.5, 80.5, 22.0 },
            { 87.5, 15.0, 88.5, 22.5, 92.5, 26.5 },
            { 76.0, 21.0, 82.0, 24.5, 89.0, 25.5 },
        };
        for (int f = 0; f < 3; f++) {
            int x0, y0, x1, y1, x2, y2;
            geoToBoxPx(flows[f][0], flows[f][1], bx, by, bw, bh, minLon, maxLon, minLat, maxLat, &x0, &y0);
            geoToBoxPx(flows[f][2], flows[f][3], bx, by, bw, bh, minLon, maxLon, minLat, maxLat, &x1, &y1);
            geoToBoxPx(flows[f][4], flows[f][5], bx, by, bw, bh, minLon, maxLon, minLat, maxLat, &x2, &y2);
            unsigned char mr = (f == 2) ? 220 : 29;
            unsigned char mg = (f == 2) ?  38 : 78;
            unsigned char mb = (f == 2) ?  38 : 216;
            drawThickLine(bgr, w, h, x0, y0, x1, y1, 2, mr, mg, mb);
            drawThickLine(bgr, w, h, x1, y1, x2, y2, 2, mr, mg, mb);
            fillCircle(bgr, w, h, x2, y2, 5, mr, mg, mb);
        }
    }

    if (drawPins) {
        int pinCount = (int)(sizeof(g_imdPins) / sizeof(g_imdPins[0]));
        for (int i = 0; i < pinCount; i++) {
            int px, py;
            geoToBoxPx(g_imdPins[i].lon, g_imdPins[i].lat,
                       bx, by, bw, bh, minLon, maxLon, minLat, maxLat, &px, &py);
            drawCircleOutline(bgr, w, h, px, py, 10, 37, 99, 235);
            fillCircle(bgr, w, h, px, py, 5, g_imdPins[i].r, g_imdPins[i].g, g_imdPins[i].b);
        }
    }
}

void shp_map_free(ShpMapCanvas_t *canvas) {
    if (!canvas) return;
    free(canvas->bgr);
    canvas->bgr = NULL;
    canvas->width = 0;
    canvas->height = 0;
    canvas->loaded = 0;
    canvas->shapeCount = 0;
}

int shp_map_load_and_render(ShpMapCanvas_t *canvas,
                            const char *shp_path,
                            int width,
                            int height,
                            int mode) {
    if (!canvas || !shp_path || width <= 0 || height <= 0) return 0;
    shp_map_free(canvas);

    FILE *fp = fopen(shp_path, "rb");
    if (!fp) return 0;

    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return 0; }
    long fileSize = ftell(fp);
    if (fileSize < 100) { fclose(fp); return 0; }
    rewind(fp);

    unsigned char *buf = (unsigned char *)malloc((size_t)fileSize);
    if (!buf) { fclose(fp); return 0; }
    if (fread(buf, 1, (size_t)fileSize, fp) != (size_t)fileSize) {
        free(buf); fclose(fp); return 0;
    }
    fclose(fp);

    if (readBE32(buf) != 9994) { free(buf); return 0; }
    int shapeType = readLE32(buf + 32);
    if (shapeType != 3 && shapeType != 5) { free(buf); return 0; }

    canvas->minLon = readLE64(buf + 36);
    canvas->minLat = readLE64(buf + 44);
    canvas->maxLon = readLE64(buf + 52);
    canvas->maxLat = readLE64(buf + 60);

    int cap = 64, recCount = 0;
    ShpRec_t *recs = (ShpRec_t *)calloc((size_t)cap, sizeof(ShpRec_t));
    if (!recs) { free(buf); return 0; }

    long offset = 100;
    while (offset + 8 <= fileSize) {
        long contentBytes = (long)readBE32(buf + offset + 4) * 2;
        offset += 8;
        if (contentBytes < 4 || offset + contentBytes > fileSize) break;
        int recType = readLE32(buf + offset);
        if ((recType == 3 || recType == 5) && contentBytes >= 44) {
            int numParts = readLE32(buf + offset + 36);
            int numPoints = readLE32(buf + offset + 40);
            long partsOff = offset + 44;
            long ptsOff = partsOff + (long)numParts * 4;
            if (numParts > 0 && numPoints > 0 && ptsOff + (long)numPoints * 16 <= offset + contentBytes) {
                if (recCount >= cap) {
                    int nextCap = cap * 2;
                    ShpRec_t *nr = (ShpRec_t *)realloc(recs, (size_t)nextCap * sizeof(ShpRec_t));
                    if (!nr) break;
                    recs = nr; cap = nextCap;
                }
                ShpRec_t *r = &recs[recCount];
                r->shapeType = recType; r->partCount = numParts; r->pointCount = numPoints;
                r->parts = (int *)malloc((size_t)numParts * sizeof(int));
                r->pts   = (ShpPt_t *)malloc((size_t)numPoints * sizeof(ShpPt_t));
                if (!r->parts || !r->pts) {
                    free(r->parts); free(r->pts); r->parts = NULL; r->pts = NULL; break;
                }
                for (int p = 0; p < numParts; p++) r->parts[p] = readLE32(buf + partsOff + p * 4);
                for (int k = 0; k < numPoints; k++) {
                    r->pts[k].lon = readLE64(buf + ptsOff + k * 16);
                    r->pts[k].lat = readLE64(buf + ptsOff + k * 16 + 8);
                }
                recCount++;
            }
        }
        offset += contentBytes;
    }
    free(buf);

    if (recCount <= 0) { freeRecords(recs, recCount); return 0; }

    unsigned char *bgr = (unsigned char *)malloc((size_t)width * (size_t)height * 3u);
    if (!bgr) { freeRecords(recs, recCount); return 0; }

    fillBox(bgr, width, height, 0, 0, width, height, 241, 245, 249);

    if (mode == 3) {
        int gap = 8;
        int panelW = (width - gap * 4) / 3;
        int panelH = height - 34;
        renderSubPanel(bgr, width, height, gap, 8, panelW, panelH,
                       recs, recCount, canvas->minLon, canvas->maxLon, canvas->minLat, canvas->maxLat,
                       2, 0, 0);
        renderSubPanel(bgr, width, height, gap * 2 + panelW, 8, panelW, panelH,
                       recs, recCount, canvas->minLon, canvas->maxLon, canvas->minLat, canvas->maxLat,
                       3, 0, 0);
        renderSubPanel(bgr, width, height, gap * 3 + panelW * 2, 8, panelW, panelH,
                       recs, recCount, canvas->minLon, canvas->maxLon, canvas->minLat, canvas->maxLat,
                       4, 0, 0);
        drawColorBar(bgr, width, height, 4);
    } else if (mode == 2) {
        renderSubPanel(bgr, width, height, 6, 6, width - 12, height - 32,
                       recs, recCount, canvas->minLon, canvas->maxLon, canvas->minLat, canvas->maxLat,
                       2, 1, 1);
        drawColorBar(bgr, width, height, 2);
    } else if (mode == 1) {
        renderSubPanel(bgr, width, height, 6, 6, width - 12, height - 32,
                       recs, recCount, canvas->minLon, canvas->maxLon, canvas->minLat, canvas->maxLat,
                       1, 1, 0);
        drawColorBar(bgr, width, height, 1);
    } else {
        renderSubPanel(bgr, width, height, 6, 6, width - 12, height - 32,
                       recs, recCount, canvas->minLon, canvas->maxLon, canvas->minLat, canvas->maxLat,
                       0, 1, 0);
        drawColorBar(bgr, width, height, 0);
    }

    freeRecords(recs, recCount);

    canvas->bgr = bgr;
    canvas->width = width;
    canvas->height = height;
    canvas->shapeCount = recCount;
    canvas->loaded = 1;
    return 1;
}

int shp_map_save_bmp(const ShpMapCanvas_t *canvas, const char *bmp_path) {
    if (!canvas || !canvas->loaded || !canvas->bgr || !bmp_path) return 0;
    if (canvas->width <= 0 || canvas->height <= 0) return 0;

    int w = canvas->width, h = canvas->height;
    int rowStride = ((w * 3 + 3) / 4) * 4;
    unsigned int imgSize = (unsigned int)rowStride * (unsigned int)h;

    BITMAPFILEHEADER bfh = {0};
    bfh.bfType = 0x4D42;
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize = bfh.bfOffBits + imgSize;

    BITMAPINFOHEADER bih = {0};
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = w;
    bih.biHeight = h;
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    bih.biCompression = BI_RGB;
    bih.biSizeImage = imgSize;

    FILE *fp = fopen(bmp_path, "wb");
    if (!fp) return 0;
    fwrite(&bfh, 1, sizeof(bfh), fp);
    fwrite(&bih, 1, sizeof(bih), fp);

    unsigned char *rowBuf = (unsigned char *)calloc(1, (size_t)rowStride);
    if (!rowBuf) { fclose(fp); return 0; }
    for (int y = 0; y < h; y++) {
        int srcY = h - 1 - y;
        memcpy(rowBuf, canvas->bgr + (size_t)srcY * (size_t)w * 3u, (size_t)w * 3u);
        fwrite(rowBuf, 1, (size_t)rowStride, fp);
    }
    free(rowBuf);
    fclose(fp);
    return 1;
}

void shp_map_blit(HDC hdc, const ShpMapCanvas_t *canvas, RECT dst) {
    if (!hdc || !canvas || !canvas->loaded || !canvas->bgr) return;
    if (canvas->width <= 0 || canvas->height <= 0) return;

    BITMAPINFO bmi = {0};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = canvas->width;
    bmi.bmiHeader.biHeight = -canvas->height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24;
    bmi.bmiHeader.biCompression = BI_RGB;

    int dstW = dst.right - dst.left;
    int dstH = dst.bottom - dst.top;
    if (dstW <= 0 || dstH <= 0) return;

    StretchDIBits(hdc, dst.left, dst.top, dstW, dstH,
                  0, 0, canvas->width, canvas->height,
                  canvas->bgr, &bmi, DIB_RGB_COLORS, SRCCOPY);
}
