/* ===================== AVATAR: chan dung nhan vat (ve minh hoa bang GDI) =====================
 * He toa do thiet ke: 200 x 240 don vi (AV_UW x AV_UH), mat o giua phia tren, vai o duoi.
 * Thu tu ve: nen the -> toc sau -> co -> ao -> tai -> mat -> ma hong -> mat -> long may
 * -> mui -> mieng -> rau / kinh -> toc truoc -> mu / non / vuong mien.
 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include "avatar.h"
#include "story.h"

#define AV_SS 3                 /* ve gap 3 lan roi thu nho -> net vien muot */

static HDC g;                   /* DC dang ve */
static int gMode;

/* ---------------- mau ---------------- */
static COLORREF mixc(COLORREF a, COLORREF b, double t) {
    return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t),
               (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t),
               (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t));
}
static COLORREF darker(COLORREF c, double t) { return mixc(c, RGB(20, 14, 24), t); }
static COLORREF lighter(COLORREF c, double t) { return mixc(c, RGB(255, 255, 255), t); }

/* Mau theo kieu ve: dang nghe -> xam xanh nhat (kieu tranh chi), chua mo khoa -> bong toi. */
static COLORREF M(COLORREF c) {
    if (gMode == AV_SHADOW) return RGB(26, 30, 42);
    if (gMode == AV_DIM) {
        double l = (0.30 * GetRValue(c) + 0.59 * GetGValue(c) + 0.11 * GetBValue(c)) / 255.0;
        int v = (int)(58 + l * 150);
        return RGB(v, v + 3, v + 10 > 255 ? 255 : v + 10);
    }
    return c;
}

/* ---------------- hinh co ban (toa do don vi thiet ke) ---------------- */
static HPEN mkPen(COLORREF c, int w) {
    LOGBRUSH lb = { BS_SOLID, M(c), 0 };
    return ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, w, &lb, 0, NULL);
}

/* Bat dau / ket thuc 1 hinh: to mau fill, vien mau line do day lw (lw = 0: khong vien). */
static void endShape(COLORREF fill, COLORREF line, int lw, int doFill) {
    HPEN pen = lw > 0 ? mkPen(line, lw) : NULL;
    HGDIOBJ op = SelectObject(g, pen ? (HGDIOBJ)pen : GetStockObject(NULL_PEN));
    SetDCBrushColor(g, M(fill));
    HGDIOBJ ob = SelectObject(g, doFill ? GetStockObject(DC_BRUSH) : GetStockObject(NULL_BRUSH));
    if (doFill && lw > 0) StrokeAndFillPath(g);
    else if (doFill) FillPath(g);
    else StrokePath(g);
    SelectObject(g, ob);
    SelectObject(g, op);
    if (pen) DeleteObject(pen);
}

/* Hinh kin bang duong Bezier: p[0] la diem dau, sau do tung bo 3 diem (n = 1 + 3k). */
static void blob(const POINT *p, int n, COLORREF fill, COLORREF line, int lw) {
    BeginPath(g);
    MoveToEx(g, p[0].x, p[0].y, NULL);
    PolyBezierTo(g, p + 1, (DWORD)(n - 1));
    CloseFigure(g);
    EndPath(g);
    endShape(fill, line, lw, 1);
}

static void poly(const POINT *p, int n, COLORREF fill, COLORREF line, int lw) {
    BeginPath(g);
    Polygon(g, p, n);
    EndPath(g);
    endShape(fill, line, lw, 1);
}

static void ell(int l, int t, int r, int b, COLORREF fill, COLORREF line, int lw) {
    BeginPath(g);
    Ellipse(g, l, t, r, b);
    EndPath(g);
    endShape(fill, line, lw, 1);
}

static void circ(int cx, int cy, int r, COLORREF fill) { ell(cx - r, cy - r, cx + r, cy + r, fill, fill, 0); }

/* Net Bezier ho (khong kin). */
static void curve(const POINT *p, int n, COLORREF c, int lw) {
    BeginPath(g);
    MoveToEx(g, p[0].x, p[0].y, NULL);
    PolyBezierTo(g, p + 1, (DWORD)(n - 1));
    EndPath(g);
    endShape(c, c, lw, 0);
}

static void seg(int x1, int y1, int x2, int y2, COLORREF c, int lw) {
    BeginPath(g);
    MoveToEx(g, x1, y1, NULL);
    LineTo(g, x2, y2);
    EndPath(g);
    endShape(c, c, lw, 0);
}

static void rect(int l, int t, int r, int b, COLORREF c) {
    POINT p[4] = { { l, t }, { r, t }, { r, b }, { l, b } };
    poly(p, 4, c, c, 0);
}

/* ---------------- dac diem nhan vat ---------------- */
enum { HS_SPIKY, HS_MESSY, HS_SIDE, HS_LONG, HS_PART, HS_SHORT, HS_OLD, HS_BUN, HS_FLAME, HS_FRINGE,
       HS_CAPHAIR, HS_TWIN, HS_SPIKY2, HS_SLICK, HS_NEAT, HS_FLATTOP, HS_CURLY, HS_WAVY };
enum { EY_NORMAL, EY_HAPPY, EY_CLOSED, EY_SHARP, EY_ANGRY, EY_ONE };
enum { MO_SMILE, MO_GRIN, MO_FLAT, MO_SMIRK, MO_SHOUT, MO_SMALL };
enum { OF_SCHOOL, OF_SHIRT, OF_JACKET, OF_BABA, OF_AODAI, OF_JERSEY, OF_COAT, OF_TRACK, OF_SAILOR,
       OF_SUIT, OF_GI, OF_SWEATER, OF_GOWN };
#define A_GLASSES   0x0001
#define A_CAPBACK   0x0002
#define A_HEADBAND  0x0004
#define A_NONLA     0x0008
#define A_CROWN     0x0010
#define A_BEARD     0x0020
#define A_MUSTACHE  0x0040
#define A_SCARF     0x0080
#define A_WHISTLE   0x0100
#define A_MEDAL     0x0200
#define A_HACHI     0x0400
#define A_EARRING   0x0800
#define A_BLUSH     0x1000
#define A_ARMBAND   0x2000
#define A_CAP       0x4000
#define A_STUBBLE   0x8000
#define A_WRINKLE   0x10000

typedef struct {
    COLORREF skin, hair, iris, cloth, cloth2, accent, card;
    int hairStyle, eyes, mouth, outfit;
    unsigned acc;
    int number;                 /* so tren ao (ao the thao), 0 = khong */
} Look;

#define SKIN RGB(255, 220, 189)
#define SKIN2 RGB(245, 200, 160)
#define BLACKH RGB(38, 34, 44)
#define BROWN_I RGB(92, 58, 36)

