#ifndef WINVER
#define WINVER 0x0501
#endif
/* ===================== GUI_STORY: cua so do hoa cho che do cot truyen =====================
 * Ve bang GDI len 1 anh dem (double buffer) kich thuoc logic LW x LH roi phong theo DPI
 * (SetWorldTransform) nen chu va hinh deu net tren man hinh 100% / 125% / 150%...
 * Moi khung hinh ve lai toan bo (timer ~60 lan/giay) - du nhanh voi GDI va de doc code.
 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501     /* SetDCBrushColor, DC_BRUSH, PrintWindow */
#endif
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <stdlib.h>
#include "gui_lobby.h"
#include "gui_story.h"
#include "story.h"
#include "board.h"
#include "ai.h"
#include "avatar.h"
#include "lang.h"
#include "sound.h"
#include "storage.h"
#include "model.h"

#ifdef _MSC_VER
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#endif

#define LW 1200                 /* kich thuoc logic cua cua so */
#define LH 720
#define TIMER_ID 1
#define WM_AIDONE (WM_APP + 1)
#define TYPE_MS 18              /* hieu ung go chu: ms / ky tu */
#define AI_MIN_MS 450           /* may "suy nghi" it nhat chung nay */

/* ---------------- trang thai ---------------- */
enum { SCR_SELECT, SCR_DIALOG, SCR_MATCH };
enum { DLG_INTRO, DLG_OUTRO };
enum {                          /* nut bam (id) */
    BTN_NONE, BTN_PLAY, BTN_START, BTN_BACK, BTN_NEXT, BTN_REMATCH, BTN_SKIP,
    BTN_CONTINUE, BTN_UNDO, BTN_GIVEUP, BTN_QUIT_YES, BTN_QUIT_NO, BTN_ROW0 = 100
};

static HWND hwnd;
static int running;
static double scale = 1.0;
static int offX, offY;                  /* goc khung LW x LH trong cua so (nam giua khi co gian) */
static int fullscreen;
static WINDOWPLACEMENT prevPlace;
static HDC dc;                  /* DC cua anh dem dang ve */
static HFONT fTitle, fH1, fH2, fBody, fBodyI, fSmall, fBold, fBig, fHand, fNum, fVS;

static int screen;
static int sel;                 /* chuong dang chon (0..19) */
static int hoverBtn = BTN_NONE;
static int mouseX = -1, mouseY = -1;

/* nut bam cua khung hinh vua ve (de bat chuot) */
typedef struct { RECT r; int id; } Hit;
static Hit hits[64];
static int hitCount;

/* loi thoai */
static int dlgMode, dlgChapter, dlgCount, dlgIdx, dlgRight, dlgResult, dlgWon, dlgTimeout;
static StoryLine dlgLines[STORY_INTRO_LINES + 2];
static DWORD dlgLineStart;
static int dlgDone;             /* da het doan thoai (hien nut) */
static char dlgSub[120];

/* tran dau */
static Board bd;
static int curR, curC, hoverR = -1, hoverC = -1;
static long leftMs[2];
static DWORD lastTick, matchStartTick, overTick;
static int matchOver, matchResult, matchTimeout, confirmQuit, undoUsed;
static volatile LONG aiToken;
static int aiBusy;
static HANDLE aiThread;
static char toast[200];
static DWORD toastTick;

/* ---------------- bang mau ---------------- */
static const COLORREF PART_COLOR[STORY_PARTS] = {
    RGB(245, 158, 11), RGB(16, 185, 129), RGB(59, 130, 246), RGB(168, 85, 247)
};
#define C_TEXT RGB(241, 245, 249)
#define C_MUTED RGB(148, 163, 184)
#define C_DIM RGB(100, 116, 139)
#define C_PANEL RGB(15, 23, 42)
#define C_PANEL2 RGB(30, 41, 59)
#define C_LINE RGB(51, 65, 85)
#define C_WIN RGB(34, 197, 94)
#define C_LOSE RGB(239, 68, 68)
#define C_DRAW RGB(250, 204, 21)

/* ================= ve co ban ================= */

static const WCHAR *W(const char *s) {          /* UTF-8 -> UTF-16 (8 bo dem xoay vong) */
    static WCHAR buf[8][1024];
    static int k;
    k = (k + 1) % 8;
    if (!MultiByteToWideChar(CP_UTF8, 0, s ? s : "", -1, buf[k], 1024)) buf[k][0] = 0;
    return buf[k];
}

static COLORREF mix(COLORREF a, COLORREF b, double t) {
    return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t),
               (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t),
               (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t));
}

/* Lam toi canh nen (sau cac khung thong tin): moi mau ve ra bi pha voi mau toi theo ti le nay. */
static double dimAmt;
#define C_NIGHT RGB(8, 12, 24)
static COLORREF dimc(COLORREF c) { return dimAmt > 0 ? mix(c, C_NIGHT, dimAmt) : c; }

static void fill(int x, int y, int w, int h, COLORREF c) {
    RECT r = { x, y, x + w, y + h };
    SetDCBrushColor(dc, dimc(c));
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}

static void vgradient(int x, int y, int w, int h, COLORREF top, COLORREF bottom) {
    for (int i = 0; i < h; i += 2) fill(x, y + i, w, 2, mix(top, bottom, (double)i / h));
}

static void roundBox(int x, int y, int w, int h, int rad, COLORREF bg, COLORREF border, int bw) {
    HPEN pen = bw > 0 ? CreatePen(PS_SOLID, bw, dimc(border)) : (HPEN)GetStockObject(NULL_PEN);
    HGDIOBJ op = SelectObject(dc, pen);
    SetDCBrushColor(dc, dimc(bg));
    HGDIOBJ ob = SelectObject(dc, GetStockObject(DC_BRUSH));
    RoundRect(dc, x, y, x + w + (bw > 0 ? 0 : 1), y + h + (bw > 0 ? 0 : 1), rad, rad);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    if (bw > 0) DeleteObject(pen);
}

static void line(int x1, int y1, int x2, int y2, int width, COLORREF c) {
    LOGBRUSH lb = { BS_SOLID, dimc(c), 0 };
    HPEN pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, width, &lb, 0, NULL);
    HGDIOBJ op = SelectObject(dc, pen);
    MoveToEx(dc, x1, y1, NULL);
    LineTo(dc, x2, y2);
    SelectObject(dc, op);
    DeleteObject(pen);
}

static void ring(int cx, int cy, int rad, int width, COLORREF c) {
    LOGBRUSH lb = { BS_SOLID, dimc(c), 0 };
    HPEN pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID, width, &lb, 0, NULL);
    HGDIOBJ op = SelectObject(dc, pen);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Ellipse(dc, cx - rad, cy - rad, cx + rad, cy + rad);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(pen);
}

static void disc(int cx, int cy, int rad, COLORREF c) {
    HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
    SetDCBrushColor(dc, dimc(c));
    HGDIOBJ ob = SelectObject(dc, GetStockObject(DC_BRUSH));
    Ellipse(dc, cx - rad, cy - rad, cx + rad + 1, cy + rad + 1);
    SelectObject(dc, ob);
    SelectObject(dc, op);
}

static int textW(const char *s, HFONT f) {
    SIZE sz;
    const WCHAR *w = W(s);
    SelectObject(dc, f);
    GetTextExtentPoint32W(dc, w, (int)wcslen(w), &sz);
    return sz.cx;
}

static void text(int x, int y, const char *s, HFONT f, COLORREF c) {
    const WCHAR *w = W(s);
    SelectObject(dc, f);
    SetTextColor(dc, dimc(c));
    SetBkMode(dc, TRANSPARENT);
    TextOutW(dc, x, y, w, (int)wcslen(w));
}

static void textC(int cx, int y, const char *s, HFONT f, COLORREF c) {   /* can giua theo cx */
    text(cx - textW(s, f) / 2, y, s, f, c);
}

/* Chu trong khung, tu xuong dong o dau cach (DrawText cua Windows co the ngat giua chu
 * tieng Viet co dau, vd "qu|an"). h, fmt giu cho de doc; so dong toi da = h / chieu cao dong. */
static void typewriter(int x, int y, int w, const WCHAR *s, int shown, HFONT f, COLORREF c, int lineH, int maxRows);
static void textBox(int x, int y, int w, int h, const char *s, HFONT f, COLORREF c, UINT fmt) {
    TEXTMETRICW tm;
    WCHAR copy[1024];
    (void)fmt;
    SelectObject(dc, f);
    GetTextMetricsW(dc, &tm);
    wcsncpy(copy, W(s), 1023);
    copy[1023] = 0;
    int lineH = tm.tmHeight + 2, rows = h / lineH;
    typewriter(x, y, w, copy, 100000, f, c, lineH, rows < 1 ? 1 : rows);
}

/* Cat chuoi UTF-8 cho vua `maxW` (logic), them "..." neu phai cat. */
static void fitText(char *s, size_t cap, HFONT f, int maxW) {
    if (textW(s, f) <= maxW) return;
    size_t n = strlen(s);
    while (n > 0) {
        do { n--; } while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80);   /* lui ve dau 1 ky tu */
        char tmp[400];
        snprintf(tmp, sizeof tmp, "%.*s...", (int)n, s);
        if (textW(tmp, f) <= maxW) { snprintf(s, cap, "%s", tmp); return; }
    }
}

static void addHit(int x, int y, int w, int h, int id) {
    if (hitCount < (int)(sizeof hits / sizeof hits[0])) {
        RECT r = { x, y, x + w, y + h };
        hits[hitCount].r = r;
        hits[hitCount].id = id;
        hitCount++;
    }
}

/* Nut bam: primary = to mau, nguoc lai la nut vien. */
static void button(int x, int y, int w, int h, const char *label, int id, COLORREF color, int primary, int enabled) {
    int hov = enabled && hoverBtn == id;
    COLORREF bg = primary ? (hov ? mix(color, RGB(255, 255, 255), 0.18) : color) : (hov ? C_PANEL2 : C_PANEL);
    if (!enabled) bg = RGB(40, 48, 62);
    roundBox(x, y, w, h, 14, bg, primary ? bg : (enabled ? color : C_LINE), primary ? 0 : 2);
    COLORREF tc = !enabled ? C_DIM : (primary ? RGB(15, 23, 42) : C_TEXT);
    textC(x + w / 2, y + (h - 24) / 2, label, fBold, tc);
    if (enabled) addHit(x, y, w, h, id);
}

