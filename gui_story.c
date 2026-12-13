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
#include <math.h>
#include <wchar.h>
#include <stdlib.h>
#include <ctype.h>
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
#include "utf8.h"
#include "video.h"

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
enum { SCR_SELECT, SCR_DIALOG, SCR_MATCH, SCR_NAME, SCR_PROLOGUE, SCR_PVP_NAME, SCR_PVP_CHAR, SCR_PVP_TIME, SCR_PVP_ARENA,
       SCR_MODE, SCR_AI_LEVEL, SCR_LOAD, SCR_HISTORY, SCR_SETTINGS, SCR_REPLAY };
enum { DLG_INTRO, DLG_OUTRO };

/* Ban co cua chuong (chuong 1: nen dat; con lai: theo phan). */
static const StoryBoard *boardOf(const Chapter *ch) { return storyChapterBoard((int)(ch - storyGet(0))); }

enum {                          /* nut bam (id) */
    BTN_NONE, BTN_PLAY, BTN_START, BTN_BACK, BTN_NEXT, BTN_REMATCH, BTN_SKIP,
    BTN_CONTINUE, BTN_UNDO, BTN_GIVEUP, BTN_QUIT_YES, BTN_QUIT_NO, BTN_NAME_OK, BTN_PRO_NEXT, BTN_PRO_SKIP,
    BTN_PVP_OK, BTN_PVP_BACK, BTN_PVP_REMATCH, BTN_PVP_LOBBY,
    BTN_SAVE, BTN_SAVE_OK, BTN_SAVE_CANCEL, BTN_SAVE_YES, BTN_SAVE_NO, BTN_SAVE_QUIT,
    BTN_LOAD_OK, BTN_REPLAY, BTN_EXPORT_VIDEO,
    BTN_REP_FIRST, BTN_REP_PREV, BTN_REP_PLAY, BTN_REP_NEXT, BTN_REP_LAST, BTN_REP_SPEED, BTN_REP_BACK, BTN_REP_BAR,
    BTN_VID_CANCEL, BTN_VID_OPEN, BTN_VID_FOLDER, BTN_VID_CLOSE,
    BTN_HIST_CLEAR, BTN_HIST_YES, BTN_HIST_NO, BTN_SET_DONE, BTN_SET_TEST,
    BTN_LANG_VI, BTN_LANG_EN, BTN_LIST_UP, BTN_LIST_DOWN,
    BTN_ROW0 = 100,             /* + chuong 0..19 */
    BTN_PVP_OPT0 = 200,         /* + lua chon 0..3 (che do / thoi gian / san dau) */
    BTN_FILE0 = 300,            /* + file dang hien (man tai van / hop luu van) */
    BTN_SET0 = 400,             /* + dong cai dat 0..5 */
    BTN_VOL0 = 420              /* + muc am luong 0..10 */
};

/* nguoi dau nguoi: dat ten 2 nguoi -> chon nhan vat (22 nhan vat cot truyen) -> thoi gian -> san dau -> thi dau */
static int pvp;                 /* 1: dang o che do nguoi dau nguoi */
static int pvpStep;             /* man dat ten: 0 = nguoi 1, 1 = nguoi 2 */
static int pvpChar[2] = { CH_YOU, CH_JIN };   /* nhan vat 2 nguoi chon (0..CH_COUNT-1) */
static int pvpCharStep;         /* man chon nhan vat: 0 = nguoi 1 chon, 1 = nguoi 2 chon */
static int pvpTimeSel = 1;      /* 0..2 -> PVP_TIMES */
static int pvpArena;            /* 0..3 = phan cot truyen */
static const int PVP_TIMES[3] = { TIME_5_MIN, TIME_10_MIN, TIME_15_MIN };
/* van tu do (khong phai cot truyen): pvp = 1, gameAi = AI_NONE (2 nguoi) hoac muc may (may cam O) */
static int gameAi;
static int modeSel;             /* man chon che do: 0 = nguoi vs nguoi, 1 = nguoi vs may */
static int aiLevelSel;          /* man chon do kho may: 0 = De, 1 = Trung binh, 2 = Kho */
static StoryBoard gameSB;       /* ban co cua van tu do (ban sao cua san; van tai tu file cu: 12 x 12) */
static int baseElapsed;         /* giay da choi truoc khi tai van */
static char loadedFile[64];     /* file vua tai (goi y ten khi luu lai) */
static int saveOpen, saveAsk, saveQuit, matchSaved;    /* hop luu van; saveAsk: dang hoi ghi de; saveQuit: luu xong thi thoat; matchSaved: da luu, chua co nuoc moi */
static char fileBuf[FILE_BASE_MAX + 1];    /* ten file dang go (ASCII) */
static char saveMsg[160];
static DWORD saveMsgTick;
static long moveLeft[BOARD_MAX_CELLS][2];  /* dong ho con lai cua X / O sau moi nuoc da danh */
static int matchElapsedSec;                /* thoi gian van chot tai thoi diem ket thuc */
static int enteredFromLoad;                /* 1: vao tran tu man Tai van */

/* xem lai tran da ket thuc (SCR_REPLAY) */
static GameSave repSave;
static StoryBoard repSB;
static int repPart;
static char repFileName[FILE_NAME_LEN];
static int repMoveCount, repStep, repPlaying, repSpeed = 1;
static short repR[SAVE_MAX_MOVES], repC[SAVE_MAX_MOVES];
static long repLeft[SAVE_MAX_MOVES][2];
static DWORD repLastTick;
static RECT repBarRect;

/* xuat video tran danh (overlay tren SCR_LOAD / SCR_REPLAY) */
enum { VID_IDLE = 0, VID_EXPORTING = 1, VID_DONE = 2 };
static int vidState, videoRendering, vidPulseOn;
static GameSave vidSave;
static StoryBoard vidSB;
static int vidPart;
static int vidMoveCount, vidFpm, vidTotalSteps, vidCurStep;
static short vidR[SAVE_MAX_MOVES], vidC[SAVE_MAX_MOVES];
static long vidLeft[SAVE_MAX_MOVES][2];
static char vidPath[MAX_PATH];
static VideoWriter *vidWriter;
static HDC vidDC;
static HBITMAP vidBmp;
static HGDIOBJ vidOldBmp;
static unsigned char *vidPixels;
static char repSbVi[64], repSbEn[64], vidSbVi[64], vidSbEn[64];

static void drawSaveBox(void);
static void drawVideoModal(void);
static void replayTick(void);
static void exportTick(void);
static void exportCancel(int silent);

