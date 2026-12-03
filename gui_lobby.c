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

#ifdef _MSC_VER
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#endif

#define VW 400                       /* khung pixel ao */
#define VH 225
#define TIMER_ID 1
#define BG_IMAGE L"assets\\sanh-cho.png"

/* bo cuc (toa do pixel ao) */
#define PANEL_X 8
#define PANEL_Y 90
#define PANEL_W 136
#define ITEM_Y0 (PANEL_Y + 20)
#define ITEM_STEP 15
#define ITEM_H 13
#define TITLE_CX 284                 /* tam chu CARO (ben phai, giua trang va lau dai) */
#define TITLE_Y 36

static HWND hwnd;
static int running, chosen;
static const char *const *menuItems;
static int menuN, sel, hoverBtn = -1;
static int lastMX = -1, lastMY = -1;   /* vi tri chuot lan truoc (-1: chua biet, vua hien cua so) */
static int pxs = 3, offX, offY;      /* moi pixel ao = pxs x pxs diem anh that; goc khung trong cua so */
static unsigned *bg;                 /* nen da thu nho VW x VH (0x00RRGGBB) */
static unsigned *fbPix;              /* khung dang ve */
static HBITMAP fbBmp;
static HDC fb;                       /* DC cua khung pixel */
static HFONT fTitle, fText, fSmall;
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

/* ================= nen ================= */
typedef struct { UINT32 ver; void *cb; BOOL noThread; BOOL noCodecs; } GpStartIn;
typedef struct { UINT w, h; INT stride; INT fmt; void *scan0; UINT_PTR reserved; } GpBits;
typedef struct { INT x, y, w, h; } GpRect;

/* Doc PNG/JPG bang GDI+ (goi dong qua gdiplus.dll). Tra ve diem anh BGRA (phai free), NULL neu loi. */
static unsigned char *loadImage(const WCHAR *path, int *w, int *h) {
    WCHAR full[MAX_PATH];
    wcscpy(full, path);
    if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES) {        /* thu canh file .exe */
        DWORD n = GetModuleFileNameW(NULL, full, MAX_PATH);
        while (n > 0 && full[n - 1] != L'\\' && full[n - 1] != L'/') n--;
        full[n] = 0;
        if (wcslen(full) + wcslen(path) + 1 > MAX_PATH) return NULL;
        wcscat(full, path);
        if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES) return NULL;
    }
    HMODULE gp = LoadLibraryW(L"gdiplus.dll");
    if (!gp) return NULL;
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
    unsigned char *out = NULL;
    ULONG_PTR token = 0;
    GpStartIn in = { 1, NULL, FALSE, FALSE };
    if (start && stop && load && getW && getH && lock && unlock && dispose && start(&token, &in, NULL) == 0) {
        void *bmp = NULL;
        UINT iw = 0, ih = 0;
        if (load(full, &bmp) == 0 && bmp && getW(bmp, &iw) == 0 && getH(bmp, &ih) == 0 && iw > 0 && ih > 0 && iw < 10000 && ih < 10000) {
            GpRect r = { 0, 0, (INT)iw, (INT)ih };
            GpBits bits;
            if (lock(bmp, &r, 1, 0x26200A /* 32bpp ARGB */, &bits) == 0) {
                out = (unsigned char *)malloc((size_t)iw * ih * 4);
                if (out)
                    for (UINT y = 0; y < ih; y++)
                        memcpy(out + (size_t)y * iw * 4, (unsigned char *)bits.scan0 + (size_t)y * bits.stride, (size_t)iw * 4);
                *w = (int)iw;
                *h = (int)ih;
                unlock(bmp, &bits);
            }
        }
        if (bmp) dispose(bmp);
        stop(token);
    }
    FreeLibrary(gp);
    return out;
}

static void buildBackground(void) {
    bg = (unsigned *)malloc(sizeof(unsigned) * VW * VH);
    if (!bg) return;
    int iw = 0, ih = 0;
    unsigned char *img = loadImage(BG_IMAGE, &iw, &ih);
    if (img) {                                    /* phu kin khung (cat 2 ben neu khac ti le), lay trung binh tung o */
        double s = fmax((double)VW / iw, (double)VH / ih);
        double cw = VW / s, ch = VH / s, ox = (iw - cw) / 2, oy = (ih - ch) / 2;
        for (int y = 0; y < VH; y++)
            for (int x = 0; x < VW; x++) {
                int x0 = (int)(ox + x / s), x1 = (int)(ox + (x + 1) / s), y0 = (int)(oy + y / s), y1 = (int)(oy + (y + 1) / s);
                if (x1 <= x0) x1 = x0 + 1;
                if (y1 <= y0) y1 = y0 + 1;
                long sr = 0, sg = 0, sb = 0, n = 0;
                for (int j = y0; j < y1 && j < ih; j++)
                    for (int i = x0; i < x1 && i < iw; i++) {
                        const unsigned char *p = img + ((size_t)j * iw + i) * 4;
                        sb += p[0]; sg += p[1]; sr += p[2]; n++;
                    }
                if (!n) n = 1;
                bg[y * VW + x] = RGBX(sr / n, sg / n, sb / n);
            }
        free(img);
    } else {                                      /* khong co anh: troi dem + nui don gian */
        for (int y = 0; y < VH; y++)
            for (int x = 0; x < VW; x++) {
                unsigned c = mixx(RGBX(10, 10, 32), RGBX(90, 36, 70), y / (double)VH);
                int ridge = 150 + (int)(18 * sin(x * 0.05) + 10 * sin(x * 0.13));
                if (y > ridge) c = RGBX(24, 18, 40);
                if ((x * 7919 + y * 104729) % 211 == 0 && y < 120) c = RGBX(220, 220, 255);
                bg[y * VW + x] = c;
            }
    }
}

