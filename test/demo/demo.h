/* ===========================================================================
 * test/demo/demo.h - demo 入口与各运行模式
 * =========================================================================== */
#ifndef MICRO_YOUKAI_DEMO_H
#define MICRO_YOUKAI_DEMO_H

#define DEMO_WINDOW_W 800
#define DEMO_WINDOW_H 600
#define DEMO_DEFAULT_FRAMES 0

int run_demo(int frames, const char* shotPath, const char* scene);
int run_selftest();
int run_autotest();

#endif /* MICRO_YOUKAI_DEMO_H */
