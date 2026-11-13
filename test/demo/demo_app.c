/* ===========================================================================
 * test/demo/demo_app.c - alpha5.0 demo：window + stage + scene-owned UI
 * =========================================================================== */
#include "demo.h"
#include "demo_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEMO_WORLD_W 12.8
#define DEMO_WORLD_H 9.6

static const my_scene_ops g_menu_ops;
static const my_scene_ops g_play_ops;
static const my_scene_ops g_pause_ops;
static const my_scene_ops g_debug_ops;

static void demo_layout_ui(demo_app* app);
static void demo_refresh_hud(demo_app* app);
static void demo_resume_game(demo_app* app);
void demo_return_to_menu(demo_app* app);
static void demo_quit_game(demo_app* app);
void demo_toggle_debug(demo_app* app);

/* --------------------------------------------------------------------------
 * 合成音效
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
    if (app != NULL && app->click != NULL) {
        (void)my_audio_play(app->audio, app->click, 0, 0.35f);
    }
}

/* --------------------------------------------------------------------------
 * 布局
 * -------------------------------------------------------------------------- */
static void demo_fill_panel(my_ui_panel* panel, my_window* window) {
    if (panel == NULL || !my_window_valid(window)) {
        return;
    }
    my_ui_widget_set_rect(&panel->base, 0.0, 0.0,
                          (double)window->pixel_width,
                          (double)window->pixel_height);
    my_ui_widget_set_anchor(&panel->base, 0.0, 0.0);
}

static void demo_layout_ui(demo_app* app) {
    if (app == NULL || !my_window_valid(app->window)) {
        return;
    }
    demo_fill_panel(app->menu_backdrop, app->window);
    demo_fill_panel(app->pause_backdrop, app->window);
}

static int demo_window_event(my_object* self, my_event* ev, void* userdata) {
    demo_app* app = (demo_app*)userdata;

    (void)self;
    if (app != NULL && ev->type == MY_EV_RESIZE) {
        demo_layout_ui(app);
    }
    return MY_EV_CONTINUE;
}

static int demo_escape_gate(my_object* self, my_event* ev, void* userdata) {
    demo_app* app = (demo_app*)userdata;

    (void)self;
    if (app == NULL || ev->type != MY_EV_KEY_DOWN || ev->key != SDLK_ESCAPE) {
        return MY_EV_CONTINUE;
    }
    if (app->pause_scene != NULL) {
        demo_resume_game(app);
    } else if (app->play_scene != NULL) {
        demo_pause_game(app);
    } else {
        demo_quit_game(app);
    }
    return MY_EV_CONSUMED;
}

static int demo_is_pointer_event(int type) {
    return type == MY_EV_MOUSE_MOVE || type == MY_EV_MOUSE_DOWN ||
           type == MY_EV_MOUSE_UP || type == MY_EV_WHEEL;
}

void demo_sync_focus(demo_app* app) {
    my_scene* top;
    my_ui_dispatcher* input;

    if (app == NULL || app->stage == NULL) {
        return;
    }
    top = my_stage_top(app->stage);
    input = my_window_ui_dispatcher(app->window);
    if (top != NULL && top->view != NULL && input != NULL) {
        my_ui_dispatcher_set_focus(input, &top->view->base.base);
    }
}

