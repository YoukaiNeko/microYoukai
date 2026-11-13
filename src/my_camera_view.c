/* ===========================================================================
 * src/my_camera_view.c - 相机显示区域：像素布局、坐标映射、事件桥
 * =========================================================================== */
#include "game/my_camera_view.h"

#include "core/my_renderer.h"
#include "core/my_window.h"

#include <math.h>
#include <stdlib.h>

#define MY_CAMERA_VIEW_Z (-1000.0)

static void camera_view_sync(my_ui_widget* self);

static int is_pointer_event(int type) {
    return type == MY_EV_MOUSE_MOVE || type == MY_EV_MOUSE_DOWN ||
           type == MY_EV_MOUSE_UP || type == MY_EV_WHEEL;
}

static int is_forwarded_key_event(int type) {
    return type == MY_EV_KEY_DOWN || type == MY_EV_KEY_UP ||
           type == MY_EV_TEXT || type == MY_EV_GAMEPAD_BUTTON_DOWN ||
           type == MY_EV_GAMEPAD_BUTTON_UP || type == MY_EV_GAMEPAD_AXIS;
}

static void camera_view_release(my_object* self) {
    my_camera_view* view = MY_CONTAINER_OF(self, my_camera_view, base.base.base);

    if (view->window_listener != NULL) {
        my_object_unlisten(view->window_listener);
        view->window_listener = NULL;
    }
    my_camera_put(view->camera);
    view->camera = NULL;
    if (view->world != NULL) {
        my_object_put(&view->world->base.base);
    }
    view->world = NULL;
    view->world_input = NULL;
    my_ui_node_free(&view->base.base);
}

static const my_object_type g_camera_view_type = {
    "my_camera_view", camera_view_release
};

static int camera_view_event(my_ui_node* node, my_event* ev);

static const my_ui_node_ops g_camera_view_ops = {
    &g_camera_view_type, NULL, my_ui_widget_layout_node, camera_view_event
};

int my_camera_view_valid(const my_camera_view* self) {
    return self != NULL && self->magic == MY_CAMERA_VIEW_MAGIC;
}

/* --------------------------------------------------------------------------
 * 布局
 * -------------------------------------------------------------------------- */
static void camera_view_sync(my_ui_widget* self) {
    my_camera_view* view = MY_CONTAINER_OF(self, my_camera_view, base);
    my_window* window;

    if (!my_camera_view_valid(view) || view->base.ui == NULL) {
        return;
    }
    window = view->base.ui->window;
    if (!my_window_valid(window)) {
        return;
    }
    if (view->fullscreen) {
        view->base.base.rect.x = 0.0;
        view->base.base.rect.y = 0.0;
        view->base.base.rect.w = (double)window->pixel_width;
        view->base.base.rect.h = (double)window->pixel_height;
        view->base.base.rect.ax = 0.0;
        view->base.base.rect.ay = 0.0;
    }
}

void my_camera_view_refresh(my_camera_view* self) {
    if (my_camera_view_valid(self)) {
        my_ui_node_layout(&self->base.base);
    }
}

static void camera_view_ensure_layout(my_camera_view* self) {
    my_window* window;

    if (!my_camera_view_valid(self) || !self->fullscreen ||
        self->base.ui == NULL) {
        return;
    }
    window = self->base.ui->window;
    if (!my_window_valid(window)) {
        return;
    }
    if (fabs(self->base.base.pw - (double)window->pixel_width) > 0.5 ||
        fabs(self->base.base.ph - (double)window->pixel_height) > 0.5) {
        my_ui_node_layout(&self->base.base);
    }
}

