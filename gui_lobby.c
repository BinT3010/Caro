/* ===================== GUI_LOBBY: sanh cho do hoa kieu pixel art =====================
 * Moi thu duoc ve tren 1 khung anh nho VW x VH (400 x 225) bang tung diem anh, roi phong
 * len cua so theo boi so NGUYEN (x2, x3, x4...) va khong lam min -> diem anh vuong, sac canh
 * nhu game phieu luu ngay xua. Khung luon nam giua cua so (phan thua to mau toi).
 *
 *   - Nen: anh assets/sanh-cho.png (rong bay phun lua, lau dai...), thu nho ve 400 x 225.
 *     Khong co anh thi ve bau troi dem don gian.
 *   - Chu CARO: lay hinh chu tu font (khong khu rang cua) roi to mau tung diem: vang kim
 *     nhieu bac, vien do sam + vien den, mep tren sang; thanh kiem pixel dam ngang qua.
 *   - Bang menu pixel goc duoi ben trai, chu pixel co vien toi, tan lua bay len.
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
#include <stdlib.h>
#include "gui_lobby.h"
#include "lang.h"
#include "model.h"
#include "storage.h"
#include "sound.h"
#include "pixel_dragon.h"

#ifdef _MSC_VER
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#endif

#define VW 400                       /* khung pixel ao */
#define VH 225
#define TIMER_ID 1

/* bo cuc (toa do pixel ao) */
#define PANEL_W 140
#define PANEL_X ((VW - PANEL_W) / 2)  /* bang menu giua, ngay duoi chu CARO */
#define PANEL_Y 118
#define ITEM_Y0 (PANEL_Y + 13)
#define ITEM_STEP 13
#define ITEM_H 12
#define TITLE_CX (VW / 2)            /* chu CARO giua cua so */
#define TITLE_Y 58                   /* phia tren chua cho con rong nam tren chu "RO" */
#define TCELL 3                      /* chu CARO: moi o cua mau chu = TCELL x TCELL diem */

static HWND hwnd;
static int running, chosen;
static const char *const *menuItems;
static int menuN, sel, hoverBtn = -1;
static double slide[16];               /* do truot sang phai cua tung muc (0..SLIDE) */
static int lastMX = -1, lastMY = -1;   /* vi tri chuot lan truoc (-1: chua biet, vua hien cua so) */
static int pxs = 3, offX, offY;      /* moi pixel ao = pxs x pxs diem anh that; goc khung trong cua so */
static unsigned *bg;                 /* nen da thu nho VW x VH (0x00RRGGBB) */
static unsigned *fbPix;              /* khung dang ve */
static HBITMAP fbBmp;
static HDC fb;                       /* DC cua khung pixel */
static HFONT fText, fSmall;
static unsigned tick;
typedef struct { RECT r; int id; } Hit;
static Hit hits[16];
static int hitCount;

/* ================= diem anh ================= */
#define RGBX(r, g, b) (((unsigned)(r) << 16) | ((unsigned)(g) << 8) | (unsigned)(b))
static unsigned mixx(unsigned a, unsigned b, double t) {
    int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255, br = (b >> 16) & 255, bgc = (b >> 8) & 255, bb = b & 255;
    return RGBX(ar + (br - ar) * t, ag + (bgc - ag) * t, ab + (bb - ab) * t);
}
static void pset(int x, int y, unsigned c) { if (x >= 0 && y >= 0 && x < VW && y < VH) fbPix[y * VW + x] = c; }
static unsigned pget(int x, int y) { return (x >= 0 && y >= 0 && x < VW && y < VH) ? fbPix[y * VW + x] : 0; }
static void prect(int x, int y, int w, int h, unsigned c) {
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) pset(i, j, c);
}
static void pdim(int x, int y, int w, int h, double a, unsigned c) {   /* phu mau trong suot */
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) pset(i, j, mixx(pget(i, j), c, a));
}
static void hline(int x0, int x1, int y, unsigned c) { for (int x = x0; x <= x1; x++) pset(x, y, c); }
static void vline(int x, int y0, int y1, unsigned c) { for (int y = y0; y <= y1; y++) pset(x, y, c); }

static const WCHAR *Wc(const char *s) {
    static WCHAR buf[4][512];
    static int k;
    k = (k + 1) % 4;
    if (!MultiByteToWideChar(CP_UTF8, 0, s ? s : "", -1, buf[k], 512)) buf[k][0] = 0;
    return buf[k];
}

/* ================= chu pixel =================
 * Ve chu bang font Windows KHONG khu rang cua vao 1 mat na nho, roi to tung diem len khung:
 * vien toi 1 diem quanh chu (de doc duoc tren nen anh) + than chu 1 mau. */
static unsigned char mask[VH][VW];

