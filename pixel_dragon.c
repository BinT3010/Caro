/* ===================== PIXEL_DRAGON: Hoa Long du ton kieu pixel art (sanh cho) =====================
 * Con rong hung du (phong cach dark-fantasy 16-bit) duoc ve bang cac duong cong Bezier sinh hoc
 * o do phan giai gap PD_SS lan roi "pixel hoa" ve bang mau 16 mau nui lua (den tim -> do huyet ->
 * do ruc -> cam dung nham -> vang lua, sung xuong khoi) + vien toi 1 diem anh.
 * He toa do thiet ke (don vi): chu R tu x 40..150, chu O x 170..280, mep tren chu y = 182.
 * Chu ky 4 giay: nam ngu (canh cup, dau gac len chu R) -> mo mat ruc -> ngoi day giang canh quy
 * -> phun luong lua du doi qua chu CA -> nam ngu lai.
 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include "pixel_dragon.h"

#define PD_SS 4                       /* ve vector gap 4 lan moi diem pixel */
#define PD_X0 (-430)                  /* bien trai rong cho luong lua dai qua chu CA */
#define PD_Y0 (-48)                   /* bien tren chua cho canh quy va sung cao */
#define PD_X1 480                     /* bien phai cho canh doi va ngon lua duoi */
#define PD_Y1 335
#define PI_ 3.14159265358979

/* Chuyen toa do thiet ke chuan tren khung 480x270 (R=242..277, O=282..317, top=54) sang don vi PD. */
#define U_SCALE (240.0 / 76.0)
static double toDX(double sx) { return 40.0 + (sx - 242.0) * U_SCALE; }
static double toDY(double sy) { return 182.0 + (sy - 54.0) * U_SCALE; }
#define SX(x) ((LONG)floor(toDX(x) + 0.5))
#define SY(y) ((LONG)floor(toDY(y) + 0.5))
#define LW_(w) ((int)floor((w) * U_SCALE + 0.5))

static double lerp(double a, double b, double t) { return a + (b - a) * t; }

static HDC dc;
static const DragonPose *P;
static int LAYER;
#define DRAW_BODY (LAYER != DRAGON_HEAD)
#define DRAW_HEAD (LAYER != DRAGON_BODY)
#define DR_DARK RGB(20, 4, 10)

static COLORREF mix(COLORREF a, COLORREF b, double t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t),
               (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t),
               (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t));
}

static void fillRectD(double x, double y, double w, double h, COLORREF c) {
    RECT r = { (LONG)floor(x), (LONG)floor(y), (LONG)ceil(x + w), (LONG)ceil(y + h) };
    SetDCBrushColor(dc, c);
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}

static HPEN mkPen(COLORREF c, int w) {
    LOGBRUSH lb = { BS_SOLID, c, 0 };
    return ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, w < 1 ? 1 : w, &lb, 0, NULL);
}

static void finish(COLORREF fillC, COLORREF lineC, int lw, int doFill) {
    HPEN p = lw > 0 ? mkPen(lineC, lw) : NULL;
    HGDIOBJ op = SelectObject(dc, p ? (HGDIOBJ)p : GetStockObject(NULL_PEN));
    SetDCBrushColor(dc, fillC);
    HGDIOBJ ob = SelectObject(dc, doFill ? GetStockObject(DC_BRUSH) : GetStockObject(NULL_BRUSH));
    if (doFill && lw > 0) StrokeAndFillPath(dc);
    else if (doFill) FillPath(dc);
    else StrokePath(dc);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    if (p) DeleteObject(p);
}

/* Duong bao Bezier bac 3: n = 1 + 3*k diem (luon hop le voi PolyBezierTo). */
typedef struct { POINT pt[64]; int n; } BPath;

static void bpStart(BPath *b, double sx, double sy) {
    b->n = 1;
    b->pt[0].x = SX(sx);
    b->pt[0].y = SY(sy);
}

static void bpCubic(BPath *b, double c1x, double c1y, double c2x, double c2y, double ex, double ey) {
    if (b->n + 3 > 64) return;
    b->pt[b->n].x = SX(c1x); b->pt[b->n].y = SY(c1y); b->n++;
    b->pt[b->n].x = SX(c2x); b->pt[b->n].y = SY(c2y); b->n++;
    b->pt[b->n].x = SX(ex);  b->pt[b->n].y = SY(ey);  b->n++;
}

static void bpLine(BPath *b, double ex, double ey) {
    if (b->n < 1 || b->n + 3 > 64) return;
    double x0 = b->pt[b->n - 1].x, y0 = b->pt[b->n - 1].y;
    double x1 = toDX(ex), y1 = toDY(ey);
    b->pt[b->n].x = (LONG)floor(x0 + (x1 - x0) / 3.0 + 0.5);     b->pt[b->n].y = (LONG)floor(y0 + (y1 - y0) / 3.0 + 0.5);     b->n++;
    b->pt[b->n].x = (LONG)floor(x0 + 2.0 * (x1 - x0) / 3.0 + 0.5); b->pt[b->n].y = (LONG)floor(y0 + 2.0 * (y1 - y0) / 3.0 + 0.5); b->n++;
    b->pt[b->n].x = (LONG)floor(x1 + 0.5);                         b->pt[b->n].y = (LONG)floor(y1 + 0.5);                         b->n++;
}

static void bpPath(const BPath *b, int close) {
    BeginPath(dc);
    MoveToEx(dc, b->pt[0].x, b->pt[0].y, NULL);
    if (b->n > 1) PolyBezierTo(dc, b->pt + 1, (DWORD)(b->n - 1));
    if (close) CloseFigure(dc);
    EndPath(dc);
}