static void chip(int x, int y, const char *s, COLORREF color) {   /* nhan nho bo tron */
    int w = textW(s, fSmall) + 24;
    roundBox(x, y, w, 28, 28, mix(color, C_PANEL, 0.78), color, 1);
    text(x + 12, y + 5, s, fSmall, C_TEXT);
}


/* ---------------- chan dung ---------------- */
enum { PM_NORMAL = AV_NORMAL, PM_DIM = AV_DIM, PM_SHADOW = AV_SHADOW };

/* The chan dung co khung mau (w x h logic, ti le 5:6). Khi dang mo hop hoi (dimAmt > 0) ve kieu toi. */
static void portraitCard(int x, int y, int w, int h, int who, int mode, COLORREF frame) {
    int pad = w / 22 + 3;
    roundBox(x - pad + 4, y - pad + 6, w + 2 * pad, h + 2 * pad, 20, RGB(5, 8, 16), RGB(5, 8, 16), 0);   /* bong do */
    roundBox(x - pad, y - pad, w + 2 * pad, h + 2 * pad, 20, frame, frame, 0);
    avatarDraw(dc, x, y, w, h, who, dimAmt > 0 && mode == PM_NORMAL ? PM_DIM : mode, scale);
}

/* Chu "VS" lon co bong (giua 2 nhan vat). */
static void drawVS(int cx, int y) {
    int wv = textW("V", fVS), ws = textW("S", fVS), x = cx - (wv + ws) / 2;
    text(x + 4, y + 5, "V", fVS, RGB(5, 8, 16));
    text(x + wv + 4, y + 5, "S", fVS, RGB(5, 8, 16));
    text(x, y, "V", fVS, RGB(250, 204, 21));
    text(x + wv, y, "S", fVS, RGB(239, 68, 68));
}

static void namePill(int cx, int y, const char *name, COLORREF color, int active) {
    int w = textW(name, fBold) + 36;
    roundBox(cx - w / 2, y, w, 36, 36, active ? color : C_PANEL2, active ? color : C_LINE, active ? 0 : 1);
    textC(cx, y + 6, name, fBold, active ? RGB(15, 23, 42) : C_MUTED);
}

static COLORREF charColor(int who) {
    static const COLORREF NICE[16] = {      /* mau console -> mau dep hon cho giao dien */
        RGB(148, 163, 184), RGB(96, 165, 250), RGB(74, 222, 128), RGB(45, 212, 191), RGB(248, 113, 113),
        RGB(192, 132, 252), RGB(250, 204, 21), RGB(226, 232, 240), RGB(148, 163, 184), RGB(96, 165, 250),
        RGB(74, 222, 128), RGB(34, 211, 238), RGB(251, 113, 133), RGB(244, 114, 182), RGB(253, 224, 71),
        RGB(241, 245, 249)
    };
    return NICE[storyCharColor(who) & 15];
}

/* ---------------- canh nen theo phan ---------------- */
static unsigned rngState;
static int bgNoBanner;           /* man thi dau: an bang chu trang tri cua canh nen */
static int rnd(int n) { rngState = rngState * 1103515245u + 12345u; return (int)((rngState >> 16) % (unsigned)n); }

static void bgSchool(void) {
    vgradient(0, 0, LW, 520, RGB(250, 240, 215), RGB(236, 220, 186));       /* tuong */
    fill(0, 520, LW, 200, RGB(176, 128, 82));                               /* san go */
    for (int x = 0; x < LW; x += 120) fill(x, 520, 3, 200, RGB(150, 106, 66));
    fill(0, 512, LW, 10, RGB(120, 84, 50));
    roundBox(330, 70, 540, 300, 10, RGB(122, 82, 46), RGB(122, 82, 46), 0);  /* bang den */
    fill(344, 84, 512, 272, RGB(40, 78, 56));
    for (int i = 0; i < 5; i++) {                                           /* hinh caro phan trang tren bang */
        line(400 + i * 34, 120, 400 + i * 34, 256, 2, RGB(170, 200, 180));
        line(366, 154 + i * 34 - 34, 536, 154 + i * 34 - 34, 2, RGB(170, 200, 180));
    }
    line(410, 130, 430, 150, 3, RGB(235, 240, 235)); line(430, 130, 410, 150, 3, RGB(235, 240, 235));
    ring(454, 174, 11, 3, RGB(250, 200, 200));
    text(600, 130, "5 = WIN!", fH1, RGB(225, 235, 228));
    fill(344, 356, 512, 8, RGB(150, 110, 70));                               /* mang phan */
    roundBox(950, 90, 190, 230, 6, RGB(255, 255, 255), RGB(255, 255, 255), 0); /* cua so */
    vgradient(962, 102, 166, 206, RGB(125, 190, 245), RGB(200, 232, 255));
    fill(1043, 102, 4, 206, RGB(255, 255, 255));
    fill(962, 202, 166, 4, RGB(255, 255, 255));
    disc(1000, 150, 22, RGB(255, 255, 255));
    roundBox(60, 120, 150, 200, 8, RGB(214, 196, 160), RGB(214, 196, 160), 0); /* bang tin */
    fill(80, 140, 60, 70, RGB(255, 236, 153)); fill(150, 150, 44, 54, RGB(186, 230, 253));
    fill(90, 230, 90, 66, RGB(254, 202, 202));
}

static void bgPark(void) {
    vgradient(0, 0, LW, 470, RGB(125, 196, 252), RGB(224, 242, 254));
    disc(1040, 110, 46, RGB(253, 230, 138));
    disc(1040, 110, 36, RGB(254, 240, 170));
    rngState = 7;
    for (int i = 0; i < 9; i++) disc(60 + i * 140, 470, 70 + rnd(30), RGB(110, 170, 90));   /* hang cay xa */
    fill(0, 470, LW, 250, RGB(134, 190, 92));
    vgradient(0, 470, LW, 250, RGB(134, 190, 92), RGB(96, 150, 64));
    fill(150, 250, 34, 260, RGB(110, 74, 44));                               /* cay bang */
    disc(167, 220, 110, RGB(52, 128, 66)); disc(90, 260, 70, RGB(64, 145, 74)); disc(250, 250, 80, RGB(60, 140, 70));
    roundBox(900, 400, 220, 30, 12, RGB(170, 170, 165), RGB(150, 150, 145), 0);   /* ban da */
    fill(990, 430, 40, 80, RGB(150, 150, 145));
    for (int i = 0; i < 5; i++) disc(40 + rnd(1100), 560 + rnd(120), 6, RGB(250, 250, 250));   /* hoa co */
}

static void bgNational(void) {
    vgradient(0, 0, LW, LH, RGB(30, 27, 75), RGB(10, 14, 32));
    for (int i = 0; i < 4; i++) {                                           /* den san khau */
        POINT pt[3] = { { 200 + i * 270, 0 }, { 80 + i * 270, 560 }, { 330 + i * 270, 560 } };
        SetDCBrushColor(dc, dimc(RGB(44, 40, 104)));
        HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
        HGDIOBJ ob = SelectObject(dc, GetStockObject(DC_BRUSH));
        Polygon(dc, pt, 3);
        SelectObject(dc, ob);
        SelectObject(dc, op);
    }
    fill(0, 560, LW, 160, RGB(24, 24, 48));
    fill(0, 556, LW, 6, RGB(234, 179, 8));
    if (!bgNoBanner) {
        roundBox(380, 40, 440, 56, 10, RGB(185, 28, 28), RGB(250, 204, 21), 2);
        textC(600, 52, "VIETNAM CARO CHAMPIONSHIP", fBold, RGB(254, 243, 199));
    }
}

static void bgWorld(void) {
    vgradient(0, 0, LW, LH, RGB(2, 6, 23), RGB(30, 41, 59));
    rngState = 42;
    for (int i = 0; i < 90; i++) fill(rnd(LW), rnd(380), 2, 2, RGB(226, 232, 240));
    disc(980, 90, 34, RGB(241, 245, 249));
    disc(994, 82, 30, RGB(2, 6, 23));                                       /* trang khuyet */
    for (int x = 0; x < LW; x += 60) {                                      /* thanh pho dem */
        int h = 120 + rnd(220);
        fill(x, 560 - h, 56, h, RGB(11, 18, 34));
        for (int wy = 560 - h + 14; wy < 548; wy += 22)
            for (int wx = x + 8; wx < x + 50; wx += 14)
                if (rnd(3) == 0) fill(wx, wy, 6, 9, RGB(253, 224, 71));
    }
    fill(0, 560, LW, 160, RGB(15, 10, 30));
    fill(0, 556, LW, 4, RGB(201, 162, 39));
    if (!bgNoBanner) textC(900, 26, "CARO WORLD CHAMPIONSHIP", fBold, RGB(201, 162, 39));
}

static void background(int part) {
    switch (part) {
        case 0: bgSchool(); break;
        case 1: bgPark(); break;
        case 2: bgNational(); break;
        default: bgWorld(); break;
    }
}

/* Ve canh nen cua phan `part`, pha toi theo ti le amount (0 = nguyen ban). */
static void backgroundDim(int part, double amount) {
    dimAmt = amount;
    background(part);
    dimAmt = 0;
}

/* ---------------- tien ich chuong ---------------- */
static const Chapter *curCh(void) { return storyGet(dlgChapter); }

static const char *levelName(int level) {
    return tr(level == AI_HARD ? S_LEVEL_HARD : (level == AI_MEDIUM ? S_LEVEL_MEDIUM : S_LEVEL_EASY));
}

static void topBar(int chapterIdx) {
    char b[200];
    const Chapter *ch = storyGet(chapterIdx);
    snprintf(b, sizeof b, tr(S_STORY_CHAPTER), chapterIdx + 1, storyText(ch->title));
    const char *part = storyPartName(ch->part);
    int w1 = textW(part, fSmall) + 28, w2 = textW(b, fBold) + 32;
    roundBox(24, 16, w1 + w2, 40, 40, C_PANEL, C_LINE, 1);
    roundBox(24, 16, w1, 40, 40, PART_COLOR[ch->part], PART_COLOR[ch->part], 0);
    text(38, 26, part, fSmall, RGB(15, 23, 42));
    text(24 + w1 + 14, 23, b, fBold, C_TEXT);
}

static void hint(const char *s) {
    int w = textW(s, fSmall) + 32;
    roundBox((LW - w) / 2, LH - 30, w, 26, 26, RGB(8, 12, 24), RGB(8, 12, 24), 0);
    textC(LW / 2, LH - 27, s, fSmall, C_MUTED);
}

