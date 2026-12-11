/* Kiem thu phan logic (model + storage + sound + video), KHONG can man hinh console.
 * Bien dich va chay tu thu muc du an:
 *   gcc -std=c99 -Wall -Wextra -I. tests/test_logic.c model.c storage.c sound.c ai.c utf8.c lang.c story.c avatar.c board.c video.c -o test_logic.exe -lwinmm -lgdi32
 *   test_logic.exe
 */
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <stdio.h>
#include <string.h>
#include "model.h"
#include "storage.h"
#include "sound.h"
#include "ai.h"
#include "utf8.h"
#include "lang.h"
#include "story.h"
#include "board.h"
#include "avatar.h"
#include "video.h"
#include "view.h"   /* chi lay hang so man hinh (SCREEN_W, HUD_W) */
#include <stdlib.h>

static int failed = 0, passed = 0;
#define CHECK(cond) do { if (cond) passed++; else { failed++; \
    printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

/* Danh quan t tai (r, c) giong nhu nguoi choi bam Enter. */
static void play(int r, int c, int t) {
    currX = r; currY = c; turn = t;
    checkLegalEnter(t);
}

static void testWinLines(void) {
    printf("checkWin / testBoard\n");
    /* ngang sat mep phai */
    resetData();
    for (int c = 7; c < 12; c++) play(11, c, 1);
    CHECK(checkWin(1) == 1 && winCount == 5);
    CHECK(testBoard() == RES_X_WIN);

    /* doc sat mep tren, quan O */
    resetData();
    for (int r = 0; r < 5; r++) play(r, 0, -1);
    CHECK(checkWin(-1) == -1);
    CHECK(testBoard() == RES_O_WIN);

    /* cheo \ ket thuc o goc duoi phai */
    resetData();
    for (int k = 7; k < 12; k++) play(k, k, 1);
    CHECK(checkWin(1) == 1);

    /* cheo / tu goc tren phai */
    resetData();
    for (int k = 0; k < 5; k++) play(k, 11 - k, 1);
    CHECK(checkWin(1) == 1);
    CHECK(winX[0] == 0 && winY[0] == 11 && winX[4] == 4 && winY[4] == 7);

    /* nuoc cuoi danh vao giua day */
    resetData();
    play(5, 1, 1); play(5, 2, 1); play(5, 4, 1); play(5, 5, 1);
    CHECK(checkWin(1) == 0);
    play(5, 3, 1);
    CHECK(checkWin(1) == 1 && winCount == 5);

    /* 4 quan khong thang; 6 quan van thang */
    resetData();
    for (int c = 0; c < 4; c++) play(0, c, 1);
    CHECK(checkWin(1) == 0 && winCount == 0);
    resetData();
    for (int c = 0; c < 6; c++) play(3, c, 1);
    CHECK(checkWin(1) == 1 && winCount == 6);

    /* bi xen quan khac */
    resetData();
    play(2, 0, 1); play(2, 1, 1); play(2, 2, -1); play(2, 3, 1); play(2, 4, 1); play(2, 5, 1);
    CHECK(checkWin(1) == 0);

    /* o da danh thi khong danh lai duoc */
    resetData();
    currX = 4; currY = 4;
    CHECK(checkLegalEnter(1) == 1);
    CHECK(checkLegalEnter(-1) == 0);
    CHECK(chessBoard[4][4].mark == 1 && totalMoves == 1);

    /* hoa: ban co day khong co 5 lien tiep */
    resetData();
    for (int i = 0; i < BOARD_SIZE; i++)
        for (int j = 0; j < BOARD_SIZE; j++)
            chessBoard[i][j].mark = ((j / 2 + i) % 2) ? 1 : -1;
    totalMoves = BOARD_SIZE * BOARD_SIZE;
    lastX = lastY = BOARD_SIZE - 1;
    turn = chessBoard[lastX][lastY].mark;
    CHECK(testBoard() == RES_DRAW);
}

static void testLoadState(void) {
    printf("loadState\n");
    int m[BOARD_SIZE][BOARD_SIZE];
    Session s;
    memset(&s, 0, sizeof s);
    strcpy(s.name[0], "A");
    strcpy(s.name[1], "B");
    s.wins[0] = 2; s.wins[1] = 1; s.draws = 1;

    memset(m, 0, sizeof m);
    m[0][0] = 1; m[0][1] = -1; m[1][1] = 1;
    CHECK(loadState(m, 99, -5, &s, 42) == 0);
    CHECK(turn == -1 && totalMoves == 3 && moveCount[0] == 2 && moveCount[1] == 1);
    CHECK(currX == BOARD_SIZE - 1 && currY == 0);        /* con tro bi kep vao ban co */
    CHECK(session.games == 4 && clockElapsed() == 42);

    memset(m, 0, sizeof m);
    m[0][0] = 2;
    CHECK(loadState(m, 0, 0, &s, 0) == 1);               /* gia tri la */

    memset(m, 0, sizeof m);
    m[0][0] = -1;
    CHECK(loadState(m, 0, 0, &s, 0) == 2);               /* O nhieu hon X */

    memset(m, 0, sizeof m);
    for (int c = 0; c < 5; c++) { m[0][c] = 1; m[5][c] = -1; }
    CHECK(loadState(m, 0, 0, &s, 0) == 4);               /* van da co nguoi thang */
}

static void testFileNames(void) {
    printf("normalizeFileName / sanitizeName\n");
    char n[FILE_NAME_LEN];
    strcpy(n, "van1");             CHECK(normalizeFileName(n, sizeof n) && strcmp(n, "van1.caro") == 0);
    strcpy(n, "van1.caro");        CHECK(normalizeFileName(n, sizeof n) && strcmp(n, "van1.caro") == 0);
    strcpy(n, "van1.CARO");        CHECK(normalizeFileName(n, sizeof n) && strcmp(n, "van1.CARO") == 0);
    strcpy(n, "caro_settings.cfg");CHECK(normalizeFileName(n, sizeof n) && strcmp(n, "caro_settings.cfg.caro") == 0);
    strcpy(n, "abc...");           CHECK(normalizeFileName(n, sizeof n) && strcmp(n, "abc.caro") == 0);
    strcpy(n, ".caro");            CHECK(!normalizeFileName(n, sizeof n));
    strcpy(n, "...");              CHECK(!normalizeFileName(n, sizeof n));
    strcpy(n, ".hidden");          CHECK(!normalizeFileName(n, sizeof n));
    strcpy(n, "con");              CHECK(!normalizeFileName(n, sizeof n));
    strcpy(n, "NUL.caro");         CHECK(!normalizeFileName(n, sizeof n));
    strcpy(n, "com1");             CHECK(!normalizeFileName(n, sizeof n));
    strcpy(n, "console");          CHECK(normalizeFileName(n, sizeof n));
    memset(n, 'a', FILE_BASE_MAX); n[FILE_BASE_MAX] = '\0';
    CHECK(normalizeFileName(n, sizeof n) && strlen(n) == FILE_BASE_MAX + 5);

    char d[NAME_LEN];
    sanitizeName(d, "  Lan|Anh  ");  CHECK(strcmp(d, "LanAnh") == 0);
    sanitizeName(d, "   ");          CHECK(strcmp(d, "Người chơi") == 0);
    sanitizeName(d, "123456789012345678901234567890");
    CHECK(strlen(d) == NAME_CHARS && utf8Width(d) == NAME_CHARS);
    /* ten tieng Viet co dau: giu nguyen, cat theo KY TU (khong cat doi 1 chu) */
    sanitizeName(d, "  Nguyễn Thị Ánh  ");  CHECK(strcmp(d, "Nguyễn Thị Ánh") == 0);
    sanitizeName(d, "Đặng Thị Ngọc Ánh Dương Hồng");          /* 28 ky tu -> 20 */
    CHECK(utf8Width(d) == NAME_CHARS && strcmp(d, "Đặng Thị Ngọc Ánh Dư") == 0);
    sanitizeName(d, "ệệệệệệệệệệệệệệệệệệệệệệệệệ");            /* 25 chu 3 byte -> vua NAME_LEN */
    CHECK(utf8Width(d) == NAME_CHARS && strlen(d) == NAME_LEN - 1);
    sanitizeName(d, "A\xff\xc3" "B");                         /* byte sai UTF-8 bi bo */
    CHECK(strcmp(d, "AB") == 0);
    sanitizeName(d, "Le\xcc\x81");                            /* dau thanh roi (to hop) bi bo */
    CHECK(strcmp(d, "Le") == 0);
}

static void testUtf8(void) {
    printf("utf8 (tieng Viet co dau)\n");
    char b[64];
    CHECK(utf8Width("") == 0 && utf8Width("abc") == 3 && utf8Width("Việt Nam") == 8);
    CHECK(utf8Width("ĐẶT TÊN NGƯỜI CHƠI") == 18);
    utf8Fit(b, sizeof b, "Người chơi", 5, 0);  CHECK(strcmp(b, "Người") == 0);
    utf8Fit(b, sizeof b, "Hòa", 6, 1);         CHECK(strcmp(b, "Hòa   ") == 0 && utf8Width(b) == 6);
    utf8Fit(b, 4, "ệệ", 5, 0);                 CHECK(strcmp(b, "ệ") == 0);       /* het cho: khong cat doi chu */
    strcpy(b, "Lân");  utf8PopLast(b);         CHECK(strcmp(b, "Lâ") == 0);
    utf8PopLast(b); utf8PopLast(b); utf8PopLast(b); CHECK(b[0] == '\0');
    CHECK(utf8EqualNoCase("ÂN", "ân") && utf8EqualNoCase("ĐỨC", "đức") && utf8EqualNoCase("Ơ Ư", "ơ ư"));
    CHECK(!utf8EqualNoCase("An", "Ân") && !utf8EqualNoCase("An", "Anh"));
    char e[4]; unsigned cp;
    for (unsigned c = 1; c < 0x10000; c++) {                   /* ma hoa roi giai ma lai dung */
        if (c >= 0xD800 && c <= 0xDFFF) continue;
        int n = utf8Encode(c, e);
        char z[5]; memcpy(z, e, (size_t)n); z[n] = '\0';
        if (utf8Decode(z, &cp) != n || cp != c) { CHECK(0); break; }
    }
    CHECK(utf8Decode("\xc0\x80", &cp) == 1 && cp == UTF8_BAD);  /* ma hoa thua */
}

