#pragma once
/* ===================== AVATAR: chan dung nhan vat (ve minh hoa bang GDI) =====================
 * Moi nhan vat duoc ve tu cac hinh co ban (duong cong Bezier, elip...) trong he toa do
 * AV_UW x AV_UH don vi, ve o do phan giai gap AV_SS lan roi thu nho (khu rang cua),
 * ket qua duoc luu dem theo (nhan vat, kieu, kich thuoc) nen chi ve lai khi can.
 * Dung cho cua so cot truyen (gui_story.c). id nhan vat: CH_... (story.h).
 */
#include <windows.h>

#define AV_UW 200               /* he toa do thiet ke */
#define AV_UH 240

enum { AV_NORMAL, AV_DIM, AV_SHADOW, AV_SAD };   /* binh thuong / dang nghe / chua mo khoa (bong) / mau thuong nhung mat buon, rom le */

/* Ve chan dung nhan vat `who` vao hinh chu nhat logic (x, y, w, h) cua dc.
 * scale: ti le logic -> diem anh that cua dc (de anh luon net). */
void avatarDraw(HDC dc, int x, int y, int w, int h, int who, int mode, double scale);
/* Ve truc tiep (khong dem, khong khu rang cua) vao dc dang dung he toa do AV_UW x AV_UH. */
void avatarPaint(HDC dc, int who, int mode);
void avatarFreeCache(void);
