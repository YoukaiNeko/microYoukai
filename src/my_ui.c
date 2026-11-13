/* ===========================================================================
 * src/my_ui.c - 像素 UI 层、控件基类与面板
 * =========================================================================== */
#include "game/my_ui.h"

#include "core/my_window.h"

#include <stdlib.h>

static void ui_layer_release(my_object* self) {
    my_ui* ui = MY_CONTAINER_OF(self, my_ui, base.base);
    my_ui_node_free(&ui->base);
}

static void widget_release(my_object* self) {
    my_ui_widget* widget = MY_CONTAINER_OF(self, my_ui_widget, base.base);
    my_ui_node_free(&widget->base);
}

static const my_object_type g_ui_type = {
    "my_ui", ui_layer_release
};

static const my_object_type g_widget_type = {
    "my_ui_widget", widget_release
};

static const my_object_type g_panel_type = {
    "my_ui_panel", widget_release
};

static const my_ui_node_ops g_ui_ops = {
    &g_ui_type, NULL, NULL, NULL
};

static const my_ui_node_ops g_widget_ops = {
    &g_widget_type, NULL, NULL, NULL
};

static const my_ui_node_ops g_panel_ops = {
    &g_panel_type, NULL, NULL, NULL
};

int my_ui_valid(const my_ui* self) {
    return self != NULL && self->magic == MY_UI_MAGIC;
}

int my_ui_widget_valid(const my_ui_widget* self) {
    return self != NULL && self->magic == MY_UI_WIDGET_MAGIC;
}

void my_ui_widget_layout_node(my_ui_node* node) {
    my_ui_widget* widget;

    if (!my_ui_node_valid(node)) {
        return;
    }
    widget = MY_CONTAINER_OF(node, my_ui_widget, base);
    if (my_ui_widget_valid(widget) && widget->sync != NULL) {
        widget->sync(widget);
    }
}

int my_ui_panel_valid(const my_ui_panel* self) {
    return self != NULL && self->magic == MY_UI_PANEL_MAGIC;
}

static void ui_fill_window(my_ui* self) {
    my_window* window;

    if (!my_ui_valid(self)) {
        return;
    }
    window = self->window;
    if (!my_window_valid(window)) {
        return;
    }
    self->base.rect.x = 0.0;
    self->base.rect.y = 0.0;
    self->base.rect.w = (double)window->pixel_width;
    self->base.rect.h = (double)window->pixel_height;
    self->base.rect.ax = 0.0;
    self->base.rect.ay = 0.0;
    self->base.px = 0.0;
    self->base.py = 0.0;
    self->base.pw = self->base.rect.w;
    self->base.ph = self->base.rect.h;
    self->base.world_z = self->base.z;
}