static void testPlayerNames(void) {
    printf("setPlayerName\n");
    resetSession();
    snprintf(session.name[0], NAME_LEN, "Người chơi 1");
    snprintf(session.name[1], NAME_LEN, "Người chơi 2");
    CHECK(setPlayerName(0, "  Lan  ") == NAME_OK && strcmp(session.name[0], "Lan") == 0);
    CHECK(setPlayerName(1, "Minh") == NAME_OK && strcmp(session.name[1], "Minh") == 0);
    CHECK(setPlayerName(0, "") == NAME_KEPT && strcmp(session.name[0], "Lan") == 0);     /* bo trong */
    CHECK(setPlayerName(0, "    ") == NAME_KEPT && strcmp(session.name[0], "Lan") == 0); /* chi khoang trang */
    CHECK(setPlayerName(0, NULL) == NAME_KEPT && strcmp(session.name[0], "Lan") == 0);
    CHECK(setPlayerName(1, "LAN") == NAME_DUPLICATE && strcmp(session.name[1], "Minh") == 0); /* trung, khac hoa thuong */
    CHECK(setPlayerName(1, " lan ") == NAME_DUPLICATE && strcmp(session.name[1], "Minh") == 0);
    CHECK(setPlayerName(0, "Lan") == NAME_OK);                                           /* tu doi lai ten minh thi duoc */
    CHECK(setPlayerName(0, "A|B") == NAME_OK && strcmp(session.name[0], "AB") == 0);     /* ky tu '|' bi bo */
    CHECK(setPlayerName(0, "123456789012345678901234567890") == NAME_OK
          && utf8Width(session.name[0]) == NAME_CHARS);                                  /* cat 20 ky tu */
    CHECK(setPlayerName(0, "Ân") == NAME_OK && setPlayerName(1, "ân") == NAME_DUPLICATE); /* trung, chu co dau */
    CHECK(setPlayerName(1, "ÂN") == NAME_DUPLICATE && setPlayerName(1, "An") == NAME_OK); /* "An" khac "Ân" */
    resetSession();                                                                      /* ten khong ro ri sang phien sau */
    CHECK(strcmp(session.name[0], settings.name[0]) == 0 && strcmp(session.name[1], settings.name[1]) == 0);
}

/* Lich su + cai dat giu nguyen ten tieng Viet (ca ten 20 chu, moi chu 3 byte). */
static void testHistorySettings(void) {
    printf("lich su / cai dat voi ten co dau\n");
    const char *longName = "ệệệệệệệệệệệệệệệệệệệệ";           /* 20 ky tu = 60 byte */
    resetSession();
    resetData();
    snprintf(session.name[0], NAME_LEN, "%s", longName);
    snprintf(session.name[1], NAME_LEN, "%s", aiName(AI_HARD));
    rename(HISTORY_FILE, "__hist_backup.txt");
    CHECK(historyAppend(RES_X_WIN) == SAVE_OK);
    CHECK(historyLoad() == 1 && strcmp(history[0].name[0], longName) == 0
          && strcmp(history[0].name[1], "Máy (Khó)") == 0);
    remove(HISTORY_FILE);
    rename("__hist_backup.txt", HISTORY_FILE);

    Settings keep = settings;
    rename(SETTINGS_FILE, "__cfg_backup.cfg");
    snprintf(settings.name[0], NAME_LEN, "Trần Thị Lan");
    snprintf(settings.name[1], NAME_LEN, "%s", longName);
    CHECK(settingsSave() == SAVE_OK);
    memset(settings.name, 0, sizeof settings.name);
    settingsLoad();
    CHECK(strcmp(settings.name[0], "Trần Thị Lan") == 0 && strcmp(settings.name[1], longName) == 0);
    remove(SETTINGS_FILE);
    rename("__cfg_backup.cfg", SETTINGS_FILE);
    settings = keep;
}

/* Lay day cac ma dinh dang (%d, %02d, %s, %%...) cua 1 cau, de so 2 ban dich. */
static void formatSpecs(const char *s, char *out, size_t cap) {
    size_t n = 0;
    for (; *s && n + 1 < cap; s++) {
        if (*s != '%') continue;
        s++;
        while (*s && strchr("0123456789.-+ #", *s)) out[n < cap - 1 ? n++ : n] = *s++;
        if (*s) out[n < cap - 1 ? n++ : n] = *s;
        out[n < cap - 1 ? n++ : n] = '|';
        if (!*s) break;
    }
    out[n] = '\0';
}

static void testLang(void) {
    printf("ngon ngu (Tieng Viet / English)\n");
    int missing = 0, badFormat = 0, tooWide = 0;
    for (int id = 0; id < S_COUNT; id++) {
        const char *vi = trIn(LANG_VI, (StrId)id), *en = trIn(LANG_EN, (StrId)id);
        if (vi[0] == '\0' || en[0] == '\0') { missing++; printf("    thieu ban dich: ma %d\n", id); }
        char fv[64], fe[64];
        formatSpecs(vi, fv, sizeof fv);
        formatSpecs(en, fe, sizeof fe);
        if (strcmp(fv, fe) != 0) { badFormat++; printf("    %%d/%%s khac nhau: ma %d (%s / %s)\n", id, fv, fe); }
        /* moi cau phai vua dong thong bao (SCREEN_W - 1 o) */
        if (utf8Width(vi) > SCREEN_W - 1 || utf8Width(en) > SCREEN_W - 1) { tooWide++; printf("    qua dai: ma %d\n", id); }
    }
    CHECK(missing == 0);
    CHECK(badFormat == 0);
    CHECK(tooWide == 0);
    /* cac dong trong bang thong so phai vua HUD_W o (khi da dien so / ten dai nhat) */
    static const StrId hud[] = { S_HUD_KEYS_MOVE, S_HUD_KEYS_ENTER, S_HUD_KEYS_SAVE, S_HUD_KEYS_ESC,
                                 S_AIMODE_EASY, S_AIMODE_MEDIUM, S_AIMODE_HARD, S_AIMODE_2P };
    int hudOk = 1;
    for (int l = 0; l < LANG_COUNT; l++) {
        for (size_t k = 0; k < sizeof hud / sizeof hud[0]; k++)
            if (utf8Width(trIn(l, hud[k])) > HUD_W) { hudOk = 0; printf("    HUD qua rong: ngon ngu %d ma %d\n", l, (int)hud[k]); }
        char b[160];
        snprintf(b, sizeof b, trIn(l, S_HUD_TOTAL_TIME), 99, 59);           if (utf8Width(b) > HUD_W) hudOk = 0;
        snprintf(b, sizeof b, trIn(l, S_HUD_TIME_LEFT), 15, 0, "  <");      if (utf8Width(b) > HUD_W) hudOk = 0;
        snprintf(b, sizeof b, trIn(l, S_HUD_LIMIT), 15);                    if (utf8Width(b) > HUD_W) hudOk = 0;
        snprintf(b, sizeof b, trIn(l, S_HUD_WINLOSS), 99, 99);              if (utf8Width(b) > HUD_W) hudOk = 0;
        snprintf(b, sizeof b, trIn(l, S_HUD_DRAWS), 99, 999);               if (utf8Width(b) > HUD_W) hudOk = 0;
        snprintf(b, sizeof b, trIn(l, S_HUD_UNDO), 999);                    if (utf8Width(b) > HUD_W) hudOk = 0;
        /* menu: muc dai nhat phai vua khung 32 o (2 o le trai) */
        if (utf8Width(trIn(l, S_MODE_AI_MEDIUM)) > 30 || utf8Width(trIn(l, S_TIME_15)) > 30) hudOk = 0;
        /* menu cuoi van: o rong 17, chu bat dau o cot thu 3 */
        if (utf8Width(trIn(l, S_END_REPLAY)) > 14 || utf8Width(trIn(l, S_END_MENU)) > 14) hudOk = 0;
    }
    CHECK(hudOk);

    CHECK(strcmp(langCode(LANG_VI), "vi") == 0 && strcmp(langCode(LANG_EN), "en") == 0);
    CHECK(langFromCode("en") == LANG_EN && langFromCode("vi") == LANG_VI);
    CHECK(langFromCode("fr") == LANG_VI && langFromCode("") == LANG_VI && langFromCode(NULL) == LANG_VI);

    langSet(LANG_EN);
    CHECK(langGet() == LANG_EN && strcmp(tr(S_MENU_NEW), "New Game") == 0);
    CHECK(strcmp(aiName(AI_HARD), "CPU (Hard)") == 0 && strcmp(aiModeText(AI_NONE), "Mode: 2 players") == 0);
    char d[NAME_LEN];
    sanitizeName(d, "   ");  CHECK(strcmp(d, "Player") == 0);                /* ten rong theo ngon ngu */
    langSet(99);             CHECK(langGet() == LANG_VI);                     /* gia tri la -> Tieng Viet */
    CHECK(strcmp(aiName(AI_HARD), "Máy (Khó)") == 0);

    /* ngon ngu duoc luu vao file cai dat va doc lai */
    Settings keep = settings;
    rename(SETTINGS_FILE, "__cfg_backup.cfg");
    settings.lang = LANG_EN;
    CHECK(settingsSave() == SAVE_OK);
    settings.lang = LANG_VI;
    settingsLoad();
    CHECK(settings.lang == LANG_EN);
    FILE *f = fopen(SETTINGS_FILE, "w");                 /* file cu (chua co dong lang) -> Tieng Viet */
    fputs("sound=1\nvolume=60\nname1=A\nname2=B\n", f);
    fclose(f);
    settings.lang = LANG_VI;
    settingsLoad();
    CHECK(settings.lang == LANG_VI);
    remove(SETTINGS_FILE);
    rename("__cfg_backup.cfg", SETTINGS_FILE);

    /* doi ngon ngu: ten mac dinh doi theo, ten tu dat giu nguyen */
    settings.lang = LANG_VI;
    snprintf(settings.name[0], NAME_LEN, "Người chơi 1");
    snprintf(settings.name[1], NAME_LEN, "Bình");
    settingsSetLanguage(LANG_EN);
    CHECK(langGet() == LANG_EN && settings.lang == LANG_EN);
    CHECK(strcmp(settings.name[0], "Player 1") == 0 && strcmp(settings.name[1], "Bình") == 0);
    snprintf(settings.name[1], NAME_LEN, "Player 2");
    settingsSetLanguage(LANG_VI);
    CHECK(strcmp(settings.name[0], "Người chơi 1") == 0 && strcmp(settings.name[1], "Người chơi 2") == 0);
    settingsSetLanguage(LANG_VI);                                         /* dat lai cung ngon ngu: khong doi gi */
    CHECK(strcmp(settings.name[0], "Người chơi 1") == 0 && langGet() == LANG_VI);
    settings = keep;
    langSet(LANG_VI);
}

