#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS /* Visual Studio: bo canh bao fopen/sscanf */
#endif
#include <windows.h>
#include <wchar.h>
#include <stdio.h>
#include <string.h>
#include "view.h"
#include "ai.h"
#include "utf8.h"
#include "lang.h"
#include "story.h"
#include "portrait.h"

/* Mau: 0 den, 1 xanh duong, 2 xanh la, 3 xanh ngoc, 4 do, 5 tim, 6 vang, 7 trang,
 *      8 xam, 9..15 la ban sang cua 1..7 */
#define COLOR_X 4
#define COLOR_O 1
#define COLOR_TITLE 14
#define COLOR_HILITE_BG 11
#define COLOR_CURSOR_BG 7   /* nen cua o dang chon */

static int markColor(int mark) { return mark == 1 ? COLOR_X : COLOR_O; }
static char markChar(int mark) { return mark == 1 ? 'X' : 'O'; }

/* Trang thai to sang o dang chon. boardShown = 0 khi man hinh khong phai ban co
 * (menu, lich su...) de placeCursor khong ve len cac man hinh do. */
static int boardShown = 0;
static int hlRow = -1, hlCol = -1;

/* ================= co ban ================= */

/* In chuoi UTF-8 tai vi tri con tro console. Moi chu tren man hinh deu di qua day:
 * doi sang UTF-16 roi WriteConsoleW nen tieng Viet co dau hien dung, khong phu
 * thuoc bang ma (code page) cua console. */
void printText(const char *s) {
    WCHAR wbuf[512];
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, wbuf, (int)(sizeof wbuf / sizeof wbuf[0]));
    if (n <= 1) return;                         /* chuoi rong (n tinh ca '\0') */
    DWORD written;
    WriteConsoleW(GetStdHandle(STD_OUTPUT_HANDLE), wbuf, (DWORD)(n - 1), &written, NULL);
}

void printAt(int x, int y, const char *s) {
    goToXY(x, y);
    printText(s);
}

static void printChar(char c) {
    char s[2] = { c, '\0' };
    printText(s);
}

static void printSpaces(int n) {
    char s[SCREEN_W + 1];
    if (n > SCREEN_W) n = SCREEN_W;
    if (n <= 0) return;
    memset(s, ' ', (size_t)n);
    s[n] = '\0';
    printText(s);
}

void goToXY(int x, int y) {
    COORD coord = { (short)x, (short)y };
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), coord);
}

void setColor(int textColor, int bgColor) {
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    SetConsoleTextAttribute(hConsole, (WORD)(bgColor << 4 | textColor));
}

void clearScreen(void) {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    DWORD written;
    COORD origin = { 0, 0 };
    boardShown = 0;
    hlRow = hlCol = -1;
    setColor(7, 0);
    if (!GetConsoleScreenBufferInfo(h, &csbi)) return;
    DWORD size = (DWORD)csbi.dwSize.X * (DWORD)csbi.dwSize.Y;
    FillConsoleOutputCharacterA(h, ' ', size, origin, &written);
    FillConsoleOutputAttribute(h, 7, size, origin, &written);
    SetConsoleCursorPosition(h, origin);
}

void showCursor(int visible) {
    CONSOLE_CURSOR_INFO info = { 25, visible ? TRUE : FALSE };
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info);
}

/* Font raster cu cua console khong co chu tieng Viet -> doi sang Consolas (font TrueType
 * co san tren moi ban Windows). Console dang dung font TrueType thi giu nguyen. */
/* Tu khai bao (giong CONSOLE_FONT_INFOEX cua Windows) va nap ham dong tu kernel32,
 * vi MinGW.org cu khong co san 2 ham nay trong header. */
typedef struct {
    ULONG cbSize;
    DWORD nFont;
    COORD dwFontSize;
    UINT FontFamily;
    UINT FontWeight;
    WCHAR FaceName[32];
} FontInfoEx;
typedef BOOL (WINAPI *FontFn)(HANDLE, BOOL, FontInfoEx *);

static void useUnicodeFont(void) {
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    if (!k32) return;
    FontFn getFont = (FontFn)(void (*)(void))GetProcAddress(k32, "GetCurrentConsoleFontEx");
    FontFn setFont = (FontFn)(void (*)(void))GetProcAddress(k32, "SetCurrentConsoleFontEx");
    if (!getFont || !setFont) return;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    FontInfoEx fi;
    memset(&fi, 0, sizeof fi);
    fi.cbSize = sizeof fi;
    if (!getFont(h, FALSE, &fi)) return;
    if (fi.FontFamily & TMPF_TRUETYPE) return;  /* da la font TrueType (Consolas, Cascadia...) */
    fi.nFont = 0;
    fi.dwFontSize.X = 0;
    if (fi.dwFontSize.Y < 14) fi.dwFontSize.Y = 16;
    fi.FontFamily = FF_DONTCARE;
    fi.FontWeight = FW_NORMAL;
    wcscpy(fi.FaceName, L"Consolas");
    setFont(h, FALSE, &fi);
}

void fixConsole(void) {
    useUnicodeFont();
    SetConsoleOutputCP(CP_UTF8);                /* cho chac: cac ham ...A cung hieu UTF-8 */
    HWND consoleWindow = GetConsoleWindow();
    LONG style = GetWindowLong(consoleWindow, GWL_STYLE);
    style = style & ~(WS_MAXIMIZEBOX) & ~(WS_THICKFRAME);
    SetWindowLong(consoleWindow, GWL_STYLE, style);
}