static void textMask(const char *s, HFONT f, int *w, int *h) {
    const WCHAR *ws = Wc(s);
    int n = (int)wcslen(ws);
    HDC m = CreateCompatibleDC(NULL);
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = VW;
    bi.bmiHeader.biHeight = -VH;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits;
    HBITMAP b = CreateDIBSection(m, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ ob = SelectObject(m, b);
    HGDIOBJ of = SelectObject(m, f);
    SIZE sz;
    GetTextExtentPoint32W(m, ws, n, &sz);
    memset(bits, 0, (size_t)VW * VH * 4);
    SetBkMode(m, TRANSPARENT);
    SetTextColor(m, RGB(255, 255, 255));
    TextOutW(m, 2, 2, ws, n);
    GdiFlush();
    memset(mask, 0, sizeof mask);
    const unsigned *p = (const unsigned *)bits;
    for (int y = 0; y < VH; y++)
        for (int x = 0; x < VW; x++) mask[y][x] = (p[y * VW + x] & 0xFF) > 127;
    SelectObject(m, of);
    SelectObject(m, ob);
    DeleteObject(b);
    DeleteDC(m);
    *w = sz.cx + 4 < VW ? sz.cx + 4 : VW;
    *h = sz.cy + 4 < VH ? sz.cy + 4 : VH;
}

static int textWidth(const char *s, HFONT f) { int w, h; textMask(s, f, &w, &h); return w - 4; }

/* Chu pixel tai (x, y), mau c, vien toi o (outline = 0: khong vien). */
static void ptext(int x, int y, const char *s, HFONT f, unsigned c, unsigned o, int outline) {
    int w, h;
    textMask(s, f, &w, &h);
    if (outline)
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++) {
                if (mask[j][i]) continue;
                int nb = 0;
                for (int dj = -1; dj <= 1 && !nb; dj++)
                    for (int di = -1; di <= 1 && !nb; di++) {
                        int jj = j + dj, ii = i + di;
                        if (jj >= 0 && ii >= 0 && jj < VH && ii < VW && mask[jj][ii]) nb = 1;
                    }
                if (nb) pset(x + i - 2, y + j - 2, o);
            }
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            if (mask[j][i]) pset(x + i - 2, y + j - 2, c);
}

static void ptextC(int cx, int y, const char *s, HFONT f, unsigned c, unsigned o, int outline) {
    ptext(cx - textWidth(s, f) / 2, y, s, f, c, o, outline);
}

/* ================= nen: canh dem fantasy ve tung diem (dither kieu game cu) ================= */
static const unsigned char BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
static unsigned hash2(int x, int y) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
/* chon 1 trong 2 mau theo ti le t bang dither Bayer -> chuyen mau thanh cac o ca ro nhu game 16-bit */
static unsigned dith(int x, int y, unsigned a, unsigned b, double t) { return (t * 16 > BAYER[y & 3][x & 3] + 0.5) ? b : a; }

static void bgSet(int x, int y, unsigned c) { if (x >= 0 && y >= 0 && x < VW && y < VH) bg[y * VW + x] = c; }
static void bgRect(int x, int y, int w, int h, unsigned c) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) bgSet(i, j, c); }

/* Than thap/tuong: mau toi, mep trai sang (anh trang ben trai), vai vien gach sam. */
static void bgWall(int x, int y, int w, int h) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) {
            unsigned c = RGBX(40, 30, 66);
            if (i == x) c = RGBX(96, 82, 140);
            else if (i == x + 1) c = RGBX(62, 50, 98);
            else if (i == x + w - 1) c = RGBX(24, 18, 42);
            else if ((j - y) % 4 == 3 && ((i + ((j - y) / 4) * 2) % 5) != 0) c = RGBX(32, 24, 54);   /* hang gach */
            bgSet(i, j, c);
        }
}
static void bgBattlement(int x, int y, int w) {          /* rang cua tren dinh tuong */
    for (int i = x; i < x + w; i += 3) bgRect(i, y - 2, 2, 2, i == x ? RGBX(96, 82, 140) : RGBX(40, 30, 66));
}
static void bgRoof(int x, int top, int w) {             /* mai non nhon mau do sam, nua trai sang */
    int hgt = w + w / 3;
    for (int k = 0; k < hgt; k++) {
        double half = (w / 2.0 + 1) * k / (double)hgt;
        int cx = x + w / 2;
        for (int i = (int)(cx - half); i <= (int)(cx + half); i++)
            bgSet(i, top - hgt + k, i < cx ? RGBX(150, 46, 60) : RGBX(92, 26, 42));
    }
}
static void bgWindow(int x, int y) { bgSet(x, y, RGBX(255, 214, 110)); bgSet(x, y + 1, RGBX(240, 160, 60)); }

