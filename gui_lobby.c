/* ===================== GUI_LOBBY: sanh cho do hoa kieu pixel art (V3) =====================
 * Moi thu duoc ve tren 1 khung anh pixel ao VW x VH (480 x 270, ti le 16:9 chuan) bang tung diem anh,
 * roi phong len cua so theo boi so NGUYEN (x2, x3, x4 = 1920x1080) va khong lam min -> diem anh vuong,
 * sac canh nhu game phieu luu 16-bit.
 *
 *   - Nen: bau troi trang mau dither Bayer, trang mau co mieng toi, may troi, 3 lop nui suong mu,
 *     Lang Khoi Dau ben trai (thap canh co bay + mai nha sang den am) & Lau dai Hac Long Son ben phai
 *     (cua so nhap nhay, doi bay, cong xanh ma), hiep si ao choang bay + 2 chau duoc lua tien canh.
 *   - Chu CARO giua man hinh: chu khoi vang kim 8 bac + thanh kiem bac dam ngang + Hoa Long du ton
 *     (pixel_dragon.c) nam tren chu "RO" quap luoi kiem (ngu -> mo mat -> ngoi day -> phun lua 4 giay),
 *     ruy-bang do vien vang dung cau gioi thieu.
 *   - Bang menu pixel "SANH CHO" khung da vien kep vang dong co dinh tan goc, icon pixel rieng cho
 *     tung muc, thanh kiem truot vang, va 2 hop trang thai / phim tat o 2 goc duoi.
 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#ifndef WINVER
#define WINVER 0x0501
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

#define VW 480                       /* khung pixel ao 16:9 */
#define VH 270
#define TIMER_ID 1

/* bo cuc (toa do pixel ao) */
#define PANEL_W 176
#define PANEL_X ((VW - PANEL_W) / 2) /* bang menu giua, ngay duoi ruy-bang */
#define PANEL_Y 132
#define TITLE_CX (VW / 2)
#define TITLE_Y 56                   /* phia tren chua cho Hoa Long giang canh quy + sung */
#define TCELL 4                      /* chu CARO: moi o = 4 x 4 diem -> 156 x 44 */

static HWND hwnd;
static int running, chosen;
static const char *const *menuItems;
static int menuN, sel, hoverBtn = -1;
static double slide[16];
static int lastMX = -1, lastMY = -1;
static double fitS = 2;
static int dstW = VW * 2, dstH = VH * 2, offX, offY;
static HDC upDC;
static HBITMAP upBmp;
static int upK;
static int fullscreen;
static WINDOWPLACEMENT prevPlace;
static unsigned *bg;
static unsigned *fbPix;
static HBITMAP fbBmp;
static HDC fb;
static HFONT fText, fHead, fSub, fSmall;
static int itemH = 11, itemTop = 0;
static unsigned tick;
typedef struct { RECT r; int id; } Hit;
static Hit hits[16];
static int hitCount;

/* ================= diem anh ================= */
#define RGBX(r, g, b) (((unsigned)(r) << 16) | ((unsigned)(g) << 8) | (unsigned)(b))
static unsigned mixx(unsigned a, unsigned b, double t) {
    if (t <= 0) return a;
    if (t >= 1) return b;
    int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255;
    int br = (b >> 16) & 255, bgc = (b >> 8) & 255, bb = b & 255;
    return RGBX(ar + (int)((br - ar) * t), ag + (int)((bgc - ag) * t), ab + (int)((bb - ab) * t));
}
static void pset(int x, int y, unsigned c) { if (x >= 0 && y >= 0 && x < VW && y < VH) fbPix[y * VW + x] = c; }
static unsigned pget(int x, int y) { return (x >= 0 && y >= 0 && x < VW && y < VH) ? fbPix[y * VW + x] : 0; }
static void prect(int x, int y, int w, int h, unsigned c) {
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) pset(i, j, c);
}
static void pdim(int x, int y, int w, int h, double a, unsigned c) {
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) pset(i, j, mixx(pget(i, j), c, a));
}
static void hline(int x0, int x1, int y, unsigned c) { for (int x = x0; x <= x1; x++) pset(x, y, c); }
static void vline(int x, int y0, int y1, unsigned c) { for (int y = y0; y <= y1; y++) pset(x, y, c); }

static const unsigned char BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
static unsigned hash2(int x, int y) { unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static unsigned dith(int x, int y, unsigned a, unsigned b, double t) { return (t * 16.0 > BAYER[y & 3][x & 3] + 0.5) ? b : a; }
static void pdith(int x, int y, unsigned c, double a) { if (x >= 0 && y >= 0 && x < VW && y < VH) fbPix[y * VW + x] = dith(x, y, fbPix[y * VW + x], c, a); }

static const WCHAR *Wc(const char *s) {
    static WCHAR buf[4][512];
    static int k;
    k = (k + 1) % 4;
    if (!MultiByteToWideChar(CP_UTF8, 0, s ? s : "", -1, buf[k], 512)) buf[k][0] = 0;
    return buf[k];
}

/* ================= chu pixel ================= */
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
    int mh = sz.cy + 6 < VH ? sz.cy + 6 : VH;
    int mw = sz.cx + 6 < VW ? sz.cx + 6 : VW;
    for (int y = 0; y < mh; y++)
        for (int x = 0; x < mw; x++) mask[y][x] = (p[y * VW + x] & 0xFF) > 127;
    SelectObject(m, of);
    SelectObject(m, ob);
    DeleteObject(b);
    DeleteDC(m);
    *w = sz.cx + 4 < VW ? sz.cx + 4 : VW;
    *h = sz.cy + 4 < VH ? sz.cy + 4 : VH;
}

static int textWidth(const char *s, HFONT f) { int w, h; textMask(s, f, &w, &h); return w - 4; }

static void textRows(const char *s, HFONT f, int *top, int *bot) {
    int w, h;
    textMask(s, f, &w, &h);
    *top = h; *bot = 0;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            if (mask[j][i]) { if (j - 2 < *top) *top = j - 2; if (j - 2 > *bot) *bot = j - 2; break; }
    if (*bot < *top) { *top = 0; *bot = 10; }
}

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

/* ================= nen: the gioi fantasy 2 bo (Lang Khoi Dau <-> Lau dai Hac Long Son) ================= */
static unsigned char castleMask[VH][VW];
static int markCastle;
static void bgSet(int x, int y, unsigned c) {
    if (x >= 0 && y >= 0 && x < VW && y < VH) { bg[y * VW + x] = c; if (markCastle) castleMask[y][x] = 1; }
}
static unsigned bgGet(int x, int y) { return (x >= 0 && y >= 0 && x < VW && y < VH) ? bg[y * VW + x] : 0; }
static void bgRect(int x, int y, int w, int h, unsigned c) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) bgSet(i, j, c); }
static void bgHLine(int x0, int x1, int y, unsigned c) { for (int x = x0; x <= x1; x++) bgSet(x, y, c); }
static void bgVLine(int x, int y0, int y1, unsigned c) { for (int y = y0; y <= y1; y++) bgSet(x, y, c); }

#define MOON_X 76
#define MOON_Y 50
#define MOON_R 20

static void bgCloud(int cx, int cy, int w, int h, unsigned body, unsigned rim, unsigned bot) {
    for (int y = cy - h * 2; y <= cy + h; y++)
        for (int x = cx - w * 2; x <= cx + w * 2; x++) {
            int inside = 0;
            for (int k = 0; k < 5 && !inside; k++) {
                double ox = cx + (k - 2) * w * 0.36, r = h * (k == 2 ? 1.35 : (k == 1 || k == 3 ? 1.05 : 0.78)), rx = r * 1.95;
                double dx = (x - ox) / rx, dy = (y - (cy - (k == 2 ? h * 0.32 : 0))) / r;
                if (dx * dx + dy * dy <= 1.0 && y <= cy + h / 2) inside = 1;
            }
            if (inside) bgSet(x, y, y < cy - h * 0.55 ? rim : (y >= cy + h / 2 - 1 ? bot : body));
        }
}