/* ================= man chon chuong ================= */

static int rowY(int i) { return 98 + i * 23 + (i / 5 + 1) * 30; }

static void drawLock(int x, int y, COLORREF c) {
    roundBox(x, y + 7, 14, 10, 3, c, c, 0);
    LOGBRUSH lb = { BS_SOLID, c, 0 };
    HPEN pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID, 2, &lb, 0, NULL);
    HGDIOBJ op = SelectObject(dc, pen);
    Arc(dc, x + 2, y, x + 12, y + 14, x + 12, y + 7, x + 2, y + 7);
    SelectObject(dc, op);
    DeleteObject(pen);
}

static void drawCheck(int x, int y, COLORREF c) {
    line(x, y + 8, x + 5, y + 13, 3, c);
    line(x + 5, y + 13, x + 14, y + 2, 3, c);
}

static const StoryLine *teaserLine(const Chapter *ch) {      /* cau noi dau tien cua doi thu */
    int n = storyLineCount(ch->intro, STORY_INTRO_LINES);
    for (int k = 0; k < n; k++) if (ch->intro[k].who > CH_YOU) return &ch->intro[k];
    return n ? &ch->intro[0] : NULL;
}

static void drawSelect(void) {
    char b[300];
    const Chapter *ch = storyGet(sel);
    int open = storyUnlocked(sel);
    COLORREF pc = PART_COLOR[ch->part];
    backgroundDim(ch->part, 0.72);

    text(44, 18, tr(S_GUI_TITLE), fTitle, C_TEXT);
    text(46 + textW(tr(S_GUI_TITLE), fTitle) + 16, 34, tr(S_GUI_SUBTITLE), fBody, C_MUTED);

    /* danh sach chuong */
    roundBox(36, 92, 500, 600, 22, C_PANEL, C_LINE, 1);
    for (int i = 0; i < STORY_CHAPTERS; i++) {
        const Chapter *c = storyGet(i);
        int y = rowY(i);
        if (i % 5 == 0) {
            int x = 56;
            roundBox(x, y - 20, 10, 10, 10, PART_COLOR[c->part], PART_COLOR[c->part], 0);
            text(x + 18, y - 28, storyPartName(c->part), fBold, PART_COLOR[c->part]);
        }
        int isSel = i == sel, isHov = hoverBtn == BTN_ROW0 + i;
        if (isSel) {
            roundBox(48, y - 1, 476, 23, 10, mix(pc, C_PANEL, 0.72), mix(pc, C_PANEL, 0.72), 0);
            fill(48, y + 2, 4, 18, pc);
        } else if (isHov) {
            roundBox(48, y - 1, 476, 23, 10, C_PANEL2, C_PANEL2, 0);
        }
        int cleared = i < storyCleared(), unlocked = storyUnlocked(i);
        snprintf(b, sizeof b, "%02d", i + 1);
        text(64, y + 1, b, fNum, unlocked ? C_MUTED : C_DIM);
        text(96, y, storyText(c->title), fBody, unlocked ? C_TEXT : C_DIM);
        if (cleared) drawCheck(496, y + 4, C_WIN);
        else if (!unlocked) drawLock(496, y + 2, C_DIM);
        else { disc(503, y + 11, 4, pc); }
        addHit(48, y - 1, 476, 23, BTN_ROW0 + i);
    }

    /* khung thong tin ben phai */
    roundBox(560, 92, 604, 600, 22, C_PANEL, C_LINE, 1);
    portraitCard(600, 132, 180, 216, ch->opponent, open ? PM_NORMAL : PM_SHADOW, open ? pc : C_LINE);
    int ix = 820;
    snprintf(b, sizeof b, tr(S_STORY_CHAPTER_NO), sel + 1);
    text(ix, 124, b, fBold, pc);
    textBox(ix, 150, 320, 80, storyText(ch->title), fH1, C_TEXT, DT_WORDBREAK);
    text(ix, 236, tr(S_GUI_OPPONENT), fSmall, C_MUTED);
    text(ix, 256, open ? storyCharName(ch->opponent) : "???", fH2, open ? charColor(ch->opponent) : C_DIM);
    int cy = 294;
    const StoryBoard *sb = storyBoard(ch->part);
    chip(ix, cy, storyText(sb->name), pc); cy += 34;
    if (sb->exactFive) { chip(ix, cy, tr(S_GUI_CHIP_EXACT5), RGB(250, 204, 21)); cy += 34; }
    snprintf(b, sizeof b, tr(S_GUI_CHIP_LEVEL), levelName(ch->aiLevel));
    chip(ix, cy, b, pc); cy += 34;
    snprintf(b, sizeof b, tr(S_GUI_CHIP_TIME), ch->timeLimit / 60);
    chip(ix, cy, b, pc); cy += 34;
    chip(ix, cy, tr(ch->allowUndo ? S_GUI_CHIP_UNDO_YES : S_GUI_CHIP_UNDO_NO), pc);

    /* trich loi thoai / khoa */
    roundBox(590, 470, 544, 84, 16, C_PANEL2, C_PANEL2, 0);
    if (open) {
        const StoryLine *t = teaserLine(ch);
        if (t) {
            snprintf(b, sizeof b, "\xE2\x80\x9C%s\xE2\x80\x9D", storyText(t->text));      /* "...“...”" */
            textBox(610, 482, 504, 70, b, fBodyI, RGB(203, 213, 225), DT_WORDBREAK | DT_END_ELLIPSIS);
        }
    } else {
        drawLock(612, 500, C_MUTED);
        text(638, 498, tr(S_STORY_LOCKED_HINT), fBody, C_MUTED);
    }

    /* tien trinh + nut vao chuong */
    snprintf(b, sizeof b, tr(S_STORY_PROGRESS), storyCleared(), STORY_CHAPTERS);
    text(592, 574, b, fSmall, C_MUTED);
    for (int i = 0; i < STORY_CHAPTERS; i++) {
        COLORREF c = i < storyCleared() ? PART_COLOR[i / 5] : (i == sel ? C_MUTED : C_LINE);
        roundBox(592 + i * 14, 600, 10, 22, 6, c, c, 0);
    }
    button(890, 590, 244, 56, tr(open ? S_GUI_PLAY : S_GUI_LOCKED), BTN_PLAY, pc, 1, open);
    hint(tr(S_GUI_HINT_SELECT));
}

/* ================= man loi thoai ================= */

static void startDialog(int chapterIdx, int mode) {
    const Chapter *ch = storyGet(chapterIdx);
    dlgChapter = chapterIdx;
    dlgMode = mode;
    dlgCount = 0;
    dlgSub[0] = '\0';
    if (mode == DLG_INTRO) {
        dlgCount = storyLineCount(ch->intro, STORY_INTRO_LINES);
        memcpy(dlgLines, ch->intro, sizeof(StoryLine) * (size_t)dlgCount);
    } else {
        const int last = chapterIdx == STORY_CHAPTERS - 1;
        if (dlgResult == RES_DRAW) {
            dlgLines[0].who = CH_NARRATOR;
            dlgLines[0].text.vi = trIn(LANG_VI, S_STORY_DRAW);
            dlgLines[0].text.en = trIn(LANG_EN, S_STORY_DRAW);
            dlgCount = 1;
        } else {
            const StoryLine *src = dlgWon ? ch->win : ch->lose;
            dlgCount = storyLineCount(src, dlgWon ? STORY_WIN_LINES : STORY_LOSE_LINES);
            memcpy(dlgLines, src, sizeof(StoryLine) * (size_t)dlgCount);
        }
        if (dlgWon && last) {
            dlgLines[dlgCount].who = CH_NARRATOR;
            dlgLines[dlgCount].text.vi = trIn(LANG_VI, S_STORY_FINAL);
            dlgLines[dlgCount].text.en = trIn(LANG_EN, S_STORY_FINAL);
            dlgCount++;
        }
        if (dlgWon && !last) snprintf(dlgSub, sizeof dlgSub, tr(S_STORY_UNLOCKED), chapterIdx + 2);
    }
    dlgIdx = 0;
    dlgDone = dlgCount == 0;
    dlgRight = ch->opponent;
    for (int k = 0; k < dlgCount; k++)
        if (dlgLines[k].who > CH_YOU) { dlgRight = dlgLines[k].who; break; }
    dlgLineStart = GetTickCount();
    screen = SCR_DIALOG;
}

static int dlgShownChars(void) {                 /* so ky tu (UTF-16) da hien cua cau hien tai */
    if (dlgIdx >= dlgCount) return 0;
    int total = (int)wcslen(W(storyText(dlgLines[dlgIdx].text)));
    int n = (int)((GetTickCount() - dlgLineStart) / TYPE_MS);
    return n > total ? total : n;
}

static int dlgLineComplete(void) {
    if (dlgIdx >= dlgCount) return 1;
    return dlgShownChars() >= (int)wcslen(W(storyText(dlgLines[dlgIdx].text)));
}

static void dlgRevealAll(void) { dlgLineStart = GetTickCount() - 100000; }

static void dlgAdvance(void) {
    if (dlgDone) return;
    if (!dlgLineComplete()) { dlgRevealAll(); return; }
    if (dlgIdx + 1 >= dlgCount) { dlgDone = 1; return; }
    dlgIdx++;
    if (dlgLines[dlgIdx].who > CH_YOU) dlgRight = dlgLines[dlgIdx].who;
    dlgLineStart = GetTickCount();
    soundPlay(SND_MENU);
}

static void dlgSkip(void) {
    if (dlgCount == 0) { dlgDone = 1; return; }
    for (int k = dlgIdx; k < dlgCount; k++)
        if (dlgLines[k].who > CH_YOU) dlgRight = dlgLines[k].who;
    dlgIdx = dlgCount - 1;
    dlgRevealAll();
    dlgDone = 1;
}

/* Ve cau thoai voi `shown` ky tu dau: tu ngat dong theo do rong (do bang GetTextExtent). */
static void typewriter(int x, int y, int w, const WCHAR *s, int shown, HFONT f, COLORREF c, int lineH, int maxRows) {
    SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    int len = (int)wcslen(s), pos = 0, row = 0;
    while (pos < len && row < maxRows) {
        int end = pos, lastSpace = -1;
        SIZE sz;
        while (end < len) {                          /* tim diem ngat dong */
            GetTextExtentPoint32W(dc, s + pos, end - pos + 1, &sz);
            if (sz.cx > w) break;
            if (s[end] == L' ') lastSpace = end;
            end++;
        }
        if (end < len && lastSpace > pos) end = lastSpace;
        int n = end - pos;
        int vis = shown - pos;
        if (vis > n) vis = n;
        if (vis > 0) TextOutW(dc, x, y + row * lineH, s + pos, vis);
        pos = end;
        while (pos < len && s[pos] == L' ') pos++;
        row++;
    }
}

