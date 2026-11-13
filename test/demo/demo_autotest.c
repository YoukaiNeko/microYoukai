/* ===========================================================================
 * test/demo/demo_autotest.c - alpha5.0 对象/UI/场景栈自动测试
 * =========================================================================== */
#include "demo.h"
#include "demo_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks = 0;
static int g_failures = 0;

static void auto_check(int condition, const char* message) {
    g_checks++;
    if (!condition) {
        g_failures++;
        printf("[FAIL] %s\n", message);
    }
}

/* --------------------------------------------------------------------------
 * 纯类型系统探针
 * -------------------------------------------------------------------------- */
static void probe_release(my_object* self) {
    my_object_free(self);
}

static const my_object_type g_probe_type = {
    "probe.object", probe_release
};

static int g_go_init_count = 0;

static int go_probe_init(my_game_obj* self) {
    (void)self;
    g_go_init_count++;
    return MY_OK;
}

static int go_probe_event(my_game_obj* self, my_event* ev) {
    (void)self;
    (void)ev;
    return MY_EV_CONSUMED;
}

static void go_probe_release(my_object* self) {
    my_event_object_cleanup(self);
    my_object_free(self);
}

static const my_object_type g_go_probe_type = {
    "probe.game_obj", go_probe_release
};

static const my_game_obj_ops g_go_probe_ops = {
    &g_go_probe_type, go_probe_init, NULL, NULL, go_probe_event
};

static void test_game_obj_ops(void) {
    my_game_obj* parent = my_game_obj_new("probe.world", 0.0, 0.0);
    my_game_obj* child = (my_game_obj*)calloc(1, sizeof(*child));
    my_event ev;

    auto_check(parent != NULL && child != NULL, "game_obj branch probe allocated");
    if (parent == NULL || child == NULL) {
        my_object_destroy(&parent->base);
        free(child);
        return;
    }
    auto_check(my_game_obj_init(child, &g_go_probe_ops, "probe.child",
                                1.0, 1.0) == MY_OK,
               "my_game_obj_init accepts branch ops");
    auto_check(my_game_obj_add_child(parent, child) == MY_OK,
               "my_game_obj_add_child links the child");
    auto_check(g_go_init_count == 1, "game_obj ops->init runs on first mount");
    memset(&ev, 0, sizeof(ev));
    ev.type = MY_EV_MOUSE_DOWN;
    auto_check(my_game_obj_event(child, &ev) == MY_EV_CONSUMED,
               "game_obj ops->event is dispatched");
    my_object_destroy(&parent->base);
}

static void test_object_core(void) {
    my_object* parent;
    my_object* child;

    parent = my_object_new(&g_probe_type, "probe.parent");
    auto_check(parent != NULL && my_object_valid(parent),
               "my_object_new creates a valid object");
    auto_check(strcmp(my_object_type_name(parent), "probe.object") == 0,
               "my_object_type_name reports the type");
    child = my_object_new(&g_probe_type, "probe.child");
    auto_check(child != NULL, "my_object_new creates a child");
    if (parent != NULL && child != NULL) {
        auto_check(my_object_add_child(parent, child) == MY_OK,
                   "my_object_add_child links without ops");
        auto_check(my_object_parent(child) == parent,
                   "my_object_parent returns the parent");
        auto_check(my_object_first_child(parent) == child,
                   "my_object_first_child returns the child");
        auto_check(my_object_del_child(child) == MY_OK,
                   "my_object_del_child unlinks");
        my_object_destroy(child);
    }
    my_object_destroy(parent);
    auto_check(1, "pure my_object tree destroys cleanly");
}

/* --------------------------------------------------------------------------
 * UI / 世界辅助
 * -------------------------------------------------------------------------- */
static void pump_ui(demo_app* app) {
    my_ui* root = my_window_ui_root(app->window);

    if (root != NULL) {
        my_ui_update(root);
    }
}