/* Lang Khoi Dau (ben trai): thap canh + 3 mai nha sang den am. */
static void bgVillageLeft(void) {
    unsigned wallDk = RGBX(22, 18, 34), wallLit = RGBX(46, 38, 60), roof = RGBX(56, 28, 42), roofHi = RGBX(92, 46, 56);
    unsigned winGlow = RGBX(255, 206, 86), winHot = RGBX(255, 245, 190);
    int tx = 22, ty = 152, tw = 16, th = 42;
    bgRect(tx, ty, tw, th, wallDk);
    bgVLine(tx, ty, ty + th - 1, wallLit);
    bgVLine(tx + 1, ty, ty + th - 1, RGBX(34, 28, 48));
    for (int k = 0; k < 14; k++) {
        int half = (tw / 2 + 2) * k / 14;
        bgHLine(tx + tw / 2 - half, tx + tw / 2 + half, ty - 14 + k, k < 5 ? roofHi : roof);
        bgSet(tx + tw / 2 - half, ty - 14 + k, RGBX(126, 78, 92));
    }
    bgVLine(tx + tw / 2, ty - 22, ty - 14, RGBX(160, 165, 185));
    static const int H[3][4] = { { 46, 174, 24, 16 }, { 78, 178, 22, 14 }, { 106, 181, 18, 12 } };
    for (int h = 0; h < 3; h++) {
        int hx = H[h][0], hy = H[h][1], hw = H[h][2], hh = H[h][3];
        bgRect(hx, hy, hw, hh, wallDk);
        bgVLine(hx, hy, hy + hh - 1, wallLit);
        int rh = hw / 2 + 1;
        for (int k = 0; k < rh; k++) {
            int span = (hw / 2 + 2) * k / rh;
            bgHLine(hx + hw / 2 - span, hx + hw / 2 + span, hy - rh + k, roof);
            bgSet(hx + hw / 2 - span, hy - rh + k, roofHi);
        }
        bgRect(hx + 5, hy + 5, 4, 4, winGlow); bgSet(hx + 6, hy + 6, winHot);
        if (hw >= 22) { bgRect(hx + hw - 9, hy + 5, 4, 4, winGlow); bgSet(hx + hw - 8, hy + 6, winHot); }
    }
}

/* Lau dai Hac Long Son (ben phai). */
#define CW RGBX(20, 16, 32)
#define CW_RIM RGBX(86, 80, 108)
#define CW_DK RGBX(9, 7, 16)
static void bgWall(int x, int y, int w, int h) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) {
            unsigned c = CW;
            double u = (i - x) / (double)(w > 1 ? w - 1 : 1);
            if (i == x) c = CW_RIM;
            else if (i == x + 1) c = RGBX(44, 38, 62);
            else if (u > 0.48) c = dith(i, j, CW, CW_DK, (u - 0.48) / 0.32);
            if (c == CW && (j - y) % 4 == 3 && ((i + ((j - y) / 4) * 2) % 5) != 0) c = RGBX(13, 10, 22);
            double dk = (j - 144) / 74.0;
            if (dk > 0) c = dith(i, j, c, mixx(c, RGBX(0, 0, 0), 0.6), dk);
            bgSet(i, j, c);
        }
}
static void bgBattlement(int x, int y, int w) {
    for (int i = x; i < x + w; i += 3) {
        if (hash2(i, y) % 5 == 0) continue;
        bgRect(i, y - 2, 2, 2, i == x ? CW_RIM : CW);
    }
}
static void bgSpire(int x, int top, int w, int hgt, int lean) {
    for (int k = 0; k < hgt; k++) {
        double t = k / (double)hgt, half = (w / 2.0 + 1.5) * t;
        double cx = x + w / 2.0 + lean * (1.0 - t);
        int x0 = (int)floor(cx - half), x1 = (int)ceil(cx + half) - 1;
        for (int i = x0; i <= x1; i++)
            bgSet(i, top - hgt + k, i == x0 ? RGBX(106, 92, 122) : (i < cx ? RGBX(56, 36, 66) : RGBX(24, 16, 34)));
    }
}

static const int WIN[][3] = {
    { 366, 130, 0 }, { 366, 148, 0 }, { 366, 166, 0 }, { 442, 154, 0 }, { 442, 170, 0 },
    { 406, 110, 1 }, { 406, 126, 0 }, { 406, 142, 1 }, { 386, 168, 0 }, { 424, 168, 0 },
};

static void bgCastle(void) {
    int base = 206;
    for (int y = 50; y < 210; y++)
        for (int x = 324; x < VW; x++) {
            double dx = (x - 406) / 80.0, dy = (y - 146) / 84.0, d = dx * dx + dy * dy;
            if (d < 1.0) bgSet(x, y, mixx(bgGet(x, y), RGBX(4, 2, 8), 0.42 * (1.0 - d)));
        }
    for (int x = 330; x < VW; x++) {
        int t = 186 + (x - 406) * (x - 406) / 160 + (int)(hash2(x / 3, 5) % 3);
        for (int y = t; y < VH; y++) bgSet(x, y, y <= t ? RGBX(68, 52, 74) : RGBX(12, 9, 20));
    }
    markCastle = 1;
    bgWall(374, 158, 64, base - 158); bgBattlement(374, 158, 64);
    bgWall(360, 120, 14, base - 120); bgSpire(360, 120, 14, 28, 3);
    bgWall(436, 142, 15, base - 142); bgSpire(436, 142, 15, 22, -2);
    bgWall(397, 98, 20, 62);          bgSpire(397, 98, 20, 38, -2);
    bgWall(382, 144, 10, 14);         bgSpire(382, 144, 10, 14, 1);
    bgWall(420, 142, 10, 16);         bgSpire(420, 142, 10, 16, -1);
    bgWall(346, 150, 8, base - 150);  bgSpire(346, 150, 8, 16, 2);
    bgVLine(405, 50, 61, RGBX(140, 134, 158));
    static const char *FLAG[3] = { "#######.", "######..", "####.#.." };
    for (int r = 0; r < 3; r++) for (int c = 0; c < 8; c++)
        if (FLAG[r][c] == '#') bgSet(406 + c, 50 + r, r == 0 ? RGBX(188, 36, 48) : RGBX(128, 22, 34));
    for (int y = base - 16; y < base; y++)
        for (int x = 400; x < 414; x++) {
            int dy = y - (base - 16), dx = x - 407;
            if (dy < 5 && dx * dx > (dy + 2) * 10) continue;
            unsigned c = RGBX(8, 6, 14);
            if (y > base - 7) c = dith(x, y, c, RGBX(56, 180, 124), (y - (base - 7)) / 7.0);
            bgSet(x, y, c);
        }
    markCastle = 0;
}

