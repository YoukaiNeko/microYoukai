/* ===========================================================================
 * src/my_camera_view.c —— 相机显示区域：UI 矩形 + 世界坐标映射 + 事件转发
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
    my_ui_widget_unlink(&view->base);
    my_camera_put(view->camera);
    view->camera = NULL;
    my_scene_put(view->scene);
    view->scene = NULL;
    my_object_free(self);
}

static int camera_view_event(my_object* self, my_event* ev);

static const my_object_ops g_camera_view_ops = {
    "my_camera_view",
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render：由 renderer 的 camera pass 绘制 scene */
    camera_view_release,
    camera_view_event,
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
    double ppm;

    if (!my_camera_view_valid(view) || view->base.ui == NULL) {
        return;
    }
    window = view->base.ui->window;
    if (!my_window_valid(window)) {
        return;
    }

    if (view->fullscreen) {
        /* 全屏显示区域忽略 x/y/w/h，始终覆盖整个窗口。
         * 不把 rect 本身改成 0：关掉 fullscreen 时还要恢复原布局。 */
        double save_x = view->base.rect.x;
        double save_y = view->base.rect.y;
        double save_ax = view->base.rect.ax;
        double save_ay = view->base.rect.ay;

        view->base.rect.x = 0.0;
        view->base.rect.y = 0.0;
        view->base.rect.ax = 0.0;
        view->base.rect.ay = 0.0;
        (void)my_ui_widget_apply(&view->base, (double)window->pixel_width,
                                 (double)window->pixel_height);
        view->base.rect.x = save_x;
        view->base.rect.y = save_y;
        view->base.rect.ax = save_ax;
        view->base.rect.ay = save_ay;
    } else {
        (void)my_ui_widget_apply(&view->base, view->base.rect.w,
                                 view->base.rect.h);
    }

    ppm = my_window_ppm(window);
    if (ppm <= 0.0) {
        view->px = view->py = view->pw = view->ph = 0.0;
        return;
    }

    /* my_ui_widget_apply 统一把锚点设成 (0,1)：base.y 是矩形上边缘。 */
    view->px = view->base.base.x * ppm;
    view->py = (double)window->pixel_height - view->base.base.y * ppm;
    view->pw = view->base.base.width * ppm;
    view->ph = view->base.base.height * ppm;
}

void my_camera_view_refresh(my_camera_view* self) {
    if (my_camera_view_valid(self)) {
        camera_view_sync(&self->base);
    }
}

/* 全屏 view 在 resize 后可能还没来得及 my_ui_update；
 * 坐标换算和事件转发前补一次，避免用旧矩形。 */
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
    if (fabs(self->pw - (double)window->pixel_width) > 0.5 ||
        fabs(self->ph - (double)window->pixel_height) > 0.5) {
        camera_view_sync(&self->base);
    }
}

/* 窗口失焦或指针离开窗口时，scene 里可能还留着 hover/pressed；
 * 不清掉的话，下次回来会继续拖一个已经不该拖的对象。 */
static int camera_view_window_event(my_object* self, my_event* ev,
                                    void* userdata) {
    my_camera_view* view = (my_camera_view*)userdata;

    (void)self;
    if (!my_camera_view_valid(view) || !my_scene_valid(view->scene)) {
        return MY_EV_CONTINUE;
    }
    if (ev->type == MY_EV_FOCUS_OUT || ev->type == MY_EV_WINDOW_LEAVE) {
        my_dispatcher_clear_pointer(my_scene_dispatcher(view->scene));
        if (ev->type == MY_EV_FOCUS_OUT) {
            my_dispatcher_set_focus(my_scene_dispatcher(view->scene), NULL);
        }
    }
    return MY_EV_CONTINUE;
}