void resizeConsole(int width, int height) {
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    /* Thu nho cua so truoc, doi bo dem, roi moi phong cua so: tranh loi khi bo dem < cua so */
    SMALL_RECT tiny = { 0, 0, 1, 1 };
    SetConsoleWindowInfo(hConsole, TRUE, &tiny);
    COORD coord = { (short)width, (short)height };
    SetConsoleScreenBufferSize(hConsole, coord);
    SMALL_RECT rect = { 0, 0, (short)(width - 1), (short)(height - 1) };
    SetConsoleWindowInfo(hConsole, TRUE, &rect);
}

/* ================= man hinh choi ================= */
void drawBoard(void) {
    setColor(7, 0);
    for (int i = 0; i <= BOARD_SIZE; ++i) {
        for (int j = 0; j <= BOARD_SIZE; ++j) {
            goToXY(LEFT + 4 * j, TOP + 2 * i);
            printText(j < BOARD_SIZE ? "+---" : "+");
            if (i < BOARD_SIZE) {
                goToXY(LEFT + 4 * j, TOP + 2 * i + 1);
                printText("|");
            }
        }
    }
}

static void paintCell(int i, int j, int textColor, int bgColor) {
    goToXY(chessBoard[i][j].X, chessBoard[i][j].Y);
    setColor(textColor, bgColor);
    printChar(markChar(chessBoard[i][j].mark));
}

void drawMarks(void) {
    for (int i = 0; i < BOARD_SIZE; i++)
        for (int j = 0; j < BOARD_SIZE; j++)
            if (chessBoard[i][j].mark != 0)
                paintCell(i, j, markColor(chessBoard[i][j].mark), 0);
    setColor(7, 0);
}

/* Ve lai phan trong cua 1 o (3 ky tu giua 2 vach '|'), to nen neu dang chon. */
static void drawCell(int i, int j, int highlighted) {
    goToXY(chessBoard[i][j].X - 1, chessBoard[i][j].Y);
    if (highlighted) {
        setColor(0, COLOR_CURSOR_BG);
        printText(" ");
        currPosHighlight(chessBoard[i][j].mark);
        setColor(0, COLOR_CURSOR_BG);
        printText(" ");
    } else {
        int mark = chessBoard[i][j].mark;
        setColor(mark != 0 ? markColor(mark) : 7, 0);
        char cell[4] = { ' ', mark != 0 ? markChar(mark) : ' ', ' ', '\0' };
        printText(cell);
    }
    setColor(7, 0);
}

/* Dua con tro ve o hien hanh va to sang o do (bo to sang o cu). */
void placeCursor(void) {
    if (boardShown) {
        if (hlRow >= 0 && (hlRow != currX || hlCol != currY))
            drawCell(hlRow, hlCol, 0);
        drawCell(currX, currY, 1);
        hlRow = currX;
        hlCol = currY;
    }
    goToXY(chessBoard[currX][currY].X, chessBoard[currX][currY].Y);
}

/* Bo to sang o dang chon (dung truoc hieu ung thang/menu cuoi van). */
static void hideHighlight(void) {
    if (boardShown && hlRow >= 0) drawCell(hlRow, hlCol, 0);
    hlRow = hlCol = -1;
}

/* In s tai (x, y) trong dung `width` o: dai thi cat, ngan thi them khoang trang.
 * Dem theo KY TU (chu co dau 2-3 byte van chi chiem 1 o). */
static void printPad(int x, int y, const char *s, int width) {
    char buf[4 * SCREEN_W + 1];
    utf8Fit(buf, sizeof buf, s, width, 1);
    printAt(x, y, buf);
}

/* Noi s vao cuoi dst thanh 1 cot rong `width` o (dung cho bang lich su). */
static void appendCol(char *dst, size_t cap, const char *s, int width) {
    size_t len = strlen(dst);
    if (len < cap) utf8Fit(dst + len, cap - len, s, width, 1);
}

#define LOW_TIME_SEC 30     /* con duoi 30 giay -> dong ho chuyen mau do */

/* So mili giay tu luc chuong trinh chay. Tru theo kieu unsigned nen khong bi loi
 * khi may da bat lien tuc > 24,8 ngay (GetTickCount vuot qua gioi han cua long). */
long nowMs(void) {
    static DWORD base = 0;
    static int started = 0;
    if (!started) { base = GetTickCount(); started = 1; }
    return (long)(GetTickCount() - base);
}

/* Cap nhat cac dong thoi gian: dong ho con lai cua tung ben + tong thoi gian van. */
void drawTime(void) {
    char buf[48];
    long now = nowMs();
    for (int k = 0; k < 2; k++) {
        int mark = k == 0 ? 1 : -1;
        int s = turnClockShownSeconds(k, now);
        int color = s <= LOW_TIME_SEC ? 12 : (turn == mark ? 15 : 7);   /* ben dang toi luot: sang hon */
        snprintf(buf, sizeof buf, tr(S_HUD_TIME_LEFT), s / 60, s % 60, turn == mark ? "  <" : "");
        setColor(color, 0);
        printPad(PANEL_X, TOP + 7 + k * 4, buf, HUD_W);
    }
    int s = clockElapsed();
    snprintf(buf, sizeof buf, tr(S_HUD_TOTAL_TIME), s / 60, s % 60);
    setColor(7, 0);
    printPad(PANEL_X, TOP + 14, buf, HUD_W);
    placeCursor();
}

/* Van ket thuc vi het gio -> dong thong bao ghi them "HET GIO!". */
static int finishByTimeout = 0;
void setTimeoutFinish(int on) { finishByTimeout = on; }

