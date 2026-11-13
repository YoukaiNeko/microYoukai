/* ===========================================================================
 * test/demo/demo_internal.h - demo 内部共享状态
 * =========================================================================== */
#ifndef MICRO_YOUKAI_DEMO_INTERNAL_H
#define MICRO_YOUKAI_DEMO_INTERNAL_H

#include "microYoukai.h"

#include <SDL2/SDL.h>

typedef struct demo_app demo_app;

struct demo_app {
    my_window* window;
    my_renderer* renderer;
    my_audio* audio;
    my_input* input;
    my_notifier* input_node;
    my_stage* stage;

    my_font* font;
    my_font* font_big;
    my_listener* resize_listener;
    my_listener* escape_listener;
    my_sound* click;

    /* 场景是弱引用；stage 拥有它们。 */
    my_scene* menu_scene;
    my_scene* play_scene;
    my_scene* pause_scene;
    my_scene* debug_scene;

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

    my_camera* camera;              /* play 场景相机 */
    my_camera_view* view;           /* play 场景显示区域 */
    my_world* world;                /* play 世界 */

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

    unsigned long frame_count;
    double dt;
    double elapsed;
    Uint64 last_counter;
    int stop;
    int frame_delay_ms;
};

const char* demo_find_font_path(void);
int demo_wav_build(unsigned char* data, int capacity, double seconds,
                   double frequency);

demo_app* demo_create(void);
void demo_free(demo_app* app);
void demo_camera_reset(demo_app* app);
void demo_start_game(demo_app* app);
void demo_pause_game(demo_app* app);
void demo_toggle_debug(demo_app* app);
void demo_return_to_menu(demo_app* app);

int demo_step(demo_app* app);
int demo_run_frames(demo_app* app, int frames);
int demo_draw(demo_app* app);
void demo_update(demo_app* app, double dt);
void demo_dispatch_event(demo_app* app, my_event* ev);
void demo_sync_focus(demo_app* app);
void demo_quit(demo_app* app);
int demo_should_close(demo_app* app);

#endif /* MICRO_YOUKAI_DEMO_INTERNAL_H */
