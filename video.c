#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <windows.h>
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <ctype.h>
#include "video.h"
#include "lang.h"

/* ---------------- tien ich chuoi & byte ---------------- */

static int utf8ToWide(const char *src, WCHAR *dst, int cap) {
    if (!src || !src[0]) { if (cap > 0) dst[0] = 0; return 0; }
    int n = MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, cap);
    if (n <= 0 && cap > 0) dst[0] = 0;
    return n > 0;
}

static int wideToUtf8(const WCHAR *src, char *dst, int cap) {
    if (!src || !src[0]) { if (cap > 0) dst[0] = 0; return 0; }
    int n = WideCharToMultiByte(CP_UTF8, 0, src, -1, dst, cap, NULL, NULL);
    if (n <= 0 && cap > 0) dst[0] = 0;
    return n > 0;
}

static int endsWithNoCase(const char *s, const char *ext) {
    size_t sl = strlen(s), el = strlen(ext);
    if (sl < el) return 0;
    for (size_t i = 0; i < el; i++)
        if (tolower((unsigned char)s[sl - el + i]) != tolower((unsigned char)ext[i])) return 0;
    return 1;
}

static void putU16(unsigned char *p, unsigned v) {
    p[0] = (unsigned char)(v & 0xFF);
    p[1] = (unsigned char)((v >> 8) & 0xFF);
}

static void putU32(unsigned char *p, unsigned v) {
    p[0] = (unsigned char)(v & 0xFF);
    p[1] = (unsigned char)((v >> 8) & 0xFF);
    p[2] = (unsigned char)((v >> 16) & 0xFF);
    p[3] = (unsigned char)((v >> 24) & 0xFF);
}

static int writeAllHandle(HANDLE h, const void *buf, size_t len) {
    const unsigned char *p = (const unsigned char *)buf;
    while (len > 0) {
        DWORD chunk = len > (1024u * 1024u) ? (1024u * 1024u) : (DWORD)len;
        DWORD wrote = 0;
        if (!WriteFile(h, p, chunk, &wrote, NULL) || wrote == 0) return 0;
        p += wrote;
        len -= wrote;
    }
    return 1;
}

static int writeU32(HANDLE h, unsigned v) {
    unsigned char b[4];
    putU32(b, v);
    return writeAllHandle(h, b, 4);
}

static int writeU16(HANDLE h, unsigned v) {
    unsigned char b[2];
    putU16(b, v);
    return writeAllHandle(h, b, 2);
}

static int writeFourCC(HANDLE h, const char cc[4]) {
    return writeAllHandle(h, cc, 4);
}

static DWORD fileTell(HANDLE h) {
    return SetFilePointer(h, 0, NULL, FILE_CURRENT);
}

static int fileSeek(HANDLE h, DWORD pos) {
    return SetFilePointer(h, (LONG)pos, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER;
}

/* ---------------- tim ffmpeg.exe ---------------- */

static int findFfmpegPath(WCHAR *out, DWORD cap) {
    /* 1. Tim canh file .exe cua game */
    WCHAR exeDir[MAX_PATH];
    if (GetModuleFileNameW(NULL, exeDir, MAX_PATH) > 0) {
        WCHAR *slash = wcsrchr(exeDir, L'\\');
        if (slash) {
            slash[1] = 0;
            WCHAR cand[MAX_PATH + 32];
            _snwprintf(cand, sizeof cand / sizeof cand[0], L"%sffmpeg.exe", exeDir);
            cand[sizeof cand / sizeof cand[0] - 1] = 0;
            DWORD attr = GetFileAttributesW(cand);
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                wcsncpy(out, cand, cap - 1);
                out[cap - 1] = 0;
                return 1;
            }
        }
    }
    /* 2. Tim trong PATH he thong */
    DWORD n = SearchPathW(NULL, L"ffmpeg.exe", NULL, cap, out, NULL);
    return n > 0 && n < cap;
}

int videoHasFfmpeg(void) {
    static int checked = -1;
    if (checked < 0) {
        WCHAR path[MAX_PATH];
        checked = findFfmpegPath(path, MAX_PATH) ? 1 : 0;
    }
    return checked;
}

/* ---------------- hop thoai Luu file & mo file / thu muc ---------------- */