void drawHud(void) {
    char buf[160];
    int x = PANEL_X;

    setColor(COLOR_TITLE, 0);
    printPad(x, TOP, "======== CARO ========", HUD_W);
    setColor(8, 0);
    snprintf(buf, sizeof buf, tr(S_HUD_LIMIT), timeLimitSec / 60);
    printPad(x, TOP + 1, buf, HUD_W);

    int p = playerIndex(turn);
    setColor(markColor(turn), 0);
    snprintf(buf, sizeof buf, tr(S_HUD_TURN), markChar(turn), session.name[p]);
    printPad(x, TOP + 2, buf, HUD_W);

    for (int k = 0; k < 2; k++) {
        int mark = k == 0 ? 1 : -1;
        int y = TOP + 4 + k * 4;
        setColor(markColor(mark), 0);
        snprintf(buf, sizeof buf, "%c [%c] %s", turn == mark ? '>' : ' ', markChar(mark), session.name[k]);
        printPad(x, y, buf, HUD_W);
        setColor(7, 0);
        snprintf(buf, sizeof buf, tr(S_HUD_MOVES), moveCount[k]);
        printPad(x, y + 1, buf, HUD_W);
        snprintf(buf, sizeof buf, tr(S_HUD_WINLOSS), session.wins[k],
                 session.games - session.wins[k] - session.draws);
        printPad(x, y + 2, buf, HUD_W);
    }

    setColor(7, 0);
    snprintf(buf, sizeof buf, tr(S_HUD_DRAWS), session.draws, session.games);
    printPad(x, TOP + 12, buf, HUD_W);
    setColor(8, 0);
    if (storyChapter > 0) {
        snprintf(buf, sizeof buf, tr(S_HUD_STORY_MODE), storyChapter);
        printPad(x, TOP + 13, buf, HUD_W);
    } else {
        printPad(x, TOP + 13, aiModeText(aiLevel), HUD_W);
    }
    drawTime();

    setColor(8, 0);
    printPad(x, HELP_Y, tr(S_HUD_KEYS_MOVE), HUD_W);
    printPad(x, HELP_Y + 1, tr(S_HUD_KEYS_ENTER), HUD_W);
    printPad(x, HELP_Y + 2, tr(storyChapter > 0 ? S_HUD_KEYS_STORY : S_HUD_KEYS_SAVE), HUD_W);
    printPad(x, HELP_Y + 3, tr(S_HUD_KEYS_ESC), HUD_W);
    const Chapter *ch = storyGet(storyChapter - 1);
    if (ch && !ch->allowUndo) {
        printPad(x, HELP_Y + 4, tr(S_HUD_NO_UNDO), HUD_W);
    } else if (aiLevel != AI_NONE) {                   /* di lai chi co khi choi voi may */
        snprintf(buf, sizeof buf, tr(S_HUD_UNDO), undoCount);
        printPad(x, HELP_Y + 4, buf, HUD_W);
    } else {
        printPad(x, HELP_Y + 4, "", HUD_W);
    }
    setColor(7, 0);
    placeCursor();
}

/* Xoa quan tai o (r, c) tren man hinh (sau khi di lai). */
void eraseCell(int r, int c) {
    if (boardShown) drawCell(r, c, 0);
}

void drawGameScreen(void) {
    showCursor(1);
    clearScreen();
    drawBoard();
    drawMarks();
    boardShown = 1;
    finishByTimeout = 0;
    drawHud();          /* drawHud -> placeCursor: to sang o dang chon */
}

void showMessage(const char *msg, int color) {
    setColor(color, 0);
    printPad(0, MSG_Y, msg, SCREEN_W - 1);
    setColor(7, 0);
    placeCursor();
}

void clearMessage(void) {
    showMessage("", 7);
}

void printChessChar(int t) {
    /* Di toi dung o hien hanh truoc khi in, khong phu thuoc vi tri con tro console */
    goToXY(chessBoard[currX][currY].X, chessBoard[currX][currY].Y);
    setColor(markColor(t), 0);
    printChar(markChar(t));
    setColor(7, 0);
    placeCursor();
}

static void drawBanner(int res, int color) {
    char buf[200], out[256];
    /* cot truyen: may mang ten doi thu cua chuong */
    const char *aiLabel = storyChapter > 0 ? session.name[playerIndex(AI_MARK)] : aiName(aiLevel);
    if (aiLevel != AI_NONE && res != RES_DRAW) {       /* dau voi may */
        int aiWon = res == (AI_MARK == 1 ? RES_X_WIN : RES_O_WIN);
        if (aiWon)
            snprintf(buf, sizeof buf, tr(S_AI_WON), aiLabel);
        else
            snprintf(buf, sizeof buf, tr(S_YOU_BEAT_AI),
                     session.name[playerIndex(-AI_MARK)], aiLabel);
    } else {
        switch (res) {
            case RES_X_WIN:
                snprintf(buf, sizeof buf, tr(S_X_WON), session.name[0]);
                break;
            case RES_O_WIN:
                snprintf(buf, sizeof buf, tr(S_O_WON), session.name[1]);
                break;
            default:
                snprintf(buf, sizeof buf, "%s", tr(S_DRAW));
        }
    }
    snprintf(out, sizeof out, "*** %s%s ***", finishByTimeout && res != RES_DRAW ? tr(S_TIMEOUT_PREFIX) : "", buf);
    showMessage(out, color);
}

void winPlayer(int res) {
    drawBanner(res, 14);
}