static HWND hwnd;
static int running;
static double scale = 1.0;
static int offX, offY;                  /* goc khung LW x LH trong cua so (nam giua khi co gian) */
static WNDPROC hostProc;                /* ham xu ly cu cua cua so sanh cho (tra lai khi thoat) */
static WCHAR nameW[NAME_CHARS + 1];     /* man dat ten: chu dang go */
static int nameLen;
static DWORD nameWarnTick;              /* thoi diem bao loi dat ten (0 = khong bao) */
static int nameWarnKind;                /* 1 = chua nhap ten, 2 = trung ten */
static char pvpTyped[2][NAME_LEN];      /* ten da go o cac buoc dat ten (de quay lai khong mat) */
#define PRO_SLIDES STORY_PROLOGUE
static int proIdx;                      /* man mo dau: tranh dang xem (0..PRO_SLIDES-1) */
static DWORD proStart;                  /* luc bat dau tranh hien tai (chu hien dan) */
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
static const COLORREF PART_COLOR[STORY_PARTS] = {   /* lang (vang den long), rung (xanh reu), vuong do (vang kim), nui rong (do) */
    RGB(245, 158, 11), RGB(16, 185, 129), RGB(96, 165, 250), RGB(239, 68, 68)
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
enum { PM_NORMAL = AV_NORMAL, PM_DIM = AV_DIM, PM_SHADOW = AV_SHADOW, PM_SAD = AV_SAD };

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

static void polyF(const POINT *p, int n, COLORREF c) {        /* da giac to dac (theo dimc) */
    SetDCBrushColor(dc, dimc(c));
    HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
    HGDIOBJ ob = SelectObject(dc, GetStockObject(DC_BRUSH));
    Polygon(dc, p, n);
    SelectObject(dc, ob);
    SelectObject(dc, op);
}

/* Nui rang cua tu ben trai sang phai: dinh cao h1..h2, day o baseY. */
static void mountainRange(int baseY, int lo, int hi, int step, unsigned seed, COLORREF c) {
    POINT p[64];
    int n = 0;
    rngState = seed;
    p[n].x = 0; p[n].y = baseY; n++;
    for (int x = 0; x <= LW && n < 62; x += step) {
        p[n].x = x; p[n].y = baseY - lo - rnd(hi - lo + 1); n++;
        if (n < 62 && x + step / 2 <= LW) { p[n].x = x + step / 2; p[n].y = baseY - lo / 3 - rnd(lo / 2 + 1); n++; }
    }
    p[n].x = LW; p[n].y = baseY; n++;
    polyF(p, n, c);
}

static void pineTree(int x, int baseY, int h, COLORREF c) {
    for (int k = 0; k < 3; k++) {
        int w = h * (5 - k) / 10, top = baseY - h + k * h / 4, bot = baseY - h / 4 + k * h / 6 - h / 3 + h / 3;
        POINT t[3] = { { x, top }, { x + w / 2, bot - (2 - k) * h / 6 }, { x - w / 2, bot - (2 - k) * h / 6 } };
        polyF(t, 3, c);
    }
    fill(x - h / 30 - 2, baseY - h / 4, h / 15 + 4, h / 4, c);
}

/* Phan 1: lang Khoi Dau dem le hoi - doi, mai nha tranh, den long, cay soi gia, trang do. */
static void bgVillage(void) {
    vgradient(0, 0, LW, 470, RGB(36, 24, 64), RGB(196, 96, 74));
    disc(1010, 120, 58, RGB(250, 120, 90));                                 /* trang dang hoa do */
    disc(1010, 120, 50, RGB(254, 160, 120));
    rngState = 5;
    for (int i = 0; i < 50; i++) fill(rnd(LW), rnd(260), 2, 2, RGB(255, 236, 210));
    mountainRange(470, 60, 150, 160, 9, RGB(84, 52, 86));
    vgradient(0, 440, LW, 280, RGB(70, 92, 56), RGB(40, 54, 34));
    for (int i = 0; i < 5; i++) {                                           /* nha mai tranh */
        int x = 520 + i * 130, y = 440 + (i % 2) * 18, w = 104;
        fill(x, y, w, 70, RGB(150, 110, 76));
        POINT roof[3] = { { x - 14, y + 4 }, { x + w / 2, y - 52 }, { x + w + 14, y + 4 } };
        polyF(roof, 3, RGB(196, 150, 70));
        fill(x + 16, y + 22, 22, 22, RGB(255, 200, 110));                   /* cua so sang */
        fill(x + 64, y + 30, 22, 40, RGB(90, 60, 40));
    }
    fill(230, 230, 40, 300, RGB(84, 56, 36));                               /* cay soi gia */
    disc(250, 210, 130, RGB(40, 84, 46)); disc(150, 260, 86, RGB(46, 96, 52)); disc(350, 250, 96, RGB(44, 92, 50));
    for (int i = 0; i < 9; i++) {                                           /* day den long */
        int x = 380 + i * 90, y = 330 + (i % 2) * 10;
        if (i) line(x - 90, 330 + ((i - 1) % 2) * 10, x, y, 2, RGB(60, 40, 30));
        disc(x, y + 16, 13, i % 3 ? RGB(250, 140, 50) : RGB(239, 68, 68));
        disc(x, y + 16, 7, RGB(254, 230, 150));
    }
}

/* Phan 2: Rung Suong Mu - hang thong cao, ho suong, dom dom, suong trang. */
static void bgForest(void) {
    vgradient(0, 0, LW, LH, RGB(14, 30, 40), RGB(30, 64, 62));
    disc(220, 110, 44, RGB(214, 230, 220));
    disc(234, 100, 38, RGB(14, 30, 40));                                     /* trang khuyet */
    for (int i = 0; i < 14; i++) pineTree(40 + i * 90, 520, 260 + (i * 37) % 120, RGB(22, 48, 50));
    vgradient(0, 470, LW, 250, RGB(24, 56, 52), RGB(12, 30, 30));
    roundBox(700, 560, 420, 70, 70, RGB(120, 170, 180), RGB(120, 170, 180), 0);   /* ho suong */
    roundBox(740, 572, 340, 40, 40, RGB(170, 210, 214), RGB(170, 210, 214), 0);
    for (int i = 0; i < 9; i++) pineTree(-20 + i * 150, 720, 300 + (i * 53) % 90, RGB(8, 22, 24));
    rngState = 21;
    for (int i = 0; i < 4; i++) {                                           /* dai suong */
        int y = 380 + i * 70;
        roundBox(-60 + rnd(200), y, 700 + rnd(500), 30, 30, mix(RGB(150, 190, 190), RGB(30, 64, 62), 0.55),
                 mix(RGB(150, 190, 190), RGB(30, 64, 62), 0.55), 0);
    }
    for (int i = 0; i < 26; i++) disc(rnd(LW), 200 + rnd(480), 3, RGB(216, 250, 140));   /* dom dom */
}

/* Phan 3: Vuong Do - tuong thanh, thap co co, co hieu, ngon duoc, nen da. */
static void bgCapital(void) {
    vgradient(0, 0, LW, 520, RGB(40, 56, 110), RGB(150, 120, 160));
    rngState = 8;
    for (int i = 0; i < 40; i++) fill(rnd(LW), rnd(240), 2, 2, RGB(230, 230, 250));
    for (int i = 0; i < 4; i++) {                                           /* thap */
        int x = 120 + i * 300, w = 110, top = 130 + (i % 2) * 50;
        fill(x, top, w, 400, RGB(96, 100, 124));
        POINT cone[3] = { { x - 12, top }, { x + w / 2, top - 110 }, { x + w + 12, top } };
        polyF(cone, 3, RGB(58, 70, 130));
        fill(x + w / 2 - 2, top - 150, 4, 44, RGB(60, 60, 70));
        POINT flag[3] = { { x + w / 2 + 2, top - 150 }, { x + w / 2 + 42, top - 138 }, { x + w / 2 + 2, top - 126 } };
        polyF(flag, 3, RGB(250, 204, 21));
        fill(x + 38, top + 60, 34, 50, RGB(255, 214, 120));
    }
    fill(0, 360, LW, 170, RGB(120, 124, 146));                              /* tuong thanh */
    for (int x = 0; x < LW; x += 60) fill(x, 336, 36, 26, RGB(120, 124, 146));
    for (int y = 380; y < 530; y += 30)
        for (int x = (y / 30) % 2 * 40; x < LW; x += 80) fill(x, y, 2, 28, RGB(96, 100, 120));
    if (!bgNoBanner)
        for (int i = 0; i < 5; i++) {                                       /* co hieu hoang gia */
            int x = 90 + i * 240;
            fill(x, 380, 70, 110, RGB(150, 24, 36));
            POINT tip[3] = { { x, 490 }, { x + 35, 470 }, { x + 70, 490 } };
            polyF(tip, 3, RGB(120, 34, 60));
            disc(x + 35, 425, 16, RGB(250, 204, 21));
        }
    vgradient(0, 530, LW, 190, RGB(92, 86, 96), RGB(52, 48, 58));           /* san da */
    for (int i = 0; i < 6; i++) {                                           /* duoc */
        int x = 50 + i * 220;
        fill(x, 520, 8, 40, RGB(80, 56, 36));
        disc(x + 4, 512, 12, RGB(251, 146, 60));
        disc(x + 4, 510, 6, RGB(254, 240, 138));
    }
}

/* Phan 4: Hac Long Son - trang mau khong lo, nui den, lau dai tren dinh, dung nham, tro bay. */
static void bgDragonPeak(void) {
    vgradient(0, 0, LW, LH, RGB(30, 6, 14), RGB(70, 14, 20));
    disc(860, 170, 120, RGB(120, 20, 24));
    disc(860, 170, 104, RGB(200, 40, 36));                                  /* trang mau */
    disc(830, 150, 18, RGB(170, 30, 30)); disc(900, 200, 12, RGB(170, 30, 30));
    mountainRange(560, 120, 260, 180, 31, RGB(28, 14, 24));
    POINT peak[] = { { 380, 560 }, { 560, 160 }, { 610, 130 }, { 660, 170 }, { 840, 560 } };
    polyF(peak, 5, RGB(18, 8, 16));
    for (int i = 0; i < 3; i++) {                                           /* lau dai tren dinh */
        int x = 560 + i * 34;
        fill(x, 70 + (i == 1 ? -20 : 0), 26, 90, RGB(12, 4, 10));
        POINT sp[3] = { { x - 4, 70 + (i == 1 ? -20 : 0) }, { x + 13, 30 + (i == 1 ? -24 : 0) }, { x + 30, 70 + (i == 1 ? -20 : 0) } };
        polyF(sp, 3, RGB(12, 4, 10));
        fill(x + 10, 100, 6, 10, RGB(250, 70, 50));
    }
    vgradient(0, 560, LW, 160, RGB(40, 10, 14), RGB(16, 4, 8));
    rngState = 44;
    for (int i = 0; i < 7; i++) {                                           /* khe dung nham */
        int x = rnd(LW), w = 80 + rnd(160);
        line(x, 600 + rnd(100), x + w, 600 + rnd(100), 4, RGB(251, 120, 40));
    }
    for (int i = 0; i < 40; i++) fill(rnd(LW), rnd(LH), 3, 3, i % 3 ? RGB(251, 146, 60) : RGB(120, 110, 110));   /* tro + tan lua */
}

static void background(int part) {
    switch (part) {
        case 0: bgVillage(); break;
        case 1: bgForest(); break;
        case 2: bgCapital(); break;
        default: bgDragonPeak(); break;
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
/* Ban co / phan (canh nen) cua tran dang choi: cot truyen theo chuong, nguoi dau nguoi theo san da chon. */
/* San dau nguoi dau nguoi: Phan 1 = nen dat duoi goc soi 15 x 15 (nhu chuong 1), Phan 2-4 = ban co cua phan. */
static const StoryBoard *arenaBoard(int part) { return part == 0 ? storyChapterBoard(0) : storyBoard(part); }
static const StoryBoard *curBoard(void) {
    if (videoRendering) return &vidSB;
    if (screen == SCR_REPLAY) return &repSB;
    return pvp ? &gameSB : boardOf(curCh());
}
static int curPart(void) {
    if (videoRendering) return vidPart;
    if (screen == SCR_REPLAY) return repPart;
    return pvp ? pvpArena : curCh()->part;
}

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
    snprintf(b, sizeof b, tr(S_STORY_NIGHT), sel + 1, STORY_CHAPTERS, STORY_CHAPTERS - sel - 1);   /* dem nguoc trang mau */
    int nw = textW(b, fBold);
    disc(LW - 48 - nw - 22, 44, 13, RGB(220, 38, 38));
    disc(LW - 48 - nw - 26, 40, 6, RGB(248, 113, 113));
    text(LW - 44 - nw, 32, b, fBold, RGB(252, 165, 165));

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
    const StoryBoard *sb = boardOf(ch);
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
        int exact5 = boardOf(ch)->exactFive;
        roundBox(450, 168, 300, exact5 ? 172 : 150, 24, RGB(15, 23, 42), RGB(15, 23, 42), 0);
        if (exact5) textC(600, 310, tr(S_GUI_CHIP_EXACT5), fSmall, RGB(250, 204, 21));
        drawVS(600, 164);
        snprintf(b, sizeof b, tr(S_STORY_MATCH_INFO), levelName(ch->aiLevel), ch->timeLimit / 60);
        textC(600, 266, b, fSmall, C_MUTED);
        textC(600, 288, storyText(boardOf(ch)->name), fSmall, PART_COLOR[ch->part]);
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
    aiJobLevel = pvp ? gameAi : curCh()->aiLevel;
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
    const StoryBoard *sb = curBoard();
    InterlockedIncrement(&aiToken);              /* bo ket qua may cu (neu con) */
    waitAi();
    boardInit(&bd, sb->rows, sb->cols);
    bd.exactFive = sb->exactFive;                 /* Phan 4: luat Gomoku chuan (dung 5 quan) */
    memset(moveLeft, 0, sizeof moveLeft);
    curR = sb->rows / 2;
    curC = sb->cols / 2;
    leftMs[0] = leftMs[1] = (long)(pvp ? PVP_TIMES[pvpTimeSel] : ch->timeLimit) * 1000L;
    lastTick = matchStartTick = GetTickCount();
    matchOver = matchTimeout = confirmQuit = undoUsed = aiBusy = 0;
    saveOpen = saveAsk = saveQuit = matchSaved = 0;
    baseElapsed = matchElapsedSec = 0;
    toast[0] = '\0';
    screen = SCR_MATCH;
    soundPlay(SND_START);
}

static void finishMatch(int res, int timeout) {
    const Chapter *ch = curCh();
    matchOver = 1;
    matchResult = res;
    matchTimeout = timeout;
    matchSaved = 0;                               /* ket thuc van: cho luu lai trang thai da xong */
    overTick = GetTickCount();
    InterlockedIncrement(&aiToken);
    aiBusy = 0;
    int secs = (int)((GetTickCount() - matchStartTick) / 1000);
    matchElapsedSec = secs + baseElapsed;
    if (pvp) {                                    /* nguoi dau nguoi / dau may: ghi ten 2 ben, cong ti so */
        historyAppendEntry(res, session.name[0], session.name[1], bd.moves, matchElapsedSec);
        recordResult(res);
        soundPlay(res == RES_DRAW || (gameAi && res == RES_O_WIN) ? SND_DRAW : SND_WIN);
        return;
    }
    historyAppendEntry(res, storyCharName(CH_YOU), storyCharName(ch->opponent), bd.moves, matchElapsedSec);
    int won = res == RES_X_WIN;
    soundPlay(res == RES_DRAW || !won ? SND_DRAW : SND_WIN);
}

static void afterMove(int res, int mark) {
    matchSaved = 0;
    if (res != RES_NONE) { finishMatch(res, 0); return; }
    if (bd.lastOverline && (mark == 1 || (pvp && !gameAi))) showToast(tr(S_GUI_OVERLINE));   /* 6 quan tro len: khong tinh */
    soundPlay(mark == 1 ? SND_PLACE_X : SND_PLACE_O);
    if ((!pvp || gameAi) && bd.turn == -1) startAi();
}

static void playerMove(int r, int c) {
    if (matchOver || confirmQuit || saveOpen || aiBusy || ((!pvp || gameAi) && bd.turn != 1)) return;   /* 2 nguoi: luan phien */
    if (!boardInside(&bd, r, c)) return;
    if (bd.cell[r][c] != 0) { soundPlay(SND_ERROR); showToast(tr(S_CELL_TAKEN)); return; }
    int mark = bd.turn;
    curR = r;
    curC = c;
    int res = boardPlay(&bd, r, c);
    if (res != BOARD_ILLEGAL && bd.moves > 0) {
        moveLeft[bd.moves - 1][0] = leftMs[0];
        moveLeft[bd.moves - 1][1] = leftMs[1];
    }
    afterMove(res, mark);
}

/* Di lai: xoa nuoc cua may va nuoc cua nguoi choi ngay truoc do (giong che do console). */
static void guiUndo(void) {
    if (matchOver || confirmQuit || saveOpen || aiBusy) return;
    if (pvp && !gameAi) { soundPlay(SND_ERROR); showToast(tr(S_PVP_NO_UNDO)); return; }
    if (!pvp && !curCh()->allowUndo) { soundPlay(SND_ERROR); showToast(tr(S_STORY_NO_UNDO)); return; }
    int r = curR, c = curC, lr, lc, any = 0;
    if (boardLastMove(&bd, &lr, &lc) && bd.cell[lr][lc] == -1) any |= boardUndo(&bd, &r, &c);
    if (boardLastMove(&bd, &lr, &lc) && bd.cell[lr][lc] == 1) any |= boardUndo(&bd, &r, &c);
    if (!any) { soundPlay(SND_ERROR); showToast(tr(S_UNDO_NONE)); return; }
    matchSaved = 0;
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
    int style = curBoard()->style;
    int padTop = style == BOARD_STYLE_PAPER ? 42 : (style == BOARD_STYLE_WORLD ? GO_MARGIN + 8 : (style == BOARD_STYLE_GROUND ? 40 : 26));
    int padSide = style == BOARD_STYLE_PAPER ? 48 : (style == BOARD_STYLE_WORLD ? GO_MARGIN + 8 : (style == BOARD_STYLE_GROUND ? 40 : 26));
    int c1 = (areaW - 2 * padSide) / bd.cols, c2 = (areaH - 2 * padTop) / bd.rows;
    int c = c1 < c2 ? c1 : c2;
    if (c > 44) c = 44;
    *cell = c;
    *bx = areaX + (areaW - c * bd.cols) / 2 + (style == BOARD_STYLE_PAPER ? 12 : 0);
    *by = areaY + padTop + (areaH - 2 * padTop - c * bd.rows) / 2;
}

static unsigned pieceHash(int a, int b) {
    unsigned h = (unsigned)a * 73856093u ^ (unsigned)b * 19349663u;
    h ^= h >> 13; h *= 1274126177u;
    return h ^ (h >> 16);
}

/* Quan da tu nhien: vien meo mo khong deu, mat san sui (cham dom sang / toi), co vet nut, bong do duoi.
 * mark = 1: da den (nguoi choi), -1: da trang (may). Hinh dang co dinh theo vi tri o. */
static void stonePiece(int mark, int cx, int cy, int cell) {
    unsigned h = pieceHash(cx * 3 + 1, cy * 7 + 5);
    double R = cell * 0.41, rot = (h % 628) / 100.0;
    double ax = 0.92 + ((h >> 4) % 13) / 100.0, ay = 0.86 + ((h >> 9) % 13) / 100.0;   /* hoi det, khong tron deu */
    COLORREF base = mark == 1 ? RGB(52, 52, 56) : RGB(206, 202, 188);
    COLORREF light = mark == 1 ? RGB(92, 92, 98) : RGB(236, 233, 222);
    COLORREF dark = mark == 1 ? RGB(26, 26, 30) : RGB(160, 154, 138);
    POINT p[18], q[18];
    for (int k = 0; k < 18; k++) {
        double a = rot + k * 6.2831853 / 18;
        double rr = R * (0.84 + 0.2 * ((pieceHash((int)h, k) % 100) / 100.0));        /* mep go ghe */
        p[k].x = (LONG)(cx + cos(a) * rr * ax);
        p[k].y = (LONG)(cy + sin(a) * rr * ay);
        q[k].x = p[k].x + (LONG)(R * 0.12);
        q[k].y = p[k].y + (LONG)(R * 0.16);
    }
    polyF(q, 18, RGB(20, 14, 10));                                   /* bong do */
    polyF(p, 18, dark);
    POINT m[18];                                                     /* mat tren sang hon (khoi noi) */
    for (int k = 0; k < 18; k++) {
        m[k].x = (LONG)(cx - R * 0.08 + (p[k].x - cx) * 0.8);
        m[k].y = (LONG)(cy - R * 0.1 + (p[k].y - cy) * 0.8);
    }
    polyF(m, 18, base);
    disc(cx - (int)(R * 0.32), cy - (int)(R * 0.34), (int)(R * 0.26), light);   /* anh sang loang */
    for (int k = 0; k < 14; k++) {                                   /* san sui: dom ro */
        unsigned g = pieceHash((int)h + k, k * 31);
        double a = (g % 628) / 100.0, d = R * 0.7 * ((g >> 10) % 100) / 100.0;
        COLORREF sc = (g >> 3) & 1 ? light : dark;
        disc(cx + (int)(cos(a) * d * ax), cy + (int)(sin(a) * d * ay), 1 + (int)((g >> 20) % 2), sc);
    }
    if (h % 3 == 0) {                                                /* vet nut */
        double a = (h >> 12) % 628 / 100.0;
        line(cx - (int)(cos(a) * R * 0.5), cy - (int)(sin(a) * R * 0.5), cx + (int)(cos(a + 0.4) * R * 0.15),
             cy + (int)(sin(a + 0.4) * R * 0.15), 1, dark);
    }
    for (int k = 0; k < 18; k++) {                                   /* vien toi */
        int k2 = (k + 1) % 18;
        line(p[k].x, p[k].y, p[k2].x, p[k2].y, 1, mark == 1 ? RGB(14, 14, 16) : RGB(118, 110, 92));
    }
}

/* Net muc ve tay: doan thang chia nhieu khuc, moi khuc lech ngau nhien (co dinh theo seed). */
static void inkLine(double x0, double y0, double x1, double y1, int w, COLORREF c, unsigned seed, double wob) {
    int n = 6;
    double px = x0, py = y0, len = sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
    double nx = len > 0 ? -(y1 - y0) / len : 0, ny = len > 0 ? (x1 - x0) / len : 0;   /* phap tuyen */
    for (int k = 1; k <= n; k++) {
        double t = (double)k / n, j = k < n ? (((pieceHash((int)seed, k) % 100) / 100.0) - 0.5) * 2 * wob : 0;
        double x = x0 + (x1 - x0) * t + nx * j, y = y0 + (y1 - y0) * t + ny * j;
        line((int)px, (int)py, (int)x, (int)y, w, c);
        px = x; py = y;
    }
}

/* X / O viet tay bang muc tren giay da: net run, khong deu, vong O khong khep tron. */
static void handMarkEx(int mark, int cx, int cy, int cell, COLORREF c, int ox, int oy);
static void handMark(int mark, int cx, int cy, int cell, COLORREF c) { handMarkEx(mark, cx, cy, cell, c, 0, 0); }

/* (ox, oy): ve lech di nhung giu nguyen hinh net (hinh dang theo o cx, cy) - de ve ranh + mep sang. */
static void handMarkEx(int mark, int cx, int cy, int cell, COLORREF c, int ox, int oy) {
    unsigned h = pieceHash(cx * 5 + 3, cy * 11 + 7);
    double s = cell * 0.3, w = cell / 7 + 1;
    cx += ox; cy += oy;
    if (mark == 1) {
        double d1 = ((int)(h % 7) - 3) * 0.6, d2 = ((int)((h >> 3) % 7) - 3) * 0.6;   /* (int): tranh tran so khong dau */
        inkLine(cx - s + d1, cy - s - d2, cx + s + d2, cy + s + d1 * 0.5, (int)w, c, h, 1.2);
        inkLine(cx + s - d2, cy - s + d1, cx - s - d1 * 0.5, cy + s + d2, (int)w, c, h >> 5, 1.2);
    } else {
        double a0 = (h % 628) / 100.0, prevx = 0, prevy = 0;
        int n = 22;
        for (int k = 0; k <= n; k++) {                               /* chay quanh hon 1 vong chut: diem dau / cuoi lech nhau */
            double a = a0 + k * 6.2831853 * 1.08 / n;
            double rr = s * (0.95 + 0.14 * ((pieceHash((int)h, k) % 100) / 100.0)) * (1 + 0.06 * k / n);
            double x = cx + cos(a) * rr * 1.06, y = cy + sin(a) * rr * 0.94;
            if (k) line((int)prevx, (int)prevy, (int)x, (int)y, (int)w, c);
            prevx = x; prevy = y;
        }
    }
}

static void drawPiece(int style, int mark, int cx, int cy, int cell, int fresh) {
    if (style == BOARD_STYLE_GROUND) {                                /* chuong 1: X / O vach bang que tren dat */
        handMarkEx(mark, cx, cy, cell, RGB(196, 162, 118), 1, 2);     /* mep dat bi day len (sang) */
        handMarkEx(mark, cx, cy, cell, mark == 1 ? RGB(52, 32, 18) : RGB(96, 40, 22), 0, 0);   /* ranh vach (toi) */
        unsigned h = pieceHash(cx * 13 + 1, cy * 17 + 3);
        for (int k = 0; k < 3; k++) {                                 /* vun dat vang ra o cuoi net */
            unsigned g = pieceHash((int)h, k);
            disc(cx + cell * 30 / 100 + (int)(g % 5) - 1, cy + cell * 30 / 100 + (int)((g >> 4) % 5) - 1,
                 1 + (int)((g >> 8) % 2), RGB(110, 78, 50));
        }
        if (fresh) disc(cx + cell / 2 - 5, cy - cell / 2 + 5, 3, RGB(250, 204, 21));
        return;
    }
    if (style != BOARD_STYLE_PAPER && style != BOARD_STYLE_WORLD) {   /* Phan 2, 3, 4: quan da den / trang */
        stonePiece(mark, cx, cy, cell);
        if (fresh) disc(cx + cell / 2 - 5, cy - cell / 2 + 5, 3, RGB(250, 204, 21));   /* nuoc vua danh */
        return;
    }
    if (style == BOARD_STYLE_PAPER) {                                 /* Phan 1: muc viet tay */
        handMark(mark, cx, cy, cell, mark == 1 ? RGB(30, 58, 138) : RGB(153, 27, 27));
        if (fresh) disc(cx + cell / 2 - 5, cy - cell / 2 + 5, 3, RGB(250, 204, 21));
        return;
    }
    int s = cell * 30 / 100, w = cell / 7 + 1;
    COLORREF cx_, co_;
    switch (style) {
        case BOARD_STYLE_PAPER:      cx_ = RGB(30, 58, 138);  co_ = RGB(153, 27, 27);  break;    /* muc xanh / muc do tren giay da */
        case BOARD_STYLE_WOOD:       cx_ = RGB(30, 30, 30);   co_ = RGB(250, 250, 245); break;
        case BOARD_STYLE_TOURNAMENT: cx_ = RGB(250, 204, 21); co_ = RGB(103, 232, 249); break;   /* rune vang / rune bang */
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

static COLORREF goWood(void) { return RGB(64, 56, 80); }      /* mat hac dien thach (tim den bong) */

/* Quan co (den: mark = 1, trang: mark = -1) tai tam (cx, cy). */
static void goStone(int mark, int cx, int cy, int r) {
    if (mark == 1) disc(cx, cy, r + 2, RGB(200, 170, 190));       /* vien sang cho quan den tren mat da toi */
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
             RGB(26, 18, 30), RGB(26, 18, 30), 0);                         /* khung da den */
    roundBox(bx - GO_MARGIN, by - GO_MARGIN, bw + 2 * GO_MARGIN, bh + 2 * GO_MARGIN, 10, goWood(), goWood(), 0);
    rngState = 11;
    for (int i = 0; i < 7; i++) {                                          /* van dung nham cheo, mo */
        int x = bx - GO_MARGIN + rnd(bw + 2 * GO_MARGIN), y = by - GO_MARGIN + rnd(bh + 2 * GO_MARGIN), len = 80 + rnd(120);
        COLORREF gc = mix(goWood(), RGB(200, 60, 70), 0.14 + rnd(10) / 100.0);   /* van dung nham do mo */
        POINT p[4] = { { x, y }, { x + len / 3, y + len / 5 + 10 }, { x + 2 * len / 3, y + len / 4 - 12 },
                       { x + len, y + len / 2 } };
        LOGBRUSH lb = { BS_SOLID, dimc(gc), 0 };
        HPEN pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND, 2, &lb, 0, NULL);
        HGDIOBJ op = SelectObject(dc, pen);
        PolyBezier(dc, p, 4);
        SelectObject(dc, op);
        DeleteObject(pen);
    }
    COLORREF ink = RGB(214, 120, 100);                                      /* luoi khac do am */
    for (int i = 0; i < n; i++) line(x0, y0 + i * cs, x1, y0 + i * cs, i == 0 || i == n - 1 ? 2 : 1, ink);
    for (int j = 0; j < m; j++) line(x0 + j * cs, y0, x0 + j * cs, y1, j == 0 || j == m - 1 ? 2 : 1, ink);
    if (n == 15 && m == 15) {                                              /* 5 diem sao */
        static const int sr[5] = { 3, 3, 11, 11, 7 }, sc[5] = { 3, 11, 3, 11, 7 };
        for (int k = 0; k < 5; k++) disc(x0 + sc[k] * cs, y0 + sr[k] * cs, cs / 9 + 2, ink);
    }
    char lab[8];
    for (int j = 0; j < m; j++) {                                          /* toa do A..O, 15..1 */
        snprintf(lab, sizeof lab, "%c", 'A' + j);
        textC(x0 + j * cs, by - GO_MARGIN + 3, lab, fSmall, RGB(214, 140, 120));
        textC(x0 + j * cs, by + bh + GO_MARGIN - 21, lab, fSmall, RGB(214, 140, 120));
    }
    for (int i = 0; i < n; i++) {
        snprintf(lab, sizeof lab, "%d", n - i);
        textC(bx - GO_MARGIN + 12, y0 + i * cs - 10, lab, fSmall, RGB(214, 140, 120));
        textC(bx + bw + GO_MARGIN - 12, y0 + i * cs - 10, lab, fSmall, RGB(214, 140, 120));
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
        int on = videoRendering ? vidPulseOn : (((GetTickCount() - overTick) / 300) % 2 == 0);
        for (int k = 0; k < bd.winCount; k++)
            ring(x0 + bd.winC[k] * cs, y0 + bd.winR[k] * cs, r + 2, 3, on ? RGB(239, 68, 68) : RGB(250, 204, 21));
    }
    int lr, lc;
    if (boardLastMove(&bd, &lr, &lc)) {
        int dark = bd.cell[lr][lc] == 1;
        disc(x0 + lc * cs, y0 + lr * cs, r / 4 + 1, dark ? RGB(248, 113, 113) : RGB(220, 38, 38));
    }
    int interactive = !matchOver && !confirmQuit && !saveOpen && screen == SCR_MATCH && !videoRendering;
    int hr = hoverR >= 0 ? hoverR : curR, hc = hoverR >= 0 ? hoverC : curC;
    if (interactive && boardInside(&bd, hr, hc) && bd.cell[hr][hc] == 0) {
        int cx = x0 + hc * cs, cy = y0 + hr * cs;
        ring(cx, cy, r - 2, 2, RGB(30, 30, 34));                            /* bong quan den se dat */
        disc(cx, cy, r / 5, RGB(30, 30, 34));
    }
    if (interactive && hoverR < 0 && boardInside(&bd, curR, curC)) {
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

/* Ky tu rune nho tam (cx, cy) ve bang net sang (6 kieu). */
static COLORREF darker3(COLORREF c) { return mix(c, RGB(10, 8, 8), 0.45); }
static COLORREF runeColor = RGB(147, 197, 253);
static void runeGlyph(int cx, int cy, int k) {
    COLORREF c = runeColor;
    line(cx, cy - 7, cx, cy + 7, 2, c);
    switch (k % 6) {
        case 0: line(cx, cy - 7, cx + 6, cy - 2, 2, c); line(cx, cy - 1, cx + 6, cy + 4, 2, c); break;   /* F */
        case 1: line(cx, cy - 7, cx + 6, cy - 3, 2, c); line(cx + 6, cy - 3, cx, cy, 2, c); line(cx, cy, cx + 6, cy + 7, 2, c); break;   /* R */
        case 2: line(cx - 6, cy - 3, cx, cy + 3, 2, c); line(cx + 6, cy - 3, cx, cy + 3, 2, c); break;  /* Y */
        case 3: line(cx, cy - 7, cx + 6, cy - 1, 2, c); line(cx, cy - 1, cx + 6, cy + 5, 2, c); line(cx, cy - 7, cx - 6, cy - 1, 2, c); break;
        case 4: line(cx - 6, cy - 6, cx + 6, cy + 6, 2, c); line(cx + 6, cy - 6, cx - 6, cy + 6, 2, c); break;  /* X */
        default: line(cx - 5, cy - 4, cx + 5, cy + 4, 2, c); break;
    }
}

static void drawBoardArea(void) {
    const Chapter *ch = curCh();
    int style = curBoard()->style;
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
        int sx = bx - 56, sy = by - 42, sw = bw + 74, sh = bh + 56;   /* to giay da cuu, mep chay sem */
        fill(sx + 8, sy + 10, sw, sh, RGB(40, 24, 12));          /* bong */
        fill(sx, sy, sw, sh, RGB(196, 160, 104));
        fill(sx + 6, sy + 6, sw - 12, sh - 12, RGB(232, 210, 160));
        bg = RGB(232, 210, 160);
        grid = RGB(150, 108, 62);                                /* muc nau ke tay */
        rngState = 17;
        for (int i = 0; i < 18; i++) disc(sx + rnd(sw), sy + rnd(sh), 6 + rnd(14), RGB(222, 196, 142));   /* vet loang */
        disc(sx, sy, 22, RGB(120, 80, 40)); disc(sx + sw, sy + sh, 26, RGB(120, 80, 40));   /* goc chay */
        char b[200];
        if (videoRendering) snprintf(b, sizeof b, "%s  vs  %s", vidSave.name[0], vidSave.name[1]);
        else if (screen == SCR_REPLAY) snprintf(b, sizeof b, "%s  vs  %s", repSave.name[0], repSave.name[1]);
        else if (pvp) snprintf(b, sizeof b, "%s  vs  %s", session.name[0], session.name[1]);
        else snprintf(b, sizeof b, "%s  -  %s", storyText(ch->title), storyCharName(CH_YOU));
        text(bx, sy + 14, b, fHand, RGB(92, 52, 24));
    } else if (style == BOARD_STYLE_GROUND) {
        /* Chuong 1: nen dat nen chat duoi goc soi - dat nau loang, soi, co moc ven, la soi rung */
        COLORREF base = RGB(150, 112, 76), darkE = RGB(116, 84, 56), lightE = RGB(178, 140, 100);
        bg = base;
        grid = RGB(70, 46, 28);
        int sx = bx - 38, sy = by - 38, sw = bw + 76, sh = bh + 76;
        rngState = 41;
        POINT blob[24];                                              /* manh dat meo, khong vuong vuc */
        for (int k = 0; k < 24; k++) {
            double a = k * 6.2831853 / 24, rx = sw * 0.5 + 4 + rnd(10), ry = sh * 0.5 + 4 + rnd(10);
            double c = cos(a), sn = sin(a), m = fabs(c) > fabs(sn) ? fabs(c) : fabs(sn);   /* vuong bo goc */
            blob[k].x = (LONG)(sx + sw / 2 + c / m * rx * 0.97);
            blob[k].y = (LONG)(sy + sh / 2 + sn / m * ry * 0.97);
        }
        polyF(blob, 24, darkE);
        fill(sx + 4, sy + 4, sw - 8, sh - 8, base);
        for (int i = 0; i < 40; i++) {                               /* mang dat sang / toi (nam gon trong manh dat) */
            int r = 8 + rnd(22);
            disc(sx + 6 + r + rnd(sw - 12 - 2 * r), sy + 6 + r + rnd(sh - 12 - 2 * r), r, mix(base, i % 2 ? darkE : lightE, 0.35));
        }
        for (int i = 0; i < 1600; i++) {                             /* hat dat, cat */
            int x = sx + 6 + rnd(sw - 12), y = sy + 6 + rnd(sh - 12), k = rnd(3);
            fill(x, y, 1 + rnd(2), 1 + rnd(2), k == 0 ? darkE : (k == 1 ? lightE : RGB(124, 92, 62)));
        }
        for (int i = 0; i < 22; i++) {                               /* soi nho */
            int x = sx + 8 + rnd(sw - 16), y = sy + 8 + rnd(sh - 16), r = 2 + rnd(4);
            COLORREF pc = rnd(2) ? RGB(150, 146, 136) : RGB(120, 112, 100);
            disc(x + 1, y + 2, r, RGB(92, 66, 44));
            disc(x, y, r, pc);
            disc(x - r / 3, y - r / 3, r / 2 > 0 ? r / 2 : 1, mix(pc, RGB(255, 255, 255), 0.35));
        }
        for (int i = 0; i < 46; i++) {                               /* co moc quanh mep manh dat */
            int side = rnd(4), t = rnd(side % 2 ? sh : sw), x, y;
            if (side == 0) { x = sx + t; y = sy + rnd(14); }
            else if (side == 1) { x = sx + sw - rnd(14); y = sy + t; }
            else if (side == 2) { x = sx + t; y = sy + sh - rnd(14); }
            else { x = sx + rnd(14); y = sy + t; }
            for (int b2 = -1; b2 <= 1; b2++)
                line(x, y, x + b2 * 3 + rnd(3) - 1, y - 6 - rnd(6), 2, b2 ? RGB(74, 124, 52) : RGB(98, 152, 64));
        }
        for (int i = 0; i < 8; i++) {                                /* la soi rung (khong roi vao ban) */
            int x = sx + 14 + rnd(sw - 28), y = sy + 14 + rnd(sh - 28);
            if (x > bx - 20 && x < bx + bw + 4 && y > by - 8 && y < by + bh + 8) continue;
            COLORREF lc = i % 2 ? RGB(176, 120, 40) : RGB(120, 140, 50);
            disc(x, y, 5, lc); disc(x + 6, y + 2, 5, lc); disc(x + 12, y + 1, 4, lc);
            line(x - 4, y, x + 16, y + 2, 1, mix(lc, RGB(60, 40, 20), 0.5));
        }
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
        /* Tam da nguyen khoi (dac, khong trong suot): Phan 3 da granite xam, Phan 4 da nui lua nau do.
         * Co do day (canh duoi toi), mep vat sang / toi, mat da lam tam, dom va vet nut. */
        int volcanic = curPart() == 3;
        COLORREF base = volcanic ? RGB(96, 82, 78) : RGB(134, 130, 122);
        COLORREF darkS = volcanic ? RGB(62, 52, 50) : RGB(98, 94, 88);
        COLORREF lightS = volcanic ? RGB(126, 110, 104) : RGB(168, 164, 154);
        bg = base;
        grid = volcanic ? RGB(228, 216, 200) : RGB(62, 60, 56);     /* Phan 4: phan ve tay; Phan 3: ranh duc */
        int sx = bx - 26, sy = by - 26, sw = bw + 52, sh = bh + 52;
        roundBox(sx + 4, sy + 10, sw, sh, 16, RGB(18, 14, 14), RGB(18, 14, 14), 0);        /* bong do xuong nen */
        roundBox(sx, sy + 8, sw, sh, 16, darker3(darkS), darker3(darkS), 0);                /* be day tam da */
        roundBox(sx, sy, sw, sh, 16, base, darkS, 2);                                        /* mat da */
        line(sx + 10, sy + 3, sx + sw - 10, sy + 3, 3, lightS);                             /* mep vat sang (tren, trai) */
        line(sx + 3, sy + 10, sx + 3, sy + sh - 10, 3, lightS);
        line(sx + 10, sy + sh - 3, sx + sw - 10, sy + sh - 3, 3, darkS);                    /* mep toi (duoi, phai) */
        line(sx + sw - 3, sy + 10, sx + sw - 3, sy + sh - 10, 3, darkS);
        rngState = volcanic ? 71 : 29;
        for (int i = 0; i < 34; i++)                                                         /* mang loang */
            disc(sx + 12 + rnd(sw - 24), sy + 12 + rnd(sh - 24), 6 + rnd(16), mix(base, i % 2 ? darkS : lightS, 0.3));
        for (int i = 0; i < 1400; i++) {                                                     /* hat da li ti */
            int x = sx + 8 + rnd(sw - 16), y = sy + 8 + rnd(sh - 16), k = rnd(3);
            fill(x, y, 1 + rnd(2), 1 + rnd(2), k == 0 ? darkS : (k == 1 ? lightS : mix(base, RGB(255, 255, 255), 0.12)));
        }
        for (int c = 0; c < 3; c++) {                                                        /* vet nut: giu huong, gay khuc nhe */
            double x = sx + 20 + rnd(sw - 40), y = sy + 20 + rnd(sh - 40), a = rnd(628) / 100.0;
            for (int k = 0; k < 6; k++) {
                a += (rnd(41) - 20) / 100.0;
                double len = 9 + rnd(8), nx = x + cos(a) * len, ny = y + sin(a) * len;
                line((int)x, (int)y, (int)nx, (int)ny, k < 3 ? 2 : 1, darker3(darkS));
                if (k == 2) line((int)nx, (int)ny, (int)(nx + cos(a + 1.1) * 8), (int)(ny + sin(a + 1.1) * 8), 1, darker3(darkS));   /* nhanh re */
                x = nx; y = ny;
            }
        }
        runeColor = volcanic ? RGB(226, 214, 198) : RGB(66, 64, 60);   /* Phan 4: rune ve phan; Phan 3: rune duc */
        for (int k = 0; k < 6; k++) {                             /* ky tu rune (ve bang net) quanh vien */
            runeGlyph(bx + (k + 1) * bw / 7, by - 12, k);
            runeGlyph(bx + (k + 1) * bw / 7, by + bh + 12, 5 - k);
        }
    } else {                                     /* (khong dung: Phan 4 ve o goBoard) */
        bg = RGB(248, 250, 252);
        grid = RGB(203, 213, 225);
        fill(bx, by, bw, bh, bg);
    }

    /* o dang tro / con tro ban phim */
    int interactive = !matchOver && !confirmQuit && !saveOpen && screen == SCR_MATCH && !videoRendering;
    int hr = hoverR >= 0 ? hoverR : curR, hc = hoverR >= 0 ? hoverC : curC;
    if (interactive && boardInside(&bd, hr, hc) && bd.cell[hr][hc] == 0) {
        COLORREF hv = style == BOARD_STYLE_WORLD ? RGB(30, 41, 70) : mix(bg, style == BOARD_STYLE_PAPER ? RGB(200, 150, 80) : RGB(250, 204, 21), 0.25);
        fill(bx + hc * cs + 1, by + hr * cs + 1, cs - 1, cs - 1, hv);
    }

    /* luoi */
    if (style == BOARD_STYLE_PAPER) {                          /* Phan 1: ke tay bang muc - lech, run, khong thang tap */
        for (int i = 0; i <= bd.rows; i++) {
            unsigned h = pieceHash(i, 901);
            double t0 = ((int)(h % 9) - 4) * 0.45, t1 = ((int)((h >> 4) % 9) - 4) * 0.45;   /* moi dong hoi nghieng */
            inkLine(bx - 2 + (int)((h >> 8) % 4), by + i * cs + t0, bx + bw + 1 - (int)((h >> 10) % 4), by + i * cs + t1,
                    1 + (int)((h >> 12) % 2), grid, h, 1.1);
        }
        for (int j = 0; j <= bd.cols; j++) {
            unsigned h = pieceHash(j, 577);
            double t0 = ((int)(h % 9) - 4) * 0.45, t1 = ((int)((h >> 4) % 9) - 4) * 0.45;
            inkLine(bx + j * cs + t0, by - 2 + (int)((h >> 8) % 4), bx + j * cs + t1, by + bh + 1 - (int)((h >> 10) % 4),
                    1 + (int)((h >> 12) % 2), grid, h, 1.1);
        }
    } else if (style == BOARD_STYLE_GROUND) {
        /* Chuong 1: ranh vach bang que - ranh toi + mep dat day len sang hon, hoi lech, thua ra 2 dau */
        COLORREF lip = RGB(190, 154, 110);
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i <= (pass ? bd.cols : bd.rows); i++) {
                unsigned h = pieceHash(i, pass ? 1907 : 1303);
                int o0 = 2 + (int)(h % 6), o1 = 2 + (int)((h >> 3) % 6);
                double t0 = ((int)((h >> 6) % 7) - 3) * 0.5, t1 = ((int)((h >> 9) % 7) - 3) * 0.5;
                double a0x, a0y, a1x, a1y;
                if (!pass) { a0x = bx - o0; a0y = by + i * cs + t0; a1x = bx + bw + o1; a1y = by + i * cs + t1; }
                else       { a0x = bx + i * cs + t0; a0y = by - o0; a1x = bx + i * cs + t1; a1y = by + bh + o1; }
                inkLine(a0x + 1, a0y + 2, a1x + 1, a1y + 2, 2, lip, h, 1.0);       /* mep sang */
                inkLine(a0x, a0y, a1x, a1y, 2, grid, h, 1.0);                       /* ranh */
            }
    } else if (style == BOARD_STYLE_TOURNAMENT && curPart() == 3) {
        /* Phan 4: nguoi lay phan vach tay len mat da - dong lech, run, thua ra 2 dau, nhieu dong to lai 2 lan */
        COLORREF chalk2 = mix(grid, bg, 0.4);
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i <= (pass ? bd.cols : bd.rows); i++) {
                unsigned h = pieceHash(i, pass ? 733 : 313);
                int o0 = 3 + (int)(h % 7), o1 = 3 + (int)((h >> 3) % 7);                    /* ve thua ra ngoai */
                double t0 = ((int)((h >> 6) % 7) - 3) * 0.7, t1 = ((int)((h >> 9) % 7) - 3) * 0.7;
                double a0x, a0y, a1x, a1y;
                if (!pass) { a0x = bx - o0; a0y = by + i * cs + t0; a1x = bx + bw + o1; a1y = by + i * cs + t1; }
                else       { a0x = bx + i * cs + t0; a0y = by - o0; a1x = bx + i * cs + t1; a1y = by + bh + o1; }
                inkLine(a0x, a0y, a1x, a1y, 2, grid, h, 1.6);
                if (h % 3) {                                                                  /* to lai lan 2, hoi lech */
                    double d = ((int)((h >> 12) % 3) - 1) * 1.2;
                    inkLine(a0x + (pass ? d : 4), a0y + (pass ? 4 : d), a1x - (pass ? -d : 5), a1y - (pass ? 5 : -d),
                            1, chalk2, h >> 5, 1.4);
                }
            }
    } else if (style == BOARD_STYLE_TOURNAMENT) {
        /* Phan 3: ranh duc thang vao da - ranh toi + mep sang ben duoi / ben phai */
        COLORREF hi = mix(bg, RGB(255, 255, 255), 0.28);
        for (int i = 0; i <= bd.rows; i++) {
            line(bx, by + i * cs, bx + bw, by + i * cs, 2, grid);
            line(bx, by + i * cs + 2, bx + bw, by + i * cs + 2, 1, hi);
        }
        for (int j = 0; j <= bd.cols; j++) {
            line(bx + j * cs, by, bx + j * cs, by + bh, 2, grid);
            line(bx + j * cs + 2, by, bx + j * cs + 2, by + bh, 1, hi);
        }
    } else {
        HPEN pen = CreatePen(PS_SOLID, 1, dimc(grid));
        HGDIOBJ op = SelectObject(dc, pen);
        for (int i = 0; i <= bd.rows; i++) { MoveToEx(dc, bx, by + i * cs, NULL); LineTo(dc, bx + bw + 1, by + i * cs); }
        for (int j = 0; j <= bd.cols; j++) { MoveToEx(dc, bx + j * cs, by, NULL); LineTo(dc, bx + j * cs, by + bh + 1); }
        SelectObject(dc, op);
        DeleteObject(pen);
    }

    /* duong thang (but da quang / vang) */
    if (bd.winCount > 0) {
        int on = videoRendering ? vidPulseOn : (((GetTickCount() - overTick) / 300) % 2 == 0);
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
    if (interactive && hoverR < 0 && boardInside(&bd, curR, curC)) {
        HPEN p2 = CreatePen(PS_SOLID, 2, style == BOARD_STYLE_PAPER ? RGB(37, 99, 235) : RGB(250, 204, 21));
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
    int st_ = boardOf(curCh())->style;
    if (st_ != BOARD_STYLE_PAPER && st_ != BOARD_STYLE_GROUND) {     /* quan da den (nguoi choi) / trang (may) */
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
    if (confirmQuit || saveOpen) dimAmt = 0.6;     /* hop hoi bo tran / luu van: lam toi phia sau */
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
            button(816, 560, 352, 46, tr(matchSaved ? S_GAME_SAVED_BTN : S_GAME_SAVE), BTN_SAVE, matchSaved ? C_WIN : RGB(250, 204, 21), 0, !saveOpen);
            button(816, 614, 352, 50, tr(S_GUI_CONTINUE), BTN_CONTINUE, rc, 1, !saveOpen);
            textC(992, 672, tr(S_STORY_HINT_OVER_SAVE), fSmall, C_MUTED);
        }
    } else {
        int busy = saveOpen || confirmQuit;
        button(816, 560, ch->allowUndo ? 168 : 352, 46, tr(matchSaved ? S_GAME_SAVED_BTN : S_GAME_SAVE), BTN_SAVE, matchSaved ? C_WIN : RGB(250, 204, 21), 0, !busy);
        if (ch->allowUndo) button(1000, 560, 168, 46, tr(S_GUI_UNDO), BTN_UNDO, RGB(96, 165, 250), 0, !busy && !aiBusy && bd.moves > 0);
        button(816, 614, 352, 46, tr(matchSaved ? S_GAME_EXIT_SAVED : S_GUI_GIVE_UP), BTN_GIVEUP, matchSaved ? C_MUTED : C_LOSE, 0, !saveOpen);
        if (bd.exactFive) textC(992, 670, tr(S_GUI_RULE_EXACT5), fSmall, RGB(250, 204, 21));
        else textC(992, 670, tr(ch->allowUndo ? S_STORY_HINT_MATCH_SAVE : S_STORY_HINT_MATCH_NO_UNDO), fSmall, C_MUTED);
    }

    if (toast[0] && GetTickCount() - toastTick < 2200) {
        int w = textW(toast, fBody) + 48;
        roundBox(408 - w / 2, 650, w, 44, 44, RGB(30, 41, 59), RGB(250, 204, 21), 2);
        textC(408, 660, toast, fBody, C_TEXT);
    }

    dimAmt = 0;
    if (confirmQuit) {
        hitCount = 0;
        if (matchSaved) {
            roundBox(340, 250, 520, 210, 26, RGB(15, 23, 42), RGB(250, 204, 21), 2);
            textC(600, 278, tr(S_GAME_QUIT_SAVED), fH1, C_TEXT);
            textC(600, 322, tr(S_GAME_QUIT_SAVED_SUB), fBody, C_MUTED);
            button(372, 380, 218, 52, tr(S_GUI_KEEP_PLAYING), BTN_QUIT_NO, RGB(96, 165, 250), 1, 1);
            button(610, 380, 218, 52, tr(S_GAME_QUIT_SAVED_YES), BTN_QUIT_YES, RGB(250, 204, 21), 0, 1);
        } else {
            roundBox(310, 250, 580, 210, 26, RGB(15, 23, 42), C_LOSE, 2);
            textC(600, 278, tr(S_GUI_CONFIRM_QUIT), fH1, C_TEXT);
            textC(600, 322, tr(S_GUI_CONFIRM_QUIT_SUB), fBody, C_MUTED);
            button(330, 380, 170, 52, tr(S_GUI_KEEP_PLAYING), BTN_QUIT_NO, RGB(96, 165, 250), 1, 1);
            button(515, 380, 170, 52, tr(S_GAME_SAVE_QUIT), BTN_SAVE_QUIT, RGB(250, 204, 21), 0, 1);
            button(700, 380, 170, 52, tr(S_GUI_CONFIRM_YES), BTN_QUIT_YES, C_LOSE, 0, 1);
        }
    }
    if (saveOpen) drawSaveBox();
}

static void tickMatch(void) {
    DWORD now = GetTickCount();
    long dt = (long)(now - lastTick);
    lastTick = now;
    if (screen != SCR_MATCH || matchOver || confirmQuit || saveOpen) return;
    int idx = bd.turn == 1 ? 0 : 1;
    leftMs[idx] -= dt;
    if (leftMs[idx] <= 0) {
        leftMs[idx] = 0;
        finishMatch(bd.turn == 1 ? RES_O_WIN : RES_X_WIN, 1);
    }
}


/* ================= van tu do: nguoi dau nguoi / dau may (giao dien do hoa) =================
 * Van moi: chon che do -> dat ten (2 nguoi: nguoi 1, nguoi 2; dau may: ten ban) -> thoi gian -> san dau -> thi dau.
 * Trong tran: luu van (L), dau may duoc di lai (U). Tai van, Lich su dau, Cai dat cung ve tren cua so nay. */

static const COLORREF PVP_COLOR[2] = { RGB(96, 165, 250), RGB(251, 113, 133) };   /* nguoi 1 / nguoi 2 */
static const COLORREF MODE_COLOR[4] = { RGB(250, 204, 21), RGB(74, 222, 128), RGB(251, 146, 60), RGB(239, 68, 68) };
static const int AI_FACE[4] = { CH_YOU, CH_JIN, CH_ARTHUR, CH_DRAGON };   /* doi thu cua may theo muc: Jin, Arthur, Hoa Long */
#define C_GOLD RGB(250, 204, 21)
static void toggleFullscreen(void);
static int swallowChar;          /* bo WM_CHAR di kem phim tat vua mo o nhap chu (vd 'L' mo hop luu van) */

static void setTitle(StrId id) { SetWindowTextW(hwnd, W(tr(id))); }

static void upperUtf8(char *s, size_t cap) {      /* "Dễ" -> "DỄ" (chu co dau) */
    WCHAR w[256];
    if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, w, 256)) return;
    CharUpperW(w);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, (int)cap, NULL, NULL);
}

