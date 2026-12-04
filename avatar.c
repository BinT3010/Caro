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
#include <wchar.h>
#include "avatar.h"
#include "story.h"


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

/* Dung lai duong bao cua 1 hinh: kind 0 = da giac, 1 = Bezier (n = 1 + 3k), 2 = ellipse (p[0] = trai-tren, p[1] = phai-duoi). */
static void shapePath(const POINT *p, int n, int kind) {
    BeginPath(g);
    if (kind == 2) Ellipse(g, p[0].x, p[0].y, p[1].x, p[1].y);
    else if (kind == 1) { MoveToEx(g, p[0].x, p[0].y, NULL); PolyBezierTo(g, p + 1, (DWORD)(n - 1)); CloseFigure(g); }
    else Polygon(g, p, n);
    EndPath(g);
}

/* To hinh bang gradient doc (top o y0 -> bot o y1), roi ve vien - tao khoi / anh sang thay vi mau phang. */
static void gradShape(const POINT *p, int n, int kind, COLORREF top, COLORREF bot, int y0, int y1, COLORREF line, int lw) {
    if (y1 <= y0) y1 = y0 + 1;
    SaveDC(g);
    shapePath(p, n, kind);
    SelectClipPath(g, RGN_COPY);
    HGDIOBJ op = SelectObject(g, GetStockObject(NULL_PEN));
    HGDIOBJ ob = SelectObject(g, GetStockObject(DC_BRUSH));
    for (int y = y0 - 4; y < y1 + 4; y += 2) {
        double t = (y - y0) / (double)(y1 - y0);
        if (t < 0) t = 0;
        if (t > 1) t = 1;
        SetDCBrushColor(g, M(mixc(top, bot, t)));
        Rectangle(g, -40, y, AV_UW + 40, y + 3);
    }
    SelectObject(g, ob);
    SelectObject(g, op);
    RestoreDC(g, -1);
    if (lw > 0) { shapePath(p, n, kind); endShape(line, line, lw, 0); }
}

static void bboxY(const POINT *p, int n, int *y0, int *y1) {
    *y0 = 10000; *y1 = -10000;
    for (int i = 0; i < n; i++) { if (p[i].y < *y0) *y0 = p[i].y; if (p[i].y > *y1) *y1 = p[i].y; }
}

static void gradEll(int l, int t, int r, int b, COLORREF top, COLORREF bot, COLORREF line, int lw) {
    POINT q[2] = { { l, t }, { r, b } };
    gradShape(q, 2, 2, top, bot, t, b, line, lw);
}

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
enum { EY_NORMAL, EY_HAPPY, EY_CLOSED, EY_SHARP, EY_ANGRY, EY_ONE, EY_EVIL };   /* EY_EVIL: mat phan dien (hep, xech, phat sang, con nguoi doc) */
enum { MO_SMILE, MO_GRIN, MO_FLAT, MO_SMIRK, MO_SHOUT, MO_SMALL, MO_SNEER };   /* MO_SNEER: nhech mep lo rang nanh */
enum { OF_SCHOOL, OF_SHIRT, OF_JACKET, OF_BABA, OF_AODAI, OF_JERSEY, OF_COAT, OF_TRACK, OF_SAILOR,
       OF_SUIT, OF_GI, OF_SWEATER, OF_GOWN,
       OF_ARMOR, OF_ROBE, OF_LEATHER, OF_TUNIC, OF_APRON, OF_KNIGHT };   /* OF_KNIGHT: giap + ao khoac huy hieu (nhan vat chinh) */       /* giap, ao choang phap su, ao da, ao vai, tap de tho ren */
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
#define A_HOOD      0x20000     /* mu trum dau (ao choang) */
#define A_HELMET    0x40000     /* mu giap kin mat (ky si ao den) */
#define A_WIZHAT    0x80000     /* mu phap su nhon */
#define A_TIARA     0x100000    /* vuong mien nho (cong chua) */
#define A_WOLFEARS  0x200000    /* tai soi */
#define A_SCAR      0x400000    /* seo cheo qua mat */
#define A_ELFEARS   0x800000    /* tai nhon (tien) */
#define A_FLOWERS   0x1000000   /* vong hoa tren toc */
#define A_CAPE      0x2000000   /* ao choang co cao sau vai + khuy vang */
#define A_QUIVER    0x4000000   /* ong ten sau vai */
#define A_SWORDBACK 0x8000000   /* chuoi kiem nho sau vai */
#define A_CIRCLET   0x10000000  /* vong bac tren tran gan ngoc xanh (hiep si tre) */
#define A_HORNS     0x20000000  /* 2 sung cong tren mu giap (ky si ao den) */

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

#define STEEL RGB(176, 186, 200)
#define DSTEEL RGB(58, 60, 74)
static const Look LOOKS[CH_COUNT] = {
    /* skin, hair, iris, cloth, cloth2, accent, card, toc, mat, mieng, trang phuc, phu kien, so */
    [CH_YOU]      = { SKIN, BLACKH, RGB(60, 110, 190), STEEL, RGB(30, 64, 175), RGB(185, 28, 28), RGB(56, 189, 248),
                      HS_SPIKY, EY_SHARP, MO_SMIRK, OF_KNIGHT, A_SWORDBACK | A_CAPE | A_CIRCLET, 0 },
    [CH_JIN]       = { SKIN2, RGB(196, 140, 52), BROWN_I, RGB(140, 96, 56), RGB(90, 60, 34), RGB(220, 160, 60), RGB(250, 204, 21),
                      HS_MESSY, EY_NORMAL, MO_GRIN, OF_LEATHER, A_HEADBAND, 0 },
    [CH_KRAG]       = { RGB(214, 176, 140), RGB(52, 40, 32), RGB(214, 170, 40), RGB(96, 72, 52), RGB(60, 44, 30), RGB(150, 150, 160), RGB(120, 60, 24),
                      HS_MESSY, EY_EVIL, MO_SNEER, OF_LEATHER, A_STUBBLE | A_SCAR | A_EARRING, 0 },
    [CH_EITRI]     = { RGB(236, 196, 156), RGB(226, 226, 226), BROWN_I, RGB(120, 76, 44), RGB(200, 190, 170), RGB(234, 88, 12), RGB(251, 146, 60),
                      HS_SHORT, EY_NORMAL, MO_SMILE, OF_APRON, A_BEARD | A_MUSTACHE | A_WRINKLE, 0 },
    [CH_MERLIN]      = { SKIN, RGB(40, 46, 90), RGB(80, 120, 220), RGB(37, 99, 235), RGB(30, 58, 138), RGB(147, 197, 253), RGB(96, 165, 250),
                      HS_FRINGE, EY_SHARP, MO_FLAT, OF_ROBE, A_HOOD, 0 },
    [CH_KNIGHT]   = { SKIN, BLACKH, BROWN_I, DSTEEL, RGB(30, 30, 40), RGB(185, 28, 28), RGB(127, 29, 29),
                      HS_SHORT, EY_EVIL, MO_FLAT, OF_ARMOR, A_HELMET | A_HORNS | A_CAPE, 0 },
    [CH_HERMIT]    = { RGB(240, 200, 160), RGB(235, 235, 235), BROWN_I, RGB(120, 100, 76), RGB(90, 74, 56), RGB(160, 200, 120), RGB(163, 230, 53),
                      HS_OLD, EY_CLOSED, MO_SMILE, OF_ROBE, A_HOOD | A_BEARD | A_MUSTACHE | A_WRINKLE, 0 },
    [CH_IGNEEL]    = { SKIN2, RGB(234, 70, 50), RGB(255, 90, 40), RGB(110, 34, 26), RGB(50, 24, 20), RGB(250, 204, 21), RGB(194, 65, 12),
                      HS_FLAME, EY_EVIL, MO_SNEER, OF_LEATHER, A_SCAR | A_EARRING, 0 },
    [CH_FAIRY]      = { RGB(255, 232, 226), RGB(190, 236, 220), RGB(60, 170, 140), RGB(167, 243, 208), RGB(240, 253, 250), RGB(244, 114, 182), RGB(110, 231, 183),
                      HS_WAVY, EY_NORMAL, MO_SMILE, OF_GOWN, A_ELFEARS | A_FLOWERS | A_BLUSH, 0 },
    [CH_LANG]     = { SKIN, RGB(200, 206, 216), RGB(56, 189, 248), RGB(90, 96, 104), RGB(60, 64, 72), RGB(148, 163, 184), RGB(100, 116, 139),
                      HS_FRINGE, EY_SHARP, MO_SNEER, OF_LEATHER, A_WOLFEARS | A_SCAR, 0 },
    [CH_ARTHUR]    = { SKIN2, BLACKH, BROWN_I, STEEL, RGB(120, 130, 146), RGB(185, 28, 28), RGB(74, 222, 128),
                      HS_SHORT, EY_NORMAL, MO_FLAT, OF_ARMOR, A_CAPE | A_MUSTACHE, 0 },
    [CH_RONIN]     = { SKIN, RGB(30, 26, 36), BROWN_I, RGB(60, 110, 60), RGB(110, 80, 50), RGB(22, 101, 52), RGB(103, 232, 249),
                      HS_LONG, EY_SHARP, MO_SMIRK, OF_LEATHER, A_HOOD | A_QUIVER | A_SCAR, 0 },
    [CH_FLASHY]      = { SKIN2, BLACKH, BROWN_I, RGB(234, 196, 80), RGB(180, 140, 40), RGB(250, 204, 21), RGB(253, 224, 71),
                      HS_SPIKY2, EY_SHARP, MO_GRIN, OF_ARMOR, A_CAPE | A_HEADBAND, 0 },
    [CH_ESCANOR]     = { RGB(250, 214, 190), RGB(230, 190, 110), RGB(70, 130, 200), RGB(130, 140, 156), RGB(90, 100, 116), RGB(59, 130, 246), RGB(96, 165, 250),
                      HS_FLATTOP, EY_NORMAL, MO_FLAT, OF_ARMOR, A_BEARD | A_MUSTACHE, 0 },
    [CH_YAMI]     = { RGB(214, 196, 190), RGB(40, 34, 52), RGB(200, 90, 255), RGB(59, 7, 100), RGB(24, 6, 40), RGB(190, 160, 70), RGB(88, 28, 135),
                      HS_SLICK, EY_EVIL, MO_SNEER, OF_ROBE, A_WIZHAT | A_BEARD | A_MUSTACHE | A_WRINKLE, 0 },
    [CH_KENJI]    = { SKIN, BLACKH, BROWN_I, RGB(30, 41, 59), RGB(203, 213, 225), RGB(220, 38, 38), RGB(248, 113, 113),
                      HS_BUN, EY_SHARP, MO_FLAT, OF_GI, A_SCAR, 0 },
    [CH_THIEN]    = { RGB(236, 204, 176), RGB(70, 64, 70), RGB(60, 110, 190), DSTEEL, RGB(30, 30, 40), RGB(250, 204, 21), RGB(56, 189, 248),
                      HS_SHORT, EY_SHARP, MO_SMILE, OF_ARMOR, A_STUBBLE | A_SCAR | A_WRINKLE | A_CAPE, 0 },
    [CH_PRINCESS] = { RGB(255, 228, 214), RGB(30, 26, 36), RGB(120, 70, 50), RGB(244, 114, 182), RGB(250, 204, 21), RGB(250, 204, 21), RGB(249, 168, 212),
                      HS_LONG, EY_NORMAL, MO_SMILE, OF_GOWN, A_TIARA | A_EARRING | A_BLUSH, 0 },
    [CH_DRAGON]   = { RGB(200, 40, 34), RGB(120, 16, 20), RGB(250, 204, 21), RGB(200, 40, 34), RGB(240, 200, 150), RGB(251, 146, 60), RGB(239, 68, 68),
                      HS_SHORT, EY_SHARP, MO_SHOUT, OF_ROBE, 0, 0 },         /* ve rieng: dragonPortrait() */
    [CH_KING]     = { RGB(240, 210, 186), RGB(220, 220, 226), BROWN_I, RGB(185, 28, 28), RGB(250, 250, 245), RGB(250, 204, 21), RGB(250, 204, 21),
                      HS_SHORT, EY_NORMAL, MO_FLAT, OF_ROBE, A_CROWN | A_BEARD | A_MUSTACHE | A_WRINKLE, 0 },
    [CH_MERLIN_DARK] = { SKIN, RGB(30, 20, 50), RGB(200, 90, 255), RGB(76, 29, 149), RGB(30, 12, 60), RGB(216, 180, 254), RGB(168, 85, 247),
                      HS_FRINGE, EY_EVIL, MO_FLAT, OF_ROBE, A_HOOD, 0 },
    [CH_LANG_MAN] = { SKIN, RGB(200, 206, 216), RGB(56, 189, 248), RGB(40, 42, 48), RGB(24, 26, 30), RGB(185, 28, 28), RGB(100, 116, 139),
                      HS_SPIKY, EY_SHARP, MO_FLAT, OF_LEATHER, A_SCAR, 0 },
};

