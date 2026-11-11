/* ===========================================================================
 * test/demo/demo.h - demo 入口与各运行模式
 *
 * 这里只暴露 main.c 需要的三个入口；demo 内部共享类型和辅助函数放在
 * demo_internal.h。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_DEMO_H
#define MICRO_YOUKAI_DEMO_H

#define DEMO_WINDOW_W 800
#define DEMO_WINDOW_H 600
#define DEMO_DEFAULT_FRAMES 0

int run_demo(int frames, const char* shot_path);
int run_selftest(void);
int run_autotest(void);

#endif /* MICRO_YOUKAI_DEMO_H */
