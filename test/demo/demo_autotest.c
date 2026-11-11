/* ===========================================================================
 * test/demo/demo_autotest.c - 场景栈、渲染、音频与输入的自动测试
 * =========================================================================== */
#include "demo_internal.h"

#include <SDL2/SDL_mixer.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ==========================================================================
 * 三、自动测试
 *
 * 覆盖范围：
 *   - 场景生命周期（enter/update/pause/resume/leave、幂等）
 *   - 根场景替换、延迟生效、栈顶/栈底/数量查询
 *   - modal：暂停下层 update、输入屏障、下层仍渲染
 *   - additive：并行 update、输入自上而下、消费后停止
 *   - 替换整个栈（modal 上的 Main Menu）、UI 按钮与场景切换联动
 *   - 相机跟随与截图
 * ========================================================================== */
static int auto_fail = 0;

static void auto_check(int cond, const char* name) {
    printf("[%s] %s\n", cond ? " OK " : "FAIL", name);
    if (!cond) {
        auto_fail++;
    }
}

static int auto_is_pot(int value) {
    return value > 0 && (value & (value - 1)) == 0;
}

typedef struct scene_probe {
    int id;
    int enter;
    int leave;
    int pause;
    int resume;
    int update;
    int key_events;
    int consume_key;
    int order[8];
    int order_count;
    double last_dt;
} scene_probe;

static void probe_enter(my_scene* self) {
    scene_probe* probe = (scene_probe*)my_scene_userdata(self);

    if (probe != NULL) {
        probe->enter++;
    }
}

static void probe_leave(my_scene* self) {
    scene_probe* probe = (scene_probe*)my_scene_userdata(self);

    if (probe != NULL) {
        probe->leave++;
    }
}

static void probe_pause(my_scene* self) {
    scene_probe* probe = (scene_probe*)my_scene_userdata(self);

    if (probe != NULL) {
        probe->pause++;
    }
}

static void probe_resume(my_scene* self) {
    scene_probe* probe = (scene_probe*)my_scene_userdata(self);

    if (probe != NULL) {
        probe->resume++;
    }
}

static void probe_update(my_scene* self, double dt) {
    scene_probe* probe = (scene_probe*)my_scene_userdata(self);

    if (probe != NULL) {
        probe->update++;
        probe->last_dt = dt;
    }
}

static int probe_key(my_object* self, my_event* ev, void* userdata) {
    scene_probe* probe = (scene_probe*)userdata;

    (void)self;
    (void)ev;
    if (probe != NULL) {
        probe->key_events++;
        if (probe->order_count < (int)(sizeof(probe->order) / sizeof(probe->order[0]))) {
            probe->order[probe->order_count++] = probe->id;
        }
        if (probe->consume_key) {
            return MY_EV_CONSUMED;
        }
    }
    return MY_EV_CONTINUE;
}

static const my_scene_ops g_probe_ops = {
    probe_enter, probe_leave, probe_pause, probe_resume, probe_update
};

static my_scene* probe_scene(my_window* window, const char* name,
                             scene_probe* probe, int id) {
    my_scene* scene = my_scene_new(window, name);

    if (scene != NULL) {
        memset(probe, 0, sizeof(*probe));
        probe->id = id;
        my_scene_set_ops(scene, &g_probe_ops, probe);
    }
    return scene;
}

static void drain_sdl_events(void) {
    SDL_Event ev;

    SDL_PumpEvents();
    while (SDL_PollEvent(&ev)) {
    }
}

static int push_mouse_pixel(my_window* self, Uint32 type, int px, int py,
                            int button) {
    SDL_Event e;
    Uint32 window_id = SDL_GetWindowID(self->window);

    memset(&e, 0, sizeof(e));
    if (type == SDL_MOUSEMOTION) {
        e.type = type;
        e.motion.windowID = window_id;
        e.motion.x = px;
        e.motion.y = py;
    } else {
        e.type = type;
        e.button.windowID = window_id;
        e.button.x = px;
        e.button.y = py;
        e.button.button = (Uint8)button;
        e.button.state = (type == SDL_MOUSEBUTTONDOWN) ? SDL_PRESSED : SDL_RELEASED;
        e.button.clicks = 1;
    }
    return SDL_PushEvent(&e) == 1 ? 0 : -1;
}

static int push_mouse(my_window* self, Uint32 type, double wx, double wy,
                      int button) {
    int px = 0;
    int py = 0;

    my_window_world_to_pixel(self, wx, wy, &px, &py);
    return push_mouse_pixel(self, type, px, py, button);
}

static int push_key(my_window* self, Uint32 type, int key) {
    SDL_Event e;
    Uint32 window_id = SDL_GetWindowID(self->window);

    memset(&e, 0, sizeof(e));
    e.type = type;
    e.key.windowID = window_id;
    e.key.state = (type == SDL_KEYDOWN) ? SDL_PRESSED : SDL_RELEASED;
    e.key.keysym.sym = key;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(key);
    e.key.repeat = 0;
    return SDL_PushEvent(&e) == 1 ? 0 : -1;
}

static int click_ui_button(my_window* self, my_ui_button* button) {
    double x;
    double y;

    if (button == NULL) {
        return -1;
    }
    x = my_game_obj_world_x(&button->base.base) +
        0.5 * button->base.base.width;
    y = my_game_obj_world_y(&button->base.base) -
        0.5 * button->base.base.height;

    if (push_mouse(self, SDL_MOUSEMOTION, x, y, 0) != 0) return -1;
    my_window_pump(self);
    if (push_mouse(self, SDL_MOUSEBUTTONDOWN, x, y, 1) != 0) return -1;
    my_window_pump(self);
    if (push_mouse(self, SDL_MOUSEBUTTONUP, x, y, 1) != 0) return -1;
    my_window_pump(self);
    return 0;
}

static void dispatch_key(my_game* game, int key) {
    my_event ev;

    memset(&ev, 0, sizeof(ev));
    ev.type = MY_EV_KEY_DOWN;
    ev.key = key;
    (void)my_game_dispatch_event(game, &ev);
}

