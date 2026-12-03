/* ===================== GUI_LOBBY: sanh cho do hoa (chu de fantasy) =====================
 * Ve tren 1 khung thiet ke LW x LH (1280 x 720). Khi ve ra cua so, khung nay duoc phong
 * theo ti le s = min(rong / LW, cao / LH) va dat giua cua so (phan thua 2 ben to mau toi),
 * nen phong to hay keo gian cua so thi sanh cho van can doi va nam giua.
 *
 * Lop tinh (canh nen, logo CARO, kiem, rong, nen mo cua 2 the) ve 1 lan vao anh dem o do
 * phan giai gap LB_SS lan roi thu nho -> net, khong rang cua; chi ve lai khi doi kich thuoc.
 * Moi khung hinh (~30 lan/giay) chi ve them: tan lua bay, vien the, nut menu, chu.
 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <math.h>
#include "gui_lobby.h"
#include "lang.h"
#include "model.h"
#include "storage.h"
#include "sound.h"

#ifdef _MSC_VER
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#endif

#define LW 1280
#define LH 720
#define LB_SS 2                      /* ve lop tinh gap 2 lan roi thu nho */
#define TIMER_ID 1

/* vi tri 2 the (logic) */
#define MENU_X 296
#define CARD_Y 370
#define CARD_W 328
#define CARD_H 272
#define REC_X 656

static HWND hwnd;
static int running, chosen;
static const char *const *menuItems;
static int menuN, sel, hoverBtn = -1;
static double scale = 1.0;           /* logic -> diem anh that */
static int offX, offY;               /* goc tren-trai cua khung 1280x720 trong cua so */
static HDC dc;
static HFONT fLogo, fPanel, fItem, fItemB, fSym, fBody, fSmall, fBold, fSub;
static HBITMAP sceneBmp;             /* lop tinh da ve (kich thuoc diem anh that) */
static int sceneW, sceneH;
typedef struct { RECT r; int id; } Hit;
static Hit hits[16];
static int hitCount;

/* ================= mau + ve co ban ================= */
static COLORREF mix(COLORREF a, COLORREF b, double t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t),
               (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t),
               (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t));
}