static void bgCastle(void) {
    int base = 196;
    for (int x = 270; x < VW; x++) {                     /* doi */
        int t = 184 + (x - 338) * (x - 338) / 160;
        for (int y = t; y < VH; y++) bgSet(x, y, y < t + 2 ? RGBX(44, 34, 70) : RGBX(22, 16, 40));
    }
    bgWall(312, 156, 54, base - 156);  bgBattlement(312, 156, 54);        /* tuong chinh */
    bgWall(300, 138, 14, base - 138);  bgRoof(300, 138, 14);              /* thap trai */
    bgWall(364, 144, 14, base - 144);  bgRoof(364, 144, 14);              /* thap phai */
    bgWall(331, 122, 16, 34);          bgRoof(331, 122, 16);              /* thap giua cao */
    bgWall(318, 146, 10, 10);          bgBattlement(318, 146, 10);        /* 2 thap nho tren tuong */
    bgWall(350, 146, 10, 10);          bgBattlement(350, 146, 10);
    for (int y = 98; y < 104; y++) bgSet(339, y, RGBX(170, 160, 190));   /* co tren thap giua */
    bgRect(340, 98, 5, 3, RGBX(220, 50, 50)); bgSet(344, 99, RGBX(160, 30, 40));
    /* cong vom */
    for (int y = base - 12; y < base; y++)
        for (int x = 333; x < 345; x++) {
            int dy = y - (base - 12), dx = x - 339;
            if (dy < 4 && dx * dx > (dy + 2) * 9) continue;
            bgSet(x, y, y == base - 12 + (dx * dx > 9 ? 1 : 0) ? RGBX(70, 56, 100) : RGBX(12, 8, 22));
        }
    /* cua so sang den */
    static const int W[][2] = { { 306, 146 }, { 306, 160 }, { 306, 174 }, { 370, 152 }, { 370, 166 },
                                { 338, 130 }, { 338, 140 }, { 322, 166 }, { 356, 166 }, { 322, 178 }, { 356, 178 } };
    for (int i = 0; i < (int)(sizeof W / sizeof W[0]); i++) bgWindow(W[i][0], W[i][1]);
}

static void buildBackground(void) {
    bg = (unsigned *)malloc(sizeof(unsigned) * VW * VH);
    if (!bg) return;
    static const unsigned SKY[] = { RGBX(6, 6, 22), RGBX(14, 12, 40), RGBX(28, 20, 62), RGBX(52, 28, 84), RGBX(92, 36, 86), RGBX(148, 52, 72) };
    const int nSky = 6, horizon = 168;
    const int mx = 62, my = 34, mr = 15;                                  /* trang */
    for (int y = 0; y < VH; y++)
        for (int x = 0; x < VW; x++) {
            double f = y / (double)horizon * (nSky - 1);
            if (f > nSky - 1.001) f = nSky - 1.001;
            int k = (int)f;
            unsigned c = dith(x, y, SKY[k], SKY[k + 1], f - k);
            double d = sqrt((double)(x - mx) * (x - mx) + (double)(y - my) * (y - my));
            if (d < mr + 14) c = dith(x, y, c, mixx(c, RGBX(120, 110, 170), 0.5), (mr + 14 - d) / 14.0);   /* quang trang */
            unsigned h = hash2(x, y);
            if (y < 140 && h % 157 == 0) c = (h >> 8) % 3 ? RGBX(170, 170, 220) : RGBX(255, 250, 220);    /* sao */
            bg[y * VW + x] = c;
        }
    for (int y = my - mr; y <= my + mr; y++)                              /* dia trang + mieng toi */
        for (int x = mx - mr; x <= mx + mr; x++) {
            double d = sqrt((double)(x - mx) * (x - mx) + (double)(y - my) * (y - my));
            if (d > mr) continue;
            unsigned c = dith(x, y, RGBX(250, 244, 214), RGBX(214, 206, 180), (x - mx + y - my + mr) / (3.0 * mr));
            if ((x - 54) * (x - 54) + (y - 30) * (y - 30) < 12 || (x - 66) * (x - 66) + (y - 40) * (y - 40) < 9 ||
                (x - 68) * (x - 68) + (y - 27) * (y - 27) < 5) c = RGBX(190, 180, 156);
            bg[y * VW + x] = c;
        }
    /* 3 lop nui dinh nhon: xa (tim nhat, dinh tuyet) -> gan (toi) */
    static const struct { int base, amp, gap; unsigned c, snow; } M[3] = {
        { 146, 52, 46, RGBX(60, 42, 96), RGBX(196, 186, 230) },
        { 166, 34, 34, RGBX(38, 28, 66), RGBX(120, 108, 160) },
        { 188, 18, 24, RGBX(22, 16, 40), 0 },
    };
    for (int l = 0; l < 3; l++) {
        int top[VW];
        for (int x = 0; x < VW; x++) top[x] = VH;
        for (int pk = -2; pk * M[l].gap < VW + 2 * M[l].gap; pk++) {     /* moi dinh la 1 tam giac, cao / lech ngau nhien */
            unsigned h = hash2(pk, 31 + l);
            int px = pk * M[l].gap + (int)(h % (unsigned)M[l].gap), ph = M[l].amp / 3 + (int)((h >> 8) % (unsigned)(M[l].amp * 2 / 3 + 1));
            double sl = 0.9 + ((h >> 16) % 50) / 60.0;
            for (int x = 0; x < VW; x++) {
                int t = M[l].base - ph + (int)(abs(x - px) * sl * (x < px ? 1.0 : 0.8));
                if (t < top[x]) top[x] = t;
            }
        }
        for (int x = 0; x < VW; x++)
            for (int y = top[x] < 0 ? 0 : top[x]; y < VH; y++) {
                unsigned c = M[l].c;
                int peak = top[x] < M[l].base - M[l].amp / 2;
                if (M[l].snow && peak && y < top[x] + 3 + (int)(hash2(x, l) % 3)) c = M[l].snow;
                else if (x > 0 && top[x - 1] > top[x] && y < top[x] + 30) c = mixx(c, RGBX(255, 255, 255), 0.08);   /* suon trai sang hon */
                else c = dith(x, y, c, mixx(c, RGBX(0, 0, 0), 0.35), (y - top[x]) / 40.0);
                bg[y * VW + x] = c;
            }
    }
    /* suong mo mong chan nui */
    for (int y = 150; y < 176; y++)
        for (int x = 0; x < VW; x++) {
            double t = 0.35 * (1 - fabs(y - 163) / 13.0) * (0.6 + 0.4 * sin(x * 0.05 + y * 0.2));
            if (t > 0 && (BAYER[y & 3][x & 3] / 16.0) < t) bg[y * VW + x] = mixx(bg[y * VW + x], RGBX(150, 120, 170), 0.5);
        }
    bgCastle();
    /* rung thong den o day */
    for (int t = 0; t < 70; t++) {
        unsigned h = hash2(t, 77);
        int x = (int)(h % (VW + 20)) - 10, base = VH - (int)((h >> 9) % 18), hh = 16 + (int)((h >> 14) % 22);
        for (int k = 0; k < hh; k++) {
            int half = (k * 7 / hh) + ((k % 5) < 2 ? 1 : 0);
            for (int dx = -half; dx <= half; dx++) {
                int xx = x + dx, yy = base - hh + k;
                if (xx >= 0 && xx < VW && yy >= 0 && yy < VH) bg[yy * VW + xx] = RGBX(10, 10, 20);
            }
        }
    }
    for (int y = 214; y < VH; y++) for (int x = 0; x < VW; x++) bg[y * VW + x] = RGBX(10, 10, 20);
}