/* Chu lon neu vua maxW, khong thi chu dam nho hon (ten dai nhu "Máy (Trung bình)" khong bi cat). */
static HFONT fitFont(const char *s, HFONT big, HFONT sm, int maxW) { return textW(s, big) <= maxW ? big : sm; }

static int modeBg(int mode) { return mode == AI_HARD ? 3 : (mode == AI_MEDIUM ? 2 : 0); }   /* canh nen theo doi thu */

/* Tieu de + cac buoc o dau man hinh (che do -> [do kho] -> ten -> [nhan vat] -> thoi gian -> san dau). */
static void pvpSteps(void) {
    int ai = screen == SCR_MODE ? modeSel != 0 : (screen == SCR_AI_LEVEL ? 1 : gameAi != 0);
    StrId L_[6];
    int n = 0;
    L_[n++] = S_GAME_STEP_MODE;
    if (ai) { L_[n++] = S_GAME_STEP_LEVEL; L_[n++] = S_GAME_STEP_YOU; }
    else { L_[n++] = S_PVP_STEP_NAME1; L_[n++] = S_PVP_STEP_NAME2; L_[n++] = S_PVP_STEP_CHAR; }
    L_[n++] = S_PVP_STEP_TIME;
    L_[n++] = S_PVP_STEP_ARENA;
    int step = screen == SCR_MODE ? 0 : screen == SCR_AI_LEVEL ? 1
             : screen == SCR_PVP_NAME ? (ai ? 2 : 1 + pvpStep)
             : screen == SCR_PVP_CHAR ? 3
             : screen == SCR_PVP_TIME ? n - 2 : n - 1;
    char t[160];
    if (screen == SCR_MODE) snprintf(t, sizeof t, "%s", tr(S_TITLE_NEW_GAME));
    else if (screen == SCR_AI_LEVEL) snprintf(t, sizeof t, "%s", tr(S_GAME_TITLE_AI));
    else if (ai) { snprintf(t, sizeof t, "%s  ·  %s", tr(S_GAME_TITLE_AI), levelName(gameAi)); upperUtf8(t, sizeof t); }
    else snprintf(t, sizeof t, "%s", tr(S_PVP_TITLE));
    textC(LW / 2, 18, t, fH1, C_TEXT);
    int w = n >= 6 ? 168 : (n == 5 ? 180 : 200), x0 = LW / 2 - n * w / 2;
    for (int k = 0; k < n; k++) {
        int cx = x0 + k * w + w / 2;
        if (k < n - 1) line(cx + 20, 84, cx + w - 20, 84, 3, k < step ? C_WIN : C_LINE);
        disc(cx, 84, 15, k < step ? C_WIN : (k == step ? C_GOLD : C_PANEL2));
        char num[4];
        snprintf(num, sizeof num, "%d", k + 1);
        textC(cx, 72, num, fBold, k <= step ? RGB(15, 23, 42) : C_MUTED);
        textC(cx, 106, tr(L_[k]), fSmall, k == step ? C_TEXT : C_MUTED);
    }
}

/* Thanh kiem (huy hieu che do 2 nguoi): luoi bac, chuoi go, chan kiem vang. */
static void sword(int cx, int cy, double ang, int len) {
    double dx = cos(ang), dy = sin(ang), px = -dy, py = dx;
    int tx = cx + (int)(dx * len / 2), ty = cy + (int)(dy * len / 2);
    int hx = cx - (int)(dx * len / 2), hy = cy - (int)(dy * len / 2);
    int gx = hx + (int)(dx * len * 0.24), gy = hy + (int)(dy * len * 0.24);
    line(gx, gy, tx, ty, 9, RGB(148, 163, 184));
    line(gx, gy, tx, ty, 3, RGB(241, 245, 249));
    line(hx, hy, gx, gy, 7, RGB(120, 72, 36));
    line(gx - (int)(px * 18), gy - (int)(py * 18), gx + (int)(px * 18), gy + (int)(py * 18), 7, RGB(202, 138, 4));
    disc(hx, hy, 6, C_GOLD);
}

static void pvpNameUtf8(char *u, int cap) {
    nameW[nameLen] = 0;
    if (!WideCharToMultiByte(CP_UTF8, 0, nameW, -1, u, cap, NULL, NULL)) u[0] = 0;
}

/* ---------------- man chon che do (2 muc: nguoi vs nguoi / nguoi vs may) ---------------- */
static void drawMode(void) {
    static const COLORREF CARD_C[2] = { C_GOLD, RGB(251, 146, 60) };
    static const StrId TITLE[2] = { S_GAME_MODE_PVP, S_GAME_MODE_PVE };
    static const StrId DESC[2] = { S_GAME_MODE_PVP_DESC, S_GAME_MODE_PVE_DESC };
    backgroundDim(modeSel ? 3 : 0, 0.55);            /* canh nen doi theo che do dang chon */
    pvpSteps();
    textC(LW / 2, 150, tr(S_GAME_MODE_TITLE), fH1, C_TEXT);
    int w = 400, h = 360, gap = 48, x0 = (LW - (2 * w + gap)) / 2;
    for (int k = 0; k < 2; k++) {
        int on = k == modeSel, hov = hoverBtn == BTN_PVP_OPT0 + k, active = on || hov;
        int x = x0 + k * (w + gap), y = 210 - (on ? 10 : (hov ? 5 : 0));
        COLORREF c = CARD_C[k];
        roundBox(x + 5, y + 8, w, h, 24, RGB(5, 8, 16), RGB(5, 8, 16), 0);
        roundBox(x, y, w, h, 24, active ? C_PANEL2 : C_PANEL, on ? c : (hov ? mix(c, C_MUTED, 0.25) : C_LINE), on ? 4 : (hov ? 3 : 2));
        addHit(x, y, w, h, BTN_PVP_OPT0 + k);
        int cx = x + w / 2;
        if (k == 0) {                                 /* 2 thanh kiem bat cheo + quan X / O */
            disc(cx, y + 114, 84, mix(c, C_PANEL, active ? 0.8 : 0.88));
            ring(cx, y + 114, 84, 3, mix(c, C_PANEL, active ? 0.35 : 0.7));
            sword(cx, y + 104, -2.36, 150);
            sword(cx, y + 104, -0.79, 150);
            roundBox(cx - 88, y + 136, 64, 64, 14, RGB(222, 177, 116), RGB(120, 76, 40), 3);
            roundBox(cx + 24, y + 136, 64, 64, 14, RGB(222, 177, 116), RGB(120, 76, 40), 3);
            drawPiece(BOARD_STYLE_PAPER, 1, cx - 56, y + 168, 60, 0);
            drawPiece(BOARD_STYLE_PAPER, -1, cx + 56, y + 168, 60, 0);
        } else {                                      /* 3 doi thu cua may: Jin (De), Arthur (Trung binh), Hoa Long (Kho) */
            disc(cx, y + 118, 86, mix(c, C_PANEL, active ? 0.82 : 0.90));
            portraitCard(cx - 148, y + 66, 95, 114, CH_JIN, active ? PM_NORMAL : PM_DIM, active ? MODE_COLOR[1] : C_LINE);
            portraitCard(cx + 53, y + 66, 95, 114, CH_ARTHUR, active ? PM_NORMAL : PM_DIM, active ? MODE_COLOR[2] : C_LINE);
            portraitCard(cx - 60, y + 40, 120, 144, CH_DRAGON, active ? PM_NORMAL : PM_DIM, active ? MODE_COLOR[3] : C_LINE);
        }
        char t[120];
        snprintf(t, sizeof t, "%s", tr(TITLE[k]));
        HFONT tf = fitFont(t, fH1, fH2, w - 24);
        textC(cx, y + 230 + (tf == fH1 ? 0 : 4), t, tf, c);
        snprintf(t, sizeof t, "%s", tr(DESC[k]));
        fitText(t, sizeof t, fSmall, w - 28);
        textC(cx, y + 274, t, fSmall, active ? C_TEXT : C_MUTED);
        if (k == 0) {
            roundBox(cx - 84, y + 308, 168, 30, 30, mix(c, C_PANEL, active ? 0.78 : 0.88), active ? c : C_LINE, 1);
            textC(cx, y + 310, "X   vs   O", fBold, active ? C_TEXT : C_DIM);
        } else {                                      /* 3 nhan nho goi y 3 muc do kho */
            int pw[3], gapP = 10, totalW = 2 * gapP;
            for (int i = 0; i < 3; i++) { pw[i] = textW(levelName(i + 1), fSmall) + 22; totalW += pw[i]; }
            int px = cx - totalW / 2;
            for (int i = 0; i < 3; i++) {
                COLORREF lc = MODE_COLOR[i + 1];
                roundBox(px, y + 308, pw[i], 30, 30, mix(lc, C_PANEL, active ? 0.72 : 0.86), active ? lc : C_LINE, 1);
                textC(px + pw[i] / 2, y + 312, levelName(i + 1), fSmall, active ? C_TEXT : C_MUTED);
                px += pw[i] + gapP;
            }
        }
    }
    button(LW / 2 - 270, 600, 250, 56, tr(S_PVP_BACK), BTN_PVP_BACK, C_MUTED, 0, 1);
    button(LW / 2 + 20, 600, 250, 56, tr(S_PVP_NEXT), BTN_PVP_OK, CARD_C[modeSel], 1, 1);
    hint(tr(S_GAME_HINT_MODE));
}

/* ---------------- man chon 3 muc do kho (sau khi chon Nguoi vs May) ---------------- */
static void drawAiLevel(void) {
    static const StrId DESC[3] = { S_GAME_AI_DESC1, S_GAME_AI_DESC2, S_GAME_AI_DESC3 };
    backgroundDim(modeBg(aiLevelSel + 1), 0.55);     /* canh nen doi theo muc do kho dang chon */
    pvpSteps();
    textC(LW / 2, 150, tr(S_GAME_LEVEL_TITLE), fH1, C_TEXT);
    int w = 290, h = 360, gap = 36, x0 = (LW - (3 * w + 2 * gap)) / 2;
    for (int k = 0; k < 3; k++) {
        int level = k + 1;
        int on = k == aiLevelSel, hov = hoverBtn == BTN_PVP_OPT0 + k, active = on || hov;
        int x = x0 + k * (w + gap), y = 210 - (on ? 10 : (hov ? 5 : 0));
        COLORREF c = MODE_COLOR[level];
        roundBox(x + 5, y + 8, w, h, 22, RGB(5, 8, 16), RGB(5, 8, 16), 0);
        roundBox(x, y, w, h, 22, active ? C_PANEL2 : C_PANEL, on ? c : (hov ? mix(c, C_MUTED, 0.25) : C_LINE), on ? 4 : (hov ? 3 : 2));
        addHit(x, y, w, h, BTN_PVP_OPT0 + k);
        int cx = x + w / 2;
        portraitCard(cx - 75, y + 24, 150, 180, AI_FACE[level], active ? PM_NORMAL : PM_DIM, active ? c : C_LINE);
        char t[120];
        snprintf(t, sizeof t, "%s", levelName(level));
        HFONT tf = fitFont(t, fH1, fH2, w - 24);
        textC(cx, y + 230 + (tf == fH1 ? 0 : 4), t, tf, c);
        snprintf(t, sizeof t, "%s", tr(DESC[k]));
        fitText(t, sizeof t, fSmall, w - 24);
        textC(cx, y + 274, t, fSmall, active ? C_TEXT : C_MUTED);
        for (int i = 0; i < 3; i++) {                 /* do kho: 1-3 vien ngoc */
            int gx = cx - 36 + i * 36, gy = y + 322;
            POINT d[4] = { { gx, gy - 11 }, { gx + 9, gy }, { gx, gy + 11 }, { gx - 9, gy } };
            polyF(d, 4, i < level ? c : C_LINE);
        }
    }
    button(LW / 2 - 270, 600, 250, 56, tr(S_PVP_BACK), BTN_PVP_BACK, C_MUTED, 0, 1);
    button(LW / 2 + 20, 600, 250, 56, tr(S_PVP_NEXT), BTN_PVP_OK, MODE_COLOR[aiLevelSel + 1], 1, 1);
    hint(tr(S_PVP_HINT_PICK));
}

static void loadNameBuf(const char *utf8) {
    if (!utf8 || !utf8[0]) { nameLen = 0; nameW[0] = 0; return; }
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nameW, NAME_CHARS + 1);
    nameLen = n > 0 ? n - 1 : 0;
}

/* Khoi tao phien moi cho che do da chon (dau may: may cam O) -> dat ten. */
static void startFreeName(int ai) {
    gameAi = ai;                                      /* AI_NONE = 0, AI_EASY = 1 ... AI_HARD = 3 */
    resetSession();
    if (gameAi) snprintf(session.name[1], NAME_LEN, "%s", aiName(gameAi));
    pvpTyped[0][0] = '\0';
    pvpTyped[1][0] = '\0';
    pvpStep = 0;
    pvpChar[0] = CH_YOU;
    pvpChar[1] = CH_JIN;
    pvpCharStep = 0;
    nameLen = 0;
    nameWarnTick = 0;
    nameWarnKind = 0;
    hoverBtn = BTN_NONE;
    screen = SCR_PVP_NAME;
    setTitle(gameAi ? S_GAME_AI_WINDOW_TITLE : S_PVP_WINDOW_TITLE);
    soundPlay(SND_MENU);
}

/* Chon che do: 2 nguoi -> dat ten ngay; nguoi vs may -> mo man chon 3 muc do kho. */
static void modeChosen(void) {
    if (modeSel == 0) {
        startFreeName(AI_NONE);
    } else {
        hoverBtn = BTN_NONE;
        screen = SCR_AI_LEVEL;
        setTitle(S_GAME_AI_WINDOW_TITLE);
        soundPlay(SND_MENU);
    }
}

static void aiLevelChosen(void) { startFreeName(aiLevelSel + 1); }

/* ---------------- dat ten ---------------- */
static void drawPvpName(void) {
    int idx = pvpStep;
    COLORREF pc = PVP_COLOR[idx];
    int warnOn = nameWarnTick && GetTickCount() - nameWarnTick < 2500;
    backgroundDim(modeBg(gameAi), 0.62);
    pvpSteps();
    int pw = 720, ph = 350, px = (LW - pw) / 2, py = 175;
    roundBox(px, py, pw, ph, 22, C_PANEL, warnOn ? C_LOSE : pc, 2);
    textC(LW / 2, py + 26, tr(gameAi ? S_GAME_NAME_YOU : (idx == 0 ? S_PVP_NAME_TITLE1 : S_PVP_NAME_TITLE2)), fH1, pc);
    textC(LW / 2, py + 76, tr(S_PVP_NAME_HELP), fSmall, C_MUTED);
    int fx = px + 70, fy = py + 118, fw = pw - 140, fh = 64;
    COLORREF fbd = warnOn ? C_LOSE : ((GetTickCount() / 500) % 2 ? pc : C_LINE);
    roundBox(fx, fy, fw, fh, 14, C_PANEL2, fbd, 2);
    char u[NAME_LEN], b[200];
    pvpNameUtf8(u, sizeof u);
    if (nameLen) text(fx + 22, fy + 16, u, fH2, C_TEXT);
    if ((GetTickCount() / 500) % 2 == 0) {                                 /* con tro nhap nhay */
        int cx = fx + 22 + (nameLen ? textW(u, fH2) + 3 : 0);
        fill(cx, fy + 16, 3, 32, C_TEXT);
    }
    if (warnOn) {
        StrId msg = nameWarnKind == 2 ? S_NAME_DUPLICATE : S_PVP_NAME_EMPTY;
        textC(LW / 2, py + 204, tr(msg), fBold, RGB(248, 113, 113));
    } else if (gameAi) {                                                   /* doi thu cua may */
        snprintf(b, sizeof b, tr(S_GAME_OPPONENT), session.name[1]);
        textC(LW / 2, py + 204, b, fBold, MODE_COLOR[gameAi]);
    }
    button(px + 60, py + 260, 250, 56, tr(S_PVP_BACK), BTN_PVP_BACK, C_MUTED, 0, 1);
    button(px + pw - 310, py + 260, 250, 56, tr(S_PVP_NEXT), BTN_PVP_OK, pc, 1, 1);
    hint(tr(S_PVP_HINT_NAME));
}

/* Enter o man dat ten: bat buoc nhap ten (khong bo trong); trung ten doi thu -> bao loi. */
static void pvpNameConfirm(void) {
    char u[NAME_LEN], clean[NAME_LEN];
    int idx = pvpStep;
    pvpNameUtf8(u, sizeof u);
    int blank = 1;
    for (const char *q = u; *q; q++) if (*q != ' ') blank = 0;
    if (blank) {
        nameWarnKind = 1;
        nameWarnTick = GetTickCount();
        soundPlay(SND_ERROR);
        return;
    }
    sanitizeName(clean, u);
    if ((gameAi && utf8EqualNoCase(clean, session.name[1]))
        || (!gameAi && idx == 1 && utf8EqualNoCase(clean, session.name[0]))) {
        nameWarnKind = 2;
        nameWarnTick = GetTickCount();
        soundPlay(SND_ERROR);
        return;
    }
    snprintf(session.name[idx], NAME_LEN, "%s", clean);
    snprintf(pvpTyped[idx], NAME_LEN, "%s", clean);
    nameWarnTick = 0;
    nameWarnKind = 0;
    soundPlay(SND_MENU);
    if (idx == 0 && !gameAi) {
        pvpStep = 1;
        loadNameBuf(pvpTyped[1]);
    } else if (!gameAi) {
        nameLen = 0;
        pvpCharStep = 0;
        hoverBtn = BTN_NONE;
        screen = SCR_PVP_CHAR;
    } else {
        nameLen = 0;
        screen = SCR_PVP_TIME;
    }
}

/* Ten hien thi cua 22 nhan vat cot truyen trong man chon nhan vat (phan biet ro Hiep si tre & Merlin hac hoa). */
static const char *pvpCharName(int who) {
    if (who == CH_YOU) return tr(S_PVP_CHAR_YOU);
    if (who == CH_MERLIN_DARK) return tr(S_PVP_CHAR_MERLIN_DARK);
    return storyCharName(who);
}

/* ---------------- chon nhan vat (22 nhan vat cot truyen cho ca 2 nguoi) ---------------- */
static void drawPvpChar(void) {
    backgroundDim(0, 0.62);
    pvpSteps();
    char t[200];
    snprintf(t, sizeof t, tr(pvpCharStep == 0 ? S_PVP_CHAR_TITLE1 : S_PVP_CHAR_TITLE2), session.name[pvpCharStep]);
    textC(LW / 2, 134, t, fH2, PVP_COLOR[pvpCharStep]);

    /* Ben trai: luoi 6 cot x 4 hang chua du 22 nhan vat cot truyen (hang cuoi 4 o can giua) */
    int tw = 114, th = 94, gx = 12, gy = 10, y0 = 176;
    for (int k = 0; k < CH_COUNT; k++) {
        int row = k / 6, col = k % 6;
        int x0 = row == 3 ? 36 + (tw + gx) : 36;
        int x = x0 + col * (tw + gx), y = y0 + row * (th + gy);
        int isCur = k == pvpChar[pvpCharStep];
        int isP1 = k == pvpChar[0];
        int isP2 = pvpCharStep == 1 && k == pvpChar[1];
        int hov = hoverBtn == BTN_PVP_OPT0 + k;
        int dy = isCur ? -3 : (hov ? -1 : 0);
        COLORREF ac = PVP_COLOR[pvpCharStep];
        COLORREF bg = isCur ? C_PANEL2 : (hov ? mix(ac, C_PANEL, 0.86) : (pvpCharStep == 1 && isP1 ? mix(PVP_COLOR[0], C_PANEL, 0.86) : C_PANEL));
        COLORREF bd_ = isCur ? ac : (pvpCharStep == 1 && isP1 ? PVP_COLOR[0] : (hov ? mix(ac, C_MUTED, 0.3) : C_LINE));
        int bw = isCur ? 3 : ((pvpCharStep == 1 && isP1) || hov ? 2 : 1);
        roundBox(x, y + dy, tw, th, 12, bg, bd_, bw);
        addHit(x, y, tw, th, BTN_PVP_OPT0 + k);
        portraitCard(x + (tw - 60) / 2, y + dy + 6, 60, 58, k, PM_NORMAL, isCur ? ac : C_LINE);
        if (isP1) {
            roundBox(x + 4, y + dy + 4, 24, 16, 6, PVP_COLOR[0], PVP_COLOR[0], 0);
            textC(x + 16, y + dy + 3, "P1", fSmall, RGB(15, 23, 42));
        }
        if (isP2) {
            roundBox(x + tw - 28, y + dy + 4, 24, 16, 6, PVP_COLOR[1], PVP_COLOR[1], 0);
            textC(x + tw - 16, y + dy + 3, "P2", fSmall, RGB(15, 23, 42));
        }
        snprintf(t, sizeof t, "%s", pvpCharName(k));
        fitText(t, sizeof t, fSmall, tw - 8);
        textC(x + tw / 2, y + dy + 70, t, fSmall, isCur ? C_TEXT : (hov ? C_TEXT : C_MUTED));
    }

    /* Ben phai: khung xem truoc doi dau VS cua 2 nguoi choi */
    int px = 804, py = 176, pw = 362, ph = 406;
    roundBox(px, py, pw, ph, 20, C_PANEL, C_LINE, 2);
    for (int side = 0; side < 2; side++) {
        int cy = side == 0 ? py + 14 : py + 230;
        int active = side == pvpCharStep;
        int ready = side == 0 && pvpCharStep == 1;
        COLORREF pc = PVP_COLOR[side];
        roundBox(px + 14, cy, pw - 28, 162, 16, active ? C_PANEL2 : RGB(14, 20, 36), active ? pc : (ready ? mix(pc, C_LINE, 0.35) : C_LINE), active ? 3 : 1);
        portraitCard(px + 28, cy + 17, 108, 128, pvpChar[side], (active || ready) ? PM_NORMAL : PM_DIM, active ? pc : (ready ? mix(pc, C_LINE, 0.4) : C_LINE));
        int tx = px + 148, mw = pw - 170;
        roundBox(tx, cy + 12, 68, 22, 10, mix(pc, C_PANEL, active ? 0.65 : 0.82), pc, 1);
        textC(tx + 34, cy + 13, side == 0 ? "P1 · X" : "P2 · O", fSmall, active ? C_TEXT : C_MUTED);
        snprintf(t, sizeof t, "%s", session.name[side]);
        HFONT nf = fitFont(t, fH2, fBold, mw);
        fitText(t, sizeof t, nf, mw);
        text(tx, cy + (nf == fH2 ? 40 : 44), t, nf, pc);
        snprintf(t, sizeof t, "%s", pvpCharName(pvpChar[side]));
        HFONT cf = fitFont(t, fBold, fSmall, mw);
        fitText(t, sizeof t, cf, mw);
        text(tx, cy + 78, t, cf, (active || ready) ? C_GOLD : C_MUTED);
        COLORREF sc = active ? C_GOLD : (ready ? C_WIN : C_DIM);
        const char *st = active ? tr(S_PVP_CHAR_PICKING) : (ready ? tr(S_PVP_CHAR_READY) : tr(S_PVP_CHAR_WAIT));
        roundBox(tx, cy + 114, mw, 28, 14, mix(sc, C_PANEL, 0.82), sc, 1);
        textC(tx + mw / 2, cy + 118, st, fSmall, active || ready ? C_TEXT : C_MUTED);
    }
    disc(px + pw / 2, py + 203, 22, RGB(153, 27, 27));
    ring(px + pw / 2, py + 203, 22, 2, C_GOLD);
    textC(px + pw / 2, py + 191, "VS", fBold, C_GOLD);

    button(LW / 2 - 270, 600, 250, 56, tr(S_PVP_BACK), BTN_PVP_BACK, C_MUTED, 0, 1);
    button(LW / 2 + 20, 600, 250, 56, tr(S_PVP_NEXT), BTN_PVP_OK, PVP_COLOR[pvpCharStep], 1, 1);
    hint(tr(S_PVP_HINT_CHAR));
}

static void pvpBack(void) {
    soundPlay(SND_MENU);
    nameLen = 0;
    nameWarnTick = 0;
    nameWarnKind = 0;
    hoverBtn = BTN_NONE;
    if (screen == SCR_AI_LEVEL) { screen = SCR_MODE; setTitle(S_GAME_WINDOW_TITLE); }
    else if (screen == SCR_PVP_NAME) {
        if (pvpStep == 1) { pvpStep = 0; loadNameBuf(pvpTyped[0]); }
        else if (gameAi) { screen = SCR_AI_LEVEL; setTitle(S_GAME_AI_WINDOW_TITLE); }
        else { screen = SCR_MODE; setTitle(S_GAME_WINDOW_TITLE); }
    }
    else if (screen == SCR_PVP_CHAR) {
        if (pvpCharStep == 1) pvpCharStep = 0;
        else { screen = SCR_PVP_NAME; pvpStep = 1; loadNameBuf(pvpTyped[1]); }
    }
    else if (screen == SCR_PVP_TIME) {
        if (gameAi) { screen = SCR_PVP_NAME; pvpStep = 0; loadNameBuf(pvpTyped[0]); }
        else { screen = SCR_PVP_CHAR; pvpCharStep = 1; }
    }
    else if (screen == SCR_PVP_ARENA) screen = SCR_PVP_TIME;
    else running = 0;                              /* man che do / tai van / lich su / dat ten cot truyen: ve sanh cho */
}

static void pvpNav(int back) {                    /* nut Quay lai / Tiep o cuoi man chon */
    button(LW / 2 - 270, 600, 250, 56, tr(S_PVP_BACK), BTN_PVP_BACK, C_MUTED, 0, 1);
    button(LW / 2 + 20, 600, 250, 56, tr(back ? S_PVP_PLAY : S_PVP_NEXT), BTN_PVP_OK, C_GOLD, 1, 1);
}