static const WCHAR *W(const char *s) {
    static WCHAR buf[6][512];
    static int k;
    k = (k + 1) % 6;
    if (!MultiByteToWideChar(CP_UTF8, 0, s ? s : "", -1, buf[k], 512)) buf[k][0] = 0;
    return buf[k];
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
static void gradClip(double x0, double y0, double x1, double y1, COLORREF c0, COLORREF c1) {
    SaveDC(dc);
    SelectClipPath(dc, RGN_AND);
    for (double y = y0; y < y1; y += 1.5) fill(x0, y, x1 - x0, 2, mix(c0, c1, (y - y0) / (y1 - y0)));
    RestoreDC(dc, -1);
}

static void seg(double x1, double y1, double x2, double y2, COLORREF c, int lw) {
    BeginPath(dc); MoveToEx(dc, (int)x1, (int)y1, NULL); LineTo(dc, (int)x2, (int)y2); EndPath(dc);
    finish(c, c, lw, 0);
}

static void ell(double l, double t, double r, double b, COLORREF c, COLORREF line, int lw) {
    BeginPath(dc); Ellipse(dc, (int)l, (int)t, (int)r, (int)b); EndPath(dc);
    finish(c, line, lw, 1);
}

static void disc(double cx, double cy, double rad, COLORREF c) { ell(cx - rad, cy - rad, cx + rad, cy + rad, c, c, 0); }

static void rbox(double x, double y, double w, double h, int rad, COLORREF c, COLORREF line, int lw) {
    BeginPath(dc); RoundRect(dc, (int)x, (int)y, (int)(x + w), (int)(y + h), rad, rad); EndPath(dc);
    finish(c, line, lw, 1);
}

static void rboxLine(double x, double y, double w, double h, int rad, COLORREF line, int lw) {
    BeginPath(dc); RoundRect(dc, (int)x, (int)y, (int)(x + w), (int)(y + h), rad, rad); EndPath(dc);
    finish(0, line, lw, 0);
}

static int textW(const char *s, HFONT f) {
    SIZE sz;
    const WCHAR *w = W(s);
    SelectObject(dc, f);
    GetTextExtentPoint32W(dc, w, (int)wcslen(w), &sz);
    return sz.cx;
}

static void text(double x, double y, const char *s, HFONT f, COLORREF c) {
    const WCHAR *w = W(s);
    SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    SetTextAlign(dc, TA_LEFT | TA_TOP);
    TextOutW(dc, (int)x, (int)y, w, (int)wcslen(w));
}

static void textC(double cx, double y, const char *s, HFONT f, COLORREF c) { text(cx - textW(s, f) / 2.0, y, s, f, c); }

/* ================= canh nen ================= */
static unsigned rng;
static int rnd(int n) { rng = rng * 1103515245u + 12345u; return (int)((rng >> 16) % (unsigned)n); }

#define HORIZON 470
static COLORREF skyAt(double y) {               /* bau troi dem chuyen sang anh lua o chan troi */
    static const double ys[] = { 0, 220, 380, HORIZON };
    static const COLORREF cs[] = { RGB(8, 8, 28), RGB(30, 22, 70), RGB(92, 38, 86), RGB(214, 104, 70) };
    for (int i = 0; i < 3; i++)
        if (y <= ys[i + 1]) return mix(cs[i], cs[i + 1], (y - ys[i]) / (ys[i + 1] - ys[i]));
    return cs[3];
}

static void mountains(int baseY, int amp, int step, unsigned seed, COLORREF c, COLORREF snow) {
    POINT p[80];
    int n = 0;
    rng = seed;
    p[n].x = -20; p[n].y = LH; n++;
    for (int x = -20; x <= LW + 40 && n < 76; x += step) {
        p[n].x = x;
        p[n].y = baseY - amp / 3 - rnd(amp);
        n++;
    }
    p[n].x = LW + 40; p[n].y = LH; n++;
    polyF(p, n, c, c, 0);
    if (snow != (COLORREF)-1)                    /* tuyet tren cac dinh cao */
        for (int i = 1; i < n - 1; i++)
            if (p[i].y < baseY - amp * 2 / 3 && p[i - 1].y > p[i].y && p[i + 1].y > p[i].y) {
                POINT s[3] = { { p[i].x, p[i].y }, { p[i].x - step / 4, p[i].y + amp / 6 }, { p[i].x + step / 4, p[i].y + amp / 6 } };
                polyF(s, 3, snow, snow, 0);
            }
}

static void castle(void) {                       /* lau dai tren vach da ben phai */
    COLORREF k = RGB(14, 10, 26), win = RGB(255, 196, 92);
    POINT cliff[6] = { { 930, LH }, { 960, 470 }, { 1010, 430 }, { 1120, 418 }, { 1190, 450 }, { 1230, LH } };
    polyF(cliff, 6, k, k, 0);
    struct { int x, w, top; } t[] = { { 1000, 34, 300 }, { 1046, 58, 340 }, { 1112, 30, 280 }, { 1150, 26, 330 } };
    for (int i = 0; i < 4; i++) {
        fill(t[i].x, t[i].top, t[i].w, 440 - t[i].top, k);
        POINT roof[3] = { { t[i].x - 6, t[i].top }, { t[i].x + t[i].w / 2, t[i].top - 46 }, { t[i].x + t[i].w + 6, t[i].top } };
        polyF(roof, 3, k, k, 0);
        seg(t[i].x + t[i].w / 2, t[i].top - 46, t[i].x + t[i].w / 2, t[i].top - 64, k, 3);
        POINT flag[3] = { { t[i].x + t[i].w / 2, t[i].top - 64 }, { t[i].x + t[i].w / 2 + 16, t[i].top - 59 }, { t[i].x + t[i].w / 2, t[i].top - 54 } };
        polyF(flag, 3, RGB(150, 24, 24), RGB(150, 24, 24), 0);
        for (int y = t[i].top + 18; y < 420; y += 34)
            if ((y / 34 + i) % 2 == 0) { fill(t[i].x + t[i].w / 2 - 4, y, 8, 12, win); }
    }
    fill(1000, 380, 176, 60, k);                 /* tuong thanh co rang cua */
    for (int x = 1000; x < 1176; x += 16) fill(x, 370, 9, 12, k);
    fill(1080, 404, 16, 36, RGB(255, 170, 70)); /* cong sang */
}

#define MOON_X 196
#define MOON_Y 140
static void moon(void) {
    double cx = MOON_X, cy = MOON_Y, r = 64;    /* quang sang: lam sau bang diem anh (moonGlow) */
    disc(cx, cy, r, RGB(246, 238, 210));
    disc(cx - 20, cy - 14, 12, RGB(226, 216, 186));
    disc(cx + 18, cy + 18, 16, RGB(230, 220, 192));
    disc(cx + 22, cy - 22, 7, RGB(226, 216, 186));
}

static void sceneBackground(void) {
    for (int y = 0; y < LH; y += 2) fill(0, y, LW, 2, skyAt(y));
    rng = 99;
    for (int i = 0; i < 180; i++) {             /* sao */
        int x = rnd(LW), y = rnd(360), b = 120 + rnd(135);
        COLORREF c = mix(skyAt(y), RGB(b, b, 255), 0.85);
        if (rnd(9) == 0) { disc(x, y, 2.2, c); } else fill(x, y, 1.6, 1.6, c);
    }
    moon();
    for (int i = 0; i < 5; i++) {               /* may mong ngang troi */
        int cx = 120 + i * 270 + rnd(60), cy = 250 + rnd(120), w = 220 + rnd(160);
        ell(cx - w / 2, cy - 9, cx + w / 2, cy + 9, mix(skyAt(cy), RGB(255, 200, 220), 0.12), 0, 0);
    }
    mountains(470, 150, 64, 7, RGB(58, 40, 92), (COLORREF)-1);
    mountains(520, 110, 46, 21, RGB(38, 26, 66), (COLORREF)-1);
    castle();
    for (int i = 0; i < 6; i++)                 /* suong mu */
        fill(0, 520 + i * 10, LW, 10, mix(RGB(38, 26, 66), RGB(120, 80, 140), 0.18 - i * 0.025));
    mountains(600, 70, 38, 33, RGB(18, 12, 34), (COLORREF)-1);
    fill(0, 640, LW, 80, RGB(12, 9, 22));
}

/* ================= logo CARO + kiem ================= */
static int letX[4], baseY = 300;
static RECT letBox[4];                          /* hop bao tung chu (de dat kiem / rong) */

static void letterPath(int i) {
    static const WCHAR L4[4] = { L'C', L'A', L'R', L'O' };
    SelectObject(dc, fLogo);
    SetTextAlign(dc, TA_LEFT | TA_BASELINE);
    SetBkMode(dc, TRANSPARENT);
    BeginPath(dc);
    TextOutW(dc, letX[i], baseY, &L4[i], 1);
    EndPath(dc);
}

static void layoutLogo(void) {
    static const WCHAR L4[4] = { L'C', L'A', L'R', L'O' };
    SelectObject(dc, fLogo);
    int wsum = 0, ws[4], gap = 10;
    for (int i = 0; i < 4; i++) {
        SIZE sz;
        GetTextExtentPoint32W(dc, &L4[i], 1, &sz);
        ws[i] = sz.cx;
        wsum += sz.cx;
    }
    int x = LW / 2 - (wsum + 3 * gap) / 2;
    for (int i = 0; i < 4; i++) {
        letX[i] = x;
        x += ws[i] + gap;
        /* hop bao that cua net chu: lay tu path (toa do logic) */
        letterPath(i);
        int n = GetPath(dc, NULL, NULL, 0);
        RECT b = { 100000, 100000, -100000, -100000 };
        if (n > 0) {
            POINT *pt = (POINT *)HeapAlloc(GetProcessHeap(), 0, sizeof(POINT) * n);
            BYTE *ty = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (size_t)n);
            if (pt && ty && GetPath(dc, pt, ty, n) == n)
                for (int k = 0; k < n; k++) {
                    if (pt[k].x < b.left) b.left = pt[k].x;
                    if (pt[k].x > b.right) b.right = pt[k].x;
                    if (pt[k].y < b.top) b.top = pt[k].y;
                    if (pt[k].y > b.bottom) b.bottom = pt[k].y;
                }
            if (pt) HeapFree(GetProcessHeap(), 0, pt);
            if (ty) HeapFree(GetProcessHeap(), 0, ty);
        }
        AbortPath(dc);
        letBox[i] = b;
    }
}