static void testSaveLoad(void) {
    printf("saveGame / loadGame\n");
    const char *file = "__test_tmp.caro";
    resetSession();
    strcpy(session.name[0], "Nguyễn Văn Đức");
    strcpy(session.name[1], "O");
    session.wins[0] = 3; session.draws = 2;
    resetData();
    play(3, 3, 1); play(3, 4, -1); play(4, 4, 1);
    turn = -1;
    currX = 7; currY = 8;
    clockSet(125);
    CHECK(saveGame(file) == SAVE_OK);

    resetSession();
    resetData();
    CHECK(loadGame(file) == SAVE_OK);
    CHECK(strcmp(session.name[0], "Nguyễn Văn Đức") == 0 && strcmp(session.name[1], "O") == 0);   /* ten co dau qua file */
    CHECK(session.wins[0] == 3 && session.draws == 2 && session.games == 5);
    CHECK(chessBoard[3][4].mark == -1 && chessBoard[4][4].mark == 1 && totalMoves == 3);
    CHECK(turn == -1 && currX == 7 && currY == 8 && clockElapsed() == 125);

    /* file bi sua hong */
    FILE *f = fopen(file, "w");
    fprintf(f, "CARO-SAVE 1\nsize 12\np1 A\n");
    fclose(f);
    CHECK(loadGame(file) == SAVE_ERR_FORMAT);
    remove(file);
    CHECK(loadGame(file) == SAVE_ERR_IO);
}

/* Luu / tai van giao dien do hoa: ban co bat ky + san dau, doc ca file console cu. */
static void testBoardSave(void) {
    printf("saveBoardGame / loadBoardGame\n");
    const char *file = "__test_gui.caro";
    GameSave g, h;
    memset(&g, 0, sizeof g);
    g.rows = 15; g.cols = 15; g.arena = 0; g.mode = AI_HARD;
    strcpy(g.name[0], "Hiệp sĩ trẻ"); strcpy(g.name[1], "Máy (Khó)");
    g.wins[0] = 2; g.wins[1] = 1; g.draws = 1; g.elapsed = 321; g.curR = 7; g.curC = 9;
    g.limit = TIME_5_MIN; g.left[0] = 120000; g.left[1] = 250000;
    g.cell[7][7] = 1; g.cell[7][8] = -1; g.cell[8][8] = 1;
    CHECK(saveBoardGame(file, &g) == SAVE_OK);
    CHECK(loadBoardGame(file, &h) == SAVE_OK);
    CHECK(h.version == 2 && h.rows == 15 && h.cols == 15 && h.arena == 0 && h.mode == AI_HARD);
    CHECK(strcmp(h.name[0], "Hiệp sĩ trẻ") == 0 && strcmp(h.name[1], "Máy (Khó)") == 0);
    CHECK(h.wins[0] == 2 && h.wins[1] == 1 && h.draws == 1 && h.elapsed == 321);
    CHECK(h.limit == TIME_5_MIN && h.left[0] == 120000 && h.left[1] == 250000);
    CHECK(h.cell[7][7] == 1 && h.cell[7][8] == -1 && h.cell[8][8] == 1 && h.moves == 3 && h.turn == -1);
    CHECK(h.curR == 7 && h.curC == 9);

    /* san 30 x 20, con tro ngoai ban -> dua ve giua */
    memset(&g.cell, 0, sizeof g.cell);
    g.rows = 30; g.cols = 20; g.arena = 3; g.mode = AI_NONE; g.curR = 99;
    g.cell[29][19] = 1; g.cell[0][0] = -1;
    CHECK(saveBoardGame(file, &g) == SAVE_OK && loadBoardGame(file, &h) == SAVE_OK);
    CHECK(h.rows == 30 && h.cols == 20 && h.arena == 3 && h.cell[29][19] == 1 && h.cell[0][0] == -1 && h.turn == 1);
    CHECK(h.curR == 15);

    /* sai luat: O nhieu hon X, da co 5 quan, kich thuoc sai -> tu choi */
    memset(&g.cell, 0, sizeof g.cell);
    g.rows = g.cols = 15; g.cell[0][0] = -1;
    CHECK(saveBoardGame(file, &g) == SAVE_OK && loadBoardGame(file, &h) == SAVE_ERR_FORMAT);
    memset(&g.cell, 0, sizeof g.cell);
    for (int k = 0; k < 5; k++) { g.cell[3][k] = 1; g.cell[5][k] = -1; }
    CHECK(saveBoardGame(file, &g) == SAVE_OK && loadBoardGame(file, &h) == SAVE_ERR_FORMAT);
    g.rows = 40;
    CHECK(saveBoardGame(file, &g) == SAVE_ERR_FORMAT);

    /* file console cu (CARO-SAVE 1, 12 x 12): doc duoc, arena = -1 */
    resetSession();
    strcpy(session.name[0], "An");
    resetData();
    play(5, 5, 1); play(5, 6, -1);
    turn = 1;
    aiLevel = AI_EASY;
    CHECK(saveGame(file) == SAVE_OK);
    aiLevel = AI_NONE;
    CHECK(loadBoardGame(file, &h) == SAVE_OK);
    CHECK(h.version == 1 && h.rows == 12 && h.cols == 12 && h.arena == -1 && h.mode == AI_EASY);
    CHECK(strcmp(h.name[0], "An") == 0 && h.cell[5][5] == 1 && h.cell[5][6] == -1 && h.turn == 1 && h.moves == 2);

    /* luu / tai van da ket thuc + lich su nuoc di + cot truyen + het gio */
    memset(&g, 0, sizeof g);
    g.rows = 15; g.cols = 15; g.arena = 2; g.mode = AI_MEDIUM; g.storyChapter = 11;
    g.hasChars = 1; g.chars[0] = CH_YOU; g.chars[1] = CH_ARTHUR;
    strcpy(g.name[0], "Bình"); strcpy(g.name[1], "Đội trưởng Arthur");
    g.limit = TIME_10_MIN; g.left[0] = 520000; g.left[1] = 540000; g.elapsed = 140;
    g.finished = 1; g.result = RES_X_WIN; g.timeout = 0;
    static const int winSeq[9][2] = { {7,5},{6,5}, {7,6},{6,6}, {7,7},{6,7}, {7,8},{6,8}, {7,9} };
    g.histCount = 9;
    for (int k = 0; k < 9; k++) {
        g.histR[k] = (short)winSeq[k][0];
        g.histC[k] = (short)winSeq[k][1];
        g.histLeft[k][0] = 600000 - (k + 1) * 5000L;
        g.histLeft[k][1] = 600000 - (k + 1) * 4000L;
        g.cell[winSeq[k][0]][winSeq[k][1]] = (k % 2 == 0) ? 1 : -1;
    }
    CHECK(saveBoardGame(file, &g) == SAVE_OK && loadBoardGame(file, &h) == SAVE_OK);
    CHECK(h.finished == 1 && h.result == RES_X_WIN && h.timeout == 0 && h.storyChapter == 11);
    CHECK(h.hasChars == 1 && h.chars[0] == CH_YOU && h.chars[1] == CH_ARTHUR);
    CHECK(h.histCount == 9 && h.histR[8] == 7 && h.histC[8] == 9 && h.histLeft[0][0] == 595000);

    /* het gio: ben thua con 0 ms, khong can 5 quan van hop le khi timeout = 1 */
    memset(&g, 0, sizeof g);
    g.rows = 15; g.cols = 15; g.arena = 0; g.mode = AI_EASY;
    strcpy(g.name[0], "A"); strcpy(g.name[1], "Máy (Dễ)");
    g.limit = TIME_5_MIN; g.left[0] = 0; g.left[1] = 295000;
    g.finished = 1; g.result = RES_O_WIN; g.timeout = 1;
    g.histCount = 2;
    g.histR[0] = 7; g.histC[0] = 7; g.cell[7][7] = 1;
    g.histR[1] = 7; g.histC[1] = 8; g.cell[7][8] = -1;
    CHECK(saveBoardGame(file, &g) == SAVE_OK && loadBoardGame(file, &h) == SAVE_OK);
    CHECK(h.finished == 1 && h.result == RES_O_WIN && h.timeout == 1 && h.left[0] == 0 && h.histCount == 2);

    /* sai: ghi finished=1, timeout=0, RES_X_WIN nhung khong co 5 quan -> tu choi */
    g.timeout = 0; g.result = RES_X_WIN;
    CHECK(saveBoardGame(file, &g) == SAVE_OK && loadBoardGame(file, &h) == SAVE_ERR_FORMAT);

    /* sai: lich su khong khop voi ban co -> tu choi */
    g.timeout = 1; g.result = RES_O_WIN;
    g.histR[1] = 0; g.histC[1] = 0;
    CHECK(saveBoardGame(file, &g) == SAVE_OK && loadBoardGame(file, &h) == SAVE_ERR_FORMAT);

    /* hoa: ban 5x5 day, finished=1, result=RES_DRAW */
    memset(&g, 0, sizeof g);
    g.rows = 5; g.cols = 5; g.arena = 1; g.mode = AI_NONE;
    strcpy(g.name[0], "A"); strcpy(g.name[1], "B");
    g.limit = TIME_5_MIN; g.left[0] = 100000; g.left[1] = 90000;
    g.finished = 1; g.result = RES_DRAW;
    {
        static const char pat[5][6] = { "XXOOX", "OOXXO", "XXOOX", "OOXXO", "XXOOX" };
        int xs[13][2], os[12][2], nx2 = 0, no2 = 0;
        for (int r = 0; r < 5; r++)
            for (int c = 0; c < 5; c++) {
                if (pat[r][c] == 'X') { xs[nx2][0] = r; xs[nx2++][1] = c; g.cell[r][c] = 1; }
                else { os[no2][0] = r; os[no2++][1] = c; g.cell[r][c] = -1; }
            }
        for (int k = 0; k < 13; k++) {
            g.histR[g.histCount] = (short)xs[k][0]; g.histC[g.histCount++] = (short)xs[k][1];
            if (k < 12) { g.histR[g.histCount] = (short)os[k][0]; g.histC[g.histCount++] = (short)os[k][1]; }
        }
    }
    CHECK(saveBoardGame(file, &g) == SAVE_OK && loadBoardGame(file, &h) == SAVE_OK);
    CHECK(h.finished == 1 && h.result == RES_DRAW && h.moves == 25 && h.histCount == 25);

    FILE *f = fopen(file, "w");
    fprintf(f, "CARO-SAVE 2\nsize 15 15\narena 7\n");
    fclose(f);
    CHECK(loadBoardGame(file, &h) == SAVE_ERR_FORMAT);
    remove(file);
    CHECK(loadBoardGame(file, &h) == SAVE_ERR_IO);
}