/* Hieu ung: chop sang day quan thang + doi mau dong chuc mung + (am thanh do control phat) */
void winEffect(int res) {
    hideHighlight();    /* khong de o dang chon de len day quan thang */
    if (res == RES_DRAW) {
        for (int k = 0; k < 6; k++) {
            int on = k % 2 == 0;
            for (int i = 0; i < BOARD_SIZE; i++)
                for (int j = 0; j < BOARD_SIZE; j++)
                    if (chessBoard[i][j].mark != 0)
                        paintCell(i, j, on ? 0 : markColor(chessBoard[i][j].mark), on ? 14 : 0);
            drawBanner(res, on ? 14 : 11);
            Sleep(180);
        }
        drawMarks();
    } else {
        for (int k = 0; k < 10; k++) {
            int on = k % 2 == 0;
            for (int w = 0; w < winCount; w++)
                paintCell(winX[w], winY[w], on ? 0 : markColor(chessBoard[winX[w]][winY[w]].mark), on ? 14 : 0);
            drawBanner(res, on ? 14 : 12);
            Sleep(130);
        }
        for (int w = 0; w < winCount; w++)             /* giu day thang duoc to sang */
            paintCell(winX[w], winY[w], 0, 14);
        drawBanner(res, 14);
    }
    setColor(7, 0);
    /* Chi dua con tro ve o, khong to sang lai (van da ket thuc) */
    boardShown = 0;
    goToXY(chessBoard[currX][currY].X, chessBoard[currX][currY].Y);
}

/* Menu ket thuc van (giu nguyen thiet ke cu): dong 5 = "Choi lai", dong 6 = "Ve menu" */
void endMenu(int retryText, int retryBg, int exitText, int exitBg) {
    setColor(0, 15);
    for (int i = TOP + 2 * 5; i <= TOP + 2 * 7; ++i) {
        goToXY(LEFT + 4 * 4, i);
        printSpaces(17);
    }
    setColor(retryText, retryBg);
    goToXY(chessBoard[5][4].X + 2, chessBoard[5][4].Y);
    printText(tr(S_END_REPLAY));
    setColor(exitText, exitBg);
    goToXY(chessBoard[6][4].X + 2, chessBoard[6][4].Y);
    printText(tr(S_END_MENU));
}

void endMenuBorder(int row) {
    for (int i = row; i <= row + 1; ++i) {
        goToXY(LEFT + 4 * 4, TOP + 2 * i);
        printSpaces(17);
    }
    printAt(LEFT + 4 * 4, TOP + 2 * row + 1, " ");
    printAt(LEFT + 4 * 8, TOP + 2 * row + 1, " ");
}

/* In ky tu cua o dang chon (tai vi tri con tro hien tai) tren nen sang.
 * Mau quan giong mau tren ban co (truoc day O bi in mau xanh la, khong khop). */
void currPosHighlight(int mark) {
    if (mark == 0) {
        setColor(0, COLOR_CURSOR_BG);
        printText(" ");
    } else {
        setColor(markColor(mark), COLOR_CURSOR_BG);
        printChar(markChar(mark));
    }
}

/* ================= menu & man hinh phu (muc toi gian) ================= */
void clearRegion(int x, int y, int w, int h) {
    setColor(7, 0);
    for (int i = 0; i < h; i++) printPad(x, y + i, "", w);
}

void drawHelpLine(int y, const char *text) {
    setColor(8, 0);
    printPad(0, y, "", SCREEN_W - 1);
    int w = utf8Width(text);
    printPad((SCREEN_W - w) / 2, y, text, w);
    setColor(7, 0);
}

void drawMenu(const char *title, const char *const items[], int n, int sel) {
    int w = 32, x = (SCREEN_W - w) / 2;     /* du rong cho "Chơi với máy - Trung bình" */
    int tw = utf8Width(title);
    setColor(COLOR_TITLE, 0);
    printPad((SCREEN_W - tw) / 2, 5, title, tw);
    for (int i = 0; i < n; i++) {
        char buf[160];
        snprintf(buf, sizeof buf, "  %s", items[i]);     /* printPad them khoang trang cho du w o */
        setColor(i == sel ? 0 : 7, i == sel ? COLOR_HILITE_BG : 0);
        printPad(x, 9 + 2 * i, buf, w);
    }
    drawHelpLine(SCREEN_H - 2, tr(S_HELP_MENU));
}

void drawSettings(int sel) {
    char line[SETTINGS_ITEMS][160];
    char bar[11];
    int filled = settings.volume / 10;
    for (int k = 0; k < 10; k++) bar[k] = k < filled ? '#' : '-';
    bar[10] = '\0';
    snprintf(line[0], sizeof line[0], tr(S_SET_SOUND), tr(settings.soundOn ? S_ON : S_OFF));
    snprintf(line[1], sizeof line[1], tr(S_SET_VOLUME), bar, settings.volume);
    snprintf(line[2], sizeof line[2], tr(S_SET_NAME1), settings.name[0]);
    snprintf(line[3], sizeof line[3], tr(S_SET_NAME2), settings.name[1]);
    snprintf(line[4], sizeof line[4], tr(S_SET_LANGUAGE), tr(S_LANG_NAME));
    snprintf(line[5], sizeof line[5], "%s", tr(S_SET_TEST_SOUND));
    snprintf(line[6], sizeof line[6], "%s", tr(S_BACK));

    int w = 48, x = (SCREEN_W - w) / 2;
    setColor(COLOR_TITLE, 0);
    int tw = utf8Width(tr(S_TITLE_SETTINGS));
    printPad((SCREEN_W - tw) / 2, 5, tr(S_TITLE_SETTINGS), tw);
    for (int i = 0; i < SETTINGS_ITEMS; i++) {
        char buf[200];
        snprintf(buf, sizeof buf, "  %s", line[i]);
        setColor(i == sel ? 0 : 7, i == sel ? COLOR_HILITE_BG : 0);
        printPad(x, 9 + 2 * i, buf, w);
    }
    drawHelpLine(SCREEN_H - 3, tr(S_HELP_SETTINGS1));
    drawHelpLine(SCREEN_H - 2, tr(S_HELP_SETTINGS2));
}

