#include "monsoon_overlay.h"
#include <math.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static POINT geoPt(double lon, double lat, RECT rc,
                   double minLon, double maxLon, double minLat, double maxLat) {
    POINT p;
    double w = (double)(rc.right - rc.left);
    double h = (double)(rc.bottom - rc.top);
    p.x = rc.left + (LONG)(((lon - minLon) / (maxLon - minLon)) * w);
    p.y = rc.top  + (LONG)(((maxLat - lat) / (maxLat - minLat)) * h);
    return p;
}

static void drawFlowArrow(HDC hdc, POINT tip, double angleRad, int size, COLORREF color) {
    HPEN pen = CreatePen(PS_SOLID, 2, color);
    HBRUSH brush = CreateSolidBrush(color);
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, brush);

    POINT tri[3];
    tri[0] = tip;
    tri[1].x = tip.x - (LONG)(size * cos(angleRad - 0.45));
    tri[1].y = tip.y - (LONG)(size * sin(angleRad - 0.45));
    tri[2].x = tip.x - (LONG)(size * cos(angleRad + 0.45));
    tri[2].y = tip.y - (LONG)(size * sin(angleRad + 0.45));
    Polygon(hdc, tri, 3);

    SelectObject(hdc, op);
    SelectObject(hdc, ob);
    DeleteObject(pen);
    DeleteObject(brush);
}

/* ==================== IMAGE 2: WITHDRAWAL OF SW MONSOON 2026 ==================== */
static const MonsoonPt_t g_wd_n_17sep[] = {{73.8,33.5},{74.6,31.2},{74.2,28.8},{72.8,26.0},{70.5,24.0},{68.8,22.8}};
static const MonsoonPt_t g_wd_n_20sep[] = {{73.0,34.5},{74.8,31.8},{75.8,28.5},{74.2,25.6},{71.4,23.2},{69.2,21.9}};
static const MonsoonPt_t g_wd_n_25sep[] = {{78.5,32.5},{78.0,29.5},{76.2,26.2},{73.2,23.6},{70.0,21.5}};
static const MonsoonPt_t g_wd_n_30sep[] = {{79.8,30.2},{79.2,26.8},{77.2,23.5},{74.0,21.2},{70.8,19.8}};
static const MonsoonPt_t g_wd_n_05oct[] = {{84.0,27.5},{83.2,24.0},{80.5,21.2},{76.5,19.2},{72.5,17.8}};
static const MonsoonPt_t g_wd_n_10oct[] = {{86.2,27.0},{85.8,23.5},{82.5,20.2},{78.0,17.8},{72.0,15.2}};
static const MonsoonPt_t g_wd_n_15oct[] = {{90.5,17.0},{86.0,17.2},{81.5,16.4},{77.5,14.2},{74.2,11.6}};

static const MonsoonPt_t g_wd_a_19sep[] = {{70.0,25.5},{72.6,25.8},{73.8,26.8},{73.0,27.8}};
static const MonsoonPt_t g_wd_a_21sep[] = {{74.5,31.2},{76.2,29.2},{76.5,26.5},{74.2,24.8},{70.2,24.2}};
static const MonsoonPt_t g_wd_a_23sep[] = {{75.5,30.5},{77.5,27.8},{77.0,24.8},{73.5,22.8},{69.5,21.6}};
static const MonsoonPt_t g_wd_a_03oct[] = {{84.5,25.5},{83.8,22.5},{80.5,19.5},{76.0,17.5},{72.0,16.0}};
static const MonsoonPt_t g_wd_a_08oct[] = {{85.8,25.2},{84.8,21.8},{81.2,18.2},{77.0,15.8},{72.5,14.0}};
static const MonsoonPt_t g_wd_a_12oct[] = {{88.2,25.2},{87.2,21.2},{83.5,17.8},{78.5,15.0},{73.8,13.0}};

static const MonsoonIsochrone_t g_withdrawal2026[] = {
    {"17 Sept",       0, 6, g_wd_n_17sep},
    {"20 Sept",       0, 6, g_wd_n_20sep},
    {"25 Sept",       0, 5, g_wd_n_25sep},
    {"30 Sept",       0, 5, g_wd_n_30sep},
    {"5 Oct",         0, 5, g_wd_n_05oct},
    {"10 Oct",        0, 5, g_wd_n_10oct},
    {"15 Oct",        0, 5, g_wd_n_15oct},
    {"19-20 Sept",    1, 4, g_wd_a_19sep},
    {"21 Sept-02 Oct",1, 5, g_wd_a_21sep},
    {"23 Sept-02 Oct",1, 5, g_wd_a_23sep},
    {"03-07 Oct",     1, 5, g_wd_a_03oct},
    {"08-11 Oct",     1, 5, g_wd_a_08oct},
    {"12-14 Oct",     1, 5, g_wd_a_12oct},
};

