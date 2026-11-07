/* ===========================================================================
 * src/my_ui.c —— 像素 UI 根节点、公共布局与面板
 * =========================================================================== */
#include "game/my_ui.h"

#include "core/my_window.h"

#include <math.h>
#include <stdlib.h>

/* 像素到米换算会产生末位差异；用 1e-9 米的容差避免每帧重复 set_*。
 * 否则每次 UI 同步都会让拾取缓存失效，并递归标脏整棵子树。 */
#define MY_UI_LAYOUT_EPSILON 1e-9

/* --------------------------------------------------------------------------
 * 侵入式链表小工具
 * -------------------------------------------------------------------------- */
static void ui_list_add_tail(my_list_head* node, my_list_head* head) {
    node->prev = head->prev;
    node->next = head;
    head->prev->next = node;
    head->prev = node;
}

static void ui_list_del(my_list_head* node) {
    node->prev->next = node->next;
    node->next->prev = node->prev;
    node->next = node;
    node->prev = node;
}

/* --------------------------------------------------------------------------
 * 像素矩形
 * -------------------------------------------------------------------------- */
void my_ui_rect_init(my_ui_rect* self, double x, double y, double w, double h) {
    if (self == NULL) {
        return;
    }
    self->x = x;
    self->y = y;
    self->w = w;
    self->h = h;
    self->ax = 0.0;
    self->ay = 0.0;
}

void my_ui_rect_set_pos(my_ui_rect* self, double x, double y) {
    if (self == NULL) {
        return;
    }
    self->x = x;
    self->y = y;
}

void my_ui_rect_set_size(my_ui_rect* self, double w, double h) {
    if (self == NULL) {
        return;
    }
    self->w = w;
    self->h = h;
}

void my_ui_rect_set_anchor(my_ui_rect* self, double ax, double ay) {
    if (self == NULL) {
        return;
    }
    self->ax = ax;
    self->ay = ay;
}

/* --------------------------------------------------------------------------
 * UI 根节点
 * -------------------------------------------------------------------------- */
static void ui_release(my_object* self) {
    my_ui* ui = MY_CONTAINER_OF(self, my_ui, base.base);

    /* 正常情况下场景树先销毁子控件，这里的循环只是兜底，避免链表悬垂 */
    while (!my_list_empty(&ui->widgets)) {
        my_ui_widget* widget = MY_CONTAINER_OF(ui->widgets.next, my_ui_widget, link);
        my_ui_widget_unlink(widget);
    }
    my_object_free(self);
}

static const my_object_ops g_ui_ops = {
    "my_ui",
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render */
    ui_release,
    NULL,               /* event */
};

int my_ui_valid(const my_ui* self) {
    return self != NULL && self->magic == MY_UI_MAGIC;
}

my_ui* my_ui_new(my_window* window) {
    my_ui* self;

    if (!my_window_valid(window)) {
        return NULL;
    }
    self = (my_ui*)calloc(1, sizeof(*self));
    if (self == NULL) {
        SDL_SetError("my_ui_new: out of memory");
        return NULL;
    }
    if (my_game_obj_init(&self->base, &g_ui_ops, "ui", 0.0, 0.0) != MY_OK) {
        free(self);
        SDL_SetError("my_ui_new: out of memory");
        return NULL;
    }

    self->window = window;
    my_list_init(&self->widgets);
    self->magic = MY_UI_MAGIC;

    my_game_obj_set_z(&self->base, 1000.0);
    my_game_obj_set_pickable(&self->base, 0);

    if (my_game_obj_add_child((my_game_obj*)window, &self->base) != MY_OK) {
        my_object_destroy(&self->base.base);
        SDL_SetError("my_ui_new: cannot attach to window");
        return NULL;
    }
    return self;
}

void my_ui_destroy(my_ui* self) {
    if (my_ui_valid(self)) {
        my_object_destroy(&self->base.base);
    }
}

void my_ui_update(my_ui* self) {
    my_list_head* node;

    if (!my_ui_valid(self) || !my_window_valid(self->window)) {
        return;
    }
    node = self->widgets.next;
    while (node != &self->widgets) {
        my_ui_widget* widget = MY_CONTAINER_OF(node, my_ui_widget, link);

        node = node->next;
        if (widget->sync != NULL) {
            widget->sync(widget);
        }
    }
}

/* --------------------------------------------------------------------------
 * UI 控件公共部分
 * -------------------------------------------------------------------------- */
int my_ui_widget_init(my_ui_widget* self, my_ui* ui,
                      const my_object_ops* ops, const char* name,
                      void (*sync)(my_ui_widget* self)) {
    if (self == NULL || !my_ui_valid(ui) || ops == NULL) {
        return MY_EINVAL;
    }
    if (my_game_obj_init(&self->base, ops, name, 0.0, 0.0) != MY_OK) {
        free(self);                     /* 构造函数尚未建立任何派生资源 */
        return MY_ENOMEM;
    }

    self->ui = ui;
    self->sync = sync;
    self->magic = MY_UI_WIDGET_MAGIC;
    my_list_init(&self->link);
    self->rect.x = 0.0;
    self->rect.y = 0.0;
    self->rect.w = 0.0;
    self->rect.h = 0.0;
    self->rect.ax = 0.0;
    self->rect.ay = 0.0;

    if (my_game_obj_add_child(&ui->base, &self->base) != MY_OK) {
        self->ui = NULL;
        my_object_free(&self->base.base);
        return MY_EINVAL;
    }
    ui_list_add_tail(&self->link, &ui->widgets);
    return MY_OK;
}

