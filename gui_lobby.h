#pragma once
/* ===================== GUI_LOBBY: sanh cho do hoa (chu de fantasy) =====================
 * Cua so Win32 + GDI rieng, kieu PIXEL ART nhu game phieu luu ngay xua: ve tren khung 400 x 225
 * diem anh roi phong theo boi so nguyen (khong lam min), luon nam giua cua so khi phong to.
 * Nen canh dem pixel ve bang code, chu CARO pixel vang kim co thanh kiem dam ngang, rong do
 * pixel (pixel_dragon.c) nam tren chu "RO" quap luoi kiem, bang menu pixel (Van moi, Cot truyen, Tai van, Lich su dau, Cai dat,
 * Thoat), chu pixel co vien toi, tan lua bay len.
 *
 * Trong luc sanh cho hien, cua so console duoc an; chon 1 muc thi an sanh cho, hien
 * console de vao man hinh tuong ung (Van moi, Tai van...), xong lai goi guiLobbyRun.
 */

/* Hien sanh cho voi n muc (muc cuoi la "Thoat"). Tra ve chi so muc duoc chon;
 * Esc hoac dong cua so = muc cuoi (Thoat). */
int  guiLobbyRun(const char *const items[], int n);
/* Sau khi chon: cua so sanh cho VAN HIEN. Muc dung man console thi goi guiLobbyHide() (an cua so,
 * hien console); muc "Cot truyen" thi chay guiStoryRun(guiLobbyWindow()) ngay tren cung cua so. */
void guiLobbyHide(void);
/* Hien lai cua so do hoa (an console) de chay man hinh khac tren do, vd guiPvpRun. */
void guiLobbyShow(void);
HWND guiLobbyWindow(void);
/* Doi toan man hinh <-> cua so cho cua so dung chung (ghi vao appFullscreen). */
void guiLobbyToggleFullscreen(void);
void guiLobbyShutdown(void);    /* huy cua so (goi khi thoat chuong trinh) */

/* Dua cua so h vao / ra toan man hinh khong vien (phu ca thanh tac vu). prev giu vi tri cua so cu.
 * Dung chung cho sanh cho va cua so cot truyen. */
#include <windows.h>
void guiSetFullscreen(HWND h, int on, WINDOWPLACEMENT *prev);