int run_autotest(void) {
    demo_app* app;
    my_game* game;
    my_window* window;
    my_dispatcher* window_dispatcher;
    my_camera* camera;
    my_scene* root;
    my_scene* pause;
    my_scene* overlay;
    scene_probe probe;
    scene_probe probe_lower;
    scene_probe probe_overlay;
    scene_probe probe_modal;
    my_listener* lower_listener;
    my_listener* overlay_listener;
    my_listener* modal_listener;
    unsigned long updates;
    double x0;
    int ok = 1;

    /* 自动测试使用 dummy 音频驱动；若调用者显式设置了 SDL_AUDIODRIVER，则尊重该设置。 */
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 0);
    app = demo_create();
    if (app == NULL) {
        printf("[autotest] initialization failed: %s\n", SDL_GetError());
        return 1;
    }
    game = app->game;
    window = app->window;
    window_dispatcher = my_window_dispatcher(window);
    camera = app->camera;
    my_game_set_frame_delay(game, 0);

    printf("=== autotest ===\n");
    drain_sdl_events();

    auto_check(strcmp(my_version_string(), MY_VERSION_STRING) == 0 &&
               my_version_number() == MY_VERSION_NUMBER,
               "version string and number are consistent");
    auto_check(my_game_scene_count(game) == 1, "initial stack has one root scene");
    auto_check(my_game_scene(game) == app->menu_scene, "root is the menu scene");
    auto_check(my_game_top_scene(game) == app->menu_scene, "top is the menu scene");
    auto_check(my_camera_view_scene(app->view) == app->menu_scene,
               "camera view is bound to root scene");
    auto_check(my_game_scene_at(game, 0) == app->menu_scene &&
               my_game_scene_at(game, 1) == NULL &&
               my_game_scene_at(game, -1) == NULL,
               "scene_at bounds and root index");

    auto_check(my_game_step(game) == MY_OK, "first frame runs");
    root = app->menu_scene;
    auto_check(root != NULL && my_scene_entered(root),
               "root scene enters on first frame");
    auto_check(my_scene_get_mode(root) == MY_SCENE_MODE_NORMAL,
               "root mode is NORMAL");
    auto_check(my_scene_update_count(root) >= 1,
               "root scene update ran");
    auto_check(my_game_obj_visible(&app->menu_ui->base) == 1 &&
               my_game_obj_visible(&app->hud_ui->base) == 0 &&
               my_game_obj_visible(&app->pause_ui->base) == 0,
               "menu UI visible / HUD + pause hidden");
    auto_check(app->menu_start != NULL && app->menu_quit != NULL,
               "start and quit buttons exist");

    (void)my_game_draw(game);
    auto_check(my_renderer_screenshot(app->renderer, "obj/scene-menu.png") == MY_OK,
               "menu screenshot saved");

    /* ---- 纯场景生命周期 ---- */
    {
        my_scene* temp = probe_scene(window, "probe.lifecycle", &probe, 1);

        auto_check(temp != NULL && !my_scene_entered(temp) &&
                   my_scene_update_count(temp) == 0,
                   "new scene starts outside the stack");
        auto_check(my_scene_get_ops(temp) == &g_probe_ops &&
                   my_scene_userdata(temp) == &probe,
                   "scene ops and userdata are readable");
        my_scene_update(temp, 0.25);
        auto_check(probe.update == 0 && my_scene_update_count(temp) == 0,
                   "update before enter is ignored");
        my_scene_enter(temp);
        my_scene_enter(temp);
        auto_check(my_scene_entered(temp) && my_scene_active(temp) &&
                   probe.enter == 1,
                   "enter is idempotent");
        my_scene_update(temp, 0.25);
        auto_check(probe.update == 1 && my_scene_update_count(temp) == 1 &&
                   fabs(probe.last_dt - 0.25) < 1e-9,
                   "active update receives dt and counts");
        my_scene_pause(temp);
        my_scene_pause(temp);
        auto_check(my_scene_paused(temp) && !my_scene_active(temp) &&
                   probe.pause == 1,
                   "pause is idempotent");
        my_scene_update(temp, 0.25);
        auto_check(probe.update == 1 && my_scene_update_count(temp) == 1,
                   "paused scene does not update");
        my_scene_resume(temp);
        my_scene_resume(temp);
        auto_check(!my_scene_paused(temp) && probe.resume == 1,
                   "resume is idempotent");
        my_scene_update(temp, 0.5);
        auto_check(probe.update == 2 && my_scene_update_count(temp) == 2,
                   "resume restores update");
        my_scene_leave(temp);
        my_scene_leave(temp);
        auto_check(!my_scene_entered(temp) && probe.leave == 1,
                   "leave is idempotent");
        my_scene_update(temp, 0.5);
        auto_check(probe.update == 2, "update after leave is ignored");
        my_scene_destroy(temp);
    }

    /* ---- 参数与栈边界 ---- */
    auto_check(my_game_push_scene(game, NULL, MY_SCENE_MODE_ADDITIVE) == MY_EINVAL,
               "push NULL scene rejected");
    auto_check(my_game_pop_scene(game) == MY_EBUSY,
               "cannot pop the root scene");
    {
        my_scene* normal = probe_scene(window, "probe.normal", &probe, 2);

        auto_check(normal != NULL &&
                   my_game_push_scene(game, normal, MY_SCENE_MODE_NORMAL) ==
                       MY_EINVAL,
                   "push with NORMAL mode rejected");
        my_scene_destroy(normal);
    }

    /* ---- 根场景替换（延迟） ---- */
    auto_check(click_ui_button(window, app->menu_start) == 0,
               "start button click injected");
    auto_check(app->play_scene != NULL, "start created the world scene");
    auto_check(my_game_scene_count(game) == 1 &&
               my_game_scene(game) == app->menu_scene,
               "replace is deferred until frame end");
    auto_check(my_scene_entered(app->menu_scene),
               "old root remains alive during deferral");
    auto_check(my_game_apply_scene_changes(game) == MY_OK,
               "scene changes apply explicitly");
    root = app->play_scene;
    auto_check(my_game_scene_count(game) == 1 && my_game_scene(game) == root,
               "world scene replaces the menu root");
    auto_check(app->menu_scene == NULL, "menu leave callback ran");
    auto_check(my_scene_entered(root) && !my_scene_paused(root),
               "new root is entered and active");
    auto_check(my_camera_view_scene(app->view) == root,
               "camera view rebound to new root");
    auto_check(my_game_replace_scene(game, root) == MY_EBUSY,
               "replace with the active root is rejected");
    auto_check(my_game_obj_visible(&app->menu_ui->base) == 0 &&
               my_game_obj_visible(&app->hud_ui->base) == 1,
               "menu UI hidden / HUD visible after enter");
    auto_check(app->player != NULL && my_game_obj_world_x(app->player) == 6.4,
               "world player created and reset");

    (void)my_game_draw(game);
    auto_check(my_renderer_screenshot(app->renderer, "obj/scene-world.png") == MY_OK,
               "world screenshot saved");

    /* ---- 世界 update / 相机跟随 ---- */
    my_input_begin_frame(app->input);
    ok &= push_key(window, SDL_KEYDOWN, SDLK_d) == 0;
    my_window_pump(window);
    x0 = my_game_obj_world_x(app->player);
    auto_check(my_game_step(game) == MY_OK, "world frame runs");
    auto_check(my_game_obj_world_x(app->player) > x0 + 0.001,
               "D moves the player in scene update");
    ok &= push_key(window, SDL_KEYUP, SDLK_d) == 0;
    my_window_pump(window);

    my_camera_follow(camera, app->player, 0.0);
    my_camera_set_position(camera, 0.0, 0.0);
    auto_check(my_game_step(game) == MY_OK, "camera follow frame runs");
    auto_check(fabs(my_camera_world_x(camera) -
                    my_game_obj_world_x(app->player)) < 0.01,
               "camera follow updates after scene update");
    my_camera_clear_follow(camera);
    demo_camera_reset(app);

    /* ---- modal：冻结 update + 输入屏障 ---- */
    auto_check(app->hud_pause != NULL, "pause button exists");
    auto_check(click_ui_button(window, app->hud_pause) == 0,
               "pause button click injected");
    auto_check(app->pause_scene != NULL &&
               my_game_scene_count(game) == 1,
               "modal push is deferred");
    auto_check(my_game_apply_scene_changes(game) == MY_OK,
               "modal push applied");
    pause = app->pause_scene;
    auto_check(my_game_scene_count(game) == 2 &&
               my_game_top_scene(game) == pause,
               "modal is top of the two-scene stack");
    auto_check(my_scene_get_mode(pause) == MY_SCENE_MODE_MODAL,
               "pause scene mode is MODAL");
    auto_check(my_scene_paused(root), "root paused under modal");
    auto_check(app->game_paused == 1, "play pause callback ran");
    auto_check(my_scene_entered(pause) && !my_scene_paused(pause),
               "modal itself is active");
    auto_check(my_game_obj_visible(&app->pause_ui->base) == 1 &&
               my_game_obj_visible(&app->hud_ui->base) == 1,
               "pause UI shown while lower HUD remains rendered");
    auto_check(my_camera_view_scene(app->view) == pause,
               "camera view rebound to modal");

    updates = my_scene_update_count(root);
    {
        unsigned long pause_before = my_scene_update_count(pause);

        auto_check(my_game_step(game) == MY_OK, "modal frame runs");
        auto_check(my_scene_update_count(root) == updates,
                   "paused root does not update");
        auto_check(my_scene_update_count(pause) > pause_before,
                   "modal updates while lower scene is frozen");
    }

    /* 注入世界事件：modal 下层场景不得接收该事件。 */
    {
        my_event ev;
        int before = app->player_clicks;

        memset(&ev, 0, sizeof(ev));
        ev.type = MY_EV_MOUSE_DOWN;
        ev.button = 1;
        ev.wx = my_game_obj_world_x(app->player);
        ev.wy = my_game_obj_world_y(app->player);
        (void)my_game_dispatch_event(game, &ev);
        auto_check(app->player_clicks == before,
                   "modal input barrier stops lower world pointer events");

        memset(&probe_lower, 0, sizeof(probe_lower));
        memset(&probe_modal, 0, sizeof(probe_modal));
        probe_lower.id = 1;
        probe_modal.id = 2;
        lower_listener = my_object_listen(&root->base.base,
                                          MY_EV_MASK(MY_EV_KEY_DOWN), 10,
                                          probe_key, &probe_lower);
        modal_listener = my_object_listen(&pause->base.base,
                                          MY_EV_MASK(MY_EV_KEY_DOWN), 10,
                                          probe_key, &probe_modal);
        dispatch_key(game, SDLK_x);
        auto_check(probe_modal.key_events == 1 &&
                   probe_lower.key_events == 0,
                   "modal receives key first; lower scene blocked");
        if (lower_listener != NULL) my_object_unlisten(lower_listener);
        if (modal_listener != NULL) my_object_unlisten(modal_listener);
    }

    (void)my_game_draw(game);
    auto_check(my_renderer_screenshot(app->renderer, "obj/scene-modal.png") == MY_OK,
               "modal screenshot saved (world still rendered below)");

    /* ---- 恢复 ---- */
    auto_check(click_ui_button(window, app->pause_resume) == 0,
               "resume button click injected");
    auto_check(my_game_scene_count(game) == 2,
               "modal pop is deferred");
    auto_check(my_game_apply_scene_changes(game) == MY_OK,
               "modal pop applied");
    auto_check(my_game_scene_count(game) == 1 &&
               my_game_top_scene(game) == root,
               "root returns to top after pop");
    auto_check(!my_scene_paused(root) && app->game_paused == 0,
               "root resumed and play resume callback ran");
    auto_check(my_game_obj_visible(&app->pause_ui->base) == 0,
               "pause UI hidden on leave");
    updates = my_scene_update_count(root);
    auto_check(my_game_step(game) == MY_OK &&
               my_scene_update_count(root) == updates + 1,
               "root updates again after resume");

    /* ---- ESC 在 UI 焦点下仍然有效（窗口 ESC 闸门，而不是只用 camera view） ---- */
    auto_check(click_ui_button(window, app->hud_pause) == 0 &&
               my_game_apply_scene_changes(game) == MY_OK &&
               my_game_scene_count(game) == 2,
               "pause reopened for UI-focus ESC test");
    ok &= push_mouse_pixel(window, SDL_MOUSEMOTION, 5, 5, 0) == 0;
    my_window_pump(window);
    ok &= push_mouse_pixel(window, SDL_MOUSEBUTTONDOWN, 5, 5, 1) == 0;
    my_window_pump(window);
    ok &= push_mouse_pixel(window, SDL_MOUSEBUTTONUP, 5, 5, 1) == 0;
    my_window_pump(window);
    auto_check(my_dispatcher_focus(window_dispatcher) ==
                   &app->pause_backdrop->base.base,
               "pause backdrop takes UI focus");
    ok &= push_key(window, SDL_KEYDOWN, SDLK_ESCAPE) == 0;
    auto_check(my_game_step(game) == MY_OK,
               "ESC with UI focus frame runs");
    auto_check(my_game_scene_count(game) == 1 &&
               app->pause_scene == NULL &&
               my_window_should_close(window) == 0,
               "window ESC gate resumes modal with UI focus");
    ok &= push_key(window, SDL_KEYUP, SDLK_ESCAPE) == 0;
    my_window_pump(window);

    /* ---- ESC：键盘同样走场景 update，而不是硬编码到 UI ---- */
    ok &= push_key(window, SDL_KEYDOWN, SDLK_ESCAPE) == 0;
    auto_check(my_game_step(game) == MY_OK,
               "ESC pause frame runs");
    auto_check(app->pause_scene != NULL &&
               my_game_scene_count(game) == 2 &&
               my_scene_paused(root),
               "ESC opens the modal pause scene");
    ok &= push_key(window, SDL_KEYUP, SDLK_ESCAPE) == 0;
    ok &= push_key(window, SDL_KEYDOWN, SDLK_ESCAPE) == 0;
    auto_check(my_game_step(game) == MY_OK,
               "ESC resume frame runs");
    auto_check(my_game_scene_count(game) == 1 &&
               !my_scene_paused(root) && app->pause_scene == NULL,
               "ESC closes the modal and resumes the root");
    ok &= push_key(window, SDL_KEYUP, SDLK_ESCAPE) == 0;
    my_window_pump(window);

    /* ---- additive：并行 update + 输入自上而下 ---- */
    overlay = probe_scene(window, "probe.overlay", &probe_overlay, 7);
    auto_check(overlay != NULL &&
               my_game_push_scene(game, overlay, MY_SCENE_MODE_ADDITIVE) == MY_OK,
               "additive push queued");
    auto_check(my_game_push_scene(game, overlay, MY_SCENE_MODE_ADDITIVE) ==
                   MY_EBUSY,
               "same scene cannot be queued twice");
    auto_check(my_game_scene_count(game) == 1, "additive push is deferred");
    auto_check(my_game_apply_scene_changes(game) == MY_OK,
               "additive push applied");
    auto_check(my_game_scene_count(game) == 2 &&
               my_game_top_scene(game) == overlay,
               "additive scene is on top");
    auto_check(!my_scene_paused(root) && !my_scene_paused(overlay),
               "additive leaves both scenes active");
    auto_check(my_scene_get_mode(overlay) == MY_SCENE_MODE_ADDITIVE,
               "overlay mode is ADDITIVE");
    auto_check(my_game_push_scene(game, overlay, MY_SCENE_MODE_ADDITIVE) ==
                   MY_EBUSY,
               "active scene cannot be pushed again");
    auto_check(my_camera_view_scene(app->view) == overlay,
               "camera view follows additive top");

    {
        unsigned long root_before = my_scene_update_count(root);
        unsigned long overlay_before = my_scene_update_count(overlay);

        auto_check(my_game_step(game) == MY_OK, "additive frame runs");
        auto_check(my_scene_update_count(root) == root_before + 1 &&
                   my_scene_update_count(overlay) == overlay_before + 1,
                   "additive and root both update");
    }

    memset(&probe_lower, 0, sizeof(probe_lower));
    memset(&probe_overlay, 0, sizeof(probe_overlay));
    probe_lower.id = 1;
    probe_overlay.id = 2;
    lower_listener = my_object_listen(&root->base.base,
                                      MY_EV_MASK(MY_EV_KEY_DOWN), 10,
                                      probe_key, &probe_lower);
    overlay_listener = my_object_listen(&overlay->base.base,
                                        MY_EV_MASK(MY_EV_KEY_DOWN), 10,
                                        probe_key, &probe_overlay);
    dispatch_key(game, SDLK_y);
    auto_check(probe_overlay.key_events == 1 &&
               probe_lower.key_events == 1 &&
               probe_overlay.order_count == 1 &&
               probe_overlay.order[0] == 2 &&
               probe_lower.order_count == 1 &&
               probe_lower.order[0] == 1,
               "input goes top-down through additive scenes");

    memset(&probe_lower, 0, sizeof(probe_lower));
    memset(&probe_overlay, 0, sizeof(probe_overlay));
    probe_lower.id = 1;
    probe_overlay.id = 2;
    probe_overlay.consume_key = 1;
    dispatch_key(game, SDLK_y);
    auto_check(probe_overlay.key_events == 1 &&
               probe_lower.key_events == 0,
               "consumed event stops before lower scene");
    if (lower_listener != NULL) my_object_unlisten(lower_listener);
    if (overlay_listener != NULL) my_object_unlisten(overlay_listener);

    /* ---- modal 盖在 additive 上：两层都暂停，只收 modal ---- */
    memset(&probe_modal, 0, sizeof(probe_modal));
    {
        my_scene* extra = probe_scene(window, "probe.topmodal", &probe_modal, 9);

        auto_check(extra != NULL &&
                   my_game_push_scene(game, extra, MY_SCENE_MODE_MODAL) == MY_OK,
                   "second modal queued over additive");
        auto_check(my_game_apply_scene_changes(game) == MY_OK,
                   "second modal applied");
        auto_check(my_game_scene_count(game) == 3,
                   "stack has root + additive + modal");
        auto_check(my_scene_paused(root) && my_scene_paused(overlay),
                   "both lower scenes paused by top modal");
        auto_check(!my_scene_paused(extra), "top modal itself active");

        memset(&probe_lower, 0, sizeof(probe_lower));
        memset(&probe_overlay, 0, sizeof(probe_overlay));
        probe_lower.id = 1;
        probe_overlay.id = 2;
        lower_listener = my_object_listen(&root->base.base,
                                          MY_EV_MASK(MY_EV_KEY_DOWN), 10,
                                          probe_key, &probe_lower);
        overlay_listener = my_object_listen(&overlay->base.base,
                                            MY_EV_MASK(MY_EV_KEY_DOWN), 10,
                                            probe_key, &probe_overlay);
        modal_listener = my_object_listen(&extra->base.base,
                                          MY_EV_MASK(MY_EV_KEY_DOWN), 10,
                                          probe_key, &probe_modal);
        dispatch_key(game, SDLK_z);
        auto_check(probe_modal.key_events == 1 &&
                   probe_lower.key_events == 0 &&
                   probe_overlay.key_events == 0,
                   "top modal forms an input barrier for all lower layers");
        if (lower_listener != NULL) my_object_unlisten(lower_listener);
        if (overlay_listener != NULL) my_object_unlisten(overlay_listener);
        if (modal_listener != NULL) my_object_unlisten(modal_listener);

        {
            unsigned long ru = my_scene_update_count(root);
            unsigned long ou = my_scene_update_count(overlay);
            unsigned long mu = my_scene_update_count(extra);

            auto_check(my_game_step(game) == MY_OK, "stacked modal frame runs");
            auto_check(my_scene_update_count(root) == ru &&
                       my_scene_update_count(overlay) == ou &&
                       my_scene_update_count(extra) == mu + 1,
                       "only top modal updates in a stacked modal frame");
        }

        auto_check(my_game_pop_scene(game) == MY_OK, "top modal pop queued");
        auto_check(my_game_apply_scene_changes(game) == MY_OK,
                   "top modal pop applied");
        auto_check(my_game_scene_count(game) == 2 &&
                   !my_scene_paused(root) && !my_scene_paused(overlay),
                   "root and additive resume after top modal pops");
    }

    auto_check(my_game_pop_scene(game) == MY_OK, "additive pop queued");
    auto_check(my_game_apply_scene_changes(game) == MY_OK,
               "additive pop applied");
    auto_check(my_game_scene_count(game) == 1 &&
               my_game_top_scene(game) == root,
               "back to a single root scene");

    /* ---- 连续压栈/弹栈压力测试：验证引用与生命周期没有累积错误 ---- */
    {
        int cycle;
        int cycle_ok = 1;

        for (cycle = 0; cycle < 16; cycle++) {
            my_scene* stress = probe_scene(window, "probe.stress",
                                            &probe_overlay, cycle);
            my_scene_mode mode = (cycle & 1) != 0
                                     ? MY_SCENE_MODE_MODAL
                                     : MY_SCENE_MODE_ADDITIVE;

            if (stress == NULL ||
                my_game_push_scene(game, stress, mode) != MY_OK ||
                my_game_apply_scene_changes(game) != MY_OK ||
                my_game_scene_count(game) != 2 ||
                my_game_pop_scene(game) != MY_OK ||
                my_game_apply_scene_changes(game) != MY_OK ||
                my_game_scene_count(game) != 1 ||
                my_game_scene(game) != root) {
                cycle_ok = 0;
                break;
            }
        }
        auto_check(cycle_ok, "16 additive/modal push-pop cycles are stable");
        auto_check(!my_scene_paused(root) && my_camera_view_scene(app->view) == root,
                   "root and camera view remain consistent after stress cycles");
    }

    /* ---- 在 modal 上用 Main Menu 替换整个栈 ---- */
    auto_check(click_ui_button(window, app->hud_pause) == 0,
               "pause opened again for menu test");
    auto_check(my_game_apply_scene_changes(game) == MY_OK,
               "pause applied for menu test");
    auto_check(my_game_scene_count(game) == 2 &&
               app->pause_scene != NULL,
               "modal stack ready for replacement");
    auto_check(click_ui_button(window, app->pause_menu) == 0,
               "Main Menu button click injected");
    auto_check(my_game_scene_count(game) == 2,
               "full-stack replace is deferred");
    auto_check(my_game_apply_scene_changes(game) == MY_OK,
               "full-stack replace applied");
    auto_check(my_game_scene_count(game) == 1 &&
               my_game_scene(game) == app->menu_scene,
               "menu replaces the whole root + modal stack");
    auto_check(app->play_scene == NULL && app->pause_scene == NULL,
               "play and pause leave callbacks ran");
    auto_check(my_scene_entered(app->menu_scene) &&
               my_scene_get_mode(app->menu_scene) == MY_SCENE_MODE_NORMAL,
               "new menu root entered with NORMAL mode");
    auto_check(my_game_obj_visible(&app->menu_ui->base) == 1 &&
               my_game_obj_visible(&app->pause_ui->base) == 0,
               "menu UI restored");

    /* ---- 再次开始，验证场景可重复创建 ---- */
    auto_check(click_ui_button(window, app->menu_start) == 0,
               "start button works after returning to menu");
    auto_check(my_game_apply_scene_changes(game) == MY_OK,
               "second world scene applied");
    root = app->play_scene;
    auto_check(my_game_scene_count(game) == 1 && root != NULL,
               "second world scene is the only root");
    auto_check(app->player != NULL && app->score == 0,
               "second world scene has fresh state");

    /* ---- F3：真实 additive 调试场景 ---- */
    ok &= push_key(window, SDL_KEYDOWN, SDLK_F3) == 0;
    auto_check(my_game_step(game) == MY_OK, "F3 debug frame runs");
    auto_check(app->debug_scene != NULL && app->overlay_on == 1 &&
               my_game_scene_count(game) == 2,
               "F3 pushes an additive debug scene");
    auto_check(my_scene_get_mode(app->debug_scene) == MY_SCENE_MODE_ADDITIVE,
               "debug scene uses ADDITIVE mode");
    updates = my_scene_update_count(app->debug_scene);
    auto_check(my_game_step(game) == MY_OK &&
               my_scene_update_count(app->debug_scene) == updates + 1,
               "debug scene updates while world keeps running");
    auto_check(!my_scene_paused(root), "debug scene does not pause the world");
    (void)my_game_draw(game);
    auto_check(my_renderer_screenshot(app->renderer, "obj/scene-additive.png") ==
                   MY_OK,
               "additive debug screenshot saved");
    ok &= push_key(window, SDL_KEYUP, SDLK_F3) == 0;
    ok &= push_key(window, SDL_KEYDOWN, SDLK_F3) == 0;
    auto_check(my_game_step(game) == MY_OK, "F3 debug toggle-off frame runs");
    auto_check(app->debug_scene == NULL && app->overlay_on == 0 &&
               my_game_scene_count(game) == 1,
               "F3 pops the additive debug scene");
    ok &= push_key(window, SDL_KEYUP, SDLK_F3) == 0;
    my_window_pump(window);

    /* ---- 根场景 replace 的整体栈语义 + 场景销毁延迟 ---- */
    {
        my_scene* final_root = probe_scene(window, "probe.final", &probe, 11);

        auto_check(final_root != NULL &&
                   my_game_replace_scene(game, final_root) == MY_OK,
                   "root replace queued");
        auto_check(my_game_scene(game) == root,
                   "old root still active before apply");
        auto_check(my_game_apply_scene_changes(game) == MY_OK,
                   "root replace applied");
        auto_check(my_game_scene_count(game) == 1 &&
                   my_game_scene(game) == final_root,
                   "final root replaced the stack");
        auto_check(app->play_scene == NULL,
                   "old world leave callback ran");
        auto_check(my_scene_entered(final_root) && probe.enter == 1,
                   "final root enter callback ran");
    }

    /* ---- 在游戏世界仍活跃时释放，覆盖 leave 回调 + UI 销毁顺序 ---- */
    demo_start_game(app);
    auto_check(my_game_apply_scene_changes(game) == MY_OK &&
               app->play_scene != NULL &&
               my_game_scene(game) == app->play_scene,
               "world active again for shutdown cleanup");
    demo_pause_game(app);
    auto_check(my_game_apply_scene_changes(game) == MY_OK &&
               app->pause_scene != NULL &&
               my_game_scene_count(game) == 2,
               "modal active for shutdown cleanup");

    /* ---- 音频子系统：设备、资源、通道、音乐与降级 ---- */
    {
        my_audio* audio = my_game_audio(game);
        unsigned char wav[65536];
        int wav_bytes;
        SDL_RWops* rw;
        my_sound* sound;
        int channel;
        int fade_channel;

        auto_check(my_audio_valid(audio),
                   "my_game owns a valid audio subsystem");
        auto_check(my_audio_new(NULL) == NULL,
                   "audio subsystem enforces its singleton");

        if (my_audio_available(audio)) {
            auto_check(app->click != NULL,
                       "demo click sound loaded");
            auto_check(my_audio_frequency(audio) > 0 &&
                       my_audio_channels(audio) >= 1,
                       "audio device reports a valid format");
            auto_check(my_audio_channel_count(audio) >= 8,
                       "audio subsystem allocates mixer channels");
            auto_check((my_audio_decoder_flags(audio) & MIX_INIT_OGG) != 0,
                       "OGG decoder is available");

            my_audio_set_master_volume(audio, 0.5f);
            my_audio_set_bus_volume(audio, MY_AUDIO_BUS_SFX, 0.5f);
            auto_check(fabsf(my_audio_master_volume(audio) - 0.5f) < 1e-6f &&
                       fabsf(my_audio_bus_volume(audio, MY_AUDIO_BUS_SFX) -
                             0.5f) < 1e-6f,
                       "audio bus volumes can be set and queried");
            my_audio_set_master_volume(audio, 1.0f);
            my_audio_set_bus_volume(audio, MY_AUDIO_BUS_SFX, 1.0f);

            wav_bytes = demo_wav_build(wav, (int)sizeof(wav), 0.30, 660.0);
            auto_check(wav_bytes > 0, "in-memory WAV is generated");
            rw = wav_bytes > 0
                     ? SDL_RWFromConstMem(wav, wav_bytes)
                     : NULL;
            sound = rw != NULL
                        ? my_audio_load_sound_rw(audio, rw, 1)
                        : NULL;
            auto_check(sound != NULL && my_sound_valid(sound) &&
                       my_sound_duration(sound) > 0.2,
                       "sound loads from RWops with duration");

            if (sound != NULL) {
                auto_check(my_audio_play_bus(audio, sound,
                                             MY_AUDIO_BUS_MASTER, 0, 1.0f) ==
                           MY_EINVAL,
                           "master bus cannot be a playback target");
                fade_channel = my_audio_play_fade(audio, sound, 0, 0.5f, 25);
                auto_check(fade_channel >= 0, "sound fade-in starts");
                if (fade_channel >= 0) {
                    auto_check(my_audio_stop(audio, fade_channel, 0) == MY_OK,
                               "fade-in channel can stop");
                }
                my_audio_update(audio);

                channel = my_audio_play(audio, sound, 0, 0.5f);
                auto_check(channel >= 0, "sound starts on a free channel");
                my_sound_put(sound); /* 音频子系统保留播放期间的引用 */

                if (channel >= 0) {
                    auto_check(my_audio_channel_playing(audio, channel),
                               "channel reports playing");
                    auto_check(my_audio_channel_bus(audio, channel) ==
                               MY_AUDIO_BUS_SFX,
                               "default sound uses the SFX bus");
                    auto_check(my_audio_set_channel_volume(audio, channel,
                                                           0.25f) == MY_OK,
                               "channel volume can change while playing");
                    auto_check(fabsf(my_audio_channel_volume(audio, channel) -
                                     0.25f) < 1e-6f,
                               "channel volume is stored");
                    my_audio_pause(audio, channel);
                    auto_check(my_audio_channel_paused(audio, channel),
                               "channel can pause");
                    my_audio_resume(audio, channel);
                    auto_check(!my_audio_channel_paused(audio, channel),
                               "channel can resume");
                    auto_check(my_audio_stop(audio, channel, 0) == MY_OK,
                               "channel can stop");
                    my_audio_update(audio);
                    auto_check(!my_audio_channel_playing(audio, channel),
                               "stopped channel is reclaimed");
                }
            }

            auto_check(my_audio_load_sound(audio,
                                           "obj/no-such-audio.wav") == NULL &&
                       my_audio_error(audio)[0] != '\0',
                       "missing sound reports an error");

            {
                unsigned char* music_wav =
                    (unsigned char*)malloc(200000);
                int music_bytes = music_wav != NULL
                                      ? demo_wav_build(music_wav, 200000,
                                                       1.0, 440.0)
                                      : 0;
                SDL_RWops* music_rw =
                    music_bytes > 0
                        ? SDL_RWFromConstMem(music_wav, music_bytes)
                        : NULL;
                my_music* music =
                    music_rw != NULL
                        ? my_audio_load_music_rw(audio, music_rw, 1)
                        : NULL;

                auto_check(music != NULL && my_music_valid(music),
                           "music loads from RWops");
                if (music != NULL) {
                    auto_check(my_audio_play_music(audio, music, 0, 25) ==
                               MY_OK,
                               "music starts with fade-in");
                    my_music_put(music); /* 播放期间由音频子系统持有 */
                    auto_check(my_audio_music_playing(audio),
                               "music reports playing");
                    auto_check(my_audio_current_music(audio) != NULL,
                               "current music is queryable");
                    my_audio_pause_music(audio);
                    auto_check(my_audio_music_paused(audio),
                               "music can pause");
                    my_audio_resume_music(audio);
                    auto_check(!my_audio_music_paused(audio),
                               "music can resume");
                    my_audio_stop_music(audio, 0);
                    my_audio_update(audio);
                    auto_check(!my_audio_music_playing(audio) &&
                               my_audio_current_music(audio) == NULL,
                               "music stop releases the stream");
                }
                free(music_wav);
            }
        } else {
            auto_check(strlen(my_audio_error(audio)) > 0,
                       "silent audio fallback reports a reason");
            auto_check(my_audio_play(audio, NULL, 0, 1.0f) == MY_ENODEV,
                       "silent audio rejects playback with MY_ENODEV");
        }
    }

    /* ---- 渲染与拾取性能回归 ---- */
    {
        my_scene* pick_scene = my_scene_new(window, "probe.pick");
        my_game_obj* pick_obj = my_game_obj_new("probe.pick.obj", 1.0, 1.0);
        my_dispatcher* pick_disp;
        unsigned int rebuilds;

        auto_check(pick_scene != NULL && pick_obj != NULL,
                   "pick probe scene created");
        if (pick_scene != NULL && pick_obj != NULL &&
            my_game_obj_add_child((my_game_obj*)pick_scene, pick_obj) == MY_OK) {
            my_game_obj_set_position(pick_obj, 0.5, 0.5);
            pick_disp = my_scene_dispatcher(pick_scene);
            (void)my_dispatcher_pick(pick_disp, 0.5, 0.5);
            rebuilds = my_dispatcher_pick_rebuilds(pick_disp);

            my_game_obj_set_position(pick_obj, 2.5, 2.5);
            (void)my_dispatcher_pick(pick_disp, 2.5, 2.5);
            auto_check(my_dispatcher_pick_rebuilds(pick_disp) == rebuilds,
                       "moving an object keeps the pick cache");

            my_game_obj_set_z(pick_obj, 1.0);
            (void)my_dispatcher_pick(pick_disp, 2.5, 2.5);
            auto_check(my_dispatcher_pick_rebuilds(pick_disp) == rebuilds + 1,
                       "z change rebuilds the pick cache");
        }
        my_scene_destroy(pick_scene);
    }

    {
        my_scene* render_scene = my_scene_new(window, "probe.render");
        my_game_obj* objects[100];
        double cx = my_camera_world_x(camera);
        double cy = my_camera_world_y(camera);
        int i;
        int drawn;

        auto_check(render_scene != NULL, "render probe scene created");
        if (render_scene == NULL) {
            my_scene_destroy(render_scene);
            goto render_probe_done;
        }
        for (i = 0; i < 100; i++) {
            objects[i] = my_game_obj_new("probe.render.obj", 0.5, 0.5);
            if (objects[i] == NULL ||
                my_game_obj_add_child((my_game_obj*)render_scene,
                                      objects[i]) != MY_OK) {
                objects[i] = NULL;
                break;
            }
            my_game_obj_set_position(objects[i], cx, cy);
        }
        auto_check(i == 100, "render probe objects created");

        my_renderer_begin(app->renderer, 0);
        my_renderer_begin_camera(app->renderer, camera, 0.0, 0.0, 800.0, 600.0, 0);
        drawn = my_renderer_draw_scene(app->renderer, render_scene);
        my_renderer_end_camera(app->renderer);
        my_renderer_end(app->renderer);
        auto_check(drawn == 100 && my_renderer_draw_calls(app->renderer) == 1,
                   "same-texture objects batch into one draw call");

        for (i = 0; i < 100; i++) {
            if (objects[i] != NULL) {
                my_game_obj_set_position(objects[i], 10000.0, 10000.0);
            }
        }
        my_renderer_begin(app->renderer, 0);
        my_renderer_begin_camera(app->renderer, camera, 0.0, 0.0, 800.0, 600.0, 0);
        drawn = my_renderer_draw_scene(app->renderer, render_scene);
        my_renderer_end_camera(app->renderer);
        my_renderer_end(app->renderer);
        auto_check(drawn == 0 && my_renderer_draw_calls(app->renderer) == 0,
                   "camera culling skips offscreen objects");

render_probe_done:
        my_scene_destroy(render_scene);
    }

    /* ---- POT 纹理转换 ---- */
    {
        SDL_Surface* npot = SDL_CreateRGBSurfaceWithFormat(
            0, 37, 19, 32, SDL_PIXELFORMAT_RGBA32);
        my_texture* texture = NULL;

        auto_check(npot != NULL, "NPOT probe surface created");
        if (npot != NULL) {
            SDL_FillRect(npot, NULL, SDL_MapRGBA(npot->format, 200u, 60u, 30u, 255u));
            texture = my_texture_from_surface(npot);
            SDL_FreeSurface(npot);
        }
        auto_check(texture != NULL, "NPOT surface creates a texture");
        if (texture != NULL) {
            int tex_w = my_texture_tex_width(texture);
            int tex_h = my_texture_tex_height(texture);
            my_game_obj* obj;

            auto_check(auto_is_pot(tex_w) && auto_is_pot(tex_h) &&
                       tex_w >= 37 && tex_h >= 19,
                       "NPOT texture is padded to POT");
            auto_check(my_texture_width(texture) == 37 &&
                       my_texture_height(texture) == 19,
                       "POT texture keeps original content size");

            obj = my_game_obj_new("probe.pot", 1.0, 1.0);
            auto_check(obj != NULL, "POT probe object created");
            if (obj != NULL) {
                my_game_obj_set_texture(obj, texture);
                auto_check(fabs(obj->render.u1 - 37.0 / (double)tex_w) < 1e-9 &&
                           fabs(obj->render.v1 - 19.0 / (double)tex_h) < 1e-9,
                           "POT texture uses content UV by default");
                my_object_destroy(&obj->base);
            }
            my_texture_put(texture);
        }
    }

    /* ---- 透明布局节点不打断批次 ---- */
    {
        my_scene* skip_scene = my_scene_new(window, "probe.skip");
        my_game_obj* clear = my_game_obj_new("probe.skip.clear", 1.0, 1.0);
        my_game_obj* solid = my_game_obj_new("probe.skip.solid", 1.0, 1.0);
        int clear_added = 0;
        int solid_added = 0;
        int drawn = 0;

        auto_check(skip_scene != NULL && clear != NULL && solid != NULL,
                   "transparent skip probe created");
        if (skip_scene != NULL && clear != NULL && solid != NULL) {
            my_game_obj_set_position(clear, my_camera_world_x(camera),
                                     my_camera_world_y(camera));
            my_game_obj_set_color(clear, 1.0, 1.0, 1.0, 0.0);
            my_game_obj_set_position(solid, my_camera_world_x(camera),
                                     my_camera_world_y(camera));
            clear_added = my_game_obj_add_child((my_game_obj*)skip_scene, clear) == MY_OK;
            solid_added = my_game_obj_add_child((my_game_obj*)skip_scene, solid) == MY_OK;
            if (clear_added && solid_added) {
                my_renderer_begin(app->renderer, 0);
                my_renderer_begin_camera(app->renderer, camera,
                                         0.0, 0.0, 800.0, 600.0, 0);
                drawn = my_renderer_draw_scene(app->renderer, skip_scene);
                my_renderer_end_camera(app->renderer);
                my_renderer_end(app->renderer);
                auto_check(drawn == 1 &&
                           my_renderer_draw_calls(app->renderer) == 1,
                           "transparent object is skipped without aborting the batch");
            } else {
                auto_check(0, "transparent skip probe children attached");
            }
        }
        if (!clear_added && clear != NULL) {
            my_object_destroy(&clear->base);
        }
        if (!solid_added && solid != NULL) {
            my_object_destroy(&solid->base);
        }
        my_scene_destroy(skip_scene);
    }

    /* ---- 合成手柄事件：验证 SDL -> my_event -> my_input 链路 ---- */