/* 1 chu vang kim: vien den + vien do + ruot vang chuyen mau + anh sang manh. */
static void drawLetter(int i) {
    RECT b = letBox[i];
    letterPath(i); finish(0, RGB(22, 6, 8), 22, 0);
    letterPath(i); finish(0, RGB(120, 22, 18), 12, 0);
    letterPath(i); finish(0, RGB(214, 150, 52), 5, 0);
    letterPath(i);
    {
        SaveDC(dc);
        SelectClipPath(dc, RGN_AND);
        double h = b.bottom - b.top;
        for (double y = b.top - 4; y < b.bottom + 4; y += 1.5) {
            double t = (y - b.top) / h;
            COLORREF c = t < 0.42 ? mix(RGB(255, 250, 214), RGB(250, 206, 92), t / 0.42)
                                  : mix(RGB(232, 160, 44), RGB(150, 82, 18), (t - 0.42) / 0.58);
            if (t > 0.40 && t < 0.46) c = RGB(255, 236, 160);          /* duong sang ngang (kim loai) */
            fill(b.left - 4, y, b.right - b.left + 8, 2, c);
        }
        RestoreDC(dc, -1);
    }
    letterPath(i); finish(0, RGB(255, 244, 196), 2, 0);
}

static void sword(void) {
    /* kiem nam ngang hoi nghieng: chuoi ben trai chu C, mui nho ra sau chu O */
    double cy = (letBox[0].top + letBox[0].bottom) / 2.0 + 6;
    double x0 = letBox[0].left - 150, x1 = letBox[3].right + 110;
    double L = x1 - x0, ang = -4.0 * 3.14159265 / 180.0;
    XFORM rot = { (FLOAT)cos(ang), (FLOAT)sin(ang), (FLOAT)-sin(ang), (FLOAT)cos(ang), (FLOAT)x0, (FLOAT)cy };
    SaveDC(dc);
    ModifyWorldTransform(dc, &rot, MWT_LEFTMULTIPLY);
    COLORREF ol = RGB(26, 30, 40);
    /* luoi kiem: nua tren sang, nua duoi toi (canh vat), ranh giua */
    POINT blade[5] = { { 112, -15 }, { (LONG)(L - 70), -15 }, { (LONG)L, 0 }, { (LONG)(L - 70), 15 }, { 112, 15 } };
    BeginPath(dc); Polygon(dc, blade, 5); EndPath(dc);
    gradClip(100, -16, L + 2, 17, RGB(250, 252, 255), RGB(120, 132, 150));
    BeginPath(dc); Polygon(dc, blade, 5); EndPath(dc); finish(0, ol, 3, 0);
    seg(126, 0, L - 110, 0, RGB(110, 122, 142), 4);
    seg(126, -4, L - 120, -4, RGB(255, 255, 255), 2);
    /* chuoi boc da + day vang */
    POINT grip[4] = { { 22, -10 }, { 96, -10 }, { 96, 10 }, { 22, 10 } };
    polyF(grip, 4, RGB(74, 40, 20), ol, 3);
    for (int x = 28; x < 92; x += 11) seg(x, -9, x + 7, 9, RGB(214, 160, 60), 3);
    /* chan kiem cong 2 dau */
    POINT guard[] = { { 94, -58 }, { 112, -50 }, { 112, 50 }, { 94, 58 }, { 86, 40 }, { 86, -40 } };
    BeginPath(dc); Polygon(dc, guard, 6); EndPath(dc);
    gradClip(80, -60, 116, 60, RGB(255, 226, 120), RGB(160, 100, 24));
    BeginPath(dc); Polygon(dc, guard, 6); EndPath(dc); finish(0, ol, 3, 0);
    ell(84, -74, 112, -46, RGB(240, 190, 70), ol, 3);
    ell(84, 46, 112, 74, RGB(200, 140, 40), ol, 3);
    ell(88, -12, 110, 12, RGB(40, 130, 230), ol, 3);           /* ngoc xanh */
    disc(95, -4, 3.5, RGB(200, 236, 255));
    /* num kiem + ngoc do */
    ell(0, -18, 30, 18, RGB(232, 180, 60), ol, 3);
    ell(7, -9, 23, 9, RGB(200, 24, 40), RGB(110, 10, 20), 2);
    disc(13, -4, 2.5, RGB(255, 190, 200));
    RestoreDC(dc, -1);
}

/* ================= rong do =================
 * Ve trong he toa do rieng 320 x 300: chu R chiem x 40..150, chu O x 170..280, mep tren chu o y = 180.
 * Duoc phong / dat theo hop bao that cua chu R va O. */
#define DR_DARK RGB(46, 6, 8)
static void dragonShape(const POINT *p, int n, COLORREF top, COLORREF bot, int y0, int y1) {
    blobPath(p, n);
    gradClip(-60, y0, 340, y1, top, bot);
    blobPath(p, n);
    finish(0, DR_DARK, 4, 0);
}