static void bpShade3(const BPath *b, COLORREF c0, COLORREF c1, COLORREF c2, double sy0, double sy1, double olW) {
    double y0 = toDY(sy0), y1 = toDY(sy1);
    if (y1 <= y0) y1 = y0 + 2.0;
    bpPath(b, 1);
    SaveDC(dc);
    SelectClipPath(dc, RGN_AND);
    for (double y = y0 - 6.0; y <= y1 + 6.0; y += 2.2) {
        double t = (y - y0) / (y1 - y0);
        COLORREF c = t < 0.5 ? mix(c0, c1, t * 2.0) : mix(c1, c2, (t - 0.5) * 2.0);
        fillRectD(PD_X0 - 40, y, PD_X1 - PD_X0 + 80, 2.8, c);
    }
    RestoreDC(dc, -1);
    if (olW > 0) { bpPath(b, 1); finish(0, DR_DARK, LW_(olW), 0); }
}

static void bpFill(const BPath *b, COLORREF fillC, COLORREF olC, double olW) {
    bpPath(b, 1);
    finish(fillC, olC, olW > 0 ? LW_(olW) : 0, 1);
}

static void bpStroke(const BPath *b, COLORREF c, double w) {
    bpPath(b, 0);
    finish(0, c, LW_(w), 0);
}

static void strokeCubic(double x0, double y0, double c1x, double c1y, double c2x, double c2y, double x1, double y1, COLORREF c, double w) {
    BPath b;
    bpStart(&b, x0, y0);
    bpCubic(&b, c1x, c1y, c2x, c2y, x1, y1);
    bpStroke(&b, c, w);
}

static void ellS(double sx, double sy, double sw, double sh, COLORREF fillC, COLORREF olC, double olW) {
    BeginPath(dc);
    Ellipse(dc, SX(sx), SY(sy), SX(sx + sw), SY(sy + sh));
    EndPath(dc);
    finish(fillC, olC, olW > 0 ? LW_(olW) : 0, 1);
}

static void scaleTex(const BPath *clip, double sx0, double sy0, double sx1, double sy1, double stepS, COLORREF c) {
    bpPath(clip, 1);
    SaveDC(dc);
    SelectClipPath(dc, RGN_AND);
    int step = LW_(stepS);
    if (step < 6) step = 6;
    HPEN pn = mkPen(c, LW_(0.95));
    HGDIOBJ op = SelectObject(dc, pn);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    int x0 = SX(sx0), y0 = SY(sy0), x1 = SX(sx1), y1 = SY(sy1), row = 0;
    for (int y = y0; y < y1; y += step * 2 / 3, row++)
        for (int x = x0 + (row % 2) * step / 2; x < x1; x += step)
            Arc(dc, x - step / 2, y - step / 2, x + step / 2, y + step / 2, x + step / 2, y, x - step / 2, y);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(pn);
    RestoreDC(dc, -1);
}

static void xfRotateD(double px, double py, double deg) {
    double a = deg * PI_ / 180.0, c = cos(a), s = sin(a);
    XFORM x = { (FLOAT)c, (FLOAT)s, (FLOAT)-s, (FLOAT)c, (FLOAT)(px - px * c + py * s), (FLOAT)(py - px * s - py * c) };
    ModifyWorldTransform(dc, &x, MWT_LEFTMULTIPLY);
}

static void xfTranslateD(double dx, double dy) {
    XFORM x = { 1, 0, 0, 1, (FLOAT)dx, (FLOAT)dy };
    ModifyWorldTransform(dc, &x, MWT_LEFTMULTIPLY);
}

static void xfScaleD(double px, double py, double sc) {
    XFORM x = { (FLOAT)sc, 0, 0, (FLOAT)sc, (FLOAT)(px * (1.0 - sc)), (FLOAT)(py * (1.0 - sc)) };
    ModifyWorldTransform(dc, &x, MWT_LEFTMULTIPLY);
}

/* Gai xuong cong sac uon nguoc ra sau (dung cho lung, co, duoi, ma, mui). */
static void fierceSpine(double bx, double by, double len, double leanX, COLORREF cBase, COLORREF cTip) {
    BPath b;
    bpStart(&b, bx - 2.6, by + 1.4);
    bpCubic(&b, bx - 0.5, by - len * 0.6, bx + leanX * 0.7, by - len * 0.92, bx + leanX, by - len);
    bpCubic(&b, bx + leanX * 0.3 + 1.5, by - len * 0.42, bx + 2.4, by - 0.1, bx + 2.6, by + 1.5);
    double y0 = len >= 0 ? by - len : by;
    double y1 = len >= 0 ? by + 2.0 : by - len + 2.0;
    bpShade3(&b, cTip, cBase, RGB(48, 8, 16), y0, y1, 1.15);
}

/* Mong vuot / rang nanh cong sac (goc toi -> mui nga sac). */
static void fierceClaw(double x, double y, double len, double curveDir) {
    BPath b;
    bpStart(&b, x - 1.4, y);
    bpCubic(&b, x - 1.3 + curveDir * 0.7, y + len * 0.58, x + curveDir * len * 0.35, y + len * 0.92, x + curveDir * len * 0.62, y + len);
    bpCubic(&b, x + 1.0 + curveDir * len * 0.22, y + len * 0.58, x + 1.4, y + len * 0.22, x + 1.3, y);
    bpShade3(&b, RGB(142, 98, 62), RGB(214, 174, 120), RGB(252, 240, 214), y, y + len, 1.05);
}

/* Sung quy lon uon chu S co ngan xuong. */
static void demonHorn(double bx, double by, double mx, double my, double tx, double ty, double thick,
                      COLORREF cBase, COLORREF cMid, COLORREF cTip) {
    BPath b;
    bpStart(&b, bx - thick * 0.5, by - thick * 0.5);
    bpCubic(&b, mx - 2.0, my + 2.2, tx - 5.5, ty + 4.8, tx, ty);
    bpCubic(&b, tx - 1.2, ty + 6.8, mx + 3.2, my + thick * 0.85, bx + thick * 0.65, by + thick * 0.65);
    bpShade3(&b, cTip, cMid, cBase, (by < ty ? by : ty) - 2.0, (by > ty ? by : ty) + 2.0, 1.3);
    bpPath(&b, 1);
    SaveDC(dc);
    SelectClipPath(dc, RGN_AND);
    HPEN rp = mkPen(RGB(68, 40, 28), LW_(1.0));
    HGDIOBJ op = SelectObject(dc, rp);
    for (int i = 1; i <= 4; i++) {
        double t = i / 5.5, rx = bx + (tx - bx) * t, ry = by + (ty - by) * t;
        MoveToEx(dc, SX(rx - 3.0), SY(ry - 3.0), NULL);
        LineTo(dc, SX(rx + 3.0), SY(ry + 3.0));
    }
    SelectObject(dc, op);
    DeleteObject(rp);
    RestoreDC(dc, -1);
}