void drawHistory(int offset) {
    char buf[4 * SCREEN_W + 1];
    int xw = 0, ow = 0, dw = 0;
    for (int i = 0; i < historyCount; i++) {
        if (history[i].result == RES_X_WIN) xw++;
        else if (history[i].result == RES_O_WIN) ow++;
        else dw++;
    }
    setColor(COLOR_TITLE, 0);
    printPad(2, 1, tr(S_TITLE_HISTORY), 40);
    setColor(7, 0);
    snprintf(buf, sizeof buf, tr(S_HIST_SUMMARY), historyCount, xw, ow, dw);
    printPad(2, 2, buf, SCREEN_W - 4);
    setColor(11, 0);
    /* cac cot (dem theo ky tu): #(3)  thoi diem(16)  nguoi X(12) vs nguoi O(12)  ket qua(8) nuoc(4)  gio */
    buf[0] = '\0';
    appendCol(buf, sizeof buf, "  #  ", 5);
    appendCol(buf, sizeof buf, tr(S_HIST_COL_WHEN), 18);
    appendCol(buf, sizeof buf, tr(S_HIST_COL_X), 16);
    appendCol(buf, sizeof buf, tr(S_HIST_COL_O), 14);
    appendCol(buf, sizeof buf, tr(S_HIST_COL_RESULT), 8);
    appendCol(buf, sizeof buf, " ", 1);
    appendCol(buf, sizeof buf, tr(S_HIST_COL_MOVES), 6);
    appendCol(buf, sizeof buf, tr(S_HIST_COL_TIME), 5);
    printPad(2, 4, buf, SCREEN_W - 4);
    setColor(7, 0);
    for (int k = 0; k < HISTORY_ROWS; k++) {
        int idx = historyCount - 1 - offset - k;           /* moi nhat truoc */
        if (idx < 0) { printPad(2, 5 + k, "", SCREEN_W - 4); continue; }
        const HistoryEntry *e = &history[idx];
        const char *res = tr(e->result == RES_X_WIN ? S_HIST_X_WIN : (e->result == RES_O_WIN ? S_HIST_O_WIN : S_HIST_DRAW));
        char num[32];
        buf[0] = '\0';
        snprintf(num, sizeof num, "%3d  ", idx + 1);
        appendCol(buf, sizeof buf, num, 5);
        appendCol(buf, sizeof buf, e->when, 16);
        appendCol(buf, sizeof buf, "  ", 2);
        appendCol(buf, sizeof buf, e->name[0], 12);         /* ten dai bi cat con 12 ky tu */
        appendCol(buf, sizeof buf, " vs ", 4);
        appendCol(buf, sizeof buf, e->name[1], 12);
        appendCol(buf, sizeof buf, "  ", 2);
        appendCol(buf, sizeof buf, res, 8);
        snprintf(num, sizeof num, " %4d  %02d:%02d", e->moves, e->seconds / 60, e->seconds % 60);
        appendCol(buf, sizeof buf, num, 12);
        printPad(2, 5 + k, buf, SCREEN_W - 4);
    }
    if (historyCount == 0) {
        setColor(8, 0);
        printPad(2, 6, tr(S_HIST_EMPTY), 40);
    }
    drawHelpLine(SCREEN_H - 3, tr(S_HELP_HISTORY1));
    drawHelpLine(SCREEN_H - 2, tr(S_HELP_HISTORY2));
    setColor(7, 0);
}

/* O nhap lieu: dung het chieu rong con lai cua man hinh, de nhan + ten dai
 * khong bi cat va con tro khong chay ra ngoai phan da in. */
void drawInputField(int x, int y, const char *label, const char *text) {
    char buf[400];
    int width = SCREEN_W - x - 1;
    snprintf(buf, sizeof buf, "%s%s", label, text);
    setColor(7, 0);
    printPad(x, y, buf, width);
    int len = utf8Width(buf);                   /* con tro dat ngay sau ky tu cuoi (dem theo ky tu) */
    goToXY(x + (len < width ? len : width - 1), y);
}

void clearInputField(int x, int y) {
    clearRegion(x, y, SCREEN_W - x - 1, 1);
}

/* Danh sach file da luu: 1 dong tieu de + SAVE_LIST_ROWS dong ten + 1 dong "con N file". */
void drawSaveList(int x, int y, FileName *names, int n) {
    char buf[64];
    setColor(11, 0);
    printPad(x, y, tr(n > 0 ? S_SAVE_LIST_TITLE : S_SAVE_LIST_EMPTY), SAVE_LIST_W);
    setColor(7, 0);
    for (int k = 0; k < SAVE_LIST_ROWS; k++) {
        snprintf(buf, sizeof buf, "  %s", k < n ? names[k] : "");
        printPad(x, y + 1 + k, buf, SAVE_LIST_W);
    }
    setColor(8, 0);
    if (n > SAVE_LIST_ROWS) snprintf(buf, sizeof buf, tr(S_SAVE_LIST_MORE), n - SAVE_LIST_ROWS);
    else buf[0] = '\0';
    printPad(x, y + 1 + SAVE_LIST_ROWS, buf, SAVE_LIST_W);
    setColor(7, 0);
}

