/* ===================== PIXEL_DRAGON: rong do kieu pixel art =====================
 * Con rong duoc ve bang hinh vector chi tiet (vay, sung, canh co gan, mong vuot) o do phan
 * giai gap PD_SS lan, roi "pixel hoa": gom moi o PD_SS x PD_SS thanh 1 diem, an/hien theo
 * do phu, ep ve bang mau do / cam / kem han che va them vien toi 1 diem -> sprite pixel art.
 * He toa do thiet ke (don vi): chu R tu x 40..150, chu O x 170..280, mep tren chu y = 182.
 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include "pixel_dragon.h"

#define PD_SS 4                       /* ve vector gap 4 lan moi diem pixel */
#define PD_X0 (-330)                  /* bien thiet ke cua sprite (rong ve ben trai cho hoi lua dai) */
#define PD_Y0 (-130)                  /* cao them cho lua boc len khong bi cat */
#define PD_X1 360
#define PD_Y1 320

static HDC dc;

static COLORREF mix(COLORREF a, COLORREF b, double t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t),
               (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t),
               (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t));
}

static void fill(double x, double y, double w, double h, COLORREF c) {
    RECT r = { (LONG)x, (LONG)y, (LONG)(x + w + 0.999), (LONG)(y + h + 0.999) };
    SetDCBrushColor(dc, c);
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}

static HPEN pen(COLORREF c, int w) {
    LOGBRUSH lb = { BS_SOLID, c, 0 };
    return ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, w, &lb, 0, NULL);
}

