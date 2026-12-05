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
/* Nguoi dau nguoi tren cua so host: dat ten nguoi 1, nguoi 2 -> chon thoi gian (5 / 10 / 15 phut) -> chon san dau
 * (ban co cua 1 trong 4 phan cot truyen) -> thi dau; het tran: dau lai (giu ti so) hoac ve sanh cho. */
void guiPvpRun(HWND host);