static void testVideoExport(void) {
    printf("xuat video (AVI thuan C / MP4 ffmpeg)\n");
    const int W = 160, H = 96;
    unsigned char *f1 = (unsigned char *)calloc((size_t)W * H * 4, 1);
    unsigned char *f2 = (unsigned char *)calloc((size_t)W * H * 4, 1);
    for (int i = 0; i < W * H; i++) {
        f1[4 * i + 0] = 200; f1[4 * i + 1] = 80; f1[4 * i + 2] = 30; f1[4 * i + 3] = 255;
        f2[4 * i + 0] = 40;  f2[4 * i + 1] = 180; f2[4 * i + 2] = 220; f2[4 * i + 3] = 255;
    }
    VideoSoundEvent ev[2] = { { 0, SND_START }, { 5, SND_WIN } };

    /* 1. AVI thuan C (khong phu thuoc ffmpeg) */
    const char *aviPath = "__test_out.avi";
    VideoWriter *vw = videoBegin(aviPath, W, H, 10, ev, 2, 60);
    CHECK(vw != NULL);
    CHECK(vw && videoWriteFrame(vw, f1, 5));
    CHECK(vw && videoWriteFrame(vw, f2, 5));
    CHECK(vw && videoFinish(vw, 1));
    FILE *f = fopen(aviPath, "rb");
    unsigned char hdr[16];
    long sz = 0;
    if (f) {
        fread(hdr, 1, 12, f);
        fseek(f, 0, SEEK_END);
        sz = ftell(f);
        fclose(f);
    }
    CHECK(f != NULL && memcmp(hdr, "RIFF", 4) == 0 && memcmp(hdr + 8, "AVI ", 4) == 0 && sz > W * H * 3 * 2);
    remove(aviPath);

    /* 2. Huy xuat -> xoa file dang ghi */
    vw = videoBegin(aviPath, W, H, 10, ev, 2, 60);
    CHECK(vw != NULL && videoWriteFrame(vw, f1, 3) && !videoFinish(vw, 0));
    CHECK(!fileExists(aviPath));

    /* 3. MP4 qua ffmpeg (neu may co san) */
    if (videoHasFfmpeg()) {
        const char *mp4Path = "__test_out.mp4";
        vw = videoBegin(mp4Path, W, H, 10, ev, 2, 60);
        CHECK(vw != NULL && videoWriteFrame(vw, f1, 5) && videoWriteFrame(vw, f2, 5) && videoFinish(vw, 1));
        f = fopen(mp4Path, "rb");
        sz = 0;
        memset(hdr, 0, sizeof hdr);
        if (f) {
            fread(hdr, 1, 12, f);
            fseek(f, 0, SEEK_END);
            sz = ftell(f);
            fclose(f);
        }
        CHECK(f != NULL && memcmp(hdr + 4, "ftyp", 4) == 0 && sz > 1000);
        remove(mp4Path);
    }
    free(f1);
    free(f2);
}

static void testSound(void) {
    printf("soundRender\n");
    static unsigned char wav[SOUND_WAV_MAX];
    for (int id = 0; id < SND_COUNT; id++) {
        int n = soundRender((SoundId)id, 60, wav, (int)sizeof wav);
        CHECK(n > 44 && n <= SOUND_WAV_MAX && memcmp(wav, "RIFF", 4) == 0 && memcmp(wav + 8, "WAVE", 4) == 0);
    }
    int n = soundRender(SND_WIN, 0, wav, (int)sizeof wav);
    int silent = 1;
    for (int i = 44; i < n; i++) if (wav[i] != 0) { silent = 0; break; }
    CHECK(n > 44 && silent);                             /* am luong 0 -> im lang */
    CHECK(soundRender(SND_COUNT, 50, wav, (int)sizeof wav) == 0);
}

/* Dat nhanh nhieu quan (khong can dung thu tu luot). */
static void put(int r, int c, int t) { chessBoard[r][c].mark = t; totalMoves++; }

static int aiPick(int level, int me, int *r, int *c) {
    *r = *c = -1;
    return aiChooseMove(level, me, r, c) && *r >= 0 && *r < BOARD_SIZE && *c >= 0 && *c < BOARD_SIZE
           && chessBoard[*r][*c].mark == 0;
}

/* Cho 2 AI dau voi nhau (4 nuoc dau ngau nhien gan giua ban de cac van khac nhau),
 * tra ve ket qua. -99 neu co nuoc di sai luat. */
static int aiVsAi(int levelX, int levelO) {
    resetData();
    for (int k = 0; k < 4; k++) {
        do { currX = 4 + rand() % 4; currY = 4 + rand() % 4; } while (chessBoard[currX][currY].mark != 0);
        checkLegalEnter(turn);
        switchTurn();
    }
    for (;;) {
        int r, c;
        if (!aiPick(turn == 1 ? levelX : levelO, turn, &r, &c)) return -99;
        currX = r; currY = c;
        if (!checkLegalEnter(turn)) return -99;
        int res = testBoard();
        if (res != RES_NONE) return res;
        switchTurn();
    }
}