my_ui* my_ui_new(my_window* window) {
    my_ui* self;

    if (!my_window_valid(window)) {
        return NULL;
    }
    self = (my_ui*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    if (my_ui_node_init(&self->base, &g_ui_ops, "ui.layer") != MY_OK) {
        free(self);
        return NULL;
    }
    self->window = window;
    self->attached = 0;
    self->magic = MY_UI_MAGIC;
    self->base.z = 1000.0;
    self->base.render.a = 0.0;    /* 层本身不绘制 */
    my_ui_node_set_pickable(&self->base, 0);
    ui_fill_window(self);
    return self;
}

void my_ui_destroy(my_ui* self) {
    if (!my_ui_valid(self)) {
        return;
    }
    (void)my_ui_detach(self);
    my_object_destroy(&self->base.base);
}

int my_ui_attach(my_ui* parent, my_ui* layer) {
    int ret;

    if (!my_ui_valid(parent) || !my_ui_valid(layer) || layer->attached) {
        return MY_EINVAL;
    }
    if (layer->window != parent->window) {
        return MY_EINVAL;
    }
    my_object_get(&layer->base.base);
    ret = my_ui_node_add_child(&parent->base, &layer->base);
    if (ret != MY_OK) {
        my_object_put(&layer->base.base);
        return ret;
    }
    layer->attached = 1;
    return MY_OK;
}

int my_ui_detach(my_ui* layer) {
    if (!my_ui_valid(layer)) {
        return MY_EINVAL;
    }
    if (!layer->attached || layer->base.base.parent == NULL) {
        layer->attached = 0;
        return MY_OK;
    }
    (void)my_ui_node_del_child(&layer->base);
    layer->attached = 0;
    return MY_OK;
}

void my_ui_update(my_ui* self) {
    my_ui* child;
    my_ui* layer;

    if (!my_ui_valid(self)) {
        return;
    }
    ui_fill_window(self);

    if (self->base.base.parent == NULL) {
        /* 窗口根：把每个场景层铺满窗口并布局。 */
        for (child = (my_ui*)my_ui_node_first_child(&self->base); child != NULL;
             child = (my_ui*)my_ui_node_next_sibling(&child->base)) {
            if (!my_ui_valid(child)) {
                continue;
            }
            layer = child;
            ui_fill_window(layer);
            my_ui_node_layout(&layer->base);
        }
        my_ui_event_pick_invalidate();
        return;
    }
    my_ui_node_layout(&self->base);
    my_ui_event_pick_invalidate();
}

/* --------------------------------------------------------------------------
 * 控件基类
 * -------------------------------------------------------------------------- */
int my_ui_widget_init(my_ui_widget* self, my_ui* ui,
                      const my_ui_node_ops* ops, const char* name,
                      void (*sync)(my_ui_widget* self)) {
    int ret;

    if (self == NULL || !my_ui_valid(ui) || ops == NULL) {
        return MY_EINVAL;
    }
    ret = my_ui_node_init(&self->base, ops, name);
    if (ret != MY_OK) {
        free(self);
        return ret;
    }
    self->ui = ui;
    self->sync = sync;
    self->magic = MY_UI_WIDGET_MAGIC;
    ret = my_ui_node_add_child(&ui->base, &self->base);
    if (ret != MY_OK) {
        self->ui = NULL;
        my_ui_node_free(&self->base);
        return ret;
    }
    return MY_OK;
}

void my_ui_widget_set_rect(my_ui_widget* self, double x, double y,
                           double w, double h) {
    if (!my_ui_widget_valid(self)) {
        return;
    }
    my_ui_rect_init(&self->base.rect, x, y, w, h);
    my_ui_widget_refresh(self);
}

void my_ui_widget_set_anchor(my_ui_widget* self, double ax, double ay) {
    if (!my_ui_widget_valid(self)) {
        return;
    }
    self->base.rect.ax = ax;
    self->base.rect.ay = ay;
    my_ui_widget_refresh(self);
}

void my_ui_widget_refresh(my_ui_widget* self) {
    if (!my_ui_widget_valid(self)) {
        return;
    }
    if (self->sync != NULL) {
        self->sync(self);
    }
    my_ui_node_layout(&self->base);
    my_ui_event_pick_invalidate();
}

/* --------------------------------------------------------------------------
 * 面板
 * -------------------------------------------------------------------------- */
my_ui_panel* my_ui_panel_new(my_ui* ui, double x, double y, double w, double h,
                             double r, double g, double b, double a) {
    my_ui_panel* self = (my_ui_panel*)calloc(1, sizeof(*self));

    if (self == NULL) {
        return NULL;
    }
    if (my_ui_widget_init(&self->base, ui, &g_panel_ops, "ui.panel",
                          NULL) != MY_OK) {
        return NULL;
    }
    self->magic = MY_UI_PANEL_MAGIC;
    self->base.base.rect.x = x;
    self->base.base.rect.y = y;
    self->base.base.rect.w = w;
    self->base.base.rect.h = h;
    my_ui_node_set_color(&self->base.base, r, g, b, a);
    my_ui_node_set_pickable(&self->base.base, 0);
    my_ui_widget_refresh(&self->base);
    return self;
}

void my_ui_panel_set_color(my_ui_panel* self, double r, double g, double b,
                           double a) {
    if (my_ui_panel_valid(self)) {
        my_ui_node_set_color(&self->base.base, r, g, b, a);
    }
}