static void buildBackground(void) {
    bg = (unsigned *)malloc(sizeof(unsigned) * VW * VH);
    if (!bg) return;
    memset(castleMask, 0, sizeof castleMask);
    static const unsigned SKY[] = {
        RGBX(6, 5, 18), RGBX(14, 10, 32), RGBX(30, 16, 50),
        RGBX(64, 24, 62), RGBX(118, 34, 58), RGBX(164, 54, 54)
    };
    const int nSky = 6, horizon = 176;
    for (int y = 0; y < VH; y++)
        for (int x = 0; x < VW; x++) {
            double f = y / (double)horizon * (nSky - 1);
            if (f > nSky - 1.001) f = nSky - 1.001;
            int k = (int)f;
            unsigned c = dith(x, y, SKY[k], SKY[k + 1], f - k);
            double d = sqrt((double)(x - MOON_X) * (x - MOON_X) + (double)(y - MOON_Y) * (y - MOON_Y));
            if (d < MOON_R + 26) c = dith(x, y, c, mixx(c, RGBX(192, 62, 68), 0.50), (MOON_R + 26 - d) / 26.0);
            unsigned h = hash2(x, y);
            if (y < 145 && h % 211 == 0) c = (h >> 8) % 3 ? RGBX(148, 146, 188) : RGBX(246, 238, 214);
            bg[y * VW + x] = c;
        }
    static const int STARS[5][2] = { { 142, 18 }, { 376, 18 }, { 428, 30 }, { 34, 22 }, { 398, 44 } };
    for (int i = 0; i < 5; i++) {
        int sx = STARS[i][0], sy = STARS[i][1];
        bgSet(sx, sy, RGBX(255, 250, 228));
        bgSet(sx - 1, sy, RGBX(160, 152, 196)); bgSet(sx + 1, sy, RGBX(160, 152, 196));
        bgSet(sx, sy - 1, RGBX(160, 152, 196)); bgSet(sx, sy + 1, RGBX(160, 152, 196));
    }
    /* trang mau co mieng toi */
    for (int y = MOON_Y - MOON_R; y <= MOON_Y + MOON_R; y++)
        for (int x = MOON_X - MOON_R; x <= MOON_X + MOON_R; x++) {
            double d = sqrt((double)(x - MOON_X) * (x - MOON_X) + (double)(y - MOON_Y) * (y - MOON_Y));
            if (d > MOON_R) continue;
            unsigned c = dith(x, y, RGBX(246, 198, 166), RGBX(196, 68, 72), (x - MOON_X + y - MOON_Y + MOON_R) / (2.5 * MOON_R));
            if ((x - (MOON_X - 6)) * (x - (MOON_X - 6)) + (y - (MOON_Y - 5)) * (y - (MOON_Y - 5)) < 20 ||
                (x - (MOON_X + 6)) * (x - (MOON_X + 6)) + (y - (MOON_Y + 6)) * (y - (MOON_Y + 6)) < 14)
                c = RGBX(150, 44, 58);
            bgSet(x, y, c);
        }
    bgCloud(56, 60, 36, 5, RGBX(28, 18, 40), RGBX(134, 96, 112), RGBX(56, 22, 42));
    bgCloud(426, 56, 36, 4, RGBX(20, 14, 34), RGBX(62, 46, 76), RGBX(38, 18, 36));
    /* 3 lop nui nhon sac + suong chan nui */
    static const struct { int base, amp, gap; double steep; unsigned c, snow, rim; } M[3] = {
        { 174, 68, 48, 1.45, RGBX(44, 34, 64), RGBX(148, 142, 174), RGBX(86, 72, 108) },
        { 196, 46, 36, 1.75, RGBX(26, 20, 42), RGBX(92, 82, 114),   RGBX(56, 44, 76) },
        { 218, 22, 26, 2.00, RGBX(14, 11, 24), 0,                   RGBX(34, 28, 48) },
    };
    for (int l = 0; l < 3; l++) {
        int top[VW];
        for (int x = 0; x < VW; x++) top[x] = VH;
        for (int pk = -2; pk * M[l].gap < VW + 2 * M[l].gap; pk++) {
            unsigned h = hash2(pk, 31 + l);
            int px = pk * M[l].gap + (int)(h % (unsigned)M[l].gap);
            int ph = M[l].amp / 3 + (int)((h >> 8) % (unsigned)(M[l].amp * 2 / 3 + 1));
            double sl = M[l].steep * (0.82 + ((h >> 16) % 45) / 80.0);
            for (int x = 0; x < VW; x++) {
                int t = M[l].base - ph + (int)(abs(x - px) * sl * (x < px ? 0.95 : 0.78)) + (int)(hash2(x, 31 + l + 7) % 2);
                if (t < top[x]) top[x] = t;
            }
        }
        for (int x = 0; x < VW; x++)
            for (int y = top[x] < 0 ? 0 : top[x]; y < VH; y++) {
                unsigned c = M[l].c;
                int peak = top[x] < M[l].base - M[l].amp / 2;
                if (M[l].snow && peak && y < top[x] + 2 + (int)(hash2(x, 31 + l) % 3)) c = M[l].snow;
                else if (x > 0 && top[x - 1] > top[x] && y < top[x] + 22) c = dith(x, y, M[l].rim, c, (y - top[x]) / 22.0);
                else c = dith(x, y, c, mixx(c, RGBX(4, 2, 10), 0.48), (y - top[x]) / 42.0);
                bg[y * VW + x] = c;
            }
        for (int y = M[l].base - 14; y < M[l].base + 6; y++)
            for (int x = 0; x < VW; x++) {
                double t = 0.34 * (1.0 - fabs(y - (M[l].base - 4)) / 12.0) * (0.55 + 0.45 * sin(x * 0.038 + 31 + l + y * 0.14));
                if (t > 0 && (BAYER[y & 3][x & 3] / 16.0) < t * 0.45) bgSet(x, y, RGBX(104, 118, 146));
            }
    }
    bgVillageLeft();
    bgCastle();
    /* rung thong den + mom da tien canh trai / tuong thanh do phai */
    for (int t = 0; t < 75; t++) {
        unsigned h = hash2(t, 77);
        int x = (int)(h % (VW + 20)) - 10, base = VH - 8 - (int)((h >> 9) % 24), hh = 16 + (int)((h >> 14) % 24);
        if (x > 335 && x < 460 && base < 226) continue;
        for (int k = 0; k < hh; k++) {
            int half = (k * 7 / hh) + ((k % 5) < 2 ? 1 : 0);
            for (int dx = -half; dx <= half; dx++) bgSet(x + dx, base - hh + k, RGBX(9, 8, 18));
        }
    }
    bgRect(0, 248, VW, VH - 248, RGBX(8, 7, 16));
    for (int x = 0; x < 142; x++) {
        int top = (x < 92 ? 222 : 222 + (x - 92) * (x - 92) / 52) + (int)(hash2(x / 4, 19) % 3);
        for (int y = top; y < VH; y++) {
            unsigned c = y == top ? RGBX(86, 78, 102) : (y == top + 1 ? RGBX(48, 42, 64) : RGBX(16, 13, 26));
            if (y > top + 3 && (y % 6 == 0 || ((x + (y / 6) * 5) % 11 == 0))) c = RGBX(10, 8, 18);
            bgSet(x, y, c);
        }
    }
    for (int x = 352; x < VW; x++) {
        int top = (x > 395 ? 226 : 226 + (395 - x) * (395 - x) / 48) + (int)(hash2(x / 4, 29) % 3);
        for (int y = top; y < VH; y++) {
            unsigned c = y == top ? RGBX(80, 68, 86) : (y == top + 1 ? RGBX(44, 36, 54) : RGBX(15, 11, 24));
            if (y > top + 3 && (y % 6 == 0 || ((x + (y / 6) * 5) % 11 == 0))) c = RGBX(9, 7, 16);
            bgSet(x, y, c);
        }
    }
    for (int bx = 428; bx < VW; bx += 14) {
        bgRect(bx, 218, 9, 9, RGBX(22, 18, 34));
        bgHLine(bx, bx + 8, 218, RGBX(86, 74, 96));
        bgVLine(bx, 218, 226, RGBX(62, 52, 74));
    }
}

/* ================= bong rong bay xa + may troi ================= */
#define SH_FR 8
#define SH_SIZES 3
static const int SH_LEN[SH_SIZES] = { 20, 30, 44 };
static struct { int w, h; unsigned char *m; int ex, ey; } shFrame[SH_SIZES][SH_FR];

static void shadowShape(int len, double f, int *w, int *h, unsigned char **out, int *ex, int *ey) {
    int W = len + 6, H = (int)(len * 0.9) + 6;
    double cx = W / 2.0, cy = H / 2.0, L = len;
    #define SP(u, v) { (LONG)(cx + (u) * L), (LONG)(cy + (v) * L) }
    POINT body[] = { SP(0.22, -0.03), SP(0.10, -0.06), SP(-0.08, -0.05), SP(-0.16, -0.01), SP(-0.08, 0.04), SP(0.10, 0.045), SP(0.22, 0.02) };
    POINT neck[] = { SP(0.18, -0.03), SP(0.30, -0.08), SP(0.40, -0.10), SP(0.47, -0.09), SP(0.52, -0.065), SP(0.45, -0.05), SP(0.36, -0.045), SP(0.26, 0.00), SP(0.18, 0.03) };
    POINT horn[] = { SP(0.40, -0.10), SP(0.34, -0.17), SP(0.43, -0.10) };
    POINT tail[14];
    for (int i = 0; i < 7; i++) {
        double t = i / 6.0, u = -0.12 - 0.40 * t, v = 0.03 * sin(t * 5.0 + f) + 0.02 * t, th = 0.035 * (1 - t) + 0.004;
        tail[i] = (POINT)SP(u, v - th);
        tail[13 - i] = (POINT)SP(u, v + th);
    }
    POINT spade[] = { SP(-0.50, 0.04), SP(-0.58, 0.00), SP(-0.56, 0.08) };
    double a = -0.03;
    POINT wing[] = { SP(0.12, a), SP(0.10, a - 0.20 * f), SP(-0.02, a - 0.38 * f), SP(-0.20, a - 0.40 * f),
                     SP(-0.14, a - 0.26 * f), SP(-0.20, a - 0.22 * f), SP(-0.12, a - 0.12 * f), SP(-0.16, a - 0.06 * f), SP(-0.06, a) };
    POINT wing2[] = { SP(0.16, a), SP(0.18, a - 0.16 * f), SP(0.08, a - 0.30 * f), SP(0.00, a - 0.24 * f), SP(0.04, a) };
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
    *ex = (int)(cx + 0.44 * L); *ey = (int)(cy - 0.08 * L);
}

