#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS /* Visual Studio: bo canh bao fopen/sscanf */
#endif
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <conio.h>
#include <windows.h>
#include "control.h"
#include "view.h"
#include "model.h"
#include "storage.h"
#include "sound.h"
#include "ai.h"
#include "utf8.h"
#include "lang.h"
#include "story.h"

#define AI_DELAY_MS 350          /* may "suy nghi" mot chut cho nguoi choi kip nhin */

/* ---------------- phim ---------------- */
enum {
    KEY_BACKSPACE = 8, KEY_ENTER = 13, KEY_ESC = 27,
    KEY_UP = 1001, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_PGUP, KEY_PGDN,
    KEY_TIMEOUT                                 /* khong phai phim: ben dang toi luot het gio */
};
enum { PLAY_MENU = 0, PLAY_REPLAY = 1 };
enum { TEXT_NAME = 0, TEXT_FILE = 1 };

/* Ket qua tran cot truyen vua dau: RES_X_WIN / RES_O_WIN / RES_DRAW,
 * RES_NONE = nguoi choi bo tran giua chung (Esc). */
static int storyResult = RES_NONE;



/* Dung / chay lai ca dong ho tong cua van va dong ho cua ben dang toi luot. */
static void pauseClocks(void) { clockStop(); turnClockStop(nowMs()); }
static void resumeClocks(void) { clockStart(); turnClockStart(nowMs()); }

/* Doc 1 phim. W/A/S/D duoc doi thanh phim mui ten, chu thuong -> chu hoa.
 * Khi inGame != 0: trong luc cho phim van cap nhat dong ho tren man hinh, va tra ve
 * KEY_TIMEOUT ngay khi ben dang toi luot het gio. */
static int readKey(int inGame) {
    long shown = -1;
    for (;;) {
        while (!_kbhit()) {
            if (inGame) {
                long now = nowMs();
                if (turnClockExpired(now)) return KEY_TIMEOUT;
                long s = clockElapsed() * 10000L + turnClockShownSeconds(playerIndex(turn), now);
                if (s != shown) { shown = s; drawTime(); }
            }
            Sleep(30);
        }
        if (inGame && turnClockExpired(nowMs())) return KEY_TIMEOUT;   /* bam phim khi vua het gio */
        int c = _getch();
        if (c == 0 || c == 224) {              /* phim mo rong: mui ten, PgUp... */
            c = _getch();
            switch (c) {
                case 72: return KEY_UP;
                case 80: return KEY_DOWN;
                case 75: return KEY_LEFT;
                case 77: return KEY_RIGHT;
                case 73: return KEY_PGUP;
                case 81: return KEY_PGDN;
                default: continue;
            }
        }
        c = toupper(c);
        switch (c) {
            case 'W': return KEY_UP;
            case 'S': return KEY_DOWN;
            case 'A': return KEY_LEFT;
            case 'D': return KEY_RIGHT;
            default: return c;
        }
    }
}

/* Doc 1 ky tu Unicode tu ban phim (ReadConsoleInputW). Bo qua cac phim khong ra chu
 * (mui ten, Shift, F1...). Dung thay _getwch vi MinGW.org cu khong khai bao ham nay. */
static unsigned readWideChar(void) {
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    for (;;) {
        INPUT_RECORD r;
        DWORD n = 0;
        if (!ReadConsoleInputW(h, &r, 1, &n)) return KEY_ESC;
        if (n == 0 || r.EventType != KEY_EVENT || !r.Event.KeyEvent.bKeyDown) continue;
        unsigned ch = r.Event.KeyEvent.uChar.UnicodeChar;
        if (ch != 0) return ch;
    }
}

/* Nhap mot chuoi (UTF-8) toi da maxChars ky tu, buf co cap byte.
 * Doc ky tu Unicode (readWideChar) nen go duoc tieng Viet bang Unikey/EVKey (kieu
 * "Unicode dung san"). Ten file chi nhan chu cai/so khong dau, '_', '-', '.'.
 * Tra ve 1 neu nhan Enter, 0 neu nhan Esc. */