void demo_dispatch_event(demo_app* app, my_event* ev) {
    int modal;
    int i;

    if (app == NULL || ev == NULL || app->stage == NULL) {
        return;
    }
    if (ev->type == MY_EV_MOUSE_LEAVE || ev->type == MY_EV_WINDOW_LEAVE ||
        ev->type == MY_EV_FOCUS_OUT) {
        for (i = 0; i < my_stage_scene_count(app->stage); i++) {
            my_dispatcher_clear_pointer(
                my_scene_dispatcher(my_stage_scene_at(app->stage, i)));
        }
        return;
    }

    /* 最上层 modal 及其上方场景构成活动区；下方场景不接收输入。 */
    modal = -1;
    for (i = my_stage_scene_count(app->stage) - 1; i >= 0; i--) {
        my_scene* scene = my_stage_scene_at(app->stage, i);

        if (my_scene_get_mode(scene) == MY_SCENE_MODE_MODAL) {
            modal = i;
            break;
        }
    }
    for (i = my_stage_scene_count(app->stage) - 1; i >= 0; i--) {
        my_event copy;
        my_scene* scene = my_stage_scene_at(app->stage, i);

        if (i < modal) {
            break;
        }
        if (!my_scene_entered(scene)) {
            continue;
        }
        copy = *ev;
        if (demo_is_pointer_event(ev->type) && scene->view != NULL &&
            (ev->flags & MY_EVF_HAS_PIXEL) != 0u) {
            my_camera_view_pixel_to_world(scene->view, ev->px, ev->py,
                                          &copy.wx, &copy.wy);
        }
        if (my_scene_dispatch(scene, &copy)) {
            ev->flags |= MY_EVF_HANDLED;
            return;
        }
    }
}

void demo_update(demo_app* app, double dt) {
    int i;

    if (app == NULL || app->stage == NULL) {
        return;
    }
    for (i = 0; i < my_stage_scene_count(app->stage); i++) {
        my_scene* scene = my_stage_scene_at(app->stage, i);

        my_scene_update(scene, dt);
        if (my_scene_active(scene) && my_scene_camera(scene) != NULL) {
            my_camera_update(my_scene_camera(scene), dt);
        }
    }
}

static int demo_view_event(my_camera_view* view, my_event* ev, void* userdata) {
    demo_app* app = (demo_app*)userdata;
    int i;

    (void)view;
    if (app == NULL || ev == NULL) {
        return MY_EV_CONTINUE;
    }
    if (ev->type == MY_EV_MOUSE_LEAVE || ev->type == MY_EV_WINDOW_LEAVE ||
        ev->type == MY_EV_FOCUS_OUT) {
        for (i = 0; i < my_stage_scene_count(app->stage); i++) {
            my_dispatcher_clear_pointer(
                my_scene_dispatcher(my_stage_scene_at(app->stage, i)));
        }
        return MY_EV_CONTINUE;
    }
    demo_dispatch_event(app, ev);
    return (ev->flags & MY_EVF_HANDLED) != 0 ? MY_EV_CONSUMED : MY_EV_CONTINUE;
}