void clearSaveList(int x, int y) {
    clearRegion(x, y, SAVE_LIST_W, SAVE_LIST_ROWS + 2);
}

/* ================= cot truyen ================= */
/* Bo cuc man hinh loi thoai (90 x 30):
 *   dong 1      : ten phan (trai) + "Chuong N: ten" (phai), dong 2: gach ngang
 *   dong 4..15  : 2 chan dung (nguoi choi ben trai, doi thu ben phai), giua la chu VS
 *                 hoac khung ket qua tran; dong 16: bang ten
 *   dong 19..23 : khung thoai (ten nguoi noi tren vien, 3 dong chu, so cau o vien duoi)
 *   dong 28     : huong dan phim */

static const char *levelName(int level) {
    return tr(level == AI_HARD ? S_LEVEL_HARD : (level == AI_MEDIUM ? S_LEVEL_MEDIUM : S_LEVEL_EASY));
}

/* Ve anh pixel: moi o console = 2 diem anh (tren/duoi) bang ky tu nua o tren (U+2580).
 * mode: PORTRAIT_NORMAL / PORTRAIT_DIM (kieu tranh chi) / PORTRAIT_SHADOW (bong den).
 * Diem trong suot lay mau nen bg. Ghi ca khoi 1 lan (WriteConsoleOutputW) nen rat nhanh. */
static void drawPixels(int x, int y, const char *const *px, int w, int pxH, int mode, int bg) {
    CHAR_INFO buf[PORTRAIT_W * PORTRAIT_H];
    int rows = pxH / 2;
    if (!px || w > PORTRAIT_W || rows > PORTRAIT_H) return;
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < w; c++) {
            int col[2];
            for (int k = 0; k < 2; k++) {
                int v = portraitColor(px[2 * r + k][c]);
                if (v < 0) v = bg;
                else if (mode == PORTRAIT_DIM) v = portraitDimColor(v);
                else if (mode == PORTRAIT_SHADOW) v = 0;
                col[k] = v;
            }
            CHAR_INFO *ci = &buf[r * w + c];
            if (col[0] == col[1]) {                 /* 2 diem cung mau: o trong to nen */
                ci->Char.UnicodeChar = L' ';
                ci->Attributes = (WORD)(col[0] << 4);
            } else {
                ci->Char.UnicodeChar = 0x2580;      /* nua tren = mau chu, nua duoi = mau nen */
                ci->Attributes = (WORD)(col[0] | col[1] << 4);
            }
        }
    COORD size = { (SHORT)w, (SHORT)rows }, from = { 0, 0 };
    SMALL_RECT rect = { (SHORT)x, (SHORT)y, (SHORT)(x + w - 1), (SHORT)(y + rows - 1) };
    WriteConsoleOutputW(GetStdHandle(STD_OUTPUT_HANDLE), buf, size, from, &rect);
}

void drawPortrait(int x, int y, int who, int mode) {
    drawPixels(x, y, portraitPixels(who), PORTRAIT_W, PORTRAIT_PX_H, mode, PORTRAIT_CARD_BG);
}

/* Bang ten duoi chan dung (rong PORTRAIT_W o). Dang noi: chu den tren nen mau nhan vat. */
static void drawNamePlate(int x, int y, const char *name, int color, int active) {
    char buf[200];
    int w = utf8Width(name);
    if (w > PORTRAIT_W - 2) w = PORTRAIT_W - 2;
    int left = (PORTRAIT_W - w) / 2;
    snprintf(buf, sizeof buf, "%*s%s", left, "", name);
    setColor(active ? 0 : 7, active ? color : 8);
    printPad(x, y, buf, PORTRAIT_W);
    setColor(7, 0);
}

/* Duong ke ngang bang ky tu ve khung (U+2500) */
static void hline(int x, int y, int w) {
    char buf[4 * SCREEN_W + 1];
    size_t n = 0;
    for (int i = 0; i < w && n + 3 < sizeof buf; i++) { memcpy(buf + n, "\xE2\x94\x80", 3); n += 3; }
    buf[n] = '\0';
    printAt(x, y, buf);
}

static void boxBorder(int x, int y, int w, int h, int color) {
    setColor(color, 0);
    printAt(x, y, "\xE2\x94\x8C");                  /* ┌ */
    hline(x + 1, y, w - 2);
    printAt(x + w - 1, y, "\xE2\x94\x90");          /* ┐ */
    for (int r = 1; r < h - 1; r++) {
        printAt(x, y + r, "\xE2\x94\x82");          /* │ */
        printAt(x + w - 1, y + r, "\xE2\x94\x82");
    }
    printAt(x, y + h - 1, "\xE2\x94\x94");          /* └ */
    hline(x + 1, y + h - 1, w - 2);
    printAt(x + w - 1, y + h - 1, "\xE2\x94\x98");  /* ┘ */
}

/* Khung + nen man hinh loi thoai. result == NULL: giua 2 chan dung la chu VS + thong tin tran;
 * nguoc lai: khung ket qua tran (mau resultColor) va dong phu `sub` ben duoi (co the NULL). */