static int readText(int x, int y, const char *label, char *buf, int cap, int maxChars, int mode) {
    size_t len = 0;
    int chars = 0;
    buf[0] = '\0';
    showCursor(1);
    drawInputField(x, y, label, buf);
    for (;;) {
        unsigned c = readWideChar();
        if (c == KEY_ENTER) return 1;
        if (c == KEY_ESC) { buf[0] = '\0'; return 0; }
        if (c == KEY_BACKSPACE) {
            if (chars > 0) { utf8PopLast(buf); len = strlen(buf); chars--; }
        } else {
            int ok;
            if (mode == TEXT_FILE)
                ok = c < 128 && (isalnum((int)c) || c == '_' || c == '-' || c == '.');
            else                                    /* bo ky tu dieu khien, '|', dau thanh roi, surrogate */
                ok = c >= 32 && c != 127 && c != '|' && !(c >= 0x80 && c < 0xA0)
                     && !(c >= 0x300 && c <= 0x36F) && !(c >= 0xD800 && c <= 0xDFFF);
            char enc[4];
            int n = ok ? utf8Encode(c, enc) : 0;
            if (ok && chars < maxChars && len + (size_t)n < (size_t)cap) {
                memcpy(buf + len, enc, (size_t)n);
                len += (size_t)n;
                buf[len] = '\0';
                chars++;
            }
        }
        drawInputField(x, y, label, buf);
    }
}

/* Hoi Y/N tren dong thong bao. */
static int confirm(const char *msg) {
    showMessage(msg, 14);
    int c = toupper(_getch());
    if (c == 0 || c == 224) _getch();
    clearMessage();
    return c == 'Y';
}

/* ---------------- di chuyen tren ban co ---------------- */
void checkLegalMove(void) {
    clampCursor();
    placeCursor();
}
void moveUp(void)    { currX--; checkLegalMove(); }
void moveDown(void)  { currX++; checkLegalMove(); }
void moveLeft(void)  { currY--; checkLegalMove(); }
void moveRight(void) { currY++; checkLegalMove(); }

/* ---------------- luu / tai (muc 4.1) ---------------- */

/* Hoi ten file va luu van hien tai. Tra ve 1 neu luu thanh cong. */
static int promptSave(int listX, int listY, int promptY) {
    FileName names[32];
    char name[FILE_NAME_LEN];
    int n = listSaves(names, 32);
    drawSaveList(listX, listY, names, n);
    int saved = 0;
    for (;;) {
        if (!readText(3, promptY, tr(S_PROMPT_SAVE), name, FILE_BASE_MAX + 1, FILE_BASE_MAX, TEXT_FILE)
            || name[0] == '\0')
            break;
        if (!normalizeFileName(name, sizeof name)) {
            showMessage(tr(S_BAD_FILE_NAME_LONG), 12);
            soundPlay(SND_ERROR);
            continue;
        }
        if (fileExists(name)) {
            showCursor(0);
            if (!confirm(tr(S_CONFIRM_OVERWRITE))) { showCursor(1); continue; }
            showCursor(1);
        }
        int r = saveGame(name);
        if (r == SAVE_OK) {
            char msg[100];
            snprintf(msg, sizeof msg, tr(S_SAVED), name);
            showMessage(msg, 10);
            soundPlay(SND_SAVE);
            saved = 1;
            break;
        }
        showMessage(tr(S_SAVE_FAILED), 12);
        soundPlay(SND_ERROR);
    }
    clearInputField(3, promptY);
    clearSaveList(listX, listY);
    return saved;
}

/* Hoi ten file va tai van. Tra ve 1 neu tai thanh cong (du lieu da vao Model). */
static int promptLoad(int listX, int listY, int promptY) {
    FileName names[32];
    char name[FILE_NAME_LEN];
    int n = listSaves(names, 32);
    drawSaveList(listX, listY, names, n);
    int loaded = 0;
    for (;;) {
        if (!readText(3, promptY, tr(S_PROMPT_LOAD), name, FILE_BASE_MAX + 1, FILE_BASE_MAX, TEXT_FILE)
            || name[0] == '\0')
            break;
        if (!normalizeFileName(name, sizeof name)) {
            showMessage(tr(S_BAD_FILE_NAME), 12);
            soundPlay(SND_ERROR);
            continue;
        }
        int r = loadGame(name);
        if (r == SAVE_OK) {
            char msg[100];
            snprintf(msg, sizeof msg, tr(S_LOADED_FROM), name);
            showMessage(msg, 10);
            soundPlay(SND_LOAD);
            loaded = 1;
            break;
        }
        showMessage(tr(r == SAVE_ERR_IO ? S_LOAD_IO_ERROR : S_LOAD_BAD_FILE), 12);
        soundPlay(SND_ERROR);
    }
    clearInputField(3, promptY);
    clearSaveList(listX, listY);
    return loaded;
}