static void testAI(void) {
    printf("AI (choi voi may)\n");
    int r, c;
    srand(12345);

    for (int level = AI_EASY; level <= AI_HARD; level++) {
        /* ban trong: van chon duoc o hop le */
        resetData();
        CHECK(aiPick(level, -1, &r, &c));

        /* may (O) co 4 quan -> phai danh thang ngay */
        resetData();
        for (int k = 3; k < 7; k++) put(3, k, -1);
        put(8, 1, 1); put(8, 3, 1); put(9, 5, 1); put(10, 8, 1); put(0, 0, 1);
        CHECK(aiPick(level, -1, &r, &c) && r == 3 && (c == 2 || c == 7));

        /* nguoi (X) co 4 quan, may khong co cho thang -> phai chan */
        resetData();
        for (int k = 2; k < 6; k++) put(6, k, 1);
        put(0, 0, -1); put(11, 11, -1); put(0, 11, -1);
        CHECK(aiPick(level, -1, &r, &c) && r == 6 && (c == 1 || c == 6));

        /* X co 4 quan bi chan 1 dau (O X X X X _) -> chan dung o con lai */
        resetData();
        put(2, 1, -1);
        for (int k = 2; k < 6; k++) put(2, k, 1);
        put(11, 0, -1); put(11, 11, -1);
        CHECK(aiPick(level, -1, &r, &c) && r == 2 && c == 6);
    }

    /* Kho: X co hang 3 thoang (_ X X X _) -> phai chan sat 2 dau, khong de thanh 4 thoang */
    for (int t = 0; t < 5; t++) {
        resetData();
        put(5, 4, 1); put(5, 5, 1); put(5, 6, 1);
        put(0, 0, -1); put(11, 11, -1);
        CHECK(aiPick(AI_HARD, -1, &r, &c) && r == 5 && (c == 3 || c == 7));
    }

    /* Kho: may co hang 3 thoang (_ O O O _) -> phai tao "nuoc doi" (4 thoang = 2 cho thang) */
    resetData();
    put(5, 4, -1); put(5, 5, -1); put(5, 6, -1);
    put(0, 0, 1); put(0, 11, 1); put(11, 0, 1); put(11, 11, 1);
    CHECK(aiPick(AI_HARD, -1, &r, &c));
    chessBoard[r][c].mark = -1;
    {
        int wins = 0;
        for (int i = 0; i < BOARD_SIZE; i++)
            for (int j = 0; j < BOARD_SIZE; j++) {
                if (chessBoard[i][j].mark != 0) continue;
                chessBoard[i][j].mark = -1;
                lastX = i; lastY = j;
                if (checkWin(-1)) wins++;
                chessBoard[i][j].mark = 0;
            }
        CHECK(wins >= 2);
    }

    /* Kho: thang bang chuoi nuoc 4 (VCF). O danh (5,4) -> 4 quan ngang (X buoc chan (5,5))
     * dong thoi cot 4 thanh 3 thoang -> nuoc sau tao 4 thoang. Dau voi Trung binh phai thang. */
    resetData();
    put(5, 0, 1); put(5, 1, -1); put(5, 2, -1); put(5, 3, -1);
    put(3, 4, -1); put(4, 4, -1);
    put(0, 11, 1); put(11, 11, 1); put(11, 0, 1); put(0, 0, 1); put(9, 9, 1);
    turn = -1;
    {
        int res = RES_NONE, steps = 0;
        while (res == RES_NONE && steps++ < 10) {
            if (!aiPick(turn == -1 ? AI_HARD : AI_MEDIUM, turn, &r, &c)) break;
            currX = r; currY = c;
            checkLegalEnter(turn);
            res = testBoard();
            if (res == RES_NONE) switchTurn();
        }
        CHECK(res == RES_O_WIN && steps <= 5);
    }

    /* Dau thu: moi nuoc deu hop le, van luon ket thuc; muc cao thang muc thap ap dao */
    struct { int strong, weak; const char *label; } match[] = {
        { AI_MEDIUM, AI_EASY, "Trung binh thang De" },
        { AI_HARD, AI_EASY, "Kho thang De" },
        { AI_HARD, AI_MEDIUM, "Kho thang Trung binh" },
    };
    for (int m = 0; m < 3; m++) {
        int wins = 0, losses = 0, games = 0, illegal = 0;
        for (int g = 0; g < 10; g++) {
            int res = aiVsAi(match[m].strong, match[m].weak);    /* muc cao cam X */
            if (res == -99) illegal++;
            if (res == RES_X_WIN) wins++;
            if (res == RES_O_WIN) losses++;
            res = aiVsAi(match[m].weak, match[m].strong);        /* muc cao cam O */
            if (res == -99) illegal++;
            if (res == RES_O_WIN) wins++;
            if (res == RES_X_WIN) losses++;
            games += 2;
        }
        printf("  %s: thang %d, thua %d, hoa %d / %d van\n", match[m].label, wins, losses,
               games - wins - losses, games);
        CHECK(illegal == 0);
        CHECK(wins * 2 >= games);                          /* thang it nhat 1 nua so van */
        CHECK(losses * 10 <= games);                       /* thua khong qua 10% */
    }

    /* luu / tai giu nguyen che do choi */
    const char *file = "__test_ai.caro";
    resetSession();
    resetData();
    play(5, 5, 1);
    aiLevel = AI_HARD;
    CHECK(saveGame(file) == SAVE_OK);
    aiLevel = AI_NONE;
    CHECK(loadGame(file) == SAVE_OK && aiLevel == AI_HARD);
    FILE *f = fopen(file, "w");
    fprintf(f, "CARO-SAVE 1\nsize 12\np1 A\np2 B\nwins 0 0\ndraws 0\nelapsed 0\ncursor 0 0\nmode 5\nboard\n");
    for (int i = 0; i < BOARD_SIZE; i++) fprintf(f, "0 0 0 0 0 0 0 0 0 0 0 0\n");
    fclose(f);
    CHECK(loadGame(file) == SAVE_ERR_FORMAT && aiLevel == AI_HARD);   /* file loi: khong doi che do */
    remove(file);
    aiLevel = AI_NONE;
}

static void testUndo(void) {
    printf("di lai (undo)\n");
    int r, c;
    resetData();
    CHECK(moveHistoryLength() == 0 && lastMoveMark() == 0);
    CHECK(undoMove(&r, &c) == 0);                         /* chua co nuoc nao */

    play(5, 5, 1); switchTurn();                          /* nguoi (X) */
    play(5, 6, -1); switchTurn();                         /* may (O) */
    play(6, 6, 1); switchTurn();
    play(4, 4, -1); switchTurn();
    CHECK(moveHistoryLength() == 4 && lastMoveMark() == -1 && turn == 1);

    /* di lai 1 cap: nuoc cua may roi nuoc cua nguoi */
    CHECK(undoMove(&r, &c) == 1 && r == 4 && c == 4);
    CHECK(undoMove(&r, &c) == 1 && r == 6 && c == 6);
    CHECK(chessBoard[4][4].mark == 0 && chessBoard[6][6].mark == 0);
    CHECK(turn == 1 && totalMoves == 2 && moveCount[0] == 1 && moveCount[1] == 1);
    CHECK(lastX == 5 && lastY == 6 && lastMoveMark() == -1);

    /* danh lai o do duoc, va van kiem tra thang dung */
    currX = 6; currY = 6;
    CHECK(checkLegalEnter(1) == 1 && moveHistoryLength() == 3);

    /* di lai het */
    while (undoMove(NULL, NULL)) {}
    CHECK(totalMoves == 0 && moveCount[0] == 0 && moveCount[1] == 0 && lastX == -1 && turn == 1);

    /* di lai nuoc thang -> khong con thang */
    resetData();
    for (int k = 0; k < 5; k++) play(0, k, 1);
    CHECK(checkWin(1) == 1);
    undoMove(NULL, NULL);
    CHECK(testBoard() == RES_NONE && winCount == 0);

    /* van moi / tai van: xoa lich su nuoc di */
    resetData();
    CHECK(moveHistoryLength() == 0 && undoCount == 0);
    int m[BOARD_SIZE][BOARD_SIZE];
    Session s;
    memset(m, 0, sizeof m);
    memset(&s, 0, sizeof s);
    strcpy(s.name[0], "A"); strcpy(s.name[1], "B");
    m[3][3] = 1; m[3][4] = -1;
    play(7, 7, 1);
    CHECK(loadState(m, 0, 0, &s, 0) == 0 && moveHistoryLength() == 0);
    CHECK(undoMove(NULL, NULL) == 0 && chessBoard[3][3].mark == 1);   /* khong xoa duoc quan da tai */
}

static void testClock(void) {
    printf("dong ho tung ben (5/10/15 phut)\n");
    timeLimitSec = TIME_5_MIN;
    resetData();                                          /* van moi: ca 2 ben day 5 phut */
    CHECK(turnClockLeftMs(0, 0) == 300000L && turnClockLeftMs(1, 0) == 300000L);
    CHECK(turnClockShownSeconds(0, 0) == 300 && !turnClockExpired(0));

    /* X nghi 2,5 giay: chi dong ho X bi tru, O giu nguyen */
    turnClockStart(1000);
    CHECK(turnClockLeftMs(0, 3500) == 297500L && turnClockLeftMs(1, 3500) == 300000L);
    CHECK(turnClockShownSeconds(0, 3500) == 298);         /* 297,5 giay -> hien 298 (lam tron len) */
    turnClockStop(3500);
    switchTurn();
    turnClockStart(3500);                                 /* den luot O */
    CHECK(turnClockLeftMs(1, 13500) == 290000L && turnClockLeftMs(0, 13500) == 297500L);

    /* tam dung (luu/tai/ESC): thoi gian khong bi tru */
    turnClockStop(13500);
    CHECK(turnClockLeftMs(1, 999999) == 290000L);
    turnClockStart(500000);
    CHECK(turnClockLeftMs(1, 501000) == 289000L);
    turnClockStart(400000);                               /* goi start khi dang chay: bo qua */
    CHECK(turnClockLeftMs(1, 501000) == 289000L);

    /* het gio */
    CHECK(!turnClockExpired(500000 + 289999));
    CHECK(turnClockExpired(500000 + 290000));
    CHECK(turnClockLeftMs(1, 500000 + 999999) == 0 && turnClockShownSeconds(1, 500000 + 999999) == 0);
    turnClockStop(500000 + 999999);
    CHECK(turnClockLeftMs(1, 0) == 0);                    /* khong bi am */

    /* 10 / 15 phut */
    turnClockReset(TIME_15_MIN);
    CHECK(timeLimitSec == 900 && turnClockLeftMs(0, 0) == 900000L);
    timeLimitSec = TIME_10_MIN;
    resetData();
    CHECK(turnClockLeftMs(1, 0) == 600000L);

    /* luu / tai giu thoi gian con lai */
    const char *file = "__test_clock.caro";
    resetSession();
    timeLimitSec = TIME_15_MIN;
    resetData();
    play(5, 5, 1);
    turnClockSet(TIME_15_MIN, 812345L, 777000L);
    CHECK(saveGame(file) == SAVE_OK);
    timeLimitSec = TIME_5_MIN;
    resetData();
    CHECK(loadGame(file) == SAVE_OK);
    CHECK(timeLimitSec == TIME_15_MIN && turnClockLeftMs(0, 0) == 812345L && turnClockLeftMs(1, 0) == 777000L);

    /* file sai: gio la, con lai > gioi han, con lai = 0 */
    const char *bad[] = { "clock 120 1000 1000", "clock 300 300001 1000", "clock 600 0 5000", "clock 600 abc" };
    for (int k = 0; k < 4; k++) {
        FILE *f = fopen(file, "w");
        fprintf(f, "CARO-SAVE 1\nsize 12\np1 A\np2 B\nwins 0 0\ndraws 0\nelapsed 0\ncursor 0 0\nmode 0\n%s\nboard\n", bad[k]);
        for (int i = 0; i < BOARD_SIZE; i++) fprintf(f, "0 0 0 0 0 0 0 0 0 0 0 0\n");
        fclose(f);
        CHECK(loadGame(file) == SAVE_ERR_FORMAT);
    }
    /* file cu (khong co dong clock): 10 phut, ca 2 ben day gio */
    FILE *f = fopen(file, "w");
    fprintf(f, "CARO-SAVE 1\nsize 12\np1 A\np2 B\nwins 0 0\ndraws 0\nelapsed 0\ncursor 0 0\nboard\n");
    for (int i = 0; i < BOARD_SIZE; i++) fprintf(f, "0 0 0 0 0 0 0 0 0 0 0 0\n");
    fclose(f);
    timeLimitSec = TIME_5_MIN;
    CHECK(loadGame(file) == SAVE_OK && timeLimitSec == TIME_10_MIN && turnClockLeftMs(1, 0) == 600000L);
    remove(file);
    timeLimitSec = TIME_DEFAULT;
}

