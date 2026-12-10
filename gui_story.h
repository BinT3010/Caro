#pragma once
/* ===================== GUI_STORY: cua so do hoa cho che do cot truyen =====================
 * Win32 + GDI (co san trong Windows, khong can thu vien ngoai). Mo 1 cua so rieng gom
 * 3 man hinh: chon chuong -> loi thoai (kieu visual novel) -> thi dau (ban co theo tung phan:
 * giay vo 30x20, ban go, ban thi dau, ban chung ket). Dong cua so thi quay ve menu console.
 * Luat choi: board.c, may: ai.c (aiChooseMoveGrid), noi dung: story.c, chan dung: avatar.c.
 */

#include <windows.h>
/* Chay cot truyen tren cua so host (cua so sanh cho): tam thay ham xu ly thong diep cua no, xong tra lai.
 * Man dau tien la dat ten nhan vat chinh (Enter: dong y, Esc / bo trong: giu ten cu). */
void guiStoryRun(HWND host);     /* chay cho den khi nguoi choi dong cua so / bam Esc o man chon chuong */
/* Cac man cua sanh cho ve tren cua so host (cung kieu do hoa voi cot truyen):
 *  GUI_GAME_NEW      : chon che do (nguoi vs nguoi / nguoi vs may -> 3 muc do kho) -> dat ten -> thoi gian -> san dau -> thi dau
 *                      (luu van L, dau may duoc di lai U, het tran: dau lai giu ti so hoac ve sanh cho)
 *  GUI_GAME_LOAD     : danh sach file .caro + xem truoc ban co -> danh tiep
 *  GUI_GAME_HISTORY  : thong ke + bang lich su dau (cuon, xoa)
 *  GUI_GAME_SETTINGS : am thanh, am luong, ten mac dinh, ngon ngu, toan man hinh */
enum { GUI_GAME_NEW, GUI_GAME_LOAD, GUI_GAME_HISTORY, GUI_GAME_SETTINGS };
void guiGameRun(HWND host, int entry);
