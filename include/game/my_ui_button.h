/* ===========================================================================
 * include/my_ui_button.h —— 像素坐标按钮
 *
 * 行为与 my_button 一致：ENTER/LEAVE 改 hover，DOWN 进入按下，UP 且在
 * 矩形内算一次点击，置 MY_EVF_CLICKED。差异是尺寸/位置用像素，且有可选
 * 文字标签（my_text 子节点，不参与拾取）。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_UI_BUTTON_H
#define MICRO_YOUKAI_MY_UI_BUTTON_H

#include "my_ui.h"
#include "../core/my_text.h"

typedef struct my_ui_button my_ui_button;

struct my_ui_button {
    my_ui_widget base;
    my_text* label;             /* 子节点，按钮拥有；可为 NULL */
    double base_r, base_g, base_b;
    int hovered;
    int pressed;
    unsigned int clicks;
    uint32_t magic;
};

/* font 为 NULL 时创建无文字按钮；x/y/w/h 都是像素 */
my_ui_button* my_ui_button_new(my_ui* ui, double x, double y, double w, double h,
                               my_font* font, const char* label,
                               double r, double g, double b);
int my_ui_button_valid(const my_ui_button* self);
void my_ui_button_set_color(my_ui_button* self, double r, double g, double b);
int my_ui_button_set_text(my_ui_button* self, const char* text);
unsigned int my_ui_button_clicks(const my_ui_button* self);
int my_ui_button_hovered(const my_ui_button* self);
int my_ui_button_pressed(const my_ui_button* self);

#endif /* MICRO_YOUKAI_MY_UI_BUTTON_H */