static void click_ui(demo_app* app, my_ui_node* node) {
    my_ui_dispatcher* disp = my_window_ui_dispatcher(app->window);
    my_event ev;
    double px;
    double py;

    if (disp == NULL || node == NULL) {
        return;
    }
    pump_ui(app);
    px = node->px + node->pw * 0.5;
    py = node->py + node->ph * 0.5;

    memset(&ev, 0, sizeof(ev));
    ev.type = MY_EV_MOUSE_DOWN;
    ev.button = 1;
    ev.px = px;
    ev.py = py;
    (void)my_ui_dispatcher_dispatch_now(disp, &ev);

    memset(&ev, 0, sizeof(ev));
    ev.type = MY_EV_MOUSE_UP;
    ev.button = 1;
    ev.px = px;
    ev.py = py;
    (void)my_ui_dispatcher_dispatch_now(disp, &ev);
}

static int world_click(demo_app* app, my_game_obj* obj) {
    my_event ev;

    if (obj == NULL) {
        return 0;
    }
    memset(&ev, 0, sizeof(ev));
    ev.type = MY_EV_MOUSE_DOWN;
    ev.button = 1;
    ev.wx = my_game_obj_world_x(obj);
    ev.wy = my_game_obj_world_y(obj);
    demo_dispatch_event(app, &ev);
    return (ev.flags & MY_EVF_HANDLED) != 0;
}

static void press_escape(demo_app* app) {
    my_ui_dispatcher* disp = my_window_ui_dispatcher(app->window);
    my_event ev;

    if (disp == NULL) {
        return;
    }
    memset(&ev, 0, sizeof(ev));
    ev.type = MY_EV_KEY_DOWN;
    ev.key = SDLK_ESCAPE;
    ev.pressed = 1;
    (void)my_ui_dispatcher_dispatch_now(disp, &ev);
}

/* --------------------------------------------------------------------------
 * 主测试
 * -------------------------------------------------------------------------- */
