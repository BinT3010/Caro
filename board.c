#include <string.h>
#include "board.h"

static const int DR[4] = { 0, 1, 1, 1 };   /* ngang, doc, cheo \, cheo / */
static const int DC[4] = { 1, 0, 1, -1 };

void boardInit(Board *b, int rows, int cols) {
    memset(b, 0, sizeof *b);
    b->rows = rows < WIN_LEN ? WIN_LEN : (rows > BOARD_MAX_ROWS ? BOARD_MAX_ROWS : rows);
    b->cols = cols < WIN_LEN ? WIN_LEN : (cols > BOARD_MAX_COLS ? BOARD_MAX_COLS : cols);
    b->turn = 1;
}

int boardInside(const Board *b, int r, int c) {
    return r >= 0 && r < b->rows && c >= 0 && c < b->cols;
}

/* Quan p vua danh tai (r, c) co tao hang thang? Luat tu do: >= WIN_LEN quan; luat dung 5:
 * dung WIN_LEN quan (hang dai hon chi ghi nhan vao lastOverline). Ghi lai duong thang. */
static int findWin(Board *b, int r, int c, int p) {
    b->lastOverline = 0;
    for (int d = 0; d < 4; d++) {
        int r0 = r, c0 = c;
        while (boardInside(b, r0 - DR[d], c0 - DC[d]) && b->cell[r0 - DR[d]][c0 - DC[d]] == p) {
            r0 -= DR[d];
            c0 -= DC[d];
        }
        int n = 0;
        for (int rr = r0, cc = c0; boardInside(b, rr, cc) && b->cell[rr][cc] == p; rr += DR[d], cc += DC[d]) {
            b->winR[n] = (short)rr;
            b->winC[n] = (short)cc;
            n++;
        }
        if (b->exactFive && n > WIN_LEN) { b->lastOverline = 1; continue; }
        if (n >= WIN_LEN) { b->winCount = n; return 1; }
    }
    b->winCount = 0;
    return 0;
}

int boardPlay(Board *b, int r, int c) {
    if (!boardInside(b, r, c) || b->cell[r][c] != 0 || b->winCount > 0) return BOARD_ILLEGAL;
    int p = b->turn;
    b->cell[r][c] = (signed char)p;
    b->histR[b->moves] = (short)r;
    b->histC[b->moves] = (short)c;
    b->moves++;
    if (findWin(b, r, c, p)) return p == 1 ? RES_X_WIN : RES_O_WIN;
    if (b->moves == b->rows * b->cols) return RES_DRAW;
    b->turn = -p;
    return RES_NONE;
}

int boardUndo(Board *b, int *r, int *c) {
    if (b->moves == 0) return 0;
    b->moves--;
    int rr = b->histR[b->moves], cc = b->histC[b->moves];
    b->turn = b->cell[rr][cc];                 /* den luot lai ben vua bi xoa nuoc */
    b->cell[rr][cc] = 0;
    b->winCount = 0;
    if (r) *r = rr;
    if (c) *c = cc;
    return 1;
}

int boardLastMove(const Board *b, int *r, int *c) {
    if (b->moves == 0) return 0;
    *r = b->histR[b->moves - 1];
    *c = b->histC[b->moves - 1];
    return 1;
}