static void buildShadows(void) {
    for (int s = 0; s < SH_SIZES; s++)
        for (int k = 0; k < SH_FR; k++) {
            double f = sin(k * 2 * 3.14159265 / SH_FR);
            if (f < 0) f *= 0.6;
            shadowShape(SH_LEN[s], f, &shFrame[s][k].w, &shFrame[s][k].h, &shFrame[s][k].m, &shFrame[s][k].ex, &shFrame[s][k].ey);
        }
}

#define N_PUFF 16
static struct { double x; int y, w, h, layer; unsigned seed; } puff[N_PUFF];

static void buildClouds(void) {
    for (int i = 0; i < N_PUFF; i++) {
        unsigned h = hash2(i, 401);
        int front = i >= 10;
        puff[i].layer = front;
        puff[i].x = (double)(h % (VW + 80)) - 40;
        puff[i].y = front ? 114 + (int)((h >> 9) % 28) : 92 + (int)((h >> 9) % 44);
        puff[i].w = front ? 22 + (int)((h >> 14) % 18) : 16 + (int)((h >> 14) % 22);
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

static int cloudIn(int i, int x, int y) {
    int cx = (int)puff[i].x, cy = puff[i].y, w = puff[i].w, hh = puff[i].h;
    if (y > cy + hh / 2) return 0;
    for (int k = 0; k < 5; k++) {
        unsigned hk = hash2((int)puff[i].seed % 9973, k);
        double ox = cx + (k - 2) * w * 0.38, r = hh * (0.75 + (hk % 60) / 100.0) * (k == 2 ? 1.35 : 1.0);
        double rx = r * 1.9;
        double dx = (x - ox) / rx, dy = (y - (cy - (k == 2 ? hh * 0.3 : 0))) / r;
        if (dx * dx + dy * dy <= 1.0) return 1;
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
                if (!layer && x >= 0 && y >= 0 && x < VW && y < VH && castleMask[y][x]) continue;
                if (layer && ((x + y) & 1)) continue;
                unsigned c;
                if (!cloudIn(i, x - 1, y - 2) || !cloudIn(i, x, y - 1)) c = layer ? RGBX(124, 108, 136) : RGBX(98, 82, 114);
                else if (!cloudIn(i, x, y + 2)) c = layer ? RGBX(62, 30, 48) : RGBX(52, 24, 42);
                else c = layer ? RGBX(72, 58, 88) : RGBX(50, 38, 66);
                pset(x, y, c);
            }
    }
}

#define N_SHADOW 5
static struct { double x, y, vx, ph, fr; int size; } shd[N_SHADOW] = {
    { 50, 128, 0.16, 0.0, 0, 0 }, { 370, 108, -0.12, 1.3, 3, 0 }, { 110, 104, 0.22, 2.1, 5, 1 },
    { 410, 132, -0.20, 0.7, 2, 1 }, { 260, 138, -0.09, 4.0, 1, 0 },
};

static void tickShadows(void) {
    for (int i = 0; i < N_SHADOW; i++) {
        shd[i].x += shd[i].vx;
        shd[i].ph += 0.03;
        shd[i].fr += 0.18 + 0.04 * (SH_SIZES - shd[i].size);
        int w = SH_LEN[shd[i].size] + 6;
        if (shd[i].vx > 0 && shd[i].x > VW + w) shd[i].x = -w;
        if (shd[i].vx < 0 && shd[i].x < -w) shd[i].x = VW + w;
    }
}

static void drawShadows(void) {
    static const double ALPHA[SH_SIZES] = { 0.62, 0.78, 0.90 };
    for (int i = 0; i < N_SHADOW; i++) {
        int sz = shd[i].size, k = ((int)shd[i].fr) % SH_FR;
        if (!shFrame[sz][k].m) continue;
        int W = shFrame[sz][k].w, H = shFrame[sz][k].h, flip = shd[i].vx < 0;
        int x0 = (int)shd[i].x - W / 2, y0 = (int)(shd[i].y + 2 * sin(shd[i].ph)) - H / 2;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                if (shFrame[sz][k].m[y * W + (flip ? W - 1 - x : x)])
                    pset(x0 + x, y0 + y, mixx(pget(x0 + x, y0 + y), RGBX(6, 3, 10), ALPHA[sz]));
        if (sz == SH_SIZES - 1) {
            int ex = flip ? W - 1 - shFrame[sz][k].ex : shFrame[sz][k].ex;
            pset(x0 + ex, y0 + shFrame[sz][k].ey, RGBX(255, 60, 40));
        }
    }
}

/* ================= canh song dong: lau dai, lang, hiep si, chau duoc lua ================= */
static void drawWorldLife(void) {
    /* co vuong quoc bay o thap canh ben trai + den long lap loe */
    int wv = (int)(tick / 6) % 2;
    prect(31, 130 + wv, 6, 3, RGBX(56, 130, 235));
    prect(31, 131 + wv, 5, 1, RGBX(250, 204, 21));
    unsigned lfl = hash2(1, (int)(tick / 5));
    double lf = 0.72 + 0.28 * ((lfl % 100) / 100.0);
    prect(28, 160, 3, 5, mixx(RGBX(140, 80, 24), RGBX(255, 210, 90), lf));
    pset(29, 161, RGBX(255, 248, 200));

    /* cua so ma o lau dai Hac Long Son nhap nhay */
    for (int i = 0; i < (int)(sizeof WIN / sizeof WIN[0]); i++) {
        unsigned h = hash2(i, (int)(tick / 6));
        double fl = 0.55 + 0.45 * ((h % 100) / 100.0);
        if (h % 17 == 0) fl = 0.15;
        unsigned c = WIN[i][2] ? RGBX(255, 64, 52) : RGBX(110, 255, 176);
        unsigned c2 = WIN[i][2] ? RGBX(160, 22, 26) : RGBX(46, 156, 104);
        prect(WIN[i][0], WIN[i][1], 2, 2, mixx(RGBX(10, 10, 16), c, fl));
        prect(WIN[i][0], WIN[i][1] + 2, 2, 1, mixx(RGBX(10, 10, 16), c2, fl));
        if (fl > 0.8) {
            pset(WIN[i][0] - 1, WIN[i][1] + 1, mixx(pget(WIN[i][0] - 1, WIN[i][1] + 1), c2, 0.35));
            pset(WIN[i][0] + 2, WIN[i][1] + 1, mixx(pget(WIN[i][0] + 2, WIN[i][1] + 1), c2, 0.35));
        }
    }
    /* doi bay vong quanh thap giua */
    for (int b = 0; b < 6; b++) {
        double a = tick * 0.035 + b * 1.05, r = 24 + 7 * sin(b * 2.3 + tick * 0.01);
        int x = 407 + (int)(r * cos(a)), y = 78 + (int)(r * 0.35 * sin(a)) + (b % 3) * 3;
        int up = ((tick / 3) + b) % 2;
        unsigned c = RGBX(10, 6, 16);
        pset(x, y, c);
        pset(x - 1, y - up, c); pset(x + 1, y - up, c);
        pset(x - 2, y - 1 + up, c); pset(x + 2, y - 1 + up, c);
    }
    /* suong ma troi cham qua chan nui */
    for (int y = 200; y < 224; y++)
        for (int x = 0; x < VW; x++) {
            double t = 0.32 * (1.0 - fabs(y - 212) / 13.0) * (0.5 + 0.5 * sin((x + tick * 0.4) * 0.04 + sin(y * 0.3 + tick * 0.02)));
            if (t > 0 && (BAYER[y & 3][x & 3] / 16.0) < t) pset(x, y, mixx(pget(x, y), RGBX(110, 146, 148), 0.28));
        }
}

/* Hiep si (sprite chuan tu assets/nhan-vat.png) dung tren mom da ben trai, ao choang xanh bay trong gio. */
static void drawHeroKnight(void) {
    static const unsigned PAL[22] = {
        0x181020, 0x262C4E, 0xECB888, 0x81654A, 0xC1966F, 0x2864C8, 0xC3D2EA, 0x96A2B4,
        0x69717D, 0x3054A8, 0xE8B838, 0x9CA7BB, 0x545A64, 0xCEE0F0, 0xECFFFF, 0x7A4E30,
        0x213A75, 0x8892A2, 0x494F57, 0x525963, 0x393E45, 0x1E1830
    };
    static const char *const SPR[29] = {
        "............0.............", "............11.00.........", ".........0..11010..0......",
        "........010011111.010.....", "........1111111111111.....", "........1111111111111.....",
        ".......011111111111110....", "........0111111111111.....", "........0121132212411.....",
        "........0121222222411.....", "........0122552252411.....", "........0122552252411.....",
        "..........2222222240......", ".......0002222222240000...", "......06778222222227788...",
        "......06778777777777788...", "......06778779999777788...", "......06887779AA9778688...",
        "......06887779AA9778688...", "......06887779AA9778688...", "......AAAAAAA9999AAABCC...",
        ".....0AAAA7779999778BCC0..", "....0DEF997779999778GGG0..", "...0DED999H8899998I99GGG0.",
        "..0DDD9999H88I9988I99GGGG.", ".0DED99999JJJK99JJJK9GGGG0", "0DED000000JJJK00JJJK00000.",
        ".ED0......0000LL0000......", "..0.......................",
    };
    int ox = 60, oy = 194;
    /* ao choang xanh bay trong gio dem */
    for (int k = 0; k < 12; k++) {
        int wave = (int)floor(sin(k * 0.45 - tick * 0.18) * 1.8 + 0.5);
        int cy = oy + 11 + k, xStart = ox + 3 - k / 2 + wave;
        for (int x = xStart; x <= ox + 7; x++)
            pset(x, cy, x == xStart ? RGBX(20, 32, 74) : (x == xStart + 1 ? RGBX(96, 165, 250) : RGBX(44, 92, 192)));
    }
    /* vien toi 1 diem quanh nhan vat */
    for (int y = 0; y < 29; y++)
        for (int x = 0; x < 26; x++) {
            if (SPR[y][x] != '.') continue;
            int nb = (x > 0 && SPR[y][x - 1] != '.') || (x < 25 && SPR[y][x + 1] != '.') ||
                     (y > 0 && SPR[y - 1][x] != '.') || (y < 28 && SPR[y + 1][x] != '.');
            if (nb) pset(ox + x, oy + y, RGBX(14, 10, 22));
        }
    for (int y = 0; y < 29; y++)
        for (int x = 0; x < 26; x++) {
            char ch = SPR[y][x];
            if (ch == '.') continue;
            int idx = (ch >= '0' && ch <= '9') ? (ch - '0') : (10 + ch - 'A');
            if (idx < 0 || idx >= 22) continue;
            unsigned c = PAL[idx];
            if (x < 8) c = mixx(c, RGBX(255, 168, 72), 0.16);   /* anh lua duoc hat sang vai trai */
            pset(ox + x, oy + y, c);
        }
}

/* Chau duoc lua tien canh lap loe + quang sang cam dither Bayer. */
static void drawBrazier(int cx, int baseY, int phase) {
    double pulse = 0.88 + 0.12 * sin(tick * 0.28 + phase * 2.1);
    for (int dy = -26; dy <= 16; dy++)
        for (int dx = -28; dx <= 28; dx++) {
            double d = sqrt((double)(dx * dx + dy * dy));
            if (d < 26.0) {
                double t = 1.0 - d / 26.0;
                pdith(cx + dx, baseY - 10 + dy, RGBX(255, 130, 36), t * t * 0.42 * pulse);
            }
        }
    prect(cx - 5, baseY - 6, 11, 6, RGBX(32, 28, 42));
    vline(cx - 5, baseY - 6, baseY - 1, RGBX(62, 54, 74));
    prect(cx - 7, baseY - 10, 15, 4, RGBX(42, 36, 48));
    hline(cx - 8, cx + 8, baseY - 10, RGBX(118, 92, 68));
    static const char *const FL[3][7] = {
        { "....o....", "...oYo...", "..oYYYo..", ".oYWWYo..", ".rYWWYYr.", "rrYYYYYrr", ".rrrrrrr." },
        { "...o.....", "...oYo...", "..oYYYo..", "..oYWWYo.", ".rYYWWYr.", "rrYYYYYrr", ".rrrrrrr." },
        { ".....o...", "...oYo...", "..oYYYo..", ".oYWWYo..", ".rYWWYYr.", "rrYYYYYrr", ".rrrrrrr." },
    };
    int f = ((int)(tick / 3) + phase) % 3;
    for (int r = 0; r < 7; r++)
        for (int c = 0; c < 9; c++) {
            char ch = FL[f][r][c];
            if (ch == '.') continue;
            unsigned col = ch == 'W' ? RGBX(255, 252, 224) : (ch == 'Y' ? RGBX(255, 214, 76) :
                           (ch == 'o' ? RGBX(255, 132, 34) : RGBX(204, 52, 32)));
            pset(cx - 4 + c, baseY - 18 + r, col);
        }
}

/* ================= chu CARO + kiem + Hoa Long V3 ================= */
static unsigned char titleMask[VH][VW];
#define DR_FRAMES 32
static unsigned *drFrame[DR_FRAMES];
static unsigned *drHeadF[DR_FRAMES];
static int drSleep[DR_FRAMES];
static double drFire[DR_FRAMES];
static unsigned *drSpr;
static int drW, drH, drX, drY;
static DWORD drStartTick;
static int titleW, titleH;
static int letterL[4], letterR[4];

static const char *const GLYPH[4][11] = {
    { "..#####..", ".#######.", "###...###", "##.......", "##.......", "##.......",
      "##.......", "##.......", "###...###", ".#######.", "..#####.." },
    { "...###...", "..#####..", ".###.###.", ".##...##.", "###...###", "##.....##",
      "#########", "#########", "##.....##", "##.....##", "##.....##" },
    { "#######..", "########.", "##....###", "##.....##", "##....###", "########.",
      "#######..", "##..###..", "##...###.", "##....###", "##.....##" },
    { "..#####..", ".#######.", "###...###", "##.....##", "##.....##", "##.....##",
      "##.....##", "##.....##", "###...###", ".#######.", "..#####.." },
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
        x += 9 * TCELL + TCELL;
    }
    titleW = x - TCELL;
    titleH = 11 * TCELL;
}