static const Look LOOKS[CH_COUNT] = {
    [CH_YOU]    = { SKIN, BLACKH, RGB(60, 110, 190), RGB(250, 250, 252), RGB(37, 99, 235), RGB(37, 99, 235), RGB(56, 189, 248),
                    HS_SPIKY, EY_NORMAL, MO_SMILE, OF_SCHOOL, 0, 0 },
    [CH_TUAN]   = { SKIN2, RGB(196, 140, 52), BROWN_I, RGB(250, 250, 252), RGB(220, 38, 38), RGB(220, 38, 38), RGB(250, 204, 21),
                    HS_MESSY, EY_HAPPY, MO_GRIN, OF_SCHOOL, A_BLUSH, 0 },
    [CH_HAI]    = { SKIN, BLACKH, BROWN_I, RGB(250, 250, 252), RGB(30, 58, 138), RGB(59, 130, 246), RGB(96, 165, 250),
                    HS_SIDE, EY_SHARP, MO_SMIRK, OF_SCHOOL, A_CAPBACK, 0 },
    [CH_LAN]    = { SKIN, RGB(30, 26, 36), BROWN_I, RGB(250, 250, 252), RGB(220, 38, 38), RGB(220, 38, 38), RGB(251, 113, 133),
                    HS_LONG, EY_NORMAL, MO_FLAT, OF_SCHOOL, A_GLASSES | A_ARMBAND, 0 },
    [CH_KHOA]   = { SKIN, BLACKH, BROWN_I, RGB(96, 165, 250), RGB(37, 99, 235), RGB(203, 213, 225), RGB(147, 197, 253),
                    HS_PART, EY_NORMAL, MO_SMALL, OF_SHIRT, A_GLASSES, 0 },
    [CH_DUCANH] = { SKIN2, BLACKH, BROWN_I, RGB(220, 38, 38), RGB(250, 250, 252), RGB(220, 38, 38), RGB(248, 113, 113),
                    HS_SHORT, EY_NORMAL, MO_SMILE, OF_JACKET, A_HEADBAND, 0 },
    [CH_ONGTU]  = { RGB(240, 200, 160), RGB(235, 235, 235), BROWN_I, RGB(45, 130, 140), RGB(30, 90, 100), RGB(214, 170, 80), RGB(253, 224, 71),
                    HS_OLD, EY_CLOSED, MO_SMILE, OF_BABA, A_NONLA | A_BEARD | A_MUSTACHE | A_WRINKLE, 0 },
    [CH_MAI]    = { SKIN, RGB(30, 26, 36), BROWN_I, RGB(147, 51, 234), RGB(192, 132, 252), RGB(244, 114, 182), RGB(232, 121, 249),
                    HS_BUN, EY_NORMAL, MO_SMILE, OF_AODAI, A_EARRING | A_BLUSH, 0 },
    [CH_PHONG]  = { SKIN2, RGB(234, 70, 50), RGB(150, 60, 30), RGB(220, 38, 38), RGB(30, 30, 36), RGB(250, 250, 252), RGB(251, 146, 60),
                    HS_FLAME, EY_ANGRY, MO_SHOUT, OF_JERSEY, 0, 2 },
    [CH_LONG]   = { SKIN, RGB(30, 41, 90), RGB(40, 80, 160), RGB(24, 24, 32), RGB(45, 45, 56), RGB(37, 99, 235), RGB(59, 130, 246),
                    HS_FRINGE, EY_ONE, MO_FLAT, OF_COAT, A_SCARF, 0 },
    [CH_QUANG]  = { SKIN2, BLACKH, BROWN_I, RGB(22, 130, 60), RGB(250, 250, 252), RGB(22, 163, 74), RGB(74, 222, 128),
                    HS_CAPHAIR, EY_NORMAL, MO_FLAT, OF_TRACK, A_CAP | A_MUSTACHE | A_WHISTLE, 0 },
    [CH_THAO]   = { SKIN, RGB(30, 26, 36), BROWN_I, RGB(45, 190, 200), RGB(250, 250, 252), RGB(236, 72, 153), RGB(103, 232, 249),
                    HS_TWIN, EY_NORMAL, MO_SMILE, OF_SAILOR, A_BLUSH, 0 },
    [CH_BAO]    = { SKIN2, BLACKH, BROWN_I, RGB(250, 204, 21), RGB(30, 30, 36), RGB(250, 204, 21), RGB(253, 224, 71),
                    HS_SPIKY2, EY_NORMAL, MO_GRIN, OF_JERSEY, A_HEADBAND, 0 },
    [CH_KHOI]   = { SKIN, BLACKH, BROWN_I, RGB(30, 41, 90), RGB(250, 250, 252), RGB(220, 38, 38), RGB(96, 165, 250),
                    HS_SLICK, EY_SHARP, MO_SMIRK, OF_SUIT, A_MEDAL, 0 },
    [CH_KENJI]  = { SKIN, BLACKH, BROWN_I, RGB(248, 248, 250), RGB(30, 41, 90), RGB(220, 38, 38), RGB(226, 232, 240),
                    HS_NEAT, EY_HAPPY, MO_SMILE, OF_GI, A_HACHI, 0 },
    [CH_IVAN]   = { RGB(250, 214, 196), RGB(222, 196, 140), RGB(70, 130, 180), RGB(63, 98, 18), RGB(40, 64, 12), RGB(120, 140, 60), RGB(134, 239, 172),
                    HS_FLATTOP, EY_SHARP, MO_FLAT, OF_SWEATER, A_STUBBLE, 0 },
    [CH_CARLOS] = { RGB(214, 160, 112), BLACKH, BROWN_I, RGB(250, 204, 21), RGB(22, 130, 60), RGB(22, 130, 60), RGB(163, 230, 53),
                    HS_CURLY, EY_NORMAL, MO_GRIN, OF_JERSEY, 0, 10 },
    [CH_ELENA]  = { RGB(255, 228, 214), RGB(232, 232, 245), RGB(120, 70, 190), RGB(190, 24, 140), RGB(250, 204, 21), RGB(250, 204, 21), RGB(192, 132, 252),
                    HS_WAVY, EY_SHARP, MO_SMILE, OF_GOWN, A_CROWN | A_EARRING | A_BLUSH, 0 },
};

static const Look *L_;      /* nhan vat dang ve */
#define EDGE(c) darker(c, 0.45)  /* mau vien cua 1 vung */
#define LW 3                /* do day vien */

/* ---------------- tung phan ---------------- */

static void card(void) {
    COLORREF top, bot;
    if (gMode == AV_SHADOW) { top = RGB(71, 85, 105); bot = RGB(51, 65, 85); }
    else if (gMode == AV_DIM) { top = RGB(120, 124, 134); bot = RGB(86, 90, 102); }
    else { top = lighter(L_->card, 0.55); bot = mixc(L_->card, RGB(30, 41, 59), 0.35); }
    for (int y = 0; y < AV_UH; y += 2) {        /* nen chuyen mau (khong qua M() de giu dung mau the) */
        HPEN op = (HPEN)SelectObject(g, GetStockObject(NULL_PEN));
        SetDCBrushColor(g, mixc(top, bot, (double)y / AV_UH));
        HGDIOBJ ob = SelectObject(g, GetStockObject(DC_BRUSH));
        Rectangle(g, 0, y, AV_UW + 1, y + 3);
        SelectObject(g, ob);
        SelectObject(g, op);
    }
    if (gMode == AV_NORMAL) {                   /* vong tron trang tri */
        COLORREF ring = lighter(L_->card, 0.7);
        BeginPath(g); Ellipse(g, 20, 10, 180, 170); EndPath(g);
        HPEN pen = CreatePen(PS_SOLID, 6, ring);
        HGDIOBJ op = SelectObject(g, pen);
        StrokePath(g);
        SelectObject(g, op);
        DeleteObject(pen);
    }
}

