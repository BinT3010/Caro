#pragma once
/* ===================== GUI_LOBBY: sanh cho do hoa (chu de fantasy) =====================
 * Cua so Win32 + GDI rieng: phong canh dem fantasy (trang, nui, lau dai, suong, tan lua),
 * logo CARO vang kim co thanh kiem dam xuyen va rong do nam tren chu "RO", the menu
 * (Van moi, Cot truyen, Tai van, Lich su dau, Cai dat, Thoat). Thiet ke o 1280 x 720 (16:9) va tu co gian + can giua theo kich thuoc
 * cua so (phong to / keo gian van nam giua). Canh nen + logo + rong ve o do phan giai gap
 * doi roi thu nho (net, khong rang cua) va chi ve lai khi doi kich thuoc cua so.
 *
 * Trong luc sanh cho hien, cua so console duoc an; chon 1 muc thi an sanh cho, hien
 * console de vao man hinh tuong ung (Van moi, Tai van...), xong lai goi guiLobbyRun.
 */

/* Hien sanh cho voi n muc (muc cuoi la "Thoat"). Tra ve chi so muc duoc chon;
 * Esc hoac dong cua so = muc cuoi (Thoat). */
int  guiLobbyRun(const char *const items[], int n);
void guiLobbyShutdown(void);    /* huy cua so (goi khi thoat chuong trinh) */
