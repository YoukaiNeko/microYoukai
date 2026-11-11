/* ===========================================================================
 * test/demo/demo_util.c - 字体查找与内存 WAV 生成
 * =========================================================================== */
#include "demo_internal.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

const char* demo_find_font_path(void) {
    static const char* candidates[] = {
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/tahoma.ttf",
        "C:/Windows/Fonts/verdana.ttf",
        "C:/Windows/Fonts/simsun.ttc",
        "C:/Windows/Fonts/msyh.ttc",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        NULL
    };
    int i;

    for (i = 0; candidates[i] != NULL; i++) {
        FILE* file = fopen(candidates[i], "rb");

        if (file != NULL) {
            fclose(file);
            return candidates[i];
        }
    }
    return NULL;
}

static void demo_wav_u16(unsigned char* p, unsigned int value) {
    p[0] = (unsigned char)(value & 0xFFu);
    p[1] = (unsigned char)((value >> 8) & 0xFFu);
}

static void demo_wav_u32(unsigned char* p, unsigned int value) {
    p[0] = (unsigned char)(value & 0xFFu);
    p[1] = (unsigned char)((value >> 8) & 0xFFu);
    p[2] = (unsigned char)((value >> 16) & 0xFFu);
    p[3] = (unsigned char)((value >> 24) & 0xFFu);
}

int demo_wav_build(unsigned char* data, int capacity, double seconds,
                          double frequency) {
    const int rate = 44100;
    const int channels = 2;
    const int bytes_per_sample = 2;
    const double two_pi = 6.28318530717958647692;
    int frames;
    int data_size;
    int total;
    int i;
    int pos;

    if (data == NULL || capacity <= 0 || seconds <= 0.0 || frequency <= 0.0) {
        return 0;
    }
    frames = (int)(seconds * (double)rate);
    data_size = frames * channels * bytes_per_sample;
    total = 44 + data_size;
    if (total > capacity) {
        return 0;
    }

    memcpy(data, "RIFF", 4);
    demo_wav_u32(data + 4, (unsigned int)(total - 8));
    memcpy(data + 8, "WAVE", 4);
    memcpy(data + 12, "fmt ", 4);
    demo_wav_u32(data + 16, 16);
    demo_wav_u16(data + 20, 1);                 /* PCM */
    demo_wav_u16(data + 22, (unsigned int)channels);
    demo_wav_u32(data + 24, (unsigned int)rate);
    demo_wav_u32(data + 28, (unsigned int)(rate * channels * bytes_per_sample));
    demo_wav_u16(data + 32, (unsigned int)(channels * bytes_per_sample));
    demo_wav_u16(data + 34, 16);
    memcpy(data + 36, "data", 4);
    demo_wav_u32(data + 40, (unsigned int)data_size);

    pos = 44;
    for (i = 0; i < frames; i++) {
        double t = (double)i / (double)rate;
        double envelope = 1.0;
        double sample;
        unsigned int value;

        if (t < 0.004) {
            envelope = t / 0.004;
        }
        if (t > seconds - 0.030) {
            envelope = (seconds - t) / 0.030;
        }
        if (envelope < 0.0) {
            envelope = 0.0;
        }
        sample = sin(two_pi * frequency * t) * 0.22 * envelope;
        value = (unsigned int)(unsigned short)(short)(sample * 32767.0);

        data[pos++] = (unsigned char)(value & 0xFFu);
        data[pos++] = (unsigned char)((value >> 8) & 0xFFu);
        data[pos++] = (unsigned char)(value & 0xFFu);
        data[pos++] = (unsigned char)((value >> 8) & 0xFFu);
    }
    return total;
}
