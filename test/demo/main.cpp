/* ===========================================================================
 * test/demo/main.cpp - 命令行入口
 * =========================================================================== */
#include "demo.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

int main(int argc, char* argv[]) {
    int frames = DEMO_DEFAULT_FRAMES;
    bool selftest = false;
    bool autotest = false;
    const char* shot = nullptr;
    const char* scene = nullptr;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--selftest") == 0) {
            selftest = true;
        } else if (std::strcmp(argv[i], "--autotest") == 0) {
            autotest = true;
        } else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            frames = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--shot") == 0 && i + 1 < argc) {
            shot = argv[++i];
        } else if (std::strcmp(argv[i], "--scene") == 0 && i + 1 < argc) {
            scene = argv[++i];
        }
    }

    if (selftest) {
        return run_selftest();
    }
    if (autotest) {
        return run_autotest();
    }
    return run_demo(frames, shot, scene);
}