/* Toc phia sau dau (toc dai, bui toc...). */
static void hairBack(void) {
    COLORREF h = L_->hair, o = EDGE(h);
    switch (L_->hairStyle) {
        case HS_LONG: {
            POINT p[] = { { 40, 100 }, { 30, 40 }, { 170, 40 }, { 160, 100 }, { 170, 170 }, { 176, 210 }, { 160, 228 },
                          { 120, 236 }, { 80, 236 }, { 40, 228 }, { 24, 210 }, { 30, 170 }, { 40, 100 } };
            blob(p, 13, h, o, LW);
            break;
        }
        case HS_WAVY: {
            POINT p[] = { { 40, 96 }, { 24, 20 }, { 176, 20 }, { 160, 96 }, { 190, 150 }, { 160, 180 }, { 186, 236 },
                          { 120, 244 }, { 80, 244 }, { 14, 236 }, { 40, 180 }, { 10, 150 }, { 40, 96 } };
            blob(p, 13, h, o, LW);
            break;
        }
        case HS_BUN:
            ell(70, 4, 130, 56, h, o, LW);
            seg(84, 18, 120, 6, L_->accent, 5);          /* tram cai */
            circ(122, 5, 6, L_->accent);
            break;
        case HS_TWIN:
            ell(18, 40, 70, 92, h, o, LW);
            ell(130, 40, 182, 92, h, o, LW);
            break;
    }
}

static void neckAndBody(void) {
    COLORREF s = L_->skin;
    POINT neck[4] = { { 84, 150 }, { 116, 150 }, { 118, 196 }, { 82, 196 } };
    poly(neck, 4, darker(s, 0.08), EDGE(s), LW);
    COLORREF c = L_->cloth, c2 = L_->cloth2, o = EDGE(c);
    POINT body[] = { { 8, 244 }, { 8, 206 }, { 40, 186 }, { 80, 182 }, { 100, 181 }, { 100, 181 }, { 120, 182 },
                     { 160, 186 }, { 192, 206 }, { 192, 244 } };
    switch (L_->outfit) {
        case OF_SCHOOL: case OF_SHIRT: {
            blob(body, 10, c, o, LW);
            POINT vl[3] = { { 78, 182 }, { 100, 216 }, { 92, 186 } };     /* co ao */
            POINT vr[3] = { { 122, 182 }, { 100, 216 }, { 108, 186 } };
            POINT skinV[3] = { { 84, 182 }, { 116, 182 }, { 100, 208 } };
            poly(skinV, 3, darker(L_->skin, 0.1), EDGE(L_->skin), 2);
            poly(vl, 3, lighter(c, 0.3), o, LW);
            poly(vr, 3, lighter(c, 0.3), o, LW);
            if (L_->outfit == OF_SCHOOL) {
                POINT tie[5] = { { 96, 208 }, { 104, 208 }, { 110, 244 }, { 100, 252 }, { 90, 244 } };
                poly(tie, 5, c2, EDGE(c2), 2);
                POINT knot[4] = { { 94, 200 }, { 106, 200 }, { 104, 210 }, { 96, 210 } };
                poly(knot, 4, c2, EDGE(c2), 2);
            } else {
                rect(130, 214, 156, 220, darker(c, 0.2));        /* tui ao + but */
                seg(144, 204, 144, 218, L_->accent, 4);
            }
            seg(40, 210, 46, 244, darker(c, 0.18), 2);
            seg(160, 210, 154, 244, darker(c, 0.18), 2);
            break;
        }
        case OF_JACKET: case OF_TRACK: {
            blob(body, 10, c, o, LW);
            POINT col[4] = { { 82, 182 }, { 118, 182 }, { 112, 200 }, { 88, 200 } };
            poly(col, 4, c2, EDGE(c2), 2);
            seg(100, 200, 100, 244, c2, 5);                      /* khoa keo */
            if (L_->outfit == OF_TRACK) {                         /* soc ao */
                seg(24, 200, 18, 244, c2, 6);
                seg(176, 200, 182, 244, c2, 6);
            } else {
                POINT C_[4] = { { 150, 214 }, { 136, 210 }, { 136, 234 }, { 150, 230 } };
                curve(C_, 4, c2, 5);                              /* chu C tren nguc */
            }
            break;
        }
        case OF_BABA: {
            blob(body, 10, c, o, LW);
            POINT col[4] = { { 80, 182 }, { 120, 182 }, { 112, 196 }, { 88, 196 } };
            poly(col, 4, c2, EDGE(c2), 2);
            seg(100, 196, 100, 244, c2, 3);
            for (int y = 206; y < 244; y += 14) circ(106, y, 3, RGB(250, 250, 245));
            break;
        }
        case OF_AODAI: {
            blob(body, 10, c, o, LW);
            POINT col[4] = { { 86, 168 }, { 114, 168 }, { 116, 186 }, { 84, 186 } };   /* co cao ao dai */
            poly(col, 4, c, o, LW);
            POINT flap[4] = { { 100, 186 }, { 140, 196 }, { 128, 244 }, { 100, 244 } };
            poly(flap, 4, c2, EDGE(c), 2);
            for (int k = 0; k < 3; k++) circ(126 - k * 2, 204 + k * 14, 3, RGB(250, 240, 200));
            break;
        }
        case OF_JERSEY: {
            blob(body, 10, c, o, LW);
            POINT col[] = { { 78, 182 }, { 100, 206 }, { 122, 182 } };
            curve(col, 3 + 1 - 1, c2, 0);
            POINT vn[6] = { { 80, 182 }, { 120, 182 }, { 114, 188 }, { 100, 204 }, { 86, 188 }, { 80, 182 } };
            poly(vn, 6, c2, EDGE(c2), 2);
            POINT skinV[3] = { { 88, 184 }, { 112, 184 }, { 100, 198 } };
            poly(skinV, 3, darker(L_->skin, 0.08), EDGE(L_->skin), 2);
            if (L_->number) {                                     /* so ao ve bang net */
                COLORREF nc = L_->accent;
                if (L_->number == 2) {
                    POINT t[] = { { 86, 212 }, { 92, 202 }, { 112, 202 }, { 112, 214 } };
                    curve(t, 4, nc, 6);
                    POINT d[] = { { 112, 214 }, { 108, 222 }, { 92, 230 }, { 86, 240 } };
                    curve(d, 4, nc, 6);
                    seg(86, 240, 114, 240, nc, 6);
                } else {                                          /* 10 */
                    seg(84, 204, 84, 240, nc, 6);
                    ell(96, 202, 120, 242, c, nc, 6);
                }
            } else {                                              /* tia chop (Bao) */
                POINT bolt[6] = { { 108, 200 }, { 90, 224 }, { 102, 224 }, { 94, 246 }, { 116, 216 }, { 104, 216 } };
                poly(bolt, 6, c2, c2, 0);
            }
            break;
        }
        case OF_COAT: {
            blob(body, 10, c, o, LW);
            POINT l[3] = { { 70, 186 }, { 100, 244 }, { 96, 186 } };
            POINT r[3] = { { 130, 186 }, { 100, 244 }, { 104, 186 } };
            poly(l, 3, c2, o, 2);
            poly(r, 3, c2, o, 2);
            break;
        }
        case OF_SAILOR: {
            blob(body, 10, c, o, LW);
            POINT col[6] = { { 64, 186 }, { 136, 186 }, { 150, 206 }, { 100, 226 }, { 50, 206 }, { 64, 186 } };
            poly(col, 6, c2, EDGE(c2), 2);
            POINT skinV[3] = { { 84, 184 }, { 116, 184 }, { 100, 212 } };
            poly(skinV, 3, darker(L_->skin, 0.08), EDGE(L_->skin), 2);
            POINT bl[3] = { { 100, 214 }, { 82, 206 }, { 84, 226 } };
            POINT br[3] = { { 100, 214 }, { 118, 206 }, { 116, 226 } };
            poly(bl, 3, L_->accent, EDGE(L_->accent), 2);
            poly(br, 3, L_->accent, EDGE(L_->accent), 2);
            circ(100, 214, 5, darker(L_->accent, 0.2));
            break;
        }
        case OF_SUIT: {
            blob(body, 10, c, o, LW);
            POINT shirt[3] = { { 82, 182 }, { 118, 182 }, { 100, 236 } };
            poly(shirt, 3, c2, EDGE(c2), 2);
            POINT l[3] = { { 74, 184 }, { 100, 236 }, { 90, 184 } };
            POINT r[3] = { { 126, 184 }, { 100, 236 }, { 110, 184 } };
            poly(l, 3, darker(c, 0.25), o, 2);
            poly(r, 3, darker(c, 0.25), o, 2);
            POINT bl[3] = { { 100, 192 }, { 86, 184 }, { 86, 200 } };     /* no */
            POINT br[3] = { { 100, 192 }, { 114, 184 }, { 114, 200 } };
            poly(bl, 3, L_->accent, EDGE(L_->accent), 2);
            poly(br, 3, L_->accent, EDGE(L_->accent), 2);
            circ(100, 192, 4, darker(L_->accent, 0.2));
            break;
        }
        case OF_GI: {
            blob(body, 10, c, darker(c, 0.3), LW);
            POINT l[4] = { { 74, 184 }, { 86, 184 }, { 116, 244 }, { 104, 244 } };
            POINT r[4] = { { 126, 184 }, { 114, 184 }, { 92, 230 }, { 82, 226 } };
            poly(r, 4, c2, EDGE(c2), 2);
            poly(l, 4, c2, EDGE(c2), 2);
            break;
        }
        case OF_SWEATER: {
            POINT wide[] = { { 0, 244 }, { 0, 200 }, { 30, 180 }, { 76, 176 }, { 100, 175 }, { 100, 175 }, { 124, 176 },
                             { 170, 180 }, { 200, 200 }, { 200, 244 } };
            blob(wide, 10, c, o, LW);
            POINT col[4] = { { 78, 172 }, { 122, 172 }, { 126, 190 }, { 74, 190 } };
            poly(col, 4, c2, EDGE(c2), LW);
            for (int x = 12; x < 196; x += 14) seg(x, 228, x, 244, darker(c, 0.25), 2);
            seg(40, 200, 58, 196, darker(c, 0.25), 3);              /* mieng va vai */
            break;
        }
        case OF_GOWN: {
            blob(body, 10, c, o, LW);
            POINT neckV[4] = { { 70, 182 }, { 130, 182 }, { 112, 214 }, { 88, 214 } };
            poly(neckV, 4, darker(L_->skin, 0.04), EDGE(L_->skin), 2);
            POINT chain[4] = { { 78, 184 }, { 86, 208 }, { 114, 208 }, { 122, 184 } };
            curve(chain, 4, c2, 3);
            POINT gem[4] = { { 100, 202 }, { 107, 210 }, { 100, 220 }, { 93, 210 } };
            poly(gem, 4, RGB(220, 38, 38), RGB(250, 204, 21), 2);
            break;
        }
    }
}

