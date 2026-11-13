/* ===========================================================================
 * src/my_ui_label.c - 像素文字标签
 * =========================================================================== */
#include "game/my_ui_label.h"

#include <stdlib.h>

static void label_sync(my_ui_widget* self) {
    my_ui_label* label = MY_CONTAINER_OF(self, my_ui_label, base);
    double w = 0.0;
    double h = 0.0;

    if (label->text != NULL) {
        w = (double)my_text_pixel_width(label->text);
        h = (double)my_text_pixel_height(label->text);
        label->text->base.rect.x = 0.0;
        label->text->base.rect.y = 0.0;
        label->text->base.rect.w = w;
        label->text->base.rect.h = h;
        label->text->base.rect.ax = 0.0;
        label->text->base.rect.ay = 0.0;
    }
    label->base.base.rect.w = w;
    label->base.base.rect.h = h;
}

static void label_release(my_object* self) {
    my_ui_label* label = MY_CONTAINER_OF(self, my_ui_label, base.base.base);

    label->text = NULL;         /* 子节点由对象图先销毁 */
    my_ui_node_free(&label->base.base);
}

static const my_object_type g_label_type = {
    "my_ui_label", label_release
};

static const my_ui_node_ops g_label_ops = {
    &g_label_type, NULL, my_ui_widget_layout_node, NULL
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
        return NULL;
    }
    self->magic = MY_UI_LABEL_MAGIC;
    self->base.base.rect.x = x;
    self->base.base.rect.y = y;
    my_ui_node_set_pickable(&self->base.base, 0);
    my_ui_node_set_alpha(&self->base.base, 0.0);

    self->text = my_text_new(font, text);
    if (self->text == NULL) {
        my_object_destroy(&self->base.base.base);
        return NULL;
    }
    if (my_ui_node_add_child(&self->base.base, &self->text->base) != MY_OK) {
        my_object_destroy(&self->text->base.base);
        my_object_destroy(&self->base.base.base);
        return NULL;
    }
    label_sync(&self->base);
    my_ui_node_layout(&self->base.base);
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
    my_ui_node_layout(&self->base.base);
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
    my_ui_node_layout(&self->base.base);
    return MY_OK;
}

void my_ui_label_set_color(my_ui_label* self, double r, double g, double b,
                           double a) {
    if (my_ui_label_valid(self) && self->text != NULL) {
        my_ui_node_set_color(&self->text->base, r, g, b, a);
    }
}

const char* my_ui_label_string(const my_ui_label* self) {
    return my_ui_label_valid(self) && self->text != NULL
               ? my_text_string(self->text)
               : NULL;
}
