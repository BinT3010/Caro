#pragma once
/* ===================== PIXEL_DRAGON: rong do kieu pixel art (sanh cho) =====================
 * Tao sprite rong nam tren chu "RO", 2 chan truoc quap lay luoi kiem.
 *   kv     : so diem pixel cho 1 don vi thiet ke (be ngang chu "RO" ~ 240 don vi)
 *   bladeY : tam luoi kiem tinh theo don vi thiet ke (mep tren chu = 182)
 * Tra ve mang W x H diem 0xAARRGGBB (alpha 0 = trong suot, 0xFF = hien) - goi free() khi xong;
 * (*ox, *oy) = vi tri goc toa do thiet ke (0, 0) trong sprite. NULL neu loi. */
unsigned *pixelDragonRender(double kv, int bladeY, int *w, int *h, int *ox, int *oy);

/* Tu the cua rong (0..1): rise = ngoi day (0 nam guc dau len chu), eye = mo mat, jaw = ha ham,
 * fire = do dai hoi lua, wing = dang canh (0 = cup). */
typedef struct { double rise, eye, jaw, fire, wing, flick; } DragonPose;   /* flick: pha chap chon cua lua */
/* Chu ky 4 giay: ngu -> mo mat -> ngoi day -> phun lua -> nam ngu lai. t tinh bang giay (lap lai). */
#define DRAGON_CYCLE 4.0
void dragonPoseAt(double t, DragonPose *p);
/* Nhu pixelDragonRender nhung ve theo tu the p (kich thuoc / goc sprite giong het moi tu the). */
unsigned *pixelDragonRenderPose(double kv, int bladeY, const DragonPose *p, int *w, int *h, int *ox, int *oy);
/* Chi ve 1 lop: DRAGON_ALL ca con, DRAGON_BODY than + canh + chan + duoi, DRAGON_HEAD co + dau (+ lua).
 * Sanh cho ve than truoc, ve lai chu R, roi ve dau len tren -> luc ngu dau nam han len chu "RO". */
enum { DRAGON_ALL, DRAGON_BODY, DRAGON_HEAD };
unsigned *pixelDragonRenderLayer(double kv, int bladeY, const DragonPose *p, int layer, int *w, int *h, int *ox, int *oy);