static void face(void) {
    COLORREF s = L_->skin, o = EDGE(s);
    int wide = L_->hairStyle == HS_FLATTOP;          /* Ivan: mat vuong, ham rong */
    ell(36, 98, 56, 130, s, o, LW);                  /* tai */
    ell(144, 98, 164, 130, s, o, LW);
    ell(41, 106, 51, 122, darker(s, 0.12), darker(s, 0.12), 0);
    ell(149, 106, 159, 122, darker(s, 0.12), darker(s, 0.12), 0);
    if (wide) {
        POINT p[] = { { 44, 96 }, { 44, 36 }, { 156, 36 }, { 156, 96 }, { 158, 150 }, { 132, 172 }, { 100, 172 },
                      { 68, 172 }, { 42, 150 }, { 44, 96 } };
        blob(p, 10, s, o, LW);
    } else {
        POINT p[] = { { 46, 98 }, { 46, 36 }, { 154, 36 }, { 154, 98 }, { 154, 136 }, { 128, 166 }, { 100, 168 },
                      { 72, 166 }, { 46, 136 }, { 46, 98 } };
        blob(p, 10, s, o, LW);
    }
    if (L_->acc & A_WRINKLE) {
        POINT w1[] = { { 74, 84 }, { 88, 80 }, { 112, 80 }, { 126, 84 } };
        curve(w1, 4, darker(s, 0.25), 2);
        seg(60, 128, 66, 136, darker(s, 0.25), 2);
        seg(140, 128, 134, 136, darker(s, 0.25), 2);
    }
    if (L_->acc & A_BLUSH) {
        ell(58, 126, 80, 136, mixc(s, RGB(244, 114, 140), 0.45), 0, 0);
        ell(120, 126, 142, 136, mixc(s, RGB(244, 114, 140), 0.45), 0, 0);
    }
    if (L_->acc & A_STUBBLE) {
        for (int k = 0; k < 40; k++) {
            int x = 66 + (k * 37) % 68, y = 134 + (k * 13) % 30;
            if ((x - 100) * (x - 100) / 30 + (y - 164) * (y - 164) / 10 < 140) circ(x, y, 1, darker(s, 0.3));
        }
    }
}

