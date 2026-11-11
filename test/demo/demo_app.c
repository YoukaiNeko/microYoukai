/* ===========================================================================
 * test/demo/demo_app.c - 场景栈交互演示
 * =========================================================================== */
#include "demo.h"
#include "demo_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEMO_WORLD_W 12.8
#define DEMO_WORLD_H 9.6

/* ==========================================================================
 * 二、场景演示
 * ========================================================================== */
static const my_scene_ops g_play_ops;

static void demo_layout_ui(demo_app* app);
static void demo_refresh_hud(demo_app* app);
static void demo_resume_game(demo_app* app);
static void demo_return_to_menu(demo_app* app);
static void demo_quit_game(demo_app* app);
static void demo_toggle_debug(demo_app* app);

/* --------------------------------------------------------------------------
 * 运行时合成音效
 *
 * demo 不依赖外部音频文件：demo_util.c 在内存中生成 16 位立体声 WAV，
 * 这里通过 SDL_RWops 交给 my_audio，不写入磁盘。
 * -------------------------------------------------------------------------- */
static my_sound* demo_load_click(my_audio* audio) {
    static unsigned char wav[65536];
    SDL_RWops* rw;
    int bytes;

    if (!my_audio_available(audio)) {
        return NULL;
    }
    bytes = demo_wav_build(wav, (int)sizeof(wav), 0.18, 880.0);
    if (bytes <= 0) {
        return NULL;
    }
    rw = SDL_RWFromConstMem(wav, bytes);
    if (rw == NULL) {
        return NULL;
    }
    return my_audio_load_sound_rw(audio, rw, 1);
}

static void demo_play_click(demo_app* app) {
    my_audio* audio;

    if (app == NULL) {
        return;
    }
    audio = my_game_audio(app->game);
    if (app->click != NULL) {
        (void)my_audio_play(audio, app->click, 0, 0.35f);
    }
}

/* --------------------------------------------------------------------------
 * UI 工具
 * -------------------------------------------------------------------------- */
static void demo_set_ui_visible(my_ui* ui, int visible) {
    if (my_ui_valid(ui)) {
        my_game_obj_set_visible(&ui->base, visible != 0);
    }
}

static void demo_fill_backdrop(my_ui_panel* panel, my_window* window) {
    if (panel == NULL || !my_window_valid(window)) {
        return;
    }
    my_ui_widget_set_rect(&panel->base, 0.0, 0.0,
                          (double)window->pixel_width,
                          (double)window->pixel_height);
    my_ui_widget_set_anchor(&panel->base, 0.0, 0.0);
}

static void demo_layout_ui(demo_app* app) {
    double width;
    double height;
    double left;
    double top;

    if (app == NULL || !my_window_valid(app->window)) {
        return;
    }
    width = (double)app->window->pixel_width;
    height = (double)app->window->pixel_height;

    demo_fill_backdrop(app->menu_backdrop, app->window);
    demo_fill_backdrop(app->pause_backdrop, app->window);

    left = (width - 380.0) * 0.5;
    top = (height - 280.0) * 0.5;
    if (left < 0.0) left = 0.0;
    if (top < 0.0) top = 0.0;

    if (app->pause_dialog != NULL) {
        my_ui_widget_set_rect(&app->pause_dialog->base, left, top, 380.0, 280.0);
        my_ui_widget_set_anchor(&app->pause_dialog->base, 0.0, 0.0);
    }
    if (app->pause_title != NULL) {
        my_ui_widget_set_rect(&app->pause_title->base, 0.0, top + 22.0, 0.0, 0.0);
        my_ui_widget_set_anchor(&app->pause_title->base, 0.5, 0.0);
    }
    if (app->pause_hint != NULL) {
        my_ui_widget_set_rect(&app->pause_hint->base, 0.0, top + 68.0, 0.0, 0.0);
        my_ui_widget_set_anchor(&app->pause_hint->base, 0.5, 0.0);
    }
    if (app->pause_resume != NULL) {
        my_ui_widget_set_rect(&app->pause_resume->base, left + 90.0, top + 112.0,
                              200.0, 40.0);
        my_ui_widget_set_anchor(&app->pause_resume->base, 0.0, 0.0);
    }
    if (app->pause_menu != NULL) {
        my_ui_widget_set_rect(&app->pause_menu->base, left + 90.0, top + 164.0,
                              200.0, 40.0);
        my_ui_widget_set_anchor(&app->pause_menu->base, 0.0, 0.0);
    }
    if (app->pause_quit != NULL) {
        my_ui_widget_set_rect(&app->pause_quit->base, left + 90.0, top + 216.0,
                              200.0, 40.0);
        my_ui_widget_set_anchor(&app->pause_quit->base, 0.0, 0.0);
    }

    my_ui_update(app->menu_ui);
    my_ui_update(app->hud_ui);
    my_ui_update(app->pause_ui);
}

static int demo_window_event(my_object* self, my_event* ev, void* userdata) {
    demo_app* app = (demo_app*)userdata;

    (void)self;
    if (app != NULL && ev->type == MY_EV_RESIZE) {
        demo_layout_ui(app);
    }
    return MY_EV_CONTINUE;
}

/* --------------------------------------------------------------------------
 * UI 点击回调
 * -------------------------------------------------------------------------- */