int my_ui_widget_valid(const my_ui_widget* self) {
    return self != NULL && self->magic == MY_UI_WIDGET_MAGIC;
}

void my_ui_widget_unlink(my_ui_widget* self) {
    if (self == NULL || self->ui == NULL) {
        return;
    }
    ui_list_del(&self->link);
    self->ui = NULL;
}

int my_ui_widget_apply(my_ui_widget* self, double pixel_w, double pixel_h) {
    my_ui* ui;
    my_window* window;
    double ppm;
    double width;
    double height;
    double left;
    double top;
    double world_x;
    double world_y;
    double world_w;
    double world_h;

    if (self == NULL || self->ui == NULL || !my_ui_valid(self->ui)) {
        return 0;
    }
    ui = self->ui;
    window = ui->window;
    if (!my_window_valid(window)) {
        return 0;
    }
    ppm = my_window_ppm(window);
    if (ppm <= 0.0) {
        return 0;
    }

    if (pixel_w <= 0.0) {
        pixel_w = self->rect.w;
    }
    if (pixel_h <= 0.0) {
        pixel_h = self->rect.h;
    }
    if (pixel_w < 0.0) {
        pixel_w = 0.0;
    }
    if (pixel_h < 0.0) {
        pixel_h = 0.0;
    }

    width = (double)window->pixel_width;
    height = (double)window->pixel_height;
    left = (width - pixel_w) * self->rect.ax + self->rect.x;
    top = (height - pixel_h) * self->rect.ay + self->rect.y;

    world_x = left / ppm;
    world_y = (height - top) / ppm;
    world_w = pixel_w / ppm;
    world_h = pixel_h / ppm;

    if (fabs(self->base.anchor_x) > MY_UI_LAYOUT_EPSILON ||
        fabs(self->base.anchor_y - 1.0) > MY_UI_LAYOUT_EPSILON) {
        my_game_obj_set_anchor(&self->base, 0.0, 1.0);
    }
    if (fabs(self->base.width - world_w) > MY_UI_LAYOUT_EPSILON ||
        fabs(self->base.height - world_h) > MY_UI_LAYOUT_EPSILON) {
        my_game_obj_set_size(&self->base, world_w, world_h);
    }
    if (fabs(self->base.x - world_x) > MY_UI_LAYOUT_EPSILON ||
        fabs(self->base.y - world_y) > MY_UI_LAYOUT_EPSILON) {
        my_game_obj_set_position(&self->base, world_x, world_y);
    }
    return 1;
}

void my_ui_widget_refresh(my_ui_widget* self) {
    if (self == NULL) {
        return;
    }
    if (self->sync != NULL) {
        self->sync(self);
    } else {
        (void)my_ui_widget_apply(self, self->rect.w, self->rect.h);
    }
}

void my_ui_widget_set_rect(my_ui_widget* self, double x, double y,
                           double w, double h) {
    if (self == NULL) {
        return;
    }
    my_ui_rect_init(&self->rect, x, y, w, h);
    my_ui_widget_refresh(self);
}

void my_ui_widget_set_anchor(my_ui_widget* self, double ax, double ay) {
    if (self == NULL) {
        return;
    }
    self->rect.ax = ax;
    self->rect.ay = ay;
    my_ui_widget_refresh(self);
}

/* --------------------------------------------------------------------------
 * 面板
 * -------------------------------------------------------------------------- */
static void panel_sync(my_ui_widget* self) {
    my_ui_panel* panel = MY_CONTAINER_OF(self, my_ui_panel, base);

    (void)my_ui_widget_apply(&panel->base, panel->base.rect.w, panel->base.rect.h);
}

static void panel_release(my_object* self) {
    my_ui_widget* widget = MY_CONTAINER_OF(self, my_ui_widget, base.base);
    my_ui_panel* panel = MY_CONTAINER_OF(widget, my_ui_panel, base);

    my_ui_widget_unlink(&panel->base);
    my_object_free(self);
}

static const my_object_ops g_panel_ops = {
    "my_ui_panel",
    NULL,
    NULL,
    NULL,
    panel_release,
    NULL,
};

int my_ui_panel_valid(const my_ui_panel* self) {
    return self != NULL && self->magic == MY_UI_PANEL_MAGIC;
}

my_ui_panel* my_ui_panel_new(my_ui* ui, double x, double y, double w, double h,
                             double r, double g, double b, double a) {
    my_ui_panel* self = (my_ui_panel*)calloc(1, sizeof(*self));

    if (self == NULL) {
        return NULL;
    }
    if (my_ui_widget_init(&self->base, ui, &g_panel_ops, "ui.panel",
                          panel_sync) != MY_OK) {
        return NULL;                    /* init 失败时已释放 self */
    }
    self->magic = MY_UI_PANEL_MAGIC;
    self->base.rect.x = x;
    self->base.rect.y = y;
    self->base.rect.w = w;
    self->base.rect.h = h;

    my_game_obj_set_z(&self->base.base, 0.0);
    my_game_obj_set_pickable(&self->base.base, 0);
    my_game_obj_set_color(&self->base.base, r, g, b, a);
    panel_sync(&self->base);
    return self;
}

void my_ui_panel_set_color(my_ui_panel* self, double r, double g, double b,
                           double a) {
    if (my_ui_panel_valid(self)) {
        my_game_obj_set_color(&self->base.base, r, g, b, a);
    }
}
