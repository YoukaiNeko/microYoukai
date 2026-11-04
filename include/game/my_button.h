/* ===========================================================================
 * include/my_button.h —— 最小按钮控件
 *
 * 继承 my_game_obj：宽高/锚点/世界矩阵都复用，只是多了一个 ops->event。
 * 交互：ENTER/LEAVE 改 hover 状态，DOWN 进入按下，UP 且在矩形内算一次 click。
 * 点击时会在事件上置 MY_EVF_CLICKED，实例监听器据此做业务（见 demo）。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_BUTTON_H
#define MICRO_YOUKAI_MY_BUTTON_H

#include "../core/my_game_obj.h"

#define MY_BUTTON_MAGIC 0x4D594254u     /* 'MYBT' */

typedef struct my_button my_button;

struct my_button {
    my_game_obj base;

    double base_r;
    double base_g;
    double base_b;

    int hovered;
    int pressed;
    unsigned int clicks;

    uint32_t magic;
};

my_button* my_button_new(const char* name, double width, double height,
                         double r, double g, double b);

int my_button_valid(const my_button* self);
void my_button_set_color(my_button* self, double r, double g, double b);
unsigned int my_button_clicks(const my_button* self);
int my_button_hovered(const my_button* self);
int my_button_pressed(const my_button* self);

#endif /* MICRO_YOUKAI_MY_BUTTON_H */