/* ==================== IMAGE 3: ADVANCE / ONSET OF SW MONSOON 2026 ==================== */
static const MonsoonPt_t g_on_n_22may[] = {{95.8,19.2},{92.5,15.0},{88.5,10.5},{84.0,6.5},{80.5,4.2}};
static const MonsoonPt_t g_on_n_26may[] = {{94.5,21.8},{91.0,17.5},{86.5,12.5},{81.5,8.2},{76.2,4.5}};
static const MonsoonPt_t g_on_n_01jun[] = {{91.5,23.5},{88.5,18.5},{84.0,13.5},{78.0,8.5},{72.8,7.6}};
static const MonsoonPt_t g_on_n_05jun[] = {{85.5,27.2},{86.0,22.5},{84.5,17.5},{80.5,13.2},{74.5,13.5}};
static const MonsoonPt_t g_on_n_10jun[] = {{83.5,27.8},{84.2,23.2},{82.0,18.5},{77.5,16.0},{72.0,15.8}};
static const MonsoonPt_t g_on_n_15jun[] = {{81.5,28.5},{82.5,24.2},{79.2,20.2},{74.5,18.8},{71.0,17.8}};
static const MonsoonPt_t g_on_n_20jun[] = {{78.5,31.2},{78.2,27.5},{77.5,23.5},{74.0,20.8},{70.8,19.2}};
static const MonsoonPt_t g_on_n_25jun[] = {{78.5,33.8},{77.5,29.5},{76.0,25.2},{73.0,22.0},{70.0,20.5}};
static const MonsoonPt_t g_on_n_30jun[] = {{73.8,33.2},{75.2,29.5},{75.8,25.5},{72.5,23.0},{69.5,22.2}};
static const MonsoonPt_t g_on_n_05jul[] = {{72.5,31.0},{74.0,28.0},{73.5,25.0},{69.2,23.4}};
static const MonsoonPt_t g_on_n_08jul[] = {{71.2,30.2},{72.8,27.2},{71.0,25.2},{68.8,24.0}};

static const MonsoonPt_t g_on_a_16may[] = {{94.8,15.8},{90.5,11.5},{85.0,7.5},{79.5,4.8},{74.5,3.8}};
static const MonsoonPt_t g_on_a_18may[] = {{94.5,17.2},{89.8,12.8},{84.2,8.5},{78.0,5.2},{71.0,5.0}};
static const MonsoonPt_t g_on_a_23may[] = {{93.5,18.5},{88.5,14.0},{82.5,9.5},{76.5,6.2},{66.0,6.5}};
static const MonsoonPt_t g_on_a_30may[] = {{93.8,21.5},{88.5,16.5},{82.5,11.2},{76.0,7.5},{62.5,9.8}};
static const MonsoonPt_t g_on_a_04jun[] = {{91.8,23.2},{86.8,18.2},{81.2,12.8},{74.5,10.5},{62.5,14.0}};
static const MonsoonPt_t g_on_a_06jun[] = {{90.5,24.5},{85.5,19.8},{79.8,15.0},{73.5,15.8},{62.5,17.2}};
static const MonsoonPt_t g_on_a_09jun[] = {{85.8,25.5},{84.5,21.0},{79.5,17.2},{72.5,18.0},{62.5,19.2}};
static const MonsoonPt_t g_on_a_12jun[] = {{82.0,26.8},{82.5,22.8},{78.5,19.8},{72.0,19.8},{62.5,21.0}};
static const MonsoonPt_t g_on_a_01jul[] = {{73.5,30.5},{75.8,27.0},{74.5,24.0},{69.5,23.0}};
static const MonsoonPt_t g_on_a_09jul[] = {{71.0,29.5},{72.0,27.0},{70.2,25.0},{68.8,24.2}};

