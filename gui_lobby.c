/* ===================== GUI_LOBBY: sanh cho do hoa kieu pixel art =====================
 * Moi thu duoc ve tren 1 khung anh nho VW x VH (400 x 225) bang tung diem anh, roi phong
 * len cua so theo boi so NGUYEN (x2, x3, x4...) va khong lam min -> diem anh vuong, sac canh
 * nhu game phieu luu ngay xua. Khung phong vua kin cua so / man hinh (giu ti le 16:9, nam giua):
 * phong nguyen lan len boi so ke tiep roi thu min ve dung kich thuoc -> van sac net, khong vien den lon.
 * Mo san o che do toan man hinh; F11 hoac Alt+Enter de chuyen qua lai cua so / toan man hinh.
 *
 *   - Nen: canh dem am u ve bang code (trang, may, nui, lau dai ma, bong rong bay trong may, suong).
 *   - Chu CARO giua man hinh: ve tay tung o pixel (luoi 9 x 11 o), to vang kim nhieu bac, vien do sam
 *     + vien den, mep tren sang; thanh kiem pixel dam ngang qua; rong pixel (pixel_dragon.c) nam tren
 *     chu "RO" va chuyen dong ngu - thuc - phun lua moi 4 giay.
 *   - Bang menu pixel ngay duoi chu CARO, chu pixel co vien toi, tan lua bay len.
 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#ifndef WINVER
#define WINVER 0x0501                /* MonitorFromWindow / GetMonitorInfo (toan man hinh) */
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
#define PANEL_Y 106
#define ITEM_Y0 (PANEL_Y + labHalf + 2)
#define ITEM_H itemH                 /* chieu cao thanh chon = chu cao nhat + le tren duoi (do tu font) */
#define ITEM_STEP (itemH + 4)
#define TITLE_CX (VW / 2)            /* chu CARO giua cua so */
#define TITLE_Y 47                   /* phia tren chua cho con rong nam tren chu "RO" */
#define TCELL 3                      /* chu CARO: moi o cua mau chu = TCELL x TCELL diem */

static HWND hwnd;
static int running, chosen;
static const char *const *menuItems;
static int menuN, sel, hoverBtn = -1;
static double slide[16];               /* do truot sang phai cua tung muc (0..SLIDE) */
static int lastMX = -1, lastMY = -1;   /* vi tri chuot lan truoc (-1: chua biet, vua hien cua so) */
static double fitS = 3;              /* ti le phong khung pixel -> cua so (co the le) */
static int dstW = VW * 3, dstH = VH * 3, offX, offY;   /* kich thuoc + goc khung da phong trong cua so */
static HDC upDC;                     /* khung phong nguyen lan (buoc trung gian de thu min) */
static HBITMAP upBmp;
static int upK;
static int fullscreen;               /* 1: toan man hinh khong vien */
static WINDOWPLACEMENT prevPlace;    /* vi tri cua so truoc khi vao toan man hinh */
static unsigned *bg;                 /* nen da thu nho VW x VH (0x00RRGGBB) */
static unsigned *fbPix;              /* khung dang ve */
static HBITMAP fbBmp;
static HDC fb;                       /* DC cua khung pixel */
static HFONT fText, fSmall;
static int itemH = 15, itemTop = 0;   /* thanh chon cao itemH; chu ve lech len itemTop dong trong o chu */
static int labTop, labBot, labHalf = 7;   /* hang tren / duoi cua chu nhan "SANH CHO" */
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

/* Hang diem tren cung / duoi cung cua chu (tinh tu dinh o chu khi ve bang ptext(x, y)). */
static void textRows(const char *s, HFONT f, int *top, int *bot) {
    int w, h;
    textMask(s, f, &w, &h);
    *top = h; *bot = 0;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            if (mask[j][i]) { if (j - 2 < *top) *top = j - 2; if (j - 2 > *bot) *bot = j - 2; break; }
    if (*bot < *top) { *top = 0; *bot = 10; }
}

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

/* ================= nen: canh dem am u, ma mi ve tung diem (dither kieu game cu) ================= */
static const unsigned char BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
static unsigned hash2(int x, int y) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
/* chon 1 trong 2 mau theo ti le t bang dither Bayer -> chuyen mau thanh cac o ca ro nhu game 16-bit */
static unsigned dith(int x, int y, unsigned a, unsigned b, double t) { return (t * 16 > BAYER[y & 3][x & 3] + 0.5) ? b : a; }

static unsigned char castleMask[VH][VW];       /* diem thuoc than lau dai (may lop sau di phia sau lau dai) */
static int markCastle;
static void bgSet(int x, int y, unsigned c) {
    if (x >= 0 && y >= 0 && x < VW && y < VH) { bg[y * VW + x] = c; if (markCastle) castleMask[y][x] = 1; }
}
static unsigned bgGet(int x, int y) { return (x >= 0 && y >= 0 && x < VW && y < VH) ? bg[y * VW + x] : 0; }
static void bgRect(int x, int y, int w, int h, unsigned c) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) bgSet(i, j, c); }

#define MOON_X 62
#define MOON_Y 34
#define MOON_R 15

