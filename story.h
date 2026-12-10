#pragma once
/* ===================== STORY: che do cot truyen =====================
 * "Huyet Nguyet" - hanh trinh giai cuu cong chua (fantasy): 20 chuong = 20 dem truoc trang mau,
 * moi chuong la 1 tran dau voi may.
 * Thang chuong i thi mo khoa chuong i+1. Tien trinh luu vao STORY_FILE.
 * File nay chi chua DU LIEU (nhan vat, chuong, loi thoai) + tien trinh, khong ve
 * man hinh, khong dung Windows nen kiem thu doc lap duoc. Luong man hinh nam o
 * gui_story.c, chan dung o avatar.c.
 *
 * Them / sua noi dung: sua bang CHARACTERS / CHAPTERS trong story.c (moi cau co ban
 * Tieng Viet + English; test_logic kiem tra du ban dich va cau vua khung thoai).
 */

#define STORY_CHAPTERS 20
#define STORY_PARTS 4
#define STORY_INTRO_LINES 7         /* toi da so cau thoai truoc tran */
#define STORY_WIN_LINES 5           /* ... sau khi thang */
#define STORY_LOSE_LINES 2          /* ... sau khi thua */
#define STORY_TEXT_W 80             /* do rong 1 dong chu trong khung thoai */
#define STORY_TEXT_ROWS 3           /* 1 cau thoai toi da 3 dong */
#define STORY_FILE "caro_story.txt"

typedef struct { const char *vi, *en; } StoryText;   /* 1 cau, 2 ngon ngu */

/* Nhan vat (moi nhan vat co 1 dang ve trong bang LOOKS cua avatar.c) */
enum {
    CH_YOU, CH_JIN, CH_KRAG, CH_EITRI, CH_MERLIN, CH_KNIGHT, CH_HERMIT, CH_IGNEEL, CH_FAIRY, CH_LANG,
    CH_ARTHUR, CH_RONIN, CH_FLASHY, CH_ESCANOR, CH_YAMI, CH_KENJI, CH_SUNG, CH_PRINCESS, CH_DRAGON, CH_KING,
    CH_MERLIN_DARK, CH_LANG_MAN,    /* Merlin bi dieu khien (chuong 17), Lang dang nguoi (sau khi giai nguyen) */
    CH_COUNT
};
#define CH_NARRATOR (-1)            /* loi dan truyen (khong ai noi) */

typedef struct {
    int who;                        /* CH_... hoac CH_NARRATOR */
    StoryText text;                 /* text.vi == NULL: het doan thoai */
} StoryLine;

typedef struct {
    int part;                       /* 0..STORY_PARTS-1 */
    StoryText title;
    int opponent;                   /* CH_... (cam quan O) */
    int aiLevel;                    /* AI_EASY / AI_MEDIUM / AI_HARD (ai.h) */
    int timeLimit;                  /* giay moi ben */
    int allowUndo;                  /* 1 = duoc di lai (phim U) */
    StoryLine intro[STORY_INTRO_LINES];
    StoryLine win[STORY_WIN_LINES];
    StoryLine lose[STORY_LOSE_LINES];
} Chapter;

/* Moi phan 1 kieu ban co (doi theo boi canh truyen): GROUND = vach bang que tren nen dat (Phan 1),
 * WOOD = go soi co (Phan 2), TOURNAMENT = da khac rune / da Hac Long (Phan 3-4), PAPER/WORLD (du phong) */
enum { BOARD_STYLE_PAPER, BOARD_STYLE_WOOD, BOARD_STYLE_TOURNAMENT,
       BOARD_STYLE_WORLD, BOARD_STYLE_GROUND };   /* GROUND = vach bang que tren nen dat (Phan 1) */
typedef struct {
    int rows, cols;                 /* so hang x so cot */
    int style;                      /* BOARD_STYLE_... */
    int exactFive;                  /* 1: luat Gomoku chuan - chi dung 5 quan moi thang */
    StoryText name;
} StoryBoard;
const StoryBoard *storyBoard(int part);   /* part ngoai 0..3 -> ban cua phan 1 */
/* Ban co cua chuong idx (0..19): Phan 1 dung nen dat 15 x 15 (chuong 1: duoi goc soi); cac phan sau theo BOARDS[part]. */
const StoryBoard *storyChapterBoard(int idx);

#define STORY_PROLOGUE 5           /* so tranh phan mo dau */
/* Loi dan truyen tranh k (0..4) cua phan mo dau; tranh 3 co %s = ten nhan vat chinh. */
const char *storyPrologue(int k);
const Chapter *storyGet(int idx);   /* idx 0..19; ngoai pham vi -> NULL */
const char *storyText(StoryText t); /* cau theo ngon ngu dang chon ("" neu NULL) */
const char *storyPartName(int part);
/* Ten nhan vat. CH_YOU: storyPlayerName(). CH_NARRATOR / sai: "". */
const char *storyCharName(int who);
int  storyCharColor(int who);       /* mau ten nhan vat (mau console) */
int  storyLineCount(const StoryLine *lines, int max);   /* so cau truoc cau rong dau tien */

/* Ngat cau thanh cac dong rong toi da `width` o (ngat o dau cach; tu qua dai thi cat).
 * Ghi vi tri byte bat dau / so byte cua toi da maxRows dong vao start[] / len[].
 * Tra ve tong so dong can (co the > maxRows). */
int  storyWrap(const char *text, int width, int maxRows, int start[], int len[]);

/* ---- ten nhan vat chinh (dat khi vao cot truyen, luu cung tien trinh) ---- */
const char *storyPlayerName(void);  /* chua dat -> ten nguoi choi 1 trong Cai dat */
void storySetPlayerName(const char *typed);   /* bo trong / toan dau cach -> giu ten cu */

/* ---- tien trinh ---- */
int  storyCleared(void);            /* so chuong da qua (chuong 1..N) */
int  storyUnlocked(int idx);        /* chuong idx (0..19) da mo khoa? */
void storyMarkWon(int idx);         /* thang chuong idx: mo khoa chuong sau (khong lui tien trinh) */
void storyReset(void);              /* ve 0 (chi mo chuong 1) - khong ghi file */
void storyLoad(void);               /* doc STORY_FILE; khong co / hong -> 0 */
int  storySave(void);               /* SAVE_OK / SAVE_ERR_IO (storage.h) */
