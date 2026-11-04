/* ===========================================================================
 * include/my_slider.h —— 最小滑块控件
 *
 * 轨道是 my_slider 自身；滑块（knob）是它的子节点，随 value 移动。
 * 拖动依赖派发器的"指针捕获"：按下之后即使指针移出轨道，MOVE/UP 仍会
 * 送到 knob -> 冒泡到 slider。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_SLIDER_H
#define MICRO_YOUKAI_MY_SLIDER_H

#include "../core/my_game_obj.h"

#define MY_SLIDER_MAGIC 0x4D59534Cu     /* 'MYSL' */

typedef struct my_slider my_slider;

struct my_slider {
    my_game_obj base;           /* 轨道 */
    my_game_obj* knob;          /* 子节点，slider 拥有 */

    double value;               /* 0..1 */
    double knob_width;
    int dragging;

    uint32_t magic;
};

my_slider* my_slider_new(const char* name, double width, double height,
                         double knob_width, double knob_height);

int my_slider_valid(const my_slider* self);
void my_slider_set_value(my_slider* self, double value);
double my_slider_value(const my_slider* self);
int my_slider_dragging(const my_slider* self);

#endif /* MICRO_YOUKAI_MY_SLIDER_H */