static void dragon(void) {
    double k = (letBox[3].right - letBox[2].left) / 300.0;      /* ca con rong ~ be ngang chu "RO" */
    XFORM xf = { (FLOAT)k, 0, 0, (FLOAT)k, (FLOAT)(letBox[3].right - 288 * k), (FLOAT)(letBox[2].top - 182 * k) };
    SaveDC(dc);
    ModifyWorldTransform(dc, &xf, MWT_LEFTMULTIPLY);

    /* canh xa (mang do sam + xuong) */
    POINT wing[] = { { 132, 132 },
                     { 150, 100 }, { 165, 70 }, { 176, 50 },
                     { 176, 50 }, { 170, 30 }, { 168, 8 },
                     { 196, 34 }, { 214, 22 }, { 240, -2 },
                     { 256, 30 }, { 272, 26 }, { 296, 22 },
                     { 296, 56 }, { 306, 70 }, { 318, 90 },
                     { 290, 110 }, { 270, 128 }, { 238, 148 } };
    dragonShape(wing, 19, RGB(150, 30, 36), RGB(90, 12, 18), -2, 150);
    COLORREF bone = RGB(196, 52, 44);
    seg(140, 128, 176, 50, bone, 9);
    seg(176, 50, 168, 8, bone, 5); seg(176, 50, 240, -2, bone, 5);
    seg(176, 50, 296, 22, bone, 5); seg(176, 50, 318, 90, bone, 5);
    disc(176, 50, 7, RGB(236, 226, 200));
    /* duoi vat xuong canh phai chu O */
    POINT tail[] = { { 240, 150 }, { 300, 146 }, { 334, 200 }, { 314, 262 },
                     { 310, 270 }, { 304, 270 }, { 300, 262 },
                     { 318, 206 }, { 292, 172 }, { 244, 174 } };
    dragonShape(tail, 10, RGB(214, 46, 40), RGB(120, 14, 18), 140, 272);
    POINT spade[3] = { { 286, 258 }, { 326, 256 }, { 304, 300 } };
    polyF(spade, 3, RGB(150, 20, 24), DR_DARK, 4);
    /* than nam tren dau chu */
    POINT body[] = { { 100, 150 }, { 112, 104 }, { 176, 90 }, { 222, 102 },
                     { 258, 112 }, { 280, 142 }, { 272, 182 },
                     { 210, 184 }, { 150, 184 }, { 108, 182 },
                     { 98, 172 }, { 96, 160 }, { 100, 150 } };
    dragonShape(body, 13, RGB(236, 74, 58), RGB(140, 18, 22), 90, 184);
    /* bung vay vang */
    POINT belly[] = { { 112, 168 }, { 160, 164 }, { 220, 164 }, { 268, 170 },
                      { 266, 180 }, { 200, 184 }, { 114, 182 } };
    blob(belly, 7, RGB(246, 196, 104), RGB(170, 104, 40), 3);
    for (int x = 128; x < 262; x += 16) seg(x, 166, x - 2, 182, RGB(196, 132, 56), 2);
    /* gai lung */
    static const int sp[][2] = { { 128, 110 }, { 152, 100 }, { 178, 96 }, { 204, 98 }, { 230, 106 }, { 254, 120 } };
    for (int i = 0; i < 6; i++) {
        POINT s[3] = { { sp[i][0] - 9, sp[i][1] + 4 }, { sp[i][0] + 4, sp[i][1] - 18 }, { sp[i][0] + 10, sp[i][1] + 6 } };
        polyF(s, 3, RGB(120, 14, 18), DR_DARK, 3);
    }
    /* chan sau bam chu O */
    ell(214, 132, 270, 186, RGB(196, 36, 34), DR_DARK, 4);
    for (int i = 0; i < 3; i++) {
        POINT cl[3] = { { 226 + i * 14, 180 }, { 236 + i * 14, 180 }, { 229 + i * 14, 198 } };
        polyF(cl, 3, RGB(246, 238, 214), RGB(90, 70, 50), 2);
    }
    /* co cong len, dau nhin sang trai */
    POINT neck[] = { { 96, 160 }, { 74, 128 }, { 58, 100 }, { 60, 74 },
                     { 80, 62 }, { 92, 64 }, { 94, 72 },
                     { 94, 100 }, { 116, 124 }, { 140, 136 } };
    dragonShape(neck, 10, RGB(236, 74, 58), RGB(150, 20, 24), 60, 160);
    for (int i = 0; i < 4; i++) {                /* gai co */
        double t = i / 4.0;
        int x = (int)(70 + t * 30), y = (int)(78 + t * 60);
        POINT s[3] = { { x - 6, y }, { x - 18, y - 6 }, { x - 4, y - 10 } };
        polyF(s, 3, RGB(120, 14, 18), DR_DARK, 2);
    }
    /* sung (sau dau) */
    POINT horn1[] = { { 78, 50 }, { 96, 30 }, { 112, 18 }, { 132, 4 }, { 116, 26 }, { 104, 40 }, { 92, 58 } };
    blob(horn1, 7, RGB(240, 230, 204), RGB(96, 80, 56), 3);
    POINT horn2[] = { { 68, 46 }, { 78, 30 }, { 88, 20 }, { 104, 10 }, { 94, 28 }, { 86, 38 }, { 80, 52 } };
    blob(horn2, 7, RGB(214, 202, 172), RGB(96, 80, 56), 3);
    /* ham duoi (mo) */
    POINT jaw[] = { { 78, 80 }, { 54, 84 }, { 26, 86 }, { 8, 84 }, { 10, 92 }, { 30, 98 }, { 56, 94 }, { 72, 92 }, { 80, 88 }, { 80, 84 } };
    polyF(jaw, 10, RGB(176, 30, 30), DR_DARK, 4);
    POINT mouth[4] = { { 66, 74 }, { 8, 70 }, { 10, 84 }, { 66, 82 } };
    polyF(mouth, 4, RGB(70, 8, 10), RGB(70, 8, 10), 0);
    for (int x = 16; x < 60; x += 10) {          /* rang */
        POINT t1[3] = { { x, 71 }, { x + 6, 71 }, { x + 3, 79 } };
        polyF(t1, 3, RGB(250, 246, 232), RGB(120, 100, 80), 1);
        POINT t2[3] = { { x + 3, 85 }, { x + 9, 85 }, { x + 6, 78 } };
        polyF(t2, 3, RGB(250, 246, 232), RGB(120, 100, 80), 1);
    }
    /* so tren + mom */
    POINT head[] = { { 96, 66 }, { 92, 46 }, { 74, 36 }, { 52, 40 },
                     { 34, 44 }, { 14, 52 }, { 2, 62 },
                     { 0, 68 }, { 4, 72 }, { 10, 72 },
                     { 40, 74 }, { 70, 76 }, { 96, 66 } };
    dragonShape(head, 13, RGB(244, 86, 66), RGB(170, 26, 28), 36, 76);
    seg(46, 44, 74, 42, RGB(110, 10, 16), 5);    /* go may (du) */
    ell(52, 46, 72, 58, RGB(255, 220, 70), RGB(110, 40, 10), 2);   /* mat vang ruc */
    ell(60, 47, 65, 57, RGB(20, 8, 8), RGB(20, 8, 8), 0);          /* con nguoi dang khe */
    disc(66, 49, 1.8, RGB(255, 255, 240));
    disc(14, 58, 3, RGB(70, 8, 10));             /* lo mui */
    /* chan truoc bam chu R */
    POINT arm[4] = { { 112, 150 }, { 142, 152 }, { 136, 184 }, { 110, 184 } };
    polyF(arm, 4, RGB(206, 44, 40), DR_DARK, 4);
    for (int i = 0; i < 3; i++) {
        POINT cl[3] = { { 108 + i * 10, 182 }, { 116 + i * 10, 182 }, { 110 + i * 10, 198 } };
        polyF(cl, 3, RGB(246, 238, 214), RGB(90, 70, 50), 2);
    }
    /* lua phun ra phia truoc */
    POINT fire[] = { { 4, 76 }, { -20, 64 }, { -40, 70 }, { -64, 60 },
                     { -50, 76 }, { -60, 88 }, { -36, 86 },
                     { -18, 92 }, { -6, 86 }, { 4, 82 } };
    dragonShape(fire, 10, RGB(255, 210, 80), RGB(255, 96, 30), 56, 94);
    POINT core[] = { { 2, 78 }, { -14, 72 }, { -28, 76 }, { -40, 74 }, { -26, 82 }, { -12, 84 }, { 2, 80 } };
    blob(core, 7, RGB(255, 246, 190), RGB(255, 246, 190), 0);
    RestoreDC(dc, -1);
}