static int storyWidthOk(StoryText t, int maxW) {
    return t.vi && t.en && t.vi[0] && t.en[0] && utf8Width(t.vi) <= maxW && utf8Width(t.en) <= maxW;
}

/* Cau thoai: du 2 ngon ngu, nguoi noi hop le, vua STORY_TEXT_ROWS dong trong khung thoai. */
static int storyLineOk(const StoryLine *l) {
    int s[8], n[8];
    if (!l->text.vi || !l->text.en || !l->text.vi[0] || !l->text.en[0]) return 0;
    if (l->who != CH_NARRATOR && (l->who < 0 || l->who >= CH_COUNT)) return 0;
    return storyWrap(l->text.vi, STORY_TEXT_W, 8, s, n) <= STORY_TEXT_ROWS
        && storyWrap(l->text.en, STORY_TEXT_W, 8, s, n) <= STORY_TEXT_ROWS;
}

/* Doan thoai: co it nhat 1 cau, cac cau lien tiep tu dau (khong co lo hong). */
static int storyGroupOk(const StoryLine *lines, int max) {
    int n = storyLineCount(lines, max);
    if (n == 0) return 0;
    for (int k = 0; k < n; k++) if (!storyLineOk(&lines[k])) return 0;
    for (int k = n; k < max; k++) if (lines[k].text.vi || lines[k].text.en) return 0;
    return 1;
}

/* Ve chan dung vao anh nho trong bo nho; tra ve so mau khac nhau (de biet co ve that hay khong)
 * va ghi mau trung binh vao *avg. */
static int avatarColors(int who, int mode, unsigned *avg) {
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = 50;
    bi.bmiHeader.biHeight = -60;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    HDC mem = CreateCompatibleDC(NULL);
    HBITMAP bmp = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!bmp) { DeleteDC(mem); return 0; }
    HGDIOBJ old = SelectObject(mem, bmp);
    avatarDraw(mem, 0, 0, 50, 60, who, mode, 1.0);
    GdiFlush();
    static unsigned seen[3000];
    int n = 0;
    unsigned long long sum = 0;
    const unsigned *px = (const unsigned *)bits;
    for (int i = 0; i < 50 * 60; i++) {
        unsigned c = px[i] & 0xFFFFFF;
        sum += (c & 0xFF) + ((c >> 8) & 0xFF) + ((c >> 16) & 0xFF);
        int k = 0;
        while (k < n && seen[k] != c) k++;
        if (k == n && n < 3000) seen[n++] = c;
    }
    *avg = (unsigned)(sum / (50 * 60 * 3));
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    return n;
}

