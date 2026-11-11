/* ===========================================================================
 * test/demo/main.c - 命令行入口
 *
 * 用法：
 *   microYoukai.exe                 持续运行；开始菜单按 ESC 退出
 *   microYoukai.exe --frames 300    运行指定帧数后退出
 *   microYoukai.exe --shot out.png  第二帧保存为 PNG
 *   microYoukai.exe --autotest      场景、合成事件与音频自动测试
 *   microYoukai.exe --selftest      SDL、图像、字体与音频加载自检
 *
 * Release 版本使用 -mwindows 链接，不提供控制台输出；调试输出请使用 Debug
 * 版本。
 * =========================================================================== */
#include "demo.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char* argv[]) {
    int frames = DEMO_DEFAULT_FRAMES;
    int selftest = 0;
    int autotest = 0;
    const char* shot = NULL;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--selftest") == 0) {
            selftest = 1;
        } else if (strcmp(argv[i], "--autotest") == 0) {
            autotest = 1;
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            frames = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc) {
            shot = argv[++i];
        }
    }

    if (selftest) {
        return run_selftest();
    }
    if (autotest) {
        return run_autotest();
    }
    return run_demo(frames, shot);
}
