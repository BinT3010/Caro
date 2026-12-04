#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS /* Visual Studio: bo canh bao fopen/sscanf */
#endif
#include <windows.h>
#include <stdlib.h>
#include <time.h>
#include "view.h"
#include "model.h"
#include "storage.h"
#include "sound.h"
#include "control.h"
#include "lang.h"
#include <stdio.h>
#include <string.h>

/* Windows 11 hay mo chuong trinh console trong Windows Terminal: o do game khong doi duoc
 * font / kich thuoc cua so de toan man hinh. Khi do mo lai chinh minh bang conhost.exe (console
 * co dien) roi thoat. Tra ve 1 neu da mo lai. */
static int relaunchInConhost(void) {
    char cls[64] = "";
    HWND w = GetConsoleWindow();
    if (!w || getenv("CARO_IN_CONHOST")) return 0;
    GetClassNameA(w, cls, sizeof cls);
    if (strcmp(cls, "ConsoleWindowClass") == 0) return 0;      /* da la console co dien */
    char win[MAX_PATH], host[2 * MAX_PATH], exe[MAX_PATH], cmd[4 * MAX_PATH];
    if (!GetWindowsDirectoryA(win, MAX_PATH) || !GetModuleFileNameA(NULL, exe, MAX_PATH)) return 0;
    snprintf(host, sizeof host, "%s\\Sysnative\\conhost.exe", win);       /* ban 32-bit: System32 that */
    if (GetFileAttributesA(host) == INVALID_FILE_ATTRIBUTES) snprintf(host, sizeof host, "%s\\System32\\conhost.exe", win);
    if (GetFileAttributesA(host) == INVALID_FILE_ATTRIBUTES) return 0;
    snprintf(cmd, sizeof cmd, "\"%s\" \"%s\"", host, exe);
    SetEnvironmentVariableA("CARO_IN_CONHOST", "1");
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 0;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}

int main(void) {
    if (getenv("CARO_NO_FULLSCREEN")) appFullscreen = 0;   /* vd khi chay test giao dien */
    if (appFullscreen && relaunchInConhost()) return 0;
    {
        typedef BOOL (WINAPI *DpiFn)(void);              /* toa do diem anh that (man hinh phong to %) */
        DpiFn fn = (DpiFn)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware");
        if (fn) fn();
    }
    SetConsoleTitleA("CARO");
    srand((unsigned)time(NULL));               /* AI chon ngau nhien giua cac nuoc ngang diem */
    fixConsole();                              /* co dinh kich thuoc cua so */
    resizeConsole(SCREEN_W, SCREEN_H);
    settingsLoad();                            /* doc am thanh + ten nguoi choi da luu */
    langSet(settings.lang);                    /* ngon ngu da chon (Tieng Viet / English) */
    soundConfigure(settings.soundOn, settings.volume);
    consoleSyncFullscreen();                   /* console toan man hinh (neu bat) */
    resetSession();
    resetData();
    mainMenu();
    out();
    return 0;
}