/* Canh doi nui lua huu co: mep mang uon vom lom, xuong cong, gan dung nham phat sang, vuot ngon canh. */
static void fierceBatWing(double shX, double shY, double elX, double elY, double wrX, double wrY,
                          const double tipX[], const double tipY[], int nTips, double rootX, double rootY,
                          COLORREF memHi, COLORREF memMid, COLORREF memLo, COLORREF boneC, COLORREF boneHi,
                          int farWing, double openAmt) {
    BPath mem;
    bpStart(&mem, shX, shY);
    bpCubic(&mem, (shX + elX) * 0.5 - 2.2, (shY + elY) * 0.5 - 3.0,
                  (elX + wrX) * 0.5 - 2.2, (elY + wrY) * 0.5 - 3.0, wrX, wrY);
    bpCubic(&mem, (wrX + tipX[0]) * 0.5, (wrY + tipY[0]) * 0.5 - 5.0 * (0.3 + 0.7 * openAmt),
                  tipX[0] - 4.0, tipY[0] - 2.2 * (0.3 + 0.7 * openAmt), tipX[0], tipY[0]);
    for (int i = 0; i < nTips - 1; i++) {
        double ax = tipX[i], ay = tipY[i], bx = tipX[i + 1], by = tipY[i + 1];
        double mx = (ax + bx) * 0.5, my = (ay + by) * 0.5;
        double pull = 0.22 + 0.12 * openAmt;
        double px = mx + (wrX - mx) * pull, py = my + (wrY - my) * pull - 1.5;
        bpCubic(&mem, (ax + px) * 0.5, (ay + py) * 0.5, (bx + px) * 0.5, (by + py) * 0.5, bx, by);
    }
    double lx = tipX[nTips - 1], ly = tipY[nTips - 1];
    bpCubic(&mem, (lx + rootX) * 0.5, (ly + rootY) * 0.5 - 5.0 * openAmt, rootX + 4.0, rootY - 2.5, rootX, rootY);
    bpLine(&mem, shX, shY);
    double minY = wrY < tipY[0] ? wrY : tipY[0], maxY = rootY > ly ? rootY : ly;
    bpShade3(&mem, memHi, memMid, memLo, minY, maxY, 1.5);

    if (!farWing && openAmt > 0.25) {                /* gan dung nham phat sang ben trong mang canh */
        bpPath(&mem, 1);
        SaveDC(dc);
        SelectClipPath(dc, RGN_AND);
        for (int i = 0; i < nTips - 1; i++) {
            double mx = (tipX[i] + tipX[i + 1]) * 0.5, my = (tipY[i] + tipY[i + 1]) * 0.5;
            strokeCubic(wrX + 3.5, wrY + 3.5, (wrX + mx) * 0.55, (wrY + my) * 0.55 + 2.0, mx - 3.5, my - 2.0, mx, my,
                        mix(RGB(140, 30, 26), RGB(255, 130, 44), openAmt), 1.4);
            strokeCubic(wrX + 1.8, wrY + 1.8, (wrX + mx) * 0.52, (wrY + my) * 0.52 + 3.8, mx - 2.0, my - 3.0, mx, my,
                        RGB(52, 8, 18), 1.0);
        }
        RestoreDC(dc, -1);
    }

    for (int i = 0; i < nTips; i++) {                /* xuong ngon canh uon cong */
        double tx = tipX[i], ty = tipY[i];
        double cx1 = wrX + (tx - wrX) * 0.44, cy1 = wrY + (ty - wrY) * 0.34 - (i == 0 ? 4.4 : 2.4) * (0.35 + 0.65 * openAmt);
        strokeCubic(wrX, wrY, cx1, cy1, tx - (tx - wrX) * 0.22, ty - (i < 2 ? 2.5 : 1.0) * openAmt, tx, ty,
                    boneC, farWing ? 2.0 : 2.5);
    }
    /* xuong canh tay */
    strokeCubic(shX, shY, (shX + elX) * 0.5 - 2.5, (shY + elY) * 0.5 - 2.5,
                (elX + wrX) * 0.5 - 2.5, (elY + wrY) * 0.5 - 2.5, wrX, wrY, boneC, farWing ? 2.7 : 3.9);
    if (!farWing)
        strokeCubic(shX, shY - 1.0, (shX + elX) * 0.5 - 2.5, (shY + elY) * 0.5 - 3.5,
                    (elX + wrX) * 0.5 - 2.5, (elY + wrY) * 0.5 - 3.5, wrX, wrY - 1.0, boneHi, 1.3);

    if (!farWing) {
        double clawY = lerp(wrY - 2.5, wrY - 7.2, openAmt);
        double clawL = lerp(4.6, 8.0, openAmt);
        fierceClaw(wrX - 0.5, clawY, clawL, -0.68);
        if (openAmt > 0.35)
            fierceSpine(elX - 1.5, elY - 1.0, 5.0 * openAmt, -3.0 * openAmt, RGB(96, 12, 24), RGB(204, 162, 108));
    } else if (openAmt > 0.3) {
        fierceClaw(wrX, wrY - 5.0, 5.6 * openAmt, -0.6);
    }
}