static unsigned goldAt(int j, int top, int bot) {
    static const unsigned G[] = {
        RGBX(255, 252, 214), RGBX(255, 232, 140), RGBX(252, 200, 76), RGBX(238, 166, 48),
        RGBX(255, 216, 108), RGBX(214, 134, 30),  RGBX(172, 94, 22),  RGBX(126, 62, 16)
    };
    int n = (int)(sizeof G / sizeof G[0]);
    int k = (int)((j - top) * n / (double)(bot - top + 1));
    return G[k < 0 ? 0 : (k >= n ? n - 1 : k)];
}

static void drawSword(int x0, int x1, int cy) {
    unsigned ol = RGBX(18, 14, 24), hi = RGBX(250, 252, 255), mid = RGBX(196, 208, 224), lo = RGBX(108, 118, 138);
    for (int x = x0 + 22; x <= x1 - 7; x++) {
        pset(x, cy - 3, ol); pset(x, cy - 2, hi); pset(x, cy - 1, mid);
        pset(x, cy, (x % 10 == 0) ? RGBX(96, 212, 240) : mid);
        pset(x, cy + 1, lo); pset(x, cy + 2, ol);
    }
    for (int k = 0; k < 8; k++) {
        int x = x1 - 6 + k, a = 2 - k / 3;
        if (a < 0) a = 0;
        vline(x, cy - a - 1, cy + a, ol);
        if (a > 0) vline(x, cy - a, cy + a - 1, k < 4 ? hi : mid);
    }
    for (int y = cy - 11; y <= cy + 11; y++) {
        pset(x0 + 18, y, ol); pset(x0 + 19, y, RGBX(255, 220, 108));
        pset(x0 + 20, y, RGBX(204, 138, 36)); pset(x0 + 21, y, ol);
    }
    prect(x0 + 17, cy - 13, 6, 3, RGBX(236, 174, 52)); prect(x0 + 17, cy + 11, 6, 3, RGBX(198, 128, 28));
    hline(x0 + 16, x0 + 23, cy - 14, ol); hline(x0 + 16, x0 + 23, cy + 14, ol);
    prect(x0 + 18, cy - 1, 4, 3, RGBX(56, 146, 248)); pset(x0 + 18, cy - 1, RGBX(210, 244, 255));
    for (int x = x0 + 6; x <= x0 + 17; x++) {
        pset(x, cy - 2, ol); pset(x, cy + 2, ol);
        for (int y = cy - 1; y <= cy + 1; y++) pset(x, y, ((x + y) % 3) ? RGBX(94, 50, 24) : RGBX(226, 172, 68));
    }
    prect(x0, cy - 3, 6, 7, RGBX(236, 180, 56));
    hline(x0, x0 + 5, cy - 4, ol); hline(x0, x0 + 5, cy + 4, ol); vline(x0 - 1, cy - 3, cy + 3, ol);
    prect(x0 + 1, cy - 1, 3, 3, RGBX(220, 34, 54)); pset(x0 + 1, cy - 1, RGBX(255, 196, 206));
}