/* ---- lau dai ma: da den lanh, mep trai bac nhat duoi trang, thap nghieng, thap gay, chop nhon ---- */
#define CW RGBX(18, 15, 28)                      /* da tuong (toi) */
#define CW_RIM RGBX(64, 66, 88)                  /* mep sang lanh (anh trang) */
#define CW_DK RGBX(8, 7, 14)
static void bgWall(int x, int y, int w, int h) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) {
            unsigned c = CW;
            double u = (i - x) / (double)(w - 1);
            if (i == x) c = CW_RIM;
            else if (i == x + 1) c = RGBX(36, 34, 52);
            else if (u > 0.45) c = dith(i, j, CW, CW_DK, (u - 0.45) / 0.3);                         /* nua phai chim trong bong */
            if (c == CW && (j - y) % 4 == 3 && ((i + ((j - y) / 4) * 2) % 5) != 0) c = RGBX(13, 11, 21);   /* hang gach */
            else if (c == CW && hash2(i, j) % 23 == 0) c = RGBX(26, 32, 32);                         /* reu xanh xam */
            double dk = (j - 120) / 76.0;                                                            /* cang xuong chan cang toi */
            if (dk > 0) c = dith(i, j, c, mixx(c, RGBX(0, 0, 0), 0.6), dk);
            bgSet(i, j, c);
        }
}
static void bgBattlement(int x, int y, int w) {           /* rang cua (vai rang bi vo) */
    for (int i = x; i < x + w; i += 3) {
        if (hash2(i, y) % 4 == 0) continue;
        bgRect(i, y - 2, 2, 2, i == x ? CW_RIM : CW);
    }
}
/* chop nhon cao (lean: dinh lech sang ngang -> thap nghieng, ma mi) */
static void bgSpire(int x, int top, int w, int hgt, int lean) {
    for (int k = 0; k < hgt; k++) {
        double t = k / (double)hgt, half = (w / 2.0 + 1) * t;
        double cx = x + w / 2.0 + lean * (1 - t);
        for (int i = (int)floor(cx - half); i <= (int)ceil(cx + half) - 1; i++)
            bgSet(i, top - hgt + k, i < cx - 0.5 ? RGBX(54, 40, 66) : (i == (int)(cx - half) ? CW_RIM : RGBX(24, 18, 32)));
    }
}
static void bgBroken(int x, int top, int w) {             /* dinh thap gay rang cua */
    for (int i = x; i < x + w; i++) {
        int d = (int)(hash2(i, 9) % 5);
        for (int y = top - d; y < top; y++) bgSet(i, y, i == x ? CW_RIM : CW);
    }
}

/* cua so ma: vi tri + mau rieng (ve moi khung hinh de nhap nhay) */
static const int WIN[][3] = {                             /* x, y, loai (0 xanh ma, 1 do) */
    { 304, 132, 0 }, { 304, 150, 0 }, { 304, 168, 0 }, { 370, 156, 0 }, { 370, 172, 0 },
    { 338, 116, 1 }, { 338, 128, 0 }, { 321, 166, 0 }, { 357, 166, 0 }, { 329, 178, 0 }, { 349, 178, 0 },
};

static void bgDeadTree(int x, int base, int hgt, int dir) {
    for (int y = base - hgt; y < base; y++) bgSet(x + ((base - y) / 7) * dir, y, CW_DK);
    for (int k = 0; k < 4; k++) {                          /* canh kho chia nhanh */
        int by = base - hgt + 2 + k * (hgt / 5), bx = x + ((base - by) / 7) * dir, len = 4 + (int)(hash2(k, x) % 5);
        int d = (k % 2) ? 1 : -1;
        for (int i = 0; i < len; i++) bgSet(bx + d * i, by - i / 2 - (i > len / 2 ? 1 : 0), CW_DK);
    }
}

/* quang toi bao quanh lau dai (khi u am) + bong do xuong vach da ben phai */
static void bgCastleAura(void) {
    for (int y = 50; y < 200; y++)
        for (int x = 266; x < VW; x++) {
            double dx = (x - 338) / 70.0, dy = (y - 140) / 80.0, d = dx * dx + dy * dy;
            if (d < 1) bgSet(x, y, mixx(bgGet(x, y), RGBX(4, 2, 8), 0.45 * (1 - d)));
        }
}

static void bgCastle(void) {
    int base = 196;
    bgCastleAura();
    for (int x = 268; x < VW; x++) {                      /* vach da gồ ghe */
        int t = 182 + (x - 338) * (x - 338) / 170 + (int)(hash2(x / 3, 5) % 3);
        for (int y = t; y < VH; y++) bgSet(x, y, y < t + 1 ? RGBX(46, 44, 62) : RGBX(12, 10, 20));
    }
    markCastle = 1;
    bgWall(312, 158, 54, base - 158);  bgBattlement(312, 158, 54);        /* tuong chinh */
    bgWall(300, 124, 12, base - 124);  bgSpire(300, 124, 12, 22, 3);      /* thap trai cao, chop nghieng */
    bgWall(364, 148, 13, base - 148);  bgBroken(364, 148, 13);            /* thap phai gay dinh */
    bgWall(331, 108, 16, 50);          bgSpire(331, 108, 16, 30, -2);     /* thap giua rat cao, chop nhon */
    bgWall(318, 148, 9, 10);           bgSpire(318, 148, 9, 10, 1);
    bgWall(351, 146, 9, 12);           bgSpire(351, 146, 9, 12, -1);
    bgWall(289, 150, 6, base - 150);   bgSpire(289, 150, 6, 12, 2);       /* thap nho xa ben trai */
    /* co rach tren chop giua */
    for (int y = 70; y < 80; y++) bgSet(337, y, RGBX(120, 116, 140));
    static const char *FLAG[3] = { "#####.", "####..", "###.#." };
    for (int r = 0; r < 3; r++) for (int c = 0; c < 6; c++) if (FLAG[r][c] == '#') bgSet(338 + c, 70 + r, RGBX(110, 20, 30));
    /* cong vom toi, trong co anh xanh ma */
    for (int y = base - 13; y < base; y++)
        for (int x = 333; x < 345; x++) {
            int dy = y - (base - 13), dx = x - 339;
            if (dy < 4 && dx * dx > (dy + 2) * 9) continue;
            unsigned c = RGBX(8, 6, 14);
            if (y > base - 5) c = dith(x, y, c, RGBX(40, 90, 70), (y - (base - 5)) / 5.0);
            bgSet(x, y, c);
        }
    markCastle = 0;
    /* bong lau dai do xeo xuong vach da (trang o ben trai) */
    for (int y = 184; y < 206; y++)
        for (int x = 360; x < VW; x++)
            if (x - 360 < (y - 180) * 2 + 18 && (BAYER[y & 3][x & 3] & 1) == 0) bgSet(x, y, mixx(bgGet(x, y), RGBX(0, 0, 0), 0.5));
    /* cay chet tren vach da */
    bgDeadTree(282, 190, 20, -1);
    bgDeadTree(390, 192, 14, 1);
}