/* ================= chu CARO + kiem (pixel art) ================= */
static unsigned char titleMask[VH][VW];
static unsigned *drSpr;                          /* sprite rong pixel (0xAARRGGBB) */
static int drW, drH, drX, drY;                   /* kich thuoc + goc tren-trai tren khung */
static int titleW, titleH;
static int letterL[4], letterR[4];               /* mep trai / phai tung chu (toa do trong mat na) */

/* Mau chu CARO ve tay (9 cot x 11 hang, '#' = 1 o), kieu chu khoi cua game phieu luu cu. */
static const char *const GLYPH[4][11] = {
    { "..#####..", ".#######.", "###...###", "##.......", "##.......", "##.......",
      "##.......", "##.......", "###...###", ".#######.", "..#####.." },                     /* C */
    { "...###...", "..#####..", ".###.###.", ".##...##.", "###...###", "##.....##",
      "#########", "#########", "##.....##", "##.....##", "##.....##" },                     /* A */
    { "#######..", "########.", "##....###", "##.....##", "##....###", "########.",
      "#######..", "##..###..", "##...###.", "##....###", "##.....##" },                     /* R */
    { "..#####..", ".#######.", "###...###", "##.....##", "##.....##", "##.....##",
      "##.....##", "##.....##", "###...###", ".#######.", "..#####.." },                     /* O */
};

static void buildTitleMask(void) {
    memset(titleMask, 0, sizeof titleMask);
    int x = 0;
    for (int i = 0; i < 4; i++) {
        for (int r = 0; r < 11; r++)
            for (int c = 0; c < 9; c++)
                if (GLYPH[i][r][c] == '#')
                    for (int dy = 0; dy < TCELL; dy++)
                        for (int dx = 0; dx < TCELL; dx++) titleMask[r * TCELL + dy][x + c * TCELL + dx] = 1;
        letterL[i] = x;
        letterR[i] = x + 9 * TCELL - 1;
        x += 9 * TCELL + TCELL;                   /* cach chu 1 o */
    }
    titleW = x - TCELL;
    titleH = 11 * TCELL;
}

/* Mau 1 diem cua chu: vang kim nhieu bac theo chieu cao (kieu khoi kim loai). */
static unsigned goldAt(int j, int top, int bot) {
    static const unsigned G[] = { RGBX(255, 250, 210), RGBX(255, 230, 140), RGBX(250, 200, 80), RGBX(236, 168, 52),
                                  RGBX(255, 214, 110), RGBX(214, 136, 34), RGBX(176, 100, 24), RGBX(132, 70, 18) };
    int n = (int)(sizeof G / sizeof G[0]);
    int k = (int)((j - top) * n / (double)(bot - top + 1));
    return G[k < 0 ? 0 : (k >= n ? n - 1 : k)];
}