static void oneEye(int cx, int cy, int kind) {
    COLORREF dk = RGB(40, 30, 40), iris = L_->iris;
    switch (kind) {
        case EY_HAPPY: {
            POINT p[] = { { cx - 12, cy + 4 }, { cx - 6, cy - 10 }, { cx + 6, cy - 10 }, { cx + 12, cy + 4 } };
            curve(p, 4, dk, 5);
            return;
        }
        case EY_CLOSED: {
            POINT p[] = { { cx - 12, cy }, { cx - 6, cy + 7 }, { cx + 6, cy + 7 }, { cx + 12, cy } };
            curve(p, 4, dk, 4);
            return;
        }
        case EY_SHARP: {
            POINT w[] = { { cx - 14, cy + 2 }, { cx - 8, cy - 9 }, { cx + 10, cy - 10 }, { cx + 14, cy - 2 },
                          { cx + 10, cy + 8 }, { cx - 8, cy + 9 }, { cx - 14, cy + 2 } };
            blob(w, 7, RGB(255, 255, 255), dk, 2);
            ell(cx - 7, cy - 9, cx + 7, cy + 8, iris, darker(iris, 0.4), 2);
            ell(cx - 3, cy - 4, cx + 3, cy + 3, dk, dk, 0);
            circ(cx + 3, cy - 4, 2, RGB(255, 255, 255));
            seg(cx - 15, cy - 6, cx + 14, cy - 11, dk, 5);    /* mi tren (hoi ha xuong) */
            return;
        }
        default: {
            ell(cx - 12, cy - 15, cx + 12, cy + 14, RGB(255, 255, 255), dk, 2);
            ell(cx - 9, cy - 11, cx + 9, cy + 13, iris, darker(iris, 0.45), 2);
            ell(cx - 9, cy - 11, cx + 9, cy - 2, darker(iris, 0.3), darker(iris, 0.3), 0);   /* bong mi */
            ell(cx - 4, cy - 3, cx + 4, cy + 6, dk, dk, 0);
            circ(cx + 4, cy - 4, 4, RGB(255, 255, 255));
            circ(cx - 4, cy + 7, 2, RGB(255, 255, 255));
            POINT lash[] = { { cx - 15, cy - 8 }, { cx - 8, cy - 17 }, { cx + 8, cy - 17 }, { cx + 15, cy - 9 } };
            curve(lash, 4, dk, 5);
            return;
        }
    }
}

static void eyesAndBrows(void) {
    COLORREF bc = L_->hairStyle == HS_OLD ? RGB(240, 240, 240) : darker(L_->hair, 0.35);
    if (L_->hairStyle == HS_FLATTOP) bc = darker(L_->hair, 0.45);
    int k = L_->eyes;
    if (k == EY_ONE) {
        oneEye(124, 114, EY_SHARP);
    } else {
        oneEye(76, 114, k == EY_ANGRY ? EY_NORMAL : k);
        oneEye(124, 114, k == EY_ANGRY ? EY_NORMAL : k);
    }
    int bw = L_->hairStyle == HS_OLD || L_->hairStyle == HS_FLATTOP ? 7 : 5;
    if (k == EY_ANGRY) {
        seg(60, 86, 88, 96, bc, 6);
        seg(140, 86, 112, 96, bc, 6);
    } else if (L_->hairStyle == HS_OLD) {               /* long may bac ram */
        POINT l[] = { { 58, 98 }, { 64, 86 }, { 82, 86 }, { 90, 94 } };
        POINT r[] = { { 142, 98 }, { 136, 86 }, { 118, 86 }, { 110, 94 } };
        curve(l, 4, bc, bw);
        curve(r, 4, bc, bw);
    } else if (k != EY_ONE) {
        POINT l[] = { { 62, 92 }, { 68, 86 }, { 80, 85 }, { 88, 88 } };
        POINT r[] = { { 138, 92 }, { 132, 86 }, { 120, 85 }, { 112, 88 } };
        curve(l, 4, bc, bw);
        curve(r, 4, bc, bw);
    }
    if (L_->acc & A_GLASSES) {
        COLORREF fc = L_->hairStyle == HS_LONG ? RGB(220, 38, 38) : RGB(148, 163, 184);
        HPEN pen = mkPen(fc, 4);
        HGDIOBJ op = SelectObject(g, pen);
        HGDIOBJ ob = SelectObject(g, GetStockObject(NULL_BRUSH));
        if (L_->hairStyle == HS_LONG) {
            RoundRect(g, 56, 98, 96, 130, 12, 12);
            RoundRect(g, 104, 98, 144, 130, 12, 12);
        } else {
            Ellipse(g, 56, 96, 96, 132);
            Ellipse(g, 104, 96, 144, 132);
        }
        MoveToEx(g, 96, 112, NULL); LineTo(g, 104, 112);
        MoveToEx(g, 56, 110, NULL); LineTo(g, 46, 106);
        MoveToEx(g, 144, 110, NULL); LineTo(g, 154, 106);
        SelectObject(g, ob);
        SelectObject(g, op);
        DeleteObject(pen);
        seg(62, 104, 70, 100, RGB(255, 255, 255), 2);      /* anh kinh */
        seg(110, 104, 118, 100, RGB(255, 255, 255), 2);
    }
}

static void noseAndMouth(void) {
    COLORREF s = L_->skin, dk = RGB(150, 60, 70), lip = RGB(120, 30, 50);
    POINT nose[] = { { 101, 128 }, { 104, 134 }, { 102, 138 }, { 98, 138 } };
    curve(nose, 4, darker(s, 0.3), 2);
    switch (L_->mouth) {
        case MO_SMILE: {
            POINT p[] = { { 88, 148 }, { 94, 156 }, { 106, 156 }, { 112, 148 } };
            curve(p, 4, dk, 3);
            break;
        }
        case MO_GRIN: {
            POINT p[] = { { 82, 146 }, { 86, 166 }, { 114, 166 }, { 118, 146 }, { 100, 149 }, { 100, 149 }, { 82, 146 } };
            blob(p, 7, lip, lip, 2);
            POINT t[] = { { 86, 147 }, { 100, 150 }, { 100, 150 }, { 114, 147 }, { 113, 153 }, { 87, 153 }, { 86, 147 } };
            blob(t, 7, RGB(255, 255, 255), RGB(255, 255, 255), 0);
            ell(92, 156, 108, 166, RGB(240, 110, 120), 0, 0);
            break;
        }
        case MO_FLAT:
            seg(90, 152, 110, 151, dk, 3);
            break;
        case MO_SMIRK: {
            POINT p[] = { { 90, 153 }, { 98, 154 }, { 108, 152 }, { 114, 145 } };
            curve(p, 4, dk, 3);
            break;
        }
        case MO_SHOUT: {
            POINT p[] = { { 86, 144 }, { 84, 168 }, { 116, 168 }, { 114, 144 }, { 100, 142 }, { 100, 142 }, { 86, 144 } };
            blob(p, 7, lip, lip, 2);
            rect(90, 145, 110, 150, RGB(255, 255, 255));
            ell(92, 156, 108, 167, RGB(240, 110, 120), 0, 0);
            break;
        }
        case MO_SMALL: {
            POINT p[] = { { 94, 150 }, { 97, 154 }, { 103, 154 }, { 106, 150 } };
            curve(p, 4, dk, 3);
            break;
        }
    }
    if (L_->acc & A_MUSTACHE) {
        COLORREF mc = L_->hairStyle == HS_OLD ? RGB(240, 240, 240) : darker(L_->hair, 0.2);
        POINT l[] = { { 100, 140 }, { 92, 136 }, { 76, 140 }, { 72, 150 }, { 84, 146 }, { 94, 148 }, { 100, 144 } };
        POINT r[] = { { 100, 140 }, { 108, 136 }, { 124, 140 }, { 128, 150 }, { 116, 146 }, { 106, 148 }, { 100, 144 } };
        blob(l, 7, mc, EDGE(mc), 2);
        blob(r, 7, mc, EDGE(mc), 2);
    }
    if (L_->acc & A_BEARD) {
        COLORREF bc = RGB(245, 245, 245);
        POINT b[] = { { 66, 140 }, { 70, 180 }, { 90, 218 }, { 100, 222 }, { 110, 218 }, { 130, 180 }, { 134, 140 },
                      { 118, 160 }, { 82, 160 }, { 66, 140 } };
        blob(b, 10, bc, RGB(190, 190, 195), LW);
        seg(92, 176, 96, 204, RGB(210, 210, 214), 2);
        seg(108, 176, 104, 204, RGB(210, 210, 214), 2);
        POINT p[] = { { 92, 152 }, { 96, 156 }, { 104, 156 }, { 108, 152 } };
        curve(p, 4, dk, 3);                              /* mieng hien qua rau */
    }
}