/* ---- may den troi ngang qua trang ---- */
static void bgCloud(int cx, int cy, int w, int h, unsigned body, unsigned rim) {
    for (int y = cy - h; y <= cy + h; y++)
        for (int x = cx - w; x <= cx + w; x++) {
            double dx = (x - cx) / (double)w, dy = (y - cy) / (double)h;
            double r = dx * dx + dy * dy * (1 + 0.5 * sin(x * 0.35));
            if (r > 1) continue;
            unsigned c = body;
            if (dy < -0.45 && r > 0.45) c = rim;                    /* mep tren duoc trang roi sang */
            else if (r > 0.75) c = dith(x, y, bgGet(x, y), body, 0.5);
            bgSet(x, y, c);
        }
}

static void buildBackground(void) {
    bg = (unsigned *)malloc(sizeof(unsigned) * VW * VH);
    if (!bg) return;
    static const unsigned SKY[] = { RGBX(3, 3, 10), RGBX(8, 7, 20), RGBX(18, 12, 32), RGBX(42, 20, 48), RGBX(84, 30, 56), RGBX(128, 44, 56) };
    const int nSky = 6, horizon = 150;
    for (int y = 0; y < VH; y++)
        for (int x = 0; x < VW; x++) {
            double f = y / (double)horizon * (nSky - 1);
            if (f > nSky - 1.001) f = nSky - 1.001;
            int k = (int)f;
            unsigned c = dith(x, y, SKY[k], SKY[k + 1], f - k);
            double d = sqrt((double)(x - MOON_X) * (x - MOON_X) + (double)(y - MOON_Y) * (y - MOON_Y));
            if (d < MOON_R + 18) c = dith(x, y, c, mixx(c, RGBX(110, 130, 130), 0.45), (MOON_R + 18 - d) / 18.0);   /* quang trang lanh */
            unsigned h = hash2(x, y);
            if (y < 130 && h % 197 == 0) c = (h >> 8) % 3 ? RGBX(120, 120, 160) : RGBX(220, 220, 200);
            bg[y * VW + x] = c;
        }
    for (int y = MOON_Y - MOON_R; y <= MOON_Y + MOON_R; y++)            /* trang lanh nhot, nhieu mieng toi */
        for (int x = MOON_X - MOON_R; x <= MOON_X + MOON_R; x++) {
            double d = sqrt((double)(x - MOON_X) * (x - MOON_X) + (double)(y - MOON_Y) * (y - MOON_Y));
            if (d > MOON_R) continue;
            unsigned c = dith(x, y, RGBX(226, 230, 206), RGBX(176, 186, 168), (x - MOON_X + y - MOON_Y + MOON_R) / (3.0 * MOON_R));
            if ((x - 54) * (x - 54) + (y - 30) * (y - 30) < 12 || (x - 66) * (x - 66) + (y - 40) * (y - 40) < 9 ||
                (x - 68) * (x - 68) + (y - 27) * (y - 27) < 5) c = RGBX(150, 158, 140);
            bgSet(x, y, c);
        }
    /* may den: 1 dai cat ngang trang, vai dai xa */
    bgCloud(48, 42, 30, 4, RGBX(18, 14, 28), RGBX(90, 96, 110));
    bgCloud(92, 30, 22, 3, RGBX(16, 12, 26), RGBX(70, 74, 92));
    bgCloud(250, 22, 40, 4, RGBX(12, 10, 22), RGBX(36, 34, 52));
    bgCloud(360, 46, 34, 4, RGBX(14, 11, 24), RGBX(40, 36, 56));
    bgCloud(160, 58, 26, 3, RGBX(18, 13, 30), RGBX(44, 38, 60));
    /* 3 lop nui nhon sac, toi va lanh: xa (xam tim, tuyet bac) -> gan (gan nhu den) */
    static const struct { int base, amp, gap; double steep; unsigned c, snow, rim; } M[3] = {
        { 150, 58, 40, 1.5, RGBX(40, 34, 58), RGBX(120, 122, 148), RGBX(64, 60, 86) },
        { 170, 40, 30, 1.8, RGBX(25, 20, 38), RGBX(70, 70, 96), RGBX(44, 40, 62) },
        { 190, 20, 22, 2.0, RGBX(13, 10, 22), 0, RGBX(28, 24, 40) },
    };
    for (int l = 0; l < 3; l++) {
        int top[VW];
        for (int x = 0; x < VW; x++) top[x] = VH;
        for (int pk = -2; pk * M[l].gap < VW + 2 * M[l].gap; pk++) {     /* moi dinh la 1 tam giac nhon */
            unsigned h = hash2(pk, 31 + l);
            int px = pk * M[l].gap + (int)(h % (unsigned)M[l].gap), ph = M[l].amp / 3 + (int)((h >> 8) % (unsigned)(M[l].amp * 2 / 3 + 1));
            double sl = M[l].steep * (0.8 + ((h >> 16) % 50) / 80.0);
            for (int x = 0; x < VW; x++) {
                int t = M[l].base - ph + (int)(abs(x - px) * sl * (x < px ? 1.0 : 0.75)) + (int)(hash2(x, l + 7) % 2);   /* canh lom chom */
                if (t < top[x]) top[x] = t;
            }
        }
        for (int x = 0; x < VW; x++)
            for (int y = top[x] < 0 ? 0 : top[x]; y < VH; y++) {
                unsigned c = M[l].c;
                int peak = top[x] < M[l].base - M[l].amp / 2;
                if (M[l].snow && peak && y < top[x] + 2 + (int)(hash2(x, l) % 3)) c = M[l].snow;
                else if (x > 0 && top[x - 1] > top[x] && y < top[x] + 24) c = dith(x, y, M[l].rim, c, (y - top[x]) / 24.0);   /* suon trai lanh sang */
                else c = dith(x, y, c, mixx(c, RGBX(0, 0, 0), 0.4), (y - top[x]) / 36.0);
                bg[y * VW + x] = c;
            }
        /* suong xanh xam ma mi o chan moi lop nui */
        for (int y = M[l].base - 16; y < M[l].base + 4; y++)
            for (int x = 0; x < VW; x++) {
                double t = 0.4 * (1 - fabs(y - (M[l].base - 6)) / 10.0) * (0.55 + 0.45 * sin(x * 0.04 + l * 2 + y * 0.15));
                if (t > 0 && (BAYER[y & 3][x & 3] / 16.0) < t) bgSet(x, y, mixx(bgGet(x, y), RGBX(90, 110, 120), 0.35));
            }
    }
    bgCastle();
    /* rung thong den o day */
    for (int t = 0; t < 70; t++) {
        unsigned h = hash2(t, 77);
        int x = (int)(h % (VW + 20)) - 10, base = VH - (int)((h >> 9) % 18), hh = 16 + (int)((h >> 14) % 22);
        if (x > 270 && x < 395 && base < 214) continue;         /* khong che lau dai */
        for (int k = 0; k < hh; k++) {
            int half = (k * 7 / hh) + ((k % 5) < 2 ? 1 : 0);
            for (int dx = -half; dx <= half; dx++) bgSet(x + dx, base - hh + k, RGBX(7, 7, 14));
        }
    }
    for (int y = 214; y < VH; y++) for (int x = 0; x < VW; x++) bg[y * VW + x] = RGBX(7, 7, 14);
}

