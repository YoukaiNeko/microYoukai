/* ===========================================================================
 * test/demo/demo_internal.h - demo 内部共享状态
 *
 * 只给 test/demo 下的 .c 使用，不属于引擎公共 API。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_DEMO_INTERNAL_H
#define MICRO_YOUKAI_DEMO_INTERNAL_H

#include "microYoukai.h"

#include <SDL2/SDL.h>

typedef struct demo_app demo_app;

struct demo_app {
    my_game* game;
    my_window* window;
    my_renderer* renderer;
    my_input* input;
    my_camera* camera;
    my_camera_view* view;

    my_font* font;
    my_font* font_big;
    my_listener* resize_listener;
    my_listener* escape_listener;
    my_sound* click;

    /* 屏幕空间 UI 根：primary 里的 camera_view 始终可见 */
    my_ui* menu_ui;
    my_ui* hud_ui;
    my_ui* pause_ui;
    my_ui_panel* menu_backdrop;
    my_ui_panel* pause_backdrop;
    my_ui_panel* pause_dialog;
    my_ui_label* menu_title;
    my_ui_label* menu_subtitle;
    my_ui_label* hud_help;
    my_ui_label* hud_status;
    my_ui_label* pause_title;
    my_ui_label* pause_hint;
    my_ui_button* menu_start;
    my_ui_button* menu_quit;
    my_ui_button* hud_pause;
    my_ui_button* pause_resume;
    my_ui_button* pause_menu;
    my_ui_button* pause_quit;

    /* 场景；栈拥有它们，app 只做弱引用 */
    my_scene* menu_scene;
    my_scene* play_scene;
    my_scene* pause_scene;
    my_scene* debug_scene;

    my_game_obj* menu_orbs[3];
    my_game_obj* player;
    my_game_obj* coins[5];

    int score;
    int player_clicks;
    int show_grid;
    int camera_following;
    int overlay_on;
    int game_paused;
    double menu_time;
    unsigned int hud_tick;
    unsigned int hud_last_score;
    unsigned int hud_last_clicks;
    const char* shot_path;
};

const char* demo_find_font_path(void);
int demo_wav_build(unsigned char* data, int capacity, double seconds,
                   double frequency);

demo_app* demo_create(void);
void demo_free(demo_app* app);
void demo_camera_reset(demo_app* app);
void demo_start_game(demo_app* app);
void demo_pause_game(demo_app* app);

#endif /* MICRO_YOUKAI_DEMO_INTERNAL_H */
