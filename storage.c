#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS /* Visual Studio: bo canh bao fopen/sscanf */
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include "storage.h"
#include "ai.h"
#include "utf8.h"
#include "lang.h"
#include "story.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#endif

HistoryEntry history[MAX_HISTORY];
int historyCount;

/* ---------------- tien ich ---------------- */

/* Doc 1 dong, bo ky tu xuong dong. Tra ve 0 neu het file. */
static int readLine(FILE *f, char *buf, int cap) {
    if (!fgets(buf, cap, f)) return 0;
    size_t n = strlen(buf);
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = '\0';
    return 1;
}

/* Ten hop le (UTF-8, co the co dau): giu ky tu in duoc; bo ky tu dieu khien, '|' (dau phan
 * cach trong file lich su), dau thanh roi (to hop), byte sai UTF-8; cat khoang trang hai dau;
 * toi da NAME_CHARS ky tu. Ten rong -> "Người chơi". */
void sanitizeName(char *dst, const char *src) {
    char tmp[NAME_LEN];
    size_t n = 0;
    int chars = 0;
    unsigned cp;
    for (int k; chars < NAME_CHARS && (k = utf8Decode(src, &cp)) > 0; src += k) {
        if (cp < 32 || cp == 127 || cp == '|' || cp == UTF8_BAD || (cp >= 0x80 && cp < 0xA0)
            || (cp >= 0x300 && cp <= 0x36F) || cp > 0xFFFF)
            continue;
        if (chars == 0 && cp == ' ') continue;          /* cat khoang trang dau */
        n += (size_t)utf8Encode(cp, tmp + n);
        chars++;
    }
    while (n > 0 && tmp[n - 1] == ' ') n--;             /* cat khoang trang cuoi */
    tmp[n] = '\0';
    if (n == 0) snprintf(dst, NAME_LEN, "%s", tr(S_DEFAULT_PLAYER));
    else snprintf(dst, NAME_LEN, "%s", tmp);
}

/* Dat ten cho nguoi choi idx (0 = X, 1 = O) trong van dau hien tai.
 * - Bo trong / chi co khoang trang  -> giu ten cu (NAME_KEPT)
 * - Trung ten nguoi con lai (khong phan biet hoa thuong) -> tu choi, giu ten cu (NAME_DUPLICATE)
 * - Con lai: lam sach bang sanitizeName roi luu vao session (NAME_OK) */
int setPlayerName(int idx, const char *typed) {
    char clean[NAME_LEN];
    const char *p = typed ? typed : "";
    while (*p == ' ') p++;
    if (*p == '\0') return NAME_KEPT;
    sanitizeName(clean, p);
    if (utf8EqualNoCase(clean, session.name[1 - idx])) return NAME_DUPLICATE;   /* "ÂN" == "ân" */
    snprintf(session.name[idx], NAME_LEN, "%s", clean);
    return NAME_OK;
}

/* So sanh khong phan biet hoa/thuong (Windows khong phan biet ten file). */
static int sameNoCase(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        int ca = tolower((unsigned char)a[i]), cb = tolower((unsigned char)b[i]);
        if (ca != cb) return 0;
        if (ca == '\0') return 1;
    }
    return 1;
}

static int hasSaveExt(const char *name) {
    size_t len = strlen(name), ext = strlen(SAVE_EXT);
    return len > ext && sameNoCase(name + len - ext, SAVE_EXT, ext + 1);
}

/* Ten thiet bi cua Windows (CON, NUL, COM1...) khong duoc dung lam ten file. */
static int reservedBase(const char *name) {
    static const char *const R[] = { "CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$" };
    char base[FILE_NAME_LEN];
    size_t n = 0;
    while (name[n] && name[n] != '.' && n < sizeof base - 1) { base[n] = name[n]; n++; }
    base[n] = '\0';
    for (size_t k = 0; k < sizeof R / sizeof R[0]; k++)
        if (strlen(R[k]) == n && sameNoCase(base, R[k], n)) return 1;
    if (n == 4 && (sameNoCase(base, "COM", 3) || sameNoCase(base, "LPT", 3)) && isdigit((unsigned char)base[3]))
        return 1;
    return 0;
}