/* ---------------- ket thuc van (muc 4.2, 4.3) ---------------- */

/* Menu cuoi van (thiet ke cu cua nhom). Tra ve 1 = choi lai, 0 = ve menu. */
int end(void) {
    int curr = 5;                          /* dong cua lua chon hien tai: 5 = Choi lai, 6 = Ve menu */
    showCursor(0);
    endMenu(3, 6, 0, 15);
    for (;;) {
        setColor(0, 8);
        endMenuBorder(curr);
        int key = readKey(0);
        if (key == KEY_DOWN && curr == 5) {
            endMenu(0, 15, 3, 6);
            curr = 6;
            soundPlay(SND_MENU);
        } else if (key == KEY_UP && curr == 6) {
            endMenu(3, 6, 0, 15);
            curr = 5;
            soundPlay(SND_MENU);
        } else if (key == 'Y') {
            curr = 5;
            break;
        } else if (key == 'N' || key == KEY_ESC) {
            curr = 6;
            break;
        } else if (key == KEY_ENTER) {
            break;
        }
    }
    setColor(7, 0);
    showCursor(1);
    return curr == 5;
}

/* Xu ly mot van da co ket qua: ghi diem, ghi lich su, hieu ung, am thanh, menu cuoi van. */
static int processFinish(int res) {
    pauseClocks();
    recordResult(res);
    historyAppend(res);
    winPlayer(res);
    drawHud();
    int lostToAi = aiLevel != AI_NONE && res == (AI_MARK == 1 ? RES_X_WIN : RES_O_WIN);
    soundPlay(res == RES_DRAW || lostToAi ? SND_DRAW : SND_WIN);
    winEffect(res);
    if (storyChapter > 0) {                    /* cot truyen: sang man hinh loi thoai sau tran */
        storyResult = res;
        while (_kbhit()) _getch();             /* bo cac phim bam trong luc hieu ung */
        drawHelpLine(PROMPT_Y, tr(S_STORY_PRESS_KEY));
        showCursor(0);
        readKey(0);
        return PLAY_MENU;
    }
    return end() ? PLAY_REPLAY : PLAY_MENU;
}

/* ---------------- vong lap mot van ---------------- */

/* ESC: hoi co luu khong. Tra ve 1 neu thoat ve menu. */
static int askLeave(void) {
    showMessage(tr(S_ASK_LEAVE), 14);
    int c = toupper(_getch());
    if (c == 0 || c == 224) _getch();
    clearMessage();
    if (c == 'Y') return promptSave(PANEL_X, GAME_LIST_Y, PROMPT_Y);
    return c == 'N';
}

/* Xu ly sau khi quan `turn` da duoc dat tai (currX, currY): ve quan, kiem tra
 * thang/hoa, doi luot. Dung chung cho nguoi choi va may. */
static int finishMove(void) {
    printChessChar(turn);
    int res = testBoard();
    if (res != RES_NONE) return res;
    soundPlay(turn == 1 ? SND_PLACE_X : SND_PLACE_O);
    long now = nowMs();
    turnClockStop(now);                            /* dung dong ho ben vua danh ... */
    switchTurn();
    turnClockStart(now);                           /* ... va chay dong ho ben kia */
    drawHud();
    return RES_NONE;
}

/* Ben dang toi luot (turn) het gio -> ben kia thang. */
static int timeoutResult(void) {
    setTimeoutFinish(1);
    return turn == 1 ? RES_O_WIN : RES_X_WIN;
}

/* Luot cua may. Tra ve ket qua van co (RES_NONE neu van tiep tuc).
 * Dong ho cua may cung chay trong luc may "suy nghi". */
static int aiMove(void) {
    showMessage(tr(S_AI_THINKING), 8);
    DWORD start = GetTickCount();
    int r = 0, c = 0;
    if (!aiChooseMove(aiLevel, turn, &r, &c)) return RES_DRAW;   /* khong con o trong */
    DWORD used = GetTickCount() - start;           /* muc Kho co the nghi lau hon */
    if (used < AI_DELAY_MS) Sleep(AI_DELAY_MS - used);
    while (_kbhit()) _getch();                     /* bo cac phim bam trong luc may nghi */
    clearMessage();
    if (turnClockExpired(nowMs())) return timeoutResult();   /* may het gio truoc khi kip danh */
    currX = r;
    currY = c;                                     /* con tro nhay toi nuoc may vua danh */
    if (!checkLegalEnter(turn)) return RES_DRAW;   /* khong xay ra: AI luon chon o trong */
    return finishMove();
}