#ifdef _WIN32
    {
        const char* rawinput = SDL_GetHint(SDL_HINT_JOYSTICK_RAWINPUT);

        auto_check(rawinput != NULL && strcmp(rawinput, "0") == 0,
                   "RAWINPUT joystick driver disabled on Windows");
    }
#endif
    {
        SDL_Event ev;

        SDL_zero(ev);
        ev.type = SDL_CONTROLLERAXISMOTION;
        ev.caxis.which = 0;
        ev.caxis.axis = SDL_CONTROLLER_AXIS_LEFTX;
        ev.caxis.value = 32767;
        (void)SDL_PushEvent(&ev);
        (void)my_window_pump(window);
        auto_check(my_input_axis(app->input, "move_x") > 0.99,
                   "synthetic gamepad axis reaches input mapping");

        SDL_zero(ev);
        ev.type = SDL_CONTROLLERAXISMOTION;
        ev.caxis.which = 0;
        ev.caxis.axis = SDL_CONTROLLER_AXIS_LEFTX;
        ev.caxis.value = 0;
        (void)SDL_PushEvent(&ev);
        (void)my_window_pump(window);
        auto_check(fabs(my_input_axis(app->input, "move_x")) < 1e-9,
                   "synthetic gamepad axis release clears input");

        SDL_zero(ev);
        ev.type = SDL_CONTROLLERBUTTONDOWN;
        ev.cbutton.which = 0;
        ev.cbutton.button = SDL_CONTROLLER_BUTTON_Y;
        ev.cbutton.state = SDL_PRESSED;
        (void)SDL_PushEvent(&ev);
        (void)my_window_pump(window);
        auto_check(my_input_down(app->input, "reset") != 0,
                   "synthetic gamepad button reaches input mapping");

        SDL_zero(ev);
        ev.type = SDL_CONTROLLERBUTTONUP;
        ev.cbutton.which = 0;
        ev.cbutton.button = SDL_CONTROLLER_BUTTON_Y;
        ev.cbutton.state = SDL_RELEASED;
        (void)SDL_PushEvent(&ev);
        (void)my_window_pump(window);
        auto_check(my_input_down(app->input, "reset") == 0,
                   "synthetic gamepad button release clears input");
    }

    /* ---- 关闭 ---- */
    my_game_quit(game);
    auto_check(my_game_mainloop(game) == MY_OK,
               "my_game_mainloop returns after quit");
    auto_check(my_dispatcher_dropped(window_dispatcher) == 0,
               "no window events dropped");

    demo_free(app);

    printf("=== autotest: %s (%d failure%s) ===\n",
           auto_fail == 0 ? "PASS" : "FAIL",
           auto_fail, auto_fail == 1 ? "" : "s");
    return auto_fail == 0 ? 0 : 1;
}
