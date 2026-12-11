#pragma once
/* ===================== LANG: chu hien thi theo ngon ngu =====================
 * Moi chu tren man hinh lay qua tr(S_...) thay vi viet thang trong code.
 * Them 1 cau moi: them 1 ma vao enum StrId duoi day, roi them ban dich cho
 * CA HAI ngon ngu trong lang.c (test_logic kiem tra khong thieu cau nao va
 * cac %d / %s cua 2 ban dich phai giong nhau).
 * Khong phu thuoc Windows (test duoc doc lap).
 */

enum { LANG_VI = 0, LANG_EN = 1, LANG_COUNT };

typedef enum {
    /* ---- menu ---- */
    S_MENU_NEW, S_MENU_LOAD, S_MENU_HISTORY, S_MENU_SETTINGS, S_MENU_EXIT,
    S_TITLE_NEW_GAME, S_MODE_2P, S_MODE_AI_EASY, S_MODE_AI_MEDIUM, S_MODE_AI_HARD, S_BACK,
    S_TITLE_TIME, S_TIME_5, S_TIME_10, S_TIME_15,
    S_HELP_MENU,
    /* ---- may (AI) ---- */
    S_AI_EASY, S_AI_MEDIUM, S_AI_HARD,
    S_AIMODE_EASY, S_AIMODE_MEDIUM, S_AIMODE_HARD, S_AIMODE_2P,
    /* ---- bang thong so (HUD) ---- */
    S_HUD_TIME_LEFT,        /* %02d %02d %s */
    S_HUD_TOTAL_TIME,       /* %02d %02d */
    S_HUD_LIMIT,            /* %d */
    S_HUD_TURN,             /* %c %s */
    S_HUD_MOVES,            /* %d */
    S_HUD_WINLOSS,          /* %d %d */
    S_HUD_DRAWS,            /* %d %d */
    S_HUD_KEYS_MOVE, S_HUD_KEYS_ENTER, S_HUD_KEYS_SAVE, S_HUD_KEYS_ESC,
    S_HUD_UNDO,             /* %d */
    /* ---- ket thuc van ---- */
    S_AI_WON,               /* %s */
    S_YOU_BEAT_AI,          /* %s %s */
    S_X_WON,                /* %s */
    S_O_WON,                /* %s */
    S_DRAW,
    S_TIMEOUT_PREFIX,
    S_END_REPLAY, S_END_MENU,
    /* ---- cai dat ---- */
    S_TITLE_SETTINGS,
    S_SET_SOUND,            /* %s */
    S_ON, S_OFF,
    S_SET_VOLUME,           /* %s %3d */
    S_SET_NAME1, S_SET_NAME2,   /* %s */
    S_SET_LANGUAGE,         /* %s */
    S_LANG_NAME,            /* ten ngon ngu nay: "Tiếng Việt" / "English" */
    S_SET_TEST_SOUND,
    S_HELP_SETTINGS1, S_HELP_SETTINGS2,
    S_PROMPT_NEW_NAME,
    /* ---- lich su ---- */
    S_TITLE_HISTORY,
    S_HIST_SUMMARY,         /* %d %d %d %d */
    S_HIST_COL_WHEN, S_HIST_COL_X, S_HIST_COL_O, S_HIST_COL_RESULT, S_HIST_COL_MOVES, S_HIST_COL_TIME,
    S_HIST_X_WIN, S_HIST_O_WIN, S_HIST_DRAW,
    S_HIST_EMPTY,
    S_HELP_HISTORY1, S_HELP_HISTORY2,
    S_CONFIRM_CLEAR_HISTORY,
    /* ---- luu / tai ---- */
    S_SAVE_LIST_TITLE, S_SAVE_LIST_EMPTY,
    S_SAVE_LIST_MORE,       /* %d */
    S_PROMPT_SAVE, S_PROMPT_LOAD,
    S_BAD_FILE_NAME_LONG, S_BAD_FILE_NAME,
    S_CONFIRM_OVERWRITE,
    S_SAVED,                /* %s */
    S_SAVE_FAILED,
    S_LOADED_FROM,          /* %s */
    S_LOAD_IO_ERROR, S_LOAD_BAD_FILE,
    S_LOADED_CONTINUE,
    S_TITLE_LOAD,
    /* ---- trong van ---- */
    S_ASK_LEAVE,
    S_AI_THINKING,
    S_UNDO_ONLY_AI, S_UNDO_NONE, S_UNDO_DONE,
    S_CELL_TAKEN,
    /* ---- dat ten ---- */
    S_TITLE_NAMES,
    S_NAMES_HELP,           /* %d */
    S_NAME_PROMPT,          /* %c */
    S_NAME_DONE,            /* %c */
    S_NAME_OPPONENT,
    S_NAME_DUPLICATE,
    S_DEFAULT_PLAYER,       /* ten khi bo trong hoan toan */
    S_DEFAULT_PLAYER1, S_DEFAULT_PLAYER2,
    /* ---- sanh cho (man hinh chinh) ---- */
    S_LOBBY_TITLE,          /* tieu de the menu */
    S_LOBBY_SUBTITLE,       /* dong gioi thieu duoi logo */
    S_LOBBY_HINT,           /* huong dan chuot / phim */
    S_LOBBY_WINDOW_TITLE,
    S_LOBBY_SOUND,          /* %s */
    S_LOBBY_LANG,           /* %s */
    /* ---- cot truyen ---- */
    S_MENU_STORY,
    S_STORY_PROGRESS,       /* %d %d */
    S_STORY_CHAPTER,        /* %d %s */
    S_LEVEL_EASY, S_LEVEL_MEDIUM, S_LEVEL_HARD,
    S_STORY_LOCKED_HINT, S_STORY_DRAW, S_STORY_FINAL,
    S_STORY_RESULT_WIN, S_STORY_RESULT_LOSE, S_STORY_RESULT_DRAW,
    S_STORY_NO_UNDO,
    S_STORY_MATCH_INFO,     /* %s %d */
    S_STORY_CHAPTER_NO,     /* %d */
    S_STORY_UNLOCKED,       /* %d */
    S_STORY_NAME_HELP,
    /* ---- cot truyen: cua so do hoa ---- */
    S_GUI_WINDOW_TITLE,
    S_GUI_TITLE,
    S_GUI_SUBTITLE,
    S_GUI_PLAY,
    S_GUI_START_MATCH,
    S_GUI_BACK_LIST,
    S_GUI_NEXT_CHAPTER,
    S_GUI_REMATCH,
    S_GUI_SKIP,
    S_GUI_CONTINUE,
    S_GUI_UNDO,
    S_GUI_GIVE_UP,
    S_GUI_YOUR_TURN,
    S_GUI_THINKING,
    S_GUI_CONFIRM_QUIT,
    S_GUI_CONFIRM_QUIT_SUB,
    S_GUI_KEEP_PLAYING,
    S_GUI_CONFIRM_YES,
    S_GUI_TIMEOUT,
    S_GUI_MOVES,
    S_GUI_CHIP_LEVEL,
    S_GUI_CHIP_TIME,
    S_GUI_CHIP_UNDO_YES,
    S_GUI_CHIP_UNDO_NO,
    S_GUI_CHIP_EXACT5,
    S_GUI_RULE_EXACT5,
    S_GUI_OVERLINE,
    S_GUI_OPPONENT,
    S_GUI_LOCKED,
    S_GUI_CLICK_CONTINUE,
    S_GUI_HINT_SELECT,
    S_GUI_HINT_DIALOG,
    S_GUI_HINT_MATCH,
    S_STORY_NIGHT,
    S_GUI_NAME_TITLE,
    S_GUI_NAME_EMPTY,
    S_GUI_PROLOGUE,
    S_GUI_HINT_PROLOGUE,
    S_GUI_NEXT,
    S_PRO_T1, S_PRO_T2, S_PRO_T3, S_PRO_T4, S_PRO_T5,
    S_GUI_NAME_HELP,
    S_GUI_NAME_OK,
    S_GUI_HINT_NAME,
    /* ---- nguoi dau nguoi (giao dien do hoa) ---- */
    S_PVP_WINDOW_TITLE,
    S_PVP_TITLE,
    S_PVP_STEP_NAME1,
    S_PVP_STEP_NAME2,
    S_PVP_STEP_CHAR,
    S_PVP_STEP_TIME,
    S_PVP_STEP_ARENA,
    S_PVP_CHAR_TITLE1,
    S_PVP_CHAR_TITLE2,
    S_PVP_CHAR_PICKING,
    S_PVP_CHAR_READY,
    S_PVP_CHAR_WAIT,
    S_PVP_CHAR_YOU,
    S_PVP_CHAR_MERLIN_DARK,
    S_PVP_HINT_CHAR,
    S_PVP_NAME_TITLE1,
    S_PVP_NAME_TITLE2,
    S_PVP_NAME_HELP,
    S_PVP_NAME_DEFAULT,
    S_PVP_NAME_EMPTY,
    S_PVP_NEXT,
    S_PVP_BACK,
    S_PVP_HINT_NAME,
    S_PVP_TIME_TITLE,
    S_PVP_MINUTES,
    S_PVP_TIME_DESC1,
    S_PVP_TIME_DESC2,
    S_PVP_TIME_DESC3,
    S_PVP_HINT_PICK,
    S_PVP_ARENA_TITLE,
    S_PVP_PLAY,
    S_PVP_TURN,
    S_PVP_WINS,
    S_PVP_SCORE,
    S_PVP_LOBBY,
    S_PVP_NO_UNDO,
    S_PVP_HINT_OVER,
    /* ---- van moi / tai van / lich su / cai dat (giao dien do hoa) ---- */
    S_GAME_WINDOW_TITLE,
    S_GAME_AI_WINDOW_TITLE,
    S_GAME_MODE_TITLE,
    S_GAME_STEP_MODE,
    S_GAME_STEP_LEVEL,
    S_GAME_STEP_YOU,
    S_GAME_MODE_PVP,
    S_GAME_MODE_PVP_DESC,
    S_GAME_MODE_PVE,
    S_GAME_MODE_PVE_DESC,
    S_GAME_LEVEL_TITLE,
    S_GAME_MODE_AI,
    S_GAME_AI_DESC1,
    S_GAME_AI_DESC2,
    S_GAME_AI_DESC3,
    S_GAME_HINT_MODE,
    S_GAME_TITLE_AI,
    S_GAME_NAME_YOU,
    S_GAME_OPPONENT,
    S_GAME_SAVE,
    S_GAME_SAVE_TITLE,
    S_GAME_SAVE_HELP,
    S_GAME_SAVE_PLACEHOLDER,
    S_GAME_SAVE_EXISTING,
    S_GAME_SAVE_NONE,
    S_GAME_SAVE_OK,
    S_GAME_CANCEL,
    S_GAME_OVERWRITE,
    S_GAME_OVERWRITE_YES,
    S_GAME_SAVE_EMPTY,
    S_GAME_HINT_SAVE,
    S_GAME_SAVE_QUIT,
    S_GAME_SAVED_BTN,
    S_GAME_EXIT_SAVED,
    S_GAME_QUIT_SAVED,
    S_GAME_QUIT_SAVED_SUB,
    S_GAME_QUIT_SAVED_YES,
    S_GAME_HINT_MATCH_AI,
    S_GAME_HINT_MATCH_PVP,
    S_GAME_LOADED,
    S_GAME_LOAD_WINDOW_TITLE,
    S_GAME_LOAD_TITLE,
    S_GAME_LOAD_SUB,
    S_GAME_LOAD_EMPTY,
    S_GAME_LOAD_EMPTY_SUB,
    S_GAME_LOAD_BAD,
    S_GAME_LOAD_PLAY,
    S_GAME_LOAD_HINT,
    S_GAME_LOAD_OLD_BOARD,
    S_GAME_LOAD_MOVES,
    S_GAME_LOAD_SCORE,
    S_GAME_LOAD_CLOCK,
    S_GAME_MODE_SHORT_PVP,
    S_GAME_HIST_WINDOW_TITLE,
    S_GAME_HIST_SUB,
    S_GAME_HIST_TOTAL,
    S_GAME_HIST_EMPTY,
    S_GAME_HIST_EMPTY_SUB,
    S_GAME_HIST_CLEAR,
    S_GAME_HIST_CONFIRM,
    S_GAME_HIST_CONFIRM_SUB,
    S_GAME_HIST_YES,
    S_GAME_HIST_NO,
    S_GAME_HIST_RANGE,
    S_GAME_HIST_HINT,
    S_GAME_HIST_CLEARED,
    S_GAME_SET_WINDOW_TITLE,
    S_GAME_SET_SUB,
    S_GAME_SET_SOUND,
    S_GAME_SET_SOUND_DESC,
    S_GAME_SET_VOLUME,
    S_GAME_SET_VOLUME_DESC,
    S_GAME_SET_NAME1,
    S_GAME_SET_NAME2,
    S_GAME_SET_NAME_DESC,
    S_GAME_SET_LANG,
    S_GAME_SET_LANG_DESC,
    S_GAME_SET_FULL,
    S_GAME_SET_FULL_DESC,
    S_GAME_SET_EDIT,
    S_GAME_SET_TEST,
    S_GAME_SET_DONE,
    S_GAME_SET_HINT,
    S_GAME_SET_EDIT_HINT,
    /* ---- luu tran (chua xong / da xong), xem lai & tai video ---- */
    S_GAME_SAVE_NOTE_UNFINISHED,
    S_GAME_SAVE_NOTE_FINISHED,
    S_GAME_HINT_OVER_SAVE,
    S_STORY_HINT_OVER_SAVE,
    S_STORY_HINT_MATCH_SAVE,
    S_STORY_HINT_MATCH_NO_UNDO,
    S_SAVE_TAG_UNFINISHED,
    S_SAVE_TAG_FINISHED,
    S_LOAD_NOTE_UNFINISHED,
    S_LOAD_NOTE_FINISHED,
    S_LOAD_STORY_MODE,
    S_LOAD_RES_WIN,
    S_LOAD_RES_TIMEOUT,
    S_LOAD_RES_DRAW,
    S_LOAD_BTN_REPLAY,
    S_LOAD_BTN_VIDEO,
    S_LOAD_HINT_FINISHED,
    S_REPLAY_WINDOW_TITLE,
    S_REPLAY_BADGE,
    S_REPLAY_STEP,
    S_REPLAY_START,
    S_REPLAY_PLAY,
    S_REPLAY_PAUSE,
    S_REPLAY_AGAIN,
    S_REPLAY_SPEED,
    S_REPLAY_BACK,
    S_REPLAY_HINT,
    S_VIDEO_EXPORTING,
    S_VIDEO_PROGRESS,
    S_VIDEO_ENCODING,
    S_VIDEO_DONE_TITLE,
    S_VIDEO_OPEN,
    S_VIDEO_FOLDER,
    S_VIDEO_CLOSE,
    S_VIDEO_FAILED,
    S_VIDEO_CANCELED,
    S_COUNT
} StrId;

void langSet(int lang);         /* LANG_VI / LANG_EN; gia tri khac -> LANG_VI */
int  langGet(void);
const char *tr(StrId id);                      /* cau theo ngon ngu dang chon */
const char *trIn(int lang, StrId id);          /* cau theo ngon ngu bat ky (de test, doi ten mac dinh) */
const char *langCode(int lang);                /* "vi" / "en" (ghi vao file cai dat) */
int  langFromCode(const char *code);           /* "vi"/"en" -> LANG_...; khong ro -> LANG_VI */