/* Di lai (phim U) - CHI khi choi voi may: xoa nuoc vua roi cua may va nuoc cua
 * nguoi choi ngay truoc do, tra lai luot cho nguoi choi tai dung o do. */
static void undoVsAi(void) {
    const Chapter *ch = storyGet(storyChapter - 1);
    if (ch && !ch->allowUndo) {
        soundPlay(SND_ERROR);
        showMessage(tr(S_STORY_NO_UNDO), 12);
        return;
    }
    if (aiLevel == AI_NONE) {
        soundPlay(SND_ERROR);
        showMessage(tr(S_UNDO_ONLY_AI), 12);
        return;
    }
    int human = -AI_MARK;
    int need = lastMoveMark() == AI_MARK ? 2 : 1;   /* nuoc cua may + nuoc cua nguoi */
    if (moveHistoryLength() < need) {
        soundPlay(SND_ERROR);
        showMessage(tr(S_UNDO_NONE), 12);
        return;
    }
    int r, c, hr = currX, hc = currY;
    if (lastMoveMark() == AI_MARK && undoMove(&r, &c)) eraseCell(r, c);
    if (lastMoveMark() == human && undoMove(&r, &c)) { eraseCell(r, c); hr = r; hc = c; }
    undoCount++;
    currX = hr;
    currY = hc;                                     /* con tro ve o nguoi choi vua danh */
    soundPlay(SND_LOAD);
    drawHud();
    showMessage(tr(S_UNDO_DONE), 10);
}

/* Cot truyen khong cho luu / tai giua tran. Tra ve 1 neu da chan (va bao loi). */
static int storyBlocksSave(void) {
    if (storyChapter == 0) return 0;
    soundPlay(SND_ERROR);
    showMessage(tr(S_STORY_NO_SAVE), 12);
    return 1;
}

static int gameLoop(void) {
    for (;;) {
        if (aiLevel != AI_NONE && turn == AI_MARK) {
            int res = aiMove();
            if (res != RES_NONE) return processFinish(res);
            continue;
        }
        int key = readKey(1);
        switch (key) {
            case KEY_UP:    moveUp(); break;
            case KEY_DOWN:  moveDown(); break;
            case KEY_LEFT:  moveLeft(); break;
            case KEY_RIGHT: moveRight(); break;

            case KEY_ENTER: {
                if (!checkLegalEnter(turn)) {          /* o da duoc danh */
                    soundPlay(SND_ERROR);
                    showMessage(tr(S_CELL_TAKEN), 12);
                    break;
                }
                clearMessage();
                int res = finishMove();
                if (res != RES_NONE) return processFinish(res);
                break;
            }

            case KEY_TIMEOUT:                           /* nguoi dang toi luot het gio */
                return processFinish(timeoutResult());

            case 'U':                                   /* di lai (chi khi choi voi may) */
                undoVsAi();
                break;

            case 'L':                                   /* luu van (dong ho tam dung) */
                if (storyBlocksSave()) break;
                pauseClocks();
                promptSave(PANEL_X, GAME_LIST_Y, PROMPT_Y);
                drawHud();                              /* ve lai phan huong dan bi danh sach file de len */
                showCursor(1);
                placeCursor();
                resumeClocks();
                break;

            case 'T':                                   /* tai van */
                if (storyBlocksSave()) break;
                pauseClocks();
                if (promptLoad(PANEL_X, GAME_LIST_Y, PROMPT_Y)) {
                    drawGameScreen();
                    showMessage(tr(S_LOADED_CONTINUE), 10);
                } else {
                    drawHud();
                }
                showCursor(1);
                placeCursor();
                resumeClocks();
                break;

            case KEY_ESC:
                pauseClocks();
                if (storyChapter > 0) {                 /* cot truyen: hoi bo tran (khong tinh ket qua) */
                    if (confirm(tr(S_STORY_ASK_QUIT))) { storyResult = RES_NONE; return PLAY_MENU; }
                    showCursor(1);
                    placeCursor();
                    resumeClocks();
                    break;
                }
                if (askLeave()) return PLAY_MENU;
                drawHud();                              /* co the da hien danh sach file khi chon Y roi huy */
                showCursor(1);
                placeCursor();
                resumeClocks();
                break;
        }
    }
}

