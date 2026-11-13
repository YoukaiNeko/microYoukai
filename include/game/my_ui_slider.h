/* ===========================================================================
 * include/game/my_ui_slider.h - 像素坐标滑块
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_UI_SLIDER_H
#define MICRO_YOUKAI_MY_UI_SLIDER_H

#include "my_ui.h"

typedef struct my_ui_slider my_ui_slider;

struct my_ui_slider {
    my_ui_widget base;          /* 轨道 */
    my_ui_node* knob;           /* 子节点，slider 拥有 */
    double value;               /* 0..1 */
    double knob_px_w;
    double knob_px_h;
    int dragging;
    double track_r, track_g, track_b;
    double knob_r, knob_g, knob_b;
    uint32_t magic;
};

my_ui_slider* my_ui_slider_new(my_ui* ui, double x, double y, double w, double h,
                               double knob_w, double knob_h);
int my_ui_slider_valid(const my_ui_slider* self);
void my_ui_slider_set_value(my_ui_slider* self, double value);
double my_ui_slider_value(const my_ui_slider* self);
int my_ui_slider_dragging(const my_ui_slider* self);
void my_ui_slider_set_colors(my_ui_slider* self,
                             double track_r, double track_g, double track_b,
                             double knob_r, double knob_g, double knob_b);

#endif /* MICRO_YOUKAI_MY_UI_SLIDER_H */