static void drawDialog(void) {
    char b[200];
    const Chapter *ch = curCh();
    backgroundDim(ch->part, 0.3);
    topBar(dlgChapter);
    int who = dlgIdx < dlgCount ? dlgLines[dlgIdx].who : CH_NARRATOR;
    int leftOn = who == CH_YOU || who == CH_NARRATOR;
    int rightOn = who != CH_YOU;
    int cw = 200, chh = 240;
    int ly = 110 - (who == CH_YOU ? 10 : 0), ry = 110 - (who > CH_YOU ? 10 : 0);
    portraitCard(110, ly, cw, chh, CH_YOU, leftOn ? PM_NORMAL : PM_DIM, who == CH_YOU ? charColor(CH_YOU) : RGB(226, 232, 240));
    portraitCard(LW - 110 - cw, ry, cw, chh, dlgRight, rightOn ? PM_NORMAL : PM_DIM,
                 who == dlgRight ? charColor(dlgRight) : RGB(226, 232, 240));
    namePill(110 + cw / 2, 382, storyCharName(CH_YOU), charColor(CH_YOU), who == CH_YOU);
    namePill(LW - 110 - cw / 2, 382, storyCharName(dlgRight), charColor(dlgRight), who == dlgRight);

    /* giua: VS truoc tran / ket qua sau tran */
    if (dlgMode == DLG_INTRO) {
        int exact5 = storyBoard(ch->part)->exactFive;
        roundBox(450, 168, 300, exact5 ? 172 : 150, 24, RGB(15, 23, 42), RGB(15, 23, 42), 0);
        if (exact5) textC(600, 310, tr(S_GUI_CHIP_EXACT5), fSmall, RGB(250, 204, 21));
        drawVS(600, 164);
        snprintf(b, sizeof b, tr(S_STORY_MATCH_INFO), levelName(ch->aiLevel), ch->timeLimit / 60);
        textC(600, 266, b, fSmall, C_MUTED);
        textC(600, 288, storyText(storyBoard(ch->part)->name), fSmall, PART_COLOR[ch->part]);
    } else {
        COLORREF rc = dlgWon ? C_WIN : (dlgResult == RES_DRAW ? C_DRAW : C_LOSE);
        const char *res = tr(dlgWon ? S_STORY_RESULT_WIN : (dlgResult == RES_DRAW ? S_STORY_RESULT_DRAW : S_STORY_RESULT_LOSE));
        roundBox(380, 168, 440, 150, 24, RGB(15, 23, 42), rc, 3);
        if (dlgTimeout) textC(600, 184, tr(S_GUI_TIMEOUT), fBold, C_MUTED);
        textC(600, 206, res, fBig, rc);
        if (dlgSub[0]) textC(600, 278, dlgSub, fBody, C_TEXT);
    }

    /* khung thoai */
    int bx = 70, by = 452, bw = 1060, bh = 200;
    roundBox(bx, by, bw, bh, 26, RGB(11, 18, 32), RGB(71, 85, 105), 2);
    if (who != CH_NARRATOR) {
        const char *nm = storyCharName(who);
        int tw = textW(nm, fH2) + 40;
        roundBox(bx + 28, by - 20, tw, 40, 40, charColor(who), charColor(who), 0);
        text(bx + 48, by - 14, nm, fH2, RGB(15, 23, 42));
    }
    if (dlgIdx < dlgCount) {
        const WCHAR *ws = W(storyText(dlgLines[dlgIdx].text));
        WCHAR copy[1024];
        wcsncpy(copy, ws, 1023);
        copy[1023] = 0;
        typewriter(bx + 36, by + 36, bw - 72, copy, dlgDone ? 100000 : dlgShownChars(),
                   who == CH_NARRATOR ? fBodyI : fH2, who == CH_NARRATOR ? RGB(203, 213, 225) : C_TEXT, 34, 4);
    }
    snprintf(b, sizeof b, "%d / %d", dlgIdx + 1, dlgCount);
    text(bx + 36, by + bh - 34, b, fSmall, C_DIM);

    if (!dlgDone) {
        button(bx + bw - 158, by - 20, 130, 38, tr(S_GUI_SKIP), BTN_SKIP, C_MUTED, 0, 1);   /* tren vien khung, khong de len chu */
        if (dlgLineComplete() && (GetTickCount() / 400) % 2) {
            POINT pt[3] = { { bx + bw - 44, by + bh - 34 }, { bx + bw - 28, by + bh - 34 }, { bx + bw - 36, by + bh - 24 } };
            SetDCBrushColor(dc, RGB(250, 204, 21));
            HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
            HGDIOBJ ob = SelectObject(dc, GetStockObject(DC_BRUSH));
            Polygon(dc, pt, 3);
            SelectObject(dc, ob);
            SelectObject(dc, op);
        }
        hint(tr(S_GUI_HINT_DIALOG));
    } else {
        COLORREF pc = PART_COLOR[ch->part];
        int y = by + bh - 70, x = bx + bw - 24;
        if (dlgMode == DLG_INTRO) {
            button(x - 270, y, 270, 52, tr(S_GUI_START_MATCH), BTN_START, pc, 1, 1);
            button(x - 270 - 16 - 220, y, 220, 52, tr(S_GUI_BACK_LIST), BTN_BACK, C_MUTED, 0, 1);
        } else if (dlgWon && dlgChapter == STORY_CHAPTERS - 1) {
            button(x - 260, y, 260, 52, tr(S_GUI_BACK_LIST), BTN_BACK, pc, 1, 1);
        } else {
            int primary = dlgWon ? BTN_NEXT : BTN_REMATCH;
            button(x - 270, y, 270, 52, tr(dlgWon ? S_GUI_NEXT_CHAPTER : S_GUI_REMATCH), primary, dlgWon ? C_WIN : pc, 1, 1);
            button(x - 270 - 16 - 220, y, 220, 52, tr(S_GUI_BACK_LIST), BTN_BACK, C_MUTED, 0, 1);
        }
    }
}

/* ================= tran dau ================= */

static Board aiJob;                               /* ban sao cho luong may (luong chinh van ve ban that) */
static int aiJobLevel;

static DWORD WINAPI aiWorker(LPVOID param) {
    Board *job = &aiJob;
    LONG token = (LONG)(LONG_PTR)param;
    DWORD t0 = GetTickCount();
    int r = -1, c = -1;
    aiChooseMoveGrid(aiJobLevel, -1, &job->cell[0][0], job->rows, job->cols, BOARD_MAX_COLS, job->exactFive, &r, &c);
    DWORD used = GetTickCount() - t0;
    if (used < AI_MIN_MS) Sleep(AI_MIN_MS - used);
    PostMessageW(hwnd, WM_AIDONE, (WPARAM)(r * 256 + c), (LPARAM)token);
    return 0;
}

static void waitAi(void) {
    if (aiThread) {
        WaitForSingleObject(aiThread, 5000);
        CloseHandle(aiThread);
        aiThread = NULL;
    }
}

static void startAi(void) {
    waitAi();
    aiJob = bd;
    aiJobLevel = curCh()->aiLevel;
    aiBusy = 1;
    LONG token = InterlockedIncrement(&aiToken);
    DWORD id;
    aiThread = CreateThread(NULL, 0, aiWorker, (LPVOID)(LONG_PTR)token, 0, &id);
    if (!aiThread) aiBusy = 0;
}

static void showToast(const char *s) {
    snprintf(toast, sizeof toast, "%s", s);
    toastTick = GetTickCount();
}

static void startMatch(void) {
    const Chapter *ch = curCh();
    const StoryBoard *sb = storyBoard(ch->part);
    InterlockedIncrement(&aiToken);              /* bo ket qua may cu (neu con) */
    waitAi();
    boardInit(&bd, sb->rows, sb->cols);
    bd.exactFive = sb->exactFive;                 /* Phan 4: luat Gomoku chuan (dung 5 quan) */
    curR = sb->rows / 2;
    curC = sb->cols / 2;
    leftMs[0] = leftMs[1] = (long)ch->timeLimit * 1000L;
    lastTick = matchStartTick = GetTickCount();
    matchOver = matchTimeout = confirmQuit = undoUsed = aiBusy = 0;
    toast[0] = '\0';
    screen = SCR_MATCH;
    soundPlay(SND_START);
}

static void finishMatch(int res, int timeout) {
    const Chapter *ch = curCh();
    matchOver = 1;
    matchResult = res;
    matchTimeout = timeout;
    overTick = GetTickCount();
    InterlockedIncrement(&aiToken);
    aiBusy = 0;
    historyAppendEntry(res, storyCharName(CH_YOU), storyCharName(ch->opponent), bd.moves,
                       (int)((GetTickCount() - matchStartTick) / 1000));
    int won = res == RES_X_WIN;
    soundPlay(res == RES_DRAW || !won ? SND_DRAW : SND_WIN);
}

static void afterMove(int res, int mark) {
    if (res != RES_NONE) { finishMatch(res, 0); return; }
    if (bd.lastOverline && mark == 1) showToast(tr(S_GUI_OVERLINE));   /* 6 quan tro len: khong tinh */
    soundPlay(mark == 1 ? SND_PLACE_X : SND_PLACE_O);
    if (bd.turn == -1) startAi();
}

static void playerMove(int r, int c) {
    if (matchOver || confirmQuit || aiBusy || bd.turn != 1) return;
    if (!boardInside(&bd, r, c)) return;
    if (bd.cell[r][c] != 0) { soundPlay(SND_ERROR); showToast(tr(S_CELL_TAKEN)); return; }
    curR = r;
    curC = c;
    afterMove(boardPlay(&bd, r, c), 1);
}

/* Di lai: xoa nuoc cua may va nuoc cua nguoi choi ngay truoc do (giong che do console). */
static void guiUndo(void) {
    if (matchOver || confirmQuit || aiBusy) return;
    if (!curCh()->allowUndo) { soundPlay(SND_ERROR); showToast(tr(S_STORY_NO_UNDO)); return; }
    int r = curR, c = curC, lr, lc, any = 0;
    if (boardLastMove(&bd, &lr, &lc) && bd.cell[lr][lc] == -1) any |= boardUndo(&bd, &r, &c);
    if (boardLastMove(&bd, &lr, &lc) && bd.cell[lr][lc] == 1) any |= boardUndo(&bd, &r, &c);
    if (!any) { soundPlay(SND_ERROR); showToast(tr(S_UNDO_NONE)); return; }
    curR = r;
    curC = c;
    undoUsed++;
    soundPlay(SND_LOAD);
    showToast(tr(S_UNDO_DONE));
}