static int dirExistsW(const WCHAR *p) {
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static void defaultDownloadsDir(WCHAR *dst, size_t cap) {
    dst[0] = 0;
    WCHAR profile[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        _snwprintf(dst, cap, L"%s\\Downloads", profile);
        dst[cap - 1] = 0;
        if (dirExistsW(dst)) return;
        _snwprintf(dst, cap, L"%s\\Videos", profile);
        dst[cap - 1] = 0;
        if (dirExistsW(dst)) return;
    }
    GetCurrentDirectoryW((DWORD)cap, dst);
}

int videoChooseSavePath(void *hwndOwner, const char *defaultBase, char *outPathUtf8, size_t cap) {
    typedef BOOL (WINAPI *SaveDlgFn)(LPOPENFILENAMEW);
    HMODULE mod = LoadLibraryW(L"comdlg32.dll");
    if (!mod) return 0;
    SaveDlgFn fn = (SaveDlgFn)(void *)GetProcAddress(mod, "GetSaveFileNameW");
    if (!fn) { FreeLibrary(mod); return 0; }

    int hasMp4 = videoHasFfmpeg();
    WCHAR fileBuf[MAX_PATH];
    WCHAR initDir[MAX_PATH];
    WCHAR baseW[MAX_PATH];
    defaultDownloadsDir(initDir, MAX_PATH);
    utf8ToWide(defaultBase && defaultBase[0] ? defaultBase : "caro-match", baseW, MAX_PATH);
    _snwprintf(fileBuf, MAX_PATH, L"%s.%s", baseW, hasMp4 ? L"mp4" : L"avi");
    fileBuf[MAX_PATH - 1] = 0;

    static const WCHAR FILTER_MP4[] = L"MP4 Video (*.mp4)\0*.mp4\0AVI Video (*.avi)\0*.avi\0";
    static const WCHAR FILTER_AVI[] = L"AVI Video (*.avi)\0*.avi\0";
    WCHAR titleW[128];
    utf8ToWide(tr(S_LOAD_BTN_VIDEO), titleW, 128);

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = (HWND)hwndOwner;
    ofn.lpstrFilter = hasMp4 ? FILTER_MP4 : FILTER_AVI;
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrInitialDir = initDir[0] ? initDir : NULL;
    ofn.lpstrTitle = titleW;
    ofn.lpstrDefExt = hasMp4 ? L"mp4" : L"avi";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;

    BOOL ok = fn(&ofn);
    FreeLibrary(mod);
    if (!ok) return 0;
    return wideToUtf8(fileBuf, outPathUtf8, (int)cap);
}

static void shellOpenW(const WCHAR *op, const WCHAR *file, const WCHAR *params) {
    typedef HINSTANCE (WINAPI *ShellExFn)(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, INT);
    HMODULE mod = LoadLibraryW(L"shell32.dll");
    if (!mod) return;
    ShellExFn fn = (ShellExFn)(void *)GetProcAddress(mod, "ShellExecuteW");
    if (fn) fn(NULL, op, file, params, NULL, SW_SHOWNORMAL);
    FreeLibrary(mod);
}

void videoOpenFile(const char *pathUtf8) {
    WCHAR w[MAX_PATH];
    if (!utf8ToWide(pathUtf8, w, MAX_PATH)) return;
    shellOpenW(L"open", w, NULL);
}

void videoRevealInFolder(const char *pathUtf8) {
    WCHAR w[MAX_PATH], params[MAX_PATH + 32];
    if (!utf8ToWide(pathUtf8, w, MAX_PATH)) return;
    _snwprintf(params, sizeof params / sizeof params[0], L"/select,\"%s\"", w);
    params[sizeof params / sizeof params[0] - 1] = 0;
    shellOpenW(L"open", L"explorer.exe", params);
}

/* ---------------- ghep am thanh PCM cho toan bo video ---------------- */

static short *buildAudioTrack(int totalFrames, const VideoSoundEvent *events, int eventCount, int volume, size_t *outSamples) {
    size_t total = (size_t)totalFrames * (size_t)VIDEO_SAMPLES_PER_FRAME;
    *outSamples = total;
    if (total == 0) return NULL;
    short *pcm = (short *)calloc(total, sizeof(short));
    if (!pcm) return NULL;
    if (volume <= 0 || !events || eventCount <= 0) return pcm;

    unsigned char *wavCache[SND_COUNT];
    int wavLen[SND_COUNT];
    memset(wavCache, 0, sizeof wavCache);
    memset(wavLen, 0, sizeof wavLen);

    for (int i = 0; i < eventCount; i++) {
        int id = (int)events[i].snd;
        if (id < 0 || id >= SND_COUNT || events[i].frame < 0 || events[i].frame >= totalFrames) continue;
        if (!wavCache[id]) {
            wavCache[id] = (unsigned char *)malloc(SOUND_WAV_MAX);
            if (wavCache[id]) wavLen[id] = soundRender((SoundId)id, volume, wavCache[id], SOUND_WAV_MAX);
        }
        if (!wavCache[id] || wavLen[id] <= 44) continue;
        int nSamp = (wavLen[id] - 44) / 2;
        size_t pos = (size_t)events[i].frame * (size_t)VIDEO_SAMPLES_PER_FRAME;
        const unsigned char *src = wavCache[id] + 44;
        for (int k = 0; k < nSamp && pos + (size_t)k < total; k++) {
            short s = (short)((unsigned)src[2 * k] | ((unsigned)src[2 * k + 1] << 8));
            int mixed = (int)pcm[pos + (size_t)k] + (int)s;
            if (mixed > 32767) mixed = 32767;
            else if (mixed < -32768) mixed = -32768;
            pcm[pos + (size_t)k] = (short)mixed;
        }
    }
    for (int id = 0; id < SND_COUNT; id++) free(wavCache[id]);
    return pcm;
}

static int writeWavFileW(const WCHAR *path, const short *pcm, size_t nSamples) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    unsigned dataBytes = (unsigned)(nSamples * 2);
    unsigned char hdr[44];
    memcpy(hdr, "RIFF", 4);
    putU32(hdr + 4, 36u + dataBytes);
    memcpy(hdr + 8, "WAVEfmt ", 8);
    putU32(hdr + 16, 16u);
    putU16(hdr + 20, 1u);                        /* PCM */
    putU16(hdr + 22, 1u);                        /* mono */
    putU32(hdr + 24, VIDEO_SAMPLE_RATE);
    putU32(hdr + 28, VIDEO_SAMPLE_RATE * 2u);
    putU16(hdr + 32, 2u);
    putU16(hdr + 34, 16u);
    memcpy(hdr + 36, "data", 4);
    putU32(hdr + 40, dataBytes);
    int ok = writeAllHandle(h, hdr, 44);
    if (ok && nSamples > 0) ok = writeAllHandle(h, pcm, nSamples * 2);
    CloseHandle(h);
    return ok;
}