static void dragonVector(int bladeY) {
    SaveDC(dc);
    const COLORREF hiR = RGB(218, 52, 34), midR = RGB(148, 20, 28), loR = RGB(52, 8, 18);
    const COLORREF bHi = RGB(206, 162, 108), bMid = RGB(142, 96, 60), bLo = RGB(82, 48, 34);
    double w = P->wing, r = P->rise, fi = P->fire, fl = P->flick;
    /* chuyen bladeY (don vi PD) ve toa do khung 480x270 de mong vuot luon bam dung luoi kiem */
    double bSY = 54.0 + (bladeY - 182.0) / U_SCALE;

    if (DRAW_BODY) {
        /* ---------- 1. CANH XA (sau than) ---------- */
        double fTipX[3] = { lerp(304, 306, w), lerp(316, 320, w), lerp(312, 316, w) };
        double fTipY[3] = { lerp(33, 4, w),    lerp(40, 15, w),   lerp(46, 29, w) };
        fierceBatWing(lerp(275, 272, w), lerp(44, 42, w), lerp(282, 264, w), lerp(37, 24, w),
                      lerp(292, 276, w), lerp(34, 8, w), fTipX, fTipY, 3, 294, lerp(47, 42, w),
                      mix(RGB(96, 14, 24), RGB(174, 42, 32), w), mix(RGB(56, 8, 18), RGB(88, 12, 22), w),
                      RGB(42, 6, 14), RGB(64, 10, 20), RGB(148, 24, 30), 1, w);

        /* ---------- 2. DUOI GAI QUAN QUANH CHU "O" + NGON LUA DUOI ---------- */
        BPath tail;
        bpStart(&tail, 301, 47);
        bpCubic(&tail, 321, 46, 335, 58, 334, 75);
        bpCubic(&tail, 333, 86, 330, 93, 338, 95);
        bpCubic(&tail, 344, 96, 350, 90, 347, 85);
        bpCubic(&tail, 344, 88, 339, 90, 335, 88);
        bpCubic(&tail, 325, 83, 326, 72, 322, 62);
        bpCubic(&tail, 318, 56, 310, 56, 298, 56);
        bpShade3(&tail, hiR, midR, loR, 46, 97, 1.5);
        scaleTex(&tail, 304, 47, 344, 95, 5.2, RGB(68, 10, 20));
        fierceSpine(322, 51, 6.2, 4.5, RGB(112, 16, 24), RGB(204, 162, 108));
        fierceSpine(332, 62, 6.5, 5.5, RGB(112, 16, 24), RGB(204, 162, 108));
        fierceSpine(334, 75, 6.0, 5.8, RGB(112, 16, 24), RGB(204, 162, 108));
        fierceSpine(331, 87, 5.0, 4.5, RGB(112, 16, 24), RGB(204, 162, 108));

        BPath sp;
        bpStart(&sp, 342, 87);
        bpCubic(&sp, 343, 79, 349, 77, 355, 82);
        bpCubic(&sp, 350, 89, 346, 93, 341, 90);
        bpShade3(&sp, RGB(184, 34, 30), RGB(96, 12, 22), DR_DARK, 77, 93, 1.3);

        double tf = 0.25 + 0.75 * (fi > r * 0.6 ? fi : r * 0.6);
        double sw = sin(fl * 0.9) * 1.4 * tf;
        if (tf > 0.35) {
            BPath f1;
            bpStart(&f1, 349, 82);
            bpCubic(&f1, 352, 82 - 12 * tf, 360 + sw, 82 - 13 * tf, 361 + sw * 0.5, 80);
            bpCubic(&f1, 359, 88, 351, 89, 349, 84);
            bpShade3(&f1, RGB(255, 206, 64), RGB(246, 96, 32), RGB(180, 24, 24), 69, 89, 0.5);
            ellS(352, 78 + (1 - tf) * 3, 4.5 * tf, 5.8 * tf, RGB(255, 246, 194), RGB(255, 246, 194), 0);
        } else {
            ellS(350.5, 79.0 + sin(fl * 0.5) * 0.4, 3.8, 3.8, RGB(246, 118, 42), RGB(246, 118, 42), 0);
        }

        /* ---------- 3. CANH GAN (canh doi quy ruc lua, cup gon khi ngu / giang rong khi gam) ---------- */
        double nTipX[4] = { lerp(322, 356, w), lerp(331, 374, w), lerp(318, 368, w), lerp(298, 342, w) };
        double nTipY[4] = { lerp(33, 6, w),    lerp(44, 24, w),   lerp(51, 45, w),   lerp(51, 56, w) };
        fierceBatWing(lerp(278, 282, w), lerp(44, 43, w), lerp(290, 300, w), lerp(31, 24, w),
                      lerp(304, 318, w), lerp(29, 9, w), nTipX, nTipY, 4, lerp(285, 300, w), lerp(50, 49, w),
                      mix(RGB(186, 42, 32), RGB(242, 108, 44), w), mix(RGB(106, 16, 26), RGB(164, 28, 30), w),
                      mix(loR, RGB(68, 10, 20), w), RGB(92, 12, 22), RGB(224, 68, 40), 0, w);

        /* ---------- 4. THAN CO BAP + BUNG PHAT SANG DUNG NHAM + GAI LUNG ---------- */
        BPath body;
        bpStart(&body, 252, 53);
        bpCubic(&body, 250, 39, 263, 33, 276, 36);
        bpCubic(&body, 284, 38, 293, 35, 306, 39);
        bpCubic(&body, 315, 43, 316, 52, 308, 56);
        bpCubic(&body, 294, 59, 270, 59, 252, 53);
        bpShade3(&body, hiR, midR, loR, 33, 59, 1.6);
        scaleTex(&body, 254, 34, 314, 57, 5.2, RGB(62, 8, 18));

        double glowT = fi > r * 0.5 ? fi : r * 0.5;
        BPath belly;
        bpStart(&belly, 256, 51);
        bpCubic(&belly, 270, 49, 291, 49, 304, 54);
        bpCubic(&belly, 296, 59, 271, 59, 256, 54);
        bpShade3(&belly, mix(bHi, RGB(236, 174, 102), glowT), bMid, bLo, 49, 59, 1.1);
        COLORREF seamC = mix(RGB(88, 50, 32), RGB(236, 86, 34), glowT);
        for (double bx = 263.0; bx <= 296.0; bx += 6.0)
            strokeCubic(bx, 50, bx - 1.5, 54, bx - 1.0, 56, bx + 0.5, 58, seamC, 1.0);
        strokeCubic(257, 40, 266, 34, 276, 36, 286, 37, RGB(244, 110, 54), 1.3);

        fierceSpine(266, 36, 6.8, 3.0, RGB(112, 16, 24), RGB(214, 172, 118));
        fierceSpine(275, 36, 7.6, 3.5, RGB(112, 16, 24), RGB(214, 172, 118));
        fierceSpine(285, 37, 7.0, 3.6, RGB(112, 16, 24), RGB(214, 172, 118));
        fierceSpine(295, 37, 6.6, 3.8, RGB(112, 16, 24), RGB(214, 172, 118));
        fierceSpine(305, 40, 5.6, 4.0, RGB(112, 16, 24), RGB(214, 172, 118));

        /* dui sau + mong bam dinh chu O */
        BPath thigh;
        bpStart(&thigh, 288, 47);
        bpCubic(&thigh, 294, 39, 309, 39, 313, 49);
        bpCubic(&thigh, 314, 55, 305, 58, 295, 56);
        bpCubic(&thigh, 289, 54, 287, 51, 288, 47);
        bpShade3(&thigh, hiR, midR, loR, 39, 58, 1.4);
        fierceClaw(295, 55, 5.8, -0.6);
        fierceClaw(301, 56, 6.4, -0.35);
        fierceClaw(307, 55, 5.8, 0.45);

        /* ---------- 5. HAI TAY TRUOC CO BAP GAP KHUY + MONG VUOT QUAP LUOI KIEM ---------- */
        for (int leg = 0; leg < 2; leg++) {
            double dx = leg == 0 ? -9.5 : 0.0;
            COLORREF lHi = leg == 0 ? RGB(142, 22, 28) : hiR;
            COLORREF lMid = leg == 0 ? RGB(88, 12, 22) : midR;
            COLORREF lLo = leg == 0 ? RGB(44, 6, 16) : loR;
            double wy = bSY - 3.0;
            BPath arm;
            bpStart(&arm, 257 + dx, 44);
            bpCubic(&arm, 266 + dx, 41, 274 + dx, 48, 273 + dx, 57);
            bpCubic(&arm, 272 + dx, (57 + wy) * 0.5, 269 + dx, wy - 5, 268 + dx, wy);
            bpCubic(&arm, 264 + dx, wy + 2, 259 + dx, wy + 1, 257 + dx, wy - 1);
            bpCubic(&arm, 258 + dx, (57 + wy) * 0.5, 262 + dx, 62, 262 + dx, 57);
            bpCubic(&arm, 259 + dx, 53, 254 + dx, 49, 257 + dx, 44);
            bpShade3(&arm, lHi, lMid, lLo, 41, wy + 2, 1.4);
            if (leg == 1) {
                strokeCubic(269, 52, 272, 57, 270, 63, 267, wy - 5, RGB(236, 94, 52), 1.2);
                fierceSpine(272, 57, 4.5, 3.8, RGB(96, 12, 24), RGB(204, 162, 108));
            }
            ellS(256.5 + dx, wy - 3.5, 11.5, 5.8, lMid, DR_DARK, 1.2);
            fierceClaw(258.5 + dx, bSY - 3.0, 7.0, -0.55);
            fierceClaw(262.8 + dx, bSY - 2.2, 7.6, -0.2);
            fierceClaw(267.0 + dx, bSY - 3.0, 7.0, 0.5);
        }
    }

    if (!DRAW_HEAD) { RestoreDC(dc, -1); return; }

    /* ================= LOP DAU + CO + LUONG LUA (ve sau chu R -> nam han len chu khi ngu) ================= */

    /* ---------- A. CO CONG CHU S (noi suy muot tu nam thap khi ngu -> vuon cao khi ngoi day) ---------- */
    {
        BPath neck;
        bpStart(&neck, lerp(270, 258, r), 53);
        bpCubic(&neck, lerp(265, 244, r), lerp(41, 47, r), lerp(255, 236, r), lerp(39, 35, r), lerp(249, 242, r), lerp(45, 23, r));
        bpCubic(&neck, lerp(249, 244, r), lerp(44, 17, r), lerp(253, 251, r), lerp(43, 16, r), lerp(258, 255, r), lerp(45, 20, r));
        bpCubic(&neck, lerp(261, 255, r), lerp(47, 29, r), lerp(267, 261, r), lerp(49, 36, r), lerp(272, 272, r), lerp(50, 41, r));
        bpCubic(&neck, lerp(271, 270, r), lerp(55, 49, r), lerp(268, 265, r), lerp(57, 53, r), lerp(270, 258, r), 53);
        bpShade3(&neck, hiR, midR, loR, lerp(39, 14, r), 57, 1.5);
        scaleTex(&neck, 236, lerp(39, 16, r), 272, 56, 4.8, RGB(60, 8, 18));

        BPath thr;
        bpStart(&thr, lerp(250, 255, r), lerp(51, 52, r));
        bpCubic(&thr, lerp(256, 244, r), lerp(51, 46, r), lerp(262, 237, r), lerp(51, 35, r), lerp(266, 241, r), lerp(52, 24, r));
        bpCubic(&thr, lerp(267, 246, r), lerp(53, 25, r), lerp(266, 246, r), lerp(55, 35, r), lerp(264, 251, r), lerp(56, 43, r));
        bpCubic(&thr, lerp(260, 255, r), lerp(57, 48, r), lerp(254, 260, r), lerp(57, 51, r), lerp(250, 255, r), lerp(51, 52, r));
        bpShade3(&thr, mix(bHi, RGB(255, 174, 72), fi), mix(bMid, RGB(198, 114, 58), fi), bLo, lerp(51, 24, r), 57, 1.0);
        if (r > 0.35) {
            COLORREF tgC = mix(RGB(96, 56, 36), RGB(255, 134, 42), fi);
            for (int i = 0; i < 6; i++) {
                double t = i / 5.5, tx = 239 + t * 14, ty = 28 + t * 21;
                strokeCubic(tx, ty, tx + 2, ty - 1.5, tx + 4, ty - 1.5, tx + 5, ty - 0.5, tgC, 1.0);
            }
            fierceSpine(lerp(260, 256, r), lerp(41, 21, r), lerp(5.5, 6.2, r), lerp(3.8, 5.8, r), RGB(112, 16, 24), RGB(214, 172, 118));
            fierceSpine(lerp(262, 259, r), lerp(43, 29, r), 6.2 * r, 5.8 * r, RGB(112, 16, 24), RGB(214, 172, 118));
            fierceSpine(lerp(265, 264, r), lerp(45, 36, r), 5.8 * r, 5.0 * r, RGB(112, 16, 24), RGB(214, 172, 118));
        } else {
            fierceSpine(260, 41, 5.5, 3.8, RGB(112, 16, 24), RGB(214, 172, 118));
        }
    }

    /* ---------- B. DAU RONG HUNG DU + SUNG QUY + HAM + MAT RUC + LUONG LUA ---------- */
    SaveDC(dc);
    /* khi ngu (r=0), ca dau ha xuong (+3.0, +29.0) nam gac ngang tren mep tren chu R */
    xfTranslateD(3.0 * U_SCALE * (1.0 - r), 29.0 * U_SCALE * (1.0 - r));

    /* 1. Luong lua nui lua 4 lop phun manh tu trong ham */
    if (fi > 0.02) {
        static const COLORREF FC[4] = { RGB(178, 22, 22), RGB(242, 88, 26), RGB(255, 198, 56), RGB(255, 250, 214) };
        static const double FL[4] = { 104.0, 88.0, 64.0, 38.0 };
        static const double FW[4] = { 23.0, 16.8, 10.0, 4.8 };
        for (int lay = 0; lay < 4; lay++) {
            POINT pt[2 * 25];
            int n = 24;
            for (int i = 0; i <= n; i++) {
                double t = i / (double)n;
                double sx = 227.5 - FL[lay] * fi * t;
                double cy = 27.5 - 5.0 * t + 3.0 * sin(t * 6.0 + fl * 0.45 + lay * 0.45) * t;
                double puff = 1.0 + 0.25 * sin(t * 16.0 + fl + lay * 1.2);
                double half = (2.0 + FW[lay] * fi * pow(t, 0.62)) * puff;
                if (t > 0.66) half *= 1.0 - 0.88 * pow((t - 0.66) / 0.34, 1.3);
                pt[i].x = SX(sx);
                pt[i].y = SY(cy - half);
                pt[2 * n + 1 - i].x = SX(sx + 2.2 * t);
                pt[2 * n + 1 - i].y = SY(cy + half);
            }
            BeginPath(dc);
            Polygon(dc, pt, 2 * n + 2);
            EndPath(dc);
            finish(FC[lay], FC[lay], 0, 1);
        }
        /* luoi lua xe gio o ria luong lua */
        static const double LK[4][6] = {
            { 155, 11, 137, 5,  145, 17 },
            { 135, 20, 115, 16, 133, 27 },
            { 151, 35, 127, 42, 147, 39 },
            { 181, 12, 167, 5,  179, 18 }
        };
        for (int k = 0; k < 4; k++) {
            double bx = 227.5 - (227.5 - LK[k][0]) * fi, tx = 227.5 - (227.5 - LK[k][2]) * fi, ex = 227.5 - (227.5 - LK[k][4]) * fi;
            double wy = sin(fl * 0.8 + k * 1.7) * 2.2 * fi;
            BPath lk;
            bpStart(&lk, bx, LK[k][1]);
            bpCubic(&lk, (bx + tx) * 0.5, LK[k][3] - 2.0 + wy, tx + 3.0, LK[k][3] + wy, tx, LK[k][3] + wy);
            bpCubic(&lk, (tx + ex) * 0.5, LK[k][5] + wy * 0.5, ex, LK[k][5], bx, LK[k][1]);
            bpFill(&lk, k % 2 == 0 ? RGB(242, 88, 26) : RGB(184, 26, 24), RGB(242, 88, 26), 0);
        }
    }

    /* thu nho dau rong xiu (~86%) quanh khop co (248, 22) cho can doi voi than va canh */
    xfScaleD(toDX(248.0), toDY(22.0), 0.86);

    /* 2. Cap sung quy lon uon cong + gai ma & gai ham */
    demonHorn(245, 14, 258, 8, 272, 3, 4.6, RGB(84, 52, 36), RGB(148, 102, 64), RGB(232, 206, 164));
    demonHorn(249, 17, 264, 11, 282, 5, 5.4, RGB(96, 58, 38), RGB(184, 136, 86), RGB(252, 242, 218));
    fierceSpine(251, 19, 7.2, 8.8, RGB(102, 14, 24), RGB(224, 186, 134));
    fierceSpine(251, 24, 6.4, 8.2, RGB(96, 12, 22), RGB(204, 162, 108));
    fierceSpine(248, 29, 5.2, 6.6, RGB(88, 12, 22), RGB(198, 148, 96));

    /* 3. Long mieng ruc lua + luoi (khi mo ham) */
    if (P->jaw > 0.12) {
        BPath mouth;
        bpStart(&mouth, 246, 22);
        bpCubic(&mouth, 233, 21, 222, 21, 213, 22);
        bpCubic(&mouth, 216, 22 + 10 * P->jaw, 224, 22 + 14 * P->jaw, 236, 22 + 12 * P->jaw);
        bpCubic(&mouth, 244, 22 + 9 * P->jaw, 248, 27, 246, 22);
        bpShade3(&mouth, mix(RGB(140, 18, 22), RGB(255, 208, 72), fi), RGB(208, 42, 26), RGB(58, 6, 14), 21, 36, 0.8);
        BPath tongue;
        bpStart(&tongue, 242, 26 + 3 * P->jaw);
        bpCubic(&tongue, 232, 27 + 3 * P->jaw, 225, 26 + 3 * P->jaw, 220, 28.5 + 3 * P->jaw);
        bpCubic(&tongue, 226, 30 + 4 * P->jaw, 235, 30 + 4 * P->jaw, 243, 27.5 + 3 * P->jaw);
        bpFill(&tongue, RGB(168, 36, 58), RGB(96, 14, 24), 0.5);
    }

    /* 4. Ham duoi + rang ham duoi + gai cam (xoay khep len khi ngam mieng) */
    SaveDC(dc);
    xfRotateD(toDX(249), toDY(25), 25.0 * (1.0 - P->jaw));
    BPath jaw;
    bpStart(&jaw, 250, 25);
    bpCubic(&jaw, 242, 31, 231, 34, 219, 35.5);
    bpCubic(&jaw, 215, 36.2, 215.5, 39.8, 221, 40.0);
    bpCubic(&jaw, 235, 39.5, 247, 35.5, 253, 29.0);
    bpShade3(&jaw, RGB(198, 42, 34), midR, loR, 25, 40, 1.4);
    fierceSpine(227, 39, -4.2, 2.5, RGB(96, 12, 24), RGB(204, 162, 108));
    if (P->jaw > 0.15) {
        static const double LT[3][3] = { { 218.5, 35.5, 5.2 }, { 224.5, 34.8, 3.6 }, { 230.5, 33.6, 3.0 } };
        for (int i = 0; i < 3; i++) {
            double tx = LT[i][0], ty = LT[i][1], tl = LT[i][2];
            BPath lt;
            bpStart(&lt, tx - 1.1, ty);
            bpCubic(&lt, tx - 0.5, ty - tl * 0.65, tx + 0.6, ty - tl, tx + 1.0, ty - tl);
            bpCubic(&lt, tx + 1.3, ty - tl * 0.45, tx + 1.4, ty, tx + 1.2, ty);
            bpShade3(&lt, RGB(252, 244, 220), RGB(214, 174, 120), RGB(112, 72, 44), ty - tl, ty, 0.8);
        }
    }
    RestoreDC(dc, -1);

    /* 5. Hang rang nanh tren sac nhon (2 nanh truoc van tho ra ngoai ham ke ca khi ngu!) */
    fierceClaw(216.2, 22.0, lerp(4.6, 6.2, P->jaw), 0.38);
    fierceClaw(222.5, 22.8, lerp(3.2, 4.0, P->jaw), 0.24);
    if (P->jaw > 0.15) {
        fierceClaw(227.8, 23.0, 3.6, 0.2);
        fierceClaw(233.2, 23.2, 3.2, 0.15);
    }

    /* 6. So tren & mom gam + sung mui + lo mui phap phong anh lua */
    BPath skull;
    bpStart(&skull, 254, 24);
    bpCubic(&skull, 254, 13, 246, 8, 235, 10);
    bpCubic(&skull, 228, 12, 222, 16, 216, 16.2);
    bpCubic(&skull, 211, 16.5, 209, 20.5, 211, 24.0);
    bpCubic(&skull, 216, 25.5, 222, 22.5, 232, 24.2);
    bpCubic(&skull, 242, 26.5, 251, 27.5, 254, 24);
    bpShade3(&skull, RGB(232, 72, 40), RGB(168, 24, 30), RGB(74, 10, 20), 8, 28, 1.5);
    fierceSpine(215.5, 16.5, 6.0, 2.2, RGB(142, 98, 62), RGB(252, 242, 218));
    ellS(213.5, 18.2, 3.2, 2.1, DR_DARK, DR_DARK, 0);
    if (P->eye > 0.3) ellS(214.2, 18.6, 1.6, 1.2, RGB(255, 148, 48), RGB(255, 148, 48), 0);
    strokeCubic(215, 18, 222, 16.5, 228, 14.5, 234, 12, RGB(255, 146, 68), 1.2);
    strokeCubic(238, 23, 244, 22.5, 249, 20.5, 250, 18, RGB(255, 146, 68), 1.1);

    /* 7. Mat xech san moi ruc lua vang (hoac mi nham du khi ngu) + go may dam cau giu + gai may */
    if (P->eye >= 0.5) {
        ellS(230.5, 14.0, 12.5, 7.5, mix(RGB(148, 24, 26), RGB(255, 168, 42), 0.55 * P->eye), DR_DARK, 0);
        BPath eye;
        bpStart(&eye, 231.5, 17.8);
        bpCubic(&eye, 235.5, 17.0, 240.0, 15.2, 243.5, 14.2);
        bpCubic(&eye, 241.5, 19.2, 236.5, 20.5, 231.5, 17.8);
        bpFill(&eye, RGB(255, 224, 66), DR_DARK, 1.0);
        BPath pup;
        bpStart(&pup, 237.5, 15.6);
        bpCubic(&pup, 238.7, 17.2, 238.5, 18.8, 237.4, 19.8);
        bpCubic(&pup, 236.4, 18.6, 236.6, 17.0, 237.5, 15.6);
        bpFill(&pup, RGB(8, 2, 6), RGB(8, 2, 6), 0);
        ellS(239.2, 15.6, 1.5, 1.5, RGB(255, 252, 232), RGB(255, 252, 232), 0);
    } else {
        strokeCubic(231.5, 18.8, 235.5, 20.0, 239.5, 19.4, 243.0, 17.6, RGB(24, 4, 10), 1.7);
    }
    BPath brow;
    bpStart(&brow, 229.5, 17.6);
    bpCubic(&brow, 234.5, 13.5, 241.0, 10.5, 247.5, 12.2);
    bpCubic(&brow, 243.0, 14.8, 236.5, 16.8, 229.5, 17.6);
    bpShade3(&brow, RGB(96, 12, 24), RGB(52, 8, 18), DR_DARK, 10, 18, 1.2);
    fierceSpine(240.5, 11.8, 4.5, 3.8, RGB(84, 52, 36), RGB(224, 188, 138));

    RestoreDC(dc, -1);                               /* het nhom dau */
    RestoreDC(dc, -1);
}

