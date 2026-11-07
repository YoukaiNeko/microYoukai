/* ===========================================================================
 * src/my_ui_label.c —— 像素文字标签
 * =========================================================================== */
#include "game/my_ui_label.h"

#include "core/my_window.h"

#include <math.h>
#include <stdlib.h>

/* 布局换算的容差；避免每帧重复 set_anchor 导致拾取缓存失效。 */
#define MY_UI_LABEL_EPSILON 1e-9

static void label_sync(my_ui_widget* self) {
    my_ui_label* label = MY_CONTAINER_OF(self, my_ui_label, base);
    double pixel_w = 0.0;
    double pixel_h = 0.0;
    double ppm;

    if (label->text != NULL) {
        pixel_w = (double)my_text_pixel_width(label->text);
        pixel_h = (double)my_text_pixel_height(label->text);
    }
    (void)my_ui_widget_apply(&label->base, pixel_w, pixel_h);

    if (label->text == NULL || label->base.ui == NULL ||
        !my_window_valid(label->base.ui->window)) {
        return;
    }
    ppm = my_window_ppm(label->base.ui->window);
    if (ppm <= 0.0) {
        return;
    }
    my_text_set_ppm(label->text, ppm);
    if (fabs(label->text->base.anchor_x) > MY_UI_LABEL_EPSILON ||
        fabs(label->text->base.anchor_y - 1.0) > MY_UI_LABEL_EPSILON) {
        my_game_obj_set_anchor(&label->text->base, 0.0, 1.0);
    }
    if (fabs(label->text->base.x) > MY_UI_LABEL_EPSILON ||
        fabs(label->text->base.y) > MY_UI_LABEL_EPSILON) {
        my_game_obj_set_position(&label->text->base, 0.0, 0.0);
    }
}

static void label_release(my_object* self) {
    my_ui_widget* widget = MY_CONTAINER_OF(self, my_ui_widget, base.base);
    my_ui_label* label = MY_CONTAINER_OF(widget, my_ui_label, base);

    my_ui_widget_unlink(&label->base);
    label->text = NULL;                 /* 子节点由场景树先释放 */
    my_object_free(self);
}

static const my_object_ops g_label_ops = {
    "my_ui_label",
    NULL,
    NULL,
    NULL,
    label_release,
    NULL,
};

int my_ui_label_valid(const my_ui_label* self) {
    return self != NULL && self->magic == MY_UI_LABEL_MAGIC;
}

my_ui_label* my_ui_label_new(my_ui* ui, my_font* font, const char* text,
                             double x, double y) {
    my_ui_label* self;

    if (!my_ui_valid(ui) || !my_font_valid(font)) {
        return NULL;
    }
    self = (my_ui_label*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    if (my_ui_widget_init(&self->base, ui, &g_label_ops, "ui.label",
                          label_sync) != MY_OK) {
        return NULL;                    /* init 失败时已释放 self */
    }
    self->magic = MY_UI_LABEL_MAGIC;

    self->text = my_text_new(font, text);
    if (self->text == NULL) {
        my_object_destroy(&self->base.base.base);
        return NULL;
    }
    my_game_obj_set_pickable(&self->text->base, 0);
    my_game_obj_set_z(&self->text->base, 0.0);
    my_game_obj_set_anchor(&self->text->base, 0.0, 1.0);

    if (my_game_obj_add_child(&self->base.base, &self->text->base) != MY_OK) {
        my_object_destroy(&self->text->base.base);
        my_object_destroy(&self->base.base.base);
        return NULL;
    }

    /* 容器本身完全透明，只负责布局 */
    my_game_obj_set_color(&self->base.base, 0.0, 0.0, 0.0, 0.0);
    my_game_obj_set_pickable(&self->base.base, 0);
    my_game_obj_set_z(&self->base.base, 2.0);

    self->base.rect.x = x;
    self->base.rect.y = y;
    self->base.rect.w = 0.0;
    self->base.rect.h = 0.0;
    label_sync(&self->base);
    return self;
}

int my_ui_label_set_text(my_ui_label* self, const char* text) {
    if (!my_ui_label_valid(self) || self->text == NULL) {
        return MY_EINVAL;
    }
    if (my_text_set_text(self->text, text) != MY_OK) {
        return MY_EINVAL;
    }
    label_sync(&self->base);
    return MY_OK;
}

int my_ui_label_set_font(my_ui_label* self, my_font* font) {
    if (!my_ui_label_valid(self) || self->text == NULL ||
        !my_font_valid(font)) {
        return MY_EINVAL;
    }
    if (my_text_set_font(self->text, font) != MY_OK) {
        return MY_EINVAL;
    }
    label_sync(&self->base);
    return MY_OK;
}

void my_ui_label_set_color(my_ui_label* self, double r, double g, double b,
                           double a) {
    if (my_ui_label_valid(self) && self->text != NULL) {
        my_game_obj_set_color(&self->text->base, r, g, b, a);
    }
}

const char* my_ui_label_string(const my_ui_label* self) {
    if (!my_ui_label_valid(self) || self->text == NULL) {
        return NULL;
    }
    return my_text_string(self->text);
}