my_camera_view* my_camera_view_new(my_ui* ui, my_camera* camera,
                                   my_scene* scene,
                                   double x, double y, double w, double h) {
    my_camera_view* self;

    if (!my_ui_valid(ui) || !my_camera_valid(camera) ||
        !my_scene_valid(scene)) {
        SDL_SetError("my_camera_view_new: invalid ui/camera/scene");
        return NULL;
    }
    self = (my_camera_view*)calloc(1, sizeof(*self));
    if (self == NULL) {
        return NULL;
    }
    if (my_ui_widget_init(&self->base, ui, &g_camera_view_ops,
                          "camera.view", camera_view_sync) != MY_OK) {
        return NULL;                    /* init 失败时已释放 self */
    }

    self->camera = camera;
    self->scene = scene;
    my_camera_get(camera);
    my_scene_get(scene);
    self->fullscreen = 0;
    self->px = x;
    self->py = y;
    self->pw = w;
    self->ph = h;
    self->magic = MY_CAMERA_VIEW_MAGIC;

    self->base.rect.x = x;
    self->base.rect.y = y;
    self->base.rect.w = w;
    self->base.rect.h = h;
    self->base.rect.ax = 0.0;
    self->base.rect.ay = 0.0;

    /* 相机区域是透明命中面：不画东西，但必须接住指针 */
    my_game_obj_set_color(&self->base.base, 0.0, 0.0, 0.0, 0.0);
    my_game_obj_set_pickable(&self->base.base, 1);
    my_game_obj_set_z(&self->base.base, MY_CAMERA_VIEW_Z);

    self->window_listener = my_object_listen(
        &ui->window->base.base,
        MY_EV_MASK(MY_EV_FOCUS_OUT) | MY_EV_MASK(MY_EV_WINDOW_LEAVE),
        -500, camera_view_window_event, self);

    camera_view_sync(&self->base);
    return self;
}

