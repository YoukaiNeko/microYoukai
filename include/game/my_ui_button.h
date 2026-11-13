/* ===========================================================================
 * include/game/my_ui_button.h - 像素坐标按钮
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
