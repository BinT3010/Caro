#pragma once
/* ===================== PIXEL_DRAGON: rong do kieu pixel art (sanh cho) =====================
 * Tao sprite rong nam tren chu "RO", 2 chan truoc quap lay luoi kiem.
 *   kv     : so diem pixel cho 1 don vi thiet ke (be ngang chu "RO" ~ 240 don vi)
 *   bladeY : tam luoi kiem tinh theo don vi thiet ke (mep tren chu = 182)
 * Tra ve mang W x H diem 0xAARRGGBB (alpha 0 = trong suot, 0xFF = hien) - goi free() khi xong;
 * (*ox, *oy) = vi tri goc toa do thiet ke (0, 0) trong sprite. NULL neu loi. */
unsigned *pixelDragonRender(double kv, int bladeY, int *w, int *h, int *ox, int *oy);
