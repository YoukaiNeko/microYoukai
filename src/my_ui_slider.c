/* ===========================================================================
 * src/my_ui_slider.c —— 像素坐标滑块
 * =========================================================================== */
#include "game/my_ui_slider.h"

#include "core/my_window.h"

#include <math.h>
#include <stdlib.h>

#define MY_UI_SLIDER_EPSILON 1e-9

static double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

static void slider_refresh_color(my_ui_slider* self) {
    my_game_obj_set_color(&self->base.base,
                          self->track_r, self->track_g, self->track_b, 1.0);
    if (self->knob != NULL) {
        if (self->dragging) {
            my_game_obj_set_color(self->knob, 0.98, 0.80, 0.40, 1.0);
        } else {
            my_game_obj_set_color(self->knob, self->knob_r, self->knob_g,
                                  self->knob_b, 1.0);
        }
    }
}

static void slider_place_knob(my_ui_slider* self) {
    double x;
    double y;
    double span;

    if (self->knob == NULL) {
        return;
    }
    span = self->base.base.width - self->knob->width;
    x = self->base.base.width * 0.5 + (self->value - 0.5) * span;
    y = -self->base.base.height * 0.5;
    if (fabs(self->knob->anchor_x - 0.5) > MY_UI_SLIDER_EPSILON ||
        fabs(self->knob->anchor_y - 0.5) > MY_UI_SLIDER_EPSILON) {
        my_game_obj_set_anchor(self->knob, 0.5, 0.5);
    }
    if (fabs(self->knob->x - x) > MY_UI_SLIDER_EPSILON ||
        fabs(self->knob->y - y) > MY_UI_SLIDER_EPSILON) {
        my_game_obj_set_position(self->knob, x, y);
    }
}

static void slider_sync(my_ui_widget* self) {
    my_ui_slider* slider = MY_CONTAINER_OF(self, my_ui_slider, base);
    my_window* window;
    double ppm;
    double knob_w;
    double knob_h;

    (void)my_ui_widget_apply(&slider->base, slider->base.rect.w,
                             slider->base.rect.h);
    if (slider->knob == NULL || slider->base.ui == NULL) {
        return;
    }
    window = slider->base.ui->window;
    if (!my_window_valid(window)) {
        return;
    }
    ppm = my_window_ppm(window);
    if (ppm <= 0.0) {
        return;
    }
    knob_w = slider->knob_px_w / ppm;
    knob_h = slider->knob_px_h / ppm;
    if (fabs(slider->knob->width - knob_w) > MY_UI_SLIDER_EPSILON ||
        fabs(slider->knob->height - knob_h) > MY_UI_SLIDER_EPSILON) {
        my_game_obj_set_size(slider->knob, knob_w, knob_h);
    }
    slider_place_knob(slider);
}

static void slider_release(my_object* self) {
    my_ui_widget* widget = MY_CONTAINER_OF(self, my_ui_widget, base.base);
    my_ui_slider* slider = MY_CONTAINER_OF(widget, my_ui_slider, base);

    my_ui_widget_unlink(&slider->base);
    slider->knob = NULL;                /* 子节点由场景树先释放 */
    my_object_free(self);
}

static void slider_update_from_pointer(my_ui_slider* self, double wx) {
    double lx;
    double ly;

    if (self->base.base.width <= 0.0) {
        return;
    }
    my_game_obj_world_to_local(&self->base.base, wx, 0.0, &lx, &ly);
    my_ui_slider_set_value(self, lx / self->base.base.width);
}