static void drawTitle(void) {
    int ox = TITLE_CX - titleW / 2, oy = TITLE_Y;
    int top = 0, bot = titleH - 1, cy = oy + titleH / 2;

    if (!drFrame[0]) {
        double kv = (letterR[3] - letterL[2] + 1) / 240.0;
        int bladeY = 182 + (int)((cy - (oy + top)) / kv + 0.5), sox = 0, soy = 0;
        for (int f = 0; f < DR_FRAMES; f++) {
            DragonPose ps;
            dragonPoseAt(f * DRAGON_CYCLE / DR_FRAMES, &ps);
            drFrame[f] = pixelDragonRenderLayer(kv, bladeY, &ps, DRAGON_BODY, &drW, &drH, &sox, &soy);
            drHeadF[f] = pixelDragonRenderLayer(kv, bladeY, &ps, DRAGON_HEAD, &drW, &drH, &sox, &soy);
            drSleep[f] = ps.rise < 0.05 && ps.eye < 0.5;
            drFire[f] = ps.fire;
        }
        drX = ox + letterL[2] - (int)floor(40.0 * kv + 0.5) - sox;
        drY = oy + top - (int)floor(182.0 * kv + 0.5) - soy;
    }

    DWORD elapsed = drStartTick ? (GetTickCount() - drStartTick) : 0;
    int fr = (int)((elapsed % (DWORD)(DRAGON_CYCLE * 1000)) / (DWORD)(DRAGON_CYCLE * 1000 / DR_FRAMES)) % DR_FRAMES;
    double fi = drFire[fr];

    /* quang anh lua cam tren bau troi khi rong phun lua */
    if (fi > 0.05) {
        for (int y = 0; y < 64; y++)
            for (int x = 86; x < 240; x++) {
                double dx = (x - 164) / 78.0, dy = (y - 27) / 28.0, d = dx * dx + dy * dy;
                if (d < 1.0) pdith(x, y, RGBX(255, 118, 28), (1.0 - d) * (1.0 - d) * 0.48 * fi);
            }
    }

    /* bong do + 2 lop vien chu CARO */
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
                if (pass == 0) pset(ox + i, oy + j, mixx(pget(ox + i, oy + j), RGBX(0, 0, 0), 0.65));
                else pset(ox + i, oy + j, pass == 1 ? RGBX(22, 6, 10) : RGBX(148, 28, 26));
            }
    for (int j = 0; j < titleH; j++)
        for (int i = 0; i < titleW; i++)
            if (titleMask[j][i]) {
                unsigned c = goldAt(j, top, bot);
                if (j == 0 || !titleMask[j - 1][i]) c = RGBX(255, 255, 236);
                else if (i == 0 || !titleMask[j][i - 1]) c = mixx(c, RGBX(255, 255, 255), 0.42);
                else if (j + 1 >= titleH || !titleMask[j + 1][i]) c = RGBX(104, 50, 14);
                if (fi > 0.05 && i < letterR[1] && j < 14) c = mixx(c, RGBX(255, 232, 140), (14 - j) / 26.0 * fi);
                pset(ox + i, oy + j, c);
            }

    /* kiem bac dam ngang (sau A va O) */
    drawSword(ox - 30, ox + titleW + 20, cy);
    for (int L = 1; L <= 3; L += 2)
        for (int j = cy - 4; j <= cy + 3; j++)
            for (int i = letterL[L]; i <= letterR[L]; i++)
                if (j - oy >= 0 && j - oy < titleH && titleMask[j - oy][i]) {
                    unsigned c = goldAt(j - oy, top, bot);
                    if (i == letterL[L] || !titleMask[j - oy][i - 1]) c = mixx(c, RGBX(255, 255, 255), 0.42);
                    pset(ox + i, j, c);
                }

    /* than + canh + duoi + mong quap kiem */
    drSpr = drFrame[fr];
    if (drSpr)
        for (int j = 0; j < drH; j++)
            for (int i = 0; i < drW; i++) {
                unsigned c = drSpr[j * drW + i];
                if (c >> 24) pset(drX + i, drY + j, c & 0xFFFFFF);
            }

    /* ve lai chu R tren cang tay rong (tru dai luoi kiem cho mong quap) */
    for (int j = 0; j < titleH; j++)
        for (int i = letterL[2]; i <= letterR[2]; i++)
            if (titleMask[j][i] && (oy + j < cy - 5 || oy + j > cy + 5)) {
                unsigned c = goldAt(j, top, bot);
                if (j == 0 || !titleMask[j - 1][i]) c = RGBX(255, 255, 236);
                else if (i == letterL[2] || !titleMask[j][i - 1]) c = mixx(c, RGBX(255, 255, 255), 0.42);
                else if (j + 1 >= titleH || !titleMask[j + 1][i]) c = RGBX(104, 50, 14);
                pset(ox + i, oy + j, c);
            }

    /* co + dau + luong lua ve cuoi */
    if (drHeadF[fr])
        for (int j = 0; j < drH; j++)
            for (int i = 0; i < drW; i++) {
                unsigned c = drHeadF[fr][j * drW + i];
                if (c >> 24) pset(drX + i, drY + j, c & 0xFFFFFF);
            }

    /* tan lua sang vang tach roi khi phun lua */
    if (fi > 0.1) {
        for (int k = 0; k < 12; k++) {
            double ph = fmod(k * 0.17 + tick * 0.06, 1.0);
            int sx = (int)(218 - (116 * fi) * ph);
            int sy = (int)(28 - 6 * ph + sin(k * 2.5 + tick * 0.25) * (14 * fi + 5));
            unsigned sc = k % 3 == 0 ? RGBX(255, 244, 186) : (k % 2 ? RGBX(255, 198, 72) : RGBX(246, 108, 36));
            prect(sx, sy, k % 4 == 0 ? 2 : 1, k % 4 == 0 ? 2 : 1, sc);
        }
    }
    /* khoi manh + "z Z" khi ngu */
    if (drSpr && drSleep[fr]) {
        for (int k = 0; k < 6; k++) {
            int ph = (int)((tick / 2 + k * 2) % 10);
            pset(222 - ph / 2 + (int)(sin(ph * 0.7) * 1.2), 46 - ph, mixx(pget(222 - ph / 2, 46 - ph), RGBX(200, 218, 246), 0.55 - ph * 0.04));
        }
        static const char *const Z[2][5] = {
            { "####", "..#.", ".#..", "####", "...." },
            { "#####", "...#.", "..#..", ".#...", "#####" }
        };
        for (int k = 0; k < 2; k++) {
            int ph = (int)((tick + k * 9) % 20);
            int zx = 220 - k * 9 - ph / 3, zy = 36 - k * 8 - ph / 2;
            int big = k == 1, rows = big ? 5 : 4, cols = big ? 5 : 4;
            unsigned zc = mixx(RGBX(240, 246, 255), pget(zx, zy), ph / 34.0);
            for (int r = 0; r < rows; r++)
                for (int c2 = 0; c2 < cols; c2++)
                    if (Z[big][r][c2] == '#') { pset(zx + c2 + 1, zy + r + 1, RGBX(16, 10, 26)); pset(zx + c2, zy + r, zc); }
        }
    }
}

/* ================= bang menu + icon pixel + ruy-bang ================= */
static void addHit(int x, int y, int w, int h, int id) {
    if (hitCount < 16) {
        RECT r = { x, y, x + w, y + h };
        hits[hitCount].r = r;
        hits[hitCount].id = id;
        hitCount++;
    }
}

