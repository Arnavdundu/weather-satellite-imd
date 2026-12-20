#include "india_terrain_tex.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* India geographic bounds for atlas framing */
#define LON_MIN 66.0
#define LON_MAX 99.0
#define LAT_MIN  6.0
#define LAT_MAX 38.0

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static unsigned char clamp_u8(double v) {
    if (v < 0.0) return 0;
    if (v > 255.0) return 255;
    return (unsigned char)(v + 0.5);
}

static float hash2f(int x, int y) {
    unsigned int h = (unsigned int)(x * 374761393u + y * 668265263u);
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFFu) / 65535.0f;
}

static float value_noise(float x, float y) {
    int xi = (int)floorf(x);
    int yi = (int)floorf(y);
    float xf = x - (float)xi;
    float yf = y - (float)yi;
    float u = xf * xf * (3.0f - 2.0f * xf);
    float v = yf * yf * (3.0f - 2.0f * yf);

    float a = hash2f(xi, yi);
    float b = hash2f(xi + 1, yi);
    float c = hash2f(xi, yi + 1);
    float d = hash2f(xi + 1, yi + 1);

    float ab = a + (b - a) * u;
    float cd = c + (d - c) * u;
    return ab + (cd - ab) * v;
}

static float fbm(float x, float y, int octaves) {
    float sum = 0.0f, amp = 0.5f, freq = 1.0f, norm = 0.0f;
    for (int i = 0; i < octaves; i++) {
        sum += amp * value_noise(x * freq, y * freq);
        norm += amp;
        amp *= 0.5f;
        freq *= 2.03f;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

/* Smooth analytical mask approximating mainland India + islands for realistic relief */
static float india_land_mask(double lon, double lat) {
    double d_pen = 0.0;
    if (lat >= 8.0 && lat <= 35.5) {
        double taper = (lat < 18.0) ? (0.35 + 0.65 * ((lat - 8.0) / 10.0)) : 1.0;
        double centerLon = 78.2 + (lat > 24.0 ? (lat - 24.0) * 0.25 : 0.0);
        double halfW = (lat < 22.0) ? (5.2 * taper) : (8.8 + (lat - 24.0) * 0.35);
        double dx = fabs(lon - centerLon) / halfW;
        d_pen = 1.0 - dx;
    }

    double g_dx = (lon - 71.2) / 3.1;
    double g_dy = (lat - 22.4) / 2.3;
    double d_guj = 1.0 - sqrt(g_dx * g_dx + g_dy * g_dy);

    double ne_dx = (lon - 92.6) / 4.2;
    double ne_dy = (lat - 25.8) / 2.7;
    double d_ne = (lat > 21.5 && lon > 88.2) ? (1.0 - sqrt(ne_dx * ne_dx + ne_dy * ne_dy)) : -1.0;

    double jk_dx = (lon - 76.6) / 3.2;
    double jk_dy = (lat - 34.3) / 2.1;
    double d_jk = 1.0 - sqrt(jk_dx * jk_dx + jk_dy * jk_dy);

    double an_dx = (lon - 92.8) / 0.7;
    double an_dy = (lat - 10.5) / 3.4;
    double d_an = 1.0 - sqrt(an_dx * an_dx + an_dy * an_dy);

    double lk_dx = (lon - 72.7) / 0.9;
    double lk_dy = (lat - 10.8) / 1.4;
    double d_lk = 1.0 - sqrt(lk_dx * lk_dx + lk_dy * lk_dy);

    double m = d_pen;
    if (d_guj > m) m = d_guj;
    if (d_ne  > m) m = d_ne;
    if (d_jk  > m) m = d_jk;
    if (d_an  > m) m = d_an;
    if (d_lk  > m) m = d_lk;

    if (lon > 87.5 && lat < 22.0) {
        double bay = (lon - 87.5) / 4.0;
        m -= 0.55 * clampf((float)bay, 0.0f, 1.0f);
    }

    return (float)m;
}

/* Physiographic division palette inspired by standard Indian physiography maps */
static void biome_base_rgb(double lon, double lat, float elev, float ridge,
                           unsigned char *r, unsigned char *g, unsigned char *b) {
    if (elev < 0.0f) {
        float depth = clampf(-elev, 0.0f, 1.0f);
        double rr = 198.0 * (1.0 - depth) + 178.0 * depth;
        double gg = 222.0 * (1.0 - depth) + 206.0 * depth;
        double bb = 236.0 * (1.0 - depth) + 224.0 * depth;
        *r = clamp_u8(rr); *g = clamp_u8(gg); *b = clamp_u8(bb);
        return;
    }

    /* Thar Desert */
    double d_thar = exp(-((lon - 71.5) * (lon - 71.5) / 6.0 + (lat - 26.7) * (lat - 26.7) / 4.8));

    /* Himalayan arc & Trans-Himalaya */
    double him_lat = 27.6 + (lon - 75.0) * 0.34;
    double d_him = (lon >= 73.5 && lon <= 96.8)
        ? exp(-pow((lat - him_lat) / 2.2, 2.0))
        : 0.0;
    double d_trans_him = (lon >= 74.5 && lon <= 80.5 && lat >= 32.8 && lat <= 36.2) ? 1.0 : 0.0;

    /* Northern / Indo-Gangetic & Brahmaputra Plains */
    double igp = exp(-pow((lat - (26.2 + (lon - 76.0) * 0.08)) / 2.4, 2.0)) *
                 (lon >= 73.5 && lon <= 95.5 ? 1.0 : 0.2);

    /* Peninsular Plateau (Malwa, Deccan, Chota Nagpur) */
    double plat = exp(-((lon - 78.2) * (lon - 78.2) / 24.0 + (lat - 18.8) * (lat - 18.8) / 20.0));

    /* Western & Eastern Ghats */
    double wg_lon = 73.4 + (lat - 8.5) * 0.14;
    double d_wg = (lat >= 8.5 && lat <= 20.8)
        ? exp(-pow((lon - wg_lon) / 0.9, 2.0))
        : 0.0;
    double eg_lon = 82.8 + (lat - 14.0) * 0.28;
    double d_eg = (lat >= 12.5 && lat <= 20.5)
        ? exp(-pow((lon - eg_lon) / 1.1, 2.0))
        : 0.0;

    /* Base Coastal / Alluvial Plains (soft sage-olive) */
    double rr = 196.0, gg = 216.0, bb = 166.0;

    /* Northern Plains */
    rr = rr * (1.0 - 0.55 * igp) + 188.0 * (0.55 * igp);
    gg = gg * (1.0 - 0.55 * igp) + 214.0 * (0.55 * igp);
    bb = bb * (1.0 - 0.55 * igp) + 152.0 * (0.55 * igp);

    /* Peninsular Plateau (warm tan/peach) */
    rr = rr * (1.0 - 0.68 * plat) + 232.0 * (0.68 * plat);
    gg = gg * (1.0 - 0.68 * plat) + 196.0 * (0.68 * plat);
    bb = bb * (1.0 - 0.68 * plat) + 152.0 * (0.68 * plat);

    /* Thar Desert (warm sand-gold) */
    rr = rr * (1.0 - 0.80 * d_thar) + 244.0 * (0.80 * d_thar);
    gg = gg * (1.0 - 0.80 * d_thar) + 216.0 * (0.80 * d_thar);
    bb = bb * (1.0 - 0.80 * d_thar) + 132.0 * (0.80 * d_thar);

    /* Eastern Ghats (brown ridge) */
    double eg_w = clampf((float)(d_eg * 0.72), 0.0f, 1.0f);
    rr = rr * (1.0 - eg_w) + 138.0 * eg_w;
    gg = gg * (1.0 - eg_w) + 114.0 * eg_w;
    bb = bb * (1.0 - eg_w) +  78.0 * eg_w;

    /* Western Ghats (forest-umber) */
    double wg_w = clampf((float)(d_wg * 0.78 + ridge * 0.22), 0.0f, 1.0f);
    rr = rr * (1.0 - wg_w) + 104.0 * wg_w;
    gg = gg * (1.0 - wg_w) + 122.0 * wg_w;
    bb = bb * (1.0 - wg_w) +  72.0 * wg_w;

    /* Himalayas (brown-slate relief) */
    double him_w = clampf((float)(d_him * 1.15 + (elev > 0.66f ? (elev - 0.66f) * 2.4f : 0.0f)), 0.0f, 1.0f);
    rr = rr * (1.0 - him_w) + 158.0 * him_w;
    gg = gg * (1.0 - him_w) + 126.0 * him_w;
    bb = bb * (1.0 - him_w) +  98.0 * him_w;

    /* Trans-Himalaya (cool pale grey-white) */
    if (d_trans_him > 0.5) {
        rr = rr * 0.25 + 234.0 * 0.75;
        gg = gg * 0.25 + 238.0 * 0.75;
        bb = bb * 0.25 + 242.0 * 0.75;
    }

    if (elev > 0.78f) {
        double snow = clampf((elev - 0.78f) / 0.20f, 0.0f, 1.0f);
        rr = rr * (1.0 - snow) + 246.0 * snow;
        gg = gg * (1.0 - snow) + 248.0 * snow;
        bb = bb * (1.0 - snow) + 252.0 * snow;
    }

    *r = clamp_u8(rr);
    *g = clamp_u8(gg);
    *b = clamp_u8(bb);
}

int terrain_tex_load_or_generate(TerrainTexture_t *tex, const char *bmpPath, int genW, int genH) {
    if (!tex) return 0;
    memset(tex, 0, sizeof(*tex));

    if (bmpPath) {
        FILE *fp = fopen(bmpPath, "rb");
        if (fp) {
            BITMAPFILEHEADER bf;
            BITMAPINFOHEADER bi;
            if (fread(&bf, 1, sizeof(bf), fp) == sizeof(bf) &&
                bf.bfType == 0x4D42 &&
                fread(&bi, 1, sizeof(bi), fp) == sizeof(bi) &&
                bi.biBitCount == 24 && bi.biCompression == BI_RGB &&
                bi.biWidth > 0 && bi.biHeight != 0) {
                int w = bi.biWidth;
                int h = bi.biHeight < 0 ? -bi.biHeight : bi.biHeight;
                int topDown = bi.biHeight < 0;
                DWORD rowStride = (DWORD)(((w * 3 + 3) / 4) * 4);
                unsigned char *raw = (unsigned char *)malloc(rowStride * (size_t)h);
                unsigned char *rgb = (unsigned char *)malloc((size_t)w * (size_t)h * 3u);
                if (raw && rgb && fread(raw, 1, rowStride * (size_t)h, fp) == rowStride * (size_t)h) {
                    for (int y = 0; y < h; y++) {
                        int srcY = topDown ? y : (h - 1 - y);
                        const unsigned char *srcRow = raw + (size_t)srcY * rowStride;
                        unsigned char *dstRow = rgb + (size_t)y * (size_t)w * 3u;
                        for (int x = 0; x < w; x++) {
                            dstRow[x * 3 + 0] = srcRow[x * 3 + 2];
                            dstRow[x * 3 + 1] = srcRow[x * 3 + 1];
                            dstRow[x * 3 + 2] = srcRow[x * 3 + 0];
                        }
                    }
                    free(raw);
                    fclose(fp);
                    tex->width = w;
                    tex->height = h;
                    tex->rgb = rgb;
                    tex->loadedFromFile = 1;
                    return 1;
                }
                free(raw);
                free(rgb);
            }
            fclose(fp);
        }
    }

    int w = genW > 64 ? genW : 960;
    int h = genH > 64 ? genH : 960;
    float *elev = (float *)calloc((size_t)w * (size_t)h, sizeof(float));
    unsigned char *rgb = (unsigned char *)malloc((size_t)w * (size_t)h * 3u);
    if (!elev || !rgb) {
        free(elev);
        free(rgb);
        return 0;
    }

    for (int y = 0; y < h; y++) {
        double lat = LAT_MAX - ((double)y / (double)(h - 1)) * (LAT_MAX - LAT_MIN);
        for (int x = 0; x < w; x++) {
            double lon = LON_MIN + ((double)x / (double)(w - 1)) * (LON_MAX - LON_MIN);
            float n = fbm((float)(lon * 0.45), (float)(lat * 0.45), 5);
            float mask = india_land_mask(lon, lat);
            float e = (mask - 0.14f) * 1.45f + (n - 0.48f) * 0.36f;

            double him_lat = 27.6 + (lon - 75.0) * 0.34;
            if (mask > 0.05f && lon >= 73.5 && lon <= 96.5) {
                e += (float)(0.58 * exp(-pow((lat - him_lat) / 1.9, 2.0)));
            }
            elev[(size_t)y * (size_t)w + (size_t)x] = clampf(e, -1.0f, 1.0f);
        }
    }

    const float lx = -0.62f, ly = -0.52f, lz = 0.59f;
    for (int y = 0; y < h; y++) {
        double lat = LAT_MAX - ((double)y / (double)(h - 1)) * (LAT_MAX - LAT_MIN);
        for (int x = 0; x < w; x++) {
            double lon = LON_MIN + ((double)x / (double)(w - 1)) * (LON_MAX - LON_MIN);
            int xm = x > 0 ? x - 1 : x;
            int xp = x < w - 1 ? x + 1 : x;
            int ym = y > 0 ? y - 1 : y;
            int yp = y < h - 1 ? y + 1 : y;

            float dzdx = (elev[y * w + xp] - elev[y * w + xm]) * 9.0f;
            float dzdy = (elev[yp * w + x] - elev[ym * w + x]) * 9.0f;
            float invLen = 1.0f / sqrtf(dzdx * dzdx + dzdy * dzdy + 1.0f);
            float shade = clampf((-dzdx * lx - dzdy * ly + lz) * invLen, 0.30f, 1.30f);
            float ridge = clampf(sqrtf(dzdx * dzdx + dzdy * dzdy) * 0.35f, 0.0f, 1.0f);

            unsigned char r, g, b;
            biome_base_rgb(lon, lat, elev[y * w + x], ridge, &r, &g, &b);

            float mult = (elev[y * w + x] < 0.0f) ? (0.90f + 0.10f * shade) : shade;
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 3u;
            rgb[idx + 0] = clamp_u8((double)r * mult);
            rgb[idx + 1] = clamp_u8((double)g * mult);
            rgb[idx + 2] = clamp_u8((double)b * mult);
        }
    }

    tex->width = w;
    tex->height = h;
    tex->rgb = rgb;
    tex->elevation = elev;
    tex->loadedFromFile = 0;
    return 1;
}

int terrain_tex_save_bmp(const TerrainTexture_t *tex, const char *bmpPath) {
    if (!tex || !tex->rgb || !bmpPath || tex->width <= 0 || tex->height <= 0) return 0;
    FILE *fp = fopen(bmpPath, "wb");
    if (!fp) return 0;

    DWORD rowStride = (DWORD)(((tex->width * 3 + 3) / 4) * 4);
    DWORD imgSize = rowStride * (DWORD)tex->height;

    BITMAPFILEHEADER bf;
    BITMAPINFOHEADER bi;
    memset(&bf, 0, sizeof(bf));
    memset(&bi, 0, sizeof(bi));

    bf.bfType = 0x4D42;
    bf.bfOffBits = sizeof(bf) + sizeof(bi);
    bf.bfSize = bf.bfOffBits + imgSize;

    bi.biSize = sizeof(bi);
    bi.biWidth = tex->width;
    bi.biHeight = -tex->height;
    bi.biPlanes = 1;
    bi.biBitCount = 24;
    bi.biCompression = BI_RGB;

    fwrite(&bf, 1, sizeof(bf), fp);
    fwrite(&bi, 1, sizeof(bi), fp);

    unsigned char *row = (unsigned char *)calloc(1, rowStride);
    if (!row) {
        fclose(fp);
        return 0;
    }
    for (int y = 0; y < tex->height; y++) {
        const unsigned char *src = tex->rgb + (size_t)y * (size_t)tex->width * 3u;
        for (int x = 0; x < tex->width; x++) {
            row[x * 3 + 0] = src[x * 3 + 2];
            row[x * 3 + 1] = src[x * 3 + 1];
            row[x * 3 + 2] = src[x * 3 + 0];
        }
        fwrite(row, 1, rowStride, fp);
    }
    free(row);
    fclose(fp);
    return 1;
}

void terrain_tex_free(TerrainTexture_t *tex) {
    if (!tex) return;
    free(tex->rgb);
    free(tex->elevation);
    memset(tex, 0, sizeof(*tex));
}

static void draw_wind_arrow(HDC hdc, int cx, int cy, double fromDeg, double speedKmh, int phase) {
    double toRad = ((fromDeg + 180.0) * M_PI) / 180.0;
    double len = 14.0 + clampf((float)(speedKmh * 0.45), 0.0f, 18.0f);
    double drift = (double)((phase * 2) % 8) - 4.0;

    int x0 = (int)(cx - cos(toRad) * (len * 0.5) + cos(toRad) * drift * 0.25);
    int y0 = (int)(cy - sin(toRad) * (len * 0.5) + sin(toRad) * drift * 0.25);
    int x1 = (int)(cx + cos(toRad) * (len * 0.5) + cos(toRad) * drift * 0.25);
    int y1 = (int)(cy + sin(toRad) * (len * 0.5) + sin(toRad) * drift * 0.25);

    HPEN pen = CreatePen(PS_SOLID, 2, RGB(15, 23, 42));
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    MoveToEx(hdc, x0, y0, NULL);
    LineTo(hdc, x1, y1);

    double headAngle = 0.48;
    int hx1 = (int)(x1 - cos(toRad - headAngle) * 7.0);
    int hy1 = (int)(y1 - sin(toRad - headAngle) * 7.0);
    int hx2 = (int)(x1 - cos(toRad + headAngle) * 7.0);
    int hy2 = (int)(y1 - sin(toRad + headAngle) * 7.0);
    MoveToEx(hdc, x1, y1, NULL);
    LineTo(hdc, hx1, hy1);
    MoveToEx(hdc, x1, y1, NULL);
    LineTo(hdc, hx2, hy2);

    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

static void terrain_tex_overlay_physiographic_divisions(HDC hdc, RECT mapRc) {
    static const struct {
        const char *code;
        double lon;
        double lat;
    } kDivLabels[6] = {
        { "PM-1 Northern Mtns",  81.5, 32.8 },
        { "PM-2 Northern Plains", 81.2, 26.8 },
        { "PM-3 Peninsular Plat.",78.3, 19.0 },
        { "PM-4 Thar Desert",     71.5, 26.6 },
        { "PM-5 Coastal Plains",  75.2, 14.0 },
        { "PM-6 Islands",         92.8, 10.6 }
    };

    HPEN pen = CreatePen(PS_DOT, 1, RGB(30, 41, 59));
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(15, 23, 42));

    for (int i = 0; i < 6; i++) {
        double u = (kDivLabels[i].lon - LON_MIN) / (LON_MAX - LON_MIN);
        double v = (LAT_MAX - kDivLabels[i].lat) / (LAT_MAX - LAT_MIN);
        int x = mapRc.left + (int)(u * (mapRc.right - mapRc.left));
        int y = mapRc.top + (int)(v * (mapRc.bottom - mapRc.top));
        TextOutA(hdc, x - 24, y - 6, kDivLabels[i].code, (int)strlen(kDivLabels[i].code));
    }

    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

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
) {
    int w = dst.right - dst.left;
    int h = dst.bottom - dst.top;
    if (w <= 16 || h <= 16) return;

    HBRUSH bg = CreateSolidBrush(RGB(244, 247, 250));
    FillRect(hdc, &dst, bg);
    DeleteObject(bg);

    RECT mapRc = { dst.left + 38, dst.top + 34, dst.right - 18, dst.bottom - 38 };
    if (mapRc.right <= mapRc.left + 40 || mapRc.bottom <= mapRc.top + 40) return;

    if (tex && tex->rgb && tex->width > 0 && tex->height > 0) {
        int mw = mapRc.right - mapRc.left;
        int mh = mapRc.bottom - mapRc.top;

        BITMAPINFO bmi;
        memset(&bmi, 0, sizeof(bmi));
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = tex->width;
        bmi.bmiHeader.biHeight = -tex->height;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 24;
        bmi.bmiHeader.biCompression = BI_RGB;

        unsigned char *bgr = (unsigned char *)malloc((size_t)tex->width * (size_t)tex->height * 3u);
        if (bgr) {
            for (size_t i = 0; i < (size_t)tex->width * (size_t)tex->height; i++) {
                bgr[i * 3 + 0] = tex->rgb[i * 3 + 2];
                bgr[i * 3 + 1] = tex->rgb[i * 3 + 1];
                bgr[i * 3 + 2] = tex->rgb[i * 3 + 0];
            }
            double spanLon = (LON_MAX - LON_MIN) / (zoom > 0.1 ? zoom : 1.0);
            double spanLat = (LAT_MAX - LAT_MIN) / (zoom > 0.1 ? zoom : 1.0);
            double centerLon = 0.5 * (LON_MAX + LON_MIN) + panLon;
            double centerLat = 0.5 * (LAT_MAX + LAT_MIN) + panLat;

            double u0 = ((centerLon - spanLon * 0.5) - LON_MIN) / (LON_MAX - LON_MIN);
            double u1 = ((centerLon + spanLon * 0.5) - LON_MIN) / (LON_MAX - LON_MIN);
            double v0 = (LAT_MAX - (centerLat + spanLat * 0.5)) / (LAT_MAX - LAT_MIN);
            double v1 = (LAT_MAX - (centerLat - spanLat * 0.5)) / (LAT_MAX - LAT_MIN);

            int sx = (int)(u0 * tex->width);
            int sy = (int)(v0 * tex->height);
            int sw = (int)((u1 - u0) * tex->width);
            int sh = (int)((v1 - v0) * tex->height);
            if (sw < 1) sw = 1;
            if (sh < 1) sh = 1;

            StretchDIBits(hdc, mapRc.left, mapRc.top, mw, mh,
                          sx, tex->height - (sy + sh), sw, sh,
                          bgr, &bmi, DIB_RGB_COLORS, SRCCOPY);
            free(bgr);
        }
    }

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(15, 23, 42));

    if (showGrid) {
        HPEN gridPen = CreatePen(PS_DOT, 1, RGB(51, 65, 85));
        HGDIOBJ oldPen = SelectObject(hdc, gridPen);
        char lbl[32];

        for (int lon = 70; lon <= 96; lon += 6) {
            double t = (double)(lon - LON_MIN) / (LON_MAX - LON_MIN);
            int x = mapRc.left + (int)(t * (mapRc.right - mapRc.left));
            MoveToEx(hdc, x, mapRc.top, NULL);
            LineTo(hdc, x, mapRc.bottom);
            snprintf(lbl, sizeof(lbl), "%d\xB0" "E", lon);
            TextOutA(hdc, x - 14, mapRc.bottom + 4, lbl, (int)strlen(lbl));
        }
        for (int lat = 9; lat <= 35; lat += 8) {
            double t = (double)(LAT_MAX - lat) / (LAT_MAX - LAT_MIN);
            int y = mapRc.top + (int)(t * (mapRc.bottom - mapRc.top));
            MoveToEx(hdc, mapRc.left, y, NULL);
            LineTo(hdc, mapRc.right, y);
            snprintf(lbl, sizeof(lbl), "%d\xB0" "N", lat);
            TextOutA(hdc, dst.left + 2, y - 7, lbl, (int)strlen(lbl));
        }
        SelectObject(hdc, oldPen);
        DeleteObject(gridPen);
    }

    FrameRect(hdc, &mapRc, (HBRUSH)GetStockObject(BLACK_BRUSH));

    if (atlasTitle) {
        RECT tr = { mapRc.left + 80, dst.top + 4, mapRc.right - 80, mapRc.top - 2 };
        DrawTextA(hdc, atlasTitle, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    if (showWind && stations && stationCount > 0) {
        for (int i = 0; i < stationCount; i++) {
            double u = (stations[i].lon - LON_MIN) / (LON_MAX - LON_MIN);
            double v = (LAT_MAX - stations[i].lat) / (LAT_MAX - LAT_MIN);
            int px = mapRc.left + (int)(u * (mapRc.right - mapRc.left));
            int py = mapRc.top + (int)(v * (mapRc.bottom - mapRc.top));
            draw_wind_arrow(hdc, px, py, stations[i].windFromDeg, stations[i].windSpeedKmh, animPhase);
        }
    }

    RECT sb = { mapRc.left + 14, mapRc.bottom - 34, mapRc.left + 164, mapRc.bottom - 12 };
    HBRUSH whiteBr = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(hdc, &sb, whiteBr);
    DeleteObject(whiteBr);
    FrameRect(hdc, &sb, (HBRUSH)GetStockObject(BLACK_BRUSH));
    RECT sbHalf = { sb.left + 8, sb.top + 18, sb.left + 74, sb.top + 24 };
    FillRect(hdc, &sbHalf, (HBRUSH)GetStockObject(BLACK_BRUSH));
    TextOutA(hdc, sb.left + 8, sb.top + 2, "0      250     500 km", 21);

    int nx = mapRc.right - 34, ny = mapRc.top + 38;
    Ellipse(hdc, nx - 18, ny - 18, nx + 18, ny + 18);
    TextOutA(hdc, nx - 4, ny - 32, "N", 1);

    if (showLegend) {
        terrain_tex_overlay_physiographic_divisions(hdc, mapRc);

        static const struct { const char *label; COLORREF col; } items[6] = {
            { "Trans-Himalaya",    RGB(234, 238, 242) },
            { "Himalayas / Ghats", RGB(158, 126,  98) },
            { "Peninsular Plat.",  RGB(232, 196, 152) },
            { "Northern Plains",   RGB(188, 214, 152) },
            { "Thar Desert",       RGB(244, 216, 132) },
            { "Coastal / Islands", RGB(128, 203, 196) }
        };
        RECT leg = { mapRc.right - 178, mapRc.bottom - 134, mapRc.right - 10, mapRc.bottom - 10 };
        HBRUSH legBg = CreateSolidBrush(RGB(255, 255, 255));
        FillRect(hdc, &leg, legBg);
        DeleteObject(legBg);
        FrameRect(hdc, &leg, (HBRUSH)GetStockObject(BLACK_BRUSH));

        for (int i = 0; i < 6; i++) {
            RECT sw = { leg.left + 8, leg.top + 8 + i * 19, leg.left + 26, leg.top + 21 + i * 19 };
            HBRUSH b = CreateSolidBrush(items[i].col);
            FillRect(hdc, &sw, b);
            DeleteObject(b);
            FrameRect(hdc, &sw, (HBRUSH)GetStockObject(BLACK_BRUSH));
            TextOutA(hdc, sw.right + 6, sw.top, items[i].label, (int)strlen(items[i].label));
        }
    }
}