/* --------------------------------------------------------------------------
 * UI 回调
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
static int demo_build_menu_ui(demo_app* app, my_scene* scene) {
    my_ui* ui = my_scene_ui(scene);
    my_font* font = app->font;
    my_font* big = app->font_big != NULL ? app->font_big : app->font;

    if (!my_ui_valid(ui)) {
        return 0;
    }
    app->menu_ui = ui;
    app->menu_backdrop = my_ui_panel_new(ui, 0.0, 0.0,
                                         (double)app->window->pixel_width,
                                         (double)app->window->pixel_height,
                                         0.04, 0.06, 0.10, 0.86);
    if (app->menu_backdrop == NULL) {
        return 0;
    }
    my_ui_node_set_pickable(&app->menu_backdrop->base.base, 1);

    if (big != NULL) {
        app->menu_title = my_ui_label_new(ui, big, "microYoukai", 0.0, -92.0);
        if (app->menu_title != NULL) {
            my_ui_widget_set_anchor(&app->menu_title->base, 0.5, 0.5);
            my_ui_label_set_color(app->menu_title, 0.96, 0.97, 1.0, 1.0);
        }
        app->menu_subtitle = my_ui_label_new(
            ui, font, "world -> modal / additive scenes, scene-owned UI",
            0.0, -45.0);
        if (app->menu_subtitle != NULL) {
            my_ui_widget_set_anchor(&app->menu_subtitle->base, 0.5, 0.5);
            my_ui_label_set_color(app->menu_subtitle, 0.72, 0.80, 0.92, 1.0);
        }
    }

    app->menu_start = my_ui_button_new(ui, 0.0, 45.0, 220.0, 44.0,
                                       font, "Start Game", 0.24, 0.56, 0.82);
    app->menu_quit = my_ui_button_new(ui, 0.0, 103.0, 220.0, 44.0,
                                      font, "Quit", 0.42, 0.44, 0.52);
    if (app->menu_start == NULL || app->menu_quit == NULL) {
        return 0;
    }
    my_ui_widget_set_anchor(&app->menu_start->base, 0.5, 0.5);
    my_ui_widget_set_anchor(&app->menu_quit->base, 0.5, 0.5);
    (void)my_object_listen(&app->menu_start->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_menu_start, app);
    (void)my_object_listen(&app->menu_quit->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_menu_quit, app);
    return 1;
}

static int demo_build_hud_ui(demo_app* app, my_scene* scene) {
    my_ui* ui = my_scene_ui(scene);

    if (!my_ui_valid(ui)) {
        return 0;
    }
    app->hud_ui = ui;
    if (app->font != NULL) {
        app->hud_help = my_ui_label_new(
            ui, app->font,
            "WASD move | ESC pause | F3 debug layer | C follow | R reset",
            12.0, 10.0);
        app->hud_status = my_ui_label_new(ui, app->font, "Score 0/5", 12.0, 34.0);
        if (app->hud_help != NULL) {
            my_ui_label_set_color(app->hud_help, 0.82, 0.88, 0.96, 1.0);
        }
        if (app->hud_status != NULL) {
            my_ui_label_set_color(app->hud_status, 0.98, 0.84, 0.42, 1.0);
        }
    }
    app->hud_pause = my_ui_button_new(ui, -12.0, 10.0, 110.0, 34.0,
                                      app->font, "Pause", 0.36, 0.42, 0.56);
    if (app->hud_pause == NULL) {
        return 0;
    }
    my_ui_widget_set_anchor(&app->hud_pause->base, 1.0, 0.0);
    (void)my_object_listen(&app->hud_pause->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_hud_pause, app);
    return 1;
}

static int demo_build_pause_ui(demo_app* app, my_scene* scene) {
    my_ui* ui = my_scene_ui(scene);
    my_font* font = app->font;
    my_font* big = app->font_big != NULL ? app->font_big : app->font;

    if (!my_ui_valid(ui)) {
        return 0;
    }
    app->pause_ui = ui;
    app->pause_backdrop = my_ui_panel_new(ui, 0.0, 0.0,
                                          (double)app->window->pixel_width,
                                          (double)app->window->pixel_height,
                                          0.01, 0.02, 0.04, 0.62);
    if (app->pause_backdrop == NULL) {
        return 0;
    }
    my_ui_node_set_pickable(&app->pause_backdrop->base.base, 1);

    app->pause_dialog = my_ui_panel_new(ui, 0.0, 0.0, 380.0, 280.0,
                                        0.10, 0.12, 0.17, 0.97);
    if (app->pause_dialog == NULL) {
        return 0;
    }
    my_ui_widget_set_anchor(&app->pause_dialog->base, 0.5, 0.5);
    my_ui_node_set_z(&app->pause_dialog->base.base, 0.0);

    if (big != NULL) {
        app->pause_title = my_ui_label_new(ui, big, "Paused", 0.0, -95.0);
        if (app->pause_title != NULL) {
            my_ui_widget_set_anchor(&app->pause_title->base, 0.5, 0.5);
            my_ui_label_set_color(app->pause_title, 0.96, 0.97, 1.0, 1.0);
        }
    }
    if (font != NULL) {
        app->pause_hint = my_ui_label_new(
            ui, font, "modal scene: world frozen and input-blocked", 0.0, -50.0);
        if (app->pause_hint != NULL) {
            my_ui_widget_set_anchor(&app->pause_hint->base, 0.5, 0.5);
            my_ui_label_set_color(app->pause_hint, 0.72, 0.80, 0.92, 1.0);
        }
    }
    app->pause_resume = my_ui_button_new(ui, 0.0, 10.0, 200.0, 40.0,
                                         font, "Resume", 0.24, 0.56, 0.82);
    app->pause_menu = my_ui_button_new(ui, 0.0, 62.0, 200.0, 40.0,
                                       font, "Main Menu", 0.34, 0.44, 0.62);
    app->pause_quit = my_ui_button_new(ui, 0.0, 114.0, 200.0, 40.0,
                                       font, "Quit", 0.42, 0.44, 0.52);
    if (app->pause_resume == NULL || app->pause_menu == NULL ||
        app->pause_quit == NULL) {
        return 0;
    }
    my_ui_widget_set_anchor(&app->pause_resume->base, 0.5, 0.5);
    my_ui_widget_set_anchor(&app->pause_menu->base, 0.5, 0.5);
    my_ui_widget_set_anchor(&app->pause_quit->base, 0.5, 0.5);
    (void)my_object_listen(&app->pause_resume->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_pause_resume, app);
    (void)my_object_listen(&app->pause_menu->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_pause_menu, app);
    (void)my_object_listen(&app->pause_quit->base.base.base,
                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                           on_pause_quit, app);
    return 1;
}

/* --------------------------------------------------------------------------
 * 世界内容
 * -------------------------------------------------------------------------- */