/* ---------------- bo ghi video (MP4 via ffmpeg / AVI thuan C) ---------------- */

typedef struct {
    char id[4];
    unsigned flags;
    unsigned offset;
    unsigned length;
} AviIdx;

struct VideoWriter {
    int useFfmpeg;
    int width, height;
    int totalFrames, writtenFrames;
    WCHAR outPath[MAX_PATH];
    /* ffmpeg */
    WCHAR tempWav[MAX_PATH];
    HANDLE hPipeWrite;
    HANDLE hProc;
    /* avi thuan C */
    HANDLE avi;
    int aviErr;
    short *pcm;
    size_t pcmSamples;
    unsigned char *bgrBuf;
    size_t bgrBytes;
    DWORD posRiffSize;
    DWORD posTotalFrames;
    DWORD posVidLength;
    DWORD posAudLength;
    DWORD posMoviSize;
    DWORD posMoviStart;
    AviIdx *idx;
    int idxCount, idxCap;
};

static int aviPushIdx(VideoWriter *vw, const char id[4], unsigned flags, unsigned offset, unsigned length) {
    if (vw->idxCount >= vw->idxCap) {
        int ncap = vw->idxCap ? vw->idxCap * 2 : 512;
        AviIdx *p = (AviIdx *)realloc(vw->idx, (size_t)ncap * sizeof(AviIdx));
        if (!p) return 0;
        vw->idx = p;
        vw->idxCap = ncap;
    }
    AviIdx *e = &vw->idx[vw->idxCount++];
    memcpy(e->id, id, 4);
    e->flags = flags;
    e->offset = offset;
    e->length = length;
    return 1;
}