/* ================= bong rong bay tren nui (bong den, vo canh) ================= */
#define SH_FR 8                                   /* so khung vo canh */
#define SH_SIZES 3
static const int SH_LEN[SH_SIZES] = { 20, 30, 46 };   /* xa -> gan */
static struct { int w, h; unsigned char *m; int ex, ey; } shFrame[SH_SIZES][SH_FR];

/* Ve 1 bong rong (dau ben phai) vao mat na w x h bang da giac GDI khong khu rang cua.
 * f: goc canh (-0.6 = canh cup xuong, 1 = canh vut len). */
static void shadowShape(int len, double f, int *w, int *h, unsigned char **out, int *ex, int *ey) {
    int W = len + 6, H = (int)(len * 0.9) + 6;
    double cx = W / 2.0, cy = H / 2.0, L = len;
    #define SP(u, v) { (LONG)(cx + (u) * L), (LONG)(cy + (v) * L) }
    POINT body[] = { SP(0.22, -0.03), SP(0.10, -0.06), SP(-0.08, -0.05), SP(-0.16, -0.01), SP(-0.08, 0.04), SP(0.10, 0.045), SP(0.22, 0.02) };
    POINT neck[] = { SP(0.18, -0.03), SP(0.30, -0.08), SP(0.40, -0.10), SP(0.47, -0.09), SP(0.52, -0.065), SP(0.45, -0.05),
                     SP(0.36, -0.045), SP(0.26, 0.00), SP(0.18, 0.03) };
    POINT horn[] = { SP(0.40, -0.10), SP(0.34, -0.17), SP(0.43, -0.10) };
    POINT tail[14];
    for (int i = 0; i < 7; i++) {                         /* duoi dai luon song, nhon dan */
        double t = i / 6.0, u = -0.12 - 0.40 * t, v = 0.03 * sin(t * 5.0 + f) + 0.02 * t, th = 0.035 * (1 - t) + 0.004;
        tail[i] = (POINT)SP(u, v - th);
        tail[13 - i] = (POINT)SP(u, v + th);
    }
    POINT spade[] = { SP(-0.50, 0.04), SP(-0.58, 0.00), SP(-0.56, 0.08) };
    double a = -0.03;                                       /* goc canh tren lung */
    POINT wing[] = { SP(0.12, a), SP(0.10, a - 0.20 * f), SP(-0.02, a - 0.38 * f), SP(-0.20, a - 0.40 * f),
                     SP(-0.14, a - 0.26 * f), SP(-0.20, a - 0.22 * f), SP(-0.12, a - 0.12 * f), SP(-0.16, a - 0.06 * f), SP(-0.06, a) };
    POINT wing2[] = { SP(0.16, a), SP(0.18, a - 0.16 * f), SP(0.08, a - 0.30 * f), SP(0.00, a - 0.24 * f), SP(0.04, a) };   /* canh xa */
    POINT legs[] = { SP(0.04, 0.04), SP(0.00, 0.10), SP(-0.03, 0.10), SP(-0.02, 0.04) };
    #undef SP
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    HDC m = CreateCompatibleDC(NULL);
    HBITMAP b = CreateDIBSection(m, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    *out = NULL;
    if (b) {
        HGDIOBJ ob = SelectObject(m, b);
        memset(bits, 0, (size_t)W * H * 4);
        HBRUSH br = CreateSolidBrush(RGB(255, 255, 255));
        HPEN pn = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
        HGDIOBJ obr = SelectObject(m, br), opn = SelectObject(m, pn);
        SetPolyFillMode(m, WINDING);
        Polygon(m, wing2, 5);
        Polygon(m, tail, 14); Polygon(m, spade, 3);
        Polygon(m, body, 7); Polygon(m, neck, 9); Polygon(m, horn, 3); Polygon(m, legs, 4);
        Polygon(m, wing, 9);
        GdiFlush();
        unsigned char *mm = (unsigned char *)malloc((size_t)W * H);
        if (mm) for (int i = 0; i < W * H; i++) mm[i] = (((unsigned *)bits)[i] & 0xFF) > 127;
        *out = mm;
        SelectObject(m, obr); SelectObject(m, opn);
        DeleteObject(br); DeleteObject(pn);
        SelectObject(m, ob);
        DeleteObject(b);
    }
    DeleteDC(m);
    *w = W; *h = H;
    *ex = (int)(cx + 0.44 * L); *ey = (int)(cy - 0.08 * L);   /* vi tri mat */
}

static void buildShadows(void) {
    for (int s = 0; s < SH_SIZES; s++)
        for (int k = 0; k < SH_FR; k++) {
            double f = sin(k * 2 * 3.14159265 / SH_FR);
            if (f < 0) f *= 0.6;                                  /* canh dap xuong it hon vut len */
            shadowShape(SH_LEN[s], f, &shFrame[s][k].w, &shFrame[s][k].h, &shFrame[s][k].m, &shFrame[s][k].ex, &shFrame[s][k].ey);
        }
}

/* May troi: lop sau (day, sau rong) va lop truoc (mong, che bot rong) -> rong nhu bay luon trong may. */
#define N_PUFF 20
static struct { double x; int y, w, h, layer; unsigned seed; } puff[N_PUFF];

static void buildClouds(void) {
    for (int i = 0; i < N_PUFF; i++) {
        unsigned h = hash2(i, 401);
        int front = i >= 13;
        puff[i].layer = front;
        puff[i].x = (double)(h % (VW + 80)) - 40;
        puff[i].y = front ? 98 + (int)((h >> 9) % 30) : 76 + (int)((h >> 9) % 44);
        puff[i].w = front ? 20 + (int)((h >> 14) % 18) : 14 + (int)((h >> 14) % 20);
        puff[i].h = front ? 3 + (int)((h >> 20) % 2) : 4 + (int)((h >> 20) % 4);
        puff[i].seed = h;
    }
}

static void tickClouds(void) {
    for (int i = 0; i < N_PUFF; i++) {
        puff[i].x += puff[i].layer ? 0.11 : 0.05;
        if (puff[i].x - puff[i].w - 8 > VW) puff[i].x = -puff[i].w - 8;
    }
}

/* Diem (x, y) co nam trong cum may i khong: hop cua 5 vong tron (nong may u nan) + day phang. */
static int cloudIn(int i, int x, int y) {
    int cx = (int)puff[i].x, cy = puff[i].y, w = puff[i].w, hh = puff[i].h;
    if (y > cy + hh / 2) return 0;
    for (int k = 0; k < 5; k++) {
        unsigned hk = hash2((int)puff[i].seed % 9973, k);
        double ox = cx + (k - 2) * w * 0.38, r = hh * (0.75 + (hk % 60) / 100.0) * (k == 2 ? 1.35 : 1.0);
        double rx = r * 1.9;                                   /* vong det ngang */
        double dx = (x - ox) / rx, dy = (y - (cy - (k == 2 ? hh * 0.3 : 0))) / r;
        if (dx * dx + dy * dy <= 1) return 1;
    }
    return 0;
}

static void drawClouds(int layer) {
    for (int i = 0; i < N_PUFF; i++) {
        if (puff[i].layer != layer) continue;
        int cx = (int)puff[i].x, cy = puff[i].y, w = puff[i].w, hh = puff[i].h;
        for (int y = cy - hh * 3; y <= cy + hh; y++)
            for (int x = cx - w * 2; x <= cx + w * 2; x++) {
                if (!cloudIn(i, x, y)) continue;
                if (!layer && x >= 0 && y >= 0 && x < VW && y < VH && castleMask[y][x]) continue;   /* lau dai dung truoc may sau */
                if (layer && ((x + y) & 1)) continue;          /* may truoc: luoi ca ro 50% (trong suot kieu game cu) */
                unsigned c;
                if (!cloudIn(i, x - 1, y - 2) || !cloudIn(i, x, y - 1)) c = layer ? RGBX(112, 106, 132) : RGBX(92, 82, 112);   /* nong may duoc trang chieu */
                else if (!cloudIn(i, x, y + 2)) c = layer ? RGBX(58, 30, 46) : RGBX(50, 24, 40);                              /* day may an do chan troi */
                else c = layer ? RGBX(66, 56, 82) : RGBX(48, 38, 62);
                pset(x, y, c);
            }
    }
}

#define N_SHADOW 6
static struct { double x, y, vx, ph, fr; int size; } shd[N_SHADOW] = {
    { 40, 112, 0.16, 0.0, 0, 0 }, { 300, 100, -0.12, 1.3, 3, 0 }, { 90, 92, 0.22, 2.1, 5, 1 },
    { 360, 120, -0.20, 0.7, 2, 1 }, { 20, 80, 0.30, 3.3, 6, 2 }, { 220, 126, -0.09, 4.0, 1, 0 },
};

static void tickShadows(void) {
    for (int i = 0; i < N_SHADOW; i++) {
        shd[i].x += shd[i].vx;
        shd[i].ph += 0.03;
        shd[i].fr += 0.18 + 0.04 * (SH_SIZES - shd[i].size);   /* rong xa vo canh nhanh hon chut (nho) */
        int w = SH_LEN[shd[i].size] + 6;
        if (shd[i].vx > 0 && shd[i].x > VW + w) shd[i].x = -w;
        if (shd[i].vx < 0 && shd[i].x < -w) shd[i].x = VW + w;
    }
}

static void drawShadows(void) {
    static const double ALPHA[SH_SIZES] = { 0.62, 0.78, 0.92 };   /* xa: mo trong suong; gan: dam den */
    for (int i = 0; i < N_SHADOW; i++) {
        int sz = shd[i].size, k = ((int)shd[i].fr) % SH_FR;
        if (!shFrame[sz][k].m) continue;
        int W = shFrame[sz][k].w, H = shFrame[sz][k].h, flip = shd[i].vx < 0;
        int x0 = (int)shd[i].x - W / 2, y0 = (int)(shd[i].y + 2 * sin(shd[i].ph)) - H / 2;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                if (shFrame[sz][k].m[y * W + (flip ? W - 1 - x : x)])
                    pset(x0 + x, y0 + y, mixx(pget(x0 + x, y0 + y), RGBX(6, 3, 10), ALPHA[sz]));
        if (sz == SH_SIZES - 1) {                             /* rong gan: mat do ruc */
            int ex = flip ? W - 1 - shFrame[sz][k].ex : shFrame[sz][k].ex;
            pset(x0 + ex, y0 + shFrame[sz][k].ey, RGBX(255, 60, 40));
        }
    }
}

/* ================= hieu ung dong o lau dai: cua so nhap nhay, doi bay vong, suong troi ================= */
static void drawCastleLife(void) {
    for (int i = 0; i < (int)(sizeof WIN / sizeof WIN[0]); i++) {
        unsigned h = hash2(i, (int)(tick / 6));
        double fl = 0.55 + 0.45 * ((h % 100) / 100.0);
        if (h % 17 == 0) fl = 0.15;                           /* thinh thoang tat phut */
        unsigned c = WIN[i][2] ? RGBX(255, 50, 40) : RGBX(120, 255, 170);
        unsigned c2 = WIN[i][2] ? RGBX(150, 20, 20) : RGBX(50, 150, 100);
        pset(WIN[i][0], WIN[i][1], mixx(RGBX(10, 10, 16), c, fl));
        pset(WIN[i][0], WIN[i][1] + 1, mixx(RGBX(10, 10, 16), c2, fl));
        if (fl > 0.8) { pset(WIN[i][0] - 1, WIN[i][1], mixx(pget(WIN[i][0] - 1, WIN[i][1]), c2, 0.35)); pset(WIN[i][0] + 1, WIN[i][1], mixx(pget(WIN[i][0] + 1, WIN[i][1]), c2, 0.35)); }
    }
    for (int b = 0; b < 6; b++) {                             /* doi bay vong quanh thap giua */
        double a = tick * 0.035 + b * 1.05, r = 20 + 6 * sin(b * 2.3 + tick * 0.01);
        int x = 339 + (int)(r * cos(a)), y = 92 + (int)(r * 0.35 * sin(a)) + (b % 3) * 3;
        int up = ((tick / 3) + b) % 2;
        unsigned c = RGBX(8, 6, 12);
        pset(x, y, c);
        pset(x - 1, y - up, c); pset(x + 1, y - up, c);
        pset(x - 2, y - 1 + up, c); pset(x + 2, y - 1 + up, c);
    }
    for (int y = 184; y < 214; y++)                           /* suong ma troi cham qua chan lau dai + rung */
        for (int x = 0; x < VW; x++) {
            double t = 0.38 * (1 - fabs(y - 198) / 15.0) * (0.5 + 0.5 * sin((x + tick * 0.4) * 0.045 + sin(y * 0.3 + tick * 0.02)));
            if (t > 0 && (BAYER[y & 3][x & 3] / 16.0) < t) pset(x, y, mixx(pget(x, y), RGBX(110, 150, 140), 0.3));
        }
}

/* ================= chu CARO + kiem (pixel art) ================= */
static unsigned char titleMask[VH][VW];
#define DR_FRAMES 32                             /* 32 khung / chu ky 4 giay (8 hinh/giay: dung chat pixel art) */
static unsigned *drFrame[DR_FRAMES];             /* lop than rong pixel theo tung tu the (0xAARRGGBB) */
static unsigned *drHeadF[DR_FRAMES];             /* lop co + dau (ve sau chu R -> nam len chu khi ngu) */
static int drSleep[DR_FRAMES];                   /* khung dang ngu (ve "z z") */
static unsigned *drSpr;                          /* khung dang hien */
static int drW, drH, drX, drY, drOX, drOY;       /* kich thuoc, goc tren-trai tren khung, goc toa do thiet ke */
static double drKv;
static int drForceFrame = -1;                    /* (chi de ve thu offscreen) >= 0: ep khung nay */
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
    if (!drFrame[0]) {                            /* tao 32 tu the 1 lan: be ngang ~ chu "RO", mep tren chu = y 182 */
        double kv = (letterR[3] - letterL[2] + 1) / 240.0;
        int bladeY = 182 + (int)((cy - (oy + top)) / kv), sox = 0, soy = 0;
        for (int f = 0; f < DR_FRAMES; f++) {
            DragonPose ps;
            dragonPoseAt(f * DRAGON_CYCLE / DR_FRAMES, &ps);
            drFrame[f] = pixelDragonRenderLayer(kv, bladeY, &ps, DRAGON_BODY, &drW, &drH, &sox, &soy);
            drHeadF[f] = pixelDragonRenderLayer(kv, bladeY, &ps, DRAGON_HEAD, &drW, &drH, &sox, &soy);
            drSleep[f] = ps.rise < 0.05 && ps.eye < 0.5;
        }
        drKv = kv;
        drOX = sox;
        drOY = soy;
        drX = ox + letterL[2] - (int)(40 * kv) - sox;
        drY = oy + top - (int)(182 * kv) - soy;
    }
    /* theo dong ho he thong (khong theo so nhip timer, vi timer Windows tre ~15 ms) -> dung 4 giay / chu ky */
    int fr = (int)((GetTickCount() % (DWORD)(DRAGON_CYCLE * 1000)) / (DWORD)(DRAGON_CYCLE * 1000 / DR_FRAMES)) % DR_FRAMES;
    if (drForceFrame >= 0) fr = drForceFrame % DR_FRAMES;
    drSpr = drFrame[fr];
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
    if (drSpr && drSleep[fr]) {                   /* ngu: chu "z" pixel bay len tu dau rong */
        static const char *Z[2][5] = { { "###", "..#", ".#.", "#..", "###" }, { "####", "...#", "..#.", ".#..", "####" } };
        int hx = drX + drOX + (int)(96 * drKv), hy = drY + drOY + (int)(104 * drKv);
        for (int k = 0; k < 2; k++) {
            int ph = (int)((tick + k * 9) % 18), zx = hx - k * 7 - ph / 3, zy = hy - k * 8 - ph;
            int big = k == 1, rows = 5, cols = big ? 4 : 3;
            unsigned zc = mixx(RGBX(230, 236, 255), pget(zx, zy), ph / 30.0);
            for (int r = 0; r < rows; r++)
                for (int c2 = 0; c2 < cols; c2++)
                    if (Z[big][r][c2] == '#') pset(zx + c2, zy + r, zc);
        }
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
    if (drHeadF[fr])                              /* co + dau ve cuoi: khi ngu, ca dau nam han len chu "RO" */
        for (int j = 0; j < drH; j++)
            for (int i = 0; i < drW; i++) {
                unsigned c = drHeadF[fr][j * drW + i];
                if (c >> 24) pset(drX + i, drY + j, c & 0xFFFFFF);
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
    /* nhan "SANH CHO" tren vien: do dung chieu cao chu (ca dau) de vien khong cat chu */
    const char *title = tr(S_LOBBY_TITLE);
    textRows(title, fText, &labTop, &labBot);
    labHalf = (labBot - labTop) / 2 + 3;
    static int measuredLang = -1;
    if (measuredLang != (int)settings.lang) {      /* thanh chon vua khit chu cao nhat + chu thong xuong nhat */
        int t0 = 99, b0 = 0;
        for (int i = 0; i < menuN; i++) {
            int t, b;
            textRows(menuItems[i], fText, &t, &b);
            if (t < t0) t0 = t;
            if (b > b0) b0 = b;
        }
        itemTop = t0;
        itemH = b0 - t0 + 1;                       /* chieu cao chu; thanh vang = ITEM_STEP (them le 2 diem moi ben) */
        measuredLang = (int)settings.lang;
    }
    int h = (ITEM_Y0 - PANEL_Y) + menuN * ITEM_STEP + 3;
    pixelFrame(PANEL_X, PANEL_Y, PANEL_W, h, gold, goldD);
    int tw = textWidth(title, fText) + 12, tx = PANEL_X + (PANEL_W - tw) / 2;
    int ty = PANEL_Y - (labTop + labBot) / 2;              /* chu nam giua, ngay tren vien */
    int y0 = ty + labTop - 3, y1 = ty + labBot + 3;
    prect(tx, y0, tw, y1 - y0 + 1, RGBX(40, 22, 20));
    hline(tx, tx + tw - 1, y0 - 1, gold); hline(tx, tx + tw - 1, y1 + 1, gold);
    vline(tx - 1, y0, y1, gold); vline(tx + tw, y0, y1, gold);
    hline(tx + 1, tx + tw - 2, y1, goldD);
    ptextC(PANEL_X + PANEL_W / 2, ty, title, fText, RGBX(255, 226, 150), 0, 0);
    /* cac muc: ve muc dang chon SAU CUNG de khong muc nao (vien chu, dau) de len thanh vang */
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < menuN; i++) {
            int on = i == sel;
            if (on != pass) continue;
            int x = PANEL_X + 8, y = ITEM_Y0 + i * ITEM_STEP, w = PANEL_W - 16;
            if (on) {                                  /* thanh vang cao ca hang: chu nam tron ben trong, khong cham mep */
                int bh = ITEM_STEP - 1;
                for (int j = 0; j < bh; j++) hline(x, x + w - 1, y + j, mixx(RGBX(255, 236, 150), RGBX(238, 178, 70), j / (double)bh));
                hline(x + 1, x + w - 2, y, RGBX(255, 250, 220));
                hline(x + 1, x + w - 2, y + bh - 1, RGBX(176, 108, 30));
                vline(x, y + 1, y + bh - 2, RGBX(200, 136, 44)); vline(x + w - 1, y + 1, y + bh - 2, RGBX(176, 108, 30));
            }
            unsigned tc = on ? RGBX(40, 14, 6) : (i == menuN - 1 ? RGBX(236, 150, 140) : RGBX(244, 232, 208));
            int dx = i < 16 ? (int)(slide[i] + 0.5) : 0;
            if (on && dx > 4) miniSword(x + 2 - (SLIDE - dx), y + (ITEM_STEP - 1) / 2);   /* kiem truot vao cung chu */
            ptext(x + 6 + dx, y + 2 - itemTop, menuItems[i], fText, tc, RGBX(8, 6, 12), !on);
            addHit(x, y, w, ITEM_STEP, i);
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
    drawClouds(0);                                /* may sau */
    drawShadows();                                /* rong bay trong may */
    drawClouds(1);                                /* may mong phia truoc che bot rong */
    drawCastleLife();
    drawEmbers();
    drawTitle();
    {                                             /* cau gioi thieu duoi chu, khong cham mep phai */
        const char *sub = tr(S_LOBBY_SUBTITLE);
        int sw = textWidth(sub, fSmall), cx = TITLE_CX;
        if (cx + sw / 2 > VW - 6) cx = VW - 6 - sw / 2;
        ptextC(cx, TITLE_Y + titleH + 1, sub, fSmall, RGBX(255, 226, 170), RGBX(14, 8, 10), 1);   /* sat chu CARO, chua cho nhan SANH CHO */
    }
    drawMenu();
    /* trang thai goc duoi trai, huong dan goc duoi phai (2 ben bang menu) */
    char s1[80], s2[80], h1[200];
    snprintf(s1, sizeof s1, tr(S_LOBBY_SOUND), tr(settings.soundOn ? S_ON : S_OFF));
    snprintf(s2, sizeof s2, tr(S_LOBBY_LANG), tr(S_LANG_NAME));
    snprintf(h1, sizeof h1, "%s", tr(S_LOBBY_HINT));
    char *line[4];
    int nl = 0;
    for (char *q = h1; q && nl < 4; ) {                    /* tach cac dong theo '\n' */
        line[nl++] = q;
        q = strchr(q, '\n');
        if (q) *q++ = 0;
    }
    ptext(6, VH - 25, s1, fSmall, RGBX(170, 220, 200), RGBX(8, 6, 12), 1);
    ptext(6, VH - 14, s2, fSmall, RGBX(170, 220, 200), RGBX(8, 6, 12), 1);
    for (int i = 0; i < nl; i++)
        ptext(VW - 6 - textWidth(line[i], fSmall), VH - 14 - 11 * (nl - 1 - i), line[i], fSmall, RGBX(214, 204, 220), RGBX(8, 6, 12), 1);
}

/* ================= cua so ================= */
static void updateLayout(void) {
    RECT r;
    GetClientRect(hwnd, &r);
    double sx = r.right / (double)VW, sy = r.bottom / (double)VH;
    fitS = sx < sy ? sx : sy;                        /* vua kin cua so, giu ti le */
    if (fitS < 1) fitS = 1;
    dstW = (int)(VW * fitS + 0.5);
    dstH = (int)(VH * fitS + 0.5);
    offX = (r.right - dstW) / 2;
    offY = (r.bottom - dstH) / 2;
}

static void paint(HDC target) {
    RECT r;
    GetClientRect(hwnd, &r);
    drawFrame();
    HDC mem = CreateCompatibleDC(target);
    HBITMAP bmp = CreateCompatibleBitmap(target, r.right, r.bottom);
    HGDIOBJ ob = SelectObject(mem, bmp);
    RECT rt = r, rb = r;                              /* phan thua (man hinh khac 16:9): tren mau troi dem, duoi mau rung */
    rt.bottom = offY + dstH / 2;
    rb.top = rt.bottom;
    SetDCBrushColor(mem, RGB(3, 3, 10));
    FillRect(mem, &rt, (HBRUSH)GetStockObject(DC_BRUSH));
    SetDCBrushColor(mem, RGB(7, 7, 14));
    FillRect(mem, &rb, (HBRUSH)GetStockObject(DC_BRUSH));
    int k = (int)ceil(fitS - 1e-6);
    if (dstW == VW * k && dstH == VH * k) {           /* ti le nguyen: phong thang, diem anh vuong */
        SetStretchBltMode(mem, COLORONCOLOR);
        StretchBlt(mem, offX, offY, dstW, dstH, fb, 0, 0, VW, VH, SRCCOPY);
    } else {                                          /* ti le le: phong nguyen k lan roi thu min -> sac, deu */
        if (k != upK || !upDC) {
            if (upDC) { DeleteDC(upDC); DeleteObject(upBmp); }
            upDC = CreateCompatibleDC(target);
            upBmp = CreateCompatibleBitmap(target, VW * k, VH * k);
            SelectObject(upDC, upBmp);
            upK = k;
        }
        SetStretchBltMode(upDC, COLORONCOLOR);
        StretchBlt(upDC, 0, 0, VW * k, VH * k, fb, 0, 0, VW, VH, SRCCOPY);
        SetStretchBltMode(mem, HALFTONE);
        SetBrushOrgEx(mem, 0, 0, NULL);
        StretchBlt(mem, offX, offY, dstW, dstH, upDC, 0, 0, VW * k, VH * k, SRCCOPY);
    }
    BitBlt(target, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, ob);
    DeleteObject(bmp);
    DeleteDC(mem);
}

void guiSetFullscreen(HWND h, int on, WINDOWPLACEMENT *prev) {
    LONG st = GetWindowLongW(h, GWL_STYLE);
    if (on) {
        MONITORINFO mi;
        mi.cbSize = sizeof mi;
        prev->length = sizeof *prev;
        GetWindowPlacement(h, prev);
        if (!GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi)) return;
        SetWindowLongW(h, GWL_STYLE, (st & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
        SetWindowPos(h, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else {
        SetWindowLongW(h, GWL_STYLE, (st & ~WS_POPUP) | WS_OVERLAPPEDWINDOW);
        if (prev->length == sizeof *prev) SetWindowPlacement(h, prev);
        SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}

/* Bat / tat toan man hinh cho sanh cho; ghi nho vao appFullscreen (cot truyen + console theo). */
static void setFullscreen(int on) {
    on = on ? 1 : 0;
    if (on != fullscreen) {
        guiSetFullscreen(hwnd, on, &prevPlace);
        fullscreen = on;
    }
    appFullscreen = on;
    updateLayout();
    InvalidateRect(hwnd, NULL, FALSE);
}

static int hitAt(int px, int py) {
    if (px < offX || py < offY || px >= offX + dstW || py >= offY + dstH) return -1;
    int x = (int)((px - offX) * (double)VW / dstW), y = (int)((py - offY) * (double)VH / dstH);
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
            tickShadows();
            tickClouds();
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
        case WM_SYSKEYDOWN:                             /* Alt+Enter: doi toan man hinh */
            if (wp == VK_RETURN) { setFullscreen(!fullscreen); return 0; }
            break;
        case WM_KEYDOWN:
            if (wp == VK_F11) { setFullscreen(!fullscreen); return 0; }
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
    buildShadows();
    buildClouds();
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
    if (fullscreen != appFullscreen) setFullscreen(appFullscreen);   /* theo lua chon chung (F11 o man khac) */
    ShowWindow(hwnd, (!fullscreen && IsZoomed(hwnd)) ? SW_SHOWMAXIMIZED : SW_SHOW);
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
    soundPlay(SND_START);
    return chosen;                                  /* cua so van hien: xem guiLobbyHide / guiLobbyWindow */
}

void guiLobbyHide(void) {
    if (hwnd) ShowWindow(hwnd, SW_HIDE);
    HWND con = GetConsoleWindow();
    if (con) { ShowWindow(con, SW_SHOW); SetForegroundWindow(con); }
}

void guiLobbyShow(void) {
    if (!hwnd) createWindow();
    if (!hwnd) return;
    HWND con = GetConsoleWindow();
    if (con) ShowWindow(con, SW_HIDE);
    if (fullscreen != appFullscreen) setFullscreen(appFullscreen);
    ShowWindow(hwnd, (!fullscreen && IsZoomed(hwnd)) ? SW_SHOWMAXIMIZED : SW_SHOW);
    SetForegroundWindow(hwnd);
    updateLayout();
}

HWND guiLobbyWindow(void) {
    if (!hwnd) createWindow();
    return hwnd;
}

void guiLobbyToggleFullscreen(void) {
    if (!hwnd) return;
    int on = !fullscreen;
    guiSetFullscreen(hwnd, on, &prevPlace);
    fullscreen = on;
    appFullscreen = on;
}

void guiLobbyShutdown(void) {
    if (hwnd) DestroyWindow(hwnd);
    hwnd = NULL;
    if (upDC) DeleteDC(upDC);
    if (upBmp) DeleteObject(upBmp);
    upDC = NULL;
    upBmp = NULL;
    upK = 0;
    fullscreen = 0;
    if (fb) DeleteDC(fb);
    if (fbBmp) DeleteObject(fbBmp);
    fb = NULL;
    fbBmp = NULL;
    free(bg);
    bg = NULL;
    for (int f = 0; f < DR_FRAMES; f++) { free(drFrame[f]); free(drHeadF[f]); drFrame[f] = drHeadF[f] = NULL; }
    drSpr = NULL;
    for (int a = 0; a < SH_SIZES; a++) for (int k = 0; k < SH_FR; k++) { free(shFrame[a][k].m); shFrame[a][k].m = NULL; }
    HFONT all[] = { fText, fSmall };
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) if (all[i]) DeleteObject(all[i]);
}