static my_texture* make_demo_texture(void) {
    SDL_Surface* surface;
    my_texture* texture;
    int x;
    int y;

    surface = SDL_CreateRGBSurfaceWithFormat(0, 64, 64, 32,
                                             SDL_PIXELFORMAT_RGBA32);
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
    my_game_obj* world = &my_scene_world(scene)->base;
    int i;

    app->menu_scene = scene;
    app->menu_time = 0.0;
    if (my_scene_view(scene) != NULL) {
        my_camera_view_set_event_fn(my_scene_view(scene), demo_view_event, app);
    }
    if (!demo_build_menu_ui(app, scene)) {
        return 0;
    }
    for (i = 0; i < 3; i++) {
        my_game_obj* orb = my_game_obj_new("menu.orb", 1.25, 1.25);

        if (orb == NULL) {
            app->menu_orbs[i] = NULL;
            continue;
        }
        my_game_obj_set_color(orb, colors[i][0], colors[i][1], colors[i][2], 0.95);
        my_game_obj_set_rotation(orb, 20.0 * (double)i);
        if (my_game_obj_add_child(world, orb) != MY_OK) {
            my_object_destroy(&orb->base);
            app->menu_orbs[i] = NULL;
            continue;
        }
        app->menu_orbs[i] = orb;
    }
    my_camera_set_position(my_scene_camera(scene),
                           DEMO_WORLD_W * 0.5, DEMO_WORLD_H * 0.5);
    my_camera_set_view_height(my_scene_camera(scene),
                              my_window_view_height(app->window));
    demo_menu_orb_layout(app);
    return 1;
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
    my_scene* scene = my_scene_new(app->window, "demo.play");
    my_game_obj* world;
    my_texture* texture;
    static const double coin_x[5] = { 3.0, 5.8, 8.8, 10.5, 6.2 };
    static const double coin_y[5] = { 7.2, 6.0, 7.4, 4.5, 3.5 };
    int i;

    if (scene == NULL) {
        return NULL;
    }
    world = &my_scene_world(scene)->base;
    app->world = my_scene_world(scene);
    app->camera = my_scene_camera(scene);
    app->view = my_scene_view(scene);
    app->play_scene = scene;
    if (app->view != NULL) {
        my_camera_view_set_event_fn(app->view, demo_view_event, app);
    }

    if (!demo_build_hud_ui(app, scene)) {
        my_scene_destroy(scene);
        app->play_scene = NULL;
        return NULL;
    }

    texture = make_demo_texture();
    app->player = my_game_obj_new("player", 1.2, 1.2);
    if (app->player == NULL) {
        my_scene_destroy(scene);
        app->play_scene = NULL;
        return NULL;
    }
    if (texture != NULL) {
        my_game_obj_set_texture(app->player, texture);
        my_texture_put(texture);
    }
    my_game_obj_set_color(app->player, 1.0, 1.0, 1.0, 1.0);
    if (my_game_obj_add_child(world, app->player) != MY_OK) {
        my_object_destroy(&app->player->base);
        app->player = NULL;
        my_scene_destroy(scene);
        app->play_scene = NULL;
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
        if (my_game_obj_add_child(world, coin) != MY_OK) {
            my_object_destroy(&coin->base);
            app->coins[i] = NULL;
            continue;
        }
        app->coins[i] = coin;
    }

    my_scene_set_ops(scene, &g_play_ops, app);
    (void)my_object_listen(&scene->base, MY_EV_MASK(MY_EV_WHEEL), 20,
                           play_events, app);
    return scene;
}

