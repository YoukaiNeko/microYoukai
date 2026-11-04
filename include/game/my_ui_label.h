/* ===========================================================================
 * include/my_ui_label.h —— 像素坐标文字标签
 *
 * 标签本身是一个透明容器，实际文字是它的 my_text 子节点；这样文字复用
 * TTF 渲染，布局则由 my_ui_widget 的像素矩形负责。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_UI_LABEL_H
#define MICRO_YOUKAI_MY_UI_LABEL_H

#include "my_ui.h"
#include "../core/my_text.h"

typedef struct my_ui_label my_ui_label;

struct my_ui_label {
    my_ui_widget base;
    my_text* text;              /* 子节点，标签拥有 */
    uint32_t magic;
};

/* x/y 是像素坐标；w/h 取文字实际尺寸，锚点默认左上 */
my_ui_label* my_ui_label_new(my_ui* ui, my_font* font, const char* text,
                             double x, double y);
int my_ui_label_valid(const my_ui_label* self);
int my_ui_label_set_text(my_ui_label* self, const char* text);
int my_ui_label_set_font(my_ui_label* self, my_font* font);
void my_ui_label_set_color(my_ui_label* self, double r, double g, double b,
                           double a);
const char* my_ui_label_string(const my_ui_label* self);

#endif /* MICRO_YOUKAI_MY_UI_LABEL_H */