/* Toc phia truoc (mai, ngon toc) - ve sau mat. */
static void hairFront(void) {
    COLORREF h = L_->hair, o = EDGE(h), hl = lighter(h, 0.35);
    switch (L_->hairStyle) {
        case HS_SPIKY: case HS_SPIKY2: {
            POINT p[] = { { 40, 104 }, { 30, 62 }, { 34, 50 }, { 24, 34 }, { 54, 40 }, { 50, 20 }, { 76, 30 }, { 80, 6 },
                          { 100, 26 }, { 120, 4 }, { 126, 30 }, { 152, 18 }, { 148, 42 }, { 176, 36 }, { 166, 60 },
                          { 172, 100 }, { 158, 104 }, { 150, 80 }, { 140, 92 }, { 128, 70 }, { 114, 92 }, { 100, 68 },
                          { 86, 92 }, { 72, 70 }, { 62, 92 }, { 50, 78 } };
            poly(p, 26, h, o, LW);
            seg(70, 30, 96, 44, hl, 4);
            seg(110, 20, 124, 40, hl, 3);
            break;
        }
        case HS_MESSY: {                                         /* toc bu xu: nhieu tuoc nho tren dinh */
            POINT p[] = { { 40, 106 }, { 30, 62 }, { 40, 40 }, { 54, 34 }, { 60, 16 }, { 76, 28 }, { 90, 10 }, { 102, 26 },
                          { 118, 12 }, { 128, 28 }, { 146, 22 }, { 152, 40 }, { 168, 50 }, { 170, 70 }, { 160, 106 },
                          { 150, 86 }, { 142, 98 }, { 134, 76 }, { 122, 94 }, { 112, 72 }, { 100, 90 }, { 88, 70 },
                          { 78, 92 }, { 68, 74 }, { 58, 96 }, { 50, 84 } };
            poly(p, 26, h, o, LW);
            seg(64, 40, 92, 34, hl, 4);
            seg(112, 32, 134, 40, hl, 3);
            break;
        }
        case HS_SIDE: case HS_FRINGE: case HS_SLICK: case HS_PART: case HS_SHORT: case HS_NEAT: case HS_CAPHAIR: {
            /* nen chung: mu toc tron */
            POINT cap[] = { { 40, 104 }, { 34, 24 }, { 166, 24 }, { 160, 104 }, { 156, 70 }, { 130, 60 }, { 100, 60 },
                            { 70, 60 }, { 44, 70 }, { 40, 104 } };
            blob(cap, 10, h, o, LW);
            if (L_->hairStyle == HS_SIDE) {
                POINT f[] = { { 42, 70 }, { 70, 40 }, { 140, 40 }, { 160, 76 }, { 130, 70 }, { 100, 84 }, { 64, 100 },
                              { 56, 90 }, { 48, 84 }, { 42, 70 } };
                blob(f, 10, h, o, LW);
            } else if (L_->hairStyle == HS_FRINGE) {           /* mai dai che mat trai */
                POINT f[] = { { 40, 60 }, { 70, 30 }, { 150, 40 }, { 160, 80 }, { 130, 70 }, { 112, 74 }, { 100, 104 },
                              { 96, 126 }, { 70, 148 }, { 52, 140 }, { 56, 120 }, { 40, 104 }, { 40, 60 } };
                blob(f, 13, h, o, LW);
                seg(64, 70, 92, 110, hl, 3);
                seg(80, 60, 104, 92, hl, 3);
            } else if (L_->hairStyle == HS_SLICK) {
                POINT sw[] = { { 42, 70 }, { 70, 44 }, { 130, 40 }, { 160, 64 }, { 120, 56 }, { 80, 62 }, { 46, 84 },
                               { 44, 78 }, { 42, 74 }, { 42, 70 } };
                blob(sw, 10, h, o, LW);                          /* mai vuot ngang ra sau */
                seg(66, 62, 132, 52, hl, 4);
                seg(76, 72, 140, 62, hl, 3);
            } else if (L_->hairStyle == HS_PART) {
                POINT f[] = { { 44, 76 }, { 60, 50 }, { 86, 50 }, { 92, 82 }, { 110, 62 }, { 140, 56 }, { 160, 80 },
                              { 130, 74 }, { 100, 80 }, { 70, 84 }, { 56, 92 }, { 50, 88 }, { 44, 76 } };
                blob(f, 13, h, o, LW);
                seg(88, 46, 90, 62, darker(h, 0.3), 2);
            } else {                                             /* toc ngan / gon */
                POINT f[] = { { 42, 72 }, { 58, 58 }, { 142, 58 }, { 158, 72 }, { 160, 96 }, { 150, 82 }, { 140, 94 },
                              { 130, 78 }, { 116, 92 }, { 106, 76 }, { 94, 90 }, { 84, 76 }, { 72, 90 }, { 60, 78 },
                              { 48, 92 }, { 40, 100 } };
                poly(f, 16, h, o, 2);
                seg(66, 56, 92, 50, hl, 4);
            }
            break;
        }
        case HS_LONG: {
            POINT bang[] = { { 44, 100 }, { 38, 26 }, { 162, 26 }, { 156, 100 }, { 150, 92 }, { 120, 88 }, { 100, 90 },
                             { 80, 88 }, { 50, 92 }, { 44, 100 } };
            blob(bang, 10, h, o, LW);
            seg(60, 58, 88, 48, hl, 4);
            for (int x = 64; x < 150; x += 18) seg(x, 70, x - 2, 92, darker(h, 0.25), 2);
            break;
        }
        case HS_OLD: {                                          /* toc bac 2 ben (dau che non la) */
            POINT l[] = { { 40, 112 }, { 34, 80 }, { 48, 64 }, { 58, 76 }, { 50, 90 }, { 52, 104 }, { 40, 112 } };
            POINT r[] = { { 160, 112 }, { 166, 80 }, { 152, 64 }, { 142, 76 }, { 150, 90 }, { 148, 104 }, { 160, 112 } };
            blob(l, 7, h, EDGE(h), 2);
            blob(r, 7, h, EDGE(h), 2);
            break;
        }
        case HS_BUN: case HS_TWIN: {
            POINT top[] = { { 42, 104 }, { 34, 30 }, { 166, 30 }, { 158, 104 }, { 150, 80 }, { 126, 66 }, { 100, 74 },
                            { 76, 66 }, { 50, 80 }, { 42, 104 } };
            blob(top, 10, h, o, LW);
            seg(100, 50, 100, 72, darker(h, 0.3), 2);
            seg(62, 60, 86, 50, hl, 4);
            if (L_->hairStyle == HS_TWIN) {                    /* no hong */
                COLORREF rb = L_->accent;
                POINT a[3] = { { 52, 46 }, { 34, 34 }, { 38, 58 } };
                POINT b[3] = { { 52, 46 }, { 66, 32 }, { 66, 58 } };
                poly(a, 3, rb, EDGE(rb), 2); poly(b, 3, rb, EDGE(rb), 2);
                POINT c[3] = { { 148, 46 }, { 166, 34 }, { 162, 58 } };
                POINT d[3] = { { 148, 46 }, { 134, 32 }, { 134, 58 } };
                poly(c, 3, rb, EDGE(rb), 2); poly(d, 3, rb, EDGE(rb), 2);
            }
            break;
        }
        case HS_FLAME: {
            POINT p[] = { { 36, 108 }, { 20, 70 }, { 30, 40 }, { 14, 10 }, { 54, 26 }, { 58, 0 }, { 82, 22 }, { 96, -6 },
                          { 108, 20 }, { 132, -2 }, { 136, 26 }, { 170, 8 }, { 164, 44 }, { 186, 60 }, { 166, 74 },
                          { 166, 108 }, { 150, 82 }, { 136, 92 }, { 126, 70 }, { 110, 90 }, { 100, 66 }, { 88, 90 },
                          { 74, 70 }, { 62, 92 }, { 50, 80 } };
            poly(p, 25, h, o, LW);
            POINT q[] = { { 60, 60 }, { 70, 20 }, { 90, 50 }, { 104, 14 }, { 116, 48 }, { 140, 18 }, { 140, 60 } };
            poly(q, 7, RGB(253, 186, 116), RGB(253, 186, 116), 0);   /* loi lua sang */
            break;
        }
        case HS_FLATTOP: {
            POINT p[] = { { 42, 92 }, { 42, 34 }, { 158, 34 }, { 158, 92 }, { 150, 72 }, { 50, 72 } };
            poly(p, 6, h, o, LW);
            for (int x = 54; x < 150; x += 10) seg(x, 40, x, 68, darker(h, 0.12), 2);
            break;
        }
        case HS_CURLY: {
            static const int cx[] = { 46, 62, 80, 100, 120, 138, 154, 54, 74, 96, 118, 140, 40, 160, 86, 110 };
            static const int cy[] = { 70, 44, 32, 28, 32, 44, 70, 60, 50, 46, 48, 58, 92, 92, 66, 66 };
            for (int k = 0; k < 16; k++) ell(cx[k] - 18, cy[k] - 18, cx[k] + 18, cy[k] + 18, h, o, LW);
            for (int k = 0; k < 16; k++) seg(cx[k] - 6, cy[k] - 6, cx[k] + 2, cy[k] - 10, hl, 3);
            break;
        }
        case HS_WAVY: {
            POINT bang[] = { { 44, 104 }, { 30, 20 }, { 170, 20 }, { 156, 104 }, { 150, 70 }, { 110, 60 }, { 92, 76 },
                             { 70, 64 }, { 46, 74 }, { 44, 104 } };
            blob(bang, 10, h, o, LW);
            POINT w1[] = { { 58, 58 }, { 80, 46 }, { 110, 46 }, { 140, 58 } };
            curve(w1, 4, RGB(255, 255, 255), 4);
            break;
        }
    }
}