static void startGame(void) {
    resetData();                                /* ca 2 ben day gio (timeLimitSec) */
    drawGameScreen();
    resumeClocks();
}

/* Choi lien tiep nhieu van cho den khi nguoi dung ve menu. */
static void playMatch(void) {
    while (gameLoop() == PLAY_REPLAY) {
        soundPlay(SND_START);
        startGame();
    }
}

/* Man hinh dat ten truoc khi thi dau. 2 nguoi: nhap ten X va O; choi voi may: chi nhap ten nguoi.
 * Enter de trong hoac Esc = giu ten mac dinh (lay tu Settings). Ten chi ap dung cho phien nay. */
static void askPlayerNames(int level) {
    static const char marks[2] = { 'X', 'O' };
    int count = (level == AI_NONE) ? 2 : 1;
    char label[200], buf[NAME_LEN];
    clearScreen();
    setColor(14, 0);
    printAt(3, 2, tr(S_TITLE_NAMES));
    setColor(8, 0);
    snprintf(label, sizeof label, tr(S_NAMES_HELP), NAME_CHARS);
    printAt(3, 3, label);
    setColor(7, 0);
    for (int who = 0; who < count; who++) {
        int y = 6 + 2 * who;
        snprintf(label, sizeof label, tr(S_NAME_PROMPT), marks[who], session.name[who]);
        for (;;) {
            if (!readText(3, y, label, buf, NAME_LEN, NAME_CHARS, TEXT_NAME)) buf[0] = '\0';   /* Esc = giu ten */
            if (setPlayerName(who, buf) != NAME_DUPLICATE) break;
            showMessage(tr(S_NAME_DUPLICATE), 12);
        }
        clearMessage();
        clearInputField(3, y);
        snprintf(label, sizeof label, tr(S_NAME_DONE), marks[who]);
        drawInputField(3, y, label, session.name[who]);
    }
    if (level != AI_NONE) {
        snprintf(label, sizeof label, "%s", tr(S_NAME_OPPONENT));
        drawInputField(3, 8, label, session.name[playerIndex(AI_MARK)]);
    }
    showCursor(0);
    Sleep(900);                                 /* cho nguoi choi nhin lai ten vua dat */
}

static void newGame(int level, int limitSeconds) {
    resetSession();
    aiLevel = level;
    timeLimitSec = limitSeconds;                /* giu nguyen cho cac van choi lai */
    if (level != AI_NONE)                       /* may cam quan O */
        snprintf(session.name[playerIndex(AI_MARK)], NAME_LEN, "%s", aiName(level));
    askPlayerNames(level);
    soundPlay(SND_START);
    startGame();
    playMatch();
}

static void loadFromMenu(void) {
    clearScreen();
    setColor(14, 0);
    printAt(3, 2, tr(S_TITLE_LOAD));
    setColor(7, 0);
    resetSession();
    resetData();
    if (promptLoad(3, 5, 24)) {
        drawGameScreen();
        showMessage(tr(S_LOADED_CONTINUE), 10);
        resumeClocks();
        playMatch();
    }
}

/* ---------------- menu chinh, cai dat, lich su (muc 4.5) ---------------- */
static int runMenu(const char *title, const char *const items[], int n) {
    int sel = 0;
    clearScreen();
    showCursor(0);
    for (;;) {
        drawMenu(title, items, n, sel);
        int key = readKey(0);
        if (key == KEY_UP) { sel = (sel + n - 1) % n; soundPlay(SND_MENU); }
        else if (key == KEY_DOWN) { sel = (sel + 1) % n; soundPlay(SND_MENU); }
        else if (key == KEY_ENTER) return sel;
        else if (key == KEY_ESC) return -1;
    }
}

static void adjustVolume(int delta) {
    int v = settings.volume + delta;
    settings.volume = v < 0 ? 0 : (v > 100 ? 100 : v);
    soundConfigure(settings.soundOn, settings.volume);
    soundPlay(SND_PLACE_X);                    /* nghe thu muc am luong moi */
}

static void toggleSound(void) {
    settings.soundOn = !settings.soundOn;
    soundConfigure(settings.soundOn, settings.volume);
    soundPlay(SND_PLACE_X);
}