/* ---------------- thoi gian ---------------- */
static void drawPvpTime(void) {
    static const StrId D[3] = { S_PVP_TIME_DESC1, S_PVP_TIME_DESC2, S_PVP_TIME_DESC3 };
    static const COLORREF C[3] = { RGB(248, 113, 113), RGB(250, 204, 21), RGB(74, 222, 128) };
    backgroundDim(modeBg(gameAi), 0.62);
    pvpSteps();
    textC(LW / 2, 150, tr(S_PVP_TIME_TITLE), fH1, C_TEXT);
    int w = 280, h = 340, gap = 40, x0 = (LW - (3 * w + 2 * gap)) / 2;
    for (int k = 0; k < 3; k++) {
        int on = k == pvpTimeSel, x = x0 + k * (w + gap), y = 214 - (on ? 10 : 0);
        COLORREF c = C[k];
        roundBox(x + 5, y + 8, w, h, 24, RGB(5, 8, 16), RGB(5, 8, 16), 0);
        roundBox(x, y, w, h, 24, on ? C_PANEL2 : C_PANEL, on ? c : (hoverBtn == BTN_PVP_OPT0 + k ? C_MUTED : C_LINE), on ? 4 : 2);
        addHit(x, y, w, h, BTN_PVP_OPT0 + k);
        int cx = x + w / 2, cy = y + 92, R = 56;                          /* mat dong ho + kim */
        disc(cx, cy, R, mix(c, C_PANEL, 0.75));
        ring(cx, cy, R, 5, c);
        for (int t = 0; t < 12; t++) {
            double a = t * 6.2831853 / 12;
            line(cx + (int)(cos(a) * (R - 12)), cy + (int)(sin(a) * (R - 12)), cx + (int)(cos(a) * (R - 5)), cy + (int)(sin(a) * (R - 5)), 2, c);
        }
        double a = -1.5707963 + PVP_TIMES[k] / 60 * 6.2831853 / 60;      /* kim phut chi 5 / 10 / 15 */
        line(cx, cy, cx + (int)(cos(a) * (R - 14)), cy + (int)(sin(a) * (R - 14)), 4, C_TEXT);
        line(cx, cy, cx, cy - R + 26, 4, C_TEXT);
        disc(cx, cy, 5, c);
        char n[8];
        snprintf(n, sizeof n, "%d", PVP_TIMES[k] / 60);
        textC(cx, y + 158, n, fBig, on ? C_TEXT : C_MUTED);
        textC(cx, y + 226, tr(S_PVP_MINUTES), fBody, on ? C_TEXT : C_MUTED);
        roundBox(cx - 80, y + 272, 160, 36, 36, on ? c : C_PANEL2, on ? c : C_LINE, 1);
        textC(cx, y + 278, tr(D[k]), fBold, on ? RGB(15, 23, 42) : C_MUTED);
    }
    pvpNav(0);
    hint(tr(S_PVP_HINT_PICK));
}

/* ---------------- san dau ---------------- */
static COLORREF arenaColor(int part) {            /* mau nen ban co cua san */
    static const COLORREF C[4] = { RGB(150, 112, 76), RGB(222, 177, 116), RGB(134, 130, 122), RGB(96, 82, 78) };
    return C[part & 3];
}

/* Ban co thu nho dung kieu san (nen dat / go soi / da rune / da Hac Long). cells = NULL: vai quan minh hoa. */
static void miniBoard(int x, int y, int sz, int part, int rows, int cols, const signed char (*cells)[SAVE_MAX_SIDE]) {
    static const COLORREF FRAME[4] = { RGB(116, 84, 56), RGB(120, 76, 40), RGB(98, 94, 88), RGB(62, 52, 50) };
    static const COLORREF GRID[4] = { RGB(70, 46, 28), RGB(110, 72, 36), RGB(62, 60, 56), RGB(228, 216, 200) };
    int style = arenaBoard(part)->style;
    int n = rows > cols ? rows : cols, cs = (sz - 20) / n;
    int bw = cs * cols, bh = cs * rows, bx = x + (sz - bw) / 2, by = y + (sz - bh) / 2;
    roundBox(bx - 10, by - 10, bw + 20, bh + 20, 10, FRAME[part & 3], FRAME[part & 3], 0);
    fill(bx, by, bw, bh, arenaColor(part));
    if (part == 0) {                                                     /* dat: hat cat, soi nho */
        rngState = 41;
        for (int i = 0; i < 160; i++) fill(bx + rnd(bw - 2), by + rnd(bh - 2), 2, 2, rnd(2) ? RGB(116, 84, 56) : RGB(178, 140, 100));
        for (int i = 0; i < 6; i++) disc(bx + 6 + rnd(bw - 12), by + 6 + rnd(bh - 12), 2 + rnd(2), RGB(140, 136, 126));
    }
    if (part == 1) {                                                     /* van go */
        rngState = 3;
        for (int i = 0; i < 9; i++) { int yy = by + rnd(bh); line(bx, yy, bx + bw, yy + rnd(5) - 2, 1, RGB(206, 158, 98)); }
    }
    for (int i = 0; i <= rows; i++) line(bx, by + i * cs, bx + bw, by + i * cs, 1, GRID[part & 3]);
    for (int j = 0; j <= cols; j++) line(bx + j * cs, by, bx + j * cs, by + bh, 1, GRID[part & 3]);
    if (cells) {
        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++)
                if (cells[r][c]) drawPiece(style, cells[r][c], bx + c * cs + cs / 2, by + r * cs + cs / 2, cs, 0);
        return;
    }
    static const int MV[7][2] = { { 0, 0 }, { 1, 1 }, { 0, 1 }, { -1, 0 }, { 1, -1 }, { 2, 2 }, { -1, 1 } };
    int r0 = rows / 2, c0 = cols / 2;
    for (int k = 0; k < 7; k++)
        drawPiece(style, k % 2 ? -1 : 1, bx + (c0 + MV[k][1]) * cs + cs / 2, by + (r0 + MV[k][0]) * cs + cs / 2, cs, 0);
}

static void miniArena(int x, int y, int sz, int part) {
    const StoryBoard *b = arenaBoard(part);
    miniBoard(x, y, sz, part, b->rows, b->cols, NULL);
}

static void drawPvpArena(void) {
    backgroundDim(pvpArena, 0.5);                  /* canh nen doi theo san dang chon */
    pvpSteps();
    textC(LW / 2, 150, tr(S_PVP_ARENA_TITLE), fH1, C_TEXT);
    int w = 262, h = 360, gap = 20, x0 = (LW - (4 * w + 3 * gap)) / 2;
    for (int k = 0; k < 4; k++) {
        int on = k == pvpArena, x = x0 + k * (w + gap), y = 210 - (on ? 10 : 0);
        COLORREF c = PART_COLOR[k];
        roundBox(x + 5, y + 8, w, h, 22, RGB(5, 8, 16), RGB(5, 8, 16), 0);
        roundBox(x, y, w, h, 22, on ? C_PANEL2 : C_PANEL, on ? c : (hoverBtn == BTN_PVP_OPT0 + k ? C_MUTED : C_LINE), on ? 4 : 2);
        addHit(x, y, w, h, BTN_PVP_OPT0 + k);
        miniArena(x + 21, y + 18, 220, k);
        char nm[120];                                  /* chi ten ban (khong ghi "Phan x") */
        snprintf(nm, sizeof nm, "%s", storyText(arenaBoard(k)->name));
        HFONT nf = fitFont(nm, fBold, fitFont(nm, fBody, fSmall, w - 16), w - 16);   /* ten dai: chu nho dan thay vi cat */
        fitText(nm, sizeof nm, nf, w - 16);
        textC(x + w / 2, y + 262, nm, nf, c);
        int st = arenaBoard(k)->style;
        const char *pieces = st == BOARD_STYLE_GROUND ? (langGet() == LANG_EN ? "X / O scratched with a stick" : "X / O vạch bằng que")
                           : (langGet() == LANG_EN ? "Black / white stones" : "Quân đá đen / trắng");
        textC(x + w / 2, y + 300, pieces, fSmall, on ? C_MUTED : C_DIM);
    }
    pvpNav(1);
    hint(tr(S_PVP_HINT_PICK));
}

/* Vao tran tu man san dau: ban co = ban cua san (kich thuoc chuan). */
static void beginFreeMatch(void) {
    gameSB = *arenaBoard(pvpArena);
    loadedFile[0] = '\0';
    hoverBtn = BTN_NONE;
    startMatch();
}

/* ---------------- tran dau ---------------- */

/* Khung nguoi choi ben phai ban co: chan dung nhan vat (2 nguoi: nhan vat da chon; dau may: may hien doi thu), ten, so nuoc, dong ho. */
static void pvpPanel(int y, int idx, int active) {
    char b[NAME_LEN + 32];
    COLORREF cc = PVP_COLOR[idx];
    int isAi = idx == 1 && gameAi;
    int showPortrait = isAi || !gameAi;
    int who = isAi ? AI_FACE[gameAi] : pvpChar[idx];
    roundBox(816, y, 352, 196, 22, C_PANEL, active ? cc : C_LINE, active ? 3 : 1);
    if (showPortrait) {
        portraitCard(842, y + 22, 100, 120, who, active || matchOver ? PM_NORMAL : PM_DIM, active ? cc : C_LINE);
        if (!gameAi) {
            snprintf(b, sizeof b, "%s", pvpCharName(who));
            fitText(b, sizeof b, fSmall, 114);
            textC(892, y + 150, b, fSmall, active || matchOver ? C_GOLD : C_MUTED);
        }
    } else {
        roundBox(842, y + 26, 100, 120, 16, dimc(arenaColor(curPart())), active ? cc : C_LINE, 3);
        drawPiece(curBoard()->style, idx == 0 ? 1 : -1, 892, y + 86, 76, 0);
    }
    int tx = 960;
    snprintf(b, sizeof b, "%s", session.name[idx]);
    HFONT nf = fitFont(b, fH2, fBold, 196);
    fitText(b, sizeof b, nf, 196);
    text(tx, y + (nf == fH2 ? 20 : 24), b, nf, cc);
    int moves = 0;
    for (int k = 0; k < bd.moves; k++) if (bd.cell[bd.histR[k]][bd.histC[k]] == (idx == 0 ? 1 : -1)) moves++;
    snprintf(b, sizeof b, tr(S_GUI_MOVES), moves);
    text(tx, y + 56, b, fSmall, C_MUTED);
    if (showPortrait) drawPiece(curBoard()->style, idx == 0 ? 1 : -1, tx + textW(b, fSmall) + 22, y + 66, 26, 0);
    clockText(b, sizeof b, leftMs[idx]);
    COLORREF tc = leftMs[idx] < 30000 ? C_LOSE : (active ? C_TEXT : C_MUTED);
    roundBox(tx - 4, y + 92, 190, 64, 16, active ? C_PANEL2 : RGB(12, 18, 34), active ? C_PANEL2 : RGB(12, 18, 34), 0);
    text(tx + 22, y + 98, b, fTitle, tc);
}

/* ---------------- hop luu van (trong tran) ---------------- */
#define SAVE_CHIPS 9
static FileName saveNames[64];
static int saveNameCount;

static void baseName(char *dst, size_t cap, const char *file) {   /* "van1.caro" -> "van1" */
    snprintf(dst, cap, "%s", file);
    size_t n = strlen(dst), e = strlen(SAVE_EXT);
    if (n > e && lstrcmpiA(dst + n - e, SAVE_EXT) == 0) dst[n - e] = '\0';
}

static void openSave(int quit) {
    if (screen != SCR_MATCH) { soundPlay(SND_ERROR); return; }
    if (!matchOver && aiBusy) {                   /* tam huy may dang nghi de luu ngay (se chay lai khi dong hop) */
        InterlockedIncrement(&aiToken);
        waitAi();
        aiBusy = 0;
    }
    saveOpen = 1;
    saveAsk = 0;
    saveQuit = quit;
    confirmQuit = 0;
    snprintf(fileBuf, sizeof fileBuf, "%s", loadedFile);           /* van da tai: goi y ten cu */
    saveMsg[0] = '\0';
    saveNameCount = listSaves(saveNames, 64);
    hoverBtn = BTN_NONE;
    soundPlay(SND_MENU);
}

static void closeSave(void) {
    saveOpen = saveAsk = saveQuit = 0;
    hoverBtn = BTN_NONE;
    lastTick = GetTickCount();
    soundPlay(SND_MENU);
    if (!matchOver && (!pvp || gameAi) && bd.turn == -1 && !aiBusy) startAi();
}

static void fileChar(WCHAR c) {
    size_t n = strlen(fileBuf);
    if (c == 8) { if (n) fileBuf[n - 1] = '\0'; saveAsk = 0; return; }
    int ok = c < 128 && (isalnum((int)c) || c == '_' || c == '-' || c == '.');
    if (ok && n < FILE_BASE_MAX) { fileBuf[n] = (char)c; fileBuf[n + 1] = '\0'; saveAsk = 0; }
}

static void saveError(StrId id) {
    snprintf(saveMsg, sizeof saveMsg, "%s", tr(id));
    saveMsgTick = GetTickCount();
    saveAsk = 0;
    soundPlay(SND_ERROR);
}

static void giveUp(void);

/* Luu van dang choi hoac da ket thuc (PvP, PvE, Cot truyen) kem day du lich su nuoc di. force = 1: ghi de. */
static void doSave(int force) {
    char name[FILE_NAME_LEN];
    snprintf(name, sizeof name, "%s", fileBuf);
    if (!name[0]) { saveError(S_GAME_SAVE_EMPTY); return; }
    if (!normalizeFileName(name, sizeof name)) { saveError(S_BAD_FILE_NAME_LONG); return; }
    if (!force && fileExists(name)) { saveAsk = 1; soundPlay(SND_MENU); return; }
    GameSave g;
    memset(&g, 0, sizeof g);
    g.version = 2;
    g.rows = bd.rows;
    g.cols = bd.cols;
    g.arena = curPart();
    g.exactFive = bd.exactFive ? 1 : 0;
    g.finished = matchOver ? 1 : 0;
    g.result = matchOver ? matchResult : RES_NONE;
    g.timeout = matchOver ? (matchTimeout ? 1 : 0) : 0;
    if (pvp) {
        g.mode = gameAi;
        g.storyChapter = 0;
        g.hasChars = 1;
        g.chars[0] = gameAi ? CH_YOU : pvpChar[0];
        g.chars[1] = gameAi ? AI_FACE[gameAi] : pvpChar[1];
        for (int k = 0; k < 2; k++) {
            snprintf(g.name[k], NAME_LEN, "%s", session.name[k]);
            g.wins[k] = session.wins[k];
        }
        g.draws = session.draws;
        g.limit = PVP_TIMES[pvpTimeSel];
    } else {
        const Chapter *ch = curCh();
        g.mode = ch->aiLevel;
        g.storyChapter = dlgChapter + 1;
        g.hasChars = 1;
        g.chars[0] = CH_YOU;
        g.chars[1] = ch->opponent;
        snprintf(g.name[0], NAME_LEN, "%s", storyCharName(CH_YOU));
        snprintf(g.name[1], NAME_LEN, "%s", storyCharName(ch->opponent));
        g.limit = ch->timeLimit;
    }
    for (int k = 0; k < 2; k++) {
        long ms = leftMs[k] < 0 ? 0 : leftMs[k];
        if (!matchOver && ms < 1000) ms = 1000;
        if (ms > (long)g.limit * 1000L) ms = (long)g.limit * 1000L;
        g.left[k] = ms;
    }
    g.elapsed = matchOver ? matchElapsedSec : (baseElapsed + (int)((GetTickCount() - matchStartTick) / 1000));
    g.curR = curR;
    g.curC = curC;
    g.histCount = bd.moves;
    for (int k = 0; k < bd.moves && k < SAVE_MAX_MOVES; k++) {
        g.histR[k] = bd.histR[k];
        g.histC[k] = bd.histC[k];
        g.histLeft[k][0] = moveLeft[k][0];
        g.histLeft[k][1] = moveLeft[k][1];
    }
    for (int r = 0; r < bd.rows; r++)
        for (int c = 0; c < bd.cols; c++) g.cell[r][c] = bd.cell[r][c];
    if (saveBoardGame(name, &g) != SAVE_OK) { saveError(S_SAVE_FAILED); return; }
    baseName(loadedFile, sizeof loadedFile, name);
    matchSaved = 1;
    int doQuit = saveQuit;
    saveOpen = saveAsk = saveQuit = 0;
    hoverBtn = BTN_NONE;
    lastTick = GetTickCount();
    soundPlay(SND_SAVE);
    char t[200];
    snprintf(t, sizeof t, tr(S_SAVED), name);
    showToast(t);
    if (doQuit) giveUp();                             /* "Luu roi thoat" */
    else if (!matchOver && (!pvp || gameAi) && bd.turn == -1 && !aiBusy) startAi();
}

static void saveKey(int vk) {
    if (saveAsk) {
        if (vk == 'Y' || vk == VK_RETURN) doSave(1);
        else if (vk == 'N' || vk == VK_ESCAPE) { saveAsk = 0; soundPlay(SND_MENU); }
        return;
    }
    if (vk == VK_RETURN) doSave(0);
    else if (vk == VK_ESCAPE) closeSave();
}

static void drawSaveBox(void) {
    hitCount = 0;
    int pw = 660, ph = 478, px = (LW - pw) / 2, py = 112;
    COLORREF noteC = matchOver ? C_WIN : RGB(245, 158, 11);
    roundBox(px + 6, py + 10, pw, ph, 24, RGB(5, 8, 16), RGB(5, 8, 16), 0);
    roundBox(px, py, pw, ph, 24, C_PANEL, matchOver ? C_WIN : C_GOLD, 2);
    fill(px + 36, py + 22, 34, 40, RGB(232, 210, 160));                     /* cuon giay da + niem phong */
    fill(px + 30, py + 18, 46, 8, RGB(196, 160, 104));
    fill(px + 30, py + 58, 46, 8, RGB(196, 160, 104));
    for (int i = 0; i < 3; i++) line(px + 42, py + 33 + i * 8, px + 64 - (i == 2) * 8, py + 33 + i * 8, 2, RGB(150, 108, 62));
    disc(px + 66, py + 56, 9, matchOver ? RGB(22, 163, 74) : RGB(185, 28, 28));
    disc(px + 66, py + 56, 4, matchOver ? C_WIN : RGB(239, 68, 68));
    textC(LW / 2, py + 20, tr(S_GAME_SAVE_TITLE), fH1, C_TEXT);
    /* ghi chu ro rang: tran chua xong (danh tiep) hay da ket thuc (xem lai & tai video) */
    const char *note = tr(matchOver ? S_GAME_SAVE_NOTE_FINISHED : S_GAME_SAVE_NOTE_UNFINISHED);
    int nw = textW(note, fSmall) + 28;
    roundBox(LW / 2 - nw / 2, py + 60, nw, 28, 28, mix(noteC, C_PANEL, 0.78), noteC, 1);
    textC(LW / 2, py + 65, note, fSmall, C_TEXT);
    textC(LW / 2, py + 96, tr(S_GAME_SAVE_HELP), fSmall, C_MUTED);
    int fx = px + 50, fy = py + 126, fw = pw - 100, fh = 58;
    roundBox(fx, fy, fw, fh, 14, C_PANEL2, saveAsk ? C_LINE : ((GetTickCount() / 500) % 2 ? C_GOLD : C_LINE), 2);
    int tw = fileBuf[0] ? textW(fileBuf, fH2) : 0;
    if (fileBuf[0]) {
        text(fx + 20, fy + 14, fileBuf, fH2, C_TEXT);
        text(fx + 26 + tw, fy + 14, SAVE_EXT, fH2, C_DIM);
    } else {
        text(fx + 24, fy + 14, tr(S_GAME_SAVE_PLACEHOLDER), fH2, C_DIM);
    }
    if (!saveAsk && (GetTickCount() / 500) % 2 == 0) fill(fx + 20 + tw + (fileBuf[0] ? 2 : 0), fy + 14, 3, 30, C_TEXT);
    text(fx, py + 200, tr(S_GAME_SAVE_EXISTING), fSmall, C_MUTED);
    if (!saveNameCount) text(fx, py + 228, tr(S_GAME_SAVE_NONE), fSmall, C_DIM);
    int cw = (fw - 20) / 3;
    char cur[FILE_NAME_LEN];
    snprintf(cur, sizeof cur, "%s%s", fileBuf, SAVE_EXT);
    for (int i = 0; i < saveNameCount && i < SAVE_CHIPS; i++) {
        int cx = fx + (i % 3) * (cw + 10), cy = py + 226 + (i / 3) * 42;
        char b[FILE_NAME_LEN + 8];
        if (i == SAVE_CHIPS - 1 && saveNameCount > SAVE_CHIPS) snprintf(b, sizeof b, "+%d ...", saveNameCount - SAVE_CHIPS + 1);
        else snprintf(b, sizeof b, "%s", saveNames[i]);
        int same = lstrcmpiA(cur, saveNames[i]) == 0, hov = hoverBtn == BTN_FILE0 + i;
        roundBox(cx, cy, cw, 34, 12, same ? mix(C_GOLD, C_PANEL, 0.75) : (hov ? C_PANEL2 : RGB(12, 18, 34)), same ? C_GOLD : (hov ? C_MUTED : C_LINE), 1);
        fitText(b, sizeof b, fSmall, cw - 20);
        textC(cx + cw / 2, cy + 7, b, fSmall, same ? C_TEXT : C_MUTED);
        if (!(i == SAVE_CHIPS - 1 && saveNameCount > SAVE_CHIPS)) addHit(cx, cy, cw, 34, BTN_FILE0 + i);
    }
    if (saveAsk) {
        char b[200];
        snprintf(b, sizeof b, tr(S_GAME_OVERWRITE), cur);
        textC(LW / 2, py + 368, b, fBold, C_GOLD);
        button(px + 60, py + 404, 250, 52, tr(S_GAME_CANCEL), BTN_SAVE_NO, C_MUTED, 0, 1);
        button(px + pw - 310, py + 404, 250, 52, tr(S_GAME_OVERWRITE_YES), BTN_SAVE_YES, C_LOSE, 1, 1);
    } else {
        if (saveMsg[0] && GetTickCount() - saveMsgTick < 3000) textC(LW / 2, py + 368, saveMsg, fBold, RGB(248, 113, 113));
        button(px + 60, py + 404, 250, 52, tr(S_GAME_CANCEL), BTN_SAVE_CANCEL, C_MUTED, 0, 1);
        button(px + pw - 310, py + 404, 250, 52, tr(S_GAME_SAVE_OK), BTN_SAVE_OK, matchOver ? C_WIN : C_GOLD, 1, 1);
    }
    hint(tr(S_GAME_HINT_SAVE));
}

static void drawPvpMatch(void) {
    char b[200];
    int part = curPart();
    bgNoBanner = 1;
    backgroundDim(part, 0.55);
    bgNoBanner = 0;
    if (confirmQuit || saveOpen) dimAmt = 0.6;
    drawBoardArea();
    text(818, 10, storyPartName(part), fSmall, PART_COLOR[part]);
    if (gameAi) {                                  /* muc may: nhan mau o goc phai */
        snprintf(b, sizeof b, tr(S_GAME_MODE_AI), levelName(gameAi));
        int mw = textW(b, fSmall) + 20;
        roundBox(1168 - mw, 8, mw, 24, 24, mix(MODE_COLOR[gameAi], C_PANEL, 0.75), MODE_COLOR[gameAi], 1);
        text(1168 - mw + 10, 11, b, fSmall, C_TEXT);
    }
    snprintf(b, sizeof b, "%s", storyText(curBoard()->name));
    fitText(b, sizeof b, fBold, 350);
    text(818, 32, b, fBold, C_TEXT);

    int t = bd.turn == 1 ? 0 : 1;
    pvpPanel(70, 1, !matchOver && t == 1);
    if (matchOver) {                               /* ket qua giua 2 khung, nhap nhay */
        COLORREF rc = matchResult == RES_DRAW ? C_DRAW
                    : gameAi ? (matchResult == RES_X_WIN ? C_WIN : C_LOSE) : PVP_COLOR[matchResult == RES_X_WIN ? 0 : 1];
        int pulse = ((GetTickCount() - overTick) / 300) % 2 == 0;
        roundBox(816, 276, 352, 64, 20, pulse ? rc : mix(rc, C_PANEL, 0.3), rc, 0);
        if (matchResult == RES_DRAW) snprintf(b, sizeof b, "%s", tr(S_STORY_RESULT_DRAW));
        else snprintf(b, sizeof b, tr(S_PVP_WINS), session.name[matchResult == RES_X_WIN ? 0 : 1]);
        fitText(b, sizeof b, fH1, matchTimeout ? 220 : 330);
        if (matchTimeout) {
            text(832, 284, tr(S_GUI_TIMEOUT), fSmall, RGB(15, 23, 42));
            textC(1020, 290, b, fH1, RGB(15, 23, 42));
        } else {
            textC(992, 290, b, fH1, RGB(15, 23, 42));
        }
    } else {
        roundBox(816, 280, 352, 56, 18, C_PANEL2, C_PANEL2, 0);
        if (gameAi && t == 1) {                    /* may dang nghi: them dau cham chay */
            snprintf(b, sizeof b, tr(S_GUI_THINKING), session.name[1]);
            size_t n = strlen(b);
            for (int i = 0; i < (int)(GetTickCount() / 350 % 4) && n + 1 < sizeof b; i++) b[n++] = '.';
            b[n] = '\0';
        } else {
            snprintf(b, sizeof b, tr(S_PVP_TURN), session.name[t]);
        }
        fitText(b, sizeof b, fBold, 330);
        textC(992, 294, b, fBold, PVP_COLOR[t]);
    }
    pvpPanel(350, 0, !matchOver && t == 0);
    snprintf(b, sizeof b, tr(S_PVP_SCORE), session.wins[0], session.wins[1]);
    textC(992, 550, b, fBold, C_MUTED);

    if (matchOver) {
        if (GetTickCount() - overTick > 700) {
            button(816, 578, 352, 46, tr(matchSaved ? S_GAME_SAVED_BTN : S_GAME_SAVE), BTN_SAVE, matchSaved ? C_WIN : C_GOLD, 0, !saveOpen);
            button(816, 632, 168, 48, tr(S_GUI_REMATCH), BTN_PVP_REMATCH, C_WIN, 1, !saveOpen);
            button(1000, 632, 168, 48, tr(S_PVP_LOBBY), BTN_PVP_LOBBY, C_MUTED, 0, !saveOpen);
            textC(992, 688, tr(S_GAME_HINT_OVER_SAVE), fSmall, C_MUTED);
        }
    } else {
        int busy = saveOpen || confirmQuit;
        button(816, 580, gameAi ? 168 : 352, 46, tr(matchSaved ? S_GAME_SAVED_BTN : S_GAME_SAVE), BTN_SAVE, matchSaved ? C_WIN : C_GOLD, 0, !busy);
        if (gameAi) button(1000, 580, 168, 46, tr(S_GUI_UNDO), BTN_UNDO, RGB(96, 165, 250), 0, !busy && !aiBusy && bd.moves > 0);
        button(816, 634, 352, 46, tr(matchSaved ? S_GAME_EXIT_SAVED : S_GUI_GIVE_UP), BTN_GIVEUP, matchSaved ? C_MUTED : C_LOSE, 0, !saveOpen);
        if (bd.exactFive) textC(992, 690, tr(S_GUI_RULE_EXACT5), fSmall, C_GOLD);
        else textC(992, 690, tr(gameAi ? S_GAME_HINT_MATCH_AI : S_GAME_HINT_MATCH_PVP), fSmall, C_MUTED);
    }

    if (toast[0] && GetTickCount() - toastTick < 2200) {
        int w = textW(toast, fBody) + 48;
        roundBox(408 - w / 2, 650, w, 44, 44, RGB(30, 41, 59), C_GOLD, 2);
        textC(408, 660, toast, fBody, C_TEXT);
    }
    dimAmt = 0;
    if (confirmQuit) {
        hitCount = 0;
        if (matchSaved) {
            roundBox(340, 250, 520, 210, 26, RGB(15, 23, 42), C_GOLD, 2);
            textC(600, 278, tr(S_GAME_QUIT_SAVED), fH1, C_TEXT);
            textC(600, 322, tr(S_GAME_QUIT_SAVED_SUB), fBody, C_MUTED);
            button(372, 380, 218, 52, tr(S_GUI_KEEP_PLAYING), BTN_QUIT_NO, RGB(96, 165, 250), 1, 1);
            button(610, 380, 218, 52, tr(S_GAME_QUIT_SAVED_YES), BTN_QUIT_YES, C_GOLD, 0, 1);
        } else {
            roundBox(310, 250, 580, 210, 26, RGB(15, 23, 42), C_LOSE, 2);
            textC(600, 278, tr(S_GUI_CONFIRM_QUIT), fH1, C_TEXT);
            textC(600, 322, tr(S_GUI_CONFIRM_QUIT_SUB), fBody, C_MUTED);
            button(330, 380, 170, 52, tr(S_GUI_KEEP_PLAYING), BTN_QUIT_NO, RGB(96, 165, 250), 1, 1);
            button(515, 380, 170, 52, tr(S_GAME_SAVE_QUIT), BTN_SAVE_QUIT, C_GOLD, 0, 1);
            button(700, 380, 170, 52, tr(S_GUI_CONFIRM_YES), BTN_QUIT_YES, C_LOSE, 0, 1);
        }
    }
    if (saveOpen) drawSaveBox();
}