static void headwear(void) {
    unsigned a = L_->acc;
    COLORREF ac = L_->accent;
    if (a & A_CAPBACK) {                                        /* mu luoi trai doi nguoc */
        POINT cap[] = { { 38, 70 }, { 36, 10 }, { 164, 10 }, { 162, 70 }, { 100, 60 }, { 100, 60 }, { 38, 70 } };
        blob(cap, 7, L_->cloth2, EDGE(L_->cloth2), LW);
        POINT brim[] = { { 140, 30 }, { 176, 20 }, { 196, 36 }, { 168, 52 } };
        poly(brim, 4, darker(L_->cloth2, 0.2), EDGE(L_->cloth2), LW);
        circ(100, 14, 5, ac);
        seg(62, 46, 90, 36, lighter(L_->cloth2, 0.4), 4);
    }
    if (a & A_CAP) {                                            /* mu HLV */
        POINT cap[] = { { 40, 76 }, { 36, 14 }, { 164, 14 }, { 160, 76 }, { 100, 66 }, { 100, 66 }, { 40, 76 } };
        blob(cap, 7, L_->cloth, EDGE(L_->cloth), LW);
        POINT brim[] = { { 34, 76 }, { 100, 64 }, { 166, 76 }, { 190, 92 }, { 100, 86 }, { 30, 92 } };
        poly(brim, 6, darker(L_->cloth, 0.25), EDGE(L_->cloth), LW);
        ell(84, 28, 116, 52, RGB(250, 250, 250), EDGE(L_->cloth), 2);
        seg(92, 40, 108, 40, L_->cloth, 4);
    }
    if (a & A_HEADBAND) {
        COLORREF hb = L_->outfit == OF_JERSEY ? L_->cloth : RGB(220, 38, 38);
        POINT band[] = { { 38, 70 }, { 162, 70 }, { 162, 88 }, { 38, 88 } };
        poly(band, 4, hb, EDGE(hb), LW);
        POINT tail[] = { { 160, 74 }, { 192, 84 }, { 186, 100 }, { 158, 86 } };
        poly(tail, 4, hb, EDGE(hb), 2);
        if (L_->outfit == OF_JERSEY) {                          /* tia chop tren bang dau */
            POINT bolt[6] = { { 104, 70 }, { 92, 81 }, { 100, 81 }, { 94, 90 }, { 110, 77 }, { 102, 77 } };
            poly(bolt, 6, RGB(30, 30, 36), RGB(30, 30, 36), 0);
        }
    }
    if (a & A_HACHI) {
        POINT band[] = { { 38, 68 }, { 162, 68 }, { 162, 86 }, { 38, 86 } };
        poly(band, 4, RGB(250, 250, 250), RGB(180, 180, 186), LW);
        circ(100, 77, 7, RGB(220, 38, 38));
        POINT k1[] = { { 160, 74 }, { 190, 64 }, { 194, 76 }, { 162, 82 } };
        POINT k2[] = { { 160, 78 }, { 186, 96 }, { 178, 104 }, { 158, 84 } };
        poly(k1, 4, RGB(250, 250, 250), RGB(180, 180, 186), 2);
        poly(k2, 4, RGB(250, 250, 250), RGB(180, 180, 186), 2);
    }
    if (a & A_NONLA) {                                          /* non la */
        POINT hat[] = { { 100, 0 }, { 196, 74 }, { 4, 74 } };
        poly(hat, 3, RGB(236, 206, 130), RGB(150, 112, 50), LW);
        for (int k = 1; k < 5; k++) seg(100, 0, 100 - k * 22, 74, RGB(196, 160, 86), 2);
        for (int k = 1; k < 5; k++) seg(100, 0, 100 + k * 22, 74, RGB(196, 160, 86), 2);
        seg(30, 56, 170, 56, RGB(196, 160, 86), 2);
        seg(56, 36, 144, 36, RGB(196, 160, 86), 2);
        seg(58, 76, 70, 150, RGB(150, 112, 50), 2);              /* quai non */
        seg(142, 76, 130, 150, RGB(150, 112, 50), 2);
    }
    if (a & A_CROWN) {
        POINT cr[] = { { 50, 54 }, { 50, 20 }, { 70, 36 }, { 85, 8 }, { 100, 30 }, { 115, 8 }, { 130, 36 }, { 150, 20 },
                       { 150, 54 } };
        poly(cr, 9, RGB(250, 204, 21), RGB(161, 98, 7), LW);
        circ(100, 42, 6, RGB(220, 38, 38));
        circ(70, 46, 4, RGB(56, 189, 248));
        circ(130, 46, 4, RGB(56, 189, 248));
        circ(85, 10, 3, RGB(255, 255, 255));
        circ(115, 10, 3, RGB(255, 255, 255));
    }
}