/* Doi Tieng Viet <-> English (ap dung ngay, luu khi roi man hinh Cai dat). */
static void toggleLanguage(void) {
    settingsSetLanguage(settings.lang == LANG_VI ? LANG_EN : LANG_VI);
    clearScreen();                             /* do dai cac dong thay doi: ve lai ca man hinh */
    soundPlay(SND_MENU);
}

static void settingsScreen(void) {
    int sel = 0;
    clearScreen();
    showCursor(0);
    for (;;) {
        drawSettings(sel);
        int key = readKey(0);
        if (key == KEY_UP) { sel = (sel + SETTINGS_ITEMS - 1) % SETTINGS_ITEMS; soundPlay(SND_MENU); }
        else if (key == KEY_DOWN) { sel = (sel + 1) % SETTINGS_ITEMS; soundPlay(SND_MENU); }
        else if (key == KEY_LEFT || key == KEY_RIGHT) {
            if (sel == 0) toggleSound();
            else if (sel == 1) adjustVolume(key == KEY_RIGHT ? 10 : -10);
            else if (sel == 4) toggleLanguage();
        }
        else if (key == KEY_ENTER) {
            if (sel == 0) toggleSound();
            else if (sel == 1) adjustVolume(settings.volume >= 100 ? -100 : 10);  /* 100% -> quay ve 0% */
            else if (sel == 2 || sel == 3) {
                char buf[NAME_LEN];
                int who = sel - 2;
                if (readText(20, 9 + 2 * SETTINGS_ITEMS + 1, tr(S_PROMPT_NEW_NAME), buf, NAME_LEN, NAME_CHARS, TEXT_NAME)
                    && buf[0] != '\0')
                    sanitizeName(settings.name[who], buf);
                clearInputField(20, 9 + 2 * SETTINGS_ITEMS + 1);
                showCursor(0);
            }
            else if (sel == 4) toggleLanguage();
            else if (sel == 5) soundPlay(SND_WIN);
            else break;
        }
        else if (key == KEY_ESC) break;
    }
    settingsSave();
}

static void historyScreen(void) {
    int off = 0;
    historyLoad();
    clearScreen();
    showCursor(0);
    for (;;) {
        int maxOff = historyCount > HISTORY_ROWS ? historyCount - HISTORY_ROWS : 0;
        if (off > maxOff) off = maxOff;
        if (off < 0) off = 0;
        drawHistory(off);
        int key = readKey(0);
        if (key == KEY_UP && off > 0) off--;
        else if (key == KEY_DOWN) off++;
        else if (key == KEY_PGUP) off -= HISTORY_ROWS;
        else if (key == KEY_PGDN) off += HISTORY_ROWS;
        else if (key == 'C' && historyCount > 0) {
            if (confirm(tr(S_CONFIRM_CLEAR_HISTORY))) {
                historyClear();
                off = 0;
                soundPlay(SND_SAVE);
            }
        }
        else if (key == KEY_ESC) break;
    }
}

/* Chon thoi gian cho moi ben. Tra ve so giay, 0 neu quay lai. */
static int timeMenu(void) {
    const char *const items[] = { tr(S_TIME_5), tr(S_TIME_10), tr(S_TIME_15), tr(S_BACK) };
    switch (runMenu(tr(S_TITLE_TIME), items, 4)) {
        case 0: return TIME_5_MIN;
        case 1: return TIME_10_MIN;
        case 2: return TIME_15_MIN;
        default: return 0;                      /* Quay lai / Esc */
    }
}

/* New Game: chon che do choi, roi chon thoi gian (Quay lai o buoc thoi gian -> chon lai che do). */
static void newGameMenu(void) {
    const char *const items[] = { tr(S_MODE_2P), tr(S_MODE_AI_EASY), tr(S_MODE_AI_MEDIUM),
                                  tr(S_MODE_AI_HARD), tr(S_BACK) };
    static const int levels[] = { AI_NONE, AI_EASY, AI_MEDIUM, AI_HARD };
    for (;;) {
        int sel = runMenu(tr(S_TITLE_NEW_GAME), items, 5);
        if (sel < 0 || sel > 3) return;         /* Quay lai / Esc */
        int limit = timeMenu();
        if (limit == 0) continue;
        newGame(levels[sel], limit);
        return;
    }
}

/* ---------------- cot truyen ---------------- */

#define TYPE_DELAY_MS 14        /* hieu ung go chu: moi ky tu cach nhau 14 ms */