static void drawSword(int x0, int x1, int cy) {
    unsigned ol = RGBX(20, 20, 28), hi = RGBX(250, 252, 255), mid = RGBX(196, 206, 220), lo = RGBX(110, 120, 138);
    /* luoi kiem: vien - sang - giua - (ranh) - toi - vien */
    for (int x = x0 + 18; x <= x1 - 6; x++) {
        pset(x, cy - 3, ol); pset(x, cy - 2, hi); pset(x, cy - 1, mid); pset(x, cy, (x % 9 == 0) ? RGBX(90, 200, 230) : mid);
        pset(x, cy + 1, lo); pset(x, cy + 2, ol);
    }
    for (int k = 0; k < 6; k++) {                 /* mui kiem */
        int x = x1 - 5 + k;
        int a = 2 - k / 2;
        if (a < 0) a = 0;
        vline(x, cy - a - 1, cy + a, ol);
        if (a > 0) vline(x, cy - a, cy + a - 1, k < 3 ? mid : lo);
    }
    /* chan kiem vang */
    for (int y = cy - 9; y <= cy + 9; y++) { pset(x0 + 15, y, ol); pset(x0 + 16, y, RGBX(255, 214, 100)); pset(x0 + 17, y, RGBX(200, 140, 40)); pset(x0 + 18, y, ol); }
    prect(x0 + 14, cy - 11, 6, 3, RGBX(230, 170, 50)); prect(x0 + 14, cy + 9, 6, 3, RGBX(200, 130, 30));
    hline(x0 + 13, x0 + 20, cy - 12, ol); hline(x0 + 13, x0 + 20, cy + 12, ol);
    prect(x0 + 15, cy - 1, 4, 3, RGBX(60, 140, 240)); pset(x0 + 15, cy - 1, RGBX(200, 240, 255));   /* ngoc xanh */
    /* chuoi quan day */
    for (int x = x0 + 5; x <= x0 + 14; x++) {
        pset(x, cy - 2, ol); pset(x, cy + 2, ol);
        for (int y = cy - 1; y <= cy + 1; y++) pset(x, y, ((x + y) % 3) ? RGBX(92, 50, 24) : RGBX(220, 170, 70));
    }
    /* num + ngoc do */
    prect(x0, cy - 3, 6, 7, RGBX(230, 176, 56));
    hline(x0, x0 + 5, cy - 4, ol); hline(x0, x0 + 5, cy + 4, ol); vline(x0 - 1, cy - 3, cy + 3, ol);
    prect(x0 + 1, cy - 1, 3, 3, RGBX(210, 30, 50)); pset(x0 + 1, cy - 1, RGBX(255, 190, 200));
}

static void drawTitle(void) {
    int ox = TITLE_CX - titleW / 2, oy = TITLE_Y;
    int top = VH, bot = 0;
    for (int j = 0; j < titleH; j++)
        for (int i = 0; i < titleW; i++)
            if (titleMask[j][i]) { if (j < top) top = j; if (j > bot) bot = j; }
    /* bong do + 2 lop vien: den ngoai, do sam trong */
    for (int pass = 0; pass < 3; pass++)
        for (int j = -4; j < titleH + 4; j++)
            for (int i = -4; i < titleW + 4; i++) {
                int inside = j >= 0 && i >= 0 && j < titleH && i < titleW && titleMask[j][i];
                if (inside) continue;
                int r = pass == 0 ? 3 : (pass == 1 ? 2 : 1), nb = 0;
                for (int dj = -r; dj <= r && !nb; dj++)
                    for (int di = -r; di <= r && !nb; di++) {
                        int jj = j + dj - (pass == 0 ? 2 : 0), ii = i + di - (pass == 0 ? 2 : 0);
                        if (abs(dj) + abs(di) > r + 1) continue;
                        if (jj >= 0 && ii >= 0 && jj < titleH && ii < titleW && titleMask[jj][ii]) nb = 1;
                    }
                if (!nb) continue;
                if (pass == 0) pset(ox + i, oy + j, mixx(pget(ox + i, oy + j), RGBX(0, 0, 0), 0.6));
                else pset(ox + i, oy + j, pass == 1 ? RGBX(24, 6, 8) : RGBX(150, 28, 24));
            }
    for (int j = 0; j < titleH; j++)
        for (int i = 0; i < titleW; i++)
            if (titleMask[j][i]) {
                unsigned c = goldAt(j, top, bot);
                if (j == 0 || !titleMask[j - 1][i]) c = RGBX(255, 255, 236);                    /* mep tren sang */
                else if (i == 0 || !titleMask[j][i - 1]) c = mixx(c, RGBX(255, 255, 255), 0.4);  /* canh trai */
                else if (j + 1 >= titleH || !titleMask[j + 1][i]) c = RGBX(110, 56, 14);         /* mep duoi toi */
                pset(ox + i, oy + j, c);
            }
    /* kiem dam ngang: luon ra sau chu A va O (ve lai 2 chu do len tren luoi) */
    int cy = oy + (top + bot) / 2 + 1;
    if (!drSpr) {                                 /* tao rong 1 lan: be ngang ~ chu "RO", mep tren chu = y 182 thiet ke */
        double kv = (letterR[3] - letterL[2] + 1) / 240.0;
        int bladeY = 182 + (int)((cy - (oy + top)) / kv), sox, soy;
        drSpr = pixelDragonRender(kv, bladeY, &drW, &drH, &sox, &soy);
        drX = ox + letterL[2] - (int)(40 * kv) - sox;
        drY = oy + top - (int)(182 * kv) - soy;
    }
    drawSword(ox - 26, ox + titleW + 16, cy);
    for (int L = 1; L <= 3; L += 2)
        for (int j = cy - 4; j <= cy + 3; j++)
            for (int i = letterL[L]; i <= letterR[L]; i++)
                if (j - oy >= 0 && j - oy < titleH && titleMask[j - oy][i]) {
                    unsigned c = goldAt(j - oy, top, bot);
                    if (i == letterL[L] || !titleMask[j - oy][i - 1]) c = mixx(c, RGBX(255, 255, 255), 0.4);
                    pset(ox + i, j, c);
                }
    if (drSpr)                                    /* rong nam tren chu RO, mong quap luoi kiem */
        for (int j = 0; j < drH; j++)
            for (int i = 0; i < drW; i++) {
                unsigned c = drSpr[j * drW + i];
                if (c >> 24) pset(drX + i, drY + j, c & 0xFFFFFF);
            }
    for (int j = 0; j < titleH; j++)              /* chu R ve lai tren rong, tru dai luoi kiem (cho mong quap) */
        for (int i = letterL[2]; i <= letterR[2]; i++)
            if (titleMask[j][i] && (oy + j < cy - 3 || oy + j > cy + 2)) {
                unsigned c = goldAt(j, top, bot);
                if (j == 0 || !titleMask[j - 1][i]) c = RGBX(255, 255, 236);
                else if (i == letterL[2] || !titleMask[j][i - 1]) c = mixx(c, RGBX(255, 255, 255), 0.4);
                else if (j + 1 >= titleH || !titleMask[j + 1][i]) c = RGBX(110, 56, 14);
                pset(ox + i, oy + j, c);
            }
}