static const MonsoonIsochrone_t g_onset2026[] = {
    {"22 May",        0, 5, g_on_n_22may},
    {"26 May",        0, 5, g_on_n_26may},
    {"1 June",        0, 5, g_on_n_01jun},
    {"5 June",        0, 5, g_on_n_05jun},
    {"10 June",       0, 5, g_on_n_10jun},
    {"15 June",       0, 5, g_on_n_15jun},
    {"20 June",       0, 5, g_on_n_20jun},
    {"25 June",       0, 5, g_on_n_25jun},
    {"30 June",       0, 5, g_on_n_30jun},
    {"5 July",        0, 4, g_on_n_05jul},
    {"8 July",        0, 4, g_on_n_08jul},
    {"16-17 May",     1, 5, g_on_a_16may},
    {"18-22 May",     1, 5, g_on_a_18may},
    {"23-26 May",     1, 5, g_on_a_23may},
    {"30 May-03 Jun", 1, 5, g_on_a_30may},
    {"04 June",       1, 5, g_on_a_04jun},
    {"06-07 June",    1, 5, g_on_a_06jun},
    {"09-10 June",    1, 5, g_on_a_09jun},
    {"12-29 June",    1, 5, g_on_a_12jun},
    {"01 July",       1, 4, g_on_a_01jul},
    {"09 July",       1, 4, g_on_a_09jul},
};