static int startFfmpeg(VideoWriter *vw, const short *pcm, size_t nSamples) {
    WCHAR ff[MAX_PATH], tmpDir[MAX_PATH];
    if (!findFfmpegPath(ff, MAX_PATH)) return 0;
    if (!GetTempPathW(MAX_PATH, tmpDir) || !GetTempFileNameW(tmpDir, L"crv", 0, vw->tempWav)) return 0;
    if (!writeWavFileW(vw->tempWav, pcm, nSamples)) {
        DeleteFileW(vw->tempWav);
        vw->tempWav[0] = 0;
        return 0;
    }

    SECURITY_ATTRIBUTES sa;
    memset(&sa, 0, sizeof sa);
    sa.nLength = sizeof sa;
    sa.bInheritHandle = TRUE;

    HANDLE hRd = NULL, hWr = NULL;
    if (!CreatePipe(&hRd, &hWr, &sa, 1024 * 1024)) return 0;
    SetHandleInformation(hWr, HANDLE_FLAG_INHERIT, 0);

    HANDLE hNul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);

    WCHAR cmd[4 * MAX_PATH];
    _snwprintf(cmd, sizeof cmd / sizeof cmd[0],
        L"\"%s\" -y -hide_banner -loglevel error "
        L"-f rawvideo -pix_fmt bgra -s %dx%d -r %d -i pipe:0 "
        L"-i \"%s\" "
        L"-vf fps=30 -c:v libx264 -preset veryfast -crf 22 -pix_fmt yuv420p "
        L"-c:a aac -b:a 128k -shortest -movflags +faststart \"%s\"",
        ff, vw->width, vw->height, VIDEO_FPS, vw->tempWav, vw->outPath);
    cmd[sizeof cmd / sizeof cmd[0] - 1] = 0;

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si);
    memset(&pi, 0, sizeof pi);
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = hRd;
    si.hStdOutput = hNul != INVALID_HANDLE_VALUE ? hNul : GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = hNul != INVALID_HANDLE_VALUE ? hNul : GetStdHandle(STD_ERROR_HANDLE);

    BOOL ok = CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    CloseHandle(hRd);
    if (hNul != INVALID_HANDLE_VALUE) CloseHandle(hNul);
    if (!ok) {
        CloseHandle(hWr);
        DeleteFileW(vw->tempWav);
        vw->tempWav[0] = 0;
        return 0;
    }
    CloseHandle(pi.hThread);
    vw->hProc = pi.hProcess;
    vw->hPipeWrite = hWr;
    return 1;
}

