/* ===========================================================================
 * src/my_slider.c
 * =========================================================================== */
#include "game/my_slider.h"

#include "core/my_event.h"

#include <stdlib.h>

static double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

static void slider_place_knob(my_slider* self) {
    double span;
    double x;

    if (self->knob == NULL) {
        return;
    }
    span = self->base.width - self->knob_width;
    x = (self->value - 0.5) * span;
    my_game_obj_set_position(self->knob, x, 0.0);
}

static void slider_set_color(my_slider* self) {
    my_game_obj_set_color(&self->base, 0.20, 0.24, 0.32, 1.0);
    if (self->knob != NULL) {
        if (self->dragging) {
            my_game_obj_set_color(self->knob, 0.95, 0.75, 0.35, 1.0);
        } else {
            my_game_obj_set_color(self->knob, 0.82, 0.86, 0.94, 1.0);
        }
    }
}

static void slider_update_from_pointer(my_slider* self, double wx) {
    double lx;
    double ly;
    double half;
    double t;

    if (self->base.width <= 0.0) {
        return;
    }
    my_game_obj_world_to_local(&self->base, wx, 0.0, &lx, &ly);
    half = self->base.width * 0.5;
    t = (lx + half) / self->base.width;
    my_slider_set_value(self, t);
}

static void slider_release(my_object* self) {
    my_object_free(self);
}

static int slider_event(my_object* self, my_event* ev) {
    my_game_obj* game = MY_CONTAINER_OF(self, my_game_obj, base);
    my_slider* slider = MY_CONTAINER_OF(game, my_slider, base);

    if (!my_slider_valid(slider)) {
        return MY_EV_CONTINUE;
    }

    switch (ev->type) {
    case MY_EV_MOUSE_DOWN:
        if (ev->button == 1 && my_game_obj_contains(&slider->base, ev->wx, ev->wy)) {
            slider->dragging = 1;
            slider_set_color(slider);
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
            slider_set_color(slider);
            return MY_EV_CONSUMED;
        }
        return MY_EV_CONTINUE;

    default:
        return MY_EV_CONTINUE;
    }
}

static const my_object_ops g_slider_ops = {
    "my_slider",
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render */
    slider_release,
    slider_event,
};

int my_slider_valid(const my_slider* self) {
    return self != NULL && self->magic == MY_SLIDER_MAGIC;
}

my_slider* my_slider_new(const char* name, double width, double height,
                         double knob_width, double knob_height) {
    my_slider* self = (my_slider*)calloc(1, sizeof(*self));

    if (self == NULL) {
        return NULL;
    }
    if (my_game_obj_init(&self->base, &g_slider_ops, name, width, height) != MY_OK) {
        free(self);
        return NULL;
    }
    self->knob_width = knob_width;
    self->value = 0.5;

    self->knob = my_game_obj_new("knob", knob_width, knob_height);
    if (self->knob == NULL) {
        my_object_free(&self->base.base);
        return NULL;
    }
    my_game_obj_set_color(self->knob, 0.82, 0.86, 0.94, 1.0);
    if (my_game_obj_add_child(&self->base, self->knob) != MY_OK) {
        my_object_destroy(&self->knob->base);
        my_object_free(&self->base.base);
        return NULL;
    }

    self->magic = MY_SLIDER_MAGIC;
    slider_set_color(self);
    slider_place_knob(self);
    return self;
}

void my_slider_set_value(my_slider* self, double value) {
    if (!my_slider_valid(self)) {
        return;
    }
    self->value = clamp01(value);
    slider_place_knob(self);
}

double my_slider_value(const my_slider* self) {
    return my_slider_valid(self) ? self->value : 0.0;
}

int my_slider_dragging(const my_slider* self) {
    return my_slider_valid(self) ? self->dragging : 0;
}