static void logo(void) {
    layoutLogo();
    for (int i = 0; i < 4; i++) drawLetter(i);
    sword();
    drawLetter(1);                               /* kiem luon ra sau chu A ... */
    drawLetter(3);                               /* ... va chu O -> trong nhu dam xuyen */
    dragon();
}

/* ================= lop tinh (dem) ================= */
static void blendRect(unsigned char *px, int pw, int ph, double x, double y, double w, double h, double rad,
                      COLORREF c, double a) {
    int X0 = (int)(x * scale), Y0 = (int)(y * scale), X1 = (int)((x + w) * scale), Y1 = (int)((y + h) * scale);
    double R = rad * scale;
    for (int yy = Y0; yy < Y1; yy++) {
        if (yy < 0 || yy >= ph) continue;
        for (int xx = X0; xx < X1; xx++) {
            if (xx < 0 || xx >= pw) continue;
            double dx = xx < X0 + R ? X0 + R - xx : (xx > X1 - R ? xx - (X1 - R) : 0);
            double dy = yy < Y0 + R ? Y0 + R - yy : (yy > Y1 - R ? yy - (Y1 - R) : 0);
            if (dx * dx + dy * dy > R * R) continue;
            unsigned char *q = px + ((size_t)yy * pw + xx) * 4;
            q[0] = (unsigned char)(q[0] * (1 - a) + GetBValue(c) * a);
            q[1] = (unsigned char)(q[1] * (1 - a) + GetGValue(c) * a);
            q[2] = (unsigned char)(q[2] * (1 - a) + GetRValue(c) * a);
        }
    }
}

static void buildScene(int pw, int ph) {
    if (sceneBmp) { DeleteObject(sceneBmp); sceneBmp = NULL; }
    int bw = pw * LB_SS, bh = ph * LB_SS;
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = bw;
    bi.bmiHeader.biHeight = -bh;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *big = NULL, *out = NULL;
    HDC mem = CreateCompatibleDC(NULL);
    HBITMAP hb = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &big, NULL, 0);
    if (!hb) { DeleteDC(mem); return; }
    HGDIOBJ old = SelectObject(mem, hb);
    SetGraphicsMode(mem, GM_ADVANCED);
    XFORM xf = { (FLOAT)(scale * LB_SS), 0, 0, (FLOAT)(scale * LB_SS), 0, 0 };
    SetWorldTransform(mem, &xf);
    HDC keep = dc;
    dc = mem;
    sceneBackground();
    logo();
    dc = keep;
    GdiFlush();
    bi.bmiHeader.biWidth = pw;
    bi.bmiHeader.biHeight = -ph;
    sceneBmp = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &out, NULL, 0);
    if (sceneBmp) {
        const unsigned char *s = (const unsigned char *)big;
        unsigned char *d = (unsigned char *)out;
        for (int y = 0; y < ph; y++)
            for (int x = 0; x < pw; x++) {
                int sum[3] = { 0, 0, 0 };
                for (int dy = 0; dy < LB_SS; dy++) {
                    const unsigned char *p = s + ((size_t)(y * LB_SS + dy) * bw + (size_t)x * LB_SS) * 4;
                    for (int dx = 0; dx < LB_SS; dx++, p += 4) { sum[0] += p[0]; sum[1] += p[1]; sum[2] += p[2]; }
                }
                /* lam toi 4 goc (vignette) + quang sang mem quanh trang */
                double nx = (x - pw / 2.0) / (pw / 2.0), ny = (y - ph / 2.0) / (ph / 2.0);
                double v = 1.0 - 0.45 * (nx * nx * 0.6 + ny * ny * 0.9);
                if (v < 0.35) v = 0.35;
                double mx = x / scale - MOON_X, my = y / scale - MOON_Y, md = sqrt(mx * mx + my * my), glow = 0;
                if (md > 60 && md < 260) { glow = 1 - (md - 60) / 200.0; glow = glow * glow * 70; }
                unsigned char *q = d + ((size_t)y * pw + x) * 4;
                double ch[3];
                for (int k = 0; k < 3; k++) ch[k] = sum[k] / (double)(LB_SS * LB_SS) * v;
                ch[0] += glow * 0.80; ch[1] += glow * 0.92; ch[2] += glow;           /* B G R: anh trang vang nhat */
                for (int k = 0; k < 3; k++) q[k] = (unsigned char)(ch[k] > 255 ? 255 : ch[k]);
                q[3] = 255;
            }
        /* nen mo cua 2 the (trong suot ~ 78%) */
        blendRect(d, pw, ph, MENU_X, CARD_Y, CARD_W, CARD_H, 18, RGB(10, 8, 20), 0.80);
        blendRect(d, pw, ph, REC_X, CARD_Y, CARD_W, CARD_H, 18, RGB(10, 8, 20), 0.80);
        blendRect(d, pw, ph, 340, 660, 600, 50, 24, RGB(6, 5, 14), 0.55);
    }
    SelectObject(mem, old);
    DeleteObject(hb);
    DeleteDC(mem);
    sceneW = pw;
    sceneH = ph;
}