static double smooth(double a, double b, double t) {
    if (t <= a) return 0;
    if (t >= b) return 1;
    double x = (t - a) / (b - a);
    return x * x * (3.0 - 2.0 * x);
}

void dragonPoseAt(double t, DragonPose *p) {
    t = fmod(t, DRAGON_CYCLE);
    if (t < 0) t += DRAGON_CYCLE;
    /* 0-1.4 ngu | 1.4-1.6 mo mat | 1.6-2.1 ngoi day | 2.1-3.1 phun lua | 3.1-3.3 tat lua | 3.3-3.8 nam xuong */
    p->eye = smooth(1.4, 1.6, t) * (1.0 - smooth(3.6, 3.8, t));
    p->rise = smooth(1.6, 2.1, t) * (1.0 - smooth(3.3, 3.8, t));
    p->wing = p->rise;
    p->jaw = smooth(2.1, 2.25, t) * (1.0 - smooth(3.1, 3.3, t));
    p->fire = smooth(2.15, 2.4, t) * (1.0 - smooth(3.0, 3.2, t));
    if (p->fire > 0) p->fire *= 0.94 + 0.06 * sin(t * 37.0);
    p->flick = t * 23.0;
}

/* Bang 16 mau nui lua: den tim -> do huyet -> do ruc -> cam dung nham -> vang lua, sung xuong khoi. */
static const COLORREF PALETTE[] = {
    RGB(20, 4, 10),   RGB(52, 8, 18),    RGB(96, 12, 24),   RGB(148, 20, 28),
    RGB(198, 36, 30), RGB(236, 76, 38),  RGB(255, 134, 48), RGB(255, 204, 62),
    RGB(255, 248, 212), RGB(84, 52, 36), RGB(142, 98, 62),  RGB(204, 162, 108),
    RGB(248, 236, 210), RGB(166, 36, 58), RGB(8, 2, 6),     RGB(46, 36, 44),
};