static void ornatePixelFrame(int x, int y, int w, int h) {
    unsigned ol = RGBX(12, 8, 16), goldHi = RGBX(255, 232, 136), gold = RGBX(232, 174, 62), goldDk = RGBX(134, 82, 24);
    pdim(x + 2, y + 3, w, h, 0.55, RGBX(0, 0, 0));
    pdim(x + 2, y + 2, w - 4, h - 4, 0.84, RGBX(12, 10, 22));
    hline(x + 3, x + w - 4, y - 1, ol); hline(x + 3, x + w - 4, y + h, ol);
    vline(x - 1, y + 3, y + h - 4, ol); vline(x + w, y + 3, y + h - 4, ol);
    hline(x + 3, x + w - 4, y, goldHi); hline(x + 3, x + w - 4, y + h - 1, goldDk);
    vline(x, y + 3, y + h - 4, gold);   vline(x + w - 1, y + 3, y + h - 4, goldDk);
    pset(x + 1, y + 1, gold); pset(x + 2, y + 1, goldHi); pset(x + 1, y + 2, goldDk);
    pset(x + w - 2, y + 1, gold); pset(x + w - 3, y + 1, goldHi); pset(x + w - 2, y + 2, goldDk);
    pset(x + 1, y + h - 2, gold); pset(x + 2, y + h - 2, goldHi); pset(x + 1, y + h - 3, goldDk);
    pset(x + w - 2, y + h - 2, gold); pset(x + w - 3, y + h - 2, goldHi); pset(x + w - 2, y + h - 3, goldDk);
    hline(x + 4, x + w - 5, y + 2, goldDk); hline(x + 4, x + w - 5, y + h - 3, goldDk);
    vline(x + 2, y + 4, y + h - 5, goldDk); vline(x + w - 3, y + 4, y + h - 5, goldDk);
    /* 4 dinh tan vang o goc */
    int rv[4][2] = { { x + 4, y + 4 }, { x + w - 5, y + 4 }, { x + 4, y + h - 5 }, { x + w - 5, y + h - 5 } };
    for (int i = 0; i < 4; i++) { pset(rv[i][0], rv[i][1], goldHi); pset(rv[i][0] + 1, rv[i][1] + 1, goldDk); }
}

#define SLIDE 21
static void tickMenu(void) {
    for (int i = 0; i < menuN && i < 16; i++) {
        double t = i == sel ? SLIDE : 0;
        slide[i] += (t - slide[i]) * 0.45;
        if (fabs(t - slide[i]) < 0.3) slide[i] = t;
    }
}

static void miniSword(int x, int cy) {
    unsigned ol = RGBX(28, 16, 12), g1 = RGBX(255, 224, 112), g2 = RGBX(188, 118, 28);
    prect(x, cy - 1, 2, 3, g1); pset(x + 1, cy + 1, g2);
    pset(x - 1, cy, ol); hline(x, x + 1, cy - 2, ol); hline(x, x + 1, cy + 2, ol);
    hline(x + 2, x + 3, cy, RGBX(110, 60, 24));
    pset(x + 2, cy - 1, ol); pset(x + 3, cy - 1, ol); pset(x + 2, cy + 1, ol); pset(x + 3, cy + 1, ol);
    vline(x + 4, cy - 3, cy + 3, g1); vline(x + 5, cy - 3, cy + 3, g2);
    pset(x + 4, cy - 4, ol); pset(x + 5, cy - 4, ol); pset(x + 4, cy + 4, ol); pset(x + 5, cy + 4, ol);
    for (int i = x + 6; i <= x + 15; i++) {
        pset(i, cy - 2, ol); pset(i, cy - 1, RGBX(250, 252, 255));
        pset(i, cy, RGBX(190, 200, 218)); pset(i, cy + 1, ol);
    }
    pset(x + 16, cy - 1, RGBX(190, 200, 218)); pset(x + 16, cy, RGBX(120, 130, 150));
    pset(x + 16, cy - 2, ol); pset(x + 16, cy + 1, ol); pset(x + 17, cy - 1, ol); pset(x + 17, cy, ol);
}

static void drawMenuIcon(int x, int y, int idx) {
    switch (idx) {
        case 0: /* Van moi: ngoi sao / kiem nho */
            prect(x + 2, y + 1, 3, 5, RGBX(250, 204, 21));
            prect(x + 1, y + 2, 5, 3, RGBX(250, 204, 21));
            pset(x + 3, y + 3, RGBX(255, 250, 224));
            break;
        case 1: /* Cot truyen: trang mau */
            prect(x + 1, y + 1, 5, 5, RGBX(220, 48, 56));
            pset(x + 2, y + 2, RGBX(255, 140, 130));
            pset(x + 5, y + 1, RGBX(16, 12, 24));
            break;
        case 2: /* Tai van: ruong */
            prect(x, y + 1, 7, 5, RGBX(170, 114, 54));
            hline(x, x + 6, y + 3, RGBX(246, 198, 84));
            pset(x + 3, y + 3, RGBX(255, 245, 200));
            break;
        case 3: /* Lich su: cup vang */
            prect(x + 1, y, 5, 3, RGBX(246, 198, 84));
            vline(x + 3, y + 3, y + 5, RGBX(204, 142, 42));
            hline(x + 1, x + 5, y + 6, RGBX(246, 198, 84));
            break;
        case 4: /* Cai dat: banh rang */
            prect(x + 2, y + 1, 3, 5, RGBX(164, 178, 198));
            prect(x + 1, y + 2, 5, 3, RGBX(164, 178, 198));
            pset(x + 3, y + 3, RGBX(18, 14, 28));
            break;
        default: /* Thoat: canh cua */
            prect(x + 1, y, 5, 7, RGBX(224, 114, 108));
            prect(x + 2, y + 1, 3, 6, RGBX(32, 16, 22));
            pset(x + 4, y + 4, RGBX(255, 196, 140));
            break;
    }
}

static void drawMenu(void) {
    static int measuredLang = -1;
    if (measuredLang != (int)settings.lang) {
        int t0 = 99, b0 = 0;
        for (int i = 0; i < menuN; i++) {
            int t, b;
            textRows(menuItems[i], fText, &t, &b);
            if (t < t0) t0 = t;
            if (b > b0) b0 = b;
        }
        itemTop = t0;
        itemH = b0 - t0 + 1;
        measuredLang = (int)settings.lang;
    }
    int step = 17, iy0 = PANEL_Y + 13;
    int ph = (iy0 - PANEL_Y) + menuN * step + 7;
    ornatePixelFrame(PANEL_X, PANEL_Y, PANEL_W, ph);

    /* nhan "SANH CHO" / "LOBBY" o vien tren */
    const char *title = tr(S_LOBBY_TITLE);
    int ht, hb;
    textRows(title, fHead, &ht, &hb);
    int hw = textWidth(title, fHead) + 20;
    if (hw < 80) hw = 80;
    int hx = VW / 2 - hw / 2, hy = PANEL_Y - 8;
    prect(hx, hy, hw, 16, RGBX(48, 18, 22));
    hline(hx + 1, hx + hw - 2, hy - 1, RGBX(255, 228, 128));
    hline(hx + 1, hx + hw - 2, hy + 16, RGBX(146, 92, 28));
    vline(hx - 1, hy, hy + 15, RGBX(232, 174, 62));
    vline(hx + hw, hy, hy + 15, RGBX(232, 174, 62));
    pset(hx - 3, hy + 7, RGBX(255, 228, 128));
    pset(hx + hw + 2, hy + 7, RGBX(255, 228, 128));
    ptextC(VW / 2, hy + (16 - (hb - ht + 1)) / 2 - ht, title, fHead, RGBX(255, 232, 154), RGBX(20, 8, 10), 1);

    /* 6 muc menu: ve muc dang chon sau cung de thanh vang khong bi de */
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < menuN; i++) {
            int on = i == sel;
            if (on != pass) continue;
            int bx = PANEL_X + 9, bw = PANEL_W - 18, bh = 15, iy = iy0 + i * step;
            int ty = iy + (bh - itemH) / 2 - itemTop;
            if (on) {
                for (int j = 0; j < bh; j++)
                    hline(bx, bx + bw - 1, iy + j, mixx(RGBX(255, 238, 152), RGBX(232, 168, 54), j / (double)bh));
                hline(bx + 1, bx + bw - 2, iy, RGBX(255, 252, 224));
                hline(bx + 1, bx + bw - 2, iy + bh - 1, RGBX(164, 96, 22));
                vline(bx, iy + 1, iy + bh - 2, RGBX(208, 144, 42));
                vline(bx + bw - 1, iy + 1, iy + bh - 2, RGBX(164, 96, 22));
                int dx = i < 16 ? (int)(slide[i] + 0.5) : SLIDE;
                if (dx > 4) miniSword(bx + 5 - (SLIDE - dx), iy + bh / 2);
                ptext(bx + 9 + dx, ty, menuItems[i], fText, RGBX(44, 16, 6), 0, 0);
            } else {
                int ix = PANEL_X + 18;
                drawMenuIcon(ix, iy + 4, i);
                unsigned tc = i == menuN - 1 ? RGBX(242, 154, 146) : RGBX(246, 234, 210);
                ptext(ix + 14, ty, menuItems[i], fText, tc, RGBX(10, 7, 16), 1);
            }
            addHit(bx, iy, bw, step, i);
        }
}