static int on_menu_start(my_object* self, my_event* ev, void* userdata) {
    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        demo_start_game((demo_app*)userdata);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static int on_menu_quit(my_object* self, my_event* ev, void* userdata) {
    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        demo_quit_game((demo_app*)userdata);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static int on_hud_pause(my_object* self, my_event* ev, void* userdata) {
    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        demo_pause_game((demo_app*)userdata);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static int on_pause_resume(my_object* self, my_event* ev, void* userdata) {
    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        demo_resume_game((demo_app*)userdata);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static int on_pause_menu(my_object* self, my_event* ev, void* userdata) {
    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        demo_return_to_menu((demo_app*)userdata);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static int on_pause_quit(my_object* self, my_event* ev, void* userdata) {
    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        demo_quit_game((demo_app*)userdata);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

/* --------------------------------------------------------------------------
 * UI 构建
 * -------------------------------------------------------------------------- */
static my_ui_button* demo_make_button(my_ui* ui, double x, double y,
                                      double w, double h, my_font* font,
                                      const char* text, double r, double g,
                                      double b) {
    my_ui_button* button = my_ui_button_new(ui, x, y, w, h, font, text, r, g, b);

    if (button != NULL) {
        my_ui_widget_set_anchor(&button->base, 0.5, 0.5);
    }
    return button;
}

static int demo_build_ui(demo_app* app) {
    my_window* window = app->window;
    my_font* font = app->font;
    my_font* big = app->font_big != NULL ? app->font_big : app->font;

    app->menu_ui = my_game_create_ui(app->game);
    app->hud_ui = my_game_create_ui(app->game);
    app->pause_ui = my_game_create_ui(app->game);
    if (app->menu_ui == NULL || app->hud_ui == NULL || app->pause_ui == NULL) {
        return 0;
    }

    my_game_obj_set_z(&app->menu_ui->base, 1100.0);
    my_game_obj_set_z(&app->hud_ui->base, 1200.0);
    my_game_obj_set_z(&app->pause_ui->base, 1300.0);

    demo_set_ui_visible(app->hud_ui, 0);
    demo_set_ui_visible(app->pause_ui, 0);

    /* ---- 开始菜单 ---- */
    app->menu_backdrop = my_ui_panel_new(app->menu_ui, 0.0, 0.0,
                                         (double)window->pixel_width,
                                         (double)window->pixel_height,
                                         0.04, 0.06, 0.10, 0.86);
    if (app->menu_backdrop == NULL) {
        return 0;
    }
    my_game_obj_set_pickable(&app->menu_backdrop->base.base, 1);
    if (big != NULL) {
        app->menu_title = my_ui_label_new(app->menu_ui, big, "microYoukai",
                                           0.0, 0.0);
        if (app->menu_title != NULL) {
            my_ui_widget_set_rect(&app->menu_title->base, 0.0, -92.0, 0.0, 0.0);
            my_ui_widget_set_anchor(&app->menu_title->base, 0.5, 0.5);
            my_ui_label_set_color(app->menu_title, 0.96, 0.97, 1.0, 1.0);
        }
        app->menu_subtitle = my_ui_label_new(
            app->menu_ui, font, "start menu -> world -> modal / additive scenes",
            0.0, 0.0);
        if (app->menu_subtitle != NULL) {
            my_ui_widget_set_rect(&app->menu_subtitle->base, 0.0, -45.0, 0.0, 0.0);
            my_ui_widget_set_anchor(&app->menu_subtitle->base, 0.5, 0.5);
            my_ui_label_set_color(app->menu_subtitle, 0.72, 0.80, 0.92, 1.0);
        }
    }

    app->menu_start = demo_make_button(app->menu_ui, 0.0, 45.0, 220.0, 44.0,
                                       font, "Start Game", 0.24, 0.56, 0.82);
    app->menu_quit = demo_make_button(app->menu_ui, 0.0, 103.0, 220.0, 44.0,
                                      font, "Quit", 0.42, 0.44, 0.52);
    if (app->menu_start == NULL || app->menu_quit == NULL) {
        return 0;
    }
    (void)my_object_listen(&app->menu_start->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_menu_start, app);
    (void)my_object_listen(&app->menu_quit->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_menu_quit, app);

    /* ---- HUD ---- */
    if (font != NULL) {
        app->hud_help = my_ui_label_new(
            app->hud_ui, font,
            "WASD move | ESC pause | F3 debug layer | C follow | R reset", 12.0, 10.0);
        app->hud_status = my_ui_label_new(app->hud_ui, font, "Score 0/5", 12.0, 34.0);
        if (app->hud_help != NULL) {
            my_ui_label_set_color(app->hud_help, 0.82, 0.88, 0.96, 1.0);
        }
        if (app->hud_status != NULL) {
            my_ui_label_set_color(app->hud_status, 0.98, 0.84, 0.42, 1.0);
        }
    }
    app->hud_pause = my_ui_button_new(app->hud_ui, -12.0, 10.0, 110.0, 34.0,
                                      font, "Pause", 0.36, 0.42, 0.56);
    if (app->hud_pause == NULL) {
        return 0;
    }
    my_ui_widget_set_anchor(&app->hud_pause->base, 1.0, 0.0);
    (void)my_object_listen(&app->hud_pause->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_hud_pause, app);

    /* ---- 暂停菜单 ---- */
    app->pause_backdrop = my_ui_panel_new(app->pause_ui, 0.0, 0.0,
                                          (double)window->pixel_width,
                                          (double)window->pixel_height,
                                          0.01, 0.02, 0.04, 0.62);
    if (app->pause_backdrop == NULL) {
        return 0;
    }
    my_game_obj_set_pickable(&app->pause_backdrop->base.base, 1);
    app->pause_dialog = my_ui_panel_new(app->pause_ui, 0.0, 0.0, 380.0, 280.0,
                                        0.10, 0.12, 0.17, 0.97);
    if (app->pause_dialog == NULL) {
        return 0;
    }
    my_game_obj_set_z(&app->pause_dialog->base.base, 0.5);

    if (big != NULL) {
        app->pause_title = my_ui_label_new(app->pause_ui, big, "Paused", 0.0, 0.0);
        if (app->pause_title != NULL) {
            my_ui_label_set_color(app->pause_title, 0.96, 0.97, 1.0, 1.0);
        }
    }
    if (font != NULL) {
        app->pause_hint = my_ui_label_new(app->pause_ui, font,
                                          "modal scene: world is frozen and input-blocked",
                                          0.0, 0.0);
        if (app->pause_hint != NULL) {
            my_ui_label_set_color(app->pause_hint, 0.72, 0.80, 0.92, 1.0);
        }
    }
    app->pause_resume = my_ui_button_new(app->pause_ui, 0.0, 0.0, 200.0, 40.0,
                                         font, "Resume", 0.24, 0.56, 0.82);
    app->pause_menu = my_ui_button_new(app->pause_ui, 0.0, 0.0, 200.0, 40.0,
                                       font, "Main Menu", 0.34, 0.44, 0.62);
    app->pause_quit = my_ui_button_new(app->pause_ui, 0.0, 0.0, 200.0, 40.0,
                                       font, "Quit", 0.42, 0.44, 0.52);
    if (app->pause_resume == NULL || app->pause_menu == NULL ||
        app->pause_quit == NULL) {
        return 0;
    }
    (void)my_object_listen(&app->pause_resume->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_pause_resume, app);
    (void)my_object_listen(&app->pause_menu->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_pause_menu, app);
    (void)my_object_listen(&app->pause_quit->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_pause_quit, app);

    demo_layout_ui(app);
    return 1;
}

/* --------------------------------------------------------------------------
 * 场景内容
 * -------------------------------------------------------------------------- */
static my_texture* make_demo_texture(void) {
    SDL_Surface* surface;
    my_texture* texture;
    int x;
    int y;

    surface = SDL_CreateRGBSurfaceWithFormat(0, 64, 64, 32, SDL_PIXELFORMAT_RGBA32);
    if (surface == NULL) {
        return NULL;
    }

    SDL_LockSurface(surface);
    for (y = 0; y < 64; y++) {
        Uint32* row = (Uint32*)((Uint8*)surface->pixels +
                                (size_t)y * surface->pitch);
        for (x = 0; x < 64; x++) {
            int checker = ((x / 8) + (y / 8)) & 1;
            Uint8 v = checker ? 220u : 78u;
            Uint8 r = v;
            Uint8 g = v;
            Uint8 b = v;

            if (x < 16 && y < 16) {
                r = 236u;
                g = 84u;
                b = 64u;
            }
            row[x] = SDL_MapRGBA(surface->format, r, g, b, 255u);
        }
    }
    SDL_UnlockSurface(surface);

    texture = my_texture_from_surface(surface);
    SDL_FreeSurface(surface);
    return texture;
}

void demo_camera_reset(demo_app* app) {
    if (app == NULL || !my_camera_valid(app->camera)) {
        return;
    }
    my_camera_clear_follow(app->camera);
    my_camera_set_position(app->camera, DEMO_WORLD_W * 0.5, DEMO_WORLD_H * 0.5);
    my_camera_set_rotation(app->camera, 0.0);
    my_camera_set_view_height(app->camera, my_window_view_height(app->window));
    app->camera_following = 0;
}

static void demo_reset_game(demo_app* app) {
    static const double coin_x[5] = { 3.0, 5.8, 8.8, 10.5, 6.2 };
    static const double coin_y[5] = { 7.2, 6.0, 7.4, 4.5, 3.5 };
    int i;

    if (app == NULL || !my_game_obj_valid(app->player)) {
        return;
    }
    my_game_obj_set_position(app->player, 6.4, 2.4);
    my_game_obj_set_scale(app->player, 1.0, 1.0);
    my_game_obj_set_color(app->player, 1.0, 1.0, 1.0, 1.0);
    for (i = 0; i < 5; i++) {
        my_game_obj* coin = app->coins[i];

        if (!my_game_obj_valid(coin)) {
            continue;
        }
        my_game_obj_set_position(coin, coin_x[i], coin_y[i]);
        my_game_obj_set_visible(coin, 1);
        my_game_obj_set_rotation(coin, 15.0 * (double)i);
    }
    app->score = 0;
    app->player_clicks = 0;
    app->hud_tick = 0;
    demo_camera_reset(app);
    demo_refresh_hud(app);
}

static void demo_menu_orb_layout(demo_app* app) {
    static const double px[3] = { 2.0, 6.4, 10.8 };
    static const double py[3] = { 7.6, 8.6, 7.0 };
    int i;

    for (i = 0; i < 3; i++) {
        if (my_game_obj_valid(app->menu_orbs[i])) {
            my_game_obj_set_position(app->menu_orbs[i], px[i], py[i]);
        }
    }
}

static int demo_make_menu(demo_app* app, my_scene* scene) {
    static const double colors[3][3] = {
        { 0.88, 0.38, 0.30 },
        { 0.30, 0.78, 0.52 },
        { 0.32, 0.56, 0.94 }
    };
    int i;

    if (!my_scene_valid(scene)) {
        return 0;
    }
    app->menu_scene = scene;
    app->menu_time = 0.0;
    for (i = 0; i < 3; i++) {
        my_game_obj* orb = my_game_obj_new("menu.orb", 1.25, 1.25);

        if (orb == NULL) {
            app->menu_orbs[i] = NULL;
            continue;
        }
        my_game_obj_set_color(orb, colors[i][0], colors[i][1], colors[i][2], 0.95);
        my_game_obj_set_rotation(orb, 20.0 * (double)i);
        if (my_game_obj_add_child((my_game_obj*)scene, orb) != MY_OK) {
            my_object_destroy(&orb->base);
            app->menu_orbs[i] = NULL;
            continue;
        }
        app->menu_orbs[i] = orb;
    }
    demo_menu_orb_layout(app);
    return 1;
}

/* 在窗口层消费 ESC。窗口内建的 ESC=关闭监听器优先级为 -1000，会在场景
 * update 之前将窗口标记为关闭。此处以更高优先级消费 ESC，实际语义由当前
 * 场景 update 决定（菜单退出、世界暂停或暂停恢复）。输入通知链在事件
 * 派发之前执行，因此 my_input_pressed("pause") 仍然有效。 */
static int demo_escape_gate(my_object* self, my_event* ev, void* userdata) {
    (void)self;
    (void)userdata;
    if (ev->type == MY_EV_KEY_DOWN && ev->key == SDLK_ESCAPE) {
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static int player_events(my_object* self, my_event* ev, void* userdata) {
    demo_app* app = (demo_app*)userdata;

    (void)self;
    if (app == NULL) {
        return MY_EV_CONTINUE;
    }
    if (ev->type == MY_EV_MOUSE_DOWN && ev->button == 1) {
        app->player_clicks++;
        my_game_obj_set_color(app->player, 0.98, 0.74, 0.28, 1.0);
        return MY_EV_CONSUMED;
    }
    if (ev->type == MY_EV_MOUSE_ENTER) {
        my_game_obj_set_alpha(app->player, 0.82);
        return MY_EV_CONSUMED;
    }
    if (ev->type == MY_EV_MOUSE_LEAVE) {
        my_game_obj_set_alpha(app->player, 1.0);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static int play_events(my_object* self, my_event* ev, void* userdata) {
    demo_app* app = (demo_app*)userdata;

    (void)self;
    if (app == NULL || ev->type != MY_EV_WHEEL || ev->wheel_y == 0.0) {
        return MY_EV_CONTINUE;
    }
    my_camera_zoom_by(app->camera, pow(1.15, ev->wheel_y));
    return MY_EV_CONSUMED;
}

static my_scene* demo_make_play(demo_app* app) {
    my_scene* scene;
    my_texture* texture;
    static const double coin_x[5] = { 3.0, 5.8, 8.8, 10.5, 6.2 };
    static const double coin_y[5] = { 7.2, 6.0, 7.4, 4.5, 3.5 };
    int i;

    scene = my_scene_new(app->window, "demo.play");
    if (scene == NULL) {
        return NULL;
    }

    texture = make_demo_texture();
    app->player = my_game_obj_new("player", 1.2, 1.2);
    if (app->player == NULL) {
        my_scene_destroy(scene);
        return NULL;
    }
    if (texture != NULL) {
        my_game_obj_set_texture(app->player, texture);
        my_texture_put(texture);
    }
    my_game_obj_set_color(app->player, 1.0, 1.0, 1.0, 1.0);
    if (my_game_obj_add_child((my_game_obj*)scene, app->player) != MY_OK) {
        my_object_destroy(&app->player->base);
        app->player = NULL;
        my_scene_destroy(scene);
        return NULL;
    }
    (void)my_object_listen(&app->player->base,
                           MY_EV_MASK(MY_EV_MOUSE_ENTER) |
                           MY_EV_MASK(MY_EV_MOUSE_LEAVE) |
                           MY_EV_MASK(MY_EV_MOUSE_DOWN),
                           10, player_events, app);

    for (i = 0; i < 5; i++) {
        my_game_obj* coin = my_game_obj_new("coin", 0.55, 0.55);

        if (coin == NULL) {
            app->coins[i] = NULL;
            continue;
        }
        my_game_obj_set_color(coin, 0.98, 0.78, 0.24, 1.0);
        my_game_obj_set_position(coin, coin_x[i], coin_y[i]);
        if (my_game_obj_add_child((my_game_obj*)scene, coin) != MY_OK) {
            my_object_destroy(&coin->base);
            app->coins[i] = NULL;
            continue;
        }
        app->coins[i] = coin;
    }

    my_scene_set_ops(scene, &g_play_ops, app);
    (void)my_object_listen(&scene->base.base, MY_EV_MASK(MY_EV_WHEEL), 20,
                           play_events, app);
    return scene;
}

static my_scene* demo_make_scene_with_ops(demo_app* app, const char* name,
                                           const my_scene_ops* ops) {
    my_scene* scene = my_scene_new(app->window, name);

    if (scene != NULL) {
        my_scene_set_ops(scene, ops, app);
    }
    return scene;
}

/* --------------------------------------------------------------------------
 * 场景生命周期 + update
 * -------------------------------------------------------------------------- */
static void menu_enter(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    if (app == NULL) {
        return;
    }
    app->menu_scene = self;
    demo_set_ui_visible(app->menu_ui, 1);
    demo_set_ui_visible(app->hud_ui, 0);
    demo_set_ui_visible(app->pause_ui, 0);
    demo_layout_ui(app);
}

static void menu_leave(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    if (app != NULL) {
        demo_set_ui_visible(app->menu_ui, 0);
        if (app->menu_scene == self) {
            app->menu_scene = NULL;
        }
    }
}

static void menu_update(my_scene* self, double dt) {
    demo_app* app = (demo_app*)my_scene_userdata(self);
    int i;

    if (app == NULL) {
        return;
    }
    app->menu_time += dt;
    for (i = 0; i < 3; i++) {
        if (my_game_obj_valid(app->menu_orbs[i])) {
            my_game_obj_set_rotation(app->menu_orbs[i],
                                     app->menu_time * 38.0 + 90.0 * (double)i);
        }
    }
    if (my_input_pressed(app->input, "confirm")) {
        demo_start_game(app);
    }
    if (my_input_pressed(app->input, "pause")) {
        demo_quit_game(app);
    }
}

static void play_enter(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    if (app == NULL) {
        return;
    }
    app->play_scene = self;
    app->game_paused = 0;
    demo_set_ui_visible(app->menu_ui, 0);
    demo_set_ui_visible(app->hud_ui, 1);
    demo_set_ui_visible(app->pause_ui, 0);
    demo_reset_game(app);
    demo_layout_ui(app);
}

static void play_leave(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);
    int i;

    if (app == NULL) {
        return;
    }
    demo_set_ui_visible(app->hud_ui, 0);
    if (app->play_scene == self) {
        app->play_scene = NULL;
    }
    app->player = NULL;
    for (i = 0; i < 5; i++) {
        app->coins[i] = NULL;
    }
    my_camera_clear_follow(app->camera);
    app->camera_following = 0;
}

static void play_pause(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    (void)self;
    if (app != NULL) {
        app->game_paused = 1;
        demo_refresh_hud(app);
    }
}

static void play_resume(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    (void)self;
    if (app != NULL) {
        app->game_paused = 0;
        demo_refresh_hud(app);
    }
}

static void demo_collect_coins(demo_app* app) {
    double px;
    double py;
    int i;

    if (app == NULL || !my_game_obj_valid(app->player)) {
        return;
    }
    px = my_game_obj_world_x(app->player);
    py = my_game_obj_world_y(app->player);
    for (i = 0; i < 5; i++) {
        my_game_obj* coin = app->coins[i];

        if (!my_game_obj_valid(coin) || coin->visible == 0) {
            continue;
        }
        if (fabs(my_game_obj_world_x(coin) - px) < 0.78 &&
            fabs(my_game_obj_world_y(coin) - py) < 0.78) {
            my_game_obj_set_visible(coin, 0);
            app->score++;
        }
    }
}

static void play_update(my_scene* self, double dt) {
    demo_app* app = (demo_app*)my_scene_userdata(self);
    double ax;
    double ay;
    double px;
    double py;
    double half;
    double zoom_axis;
    double yaw_axis;

    if (app == NULL || !my_game_obj_valid(app->player)) {
        return;
    }

    if (my_input_pressed(app->input, "pause")) {
        demo_pause_game(app);
    }
    if (my_input_pressed(app->input, "debug")) {
        demo_toggle_debug(app);
    }
    if (my_input_pressed(app->input, "reset")) {
        demo_reset_game(app);
    }
    if (my_input_pressed(app->input, "camera_reset")) {
        demo_camera_reset(app);
    }
    if (my_input_pressed(app->input, "follow")) {
        if (app->camera_following) {
            my_camera_clear_follow(app->camera);
            app->camera_following = 0;
        } else {
            my_camera_follow(app->camera, app->player, 5.0);
            app->camera_following = 1;
        }
    }
    zoom_axis = my_input_axis(app->input, "camera_zoom");
    yaw_axis = my_input_axis(app->input, "camera_yaw");
    if (zoom_axis != 0.0) {
        my_camera_zoom_by(app->camera, exp(zoom_axis * dt * 2.0));
    }
    if (yaw_axis != 0.0) {
        my_camera_set_rotation(
            app->camera,
            my_camera_world_rotation(app->camera) + yaw_axis * dt * 45.0);
    }

    ax = my_input_axis(app->input, "move_x");
    ay = my_input_axis(app->input, "move_y");
    if (ax != 0.0 || ay != 0.0) {
        px = my_game_obj_world_x(app->player) + ax * 4.5 * dt;
        py = my_game_obj_world_y(app->player) + ay * 4.5 * dt;
        half = 0.6;
        if (px < half) px = half;
        if (px > DEMO_WORLD_W - half) px = DEMO_WORLD_W - half;
        if (py < half) py = half;
        if (py > DEMO_WORLD_H - half) py = DEMO_WORLD_H - half;
        my_game_obj_set_position(app->player, px, py);
    }

    demo_collect_coins(app);
    demo_refresh_hud(app);
}

static void pause_enter(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    if (app == NULL) {
        return;
    }
    app->pause_scene = self;
    app->game_paused = 1;
    demo_set_ui_visible(app->pause_ui, 1);
    demo_layout_ui(app);
    demo_refresh_hud(app);
}

static void pause_leave(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    if (app != NULL) {
        demo_set_ui_visible(app->pause_ui, 0);
        if (app->pause_scene == self) {
            app->pause_scene = NULL;
        }
        app->game_paused = 0;
    }
}

static void pause_update(my_scene* self, double dt) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    (void)dt;
    if (app != NULL && my_input_pressed(app->input, "pause")) {
        demo_resume_game(app);
    }
}

static void debug_enter(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    if (app != NULL) {
        app->debug_scene = self;
        app->overlay_on = 1;
        demo_refresh_hud(app);
    }
}

static void debug_leave(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    if (app != NULL) {
        if (app->debug_scene == self) {
            app->debug_scene = NULL;
        }
        app->overlay_on = 0;
        demo_refresh_hud(app);
    }
}

static void debug_update(my_scene* self, double dt) {
    demo_app* app = (demo_app*)my_scene_userdata(self);
    my_game_obj* marker;

    if (app == NULL || !my_game_obj_valid(app->player)) {
        return;
    }
    marker = my_game_obj_first_child(&self->base);
    if (!my_game_obj_valid(marker)) {
        return;
    }
    my_game_obj_set_position(marker,
                             my_game_obj_world_x(app->player),
                             my_game_obj_world_y(app->player));
    my_game_obj_set_rotation(marker,
                             my_game_obj_world_rotation(marker) + dt * 120.0);
}

static const my_scene_ops g_menu_ops = {
    menu_enter, menu_leave, NULL, NULL, menu_update
};
static const my_scene_ops g_play_ops = {
    play_enter, play_leave, play_pause, play_resume, play_update
};
static const my_scene_ops g_pause_ops = {
    pause_enter, pause_leave, NULL, NULL, pause_update
};
static const my_scene_ops g_debug_ops = {
    debug_enter, debug_leave, NULL, NULL, debug_update
};

/* --------------------------------------------------------------------------
 * 场景切换
 * -------------------------------------------------------------------------- */
void demo_start_game(demo_app* app) {
    my_scene* play;

    if (app == NULL || app->play_scene != NULL) {
        return;
    }
    play = demo_make_play(app);
    if (play == NULL) {
        return;
    }
    app->play_scene = play;
    if (my_game_replace_scene(app->game, play) != MY_OK) {
        int i;

        app->play_scene = NULL;
        app->player = NULL;
        for (i = 0; i < 5; i++) {
            app->coins[i] = NULL;
        }
        my_scene_destroy(play);
        return;
    }
    demo_play_click(app);
}

void demo_pause_game(demo_app* app) {
    my_scene* pause;

    if (app == NULL || app->pause_scene != NULL || app->play_scene == NULL) {
        return;
    }
    pause = demo_make_scene_with_ops(app, "demo.pause", &g_pause_ops);
    if (pause == NULL) {
        return;
    }
    app->pause_scene = pause;
    if (my_game_push_scene(app->game, pause, MY_SCENE_MODE_MODAL) != MY_OK) {
        app->pause_scene = NULL;
        my_scene_destroy(pause);
        return;
    }
    demo_play_click(app);
}

static void demo_resume_game(demo_app* app) {
    if (app == NULL || app->pause_scene == NULL) {
        return;
    }
    if (my_game_pop_scene(app->game) == MY_OK) {
        app->pause_scene = NULL;
        demo_play_click(app);
    }
}

static void demo_return_to_menu(demo_app* app) {
    my_scene* menu;

    if (app == NULL || app->menu_scene != NULL) {
        return;
    }
    menu = demo_make_scene_with_ops(app, "demo.menu", &g_menu_ops);
    if (menu == NULL) {
        return;
    }
    if (!demo_make_menu(app, menu)) {
        my_scene_destroy(menu);
        return;
    }
    app->menu_scene = menu;
    if (my_game_replace_scene(app->game, menu) != MY_OK) {
        app->menu_scene = NULL;
        my_scene_destroy(menu);
        return;
    }
    demo_play_click(app);
}

static void demo_toggle_debug(demo_app* app) {
    my_scene* debug;
    my_game_obj* marker;

    if (app == NULL) {
        return;
    }
    if (app->debug_scene != NULL) {
        if (my_game_pop_scene(app->game) == MY_OK) {
            app->debug_scene = NULL;
            demo_play_click(app);
        }
        return;
    }

    debug = demo_make_scene_with_ops(app, "demo.debug", &g_debug_ops);
    if (debug == NULL) {
        return;
    }
    marker = my_game_obj_new("debug.marker", 1.8, 1.8);
    if (marker == NULL ||
        my_game_obj_add_child((my_game_obj*)debug, marker) != MY_OK) {
        if (marker != NULL) {
            my_object_destroy(&marker->base);
        }
        my_scene_destroy(debug);
        return;
    }
    my_game_obj_set_color(marker, 0.28, 0.94, 0.82, 0.22);
    my_game_obj_set_pickable(marker, 0);
    if (app->player != NULL) {
        my_game_obj_set_position(marker, my_game_obj_world_x(app->player),
                                 my_game_obj_world_y(app->player));
    }
    app->debug_scene = debug;
    if (my_game_push_scene(app->game, debug, MY_SCENE_MODE_ADDITIVE) != MY_OK) {
        app->debug_scene = NULL;
        my_scene_destroy(debug);
        return;
    }
    demo_play_click(app);
}

static void demo_quit_game(demo_app* app) {
    if (app != NULL) {
        my_game_quit(app->game);
    }
}

/* --------------------------------------------------------------------------
 * HUD / 背景绘制 / 截图
 * -------------------------------------------------------------------------- */
static void demo_refresh_hud(demo_app* app) {
    char status[192];

    if (app == NULL || app->hud_status == NULL) {
        return;
    }
    snprintf(status, sizeof(status),
             "Score %d/5  |  clicks %d  |  %s%s  |  %s",
             app->score, app->player_clicks,
             app->game_paused ? "PAUSED" : "running",
             app->overlay_on ? " + debug" : "",
             app->camera_following ? "follow" : "free camera");
    if (my_ui_label_string(app->hud_status) == NULL ||
        strcmp(my_ui_label_string(app->hud_status), status) != 0) {
        (void)my_ui_label_set_text(app->hud_status, status);
    }
}

static void demo_world_draw(my_game* game, my_renderer* renderer, void* userdata) {
    demo_app* app = (demo_app*)userdata;

    (void)game;
    if (app != NULL && app->show_grid) {
        my_camera_view_draw_grid(app->view, renderer, 1.0,
                                 0.18, 0.20, 0.24, 1.0);
        my_camera_view_draw_axes(app->view, renderer);
    }
}

static void demo_before_present(my_game* game, my_renderer* renderer,
                                void* userdata) {
    demo_app* app = (demo_app*)userdata;

    if (app == NULL || app->shot_path == NULL ||
        my_game_frame_count(game) != 1) {
        return;
    }
    if (my_renderer_screenshot(renderer, app->shot_path) == MY_OK) {
        printf("[demo] screenshot: %s\n", app->shot_path);
    } else {
        printf("[demo] screenshot failed: %s\n", SDL_GetError());
    }
    app->shot_path = NULL;
}

/* --------------------------------------------------------------------------
 * 创建 / 释放 / 运行
 * -------------------------------------------------------------------------- */
void demo_free(demo_app* app) {
    if (app == NULL) {
        return;
    }
    if (app->resize_listener != NULL) {
        my_object_unlisten(app->resize_listener);
        app->resize_listener = NULL;
    }
    if (app->escape_listener != NULL) {
        my_object_unlisten(app->escape_listener);
        app->escape_listener = NULL;
    }
    my_game_set_world_draw(app->game, NULL, NULL);
    my_game_set_before_present(app->game, NULL, NULL);
    my_camera_clear_follow(app->camera);
    my_font_put(app->font);
    my_font_put(app->font_big);
    my_sound_put(app->click);
    app->click = NULL;
    my_game_free(app->game);
    free(app);
}

demo_app* demo_create(void) {
    demo_app* app;
    const char* font_path;

    app = (demo_app*)calloc(1, sizeof(*app));
    if (app == NULL) {
        return NULL;
    }
    app->game = my_game_new(
        "microYoukai " MY_VERSION_STRING
        " scenes: menu -> world -> modal/additive",
        DEMO_WINDOW_W, DEMO_WINDOW_H);
    if (app->game == NULL) {
        free(app);
        return NULL;
    }
    app->window = my_game_window(app->game);
    app->renderer = my_game_renderer(app->game);
    app->input = my_game_input(app->game);
    app->camera = my_game_camera(app->game);
    app->view = my_game_view(app->game);
    app->show_grid = 1;
    app->click = demo_load_click(my_game_audio(app->game));

    font_path = demo_find_font_path();
    if (font_path != NULL) {
        app->font = my_font_load(font_path, 16);
        app->font_big = my_font_load(font_path, 34);
    }
    if (app->font == NULL) {
        printf("[demo] no usable system font; UI text disabled (%s)\n",
               SDL_GetError());
    }

    my_input_bind_key_pair(app->input, "move_x", SDLK_a, SDLK_d);
    my_input_bind_key_pair(app->input, "move_x", SDLK_LEFT, SDLK_RIGHT);
    my_input_bind_key_pair(app->input, "move_y", SDLK_s, SDLK_w);
    my_input_bind_key_pair(app->input, "move_y", SDLK_DOWN, SDLK_UP);
    my_input_bind_key(app->input, "pause", SDLK_ESCAPE);
    my_input_bind_key(app->input, "debug", SDLK_F3);
    my_input_bind_key(app->input, "reset", SDLK_r);
    my_input_bind_key(app->input, "follow", SDLK_c);
    my_input_bind_key(app->input, "camera_reset", SDLK_z);
    my_input_bind_key_pair(app->input, "camera_zoom", SDLK_MINUS, SDLK_EQUALS);
    my_input_bind_key_pair(app->input, "camera_yaw", SDLK_q, SDLK_e);
    my_input_bind_key(app->input, "confirm", SDLK_RETURN);
    my_input_bind_key(app->input, "confirm", SDLK_SPACE);
    my_input_bind_gamepad_axis(app->input, "move_x",
                               SDL_CONTROLLER_AXIS_LEFTX, 0);
    my_input_bind_gamepad_axis(app->input, "move_y",
                               SDL_CONTROLLER_AXIS_LEFTY, 1);
    my_input_bind_gamepad_button(app->input, "reset",
                                 SDL_CONTROLLER_BUTTON_Y);
    my_input_bind_gamepad_button(app->input, "pause",
                                 SDL_CONTROLLER_BUTTON_START);

    if (!demo_build_ui(app)) {
        printf("[demo] UI creation failed: %s\n", SDL_GetError());
        demo_free(app);
        return NULL;
    }

    if (!demo_make_menu(app, my_game_scene(app->game))) {
        demo_free(app);
        return NULL;
    }
    my_scene_set_ops(app->menu_scene, &g_menu_ops, app);

    app->resize_listener = my_object_listen(
        &app->window->base.base, MY_EV_MASK(MY_EV_RESIZE), 0,
        demo_window_event, app);
    app->escape_listener = my_object_listen(
        &app->window->base.base, MY_EV_MASK(MY_EV_KEY_DOWN), 500,
        demo_escape_gate, app);
    my_game_set_world_draw(app->game, demo_world_draw, app);
    my_game_set_before_present(app->game, demo_before_present, app);
    demo_layout_ui(app);
    return app;
}

int run_demo(int frames, const char* shot_path) {
    demo_app* app;
    int rc;
    int i;

    app = demo_create();
    if (app == NULL) {
        char message[512];
        const char* detail = SDL_GetError();

        printf("[demo] initialization failed: %s\n", detail);
        (void)snprintf(message, sizeof(message), "初始化失败\n\n%s", detail);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "microYoukai",
                                 message, NULL);
        return 1;
    }
    app->shot_path = shot_path;

    printf("=== microYoukai scene demo ===\n");
    printf("  version: %s (%#06x)\n", my_version_string(), my_version_number());
    printf("  GL     : %s\n", my_renderer_gl_version(app->renderer));
    printf("  device : %s\n", my_renderer_gl_renderer(app->renderer));
    printf("  MSAA   : %d samples, vsync %s\n",
           my_window_msaa_samples(app->window),
           my_window_vsync(app->window) ? "on" : "off");
    {
        my_audio* audio = my_game_audio(app->game);

        if (my_audio_available(audio)) {
            printf("  audio  : %d Hz, %d ch, %d voices, decoders %#x\n",
                   my_audio_frequency(audio), my_audio_channels(audio),
                   my_audio_channel_count(audio),
                   my_audio_decoder_flags(audio));
        } else {
            printf("  audio  : silent fallback (%s)\n",
                   my_audio_error(audio));
        }
    }
    {
        int pads = my_window_gamepad_count(app->window);

        printf("  gamepads : %d", pads);
        for (i = 0; i < pads; i++) {
            const char* name = my_window_gamepad_name(app->window, i);

            if (name[0] != '\0') {
                printf(" [%d] %s", i, name);
            }
        }
        printf("\n");
    }
    printf("  scene  : start menu (root); Start replaces it with the world\n");
    printf("--- controls ---\n");
    printf("  Enter / Start Game       : enter the world scene\n");
    printf("  WASD / arrows / left stick : move\n");
    printf("  ESC / gamepad Start      : pause modal (block update + input)\n");
    printf("  F3                       : toggle additive debug scene\n");
    printf("  C / Z                    : camera follow / reset\n");
    printf("  +/- / wheel              : camera zoom\n");
    printf("  Q / E                    : camera yaw\n");
    printf("  R / gamepad Y            : reset world\n");
    printf("----------------\n");

    rc = my_game_run_frames(app->game, frames);

    printf("[demo] frames=%lu, scenes=%d, updates(menu=%lu play=%lu pause=%lu debug=%lu)\n",
           my_game_frame_count(app->game), my_game_scene_count(app->game),
           app->menu_scene != NULL ? my_scene_update_count(app->menu_scene) : 0,
           app->play_scene != NULL ? my_scene_update_count(app->play_scene) : 0,
           app->pause_scene != NULL ? my_scene_update_count(app->pause_scene) : 0,
           app->debug_scene != NULL ? my_scene_update_count(app->debug_scene) : 0);
    printf("[demo] score=%d, clicks=%d, overlay=%s, paused=%s\n",
           app->score, app->player_clicks,
           app->overlay_on ? "on" : "off",
           app->game_paused ? "yes" : "no");

    demo_free(app);
    return rc == MY_OK ? 0 : 1;
}