static unsigned nearestPal(int r, int g, int b) {
    int best = 0;
    long bd = 1L << 30;
    for (int i = 0; i < (int)(sizeof PALETTE / sizeof PALETTE[0]); i++) {
        long dr = r - GetRValue(PALETTE[i]), dg = g - GetGValue(PALETTE[i]), db = b - GetBValue(PALETTE[i]);
        long d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < bd) { bd = d; best = i; }
    }
    COLORREF c = PALETTE[best];
    return 0xFF000000u | ((unsigned)GetRValue(c) << 16) | ((unsigned)GetGValue(c) << 8) | GetBValue(c);
}

unsigned *pixelDragonRender(double kv, int bladeY, int *w, int *h, int *ox, int *oy) {
    static const DragonPose full = { 1, 1, 1, 1, 1, 0 };
    return pixelDragonRenderPose(kv, bladeY, &full, w, h, ox, oy);
}

unsigned *pixelDragonRenderPose(double kv, int bladeY, const DragonPose *pose, int *w, int *h, int *ox, int *oy) {
    return pixelDragonRenderLayer(kv, bladeY, pose, DRAGON_ALL, w, h, ox, oy);
}

unsigned *pixelDragonRenderLayer(double kv, int bladeY, const DragonPose *pose, int layer, int *w, int *h, int *ox, int *oy) {
    P = pose;
    LAYER = layer;
    int W = (int)ceil((PD_X1 - PD_X0) * kv), H = (int)ceil((PD_Y1 - PD_Y0) * kv);
    int bw = W * PD_SS, bh = H * PD_SS;
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = bw;
    bi.bmiHeader.biHeight = -bh;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    HDC mem = CreateCompatibleDC(NULL);
    HBITMAP hb = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!hb) { DeleteDC(mem); return NULL; }
    HGDIOBJ old = SelectObject(mem, hb);
    const unsigned KEY = 0x0000FF00u;              /* xanh la tinh khiet danh dau trong suot */
    for (int i = 0; i < bw * bh; i++) ((unsigned *)bits)[i] = KEY;
    SetGraphicsMode(mem, GM_ADVANCED);
    double s = kv * PD_SS;
    XFORM xf = { (FLOAT)s, 0, 0, (FLOAT)s, (FLOAT)(-PD_X0 * s), (FLOAT)(-PD_Y0 * s) };
    SetWorldTransform(mem, &xf);
    dc = mem;
    dragonVector(bladeY);
    GdiFlush();
    unsigned *out = (unsigned *)calloc((size_t)W * H, sizeof(unsigned));
    if (out) {
        const unsigned *p = (const unsigned *)bits;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                int n = 0, r = 0, g = 0, b = 0;
                for (int dy = 0; dy < PD_SS; dy++)
                    for (int dx = 0; dx < PD_SS; dx++) {
                        unsigned c = p[(y * PD_SS + dy) * bw + x * PD_SS + dx] & 0xFFFFFF;
                        if (c == KEY) continue;
                        n++; r += (c >> 16) & 255; g += (c >> 8) & 255; b += c & 255;
                    }
                if (n * 2 >= PD_SS * PD_SS) out[y * W + x] = nearestPal(r / n, g / n, b / n);
            }
        /* vien toi 1 diem quanh sprite */
        unsigned *tmp = (unsigned *)malloc((size_t)W * H * sizeof(unsigned));
        if (tmp) {
            memcpy(tmp, out, (size_t)W * H * sizeof(unsigned));
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++) {
                    if (tmp[y * W + x]) continue;
                    int nb = (x > 0 && tmp[y * W + x - 1]) || (x + 1 < W && tmp[y * W + x + 1]) ||
                             (y > 0 && tmp[(y - 1) * W + x]) || (y + 1 < H && tmp[(y + 1) * W + x]);
                    if (nb) out[y * W + x] = 0xFF14040Au;
                }
            free(tmp);
        }
    }
    SelectObject(mem, old);
    DeleteObject(hb);
    DeleteDC(mem);
    *w = W;
    *h = H;
    *ox = (int)floor(-PD_X0 * kv);
    *oy = (int)floor(-PD_Y0 * kv);
    return out;
}