static void accessories(void) {
    unsigned a = L_->acc;
    if (a & A_EARRING) {
        circ(46, 134, 5, L_->hairStyle == HS_WAVY ? RGB(250, 204, 21) : RGB(244, 114, 182));
        circ(154, 134, 5, L_->hairStyle == HS_WAVY ? RGB(250, 204, 21) : RGB(244, 114, 182));
    }
    if (a & A_SCARF) {
        POINT s1[] = { { 70, 172 }, { 130, 172 }, { 136, 196 }, { 64, 196 } };
        poly(s1, 4, L_->accent, EDGE(L_->accent), LW);
        POINT s2[] = { { 74, 192 }, { 92, 192 }, { 88, 236 }, { 68, 232 } };
        poly(s2, 4, darker(L_->accent, 0.15), EDGE(L_->accent), LW);
    }
    if (a & A_WHISTLE) {
        POINT cord[] = { { 82, 184 }, { 76, 210 }, { 72, 222 }, { 70, 226 } };
        curve(cord, 4, RGB(250, 250, 250), 2);
        ell(58, 222, 80, 236, RGB(203, 213, 225), RGB(100, 116, 139), 2);
    }
    if (a & A_MEDAL) {
        seg(84, 182, 132, 222, RGB(220, 38, 38), 5);
        circ(136, 228, 11, RGB(250, 204, 21));
        circ(136, 228, 6, RGB(234, 179, 8));
    }
    if (a & A_ARMBAND) {
        POINT b[] = { { 14, 214 }, { 44, 206 }, { 48, 222 }, { 16, 230 } };
        poly(b, 4, RGB(220, 38, 38), RGB(150, 20, 20), 2);
        circ(30, 218, 3, RGB(250, 204, 21));
    }
}

void avatarPaint(HDC dc, int who, int mode) {
    if (who < 0 || who >= CH_COUNT) who = 0;
    g = dc;
    gMode = mode;
    L_ = &LOOKS[who];
    SetGraphicsMode(g, GM_ADVANCED);
    card();
    hairBack();
    neckAndBody();
    accessories();
    face();
    eyesAndBrows();
    noseAndMouth();
    hairFront();
    headwear();
}

/* ---------------- dem anh da ve ---------------- */
typedef struct { int who, mode, pw, ph; HBITMAP bmp; } Cached;
static Cached cache[48];
static int cacheN, cacheNext;

static HBITMAP renderBitmap(int who, int mode, int pw, int ph) {
    int bw = pw * AV_SS, bh = ph * AV_SS;
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = bw;
    bi.bmiHeader.biHeight = -bh;                     /* tu tren xuong */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bigBits = NULL, *smallBits = NULL;
    HDC mem = CreateCompatibleDC(NULL);
    HBITMAP hb = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bigBits, NULL, 0);
    if (!hb) { DeleteDC(mem); return NULL; }
    HGDIOBJ old = SelectObject(mem, hb);
    SetGraphicsMode(mem, GM_ADVANCED);
    XFORM xf = { (FLOAT)bw / AV_UW, 0, 0, (FLOAT)bh / AV_UH, 0, 0 };
    SetWorldTransform(mem, &xf);
    avatarPaint(mem, who, mode);
    GdiFlush();
    bi.bmiHeader.biWidth = pw;
    bi.bmiHeader.biHeight = -ph;
    HBITMAP hs = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &smallBits, NULL, 0);
    if (hs) {                                         /* thu nho: trung binh moi o AV_SS x AV_SS */
        const unsigned char *src = (const unsigned char *)bigBits;
        unsigned char *dst = (unsigned char *)smallBits;
        for (int y = 0; y < ph; y++)
            for (int x = 0; x < pw; x++) {
                int sum[3] = { 0, 0, 0 };
                for (int dy = 0; dy < AV_SS; dy++)
                    for (int dx = 0; dx < AV_SS; dx++) {
                        const unsigned char *p = src + ((size_t)(y * AV_SS + dy) * bw + (x * AV_SS + dx)) * 4;
                        sum[0] += p[0]; sum[1] += p[1]; sum[2] += p[2];
                    }
                unsigned char *q = dst + ((size_t)y * pw + x) * 4;
                q[0] = (unsigned char)(sum[0] / (AV_SS * AV_SS));
                q[1] = (unsigned char)(sum[1] / (AV_SS * AV_SS));
                q[2] = (unsigned char)(sum[2] / (AV_SS * AV_SS));
                q[3] = 255;
            }
    }
    SelectObject(mem, old);
    DeleteObject(hb);
    DeleteDC(mem);
    return hs;
}

void avatarDraw(HDC dc, int x, int y, int w, int h, int who, int mode, double scale) {
    int pw = (int)(w * scale + 0.5), ph = (int)(h * scale + 0.5);
    if (pw < 8 || ph < 8) return;
    HBITMAP bmp = NULL;
    for (int i = 0; i < cacheN; i++)
        if (cache[i].who == who && cache[i].mode == mode && cache[i].pw == pw && cache[i].ph == ph) { bmp = cache[i].bmp; break; }
    if (!bmp) {
        bmp = renderBitmap(who, mode, pw, ph);
        if (!bmp) return;
        int slot = cacheN < (int)(sizeof cache / sizeof cache[0]) ? cacheN++ : cacheNext++ % (int)(sizeof cache / sizeof cache[0]);
        if (cache[slot].bmp) DeleteObject(cache[slot].bmp);
        cache[slot].who = who; cache[slot].mode = mode; cache[slot].pw = pw; cache[slot].ph = ph; cache[slot].bmp = bmp;
    }
    HDC src = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(src, bmp);
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchBlt(dc, x, y, w, h, src, 0, 0, pw, ph, SRCCOPY);   /* dc co phep phong to -> 1 diem anh / 1 diem anh */
    SelectObject(src, old);
    DeleteDC(src);
}

void avatarFreeCache(void) {
    for (int i = 0; i < cacheN; i++) if (cache[i].bmp) DeleteObject(cache[i].bmp);
    memset(cache, 0, sizeof cache);
    cacheN = cacheNext = 0;
}