my_camera_view* my_camera_view_new_fullscreen(my_ui* ui, my_camera* camera,
                                               my_scene* scene) {
    my_camera_view* self = my_camera_view_new(ui, camera, scene,
                                               0.0, 0.0, 0.0, 0.0);

    if (self != NULL) {
        self->fullscreen = 1;
        camera_view_sync(&self->base);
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

my_scene* my_camera_view_scene(my_camera_view* self) {
    return my_camera_view_valid(self) ? self->scene : NULL;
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

void my_camera_view_set_scene(my_camera_view* self, my_scene* scene) {
    if (!my_camera_view_valid(self) || !my_scene_valid(scene) ||
        self->scene == scene) {
        return;
    }
    my_scene_get(scene);
    my_scene_put(self->scene);
    self->scene = scene;
}

void my_camera_view_set_rect(my_camera_view* self, double x, double y,
                             double w, double h) {
    if (!my_camera_view_valid(self)) {
        return;
    }
    self->fullscreen = 0;
    self->base.rect.x = x;
    self->base.rect.y = y;
    self->base.rect.w = w;
    self->base.rect.h = h;
    my_camera_view_refresh(self);
}

void my_camera_view_set_anchor(my_camera_view* self, double ax, double ay) {
    if (my_camera_view_valid(self)) {
        self->fullscreen = 0;
        self->base.rect.ax = ax;
        self->base.rect.ay = ay;
        my_camera_view_refresh(self);
    }
}

void my_camera_view_set_fullscreen(my_camera_view* self, int on) {
    if (!my_camera_view_valid(self)) {
        return;
    }
    if (self->fullscreen && on == 0 && self->base.ui != NULL &&
        my_window_valid(self->base.ui->window) &&
        (self->base.rect.w <= 0.0 || self->base.rect.h <= 0.0)) {
        /* 从 fullscreen 关掉时没有显式矩形，就保留当前窗口大小 */
        self->base.rect.x = 0.0;
        self->base.rect.y = 0.0;
        self->base.rect.w = (double)self->base.ui->window->pixel_width;
        self->base.rect.h = (double)self->base.ui->window->pixel_height;
        self->base.rect.ax = 0.0;
        self->base.rect.ay = 0.0;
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
    if (px != NULL) *px = self->px;
    if (py != NULL) *py = self->py;
    if (pw != NULL) *pw = self->pw;
    if (ph != NULL) *ph = self->ph;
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
    if (self->pw <= 0.0 || self->ph <= 0.0 ||
        !my_camera_valid(self->camera)) {
        if (wx != NULL) *wx = 0.0;
        if (wy != NULL) *wy = 0.0;
        return;
    }
    camera = self->camera;
    visible_h = my_camera_view_height(camera);
    visible_w = visible_h * self->pw / self->ph;

    vx = ((px - self->px) / self->pw - 0.5) * visible_w;
    vy = (0.5 - (py - self->py) / self->ph) * visible_h;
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
    if (self->pw <= 0.0 || self->ph <= 0.0 ||
        !my_camera_valid(self->camera)) {
        if (px != NULL) *px = 0.0;
        if (py != NULL) *py = 0.0;
        return;
    }
    camera = self->camera;
    visible_h = my_camera_view_height(camera);
    visible_w = visible_h * self->pw / self->ph;
    my_camera_world_to_view(camera, wx, wy, &vx, &vy);

    if (px != NULL) {
        *px = self->px + (vx / visible_w + 0.5) * self->pw;
    }
    if (py != NULL) {
        *py = self->py + (0.5 - vy / visible_h) * self->ph;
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
    my_camera_view_pixel_to_world(self, self->px, self->py, &ax, &ay);
    my_camera_view_pixel_to_world(self, self->px + self->pw, self->py,
                                  &bx, &by);
    my_camera_view_pixel_to_world(self, self->px, self->py + self->ph,
                                  &cx, &cy);
    my_camera_view_pixel_to_world(self, self->px + self->pw,
                                  self->py + self->ph, &dx, &dy);

    if (x0 != NULL) *x0 = min4(ax, bx, cx, dx);
    if (y0 != NULL) *y0 = min4(ay, by, cy, dy);
    if (x1 != NULL) *x1 = max4(ax, bx, cx, dx);
    if (y1 != NULL) *y1 = max4(ay, by, cy, dy);
}

/* --------------------------------------------------------------------------
 * 网格 / 坐标轴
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
 * 事件：屏幕坐标已经由窗口换算成像素，这里转成世界坐标再进 scene
 * -------------------------------------------------------------------------- */
static void forward_to_scene(my_camera_view* view, my_event* ev, int type,
                             int map_pointer) {
    my_event copy = *ev;

    copy.type = type;
    copy.flags = 0;
    copy.target = NULL;
    if (map_pointer) {
        my_camera_view_pixel_to_world(view, ev->px, ev->py,
                                      &copy.wx, &copy.wy);
    }
    (void)my_scene_dispatch(view->scene, &copy);
}

static int camera_view_event(my_object* self, my_event* ev) {
    my_camera_view* view = MY_CONTAINER_OF(self, my_camera_view, base.base.base);

    if (!my_camera_view_valid(view) || !my_scene_valid(view->scene) ||
        !my_camera_valid(view->camera)) {
        return MY_EV_CONTINUE;
    }

    if (ev->type == MY_EV_MOUSE_ENTER) {
        /* 进入显示区域时先把指针位置换算成世界坐标，更新世界 hover */
        forward_to_scene(view, ev, MY_EV_MOUSE_MOVE, 1);
        return MY_EV_CONSUMED;
    }
    if (ev->type == MY_EV_MOUSE_LEAVE) {
        my_dispatcher_clear_hover(my_scene_dispatcher(view->scene));
        return MY_EV_CONSUMED;
    }
    if (is_pointer_event(ev->type)) {
        forward_to_scene(view, ev, ev->type, 1);
        return MY_EV_CONSUMED;
    }
    if (is_forwarded_key_event(ev->type)) {
        forward_to_scene(view, ev, ev->type, 0);
        return MY_EV_CONTINUE;          /* 让 ESC 等全局键继续冒泡到窗口 */
    }
    if (ev->type == MY_EV_FOCUS_OUT) {
        my_dispatcher_set_focus(my_scene_dispatcher(view->scene), NULL);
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
                                    self->px, self->py, self->pw, self->ph,
                                    clear);
}

int my_camera_view_draw_scene(my_camera_view* self, my_renderer* renderer) {
    if (!my_camera_view_valid(self) || !my_scene_valid(self->scene)) {
        return -MY_EINVAL;
    }
    return my_renderer_draw_scene(renderer, self->scene);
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
    count = my_camera_view_draw_scene(self, renderer);
    my_camera_view_end_render(self, renderer);
    return count;
}