/* ---------------- man tai van ---------------- */
#define LOAD_MAX 64
#define LOAD_VIS 8
static FileName loadNames[LOAD_MAX];
static GameSave loadData[LOAD_MAX];
static int loadOk[LOAD_MAX], loadCount, loadSel, loadOff;
static char sbVi[64], sbEn[64];                   /* ten ban co kich thuoc la (van tai tu file cu) */

static void loadScan(void) {
    loadCount = listSaves(loadNames, LOAD_MAX);
    for (int i = 0; i < loadCount; i++) loadOk[i] = loadBoardGame(loadNames[i], &loadData[i]) == SAVE_OK;
    loadSel = loadOff = 0;
}

static void loadScroll(void) {                    /* giu dong dang chon trong vung nhin thay */
    if (loadSel < 0) loadSel = 0;
    if (loadSel >= loadCount) loadSel = loadCount - 1;
    if (loadSel < loadOff) loadOff = loadSel;
    if (loadSel >= loadOff + LOAD_VIS) loadOff = loadSel - LOAD_VIS + 1;
    if (loadOff < 0) loadOff = 0;
}

static int savePart(const GameSave *g) { return g->arena < 0 ? 1 : g->arena; }   /* file console cu: ban go soi */

static void saveModeLabel(char *b, size_t cap, const GameSave *g) {
    if (g->storyChapter > 0 && g->storyChapter <= STORY_CHAPTERS)
        snprintf(b, cap, tr(S_LOAD_STORY_MODE), g->storyChapter);
    else if (g->mode)
        snprintf(b, cap, tr(S_GAME_MODE_AI), levelName(g->mode));
    else
        snprintf(b, cap, "%s", tr(S_GAME_MODE_SHORT_PVP));
}

static COLORREF saveModeColor(const GameSave *g) {
    if (g->storyChapter > 0 && g->storyChapter <= STORY_CHAPTERS) return PART_COLOR[savePart(g) & 3];
    return MODE_COLOR[g->mode & 3];
}

/* Nhan vat dai dien 2 ben cho file luu (co the la PvP chon nhan vat, PvE, Cot truyen, hoac file cu). */
static void savePortraits(const GameSave *g, int *c0, int *c1, int *show) {
    if (g->hasChars && g->chars[0] >= 0 && g->chars[0] < CH_COUNT && g->chars[1] >= 0 && g->chars[1] < CH_COUNT) {
        *c0 = g->chars[0]; *c1 = g->chars[1]; *show = 1; return;
    }
    if (g->storyChapter > 0 && g->storyChapter <= STORY_CHAPTERS) {
        *c0 = CH_YOU; *c1 = storyGet(g->storyChapter - 1)->opponent; *show = 1; return;
    }
    if (g->mode > 0) {
        *c0 = CH_YOU; *c1 = AI_FACE[g->mode & 3]; *show = 1; return;
    }
    *c0 = CH_YOU; *c1 = CH_JIN; *show = 0;
}

/* Dung cau hinh StoryBoard va phan (0..3) tu 1 GameSave. */
static void setupBoardFromSave(const GameSave *g, StoryBoard *dstSB, int *dstPart, char *viBuf, size_t viCap, char *enBuf, size_t enCap) {
    int part = savePart(g);
    *dstPart = part;
    *dstSB = *arenaBoard(part);
    dstSB->exactFive = g->exactFive;
    if (g->rows != dstSB->rows || g->cols != dstSB->cols) {
        snprintf(viBuf, viCap, "Bàn cờ %d × %d", g->rows, g->cols);
        snprintf(enBuf, enCap, "Board %d × %d", g->rows, g->cols);
        dstSB->rows = g->rows;
        dstSB->cols = g->cols;
        dstSB->name.vi = viBuf;
        dstSB->name.en = enBuf;
    }
}

/* Lay day nuoc di + dong ho con lai sau moi nuoc tu GameSave (neu file cu chua co history thi suy tu ban co). */
static int saveExtractMoves(const GameSave *g, short *outR, short *outC, long (*outLeft)[2]) {
    long fullMs = (long)g->limit * 1000L;
    int n = 0;
    if (g->histCount > 0 && g->histCount == g->moves) {
        n = g->histCount;
        for (int k = 0; k < n; k++) {
            outR[k] = g->histR[k];
            outC[k] = g->histC[k];
            if (g->histLeft[k][0] > 0 || g->histLeft[k][1] > 0) {
                outLeft[k][0] = g->histLeft[k][0];
                outLeft[k][1] = g->histLeft[k][1];
            } else {
                double t = (double)(k + 1) / (double)n;
                outLeft[k][0] = fullMs - (long)((double)(fullMs - g->left[0]) * t);
                outLeft[k][1] = fullMs - (long)((double)(fullMs - g->left[1]) * t);
            }
        }
        return n;
    }
    int xs[SAVE_MAX_MOVES][2], os[SAVE_MAX_MOVES][2], nx = 0, no = 0;
    for (int r = 0; r < g->rows; r++)
        for (int c = 0; c < g->cols; c++) {
            if (g->cell[r][c] == 1) { xs[nx][0] = r; xs[nx++][1] = c; }
            else if (g->cell[r][c] == -1) { os[no][0] = r; os[no++][1] = c; }
        }
    for (int k = 0; k < nx || k < no; k++)
        for (int side = 0; side < 2; side++) {
            int (*list)[2] = side ? os : xs;
            if (k >= (side ? no : nx)) continue;
            outR[n] = (short)list[k][0];
            outC[n] = (short)list[k][1];
            n++;
        }
    for (int k = 0; k < n; k++) {
        double t = (double)(k + 1) / (double)n;
        outLeft[k][0] = fullMs - (long)((double)(fullMs - g->left[0]) * t);
        outLeft[k][1] = fullMs - (long)((double)(fullMs - g->left[1]) * t);
    }
    return n;
}

/* To sang duong 5 quan thang tren ban co xem truoc miniBoard (chi cho tran da ket thuc). */
static void miniBoardWinLine(int x, int y, int sz, const GameSave *g) {
    if (!g->finished || g->timeout || (g->result != RES_X_WIN && g->result != RES_O_WIN)) return;
    int mark = g->result == RES_X_WIN ? 1 : -1;
    static const int D[4][2] = { { 0, 1 }, { 1, 0 }, { 1, 1 }, { 1, -1 } };
    int r0 = -1, c0 = -1, r1 = -1, c1 = -1;
    for (int i = 0; i < g->rows && r0 < 0; i++)
        for (int j = 0; j < g->cols && r0 < 0; j++) {
            if (g->cell[i][j] != mark) continue;
            for (int d = 0; d < 4; d++) {
                int pr = i - D[d][0], pc = j - D[d][1];
                if (pr >= 0 && pc >= 0 && pr < g->rows && pc < g->cols && g->cell[pr][pc] == mark) continue;
                int k = 1;
                for (;;) {
                    int r = i + D[d][0] * k, c = j + D[d][1] * k;
                    if (r < 0 || c < 0 || r >= g->rows || c >= g->cols || g->cell[r][c] != mark) break;
                    k++;
                }
                if (g->exactFive ? (k == WIN_LEN) : (k >= WIN_LEN)) {
                    r0 = i; c0 = j;
                    r1 = i + D[d][0] * (k - 1); c1 = j + D[d][1] * (k - 1);
                    break;
                }
            }
        }
    if (r0 < 0) return;
    int n = g->rows > g->cols ? g->rows : g->cols, cs = (sz - 20) / n;
    int bw = cs * g->cols, bh = cs * g->rows, bx = x + (sz - bw) / 2, by = y + (sz - bh) / 2;
    line(bx + c0 * cs + cs / 2, by + r0 * cs + cs / 2, bx + c1 * cs + cs / 2, by + r1 * cs + cs / 2,
         cs / 3 + 3, RGB(250, 204, 21));
    line(bx + c0 * cs + cs / 2, by + r0 * cs + cs / 2, bx + c1 * cs + cs / 2, by + r1 * cs + cs / 2,
         cs / 5 + 1, RGB(239, 68, 68));
}

static void replayStart(const GameSave *g, const char *fileName);
static void exportStart(const GameSave *g, const char *fileName);

static void drawLoad(void) {
    char b[200];
    int ok = loadCount > 0 && loadOk[loadSel];
    int isFin = ok && loadData[loadSel].finished;
    backgroundDim(ok ? savePart(&loadData[loadSel]) : 0, 0.6);
    if (vidState != VID_IDLE) dimAmt = 0.65;
    textC(LW / 2, 18, tr(S_GAME_LOAD_TITLE), fTitle, C_TEXT);
    textC(LW / 2, 70, tr(S_GAME_LOAD_SUB), fBody, C_MUTED);
    if (!loadCount) {                              /* chua co van nao: cuon giay trong */
        roundBox(300, 170, 600, 330, 26, C_PANEL, C_LINE, 2);
        fill(520, 220, 160, 110, RGB(222, 196, 142));
        disc(520, 275, 16, RGB(176, 140, 92)); disc(680, 275, 16, RGB(176, 140, 92));
        fill(504, 220, 32, 110, RGB(196, 160, 104)); fill(664, 220, 32, 110, RGB(196, 160, 104));
        for (int i = 0; i < 4; i++) line(548, 244 + i * 18, 652 - (i % 2) * 30, 244 + i * 18, 2, RGB(176, 140, 92));
        textC(LW / 2, 360, tr(S_GAME_LOAD_EMPTY), fH2, C_TEXT);
        textC(LW / 2, 400, tr(S_GAME_LOAD_EMPTY_SUB), fSmall, C_MUTED);
        button(LW / 2 - 125, 530, 250, 56, tr(S_PVP_BACK), BTN_PVP_BACK, C_MUTED, 0, 1);
        hint(tr(S_GAME_LOAD_HINT));
        return;
    }
    /* danh sach file */
    int lx = 40, ly = 116, lw = 500, lh = 488;
    roundBox(lx, ly, lw, lh, 22, C_PANEL, C_LINE, 1);
    for (int i = loadOff; i < loadCount && i < loadOff + LOAD_VIS; i++) {
        int ry = ly + 12 + (i - loadOff) * 59, rw = lw - 24 - (loadCount > LOAD_VIS ? 14 : 0);
        int on = i == loadSel, hov = hoverBtn == BTN_FILE0 + i;
        roundBox(lx + 12, ry, rw, 56, 14, on ? C_PANEL2 : (hov ? RGB(22, 32, 52) : C_PANEL), on ? C_GOLD : (hov ? C_LINE : C_PANEL), on ? 2 : 1);
        addHit(lx + 12, ry, rw, 56, BTN_FILE0 + i);
        int ix = lx + 26, iy = ry + 10;                      /* bieu tuong: o ban co nho theo mau san */
        if (loadOk[i]) {
            int part = savePart(&loadData[i]);
            roundBox(ix, iy, 36, 36, 8, arenaColor(part), mix(arenaColor(part), RGB(0, 0, 0), 0.4), 2);
            for (int k = 1; k < 4; k++) {
                line(ix + k * 9, iy + 3, ix + k * 9, iy + 33, 1, mix(arenaColor(part), RGB(0, 0, 0), 0.45));
                line(ix + 3, iy + k * 9, ix + 33, iy + k * 9, 1, mix(arenaColor(part), RGB(0, 0, 0), 0.45));
            }
            disc(ix + 13, iy + 13, 4, RGB(24, 24, 28));
            disc(ix + 22, iy + 22, 4, RGB(240, 238, 230));
        } else {
            roundBox(ix, iy, 36, 36, 8, RGB(60, 20, 24), C_LOSE, 2);
            line(ix + 10, iy + 10, ix + 26, iy + 26, 3, C_LOSE);
            line(ix + 26, iy + 10, ix + 10, iy + 26, 3, C_LOSE);
        }
        int tagReserve = 0;
        if (loadOk[i]) {
            const char *tag = tr(loadData[i].finished ? S_SAVE_TAG_FINISHED : S_SAVE_TAG_UNFINISHED);
            COLORREF tc = loadData[i].finished ? C_WIN : RGB(245, 158, 11);
            int tw = textW(tag, fSmall) + 18;
            int tx = lx + 12 + rw - tw - 10;
            roundBox(tx, ry + 6, tw, 22, 11, mix(tc, C_PANEL, 0.76), tc, 1);
            textC(tx + tw / 2, ry + 7, tag, fSmall, C_TEXT);
            tagReserve = tw + 18;
        }
        snprintf(b, sizeof b, "%s", loadNames[i]);
        fitText(b, sizeof b, fBold, rw - 72 - tagReserve);
        text(ix + 50, ry + 5, b, fBold, on ? C_TEXT : RGB(203, 213, 225));
        if (loadOk[i]) {
            char m[80];
            saveModeLabel(m, sizeof m, &loadData[i]);
            snprintf(b, sizeof b, "%s  vs  %s  ·  %s", loadData[i].name[0], loadData[i].name[1], m);
            fitText(b, sizeof b, fSmall, rw - 76);
            text(ix + 50, ry + 31, b, fSmall, C_MUTED);
        } else {
            text(ix + 50, ry + 31, tr(S_GAME_LOAD_BAD), fSmall, RGB(248, 113, 113));
        }
    }
    if (loadCount > LOAD_VIS) {                        /* thanh cuon */
        int tx = lx + lw - 22, ty = ly + 14, th = lh - 28;
        roundBox(tx, ty, 8, th, 8, RGB(12, 18, 34), RGB(12, 18, 34), 0);
        int bh = th * LOAD_VIS / loadCount, by = ty + (th - bh) * loadOff / (loadCount - LOAD_VIS);
        roundBox(tx, by, 8, bh, 8, C_MUTED, C_MUTED, 0);
    }
    /* xem truoc */
    int px = 568, py = 116, pw = 592, ph = 488;
    roundBox(px, py, pw, ph, 22, C_PANEL, ok ? (isFin ? C_WIN : PART_COLOR[savePart(&loadData[loadSel])]) : C_LOSE, 2);
    if (ok) {
        const GameSave *g = &loadData[loadSel];
        int part = savePart(g);
        miniBoard(px + 20, py + 24, 300, part, g->rows, g->cols, g->cell);
        miniBoardWinLine(px + 20, py + 24, 300, g);
        int ix = px + 340, iw = pw - 356, y = py + 22;
        text(ix, y, storyPartName(part), fSmall, PART_COLOR[part]);
        if (g->arena < 0) snprintf(b, sizeof b, "%s", tr(S_GAME_LOAD_OLD_BOARD));
        else snprintf(b, sizeof b, "%s", storyText(arenaBoard(part)->name));
        fitText(b, sizeof b, fBold, iw);
        text(ix, y + 20, b, fBold, C_TEXT);
        char m[80];
        saveModeLabel(m, sizeof m, g);
        COLORREF mc = saveModeColor(g);
        int mw = textW(m, fSmall) + 22;
        if (mw > iw) mw = iw;
        roundBox(ix, y + 48, mw, 26, 26, mix(mc, C_PANEL, 0.75), mc, 1);
        fitText(m, sizeof m, fSmall, mw - 16);
        text(ix + 11, y + 52, m, fSmall, C_TEXT);
        /* ghi chu trang thai: CHUA XONG (danh tiep) / DA XONG (xem lai & tai video) */
        COLORREF sc = g->finished ? C_WIN : RGB(245, 158, 11);
        snprintf(b, sizeof b, "%s", tr(g->finished ? S_LOAD_NOTE_FINISHED : S_LOAD_NOTE_UNFINISHED));
        fitText(b, sizeof b, fSmall, iw - 18);
        int sw = textW(b, fSmall) + 20;
        roundBox(ix, y + 80, sw, 26, 13, mix(sc, C_PANEL, 0.76), sc, 1);
        text(ix + 10, y + 84, b, fSmall, C_TEXT);

        for (int k = 0; k < 2; k++) {                     /* 2 ben: quan + ten */
            int yy = y + 116 + k * 36;
            roundBox(ix, yy, 28, 28, 8, arenaColor(part), arenaColor(part), 0);
            drawPiece(arenaBoard(part)->style, k == 0 ? 1 : -1, ix + 14, yy + 14, 26, 0);
            snprintf(b, sizeof b, "%s", g->name[k]);
            HFONT nf = fitFont(b, fH2, fBold, iw - 40);
            fitText(b, sizeof b, nf, iw - 40);
            text(ix + 38, yy + (nf == fH2 ? -2 : 2), b, nf, PVP_COLOR[k]);
        }
        if (g->finished) {
            if (g->result == RES_DRAW) snprintf(b, sizeof b, tr(S_LOAD_RES_DRAW), g->moves);
            else {
                const char *wn = g->name[g->result == RES_X_WIN ? 0 : 1];
                snprintf(b, sizeof b, tr(g->timeout ? S_LOAD_RES_TIMEOUT : S_LOAD_RES_WIN), wn, g->moves);
            }
            fitText(b, sizeof b, fBold, iw);
            COLORREF rc = g->result == RES_DRAW ? C_DRAW : PVP_COLOR[g->result == RES_X_WIN ? 0 : 1];
            text(ix, y + 194, b, fBold, rc);
        } else {
            snprintf(b, sizeof b, tr(S_GAME_LOAD_MOVES), g->moves, g->name[g->turn == 1 ? 0 : 1]);
            fitText(b, sizeof b, fSmall, iw);
            text(ix, y + 196, b, fSmall, C_TEXT);
        }
        if (!g->storyChapter) {
            snprintf(b, sizeof b, tr(S_GAME_LOAD_SCORE), g->wins[0], g->wins[1], g->draws);
            text(ix, y + 222, b, fSmall, C_MUTED);
        }
        snprintf(b, sizeof b, tr(S_GAME_LOAD_CLOCK), g->limit / 60);
        text(ix, y + 248, b, fSmall, C_MUTED);
        for (int k = 0; k < 2; k++) {                     /* dong ho con lai */
            char c[16];
            clockText(c, sizeof c, g->left[k]);
            roundBox(ix + k * 112, y + 272, 104, 38, 12, C_PANEL2, PVP_COLOR[k], 1);
            text(ix + k * 112 + 10, y + 279, k == 0 ? "X" : "O", fBold, PVP_COLOR[k]);
            text(ix + k * 112 + 36, y + 279, c, fBold, C_TEXT);
        }
        /* duoi ban xem truoc: ten file + thoi gian da choi */
        snprintf(b, sizeof b, "%s", loadNames[loadSel]);
        fitText(b, sizeof b, fH2, pw - 270);
        text(px + 24, py + 346, b, fH2, C_GOLD);
        snprintf(b, sizeof b, tr(S_HUD_TOTAL_TIME), g->elapsed / 60, g->elapsed % 60);
        text(px + 24, py + 382, b, fSmall, C_MUTED);
        snprintf(b, sizeof b, "%d × %d", g->rows, g->cols);
        text(px + 24, py + 406, b, fSmall, C_DIM);
        int c0 = CH_YOU, c1 = CH_JIN, showP = 0;
        savePortraits(g, &c0, &c1, &showP);
        if (showP) {
            portraitCard(px + pw - 240, py + 372, 80, 96, c0, PM_NORMAL, PVP_COLOR[0]);
            portraitCard(px + pw - 108, py + 372, 80, 96, c1, PM_NORMAL, g->mode ? saveModeColor(g) : PVP_COLOR[1]);
        } else {                                          /* file PvP cu: quan X vs quan O */
            for (int k = 0; k < 2; k++) {
                roundBox(px + pw - 240 + k * 132, py + 372, 80, 96, 16, arenaColor(part), PVP_COLOR[k], 3);
                drawPiece(arenaBoard(part)->style, k ? -1 : 1, px + pw - 200 + k * 132, py + 420, 60, 0);
            }
        }
        textC(px + pw - 134, py + 408, "vs", fBold, C_MUTED);
    } else {
        textC(px + pw / 2, py + ph / 2 - 30, tr(S_GAME_LOAD_BAD), fH2, RGB(248, 113, 113));
        snprintf(b, sizeof b, "%s", loadNames[loadSel]);
        textC(px + pw / 2, py + ph / 2 + 10, b, fBody, C_MUTED);
    }
    if (isFin) {
        button(LW / 2 - 390, 624, 220, 56, tr(S_PVP_BACK), BTN_PVP_BACK, C_MUTED, 0, vidState == VID_IDLE);
        button(LW / 2 - 150, 624, 250, 56, tr(S_LOAD_BTN_REPLAY), BTN_REPLAY, C_WIN, 1, vidState == VID_IDLE);
        button(LW / 2 + 120, 624, 270, 56, tr(S_LOAD_BTN_VIDEO), BTN_EXPORT_VIDEO, C_GOLD, 1, vidState == VID_IDLE);
        hint(tr(S_LOAD_HINT_FINISHED));
    } else {
        button(LW / 2 - 270, 624, 250, 56, tr(S_PVP_BACK), BTN_PVP_BACK, C_MUTED, 0, vidState == VID_IDLE);
        button(LW / 2 + 20, 624, 250, 56, tr(S_GAME_LOAD_PLAY), BTN_LOAD_OK, C_GOLD, 1, ok && vidState == VID_IDLE);
        hint(tr(S_GAME_LOAD_HINT));
    }
    if (toast[0] && GetTickCount() - toastTick < 2400) {
        int tw2 = textW(toast, fBody) + 48;
        roundBox(LW / 2 - tw2 / 2, 558, tw2, 44, 44, RGB(30, 41, 59), C_GOLD, 2);
        textC(LW / 2, 568, toast, fBody, C_TEXT);
    }
    dimAmt = 0;
    if (vidState != VID_IDLE) drawVideoModal();
}

/* Tai van dang chon: neu da xong -> vao man Xem lai; neu chua xong -> dung lai ban co va danh tiep. */
static void loadStart(void) {
    GameSave g;
    if (!loadCount || !loadOk[loadSel] || loadBoardGame(loadNames[loadSel], &g) != SAVE_OK) {
        if (loadCount) loadOk[loadSel] = 0;
        soundPlay(SND_ERROR);
        return;
    }
    if (g.finished) {
        replayStart(&g, loadNames[loadSel]);
        return;
    }
    short mvR[SAVE_MAX_MOVES], mvC[SAVE_MAX_MOVES];
    long mvL[SAVE_MAX_MOVES][2];
    int nMv = saveExtractMoves(&g, mvR, mvC, mvL);
    enteredFromLoad = 1;
    if (g.storyChapter > 0 && g.storyChapter <= STORY_CHAPTERS) {
        storyLoad();
        pvp = 0;
        gameAi = 0;
        dlgChapter = g.storyChapter - 1;
        sel = dlgChapter;
        startMatch();
        bd.exactFive = g.exactFive;
    } else {
        pvp = 1;
        gameAi = g.mode;
        if (g.hasChars && g.chars[0] >= 0 && g.chars[0] < CH_COUNT && g.chars[1] >= 0 && g.chars[1] < CH_COUNT) {
            pvpChar[0] = g.chars[0];
            pvpChar[1] = g.chars[1];
        } else {
            pvpChar[0] = CH_YOU;
            pvpChar[1] = CH_JIN;
        }
        resetSession();
        for (int k = 0; k < 2; k++) {
            snprintf(session.name[k], NAME_LEN, "%s", g.name[k]);
            session.wins[k] = g.wins[k];
        }
        session.draws = g.draws;
        session.games = g.wins[0] + g.wins[1] + g.draws;
        setupBoardFromSave(&g, &gameSB, &pvpArena, sbVi, sizeof sbVi, sbEn, sizeof sbEn);
        pvpTimeSel = g.limit == TIME_5_MIN ? 0 : (g.limit == TIME_15_MIN ? 2 : 1);
        startMatch();
        bd.exactFive = g.exactFive;
    }
    for (int k = 0; k < nMv; k++) {
        int r = mvR[k], c = mvC[k];
        bd.cell[r][c] = (k % 2 == 0) ? 1 : -1;
        bd.histR[bd.moves] = (short)r;
        bd.histC[bd.moves] = (short)c;
        moveLeft[bd.moves][0] = mvL[k][0];
        moveLeft[bd.moves][1] = mvL[k][1];
        bd.moves++;
    }
    bd.turn = g.turn;
    leftMs[0] = g.left[0];
    leftMs[1] = g.left[1];
    curR = g.curR;
    curC = g.curC;
    baseElapsed = g.elapsed;
    baseName(loadedFile, sizeof loadedFile, loadNames[loadSel]);
    matchSaved = 1;
    char t[200];
    snprintf(t, sizeof t, tr(S_GAME_LOADED), loadNames[loadSel]);
    showToast(t);
    hoverBtn = BTN_NONE;
    setTitle(!pvp ? S_GUI_WINDOW_TITLE : (gameAi ? S_GAME_AI_WINDOW_TITLE : S_PVP_WINDOW_TITLE));
    soundPlay(SND_LOAD);
    if ((!pvp || gameAi) && bd.turn == -1) startAi();
}

static void loadKey(int vk) {
    if (!loadCount) { if (vk == VK_ESCAPE || vk == VK_RETURN) pvpBack(); return; }
    if (vk == VK_UP || vk == 'W') { loadSel--; soundPlay(SND_MENU); }
    else if (vk == VK_DOWN || vk == 'S') { loadSel++; soundPlay(SND_MENU); }
    else if (vk == VK_PRIOR) loadSel -= LOAD_VIS;
    else if (vk == VK_NEXT) loadSel += LOAD_VIS;
    else if (vk == VK_HOME) loadSel = 0;
    else if (vk == VK_END) loadSel = loadCount - 1;
    else if (vk == VK_RETURN || vk == VK_SPACE) { loadStart(); return; }
    else if (vk == 'V' && loadOk[loadSel] && loadData[loadSel].finished) {
        exportStart(&loadData[loadSel], loadNames[loadSel]);
        return;
    }
    else if (vk == VK_ESCAPE) { pvpBack(); return; }
    loadScroll();
}

/* ---------------- xem lai tran da ket thuc (SCR_REPLAY) & xuat video ---------------- */

static const int REP_SPEED_MS[4] = { 1400, 750, 380, 180 };
static const char *const REP_SPEED_TXT[4] = { "0.5x", "1x", "2x", "4x" };

/* Dung trang thai ban co + dong ho tai nuoc thu `step` (0..nMv) cho xem lai / dung khung video. */
static void buildReplayBoard(const GameSave *g, const short *mvR, const short *mvC, const long (*mvL)[2],
                             int nMv, int step) {
    if (step < 0) step = 0;
    if (step > nMv) step = nMv;
    boardInit(&bd, g->rows, g->cols);
    bd.exactFive = g->exactFive;
    for (int k = 0; k < step; k++) boardPlay(&bd, mvR[k], mvC[k]);
    if (step == 0) {
        leftMs[0] = leftMs[1] = (long)g->limit * 1000L;
    } else if (step == nMv) {
        leftMs[0] = g->left[0];
        leftMs[1] = g->left[1];
    } else {
        leftMs[0] = mvL[step - 1][0];
        leftMs[1] = mvL[step - 1][1];
    }
    matchOver = (step >= nMv) ? 1 : 0;
    matchResult = g->result;
    matchTimeout = g->timeout;
}

static void replaySeek(int step, int withSound) {
    int prev = repStep;
    if (step < 0) step = 0;
    if (step > repMoveCount) step = repMoveCount;
    repStep = step;
    buildReplayBoard(&repSave, repR, repC, repLeft, repMoveCount, repStep);
    if (repStep >= repMoveCount) {
        repPlaying = 0;
        if (prev < repMoveCount || overTick == 0) overTick = GetTickCount();
    }
    repLastTick = GetTickCount();
    if (!withSound) return;
    if (repStep == repMoveCount && prev < repMoveCount) {
        soundPlay(repSave.result == RES_DRAW ? SND_DRAW : SND_WIN);
    } else if (repStep > prev && repStep > 0) {
        soundPlay((repStep % 2 == 1) ? SND_PLACE_X : SND_PLACE_O);
    } else if (repStep != prev) {
        soundPlay(SND_MENU);
    }
}

static void replayStart(const GameSave *g, const char *fileName) {
    repSave = *g;
    snprintf(repFileName, sizeof repFileName, "%s", fileName ? fileName : "caro.caro");
    setupBoardFromSave(&repSave, &repSB, &repPart, repSbVi, sizeof repSbVi, repSbEn, sizeof repSbEn);
    repMoveCount = saveExtractMoves(&repSave, repR, repC, repLeft);
    repStep = 0;
    repPlaying = repMoveCount > 0 ? 1 : 0;
    overTick = GetTickCount();
    buildReplayBoard(&repSave, repR, repC, repLeft, repMoveCount, 0);
    repLastTick = GetTickCount();
    hoverBtn = BTN_NONE;
    toast[0] = '\0';
    screen = SCR_REPLAY;
    setTitle(S_REPLAY_WINDOW_TITLE);
    soundPlay(SND_START);
}