void monsoon_overlay_draw(
    HDC hdc,
    RECT mapRect,
    double minLon, double maxLon,
    double minLat, double maxLat,
    int selectedYear,
    MonsoonViewMode_t mode,
    int animPhase
) {
    if (mode == MONSOON_VIEW_NONE) return;

    const MonsoonIsochrone_t *list = (mode == MONSOON_VIEW_WITHDRAWAL) ? g_withdrawal2026 : g_onset2026;
    int listCount = (mode == MONSOON_VIEW_WITHDRAWAL)
                    ? (int)(sizeof(g_withdrawal2026) / sizeof(g_withdrawal2026[0]))
                    : (int)(sizeof(g_onset2026) / sizeof(g_onset2026[0]));

    /* Subtle shift for historical years so previous-year selection visibly updates lines */
    int yearDelta = 2026 - selectedYear;
    double lonShift = (yearDelta == 0) ? 0.0 : (double)((yearDelta % 3) - 1) * 0.45;
    double latShift = (yearDelta == 0) ? 0.0 : (double)((yearDelta % 2) ? 0.35 : -0.35);

    COLORREF colNormal = RGB(220, 0, 0);   /* Red: Normal Dates */
    COLORREF colActual = RGB(0, 50, 220);  /* Blue: Actual Dates */

    HPEN penNormal = CreatePen(PS_SOLID, 2, colNormal);
    HPEN penActual = CreatePen(PS_SOLID, 2, colActual);
    HFONT labelFont = CreateFontA(13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                  ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  DEFAULT_QUALITY, DEFAULT_PITCH, "Segoe UI");
    HFONT titleFont = CreateFontA(16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                  ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  DEFAULT_QUALITY, DEFAULT_PITCH, "Segoe UI");

    int saved = SaveDC(hdc);
    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, labelFont);

    for (int i = 0; i < listCount; i++) {
        const MonsoonIsochrone_t *iso = &list[i];
        COLORREF col = iso->isActual ? colActual : colNormal;
        SelectObject(hdc, iso->isActual ? penActual : penNormal);
        SetTextColor(hdc, col);

        POINT prev = {0, 0};
        for (int j = 0; j < iso->count; j++) {
            double shift = iso->isActual ? 1.0 : 0.0;
            POINT p = geoPt(iso->pts[j].lon + shift * lonShift,
                            iso->pts[j].lat + shift * latShift,
                            mapRect, minLon, maxLon, minLat, maxLat);
            if (j == 0) MoveToEx(hdc, p.x, p.y, NULL);
            else        LineTo(hdc, p.x, p.y);
            prev = p;
        }

        /* Label at start of each isochrone */
        POINT lp = geoPt(iso->pts[0].lon + (iso->isActual ? lonShift : 0.0),
                         iso->pts[0].lat + (iso->isActual ? latShift : 0.0),
                         mapRect, minLon, maxLon, minLat, maxLat);
        TextOutA(hdc, lp.x - 18, lp.y - 14, iso->label, (int)strlen(iso->label));

        /* Cloud-flow directional arrowhead along each actual line */
        if (iso->isActual && iso->count >= 2) {
            int k = (iso->count / 2);
            POINT a = geoPt(iso->pts[k - 1].lon + lonShift, iso->pts[k - 1].lat + latShift,
                            mapRect, minLon, maxLon, minLat, maxLat);
            POINT b = geoPt(iso->pts[k].lon + lonShift, iso->pts[k].lat + latShift,
                            mapRect, minLon, maxLon, minLat, maxLat);
            double ang = atan2((double)(b.y - a.y), (double)(b.x - a.x));
            double t = 0.25 + 0.5 * (double)((animPhase + i * 7) % 20) / 20.0;
            POINT mid = { (LONG)(a.x + (b.x - a.x) * t), (LONG)(a.y + (b.y - a.y) * t) };
            drawFlowArrow(hdc, mid, ang, 7, col);
        }
        (void)prev;
    }

    /* Top Title Banner */
    char title[128];
    if (mode == MONSOON_VIEW_WITHDRAWAL) {
        snprintf(title, sizeof(title), "Withdrawal of Southwest Monsoon %d", selectedYear);
    } else {
        snprintf(title, sizeof(title), "Advance of Southwest Monsoon %d", selectedYear);
    }
    SelectObject(hdc, titleFont);
    RECT titleRc = { mapRect.left + 120, mapRect.top + 8, mapRect.right - 120, mapRect.top + 36 };
    HBRUSH titleBg = CreateSolidBrush(RGB(230, 200, 175));
    FillRect(hdc, &titleRc, titleBg);
    FrameRect(hdc, &titleRc, (HBRUSH)GetStockObject(BLACK_BRUSH));
    SetTextColor(hdc, RGB(0, 0, 0));
    DrawTextA(hdc, title, -1, &titleRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DeleteObject(titleBg);

    /* Bottom Summary Note */
    char summary[160];
    if (mode == MONSOON_VIEW_WITHDRAWAL) {
        snprintf(summary, sizeof(summary),
                 "Southwest monsoon withdrawn from entire country on 15 October %d", selectedYear);
    } else {
        snprintf(summary, sizeof(summary),
                 "SW Monsoon covered the entire country on 09 July %d", selectedYear);
    }
    RECT sumRc = { mapRect.left + 18, mapRect.bottom - 76, mapRect.right - 18, mapRect.bottom - 52 };
    HBRUSH sumBg = CreateSolidBrush(RGB(235, 255, 195));
    FillRect(hdc, &sumRc, sumBg);
    SetTextColor(hdc, RGB(0, 75, 25));
    DrawTextA(hdc, summary, -1, &sumRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DeleteObject(sumBg);

    /* Legend Box (Red = Normal, Blue = Actual) */
    RECT legRc = { mapRect.left + 18, mapRect.bottom - 48, mapRect.left + 260, mapRect.bottom - 8 };
    HBRUSH legBg = CreateSolidBrush(RGB(235, 244, 255));
    FillRect(hdc, &legRc, legBg);
    FrameRect(hdc, &legRc, (HBRUSH)GetStockObject(BLACK_BRUSH));
    DeleteObject(legBg);

    SelectObject(hdc, labelFont);
    SelectObject(hdc, penNormal);
    MoveToEx(hdc, legRc.left + 10, legRc.top + 12, NULL);
    LineTo(hdc, legRc.left + 44, legRc.top + 12);
    SetTextColor(hdc, colNormal);
    TextOutA(hdc, legRc.left + 52, legRc.top + 4,
             (mode == MONSOON_VIEW_WITHDRAWAL) ? "Normal Dates of Withdrawal" : "Normal Dates of Onset",
             (mode == MONSOON_VIEW_WITHDRAWAL) ? 26 : 21);

    SelectObject(hdc, penActual);
    MoveToEx(hdc, legRc.left + 10, legRc.top + 28, NULL);
    LineTo(hdc, legRc.left + 44, legRc.top + 28);
    SetTextColor(hdc, colActual);
    TextOutA(hdc, legRc.left + 52, legRc.top + 20,
             (mode == MONSOON_VIEW_WITHDRAWAL) ? "Actual Dates of Withdrawal" : "Actual Dates of Onset",
             (mode == MONSOON_VIEW_WITHDRAWAL) ? 26 : 21);

    RestoreDC(hdc, saved);
    DeleteObject(penNormal);
    DeleteObject(penActual);
    DeleteObject(labelFont);
    DeleteObject(titleFont);
}