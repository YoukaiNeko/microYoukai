/* ===========================================================================
 * src/my_button.c
 * =========================================================================== */
#include "game/my_button.h"

#include "core/my_event.h"

#include <stdlib.h>

static double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

static void button_refresh_color(my_button* self) {
    double f = 1.0;
    double lift = 0.0;

    if (self->pressed) {
        f = 0.70;
    } else if (self->hovered) {
        f = 1.0;
        lift = 0.12;
    }
    my_game_obj_set_color(&self->base,
                          clamp01(self->base_r * f + lift),
                          clamp01(self->base_g * f + lift),
                          clamp01(self->base_b * f + lift),
                          1.0);
}

static void button_release(my_object* self) {
    my_object_free(self);
}

static int button_event(my_object* self, my_event* ev) {
    my_game_obj* game = MY_CONTAINER_OF(self, my_game_obj, base);
    my_button* button = MY_CONTAINER_OF(game, my_button, base);

    if (!my_button_valid(button)) {
        return MY_EV_CONTINUE;
    }

    switch (ev->type) {
    case MY_EV_MOUSE_ENTER:
        button->hovered = 1;
        button_refresh_color(button);
        return MY_EV_CONSUMED;

    case MY_EV_MOUSE_LEAVE:
        button->hovered = 0;
        button_refresh_color(button);
        return MY_EV_CONSUMED;

    case MY_EV_MOUSE_DOWN:
        if (ev->button == 1 && my_game_obj_contains(&button->base, ev->wx, ev->wy)) {
            button->pressed = 1;
            button_refresh_color(button);
            return MY_EV_CONSUMED;
        }
        return MY_EV_CONTINUE;

    case MY_EV_MOUSE_UP:
        if (ev->button == 1 && button->pressed) {
            int inside = my_game_obj_contains(&button->base, ev->wx, ev->wy);

            button->pressed = 0;
            if (inside) {
                button->clicks++;
                ev->flags |= MY_EVF_CLICKED;
            }
            button_refresh_color(button);
            return MY_EV_CONSUMED;
        }
        return MY_EV_CONTINUE;

    default:
        return MY_EV_CONTINUE;
    }
}

static const my_object_ops g_button_ops = {
    "my_button",
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render */
    button_release,
    button_event,
};

int my_button_valid(const my_button* self) {
    return self != NULL && self->magic == MY_BUTTON_MAGIC;
}

my_button* my_button_new(const char* name, double width, double height,
                         double r, double g, double b) {
    my_button* self = (my_button*)calloc(1, sizeof(*self));

    if (self == NULL) {
        return NULL;
    }
    if (my_game_obj_init(&self->base, &g_button_ops, name, width, height) != MY_OK) {
        free(self);
        return NULL;
    }
    self->base_r = clamp01(r);
    self->base_g = clamp01(g);
    self->base_b = clamp01(b);
    self->magic = MY_BUTTON_MAGIC;
    button_refresh_color(self);
    return self;
}

void my_button_set_color(my_button* self, double r, double g, double b) {
    if (!my_button_valid(self)) {
        return;
    }
    self->base_r = clamp01(r);
    self->base_g = clamp01(g);
    self->base_b = clamp01(b);
    button_refresh_color(self);
}

unsigned int my_button_clicks(const my_button* self) {
    return my_button_valid(self) ? self->clicks : 0;
}

int my_button_hovered(const my_button* self) {
    return my_button_valid(self) ? self->hovered : 0;
}

int my_button_pressed(const my_button* self) {
    return my_button_valid(self) ? self->pressed : 0;
}