#define GO_MARGIN 26                 /* ban go quoc te: le quanh luoi (khung go + toa do) */

/* Vi tri ban co tren man hinh */
static void boardGeom(int *bx, int *by, int *cell) {
    int areaX = 20, areaY = 8, areaW = 776, areaH = 704;   /* gan het chieu cao cua so */
    int style = storyBoard(curCh()->part)->style;
    int padTop = style == BOARD_STYLE_PAPER ? 42 : (style == BOARD_STYLE_WORLD ? GO_MARGIN + 8 : 26);
    int padSide = style == BOARD_STYLE_PAPER ? 48 : (style == BOARD_STYLE_WORLD ? GO_MARGIN + 8 : 26);
    int c1 = (areaW - 2 * padSide) / bd.cols, c2 = (areaH - 2 * padTop) / bd.rows;
    int c = c1 < c2 ? c1 : c2;
    if (c > 44) c = 44;
    *cell = c;
    *bx = areaX + (areaW - c * bd.cols) / 2 + (style == BOARD_STYLE_PAPER ? 12 : 0);
    *by = areaY + padTop + (areaH - 2 * padTop - c * bd.rows) / 2;
}

static void drawPiece(int style, int mark, int cx, int cy, int cell, int fresh) {
    int s = cell * 30 / 100, w = cell / 7 + 1;
    COLORREF cx_, co_;
    switch (style) {
        case BOARD_STYLE_PAPER:      cx_ = RGB(29, 78, 216);  co_ = RGB(220, 38, 38);  break;
        case BOARD_STYLE_WOOD:       cx_ = RGB(30, 30, 30);   co_ = RGB(250, 250, 245); break;
        case BOARD_STYLE_TOURNAMENT: cx_ = RGB(37, 99, 235);  co_ = RGB(225, 29, 72);  break;
        default:                     cx_ = RGB(56, 189, 248); co_ = RGB(244, 114, 182); break;
    }
    if (style == BOARD_STYLE_WORLD) {                         /* vien sang mo */
        if (mark == 1) { line(cx - s, cy - s, cx + s, cy + s, w + 5, mix(cx_, RGB(11, 16, 32), 0.6));
                         line(cx + s, cy - s, cx - s, cy + s, w + 5, mix(cx_, RGB(11, 16, 32), 0.6)); }
        else ring(cx, cy, s + 1, w + 5, mix(co_, RGB(11, 16, 32), 0.6));
    }
    if (style == BOARD_STYLE_WOOD && mark == -1) ring(cx, cy, s + 1, w + 3, RGB(60, 40, 20));
    if (mark == 1) {
        int j = style == BOARD_STYLE_PAPER ? 1 : 0;            /* net but tay hoi lech */
        line(cx - s, cy - s + j, cx + s, cy + s, w, cx_);
        line(cx + s, cy - s, cx - s + j, cy + s, w, cx_);
    } else {
        ring(cx, cy, s + 1, w, co_);
    }
    if (fresh) disc(cx + cell / 2 - 5, cy - cell / 2 + 5, 3, RGB(250, 204, 21));   /* nuoc vua danh */
}


/* ================= ban go chuan quoc te (Phan 4) =================
 * 15 x 15 giao diem, quan den / trang dat tai giao diem (nguoi choi cam quan den, di truoc).
 * O (r, c) cua ban co = giao diem (r, c), nen bat chuot / ban phim khong doi.
 * Ban + quan duoc ve o do phan giai gap GO_SS lan roi thu nho (quan tron, khong rang cua),
 * luu dem va chi ve lai khi co nuoc moi; o dang tro, nuoc vua danh, duong thang ve de len tren. */
#define GO_SS 3
static HBITMAP goCache;
static unsigned goKey;
static int goCacheW, goCacheH;

static COLORREF goWood(void) { return RGB(222, 178, 108); }

/* Quan co (den: mark = 1, trang: mark = -1) tai tam (cx, cy). */
static void goStone(int mark, int cx, int cy, int r) {
    disc(cx + r / 8 + 1, cy + r / 5 + 1, r, mix(goWood(), RGB(40, 24, 8), 0.55));     /* bong do tren mat go */
    if (mark == 1) {
        disc(cx, cy, r, RGB(22, 22, 24));
        for (int k = 0; k < 6; k++) {                                        /* anh sang tren-trai */
            double t = k / 5.0;
            int rr = (int)(r * (0.62 - 0.1 * k));
            int ox = (int)(-r * 0.12 * (1 + t * 1.6)), oy = (int)(-r * 0.12 * (1 + t * 1.6));
            disc(cx + ox, cy + oy, rr, mix(RGB(26, 26, 28), RGB(120, 120, 126), t * 0.85));
        }
    } else {
        disc(cx, cy, r, RGB(160, 158, 150));
        disc(cx, cy, r - 1, RGB(226, 224, 216));
        for (int k = 0; k < 6; k++) {
            double t = k / 5.0;
            int rr = (int)(r * (0.92 - 0.12 * k));
            int ox = (int)(-r * 0.06 * (1 + t * 2)), oy = (int)(-r * 0.06 * (1 + t * 2));
            disc(cx + ox, cy + oy, rr, mix(RGB(228, 226, 218), RGB(255, 255, 255), t));
        }
    }
}

/* Ve mat ban + luoi + toa do + quan vao dc hien tai (toa do logic cua man hinh). */
static void goPaint(int bx, int by, int cs) {
    int n = bd.rows, m = bd.cols, bw = cs * m, bh = cs * n;
    int x0 = bx + cs / 2, y0 = by + cs / 2, x1 = x0 + (m - 1) * cs, y1 = y0 + (n - 1) * cs;
    roundBox(bx - GO_MARGIN - 6, by - GO_MARGIN - 6, bw + 2 * GO_MARGIN + 12, bh + 2 * GO_MARGIN + 12, 16,
             RGB(92, 58, 28), RGB(92, 58, 28), 0);                         /* khung go dam */
    roundBox(bx - GO_MARGIN, by - GO_MARGIN, bw + 2 * GO_MARGIN, bh + 2 * GO_MARGIN, 10, goWood(), goWood(), 0);
    rngState = 11;
    for (int i = 0; i < 16; i++) {                                         /* van go doc, mo nhat */
        int x = bx - GO_MARGIN + rnd(bw + 2 * GO_MARGIN), a = 2 + rnd(3), len = 60 + rnd(80);
        COLORREF gc = mix(goWood(), RGB(176, 126, 66), 0.18 + rnd(15) / 100.0);
        POINT p[4] = { { x, by - GO_MARGIN + 4 }, { x + a * 3, by + len }, { x - a * 3, by + bh - len },
                       { x + a, by + bh + GO_MARGIN - 4 } };
        LOGBRUSH lb = { BS_SOLID, dimc(gc), 0 };
        HPEN pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND, 2, &lb, 0, NULL);
        HGDIOBJ op = SelectObject(dc, pen);
        PolyBezier(dc, p, 4);
        SelectObject(dc, op);
        DeleteObject(pen);
    }
    COLORREF ink = RGB(58, 36, 16);
    for (int i = 0; i < n; i++) line(x0, y0 + i * cs, x1, y0 + i * cs, i == 0 || i == n - 1 ? 2 : 1, ink);
    for (int j = 0; j < m; j++) line(x0 + j * cs, y0, x0 + j * cs, y1, j == 0 || j == m - 1 ? 2 : 1, ink);
    if (n == 15 && m == 15) {                                              /* 5 diem sao */
        static const int sr[5] = { 3, 3, 11, 11, 7 }, sc[5] = { 3, 11, 3, 11, 7 };
        for (int k = 0; k < 5; k++) disc(x0 + sc[k] * cs, y0 + sr[k] * cs, cs / 9 + 2, ink);
    }
    char lab[8];
    for (int j = 0; j < m; j++) {                                          /* toa do A..O, 15..1 */
        snprintf(lab, sizeof lab, "%c", 'A' + j);
        textC(x0 + j * cs, by - GO_MARGIN + 3, lab, fSmall, RGB(92, 58, 28));
        textC(x0 + j * cs, by + bh + GO_MARGIN - 21, lab, fSmall, RGB(92, 58, 28));
    }
    for (int i = 0; i < n; i++) {
        snprintf(lab, sizeof lab, "%d", n - i);
        textC(bx - GO_MARGIN + 12, y0 + i * cs - 10, lab, fSmall, RGB(92, 58, 28));
        textC(bx + bw + GO_MARGIN - 12, y0 + i * cs - 10, lab, fSmall, RGB(92, 58, 28));
    }
    int r = cs * 46 / 100;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < m; j++)
            if (bd.cell[i][j]) goStone(bd.cell[i][j], x0 + j * cs, y0 + i * cs, r);
}

static unsigned goStateKey(int cs) {
    unsigned k = 2166136261u;
    for (int i = 0; i < bd.moves; i++) k = (k ^ (unsigned)(bd.histR[i] * 64 + bd.histC[i] + 1)) * 16777619u;
    k = (k ^ (unsigned)bd.moves) * 16777619u;
    k = (k ^ (unsigned)cs) * 16777619u;
    k = (k ^ (unsigned)(scale * 1000)) * 16777619u;
    return (k ^ (dimAmt > 0 ? 7u : 3u)) * 16777619u;
}