static void replayTick(void) {
    if (screen != SCR_REPLAY || !repPlaying || vidState != VID_IDLE) return;
    DWORD now = GetTickCount();
    int delay = repStep == 0 ? 550 : REP_SPEED_MS[repSpeed & 3];
    if ((int)(now - repLastTick) >= delay) {
        if (repStep < repMoveCount) replaySeek(repStep + 1, 1);
        else repPlaying = 0;
    }
}

/* Khung nguoi choi gon (dung cho ca man Xem lai va khung hinh xuat Video). */
static void replayPlayerCard(int y, int h, const GameSave *g, int idx, int active, int isEnd) {
    char b[NAME_LEN + 32];
    COLORREF cc = PVP_COLOR[idx];
    int c0 = CH_YOU, c1 = CH_JIN, showP = 0;
    savePortraits(g, &c0, &c1, &showP);
    int who = idx == 0 ? c0 : c1;
    int part = savePart(g);
    roundBox(816, y, 352, h, 20, C_PANEL, active ? cc : C_LINE, active ? 3 : 1);
    int pw = 86, ph = 104, py = y + (h - ph) / 2;
    if (showP) {
        portraitCard(836, py, pw, ph, who, active || isEnd ? PM_NORMAL : PM_DIM, active ? cc : C_LINE);
    } else {
        roundBox(836, py, pw, ph, 14, dimc(arenaColor(part)), active ? cc : C_LINE, 3);
        drawPiece(arenaBoard(part)->style, idx == 0 ? 1 : -1, 836 + pw / 2, py + ph / 2, 64, 0);
    }
    int tx = 944, mw = 208;
    snprintf(b, sizeof b, "%s", g->name[idx]);
    HFONT nf = fitFont(b, fH2, fBold, mw);
    fitText(b, sizeof b, nf, mw);
    text(tx, y + (nf == fH2 ? 14 : 18), b, nf, cc);
    int moves = 0;
    for (int k = 0; k < bd.moves; k++) if (bd.cell[bd.histR[k]][bd.histC[k]] == (idx == 0 ? 1 : -1)) moves++;
    snprintf(b, sizeof b, tr(S_GUI_MOVES), moves);
    text(tx, y + 48, b, fSmall, C_MUTED);
    if (showP) drawPiece(arenaBoard(part)->style, idx == 0 ? 1 : -1, tx + textW(b, fSmall) + 20, y + 58, 24, 0);
    clockText(b, sizeof b, leftMs[idx]);
    COLORREF tc = leftMs[idx] < 30000 ? C_LOSE : (active ? C_TEXT : C_MUTED);
    roundBox(tx - 4, y + h - 68, 196, 54, 14, active ? C_PANEL2 : RGB(12, 18, 34), active ? C_PANEL2 : RGB(12, 18, 34), 0);
    text(tx + 24, y + h - 63, b, fTitle, tc);
}

static void drawReplayBanner(int y, const GameSave *g, int step, int total, int pulse) {
    char b[200];
    if (step >= total) {
        COLORREF rc = g->result == RES_DRAW ? C_DRAW
                    : (g->mode ? (g->result == RES_X_WIN ? C_WIN : C_LOSE) : PVP_COLOR[g->result == RES_X_WIN ? 0 : 1]);
        roundBox(816, y, 352, 56, 18, pulse ? rc : mix(rc, C_PANEL, 0.3), rc, 0);
        if (g->result == RES_DRAW) snprintf(b, sizeof b, "%s", tr(S_STORY_RESULT_DRAW));
        else snprintf(b, sizeof b, tr(S_PVP_WINS), g->name[g->result == RES_X_WIN ? 0 : 1]);
        fitText(b, sizeof b, fH1, g->timeout ? 220 : 330);
        if (g->timeout) {
            text(830, y + 8, tr(S_GUI_TIMEOUT), fSmall, RGB(15, 23, 42));
            textC(1018, y + 10, b, fH1, RGB(15, 23, 42));
        } else {
            textC(992, y + 10, b, fH1, RGB(15, 23, 42));
        }
    } else if (step == 0) {
        roundBox(816, y, 352, 56, 18, C_PANEL2, C_LINE, 1);
        textC(992, y + 16, tr(S_REPLAY_START), fBold, C_GOLD);
    } else {
        int nextIdx = (step % 2 == 0) ? 0 : 1;
        roundBox(816, y, 352, 56, 18, C_PANEL2, C_PANEL2, 0);
        snprintf(b, sizeof b, tr(S_PVP_TURN), g->name[nextIdx]);
        fitText(b, sizeof b, fBold, 330);
        textC(992, y + 16, b, fBold, PVP_COLOR[nextIdx]);
    }
}

static void drawReplay(void) {
    char b[200];
    bgNoBanner = 1;
    backgroundDim(repPart, 0.55);
    bgNoBanner = 0;
    if (vidState != VID_IDLE) dimAmt = 0.65;
    drawBoardArea();

    /* Tieu de + nhan XEM LAI + che do */
    text(818, 10, storyPartName(repPart), fSmall, PART_COLOR[repPart]);
    const char *rb = tr(S_REPLAY_BADGE);
    int rw = textW(rb, fSmall) + 20;
    roundBox(1168 - rw, 8, rw, 24, 12, mix(RGB(56, 189, 248), C_PANEL, 0.72), RGB(56, 189, 248), 1);
    textC(1168 - rw / 2, 11, rb, fSmall, C_TEXT);
    char m[80];
    saveModeLabel(m, sizeof m, &repSave);
    snprintf(b, sizeof b, "%s  ·  %s", storyText(curBoard()->name), m);
    fitText(b, sizeof b, fBold, 350);
    text(818, 32, b, fBold, C_TEXT);

    int isEnd = repStep >= repMoveCount;
    int nextIdx = (repStep % 2 == 0) ? 0 : 1;
    int pulse = ((GetTickCount() - overTick) / 300) % 2 == 0;
    replayPlayerCard(64, 162, &repSave, 1, !isEnd && nextIdx == 1, isEnd);
    drawReplayBanner(234, &repSave, repStep, repMoveCount, pulse);
    replayPlayerCard(298, 162, &repSave, 0, !isEnd && nextIdx == 0, isEnd);

    /* Thanh tien trinh (bam de tua nhanh toi bat ky nuoc nao) */
    snprintf(b, sizeof b, tr(S_REPLAY_STEP), repStep, repMoveCount);
    text(818, 470, b, fBold, C_TEXT);
    snprintf(b, sizeof b, "%02d:%02d", repSave.elapsed / 60, repSave.elapsed % 60);
    text(1168 - textW(b, fSmall), 472, b, fSmall, C_MUTED);
    int bx = 816, by = 498, bw = 352, bh = 12;
    repBarRect.left = bx; repBarRect.top = by - 8; repBarRect.right = bx + bw; repBarRect.bottom = by + bh + 8;
    roundBox(bx, by, bw, bh, 6, RGB(15, 23, 42), C_LINE, 1);
    double frac = repMoveCount > 0 ? (double)repStep / (double)repMoveCount : 1.0;
    int fw = (int)(bw * frac + 0.5);
    if (fw > 0) roundBox(bx, by, fw < 10 ? 10 : fw, bh, 6, C_GOLD, C_GOLD, 0);
    disc(bx + fw, by + bh / 2, 8, C_TEXT);
    ring(bx + fw, by + bh / 2, 8, 2, C_GOLD);
    if (vidState == VID_IDLE) addHit(repBarRect.left, repBarRect.top, repBarRect.right - repBarRect.left, repBarRect.bottom - repBarRect.top, BTN_REP_BAR);

    /* Nut dieu khien phat lai */
    int en = vidState == VID_IDLE;
    button(816, 524, 54, 46, "|<", BTN_REP_FIRST, C_MUTED, 0, en && repStep > 0);
    button(877, 524, 54, 46, "<", BTN_REP_PREV, C_MUTED, 0, en && repStep > 0);
    const char *playLbl = tr(repPlaying ? S_REPLAY_PAUSE : (isEnd ? S_REPLAY_AGAIN : S_REPLAY_PLAY));
    button(938, 524, 108, 46, playLbl, BTN_REP_PLAY, repPlaying ? C_GOLD : C_WIN, 1, en && repMoveCount > 0);
    button(1053, 524, 54, 46, ">", BTN_REP_NEXT, C_MUTED, 0, en && repStep < repMoveCount);
    button(1114, 524, 54, 46, ">|", BTN_REP_LAST, C_MUTED, 0, en && repStep < repMoveCount);

    snprintf(b, sizeof b, tr(S_REPLAY_SPEED), REP_SPEED_TXT[repSpeed & 3]);
    button(816, 578, 128, 46, b, BTN_REP_SPEED, RGB(96, 165, 250), 0, en);
    button(954, 578, 214, 46, tr(S_LOAD_BTN_VIDEO), BTN_EXPORT_VIDEO, C_GOLD, 1, en);
    button(816, 632, 352, 44, tr(S_REPLAY_BACK), BTN_REP_BACK, C_MUTED, 0, en);
    textC(992, 686, tr(S_REPLAY_HINT), fSmall, C_MUTED);

    if (toast[0] && GetTickCount() - toastTick < 2400) {
        int tw2 = textW(toast, fBody) + 48;
        roundBox(408 - tw2 / 2, 650, tw2, 44, 44, RGB(30, 41, 59), C_GOLD, 2);
        textC(408, 660, toast, fBody, C_TEXT);
    }
    dimAmt = 0;
    if (vidState != VID_IDLE) drawVideoModal();
}

static void replayKey(int vk) {
    if (vk == VK_SPACE || vk == VK_RETURN) {
        if (repMoveCount <= 0) return;
        if (repStep >= repMoveCount) { repStep = 0; repPlaying = 1; replaySeek(0, 0); repPlaying = 1; }
        else { repPlaying = !repPlaying; repLastTick = GetTickCount(); }
        soundPlay(SND_MENU);
    } else if (vk == VK_LEFT || vk == 'A') { repPlaying = 0; replaySeek(repStep - 1, 1); }
    else if (vk == VK_RIGHT || vk == 'D') { repPlaying = 0; replaySeek(repStep + 1, 1); }
    else if (vk == VK_HOME) { repPlaying = 0; replaySeek(0, 1); }
    else if (vk == VK_END) { repPlaying = 0; replaySeek(repMoveCount, 1); }
    else if (vk == 'S') { repSpeed = (repSpeed + 1) & 3; soundPlay(SND_MENU); }
    else if (vk >= '1' && vk <= '4') { repSpeed = vk - '1'; soundPlay(SND_MENU); }
    else if (vk == 'V') { exportStart(&repSave, repFileName); }
    else if (vk == VK_ESCAPE) {
        repPlaying = 0;
        screen = SCR_LOAD;
        loadScan();
        setTitle(S_GAME_LOAD_WINDOW_TITLE);
        soundPlay(SND_MENU);
    }
}

/* ---------------- xuat video tran danh ---------------- */

static void exportFreeSurface(void) {
    if (vidDC) {
        if (vidOldBmp) SelectObject(vidDC, vidOldBmp);
        if (vidBmp) DeleteObject(vidBmp);
        DeleteDC(vidDC);
    }
    vidDC = NULL;
    vidBmp = NULL;
    vidOldBmp = NULL;
    vidPixels = NULL;
}

/* Ve 1 khung hinh video sach se (1200 x 720, khong co nut bam thua) vao vidDC. */
static void renderVideoFrame(int moveShown, int pulseOn) {
    HDC keepDC = dc;
    double keepScale = scale, keepDim = dimAmt;
    Board keepBd = bd;
    long keepLeft[2] = { leftMs[0], leftMs[1] };
    int keepOver = matchOver, keepRes = matchResult, keepTo = matchTimeout;
    int keepHR = hoverR, keepHC = hoverC, keepHBtn = hoverBtn, keepQuit = confirmQuit, keepSave = saveOpen;
    int keepHits = hitCount;

    dc = vidDC;
    scale = 1.0;
    dimAmt = 0;
    hoverR = hoverC = -1;
    hoverBtn = BTN_NONE;
    confirmQuit = saveOpen = 0;
    hitCount = 0;
    videoRendering = 1;
    vidPulseOn = pulseOn;

    buildReplayBoard(&vidSave, vidR, vidC, vidLeft, vidMoveCount, moveShown);

    bgNoBanner = 1;
    backgroundDim(vidPart, 0.55);
    bgNoBanner = 0;
    drawBoardArea();

    /* Khung thong tin ben phai (giong man thi dau + thanh tien trinh dep mat) */
    char b[200], m[80];
    text(818, 10, storyPartName(vidPart), fSmall, PART_COLOR[vidPart]);
    saveModeLabel(m, sizeof m, &vidSave);
    COLORREF mc = saveModeColor(&vidSave);
    int mw = textW(m, fSmall) + 20;
    roundBox(1168 - mw, 8, mw, 24, 12, mix(mc, C_PANEL, 0.75), mc, 1);
    textC(1168 - mw / 2, 11, m, fSmall, C_TEXT);
    snprintf(b, sizeof b, "%s", storyText(curBoard()->name));
    fitText(b, sizeof b, fBold, 350);
    text(818, 32, b, fBold, C_TEXT);

    int isEnd = moveShown >= vidMoveCount;
    int nextIdx = (moveShown % 2 == 0) ? 0 : 1;
    replayPlayerCard(68, 174, &vidSave, 1, !isEnd && nextIdx == 1, isEnd);
    drawReplayBanner(252, &vidSave, moveShown, vidMoveCount, pulseOn);
    replayPlayerCard(318, 174, &vidSave, 0, !isEnd && nextIdx == 0, isEnd);

    /* The tom tat + thanh tien trinh o goc duoi phai */
    roundBox(816, 512, 352, 174, 20, C_PANEL, C_LINE, 1);
    snprintf(b, sizeof b, tr(S_REPLAY_STEP), moveShown, vidMoveCount);
    text(838, 530, b, fH2, C_TEXT);
    snprintf(b, sizeof b, "%d × %d", vidSave.rows, vidSave.cols);
    text(1146 - textW(b, fSmall), 536, b, fSmall, C_DIM);
    int bx = 838, by = 572, bw = 308, bh = 12;
    roundBox(bx, by, bw, bh, 6, RGB(15, 23, 42), C_LINE, 1);
    double frac = vidMoveCount > 0 ? (double)moveShown / (double)vidMoveCount : 1.0;
    int fw = (int)(bw * frac + 0.5);
    if (fw > 0) roundBox(bx, by, fw < 10 ? 10 : fw, bh, 6, C_GOLD, C_GOLD, 0);
    snprintf(b, sizeof b, tr(S_HUD_TOTAL_TIME), vidSave.elapsed / 60, vidSave.elapsed % 60);
    text(838, 602, b, fSmall, C_MUTED);
    if (vidSave.result == RES_DRAW) snprintf(b, sizeof b, tr(S_LOAD_RES_DRAW), vidMoveCount);
    else {
        const char *wn = vidSave.name[vidSave.result == RES_X_WIN ? 0 : 1];
        snprintf(b, sizeof b, tr(vidSave.timeout ? S_LOAD_RES_TIMEOUT : S_LOAD_RES_WIN), wn, vidMoveCount);
    }
    fitText(b, sizeof b, fBold, 308);
    text(838, 630, b, fBold, isEnd ? C_GOLD : C_MUTED);
    text(838, 658, "CARO", fSmall, C_DIM);

    GdiFlush();
    videoRendering = 0;
    dc = keepDC;
    scale = keepScale;
    dimAmt = keepDim;
    bd = keepBd;
    leftMs[0] = keepLeft[0];
    leftMs[1] = keepLeft[1];
    matchOver = keepOver;
    matchResult = keepRes;
    matchTimeout = keepTo;
    hoverR = keepHR;
    hoverC = keepHC;
    hoverBtn = keepHBtn;
    confirmQuit = keepQuit;
    saveOpen = keepSave;
    hitCount = keepHits;
}

static void exportStart(const GameSave *g, const char *fileName) {
    if (!g || !g->finished || vidState != VID_IDLE) { soundPlay(SND_ERROR); return; }
    if (screen == SCR_REPLAY) repPlaying = 0;
    char base[64];
    baseName(base, sizeof base, fileName ? fileName : "caro-match");
    if (!videoChooseSavePath(hwnd, base, vidPath, sizeof vidPath)) return;

    vidSave = *g;
    setupBoardFromSave(&vidSave, &vidSB, &vidPart, vidSbVi, sizeof vidSbVi, vidSbEn, sizeof vidSbEn);
    vidMoveCount = saveExtractMoves(&vidSave, vidR, vidC, vidLeft);
    vidFpm = vidMoveCount <= 30 ? 8 : (vidMoveCount <= 60 ? 6 : 4);
    int introF = 10;                                       /* 1.0s ban trong */
    int midF = vidMoveCount > 1 ? (vidMoveCount - 1) * vidFpm : 0;
    int outroF = 30;                                       /* 3.0s hien ket qua + nhap nhay */
    int totalFrames = introF + midF + outroF;

    VideoSoundEvent ev[SAVE_MAX_MOVES + 4];
    int evN = 0;
    ev[evN].frame = 1; ev[evN++].snd = SND_START;
    for (int k = 1; k <= vidMoveCount; k++) {
        ev[evN].frame = introF + (k - 1) * vidFpm;
        ev[evN++].snd = (k % 2 == 1) ? SND_PLACE_X : SND_PLACE_O;
    }
    ev[evN].frame = vidMoveCount > 0 ? introF + (vidMoveCount - 1) * vidFpm + 1 : introF;
    ev[evN++].snd = vidSave.result == RES_DRAW ? SND_DRAW : SND_WIN;

    int vol = settings.soundOn ? (settings.volume > 0 ? settings.volume : 60) : 0;
    vidWriter = videoBegin(vidPath, LW, LH, totalFrames, ev, evN, vol);
    if (!vidWriter) {
        soundPlay(SND_ERROR);
        showToast(tr(S_VIDEO_FAILED));
        return;
    }

    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = LW;
    bi.bmiHeader.biHeight = -LH;                           /* top-down BGRA 32-bit */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    vidDC = CreateCompatibleDC(NULL);
    vidBmp = CreateDIBSection(vidDC, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!vidBmp || !bits) {
        exportFreeSurface();
        videoFinish(vidWriter, 0);
        vidWriter = NULL;
        soundPlay(SND_ERROR);
        showToast(tr(S_VIDEO_FAILED));
        return;
    }
    vidOldBmp = SelectObject(vidDC, vidBmp);
    vidPixels = (unsigned char *)bits;

    vidTotalSteps = 1 + (vidMoveCount > 0 ? vidMoveCount - 1 : 0) + 10;
    vidCurStep = 0;
    vidState = VID_EXPORTING;
    hoverBtn = BTN_NONE;
}

static void exportCancel(int silent) {
    if (vidState != VID_EXPORTING) return;
    if (vidWriter) { videoFinish(vidWriter, 0); vidWriter = NULL; }
    exportFreeSurface();
    vidState = VID_IDLE;
    hoverBtn = BTN_NONE;
    if (!silent) {
        soundPlay(SND_MENU);
        showToast(tr(S_VIDEO_CANCELED));
    }
}

static void exportTick(void) {
    if (vidState != VID_EXPORTING || !vidWriter) return;
    if (vidCurStep >= vidTotalSteps) {
        int ok = videoFinish(vidWriter, 1);
        vidWriter = NULL;
        exportFreeSurface();
        if (ok) {
            vidState = VID_DONE;
            hoverBtn = BTN_NONE;
            soundPlay(SND_SAVE);
        } else {
            vidState = VID_IDLE;
            soundPlay(SND_ERROR);
            showToast(tr(S_VIDEO_FAILED));
        }
        return;
    }
    DWORD t0 = GetTickCount();
    int midEnd = vidMoveCount > 0 ? vidMoveCount : 1;
    while (vidCurStep < vidTotalSteps) {
        int mv = 0, pulse = 0, rep = 1;
        if (vidCurStep == 0) {
            mv = 0; pulse = 0; rep = 10;
        } else if (vidCurStep < midEnd) {
            mv = vidCurStep; pulse = 0; rep = vidFpm;
        } else {
            int oi = vidCurStep - midEnd;
            mv = vidMoveCount; pulse = (oi % 2 == 0); rep = 3;
        }
        renderVideoFrame(mv, pulse);
        if (!videoWriteFrame(vidWriter, vidPixels, rep)) {
            videoFinish(vidWriter, 0);
            vidWriter = NULL;
            exportFreeSurface();
            vidState = VID_IDLE;
            soundPlay(SND_ERROR);
            showToast(tr(S_VIDEO_FAILED));
            return;
        }
        vidCurStep++;
        if (GetTickCount() - t0 >= 40) break;             /* tra quyen ve UI de cap nhat thanh tien trinh */
    }
}

static void drawVideoModal(void) {
    hitCount = 0;                                          /* khoa click nen phia sau */
    char b[MAX_PATH + 64];
    if (vidState == VID_EXPORTING) {
        int pw = 600, ph = 250, px = (LW - pw) / 2, py = 230;
        roundBox(px + 6, py + 10, pw, ph, 24, RGB(5, 8, 16), RGB(5, 8, 16), 0);
        roundBox(px, py, pw, ph, 24, C_PANEL, C_GOLD, 2);
        textC(LW / 2, py + 24, tr(S_VIDEO_EXPORTING), fH1, C_TEXT);
        int pct = vidTotalSteps > 0 ? (vidCurStep * 100 / vidTotalSteps) : 0;
        if (pct > 100) pct = 100;
        if (vidCurStep >= vidTotalSteps) snprintf(b, sizeof b, "%s", tr(S_VIDEO_ENCODING));
        else snprintf(b, sizeof b, tr(S_VIDEO_PROGRESS), vidCurStep, vidTotalSteps, pct);
        textC(LW / 2, py + 72, b, fBody, C_MUTED);
        int bx = px + 56, by = py + 112, bw = pw - 112, bh = 22;
        roundBox(bx, by, bw, bh, 11, RGB(15, 23, 42), C_LINE, 1);
        int fw = bw * pct / 100;
        if (fw > 0) roundBox(bx, by, fw < 18 ? 18 : fw, bh, 11, C_GOLD, C_GOLD, 0);
        snprintf(b, sizeof b, "%s", vidPath);
        fitText(b, sizeof b, fSmall, bw);
        textC(LW / 2, py + 144, b, fSmall, C_DIM);
        button(LW / 2 - 110, py + 180, 220, 48, tr(S_GAME_CANCEL), BTN_VID_CANCEL, C_MUTED, 0, 1);
    } else if (vidState == VID_DONE) {
        int pw = 660, ph = 266, px = (LW - pw) / 2, py = 222;
        roundBox(px + 6, py + 10, pw, ph, 24, RGB(5, 8, 16), RGB(5, 8, 16), 0);
        roundBox(px, py, pw, ph, 24, C_PANEL, C_WIN, 2);
        disc(LW / 2, py + 44, 22, mix(C_WIN, C_PANEL, 0.72));
        drawCheck(LW / 2 - 7, py + 36, C_WIN);
        textC(LW / 2, py + 76, tr(S_VIDEO_DONE_TITLE), fH1, C_WIN);
        roundBox(px + 42, py + 122, pw - 84, 44, 12, C_PANEL2, C_LINE, 1);
        snprintf(b, sizeof b, "%s", vidPath);
        fitText(b, sizeof b, fSmall, pw - 112);
        textC(LW / 2, py + 134, b, fSmall, C_TEXT);
        button(px + 42, py + 190, 200, 50, tr(S_VIDEO_OPEN), BTN_VID_OPEN, C_WIN, 1, 1);
        button(px + 258, py + 190, 194, 50, tr(S_VIDEO_FOLDER), BTN_VID_FOLDER, C_GOLD, 0, 1);
        button(px + 468, py + 190, 150, 50, tr(S_VIDEO_CLOSE), BTN_VID_CLOSE, C_MUTED, 0, 1);
    }
}

/* ---------------- man lich su dau ---------------- */
#define HIST_VIS 10
static int histOff, histAsk;

static void crown(int x, int y, COLORREF c) {     /* vuong mien nho canh ten nguoi thang */
    POINT p[7] = { { x, y + 11 }, { x, y + 2 }, { x + 4, y + 6 }, { x + 7, y }, { x + 10, y + 6 }, { x + 14, y + 2 }, { x + 14, y + 11 } };
    polyF(p, 7, c);
}

static void histClamp(void) {
    int maxOff = historyCount > HIST_VIS ? historyCount - HIST_VIS : 0;
    if (histOff > maxOff) histOff = maxOff;
    if (histOff < 0) histOff = 0;
}

static void statTile(int x, int y, int w, const char *label, int value, COLORREF c, int icon) {
    roundBox(x, y, w, 84, 18, C_PANEL, mix(c, C_PANEL, 0.5), 2);
    fill(x + 2, y + 18, 5, 48, c);
    char n[16];
    snprintf(n, sizeof n, "%d", value);
    text(x + 24, y + 8, n, fTitle, C_TEXT);
    text(x + 24, y + 56, label, fSmall, C_MUTED);
    int ix = x + w - 46, iy = y + 42;
    disc(ix, iy, 26, mix(c, C_PANEL, 0.8));
    if (icon == 0) { sword(ix, iy, -2.36, 44); sword(ix, iy, -0.79, 44); }
    else if (icon == 1) drawPiece(BOARD_STYLE_PAPER, 1, ix, iy, 40, 0);
    else if (icon == 2) drawPiece(BOARD_STYLE_PAPER, -1, ix, iy, 40, 0);
    else { ring(ix - 7, iy, 11, 3, c); ring(ix + 7, iy, 11, 3, c); }
}

