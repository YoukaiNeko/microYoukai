/* ===========================================================================
 * test/demo/main.c - 场景栈演示、库自检与自动测试
 *
 * 交互 demo 包含四个场景：
 *   - 开始菜单（根场景）
 *   - 游戏世界（替换根场景）
 *   - 暂停菜单（MODAL：暂停下层更新与输入，继续渲染下层）
 *   - 调试层（ADDITIVE：与游戏世界并行更新、渲染与接收事件）
 *
 * UI 使用屏幕空间，与世界树分离。场景 enter/leave 回调负责显示或隐藏
 * 各自的 UI。
 *
 * 用法：
 *   microYoukai.exe                 持续运行；开始菜单按 ESC 退出
 *   microYoukai.exe --frames 300    运行指定帧数后退出
 *   microYoukai.exe --shot out.png  第二帧保存为 PNG
 *   microYoukai.exe --autotest      场景、合成事件与音频自动测试
 *   microYoukai.exe --selftest      SDL、图像、字体与音频加载自检
 *
 * Release 版本使用 -mwindows 链接，不提供控制台输出；调试输出请使用 Debug
 * 版本。
 * =========================================================================== */
#include "microYoukai.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL_mixer.h>

#include <iconv.h>
#include <libintl.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIN_PIXEL_W 800
#define WIN_PIXEL_H 600
#define DEFAULT_FRAMES 0

#define DEMO_WORLD_W 12.8
#define DEMO_WORLD_H 9.6

/* ==========================================================================
 * 一、库加载自检（--selftest）
 * ========================================================================== */
static int g_fail = 0;
static int g_warn = 0;

static void check(const char* item, const char* detail) {
    printf("[ OK ] %-24s %s\n", item, detail ? detail : "");
}

static void fail(const char* item, const char* detail) {
    printf("[FAIL] %-24s %s\n", item, detail ? detail : "");
    g_fail++;
}

static void warn(const char* item, const char* detail) {
    printf("[WARN] %-24s %s\n", item, detail ? detail : "");
    g_warn++;
}

static void print_library_versions(void) {
    SDL_version v;
    const SDL_version* iv;
    const SDL_version* tv;
    const SDL_version* mv;

    SDL_GetVersion(&v);
    printf("       SDL2             %d.%d.%d\n", v.major, v.minor, v.patch);
    iv = IMG_Linked_Version();
    if (iv != NULL) {
        printf("       SDL2_image       %d.%d.%d\n", iv->major, iv->minor, iv->patch);
    }
    tv = TTF_Linked_Version();
    if (tv != NULL) {
        printf("       SDL2_ttf         %d.%d.%d\n", tv->major, tv->minor, tv->patch);
    }
    mv = Mix_Linked_Version();
    if (mv != NULL) {
        printf("       SDL2_mixer       %d.%d.%d\n", mv->major, mv->minor, mv->patch);
    }
    printf("       platform         %s\n", SDL_GetPlatform());
    printf("       cpu / ram        %d core / %d MB\n",
           SDL_GetCPUCount(), SDL_GetSystemRAM());
}

static int test_image(void) {
    static unsigned char buf[64 * 1024];
    SDL_Surface* src;
    SDL_Surface* back;
    SDL_RWops* rw;
    long len;
    char detail[128];

    src = SDL_CreateRGBSurface(0, 32, 32, 32, 0, 0, 0, 0);
    if (src == NULL) {
        fail("SDL2_image", SDL_GetError());
        return 0;
    }
    SDL_FillRect(src, NULL, SDL_MapRGB(src->format, 0x18, 0x80, 0xC0));

    rw = SDL_RWFromMem(buf, (int)sizeof(buf));
    if (rw == NULL || SDL_SaveBMP_RW(src, rw, 0) != 0) {
        fail("SDL2_image", SDL_GetError());
        SDL_FreeSurface(src);
        return 0;
    }
    len = (long)rw->seek(rw, 0, RW_SEEK_CUR);
    SDL_RWclose(rw);

    back = IMG_Load_RW(SDL_RWFromMem(buf, (int)len), 1);
    if (back == NULL) {
        fail("SDL2_image", SDL_GetError());
        SDL_FreeSurface(src);
        return 0;
    }

    snprintf(detail, sizeof(detail), "bmp roundtrip %dx%d, %ld bytes",
             back->w, back->h, len);
    check("SDL2_image", detail);

    SDL_FreeSurface(back);
    SDL_FreeSurface(src);
    return 1;
}