/* --------------------------------------------------------------------------
 * 场景生命周期
 * -------------------------------------------------------------------------- */
static void menu_enter(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    if (app != NULL) {
        app->menu_scene = self;
        demo_layout_ui(app);
    }
}

static void menu_leave(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    if (app != NULL && app->menu_scene == self) {
        app->menu_scene = NULL;
        app->menu_ui = NULL;
        app->menu_backdrop = NULL;
        app->menu_title = NULL;
        app->menu_subtitle = NULL;
        app->menu_start = NULL;
        app->menu_quit = NULL;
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
}

static void play_enter(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    if (app != NULL) {
        app->play_scene = self;
        app->camera = my_scene_camera(self);
        app->view = my_scene_view(self);
        app->world = my_scene_world(self);
        app->game_paused = 0;
        demo_reset_game(app);
        demo_layout_ui(app);
    }
}

static void play_leave(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);
    int i;

    if (app == NULL) {
        return;
    }
    if (app->play_scene == self) {
        app->play_scene = NULL;
    }
    app->hud_ui = NULL;
    app->hud_help = NULL;
    app->hud_status = NULL;
    app->hud_pause = NULL;
    app->player = NULL;
    app->camera = NULL;
    app->view = NULL;
    app->world = NULL;
    for (i = 0; i < 5; i++) {
        app->coins[i] = NULL;
    }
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

    if (app != NULL) {
        app->pause_scene = self;
        app->game_paused = 1;
        demo_layout_ui(app);
        demo_refresh_hud(app);
    }
}

