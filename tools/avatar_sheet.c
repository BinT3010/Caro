/* Xuat bang chan dung cua 18 nhan vat ra file anh BMP de xem truoc (khong mo cua so nao).
 * Bien dich va chay tu thu muc du an:
 *   gcc -std=c99 -O2 -I. tools/avatar_sheet.c avatar.c story.c lang.c model.c utf8.c -o avatar_sheet.exe -lgdi32
 *   avatar_sheet.exe avatars.bmp            (them tham so thu 2 = 1: ve kieu "dang nghe", 2: bong toi)
 */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "avatar.h"
#include "story.h"

int main(int argc, char **argv) {
    const char *out = argc > 1 ? argv[1] : "avatars.bmp";
    int mode = argc > 2 ? atoi(argv[2]) : AV_NORMAL;
    const int cols = 6, cw = 200, chh = 240, gap = 16;
    int rows = (CH_COUNT + cols - 1) / cols;
    int W = cols * (cw + gap) + gap, H = rows * (chh + gap) + gap;
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = H;                    /* tu duoi len (dung dinh dang file BMP) */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    HDC mem = CreateCompatibleDC(NULL);
    HBITMAP bmp = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    SelectObject(mem, bmp);
    RECT all = { 0, 0, W, H };
    HBRUSH bg = CreateSolidBrush(RGB(15, 23, 42));
    FillRect(mem, &all, bg);
    for (int i = 0; i < CH_COUNT; i++) {
        int x = gap + (i % cols) * (cw + gap), y = gap + (i / cols) * (chh + gap);
        avatarDraw(mem, x, y, cw, chh, i, mode, 1.0);
    }
    GdiFlush();
    FILE *f = fopen(out, "wb");
    if (!f) return 1;
    BITMAPFILEHEADER fh;
    memset(&fh, 0, sizeof fh);
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof fh + sizeof bi.bmiHeader;
    fh.bfSize = fh.bfOffBits + (DWORD)(W * H * 4);
    fwrite(&fh, sizeof fh, 1, f);
    fwrite(&bi.bmiHeader, sizeof bi.bmiHeader, 1, f);
    fwrite(bits, (size_t)W * H * 4, 1, f);
    fclose(f);
    avatarFreeCache();
    printf("da ghi %s\n", out);
    return 0;
}