/* ================= tan lua bay ================= */
#define N_EMBER 44
static struct { double x, y, vy, ph; int alive; } ember[N_EMBER];

static void tickEmbers(void) {
    static unsigned er = 5;
    for (int i = 0; i < N_EMBER; i++) {
        if (!ember[i].alive) {
            er = er * 1103515245u + 12345u;
            ember[i].x = 12 + (er >> 8) % (VW - 24);
            ember[i].y = VH + (er >> 20) % 60;
            ember[i].vy = 0.25 + ((er >> 4) % 100) / 180.0;
            ember[i].ph = (er % 628) / 100.0;
            ember[i].alive = 1;
        }
        ember[i].y -= ember[i].vy;
        ember[i].ph += 0.05;
        if (ember[i].y < 76) ember[i].alive = 0;
    }
}

static void drawEmbers(void) {
    for (int i = 0; i < N_EMBER; i++) {
        int x = (int)(ember[i].x + sin(ember[i].ph) * 3.0), y = (int)ember[i].y;
        double f = (y - 76) / (double)(VH - 76);
        pset(x, y, f > 0.5 ? RGBX(255, 224, 116) : RGBX(255, 136, 44));
    }
}

static void cornerBox(int x, int y, int w, int h) {
    pdim(x, y, w, h, 0.78, RGBX(10, 8, 18));
    hline(x + 1, x + w - 2, y, RGBX(116, 86, 52));
    hline(x + 1, x + w - 2, y + h - 1, RGBX(86, 64, 42));
    vline(x, y + 1, y + h - 2, RGBX(116, 86, 52));
    vline(x + w - 1, y + 1, y + h - 2, RGBX(86, 64, 42));
    pset(x + 1, y + 1, RGBX(232, 174, 62));
    pset(x + w - 2, y + 1, RGBX(232, 174, 62));
}

static void drawFrame(void) {
    if (bg) memcpy(fbPix, bg, sizeof(unsigned) * VW * VH);
    hitCount = 0;
    drawClouds(0);
    drawShadows();
    drawClouds(1);
    drawWorldLife();
    drawHeroKnight();
    drawBrazier(26, 222, 0);
    drawBrazier(444, 218, 1);
    drawEmbers();
    drawTitle();

    /* ruy-bang do vien vang dung cau gioi thieu duoi chu CARO */
    {
        const char *sub = tr(S_LOBBY_SUBTITLE);
        int st, sb;
        textRows(sub, fSub, &st, &sb);
        int rw = textWidth(sub, fSub) + 26;
        if (rw > VW - 24) rw = VW - 24;
        int rx = (VW - rw) / 2, ry = 104;
        pdim(rx, ry, rw, 15, 0.86, RGBX(44, 14, 22));
        hline(rx + 2, rx + rw - 3, ry, RGBX(204, 148, 52));
        hline(rx + 2, rx + rw - 3, ry + 14, RGBX(126, 78, 24));
        for (int k = 0; k < 5; k++) {
            pset(rx - k, ry + k, RGBX(134, 82, 24)); pset(rx - k, ry + 14 - k, RGBX(134, 82, 24));
            pset(rx + rw - 1 + k, ry + k, RGBX(134, 82, 24)); pset(rx + rw - 1 + k, ry + 14 - k, RGBX(134, 82, 24));
        }
        ptextC(VW / 2, ry + (15 - (sb - st + 1)) / 2 - st, sub, fSub, RGBX(255, 232, 174), RGBX(16, 8, 14), 1);
    }

    drawMenu();

    /* 2 hop trang thai / huong dan o 2 goc duoi */
    char s1[80], s2[80], h1[200];
    snprintf(s1, sizeof s1, tr(S_LOBBY_SOUND), tr(settings.soundOn ? S_ON : S_OFF));
    snprintf(s2, sizeof s2, tr(S_LOBBY_LANG), tr(S_LANG_NAME));
    snprintf(h1, sizeof h1, "%s", tr(S_LOBBY_HINT));
    char *lines[4];
    int nl = 0;
    for (char *q = h1; q && nl < 4; ) {
        lines[nl++] = q;
        q = strchr(q, '\n');
        if (q) *q++ = 0;
    }
    int lw = textWidth(s1, fSmall), lw2 = textWidth(s2, fSmall);
    if (lw2 > lw) lw = lw2;
    lw += 10;
    if (lw > PANEL_X - 8) lw = PANEL_X - 8;
    int lh = 28, lx = 4, ly = VH - lh - 4;
    cornerBox(lx, ly, lw, lh);
    ptext(lx + 5, ly + 2, s1, fSmall, RGBX(170, 236, 208), RGBX(8, 6, 14), 1);
    ptext(lx + 5, ly + 14, s2, fSmall, RGBX(170, 236, 208), RGBX(8, 6, 14), 1);

    int rw = 0;
    for (int i = 0; i < nl; i++) { int w = textWidth(lines[i], fSmall); if (w > rw) rw = w; }
    rw += 10;
    int maxRW = VW - (PANEL_X + PANEL_W) - 6;
    if (rw > maxRW) rw = maxRW;
    int rh = nl * 11 + 6, rx = VW - rw - 4, ry = VH - rh - 4;
    cornerBox(rx, ry, rw, rh);
    for (int i = 0; i < nl; i++)
        ptext(rx + 5, ry + 3 + i * 11, lines[i], fSmall, RGBX(224, 214, 234), RGBX(8, 6, 14), 1);
}

/* ================= cua so ================= */
static void updateLayout(void) {
    RECT r;
    GetClientRect(hwnd, &r);
    double sx = r.right / (double)VW, sy = r.bottom / (double)VH;
    fitS = sx < sy ? sx : sy;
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
    RECT rt = r, rb = r;
    rt.bottom = offY + dstH / 2;
    rb.top = rt.bottom;
    SetDCBrushColor(mem, RGB(6, 5, 18));
    FillRect(mem, &rt, (HBRUSH)GetStockObject(DC_BRUSH));
    SetDCBrushColor(mem, RGB(8, 7, 16));
    FillRect(mem, &rb, (HBRUSH)GetStockObject(DC_BRUSH));
    int k = (int)ceil(fitS - 1e-6);
    if (dstW == VW * k && dstH == VH * k) {
        SetStretchBltMode(mem, COLORONCOLOR);
        StretchBlt(mem, offX, offY, dstW, dstH, fb, 0, 0, VW, VH, SRCCOPY);
    } else {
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
        case WM_SYSKEYDOWN:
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
            choose(menuN - 1);
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static HFONT pixelFont(const char *face, int size, int weight) {
    return CreateFontW(-size, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       NONANTIALIASED_QUALITY, DEFAULT_PITCH, Wc(face));
}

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
    fText  = pixelFont("Tahoma", 11, FW_BOLD);
    fHead  = pixelFont("Tahoma", 11, FW_BOLD);
    fSub   = pixelFont("Tahoma", 10, FW_BOLD);
    fSmall = pixelFont("Tahoma", 11, FW_NORMAL);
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
    int k = 1;
    while (k < 4 && VW * (k + 1) <= wa.right - wa.left - 60 && VH * (k + 1) <= wa.bottom - wa.top - 80) k++;
    DWORD style = WS_OVERLAPPEDWINDOW;
    RECT r = { 0, 0, VW * k, VH * k };
    AdjustWindowRect(&r, style, FALSE);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    hwnd = CreateWindowW(L"CaroLobbyWindow", Wc(tr(S_LOBBY_WINDOW_TITLE)), style, wa.left + (wa.right - wa.left - ww) / 2,
                         wa.top + (wa.bottom - wa.top - wh) / 2, ww, wh, NULL, NULL, inst, NULL);
    setupCanvas();
}

int guiLobbyRun(const char *const items[], int n) {
    menuItems = items;
    menuN = n;
    sel = 0;
    for (int i = 0; i < 16; i++) slide[i] = (i == sel) ? SLIDE : 0;
    drStartTick = GetTickCount();
    hoverBtn = -1;
    lastMX = lastMY = -1;
    if (!hwnd) createWindow();
    if (!hwnd) return n - 1;
    SetWindowTextW(hwnd, Wc(tr(S_LOBBY_WINDOW_TITLE)));
    HWND con = GetConsoleWindow();
    if (con) ShowWindow(con, SW_HIDE);
    if (fullscreen != appFullscreen) setFullscreen(appFullscreen);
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
    return chosen;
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
    HFONT all[] = { fText, fHead, fSub, fSmall };
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) if (all[i]) DeleteObject(all[i]);
}
