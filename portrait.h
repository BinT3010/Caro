#pragma once
/* ===================== PORTRAIT: chan dung nhan vat (pixel art) =====================
 * Du lieu trong portrait.c (tao tu dong boi tools/chars.py). Moi chan dung la
 * PORTRAIT_PX_H dong x PORTRAIT_W diem anh; khi ve, 2 diem anh tren/duoi gop vao
 * 1 o console bang ky tu nua o tren (U+2580) -> chiem PORTRAIT_W o x PORTRAIT_H dong.
 * Khong phu thuoc Windows (test duoc doc lap).
 */

#define PORTRAIT_W 20
#define PORTRAIT_PX_H 24
#define PORTRAIT_H (PORTRAIT_PX_H / 2)
#define VS_W 20                     /* chu "VS" giua 2 chan dung */
#define VS_PX_H 8

const char *const *portraitPixels(int id);   /* id = CH_... (story.h); sai -> NULL */
const char *const *vsPixels(void);
int portraitColor(char c);                    /* chu cai -> mau console 0..15, -1 = trong suot */
int portraitDimColor(int color);              /* mau khi nhan vat dang nghe (khong noi) */