/* Cho Enter (tra ve 1) hoac Esc (tra ve 0). */
static int waitEnterEsc(void) {
    for (;;) {
        int key = readKey(0);
        if (key == KEY_ENTER) return 1;
        if (key == KEY_ESC) return 0;
    }
}

/* Man hinh chon chuong. Tra ve chi so chuong (0..19) hoac -1 neu quay lai. */
static int chapterSelect(int sel) {
    clearScreen();
    showCursor(0);
    for (;;) {
        drawChapterSelect(sel);
        int key = readKey(0);
        drawStoryNotice("", 7);
        if (key == KEY_UP) { sel = (sel + STORY_CHAPTERS - 1) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (key == KEY_DOWN) { sel = (sel + 1) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (key == KEY_LEFT) { sel = (sel / 5 * 5 + STORY_CHAPTERS - 5) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (key == KEY_RIGHT) { sel = (sel / 5 * 5 + 5) % STORY_CHAPTERS; soundPlay(SND_MENU); }
        else if (key == KEY_ENTER) {
            if (storyUnlocked(sel)) return sel;
            soundPlay(SND_ERROR);
            drawStoryNotice(tr(S_STORY_LOCKED), 12);
        }
        else if (key == KEY_ESC) return -1;
    }
}

/* Chay 1 doan hoi thoai: moi cau hien dan tung chu (bam phim bat ky de hien het ngay),
 * Enter / Space sang cau tiep. Esc bo qua phan con lai (dung o cau cuoi).
 * Chan dung ben phai la nguoi noi gan nhat (khong phai nguoi choi), mac dinh la doi thu. */
static void playDialogue(int opponent, const StoryLine *lines, int n) {
    /* nguoi ben phai luc bat dau: nguoi noi dau tien khong phai minh (khong co thi la doi thu) */
    int right = opponent;
    for (int i = 0; i < n; i++)
        if (lines[i].who > CH_YOU && lines[i].who < CH_COUNT) { right = lines[i].who; break; }

    int lastSpeaker = -2, lastRight = -1, skip = 0;
    for (int i = 0; i < n; i++) {
        int who = lines[i].who;
        if (who > CH_YOU && who < CH_COUNT) right = who;
        int last = i == n - 1;
        if (skip && !last) continue;                  /* Esc: nhay toi cau cuoi */
        if (who != lastSpeaker || right != lastRight) {
            drawStoryCast(right, who);
            lastSpeaker = who;
            lastRight = right;
        }
        const char *text = storyText(lines[i].text);
        int total = utf8Width(text), shown = skip ? total : 0;
        drawStoryHelp(tr(S_HELP_DIALOG));
        while (_kbhit()) _getch();                    /* bo phim bam thua */
        while (shown < total) {                       /* hieu ung go chu */
            drawStoryLine(who, text, shown, i + 1, n);
            Sleep(TYPE_DELAY_MS);
            shown += 1;
            if (_kbhit()) {                            /* bam phim: hien het cau ngay */
                int key = readKey(0);
                shown = total;
                if (key == KEY_ESC) skip = 1;
            }
        }
        drawStoryLine(who, text, total, i + 1, n);
        if (last) break;                               /* cau cuoi: man hinh goi se hoi tiep */
        if (skip) continue;
        for (;;) {
            int key = readKey(0);
            if (key == KEY_ENTER || key == ' ') break;
            if (key == KEY_ESC) { skip = 1; break; }
        }
    }
}

/* Loi thoai truoc tran. Tra ve 1 = vao tran, 0 = quay lai danh sach chuong. */
static int storyIntro(int idx) {
    const Chapter *ch = storyGet(idx);
    drawStoryFrame(idx, NULL, 0, NULL);
    drawStoryCast(ch->opponent, CH_NARRATOR);
    playDialogue(ch->opponent, ch->intro, storyLineCount(ch->intro, STORY_INTRO_LINES));
    drawStoryHelp(tr(S_HELP_STORY_INTRO));
    return waitEnterEsc();
}

/* Dau 1 tran cua chuong idx. Ket qua nam trong storyResult. */
static void storyPlay(int idx) {
    const Chapter *ch = storyGet(idx);
    resetSession();                             /* nguoi choi (X) lay ten tu Cai dat */
    snprintf(session.name[playerIndex(AI_MARK)], NAME_LEN, "%s", storyCharName(ch->opponent));
    aiLevel = ch->aiLevel;
    timeLimitSec = ch->timeLimit;
    storyChapter = idx + 1;
    storyResult = RES_NONE;
    soundPlay(SND_START);
    startGame();
    gameLoop();
    storyChapter = 0;
}

/* Loi thoai sau tran. Tra ve chuong se dau tiep (idx: dau lai, idx+1: chuong sau),
 * -1 = ve danh sach chuong. *won = 1 neu vua thang chuong nay. */
static int storyOutro(int idx, int *won) {
    const Chapter *ch = storyGet(idx);
    const int last = idx == STORY_CHAPTERS - 1;
    StoryLine lines[STORY_WIN_LINES + 1];
    int n = 0;
    *won = storyResult == (AI_MARK == 1 ? RES_O_WIN : RES_X_WIN);
    if (storyResult == RES_DRAW) {
        lines[n].who = CH_NARRATOR;
        lines[n].text.vi = trIn(LANG_VI, S_STORY_DRAW);
        lines[n++].text.en = trIn(LANG_EN, S_STORY_DRAW);
    } else {
        const StoryLine *src = *won ? ch->win : ch->lose;
        int cnt = storyLineCount(src, *won ? STORY_WIN_LINES : STORY_LOSE_LINES);
        for (int k = 0; k < cnt; k++) lines[n++] = src[k];
        if (n == 0) {
            StrId g = *won ? S_STORY_GENERIC_WIN : S_STORY_GENERIC_LOSE;
            lines[n].who = CH_NARRATOR;
            lines[n].text.vi = trIn(LANG_VI, g);
            lines[n++].text.en = trIn(LANG_EN, g);
        }
    }
    if (*won) {
        storyMarkWon(idx);
        storySave();
        if (last) {                                    /* ket thuc cot truyen */
            lines[n].who = CH_NARRATOR;
            lines[n].text.vi = trIn(LANG_VI, S_STORY_FINAL);
            lines[n++].text.en = trIn(LANG_EN, S_STORY_FINAL);
        }
    }
    const char *result = tr(*won ? S_STORY_RESULT_WIN : (storyResult == RES_DRAW ? S_STORY_RESULT_DRAW : S_STORY_RESULT_LOSE));
    int color = *won ? 10 : (storyResult == RES_DRAW ? 14 : 12);
    char sub[100] = "";
    if (*won && !last) snprintf(sub, sizeof sub, tr(S_STORY_UNLOCKED), idx + 2);
    drawStoryFrame(idx, result, color, sub);
    drawStoryCast(ch->opponent, CH_NARRATOR);
    playDialogue(ch->opponent, lines, n);
    drawStoryHelp(tr(*won ? (last ? S_HELP_STORY_DONE : S_HELP_STORY_WIN) : S_HELP_STORY_LOSE));
    if (!waitEnterEsc() || (*won && last)) return -1;
    return *won ? idx + 1 : idx;
}

/* Che do cot truyen: chon chuong -> loi thoai -> tran dau -> loi thoai -> ... */
static void storyMenu(void) {
    storyLoad();
    int sel = storyCleared() < STORY_CHAPTERS ? storyCleared() : STORY_CHAPTERS - 1;
    for (;;) {
        int idx = chapterSelect(sel);
        if (idx < 0) return;
        sel = idx;
        int showIntro = 1;
        for (;;) {
            if (showIntro && !storyIntro(idx)) break;
            storyPlay(idx);
            if (storyResult == RES_NONE) break;          /* bo tran giua chung */
            int won;
            int next = storyOutro(idx, &won);
            if (won && idx + 1 < STORY_CHAPTERS) sel = idx + 1;
            if (next < 0) break;
            showIntro = next != idx;                     /* dau lai: vao tran ngay, khong doc lai loi thoai */
            idx = next;
        }
    }
}

void mainMenu(void) {
    for (;;) {
        /* tao lai moi lan: ngon ngu co the vua doi trong Cai dat */
        const char *const items[] = { tr(S_MENU_NEW), tr(S_MENU_STORY), tr(S_MENU_LOAD), tr(S_MENU_HISTORY),
                                      tr(S_MENU_SETTINGS), tr(S_MENU_EXIT) };
        switch (runMenu("C A R O", items, 6)) {
            case 0: newGameMenu(); break;
            case 1: storyMenu(); break;
            case 2: loadFromMenu(); break;
            case 3: historyScreen(); break;
            case 4: settingsScreen(); break;
            default: return;
        }
    }
}

void out(void) {
    soundStop();
    setColor(7, 0);
    clearScreen();
    showCursor(1);
}