static const char* find_font_path(void) {
    static const char* candidates[] = {
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/tahoma.ttf",
        "C:/Windows/Fonts/verdana.ttf",
        "C:/Windows/Fonts/simsun.ttc",
        "C:/Windows/Fonts/msyh.ttc",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        NULL
    };
    int i;

    for (i = 0; candidates[i] != NULL; i++) {
        FILE* file = fopen(candidates[i], "rb");

        if (file != NULL) {
            fclose(file);
            return candidates[i];
        }
    }
    return NULL;
}

static int test_ttf(void) {
    TTF_Font* font = NULL;
    SDL_Surface* text;
    SDL_Color white = { 255, 255, 255, 255 };
    const char* path;
    char detail[256];

    if (TTF_Init() != 0) {
        fail("SDL2_ttf", TTF_GetError());
        return 0;
    }

    path = find_font_path();
    if (path != NULL) {
        font = TTF_OpenFont(path, 24);
    }
    if (font == NULL) {
        warn("SDL2_ttf", "TTF_Init ok, but no system font found (render skipped)");
        return 1;
    }

    text = TTF_RenderUTF8_Blended(font, "microYoukai", white);
    if (text == NULL) {
        fail("SDL2_ttf", TTF_GetError());
        TTF_CloseFont(font);
        return 0;
    }
    snprintf(detail, sizeof(detail), "rendered \"microYoukai\" %dx%d (ttf %d.%d.%d)",
             text->w, text->h,
             TTF_Linked_Version()->major,
             TTF_Linked_Version()->minor,
             TTF_Linked_Version()->patch);
    check("SDL2_ttf", detail);

    SDL_FreeSurface(text);
    TTF_CloseFont(font);
    return 1;
}

static int test_mixer(void) {
    const int flags = MIX_INIT_OGG | MIX_INIT_MP3 | MIX_INIT_FLAC | MIX_INIT_MOD;
    int got;
    char detail[256];
    int n;

    got = Mix_Init(flags);
    n = snprintf(detail, sizeof(detail), "decoders:");
    if ((got & MIX_INIT_OGG) != 0 && n > 0) {
        n += snprintf(detail + n, sizeof(detail) - (size_t)n, " ogg");
    }
    if ((got & MIX_INIT_MP3) != 0 && n > 0) {
        n += snprintf(detail + n, sizeof(detail) - (size_t)n, " mp3");
    }
    if ((got & MIX_INIT_FLAC) != 0 && n > 0) {
        n += snprintf(detail + n, sizeof(detail) - (size_t)n, " flac");
    }
    if ((got & MIX_INIT_MOD) != 0 && n > 0) {
        n += snprintf(detail + n, sizeof(detail) - (size_t)n, " mod");
    }
    if (got == 0) {
        fail("SDL2_mixer", Mix_GetError());
        return 0;
    }
    check("SDL2_mixer", detail);

    if (Mix_OpenAudio(44100, AUDIO_S16SYS, 2, 2048) != 0) {
        warn("SDL2_mixer", Mix_GetError());
        return 1;
    }
    {
        int freq = 0;
        int channels = 0;
        Uint16 format = 0;

        Mix_QuerySpec(&freq, &format, &channels);
        snprintf(detail, sizeof(detail), "audio device %d Hz, %d channels, %d allocated",
                 freq, channels, Mix_AllocateChannels(-1));
        check("mixer audio", detail);
    }
    return 1;
}