static void testStory(void) {
    printf("cot truyen\n");

    /* ngat dong */
    int s[8], n[8];
    CHECK(storyWrap("", 10, 8, s, n) == 0);
    CHECK(storyWrap("abc def", 10, 8, s, n) == 1 && s[0] == 0 && n[0] == 7);
    CHECK(storyWrap("abc def ghi", 7, 8, s, n) == 2 && n[0] == 7 && s[1] == 8 && n[1] == 3);
    CHECK(storyWrap("abcdefghij", 4, 8, s, n) == 3 && n[0] == 4 && s[2] == 8 && n[2] == 2);   /* tu qua dai: cat */
    CHECK(storyWrap("  ab   cd", 3, 8, s, n) == 2 && s[0] == 2 && n[0] == 2 && s[1] == 7);
    CHECK(storyWrap("Ông cụ đội nón lá", 6, 8, s, n) == 3);     /* dem theo ky tu, khong theo byte */
    CHECK(n[0] == (int)strlen("Ông cụ") && strcmp("Ông cụ đội nón lá" + s[2], "nón lá") == 0
          && n[2] == (int)strlen("nón lá"));
    CHECK(storyWrap("a b c d e f", 3, 2, s, n) == 3);              /* tra ve so dong can, chi ghi 2 */

    /* nhan vat + chan dung */
    int charsOk = 1;
    for (int c = 0; c < CH_COUNT; c++) {
        for (int l = 0; l < LANG_COUNT; l++) {
            langSet(l);
            int w = utf8Width(storyCharName(c));
            if (c != CH_YOU && (w == 0 || w > 18)) { charsOk = 0; printf("    ten nhan vat %d sai\n", c); }
        }
        if (storyCharColor(c) < 1 || storyCharColor(c) > 15) charsOk = 0;
        unsigned avgN, avgS;
        int nN = avatarColors(c, AV_NORMAL, &avgN);
        avatarColors(c, AV_SHADOW, &avgS);
        if (nN < 12 || avgS >= avgN) {   /* sprite pixel art: bang mau han che (~16-32 mau) */
            charsOk = 0; printf("    chan dung %d sai (%d mau)\n", c, nN); }
    }
    langSet(LANG_VI);
    CHECK(charsOk);
    avatarFreeCache();
    CHECK(strcmp(storyCharName(CH_YOU), settings.name[0]) == 0 && strcmp(storyCharName(CH_NARRATOR), "") == 0);
    CHECK(strcmp(storyCharName(CH_HERMIT), "Ẩn sĩ") == 0);

    /* 20 chuong: du lieu hop le, loi thoai du 2 ngon ngu va vua khung */
    int dataOk = 1;
    CHECK(storyGet(-1) == NULL && storyGet(STORY_CHAPTERS) == NULL);
    for (int i = 0; i < STORY_CHAPTERS; i++) {
        const Chapter *ch = storyGet(i);
        int ok = ch != NULL
            && ch->part == i / 5                                              /* 4 phan x 5 chuong */
            && storyWidthOk(ch->title, 30)                                     /* vua 1 dong danh sach chuong */
            && ch->opponent > CH_YOU && ch->opponent < CH_COUNT
            && (ch->aiLevel == AI_EASY || ch->aiLevel == AI_MEDIUM || ch->aiLevel == AI_HARD)
            && (ch->timeLimit == TIME_5_MIN || ch->timeLimit == TIME_10_MIN || ch->timeLimit == TIME_15_MIN)
            && (ch->allowUndo == 0 || ch->allowUndo == 1)
            && storyGroupOk(ch->intro, STORY_INTRO_LINES)
            && storyGroupOk(ch->win, STORY_WIN_LINES)
            && storyGroupOk(ch->lose, STORY_LOSE_LINES);
        if (!ok) { dataOk = 0; printf("    chuong %d sai du lieu\n", i + 1); }
    }
    CHECK(dataOk);
    int proOk = 1;                                                    /* phan mo dau: du 2 ngon ngu, vua 4 dong */
    for (int l = 0; l < LANG_COUNT; l++) {
        langSet(l);
        for (int k = 0; k < STORY_PROLOGUE; k++) {
            const char *t = storyPrologue(k);
            if (!t[0] || storyWrap(t, STORY_TEXT_W, 8, s, n) > 4) { proOk = 0; printf("    mo dau %d sai\n", k); }
        }
    }
    langSet(LANG_VI);
    CHECK(proOk && storyPrologue(-1)[0] == 0 && storyPrologue(STORY_PROLOGUE)[0] == 0);
    int mono = 1;                                                     /* do kho khong giam dan */
    for (int i = 1; i < STORY_CHAPTERS; i++) if (storyGet(i)->aiLevel < storyGet(i - 1)->aiLevel) mono = 0;
    CHECK(mono);
    /* cac cau he thong chen vao doan thoai cung phai vua khung */
    int sysOk = 1;
    static const StrId sys[] = { S_STORY_DRAW, S_STORY_FINAL };
    for (size_t k = 0; k < sizeof sys / sizeof sys[0]; k++) {
        StoryLine l = { CH_NARRATOR, { trIn(LANG_VI, sys[k]), trIn(LANG_EN, sys[k]) } };
        if (!storyLineOk(&l)) sysOk = 0;
    }
    CHECK(sysOk);

    /* ten theo ngon ngu, chu tren man hinh vua cho */
    langSet(LANG_EN);
    CHECK(strcmp(storyText(storyGet(0)->title), "The oath under the oak") == 0 && strcmp(storyPartName(3), "Part 4 - Dragon Peak") == 0);
    CHECK(strcmp(storyCharName(CH_HERMIT), "The Hermit") == 0);
    langSet(LANG_VI);
    CHECK(strcmp(storyText(storyGet(0)->title), "Lời thề dưới gốc sồi") == 0 && strcmp(storyPartName(0), "Phần 1 - Làng Khởi Đầu") == 0);
    CHECK(strcmp(storyPartName(9), "") == 0);
    StoryText none = { NULL, NULL };
    CHECK(strcmp(storyText(none), "") == 0);
    /* chu tren cua so do hoa: nut / nhan / goi y khong qua dai (do rong co dinh) */
    int uiOk = 1;
    static const StrId buttons[] = { S_GUI_PLAY, S_GUI_START_MATCH, S_GUI_BACK_LIST, S_GUI_NEXT_CHAPTER, S_GUI_REMATCH,
                                     S_GUI_CONTINUE, S_GUI_KEEP_PLAYING, S_GUI_CONFIRM_YES, S_GUI_LOCKED };
    static const StrId smallBtns[] = { S_GUI_UNDO, S_GUI_GIVE_UP, S_GUI_SKIP };
    for (int l = 0; l < LANG_COUNT; l++) {
        char b[200];
        for (size_t k = 0; k < sizeof buttons / sizeof buttons[0]; k++)
            if (utf8Width(trIn(l, buttons[k])) > 22) { uiOk = 0; printf("    nut qua dai: %d\n", (int)buttons[k]); }
        for (size_t k = 0; k < sizeof smallBtns / sizeof smallBtns[0]; k++)
            if (utf8Width(trIn(l, smallBtns[k])) > 15) { uiOk = 0; printf("    nut nho qua dai: %d\n", (int)smallBtns[k]); }
        for (int r = S_STORY_RESULT_WIN; r <= S_STORY_RESULT_DRAW; r++)
            if (utf8Width(trIn(l, (StrId)r)) > 14) uiOk = 0;                 /* chu to trong khung ket qua */
        if (utf8Width(trIn(l, S_GUI_HINT_SELECT)) > 90 || utf8Width(trIn(l, S_GUI_HINT_DIALOG)) > 90
            || utf8Width(trIn(l, S_GUI_HINT_MATCH)) > 90) uiOk = 0;
        snprintf(b, sizeof b, trIn(l, S_STORY_MATCH_INFO), trIn(l, S_LEVEL_MEDIUM), 15);
        if (utf8Width(b) > 32) uiOk = 0;                                      /* khung VS rong 260 */
        langSet(l);
        for (int p = 0; p < STORY_PARTS; p++)
            if (utf8Width(storyText(storyBoard(p)->name)) > 32 || utf8Width(storyPartName(p)) > 24) uiOk = 0;
    }
    langSet(LANG_VI);
    CHECK(uiOk);

    /* ban co theo phan: phan 1 la nen dat 15 x 15 (vach bang que) */
    CHECK(storyBoard(0)->rows == 15 && storyBoard(0)->cols == 15 && storyBoard(0)->style == BOARD_STYLE_GROUND);
    CHECK(storyChapterBoard(0)->rows == 15 && storyChapterBoard(0)->cols == 15 && storyChapterBoard(0)->style == BOARD_STYLE_GROUND);
    CHECK(storyChapterBoard(1) == storyBoard(0) && storyChapterBoard(19) == storyBoard(3));
    CHECK(utf8Width(storyText(storyChapterBoard(0)->name)) <= 32);
    CHECK(storyBoard(1)->style == BOARD_STYLE_WOOD && storyBoard(2)->style == BOARD_STYLE_TOURNAMENT
          && storyBoard(3)->style == BOARD_STYLE_TOURNAMENT);   /* Phan 4: ban da (khong con ban giao diem) */
    CHECK(storyBoard(-1) == storyBoard(0) && storyBoard(9) == storyBoard(0));
    int boardsOk = 1;
    for (int p = 0; p < STORY_PARTS; p++) {
        const StoryBoard *sb = storyBoard(p);
        if (sb->rows < WIN_LEN || sb->cols < WIN_LEN || sb->rows > BOARD_MAX_ROWS || sb->cols > BOARD_MAX_COLS
            || sb->rows > AI_MAX_ROWS || sb->cols > AI_MAX_COLS) boardsOk = 0;
    }
    CHECK(boardsOk);

    /* tien trinh: mo khoa tung chuong, khong lui, luu / doc file */
    rename(STORY_FILE, "__story_backup.txt");
    storyLoad();                                                 /* chua co file -> 0 */
    CHECK(storyCleared() == 0 && storyUnlocked(0) && !storyUnlocked(1) && !storyUnlocked(-1));
    storyMarkWon(0);
    CHECK(storyCleared() == 1 && storyUnlocked(1) && !storyUnlocked(2));
    storyMarkWon(5);                                             /* (khong xay ra trong game) nhay toi chuong 6 */
    CHECK(storyCleared() == 6);
    storyMarkWon(2);                                             /* thang lai chuong cu: khong lui */
    CHECK(storyCleared() == 6);
    storyMarkWon(STORY_CHAPTERS);                                /* ngoai pham vi: bo qua */
    CHECK(storyCleared() == 6);
    CHECK(storySave() == SAVE_OK);
    storyReset();
    CHECK(storyCleared() == 0);
    storyLoad();
    CHECK(storyCleared() == 6 && storyUnlocked(6) && !storyUnlocked(7));
    storyMarkWon(STORY_CHAPTERS - 1);
    CHECK(storyCleared() == STORY_CHAPTERS && storyUnlocked(STORY_CHAPTERS - 1) && !storyUnlocked(STORY_CHAPTERS));
    FILE *f = fopen(STORY_FILE, "w"); fputs("cleared=999\n", f); fclose(f);
    storyLoad(); CHECK(storyCleared() == STORY_CHAPTERS);        /* so qua lon -> 20 */
    f = fopen(STORY_FILE, "w"); fputs("cleared=-3\n", f); fclose(f);
    storyLoad(); CHECK(storyCleared() == 0);
    f = fopen(STORY_FILE, "w"); fputs("rac\n", f); fclose(f);
    storyLoad(); CHECK(storyCleared() == 0);                     /* file hong -> 0 */

    /* ten nhan vat chinh: mac dinh lay tu Cai dat, dat rieng thi luu cung tien trinh */
    Settings keepS = settings;
    snprintf(settings.name[0], NAME_LEN, "An");
    CHECK(strcmp(storyPlayerName(), "An") == 0 && strcmp(storyCharName(CH_YOU), "An") == 0);
    storySetPlayerName("   ");
    storySetPlayerName(NULL);
    CHECK(strcmp(storyPlayerName(), "An") == 0);                   /* bo trong: giu ten */
    storySetPlayerName("Bình An");
    CHECK(strcmp(storyPlayerName(), "Bình An") == 0 && strcmp(storyCharName(CH_YOU), "Bình An") == 0);
    storyReset();
    storyMarkWon(2);
    CHECK(storySave() == SAVE_OK);
    storyReset();
    storyLoad();
    CHECK(storyCleared() == 3 && strcmp(storyPlayerName(), "Bình An") == 0);
    f = fopen(STORY_FILE, "wb"); fputs("cleared=1\r\nname=Lan\r\n", f); fclose(f);   /* file Windows (CRLF) */
    storyLoad();
    CHECK(storyCleared() == 1 && strcmp(storyPlayerName(), "Lan") == 0);
    f = fopen(STORY_FILE, "w"); fputs("cleared=4\n", f); fclose(f);   /* file cu: chua co ten */
    storyLoad();
    CHECK(storyCleared() == 4 && strcmp(storyPlayerName(), "An") == 0);
    settings = keepS;
    remove(STORY_FILE);
    rename("__story_backup.txt", STORY_FILE);
    storyReset();
}


/* Danh lien tiep cac o theo thu tu (X, O, X, ...). Tra ve ket qua nuoc cuoi. */
static int playSeq(Board *b, const int (*rc)[2], int n) {
    int res = RES_NONE;
    for (int k = 0; k < n; k++) res = boardPlay(b, rc[k][0], rc[k][1]);
    return res;
}

