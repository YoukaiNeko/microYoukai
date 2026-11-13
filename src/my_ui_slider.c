/* ===========================================================================
 * src/my_ui_slider.c - 像素坐标滑块
 * =========================================================================== */
#include "game/my_ui_slider.h"

#include "core/my_event.h"

#include <stdlib.h>

static double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

static void slider_refresh_color(my_ui_slider* self) {
    my_ui_node_set_color(&self->base.base,
                         self->track_r, self->track_g, self->track_b, 1.0);
    if (self->knob != NULL) {
        if (self->dragging) {
            my_ui_node_set_color(self->knob, 0.98, 0.80, 0.40, 1.0);
        } else {
            my_ui_node_set_color(self->knob, self->knob_r, self->knob_g,
                                 self->knob_b, 1.0);
        }
    }
}

static void slider_place_knob(my_ui_slider* self) {
    double span;
    double x;
    double y;

    if (self->knob == NULL) {
        return;
    }
    span = self->base.base.rect.w - self->knob_px_w;
    x = self->value * (span > 0.0 ? span : 0.0);
    y = (self->base.base.rect.h - self->knob_px_h) * 0.5;
    self->knob->rect.x = x;
    self->knob->rect.y = y;
    self->knob->rect.w = self->knob_px_w;
    self->knob->rect.h = self->knob_px_h;
    self->knob->rect.ax = 0.0;
    self->knob->rect.ay = 0.0;
    my_ui_node_layout(self->knob);
}

static void slider_sync(my_ui_widget* self) {
    my_ui_slider* slider = MY_CONTAINER_OF(self, my_ui_slider, base);
    slider_place_knob(slider);
}

static void slider_release(my_object* self) {
    my_ui_slider* slider = MY_CONTAINER_OF(self, my_ui_slider, base.base.base);

    slider->knob = NULL;        /* 子节点由对象图先销毁 */
    my_ui_node_free(&slider->base.base);
}

static void slider_update_from_pointer(my_ui_slider* self, double px) {
    double width;

    width = self->base.base.pw;
    if (width <= 0.0) {
        return;
    }
    my_ui_slider_set_value(self, (px - self->base.base.px) / width);
}

static int slider_event(my_ui_node* node, my_event* ev) {
    my_ui_slider* slider = MY_CONTAINER_OF(node, my_ui_slider, base.base);

    if (!my_ui_slider_valid(slider)) {
        return MY_EV_CONTINUE;
    }
    switch (ev->type) {
    case MY_EV_MOUSE_DOWN:
        if (ev->button == 1 &&
            my_ui_node_contains(node, ev->px, ev->py)) {
            slider->dragging = 1;
            slider_refresh_color(slider);
            slider_update_from_pointer(slider, ev->px);
            return MY_EV_CONSUMED;
        }
        return MY_EV_CONTINUE;

    case MY_EV_MOUSE_MOVE:
        if (slider->dragging) {
            slider_update_from_pointer(slider, ev->px);
            return MY_EV_CONSUMED;
        }
        return MY_EV_CONTINUE;

    case MY_EV_MOUSE_UP:
        if (ev->button == 1 && slider->dragging) {
            slider_update_from_pointer(slider, ev->px);
            slider->dragging = 0;
            slider_refresh_color(slider);
            return MY_EV_CONSUMED;
        }
        return MY_EV_CONTINUE;

    default:
        return MY_EV_CONTINUE;
    }
}

static const my_object_type g_slider_type = {
    "my_ui_slider", slider_release
};

static const my_ui_node_ops g_slider_ops = {
    &g_slider_type, NULL, my_ui_widget_layout_node, slider_event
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
        return NULL;
    }
    self->magic = MY_UI_SLIDER_MAGIC;
    self->base.base.rect.x = x;
    self->base.base.rect.y = y;
    self->base.base.rect.w = w;
    self->base.base.rect.h = h;
    self->knob_px_w = knob_w;
    self->knob_px_h = knob_h;
    self->value = 0.5;
    self->track_r = 0.18;
    self->track_g = 0.22;
    self->track_b = 0.30;
    self->knob_r = 0.82;
    self->knob_g = 0.86;
    self->knob_b = 0.94;

    my_ui_node_set_z(&self->base.base, 1.0);
    my_ui_node_set_pickable(&self->base.base, 1);
    slider_refresh_color(self);

    self->knob = my_ui_node_new(NULL, "ui.knob");
    if (self->knob == NULL) {
        my_object_destroy(&self->base.base.base);
        return NULL;
    }
    my_ui_node_set_pickable(self->knob, 0);
    my_ui_node_set_z(self->knob, 1.0);
    if (my_ui_node_add_child(&self->base.base, self->knob) != MY_OK) {
        my_object_destroy(&self->knob->base);
        my_object_destroy(&self->base.base.base);
        return NULL;
    }
    slider_refresh_color(self);
    slider_sync(&self->base);
    my_ui_node_layout(&self->base.base);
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