/* Ve ban (lay tu dem neu khong co gi thay doi). */
static void goBoard(int bx, int by, int cs) {
    int lx = bx - GO_MARGIN - 6, ly = by - GO_MARGIN - 6;
    int lw = cs * bd.cols + 2 * GO_MARGIN + 12, lh = cs * bd.rows + 2 * GO_MARGIN + 12;
    int pw = (int)(lw * scale + 0.5), ph = (int)(lh * scale + 0.5);
    unsigned key = goStateKey(cs);
    if (!goCache || key != goKey || pw != goCacheW || ph != goCacheH) {
        if (goCache) { DeleteObject(goCache); goCache = NULL; }
        BITMAPINFO bi;
        memset(&bi, 0, sizeof bi);
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = pw * GO_SS;
        bi.bmiHeader.biHeight = -ph * GO_SS;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        void *big = NULL, *out = NULL;
        HDC mem = CreateCompatibleDC(NULL);
        HBITMAP hb = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &big, NULL, 0);
        if (!hb) { DeleteDC(mem); return; }
        HGDIOBJ old = SelectObject(mem, hb);
        SetGraphicsMode(mem, GM_ADVANCED);
        double s = scale * GO_SS;                 /* toa do logic man hinh -> diem anh cua anh lon */
        XFORM xf = { (FLOAT)s, 0, 0, (FLOAT)s, (FLOAT)(-lx * s), (FLOAT)(-ly * s) };
        SetWorldTransform(mem, &xf);
        RECT all = { lx, ly, lx + lw, ly + lh };
        SetDCBrushColor(mem, RGB(8, 12, 24));
        FillRect(mem, &all, (HBRUSH)GetStockObject(DC_BRUSH));
        HDC keep = dc;
        dc = mem;
        goPaint(bx, by, cs);
        dc = keep;
        GdiFlush();
        bi.bmiHeader.biWidth = pw;
        bi.bmiHeader.biHeight = -ph;
        goCache = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &out, NULL, 0);
        if (goCache) {
            const unsigned char *src = (const unsigned char *)big;
            unsigned char *dst = (unsigned char *)out;
            int bwp = pw * GO_SS;
            for (int y = 0; y < ph; y++)
                for (int x = 0; x < pw; x++) {
                    int sum[3] = { 0, 0, 0 };
                    for (int dy = 0; dy < GO_SS; dy++) {
                        const unsigned char *p = src + ((size_t)(y * GO_SS + dy) * bwp + (size_t)x * GO_SS) * 4;
                        for (int dx = 0; dx < GO_SS; dx++, p += 4) { sum[0] += p[0]; sum[1] += p[1]; sum[2] += p[2]; }
                    }
                    unsigned char *q = dst + ((size_t)y * pw + x) * 4;
                    q[0] = (unsigned char)(sum[0] / (GO_SS * GO_SS));
                    q[1] = (unsigned char)(sum[1] / (GO_SS * GO_SS));
                    q[2] = (unsigned char)(sum[2] / (GO_SS * GO_SS));
                    q[3] = 255;
                }
        }
        SelectObject(mem, old);
        DeleteObject(hb);
        DeleteDC(mem);
        goKey = key;
        goCacheW = pw;
        goCacheH = ph;
        if (!goCache) return;
    }
    HDC src = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(src, goCache);
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchBlt(dc, lx, ly, lw, lh, src, 0, 0, pw, ph, SRCCOPY);
    SelectObject(src, old);
    DeleteDC(src);
}

/* Lop tren: duong thang, nuoc vua danh, quan "bong" o giao diem dang tro, con tro ban phim. */
static void goOverlay(int bx, int by, int cs) {
    int x0 = bx + cs / 2, y0 = by + cs / 2, r = cs * 46 / 100;
    if (bd.winCount > 0) {
        int on = ((GetTickCount() - overTick) / 300) % 2 == 0;
        for (int k = 0; k < bd.winCount; k++)
            ring(x0 + bd.winC[k] * cs, y0 + bd.winR[k] * cs, r + 2, 3, on ? RGB(239, 68, 68) : RGB(250, 204, 21));
    }
    int lr, lc;
    if (boardLastMove(&bd, &lr, &lc)) {
        int dark = bd.cell[lr][lc] == 1;
        disc(x0 + lc * cs, y0 + lr * cs, r / 4 + 1, dark ? RGB(248, 113, 113) : RGB(220, 38, 38));
    }
    int hr = hoverR >= 0 ? hoverR : curR, hc = hoverR >= 0 ? hoverC : curC;
    if (!matchOver && !confirmQuit && boardInside(&bd, hr, hc) && bd.cell[hr][hc] == 0) {
        int cx = x0 + hc * cs, cy = y0 + hr * cs;
        ring(cx, cy, r - 2, 2, RGB(30, 30, 34));                            /* bong quan den se dat */
        disc(cx, cy, r / 5, RGB(30, 30, 34));
    }
    if (!matchOver && !confirmQuit && hoverR < 0 && boardInside(&bd, curR, curC)) {
        int cx = x0 + curC * cs, cy = y0 + curR * cs, a = cs / 2 - 2, b = cs / 5;
        COLORREF k = RGB(37, 99, 235);                                     /* 4 goc vuong quanh giao diem */
        line(cx - a, cy - a, cx - a + b, cy - a, 3, k); line(cx - a, cy - a, cx - a, cy - a + b, 3, k);
        line(cx + a, cy - a, cx + a - b, cy - a, 3, k); line(cx + a, cy - a, cx + a, cy - a + b, 3, k);
        line(cx - a, cy + a, cx - a + b, cy + a, 3, k); line(cx - a, cy + a, cx - a, cy + a - b, 3, k);
        line(cx + a, cy + a, cx + a - b, cy + a, 3, k); line(cx + a, cy + a, cx + a, cy + a - b, 3, k);
    }
}

static void goFreeCache(void) {
    if (goCache) DeleteObject(goCache);
    goCache = NULL;
    goKey = 0;
}

static void drawBoardArea(void) {
    const Chapter *ch = curCh();
    int style = storyBoard(ch->part)->style;
    int bx, by, cs;
    boardGeom(&bx, &by, &cs);
    if (style == BOARD_STYLE_WORLD) {             /* ban go quoc te: quan den/trang tai giao diem */
        goBoard(bx, by, cs);
        goOverlay(bx, by, cs);
        return;
    }
    int bw = cs * bd.cols, bh = cs * bd.rows;
    COLORREF grid, bg;

    if (style == BOARD_STYLE_PAPER) {                          /* to giay vo co gay xoan */
        int sx = bx - 56, sy = by - 42, sw = bw + 74, sh = bh + 56;
        fill(sx + 8, sy + 10, sw, sh, RGB(120, 90, 60));         /* bong */
        fill(sx, sy, sw, sh, RGB(255, 253, 245));
        bg = RGB(255, 253, 245);
        grid = RGB(160, 196, 232);
        for (int x = sx + 22; x < sx + sw - 10; x += 26) {       /* lo xoan */
            disc(x, sy + 12, 4, RGB(90, 90, 100));
            ring(x, sy + 3, 7, 3, RGB(160, 160, 170));
        }
        line(bx - 14, sy + 20, bx - 14, sy + sh - 4, 2, RGB(248, 113, 113));   /* le do */
        char b[200];
        snprintf(b, sizeof b, "%s  -  %s", storyText(ch->title), storyCharName(CH_YOU));
        text(bx, sy + 16, b, fHand, RGB(37, 99, 235));
    } else if (style == BOARD_STYLE_WOOD) {
        bg = RGB(222, 177, 116);
        grid = RGB(110, 72, 36);
        roundBox(bx - 22, by - 22, bw + 44, bh + 44, 18, RGB(120, 76, 40), RGB(90, 56, 28), 0);
        fill(bx, by, bw, bh, bg);
        rngState = 3;
        for (int i = 0; i < 26; i++) {                         /* van go */
            int y = by + rnd(bh), a = 2 + rnd(5);
            for (int x = bx; x < bx + bw - 12; x += 12)
                line(x, y + (x / 40 % 2 ? a : -a) / 2, x + 12, y + ((x + 12) / 40 % 2 ? a : -a) / 2, 1, RGB(206, 158, 98));
        }
    } else if (style == BOARD_STYLE_TOURNAMENT) {
        bg = RGB(248, 250, 252);
        grid = RGB(203, 213, 225);
        roundBox(bx - 22, by - 22, bw + 44, bh + 44, 18, RGB(30, 64, 175), RGB(30, 64, 175), 0);
        fill(bx, by, bw, bh, bg);
    } else {                                     /* (khong dung: Phan 4 ve o goBoard) */
        bg = RGB(248, 250, 252);
        grid = RGB(203, 213, 225);
        fill(bx, by, bw, bh, bg);
    }

    /* o dang tro / con tro ban phim */
    int hr = hoverR >= 0 ? hoverR : curR, hc = hoverR >= 0 ? hoverC : curC;
    if (!matchOver && !confirmQuit && boardInside(&bd, hr, hc) && bd.cell[hr][hc] == 0) {
        COLORREF hv = style == BOARD_STYLE_WORLD ? RGB(30, 41, 70) : mix(bg, RGB(96, 165, 250), 0.25);
        fill(bx + hc * cs + 1, by + hr * cs + 1, cs - 1, cs - 1, hv);
    }

    /* luoi */
    HPEN pen = CreatePen(PS_SOLID, 1, dimc(grid));
    HGDIOBJ op = SelectObject(dc, pen);
    for (int i = 0; i <= bd.rows; i++) { MoveToEx(dc, bx, by + i * cs, NULL); LineTo(dc, bx + bw + 1, by + i * cs); }
    for (int j = 0; j <= bd.cols; j++) { MoveToEx(dc, bx + j * cs, by, NULL); LineTo(dc, bx + j * cs, by + bh + 1); }
    SelectObject(dc, op);
    DeleteObject(pen);

    /* duong thang (but da quang / vang) */
    if (bd.winCount > 0) {
        int on = ((GetTickCount() - overTick) / 300) % 2 == 0;
        COLORREF hl = style == BOARD_STYLE_PAPER ? RGB(253, 230, 138)
                    : (style == BOARD_STYLE_WORLD ? RGB(120, 96, 20) : RGB(254, 240, 138));
        if (!on) hl = mix(hl, bg, 0.45);
        int a = 0, z = bd.winCount - 1;
        line(bx + bd.winC[a] * cs + cs / 2, by + bd.winR[a] * cs + cs / 2,
             bx + bd.winC[z] * cs + cs / 2, by + bd.winR[z] * cs + cs / 2, cs * 7 / 10, hl);
    }

    int lr = -1, lc = -1;
    boardLastMove(&bd, &lr, &lc);
    for (int r = 0; r < bd.rows; r++)
        for (int c = 0; c < bd.cols; c++)
            if (bd.cell[r][c])
                drawPiece(style, bd.cell[r][c], bx + c * cs + cs / 2, by + r * cs + cs / 2, cs, r == lr && c == lc);

    /* khung con tro ban phim */
    if (!matchOver && !confirmQuit && hoverR < 0 && boardInside(&bd, curR, curC)) {
        HPEN p2 = CreatePen(PS_SOLID, 2, style == BOARD_STYLE_WORLD ? RGB(250, 204, 21) : RGB(37, 99, 235));
        HGDIOBJ o2 = SelectObject(dc, p2);
        HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        Rectangle(dc, bx + curC * cs, by + curR * cs, bx + curC * cs + cs + 1, by + curR * cs + cs + 1);
        SelectObject(dc, ob);
        SelectObject(dc, o2);
        DeleteObject(p2);
    }
}

