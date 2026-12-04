#pragma once
/* ===================== BOARD: ban co kich thuoc bat ky =====================
 * Dung cho cot truyen (giay vo 30x20, ban 15x15...). Ban co console 12x12 van
 * nam trong model.c. Khong dung Windows, kiem thu doc lap duoc.
 * Quan: 1 = X (nguoi choi, di truoc), -1 = O. Ket qua: RES_... (model.h).
 */
#include "model.h"

#define BOARD_MAX_ROWS 30
#define BOARD_MAX_COLS 30
#define BOARD_MAX_CELLS (BOARD_MAX_ROWS * BOARD_MAX_COLS)

typedef struct {
    int rows, cols;
    signed char cell[BOARD_MAX_ROWS][BOARD_MAX_COLS];   /* 0 / 1 / -1 */
    int turn;                                          /* quan sap danh */
    int moves;                                         /* so quan tren ban */
    short histR[BOARD_MAX_CELLS], histC[BOARD_MAX_CELLS];
    int exactFive;                                     /* 1: luat Gomoku chuan - chi DUNG 5 quan moi thang */
    int lastOverline;                                  /* nuoc vua danh tao hang >= 6 (khong thang theo luat dung 5) */
    int winCount;                                      /* > 0: so o cua duong thang */
    short winR[BOARD_MAX_ROWS + BOARD_MAX_COLS], winC[BOARD_MAX_ROWS + BOARD_MAX_COLS];
} Board;

void boardInit(Board *b, int rows, int cols);       /* ban trong, X di truoc, luat tu do (5 quan tro len thang) */
int  boardInside(const Board *b, int r, int c);
/* Danh quan b->turn tai (r, c). Tra ve RES_NONE neu van tiep tuc (da doi luot),
 * RES_X_WIN / RES_O_WIN / RES_DRAW neu van ket thuc, -99 neu o khong hop le. */
#define BOARD_ILLEGAL (-99)
int  boardPlay(Board *b, int r, int c);
/* Xoa nuoc cuoi (tra lai luot cho ben vua danh). Tra ve 0 neu khong con nuoc. */
int  boardUndo(Board *b, int *r, int *c);
int  boardLastMove(const Board *b, int *r, int *c); /* 0 neu chua co nuoc nao */
