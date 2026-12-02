#pragma once
/* ===================== STORY: che do cot truyen =====================
 * "Duong den ngoi vuong caro": 20 chuong, moi chuong la 1 tran dau voi may.
 * Thang chuong i thi mo khoa chuong i+1. Tien trinh luu vao STORY_FILE.
 * File nay chi chua DU LIEU chuong + tien trinh (khong ve man hinh, khong dung
 * Windows) nen kiem thu doc lap duoc. Luong man hinh nam o control.c, ve o view.c.
 *
 * Them / sua noi dung 1 chuong: chi can sua bang CHAPTERS trong story.c
 * (moi cau co ban Tieng Viet + English; test_logic kiem tra du ban dich va do dai).
 */

#define STORY_CHAPTERS 20
#define STORY_PARTS 4
#define STORY_INTRO_LINES 4
#define STORY_OUTRO_LINES 2
#define STORY_LINE_MAX 84           /* do rong toi da 1 dong loi thoai (o tren man hinh) */
#define STORY_FILE "caro_story.txt"

typedef struct { const char *vi, *en; } StoryText;   /* 1 cau, 2 ngon ngu */

typedef struct {
    int part;                       /* 0..STORY_PARTS-1 */
    StoryText title;
    StoryText opponent;             /* ten doi thu (cam quan O) */
    int aiLevel;                    /* AI_EASY / AI_MEDIUM / AI_HARD (ai.h) */
    int timeLimit;                  /* giay moi ben */
    int allowUndo;                  /* 1 = duoc di lai (phim U) */
    StoryText intro[STORY_INTRO_LINES];   /* truoc tran; .vi == NULL: het loi thoai */
    StoryText win[STORY_OUTRO_LINES];     /* sau khi thang */
    StoryText lose[STORY_OUTRO_LINES];    /* sau khi thua */
} Chapter;

extern int storyChapter;            /* chuong dang dau (1..20), 0 = khong o che do cot truyen */

const Chapter *storyGet(int idx);   /* idx 0..19; ngoai pham vi -> NULL */
const char *storyText(StoryText t); /* cau theo ngon ngu dang chon ("" neu NULL) */
const char *storyPartName(int part);

/* ---- tien trinh ---- */
int  storyCleared(void);            /* so chuong da qua (chuong 1..N) */
int  storyUnlocked(int idx);        /* chuong idx (0..19) da mo khoa? */
void storyMarkWon(int idx);         /* thang chuong idx: mo khoa chuong sau (khong lui tien trinh) */
void storyReset(void);              /* ve 0 (chi mo chuong 1) - khong ghi file */
void storyLoad(void);               /* doc STORY_FILE; khong co / hong -> 0 */
int  storySave(void);               /* SAVE_OK / SAVE_ERR_IO (storage.h) */