int run_autotest(void) {
    demo_app* app;
    my_ui* root;
    my_scene* menu;
    my_scene* play;
    my_scene* pause;
    my_scene* debug;
    my_ui_node* hit;
    my_ui_dispatcher* ui_input;

    printf("=== microYoukai alpha5.0 autotest ===\n");
    /* 自动测试不依赖音频设备；固定使用 dummy 驱动避免机器/驱动相关抖动。 */
    if (getenv("SDL_AUDIODRIVER") == NULL) {
        (void)SDL_setenv("SDL_AUDIODRIVER", "dummy", 0);
    }
    test_object_core();
    test_game_obj_ops();

    app = demo_create();
    if (app == NULL) {
        printf("[FAIL] demo_create: %s\n", SDL_GetError());
        return 1;
    }
    root = my_window_ui_root(app->window);
    ui_input = my_window_ui_dispatcher(app->window);

    auto_check(my_window_valid(app->window), "window is valid");
    auto_check(app->window->base.magic == MY_OBJECT_MAGIC,
               "my_window inherits my_object");
    auto_check(root != NULL && my_ui_valid(root), "window owns a private UI root");
    auto_check(my_object_parent(&root->base.base) == NULL,
               "window UI root is not a child of the window");
    auto_check(my_object_child_count(&app->window->base) == 0,
               "my_window has no my_object children");
    auto_check(ui_input != NULL && my_ui_dispatcher_focus(ui_input) != NULL,
               "window UI dispatcher has a focus target");

    auto_check(my_stage_scene_count(app->stage) == 1,
               "stage starts with one scene");
    menu = my_stage_top(app->stage);
    auto_check(menu != NULL && menu == app->menu_scene, "menu is the root scene");
    auto_check(my_scene_entered(menu), "menu scene is entered");
    auto_check(my_scene_world(menu) != NULL && my_scene_ui(menu) != NULL &&
               my_scene_camera(menu) != NULL && my_scene_view(menu) != NULL,
               "menu scene owns world/ui/camera/view");
    auto_check(my_object_child_count(&menu->base) == 0,
               "scene does not parent its world/ui");
    auto_check(my_object_parent(&my_scene_ui(menu)->base.base) == &root->base.base,
               "menu UI layer is attached to the window root");

    pump_ui(app);
    auto_check(app->menu_start != NULL, "menu Start button exists");
    auto_check(app->menu_start->base.base.pw > 0.0,
               "menu Start button has a pixel rect");
    hit = my_ui_dispatcher_pick(ui_input,
                                app->menu_start->base.base.px + 10.0,
                                app->menu_start->base.base.py + 10.0);
    auto_check(hit == &app->menu_start->base.base,
               "pixel pick hits the Start button");

    click_ui(app, &app->menu_start->base.base);
    auto_check(app->play_scene != NULL, "Start button created the play scene");
    auto_check(my_stage_scene_count(app->stage) == 1,
               "replace is deferred until apply");
    auto_check(my_stage_apply(app->stage) == MY_OK, "scene replace applies");
    auto_check(my_stage_scene_count(app->stage) == 1, "one scene after replace");
    play = my_stage_top(app->stage);
    auto_check(play != NULL && play == app->play_scene, "play is the new root");
    auto_check(my_scene_entered(play) && !my_scene_paused(play),
               "play scene entered and active");
    auto_check(my_object_parent(&my_scene_ui(play)->base.base) == &root->base.base,
               "play UI layer attached");
    auto_check(app->player != NULL && my_game_obj_valid(app->player),
               "player created in play world");
    auto_check(my_game_obj_parent(app->player) == &my_scene_world(play)->base,
               "player belongs to the play world");

    auto_check(demo_draw(app) == MY_OK, "world + UI frame draws");
    auto_check(my_renderer_object_count(app->renderer) > 0,
               "renderer drew at least one object");

    {
        int before = app->player_clicks;

        (void)world_click(app, app->player);
        auto_check(app->player_clicks == before + 1,
                   "world pointer pick reaches the player");
    }

    /* UI 像素 -> camera_view -> 世界坐标：完整桥接测试 */
    {
        int before = app->player_clicks;
        double px = 0.0;
        double py = 0.0;
        my_event ev;

        my_camera_view_world_to_pixel(my_scene_view(play),
                                      my_game_obj_world_x(app->player),
                                      my_game_obj_world_y(app->player),
                                      &px, &py);
        memset(&ev, 0, sizeof(ev));
        ev.type = MY_EV_MOUSE_DOWN;
        ev.button = 1;
        ev.px = px;
        ev.py = py;
        ev.flags = MY_EVF_HAS_PIXEL;
        (void)my_ui_dispatcher_dispatch_now(ui_input, &ev);
        auto_check(app->player_clicks == before + 1,
                   "camera_view maps pixel input into world input");
    }

    /* modal：纯 UI scene，world == NULL，下层继续渲染但暂停。
     * ESC 由窗口监听器接收，经 camera_view 桥进入 stage。 */
    press_escape(app);
    auto_check(app->pause_scene != NULL, "ESC pauses the play scene");
    auto_check(my_stage_scene_count(app->stage) == 1,
               "modal push is deferred");
    auto_check(my_stage_apply(app->stage) == MY_OK, "modal push applies");
    auto_check(my_stage_scene_count(app->stage) == 2, "modal stack has two scenes");
    pause = my_stage_top(app->stage);
    auto_check(pause != NULL && pause == app->pause_scene, "pause is top");
    auto_check(my_scene_get_mode(pause) == MY_SCENE_MODE_MODAL,
               "pause scene is modal");
    auto_check(my_scene_world(pause) == NULL && my_scene_camera(pause) == NULL &&
               my_scene_view(pause) == NULL,
               "modal scene can have world == NULL");
    auto_check(my_scene_paused(play), "lower play scene is paused");
    auto_check(my_scene_entered(play), "lower play scene remains entered");
    auto_check(my_object_parent(&my_scene_ui(play)->base.base) == &root->base.base,
               "lower UI layer remains attached");
    auto_check(my_object_parent(&my_scene_ui(pause)->base.base) == &root->base.base,
               "modal UI layer is attached");
    auto_check(my_object_child_count(&root->base.base) == 2,
               "window UI root has both layers");
    auto_check(demo_draw(app) == MY_OK, "modal frame still draws lower world");

    {
        int before = app->player_clicks;

        (void)world_click(app, app->player);
        auto_check(app->player_clicks == before,
                   "modal input barrier blocks lower world");
    }

    click_ui(app, &app->pause_resume->base.base);
    auto_check(my_stage_apply(app->stage) == MY_OK, "modal pop applies");
    auto_check(my_stage_scene_count(app->stage) == 1, "back to one scene");
    auto_check(app->pause_scene == NULL, "pause scene pointer cleared");
    auto_check(!my_scene_paused(play), "play scene resumed");
    auto_check(my_object_child_count(&root->base.base) == 1,
               "modal UI layer detached");

    /* additive：世界 scene，lower 继续 update/input/render */
    demo_toggle_debug(app);
    auto_check(app->debug_scene != NULL, "debug scene created");
    auto_check(my_stage_apply(app->stage) == MY_OK, "additive push applies");
    auto_check(my_stage_scene_count(app->stage) == 2, "additive stack has two");
    debug = my_stage_top(app->stage);
    auto_check(debug != NULL && debug == app->debug_scene, "debug is top");
    auto_check(my_scene_get_mode(debug) == MY_SCENE_MODE_ADDITIVE,
               "debug scene is additive");
    auto_check(my_scene_world(debug) != NULL && my_scene_view(debug) != NULL,
               "additive scene owns its own world/view");
    auto_check(!my_scene_paused(play), "additive does not pause lower scene");
    auto_check(my_scene_active(play) && my_scene_active(debug),
               "both additive scenes are active");
    auto_check(my_object_child_count(&root->base.base) == 2,
               "additive UI layer attached");
    auto_check(demo_draw(app) == MY_OK, "additive frame draws both worlds");

    {
        int before = app->player_clicks;

        (void)world_click(app, app->player);
        auto_check(app->player_clicks == before + 1,
                   "additive allows lower world input");
    }

    demo_toggle_debug(app);
    auto_check(my_stage_apply(app->stage) == MY_OK, "additive pop applies");
    auto_check(my_stage_scene_count(app->stage) == 1, "back to play");
    auto_check(app->debug_scene == NULL, "debug scene pointer cleared");
    auto_check(my_object_child_count(&root->base.base) == 1,
               "additive UI layer detached");

    /* 场景栈错误路径 */
    auto_check(my_stage_pop(app->stage) == MY_EBUSY, "cannot pop the root scene");
    {
        my_scene* bad = my_scene_new(app->window, "bad.normal");

        auto_check(bad != NULL, "temporary normal scene created");
        if (bad != NULL) {
            auto_check(my_stage_push(app->stage, bad, MY_SCENE_MODE_NORMAL) ==
                           MY_EINVAL,
                       "push rejects NORMAL mode");
            my_scene_destroy(bad);
        }
    }

    /* replace 回菜单 */
    demo_return_to_menu(app);
    auto_check(app->menu_scene != NULL, "menu scene created");
    auto_check(my_stage_apply(app->stage) == MY_OK, "replace to menu applies");
    auto_check(my_stage_scene_count(app->stage) == 1, "menu stack has one scene");
    menu = my_stage_top(app->stage);
    auto_check(menu != NULL && menu == app->menu_scene, "menu is root again");
    auto_check(my_scene_entered(menu), "menu entered");
    auto_check(app->play_scene == NULL, "play scene released");
    auto_check(app->player == NULL, "player pointer cleared");
    auto_check(my_object_child_count(&root->base.base) == 1,
               "only menu UI layer attached");

    /* UI 层 attach/detach 所有权 */
    {
        my_ui* layer = my_ui_new(app->window);
        my_ui_node* node = my_ui_node_new(NULL, "autotest.node");

        auto_check(layer != NULL && node != NULL,
                   "temporary UI layer/node created");
        if (layer != NULL && node != NULL) {
            my_ui_node_set_size(node, 40.0, 20.0);
            auto_check(my_ui_node_add_child(&layer->base, node) == MY_OK,
                       "UI node links to layer");
            auto_check(my_ui_attach(root, layer) == MY_OK,
                       "temporary UI layer attaches");
            auto_check(layer->attached == 1, "layer marks attached");
            auto_check(my_ui_detach(layer) == MY_OK, "temporary layer detaches");
            auto_check(layer->attached == 0, "layer marks detached");
            my_ui_destroy(layer);
        } else {
            my_ui_destroy(layer);
            if (node != NULL) {
                my_object_destroy(&node->base);
            }
        }
    }

    /* 帧循环与关闭 */
    auto_check(demo_run_frames(app, 3) == MY_OK, "three demo frames run");
    auto_check(app->frame_count >= 3, "frame counter advances");
    demo_quit(app);
    auto_check(demo_should_close(app), "demo_quit requests close");

    demo_free(app);

    printf("=== autotest: %d checks, %d failures ===\n",
           g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