static int slider_event(my_object* self, my_event* ev) {
    my_game_obj* game = MY_CONTAINER_OF(self, my_game_obj, base);
    my_ui_widget* widget = MY_CONTAINER_OF(game, my_ui_widget, base);
    my_ui_slider* slider = MY_CONTAINER_OF(widget, my_ui_slider, base);

    if (!my_ui_slider_valid(slider)) {
        return MY_EV_CONTINUE;
    }
    switch (ev->type) {
    case MY_EV_MOUSE_DOWN:
        if (ev->button == 1 &&
            my_game_obj_contains(&slider->base.base, ev->wx, ev->wy)) {
            slider->dragging = 1;
            slider_refresh_color(slider);
            slider_update_from_pointer(slider, ev->wx);
            return MY_EV_CONSUMED;
        }
        return MY_EV_CONTINUE;

    case MY_EV_MOUSE_MOVE:
        if (slider->dragging) {
            slider_update_from_pointer(slider, ev->wx);
            return MY_EV_CONSUMED;
        }
        return MY_EV_CONTINUE;

    case MY_EV_MOUSE_UP:
        if (ev->button == 1 && slider->dragging) {
            slider_update_from_pointer(slider, ev->wx);
            slider->dragging = 0;
            slider_refresh_color(slider);
            return MY_EV_CONSUMED;
        }
        return MY_EV_CONTINUE;

    default:
        return MY_EV_CONTINUE;
    }
}

static const my_object_ops g_slider_ops = {
    "my_ui_slider",
    NULL,
    NULL,
    NULL,
    slider_release,
    slider_event,
};

int my_ui_slider_valid(const my_ui_slider* self) {
    return self != NULL && self->magic == MY_UI_SLIDER_MAGIC;
}

my_ui_slider* my_ui_slider_new(my_ui* ui, double x, double y, double w, double h,
                               double knob_w, double knob_h) {
    my_ui_slider* self;

    if (!my_ui_valid(ui) || w <= 0.0 || h <= 0.0 ||
        knob_w <= 0.0 || knob_h <= 0.0) {
        return NULL;
    }
    self = (my_ui_slider*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    if (my_ui_widget_init(&self->base, ui, &g_slider_ops, "ui.slider",
                          slider_sync) != MY_OK) {
        return NULL;                    /* init 失败时已释放 self */
    }
    self->magic = MY_UI_SLIDER_MAGIC;
    self->base.rect.x = x;
    self->base.rect.y = y;
    self->base.rect.w = w;
    self->base.rect.h = h;
    self->knob_px_w = knob_w;
    self->knob_px_h = knob_h;
    self->value = 0.5;
    self->track_r = 0.18;
    self->track_g = 0.22;
    self->track_b = 0.30;
    self->knob_r = 0.82;
    self->knob_g = 0.86;
    self->knob_b = 0.94;

    my_game_obj_set_z(&self->base.base, 1.0);
    my_game_obj_set_pickable(&self->base.base, 1);
    slider_refresh_color(self);

    self->knob = my_game_obj_new("ui.knob", 0.0, 0.0);
    if (self->knob == NULL) {
        my_object_destroy(&self->base.base.base);
        return NULL;
    }
    my_game_obj_set_pickable(self->knob, 0);
    my_game_obj_set_z(self->knob, 1.0);
    my_game_obj_set_anchor(self->knob, 0.5, 0.5);
    if (my_game_obj_add_child(&self->base.base, self->knob) != MY_OK) {
        my_object_destroy(&self->knob->base);
        my_object_destroy(&self->base.base.base);
        return NULL;
    }
    slider_refresh_color(self);         /* knob 现在已经存在 */
    slider_sync(&self->base);
    slider_place_knob(self);
    return self;
}

void my_ui_slider_set_value(my_ui_slider* self, double value) {
    if (!my_ui_slider_valid(self)) {
        return;
    }
    self->value = clamp01(value);
    slider_place_knob(self);
}

double my_ui_slider_value(const my_ui_slider* self) {
    return my_ui_slider_valid(self) ? self->value : 0.0;
}

int my_ui_slider_dragging(const my_ui_slider* self) {
    return my_ui_slider_valid(self) ? self->dragging : 0;
}

void my_ui_slider_set_colors(my_ui_slider* self,
                             double track_r, double track_g, double track_b,
                             double knob_r, double knob_g, double knob_b) {
    if (!my_ui_slider_valid(self)) {
        return;
    }
    self->track_r = track_r;
    self->track_g = track_g;
    self->track_b = track_b;
    self->knob_r = knob_r;
    self->knob_g = knob_g;
    self->knob_b = knob_b;
    slider_refresh_color(self);
}