/* ================= chu CARO + kiem (pixel art) ================= */
static unsigned char titleMask[VH][VW];
static int titleW, titleH;
static int letterL[4], letterR[4];               /* mep trai / phai tung chu (toa do trong mat na) */

static void buildTitleMask(void) {
    static const char *L4[4] = { "C", "A", "R", "O" };
    memset(titleMask, 0, sizeof titleMask);
    int x = 0, maxh = 0;
    for (int i = 0; i < 4; i++) {
        int w, h;
        textMask(L4[i], fTitle, &w, &h);
        int l = VW, r = -1;
        for (int j = 0; j < h; j++)
            for (int k = 0; k < w; k++)
                if (mask[j][k]) { if (k < l) l = k; if (k > r) r = k; }
        if (r < l) continue;
        for (int j = 0; j < h && j < VH; j++)
            for (int k = l; k <= r; k++)
                if (mask[j][k] && x + k - l < VW) titleMask[j][x + k - l] = 1;
        letterL[i] = x;
        letterR[i] = x + r - l;
        x += r - l + 1 + 4;                       /* cach chu 4 diem */
        if (h > maxh) maxh = h;
    }
    titleW = x - 4;
    titleH = maxh;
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
    drawSword(ox - 26, ox + titleW + 16, cy);
    for (int L = 1; L <= 3; L += 2)
        for (int j = cy - 4; j <= cy + 3; j++)
            for (int i = letterL[L]; i <= letterR[L]; i++)
                if (j - oy >= 0 && j - oy < titleH && titleMask[j - oy][i]) {
                    unsigned c = goldAt(j - oy, top, bot);
                    if (i == letterL[L] || !titleMask[j - oy][i - 1]) c = mixx(c, RGBX(255, 255, 255), 0.4);
                    pset(ox + i, j, c);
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
            if ((tick / 8) % 2 == 0)              /* mui ten nhap nhay */
                for (int k = 0; k < 4; k++) vline(x - 6 + k, y + 3 + k, y + ITEM_H - 4 - k, gold);
        } else if (i == hoverBtn) {
            pdim(x, y, w, ITEM_H, 0.6, RGBX(70, 44, 40));
        }
        unsigned tc = on ? RGBX(40, 14, 6) : (i == menuN - 1 ? RGBX(236, 150, 140) : RGBX(244, 232, 208));
        ptext(x + 6, y, menuItems[i], fText, tc, RGBX(8, 6, 12), !on);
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
            ember[i].x = 160 + (er >> 8) % 240;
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
    /* dong trang thai + huong dan, goc duoi ben phai */
    char s1[80], s2[80], line[200];
    snprintf(s1, sizeof s1, tr(S_LOBBY_SOUND), tr(settings.soundOn ? S_ON : S_OFF));
    snprintf(s2, sizeof s2, tr(S_LOBBY_LANG), tr(S_LANG_NAME));
    snprintf(line, sizeof line, "%s   %s", s1, s2);
    int w1 = textWidth(line, fSmall), w2 = textWidth(tr(S_LOBBY_HINT), fSmall);
    int bw = (w1 > w2 ? w1 : w2) + 10;
    pdim(VW - bw - 4, VH - 25, bw, 22, 0.7, RGBX(8, 6, 14));
    ptext(VW - bw + 1, VH - 25, line, fSmall, RGBX(170, 220, 200), RGBX(8, 6, 12), 1);
    ptext(VW - bw + 1, VH - 14, tr(S_LOBBY_HINT), fSmall, RGBX(214, 204, 220), RGBX(8, 6, 12), 1);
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
    fTitle = pixelFont("Palatino Linotype", 42, FW_BLACK);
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
    HFONT all[] = { fTitle, fText, fSmall };
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) if (all[i]) DeleteObject(all[i]);
}