static void drawHistory(void) {
    char b[200];
    backgroundDim(2, 0.62);
    if (histAsk) dimAmt = 0.6;
    textC(LW / 2, 18, tr(S_TITLE_HISTORY), fTitle, C_TEXT);
    textC(LW / 2, 70, tr(S_GAME_HIST_SUB), fBody, C_MUTED);
    int xw = 0, ow = 0, dr = 0;
    for (int i = 0; i < historyCount; i++) {
        if (history[i].result == RES_X_WIN) xw++;
        else if (history[i].result == RES_O_WIN) ow++;
        else dr++;
    }
    int tw = 250, tg = 26, tx0 = (LW - (4 * tw + 3 * tg)) / 2;
    statTile(tx0, 108, tw, tr(S_GAME_HIST_TOTAL), historyCount, C_GOLD, 0);
    statTile(tx0 + (tw + tg), 108, tw, tr(S_HIST_X_WIN), xw, PVP_COLOR[0], 1);
    statTile(tx0 + 2 * (tw + tg), 108, tw, tr(S_HIST_O_WIN), ow, PVP_COLOR[1], 2);
    statTile(tx0 + 3 * (tw + tg), 108, tw, tr(S_HIST_DRAW), dr, C_DRAW, 3);

    int x = tx0, y = 210, w = 4 * tw + 3 * tg, h = 404;
    roundBox(x, y, w, h, 22, C_PANEL, C_LINE, 1);
    /* cot: #, thoi diem, nguoi X, nguoi O, ket qua, so nuoc, thoi gian */
    const int CX[7] = { x + 22, x + 82, x + 262, x + 492, x + 722, x + 870, x + 960 };
    const StrId HD[6] = { S_HIST_COL_WHEN, S_HIST_COL_X, S_HIST_COL_O, S_HIST_COL_RESULT, S_HIST_COL_MOVES, S_HIST_COL_TIME };
    text(CX[0], y + 16, "#", fBold, C_MUTED);
    for (int k = 0; k < 6; k++) text(CX[k + 1], y + 16, tr(HD[k]), fBold, C_MUTED);
    line(x + 16, y + 48, x + w - 16, y + 48, 1, C_LINE);
    if (!historyCount) {
        sword(x + w / 2, y + 170, -2.36, 110);
        sword(x + w / 2, y + 170, -0.79, 110);
        textC(x + w / 2, y + 250, tr(S_GAME_HIST_EMPTY), fH2, C_TEXT);
        textC(x + w / 2, y + 290, tr(S_GAME_HIST_EMPTY_SUB), fBody, C_MUTED);
    }
    for (int r = 0; r < HIST_VIS && histOff + r < historyCount; r++) {
        int idx = historyCount - 1 - (histOff + r);      /* moi nhat o tren */
        const HistoryEntry *e = &history[idx];
        int ry = y + 56 + r * 34;
        if (r % 2 == 0) fill(x + 12, ry, w - 24 - (historyCount > HIST_VIS ? 16 : 0), 34, RGB(20, 29, 50));
        snprintf(b, sizeof b, "%d", idx + 1);
        text(CX[0], ry + 7, b, fNum, C_DIM);
        text(CX[1], ry + 7, e->when, fSmall, C_MUTED);
        for (int k = 0; k < 2; k++) {
            int won = e->result == (k == 0 ? RES_X_WIN : RES_O_WIN);
            int nx = CX[2 + k];
            if (won) { crown(nx, ry + 10, C_GOLD); nx += 22; }
            snprintf(b, sizeof b, "%s", e->name[k]);
            fitText(b, sizeof b, won ? fBold : fSmall, 200);
            text(nx, ry + (won ? 6 : 7), b, won ? fBold : fSmall, won ? PVP_COLOR[k] : RGB(203, 213, 225));
        }
        COLORREF rc = e->result == RES_X_WIN ? PVP_COLOR[0] : (e->result == RES_O_WIN ? PVP_COLOR[1] : C_DRAW);
        const char *rs = tr(e->result == RES_X_WIN ? S_HIST_X_WIN : (e->result == RES_O_WIN ? S_HIST_O_WIN : S_HIST_DRAW));
        int cw = textW(rs, fSmall) + 22;
        roundBox(CX[4], ry + 5, cw, 24, 24, rc, rc, 0);
        text(CX[4] + 11, ry + 8, rs, fSmall, RGB(15, 23, 42));
        snprintf(b, sizeof b, "%d", e->moves);
        text(CX[5], ry + 7, b, fSmall, C_TEXT);
        snprintf(b, sizeof b, "%02d:%02d", e->seconds / 60, e->seconds % 60);
        text(CX[6], ry + 7, b, fSmall, C_TEXT);
    }
    if (historyCount > HIST_VIS) {                    /* thanh cuon */
        int sx = x + w - 22, sy = y + 58, sh = h - 70;
        roundBox(sx, sy, 8, sh, 8, RGB(12, 18, 34), RGB(12, 18, 34), 0);
        int bh = sh * HIST_VIS / historyCount; if (bh < 24) bh = 24;
        int by = sy + (sh - bh) * histOff / (historyCount - HIST_VIS);
        roundBox(sx, by, 8, bh, 8, C_MUTED, C_MUTED, 0);
    }
    button(x, 630, 230, 52, tr(S_PVP_BACK), BTN_PVP_BACK, C_MUTED, 0, !histAsk);
    button(x + w - 260, 630, 260, 52, tr(S_GAME_HIST_CLEAR), BTN_HIST_CLEAR, C_LOSE, 0, historyCount > 0 && !histAsk);
    if (historyCount) {
        int last = histOff + HIST_VIS < historyCount ? histOff + HIST_VIS : historyCount;
        snprintf(b, sizeof b, tr(S_GAME_HIST_RANGE), histOff + 1, last, historyCount);
        textC(LW / 2, 646, b, fSmall, C_MUTED);
    }
    dimAmt = 0;
    if (toast[0] && GetTickCount() - toastTick < 2000) {
        int tw2 = textW(toast, fBody) + 48;
        roundBox(LW / 2 - tw2 / 2, 560, tw2, 44, 44, RGB(30, 41, 59), C_GOLD, 2);
        textC(LW / 2, 570, toast, fBody, C_TEXT);
    }
    if (histAsk) {
        roundBox(350, 250, 500, 210, 26, RGB(15, 23, 42), C_LOSE, 2);
        textC(600, 278, tr(S_GAME_HIST_CONFIRM), fH1, C_TEXT);
        textC(600, 322, tr(S_GAME_HIST_CONFIRM_SUB), fBody, C_MUTED);
        button(372, 380, 220, 52, tr(S_GAME_HIST_NO), BTN_HIST_NO, RGB(96, 165, 250), 1, 1);
        button(608, 380, 220, 52, tr(S_GAME_HIST_YES), BTN_HIST_YES, C_LOSE, 0, 1);
    }
    hint(tr(S_GAME_HIST_HINT));
}

static void histClear(void) {
    historyClear();
    histAsk = 0;
    histOff = 0;
    hoverBtn = BTN_NONE;
    soundPlay(SND_SAVE);
    showToast(tr(S_GAME_HIST_CLEARED));
}

static void histKey(int vk) {
    if (histAsk) {
        if (vk == 'Y') histClear();
        else if (vk == 'N' || vk == VK_ESCAPE || vk == VK_RETURN) { histAsk = 0; soundPlay(SND_MENU); }
        return;
    }
    if (vk == VK_UP || vk == 'W') histOff--;
    else if (vk == VK_DOWN || vk == 'S') histOff++;
    else if (vk == VK_PRIOR) histOff -= HIST_VIS;
    else if (vk == VK_NEXT) histOff += HIST_VIS;
    else if (vk == VK_HOME) histOff = 0;
    else if (vk == VK_END) histOff = historyCount;
    else if (vk == 'C' && historyCount > 0) { histAsk = 1; soundPlay(SND_MENU); }
    else if (vk == VK_ESCAPE || vk == VK_RETURN) pvpBack();
    histClamp();
}

/* ---------------- man cai dat ---------------- */
#define SET_ROWS 6
static int setSel, setEdit;                       /* setEdit: 0 = khong sua; 1 / 2 = dang sua ten nguoi 1 / 2 */

static void setStartEdit(int who) {
    setEdit = who + 1;
    setSel = 2 + who;
    int n = MultiByteToWideChar(CP_UTF8, 0, settings.name[who], -1, nameW, NAME_CHARS + 1);
    nameLen = n > 0 ? n - 1 : 0;
    hoverBtn = BTN_NONE;
    soundPlay(SND_MENU);
}

static void setEditDone(int keep) {
    if (!keep) {
        char u[NAME_LEN];
        pvpNameUtf8(u, sizeof u);
        int blank = 1;
        for (const char *q = u; *q; q++) if (*q != ' ') blank = 0;
        if (!blank) sanitizeName(settings.name[setEdit - 1], u);
    }
    setEdit = 0;
    nameLen = 0;
    soundPlay(SND_MENU);
}

static void setVolume(int v) {
    settings.volume = v < 0 ? 0 : (v > 100 ? 100 : v);
    soundConfigure(settings.soundOn, settings.volume);
    soundPlay(SND_PLACE_X);                          /* nghe thu muc am luong moi */
}

static void setLang(int lang) {
    if (settings.lang == lang) return;
    settingsSetLanguage(lang);
    setTitle(S_GAME_SET_WINDOW_TITLE);
    soundPlay(SND_MENU);
}

/* Doi gia tri dong r: dir = -1 / +1 (phim trai / phai), 0 (Enter / bam chuot). */
static void setAdjust(int r, int dir) {
    switch (r) {
        case 0:
            settings.soundOn = !settings.soundOn;
            soundConfigure(settings.soundOn, settings.volume);
            soundPlay(SND_PLACE_X);
            break;
        case 1:
            setVolume(dir ? settings.volume + 10 * dir : (settings.volume >= 100 ? 0 : settings.volume + 10));
            break;
        case 2: case 3:
            if (!dir) setStartEdit(r - 2);
            break;
        case 4:
            setLang(dir < 0 ? LANG_VI : dir > 0 ? LANG_EN : (settings.lang == LANG_VI ? LANG_EN : LANG_VI));
            break;
        case 5:
            toggleFullscreen();
            soundPlay(SND_MENU);
            break;
    }
}

static void setIcon(int r, int cx, int cy, COLORREF c) {
    disc(cx, cy, 24, mix(c, C_PANEL, 0.8));
    if (r == 0) {                                     /* loa */
        POINT p[6] = { { cx - 12, cy - 5 }, { cx - 5, cy - 5 }, { cx + 3, cy - 12 }, { cx + 3, cy + 12 }, { cx - 5, cy + 5 }, { cx - 12, cy + 5 } };
        polyF(p, 6, c);
        if (settings.soundOn) { line(cx + 8, cy - 6, cx + 11, cy, 2, c); line(cx + 11, cy, cx + 8, cy + 6, 2, c); }
        else { line(cx + 7, cy - 6, cx + 15, cy + 6, 2, C_LOSE); line(cx + 15, cy - 6, cx + 7, cy + 6, 2, C_LOSE); }
    } else if (r == 1) {                              /* cot am luong */
        for (int k = 0; k < 4; k++) fill(cx - 12 + k * 7, cy + 8 - k * 5 - 4, 5, 4 + k * 5, c);
    } else if (r == 2 || r == 3) {                    /* quan X / O */
        drawPiece(BOARD_STYLE_PAPER, r == 2 ? 1 : -1, cx, cy, 36, 0);
    } else if (r == 4) {                              /* qua dia cau */
        ring(cx, cy, 12, 2, c);
        line(cx - 12, cy, cx + 12, cy, 2, c);
        line(cx, cy - 12, cx, cy + 12, 2, c);
        ring(cx, cy, 6, 2, c);
    } else {                                          /* 4 goc khung */
        line(cx - 12, cy - 6, cx - 12, cy - 12, 3, c); line(cx - 12, cy - 12, cx - 6, cy - 12, 3, c);
        line(cx + 12, cy - 6, cx + 12, cy - 12, 3, c); line(cx + 12, cy - 12, cx + 6, cy - 12, 3, c);
        line(cx - 12, cy + 6, cx - 12, cy + 12, 3, c); line(cx - 12, cy + 12, cx - 6, cy + 12, 3, c);
        line(cx + 12, cy + 6, cx + 12, cy + 12, 3, c); line(cx + 12, cy + 12, cx + 6, cy + 12, 3, c);
    }
}

static void toggleSwitch(int x, int y, int on) {
    roundBox(x, y, 84, 40, 40, on ? C_WIN : RGB(51, 65, 85), on ? C_WIN : C_LINE, 1);
    disc(on ? x + 63 : x + 21, y + 20, 15, RGB(241, 245, 249));
    const char *s = tr(on ? S_ON : S_OFF);
    text(x - 16 - textW(s, fBold), y + 9, s, fBold, on ? C_WIN : C_MUTED);
}

static void drawSettingsGui(void) {
    static const StrId LBL[SET_ROWS] = { S_GAME_SET_SOUND, S_GAME_SET_VOLUME, S_GAME_SET_NAME1, S_GAME_SET_NAME2, S_GAME_SET_LANG, S_GAME_SET_FULL };
    static const StrId DSC[SET_ROWS] = { S_GAME_SET_SOUND_DESC, S_GAME_SET_VOLUME_DESC, S_GAME_SET_NAME_DESC, S_GAME_SET_NAME_DESC, S_GAME_SET_LANG_DESC, S_GAME_SET_FULL_DESC };
    static const COLORREF IC[SET_ROWS] = { RGB(74, 222, 128), RGB(45, 212, 191), RGB(96, 165, 250), RGB(251, 113, 133), RGB(192, 132, 252), RGB(250, 204, 21) };
    char b[200];
    backgroundDim(0, 0.62);
    textC(LW / 2, 18, tr(S_TITLE_SETTINGS), fTitle, C_TEXT);
    textC(LW / 2, 70, tr(S_GAME_SET_SUB), fBody, C_MUTED);
    int px = 190, py = 112, pw = 820, ph = SET_ROWS * 78 + 14;
    roundBox(px, py, pw, ph, 22, C_PANEL, C_LINE, 1);
    for (int r = 0; r < SET_ROWS; r++) {
        int ry = py + 8 + r * 78, on = r == setSel;
        roundBox(px + 10, ry, pw - 20, 72, 16, on ? C_PANEL2 : (hoverBtn == BTN_SET0 + r ? RGB(22, 32, 52) : C_PANEL), on ? IC[r] : C_PANEL, on ? 2 : 1);
        addHit(px + 10, ry, pw - 20, 72, BTN_SET0 + r);
        setIcon(r, px + 52, ry + 36, IC[r]);
        text(px + 92, ry + 12, tr(LBL[r]), fBold, on ? C_TEXT : RGB(203, 213, 225));
        text(px + 92, ry + 40, tr(DSC[r]), fSmall, C_MUTED);
        int cx = px + 450, cr = px + pw - 34;               /* vung dieu khien: tu cx den cr */
        if (r == 0 || r == 5) {
            toggleSwitch(cr - 84, ry + 16, r == 0 ? settings.soundOn : appFullscreen);
        } else if (r == 1) {                                /* 10 vach am luong (bam de chon) */
            int lv = settings.volume / 10;
            for (int k = 0; k < 10; k++) {
                int bx = cx + 10 + k * 26, bh = 14 + k * 3;
                COLORREF c = k < lv ? (settings.soundOn ? mix(RGB(45, 212, 191), C_GOLD, k / 10.0) : C_MUTED) : C_LINE;
                roundBox(bx, ry + 54 - bh, 20, bh, 6, c, c, 0);
                addHit(bx - 3, ry + 10, 26, 54, BTN_VOL0 + k + 1);
            }
            addHit(cx - 22, ry + 10, 30, 54, BTN_VOL0);     /* sat ben trai: 0% */
            snprintf(b, sizeof b, "%d%%", settings.volume);
            text(cr - textW(b, fH2), ry + 20, b, fH2, settings.soundOn ? C_TEXT : C_MUTED);
        } else if (r == 2 || r == 3) {                      /* o ten (bam / Enter: sua) */
            int who = r - 2, ed = setEdit == who + 1;
            int fx = cx, fw = cr - cx, fy = ry + 12;
            roundBox(fx, fy, fw, 48, 12, ed ? RGB(12, 18, 34) : C_PANEL2, ed ? ((GetTickCount() / 500) % 2 ? PVP_COLOR[who] : C_LINE) : C_LINE, 2);
            if (ed) {
                char u[NAME_LEN];
                pvpNameUtf8(u, sizeof u);
                text(fx + 16, fy + 10, u, fH2, C_TEXT);
                if ((GetTickCount() / 500) % 2 == 0) fill(fx + 18 + textW(u, fH2), fy + 10, 3, 28, C_TEXT);
            } else {
                snprintf(b, sizeof b, "%s", settings.name[who]);
                fitText(b, sizeof b, fH2, fw - 100);
                text(fx + 16, fy + 10, b, fH2, PVP_COLOR[who]);
                const char *e = tr(S_GAME_SET_EDIT);
                int ew = textW(e, fSmall) + 20;
                roundBox(fx + fw - ew - 10, fy + 11, ew, 26, 26, C_PANEL, C_MUTED, 1);
                text(fx + fw - ew, fy + 14, e, fSmall, C_MUTED);
            }
        } else if (r == 4) {                                /* Tieng Viet | English */
            int sw = 150;
            for (int k = 0; k < 2; k++) {
                int sx = cr - 2 * sw - 8 + k * (sw + 8), sel_ = settings.lang == (k ? LANG_EN : LANG_VI);
                int hov = hoverBtn == (k ? BTN_LANG_EN : BTN_LANG_VI);
                roundBox(sx, ry + 14, sw, 44, 14, sel_ ? IC[4] : (hov ? C_PANEL2 : RGB(12, 18, 34)), sel_ ? IC[4] : C_LINE, 1);
                textC(sx + sw / 2, ry + 24, trIn(k ? LANG_EN : LANG_VI, S_LANG_NAME), fBold, sel_ ? RGB(15, 23, 42) : C_MUTED);
                addHit(sx, ry + 14, sw, 44, k ? BTN_LANG_EN : BTN_LANG_VI);
            }
        }
    }
    button(LW / 2 - 270, 626, 250, 56, tr(S_GAME_SET_TEST), BTN_SET_TEST, RGB(45, 212, 191), 0, !setEdit);
    button(LW / 2 + 20, 626, 250, 56, tr(S_GAME_SET_DONE), BTN_SET_DONE, C_GOLD, 1, !setEdit);
    hint(tr(setEdit ? S_GAME_SET_EDIT_HINT : S_GAME_SET_HINT));
}

static void setDone(void) {
    settingsSave();
    soundPlay(SND_MENU);
    running = 0;
}

static void setKey(int vk) {
    if (vk == VK_UP || vk == 'W') { setSel = (setSel + SET_ROWS - 1) % SET_ROWS; soundPlay(SND_MENU); }
    else if (vk == VK_DOWN || vk == 'S') { setSel = (setSel + 1) % SET_ROWS; soundPlay(SND_MENU); }
    else if (vk == VK_LEFT || vk == 'A') setAdjust(setSel, -1);
    else if (vk == VK_RIGHT || vk == 'D') setAdjust(setSel, 1);
    else if (vk == VK_RETURN || vk == VK_SPACE) setAdjust(setSel, 0);
    else if (vk == 'T') soundPlay(SND_WIN);
    else if (vk == VK_ESCAPE) setDone();
}

/* ---------------- chon (che do / do kho / thoi gian / san dau) ---------------- */

/* Chon tuy chon k: o man che do / do kho, bam 1 lan la vao ngay; man khac bam lai = sang buoc tiep. */
static int *pickVar(int *n) {
    if (screen == SCR_MODE) { *n = 2; return &modeSel; }
    if (screen == SCR_AI_LEVEL) { *n = 3; return &aiLevelSel; }
    if (screen == SCR_PVP_CHAR) { *n = CH_COUNT; return &pvpChar[pvpCharStep]; }
    if (screen == SCR_PVP_TIME) { *n = 3; return &pvpTimeSel; }
    *n = 4;
    return &pvpArena;
}

static void pvpOk(void) {
    hoverBtn = BTN_NONE;
    if (screen == SCR_MODE) modeChosen();
    else if (screen == SCR_AI_LEVEL) aiLevelChosen();
    else if (screen == SCR_PVP_NAME) pvpNameConfirm();
    else if (screen == SCR_PVP_CHAR) {
        soundPlay(SND_MENU);
        if (pvpCharStep == 0) pvpCharStep = 1;
        else screen = SCR_PVP_TIME;
    }
    else if (screen == SCR_PVP_TIME) { screen = SCR_PVP_ARENA; soundPlay(SND_MENU); }
    else if (screen == SCR_PVP_ARENA) beginFreeMatch();
}

static void pvpOption(int k) {
    int n, *v = pickVar(&n);
    if (k < 0 || k >= n) return;
    if (screen == SCR_MODE || screen == SCR_AI_LEVEL) { *v = k; pvpOk(); return; }
    if (*v == k) pvpOk();
    else { *v = k; soundPlay(SND_MENU); }
}

static void pvpPickKey(int vk) {
    int n, *v = pickVar(&n);
    if (screen == SCR_PVP_CHAR) {
        if (vk == VK_LEFT || vk == 'A') { *v = (*v + n - 1) % n; soundPlay(SND_MENU); }
        else if (vk == VK_RIGHT || vk == 'D') { *v = (*v + 1) % n; soundPlay(SND_MENU); }
        else if (vk == VK_UP || vk == 'W') {
            /* hang cuoi (18..21) can giua duoi cot 1..4 -> di len thang dung theo cot hien thi */
            if (*v >= 18) *v = *v - 5;
            else if (*v >= 6) *v = *v - 6;
            else *v = (*v >= 1 && *v <= 4) ? 17 + *v : *v + 12;
            soundPlay(SND_MENU);
        } else if (vk == VK_DOWN || vk == 'S') {
            if (*v < 12) *v = *v + 6;
            else if (*v >= 18) *v = *v - 17;
            else *v = (*v >= 13 && *v <= 16) ? *v + 5 : *v - 12;
            soundPlay(SND_MENU);
        } else if (vk == VK_RETURN || vk == VK_SPACE) pvpOk();
        else if (vk == VK_ESCAPE) pvpBack();
        return;
    }
    if (vk == VK_LEFT || vk == 'A' || vk == VK_UP || vk == 'W') { *v = (*v + n - 1) % n; soundPlay(SND_MENU); }
    else if (vk == VK_RIGHT || vk == 'D' || vk == VK_DOWN || vk == 'S') { *v = (*v + 1) % n; soundPlay(SND_MENU); }
    else if (vk == VK_RETURN || vk == VK_SPACE) pvpOk();
    else if (vk == VK_ESCAPE) pvpBack();
}

/* Lan chuot: cuon danh sach (lich su / tai van). */
static void onWheel(int steps) {
    if (vidState != VID_IDLE) return;
    if (screen == SCR_HISTORY && !histAsk) { histOff += steps; histClamp(); }
    else if (screen == SCR_LOAD && loadCount) {
        loadOff += steps;
        int maxOff = loadCount > LOAD_VIS ? loadCount - LOAD_VIS : 0;
        if (loadOff > maxOff) loadOff = maxOff;
        if (loadOff < 0) loadOff = 0;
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
    waitAi();
    aiBusy = 0;
    confirmQuit = 0;
    saveOpen = saveAsk = saveQuit = 0;
    if (enteredFromLoad) {
        enteredFromLoad = 0;
        pvp = 1;
        gameAi = AI_NONE;
        screen = SCR_LOAD;
        loadScan();
        setTitle(S_GAME_LOAD_WINDOW_TITLE);
        return;
    }
    if (pvp) { running = 0; return; }             /* van tu do: bo tran -> ve sanh cho */
    screen = SCR_SELECT;
    sel = dlgChapter;
}

static void prologueNext(void);
static void nameConfirm(void);

static void doAction(int id) {
    if (screen == SCR_SETTINGS && setEdit && id != BTN_SET0 + 1 + setEdit) setEditDone(0);   /* bam ra ngoai: luu ten dang sua */
    if (id >= BTN_VOL0) { setVolume((id - BTN_VOL0) * 10); return; }
    if (id >= BTN_SET0) {
        int r = id - BTN_SET0;
        if (setEdit) return;                          /* dang sua chinh dong nay */
        if (r == setSel || r == 0 || r == 5 || r == 2 || r == 3) { setSel = r; if (r != 1 && r != 4) setAdjust(r, 0); }
        else { setSel = r; soundPlay(SND_MENU); }
        return;
    }
    if (id >= BTN_FILE0) {
        int i = id - BTN_FILE0;
        if (screen == SCR_LOAD) {
            if (i == loadSel) loadStart();
            else { loadSel = i; soundPlay(SND_MENU); }
        } else if (saveOpen && i < saveNameCount) {   /* hop luu van: chon file cu de ghi de */
            baseName(fileBuf, sizeof fileBuf, saveNames[i]);
            saveAsk = 0;
            soundPlay(SND_MENU);
        }
        return;
    }
    if (id >= BTN_PVP_OPT0) { pvpOption(id - BTN_PVP_OPT0); return; }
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
        case BTN_START: loadedFile[0] = '\0'; startMatch(); break;
        case BTN_BACK: screen = SCR_SELECT; sel = dlgWon && dlgMode == DLG_OUTRO && dlgChapter + 1 < STORY_CHAPTERS ? dlgChapter + 1 : dlgChapter; soundPlay(SND_MENU); break;
        case BTN_NEXT: startDialog(dlgChapter + 1, DLG_INTRO); break;
        case BTN_REMATCH: loadedFile[0] = '\0'; startMatch(); break;
        case BTN_SKIP: dlgSkip(); break;
        case BTN_CONTINUE: goOutro(); break;
        case BTN_UNDO: guiUndo(); break;
        case BTN_GIVEUP: if (!matchOver) { confirmQuit = 1; soundPlay(SND_MENU); } break;
        case BTN_QUIT_YES: giveUp(); break;
        case BTN_QUIT_NO: confirmQuit = 0; lastTick = GetTickCount(); break;
        case BTN_NAME_OK: nameConfirm(); break;
        case BTN_PRO_NEXT: prologueNext(); break;
        case BTN_PRO_SKIP: screen = SCR_SELECT; hoverBtn = BTN_NONE; soundPlay(SND_MENU); break;
        case BTN_PVP_OK: pvpOk(); break;
        case BTN_PVP_BACK: pvpBack(); break;
        case BTN_PVP_REMATCH: loadedFile[0] = '\0'; hoverBtn = BTN_NONE; startMatch(); break;
        case BTN_PVP_LOBBY: running = 0; break;
        case BTN_SAVE: openSave(0); break;
        case BTN_SAVE_QUIT: openSave(1); break;
        case BTN_SAVE_OK: doSave(0); break;
        case BTN_SAVE_YES: doSave(1); break;
        case BTN_SAVE_NO: saveAsk = 0; soundPlay(SND_MENU); break;
        case BTN_SAVE_CANCEL: closeSave(); break;
        case BTN_LOAD_OK: loadStart(); break;
        case BTN_REPLAY: loadStart(); break;
        case BTN_EXPORT_VIDEO:
            if (screen == SCR_REPLAY) exportStart(&repSave, repFileName);
            else if (screen == SCR_LOAD && loadCount > 0 && loadOk[loadSel] && loadData[loadSel].finished)
                exportStart(&loadData[loadSel], loadNames[loadSel]);
            break;
        case BTN_REP_FIRST: repPlaying = 0; replaySeek(0, 1); break;
        case BTN_REP_PREV:  repPlaying = 0; replaySeek(repStep - 1, 1); break;
        case BTN_REP_NEXT:  repPlaying = 0; replaySeek(repStep + 1, 1); break;
        case BTN_REP_LAST:  repPlaying = 0; replaySeek(repMoveCount, 1); break;
        case BTN_REP_PLAY:
            if (repMoveCount > 0) {
                if (repStep >= repMoveCount) { replaySeek(0, 0); repPlaying = 1; }
                else { repPlaying = !repPlaying; repLastTick = GetTickCount(); }
                soundPlay(SND_MENU);
            }
            break;
        case BTN_REP_SPEED: repSpeed = (repSpeed + 1) & 3; soundPlay(SND_MENU); break;
        case BTN_REP_BACK:
            repPlaying = 0;
            screen = SCR_LOAD;
            loadScan();
            setTitle(S_GAME_LOAD_WINDOW_TITLE);
            soundPlay(SND_MENU);
            break;
        case BTN_REP_BAR:
            if (repMoveCount > 0 && repBarRect.right > repBarRect.left) {
                int s = (int)(((double)(mouseX - repBarRect.left) / (double)(repBarRect.right - repBarRect.left)) * repMoveCount + 0.5);
                repPlaying = 0;
                replaySeek(s, 0);
                soundPlay(SND_MENU);
            }
            break;
        case BTN_VID_CANCEL: exportCancel(0); break;
        case BTN_VID_OPEN:   videoOpenFile(vidPath); break;
        case BTN_VID_FOLDER: videoRevealInFolder(vidPath); break;
        case BTN_VID_CLOSE:  vidState = VID_IDLE; hoverBtn = BTN_NONE; soundPlay(SND_MENU); break;
        case BTN_HIST_CLEAR: histAsk = 1; hoverBtn = BTN_NONE; soundPlay(SND_MENU); break;
        case BTN_HIST_YES: histClear(); break;
        case BTN_HIST_NO: histAsk = 0; hoverBtn = BTN_NONE; soundPlay(SND_MENU); break;
        case BTN_SET_DONE: setDone(); break;
        case BTN_SET_TEST: soundPlay(SND_WIN); break;
        case BTN_LANG_VI: setSel = 4; setLang(LANG_VI); break;
        case BTN_LANG_EN: setSel = 4; setLang(LANG_EN); break;
    }
}