/* ================= phan ve moi khung hinh ================= */
#define N_EMBER 34
static struct { double x, y, vy, ph; int alive; } ember[N_EMBER];

static void tickEmbers(void) {
    static unsigned er = 5;
    for (int i = 0; i < N_EMBER; i++) {
        if (!ember[i].alive) {
            er = er * 1103515245u + 12345u;
            ember[i].x = (er >> 8) % LW;
            ember[i].y = LH + (er >> 20) % 200;
            ember[i].vy = 0.6 + ((er >> 4) % 100) / 70.0;
            ember[i].ph = (er % 628) / 100.0;
            ember[i].alive = 1;
        }
        ember[i].y -= ember[i].vy;
        ember[i].ph += 0.06;
        if (ember[i].y < 200) ember[i].alive = 0;
    }
}

static void drawEmbers(void) {
    for (int i = 0; i < N_EMBER; i++) {
        double x = ember[i].x + sin(ember[i].ph) * 6, y = ember[i].y;
        int inCard = (y > CARD_Y && y < CARD_Y + CARD_H && ((x > MENU_X && x < MENU_X + CARD_W) || (x > REC_X && x < REC_X + CARD_W)));
        if (inCard || y > 660) continue;
        double fade = (y - 200) / (LH - 200.0);
        COLORREF c = mix(RGB(255, 220, 120), RGB(255, 90, 30), 1 - fade);
        disc(x, y, 1.6 + fade * 1.6, mix(skyAt(y), c, 0.55 + 0.45 * fade));
    }
}

static void addHit(double x, double y, double w, double h, int id) {
    if (hitCount < 16) {
        RECT r = { (LONG)x, (LONG)y, (LONG)(x + w), (LONG)(y + h) };
        hits[hitCount].r = r;
        hits[hitCount].id = id;
        hitCount++;
    }
}

static void cardFrame(double x, const char *title, COLORREF accent) {
    rboxLine(x, CARD_Y, CARD_W, CARD_H, 36, mix(accent, RGB(0, 0, 0), 0.35), 3);
    rboxLine(x + 6, CARD_Y + 6, CARD_W - 12, CARD_H - 12, 28, mix(accent, RGB(0, 0, 0), 0.65), 1);
    int tw = textW(title, fPanel) + 40;
    double tx = x + (CARD_W - tw) / 2.0;
    rbox(tx, CARD_Y - 18, tw, 36, 36, RGB(26, 16, 30), accent, 2);
    textC(x + CARD_W / 2.0, CARD_Y - 15, title, fPanel, mix(accent, RGB(255, 255, 255), 0.35));
    for (int s = -1; s <= 1; s += 2) {            /* hoa van kim cuong 2 ben tieu de */
        double cx = s < 0 ? tx - 14 : tx + tw + 14;
        POINT d[4] = { { (LONG)cx, CARD_Y - 6 }, { (LONG)(cx + 6), CARD_Y }, { (LONG)cx, CARD_Y + 6 }, { (LONG)(cx - 6), CARD_Y } };
        polyF(d, 4, accent, accent, 0);
    }
}

static void drawMenu(void) {
    static const WCHAR *icons[] = { L"\x2694", L"\x2B73", L"\x2630", L"\x2699", L"\x2715" };   /* kiem, tai, sach, banh rang, thoat */
    COLORREF gold = RGB(232, 182, 72);
    cardFrame(MENU_X, tr(S_LOBBY_TITLE), gold);
    for (int i = 0; i < menuN; i++) {
        double x = MENU_X + 24, y = CARD_Y + 34 + i * 45, w = CARD_W - 48, h = 38;
        int on = i == sel;
        if (on) {
            BeginPath(dc); RoundRect(dc, (int)x, (int)y, (int)(x + w), (int)(y + h), 14, 14); EndPath(dc);
            gradClip(x, y, x + w, y + h, RGB(255, 222, 130), RGB(196, 122, 30));
            rboxLine(x, y, w, h, 14, RGB(255, 240, 190), 2);
            POINT ar[3] = { { (LONG)(x - 14), (LONG)(y + 12) }, { (LONG)(x - 2), (LONG)(y + h / 2) }, { (LONG)(x - 14), (LONG)(y + h - 12) } };
            polyF(ar, 3, gold, gold, 0);
        } else if (i == hoverBtn) {
            rbox(x, y, w, h, 14, RGB(48, 32, 44), RGB(120, 84, 50), 1);
        } else {
            rboxLine(x, y, w, h, 14, RGB(70, 52, 50), 1);
        }
        COLORREF tc = on ? RGB(40, 14, 8) : (i == menuN - 1 ? RGB(230, 150, 140) : RGB(240, 228, 206));
        const WCHAR *ic = i < 5 ? icons[i] : L"\x2726";
        SelectObject(dc, fSym);
        SetTextColor(dc, on ? RGB(90, 30, 10) : gold);
        SetBkMode(dc, TRANSPARENT);
        SetTextAlign(dc, TA_LEFT | TA_TOP);
        TextOutW(dc, (int)(x + 16), (int)(y + 6), ic, (int)wcslen(ic));
        text(x + 54, y + 7, menuItems[i], on ? fItemB : fItem, tc);
        addHit(x, y, w, h, i);
    }
}