void drawStoryFrame(int chapterIdx, const char *result, int resultColor, const char *sub) {
    char buf[200];
    const Chapter *ch = storyGet(chapterIdx);
    if (!ch) return;
    clearScreen();
    showCursor(0);
    setColor(8, 0);
    printPad(STORY_DLG_BOX_X, 1, storyPartName(ch->part), 40);
    snprintf(buf, sizeof buf, tr(S_STORY_CHAPTER), chapterIdx + 1, storyText(ch->title));
    setColor(COLOR_TITLE, 0);
    int w = utf8Width(buf);
    printPad(STORY_DLG_BOX_X + STORY_DLG_BOX_W - w, 1, buf, w);
    setColor(8, 0);
    hline(STORY_DLG_BOX_X, 2, STORY_DLG_BOX_W);

    int cx = (SCREEN_W - VS_W) / 2;
    if (!result) {
        drawPixels(cx, STORY_CARD_Y + 3, vsPixels(), VS_W, VS_PX_H, PORTRAIT_NORMAL, 0);
        snprintf(buf, sizeof buf, tr(S_STORY_MATCH_INFO), levelName(ch->aiLevel), ch->timeLimit / 60);
        setColor(8, 0);
        w = utf8Width(buf);
        printPad((SCREEN_W - w) / 2, STORY_CARD_Y + 8, buf, w);
    } else {
        int bw = 26, bx = (SCREEN_W - bw) / 2, by = STORY_CARD_Y + 3;
        boxBorder(bx, by, bw, 5, resultColor);
        w = utf8Width(result);
        setColor(resultColor, 0);
        printPad(bx + (bw - w) / 2, by + 2, result, w);
        if (sub && sub[0]) {
            w = utf8Width(sub);
            setColor(7, 0);
            printPad((SCREEN_W - w) / 2, by + 6, sub, w);
        }
    }
    boxBorder(STORY_DLG_BOX_X, STORY_DLG_BOX_Y, STORY_DLG_BOX_W, STORY_TEXT_ROWS + 2, 8);
    setColor(7, 0);
}

/* 2 chan dung + bang ten. speaker: nhan vat dang noi (CH_NARRATOR: khong ai -> ca 2 sang). */
void drawStoryCast(int rightChar, int speaker) {
    int leftOn = speaker == CH_YOU || speaker == CH_NARRATOR;
    int rightOn = speaker != CH_YOU;
    drawPortrait(STORY_CARD_LX, STORY_CARD_Y, CH_YOU, leftOn ? PORTRAIT_NORMAL : PORTRAIT_DIM);
    drawPortrait(STORY_CARD_RX, STORY_CARD_Y, rightChar, rightOn ? PORTRAIT_NORMAL : PORTRAIT_DIM);
    int y = STORY_CARD_Y + PORTRAIT_H + 1;          /* chua 1 dong: bang ten khong dinh vao ao */
    drawNamePlate(STORY_CARD_LX, y, storyCharName(CH_YOU), storyCharColor(CH_YOU), speaker == CH_YOU);
    drawNamePlate(STORY_CARD_RX, y, storyCharName(rightChar), storyCharColor(rightChar),
                  speaker == rightChar);
}

/* Cau thoai trong khung: ten nguoi noi tren vien, `shown` ky tu dau cua cau (hieu ung go chu),
 * "so cau / tong" o vien duoi, mui ten khi da hien het cau. */
void drawStoryLine(int who, const char *text, int shown, int lineNo, int total) {
    char buf[4 * SCREEN_W + 1];
    int x = STORY_DLG_BOX_X, y = STORY_DLG_BOX_Y, w = STORY_DLG_BOX_W;
    /* vien tren: xoa ten cu roi ghi ten moi */
    setColor(8, 0);
    hline(x + 1, y, w - 2);
    const char *name = storyCharName(who);
    if (name[0]) {
        printAt(x + 2, y, "\xE2\x94\xA4 ");                /* ┤ */
        setColor(storyCharColor(who), 0);
        printText(name);
        setColor(8, 0);
        printText(" \xE2\x94\x9C");                         /* ├ */
    }
    /* chu */
    int start[STORY_TEXT_ROWS], len[STORY_TEXT_ROWS];
    int rows = storyWrap(text, STORY_TEXT_W, STORY_TEXT_ROWS, start, len);
    if (rows > STORY_TEXT_ROWS) rows = STORY_TEXT_ROWS;
    int left = shown;
    setColor(who == CH_NARRATOR ? 7 : 15, 0);
    for (int r = 0; r < STORY_TEXT_ROWS; r++) {
        char row[4 * SCREEN_W + 1];
        row[0] = '\0';
        if (r < rows && left > 0) {
            int n = len[r] < (int)sizeof row - 1 ? len[r] : (int)sizeof row - 1;
            memcpy(row, text + start[r], (size_t)n);
            row[n] = '\0';
            int cw = utf8Width(row);
            if (cw > left) { utf8Fit(buf, sizeof buf, row, left, 0); snprintf(row, sizeof row, "%s", buf); cw = left; }
            left -= cw;
        }
        printPad(x + 2, y + 1 + r, row, STORY_TEXT_W);
    }
    /* vien duoi: so cau + mui ten "tiep" */
    int done = shown >= utf8Width(text);
    setColor(8, 0);
    hline(x + 1, y + STORY_TEXT_ROWS + 1, w - 2);
    snprintf(buf, sizeof buf, " %d/%d ", lineNo, total);
    printAt(x + 3, y + STORY_TEXT_ROWS + 1, buf);
    if (done) {
        setColor(COLOR_TITLE, 0);
        printAt(x + w - 5, y + STORY_TEXT_ROWS + 1, " \xE2\x96\xBC ");   /* ▼ */
    }
    setColor(7, 0);
}

