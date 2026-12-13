#pragma once
/* ===================== VIDEO: xuat video tran danh (MP4 qua ffmpeg / AVI thuan C) =====================
 * - Neu may co ffmpeg.exe (trong PATH hoac cung thu muc .exe): xuat file .mp4 (H.264 + AAC) gon nhe,
 *   do phan giai HD (1200 x 720), kem am thanh dat quan va chien thang dong bo tung khung hinh.
 * - Neu khong co ffmpeg (hoac nguoi dung chon .avi): ghi truc tiep file .avi (DIB 24-bit + PCM WAV)
 *   bang C thuan, khong can thu vien ngoai.
 */
#include <stddef.h>
#include "sound.h"

#define VIDEO_FPS 10
#define VIDEO_SAMPLE_RATE 22050
#define VIDEO_SAMPLES_PER_FRAME (VIDEO_SAMPLE_RATE / VIDEO_FPS)   /* 2205 mau / khung */

typedef struct {
    int frame;          /* chi so khung hinh (0..totalFrames-1) */
    SoundId snd;        /* am thanh phat tai khung nay */
} VideoSoundEvent;

typedef struct VideoWriter VideoWriter;

/* Kiem tra may co san ffmpeg.exe hay khong. */
int  videoHasFfmpeg(void);

/* Hop thoai "Luu thanh..." cua Windows (mac dinh thu muc Downloads, hoi ghi de, giu nguyen CWD).
 * defaultBase: ten goi y khong duoi (vd "tran1"). Tra ve 1 neu chon Luu, 0 neu Huy. */
int  videoChooseSavePath(void *hwndOwner, const char *defaultBase, char *outPathUtf8, size_t cap);

/* Mo file video bang trinh phat mac dinh / mo thu muc chua file video trong Explorer. */
void videoOpenFile(const char *pathUtf8);
void videoRevealInFolder(const char *pathUtf8);

/* Bat dau xuat video kich thuoc width x height toi pathUtf8.
 * events[eventCount]: danh sach am thanh theo khung; volume: 0..100 (0 = tat tieng).
 * Tra ve NULL neu loi. */
VideoWriter *videoBegin(const char *pathUtf8, int width, int height, int totalFrames,
                        const VideoSoundEvent *events, int eventCount, int volume);

/* Ghi 1 khung hinh BGRA 32-bit (top-down, width * height * 4 byte), lap lai `repeat` khung.
 * Tra ve 1 neu OK, 0 neu loi. */
int  videoWriteFrame(VideoWriter *vw, const unsigned char *bgra, int repeat);

/* Hoan tat va dong file video. ok = 1: luu hoan chinh; ok = 0: huy va xoa file dang ghi.
 * Tra ve 1 neu thanh cong (khi ok == 1), 0 neu loi / huy. */
int  videoFinish(VideoWriter *vw, int ok);