static void clockText(char *b, size_t n, long ms) {
    long s = (ms + 999) / 1000;
    if (s < 0) s = 0;
    snprintf(b, n, "%02ld:%02ld", s / 60, s % 60);
}

static void playerPanel(int y, int who, int idx, int active) {
    char b[64];
    COLORREF cc = charColor(who);
    roundBox(816, y, 352, 196, 22, C_PANEL, active ? cc : C_LINE, active ? 3 : 1);
    portraitCard(842, y + 26, 100, 120, who, active || matchOver ? PM_NORMAL : PM_DIM, active ? cc : C_LINE);
    int tx = 960;
    text(tx, y + 20, storyCharName(who), fH2, cc);
    if (storyBoard(curCh()->part)->style == BOARD_STYLE_WORLD) {     /* quan den (nguoi choi) / trang (may) */
        disc(tx + 8, y + 64, 9, idx == 0 ? RGB(20, 20, 22) : RGB(240, 238, 230));
        ring(tx + 8, y + 64, 9, 2, idx == 0 ? RGB(148, 163, 184) : RGB(120, 120, 120));
    } else {
        text(tx, y + 52, idx == 0 ? "X" : "O", fBold, idx == 0 ? RGB(96, 165, 250) : RGB(251, 113, 133));
    }
    int moves = 0;
    for (int k = 0; k < bd.moves; k++) if (bd.cell[bd.histR[k]][bd.histC[k]] == (idx == 0 ? 1 : -1)) moves++;
    snprintf(b, sizeof b, tr(S_GUI_MOVES), moves);
    text(tx + 26, y + 52, b, fSmall, C_MUTED);
    clockText(b, sizeof b, leftMs[idx]);
    COLORREF tc = leftMs[idx] < 30000 ? C_LOSE : (active ? C_TEXT : C_MUTED);
    roundBox(tx - 4, y + 92, 190, 64, 16, active ? C_PANEL2 : RGB(12, 18, 34), active ? C_PANEL2 : RGB(12, 18, 34), 0);
    text(tx + 22, y + 98, b, fTitle, tc);
}

static void drawMatch(void) {
    char b[200];
    const Chapter *ch = curCh();
    bgNoBanner = 1;
    backgroundDim(ch->part, 0.55);
    bgNoBanner = 0;
    if (confirmQuit) dimAmt = 0.6;                 /* hop hoi bo tran: lam toi moi thu phia sau */
    drawBoardArea();
    {                                              /* ten phan + ten chuong (dau khung ben phai) */
        char t[200];
        snprintf(t, sizeof t, tr(S_STORY_CHAPTER), dlgChapter + 1, storyText(ch->title));
        text(818, 10, storyPartName(ch->part), fSmall, PART_COLOR[ch->part]);
        fitText(t, sizeof t, fBold, 350);
        text(818, 32, t, fBold, C_TEXT);
    }

    int myTurn = bd.turn == 1 && !matchOver;
    playerPanel(70, ch->opponent, 1, !myTurn && !matchOver);
    /* trang thai giua 2 khung */
    if (matchOver) {                               /* ket qua: o giua 2 khung, nhap nhay */
        COLORREF rc = matchResult == RES_X_WIN ? C_WIN : (matchResult == RES_DRAW ? C_DRAW : C_LOSE);
        int pulse = ((GetTickCount() - overTick) / 300) % 2 == 0;
        roundBox(816, 276, 352, 64, 20, pulse ? rc : mix(rc, C_PANEL, 0.3), rc, 0);
        const char *res = tr(matchResult == RES_X_WIN ? S_STORY_RESULT_WIN : (matchResult == RES_DRAW ? S_STORY_RESULT_DRAW : S_STORY_RESULT_LOSE));
        if (matchTimeout) {
            text(832, 284, tr(S_GUI_TIMEOUT), fSmall, RGB(15, 23, 42));
            textC(1004, 290, res, fH1, RGB(15, 23, 42));
        } else {
            textC(992, 290, res, fH1, RGB(15, 23, 42));
        }
    } else {
        roundBox(816, 280, 352, 56, 18, C_PANEL2, C_PANEL2, 0);
    }
    if (matchOver) {
    } else if (myTurn) {
        textC(992, 294, tr(S_GUI_YOUR_TURN), fBold, charColor(CH_YOU));
    } else {
        int dots = (int)(GetTickCount() / 350 % 4);
        snprintf(b, sizeof b, tr(S_GUI_THINKING), storyCharName(ch->opponent));
        size_t n = strlen(b);
        for (int i = 0; i < dots && n + 1 < sizeof b; i++) b[n++] = '.';
        b[n] = '\0';
        textC(992, 294, b, fBold, charColor(ch->opponent));
    }
    playerPanel(350, CH_YOU, 0, myTurn);

    if (matchOver) {
        COLORREF rc = matchResult == RES_X_WIN ? C_WIN : (matchResult == RES_DRAW ? C_DRAW : C_LOSE);
        if (GetTickCount() - overTick > 700) {
            button(816, 566, 352, 50, tr(S_GUI_CONTINUE), BTN_CONTINUE, rc, 1, 1);
            textC(992, 624, tr(S_GUI_CLICK_CONTINUE), fSmall, C_MUTED);
        }
    } else {
        if (bd.exactFive) textC(992, 626, tr(S_GUI_RULE_EXACT5), fSmall, RGB(250, 204, 21));
        else textC(992, 626, tr(S_GUI_HINT_MATCH), fSmall, C_MUTED);
        int bw = ch->allowUndo ? 168 : 352;
        if (ch->allowUndo) button(816, 566, 168, 50, tr(S_GUI_UNDO), BTN_UNDO, RGB(96, 165, 250), 0, !aiBusy && bd.moves > 0);
        button(ch->allowUndo ? 1000 : 816, 566, bw, 50, tr(S_GUI_GIVE_UP), BTN_GIVEUP, C_LOSE, 0, 1);
    }

    if (toast[0] && GetTickCount() - toastTick < 1800) {
        int w = textW(toast, fBody) + 48;
        roundBox(408 - w / 2, 650, w, 44, 44, RGB(30, 41, 59), RGB(250, 204, 21), 2);
        textC(408, 660, toast, fBody, C_TEXT);
    }

    dimAmt = 0;
    if (confirmQuit) {
        roundBox(370, 250, 460, 210, 26, RGB(15, 23, 42), C_LOSE, 2);
        textC(600, 278, tr(S_GUI_CONFIRM_QUIT), fH1, C_TEXT);
        textC(600, 322, tr(S_GUI_CONFIRM_QUIT_SUB), fBody, C_MUTED);
        button(392, 380, 200, 52, tr(S_GUI_KEEP_PLAYING), BTN_QUIT_NO, RGB(96, 165, 250), 1, 1);
        button(608, 380, 200, 52, tr(S_GUI_CONFIRM_YES), BTN_QUIT_YES, C_LOSE, 0, 1);
    }
}

static void tickMatch(void) {
    DWORD now = GetTickCount();
    long dt = (long)(now - lastTick);
    lastTick = now;
    if (screen != SCR_MATCH || matchOver || confirmQuit) return;
    int idx = bd.turn == 1 ? 0 : 1;
    leftMs[idx] -= dt;
    if (leftMs[idx] <= 0) {
        leftMs[idx] = 0;
        finishMatch(bd.turn == 1 ? RES_O_WIN : RES_X_WIN, 1);
    }
}

/* ================= dieu khien ================= */

static void goOutro(void) {
    dlgResult = matchResult;
    dlgWon = matchResult == RES_X_WIN;
    dlgTimeout = matchTimeout;
    if (dlgWon) {
        storyMarkWon(dlgChapter);
        storySave();
        if (dlgChapter + 1 < STORY_CHAPTERS) sel = dlgChapter + 1;
    }
    startDialog(dlgChapter, DLG_OUTRO);
}

static void giveUp(void) {
    InterlockedIncrement(&aiToken);
    aiBusy = 0;
    confirmQuit = 0;
    screen = SCR_SELECT;
    sel = dlgChapter;
}

static void doAction(int id) {
    if (id >= BTN_ROW0) {
        int i = id - BTN_ROW0;
        if (i == sel && storyUnlocked(i)) { startDialog(i, DLG_INTRO); soundPlay(SND_START); }
        else { sel = i; soundPlay(SND_MENU); }
        return;
    }
    switch (id) {
        case BTN_PLAY:
            if (storyUnlocked(sel)) startDialog(sel, DLG_INTRO);
            else { soundPlay(SND_ERROR); }
            break;
        case BTN_START: startMatch(); break;
        case BTN_BACK: screen = SCR_SELECT; sel = dlgWon && dlgMode == DLG_OUTRO && dlgChapter + 1 < STORY_CHAPTERS ? dlgChapter + 1 : dlgChapter; soundPlay(SND_MENU); break;
        case BTN_NEXT: startDialog(dlgChapter + 1, DLG_INTRO); break;
        case BTN_REMATCH: startMatch(); break;
        case BTN_SKIP: dlgSkip(); break;
        case BTN_CONTINUE: goOutro(); break;
        case BTN_UNDO: guiUndo(); break;
        case BTN_GIVEUP: if (!matchOver) { confirmQuit = 1; soundPlay(SND_MENU); } break;
        case BTN_QUIT_YES: giveUp(); break;
        case BTN_QUIT_NO: confirmQuit = 0; lastTick = GetTickCount(); break;
    }
}