/* Ket thuc path dang mo: to + vien. lw = 0: khong vien. */
static void finish(COLORREF fillC, COLORREF line, int lw, int doFill) {
    HPEN p = lw > 0 ? pen(line, lw) : NULL;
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

static void polyF(const POINT *p, int n, COLORREF c, COLORREF line, int lw) {
    BeginPath(dc); Polygon(dc, p, n); EndPath(dc);
    finish(c, line, lw, 1);
}

/* Hinh kin bang Bezier: p[0] diem dau, sau do tung bo 3 diem. */
static void blob(const POINT *p, int n, COLORREF c, COLORREF line, int lw) {
    BeginPath(dc); MoveToEx(dc, p[0].x, p[0].y, NULL); PolyBezierTo(dc, p + 1, (DWORD)(n - 1)); CloseFigure(dc); EndPath(dc);
    finish(c, line, lw, 1);
}

static void blobPath(const POINT *p, int n) {
    BeginPath(dc); MoveToEx(dc, p[0].x, p[0].y, NULL); PolyBezierTo(dc, p + 1, (DWORD)(n - 1)); CloseFigure(dc); EndPath(dc);
}

/* To path dang mo bang dai mau doc tu c0 (y0) den c1 (y1). */
static void seg(double x1, double y1, double x2, double y2, COLORREF c, int lw) {
    BeginPath(dc); MoveToEx(dc, (int)x1, (int)y1, NULL); LineTo(dc, (int)x2, (int)y2); EndPath(dc);
    finish(c, c, lw, 0);
}

static void ell(double l, double t, double r, double b, COLORREF c, COLORREF line, int lw) {
    BeginPath(dc); Ellipse(dc, (int)l, (int)t, (int)r, (int)b); EndPath(dc);
    finish(c, line, lw, 1);
}

static void disc(double cx, double cy, double rad, COLORREF c) { ell(cx - rad, cy - rad, cx + rad, cy + rad, c, c, 0); }

#define DR_DARK RGB(34, 6, 8)

/* Net Bezier ho. */
static void curveP(const POINT *p, int n, COLORREF c, int lw) {
    BeginPath(dc); MoveToEx(dc, p[0].x, p[0].y, NULL); PolyBezierTo(dc, p + 1, (DWORD)(n - 1)); EndPath(dc);
    finish(c, c, lw, 0);
}

/* To path dang mo bang 3 diem mau doc (sang tren - giua - toi duoi), roi vien toi. */
static void shade3(const POINT *p, int n, COLORREF c0, COLORREF c1, COLORREF c2, int y0, int y1, int outline) {
    blobPath(p, n);
    SaveDC(dc);
    SelectClipPath(dc, RGN_AND);
    for (double y = y0; y < y1; y += 1.0) {
        double t = (y - y0) / (double)(y1 - y0);
        fill(-80, y, 480, 1.6, t < 0.5 ? mix(c0, c1, t * 2) : mix(c1, c2, (t - 0.5) * 2));
    }
    RestoreDC(dc, -1);
    if (outline > 0) { blobPath(p, n); finish(0, DR_DARK, outline, 0); }
}

/* Van vay: cac hang vong cung nho so le, chi ve ben trong path. */
static void scales(const POINT *p, int n, int x0, int y0, int x1, int y1, int step, COLORREF c) {
    blobPath(p, n);
    SaveDC(dc);
    SelectClipPath(dc, RGN_AND);
    HPEN pn = pen(c, 1);
    HGDIOBJ op = SelectObject(dc, pn);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    int row = 0;
    for (int y = y0; y < y1; y += step * 2 / 3, row++)
        for (int x = x0 + (row % 2) * step / 2; x < x1; x += step)
            Arc(dc, x - step / 2, y - step / 2, x + step / 2, y + step / 2, x + step / 2, y, x - step / 2, y);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(pn);
    RestoreDC(dc, -1);
}

/* Mong vuot cong: goc (x, y), mui cong xuong-truoc, chieu dai len. */
static void talon(int x, int y, int len, int dir) {
    POINT c[] = { { x - 4, y }, { x - 4 + dir * 2, y + len / 2 }, { x + dir * (len / 3), y + len }, { x + dir * (len / 2), y + len + 2 },
                  { x + dir * 2, y + len / 2 + 2 }, { x + 4, y + len / 3 }, { x + 4, y } };
    shade3(c, 7, RGB(250, 244, 224), RGB(214, 200, 168), RGB(120, 96, 64), y, y + len + 3, 2);
}

/* Gai nhon: chan (x0,y0)-(x1,y1), dinh (tx,ty). */
static void spike(int x0, int y0, int x1, int y1, int tx, int ty) {
    POINT s[3] = { { x0, y0 }, { tx, ty }, { x1, y1 } };
    polyF(s, 3, RGB(96, 14, 18), DR_DARK, 2);
    seg(x0 + (tx - x0) / 3, y0 + (ty - y0) / 3, tx, ty, RGB(170, 50, 44), 1);
}

static const DragonPose *P;              /* tu the dang ve */
static int LAYER;                        /* DRAGON_ALL / DRAGON_BODY / DRAGON_HEAD */
#define DRAW_BODY (LAYER != DRAGON_HEAD)
#define DRAW_HEAD (LAYER != DRAGON_BODY)
#define PI_ 3.14159265358979

/* Bien doi them (nhan trai) quanh diem (px, py): xoay deg do / co gian sx, sy. */
static void xfRotate(double px, double py, double deg) {
    double a = deg * PI_ / 180, c = cos(a), s = sin(a);
    XFORM x = { (FLOAT)c, (FLOAT)s, (FLOAT)-s, (FLOAT)c, (FLOAT)(px - px * c + py * s), (FLOAT)(py - px * s - py * c) };
    ModifyWorldTransform(dc, &x, MWT_LEFTMULTIPLY);
}
static void xfScale(double px, double py, double sx, double sy) {
    XFORM x = { (FLOAT)sx, 0, 0, (FLOAT)sy, (FLOAT)(px * (1 - sx)), (FLOAT)(py * (1 - sy)) };
    ModifyWorldTransform(dc, &x, MWT_LEFTMULTIPLY);
}
#define HEAD_PIVOT_X 110                     /* goc co (xoay dau + co khi gac dau ngu) */
#define HEAD_PIVOT_Y 150
/* Luc ngu (rise = 0): dau nam NGANG tren mep tren chu (mep tren chu = y 182), cam ty len dinh chu R; co VAN DAI,
 * nam ruoi tu nguc ra toi gay (khong rut co); chu lo nguyen ben duoi. Ngoi day (rise = 1): tu the goc. */
static double SLEEP_DX = -20.0, SLEEP_DY = 84.0, SLEEP_SCALE = 1.1;   /* dau: dich + phong */
static double NECK_ROT = -72.0, NECK_SX = 1.0, NECK_SY = 1.18;        /* co: nam ruoi ra phia truoc, dai hon chut */
static void headTransform(void) {
    double k = 1 - P->rise;
    XFORM t = { 1, 0, 0, 1, (FLOAT)(SLEEP_DX * k), (FLOAT)(SLEEP_DY * k) };
    ModifyWorldTransform(dc, &t, MWT_LEFTMULTIPLY);
    xfScale(52, 70, 1 + (SLEEP_SCALE - 1) * k, 1 + (SLEEP_SCALE - 1) * k);
}
static void neckTransform(void) {
    double k = 1 - P->rise;
    xfRotate(HEAD_PIVOT_X, HEAD_PIVOT_Y, NECK_ROT * k);
    xfScale(HEAD_PIVOT_X, HEAD_PIVOT_Y, 1 + (NECK_SX - 1) * k, 1 + (NECK_SY - 1) * k);
}
static void wingFold(double px, double py) { xfScale(px, py, 0.55 + 0.45 * P->wing, 0.22 + 0.78 * P->wing); }

static void dragonVector(int bladeY) {
    SaveDC(dc);
    const COLORREF hiR = RGB(236, 92, 70), midR = RGB(176, 30, 30), loR = RGB(84, 10, 14);

    /* ---- canh xa (sau than, toi hon) ---- */
    if (DRAW_BODY) {
    SaveDC(dc);
    wingFold(150, 112);                            /* canh cup lai khi ngu */
    POINT farWing[] = { { 150, 112 },
                        { 164, 84 }, { 180, 58 }, { 196, 40 },
                        { 196, 40 }, { 194, 18 }, { 200, -4 },
                        { 210, 14 }, { 222, 4 }, { 236, -18 },
                        { 232, 20 }, { 224, 60 }, { 196, 110 } };
    shade3(farWing, 13, RGB(120, 26, 30), RGB(80, 12, 18), RGB(50, 6, 10), -18, 112, 3);
    seg(150, 112, 196, 40, RGB(110, 22, 24), 6);
    seg(196, 40, 200, -4, RGB(110, 22, 24), 3);
    seg(196, 40, 236, -18, RGB(110, 22, 24), 3);
    RestoreDC(dc, -1);

    /* ---- duoi cuon xuong canh phai chu O ---- */
    POINT tail[] = { { 254, 138 },
                     { 300, 134 }, { 336, 168 }, { 332, 212 },
                     { 328, 250 }, { 312, 272 }, { 296, 286 },
                     { 292, 282 }, { 290, 280 }, { 290, 278 },
                     { 304, 262 }, { 314, 240 }, { 312, 212 },
                     { 310, 182 }, { 290, 166 }, { 256, 172 } };
    shade3(tail, 16, hiR, midR, loR, 134, 288, 3);
    scales(tail, 16, 250, 138, 340, 290, 9, RGB(130, 22, 24));
    POINT tailBelly[] = { { 292, 166 }, { 306, 178 }, { 314, 196 }, { 314, 214 },
                          { 314, 238 }, { 306, 258 }, { 292, 278 },
                          { 302, 258 }, { 308, 238 }, { 308, 214 },
                          { 306, 194 }, { 300, 178 }, { 292, 166 } };
    shade3(tailBelly, 13, RGB(238, 190, 120), RGB(200, 140, 80), RGB(150, 96, 52), 166, 280, 0);
    spike(300, 140, 312, 146, 316, 126);
    spike(322, 166, 330, 178, 344, 160);
    spike(332, 204, 332, 218, 350, 206);
    spike(326, 238, 320, 252, 342, 252);
    POINT spade[] = { { 280, 274 }, { 300, 268 }, { 318, 278 }, { 300, 284 }, { 296, 312 }, { 290, 286 } };
    polyF(spade, 6, RGB(120, 16, 20), DR_DARK, 3);

    /* ---- canh gan: canh doi lon dang len, mang chuyen sang o mep (nguoc sang) ---- */
    SaveDC(dc);
    wingFold(168, 118);
    POINT wing[] = { { 168, 118 },
                     { 186, 96 }, { 202, 82 }, { 214, 68 },
                     { 222, 54 }, { 230, 40 }, { 236, 24 },
                     { 246, 8 }, { 254, -8 }, { 264, -22 },
                     { 278, -2 }, { 298, -2 }, { 318, -2 },
                     { 318, 20 }, { 330, 32 }, { 344, 44 },
                     { 332, 66 }, { 330, 86 }, { 336, 106 },
                     { 306, 110 }, { 282, 120 }, { 262, 136 },
                     { 236, 132 }, { 200, 126 }, { 168, 118 } };
    shade3(wing, 25, RGB(236, 110, 70), RGB(170, 36, 34), RGB(96, 12, 18), -22, 136, 3);
    COLORREF vein = RGB(120, 20, 22);
    POINT v1[] = { { 236, 24 }, { 250, 52 }, { 276, 82 }, { 310, 104 } }; curveP(v1, 4, vein, 1);
    POINT v2[] = { { 236, 24 }, { 266, 30 }, { 298, 40 }, { 330, 70 } }; curveP(v2, 4, vein, 1);
    POINT v3[] = { { 236, 24 }, { 258, 12 }, { 286, 8 }, { 312, 10 } }; curveP(v3, 4, vein, 1);
    POINT v4[] = { { 214, 68 }, { 236, 90 }, { 256, 108 }, { 270, 126 } }; curveP(v4, 4, vein, 1);
    COLORREF boneC = RGB(132, 26, 26), boneH = RGB(214, 84, 66);
    seg(168, 118, 214, 68, boneC, 10); seg(168, 116, 212, 66, boneH, 2);      /* canh tay */
    seg(214, 68, 236, 24, boneC, 8);   seg(213, 66, 234, 23, boneH, 2);
    seg(236, 24, 264, -22, boneC, 5);  seg(236, 24, 318, -2, boneC, 5);        /* ngon canh */
    seg(236, 24, 344, 44, boneC, 4);   seg(236, 24, 336, 106, boneC, 4);
    ell(229, 17, 243, 31, RGB(156, 34, 32), DR_DARK, 2);                        /* khop co tay */
    POINT thumb[] = { { 234, 18 }, { 228, 6 }, { 224, -2 }, { 230, -8 }, { 234, 0 }, { 238, 8 }, { 240, 18 } };
    shade3(thumb, 7, RGB(250, 240, 214), RGB(206, 190, 156), RGB(120, 96, 64), -8, 18, 2);
    RestoreDC(dc, -1);

    /* ---- dui sau (sau than) ---- */
    POINT thigh[] = { { 214, 132 }, { 240, 114 }, { 278, 130 }, { 270, 164 },
                      { 266, 180 }, { 252, 188 }, { 236, 186 },
                      { 218, 184 }, { 206, 166 }, { 214, 132 } };
    shade3(thigh, 10, hiR, midR, loR, 114, 188, 3);
    POINT muscle[] = { { 228, 132 }, { 246, 124 }, { 266, 136 }, { 262, 158 } };
    curveP(muscle, 4, RGB(238, 110, 84), 2);

    /* ---- than: gu lung, bung vay kem ---- */
    POINT body[] = { { 118, 182 },
                     { 98, 166 }, { 100, 132 }, { 124, 114 },
                     { 150, 96 }, { 204, 90 }, { 236, 104 },
                     { 262, 116 }, { 276, 140 }, { 270, 170 },
                     { 262, 184 }, { 240, 186 }, { 210, 186 },
                     { 170, 188 }, { 140, 188 }, { 118, 182 } };
    shade3(body, 16, hiR, midR, loR, 90, 188, 3);
    scales(body, 16, 100, 96, 280, 172, 11, RGB(140, 24, 26));
    POINT belly[] = { { 112, 170 }, { 150, 164 }, { 214, 166 }, { 258, 172 },
                      { 254, 182 }, { 214, 188 }, { 150, 190 }, { 116, 184 }, { 112, 178 }, { 112, 170 } };
    shade3(belly, 10, RGB(244, 206, 140), RGB(214, 158, 92), RGB(150, 96, 52), 164, 190, 2);
    for (int x = 124; x < 254; x += 12) seg(x, 168, x - 3, 186, RGB(170, 110, 58), 1);
    POINT rim[] = { { 108, 128 }, { 140, 100 }, { 200, 90 }, { 254, 112 } };
    curveP(rim, 4, RGB(255, 150, 120), 2);
    static const int bs[][3] = { { 120, 112, 12 }, { 140, 100, 14 }, { 162, 93, 16 }, { 186, 90, 16 }, { 208, 92, 15 }, { 230, 100, 13 }, { 250, 110, 11 }, { 266, 124, 9 } };
    for (int i = 0; i < 8; i++)                    /* gai lung */
        spike(bs[i][0] - 7, bs[i][1] + 4, bs[i][0] + 7, bs[i][1] + 5, bs[i][0] + 4, bs[i][1] - bs[i][2]);
    /* ban chan sau + mong bam dau chu O */
    POINT foot[] = { { 236, 176 }, { 250, 172 }, { 262, 176 }, { 264, 186 }, { 250, 188 }, { 234, 188 } };
    polyF(foot, 6, RGB(150, 24, 26), DR_DARK, 2);
    talon(236, 184, 14, -1); talon(248, 186, 15, -1); talon(260, 184, 13, 1);

    }                                              /* het nhom than (phan 1) */
    /* ---- co cong chu S, vay bung kem phia truoc ---- */
    if (DRAW_HEAD) {                             /* co luon ve (khong rut co khi ngu) */
    SaveDC(dc);
    neckTransform();
    POINT neck[] = { { 104, 158 },
                     { 84, 132 }, { 70, 106 }, { 66, 84 },
                     { 72, 72 }, { 82, 66 }, { 92, 64 },
                     { 98, 88 }, { 116, 104 }, { 146, 104 },
                     { 132, 120 }, { 118, 140 }, { 104, 158 } };
    shade3(neck, 13, hiR, midR, loR, 64, 158, 3);
    scales(neck, 13, 64, 64, 150, 160, 9, RGB(140, 24, 26));
    POINT throat[] = { { 102, 156 }, { 86, 134 }, { 74, 110 }, { 70, 86 },
                       { 78, 88 }, { 82, 108 }, { 94, 128 },
                       { 104, 144 }, { 110, 150 }, { 102, 156 } };
    shade3(throat, 10, RGB(244, 206, 140), RGB(214, 158, 92), RGB(160, 104, 58), 86, 156, 2);
    for (int i = 0; i < 7; i++) {                  /* van ngang tren vay co */
        double t = i / 7.0;
        int x = (int)(72 + t * 28), y = (int)(92 + t * 58);
        seg(x - 3, y, x + 8, y - 3, RGB(170, 110, 58), 1);
    }
    POINT nrim[] = { { 92, 70 }, { 96, 90 }, { 112, 102 }, { 140, 104 } };
    curveP(nrim, 4, RGB(255, 150, 120), 2);
    for (int i = 0; i < 4; i++) {                  /* gai sau gay */
        int x = 90 + i * 14, y = 70 + i * 10;
        spike(x - 2, y + 6, x + 8, y + 10, x + 12, y - 6);
    }
    RestoreDC(dc, -1);
    }

    /* ---- 2 chan truoc vuon xuong quap lay luoi kiem (bladeY: tam luoi kiem) ---- */
    if (DRAW_BODY)
    for (int leg = 0; leg < 2; leg++) {
        int dx = leg == 0 ? -26 : 0;               /* chan xa (toi hon) ve truoc, chan gan sau */
        COLORREF h0 = leg == 0 ? RGB(170, 36, 32) : hiR, h1 = leg == 0 ? RGB(110, 16, 20) : midR, h2 = leg == 0 ? RGB(60, 8, 12) : loR;
        POINT upper[] = { { 112 + dx, 136 }, { 130 + dx, 126 }, { 152 + dx, 132 }, { 154 + dx, 152 },
                          { 154 + dx, 166 }, { 146 + dx, 176 }, { 136 + dx, 178 },
                          { 126 + dx, 172 }, { 114 + dx, 158 }, { 112 + dx, 136 } };
        shade3(upper, 10, h0, h1, h2, 126, 178, 3);              /* bap tay */
        int wy = bladeY - 14;                                       /* co tay ngay tren luoi kiem */
        POINT fore[] = { { 134 + dx, 166 }, { 150 + dx, 168 }, { 150 + dx, (166 + wy) / 2 }, { 146 + dx, wy },
                         { 142 + dx, wy + 6 }, { 128 + dx, wy + 6 }, { 124 + dx, wy },
                         { 124 + dx, (166 + wy) / 2 }, { 128 + dx, 172 }, { 134 + dx, 166 } };
        shade3(fore, 10, h0, h1, h2, 166, wy + 6, 3);            /* cang tay dai xuong toi kiem */
        /* ngon + mong quap vong qua luoi kiem */
        for (int t = 0; t < 3; t++) {
            int tx = 124 + dx + t * 9;
            POINT toe[] = { { tx, wy + 2 }, { tx + 8, wy + 2 }, { tx + 9, bladeY - 4 }, { tx + 1, bladeY - 4 } };
            polyF(toe, 4, h1, DR_DARK, 2);
            talon(tx + 4, bladeY - 5, 16, t == 2 ? 1 : -1);
        }
    }
    if (DRAW_BODY) {
    POINT armHi[] = { { 118, 134 }, { 130, 128 }, { 146, 130 }, { 152, 142 } };
    curveP(armHi, 4, RGB(250, 140, 110), 2);
    }
    if (!DRAW_HEAD) { RestoreDC(dc, -1); return; }

    SaveDC(dc);
    headTransform();
    /* ---- sung (sau dau) ---- */
    POINT horn2[] = { { 78, 46 }, { 92, 28 }, { 108, 14 }, { 126, 2 }, { 114, 20 }, { 100, 36 }, { 88, 54 } };
    shade3(horn2, 7, RGB(214, 200, 168), RGB(160, 136, 100), RGB(96, 76, 52), 2, 54, 2);
    POINT horn[] = { { 84, 52 }, { 104, 32 }, { 130, 12 }, { 158, -6 }, { 140, 20 }, { 116, 42 }, { 98, 60 } };
    shade3(horn, 7, RGB(252, 246, 226), RGB(214, 196, 158), RGB(112, 88, 58), -6, 60, 2);
    for (int i = 1; i < 5; i++) {                  /* vong go tren sung */
        double t = i / 5.0;
        int x = (int)(92 + t * 60), y = (int)(54 - t * 56);
        seg(x - 4, y - 6, x + 3, y + 5, RGB(150, 126, 90), 1);
    }

    /* ---- ham duoi (ha xuong, dang gam) ---- */
    SaveDC(dc);
    xfRotate(84, 86, 20.0 * (1 - P->jaw));          /* ngam mieng: ham duoi xoay len sat so */
    POINT jaw[] = { { 84, 82 },
                    { 62, 88 }, { 36, 96 }, { 14, 102 },
                    { 6, 104 }, { 8, 110 }, { 16, 110 },
                    { 40, 106 }, { 62, 100 }, { 84, 90 } };
    shade3(jaw, 10, RGB(206, 48, 40), RGB(150, 24, 26), RGB(80, 10, 14), 82, 110, 3);
    RestoreDC(dc, -1);
    if (P->jaw > 0.15) {                             /* mieng mo: long mieng, luoi, rang */
    POINT mouth[] = { { 76, 74 }, { 50, 74 }, { 26, 74 }, { 8, 72 },
                      { 10, 86 }, { 12, 98 }, { 16, 100 },
                      { 40, 94 }, { 62, 88 }, { 80, 82 } };
    blob(mouth, 10, RGB(64, 6, 10), RGB(64, 6, 10), 0);
    POINT tongue[] = { { 70, 84 }, { 50, 88 }, { 30, 90 }, { 18, 92 }, { 30, 94 }, { 50, 92 }, { 70, 86 } };
    blob(tongue, 7, RGB(196, 54, 70), RGB(120, 20, 34), 1);
    for (int x = 12; x < 66; x += 8) {             /* rang tren + duoi */
        int len = x < 30 ? 10 : 7;
        POINT t1[3] = { { x, 73 }, { x + 5, 73 }, { x + 2, 73 + len } };
        polyF(t1, 3, RGB(252, 248, 236), RGB(120, 104, 84), 1);
        int jy = 101 - (x - 12) * 12 / 54;
        POINT t2[3] = { { x + 2, jy }, { x + 7, jy - 1 }, { x + 4, jy - len + 2 } };
        polyF(t2, 3, RGB(252, 248, 236), RGB(120, 104, 84), 1);
    }
    }

    /* ---- so tren: mom dai, go may nang ---- */
    POINT head[] = { { 102, 70 },
                     { 100, 54 }, { 92, 42 }, { 76, 38 },
                     { 60, 36 }, { 44, 42 }, { 30, 48 },
                     { 16, 52 }, { 4, 58 }, { 2, 66 },
                     { 2, 72 }, { 6, 76 }, { 12, 76 },
                     { 36, 76 }, { 60, 76 }, { 84, 80 },
                     { 94, 80 }, { 102, 76 }, { 102, 70 } };
    shade3(head, 19, RGB(244, 110, 84), RGB(190, 36, 34), RGB(104, 14, 18), 36, 80, 3);
    scales(head, 19, 30, 40, 100, 78, 8, RGB(150, 26, 28));
    POINT ridge[] = { { 92, 46 }, { 78, 40 }, { 60, 38 }, { 44, 44 }, { 30, 50 }, { 16, 54 } };
    HPEN rp = pen(RGB(255, 170, 140), 2);              /* anh trang tren song mui */
    HGDIOBJ orp = SelectObject(dc, rp);
    Polyline(dc, ridge, 6);
    SelectObject(dc, orp);
    DeleteObject(rp);
    /* go may + mat vang phat sang, dong tu khe */
    if (P->eye >= 0.5) {                             /* mat mo: phat sang vang */
        for (int i = 4; i >= 1; i--) disc(60, 54, 6 + i * 3, mix(RGB(150, 30, 26), RGB(255, 190, 60), 0.18 * (5 - i) * P->eye));
        POINT eye[] = { { 47, 57 }, { 54, 47 }, { 68, 46 }, { 75, 54 }, { 68, 63 }, { 54, 63 } };   /* mat to hon chut */
        polyF(eye, 6, RGB(255, 226, 80), RGB(120, 60, 10), 1);
        POINT pupil[] = { { 61, 44 }, { 67, 54 }, { 61, 64 }, { 55, 54 } };   /* dong tu doc du to: khong mat khi pixel hoa */
        polyF(pupil, 4, RGB(0, 0, 0), RGB(0, 0, 0), 0);
        disc(66, 51, 1.4, RGB(255, 255, 230));
    } else {                                         /* mat nham: mi khep cong */
        POINT lid[] = { { 50, 54 }, { 58, 58 }, { 66, 58 }, { 72, 54 } };
        curveP(lid, 4, RGB(60, 8, 10), 3);
    }
    POINT brow[] = { { 44, 48 }, { 54, 40 }, { 70, 40 }, { 82, 46 }, { 70, 45 }, { 56, 45 } };
    polyF(brow, 6, RGB(110, 16, 20), DR_DARK, 2);
    POINT nos[] = { { 10, 58 }, { 16, 55 }, { 20, 58 }, { 14, 60 } };
    polyF(nos, 4, RGB(40, 4, 6), RGB(40, 4, 6), 0);
    spike(92, 78, 100, 70, 116, 80);                   /* gai ma */
    spike(96, 70, 102, 60, 118, 64);
    spike(98, 60, 100, 50, 114, 50);

    /* ---- hoi lua tu mieng: luong lua hinh non lon dan, 4 lop (do sam -> cam -> vang -> loi trang), mep
     *      lua gon song chap chon, dau lua tua ra nhieu luoi; them tan lua ban ra quanh ---- */
    if (P->fire > 0.02) {
        static const COLORREF FC[4] = { RGB(200, 40, 20), RGB(250, 110, 30), RGB(255, 200, 70), RGB(255, 248, 214) };
        static const double FW[4] = { 1.0, 0.74, 0.48, 0.24 }, FL[4] = { 1.0, 0.9, 0.72, 0.5 };
        double len = 310 * P->fire, spread = 58 * P->fire, ph = P->flick;
        for (int layer = 0; layer < 4; layer++) {
            POINT pt[2 * 25];
            int n = 24;
            for (int i = 0; i <= n; i++) {
                double t = (double)i / n, L = len * FL[layer];
                double half = (5 + spread * pow(t, 0.75)) * FW[layer] * (1 + 0.18 * sin(t * 13 + ph + layer));
                if (t > 0.7) half *= 1 - 0.85 * pow((t - 0.7) / 0.3, 1.5);   /* dau lua thu nhon dan */
                double x = 8 - L * t, cy = 90 - 14 * t * t;       /* luong lua hoi boc len */
                pt[i].x = (LONG)x;
                pt[i].y = (LONG)(cy - half - 6 * sin(t * 9 + ph * 1.7) * t);
                pt[2 * n + 1 - i].x = (LONG)(x + 6 * t);
                pt[2 * n + 1 - i].y = (LONG)(cy + half + 5 * sin(t * 11 - ph) * t);
            }
            polyF(pt, 2 * n + 2, FC[layer], FC[layer], 0);
        }
        for (int k = 0; k < 4; k++) {                           /* luoi lua tua ra o dau */
            double a = ph * 0.7 + k * 1.9, bx = 8 - len * (0.82 + 0.05 * k), by = 90 - 14 * 0.8 + (k - 1.5) * spread * 0.55;
            POINT tg[3] = { { (LONG)bx, (LONG)(by - 8) }, { (LONG)(bx - 40 * P->fire - 14 * sin(a)), (LONG)(by + 10 * cos(a)) },
                            { (LONG)bx, (LONG)(by + 8) } };
            polyF(tg, 3, FC[k % 2], FC[k % 2], 0);
        }
        for (int k = 0; k < 14; k++) {                          /* tan lua ban ra */
            double t = fmod(k * 0.137 + ph * 0.05, 1.0), x = 8 - len * (0.3 + 0.75 * t);
            double y = 90 - 14 * t + sin(k * 2.3 + ph) * spread * (0.7 + 0.5 * t);
            disc(x, y, 3 + (k % 3), k % 2 ? RGB(255, 200, 70) : RGB(250, 110, 30));
        }
    }
    RestoreDC(dc, -1);                               /* het nhom dau */
    RestoreDC(dc, -1);
}

static double smooth(double a, double b, double t) {   /* 0 -> 1 muot khi t di tu a toi b */
    if (t <= a) return 0;
    if (t >= b) return 1;
    double x = (t - a) / (b - a);
    return x * x * (3 - 2 * x);
}

void dragonPoseAt(double t, DragonPose *p) {
    t = fmod(t, DRAGON_CYCLE);
    if (t < 0) t += DRAGON_CYCLE;
    /* 0-1.4 ngu | 1.4-1.6 mo mat | 1.6-2.1 ngoi day | 2.1-3.1 phun lua | 3.1-3.3 tat lua | 3.3-3.8 nam xuong */
    p->eye = smooth(1.4, 1.6, t) * (1 - smooth(3.6, 3.8, t));
    p->rise = smooth(1.6, 2.1, t) * (1 - smooth(3.3, 3.8, t));
    p->wing = p->rise;
    p->jaw = smooth(2.1, 2.25, t) * (1 - smooth(3.1, 3.3, t));
    p->fire = smooth(2.15, 2.4, t) * (1 - smooth(3.0, 3.2, t));
    if (p->fire > 0) p->fire *= 0.94 + 0.06 * sin(t * 37);   /* lua phap phong */
    p->flick = t * 23.0;                                        /* mep lua chap chon theo thoi gian */
}


/* Bang mau han che (kieu anh rong pixel): do sam -> do -> cam, kem xuong, vang mat / lua. */
static const COLORREF PALETTE[] = {
    RGB(24, 6, 8), RGB(52, 8, 12), RGB(86, 12, 16), RGB(124, 20, 22), RGB(164, 30, 28), RGB(204, 48, 38),
    RGB(232, 82, 54), RGB(250, 128, 84), RGB(255, 180, 120), RGB(120, 90, 60), RGB(180, 150, 110),
    RGB(226, 204, 160), RGB(252, 244, 222), RGB(255, 214, 64), RGB(255, 150, 40), RGB(255, 236, 160),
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
#ifdef PD_TUNE                                   /* chi de ve thu: chinh tu the ngu qua bien moi truong */
    { const char *e = getenv("PD_TUNE"); if (e) sscanf(e, "%lf,%lf,%lf,%lf,%lf,%lf", &SLEEP_DX, &SLEEP_DY, &SLEEP_SCALE, &NECK_ROT, &NECK_SX, &NECK_SY); }
#endif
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
    const unsigned KEY = 0x00FF00FFu;              /* mau nen danh dau "trong suot" (tim) */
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
        /* vien toi 1 diem quanh hinh (kieu sprite) */
        unsigned *tmp = (unsigned *)malloc((size_t)W * H * sizeof(unsigned));
        if (tmp) {
            memcpy(tmp, out, (size_t)W * H * sizeof(unsigned));
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++) {
                    if (tmp[y * W + x]) continue;
                    int nb = (x > 0 && tmp[y * W + x - 1]) || (x + 1 < W && tmp[y * W + x + 1]) ||
                             (y > 0 && tmp[(y - 1) * W + x]) || (y + 1 < H && tmp[(y + 1) * W + x]);
                    if (nb) out[y * W + x] = 0xFF180608u;
                }
            free(tmp);
        }
    }
    SelectObject(mem, old);
    DeleteObject(hb);
    DeleteDC(mem);
    *w = W;
    *h = H;
    *ox = (int)floor(-PD_X0 * kv);                 /* vi tri goc thiet ke (0,0) trong sprite */
    *oy = (int)floor(-PD_Y0 * kv);
    return out;
}