static void pause_leave(my_scene* self) {
    demo_app* app = (demo_app*)my_scene_userdata(self);

    if (app != NULL) {
        if (app->pause_scene == self) {
            app->pause_scene = NULL;
            app->pause_ui = NULL;
            app->pause_backdrop = NULL;
            app->pause_dialog = NULL;
            app->pause_title = NULL;
            app->pause_hint = NULL;
            app->pause_resume = NULL;
            app->pause_menu = NULL;
            app->pause_quit = NULL;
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
    my_camera* camera;

    if (app == NULL || !my_game_obj_valid(app->player)) {
        return;
    }
    marker = my_game_obj_first_child(&my_scene_world(self)->base);
    if (my_game_obj_valid(marker)) {
        my_game_obj_set_position(marker,
                                 my_game_obj_world_x(app->player),
                                 my_game_obj_world_y(app->player));
        my_game_obj_set_rotation(marker,
                                 my_game_obj_world_rotation(marker) + dt * 120.0);
    }
    camera = my_scene_camera(self);
    if (my_camera_valid(camera) && my_camera_valid(app->camera)) {
        my_camera_set_position(camera, my_camera_world_x(app->camera),
                               my_camera_world_y(app->camera));
        my_camera_set_rotation(camera,
                               my_camera_world_rotation(app->camera));
        my_camera_set_view_height(camera,
                                  my_camera_view_height(app->camera));
    }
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
    if (my_stage_replace(app->stage, play) != MY_OK) {
        app->play_scene = NULL;
        app->player = NULL;
        app->camera = NULL;
        app->view = NULL;
        app->world = NULL;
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
    pause = my_scene_new_ui(app->window, "demo.pause");
    if (pause == NULL) {
        return;
    }
    app->pause_scene = pause;
    if (!demo_build_pause_ui(app, pause)) {
        app->pause_scene = NULL;
        my_scene_destroy(pause);
        return;
    }
    my_scene_set_ops(pause, &g_pause_ops, app);
    if (my_stage_push(app->stage, pause, MY_SCENE_MODE_MODAL) != MY_OK) {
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
    if (my_stage_pop(app->stage) == MY_OK) {
        app->pause_scene = NULL;
        demo_play_click(app);
    }
}

void demo_return_to_menu(demo_app* app) {
    my_scene* menu;

    if (app == NULL || app->menu_scene != NULL) {
        return;
    }
    menu = my_scene_new(app->window, "demo.menu");
    if (menu == NULL) {
        return;
    }
    if (!demo_make_menu(app, menu)) {
        app->menu_scene = NULL;
        my_scene_destroy(menu);
        return;
    }
    my_scene_set_ops(menu, &g_menu_ops, app);
    if (my_stage_replace(app->stage, menu) != MY_OK) {
        app->menu_scene = NULL;
        my_scene_destroy(menu);
        return;
    }
    demo_play_click(app);
}

void demo_toggle_debug(demo_app* app) {
    my_scene* debug;
    my_game_obj* marker;

    if (app == NULL) {
        return;
    }
    if (app->debug_scene != NULL) {
        if (my_stage_pop(app->stage) == MY_OK) {
            app->debug_scene = NULL;
            demo_play_click(app);
        }
        return;
    }
    debug = my_scene_new(app->window, "demo.debug");
    if (debug == NULL) {
        return;
    }
    if (my_scene_view(debug) != NULL) {
        my_camera_view_set_event_fn(my_scene_view(debug), demo_view_event, app);
    }
    marker = my_game_obj_new("debug.marker", 1.8, 1.8);
    if (marker == NULL ||
        my_game_obj_add_child(&my_scene_world(debug)->base, marker) != MY_OK) {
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
    my_scene_set_ops(debug, &g_debug_ops, app);
    app->debug_scene = debug;
    if (my_stage_push(app->stage, debug, MY_SCENE_MODE_ADDITIVE) != MY_OK) {
        app->debug_scene = NULL;
        my_scene_destroy(debug);
        return;
    }
    demo_play_click(app);
}

static void demo_quit_game(demo_app* app) {
    if (app != NULL) {
        demo_quit(app);
    }
}

/* --------------------------------------------------------------------------
 * HUD / 绘制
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

int demo_draw(demo_app* app) {
    my_ui* root;
    int i;
    int first_world = 1;

    if (app == NULL || !my_window_valid(app->window) ||
        app->renderer == NULL) {
        return MY_EINVAL;
    }
    root = my_window_ui_root(app->window);
    if (root != NULL) {
        my_ui_update(root);
    }
    if (my_renderer_begin(app->renderer, 1) != MY_OK) {
        return MY_EINVAL;
    }

    for (i = 0; i < my_stage_scene_count(app->stage); i++) {
        my_scene* scene = my_stage_scene_at(app->stage, i);
        my_camera_view* view = my_scene_view(scene);
        my_world* world = my_scene_world(scene);

        if (view == NULL || world == NULL) {
            continue;
        }
        if (my_camera_view_begin_render(view, app->renderer,
                                        first_world ? 1 : 0) != MY_OK) {
            continue;
        }
        if (first_world && app->show_grid) {
            my_camera_view_draw_grid(view, app->renderer, 1.0,
                                     0.18, 0.20, 0.24, 1.0);
            my_camera_view_draw_axes(view, app->renderer);
        }
        (void)my_renderer_draw_world(app->renderer, &world->base);
        my_camera_view_end_render(view, app->renderer);
        first_world = 0;
    }

    if (root != NULL) {
        (void)my_renderer_draw_ui(app->renderer, &root->base);
    }
    my_renderer_end(app->renderer);
    return MY_OK;
}

/* --------------------------------------------------------------------------
 * 创建 / 释放 / 运行
 * -------------------------------------------------------------------------- */
static void demo_bind_input(demo_app* app) {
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
}

demo_app* demo_create(void) {
    demo_app* app;
    my_scene* menu;
    const char* font_path;

    app = (demo_app*)calloc(1, sizeof(*app));
    if (app == NULL) {
        return NULL;
    }
    app->frame_delay_ms = 1;
    app->window = my_window_new(
        "microYoukai " MY_VERSION_STRING " stage/scene demo",
        DEMO_WINDOW_W, DEMO_WINDOW_H);
    if (app->window == NULL) {
        free(app);
        return NULL;
    }
    app->frame_delay_ms = my_window_vsync(app->window) ? 0 : 1;
    app->renderer = my_renderer_new(app->window);
    if (app->renderer == NULL) {
        demo_free(app);
        return NULL;
    }
    app->audio = my_audio_new(NULL);
    app->input = my_input_new();
    app->stage = my_stage_new(app->window);
    if (app->audio == NULL || app->input == NULL || app->stage == NULL) {
        demo_free(app);
        return NULL;
    }
    app->input_node = my_input_attach(
        app->input, my_window_ui_dispatcher(app->window));
    if (app->input_node == NULL) {
        demo_free(app);
        return NULL;
    }
    app->show_grid = 1;
    app->click = demo_load_click(app->audio);
    demo_bind_input(app);

    font_path = demo_find_font_path();
    if (font_path != NULL) {
        app->font = my_font_load(font_path, 16);
        app->font_big = my_font_load(font_path, 34);
    }
    if (app->font == NULL) {
        printf("[demo] no usable system font; UI text disabled (%s)\n",
               SDL_GetError());
    }

    menu = my_scene_new(app->window, "demo.menu");
    if (menu == NULL || !demo_make_menu(app, menu)) {
        if (menu != NULL) {
            my_scene_destroy(menu);
        }
        demo_free(app);
        return NULL;
    }
    my_scene_set_ops(menu, &g_menu_ops, app);
    if (my_stage_replace(app->stage, menu) != MY_OK) {
        my_scene_destroy(menu);
        app->menu_scene = NULL;
        demo_free(app);
        return NULL;
    }
    if (my_stage_apply(app->stage) != MY_OK) {
        demo_free(app);
        return NULL;
    }
    demo_sync_focus(app);

    app->resize_listener = my_object_listen(
        &app->window->base, MY_EV_MASK(MY_EV_RESIZE), 0,
        demo_window_event, app);
    app->escape_listener = my_object_listen(
        &app->window->base, MY_EV_MASK(MY_EV_KEY_DOWN), 500,
        demo_escape_gate, app);
    app->last_counter = SDL_GetPerformanceCounter();
    demo_layout_ui(app);
    return app;
}

void demo_free(demo_app* app) {
    if (app == NULL) {
        return;
    }
    if (app->input_node != NULL) {
        my_input_detach(app->input_node);
        app->input_node = NULL;
    }
    if (app->resize_listener != NULL) {
        my_object_unlisten(app->resize_listener);
        app->resize_listener = NULL;
    }
    if (app->escape_listener != NULL) {
        my_object_unlisten(app->escape_listener);
        app->escape_listener = NULL;
    }
    if (app->stage != NULL) {
        my_stage_free(app->stage);
        app->stage = NULL;
    }
    if (app->audio != NULL) {
        my_sound_put(app->click);
        app->click = NULL;
        my_audio_free(app->audio);
        app->audio = NULL;
    }
    my_font_put(app->font);
    my_font_put(app->font_big);
    app->font = NULL;
    app->font_big = NULL;
    my_input_free(app->input);
    app->input = NULL;
    if (app->renderer != NULL) {
        my_renderer_free(app->renderer);
        app->renderer = NULL;
    }
    if (app->window != NULL) {
        my_window_destroy(app->window);
        app->window = NULL;
    }
    free(app);
}

int demo_should_close(demo_app* app) {
    return app == NULL || app->stop || !my_window_valid(app->window) ||
           my_window_should_close(app->window);
}

void demo_quit(demo_app* app) {
    if (app != NULL) {
        app->stop = 1;
        my_window_request_close(app->window);
    }
}

int demo_step(demo_app* app) {
    Uint64 now;
    Uint64 freq;
    double dt;

    if (app == NULL || !my_window_valid(app->window) ||
        app->stage == NULL) {
        return MY_EINVAL;
    }
    if (demo_should_close(app)) {
        return MY_OK;
    }

    my_input_begin_frame(app->input);
    my_window_pump(app->window);

    now = SDL_GetPerformanceCounter();
    freq = SDL_GetPerformanceFrequency();
    dt = freq > 0 ? (double)(now - app->last_counter) / (double)freq : 0.0;
    app->last_counter = now;
    if (dt < 0.0) dt = 0.0;
    if (dt > 0.1) dt = 0.1;
    app->dt = dt;
    app->elapsed += dt;

    demo_update(app, dt);
    my_audio_update(app->audio);

    if (demo_draw(app) != MY_OK) {
        return MY_EINVAL;
    }
    if (app->shot_path != NULL && app->frame_count == 0) {
        if (my_renderer_screenshot(app->renderer, app->shot_path) == MY_OK) {
            printf("[demo] screenshot: %s\n", app->shot_path);
        } else {
            printf("[demo] screenshot failed: %s\n", SDL_GetError());
        }
        app->shot_path = NULL;
    }
    my_window_present(app->window);
    app->frame_count++;

    if (my_stage_apply(app->stage) != MY_OK) {
        return MY_EINVAL;
    }
    demo_sync_focus(app);
    if (app->frame_delay_ms > 0) {
        SDL_Delay((Uint32)app->frame_delay_ms);
    }
    return MY_OK;
}

int demo_run_frames(demo_app* app, int frames) {
    unsigned long start;

    if (app == NULL) {
        return MY_EINVAL;
    }
    start = app->frame_count;
    while (!demo_should_close(app)) {
        if (frames > 0 && (int)(app->frame_count - start) >= frames) {
            break;
        }
        if (demo_step(app) != MY_OK) {
            return MY_EINVAL;
        }
    }
    return MY_OK;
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

    printf("=== microYoukai alpha5.0 stage demo ===\n");
    printf("  version: %s (%#06x)\n", my_version_string(), my_version_number());
    printf("  GL     : %s\n", my_renderer_gl_version(app->renderer));
    printf("  device : %s\n", my_renderer_gl_renderer(app->renderer));
    printf("  MSAA   : %d samples, vsync %s\n",
           my_window_msaa_samples(app->window),
           my_window_vsync(app->window) ? "on" : "off");
    if (my_audio_available(app->audio)) {
        printf("  audio  : %d Hz, %d ch, %d voices\n",
               my_audio_frequency(app->audio), my_audio_channels(app->audio),
               my_audio_channel_count(app->audio));
    } else {
        printf("  audio  : silent fallback (%s)\n", my_audio_error(app->audio));
    }
    printf("  gamepads : %d", my_window_gamepad_count(app->window));
    for (i = 0; i < my_window_gamepad_count(app->window); i++) {
        const char* name = my_window_gamepad_name(app->window, i);

        if (name[0] != '\0') {
            printf(" [%d] %s", i, name);
        }
    }
    printf("\n");
    printf("  scenes : menu(root) -> play -> modal pause / additive debug\n");
    printf("--- controls ---\n");
    printf("  Enter / Start Game       : enter the world scene\n");
    printf("  WASD / arrows / left stick : move\n");
    printf("  ESC / gamepad Start      : pause modal\n");
    printf("  F3                       : toggle additive debug scene\n");
    printf("  C / Z                    : camera follow / reset\n");
    printf("  +/- / wheel              : camera zoom\n");
    printf("  Q / E                    : camera yaw\n");
    printf("  R / gamepad Y            : reset world\n");
    printf("----------------\n");

    rc = demo_run_frames(app, frames);

    printf("[demo] frames=%lu, scenes=%d, updates(menu=%lu play=%lu pause=%lu debug=%lu)\n",
           app->frame_count, my_stage_scene_count(app->stage),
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