/* ================= bang menu + chu ================= */
static void addHit(int x, int y, int w, int h, int id) {
    if (hitCount < 16) {
        RECT r = { x, y, x + w, y + h };
        hits[hitCount].r = r;
        hits[hitCount].id = id;
        hitCount++;
    }
}

static void pixelFrame(int x, int y, int w, int h, unsigned edge, unsigned inner) {
    pdim(x + 1, y + 1, w - 2, h - 2, 0.78, RGBX(10, 8, 18));
    hline(x + 2, x + w - 3, y, edge); hline(x + 2, x + w - 3, y + h - 1, edge);     /* goc vat 1 diem */
    vline(x, y + 2, y + h - 3, edge); vline(x + w - 1, y + 2, y + h - 3, edge);
    pset(x + 1, y + 1, edge); pset(x + w - 2, y + 1, edge); pset(x + 1, y + h - 2, edge); pset(x + w - 2, y + h - 2, edge);
    hline(x + 3, x + w - 4, y + 2, inner); hline(x + 3, x + w - 4, y + h - 3, inner);
    vline(x + 2, y + 3, y + h - 4, inner); vline(x + w - 3, y + 3, y + h - 4, inner);
}

#define SLIDE 22                     /* muc dang chon dich sang phai 22 diem (cho thanh kiem) */

/* Muc dang chon truot dan sang phai, cac muc khac truot ve cho cu (moi nhip timer). */
static void tickMenu(void) {
    for (int i = 0; i < menuN && i < 16; i++) {
        double t = i == sel ? SLIDE : 0;
        slide[i] += (t - slide[i]) * 0.45;
        if (fabs(t - slide[i]) < 0.3) slide[i] = t;
    }
}

/* Thanh kiem pixel nho nam ngang, mui sang phai: num - chuoi - chan kiem - luoi. (x, cy) = num, tam doc. */
static void miniSword(int x, int cy) {
    unsigned ol = RGBX(28, 16, 12), g1 = RGBX(255, 222, 110), g2 = RGBX(190, 120, 30);
    prect(x, cy - 1, 2, 3, g1); pset(x + 1, cy + 1, g2);                       /* num */
    pset(x - 1, cy, ol); hline(x, x + 1, cy - 2, ol); hline(x, x + 1, cy + 2, ol);
    hline(x + 2, x + 3, cy, RGBX(110, 60, 24)); pset(x + 2, cy - 1, ol); pset(x + 3, cy - 1, ol); pset(x + 2, cy + 1, ol); pset(x + 3, cy + 1, ol);
    vline(x + 4, cy - 3, cy + 3, g1); vline(x + 5, cy - 3, cy + 3, g2);         /* chan kiem */
    pset(x + 4, cy - 4, ol); pset(x + 5, cy - 4, ol); pset(x + 4, cy + 4, ol); pset(x + 5, cy + 4, ol);
    for (int i = x + 6; i <= x + 15; i++) {                                     /* luoi */
        pset(i, cy - 2, ol); pset(i, cy - 1, RGBX(250, 252, 255)); pset(i, cy, RGBX(190, 200, 216)); pset(i, cy + 1, ol);
    }
    pset(x + 16, cy - 1, RGBX(190, 200, 216)); pset(x + 16, cy, RGBX(120, 130, 150));   /* mui */
    pset(x + 16, cy - 2, ol); pset(x + 16, cy + 1, ol); pset(x + 17, cy - 1, ol); pset(x + 17, cy, ol);
}

