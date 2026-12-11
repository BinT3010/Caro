#pragma once
#include <stddef.h>   /* size_t */
#include "model.h"
/* ===================== STORAGE: doc/ghi tap tin =====================
 * - Luu / tai van co dang choi (phim L / T)
 * - Lich su cac van da dau (caro_history.txt)
 * - Cai dat am thanh + ten nguoi choi (caro_settings.cfg)
 * Chi dung stdio nen khong phu thuoc Windows (tru ham liet ke file).
 */

#define SAVE_EXT ".caro"
#define FILE_BASE_MAX 40            /* toi da ky tu nguoi dung go cho ten file */
#define FILE_NAME_LEN 48
#define HISTORY_FILE "caro_history.txt"
#define SETTINGS_FILE "caro_settings.cfg"

#define SAVE_OK 0
#define SAVE_ERR_IO 1               /* khong mo/ghi/doc duoc file */
#define SAVE_ERR_FORMAT 2           /* file sai dinh dang hoac sai luat */

typedef char FileName[FILE_NAME_LEN];

/* ---- ten file ---- */
void sanitizeName(char *dst, const char *src);     /* ten nguoi choi hop le, khong rong */
/* Dat ten nguoi choi idx (0 = X, 1 = O) cho van dau hien tai (chi doi session, khong doi Settings). */
#define NAME_OK 0                   /* da doi ten */
#define NAME_KEPT 1                 /* bo trong -> giu ten cu */
#define NAME_DUPLICATE 2            /* trung ten nguoi con lai -> khong doi */
int  setPlayerName(int idx, const char *typed);
/* Dam bao ten ket thuc bang .caro (them neu thieu). Tra ve 0 neu ten khong hop le
 * (rong, bat dau bang '.', ten thiet bi Windows nhu CON/NUL/COM1, qua dai). */
int  normalizeFileName(char *name, size_t cap);
int  fileExists(const char *name);

/* ---- luu / tai van ---- */
int  saveGame(const char *file);
int  loadGame(const char *file);
int  listSaves(FileName *names, int max);          /* liet ke *.caro trong thu muc hien tai */

/* ---- luu / tai van cua giao dien do hoa (ban co bat ky + san dau) ----
 * "CARO-SAVE 2": nhu ban 1 nhung them kich thuoc "size <hang> <cot>", "arena <0..3>" va cac
 * dong tuy chon: "status <daXong> <ketQua> <hetGio>", "story <0..20>", "chars <cX> <cO>",
 * "exact5 <0|1>", "history <soNuoc>" (thu tu tung nuoc di + dong ho con lai de xem lai / xuat video).
 * loadBoardGame doc duoc ca file cu "CARO-SAVE 1" (ban console 12 x 12, arena = -1) va file
 * "CARO-SAVE 2" cu chua co cac dong moi (mac dinh: van chua xong). */
#define SAVE_MAX_SIDE 30
#define SAVE_MAX_MOVES (SAVE_MAX_SIDE * SAVE_MAX_SIDE)
typedef struct {
    int version;                    /* 1 = file console 12 x 12, 2 = file giao dien do hoa */
    int rows, cols;
    int arena;                      /* 0..3 = san (ban co cua phan cot truyen); -1 = file cu */
    int mode;                       /* AI_NONE (2 nguoi) / AI_EASY / AI_MEDIUM / AI_HARD */
    char name[2][NAME_LEN];
    int wins[2], draws;
    int elapsed;                    /* giay da choi */
    int curR, curC;
    int limit;                      /* giay moi ben (300 / 600 / 900) */
    long left[2];                   /* ms con lai cua X / O */
    signed char cell[SAVE_MAX_SIDE][SAVE_MAX_SIDE];    /* 0 / 1 (X) / -1 (O) */
    int turn, moves;                /* suy ra tu ban co khi tai */
    int finished;                   /* 0 = chua xong (danh tiep), 1 = da ket thuc (xem lai / tai video) */
    int result;                     /* RES_NONE (chua xong) / RES_X_WIN / RES_O_WIN / RES_DRAW */
    int timeout;                    /* 1 = ket thuc do het gio, 0 = 5 quan / hoa */
    int storyChapter;               /* 0 = van tu do (PvP / PvE), 1..20 = chuong cot truyen */
    int hasChars;                   /* 1 = da luu nhan vat cua 2 ben trong chars[] */
    int chars[2];                   /* chi so nhan vat (0..CH_COUNT-1) cho X / O */
    int exactFive;                  /* 1 = luat dung 5 quan, 0 = luat thuong (>= 5) */
    int histCount;                  /* so nuoc trong lich su nuoc di (0 neu file cu) */
    short histR[SAVE_MAX_MOVES];    /* thu tu nuoc di: hang */
    short histC[SAVE_MAX_MOVES];    /* thu tu nuoc di: cot */
    long histLeft[SAVE_MAX_MOVES][2]; /* ms con lai cua X / O sau moi nuoc (0 neu khong luu) */
} GameSave;
int  saveBoardGame(const char *file, const GameSave *g);
int  loadBoardGame(const char *file, GameSave *g);  /* SAVE_OK / SAVE_ERR_IO / SAVE_ERR_FORMAT */

/* ---- lich su ---- */
#define MAX_HISTORY 1000
typedef struct {
    char when[17];                  /* "YYYY-MM-DD HH:MM" */
    int result;                     /* RES_X_WIN / RES_O_WIN / RES_DRAW */
    char name[2][NAME_LEN];
    int moves;
    int seconds;
} HistoryEntry;

extern HistoryEntry history[MAX_HISTORY];
extern int historyCount;

int  historyAppend(int result);     /* ghi van vua ket thuc (dung session + totalMoves + dong ho) */
/* Ghi 1 van bat ky (cot truyen: ban co rieng, khong dung session). */
int  historyAppendEntry(int result, const char *nameX, const char *nameO, int moves, int seconds);
int  historyLoad(void);             /* doc file vao history[]; tra ve so van */
int  historyClear(void);

/* ---- cai dat ---- */
void settingsLoad(void);
int  settingsSave(void);
/* Doi ngon ngu (LANG_VI / LANG_EN) ngay lap tuc. Ten nguoi choi con la ten mac dinh
 * ("Người chơi 1") thi doi theo ngon ngu moi ("Player 1"); ten tu dat giu nguyen. */
void settingsSetLanguage(int lang);