static void testAnyBoard(void) {
    printf("ban co kich thuoc bat ky (cot truyen)\n");
    Board b;
    boardInit(&b, 30, 20);
    CHECK(b.rows == 30 && b.cols == 20 && b.turn == 1 && b.moves == 0);
    boardInit(&b, 2, 99);
    CHECK(b.rows == WIN_LEN && b.cols == BOARD_MAX_COLS);              /* kich thuoc bi gioi han */

    boardInit(&b, 30, 20);
    CHECK(boardInside(&b, 29, 19) && !boardInside(&b, 30, 0) && !boardInside(&b, 0, 20) && !boardInside(&b, -1, 0));
    CHECK(boardPlay(&b, 30, 0) == BOARD_ILLEGAL && b.moves == 0);
    CHECK(boardPlay(&b, 0, 0) == RES_NONE && b.cell[0][0] == 1 && b.turn == -1);
    CHECK(boardPlay(&b, 0, 0) == BOARD_ILLEGAL && b.turn == -1);     /* o da co quan */

    /* X thang hang ngang sat goc duoi phai cua giay vo (hang 29, cot 15..19) */
    boardInit(&b, 30, 20);
    static const int h[][2] = { {29,15},{0,0}, {29,16},{0,1}, {29,17},{0,2}, {29,18},{5,5}, {29,19} };
    CHECK(playSeq(&b, h, 9) == RES_X_WIN && b.winCount == 5 && b.winR[0] == 29 && b.winC[0] == 15 && b.winC[4] == 19);
    CHECK(boardPlay(&b, 10, 10) == BOARD_ILLEGAL);                     /* van da ket thuc */

    /* O thang hang doc o cot cuoi, nuoc cuoi danh vao giua */
    boardInit(&b, 30, 20);
    static const int v[][2] = { {0,0},{25,19}, {0,2},{26,19}, {0,4},{28,19}, {2,2},{29,19}, {4,4},{27,19} };
    CHECK(playSeq(&b, v, 10) == RES_O_WIN && b.winCount == 5 && b.winR[0] == 25 && b.winR[4] == 29);

    /* cheo / ; 6 quan van thang */
    boardInit(&b, 15, 15);
    static const int d[][2] = { {10,0},{0,14}, {9,1},{1,14}, {8,2},{2,14}, {7,3},{0,12}, {5,5},{0,10}, {6,4} };
    CHECK(playSeq(&b, d, 11) == RES_X_WIN && b.winCount == 6);

    /* hoa: ban 5x5 day ma khong ai co 5 */
    boardInit(&b, 5, 5);
    static const char pat[5][6] = { "XXOOX", "OOXXO", "XXOOX", "OOXXO", "XXOOX" };
    int xs[13][2], os[12][2], nx = 0, no = 0, res = RES_NONE;
    for (int r = 0; r < 5; r++)
        for (int c = 0; c < 5; c++) {
            if (pat[r][c] == 'X') { xs[nx][0] = r; xs[nx][1] = c; nx++; }
            else { os[no][0] = r; os[no][1] = c; no++; }
        }
    for (int k = 0; k < 13 && res == RES_NONE; k++) {
        res = boardPlay(&b, xs[k][0], xs[k][1]);
        if (k < 12 && res == RES_NONE) res = boardPlay(&b, os[k][0], os[k][1]);
    }
    CHECK(res == RES_DRAW && b.moves == 25 && b.winCount == 0);

    /* di lai */
    boardInit(&b, 30, 20);
    int r, c;
    CHECK(boardUndo(&b, &r, &c) == 0 && boardLastMove(&b, &r, &c) == 0);
    boardPlay(&b, 3, 4); boardPlay(&b, 5, 6);
    CHECK(boardLastMove(&b, &r, &c) && r == 5 && c == 6);
    CHECK(boardUndo(&b, &r, &c) && r == 5 && c == 6 && b.cell[5][6] == 0 && b.turn == -1 && b.moves == 1);
    CHECK(boardUndo(&b, &r, &c) && r == 3 && c == 4 && b.turn == 1 && b.moves == 0);
    boardInit(&b, 30, 20);
    CHECK(playSeq(&b, h, 9) == RES_X_WIN);
    CHECK(boardUndo(&b, &r, &c) && b.winCount == 0 && boardPlay(&b, 29, 19) == RES_X_WIN);   /* danh lai -> thang lai */

    /* may tren giay vo 30x20: chan 4 quan cua X o mep duoi, va tu thang khi co 4 */
    static signed char g[AI_MAX_ROWS][AI_MAX_COLS];
    memset(g, 0, sizeof g);
    for (int k = 15; k <= 18; k++) g[29][k] = 1;
    g[5][5] = g[6][6] = g[7][7] = -1;
    int okBlock = 1;
    for (int level = AI_EASY; level <= AI_HARD; level++) {
        r = c = -1;
        if (!aiChooseMoveGrid(level, -1, &g[0][0], 30, 20, AI_MAX_COLS, 0, &r, &c)
            || !(r == 29 && (c == 14 || c == 19))) okBlock = 0;
    }
    CHECK(okBlock);
    for (int k = 10; k <= 13; k++) g[k][0] = -1;                        /* O co 4 quan o cot 0 */
    r = c = -1;
    CHECK(aiChooseMoveGrid(AI_MEDIUM, -1, &g[0][0], 30, 20, AI_MAX_COLS, 0, &r, &c) && c == 0 && (r == 9 || r == 14));
    CHECK(aiChooseMoveGrid(AI_EASY, -1, &g[0][0], 31, 20, AI_MAX_COLS, 0, &r, &c) == 0);   /* qua lon */
    /* ban trong: may danh gan giua ban */
    memset(g, 0, sizeof g);
    CHECK(aiChooseMoveGrid(AI_HARD, -1, &g[0][0], 30, 20, AI_MAX_COLS, 0, &r, &c) && r == 15 && c == 10);
    /* ---- luat Gomoku chuan (Phan 4): chi DUNG 5 quan moi thang ---- */
    CHECK(storyBoard(3)->exactFive == 0 && storyBoard(0)->exactFive == 0 && storyBoard(1)->exactFive == 0
          && storyBoard(2)->exactFive == 0);                       /* cot truyen khong dung luat dung 5 (bo tu Phan 4) */
    /* hang 6 quan: luat tu do thang, luat dung 5 khong thang (bao lastOverline) */
    static const int six[][2] = { {7,0},{0,0}, {7,1},{0,2}, {7,2},{0,4}, {7,4},{0,6}, {7,5},{0,8}, {7,3} };
    boardInit(&b, 15, 15);
    CHECK(playSeq(&b, six, 11) == RES_X_WIN && b.winCount == 6);
    boardInit(&b, 15, 15);
    b.exactFive = 1;
    CHECK(playSeq(&b, six, 11) == RES_NONE && b.lastOverline && b.winCount == 0 && b.turn == -1);
    /* dung 5 quan (dau con lai bi chan / trong) van thang; nuoc khong tao hang 6 thi lastOverline = 0 */
    boardInit(&b, 15, 15);
    b.exactFive = 1;
    static const int five[][2] = { {7,0},{7,5}, {7,1},{0,0}, {7,2},{0,2}, {7,3},{0,4}, {7,4} };
    CHECK(playSeq(&b, five, 9) == RES_X_WIN && b.winCount == 5 && !b.lastOverline);
    /* hang 6 o huong nay nhung dung 5 o huong khac -> van thang */
    boardInit(&b, 15, 15);
    b.exactFive = 1;
    static const int mix5[][2] = { {7,2},{0,0}, {7,3},{0,2}, {7,5},{0,4}, {7,6},{0,6}, {7,7},{0,8},
                                   {3,4},{1,1}, {4,4},{1,3}, {5,4},{1,5}, {6,4},{14,14}, {7,4} };
    CHECK(playSeq(&b, mix5, 19) == RES_X_WIN && b.winCount == 5 && b.winC[0] == 4 && b.winC[4] == 4);

    /* may theo luat dung 5: tu thang bang o tao DUNG 5, khong chon o tao hang 6 */
    memset(g, 0, sizeof g);
    g[5][0] = g[5][2] = g[5][3] = g[5][4] = g[5][5] = -1;     /* O: (5,1) -> 6 quan, (5,6) -> dung 5 */
    g[10][10] = g[11][11] = 1;
    r = c = -1;
    CHECK(aiChooseMoveGrid(AI_MEDIUM, -1, &g[0][0], 15, 15, AI_MAX_COLS, 0, &r, &c) && r == 5 && c == 1);   /* tu do: o dau tien */
    int exactOk = 1;
    for (int level = AI_EASY; level <= AI_HARD; level++) {
        r = c = -1;
        if (!aiChooseMoveGrid(level, -1, &g[0][0], 15, 15, AI_MAX_COLS, 1, &r, &c) || r != 5 || c != 6) exactOk = 0;
    }
    CHECK(exactOk);
    /* may chan dung cho X thang that (o tao dung 5), khong phi nuoc vao o chi tao hang 6 */
    memset(g, 0, sizeof g);
    g[8][0] = g[8][2] = g[8][3] = g[8][4] = g[8][5] = 1;      /* X: (8,1) -> 6 quan, (8,6) -> dung 5 */
    g[2][12] = g[3][12] = -1;
    exactOk = 1;
    for (int level = AI_EASY; level <= AI_HARD; level++) {
        r = c = -1;
        if (!aiChooseMoveGrid(level, -1, &g[0][0], 15, 15, AI_MAX_COLS, 1, &r, &c) || r != 8 || c != 6) exactOk = 0;
    }
    CHECK(exactOk);

    /* sau khi dung ban 30x20, che do console (12x12) van dung kich thuoc cu */
    resetData();
    currX = 6; currY = 6; turn = 1; checkLegalEnter(1);
    CHECK(aiChooseMove(AI_MEDIUM, -1, &r, &c) && r >= 0 && r < BOARD_SIZE && c >= 0 && c < BOARD_SIZE);
}

int main(void) {
    testWinLines();
    testLoadState();
    testFileNames();
    testPlayerNames();
    testUtf8();
    testHistorySettings();
    testLang();
    testSaveLoad();
    testBoardSave();
    testVideoExport();
    testSound();
    testAI();
    testUndo();
    testClock();
    testStory();
    testAnyBoard();
    printf("\n%d dung, %d sai\n", passed, failed);
    return failed ? 1 : 0;
}