static int camera_view_window_event(my_object* self, my_event* ev,
                                    void* userdata) {
    my_camera_view* view = (my_camera_view*)userdata;

    (void)self;
    if (!my_camera_view_valid(view)) {
        return MY_EV_CONTINUE;
    }
    if (ev->type == MY_EV_FOCUS_OUT || ev->type == MY_EV_WINDOW_LEAVE) {
        if (view->event_fn != NULL) {
            my_event copy = *ev;

            copy.flags = 0;
            copy.target = NULL;
            (void)view->event_fn(view, &copy, view->event_userdata);
        } else if (view->world_input != NULL) {
            my_dispatcher_clear_pointer(view->world_input);
            if (ev->type == MY_EV_FOCUS_OUT) {
                my_dispatcher_set_focus(view->world_input, NULL);
            }
        }
    }
    return MY_EV_CONTINUE;
}

my_camera_view* my_camera_view_new(my_ui* ui, my_camera* camera,
                                   my_world* world,
                                   double x, double y, double w, double h) {
    my_camera_view* self;

    if (!my_ui_valid(ui) || !my_camera_valid(camera)) {
        SDL_SetError("my_camera_view_new: invalid ui/camera");
        return NULL;
    }
    self = (my_camera_view*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    if (my_ui_widget_init(&self->base, ui, &g_camera_view_ops,
                          "camera.view", camera_view_sync) != MY_OK) {
        return NULL;
    }

    self->camera = camera;
    my_camera_get(camera);
    self->world = world;
    if (world != NULL) {
        my_object_get(&world->base.base);
    }
    self->fullscreen = 0;
    self->magic = MY_CAMERA_VIEW_MAGIC;

    self->base.base.rect.x = x;
    self->base.base.rect.y = y;
    self->base.base.rect.w = w;
    self->base.base.rect.h = h;
    self->base.base.rect.ax = 0.0;
    self->base.base.rect.ay = 0.0;

    my_ui_node_set_alpha(&self->base.base, 0.0);
    my_ui_node_set_pickable(&self->base.base, 1);
    my_ui_node_set_z(&self->base.base, MY_CAMERA_VIEW_Z);

    self->window_listener = my_object_listen(
        &ui->window->base,
        MY_EV_MASK(MY_EV_FOCUS_OUT) | MY_EV_MASK(MY_EV_WINDOW_LEAVE),
        -500, camera_view_window_event, self);

    my_ui_node_layout(&self->base.base);
    return self;
}

my_camera_view* my_camera_view_new_fullscreen(my_ui* ui, my_camera* camera,
                                               my_world* world) {
    my_camera_view* self = my_camera_view_new(ui, camera, world,
                                               0.0, 0.0, 0.0, 0.0);

    if (self != NULL) {
        self->fullscreen = 1;
        my_ui_node_layout(&self->base.base);
    }
    return self;
}

void my_camera_view_destroy(my_camera_view* self) {
    if (my_camera_view_valid(self)) {
        my_object_destroy(&self->base.base.base);
    }
}

my_camera* my_camera_view_camera(my_camera_view* self) {
    return my_camera_view_valid(self) ? self->camera : NULL;
}

my_world* my_camera_view_world(my_camera_view* self) {
    return my_camera_view_valid(self) ? self->world : NULL;
}

void my_camera_view_set_camera(my_camera_view* self, my_camera* camera) {
    if (!my_camera_view_valid(self) || !my_camera_valid(camera) ||
        self->camera == camera) {
        return;
    }
    my_camera_get(camera);
    my_camera_put(self->camera);
    self->camera = camera;
    my_camera_view_refresh(self);
}

void my_camera_view_set_world(my_camera_view* self, my_world* world) {
    if (!my_camera_view_valid(self) || self->world == world) {
        return;
    }
    if (world != NULL) {
        my_object_get(&world->base.base);
    }
    if (self->world != NULL) {
        my_object_put(&self->world->base.base);
    }
    self->world = world;
}

void my_camera_view_set_world_input(my_camera_view* self,
                                    my_dispatcher* dispatcher) {
    if (my_camera_view_valid(self)) {
        self->world_input = dispatcher;
    }
}

void my_camera_view_set_event_fn(my_camera_view* self,
                                 my_camera_view_event_fn fn, void* userdata) {
    if (my_camera_view_valid(self)) {
        self->event_fn = fn;
        self->event_userdata = fn != NULL ? userdata : NULL;
    }
}

my_camera_view_event_fn my_camera_view_get_event_fn(const my_camera_view* self) {
    return my_camera_view_valid(self) ? self->event_fn : NULL;
}

void my_camera_view_set_rect(my_camera_view* self, double x, double y,
                             double w, double h) {
    if (!my_camera_view_valid(self)) {
        return;
    }
    self->fullscreen = 0;
    self->base.base.rect.x = x;
    self->base.base.rect.y = y;
    self->base.base.rect.w = w;
    self->base.base.rect.h = h;
    my_camera_view_refresh(self);
}

void my_camera_view_set_anchor(my_camera_view* self, double ax, double ay) {
    if (my_camera_view_valid(self)) {
        self->fullscreen = 0;
        self->base.base.rect.ax = ax;
        self->base.base.rect.ay = ay;
        my_camera_view_refresh(self);
    }
}

void my_camera_view_set_fullscreen(my_camera_view* self, int on) {
    if (!my_camera_view_valid(self)) {
        return;
    }
    self->fullscreen = on != 0;
    my_camera_view_refresh(self);
}

void my_camera_view_pixel_rect(my_camera_view* self, double* px, double* py,
                               double* pw, double* ph) {
    if (!my_camera_view_valid(self)) {
        if (px != NULL) *px = 0.0;
        if (py != NULL) *py = 0.0;
        if (pw != NULL) *pw = 0.0;
        if (ph != NULL) *ph = 0.0;
        return;
    }
    camera_view_ensure_layout(self);
    if (px != NULL) *px = self->base.base.px;
    if (py != NULL) *py = self->base.base.py;
    if (pw != NULL) *pw = self->base.base.pw;
    if (ph != NULL) *ph = self->base.base.ph;
}

/* --------------------------------------------------------------------------
 * 屏幕 <-> 世界
 * -------------------------------------------------------------------------- */
void my_camera_view_pixel_to_world(my_camera_view* self, double px, double py,
                                   double* wx, double* wy) {
    my_camera* camera;
    double visible_h;
    double visible_w;
    double vx;
    double vy;

    if (!my_camera_view_valid(self)) {
        if (wx != NULL) *wx = 0.0;
        if (wy != NULL) *wy = 0.0;
        return;
    }
    camera_view_ensure_layout(self);
    if (self->base.base.pw <= 0.0 || self->base.base.ph <= 0.0 ||
        !my_camera_valid(self->camera)) {
        if (wx != NULL) *wx = 0.0;
        if (wy != NULL) *wy = 0.0;
        return;
    }
    camera = self->camera;
    visible_h = my_camera_view_height(camera);
    visible_w = visible_h * self->base.base.pw / self->base.base.ph;

    vx = ((px - self->base.base.px) / self->base.base.pw - 0.5) * visible_w;
    vy = (0.5 - (py - self->base.base.py) / self->base.base.ph) * visible_h;
    my_camera_view_to_world(camera, vx, vy, wx, wy);
}

void my_camera_view_world_to_pixel(my_camera_view* self, double wx, double wy,
                                   double* px, double* py) {
    my_camera* camera;
    double visible_h;
    double visible_w;
    double vx;
    double vy;

    if (!my_camera_view_valid(self)) {
        if (px != NULL) *px = 0.0;
        if (py != NULL) *py = 0.0;
        return;
    }
    camera_view_ensure_layout(self);
    if (self->base.base.pw <= 0.0 || self->base.base.ph <= 0.0 ||
        !my_camera_valid(self->camera)) {
        if (px != NULL) *px = 0.0;
        if (py != NULL) *py = 0.0;
        return;
    }
    camera = self->camera;
    visible_h = my_camera_view_height(camera);
    visible_w = visible_h * self->base.base.pw / self->base.base.ph;
    my_camera_world_to_view(camera, wx, wy, &vx, &vy);

    if (px != NULL) {
        *px = self->base.base.px +
              (vx / visible_w + 0.5) * self->base.base.pw;
    }
    if (py != NULL) {
        *py = self->base.base.py +
              (0.5 - vy / visible_h) * self->base.base.ph;
    }
}

static double min4(double a, double b, double c, double d) {
    double m = a;
    if (b < m) m = b;
    if (c < m) m = c;
    if (d < m) m = d;
    return m;
}

static double max4(double a, double b, double c, double d) {
    double m = a;
    if (b > m) m = b;
    if (c > m) m = c;
    if (d > m) m = d;
    return m;
}

void my_camera_view_visible_rect(my_camera_view* self, double* x0, double* y0,
                                 double* x1, double* y1) {
    double ax;
    double ay;
    double bx;
    double by;
    double cx;
    double cy;
    double dx;
    double dy;

    if (!my_camera_view_valid(self)) {
        if (x0 != NULL) *x0 = 0.0;
        if (y0 != NULL) *y0 = 0.0;
        if (x1 != NULL) *x1 = 0.0;
        if (y1 != NULL) *y1 = 0.0;
        return;
    }
    camera_view_ensure_layout(self);
    my_camera_view_pixel_to_world(self, self->base.base.px, self->base.base.py,
                                  &ax, &ay);
    my_camera_view_pixel_to_world(self, self->base.base.px + self->base.base.pw,
                                  self->base.base.py, &bx, &by);
    my_camera_view_pixel_to_world(self, self->base.base.px,
                                  self->base.base.py + self->base.base.ph,
                                  &cx, &cy);
    my_camera_view_pixel_to_world(self, self->base.base.px + self->base.base.pw,
                                  self->base.base.py + self->base.base.ph,
                                  &dx, &dy);
    if (x0 != NULL) *x0 = min4(ax, bx, cx, dx);
    if (y0 != NULL) *y0 = min4(ay, by, cy, dy);
    if (x1 != NULL) *x1 = max4(ax, bx, cx, dx);
    if (y1 != NULL) *y1 = max4(ay, by, cy, dy);
}

/* --------------------------------------------------------------------------
 * 网格/坐标轴
 * -------------------------------------------------------------------------- */
void my_camera_view_draw_grid(my_camera_view* self, my_renderer* renderer,
                              double spacing, double r, double g, double b,
                              double a) {
    double x0;
    double y0;
    double x1;
    double y1;
    double step;
    double lines[1024];
    int count = 0;
    int max_count = (int)(sizeof(lines) / sizeof(lines[0]));
    double x;
    double y;

    if (!my_camera_view_valid(self) || renderer == NULL) {
        return;
    }
    my_camera_view_visible_rect(self, &x0, &y0, &x1, &y1);
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    step = spacing > 0.0 ? spacing : 1.0;
    while ((x1 - x0) / step > 48.0 || (y1 - y0) / step > 48.0) {
        step *= 2.0;
    }
    for (x = floor(x0 / step) * step; x <= x1 && count + 4 <= max_count;
         x += step) {
        lines[count++] = x;
        lines[count++] = y0;
        lines[count++] = x;
        lines[count++] = y1;
    }
    for (y = floor(y0 / step) * step; y <= y1 && count + 4 <= max_count;
         y += step) {
        lines[count++] = x0;
        lines[count++] = y;
        lines[count++] = x1;
        lines[count++] = y;
    }
    if (count > 0) {
        my_renderer_draw_lines(renderer, lines, count / 2, r, g, b, a);
    }
}

void my_camera_view_draw_axes(my_camera_view* self, my_renderer* renderer) {
    double x0;
    double y0;
    double x1;
    double y1;
    double axis[4];

    if (!my_camera_view_valid(self) || renderer == NULL) {
        return;
    }
    my_camera_view_visible_rect(self, &x0, &y0, &x1, &y1);
    if (y0 <= 0.0 && y1 >= 0.0) {
        axis[0] = x0;
        axis[1] = 0.0;
        axis[2] = x1;
        axis[3] = 0.0;
        my_renderer_draw_lines(renderer, axis, 2, 0.80, 0.25, 0.25, 1.0);
    }
    if (x0 <= 0.0 && x1 >= 0.0) {
        axis[0] = 0.0;
        axis[1] = y0;
        axis[2] = 0.0;
        axis[3] = y1;
        my_renderer_draw_lines(renderer, axis, 2, 0.25, 0.75, 0.35, 1.0);
    }
}

/* --------------------------------------------------------------------------
 * 事件桥
 * -------------------------------------------------------------------------- */
static int forward_world(my_camera_view* view, my_event* ev, int type,
                         int map_pointer) {
    my_event copy = *ev;

    copy.type = type;
    copy.flags = ev->flags & MY_EVF_HAS_PIXEL;
    copy.target = NULL;
    if (map_pointer) {
        my_camera_view_pixel_to_world(view, ev->px, ev->py,
                                      &copy.wx, &copy.wy);
    }
    if (view->event_fn != NULL) {
        return view->event_fn(view, &copy, view->event_userdata);
    }
    if (view->world_input != NULL) {
        return my_dispatcher_dispatch_now(view->world_input, &copy);
    }
    return MY_EV_CONTINUE;
}

static int camera_view_event(my_ui_node* node, my_event* ev) {
    my_camera_view* view = MY_CONTAINER_OF(node, my_camera_view, base.base);
    int has_target;

    if (!my_camera_view_valid(view) || !my_camera_valid(view->camera)) {
        return MY_EV_CONTINUE;
    }
    has_target = view->event_fn != NULL || view->world_input != NULL;

    if (ev->type == MY_EV_MOUSE_ENTER) {
        if (has_target) {
            (void)forward_world(view, ev, MY_EV_MOUSE_MOVE, 1);
        }
        return MY_EV_CONSUMED;
    }
    if (ev->type == MY_EV_MOUSE_LEAVE) {
        if (view->event_fn != NULL) {
            (void)forward_world(view, ev, MY_EV_MOUSE_LEAVE, 0);
        } else if (view->world_input != NULL) {
            my_dispatcher_clear_hover(view->world_input);
        }
        return MY_EV_CONSUMED;
    }
    if (is_pointer_event(ev->type)) {
        if (has_target) {
            (void)forward_world(view, ev, ev->type, 1);
        }
        return MY_EV_CONSUMED;
    }
    if (is_forwarded_key_event(ev->type)) {
        if (has_target) {
            return forward_world(view, ev, ev->type, 0);
        }
        return MY_EV_CONTINUE;
    }
    if (ev->type == MY_EV_FOCUS_OUT) {
        if (view->event_fn != NULL) {
            (void)forward_world(view, ev, ev->type, 0);
        } else if (view->world_input != NULL) {
            my_dispatcher_set_focus(view->world_input, NULL);
        }
    }
    return MY_EV_CONTINUE;
}

/* --------------------------------------------------------------------------
 * 渲染
 * -------------------------------------------------------------------------- */
int my_camera_view_begin_render(my_camera_view* self, my_renderer* renderer,
                                int clear) {
    if (!my_camera_view_valid(self) || !my_camera_valid(self->camera)) {
        return -MY_EINVAL;
    }
    my_camera_view_refresh(self);
    return my_renderer_begin_camera(renderer, self->camera,
                                    self->base.base.px, self->base.base.py,
                                    self->base.base.pw, self->base.base.ph,
                                    clear);
}

int my_camera_view_draw_world(my_camera_view* self, my_renderer* renderer) {
    if (!my_camera_view_valid(self) || !my_world_valid(self->world)) {
        return -MY_EINVAL;
    }
    return my_renderer_draw_world(renderer, &self->world->base);
}

void my_camera_view_end_render(my_camera_view* self, my_renderer* renderer) {
    if (my_camera_view_valid(self)) {
        my_renderer_end_camera(renderer);
    }
}

int my_camera_view_draw(my_camera_view* self, my_renderer* renderer) {
    int count;

    if (my_camera_view_begin_render(self, renderer, 1) != MY_OK) {
        return -MY_EINVAL;
    }
    count = my_camera_view_draw_world(self, renderer);
    my_camera_view_end_render(self, renderer);
    return count;
}