void drawStoryHelp(const char *text) {
    drawHelpLine(SCREEN_H - 2, text);
}

void drawStoryNotice(const char *text, int color) {
    int w = utf8Width(text);
    setColor(color, 0);
    printPad(0, SCREEN_H - 3, "", SCREEN_W - 1);
    printPad((SCREEN_W - w) / 2, SCREEN_H - 3, text, w);
    setColor(7, 0);
}

/* Man hinh chon chuong: danh sach 20 chuong (trai) + chan dung doi thu va thong tin (phai). */
void drawChapterSelect(int sel) {
    char buf[300];
    setColor(COLOR_TITLE, 0);
    int tw = utf8Width(tr(S_STORY_TITLE));
    printPad((SCREEN_W - tw) / 2, 1, tr(S_STORY_TITLE), tw);
    setColor(8, 0);
    hline(STORY_LIST_X, 2, SCREEN_W - 2 * STORY_LIST_X);

    for (int i = 0; i < STORY_CHAPTERS; i++) {
        const Chapter *ch = storyGet(i);
        int y = STORY_LIST_Y + i + i / 5 + 1;           /* moi phan 1 dong tieu de */
        if (i % 5 == 0) {
            const char *part = storyPartName(ch->part);
            int pw = utf8Width(part);
            setColor(11, 0);
            printAt(STORY_LIST_X, y - 1, part);
            setColor(8, 0);
            printAt(STORY_LIST_X + pw, y - 1, " ");
            hline(STORY_LIST_X + pw + 1, y - 1, STORY_LIST_W - pw - 1);
        }
        char title[200];
        snprintf(title, sizeof title, " %2d. %s", i + 1, storyText(ch->title));
        utf8Fit(buf, sizeof buf, title, STORY_LIST_W - STORY_MARK_W, 1);
        const char *mark = "";
        if (i < storyCleared()) mark = tr(S_STORY_MARK_CLEARED);
        else if (!storyUnlocked(i)) mark = tr(S_STORY_MARK_LOCKED);
        if (mark[0]) {                                  /* nhan can phai: dau ']' thang cot */
            char tag[64], pad[64];
            snprintf(tag, sizeof tag, "[%s]", mark);
            int tw2 = utf8Width(tag);
            snprintf(pad, sizeof pad, "%*s%s", STORY_MARK_W - tw2, "", tag);
            size_t n = strlen(buf);
            snprintf(buf + n, sizeof buf - n, "%s", pad);
        }
        int fg = i < storyCleared() ? 10 : (storyUnlocked(i) ? 15 : 8);
        setColor(i == sel ? 0 : fg, i == sel ? COLOR_HILITE_BG : 0);
        printPad(STORY_LIST_X, y, buf, STORY_LIST_W);
    }

    /* ---- khung ben phai: chuong dang chon ---- */
    const Chapter *ch = storyGet(sel);
    int open = storyUnlocked(sel);
    int px = STORY_PANEL_X, pw = SCREEN_W - STORY_PANEL_X - 2;
    snprintf(buf, sizeof buf, tr(S_STORY_CHAPTER_NO), sel + 1);
    setColor(COLOR_TITLE, 0);
    printPad(px, STORY_PANEL_Y, "", pw);
    printPad(px + (pw - utf8Width(buf)) / 2, STORY_PANEL_Y, buf, utf8Width(buf));
    int cardX = px + (pw - PORTRAIT_W) / 2;
    drawPortrait(cardX, STORY_PANEL_Y + 1, ch->opponent, open ? PORTRAIT_NORMAL : PORTRAIT_SHADOW);
    drawNamePlate(cardX, STORY_PANEL_Y + 2 + PORTRAIT_H, open ? storyCharName(ch->opponent) : "???",
                  storyCharColor(ch->opponent), open);

    int iy = STORY_PANEL_Y + PORTRAIT_H + 4;
    for (int r = 0; r < 4; r++) printPad(px, iy + r, "", pw);
    if (!open) {
        setColor(8, 0);
        printPad(px + 1, iy, tr(S_STORY_LOCKED_HINT), pw - 1);
    } else {
        setColor(7, 0);
        snprintf(buf, sizeof buf, tr(S_STORY_LEVEL), levelName(ch->aiLevel));
        printPad(px + 1, iy, buf, pw - 1);
        snprintf(buf, sizeof buf, tr(S_STORY_TIME), ch->timeLimit / 60);
        printPad(px + 1, iy + 1, buf, pw - 1);
        printPad(px + 1, iy + 2, tr(ch->allowUndo ? S_STORY_UNDO_YES : S_STORY_UNDO_NO), pw - 1);
    }

    /* tien trinh: 20 o, moi o 1 chuong */
    int by = iy + 4;
    snprintf(buf, sizeof buf, tr(S_STORY_PROGRESS), storyCleared(), STORY_CHAPTERS);
    setColor(7, 0);
    printPad(px + 1, by, buf, pw - 1);
    goToXY(px + 1, by + 1);
    for (int i = 0; i < STORY_CHAPTERS; i++) {
        setColor(i < storyCleared() ? 10 : 8, 0);
        printText(i < storyCleared() ? "\xE2\x96\x88" : "\xE2\x96\x91");   /* █ / ░ */
    }
    drawHelpLine(SCREEN_H - 2, tr(S_HELP_STORY_SELECT));
    setColor(7, 0);
}
