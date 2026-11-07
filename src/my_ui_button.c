/* ===========================================================================
 * src/my_ui_button.c —— 像素坐标按钮
 * =========================================================================== */
#include "game/my_ui_button.h"

#include "core/my_window.h"

#include <math.h>
#include <stdlib.h>

#define MY_UI_BUTTON_EPSILON 1e-9

static double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

static void button_label_color(my_ui_button* self) {
    double lum;

    if (self->label == NULL) {
        return;
    }
    lum = 0.299 * self->base_r + 0.587 * self->base_g + 0.114 * self->base_b;
    if (lum > 0.55) {
        my_game_obj_set_color(&self->label->base, 0.08, 0.09, 0.12, 1.0);
    } else {
        my_game_obj_set_color(&self->label->base, 0.96, 0.97, 1.0, 1.0);
    }
}

static void button_refresh_color(my_ui_button* self) {
    double f = 1.0;
    double lift = 0.0;

    if (self->pressed) {
        f = 0.70;
    } else if (self->hovered) {
        f = 1.0;
        lift = 0.12;
    }
    my_game_obj_set_color(&self->base.base,
                          clamp01(self->base_r * f + lift),
                          clamp01(self->base_g * f + lift),
                          clamp01(self->base_b * f + lift),
                          1.0);
}

static void button_sync(my_ui_widget* self) {
    my_ui_button* button = MY_CONTAINER_OF(self, my_ui_button, base);
    my_window* window;
    double ppm;
    double text_w;
    double text_h;
    double local_x;
    double local_y;

    (void)my_ui_widget_apply(&button->base, button->base.rect.w,
                             button->base.rect.h);
    if (button->label == NULL || button->base.ui == NULL) {
        return;
    }
    window = button->base.ui->window;
    if (!my_window_valid(window)) {
        return;
    }
    ppm = my_window_ppm(window);
    if (ppm <= 0.0) {
        return;
    }
    my_text_set_ppm(button->label, ppm);
    text_w = (double)my_text_pixel_width(button->label) / ppm;
    text_h = (double)my_text_pixel_height(button->label) / ppm;

    local_x = (button->base.base.width - text_w) * 0.5;
    local_y = -(button->base.base.height - text_h) * 0.5;
    if (fabs(button->label->base.anchor_x) > MY_UI_BUTTON_EPSILON ||
        fabs(button->label->base.anchor_y - 1.0) > MY_UI_BUTTON_EPSILON) {
        my_game_obj_set_anchor(&button->label->base, 0.0, 1.0);
    }
    if (fabs(button->label->base.x - local_x) > MY_UI_BUTTON_EPSILON ||
        fabs(button->label->base.y - local_y) > MY_UI_BUTTON_EPSILON) {
        my_game_obj_set_position(&button->label->base, local_x, local_y);
    }
}

static void button_release(my_object* self) {
    my_ui_widget* widget = MY_CONTAINER_OF(self, my_ui_widget, base.base);
    my_ui_button* button = MY_CONTAINER_OF(widget, my_ui_button, base);

    my_ui_widget_unlink(&button->base);
    button->label = NULL;               /* 子节点由场景树先释放 */
    my_object_free(self);
}

static int button_event(my_object* self, my_event* ev) {
    my_game_obj* game = MY_CONTAINER_OF(self, my_game_obj, base);
    my_ui_widget* widget = MY_CONTAINER_OF(game, my_ui_widget, base);
    my_ui_button* button = MY_CONTAINER_OF(widget, my_ui_button, base);

    if (!my_ui_button_valid(button)) {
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
        if (ev->button == 1 &&
            my_game_obj_contains(&button->base.base, ev->wx, ev->wy)) {
            button->pressed = 1;
            button_refresh_color(button);
            return MY_EV_CONSUMED;
        }
        return MY_EV_CONTINUE;

    case MY_EV_MOUSE_UP:
        if (ev->button == 1 && button->pressed) {
            int inside = my_game_obj_contains(&button->base.base, ev->wx, ev->wy);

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
    "my_ui_button",
    NULL,
    NULL,
    NULL,
    button_release,
    button_event,
};

int my_ui_button_valid(const my_ui_button* self) {
    return self != NULL && self->magic == MY_UI_BUTTON_MAGIC;
}

my_ui_button* my_ui_button_new(my_ui* ui, double x, double y, double w, double h,
                               my_font* font, const char* label,
                               double r, double g, double b) {
    my_ui_button* self;

    if (!my_ui_valid(ui) || w <= 0.0 || h <= 0.0) {
        return NULL;
    }
    self = (my_ui_button*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    if (my_ui_widget_init(&self->base, ui, &g_button_ops, "ui.button",
                          button_sync) != MY_OK) {
        return NULL;                    /* init 失败时已释放 self */
    }
    self->magic = MY_UI_BUTTON_MAGIC;
    self->base.rect.x = x;
    self->base.rect.y = y;
    self->base.rect.w = w;
    self->base.rect.h = h;
    self->base_r = clamp01(r);
    self->base_g = clamp01(g);
    self->base_b = clamp01(b);

    my_game_obj_set_z(&self->base.base, 1.0);
    my_game_obj_set_pickable(&self->base.base, 1);
    button_refresh_color(self);

    if (font != NULL && label != NULL) {
        self->label = my_text_new(font, label);
        if (self->label == NULL) {
            my_object_destroy(&self->base.base.base);
            return NULL;
        }
        my_game_obj_set_pickable(&self->label->base, 0);
        my_game_obj_set_z(&self->label->base, 0.0);
        my_game_obj_set_anchor(&self->label->base, 0.0, 1.0);
        button_label_color(self);
        if (my_game_obj_add_child(&self->base.base, &self->label->base) != MY_OK) {
            my_object_destroy(&self->label->base.base);
            my_object_destroy(&self->base.base.base);
            return NULL;
        }
    }
    button_sync(&self->base);
    return self;
}

void my_ui_button_set_color(my_ui_button* self, double r, double g, double b) {
    if (!my_ui_button_valid(self)) {
        return;
    }
    self->base_r = clamp01(r);
    self->base_g = clamp01(g);
    self->base_b = clamp01(b);
    button_refresh_color(self);
    button_label_color(self);
}

int my_ui_button_set_text(my_ui_button* self, const char* text) {
    if (!my_ui_button_valid(self) || self->label == NULL) {
        return MY_EINVAL;
    }
    if (my_text_set_text(self->label, text) != MY_OK) {
        return MY_EINVAL;
    }
    button_sync(&self->base);
    return MY_OK;
}

unsigned int my_ui_button_clicks(const my_ui_button* self) {
    return my_ui_button_valid(self) ? self->clicks : 0;
}

int my_ui_button_hovered(const my_ui_button* self) {
    return my_ui_button_valid(self) ? self->hovered : 0;
}

int my_ui_button_pressed(const my_ui_button* self) {
    return my_ui_button_valid(self) ? self->pressed : 0;
}