static int test_i18n(void) {
    iconv_t cd;
    const char* msg;

    msg = gettext("microYoukai");
    if (msg == NULL) {
        fail("gettext", "gettext() returned NULL");
        return 0;
    }
    cd = iconv_open("UTF-8", "UTF-8");
    if (cd == (iconv_t)-1) {
        fail("iconv", "iconv_open() failed");
        return 0;
    }
    iconv_close(cd);

    check("gettext / iconv", "libintl + libiconv loaded and callable");
    return 1;
}

static int run_selftest(void) {
    SDL_Window* window = NULL;
    SDL_GLContext gl = NULL;
    int i;

    printf("=== microYoukai smoke test (%s) ===\n", MY_VERSION_STRING);

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fail("SDL_Init(VIDEO)", SDL_GetError());
        return 1;
    }
    check("SDL_Init(VIDEO)", "");

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        warn("SDL_Init(AUDIO)", SDL_GetError());
    } else {
        check("SDL_Init(AUDIO)", "");
    }

    print_library_versions();

    window = SDL_CreateWindow("microYoukai smoke test",
                              SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              WIN_PIXEL_W, WIN_PIXEL_H,
                              SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
    if (window != NULL) {
        gl = SDL_GL_CreateContext(window);
    }
    if (gl != NULL) {
        char detail[256];

        snprintf(detail, sizeof(detail), "%s | %s",
                 glGetString(GL_VERSION), glGetString(GL_RENDERER));
        check("OpenGL", detail);
    } else {
        warn("OpenGL", SDL_GetError());
    }

    test_image();
    test_ttf();
    test_mixer();
    test_i18n();

    if (gl != NULL) {
        for (i = 0; i < 3; i++) {
            SDL_Event e;

            while (SDL_PollEvent(&e)) {
            }
            glClearColor(0.10f, 0.20f, 0.35f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            SDL_GL_SwapWindow(window);
            SDL_Delay(16);
        }
        check("event loop", "window opened and closed normally");
    }

    if (gl != NULL) {
        SDL_GL_DeleteContext(gl);
    }
    if (window != NULL) {
        SDL_DestroyWindow(window);
    }

    Mix_CloseAudio();
    Mix_Quit();
    TTF_Quit();
    IMG_Quit();
    SDL_Quit();

    printf("=== result: %s (%d fail, %d warn) ===\n",
           g_fail == 0 ? "PASS" : "FAIL", g_fail, g_warn);
    return g_fail == 0 ? 0 : 1;
}

/* ==========================================================================
 * 二、场景演示
 * ========================================================================== */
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

static const my_scene_ops g_play_ops;

static void demo_layout_ui(demo_app* app);
static void demo_refresh_hud(demo_app* app);
static void demo_start_game(demo_app* app);
static void demo_pause_game(demo_app* app);
static void demo_resume_game(demo_app* app);
static void demo_return_to_menu(demo_app* app);
static void demo_quit_game(demo_app* app);
static void demo_toggle_debug(demo_app* app);

/* --------------------------------------------------------------------------
 * 运行时合成音效
 *
 * demo 不依赖外部音频文件：在内存中生成 16 位立体声 WAV，用于按钮音效与
 * 自动测试。资源通过 SDL_RWops 交给 my_audio，不写入磁盘。
 * -------------------------------------------------------------------------- */
static void demo_wav_u16(unsigned char* p, unsigned int value) {
    p[0] = (unsigned char)(value & 0xFFu);
    p[1] = (unsigned char)((value >> 8) & 0xFFu);
}

static void demo_wav_u32(unsigned char* p, unsigned int value) {
    p[0] = (unsigned char)(value & 0xFFu);
    p[1] = (unsigned char)((value >> 8) & 0xFFu);
    p[2] = (unsigned char)((value >> 16) & 0xFFu);
    p[3] = (unsigned char)((value >> 24) & 0xFFu);
}

static int demo_wav_build(unsigned char* data, int capacity, double seconds,
                          double frequency) {
    const int rate = 44100;
    const int channels = 2;
    const int bytes_per_sample = 2;
    const double two_pi = 6.28318530717958647692;
    int frames;
    int data_size;
    int total;
    int i;
    int pos;

    if (data == NULL || capacity <= 0 || seconds <= 0.0 || frequency <= 0.0) {
        return 0;
    }
    frames = (int)(seconds * (double)rate);
    data_size = frames * channels * bytes_per_sample;
    total = 44 + data_size;
    if (total > capacity) {
        return 0;
    }

    memcpy(data, "RIFF", 4);
    demo_wav_u32(data + 4, (unsigned int)(total - 8));
    memcpy(data + 8, "WAVE", 4);
    memcpy(data + 12, "fmt ", 4);
    demo_wav_u32(data + 16, 16);
    demo_wav_u16(data + 20, 1);                 /* PCM */
    demo_wav_u16(data + 22, (unsigned int)channels);
    demo_wav_u32(data + 24, (unsigned int)rate);
    demo_wav_u32(data + 28, (unsigned int)(rate * channels * bytes_per_sample));
    demo_wav_u16(data + 32, (unsigned int)(channels * bytes_per_sample));
    demo_wav_u16(data + 34, 16);
    memcpy(data + 36, "data", 4);
    demo_wav_u32(data + 40, (unsigned int)data_size);

    pos = 44;
    for (i = 0; i < frames; i++) {
        double t = (double)i / (double)rate;
        double envelope = 1.0;
        double sample;
        unsigned int value;

        if (t < 0.004) {
            envelope = t / 0.004;
        }
        if (t > seconds - 0.030) {
            envelope = (seconds - t) / 0.030;
        }
        if (envelope < 0.0) {
            envelope = 0.0;
        }
        sample = sin(two_pi * frequency * t) * 0.22 * envelope;
        value = (unsigned int)(unsigned short)(short)(sample * 32767.0);

        data[pos++] = (unsigned char)(value & 0xFFu);
        data[pos++] = (unsigned char)((value >> 8) & 0xFFu);
        data[pos++] = (unsigned char)(value & 0xFFu);
        data[pos++] = (unsigned char)((value >> 8) & 0xFFu);
    }
    return total;
}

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

static void demo_camera_reset(demo_app* app) {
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
static void demo_start_game(demo_app* app) {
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

static void demo_pause_game(demo_app* app) {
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
static void demo_free(demo_app* app) {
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

static demo_app* demo_create(void) {
    demo_app* app;
    const char* font_path;

    app = (demo_app*)calloc(1, sizeof(*app));
    if (app == NULL) {
        return NULL;
    }
    app->game = my_game_new(
        "microYoukai " MY_VERSION_STRING
        " scenes: menu -> world -> modal/additive",
        WIN_PIXEL_W, WIN_PIXEL_H);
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

    font_path = find_font_path();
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

static int run_demo(int frames, const char* shot_path) {
    demo_app* app;
    int rc;
    int i;

    app = demo_create();
    if (app == NULL) {
        char message[512];
        const char* detail = SDL_GetError();

        printf("[demo] initialization failed: %s\n", detail);
        snprintf(message, sizeof(message), "初始化失败\n\n%s", detail);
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

static int run_autotest(void) {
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

/* ==========================================================================
 * 四、入口
 * ========================================================================== */
int main(int argc, char* argv[]) {
    int frames = DEFAULT_FRAMES;
    int selftest = 0;
    int autotest = 0;
    const char* shot = NULL;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--selftest") == 0) {
            selftest = 1;
        } else if (strcmp(argv[i], "--autotest") == 0) {
            autotest = 1;
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            frames = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc) {
            shot = argv[++i];
        }
    }

    if (selftest) {
        return run_selftest();
    }
    if (autotest) {
        return run_autotest();
    }
    return run_demo(frames, shot);
}