static void drawRecord(void) {
    COLORREF red = RGB(226, 88, 70);
    char buf[200], n1[64], n2[64];
    cardFrame(REC_X, tr(S_LOBBY_RECORD), red);
    double cx = REC_X + CARD_W / 2.0, y = CARD_Y + 28;
    snprintf(n1, sizeof n1, "%s", settings.name[0]);
    snprintf(n2, sizeof n2, "%s", settings.name[1]);
    int w1 = textW(n1, fBold), w2 = textW(n2, fBold), wv = textW(" vs ", fBody);
    double x = cx - (w1 + wv + w2) / 2.0;
    text(x, y, n1, fBold, RGB(255, 120, 110));
    text(x + w1, y + 2, " vs ", fBody, RGB(160, 150, 170));
    text(x + w1 + wv, y, n2, fBold, RGB(120, 170, 255));

    /* ban co nho: day X cheo thang duoc to vang */
    static const char *const B[5] = { "..XO.....", "..OX.....", "...OX....", "....OX...", "......X.." };
    double bx = cx - 9 * 21 / 2.0, by = y + 36, cs = 21;
    rbox(bx - 8, by - 8, 9 * cs + 16, 5 * cs + 16, 12, RGB(214, 170, 108), RGB(120, 80, 40), 2);
    for (int i = 0; i <= 5; i++) seg(bx, by + i * cs, bx + 9 * cs, by + i * cs, RGB(140, 100, 56), 1);
    for (int j = 0; j <= 9; j++) seg(bx + j * cs, by, bx + j * cs, by + 5 * cs, RGB(140, 100, 56), 1);
    for (int r = 0; r < 5; r++)
        for (int c = 0; c < 9; c++) {
            double px = bx + c * cs + cs / 2.0, py = by + r * cs + cs / 2.0;
            if (B[r][c] == 'X') {
                rbox(px - 10, py - 10, 20, 20, 6, RGB(255, 224, 120), RGB(255, 224, 120), 0);
                seg(px - 6, py - 6, px + 6, py + 6, RGB(190, 30, 30), 4);
                seg(px + 6, py - 6, px - 6, py + 6, RGB(190, 30, 30), 4);
            } else if (B[r][c] == 'O') {
                BeginPath(dc); Ellipse(dc, (int)(px - 7), (int)(py - 7), (int)(px + 7), (int)(py + 7)); EndPath(dc);
                finish(0, RGB(30, 80, 200), 4, 0);
            }
        }
    double ty = by + 5 * cs + 20;
    seg(REC_X + 26, ty - 8, REC_X + CARD_W - 26, ty - 8, RGB(90, 60, 60), 1);
    if (historyCount == 0) {
        textC(cx, ty + 4, tr(S_LOBBY_EMPTY), fBody, RGB(255, 214, 120));
        return;
    }
    int xw = 0, ow = 0, dw = 0;
    for (int i = 0; i < historyCount; i++) {
        if (history[i].result == RES_X_WIN) xw++;
        else if (history[i].result == RES_O_WIN) ow++;
        else dw++;
    }
    snprintf(buf, sizeof buf, tr(S_LOBBY_TOTAL), historyCount);
    textC(cx, ty, buf, fBold, RGB(250, 240, 220));
    snprintf(buf, sizeof buf, tr(S_LOBBY_SCORE), xw, ow, dw);
    textC(cx, ty + 25, buf, fBody, RGB(214, 200, 190));
    const HistoryEntry *e = &history[historyCount - 1];
    const char *res = tr(e->result == RES_X_WIN ? S_HIST_X_WIN : (e->result == RES_O_WIN ? S_HIST_O_WIN : S_HIST_DRAW));
    snprintf(buf, sizeof buf, tr(S_LOBBY_LAST), strlen(e->when) > 5 ? e->when + 5 : e->when, res);
    textC(cx, ty + 48, buf, fSmall, RGB(160, 146, 150));
}

static void drawStatus(void) {
    char s1[80], s2[80], v[16];
    snprintf(s1, sizeof s1, tr(S_LOBBY_SOUND), tr(settings.soundOn ? S_ON : S_OFF));
    if (settings.soundOn) { snprintf(v, sizeof v, " %d%%", settings.volume); strncat(s1, v, sizeof s1 - strlen(s1) - 1); }
    snprintf(s2, sizeof s2, tr(S_LOBBY_LANG), tr(S_LANG_NAME));
    int w1 = textW(s1, fSmall) + 24, w2 = textW(s2, fSmall), wsep = 40;
    double x = LW / 2.0 - (w1 + wsep + w2) / 2.0;
    SelectObject(dc, fSym);
    SetTextColor(dc, settings.soundOn ? RGB(120, 230, 140) : RGB(130, 120, 140));
    SetTextAlign(dc, TA_LEFT | TA_TOP);
    TextOutW(dc, (int)x, 666, L"\x266A", 1);
    text(x + 24, 666, s1, fSmall, settings.soundOn ? RGB(160, 236, 170) : RGB(150, 140, 160));
    text(x + w1 + 14, 664, "\xE2\x9C\xA6", fSmall, RGB(200, 160, 80));
    text(x + w1 + wsep, 666, s2, fSmall, RGB(140, 210, 230));
    textC(LW / 2.0, 688, tr(S_LOBBY_HINT), fSmall, RGB(150, 140, 160));
}