static const Look *L_;      /* nhan vat dang ve */
#define EDGE(c) darker(c, 0.45)  /* mau vien cua 1 vung */
static int LW = 3;          /* do day vien (pixel art: day hon de vien con lai sau khi thu nho) */

/* ---------------- tung phan ---------------- */

static void card(void) {
    COLORREF top, bot;
    if (gMode == AV_SHADOW) { top = RGB(71, 85, 105); bot = RGB(51, 65, 85); }
    else if (gMode == AV_DIM) { top = RGB(120, 124, 134); bot = RGB(86, 90, 102); }
    else if (L_->eyes == EY_EVIL) { top = darker(L_->card, 0.25); bot = darker(L_->card, 0.75); }   /* phan dien: nen toi */
    else { top = lighter(L_->card, 0.55); bot = mixc(L_->card, RGB(30, 41, 59), 0.35); }
    for (int y = 0; y < AV_UH; y += 2) {        /* nen chuyen mau (khong qua M() de giu dung mau the) */
        HPEN op = (HPEN)SelectObject(g, GetStockObject(NULL_PEN));
        SetDCBrushColor(g, mixc(top, bot, (double)y / AV_UH));
        HGDIOBJ ob = SelectObject(g, GetStockObject(DC_BRUSH));
        Rectangle(g, 0, y, AV_UW + 1, y + 3);
        SelectObject(g, ob);
        SelectObject(g, op);
    }
    if (gMode != AV_DIM && gMode != AV_SHADOW)  /* quang sang mem sau dau */
        for (int k = 6; k >= 1; k--) {
            int r = 30 + k * 14;
            COLORREF gc = mixc(mixc(top, bot, 0.35), L_->eyes == EY_EVIL ? lighter(L_->card, 0.15) : RGB(255, 255, 255),
                               0.05 * (7 - k));
            ell(100 - r, 96 - r, 100 + r, 96 + r, gc, gc, 0);
        }
    if (gMode == AV_NORMAL || gMode == AV_SAD) {   /* vong tron trang tri (phan dien: vang hao quang do/tim) */
        COLORREF ring = L_->eyes == EY_EVIL ? lighter(L_->card, 0.25) : lighter(L_->card, 0.7);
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

/* Phu kien nam sau lung / sau dau: mu trum (phan sau), ao choang co cao, ong ten, chuoi kiem. */
static void behind(void) {
    unsigned a = L_->acc;
    if (a & A_SWORDBACK) {                                       /* chuoi kiem nho sau vai trai */
        seg(48, 196, 22, 132, RGB(120, 80, 44), 9);
        seg(10, 152, 52, 140, RGB(250, 204, 21), 7);
        circ(18, 120, 8, RGB(250, 204, 21));
    }
    if (a & A_QUIVER) {                                          /* ong ten sau vai phai */
        POINT q[4] = { { 140, 236 }, { 186, 160 }, { 198, 168 }, { 154, 244 } };
        poly(q, 4, RGB(120, 80, 44), RGB(70, 44, 22), LW);
        for (int k = 0; k < 3; k++) {
            seg(184 + k * 5, 162 - k * 2, 176 + k * 8, 132 - k * 4, RGB(240, 240, 240), 3);
            POINT f[3] = { { 176 + k * 8, 132 - k * 4 }, { 168 + k * 8, 122 - k * 4 }, { 184 + k * 8, 124 - k * 4 } };
            poly(f, 3, RGB(220, 38, 38), RGB(150, 20, 20), 1);
        }
    }
    if (a & A_CAPE) {                                            /* co ao choang dung sau co */
        POINT cape[] = { { 40, 196 }, { 46, 156 }, { 76, 168 }, { 124, 168 }, { 154, 156 }, { 160, 196 } };
        poly(cape, 6, L_->accent, EDGE(L_->accent), LW);
    }
    if (a & A_HOOD) {                                            /* phan sau cua mu trum */
        POINT hb[] = { { 26, 200 }, { 20, 110 }, { 34, 40 }, { 100, 6 }, { 166, 40 }, { 180, 110 }, { 174, 200 } };
        blob(hb, 7, darker(L_->cloth, 0.2), EDGE(L_->cloth), LW);
    }
}

/* Than ao: sang o vai, toi dan xuong duoi; giap kim loai co anh sang manh hon. */
static void bodyBase(const POINT *body, COLORREF c, COLORREF o) {
    int metal = L_->outfit == OF_ARMOR || L_->outfit == OF_KNIGHT;
    gradShape(body, 10, 1, lighter(c, metal ? 0.5 : 0.2), darker(c, metal ? 0.4 : 0.25), 180, 244, o, LW);
}

static void neckAndBody(void) {
    COLORREF s = L_->skin;
    POINT neck[4] = { { 84, 150 }, { 116, 150 }, { 118, 196 }, { 82, 196 } };
    poly(neck, 4, darker(s, 0.08), EDGE(s), LW);
    POINT nsh[4] = { { 84, 150 }, { 116, 150 }, { 117, 176 }, { 83, 170 } };   /* bong cam do xuong co */
    poly(nsh, 4, darker(s, 0.22), darker(s, 0.22), 0);
    COLORREF c = L_->cloth, c2 = L_->cloth2, o = EDGE(c);
    POINT body[] = { { 8, 244 }, { 8, 206 }, { 40, 186 }, { 80, 182 }, { 100, 181 }, { 100, 181 }, { 120, 182 },
                     { 160, 186 }, { 192, 206 }, { 192, 244 } };
    switch (L_->outfit) {
        case OF_SCHOOL: case OF_SHIRT: {
            bodyBase(body, c, o);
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
            bodyBase(body, c, o);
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
            bodyBase(body, c, o);
            POINT col[4] = { { 80, 182 }, { 120, 182 }, { 112, 196 }, { 88, 196 } };
            poly(col, 4, c2, EDGE(c2), 2);
            seg(100, 196, 100, 244, c2, 3);
            for (int y = 206; y < 244; y += 14) circ(106, y, 3, RGB(250, 250, 245));
            break;
        }
        case OF_AODAI: {
            bodyBase(body, c, o);
            POINT col[4] = { { 86, 168 }, { 114, 168 }, { 116, 186 }, { 84, 186 } };   /* co cao ao dai */
            poly(col, 4, c, o, LW);
            POINT flap[4] = { { 100, 186 }, { 140, 196 }, { 128, 244 }, { 100, 244 } };
            poly(flap, 4, c2, EDGE(c), 2);
            for (int k = 0; k < 3; k++) circ(126 - k * 2, 204 + k * 14, 3, RGB(250, 240, 200));
            break;
        }
        case OF_JERSEY: {
            bodyBase(body, c, o);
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
            bodyBase(body, c, o);
            POINT l[3] = { { 70, 186 }, { 100, 244 }, { 96, 186 } };
            POINT r[3] = { { 130, 186 }, { 100, 244 }, { 104, 186 } };
            poly(l, 3, c2, o, 2);
            poly(r, 3, c2, o, 2);
            break;
        }
        case OF_SAILOR: {
            bodyBase(body, c, o);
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
            bodyBase(body, c, o);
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
            bodyBase(body, c, darker(c, 0.3));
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
        case OF_ARMOR: {                                          /* giap tam: ngoc nguc, ho vai, co giap */
            bodyBase(body, c, o);
            POINT plate[] = { { 62, 196 }, { 138, 196 }, { 146, 244 }, { 54, 244 } };
            poly(plate, 4, lighter(c, 0.12), o, 2);
            seg(100, 198, 100, 244, darker(c, 0.25), 3);             /* song giua */
            seg(70, 206, 84, 240, lighter(c, 0.45), 3);              /* anh kim loai */
            POINT gor[4] = { { 78, 176 }, { 122, 176 }, { 126, 196 }, { 74, 196 } };
            poly(gor, 4, darker(c, 0.15), o, LW);
            gradEll(2, 180, 66, 226, lighter(c, 0.55), darker(c, 0.35), o, LW);   /* ho vai kim loai */
            gradEll(134, 180, 198, 226, lighter(c, 0.55), darker(c, 0.35), o, LW);
            for (int side = 0; side < 2; side++) {            /* dai vien kep + dinh tan tren ho vai */
                int x0 = side ? 140 : 8, x1 = side ? 192 : 60;
                seg(x0, 212, x1, 212, darker(c, 0.35), 3);
                seg(x0, 215, x1, 215, lighter(c, 0.6), 1);
                for (int k = 0; k < 3; k++) circ(x0 + 10 + k * 16, 220, 2, lighter(c, 0.7));
            }
            seg(10, 204, 58, 204, darker(c, 0.2), 2);
            seg(142, 204, 190, 204, darker(c, 0.2), 2);
            for (int k = 0; k < 3; k++) { circ(20 + k * 16, 194, 3, lighter(c, 0.5)); circ(148 + k * 16, 194, 3, lighter(c, 0.5)); }
            circ(100, 222, 12, L_->accent);                          /* huy hieu */
            ell(88, 210, 112, 234, L_->accent, darker(L_->accent, 0.4), 2);
            circ(100, 222, 5, darker(L_->accent, 0.35));
            break;
        }
        case OF_KNIGHT: {                                         /* hiep si: giap thep + ao khoac xanh huy hieu Ngu Tinh */
            COLORREF gold = RGB(250, 204, 21), tab = c2;
            bodyBase(body, c, o);
            POINT gor[4] = { { 76, 174 }, { 124, 174 }, { 128, 196 }, { 72, 196 } };      /* co giap */
            gradShape(gor, 4, 0, lighter(c, 0.6), darker(c, 0.2), 174, 196, o, LW);
            seg(74, 193, 126, 193, gold, 3);                                             /* vien vang co giap */
            seg(80, 184, 120, 184, darker(c, 0.25), 2);
            POINT tabard[] = { { 66, 196 }, { 134, 196 }, { 142, 244 }, { 58, 244 } };      /* ao khoac huy hieu */
            gradShape(tabard, 4, 0, lighter(tab, 0.25), darker(tab, 0.3), 196, 244, EDGE(tab), LW);
            seg(68, 200, 132, 200, gold, 4);                            /* vien vang */
            seg(66, 200, 60, 244, gold, 3);
            seg(134, 200, 140, 244, gold, 3);
            POINT star[] = { { 100, 206 }, { 105, 218 }, { 118, 218 }, { 108, 226 }, { 112, 238 }, { 100, 231 },
                             { 88, 238 }, { 92, 226 }, { 82, 218 }, { 95, 218 } };       /* sao An Ngu Tinh */
            poly(star, 10, gold, darker(gold, 0.4), 2);
            for (int side = 0; side < 2; side++) {                       /* ho vai thep vien vang, 2 lop */
                int x0 = side ? 132 : 0, x1 = side ? 200 : 68;
                gradEll(x0, 176, x1, 224, lighter(c, 0.6), darker(c, 0.3), o, LW);
                gradEll(x0 + 6, 194, x1 - 6, 234, lighter(c, 0.4), darker(c, 0.4), o, LW);
                seg(x0 + 8, 196, x1 - 8, 196, darker(gold, 0.3), 5);            /* vien vang 2 lop */
                seg(x0 + 8, 195, x1 - 8, 195, gold, 2);
                seg(x0 + 12, 214, x1 - 12, 214, darker(gold, 0.2), 3);           /* dai vien vang thu 2 */
                for (int k = 0; k < 3; k++) circ(x0 + 18 + k * 16, 222, 2, lighter(c, 0.75));   /* dinh tan */
                circ(side ? 166 : 34, 188, 4, lighter(c, 0.5));
            }
            seg(74, 210, 82, 238, lighter(c, 0.4), 2);                  /* anh kim loai tren nguc */
            break;
        }
        case OF_ROBE: {                                           /* ao choang: vat cheo, vien mau, lop trong */
            bodyBase(body, c, o);
            POINT inner[3] = { { 80, 182 }, { 120, 182 }, { 100, 230 } };
            poly(inner, 3, c2, EDGE(c2), 2);
            POINT l[4] = { { 70, 184 }, { 84, 182 }, { 106, 244 }, { 92, 244 } };
            POINT r[4] = { { 130, 184 }, { 116, 182 }, { 94, 244 }, { 108, 244 } };
            poly(r, 4, L_->accent, EDGE(L_->accent), 2);
            poly(l, 4, L_->accent, EDGE(L_->accent), 2);
            circ(40, 224, 6, lighter(L_->accent, 0.3));             /* hoa van phep thuat */
            circ(160, 224, 6, lighter(L_->accent, 0.3));
            seg(30, 214, 50, 234, L_->accent, 2);
            seg(150, 234, 170, 214, L_->accent, 2);
            break;
        }
        case OF_LEATHER: {                                        /* ao da: co chu V buoc day, dai deo cheo, mieng vai */
            bodyBase(body, c, o);
            POINT skinV[3] = { { 86, 182 }, { 114, 182 }, { 100, 212 } };
            poly(skinV, 3, darker(L_->skin, 0.1), EDGE(L_->skin), 2);
            for (int k = 0; k < 3; k++) seg(90 + k * 3, 188 + k * 8, 110 - k * 3, 192 + k * 8, c2, 2);
            seg(150, 186, 60, 244, c2, 9);                           /* dai deo cheo */
            circ(110, 220, 6, L_->accent);
            ell(6, 186, 56, 222, darker(c, 0.18), o, LW);             /* mieng vai trai */
            seg(14, 200, 48, 196, lighter(c, 0.2), 2);
            break;
        }
        case OF_TUNIC: {                                          /* ao vai nong dan: co tron, day lung that */
            bodyBase(body, c, o);
            ell(78, 172, 122, 200, darker(L_->skin, 0.08), EDGE(L_->skin), 2);
            POINT patch[4] = { { 134, 214 }, { 156, 210 }, { 158, 230 }, { 136, 232 } };   /* mieng va */
            poly(patch, 4, c2, EDGE(c2), 2);
            seg(10, 236, 190, 236, L_->accent, 5);                   /* day thung */
            seg(100, 236, 96, 244, L_->accent, 4);
            break;
        }
        case OF_APRON: {                                          /* ao so mi + tap de da cua tho ren */
            bodyBase(body, c2, EDGE(c2));
            POINT apron[] = { { 62, 196 }, { 138, 196 }, { 150, 244 }, { 50, 244 } };
            poly(apron, 4, c, o, LW);
            seg(70, 196, 84, 180, c, 6);                             /* quai deo */
            seg(130, 196, 116, 180, c, 6);
            POINT pocket[4] = { { 82, 214 }, { 118, 214 }, { 116, 236 }, { 84, 236 } };
            poly(pocket, 4, darker(c, 0.15), o, 2);
            seg(92, 214, 96, 202, RGB(120, 120, 130), 4);           /* bua nho trong tui */
            rect(86, 198, 104, 206, RGB(150, 150, 160));
            seg(30, 208, 40, 244, darker(c2, 0.2), 2);
            break;
        }
        case OF_GOWN: {
            bodyBase(body, c, o);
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

/* Da mat co khoi: nen + bong duoi chan toc + bong 1 ben ma (anh sang tu trai) + ma hong nhat, roi vien. */
static void faceShape(const POINT *p, COLORREF s, COLORREF o) {
    blob(p, 10, s, s, 0);
    SaveDC(g);
    shapePath(p, 10, 1);
    SelectClipPath(g, RGN_COPY);
    for (int k = 0; k < 3; k++)                                       /* ben phai mat toi dan (3 lop mem) */
        ell(126 + k * 8, 40, 230, 200, darker(s, 0.025 * (k + 1)), 0, 0);
    for (int k = 0; k < 3; k++)                                       /* bong toc tren tran, nhat dan xuong */
        ell(20, -10 - k * 6, 180, 70 - k * 6, darker(s, 0.04 * (k + 1)), 0, 0);
    ell(76, 158, 124, 186, darker(s, 0.05), 0, 0);                   /* duoi cam */
    if (L_->eyes != EY_EVIL) {
        ell(60, 128, 80, 138, mixc(s, RGB(244, 120, 130), 0.12), 0, 0);   /* ma hong rat nhat */
        ell(120, 128, 140, 138, mixc(s, RGB(244, 120, 130), 0.1), 0, 0);
    }
    RestoreDC(g, -1);
    shapePath(p, 10, 1);
    endShape(o, o, LW, 0);
}

static void face(void) {
    COLORREF s = L_->skin, o = EDGE(s);
    int wide = L_->hairStyle == HS_FLATTOP;          /* Ivan: mat vuong, ham rong */
    if (L_->acc & A_ELFEARS) {                       /* tai nhon (tien) */
        POINT el[3] = { { 52, 100 }, { 12, 66 }, { 50, 130 } };
        POINT er[3] = { { 148, 100 }, { 188, 66 }, { 150, 130 } };
        poly(el, 3, s, o, LW);
        poly(er, 3, s, o, LW);
        seg(44, 104, 24, 80, darker(s, 0.12), 3);
        seg(156, 104, 176, 80, darker(s, 0.12), 3);
    } else {
        ell(36, 98, 56, 130, s, o, LW);              /* tai */
        ell(144, 98, 164, 130, s, o, LW);
        ell(41, 106, 51, 122, darker(s, 0.12), darker(s, 0.12), 0);
        ell(149, 106, 159, 122, darker(s, 0.12), darker(s, 0.12), 0);
    }
    if (wide) {
        POINT p[] = { { 44, 96 }, { 44, 36 }, { 156, 36 }, { 156, 96 }, { 158, 150 }, { 132, 172 }, { 100, 172 },
                      { 68, 172 }, { 42, 150 }, { 44, 96 } };
        faceShape(p, s, o);
    } else {
        POINT p[] = { { 46, 98 }, { 46, 36 }, { 154, 36 }, { 154, 98 }, { 154, 136 }, { 128, 166 }, { 100, 168 },
                      { 72, 166 }, { 46, 136 }, { 46, 98 } };
        faceShape(p, s, o);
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

static void oneEyeRaw(int cx, int cy, int kind);

/* Ve 1 mat thu nho (EYE_K) quanh tam - mat vua phai, khong qua to kieu chibi. */
#define EYE_K 0.78
static void oneEye(int cx, int cy, int kind) {
    SaveDC(g);
    XFORM x = { (FLOAT)EYE_K, 0, 0, (FLOAT)EYE_K, (FLOAT)(cx * (1 - EYE_K)), (FLOAT)(cy * (1 - EYE_K)) };
    ModifyWorldTransform(g, &x, MWT_LEFTMULTIPLY);
    oneEyeRaw(cx, cy, kind);
    RestoreDC(g, -1);
}

static void oneEyeRaw(int cx, int cy, int kind) {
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
        case EY_EVIL: {                                          /* hep, xech len o duoi mat, iris phat sang, dong tu doc */
            int d = cx < 100 ? 1 : -1;                           /* phia trong (gan mui) */
            ell(cx - 18, cy - 12, cx + 18, cy + 12, darker(L_->skin, 0.3), darker(L_->skin, 0.3), 0);   /* quang tham */
            POINT w[4] = { { cx - 15 * d, cy - 6 }, { cx, cy - 8 }, { cx + 14 * d, cy + 2 }, { cx, cy + 6 } };
            poly(w, 4, RGB(250, 236, 220), dk, 2);
            ell(cx - 7, cy - 8, cx + 7, cy + 6, lighter(iris, 0.2), darker(iris, 0.4), 2);
            circ(cx, cy - 1, 3, lighter(iris, 0.6));
            ell(cx - 2, cy - 7, cx + 2, cy + 5, RGB(10, 4, 8), RGB(10, 4, 8), 0);
            seg(cx - 16 * d, cy - 8, cx + 15 * d, cy + 0, dk, 5);   /* mi tren nang, xech */
            return;
        }
        case EY_SHARP: {
            POINT w[] = { { cx - 14, cy + 2 }, { cx - 8, cy - 9 }, { cx + 10, cy - 10 }, { cx + 14, cy - 2 },
                          { cx + 10, cy + 8 }, { cx - 8, cy + 9 }, { cx - 14, cy + 2 } };
            blob(w, 7, RGB(255, 255, 255), dk, 2);
            ell(cx - 7, cy - 9, cx + 7, cy + 8, darker(iris, 0.15), darker(iris, 0.5), 2);
            ell(cx - 5, cy, cx + 5, cy + 7, lighter(iris, 0.35), lighter(iris, 0.35), 0);   /* iris sang phia duoi */
            ell(cx - 3, cy - 4, cx + 3, cy + 3, dk, dk, 0);
            circ(cx + 3, cy - 4, 2, RGB(255, 255, 255));
            circ(cx - 3, cy + 4, 1, RGB(255, 255, 255));
            seg(cx - 15, cy - 6, cx + 14, cy - 11, dk, 5);    /* mi tren (hoi ha xuong) */
            seg(cx - 9, cy + 10, cx + 9, cy + 9, darker(L_->skin, 0.35), 2);   /* mi duoi */
            POINT cr[] = { { cx - 12, cy - 14 }, { cx - 4, cy - 18 }, { cx + 6, cy - 19 }, { cx + 13, cy - 16 } };
            curve(cr, 4, darker(L_->skin, 0.22), 2);         /* nep mi */
            return;
        }
        default: {
            ell(cx - 12, cy - 15, cx + 12, cy + 14, RGB(255, 255, 255), dk, 2);
            ell(cx - 9, cy - 11, cx + 9, cy + 13, iris, darker(iris, 0.45), 2);
            ell(cx - 7, cy + 1, cx + 7, cy + 12, lighter(iris, 0.35), lighter(iris, 0.35), 0);   /* iris sang phia duoi */
            ell(cx - 9, cy - 11, cx + 9, cy - 2, darker(iris, 0.3), darker(iris, 0.3), 0);   /* bong mi */
            ell(cx - 4, cy - 3, cx + 4, cy + 6, dk, dk, 0);
            circ(cx + 4, cy - 4, 4, RGB(255, 255, 255));
            circ(cx - 4, cy + 7, 2, RGB(255, 255, 255));
            seg(cx - 8, cy + 16, cx + 8, cy + 15, darker(L_->skin, 0.3), 2);   /* mi duoi */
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
    if (k == EY_EVIL) {                                  /* long may xech manh, day */
        POINT l[4] = { { 54, 84 }, { 92, 100 }, { 90, 106 }, { 56, 92 } };
        POINT r[4] = { { 146, 84 }, { 108, 100 }, { 110, 106 }, { 144, 92 } };
        poly(l, 4, bc, bc, 0);
        poly(r, 4, bc, bc, 0);
    } else if (k == EY_SHARP) {                          /* long may thang, hoi nhuong -> quyet doan */
        seg(60, 92, 90, 96, bc, 5);
        seg(140, 92, 110, 96, bc, 5);
    } else if (k == EY_ANGRY) {
        seg(60, 86, 88, 96, bc, 6);
        seg(140, 86, 112, 96, bc, 6);
    } else if (L_->hairStyle == HS_OLD) {               /* long may bac ram */
        POINT l[] = { { 58, 98 }, { 64, 86 }, { 82, 86 }, { 90, 94 } };
        POINT r[] = { { 142, 98 }, { 136, 86 }, { 118, 86 }, { 110, 94 } };
        curve(l, 4, bc, bw);
        curve(r, 4, bc, bw);
    } else if (gMode == AV_SAD && k != EY_ONE) {         /* buon: dau long may phia trong nhuong len */
        seg(60, 94, 88, 84, bc, bw);
        seg(140, 94, 112, 84, bc, bw);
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
    if (gMode == AV_SAD) {                                       /* buon: mieng meu xuong + giot nuoc mat */
        POINT p[] = { { 88, 156 }, { 94, 149 }, { 106, 149 }, { 112, 156 } };
        curve(p, 4, dk, 3);
        POINT tear[] = { { 70, 126 }, { 74, 134 }, { 72, 140 }, { 68, 140 }, { 66, 134 } };
        poly(tear, 5, RGB(160, 214, 250), RGB(90, 150, 210), 1);
        circ(69, 134, 1, RGB(255, 255, 255));
        return;
    }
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
        case MO_SNEER: {                                         /* nhech 1 ben, lo rang nanh */
            POINT p[] = { { 86, 150 }, { 96, 152 }, { 108, 150 }, { 118, 142 } };
            curve(p, 4, dk, 3);
            POINT f[3] = { { 106, 150 }, { 112, 148 }, { 110, 158 } };
            poly(f, 3, RGB(255, 255, 250), RGB(150, 140, 140), 1);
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
        COLORREF bc = L_->hairStyle == HS_OLD ? RGB(245, 245, 245) : lighter(L_->hair, 0.12);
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
/* Mang toc: gradient sang tren - toi duoi, vien toi. kind 0 = da giac, 1 = Bezier. */
static void hairShape(const POINT *p, int n, int kind) {
    int y0, y1;
    bboxY(p, n, &y0, &y1);
    gradShape(p, n, kind, lighter(L_->hair, 0.16), darker(L_->hair, 0.25), y0, y1, EDGE(L_->hair), LW);
}

static void hairFront(void) {
    COLORREF h = L_->hair, o = EDGE(h), hl = lighter(h, 0.35);
    switch (L_->hairStyle) {
        case HS_SPIKY: case HS_SPIKY2: {
            POINT p[] = { { 40, 104 }, { 30, 62 }, { 34, 50 }, { 24, 34 }, { 54, 40 }, { 50, 20 }, { 76, 30 }, { 80, 6 },
                          { 100, 26 }, { 120, 4 }, { 126, 30 }, { 152, 18 }, { 148, 42 }, { 176, 36 }, { 166, 60 },
                          { 172, 100 }, { 158, 104 }, { 150, 80 }, { 140, 92 }, { 128, 70 }, { 114, 92 }, { 100, 68 },
                          { 86, 92 }, { 72, 70 }, { 62, 92 }, { 50, 78 } };
            hairShape(p, 26, 0);
            static const int tip[][2] = { { 24, 34 }, { 50, 20 }, { 80, 6 }, { 120, 4 }, { 152, 18 }, { 176, 36 } };
            for (int k = 0; k < 6; k++)                         /* duong chia tuoc toc tu dinh ra ngon */
                seg(100 + (tip[k][0] - 100) / 3, 44 + (tip[k][1] - 44) / 3, tip[k][0] + (100 - tip[k][0]) / 6,
                    tip[k][1] + (44 - tip[k][1]) / 6, darker(h, 0.45), 2);
            seg(70, 30, 96, 44, hl, 4);
            seg(110, 20, 124, 40, hl, 3);
            seg(140, 34, 150, 50, hl, 3);
            /* mai: 3 tuoc nhon roi xuong tran (nhu tranh) */
            POINT b1[] = { { 62, 56 }, { 84, 56 }, { 78, 94 } };
            POINT b2[] = { { 86, 58 }, { 112, 58 }, { 98, 108 } };
            POINT b3[] = { { 112, 56 }, { 136, 58 }, { 126, 92 } };
            hairShape(b1, 3, 0); hairShape(b2, 3, 0); hairShape(b3, 3, 0);
            seg(74, 62, 78, 84, hl, 2); seg(96, 64, 99, 94, hl, 2); seg(122, 62, 124, 82, hl, 2);
            break;
        }
        case HS_MESSY: {                                         /* toc bu xu: nhieu tuoc nho tren dinh */
            POINT p[] = { { 40, 106 }, { 30, 62 }, { 40, 40 }, { 54, 34 }, { 60, 16 }, { 76, 28 }, { 90, 10 }, { 102, 26 },
                          { 118, 12 }, { 128, 28 }, { 146, 22 }, { 152, 40 }, { 168, 50 }, { 170, 70 }, { 160, 106 },
                          { 150, 86 }, { 142, 98 }, { 134, 76 }, { 122, 94 }, { 112, 72 }, { 100, 90 }, { 88, 70 },
                          { 78, 92 }, { 68, 74 }, { 58, 96 }, { 50, 84 } };
            hairShape(p, 26, 0);
            seg(64, 40, 92, 34, hl, 4);
            seg(112, 32, 134, 40, hl, 3);
            break;
        }
        case HS_SIDE: case HS_FRINGE: case HS_SLICK: case HS_PART: case HS_SHORT: case HS_NEAT: case HS_CAPHAIR: {
            /* nen chung: mu toc tron */
            POINT cap[] = { { 40, 104 }, { 34, 24 }, { 166, 24 }, { 160, 104 }, { 156, 70 }, { 130, 60 }, { 100, 60 },
                            { 70, 60 }, { 44, 70 }, { 40, 104 } };
            hairShape(cap, 10, 1);
            if (L_->hairStyle == HS_SIDE) {
                POINT f[] = { { 42, 70 }, { 70, 40 }, { 140, 40 }, { 160, 76 }, { 130, 70 }, { 100, 84 }, { 64, 100 },
                              { 56, 90 }, { 48, 84 }, { 42, 70 } };
                hairShape(f, 10, 1);
            } else if (L_->hairStyle == HS_FRINGE) {           /* mai dai che mat trai */
                POINT f[] = { { 40, 60 }, { 70, 30 }, { 150, 40 }, { 160, 80 }, { 130, 70 }, { 112, 74 }, { 100, 104 },
                              { 96, 126 }, { 70, 148 }, { 52, 140 }, { 56, 120 }, { 40, 104 }, { 40, 60 } };
                hairShape(f, 13, 1);
                seg(64, 70, 92, 110, hl, 3);
                seg(80, 60, 104, 92, hl, 3);
            } else if (L_->hairStyle == HS_SLICK) {
                POINT sw[] = { { 42, 70 }, { 70, 44 }, { 130, 40 }, { 160, 64 }, { 120, 56 }, { 80, 62 }, { 46, 84 },
                               { 44, 78 }, { 42, 74 }, { 42, 70 } };
                hairShape(sw, 10, 1);                          /* mai vuot ngang ra sau */
                seg(66, 62, 132, 52, hl, 4);
                seg(76, 72, 140, 62, hl, 3);
            } else if (L_->hairStyle == HS_PART) {
                POINT f[] = { { 44, 76 }, { 60, 50 }, { 86, 50 }, { 92, 82 }, { 110, 62 }, { 140, 56 }, { 160, 80 },
                              { 130, 74 }, { 100, 80 }, { 70, 84 }, { 56, 92 }, { 50, 88 }, { 44, 76 } };
                hairShape(f, 13, 1);
                seg(88, 46, 90, 62, darker(h, 0.3), 2);
            } else {                                             /* toc ngan / gon */
                POINT f[] = { { 42, 72 }, { 58, 58 }, { 142, 58 }, { 158, 72 }, { 160, 96 }, { 150, 82 }, { 140, 94 },
                              { 130, 78 }, { 116, 92 }, { 106, 76 }, { 94, 90 }, { 84, 76 }, { 72, 90 }, { 60, 78 },
                              { 48, 92 }, { 40, 100 } };
                hairShape(f, 16, 0);
                seg(66, 56, 92, 50, hl, 4);
            }
            break;
        }
        case HS_LONG: {
            POINT bang[] = { { 44, 100 }, { 38, 26 }, { 162, 26 }, { 156, 100 }, { 150, 92 }, { 120, 88 }, { 100, 90 },
                             { 80, 88 }, { 50, 92 }, { 44, 100 } };
            hairShape(bang, 10, 1);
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
            hairShape(top, 10, 1);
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
            hairShape(p, 25, 0);
            POINT q[] = { { 60, 60 }, { 70, 20 }, { 90, 50 }, { 104, 14 }, { 116, 48 }, { 140, 18 }, { 140, 60 } };
            poly(q, 7, RGB(253, 186, 116), RGB(253, 186, 116), 0);   /* loi lua sang */
            break;
        }
        case HS_FLATTOP: {
            POINT p[] = { { 42, 92 }, { 42, 34 }, { 158, 34 }, { 158, 92 }, { 150, 72 }, { 50, 72 } };
            hairShape(p, 6, 0);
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
            hairShape(bang, 10, 1);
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
    if (a & A_HOOD) {                                            /* vanh mu trum om lay mat */
        COLORREF hc = L_->cloth;
        POINT h[] = { { 30, 160 }, { 26, 90 }, { 40, 40 }, { 100, 12 }, { 160, 40 }, { 174, 90 }, { 170, 160 },
                      { 152, 150 }, { 152, 90 }, { 140, 58 }, { 100, 40 }, { 60, 58 }, { 48, 90 }, { 48, 150 } };
        poly(h, 14, hc, EDGE(hc), LW);
        POINT fold[] = { { 60, 56 }, { 100, 34 }, { 140, 56 } };
        curve(fold, 3, lighter(hc, 0.25), 3);
    }
    if (a & A_WOLFEARS) {                                        /* tai soi tren dinh dau */
        POINT el[3] = { { 42, 60 }, { 46, 2 }, { 86, 36 } };
        POINT er[3] = { { 158, 60 }, { 154, 2 }, { 114, 36 } };
        poly(el, 3, L_->hair, EDGE(L_->hair), LW);
        poly(er, 3, L_->hair, EDGE(L_->hair), LW);
        POINT il[3] = { { 52, 48 }, { 52, 18 }, { 74, 38 } };
        POINT ir[3] = { { 148, 48 }, { 148, 18 }, { 126, 38 } };
        poly(il, 3, RGB(244, 180, 190), RGB(244, 180, 190), 0);
        poly(ir, 3, RGB(244, 180, 190), RGB(244, 180, 190), 0);
    }
    if (a & A_FLOWERS) {                                         /* vong hoa */
        static const COLORREF fc[3] = { RGB(244, 114, 182), RGB(250, 250, 250), RGB(250, 204, 21) };
        for (int k = 0; k < 7; k++) {
            int x = 50 + k * 17, y = 44 - (k == 3 ? 6 : (k == 2 || k == 4 ? 4 : 0));
            circ(x, y, 9, fc[k % 3]);
            circ(x, y, 4, RGB(250, 204, 21));
        }
    }
    if (a & A_TIARA) {                                           /* vuong mien nho */
        POINT t[] = { { 62, 50 }, { 70, 34 }, { 84, 44 }, { 100, 20 }, { 116, 44 }, { 130, 34 }, { 138, 50 } };
        poly(t, 7, RGB(250, 204, 21), RGB(161, 98, 7), LW);
        circ(100, 38, 6, RGB(56, 189, 248));
        circ(76, 44, 3, RGB(244, 114, 182));
        circ(124, 44, 3, RGB(244, 114, 182));
    }
    if (a & A_WIZHAT) {                                          /* mu phap su nhon, hoi gay */
        COLORREF hc = L_->cloth;
        POINT cone[] = { { 50, 64 }, { 96, 4 }, { 128, -2 }, { 112, 14 }, { 150, 64 } };
        poly(cone, 5, hc, EDGE(hc), LW);
        ell(16, 52, 184, 80, darker(hc, 0.15), EDGE(hc), LW);
        seg(56, 60, 146, 60, L_->accent, 6);
        POINT star[] = { { 100, 26 }, { 104, 36 }, { 114, 36 }, { 106, 42 }, { 110, 52 }, { 100, 46 }, { 90, 52 },
                         { 94, 42 }, { 86, 36 }, { 96, 36 } };
        poly(star, 10, L_->accent, darker(L_->accent, 0.3), 1);
    }
    if (a & A_CIRCLET) {                                         /* vong bac + ngoc xanh tren tran */
        POINT band[] = { { 48, 66 }, { 100, 56 }, { 152, 66 }, { 152, 74 }, { 100, 64 }, { 48, 74 } };
        poly(band, 6, RGB(214, 222, 234), RGB(120, 130, 150), 2);
        POINT shield[6] = { { 86, 50 }, { 114, 50 }, { 116, 62 }, { 100, 80 }, { 84, 62 }, { 86, 50 } };
        gradShape(shield, 6, 0, RGB(236, 240, 248), RGB(140, 150, 170), 50, 80, RGB(90, 100, 120), 2);   /* khung khien bac */
        POINT gem[4] = { { 100, 54 }, { 108, 62 }, { 100, 74 }, { 92, 62 } };
        gradShape(gem, 4, 0, RGB(150, 210, 255), RGB(30, 80, 200), 54, 74, RGB(20, 50, 140), 2);
        circ(97, 59, 2, RGB(240, 250, 255));
        seg(60, 64, 78, 60, RGB(250, 252, 255), 2);                  /* anh kim loai tren vong */
        seg(122, 60, 140, 64, RGB(250, 252, 255), 2);
    }
    if (a & A_SCAR) {                                            /* seo cheo qua mat trai */
        seg(64, 84, 84, 128, RGB(170, 70, 70), 3);
        for (int k = 0; k < 3; k++) seg(66 + k * 7, 98 + k * 10, 76 + k * 7, 94 + k * 10, RGB(170, 70, 70), 2);
    }
    if (a & A_HELMET) {                                          /* mu giap kin mat, khe mat do ruc */
        COLORREF hc = L_->cloth;
        POINT hm[] = { { 34, 172 }, { 30, 70 }, { 38, 42 }, { 56, 20 }, { 78, 10 }, { 100, 6 }, { 122, 10 }, { 144, 20 },
                       { 162, 42 }, { 170, 70 }, { 166, 172 }, { 100, 186 } };
        poly(hm, 12, hc, EDGE(hc), LW);
        seg(100, 8, 100, 182, lighter(hc, 0.25), 4);             /* song mu */
        POINT slit[4] = { { 46, 96 }, { 154, 96 }, { 150, 112 }, { 50, 112 } };
        poly(slit, 4, RGB(14, 10, 16), RGB(14, 10, 16), 0);
        ell(64, 98, 88, 110, RGB(239, 68, 68), RGB(239, 68, 68), 0);   /* mat do */
        ell(112, 98, 136, 110, RGB(239, 68, 68), RGB(239, 68, 68), 0);
        for (int k = 0; k < 4; k++) seg(70 + k * 20, 128, 70 + k * 20, 160, darker(hc, 0.35), 3);   /* lo tho */
        if (a & A_HORNS) {                                       /* sung cong vut len 2 ben mu */
            POINT hl[] = { { 40, 60 }, { 14, 40 }, { 6, 6 }, { 20, 20 }, { 34, 38 }, { 52, 48 } };
            POINT hr[] = { { 160, 60 }, { 186, 40 }, { 194, 6 }, { 180, 20 }, { 166, 38 }, { 148, 48 } };
            poly(hl, 6, RGB(230, 220, 196), RGB(120, 100, 76), LW);
            poly(hr, 6, RGB(230, 220, 196), RGB(120, 100, 76), LW);
        } else {
            POINT plume[] = { { 100, 8 }, { 130, -10 }, { 170, 0 }, { 196, 30 } };
            curve(plume, 4, L_->accent, 12);                     /* chom long do */
        }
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
        COLORREF ec = (L_->hairStyle == HS_WAVY || L_->eyes == EY_EVIL) ? RGB(250, 204, 21) : RGB(244, 114, 182);   /* phan dien: khuyen vang */
        circ(46, 134, 5, ec);
        circ(154, 134, 5, ec);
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

/* Hoa Long: dau rong nghieng 3/4, ham ha, mat vang ran, khoi tu mui. */
static void dragonPortrait(void) {
    COLORREF r = L_->cloth, rd = darker(r, 0.3), belly = L_->cloth2, horn = RGB(236, 222, 190);
    POINT neck[] = { { 60, 244 }, { 80, 170 }, { 120, 124 }, { 168, 126 }, { 182, 170 }, { 176, 244 } };
    poly(neck, 6, rd, EDGE(r), LW);
    POINT bel[] = { { 104, 244 }, { 110, 180 }, { 128, 150 }, { 146, 170 }, { 140, 244 } };
    poly(bel, 5, belly, EDGE(belly), 2);
    for (int y = 166; y < 240; y += 14) seg(112, y, 140, y + 2, darker(belly, 0.25), 2);
    for (int k = 0; k < 4; k++) {                                /* gai doc gay */
        POINT sp[3] = { { 172 + k * 2, 140 + k * 26 }, { 198, 144 + k * 26 }, { 176 + k * 2, 156 + k * 26 } };
        poly(sp, 3, horn, darker(horn, 0.4), 2);
    }
    POINT hornB[] = { { 128, 52 }, { 150, 8 }, { 162, 2 }, { 146, 56 } };      /* sung sau */
    poly(hornB, 4, darker(horn, 0.15), darker(horn, 0.45), LW);
    POINT frill[] = { { 150, 92 }, { 196, 92 }, { 184, 118 }, { 196, 132 }, { 150, 128 } };   /* vay tai */
    poly(frill, 5, darker(r, 0.15), EDGE(r), LW);
    POINT jaw[] = { { 26, 128 }, { 70, 124 }, { 112, 128 }, { 156, 136 }, { 146, 160 }, { 100, 158 }, { 58, 150 }, { 30, 140 } };
    poly(jaw, 8, darker(r, 0.12), EDGE(r), LW);
    POINT mouth[] = { { 20, 110 }, { 96, 114 }, { 140, 122 }, { 112, 128 }, { 70, 124 }, { 28, 128 } };
    poly(mouth, 6, RGB(70, 10, 10), RGB(40, 6, 8), 2);
    ell(36, 114, 96, 128, RGB(251, 146, 60), RGB(251, 146, 60), 0);   /* lua trong mieng */
    for (int x = 30; x < 104; x += 12) {                         /* rang */
        POINT t1[3] = { { x, 111 }, { x + 7, 112 }, { x + 3, 122 } };
        POINT t2[3] = { { x + 4, 128 }, { x + 11, 127 }, { x + 8, 118 } };
        poly(t1, 3, RGB(250, 250, 240), RGB(160, 150, 140), 1);
        poly(t2, 3, RGB(250, 250, 240), RGB(160, 150, 140), 1);
    }
    POINT head[] = { { 162, 122 }, { 168, 72 }, { 142, 46 }, { 104, 42 }, { 70, 54 }, { 40, 72 }, { 16, 92 },
                     { 18, 110 }, { 60, 112 }, { 98, 114 }, { 132, 120 } };
    poly(head, 11, r, EDGE(r), LW);
    POINT brow[] = { { 70, 60 }, { 108, 50 }, { 128, 62 }, { 112, 70 }, { 80, 70 } };
    poly(brow, 5, rd, EDGE(r), 2);
    for (int k = 0; k < 6; k++) circ(120 + (k % 3) * 14, 84 + (k / 3) * 14, 4, lighter(r, 0.15));   /* vay ma */
    ell(84, 70, 112, 88, L_->iris, darker(L_->iris, 0.5), 2);    /* mat vang ran */
    ell(95, 70, 101, 88, RGB(20, 10, 10), RGB(20, 10, 10), 0);
    circ(104, 74, 2, RGB(255, 255, 255));
    ell(26, 88, 38, 96, RGB(60, 10, 10), RGB(60, 10, 10), 0);     /* lo mui + khoi */
    POINT sm1[] = { { 26, 88 }, { 14, 74 }, { 26, 60 }, { 12, 44 } };
    POINT sm2[] = { { 34, 86 }, { 34, 70 }, { 46, 58 }, { 40, 40 } };
    curve(sm1, 4, RGB(170, 170, 180), 5);
    curve(sm2, 4, RGB(200, 200, 210), 4);
    POINT hornF[] = { { 110, 46 }, { 118, 4 }, { 130, -2 }, { 132, 48 } };      /* sung truoc */
    poly(hornF, 4, horn, darker(horn, 0.45), LW);
    seg(118, 40, 124, 10, lighter(horn, 0.4), 3);
}

void avatarPaint(HDC dc, int who, int mode) {
    if (who < 0 || who >= CH_COUNT) who = 0;
    g = dc;
    gMode = mode;
    L_ = &LOOKS[who];
    SetGraphicsMode(g, GM_ADVANCED);
    card();
    if (who == CH_DRAGON) { dragonPortrait(); return; }
    behind();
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

/* ---------------- chan dung kieu PIXEL ART ----------------
 * Ve hinh vector chi tiet o luoi nho AVP_W x AVP_H diem (moi diem = AVP_SS x AVP_SS mau thu), moi diem lay MAU
 * XUAT HIEN NHIEU NHAT trong o (khong trung binh -> canh sac, giu net vien), ep ve bang mau han che, roi phong
 * len bang lang gieng gan nhat (khong lam min) -> diem anh vuong nhu game pixel ngay xua, hop voi sanh cho. */
#define AVP_W 60
#define AVP_H 72
#define AVP_SS 4
#define AVP_STEP 24                                   /* ep moi kenh mau ve buoc 24 -> it mau, mang mau ro */

static unsigned posterize(unsigned c) {
    unsigned r = (c >> 16) & 255, g2 = (c >> 8) & 255, b2 = c & 255;
    r = r / AVP_STEP * AVP_STEP + AVP_STEP / 2; if (r > 255) r = 255;
    g2 = g2 / AVP_STEP * AVP_STEP + AVP_STEP / 2; if (g2 > 255) g2 = 255;
    b2 = b2 / AVP_STEP * AVP_STEP + AVP_STEP / 2; if (b2 > 255) b2 = 255;
    return (r << 16) | (g2 << 8) | b2;
}

static HBITMAP renderPixel(int who, int mode) {
    int bw = AVP_W * AVP_SS, bh = AVP_H * AVP_SS;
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
    LW = 7;                                          /* vien day ~2 diem anh pixel: net vien ro kieu sprite */
    avatarPaint(mem, who, mode);
    LW = 3;
    GdiFlush();
    bi.bmiHeader.biWidth = AVP_W;
    bi.bmiHeader.biHeight = -AVP_H;
    HBITMAP hs = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &smallBits, NULL, 0);
    if (hs) {
        const unsigned *src = (const unsigned *)bigBits;
        unsigned *dst = (unsigned *)smallBits;
        for (int y = 0; y < AVP_H; y++)
            for (int x = 0; x < AVP_W; x++) {
                unsigned col[AVP_SS * AVP_SS];
                int cnt[AVP_SS * AVP_SS], n = 0, best = 0;
                for (int dy = 0; dy < AVP_SS; dy++)
                    for (int dx = 0; dx < AVP_SS; dx++) {
                        unsigned c = posterize(src[(size_t)(y * AVP_SS + dy) * bw + (x * AVP_SS + dx)] & 0xFFFFFF);
                        int k = 0;
                        while (k < n && col[k] != c) k++;
                        if (k == n) { col[n] = c; cnt[n] = 0; n++; }
                        cnt[k]++;
                    }
                for (int k = 1; k < n; k++)
                    if (cnt[k] > cnt[best] || (cnt[k] == cnt[best] && (col[k] & 0xFF) + ((col[k] >> 8) & 0xFF) + ((col[k] >> 16) & 0xFF)
                                                < (col[best] & 0xFF) + ((col[best] >> 8) & 0xFF) + ((col[best] >> 16) & 0xFF)))
                        best = k;                        /* hoa: uu tien mau toi (giu net vien) */
                dst[(size_t)y * AVP_W + x] = col[best] | 0xFF000000u;
            }
    }
    SelectObject(mem, old);
    DeleteObject(hb);
    DeleteDC(mem);
    return hs;
}

/* ---------------- chan dung tu tam anh sprite (assets/nhan-vat.png) ----------------
 * Tam anh 5 cot x 5 hang, moi o SPR_W x SPR_H diem, dung thu tu nhan vat trong story.h (CH_YOU ... CH_LANG_MAN),
 * nhan vat pixel dung toan than, chan cham day o. Doc bang GDI+ (goi dong qua gdiplus.dll). Khong co file thi
 * ve chan dung bang code nhu cu (renderPixel). */
#define SPR_FILE L"assets\\nhan-vat.png"
#define SPR_COLS 5
#define SPR_K 2                       /* tam anh da phong 2 lan + lam net (toa do thiet ke goc x SPR_K) */
#define SPR_W (215 * SPR_K)
#define SPR_H (242 * SPR_K)
static struct { unsigned *px; int w, h, tried; } spr;

typedef struct { UINT32 ver; void *cb; BOOL noThread; BOOL noCodecs; } GpStartIn;
typedef struct { UINT w, h; INT stride; INT fmt; void *scan0; UINT_PTR reserved; } GpBits;
typedef struct { INT x, y, w, h; } GpRect;

static void loadSprites(void) {
    if (spr.tried) return;
    spr.tried = 1;
    WCHAR full[MAX_PATH];
    wcscpy(full, SPR_FILE);
    if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES) {        /* thu canh file .exe */
        DWORD n = GetModuleFileNameW(NULL, full, MAX_PATH);
        while (n > 0 && full[n - 1] != L'\\' && full[n - 1] != L'/') n--;
        full[n] = 0;
        if (wcslen(full) + wcslen(SPR_FILE) + 1 > MAX_PATH) return;
        wcscat(full, SPR_FILE);
        if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES) return;
    }
    HMODULE gp = LoadLibraryW(L"gdiplus.dll");
    if (!gp) return;
    typedef int (WINAPI *FStart)(ULONG_PTR *, const GpStartIn *, void *);
    typedef void (WINAPI *FStop)(ULONG_PTR);
    typedef int (WINAPI *FLoad)(const WCHAR *, void **);
    typedef int (WINAPI *FDim)(void *, UINT *);
    typedef int (WINAPI *FLock)(void *, const GpRect *, UINT, INT, GpBits *);
    typedef int (WINAPI *FUnlock)(void *, GpBits *);
    typedef int (WINAPI *FDispose)(void *);
    FStart start = (FStart)(void *)GetProcAddress(gp, "GdiplusStartup");
    FStop stop = (FStop)(void *)GetProcAddress(gp, "GdiplusShutdown");
    FLoad load = (FLoad)(void *)GetProcAddress(gp, "GdipCreateBitmapFromFile");
    FDim getW = (FDim)(void *)GetProcAddress(gp, "GdipGetImageWidth");
    FDim getH = (FDim)(void *)GetProcAddress(gp, "GdipGetImageHeight");
    FLock lock = (FLock)(void *)GetProcAddress(gp, "GdipBitmapLockBits");
    FUnlock unlock = (FUnlock)(void *)GetProcAddress(gp, "GdipBitmapUnlockBits");
    FDispose dispose = (FDispose)(void *)GetProcAddress(gp, "GdipDisposeImage");
    ULONG_PTR token = 0;
    GpStartIn in = { 1, NULL, FALSE, FALSE };
    if (start && stop && load && getW && getH && lock && unlock && dispose && start(&token, &in, NULL) == 0) {
        void *bmp = NULL;
        UINT iw = 0, ih = 0;
        if (load(full, &bmp) == 0 && bmp && getW(bmp, &iw) == 0 && getH(bmp, &ih) == 0
            && (int)iw >= SPR_COLS * SPR_W && (int)ih >= ((CH_COUNT + SPR_COLS - 1) / SPR_COLS) * SPR_H) {
            GpRect r = { 0, 0, (INT)iw, (INT)ih };
            GpBits bits;
            if (lock(bmp, &r, 1, 0x26200A /* 32bpp ARGB */, &bits) == 0) {
                spr.px = (unsigned *)malloc((size_t)iw * ih * 4);
                if (spr.px) {
                    for (UINT y = 0; y < ih; y++)
                        memcpy(spr.px + (size_t)y * iw, (unsigned char *)bits.scan0 + (size_t)y * bits.stride, (size_t)iw * 4);
                    spr.w = (int)iw;
                    spr.h = (int)ih;
                }
                unlock(bmp, &bits);
            }
        }
        if (bmp) dispose(bmp);
        stop(token);
    }
    FreeLibrary(gp);
}

/* Lay o cua nhan vat thanh bitmap rieng theo kieu ve: thuong / buon (cong chua rom le, mieng meu) /
 * dang nghe (xam nhat) / chua mo khoa (bong toi). */
static HBITMAP spriteBitmap(int who, int mode) {
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = SPR_W;
    bi.bmiHeader.biHeight = -SPR_H;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    HBITMAP hb = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!hb) return NULL;
    unsigned *d = (unsigned *)bits;
    int sx = (who % SPR_COLS) * SPR_W, sy = (who / SPR_COLS) * SPR_H;
    unsigned bg = spr.px[(size_t)(sy + 12) * spr.w + sx + 12] & 0xFFFFFF;  /* mau nen o */
    for (int y = 0; y < SPR_H; y++)
        for (int x = 0; x < SPR_W; x++) {
            unsigned c = spr.px[(size_t)(sy + y) * spr.w + sx + x] & 0xFFFFFF;
            int r = (c >> 16) & 255, g2 = (c >> 8) & 255, b = c & 255;
            if (mode == AV_DIM) {                                         /* nhan vat dang nghe: xam nhat */
                int v = (int)(58 + (0.30 * r + 0.59 * g2 + 0.11 * b) * 150 / 255);
                c = ((unsigned)v << 16) | ((unsigned)(v + 3) << 8) | (unsigned)(v + 10 > 255 ? 255 : v + 10);
            } else if (mode == AV_SHADOW) {                               /* chua mo khoa: bong toi */
                int br = (int)((bg >> 16) & 255), bgg = (int)((bg >> 8) & 255), bb = (int)(bg & 255);
                int dist = abs(r - br) + abs(g2 - bgg) + abs(b - bb);
                c = dist > 26 ? RGB(44, 50, 68) : RGB(14, 18, 30);            /* bong lien khoi (nguong thap: toc toi van tinh) */
                c = ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF);
            }
            d[y * SPR_W + x] = c;
        }
    if (mode == AV_SAD && who == CH_PRINCESS) {                           /* bi giam: rom le, mieng meu xuong */
        /* toa do theo o goc 215 x 242; moi diem goc = SPR_K x SPR_K diem */
        #define SP_(X, Y, C) for (int j_ = 0; j_ < SPR_K; j_++) for (int i_ = 0; i_ < SPR_K; i_++) \
                                 d[((Y) * SPR_K + j_) * SPR_W + (X) * SPR_K + i_] = (C)
        unsigned skin = d[(109 * SPR_K) * SPR_W + 109 * SPR_K], tear = 0x8CD2FA, dark = 0x5A2832;
        for (int x = 100; x <= 118; x++) for (int y = 112; y <= 117; y++) { SP_(x, y, skin); }   /* xoa mieng cuoi */
        SP_(103, 117, dark); SP_(104, 116, dark); SP_(105, 115, dark);    /* mieng meu: 2 khoe xuong */
        for (int x = 106; x <= 112; x++) { SP_(x, 114, dark); }
        SP_(113, 115, dark); SP_(114, 116, dark); SP_(115, 117, dark);
        for (int y = 103; y <= 111; y++) { SP_(96, y, tear); SP_(97, y, tear); }   /* giot nuoc mat duoi mat trai */
        SP_(96, 112, 0xFFFFFF); SP_(97, 112, tear);
        #undef SP_
    }
    return hb;
}

void avatarDraw(HDC dc, int x, int y, int w, int h, int who, int mode, double scale) {
    (void)scale;
    loadSprites();
    if (spr.px && who >= 0 && who < CH_COUNT && w >= 8 && h >= 8) {   /* ve sprite tu tam anh */
        HBITMAP bmp = NULL;
        for (int i = 0; i < cacheN; i++)
            if (cache[i].who == who && cache[i].mode == mode && cache[i].pw == SPR_W) { bmp = cache[i].bmp; break; }
        if (!bmp) {
            bmp = spriteBitmap(who, mode);
            if (!bmp) return;
            int slot = cacheN < (int)(sizeof cache / sizeof cache[0]) ? cacheN++ : cacheNext++ % (int)(sizeof cache / sizeof cache[0]);
            if (cache[slot].bmp) DeleteObject(cache[slot].bmp);
            cache[slot].who = who; cache[slot].mode = mode; cache[slot].pw = SPR_W; cache[slot].ph = SPR_H; cache[slot].bmp = bmp;
        }
        HDC src = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(src, bmp);
        /* phu kin khung (lay ti le lon hon), cat bot 2 ben / phan nen tren, giu nhan vat giua va cham day */
        double k = (double)w / SPR_W > (double)h / SPR_H ? (double)w / SPR_W : (double)h / SPR_H;
        int sw = (int)(w / k + 0.5), sh = (int)(h / k + 0.5);
        if (sw > SPR_W) sw = SPR_W;
        if (sh > SPR_H) sh = SPR_H;
        SetStretchBltMode(dc, COLORONCOLOR);                             /* giu diem anh vuong */
        StretchBlt(dc, x, y, w, h, src, (SPR_W - sw) / 2, SPR_H - sh, sw, sh, SRCCOPY);
        SelectObject(src, old);
        DeleteDC(src);
        return;
    }
    if (w < 8 || h < 8) return;
    HBITMAP bmp = NULL;
    for (int i = 0; i < cacheN; i++)
        if (cache[i].who == who && cache[i].mode == mode) { bmp = cache[i].bmp; break; }
    if (!bmp) {
        bmp = renderPixel(who, mode);
        if (!bmp) return;
        int slot = cacheN < (int)(sizeof cache / sizeof cache[0]) ? cacheN++ : cacheNext++ % (int)(sizeof cache / sizeof cache[0]);
        if (cache[slot].bmp) DeleteObject(cache[slot].bmp);
        cache[slot].who = who; cache[slot].mode = mode; cache[slot].pw = AVP_W; cache[slot].ph = AVP_H; cache[slot].bmp = bmp;
    }
    HDC src = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(src, bmp);
    SetStretchBltMode(dc, COLORONCOLOR);                 /* phong to giu diem anh vuong (khong lam min) */
    StretchBlt(dc, x, y, w, h, src, 0, 0, AVP_W, AVP_H, SRCCOPY);
    SelectObject(src, old);
    DeleteDC(src);
}

void avatarFreeCache(void) {
    free(spr.px);
    memset(&spr, 0, sizeof spr);
    for (int i = 0; i < cacheN; i++) if (cache[i].bmp) DeleteObject(cache[i].bmp);
    memset(cache, 0, sizeof cache);
    cacheN = cacheNext = 0;
}