static void drawMenu(void) {
    unsigned gold = RGBX(240, 190, 80), goldD = RGBX(120, 80, 30);
    int h = (ITEM_Y0 - PANEL_Y) + menuN * ITEM_STEP + 6;
    pixelFrame(PANEL_X, PANEL_Y, PANEL_W, h, gold, goldD);
    /* nhan tieu de tren vien */
    const char *title = tr(S_LOBBY_TITLE);
    int tw = textWidth(title, fText) + 10;
    int tx = PANEL_X + (PANEL_W - tw) / 2;
    prect(tx, PANEL_Y - 5, tw, 12, RGBX(40, 22, 20));
    hline(tx, tx + tw - 1, PANEL_Y - 6, gold); hline(tx, tx + tw - 1, PANEL_Y + 7, gold);
    vline(tx - 1, PANEL_Y - 5, PANEL_Y + 6, gold); vline(tx + tw, PANEL_Y - 5, PANEL_Y + 6, gold);
    ptextC(PANEL_X + PANEL_W / 2, PANEL_Y - 6, title, fText, RGBX(255, 226, 150), 0, 0);
    for (int i = 0; i < menuN; i++) {
        int x = PANEL_X + 8, y = ITEM_Y0 + i * ITEM_STEP, w = PANEL_W - 16;
        int on = i == sel;
        if (on) {
            for (int j = 0; j < ITEM_H; j++) hline(x, x + w - 1, y + j, mixx(RGBX(255, 224, 120), RGBX(200, 120, 30), j / (double)ITEM_H));
            hline(x, x + w - 1, y, RGBX(255, 246, 200));
            hline(x, x + w - 1, y + ITEM_H - 1, RGBX(120, 64, 16));
        } else if (i == hoverBtn) {
            pdim(x, y, w, ITEM_H, 0.6, RGBX(70, 44, 40));
        }
        unsigned tc = on ? RGBX(40, 14, 6) : (i == menuN - 1 ? RGBX(236, 150, 140) : RGBX(244, 232, 208));
        int dx = i < 16 ? (int)(slide[i] + 0.5) : 0;
        if (on && dx > 4) miniSword(x + 2 - (SLIDE - dx), y + ITEM_H / 2);   /* kiem truot vao cung chu */
        ptext(x + 6 + dx, y, menuItems[i], fText, tc, RGBX(8, 6, 12), !on);
        addHit(x, y, w, ITEM_H, i);
    }
}

#define N_EMBER 40
static struct { double x, y, vy, ph; int alive; } ember[N_EMBER];

static void tickEmbers(void) {
    static unsigned er = 5;
    for (int i = 0; i < N_EMBER; i++) {
        if (!ember[i].alive) {
            er = er * 1103515245u + 12345u;
            ember[i].x = 10 + (er >> 8) % 380;
            ember[i].y = VH + (er >> 20) % 60;
            ember[i].vy = 0.25 + ((er >> 4) % 100) / 180.0;
            ember[i].ph = (er % 628) / 100.0;
            ember[i].alive = 1;
        }
        ember[i].y -= ember[i].vy;
        ember[i].ph += 0.05;
        if (ember[i].y < 70) ember[i].alive = 0;
    }
}

static void drawEmbers(void) {
    for (int i = 0; i < N_EMBER; i++) {
        int x = (int)(ember[i].x + sin(ember[i].ph) * 3), y = (int)ember[i].y;
        double f = (y - 70) / (double)(VH - 70);
        pset(x, y, f > 0.5 ? RGBX(255, 220, 110) : RGBX(255, 120, 40));
    }
}

static void drawFrame(void) {
    if (bg) memcpy(fbPix, bg, sizeof(unsigned) * VW * VH);
    hitCount = 0;
    drawEmbers();
    drawTitle();
    {                                             /* cau gioi thieu duoi chu, khong cham mep phai */
        const char *sub = tr(S_LOBBY_SUBTITLE);
        int sw = textWidth(sub, fSmall), cx = TITLE_CX;
        if (cx + sw / 2 > VW - 6) cx = VW - 6 - sw / 2;
        ptextC(cx, TITLE_Y + titleH + 4, sub, fSmall, RGBX(255, 226, 170), RGBX(14, 8, 10), 1);
    }
    drawMenu();
    /* trang thai goc duoi trai, huong dan goc duoi phai (2 ben bang menu) */
    char s1[80], s2[80], h1[160];
    snprintf(s1, sizeof s1, tr(S_LOBBY_SOUND), tr(settings.soundOn ? S_ON : S_OFF));
    snprintf(s2, sizeof s2, tr(S_LOBBY_LANG), tr(S_LANG_NAME));
    snprintf(h1, sizeof h1, "%s", tr(S_LOBBY_HINT));
    char *h2 = strchr(h1, '\n');
    if (h2) *h2++ = 0; else h2 = "";
    ptext(6, VH - 25, s1, fSmall, RGBX(170, 220, 200), RGBX(8, 6, 12), 1);
    ptext(6, VH - 14, s2, fSmall, RGBX(170, 220, 200), RGBX(8, 6, 12), 1);
    ptext(VW - 6 - textWidth(h1, fSmall), VH - 25, h1, fSmall, RGBX(214, 204, 220), RGBX(8, 6, 12), 1);
    ptext(VW - 6 - textWidth(h2, fSmall), VH - 14, h2, fSmall, RGBX(214, 204, 220), RGBX(8, 6, 12), 1);
}

/* ================= cua so ================= */
static void updateLayout(void) {
    RECT r;
    GetClientRect(hwnd, &r);
    int sx = r.right / VW, sy = r.bottom / VH;
    pxs = sx < sy ? sx : sy;
    if (pxs < 1) pxs = 1;
    offX = (r.right - VW * pxs) / 2;
    offY = (r.bottom - VH * pxs) / 2;
}

