/* ===========================================================================
 * test/demo/demo_util.cpp - 字体查找与内存 WAV 生成
 * =========================================================================== */
#include "demo_internal.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

const char* demoFindFontPath() {
    static const char* candidates[] = {
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/tahoma.ttf",
        "C:/Windows/Fonts/verdana.ttf",
        "C:/Windows/Fonts/simsun.ttc",
        "C:/Windows/Fonts/msyh.ttc",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        nullptr};
    for (int i = 0; candidates[i] != nullptr; ++i) {
        FILE* file = std::fopen(candidates[i], "rb");
        if (file != nullptr) {
            std::fclose(file);
            return candidates[i];
        }
    }
    return nullptr;
}

namespace {

void wavU16(unsigned char* p, unsigned int value) {
    p[0] = static_cast<unsigned char>(value & 0xFFu);
    p[1] = static_cast<unsigned char>((value >> 8) & 0xFFu);
}

void wavU32(unsigned char* p, unsigned int value) {
    p[0] = static_cast<unsigned char>(value & 0xFFu);
    p[1] = static_cast<unsigned char>((value >> 8) & 0xFFu);
    p[2] = static_cast<unsigned char>((value >> 16) & 0xFFu);
    p[3] = static_cast<unsigned char>((value >> 24) & 0xFFu);
}

} /* namespace */

int demoWavBuild(unsigned char* data, int capacity, double seconds,
                 double frequency) {
    const int rate = 44100;
    const int channels = 2;
    const int bytesPerSample = 2;
    const double twoPi = 6.28318530717958647692;

    if (data == nullptr || capacity <= 0 || seconds <= 0.0 ||
        frequency <= 0.0) {
        return 0;
    }
    const int frames = static_cast<int>(seconds * static_cast<double>(rate));
    const int dataSize = frames * channels * bytesPerSample;
    const int total = 44 + dataSize;
    if (total > capacity) {
        return 0;
    }

    std::memcpy(data, "RIFF", 4);
    wavU32(data + 4, static_cast<unsigned int>(total - 8));
    std::memcpy(data + 8, "WAVE", 4);
    std::memcpy(data + 12, "fmt ", 4);
    wavU32(data + 16, 16);
    wavU16(data + 20, 1);
    wavU16(data + 22, static_cast<unsigned int>(channels));
    wavU32(data + 24, static_cast<unsigned int>(rate));
    wavU32(data + 28,
           static_cast<unsigned int>(rate * channels * bytesPerSample));
    wavU16(data + 32,
           static_cast<unsigned int>(channels * bytesPerSample));
    wavU16(data + 34, 16);
    std::memcpy(data + 36, "data", 4);
    wavU32(data + 40, static_cast<unsigned int>(dataSize));

    int pos = 44;
    for (int i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(rate);
        double envelope = 1.0;
        if (t < 0.004) {
            envelope = t / 0.004;
        }
        if (t > seconds - 0.030) {
            envelope = (seconds - t) / 0.030;
        }
        if (envelope < 0.0) {
            envelope = 0.0;
        }
        const double sample =
            std::sin(twoPi * frequency * t) * 0.22 * envelope;
        const unsigned int value =
            static_cast<unsigned int>(
                static_cast<unsigned short>(
                    static_cast<short>(sample * 32767.0)));
        data[pos++] = static_cast<unsigned char>(value & 0xFFu);
        data[pos++] = static_cast<unsigned char>((value >> 8) & 0xFFu);
        data[pos++] = static_cast<unsigned char>(value & 0xFFu);
        data[pos++] = static_cast<unsigned char>((value >> 8) & 0xFFu);
    }
    return total;
}