static int startAvi(VideoWriter *vw) {
    int stride = (vw->width * 3 + 3) & ~3;
    vw->bgrBytes = (size_t)stride * (size_t)vw->height;
    vw->bgrBuf = (unsigned char *)malloc(vw->bgrBytes);
    if (!vw->bgrBuf) return 0;

    HANDLE f = CreateFileW(vw->outPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    vw->avi = f;

    unsigned vidBufSz = (unsigned)vw->bgrBytes;
    unsigned audBufSz = (unsigned)(VIDEO_SAMPLES_PER_FRAME * 2);
    int ok = 1;

    /* RIFF AVI */
    ok = ok && writeFourCC(f, "RIFF");
    vw->posRiffSize = fileTell(f);
    ok = ok && writeU32(f, 0);
    ok = ok && writeFourCC(f, "AVI ");

    /* LIST hdrl */
    ok = ok && writeFourCC(f, "LIST");
    DWORD posHdrlSize = fileTell(f);
    ok = ok && writeU32(f, 0);
    DWORD posHdrlStart = fileTell(f);
    ok = ok && writeFourCC(f, "hdrl");

    /* avih (56 byte) */
    ok = ok && writeFourCC(f, "avih");
    ok = ok && writeU32(f, 56);
    ok = ok && writeU32(f, 1000000u / VIDEO_FPS);            /* dwMicroSecPerFrame */
    ok = ok && writeU32(f, vidBufSz * VIDEO_FPS + VIDEO_SAMPLE_RATE * 2u);
    ok = ok && writeU32(f, 0);                               /* dwPaddingGranularity */
    ok = ok && writeU32(f, 0x10u | 0x100u);                  /* AVIF_HASINDEX | AVIF_ISINTERLEAVED */
    vw->posTotalFrames = fileTell(f);
    ok = ok && writeU32(f, (unsigned)vw->totalFrames);
    ok = ok && writeU32(f, 0);                               /* dwInitialFrames */
    ok = ok && writeU32(f, 2);                               /* dwStreams (video + audio) */
    ok = ok && writeU32(f, vidBufSz);
    ok = ok && writeU32(f, (unsigned)vw->width);
    ok = ok && writeU32(f, (unsigned)vw->height);
    ok = ok && writeU32(f, 0) && writeU32(f, 0) && writeU32(f, 0) && writeU32(f, 0);

    /* LIST strl (video) */
    ok = ok && writeFourCC(f, "LIST");
    DWORD posStrlVSize = fileTell(f);
    ok = ok && writeU32(f, 0);
    DWORD posStrlVStart = fileTell(f);
    ok = ok && writeFourCC(f, "strl");

    ok = ok && writeFourCC(f, "strh") && writeU32(f, 56);
    ok = ok && writeFourCC(f, "vids") && writeFourCC(f, "DIB ");
    ok = ok && writeU32(f, 0) && writeU16(f, 0) && writeU16(f, 0) && writeU32(f, 0);
    ok = ok && writeU32(f, 1) && writeU32(f, VIDEO_FPS) && writeU32(f, 0);
    vw->posVidLength = fileTell(f);
    ok = ok && writeU32(f, (unsigned)vw->totalFrames);
    ok = ok && writeU32(f, vidBufSz) && writeU32(f, 0xFFFFFFFFu) && writeU32(f, 0);
    ok = ok && writeU16(f, 0) && writeU16(f, 0) && writeU16(f, (unsigned)vw->width) && writeU16(f, (unsigned)vw->height);

    ok = ok && writeFourCC(f, "strf") && writeU32(f, 40) && writeU32(f, 40);
    ok = ok && writeU32(f, (unsigned)vw->width) && writeU32(f, (unsigned)vw->height);
    ok = ok && writeU16(f, 1) && writeU16(f, 24) && writeU32(f, 0) && writeU32(f, vidBufSz);
    ok = ok && writeU32(f, 0) && writeU32(f, 0) && writeU32(f, 0) && writeU32(f, 0);

    DWORD endStrlV = fileTell(f);
    ok = ok && fileSeek(f, posStrlVSize) && writeU32(f, endStrlV - posStrlVStart) && fileSeek(f, endStrlV);

    /* LIST strl (audio PCM 22050Hz 16-bit mono) */
    ok = ok && writeFourCC(f, "LIST");
    DWORD posStrlASize = fileTell(f);
    ok = ok && writeU32(f, 0);
    DWORD posStrlAStart = fileTell(f);
    ok = ok && writeFourCC(f, "strl");

    ok = ok && writeFourCC(f, "strh") && writeU32(f, 56);
    ok = ok && writeFourCC(f, "auds") && writeU32(f, 0);
    ok = ok && writeU32(f, 0) && writeU16(f, 0) && writeU16(f, 0) && writeU32(f, 0);
    ok = ok && writeU32(f, 1) && writeU32(f, VIDEO_SAMPLE_RATE) && writeU32(f, 0);
    vw->posAudLength = fileTell(f);
    ok = ok && writeU32(f, (unsigned)vw->pcmSamples);
    ok = ok && writeU32(f, audBufSz) && writeU32(f, 0xFFFFFFFFu) && writeU32(f, 2);
    ok = ok && writeU16(f, 0) && writeU16(f, 0) && writeU16(f, 0) && writeU16(f, 0);

    ok = ok && writeFourCC(f, "strf") && writeU32(f, 18);
    ok = ok && writeU16(f, 1) && writeU16(f, 1) && writeU32(f, VIDEO_SAMPLE_RATE) && writeU32(f, VIDEO_SAMPLE_RATE * 2u);
    ok = ok && writeU16(f, 2) && writeU16(f, 16) && writeU16(f, 0);

    DWORD endStrlA = fileTell(f);
    ok = ok && fileSeek(f, posStrlASize) && writeU32(f, endStrlA - posStrlAStart) && fileSeek(f, endStrlA);

    DWORD endHdrl = fileTell(f);
    ok = ok && fileSeek(f, posHdrlSize) && writeU32(f, endHdrl - posHdrlStart) && fileSeek(f, endHdrl);

    /* LIST movi */
    ok = ok && writeFourCC(f, "LIST");
    vw->posMoviSize = fileTell(f);
    ok = ok && writeU32(f, 0);
    vw->posMoviStart = fileTell(f);
    ok = ok && writeFourCC(f, "movi");

    if (!ok) vw->aviErr = 1;
    return ok;
}

VideoWriter *videoBegin(const char *pathUtf8, int width, int height, int totalFrames,
                        const VideoSoundEvent *events, int eventCount, int volume) {
    if (!pathUtf8 || !pathUtf8[0] || width <= 0 || height <= 0 || totalFrames <= 0) return NULL;
    VideoWriter *vw = (VideoWriter *)calloc(1, sizeof(VideoWriter));
    if (!vw) return NULL;
    vw->avi = INVALID_HANDLE_VALUE;
    vw->width = width;
    vw->height = height;
    vw->totalFrames = totalFrames;
    if (!utf8ToWide(pathUtf8, vw->outPath, MAX_PATH)) { free(vw); return NULL; }

    size_t nSamp = 0;
    short *pcm = buildAudioTrack(totalFrames, events, eventCount, volume, &nSamp);
    if (!pcm) { free(vw); return NULL; }

    /* Chon MP4 (ffmpeg) neu file khong phai .avi va may co ffmpeg */
    int wantAvi = endsWithNoCase(pathUtf8, ".avi");
    if (!wantAvi && videoHasFfmpeg()) {
        vw->useFfmpeg = 1;
        int ok = startFfmpeg(vw, pcm, nSamp);
        free(pcm);
        if (ok) return vw;
        free(vw);
        return NULL;
    }

    vw->useFfmpeg = 0;
    vw->pcm = pcm;
    vw->pcmSamples = nSamp;
    if (!startAvi(vw)) {
        if (vw->avi != INVALID_HANDLE_VALUE) { CloseHandle(vw->avi); DeleteFileW(vw->outPath); }
        free(vw->bgrBuf);
        free(vw->pcm);
        free(vw);
        return NULL;
    }
    return vw;
}

static void bgraTopDownToBgrBottomUp(const unsigned char *bgra, unsigned char *bgr, int w, int h) {
    int stride = (w * 3 + 3) & ~3;
    for (int y = 0; y < h; y++) {
        const unsigned char *s = bgra + (size_t)(h - 1 - y) * (size_t)w * 4;
        unsigned char *d = bgr + (size_t)y * (size_t)stride;
        for (int x = 0; x < w; x++, s += 4, d += 3) {
            d[0] = s[0];
            d[1] = s[1];
            d[2] = s[2];
        }
        for (int p = w * 3; p < stride; p++) bgr[(size_t)y * (size_t)stride + (size_t)p] = 0;
    }
}

int videoWriteFrame(VideoWriter *vw, const unsigned char *bgra, int repeat) {
    if (!vw || !bgra || repeat <= 0) return 0;
    if (vw->useFfmpeg) {
        size_t bytes = (size_t)vw->width * (size_t)vw->height * 4;
        for (int k = 0; k < repeat; k++) {
            if (!writeAllHandle(vw->hPipeWrite, bgra, bytes)) return 0;
            vw->writtenFrames++;
        }
        return 1;
    }
    /* AVI: khung dau ghi du BGR24, cac khung lap lai ghi chunk 0 byte (giu nguyen khung truoc) */
    bgraTopDownToBgrBottomUp(bgra, vw->bgrBuf, vw->width, vw->height);
    for (int k = 0; k < repeat; k++) {
        DWORD chunkPos = fileTell(vw->avi);
        unsigned off = (unsigned)(chunkPos - vw->posMoviStart);
        unsigned vlen = (k == 0) ? (unsigned)vw->bgrBytes : 0u;
        if (!writeFourCC(vw->avi, "00db") || !writeU32(vw->avi, vlen)
            || (vlen > 0 && !writeAllHandle(vw->avi, vw->bgrBuf, vlen))
            || !aviPushIdx(vw, "00db", k == 0 ? 0x10u : 0u, off, vlen)) {
            vw->aviErr = 1;
            return 0;
        }

        /* Ghep audio tuong ung voi khung hinh nay */
        size_t sPos = (size_t)vw->writtenFrames * (size_t)VIDEO_SAMPLES_PER_FRAME;
        size_t sCnt = 0;
        if (sPos < vw->pcmSamples) {
            sCnt = vw->pcmSamples - sPos;
            if (sCnt > VIDEO_SAMPLES_PER_FRAME) sCnt = VIDEO_SAMPLES_PER_FRAME;
        }
        if (sCnt > 0) {
            DWORD aPos = fileTell(vw->avi);
            unsigned aOff = (unsigned)(aPos - vw->posMoviStart);
            unsigned aLen = (unsigned)(sCnt * 2);
            if (!writeFourCC(vw->avi, "01wb") || !writeU32(vw->avi, aLen)
                || !writeAllHandle(vw->avi, vw->pcm + sPos, aLen)
                || !aviPushIdx(vw, "01wb", 0x10u, aOff, aLen)) {
                vw->aviErr = 1;
                return 0;
            }
        }
        vw->writtenFrames++;
    }
    return 1;
}

int videoFinish(VideoWriter *vw, int ok) {
    if (!vw) return 0;
    int res = 0;
    if (vw->useFfmpeg) {
        if (vw->hPipeWrite) { CloseHandle(vw->hPipeWrite); vw->hPipeWrite = NULL; }
        if (vw->hProc) {
            if (!ok) {
                if (WaitForSingleObject(vw->hProc, 1500) == WAIT_TIMEOUT) TerminateProcess(vw->hProc, 1);
            } else {
                WaitForSingleObject(vw->hProc, 60000);
            }
            DWORD ec = 1;
            if (ok && GetExitCodeProcess(vw->hProc, &ec) && ec == 0) res = 1;
            CloseHandle(vw->hProc);
            vw->hProc = NULL;
        }
        if (vw->tempWav[0]) DeleteFileW(vw->tempWav);
        if (!res) DeleteFileW(vw->outPath);
        free(vw);
        return res;
    }

    if (vw->avi != INVALID_HANDLE_VALUE) {
        if (ok && !vw->aviErr) {
            DWORD moviEnd = fileTell(vw->avi);
            int wOk = writeFourCC(vw->avi, "idx1") && writeU32(vw->avi, (unsigned)(vw->idxCount * 16));
            for (int i = 0; wOk && i < vw->idxCount; i++) {
                wOk = writeFourCC(vw->avi, vw->idx[i].id)
                   && writeU32(vw->avi, vw->idx[i].flags)
                   && writeU32(vw->avi, vw->idx[i].offset)
                   && writeU32(vw->avi, vw->idx[i].length);
            }
            DWORD fileEnd = fileTell(vw->avi);
            size_t aWritten = (size_t)vw->writtenFrames * (size_t)VIDEO_SAMPLES_PER_FRAME;
            if (aWritten > vw->pcmSamples) aWritten = vw->pcmSamples;
            wOk = wOk && fileSeek(vw->avi, vw->posRiffSize) && writeU32(vw->avi, fileEnd - 8u);
            wOk = wOk && fileSeek(vw->avi, vw->posTotalFrames) && writeU32(vw->avi, (unsigned)vw->writtenFrames);
            wOk = wOk && fileSeek(vw->avi, vw->posVidLength) && writeU32(vw->avi, (unsigned)vw->writtenFrames);
            wOk = wOk && fileSeek(vw->avi, vw->posAudLength) && writeU32(vw->avi, (unsigned)aWritten);
            wOk = wOk && fileSeek(vw->avi, vw->posMoviSize) && writeU32(vw->avi, moviEnd - vw->posMoviStart);
            res = wOk;
        }
        CloseHandle(vw->avi);
        vw->avi = INVALID_HANDLE_VALUE;
    }
    if (!res) DeleteFileW(vw->outPath);
    free(vw->bgrBuf);
    free(vw->pcm);
    free(vw->idx);
    free(vw);
    return res;
}