static void paintFrame(HDC target, int cw, int ch) {
    int pw = (int)(LW * scale + 0.5), ph = (int)(LH * scale + 0.5);
    if (!sceneBmp || sceneW != pw || sceneH != ph) buildScene(pw, ph);
    HDC mem = CreateCompatibleDC(target);
    HBITMAP bmp = CreateCompatibleBitmap(target, cw, ch);
    HGDIOBJ ob = SelectObject(mem, bmp);
    RECT all = { 0, 0, cw, ch };
    SetDCBrushColor(mem, RGB(6, 5, 12));                       /* le 2 ben khi cua so khac 16:9 */
    FillRect(mem, &all, (HBRUSH)GetStockObject(DC_BRUSH));
    if (sceneBmp) {
        HDC src = CreateCompatibleDC(mem);
        HGDIOBJ os = SelectObject(src, sceneBmp);
        BitBlt(mem, offX, offY, pw, ph, src, 0, 0, SRCCOPY);
        SelectObject(src, os);
        DeleteDC(src);
    }
    SetGraphicsMode(mem, GM_ADVANCED);
    XFORM xf = { (FLOAT)scale, 0, 0, (FLOAT)scale, (FLOAT)offX, (FLOAT)offY };
    SetWorldTransform(mem, &xf);
    IntersectClipRect(mem, 0, 0, LW, LH);
    dc = mem;
    hitCount = 0;
    drawEmbers();
    textC(LW / 2.0, 318, tr(S_LOBBY_SUBTITLE), fSub, RGB(255, 226, 170));
    drawMenu();
    drawRecord();
    drawStatus();
    ModifyWorldTransform(mem, NULL, MWT_IDENTITY);
    SelectClipRgn(mem, NULL);
    BitBlt(target, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
    SelectObject(mem, ob);
    DeleteObject(bmp);
    DeleteDC(mem);
}

/* ================= cua so ================= */
static HFONT mkFont(const char *face, int size, int weight, int italic) {
    return CreateFontW(-size, 0, 0, 0, weight, italic, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH, W(face));
}

static void makeFonts(void) {
    fLogo = mkFont("Palatino Linotype", 160, FW_BLACK, 0);
    fPanel = mkFont("Palatino Linotype", 22, FW_BOLD, 0);
    fSub = mkFont("Palatino Linotype", 24, FW_BOLD, 1);
    fItem = mkFont("Segoe UI", 21, FW_SEMIBOLD, 0);
    fItemB = mkFont("Segoe UI", 21, FW_BOLD, 0);
    fSym = mkFont("Segoe UI Symbol", 22, FW_NORMAL, 0);
    fBody = mkFont("Segoe UI", 18, FW_NORMAL, 0);
    fBold = mkFont("Segoe UI", 19, FW_BOLD, 0);
    fSmall = mkFont("Segoe UI", 16, FW_NORMAL, 0);
}

static void updateLayout(void) {
    RECT r;
    GetClientRect(hwnd, &r);
    double sx = r.right / (double)LW, sy = r.bottom / (double)LH;
    scale = sx < sy ? sx : sy;
    if (scale < 0.2) scale = 0.2;
    offX = (int)((r.right - LW * scale) / 2);
    offY = (int)((r.bottom - LH * scale) / 2);
}

static int hitAt(int px, int py) {
    double x = (px - offX) / scale, y = (py - offY) / scale;
    for (int i = 0; i < hitCount; i++)
        if (x >= hits[i].r.left && x < hits[i].r.right && y >= hits[i].r.top && y < hits[i].r.bottom) return hits[i].id;
    return -1;
}

static void choose(int i) {
    chosen = i;
    running = 0;
}

static LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TIMER:
            tickEmbers();
            InvalidateRect(h, NULL, FALSE);
            return 0;
        case WM_SIZE:
            updateLayout();
            InvalidateRect(h, NULL, FALSE);
            return 0;
        case WM_GETMINMAXINFO: {
            MINMAXINFO *mm = (MINMAXINFO *)lp;
            mm->ptMinTrackSize.x = 660;
            mm->ptMinTrackSize.y = 420;
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            RECT r;
            HDC hdc = BeginPaint(h, &ps);
            GetClientRect(h, &r);
            if (r.right > 0 && r.bottom > 0) paintFrame(hdc, r.right, r.bottom);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            int hb = hitAt((short)LOWORD(lp), (short)HIWORD(lp));
            if (hb != hoverBtn) {
                hoverBtn = hb;
                if (hb >= 0 && hb != sel) { sel = hb; soundPlay(SND_MENU); }
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int hb = hitAt((short)LOWORD(lp), (short)HIWORD(lp));
            if (hb >= 0) choose(hb);
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_UP || wp == 'W') { sel = (sel + menuN - 1) % menuN; soundPlay(SND_MENU); }
            else if (wp == VK_DOWN || wp == 'S') { sel = (sel + 1) % menuN; soundPlay(SND_MENU); }
            else if (wp == VK_RETURN || wp == VK_SPACE) choose(sel);
            else if (wp == VK_ESCAPE) choose(menuN - 1);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        case WM_CLOSE:
            choose(menuN - 1);                          /* nut X = Thoat */
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void createWindow(void) {
    HINSTANCE inst = GetModuleHandleW(NULL);
    WNDCLASSW wc;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.lpszClassName = L"CaroLobbyWindow";
    RegisterClassW(&wc);
    typedef BOOL (WINAPI *DpiFn)(void);
    DpiFn fn = (DpiFn)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware");
    if (fn) fn();
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    HDC s = GetDC(NULL);
    double dpi = GetDeviceCaps(s, LOGPIXELSX) / 96.0;
    ReleaseDC(NULL, s);
    double fit = dpi, fw = (wa.right - wa.left - 60) / (double)LW, fh = (wa.bottom - wa.top - 80) / (double)LH;
    if (fit > fw) fit = fw;
    if (fit > fh) fit = fh;
    DWORD style = WS_OVERLAPPEDWINDOW;
    RECT r = { 0, 0, (LONG)(LW * fit), (LONG)(LH * fit) };
    AdjustWindowRect(&r, style, FALSE);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    hwnd = CreateWindowW(L"CaroLobbyWindow", L"", style, wa.left + (wa.right - wa.left - ww) / 2,
                         wa.top + (wa.bottom - wa.top - wh) / 2, ww, wh, NULL, NULL, inst, NULL);
    makeFonts();
}

int guiLobbyRun(const char *const items[], int n) {
    menuItems = items;
    menuN = n;
    sel = 0;                                        /* moi lan vao sanh cho: chon san muc dau */
    hoverBtn = -1;
    historyLoad();                                  /* the thanh tich: so van moi nhat */
    if (!hwnd) createWindow();
    if (!hwnd) return n - 1;
    SetWindowTextW(hwnd, W(tr(S_LOBBY_WINDOW_TITLE)));
    HWND con = GetConsoleWindow();
    if (con) ShowWindow(con, SW_HIDE);
    ShowWindow(hwnd, IsZoomed(hwnd) ? SW_SHOWMAXIMIZED : SW_SHOW);
    SetForegroundWindow(hwnd);
    updateLayout();
    InvalidateRect(hwnd, NULL, FALSE);
    SetTimer(hwnd, TIMER_ID, 33, NULL);
    running = 1;
    chosen = n - 1;
    MSG m;
    while (running && GetMessageW(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    KillTimer(hwnd, TIMER_ID);
    ShowWindow(hwnd, SW_HIDE);
    if (con) { ShowWindow(con, SW_SHOW); SetForegroundWindow(con); }
    soundPlay(SND_START);
    return chosen;
}

void guiLobbyShutdown(void) {
    if (hwnd) DestroyWindow(hwnd);
    hwnd = NULL;
    if (sceneBmp) DeleteObject(sceneBmp);
    sceneBmp = NULL;
    HFONT all[] = { fLogo, fPanel, fItem, fItemB, fSym, fBody, fSmall, fBold, fSub };
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) if (all[i]) DeleteObject(all[i]);
}