static void paint(HDC target) {
    RECT r;
    GetClientRect(hwnd, &r);
    drawFrame();
    HDC mem = CreateCompatibleDC(target);
    HBITMAP bmp = CreateCompatibleBitmap(target, r.right, r.bottom);
    HGDIOBJ ob = SelectObject(mem, bmp);
    SetDCBrushColor(mem, RGB(6, 5, 12));
    FillRect(mem, &r, (HBRUSH)GetStockObject(DC_BRUSH));
    SetStretchBltMode(mem, COLORONCOLOR);          /* giu nguyen diem anh vuong (khong lam min) */
    StretchBlt(mem, offX, offY, VW * pxs, VH * pxs, fb, 0, 0, VW, VH, SRCCOPY);
    BitBlt(target, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, ob);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static int hitAt(int px, int py) {
    if (px < offX || py < offY) return -1;
    int x = (px - offX) / pxs, y = (py - offY) / pxs;
    for (int i = 0; i < hitCount; i++)
        if (x >= hits[i].r.left && x < hits[i].r.right && y >= hits[i].r.top && y < hits[i].r.bottom) return hits[i].id;
    return -1;
}

static void choose(int i) { chosen = i; running = 0; }

static LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TIMER:
            tick++;
            tickEmbers();
            tickMenu();
            InvalidateRect(h, NULL, FALSE);
            return 0;
        case WM_SIZE:
            updateLayout();
            InvalidateRect(h, NULL, FALSE);
            return 0;
        case WM_GETMINMAXINFO: {
            MINMAXINFO *mm = (MINMAXINFO *)lp;
            mm->ptMinTrackSize.x = VW + 40;
            mm->ptMinTrackSize.y = VH + 60;
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(h, &ps);
            paint(hdc);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            int mx = (short)LOWORD(lp), my = (short)HIWORD(lp);
            /* Windows gui WM_MOUSEMOVE ca khi cua so vua hien duoi con tro dung yen: chi doi muc khi chuot
             * that su di chuyen, de khong tu nhay muc dang chon */
            int first = lastMX < 0, same = mx == lastMX && my == lastMY;
            lastMX = mx;
            lastMY = my;
            if (first || same) return 0;
            int hb = hitAt(mx, my);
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

static HFONT pixelFont(const char *face, int size, int weight) {
    return CreateFontW(-size, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       NONANTIALIASED_QUALITY, DEFAULT_PITCH, Wc(face));   /* khong khu rang cua -> chu pixel */
}

/* Tao khung pixel + font + nen + chu CARO (1 lan). */
static void setupCanvas(void) {
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = VW;
    bi.bmiHeader.biHeight = -VH;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    fb = CreateCompatibleDC(NULL);
    fbBmp = CreateDIBSection(fb, &bi, DIB_RGB_COLORS, (void **)&fbPix, NULL, 0);
    SelectObject(fb, fbBmp);
    fText = pixelFont("Segoe UI", 12, FW_BOLD);
    fSmall = pixelFont("Segoe UI", 11, FW_NORMAL);
    buildBackground();
    buildTitleMask();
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
    int k = 1;                                     /* boi so lon nhat vua man hinh (toi da 4) */
    while (k < 4 && VW * (k + 1) <= wa.right - wa.left - 60 && VH * (k + 1) <= wa.bottom - wa.top - 80) k++;
    DWORD style = WS_OVERLAPPEDWINDOW;
    RECT r = { 0, 0, VW * k, VH * k };
    AdjustWindowRect(&r, style, FALSE);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    hwnd = CreateWindowW(L"CaroLobbyWindow", L"", style, wa.left + (wa.right - wa.left - ww) / 2,
                         wa.top + (wa.bottom - wa.top - wh) / 2, ww, wh, NULL, NULL, inst, NULL);
    setupCanvas();
}

int guiLobbyRun(const char *const items[], int n) {
    menuItems = items;
    menuN = n;
    sel = 0;                                        /* moi lan vao sanh cho: chon san muc dau */
    hoverBtn = -1;
    lastMX = lastMY = -1;
    if (!hwnd) createWindow();
    if (!hwnd) return n - 1;
    SetWindowTextW(hwnd, Wc(tr(S_LOBBY_WINDOW_TITLE)));
    HWND con = GetConsoleWindow();
    if (con) ShowWindow(con, SW_HIDE);
    ShowWindow(hwnd, IsZoomed(hwnd) ? SW_SHOWMAXIMIZED : SW_SHOW);
    SetForegroundWindow(hwnd);
    updateLayout();
    InvalidateRect(hwnd, NULL, FALSE);
    SetTimer(hwnd, TIMER_ID, 40, NULL);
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
    if (fb) DeleteDC(fb);
    if (fbBmp) DeleteObject(fbBmp);
    fb = NULL;
    fbBmp = NULL;
    free(bg);
    bg = NULL;
    free(drSpr);
    drSpr = NULL;
    HFONT all[] = { fText, fSmall };
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) if (all[i]) DeleteObject(all[i]);
}