static void onKey(int vk) {
    if (vidState == VID_EXPORTING) {
        if (vk == VK_ESCAPE) exportCancel(0);
        return;
    }
    if (vidState == VID_DONE) {
        if (vk == VK_ESCAPE || vk == VK_RETURN) { vidState = VID_IDLE; hoverBtn = BTN_NONE; soundPlay(SND_MENU); }
        else if (vk == 'O') videoOpenFile(vidPath);
        return;
    }
    if (screen == SCR_MODE || screen == SCR_AI_LEVEL || screen == SCR_PVP_CHAR || screen == SCR_PVP_TIME || screen == SCR_PVP_ARENA) { pvpPickKey(vk); return; }
    if (screen == SCR_LOAD) { loadKey(vk); return; }
    if (screen == SCR_REPLAY) { replayKey(vk); return; }
    if (screen == SCR_HISTORY) { histKey(vk); return; }
    if (screen == SCR_SETTINGS) { setKey(vk); return; }
    if (screen == SCR_MATCH && pvp && matchOver && !confirmQuit) {   /* het tran: L luu, Enter dau lai, Esc ve sanh cho */
        if (GetTickCount() - overTick <= 700) return;
        if (vk == 'L') { openSave(0); swallowChar = saveOpen; }
        else if (vk == VK_RETURN || vk == VK_SPACE) doAction(BTN_PVP_REMATCH);
        else if (vk == VK_ESCAPE) doAction(BTN_PVP_LOBBY);
        return;
    }
    if (screen == SCR_PROLOGUE) {
        if (vk == VK_RETURN || vk == VK_SPACE || vk == VK_RIGHT) prologueNext();
        else if (vk == VK_ESCAPE) doAction(BTN_PRO_SKIP);
        return;
    }
    if (screen == SCR_SELECT) {
        if (vk == VK_UP || vk == 'W') { sel = (sel + STORY_CHAPTERS - 1) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (vk == VK_DOWN || vk == 'S') { sel = (sel + 1) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (vk == VK_LEFT || vk == 'A') { sel = (sel / 5 * 5 + STORY_CHAPTERS - 5) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (vk == VK_RIGHT || vk == 'D') { sel = (sel / 5 * 5 + 5) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (vk == VK_RETURN) doAction(BTN_PLAY);
        else if (vk == VK_ESCAPE) running = 0;          /* ve sanh cho (cung cua so) */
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
            if (GetTickCount() - overTick <= 700) return;
            if (vk == 'L') { openSave(0); swallowChar = saveOpen; }
            else if (vk == VK_RETURN || vk == VK_SPACE) goOutro();
            return;
        }
        hoverR = -1;
        if (vk == VK_UP || vk == 'W') { if (curR > 0) curR--; }
        else if (vk == VK_DOWN || vk == 'S') { if (curR < bd.rows - 1) curR++; }
        else if (vk == VK_LEFT || vk == 'A') { if (curC > 0) curC--; }
        else if (vk == VK_RIGHT || vk == 'D') { if (curC < bd.cols - 1) curC++; }
        else if (vk == VK_RETURN || vk == VK_SPACE) playerMove(curR, curC);
        else if (vk == 'U') guiUndo();
        else if (vk == 'L') { openSave(0); swallowChar = saveOpen; }   /* chu 'l' di kem khong vao ten file */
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
    if (screen == SCR_MATCH && hoverBtn == BTN_NONE && !matchOver && !confirmQuit && !saveOpen) {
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
    if (vidState != VID_IDLE || saveOpen || confirmQuit) return;
    if (screen == SCR_PROLOGUE) { prologueNext(); return; }
    if (screen == SCR_DIALOG && !dlgDone) dlgAdvance();
    else if (screen == SCR_MATCH) {
        if (matchOver) { if (!pvp && GetTickCount() - overTick > 700) goOutro(); }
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

static void toggleFullscreen(void) {
    guiLobbyToggleFullscreen();                      /* cua so dung chung voi sanh cho */
    storyLayout(hwnd);
    InvalidateRect(hwnd, NULL, FALSE);
}

/* ---------------- man dat ten nhan vat chinh ---------------- */
static void startPrologue(void) {
    screen = SCR_PROLOGUE;
    proIdx = 0;
    proStart = GetTickCount();
    hoverBtn = BTN_NONE;
}

/* Bat buoc nhap ten nhan vat chinh truoc khi vao cot truyen; Esc / Quay lai ve sanh cho. */
static void nameConfirm(void) {
    char buf[NAME_LEN];
    nameW[nameLen] = 0;
    if (!WideCharToMultiByte(CP_UTF8, 0, nameW, -1, buf, sizeof buf, NULL, NULL)) buf[0] = 0;
    int blank = 1;
    for (const char *q = buf; *q; q++) if (*q != ' ') blank = 0;
    if (blank) { nameWarnTick = GetTickCount(); soundPlay(SND_ERROR); return; }
    nameWarnTick = 0;
    storySetPlayerName(buf);
    storySave();
    soundPlay(SND_MENU);
    startPrologue();                                 /* dat ten xong -> phan mo dau */
}

static void nameChar(WCHAR c) {
    if (c == 8) { if (nameLen > 0) nameLen--; nameWarnTick = 0; return; }
    int ok = c >= 32 && c != 127 && c != '|' && !(c >= 0x80 && c < 0xA0) && !(c >= 0x300 && c <= 0x36F)
             && !(c >= 0xD800 && c <= 0xDFFF);
    if (ok && nameLen < NAME_CHARS) { nameW[nameLen++] = c; nameWarnTick = 0; }
}

static void drawName(void) {
    int warnOn = nameWarnTick && GetTickCount() - nameWarnTick < 2500;
    backgroundDim(0, 0.55);
    int pw = 720, ph = 330, px = (LW - pw) / 2, py = 170;
    roundBox(px, py, pw, ph, 22, C_PANEL, warnOn ? C_LOSE : PART_COLOR[0], 2);
    textC(LW / 2, py + 28, tr(S_GUI_NAME_TITLE), fH1, C_TEXT);
    char b[300];
    snprintf(b, sizeof b, "%s", tr(S_GUI_NAME_HELP));
    textC(LW / 2, py + 82, b, fSmall, C_MUTED);
    if (warnOn)                                                                /* Enter khi chua go ten */
        textC(LW / 2, py + 200, tr(S_GUI_NAME_EMPTY), fBold, RGB(248, 113, 113));
    int fx = px + 70, fy = py + 128, fw = pw - 140, fh = 64;
    COLORREF fbd = warnOn ? C_LOSE : ((GetTickCount() / 500) % 2 ? PART_COLOR[0] : C_LINE);
    roundBox(fx, fy, fw, fh, 14, C_PANEL2, fbd, 2);
    char u[NAME_LEN];
    nameW[nameLen] = 0;
    if (!WideCharToMultiByte(CP_UTF8, 0, nameW, -1, u, sizeof u, NULL, NULL)) u[0] = 0;
    if (nameLen) text(fx + 22, fy + 16, u, fH2, C_TEXT);                  /* khong goi y ten */
    if ((GetTickCount() / 500) % 2 == 0) {                                 /* con tro nhap nhay */
        int cx = fx + 22 + (nameLen ? textW(u, fH2) + 3 : 0);
        fill(cx, fy + 16, 3, 32, C_TEXT);
    }
    button(px + 60, py + 238, 250, 56, tr(S_PVP_BACK), BTN_PVP_BACK, C_MUTED, 0, 1);
    button(px + pw - 310, py + 238, 250, 56, tr(S_GUI_NAME_OK), BTN_NAME_OK, PART_COLOR[0], 1, 1);
    hint(tr(S_GUI_HINT_NAME));
}

/* ---------------- man mo dau: 5 tranh minh hoa + loi dan truyen ---------------- */
static int proShownChars(void) { return (int)((GetTickCount() - proStart) / 28); }

static const WCHAR *proText(WCHAR *buf, int cap) {
    char b[800];
    if (proIdx == 3) snprintf(b, sizeof b, storyPrologue(3), storyPlayerName());
    else snprintf(b, sizeof b, "%s", storyPrologue(proIdx));
    if (!MultiByteToWideChar(CP_UTF8, 0, b, -1, buf, cap)) buf[0] = 0;
    return buf;
}

static void prologueNext(void) {
    WCHAR w[800];
    int len = (int)wcslen(proText(w, 800));
    if (proShownChars() < len) { proStart = GetTickCount() - 1000000; return; }   /* hien het chu truoc */
    soundPlay(SND_MENU);
    if (++proIdx >= PRO_SLIDES) { screen = SCR_SELECT; hoverBtn = BTN_NONE; proIdx = 0; return; }
    proStart = GetTickCount();
}

/* Bong rong bay (mo phong) tam (cx, cy), co s, dau sang phai; carry = cap cong chua o chan. */
static void dragonSilhouette(int cx, int cy, double s, COLORREF c, int carry, double flap) {
    #define DP(x, y) { (LONG)(cx + (x) * s), (LONG)(cy + (y) * s) }
    POINT wingB[] = { DP(-10, -8), DP(-40, -70 - 20 * flap), DP(-90, -96 - 30 * flap), DP(-70, -50 - 10 * flap), DP(-110, -40), DP(-60, -14), DP(-30, 4) };
    polyF(wingB, 7, mix(c, RGB(40, 0, 0), 0.3));
    POINT body[] = { DP(-70, 0), DP(-30, -14), DP(20, -16), DP(56, -10), DP(60, 6), DP(20, 16), DP(-30, 14) };
    polyF(body, 7, c);
    POINT tail[] = { DP(-70, 0), DP(-120, 10), DP(-170, 36), DP(-196, 30), DP(-178, 46), DP(-150, 30), DP(-110, 18), DP(-60, 12) };
    polyF(tail, 8, c);
    POINT neck[] = { DP(50, -10), DP(84, -40), DP(110, -50), DP(134, -44), DP(140, -34), DP(116, -30), DP(96, -22), DP(66, 4) };
    polyF(neck, 8, c);
    POINT horn[] = { DP(112, -50), DP(100, -70), DP(120, -52) };
    polyF(horn, 3, c);
    POINT wingF[] = { DP(0, -10), DP(-10, -80 - 30 * flap), DP(-50, -120 - 40 * flap), DP(-40, -70 - 14 * flap), DP(-80, -60), DP(-30, -20) };
    polyF(wingF, 6, c);
    POINT hind[] = { DP(-52, 4), DP(-34, 6), DP(-30, 26), DP(-40, 44), DP(-28, 56), DP(-48, 56), DP(-56, 40), DP(-60, 18) };
    polyF(hind, 8, c);                                            /* chan sau: dui - ong - ban chan */
    for (int k = 0; k < 3; k++) {
        POINT cl[3] = { DP(-50 + k * 8, 54), DP(-46 + k * 8, 54), DP(-50 + k * 8 - 3, 62) };
        polyF(cl, 3, c);                                          /* mong chan sau */
    }
    POINT fore2[] = { DP(2, 10), DP(14, 12), DP(18, 30), DP(10, 44), DP(2, 42), DP(6, 28) };
    polyF(fore2, 6, mix(c, RGB(40, 0, 0), 0.25));                 /* chan truoc phia xa */
    POINT legs[] = { DP(18, 8), DP(34, 10), DP(40, 26), DP(46, 34), DP(30, 36), DP(26, 24) };
    polyF(legs, 6, c);                                            /* chan truoc gan: quap cong chua */
    for (int k = 0; k < 3; k++) {
        POINT cl[3] = { DP(28 + k * 6, 34), DP(32 + k * 6, 34), DP(29 + k * 6, 41) };
        polyF(cl, 3, c);
    }
    if (carry) {                                                    /* cong chua (vay hong) trong vuot rong */
        POINT dress[] = { DP(30, 34), DP(44, 34), DP(52, 66), DP(22, 66) };
        polyF(dress, 4, RGB(244, 114, 182));
        disc((int)(cx + 37 * s), (int)(cy + 28 * s), (int)(7 * s), RGB(255, 224, 200));
        disc((int)(cx + 37 * s), (int)(cy + 24 * s), (int)(7 * s), RGB(30, 26, 36));
        disc((int)(cx + 37 * s), (int)(cy + 18 * s), (int)(3 * s), RGB(250, 204, 21));
    }
    #undef DP
}

static void fiveStars(int cx, int cy, int gap, int r, double glow) {
    line(cx - 2 * gap, cy, cx + 2 * gap, cy, 3, mix(RGB(250, 204, 21), RGB(255, 255, 255), 0.3));
    for (int k = 0; k < 5; k++) {
        int x = cx + (k - 2) * gap;
        disc(x, cy, (int)(r * (1.5 + 0.3 * glow)), mix(RGB(250, 204, 21), RGB(70, 80, 130), 0.82));
        POINT st[10];
        for (int j = 0; j < 10; j++) {
            double a = -3.14159265 / 2 + j * 3.14159265 / 5, rr = j % 2 ? r * 0.45 : r;
            st[j].x = (LONG)(x + rr * cos(a));
            st[j].y = (LONG)(cy + rr * sin(a));
        }
        polyF(st, 10, RGB(253, 230, 138));
    }
}

static void proMap(void) {                                          /* ban do giay da: lo trinh 4 vung */
    vgradient(0, 0, LW, LH, RGB(40, 26, 18), RGB(20, 12, 8));
    int mx = 90, my = 70, mw = 1020, mh = 400;
    fill(mx + 10, my + 12, mw, mh, RGB(14, 8, 4));
    fill(mx, my, mw, mh, RGB(196, 160, 104));
    fill(mx + 8, my + 8, mw - 16, mh - 16, RGB(234, 212, 162));
    rngState = 91;
    for (int i = 0; i < 26; i++) disc(mx + 20 + rnd(mw - 40), my + 20 + rnd(mh - 40), 8 + rnd(18), RGB(224, 198, 146));
    disc(mx, my, 26, RGB(110, 70, 34)); disc(mx + mw, my + mh, 30, RGB(110, 70, 34));
    static const int P[4][2] = { { 230, 360 }, { 470, 250 }, { 730, 330 }, { 990, 170 } };
    for (int k = 0; k < 3; k++)                                       /* duong di net dut */
        for (int t = 0; t < 12; t += 2) {
            int x0 = P[k][0] + (P[k + 1][0] - P[k][0]) * t / 12, y0 = P[k][1] + (P[k + 1][1] - P[k][1]) * t / 12;
            int x1 = P[k][0] + (P[k + 1][0] - P[k][0]) * (t + 1) / 12, y1 = P[k][1] + (P[k + 1][1] - P[k][1]) * (t + 1) / 12;
            line(x0, y0, x1, y1, 5, RGB(153, 27, 27));
        }
    COLORREF ink = RGB(92, 52, 24);
    /* lang: 3 mai nha */
    for (int k = 0; k < 3; k++) {
        int x = P[0][0] - 50 + k * 34, y = P[0][1] - 10;
        fill(x, y, 26, 20, RGB(150, 110, 76));
        POINT r[3] = { { x - 6, y }, { x + 13, y - 18 }, { x + 32, y } };
        polyF(r, 3, RGB(196, 150, 70));
    }
    /* rung: thong */
    for (int k = 0; k < 4; k++) pineTree(P[1][0] - 46 + k * 30, P[1][1] + 10, 54, RGB(40, 96, 60));
    /* vuong do: thap */
    for (int k = 0; k < 3; k++) {
        int x = P[2][0] - 40 + k * 30, top = P[2][1] - 40 - (k == 1 ? 16 : 0);
        fill(x, top, 22, 50 + (k == 1 ? 16 : 0), RGB(120, 124, 146));
        POINT c[3] = { { x - 4, top }, { x + 11, top - 20 }, { x + 26, top } };
        polyF(c, 3, RGB(58, 70, 130));
    }
    /* Hac Long Son: nui den + lau dai + trang mau */
    POINT mtn[3] = { { P[3][0] - 70, P[3][1] + 40 }, { P[3][0], P[3][1] - 60 }, { P[3][0] + 70, P[3][1] + 40 } };
    polyF(mtn, 3, RGB(40, 24, 30));
    fill(P[3][0] - 8, P[3][1] - 80, 16, 26, RGB(20, 10, 14));
    disc(P[3][0] + 70, P[3][1] - 80, 22, RGB(200, 40, 36));
    for (int k = 0; k < 4; k++) {
        disc(P[k][0], P[k][1] + 44, 9, RGB(153, 27, 27));
        textC(P[k][0], P[k][1] + 58, storyPartName(k), fBold, ink);
    }
    text(mx + 30, my + 22, tr(S_PRO_T5), fH1, ink);
}

/* Thanh kiem lon (gx, gy) = chan kiem, nghieng ang do, luoi dai len: luoi 2 me + ranh mau + mui nhon, chan kiem
 * vuong goc voi luoi, chuoi quan da va num ngoc nam thang hang phia sau - moi bo phan theo cung 1 truc. */
static void fatherSword(double gx, double gy, double ang, double len) {
    double a = ang * 3.14159265 / 180, dx = cos(a), dy = sin(a), nx = -dy, ny = dx;
    #define SP(t, o) { (LONG)(gx + dx * (t) + nx * (o)), (LONG)(gy + dy * (t) + ny * (o)) }
    POINT shadow[5] = { SP(0, 11), SP(len - 36, 11), SP(len + 4, 2), SP(len - 36, -9), SP(0, -9) };
    polyF(shadow, 5, RGB(20, 12, 16));                                 /* bong */
    POINT blade[5] = { SP(0, 10), SP(len - 38, 10), SP(len, 0), SP(len - 38, -10), SP(0, -10) };
    polyF(blade, 5, RGB(178, 188, 204));                               /* me duoi toi */
    POINT top[4] = { SP(0, 0), SP(len, 0), SP(len - 38, -10), SP(0, -10) };
    polyF(top, 4, RGB(232, 238, 246));                                 /* me tren sang */
    line((int)(gx + dx * 14), (int)(gy + dy * 14), (int)(gx + dx * (len - 70)), (int)(gy + dy * (len - 70)), 3,
         RGB(140, 152, 172));                                          /* ranh mau giua luoi */
    line((int)(gx + dx * 20 - nx * 7), (int)(gy + dy * 20 - ny * 7), (int)(gx + dx * (len - 60) - nx * 7),
         (int)(gy + dy * (len - 60) - ny * 7), 1, RGB(255, 255, 255));  /* anh sang chay doc luoi */
    POINT guard[6] = { SP(-8, 52), SP(8, 46), SP(8, -46), SP(-8, -52), SP(-14, -40), SP(-14, 40) };
    polyF(guard, 6, RGB(218, 160, 30));                                /* chan kiem vuong goc luoi */
    line((int)(gx - dx * 3 + nx * 44), (int)(gy - dy * 3 + ny * 44), (int)(gx - dx * 3 - nx * 44),
         (int)(gy - dy * 3 - ny * 44), 3, RGB(253, 230, 138));
    disc((int)(gx - dx * 3), (int)(gy - dy * 3), 9, RGB(56, 140, 248));   /* ngoc xanh giua chan kiem */
    POINT grip[4] = { SP(-14, 8), SP(-84, 8), SP(-84, -8), SP(-14, -8) };
    polyF(grip, 4, RGB(110, 70, 40));                                  /* chuoi quan da */
    for (int k = 0; k < 6; k++) {
        double t = -20 - k * 11;
        line((int)(gx + dx * t + nx * 8), (int)(gy + dy * t + ny * 8), (int)(gx + dx * (t - 6) - nx * 8),
             (int)(gy + dy * (t - 6) - ny * 8), 2, RGB(70, 42, 22));
    }
    int px = (int)(gx - dx * 96), py = (int)(gy - dy * 96);             /* num kiem thang hang voi luoi */
    disc(px, py, 15, RGB(218, 160, 30));
    disc(px, py, 7, RGB(220, 38, 38));
    disc(px - 2, py - 2, 2, RGB(255, 200, 200));
    #undef SP
}

static void drawPrologue(void) {
    double t = (GetTickCount() - proStart) / 1000.0;
    switch (proIdx) {
        case 0:                                                       /* vuong quoc + An Ngu Tinh */
            bgCapital();
            fiveStars(LW / 2, 120, 110, 30, sin(t * 3) * 0.5 + 0.5);
            break;
        case 1: {                                                     /* rong bay ngang trang mau cap cong chua */
            bgDragonPeak();
            vgradient(0, 380, LW, 140, mix(RGB(70, 14, 20), RGB(0, 0, 0), 0.2), RGB(30, 6, 14));
            for (int x = 0; x < LW; x += 70) {                        /* hoang cung o duoi */
                int h = 60 + (x * 37) % 90;
                fill(x, 470 - h, 50, h, RGB(16, 6, 12));
                POINT c[3] = { { x - 6, 470 - h }, { x + 25, 470 - h - 40 }, { x + 56, 470 - h } };
                polyF(c, 3, RGB(16, 6, 12));
            }
            double fx = 120 + fmod(t * 90, 1100);
            dragonSilhouette((int)fx, 210 + (int)(sin(t * 2) * 10), 1.3, RGB(20, 6, 10), 1, sin(t * 5));
            break;
        }
        case 2: {                                                     /* cong chua trong long pha le den */
            backgroundDim(3, 0.35);
            int px = LW / 2 - 110, py = 70, pw = 220, ph = 264;
            disc(LW / 2, py + ph / 2, 200, mix(RGB(120, 40, 160), C_NIGHT, 0.55));
            portraitCard(px, py, pw, ph, CH_PRINCESS, PM_SAD, RGB(168, 85, 247));   /* bi giam: buon, rom le */
            for (int k = 0; k <= 6; k++)                              /* song long pha le */
                line(px - 20 + k * (pw + 40) / 6, py - 30, px - 20 + k * (pw + 40) / 6, py + ph + 24, 6,
                     mix(RGB(88, 28, 135), RGB(30, 10, 40), 0.3));
            line(px - 30, py - 30, px + pw + 30, py - 30, 10, RGB(60, 20, 90));
            line(px - 30, py + ph + 24, px + pw + 30, py + ph + 24, 10, RGB(60, 20, 90));
            for (int k = 0; k < 2; k++) {                             /* xich */
                int x = k ? px + pw + 30 : px - 30;
                for (int y = 0; y < py - 30; y += 16) ring(x, y + 8, 6, 3, RGB(120, 110, 130));
            }
            disc(LW - 160, 110, 70 + (int)(t * 2) % 6, RGB(200, 40, 36));     /* trang mau */
            break;
        }
        case 3: {                                                     /* ban la ai: chan dung hiep si */
            bgVillage();
            int px = 150, py = 50, pw = 290, ph = 348;
            portraitCard(px, py, pw, ph, CH_YOU, PM_NORMAL, RGB(250, 204, 21));
            namePill(px + pw / 2, py + ph + 14, storyPlayerName(), charColor(CH_YOU), 1);
            fatherSword(640, 134, 35.0, 400);                         /* thanh kiem cua cha */
            break;
        }
        default:
            proMap();
            break;
    }
    /* khung chu dan truyen */
    int bx = 70, by = 480, bw = 1060, bh = 186;
    roundBox(bx, by, bw, bh, 26, RGB(11, 18, 32), RGB(250, 204, 21), 2);
    static const StrId TT[PRO_SLIDES] = { S_PRO_T1, S_PRO_T2, S_PRO_T3, S_PRO_T4, S_PRO_T5 };
    int tw = textW(tr(TT[proIdx]), fH2) + 40;
    roundBox(bx + 28, by - 20, tw, 40, 40, RGB(250, 204, 21), RGB(250, 204, 21), 0);
    text(bx + 48, by - 14, tr(TT[proIdx]), fH2, RGB(15, 23, 42));
    WCHAR w[800];
    proText(w, 800);
    typewriter(bx + 36, by + 34, bw - 72, w, proShownChars(), fBodyI, RGB(226, 232, 240), 34, 4);
    for (int k = 0; k < PRO_SLIDES; k++)                              /* cham tien trinh */
        disc(bx + 40 + k * 22, by + bh - 24, 6, k == proIdx ? RGB(250, 204, 21) : C_LINE);
    roundBox(24, 16, textW(tr(S_GUI_PROLOGUE), fBold) + 36, 40, 40, C_PANEL, RGB(250, 204, 21), 1);
    text(42, 24, tr(S_GUI_PROLOGUE), fBold, RGB(250, 204, 21));
    button(bx + bw - 158, by - 20, 130, 38, tr(S_GUI_SKIP), BTN_PRO_SKIP, C_MUTED, 0, 1);
    button(bx + bw - 190, by + bh - 60, 160, 44, tr(S_GUI_NEXT), BTN_PRO_NEXT, RGB(250, 204, 21), 1, 1);
    hint(tr(S_GUI_HINT_PROLOGUE));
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
    if (screen == SCR_NAME) drawName();
    else if (screen == SCR_PROLOGUE) drawPrologue();
    else if (screen == SCR_SELECT) drawSelect();
    else if (screen == SCR_DIALOG) drawDialog();
    else if (screen == SCR_PVP_NAME) drawPvpName();
    else if (screen == SCR_PVP_CHAR) drawPvpChar();
    else if (screen == SCR_PVP_TIME) drawPvpTime();
    else if (screen == SCR_PVP_ARENA) drawPvpArena();
    else if (screen == SCR_MODE) drawMode();
    else if (screen == SCR_AI_LEVEL) drawAiLevel();
    else if (screen == SCR_LOAD) drawLoad();
    else if (screen == SCR_REPLAY) drawReplay();
    else if (screen == SCR_HISTORY) drawHistory();
    else if (screen == SCR_SETTINGS) drawSettingsGui();
    else if (pvp) drawPvpMatch();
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
            replayTick();
            exportTick();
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
        case WM_MOUSEWHEEL:
            onWheel((short)HIWORD(wp) > 0 ? -3 : 3);
            return 0;
        case WM_SYSKEYDOWN:                              /* Alt+Enter: doi toan man hinh */
            if (wp == VK_RETURN) { toggleFullscreen(); return 0; }
            break;
        case WM_KEYDOWN:
            if (wp == VK_F11) { toggleFullscreen(); return 0; }
            if (screen == SCR_NAME) {                    /* Enter: xac nhan (bat buoc co ten); Esc: ve sanh cho */
                if (wp == VK_RETURN) nameConfirm();
                else if (wp == VK_ESCAPE) pvpBack();
                return 0;
            }
            if (screen == SCR_PVP_NAME) {                /* Enter: tiep; Esc: quay lai */
                if (wp == VK_RETURN) pvpNameConfirm();
                else if (wp == VK_ESCAPE) pvpBack();
                return 0;
            }
            if (screen == SCR_MATCH && saveOpen) { saveKey((int)wp); return 0; }   /* hop luu van */
            if (screen == SCR_SETTINGS && setEdit) {     /* dang sua ten: Enter luu, Esc huy */
                if (wp == VK_RETURN) setEditDone(0);
                else if (wp == VK_ESCAPE) setEditDone(1);
                return 0;
            }
            onKey((int)wp);
            return 0;
        case WM_CHAR:
            if (swallowChar) { swallowChar = 0; return 0; }
            if ((screen == SCR_NAME || screen == SCR_PVP_NAME || (screen == SCR_SETTINGS && setEdit)) && wp != 13 && wp != 27)
                nameChar((WCHAR)wp);
            else if (screen == SCR_MATCH && saveOpen && !saveAsk && wp != 13 && wp != 27) fileChar((WCHAR)wp);
            return 0;
        case WM_CLOSE:                                   /* nut X: ve sanh cho */
            running = 0;
            return 0;
        case WM_AIDONE:
            if ((LONG)lp == aiToken && screen == SCR_MATCH && !matchOver) {
                int r = (int)wp / 256, c = (int)wp % 256;
                aiBusy = 0;
                if (boardInside(&bd, r, c) && bd.cell[r][c] == 0) {
                    int res = boardPlay(&bd, r, c);
                    if (res != BOARD_ILLEGAL && bd.moves > 0) {
                        moveLeft[bd.moves - 1][0] = leftMs[0];
                        moveLeft[bd.moves - 1][1] = leftMs[1];
                    }
                    afterMove(res, -1);
                } else {
                    finishMatch(RES_DRAW, 0);              /* may khong con o de danh */
                }
            }
            return 0;
        case WM_DESTROY:
            running = 0;
            break;
    }
    return CallWindowProcW(hostProc, h, msg, wp, lp);   /* con lai: de sanh cho xu ly mac dinh */
}

/* Mo cac man hinh tren cua so host (thay tam ham xu ly thong diep), chay den khi running = 0 roi tra lai cua so. */
static void runOnHost(HWND host, const char *title) {
    hwnd = host;
    makeFonts();
    hoverBtn = BTN_NONE;
    SetWindowTextW(hwnd, W(title));
    hostProc = (WNDPROC)SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)wndProc);
    storyLayout(hwnd);
    InvalidateRect(hwnd, NULL, FALSE);
    SetForegroundWindow(hwnd);
    SetTimer(hwnd, TIMER_ID, 16, NULL);
    running = 1;
    MSG m;
    while (running && GetMessageW(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    KillTimer(hwnd, TIMER_ID);
    exportCancel(1);
    vidState = VID_IDLE;
    InterlockedIncrement(&aiToken);
    waitAi();
    while (PeekMessageW(&m, hwnd, WM_AIDONE, WM_AIDONE, PM_REMOVE)) {}   /* bo ket qua may con sot */
    SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)hostProc);         /* tra cua so cho sanh cho */
    freeFonts();
    avatarFreeCache();
    goFreeCache();
}

void guiStoryRun(HWND host) {
    if (!host) return;
    pvp = 0;
    enteredFromLoad = 0;
    vidState = VID_IDLE;
    storyLoad();
    sel = storyCleared() < STORY_CHAPTERS ? storyCleared() : STORY_CHAPTERS - 1;
    screen = SCR_NAME;                                   /* bat buoc dat ten truoc khi vao cot truyen */
    nameLen = 0;
    nameWarnTick = 0;
    nameWarnKind = 0;
    runOnHost(host, tr(S_GUI_WINDOW_TITLE));
}

void guiGameRun(HWND host, int entry) {
    if (!host) return;
    pvp = 1;
    gameAi = AI_NONE;
    enteredFromLoad = 0;
    vidState = VID_IDLE;
    matchOver = confirmQuit = saveOpen = saveAsk = saveQuit = matchSaved = 0;
    nameLen = 0;
    nameWarnTick = 0;
    toast[0] = '\0';
    StrId title = S_GAME_WINDOW_TITLE;
    switch (entry) {
        case GUI_GAME_LOAD: screen = SCR_LOAD; loadScan(); title = S_GAME_LOAD_WINDOW_TITLE; break;
        case GUI_GAME_HISTORY: screen = SCR_HISTORY; historyLoad(); histOff = 0; histAsk = 0; title = S_GAME_HIST_WINDOW_TITLE; break;
        case GUI_GAME_SETTINGS: screen = SCR_SETTINGS; setSel = 0; setEdit = 0; title = S_GAME_SET_WINDOW_TITLE; break;
        default: screen = SCR_MODE; title = S_GAME_WINDOW_TITLE; break;
    }
    runOnHost(host, tr(title));
    if (screen == SCR_SETTINGS) settingsSave();          /* dong cua so o man cai dat: van luu */
    setEdit = 0;
    pvp = 0;
    gameAi = AI_NONE;
}