static void onKey(int vk) {
    if (screen == SCR_SELECT) {
        if (vk == VK_UP || vk == 'W') { sel = (sel + STORY_CHAPTERS - 1) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (vk == VK_DOWN || vk == 'S') { sel = (sel + 1) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (vk == VK_LEFT || vk == 'A') { sel = (sel / 5 * 5 + STORY_CHAPTERS - 5) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (vk == VK_RIGHT || vk == 'D') { sel = (sel / 5 * 5 + 5) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (vk == VK_RETURN) doAction(BTN_PLAY);
        else if (vk == VK_ESCAPE) DestroyWindow(hwnd);
    } else if (screen == SCR_DIALOG) {
        if (!dlgDone) {
            if (vk == VK_RETURN || vk == VK_SPACE) dlgAdvance();
            else if (vk == VK_ESCAPE) dlgSkip();
        } else {
            if (vk == VK_RETURN || vk == VK_SPACE) {
                if (dlgMode == DLG_INTRO) doAction(BTN_START);
                else if (dlgWon && dlgChapter == STORY_CHAPTERS - 1) doAction(BTN_BACK);
                else doAction(dlgWon ? BTN_NEXT : BTN_REMATCH);
            } else if (vk == VK_ESCAPE) doAction(BTN_BACK);
        }
    } else {
        if (confirmQuit) {
            if (vk == 'Y') doAction(BTN_QUIT_YES);
            else if (vk == VK_RETURN || vk == VK_ESCAPE || vk == 'N') doAction(BTN_QUIT_NO);
            return;
        }
        if (matchOver) {
            if (vk == VK_RETURN || vk == VK_SPACE) { if (GetTickCount() - overTick > 700) goOutro(); }
            return;
        }
        hoverR = -1;
        if (vk == VK_UP || vk == 'W') { if (curR > 0) curR--; }
        else if (vk == VK_DOWN || vk == 'S') { if (curR < bd.rows - 1) curR++; }
        else if (vk == VK_LEFT || vk == 'A') { if (curC > 0) curC--; }
        else if (vk == VK_RIGHT || vk == 'D') { if (curC < bd.cols - 1) curC++; }
        else if (vk == VK_RETURN || vk == VK_SPACE) playerMove(curR, curC);
        else if (vk == 'U') guiUndo();
        else if (vk == VK_ESCAPE) doAction(BTN_GIVEUP);
    }
}

static int hitAt(int x, int y) {
    for (int i = hitCount - 1; i >= 0; i--)
        if (x >= hits[i].r.left && x < hits[i].r.right && y >= hits[i].r.top && y < hits[i].r.bottom) return hits[i].id;
    return BTN_NONE;
}

static void onMouseMove(int x, int y) {
    mouseX = x;
    mouseY = y;
    hoverBtn = hitAt(x, y);
    hoverR = hoverC = -1;
    if (screen == SCR_MATCH && hoverBtn == BTN_NONE && !matchOver && !confirmQuit) {
        int bx, by, cs;
        boardGeom(&bx, &by, &cs);
        if (x >= bx && y >= by && x < bx + cs * bd.cols && y < by + cs * bd.rows) {
            hoverR = (y - by) / cs;
            hoverC = (x - bx) / cs;
        }
    }
}

static void onClick(int x, int y) {
    onMouseMove(x, y);
    if (hoverBtn != BTN_NONE) { doAction(hoverBtn); return; }
    if (screen == SCR_DIALOG && !dlgDone) dlgAdvance();
    else if (screen == SCR_MATCH) {
        if (matchOver) { if (GetTickCount() - overTick > 700) goOutro(); }
        else if (hoverR >= 0) playerMove(hoverR, hoverC);
    }
}

/* ================= cua so ================= */

static HFONT font(const char *face, int size, int weight, int italic) {
    return CreateFontW(-size, 0, 0, 0, weight, italic, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH, W(face));
}

static void makeFonts(void) {
    fTitle = font("Segoe UI", 40, FW_BOLD, 0);
    fH1 = font("Segoe UI", 28, FW_BOLD, 0);
    fH2 = font("Segoe UI", 24, FW_SEMIBOLD, 0);
    fBody = font("Segoe UI", 19, FW_NORMAL, 0);
    fBodyI = font("Segoe UI", 22, FW_NORMAL, 1);
    fSmall = font("Segoe UI", 16, FW_NORMAL, 0);
    fBold = font("Segoe UI", 19, FW_BOLD, 0);
    fBig = font("Segoe UI", 52, FW_HEAVY, 0);
    fHand = font("Segoe UI", 20, FW_SEMIBOLD, 1);     /* "chu viet tay" tren giay vo (Segoe Print thieu dau tieng Viet) */
    fNum = font("Consolas", 17, FW_BOLD, 0);
    fVS = font("Segoe UI", 84, FW_HEAVY, 1);
}

static void freeFonts(void) {
    HFONT all[] = { fTitle, fH1, fH2, fBody, fBodyI, fSmall, fBold, fBig, fHand, fNum, fVS };
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) DeleteObject(all[i]);
}

/* Khung LW x LH phong vua kin vung client (giu ti le), dat giua. */
static void storyLayout(HWND h) {
    RECT cr;
    GetClientRect(h, &cr);
    if (cr.right < 1 || cr.bottom < 1) return;
    double sx = cr.right / (double)LW, sy = cr.bottom / (double)LH;
    scale = sx < sy ? sx : sy;
    if (scale < 0.3) scale = 0.3;
    offX = (int)((cr.right - LW * scale) / 2);
    offY = (int)((cr.bottom - LH * scale) / 2);
}

static void setStoryFullscreen(int on) {
    on = on ? 1 : 0;
    if (on != fullscreen) {
        guiSetFullscreen(hwnd, on, &prevPlace);
        fullscreen = on;
    }
    appFullscreen = on;
    storyLayout(hwnd);
    InvalidateRect(hwnd, NULL, FALSE);
}

static void paint(HDC target) {
    RECT cr;
    GetClientRect(hwnd, &cr);
    HDC mem = CreateCompatibleDC(target);
    HBITMAP bmp = CreateCompatibleBitmap(target, cr.right, cr.bottom);
    HGDIOBJ ob = SelectObject(mem, bmp);
    SetDCBrushColor(mem, RGB(8, 10, 20));                /* phan thua 2 ben (man hinh khac ti le 5:3) */
    FillRect(mem, &cr, (HBRUSH)GetStockObject(DC_BRUSH));
    SetGraphicsMode(mem, GM_ADVANCED);
    XFORM xf = { (FLOAT)scale, 0, 0, (FLOAT)scale, (FLOAT)offX, (FLOAT)offY };
    SetWorldTransform(mem, &xf);
    IntersectClipRect(mem, 0, 0, LW, LH);
    dc = mem;
    hitCount = 0;
    if (screen == SCR_SELECT) drawSelect();
    else if (screen == SCR_DIALOG) drawDialog();
    else drawMatch();
    ModifyWorldTransform(mem, NULL, MWT_IDENTITY);   /* chep anh dem theo diem anh that */
    BitBlt(target, 0, 0, cr.right, cr.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, ob);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TIMER:
            tickMatch();
            InvalidateRect(h, NULL, FALSE);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(h, &ps);
            paint(hdc);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_SIZE:
            storyLayout(h);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        case WM_GETMINMAXINFO: {
            MINMAXINFO *mm = (MINMAXINFO *)lp;
            mm->ptMinTrackSize.x = LW / 2;
            mm->ptMinTrackSize.y = LH / 2;
            return 0;
        }
        case WM_MOUSEMOVE:
            onMouseMove((int)(((short)LOWORD(lp) - offX) / scale), (int)(((short)HIWORD(lp) - offY) / scale));
            return 0;
        case WM_LBUTTONDOWN:
            onClick((int)(((short)LOWORD(lp) - offX) / scale), (int)(((short)HIWORD(lp) - offY) / scale));
            return 0;
        case WM_SYSKEYDOWN:                              /* Alt+Enter: doi toan man hinh */
            if (wp == VK_RETURN) { setStoryFullscreen(!fullscreen); return 0; }
            break;
        case WM_KEYDOWN:
            if (wp == VK_F11) { setStoryFullscreen(!fullscreen); return 0; }
            onKey((int)wp);
            return 0;
        case WM_AIDONE:
            if ((LONG)lp == aiToken && screen == SCR_MATCH && !matchOver) {
                int r = (int)wp / 256, c = (int)wp % 256;
                aiBusy = 0;
                if (boardInside(&bd, r, c) && bd.cell[r][c] == 0) afterMove(boardPlay(&bd, r, c), -1);
                else finishMatch(RES_DRAW, 0);              /* may khong con o de danh */
            }
            return 0;
        case WM_DESTROY:
            running = 0;
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void setupScale(void) {
    typedef BOOL (WINAPI *DpiFn)(void);
    DpiFn fn = (DpiFn)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware");
    if (fn) fn();
    HDC s = GetDC(NULL);
    double dpi = GetDeviceCaps(s, LOGPIXELSX) / 96.0;
    ReleaseDC(NULL, s);
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    double fitW = (wa.right - wa.left - 40) / (double)LW, fitH = (wa.bottom - wa.top - 60) / (double)LH;
    scale = dpi;
    if (scale > fitW) scale = fitW;
    if (scale > fitH) scale = fitH;
    if (scale < 0.5) scale = 0.5;
}

void guiStoryRun(void) {
    HINSTANCE inst = GetModuleHandleW(NULL);
    static int registered;
    if (!registered) {
        WNDCLASSW wc;
        memset(&wc, 0, sizeof wc);
        wc.lpfnWndProc = wndProc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
        wc.lpszClassName = L"CaroStoryWindow";
        RegisterClassW(&wc);
        registered = 1;
    }
    setupScale();
    makeFonts();
    storyLoad();
    sel = storyCleared() < STORY_CHAPTERS ? storyCleared() : STORY_CHAPTERS - 1;
    screen = SCR_SELECT;
    hoverBtn = BTN_NONE;

    DWORD style = WS_OVERLAPPEDWINDOW;                   /* co gian / phong to duoc */
    RECT r = { 0, 0, (LONG)(LW * scale), (LONG)(LH * scale) };
    AdjustWindowRect(&r, style, FALSE);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + (wa.right - wa.left - ww) / 2, y = wa.top + (wa.bottom - wa.top - wh) / 2;
    hwnd = CreateWindowW(L"CaroStoryWindow", W(tr(S_GUI_WINDOW_TITLE)), style, x, y, ww, wh, NULL, NULL, inst, NULL);
    if (!hwnd) { freeFonts(); return; }
    fullscreen = 0;
    storyLayout(hwnd);
    if (appFullscreen) setStoryFullscreen(1);            /* mo toan man hinh (F11 de ra cua so) */
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    SetTimer(hwnd, TIMER_ID, 16, NULL);
    running = 1;
    MSG m;
    while (running && GetMessageW(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    InterlockedIncrement(&aiToken);
    waitAi();
    if (IsWindow(hwnd)) DestroyWindow(hwnd);
    hwnd = NULL;
    freeFonts();
    avatarFreeCache();
    goFreeCache();
    /* bo cac thong diep con sot (vd WM_AIDONE) */
    while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {}
}