int normalizeFileName(char *name, size_t cap) {
    /* Bo khoang trang / dau cham o cuoi (Windows tu cat di, de gay nham ten) */
    size_t len = strlen(name);
    while (len > 0 && (name[len - 1] == '.' || name[len - 1] == ' ')) name[--len] = '\0';
    /* Luon ket thuc bang .caro de khong the ghi de file khac (vd: caro_settings.cfg) */
    if (!hasSaveExt(name)) {
        if (len + strlen(SAVE_EXT) + 1 > cap) return 0;
        strcat(name, SAVE_EXT);
    }
    if (strlen(name) <= strlen(SAVE_EXT)) return 0;  /* chi co ".caro" */
    if (name[0] == '.') return 0;                     /* file an / ten rong */
    if (reservedBase(name)) return 0;
    return 1;
}

int fileExists(const char *name) {
    FILE *f = fopen(name, "r");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int cmpNames(const void *a, const void *b) {
    return strcmp((const char *)a, (const char *)b);
}

int listSaves(FileName *names, int max) {
    int n = 0;
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("*" SAVE_EXT, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        /* kiem tra lai duoi file: mau "*.caro" cua Windows co the khop ca ten 8.3 */
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && hasSaveExt(fd.cFileName) &&
            strlen(fd.cFileName) < FILE_NAME_LEN && n < max) {
            snprintf(names[n++], FILE_NAME_LEN, "%s", fd.cFileName);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    size_t ext = strlen(SAVE_EXT);
    DIR *d = opendir(".");
    if (!d) return 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        size_t len = strlen(e->d_name);
        if (len > ext && len < FILE_NAME_LEN && hasSaveExt(e->d_name) && n < max)
            snprintf(names[n++], FILE_NAME_LEN, "%s", e->d_name);
    }
    closedir(d);
#endif
    qsort(names, (size_t)n, FILE_NAME_LEN, cmpNames);
    return n;
}

/* ---------------- luu / tai van ----------------
 * Dinh dang text de de kiem tra bang Notepad:
 *   CARO-SAVE 1
 *   size 12
 *   p1 <ten X>
 *   p2 <ten O>
 *   wins <X> <O>
 *   draws <n>
 *   elapsed <giay>
 *   cursor <dong> <cot>
 *   mode <0..3>         (0 = 2 nguoi, 1 = may De, 2 = may Trung binh, 3 = may Kho;
 *                        file cu khong co dong nay -> coi la 2 nguoi)
 *   clock <gioi han giay> <ms con lai cua X> <ms con lai cua O>
 *                        (300/600/900; file cu khong co -> 10 phut, ca 2 ben day gio)
 *   board
 *   <12 dong, moi dong 12 so: 0 trong, 1 = X, -1 = O>
 * Luot di va so nuoc di duoc suy ra tu ban co khi tai (nen khong the sai lech).
 */
int saveGame(const char *file) {
    FILE *f = fopen(file, "w");
    if (!f) return SAVE_ERR_IO;
    fprintf(f, "CARO-SAVE 1\n");
    fprintf(f, "size %d\n", BOARD_SIZE);
    fprintf(f, "p1 %s\n", session.name[0]);
    fprintf(f, "p2 %s\n", session.name[1]);
    fprintf(f, "wins %d %d\n", session.wins[0], session.wins[1]);
    fprintf(f, "draws %d\n", session.draws);
    fprintf(f, "elapsed %d\n", clockElapsed());
    fprintf(f, "cursor %d %d\n", currX, currY);
    fprintf(f, "mode %d\n", aiLevel);
    /* luc luu dong ho dang dung (control da tam dung) nen thoi diem truyen vao khong anh huong */
    fprintf(f, "clock %d %ld %ld\n", timeLimitSec, turnClockLeftMs(0, 0), turnClockLeftMs(1, 0));
    fprintf(f, "board\n");
    for (int i = 0; i < BOARD_SIZE; i++)
        for (int j = 0; j < BOARD_SIZE; j++)
            fprintf(f, "%d%c", chessBoard[i][j].mark, j == BOARD_SIZE - 1 ? '\n' : ' ');
    if (ferror(f)) { fclose(f); return SAVE_ERR_IO; }
    return fclose(f) == 0 ? SAVE_OK : SAVE_ERR_IO;
}

int loadGame(const char *file) {
    FILE *f = fopen(file, "r");
    if (!f) return SAVE_ERR_IO;

    char line[256];
    int size = 0, elapsed = 0, cr = 0, cc = 0, mode = AI_NONE;
    int limit = TIME_DEFAULT;
    long leftX = TIME_DEFAULT * 1000L, leftO = TIME_DEFAULT * 1000L;
    int marks[BOARD_SIZE][BOARD_SIZE];
    Session s;
    memset(&s, 0, sizeof s);
    int ok = 1;

    ok = ok && readLine(f, line, sizeof line) && strcmp(line, "CARO-SAVE 1") == 0;
    ok = ok && readLine(f, line, sizeof line) && sscanf(line, "size %d", &size) == 1 && size == BOARD_SIZE;
    ok = ok && readLine(f, line, sizeof line) && strncmp(line, "p1 ", 3) == 0;
    if (ok) sanitizeName(s.name[0], line + 3);
    ok = ok && readLine(f, line, sizeof line) && strncmp(line, "p2 ", 3) == 0;
    if (ok) sanitizeName(s.name[1], line + 3);
    ok = ok && readLine(f, line, sizeof line) && sscanf(line, "wins %d %d", &s.wins[0], &s.wins[1]) == 2;
    ok = ok && readLine(f, line, sizeof line) && sscanf(line, "draws %d", &s.draws) == 1;
    ok = ok && readLine(f, line, sizeof line) && sscanf(line, "elapsed %d", &elapsed) == 1;
    ok = ok && readLine(f, line, sizeof line) && sscanf(line, "cursor %d %d", &cr, &cc) == 2;
    ok = ok && readLine(f, line, sizeof line);
    if (ok && strncmp(line, "mode ", 5) == 0) {                /* dong "mode" la tuy chon */
        ok = sscanf(line, "mode %d", &mode) == 1 && mode >= AI_NONE && mode <= AI_HARD;
        ok = ok && readLine(f, line, sizeof line);
    }
    if (ok && strncmp(line, "clock ", 6) == 0) {               /* dong "clock" la tuy chon */
        ok = sscanf(line, "clock %d %ld %ld", &limit, &leftX, &leftO) == 3
             && (limit == TIME_5_MIN || limit == TIME_10_MIN || limit == TIME_15_MIN)
             && leftX > 0 && leftO > 0 && leftX <= limit * 1000L && leftO <= limit * 1000L;
        ok = ok && readLine(f, line, sizeof line);
    }
    ok = ok && strcmp(line, "board") == 0;
    for (int i = 0; ok && i < BOARD_SIZE; i++) {
        ok = readLine(f, line, sizeof line);
        const char *p = line;
        for (int j = 0; ok && j < BOARD_SIZE; j++) {
            char *end;
            long v = strtol(p, &end, 10);
            if (end == p) ok = 0;
            else { marks[i][j] = (int)v; p = end; }
        }
    }
    fclose(f);
    if (!ok) return SAVE_ERR_FORMAT;
    s.games = s.wins[0] + s.wins[1] + s.draws;
    if (loadState(marks, cr, cc, &s, elapsed) != 0) return SAVE_ERR_FORMAT;
    aiLevel = mode;                 /* chi doi che do va dong ho khi tai thanh cong */
    turnClockSet(limit, leftX, leftO);
    return SAVE_OK;
}

/* ---------------- luu / tai van giao dien do hoa (CARO-SAVE 2) ---------------- */

int saveBoardGame(const char *file, const GameSave *g) {
    if (g->rows < WIN_LEN || g->cols < WIN_LEN || g->rows > SAVE_MAX_SIDE || g->cols > SAVE_MAX_SIDE)
        return SAVE_ERR_FORMAT;
    if (g->histCount < 0 || g->histCount > g->rows * g->cols) return SAVE_ERR_FORMAT;
    FILE *f = fopen(file, "w");
    if (!f) return SAVE_ERR_IO;
    fprintf(f, "CARO-SAVE 2\n");
    fprintf(f, "size %d %d\n", g->rows, g->cols);
    fprintf(f, "arena %d\n", g->arena);
    fprintf(f, "p1 %s\n", g->name[0]);
    fprintf(f, "p2 %s\n", g->name[1]);
    fprintf(f, "wins %d %d\n", g->wins[0], g->wins[1]);
    fprintf(f, "draws %d\n", g->draws);
    fprintf(f, "elapsed %d\n", g->elapsed);
    fprintf(f, "cursor %d %d\n", g->curR, g->curC);
    fprintf(f, "mode %d\n", g->mode);
    fprintf(f, "clock %d %ld %ld\n", g->limit, g->left[0], g->left[1]);
    if (g->finished) fprintf(f, "status 1 %d %d\n", g->result, g->timeout ? 1 : 0);
    else fprintf(f, "status 0 %d 0\n", RES_NONE);
    if (g->storyChapter > 0 && g->storyChapter <= STORY_CHAPTERS)
        fprintf(f, "story %d\n", g->storyChapter);
    if (g->hasChars && g->chars[0] >= 0 && g->chars[0] < CH_COUNT && g->chars[1] >= 0 && g->chars[1] < CH_COUNT)
        fprintf(f, "chars %d %d\n", g->chars[0], g->chars[1]);
    if (g->exactFive) fprintf(f, "exact5 1\n");
    if (g->histCount > 0) {
        fprintf(f, "history %d\n", g->histCount);
        for (int k = 0; k < g->histCount; k++)
            fprintf(f, "%d %d %ld %ld\n", (int)g->histR[k], (int)g->histC[k], g->histLeft[k][0], g->histLeft[k][1]);
    }
    fprintf(f, "board\n");
    for (int i = 0; i < g->rows; i++)
        for (int j = 0; j < g->cols; j++)
            fprintf(f, "%d%c", g->cell[i][j], j == g->cols - 1 ? '\n' : ' ');
    if (ferror(f)) { fclose(f); return SAVE_ERR_IO; }
    return fclose(f) == 0 ? SAVE_OK : SAVE_ERR_IO;
}

/* Quan `mark` (1 hoac -1) co hang thang tren ban co? exactFive = 1: chi dung WIN_LEN quan. */
static int saveHasWin(const GameSave *g, int mark, int exactFive) {
    static const int D[4][2] = { { 0, 1 }, { 1, 0 }, { 1, 1 }, { 1, -1 } };
    for (int i = 0; i < g->rows; i++)
        for (int j = 0; j < g->cols; j++) {
            if (g->cell[i][j] != mark) continue;
            for (int d = 0; d < 4; d++) {
                int pr = i - D[d][0], pc = j - D[d][1];
                if (pr >= 0 && pc >= 0 && pr < g->rows && pc < g->cols && g->cell[pr][pc] == mark)
                    continue;                           /* chi dem tu dau day */
                int k = 1;
                for (;;) {
                    int r = i + D[d][0] * k, c = j + D[d][1] * k;
                    if (r < 0 || c < 0 || r >= g->rows || c >= g->cols || g->cell[r][c] != mark) break;
                    k++;
                }
                if (exactFive ? (k == WIN_LEN) : (k >= WIN_LEN)) return 1;
            }
        }
    return 0;
}

/* Kiem tra lich su nuoc di (neu co): phai khop tung nuoc X, O, X... voi trang thai ban co. */
static int saveHistoryMatches(const GameSave *s, int total) {
    if (s->histCount == 0) return 1;
    if (s->histCount != total) return 0;
    signed char sim[SAVE_MAX_SIDE][SAVE_MAX_SIDE];
    memset(sim, 0, sizeof sim);
    for (int k = 0; k < s->histCount; k++) {
        int r = s->histR[k], c = s->histC[k];
        if (r < 0 || c < 0 || r >= s->rows || c >= s->cols || sim[r][c] != 0) return 0;
        sim[r][c] = (k % 2 == 0) ? 1 : -1;
    }
    for (int i = 0; i < s->rows; i++)
        for (int j = 0; j < s->cols; j++)
            if (sim[i][j] != s->cell[i][j]) return 0;
    return 1;
}

int loadBoardGame(const char *file, GameSave *g) {
    FILE *f = fopen(file, "r");
    if (!f) return SAVE_ERR_IO;
    char line[256];
    GameSave s;
    memset(&s, 0, sizeof s);
    s.arena = -1;
    s.mode = AI_NONE;
    s.limit = TIME_DEFAULT;
    s.left[0] = s.left[1] = TIME_DEFAULT * 1000L;
    s.result = RES_NONE;
    int ok = readLine(f, line, sizeof line);
    if (ok && strcmp(line, "CARO-SAVE 1") == 0) s.version = 1;
    else if (ok && strcmp(line, "CARO-SAVE 2") == 0) s.version = 2;
    else ok = 0;
    ok = ok && readLine(f, line, sizeof line);
    if (ok && s.version == 1) {
        ok = sscanf(line, "size %d", &s.rows) == 1 && s.rows == BOARD_SIZE;
        s.cols = s.rows;
    } else if (ok) {
        ok = sscanf(line, "size %d %d", &s.rows, &s.cols) == 2 && s.rows >= WIN_LEN && s.cols >= WIN_LEN
             && s.rows <= SAVE_MAX_SIDE && s.cols <= SAVE_MAX_SIDE;
        ok = ok && readLine(f, line, sizeof line) && sscanf(line, "arena %d", &s.arena) == 1 && s.arena >= 0 && s.arena <= 3;
    }
    ok = ok && readLine(f, line, sizeof line) && strncmp(line, "p1 ", 3) == 0;
    if (ok) sanitizeName(s.name[0], line + 3);
    ok = ok && readLine(f, line, sizeof line) && strncmp(line, "p2 ", 3) == 0;
    if (ok) sanitizeName(s.name[1], line + 3);
    ok = ok && readLine(f, line, sizeof line) && sscanf(line, "wins %d %d", &s.wins[0], &s.wins[1]) == 2
         && s.wins[0] >= 0 && s.wins[1] >= 0;
    ok = ok && readLine(f, line, sizeof line) && sscanf(line, "draws %d", &s.draws) == 1 && s.draws >= 0;
    ok = ok && readLine(f, line, sizeof line) && sscanf(line, "elapsed %d", &s.elapsed) == 1 && s.elapsed >= 0;
    ok = ok && readLine(f, line, sizeof line) && sscanf(line, "cursor %d %d", &s.curR, &s.curC) == 2;
    ok = ok && readLine(f, line, sizeof line);
    if (ok && strncmp(line, "mode ", 5) == 0) {
        ok = sscanf(line, "mode %d", &s.mode) == 1 && s.mode >= AI_NONE && s.mode <= AI_HARD;
        ok = ok && readLine(f, line, sizeof line);
    }
    if (ok && strncmp(line, "clock ", 6) == 0) {
        ok = sscanf(line, "clock %d %ld %ld", &s.limit, &s.left[0], &s.left[1]) == 3
             && (s.limit == TIME_5_MIN || s.limit == TIME_10_MIN || s.limit == TIME_15_MIN)
             && s.left[0] >= 0 && s.left[1] >= 0 && s.left[0] <= s.limit * 1000L && s.left[1] <= s.limit * 1000L;
        ok = ok && readLine(f, line, sizeof line);
    }
    /* Cac dong mo rong tuy chon (file cu khong co van doc duoc): status, story, chars, exact5, history */
    while (ok && strcmp(line, "board") != 0) {
        if (strncmp(line, "status ", 7) == 0) {
            int fin = 0, res = RES_NONE, to = 0;
            ok = sscanf(line, "status %d %d %d", &fin, &res, &to) == 3
                 && (fin == 0 || fin == 1) && (to == 0 || to == 1)
                 && (res == RES_NONE || res == RES_X_WIN || res == RES_O_WIN || res == RES_DRAW);
            if (ok) { s.finished = fin; s.result = res; s.timeout = to; }
        } else if (strncmp(line, "story ", 6) == 0) {
            int ch = 0;
            ok = sscanf(line, "story %d", &ch) == 1 && ch >= 0 && ch <= STORY_CHAPTERS;
            if (ok) s.storyChapter = ch;
        } else if (strncmp(line, "chars ", 6) == 0) {
            int c0 = 0, c1 = 0;
            ok = sscanf(line, "chars %d %d", &c0, &c1) == 2 && c0 >= 0 && c0 < CH_COUNT && c1 >= 0 && c1 < CH_COUNT;
            if (ok) { s.hasChars = 1; s.chars[0] = c0; s.chars[1] = c1; }
        } else if (strncmp(line, "exact5 ", 7) == 0) {
            int ex = 0;
            ok = sscanf(line, "exact5 %d", &ex) == 1 && (ex == 0 || ex == 1);
            if (ok) s.exactFive = ex;
        } else if (strncmp(line, "history ", 8) == 0) {
            int cnt = 0;
            ok = sscanf(line, "history %d", &cnt) == 1 && cnt >= 0 && cnt <= s.rows * s.cols;
            for (int k = 0; ok && k < cnt; k++) {
                int r = 0, c = 0;
                long lx = 0, lo = 0;
                ok = readLine(f, line, sizeof line);
                int got = ok ? sscanf(line, "%d %d %ld %ld", &r, &c, &lx, &lo) : 0;
                ok = ok && (got == 2 || got == 4) && r >= 0 && r < s.rows && c >= 0 && c < s.cols;
                if (ok) {
                    s.histR[k] = (short)r;
                    s.histC[k] = (short)c;
                    s.histLeft[k][0] = got == 4 && lx >= 0 ? lx : 0;
                    s.histLeft[k][1] = got == 4 && lo >= 0 ? lo : 0;
                }
            }
            if (ok) s.histCount = cnt;
        } else {
            ok = 0;
        }
        ok = ok && readLine(f, line, sizeof line);
    }
    ok = ok && strcmp(line, "board") == 0;
    int nx = 0, no = 0;
    for (int i = 0; ok && i < s.rows; i++) {
        ok = readLine(f, line, sizeof line);
        const char *p = line;
        for (int j = 0; ok && j < s.cols; j++) {
            char *end;
            long v = strtol(p, &end, 10);
            if (end == p || v < -1 || v > 1) ok = 0;
            else { s.cell[i][j] = (signed char)v; p = end; nx += v == 1; no += v == -1; }
        }
    }
    fclose(f);
    /* Kiem tra tinh hop le cua trang thai van co */
    ok = ok && (nx == no || nx == no + 1) && saveHistoryMatches(&s, nx + no);
    if (ok && !s.finished) {
        /* Van chua xong: con gio cho ca 2 ben, chua day ban, chua ai du 5 */
        ok = s.left[0] > 0 && s.left[1] > 0
             && nx + no < s.rows * s.cols
             && !saveHasWin(&s, 1, s.exactFive) && !saveHasWin(&s, -1, s.exactFive);
        s.result = RES_NONE;
        s.timeout = 0;
    } else if (ok && s.finished) {
        /* Van da xong: ket qua phai phu hop voi ban co (hoac het gio) */
        if (s.timeout) {
            ok = (s.result == RES_X_WIN || s.result == RES_O_WIN);
        } else if (s.result == RES_X_WIN) {
            ok = saveHasWin(&s, 1, s.exactFive);
        } else if (s.result == RES_O_WIN) {
            ok = saveHasWin(&s, -1, s.exactFive);
        } else if (s.result == RES_DRAW) {
            ok = (nx + no == s.rows * s.cols)
                 && !saveHasWin(&s, 1, s.exactFive) && !saveHasWin(&s, -1, s.exactFive);
        } else {
            ok = 0;
        }
    }
    if (!ok) return SAVE_ERR_FORMAT;
    s.moves = nx + no;
    s.turn = nx == no ? 1 : -1;
    if (s.curR < 0 || s.curR >= s.rows) s.curR = s.rows / 2;
    if (s.curC < 0 || s.curC >= s.cols) s.curC = s.cols / 2;
    *g = s;
    return SAVE_OK;
}

/* ---------------- lich su ----------------
 * Moi dong:  YYYY-MM-DD HH:MM|ketqua|ten X|ten O|so nuoc|so giay
 */
int historyAppend(int result) {
    return historyAppendEntry(result, session.name[0], session.name[1], totalMoves, clockElapsed());
}

int historyAppendEntry(int result, const char *nameX, const char *nameO, int moves, int seconds) {
    char when[32];
    time_t now = time(NULL);
    struct tm *tmv = localtime(&now);
    if (tmv) strftime(when, sizeof when, "%Y-%m-%d %H:%M", tmv);
    else snprintf(when, sizeof when, "0000-00-00 00:00");

    FILE *f = fopen(HISTORY_FILE, "a");
    if (!f) return SAVE_ERR_IO;
    fprintf(f, "%s|%d|%s|%s|%d|%d\n", when, result, nameX, nameO, moves, seconds);
    return fclose(f) == 0 ? SAVE_OK : SAVE_ERR_IO;
}

int historyLoad(void) {
    historyCount = 0;
    FILE *f = fopen(HISTORY_FILE, "r");
    if (!f) return 0;
    char line[256];
    while (readLine(f, line, sizeof line)) {
        HistoryEntry e;
        memset(&e, 0, sizeof e);
        if (sscanf(line, "%16[^|]|%d|%60[^|]|%60[^|]|%d|%d", e.when, &e.result,
                   e.name[0], e.name[1], &e.moves, &e.seconds) != 6)
            continue;                                   /* bo qua dong hong */
        if (e.result != RES_X_WIN && e.result != RES_O_WIN && e.result != RES_DRAW) continue;
        if (historyCount == MAX_HISTORY) {              /* day: bo van cu nhat */
            memmove(&history[0], &history[1], sizeof(HistoryEntry) * (MAX_HISTORY - 1));
            historyCount--;
        }
        history[historyCount++] = e;
    }
    fclose(f);
    return historyCount;
}

int historyClear(void) {
    FILE *f = fopen(HISTORY_FILE, "w");
    historyCount = 0;
    if (!f) return SAVE_ERR_IO;
    return fclose(f) == 0 ? SAVE_OK : SAVE_ERR_IO;
}

/* ---------------- cai dat ---------------- */
void settingsLoad(void) {
    FILE *f = fopen(SETTINGS_FILE, "r");
    if (!f) return;                                     /* dung gia tri mac dinh */
    char line[256];
    while (readLine(f, line, sizeof line)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char *key = line, *val = eq + 1;
        if (strcmp(key, "sound") == 0) settings.soundOn = atoi(val) != 0;
        else if (strcmp(key, "volume") == 0) {
            int v = atoi(val);
            settings.volume = v < 0 ? 0 : (v > 100 ? 100 : v);
        }
        else if (strcmp(key, "name1") == 0) sanitizeName(settings.name[0], val);
        else if (strcmp(key, "name2") == 0) sanitizeName(settings.name[1], val);
        else if (strcmp(key, "lang") == 0) settings.lang = langFromCode(val);
    }
    fclose(f);
}

int settingsSave(void) {
    FILE *f = fopen(SETTINGS_FILE, "w");
    if (!f) return SAVE_ERR_IO;
    fprintf(f, "sound=%d\nvolume=%d\nname1=%s\nname2=%s\nlang=%s\n", settings.soundOn, settings.volume,
            settings.name[0], settings.name[1], langCode(settings.lang));
    return fclose(f) == 0 ? SAVE_OK : SAVE_ERR_IO;
}

void settingsSetLanguage(int lang) {
    int from = settings.lang;
    int to = lang == LANG_EN ? LANG_EN : LANG_VI;
    for (int k = 0; k < 2; k++) {
        StrId def = k == 0 ? S_DEFAULT_PLAYER1 : S_DEFAULT_PLAYER2;
        if (strcmp(settings.name[k], trIn(from, def)) == 0)
            snprintf(settings.name[k], NAME_LEN, "%s", trIn(to, def));
    }
    settings.lang = to;
    langSet(to);
}
