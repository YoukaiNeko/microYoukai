/* ===========================================================================
 * test/demo/main.c —— 演示程序入口（静态库的消费者）
 *
 * 默认：交互 demo（移动方块、按钮、滑块、输入映射、事件冒泡）。
 * --selftest：库加载冒烟测试（SDL2 / image / ttf / mixer / OpenGL / gettext）。
 * --autotest：用合成事件跑一遍点击/拖动/按键，不需要人操作。
 *
 * 用法：
 *   microYoukai.exe                 一直运行，ESC / 关窗口退出
 *   microYoukai.exe --frames 300    跑指定帧数后自动退出（脚本/截图用）
 *   microYoukai.exe --frames 600    指定帧数
 *   microYoukai.exe --shot out.png  第一帧存成 PNG（调试用）
 *   microYoukai.exe --texture a.png 用指定图片代替内置棋盘纹理
 *   microYoukai.exe --settings      启动时直接打开设置菜单
 *   microYoukai.exe --autotest      自动交互测试（不点鼠标）
 *   microYoukai.exe --selftest      库自检
 *
 * 要求 OpenGL 2.0+（有 GLSL）。只有 1.1 软件实现时会打印
 * "OpenGL 2.0+ is required ... Install or update the graphics driver."
 *
 * 注意：Release 版用 -mwindows 链接，没有控制台；要看输出请用 Debug 版。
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
#define DEFAULT_FRAMES 0        /* 0 = 一直运行，直到 ESC / 关窗口 */

/* 虚拟世界的尺寸；相机默认可见高度 9.6m，800x600 下正好 12.8 x 9.6 */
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
    check("SDL2", "");
    printf("       linked version   %d.%d.%d\n", v.major, v.minor, v.patch);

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

static int test_ttf(void) {
    static const char* candidates[] = {
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/tahoma.ttf",
        "C:/Windows/Fonts/verdana.ttf",
        "C:/Windows/Fonts/simsun.ttc",
        "C:/Windows/Fonts/msyh.ttc",
        NULL
    };
    TTF_Font* font = NULL;
    SDL_Surface* text;
    SDL_Color white = { 255, 255, 255, 255 };
    int i;
    char detail[256];

    if (TTF_Init() != 0) {
        fail("SDL2_ttf", TTF_GetError());
        return 0;
    }

    for (i = 0; candidates[i] != NULL && font == NULL; i++) {
        font = TTF_OpenFont(candidates[i], 24);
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

    printf("=== microYoukai smoke test ===\n");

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
        int quit = 0;

        for (i = 0; i < 3 && !quit; i++) {
            SDL_Event e;

            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) {
                    quit = 1;
                }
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
 * 二、交互演示（默认）
 *
 * 控件：三个按钮 + 一个滑块 + 一个可移动/可点击的玩家方块。
 * 事件：按钮/滑块走 ops->event；玩家用实例监听器；键盘走输入映射。
 * ========================================================================== */
typedef struct demo_scene demo_scene;

struct demo_scene {
    my_window* window;
    my_renderer* renderer;
    my_input* input;
    my_notifier* input_node;

    /* 虚拟世界与窗口分离：world 不在 window 场景树里 */
    my_scene* world;
    my_camera* camera;
    my_camera_view* camera_view;
    int camera_following;

    my_game_obj* player;
    my_button* buttons[3];
    my_slider* slider;

    my_ui* ui;
    my_ui_panel* ui_panel;
    my_ui_label* ui_help;
    my_ui_label* ui_status;
    my_ui_button* ui_reset;
    my_ui_button* ui_settings;

    my_ui* settings_ui;
    my_ui_panel* settings_backdrop;
    my_ui_panel* settings_dialog;
    my_ui_label* settings_title;
    my_ui_label* settings_speed_label;
    my_ui_label* settings_scale_label;
    my_ui_slider* settings_speed;
    my_ui_slider* settings_scale;
    my_ui_button* settings_grid;
    my_ui_button* settings_fullscreen;
    my_ui_button* settings_close;
    int settings_open;
    int show_grid;
    int fullscreen_on;

    unsigned int hud_tick;
    unsigned int hud_last_clicks;
    double hud_last_scale;
    double move_speed;

    unsigned int player_clicks;
};

/* 64x64 棋盘 + 左上角红块：同时验证纹理方向、UV 子矩形、翻转 */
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
        Uint32* row = (Uint32*)((Uint8*)surface->pixels + (size_t)y * surface->pitch);
        for (x = 0; x < 64; x++) {
            int checker = ((x / 8) + (y / 8)) & 1;
            Uint8 v = checker ? 220u : 70u;
            Uint8 r = v;
            Uint8 g = v;
            Uint8 b = v;

            if (x < 16 && y < 16) {             /* 图片左上角的红块 */
                r = 230u;
                g = 70u;
                b = 60u;
            }
            row[x] = SDL_MapRGBA(surface->format, r, g, b, 255u);
        }
    }
    SDL_UnlockSurface(surface);

    texture = my_texture_from_surface(surface);
    SDL_FreeSurface(surface);
    return texture;
}

/* 米制网格 + 坐标轴：只画当前相机可见的范围，避免缩放后线条爆炸 */
static void draw_grid(my_renderer* renderer, my_camera_view* view) {
    double x0;
    double y0;
    double x1;
    double y1;
    double step = 1.0;
    double lines[1024];
    double axes[4];
    int count = 0;
    int max_count = (int)(sizeof(lines) / sizeof(lines[0]));
    double x;
    double y;

    my_camera_view_visible_rect(view, &x0, &y0, &x1, &y1);
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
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
    /* count 是 double 的个数，顶点数 = count / 2 */
    my_renderer_draw_lines(renderer, lines, count / 2, 0.18, 0.20, 0.24, 1.0);

    /* 世界坐标轴（0,0）；只在可见范围里画，避免把相机外的线送进 GPU */
    if (y0 <= 0.0 && y1 >= 0.0) {
        axes[0] = x0; axes[1] = 0.0;
        axes[2] = x1; axes[3] = 0.0;
        my_renderer_draw_lines(renderer, axes, 2, 0.80, 0.25, 0.25, 1.0);
    }
    if (x0 <= 0.0 && x1 >= 0.0) {
        axes[0] = 0.0; axes[1] = y0;
        axes[2] = 0.0; axes[3] = y1;
        my_renderer_draw_lines(renderer, axes, 2, 0.25, 0.75, 0.35, 1.0);
    }
}

/* 把当前后缓冲存成 PNG（GL 原点在左下，需要按行翻转） */
static int save_screenshot(const char* path, int width, int height) {
    unsigned char* pixels;
    SDL_Surface* surface;
    int ok;
    int y;

    pixels = (unsigned char*)malloc((size_t)width * (size_t)height * 3u);
    if (pixels == NULL) {
        return -1;
    }

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels);

    surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 24,
                                             SDL_PIXELFORMAT_RGB24);
    if (surface == NULL) {
        free(pixels);
        return -1;
    }

    SDL_LockSurface(surface);
    for (y = 0; y < height; y++) {
        memcpy((unsigned char*)surface->pixels + (size_t)y * surface->pitch,
               pixels + (size_t)(height - 1 - y) * (size_t)width * 3u,
               (size_t)width * 3u);
    }
    SDL_UnlockSurface(surface);

    ok = IMG_SavePNG(surface, path);
    SDL_FreeSurface(surface);
    free(pixels);
    return ok == 0 ? 0 : -1;
}

/* 玩家方块：实例监听器（不是派生类型）演示 */
static int player_events(my_object* self, my_event* ev, void* userdata) {
    demo_scene* scene = (demo_scene*)userdata;

    (void)self;
    if (ev->type == MY_EV_MOUSE_ENTER) {
        my_game_obj_set_alpha(scene->player, 0.80);
        return MY_EV_CONSUMED;
    }
    if (ev->type == MY_EV_MOUSE_LEAVE) {
        my_game_obj_set_alpha(scene->player, 1.0);
        return MY_EV_CONSUMED;
    }
    if (ev->type == MY_EV_MOUSE_DOWN && ev->button == 1) {
        scene->player_clicks++;
        printf("[demo] player clicked (%u), focus is player\n", scene->player_clicks);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

/* 按钮点击：ops->event 已经置了 MY_EVF_CLICKED，监听器只做业务 */
static int button_events(my_object* self, my_event* ev, void* userdata) {
    demo_scene* scene = (demo_scene*)userdata;
    my_game_obj* game;
    my_button* button;

    if (ev->type != MY_EV_MOUSE_UP || (ev->flags & MY_EVF_CLICKED) == 0) {
        return MY_EV_CONTINUE;
    }

    game = MY_CONTAINER_OF(self, my_game_obj, base);
    button = MY_CONTAINER_OF(game, my_button, base);
    my_game_obj_set_color(scene->player, button->base_r, button->base_g,
                          button->base_b, 1.0);
    printf("[demo] button '%s' clicked %u time(s) -> player color (%.2f, %.2f, %.2f)\n",
           my_object_name(self), button->clicks,
           button->base_r, button->base_g, button->base_b);
    return MY_EV_CONSUMED;
}

static int demo_camera_wheel(my_object* self, my_event* ev, void* userdata) {
    demo_scene* scene = (demo_scene*)userdata;

    (void)self;
    if (ev->type != MY_EV_WHEEL || scene == NULL || scene->settings_open ||
        ev->wheel_y == 0.0) {
        return MY_EV_CONTINUE;
    }
    my_camera_zoom_by(scene->camera, pow(1.15, ev->wheel_y));
    return MY_EV_CONSUMED;
}

static void demo_free(demo_scene* scene) {
    if (scene == NULL) {
        return;
    }
    if (scene->input_node != NULL) {
        my_input_detach(scene->input_node);
        scene->input_node = NULL;
    }

    /* camera_view 强引用 camera/scene：先放掉 demo 自己那一份，
     * 最后销毁 view，让它把最后两个引用放掉。 */
    my_camera_clear_follow(scene->camera);
    if (scene->world != NULL) {
        my_scene_destroy(scene->world);
        scene->world = NULL;
    }
    if (scene->camera != NULL) {
        my_camera_destroy(scene->camera);
        scene->camera = NULL;
    }
    if (scene->camera_view != NULL) {
        my_camera_view_destroy(scene->camera_view);
        scene->camera_view = NULL;
    }

    my_input_free(scene->input);
    my_renderer_free(scene->renderer);
    free(scene);
}

/* 找一个系统字体；找不到就跳过 HUD，不影响 demo 其余部分 */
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

static void demo_reset(demo_scene* scene) {
    if (scene == NULL || scene->player == NULL) {
        return;
    }
    my_game_obj_set_position(scene->player, 10.0, 2.0);
    my_game_obj_set_color(scene->player, 1.0, 1.0, 1.0, 1.0);
    my_game_obj_set_alpha(scene->player, 1.0);
    if (scene->slider != NULL) {
        my_slider_set_value(scene->slider, 0.5);
    }
    if (scene->settings_speed != NULL) {
        my_ui_slider_set_value(scene->settings_speed, 0.5);
    }
    if (scene->settings_scale != NULL) {
        my_ui_slider_set_value(scene->settings_scale, 0.5);
    }
    scene->move_speed = 4.5;
    printf("[demo] reset\n");
}

static void demo_camera_reset(demo_scene* scene) {
    if (scene == NULL || scene->camera == NULL) {
        return;
    }
    my_camera_clear_follow(scene->camera);
    my_camera_set_position(scene->camera, DEMO_WORLD_W * 0.5,
                           DEMO_WORLD_H * 0.5);
    my_camera_set_rotation(scene->camera, 0.0);
    my_camera_set_view_height(scene->camera, DEMO_WORLD_H);
    scene->camera_following = 0;
    printf("[demo] camera reset\n");
}

static void demo_camera_toggle_follow(demo_scene* scene) {
    if (scene == NULL || scene->camera == NULL || scene->player == NULL) {
        return;
    }
    if (scene->camera_following) {
        my_camera_clear_follow(scene->camera);
        scene->camera_following = 0;
        printf("[demo] camera follow off\n");
    } else {
        my_camera_follow(scene->camera, scene->player, 5.0);
        scene->camera_following = 1;
        printf("[demo] camera follow on\n");
    }
}

static int ui_reset_clicked(my_object* self, my_event* ev, void* userdata) {
    demo_scene* scene = (demo_scene*)userdata;

    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        demo_reset(scene);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

/* 世界布局是世界自己的坐标，和窗口像素/相机可见高度无关：
 * 按钮固定在 y=8，玩家限制在 12.8 x 9.6 的世界里。
 * 相机负责“看哪里”，窗口 resize 不再导致世界物体重新排版。 */
static void demo_layout_world(demo_scene* scene) {
    double vw = DEMO_WORLD_W;
    double vh = DEMO_WORLD_H;
    double half;
    double px;
    double py;
    int i;

    if (scene == NULL) {
        return;
    }
    for (i = 0; i < 3; i++) {
        if (scene->buttons[i] != NULL) {
            my_game_obj_set_position(&scene->buttons[i]->base,
                                     2.5 + 2.0 * (double)i, vh - 1.6);
        }
    }

    if (scene->player != NULL && scene->slider != NULL) {
        half = 0.6 * (0.5 + 1.5 * my_slider_value(scene->slider));
        px = my_game_obj_world_x(scene->player);
        py = my_game_obj_world_y(scene->player);
        if (px < half) px = half;
        if (px > vw - half) px = vw - half;
        if (py < half) py = half;
        if (py > vh - half) py = vh - half;
        if (px != my_game_obj_world_x(scene->player) ||
            py != my_game_obj_world_y(scene->player)) {
            my_game_obj_set_position(scene->player, px, py);
        }
    }
}

static void demo_settings_layout(demo_scene* scene) {
    double width;
    double height;
    double left;
    double top;

    if (scene == NULL || scene->settings_ui == NULL ||
        !my_window_valid(scene->window)) {
        return;
    }
    width = (double)scene->window->pixel_width;
    height = (double)scene->window->pixel_height;
    left = (width - 420.0) * 0.5;
    top = (height - 320.0) * 0.5;
    if (left < 0.0) left = 0.0;
    if (top < 0.0) top = 0.0;

    if (scene->settings_backdrop != NULL) {
        my_ui_widget_set_rect(&scene->settings_backdrop->base, 0.0, 0.0,
                              width, height);
        my_ui_widget_set_anchor(&scene->settings_backdrop->base, 0.0, 0.0);
    }
    if (scene->settings_dialog != NULL) {
        my_ui_widget_set_rect(&scene->settings_dialog->base, left, top,
                              420.0, 320.0);
        my_ui_widget_set_anchor(&scene->settings_dialog->base, 0.0, 0.0);
    }
    if (scene->settings_title != NULL) {
        my_ui_widget_set_rect(&scene->settings_title->base,
                              0.0, top + 24.0, 0.0, 0.0);
        my_ui_widget_set_anchor(&scene->settings_title->base, 0.5, 0.0);
    }
    if (scene->settings_speed_label != NULL) {
        my_ui_widget_set_rect(&scene->settings_speed_label->base,
                              left + 20.0, top + 70.0, 0.0, 0.0);
        my_ui_widget_set_anchor(&scene->settings_speed_label->base, 0.0, 0.0);
    }
    if (scene->settings_speed != NULL) {
        my_ui_widget_set_rect(&scene->settings_speed->base,
                              left + 20.0, top + 94.0, 380.0, 12.0);
        my_ui_widget_set_anchor(&scene->settings_speed->base, 0.0, 0.0);
    }
    if (scene->settings_scale_label != NULL) {
        my_ui_widget_set_rect(&scene->settings_scale_label->base,
                              left + 20.0, top + 124.0, 0.0, 0.0);
        my_ui_widget_set_anchor(&scene->settings_scale_label->base, 0.0, 0.0);
    }
    if (scene->settings_scale != NULL) {
        my_ui_widget_set_rect(&scene->settings_scale->base,
                              left + 20.0, top + 148.0, 380.0, 12.0);
        my_ui_widget_set_anchor(&scene->settings_scale->base, 0.0, 0.0);
    }
    if (scene->settings_grid != NULL) {
        my_ui_widget_set_rect(&scene->settings_grid->base,
                              left + 110.0, top + 185.0, 200.0, 32.0);
        my_ui_widget_set_anchor(&scene->settings_grid->base, 0.0, 0.0);
    }
    if (scene->settings_fullscreen != NULL) {
        my_ui_widget_set_rect(&scene->settings_fullscreen->base,
                              left + 110.0, top + 225.0, 200.0, 32.0);
        my_ui_widget_set_anchor(&scene->settings_fullscreen->base, 0.0, 0.0);
    }
    if (scene->settings_close != NULL) {
        my_ui_widget_set_rect(&scene->settings_close->base,
                              left + 150.0, top + 270.0, 120.0, 32.0);
        my_ui_widget_set_anchor(&scene->settings_close->base, 0.0, 0.0);
    }
}

static void demo_settings_show(demo_scene* scene, int show) {
    double speed;
    double scale;

    if (scene == NULL || scene->settings_ui == NULL) {
        return;
    }
    scene->settings_open = show != 0;
    if (!scene->settings_open) {
        my_game_obj_set_visible(&scene->settings_ui->base, 0);
        printf("[demo] settings closed\n");
        return;
    }

    demo_settings_layout(scene);
    if (scene->settings_speed != NULL) {
        speed = (scene->move_speed - 1.0) / 7.0;
        if (speed < 0.0) speed = 0.0;
        if (speed > 1.0) speed = 1.0;
        my_ui_slider_set_value(scene->settings_speed, speed);
    }
    if (scene->settings_scale != NULL && scene->slider != NULL) {
        scale = my_slider_value(scene->slider);
        my_ui_slider_set_value(scene->settings_scale, scale);
    }
    my_game_obj_set_visible(&scene->settings_ui->base, 1);
    my_ui_update(scene->settings_ui);
    printf("[demo] settings opened\n");
}

static int settings_open_clicked(my_object* self, my_event* ev, void* userdata) {
    demo_scene* scene = (demo_scene*)userdata;

    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        demo_settings_show(scene, 1);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static int settings_close_clicked(my_object* self, my_event* ev, void* userdata) {
    demo_scene* scene = (demo_scene*)userdata;

    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        demo_settings_show(scene, 0);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static int settings_backdrop_clicked(my_object* self, my_event* ev,
                                     void* userdata) {
    demo_scene* scene = (demo_scene*)userdata;

    (void)self;
    if (ev->type == MY_EV_MOUSE_DOWN) {
        demo_settings_show(scene, 0);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static int settings_grid_clicked(my_object* self, my_event* ev, void* userdata) {
    demo_scene* scene = (demo_scene*)userdata;

    (void)self;
    if (ev->type == MY_EV_MOUSE_UP && (ev->flags & MY_EVF_CLICKED) != 0) {
        scene->show_grid = !scene->show_grid;
        (void)my_ui_button_set_text(scene->settings_grid,
                                    scene->show_grid ? "Grid: ON" : "Grid: OFF");
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static int settings_fullscreen_clicked(my_object* self, my_event* ev,
                                       void* userdata) {
    demo_scene* scene = (demo_scene*)userdata;
    int on;

    (void)self;
    if (ev->type != MY_EV_MOUSE_UP || (ev->flags & MY_EVF_CLICKED) == 0) {
        return MY_EV_CONTINUE;
    }
    on = !scene->fullscreen_on;
    if (my_window_set_fullscreen(scene->window, on) == MY_OK) {
        scene->fullscreen_on = on;
        (void)my_ui_button_set_text(scene->settings_fullscreen,
                                    on ? "Fullscreen: ON" : "Fullscreen: OFF");
        demo_settings_layout(scene);
        my_ui_update(scene->settings_ui);
        printf("[demo] fullscreen %s\n", on ? "on" : "off");
    } else {
        printf("[demo] fullscreen failed: %s\n", SDL_GetError());
    }
    return MY_EV_CONSUMED;
}

static int demo_key_events(my_object* self, my_event* ev, void* userdata) {
    demo_scene* scene = (demo_scene*)userdata;

    (void)self;
    if (scene->settings_open && ev->type == MY_EV_KEY_DOWN &&
        ev->key == SDLK_ESCAPE) {
        demo_settings_show(scene, 0);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static demo_scene* demo_create(my_window* window, const char* texture_path) {
    static const double colors[3][3] = {
        { 0.85, 0.25, 0.25 },
        { 0.30, 0.75, 0.35 },
        { 0.30, 0.55, 0.95 }
    };
    demo_scene* scene;
    my_texture* texture;
    int i;

    scene = (demo_scene*)calloc(1, sizeof(*scene));
    if (scene == NULL) {
        return NULL;
    }
    scene->show_grid = 1;
    scene->move_speed = 4.5;
    scene->window = window;
    scene->renderer = my_renderer_new(window);
    if (scene->renderer == NULL) {
        free(scene);
        return NULL;
    }

    scene->world = my_scene_new(window, "demo.world");
    scene->camera = my_camera_new("demo.camera");
    if (scene->world == NULL || scene->camera == NULL) {
        demo_free(scene);
        return NULL;
    }
    my_camera_set_position(scene->camera, DEMO_WORLD_W * 0.5,
                           DEMO_WORLD_H * 0.5);
    my_camera_set_view_height(scene->camera, DEMO_WORLD_H);
    my_camera_set_clear_color(scene->camera, 0.07, 0.08, 0.10, 1.0);

    scene->input = my_input_new();
    if (scene->input == NULL) {
        demo_free(scene);
        return NULL;
    }
    my_input_bind_key_pair(scene->input, "move_x", SDLK_a, SDLK_d);
    my_input_bind_key_pair(scene->input, "move_x", SDLK_LEFT, SDLK_RIGHT);
    my_input_bind_key_pair(scene->input, "move_y", SDLK_s, SDLK_w);
    my_input_bind_key_pair(scene->input, "move_y", SDLK_DOWN, SDLK_UP);
    my_input_bind_key(scene->input, "reset", SDLK_r);
    my_input_bind_key_pair(scene->input, "camera_zoom", SDLK_MINUS, SDLK_EQUALS);
    my_input_bind_key_pair(scene->input, "camera_yaw", SDLK_q, SDLK_e);
    my_input_bind_key(scene->input, "camera_follow", SDLK_c);
    my_input_bind_key(scene->input, "camera_reset", SDLK_z);
    my_input_bind_mouse(scene->input, "select", 1);
    my_input_bind_gamepad_axis(scene->input, "move_x",
                               SDL_CONTROLLER_AXIS_LEFTX, 0);
    my_input_bind_gamepad_axis(scene->input, "move_y",
                               SDL_CONTROLLER_AXIS_LEFTY, 1);
    my_input_bind_gamepad_button(scene->input, "reset",
                                 SDL_CONTROLLER_BUTTON_Y);
    scene->input_node = my_input_attach(scene->input, my_window_dispatcher(window));

    texture = texture_path != NULL ? my_texture_load(texture_path) : make_demo_texture();
    if (texture == NULL) {
        demo_free(scene);
        return NULL;
    }

    scene->player = my_game_obj_new("player", 1.2, 1.2);
    if (scene->player == NULL) {
        my_texture_put(texture);
        demo_free(scene);
        return NULL;
    }
    my_game_obj_set_texture(scene->player, texture);
    my_texture_put(texture);
    my_game_obj_set_position(scene->player, 10.0, 2.0);
    my_game_obj_set_color(scene->player, 1.0, 1.0, 1.0, 1.0);
    if (my_game_obj_add_child((my_game_obj*)scene->world, scene->player) != MY_OK) {
        my_object_destroy(&scene->player->base);
        scene->player = NULL;
        demo_free(scene);
        return NULL;
    }
    (void)my_object_listen(&scene->player->base,
                           MY_EV_MASK(MY_EV_MOUSE_ENTER) |
                           MY_EV_MASK(MY_EV_MOUSE_LEAVE) |
                           MY_EV_MASK(MY_EV_MOUSE_DOWN),
                           10, player_events, scene);

    for (i = 0; i < 3; i++) {
        scene->buttons[i] = my_button_new("button", 1.6, 0.9,
                                          colors[i][0], colors[i][1], colors[i][2]);
        if (scene->buttons[i] == NULL) {
            demo_free(scene);
            return NULL;
        }
        my_game_obj_set_position(&scene->buttons[i]->base,
                                 2.5 + 2.0 * (double)i,
                                 DEMO_WORLD_H - 1.6);
        if (my_game_obj_add_child((my_game_obj*)scene->world,
                                  &scene->buttons[i]->base) != MY_OK) {
            my_object_destroy(&scene->buttons[i]->base.base);
            scene->buttons[i] = NULL;
            demo_free(scene);
            return NULL;
        }
        (void)my_object_listen(&scene->buttons[i]->base.base,
                               MY_EV_MASK(MY_EV_MOUSE_UP),
                               10, button_events, scene);
    }

    scene->slider = my_slider_new("slider", 6.0, 0.6, 0.7, 1.0);
    if (scene->slider == NULL) {
        demo_free(scene);
        return NULL;
    }
    my_game_obj_set_position(&scene->slider->base, 4.5, 1.2);
    if (my_game_obj_add_child((my_game_obj*)scene->world,
                              &scene->slider->base) != MY_OK) {
        my_object_destroy(&scene->slider->base.base);
        demo_free(scene);
        return NULL;
    }
    my_slider_set_value(scene->slider, 0.5);

    /* 像素坐标 UI：面板 + 标签 + 按钮 + 滑块，全部用 my_ui 布局 */
    {
        const char* font_path = find_font_path();
        my_font* font = NULL;

        if (font_path != NULL) {
            font = my_font_load(font_path, 16);
        }
        if (font == NULL) {
            printf("[demo] no usable font; UI text disabled (%s)\n", SDL_GetError());
        }

        scene->ui = my_ui_new(window);
        if (scene->ui == NULL) {
            printf("[demo] UI root creation failed: %s\n", SDL_GetError());
        } else {
            /* 相机显示区域是 UI 控件，默认全屏；z=-1000，永远在 HUD 下面 */
            scene->camera_view = my_camera_view_new_fullscreen(
                scene->ui, scene->camera, scene->world);
            if (scene->camera_view == NULL) {
                printf("[demo] camera view creation failed: %s\n", SDL_GetError());
                demo_free(scene);
                return NULL;
            }
            (void)my_object_listen(&scene->camera_view->base.base.base,
                                   MY_EV_MASK(MY_EV_WHEEL), 20,
                                   demo_camera_wheel, scene);

            scene->ui_panel = my_ui_panel_new(scene->ui, 12.0, 8.0, 420.0, 64.0,
                                              0.06, 0.07, 0.10, 0.82);
            if (font != NULL) {
                scene->ui_help = my_ui_label_new(
                    scene->ui, font,
                    "WASD / left stick: move   LMB: buttons   drag: scale",
                    20.0, 14.0);
                scene->ui_status = my_ui_label_new(
                    scene->ui, font,
                    "R / Y: reset   ESC: quit   clicks: 0   scale: 1.25   speed: 4.5",
                    20.0, 38.0);

                scene->ui_reset = my_ui_button_new(
                    scene->ui, -116.0, 8.0, 96.0, 32.0, font, "Reset",
                    0.82, 0.25, 0.25);
                if (scene->ui_reset != NULL) {
                    my_ui_widget_set_anchor(&scene->ui_reset->base, 1.0, 0.0);
                    (void)my_object_listen(&scene->ui_reset->base.base.base,
                                           MY_EV_MASK(MY_EV_MOUSE_UP),
                                           10, ui_reset_clicked, scene);
                }
                scene->ui_settings = my_ui_button_new(
                    scene->ui, -12.0, 8.0, 96.0, 32.0, font, "Settings",
                    0.24, 0.42, 0.68);
                if (scene->ui_settings != NULL) {
                    my_ui_widget_set_anchor(&scene->ui_settings->base, 1.0, 0.0);
                    (void)my_object_listen(&scene->ui_settings->base.base.base,
                                           MY_EV_MASK(MY_EV_MOUSE_UP),
                                           10, settings_open_clicked, scene);
                }
            }

            if (scene->ui_help != NULL) {
                my_ui_label_set_color(scene->ui_help, 0.92, 0.94, 0.98, 1.0);
            }
            if (scene->ui_status != NULL) {
                my_ui_label_set_color(scene->ui_status, 0.78, 0.84, 0.92, 1.0);
            }
            my_ui_update(scene->ui);
        }

        /* 设置菜单：独立的第二层 my_ui，z=2000，默认隐藏 */
        if (font != NULL) {
            scene->settings_ui = my_ui_new(window);
        }
        if (scene->settings_ui != NULL) {
            my_game_obj_set_z(&scene->settings_ui->base, 2000.0);
            scene->settings_backdrop = my_ui_panel_new(
                scene->settings_ui, 0.0, 0.0,
                (double)window->pixel_width, (double)window->pixel_height,
                0.02, 0.02, 0.03, 0.68);
            if (scene->settings_backdrop != NULL) {
                my_game_obj_set_pickable(&scene->settings_backdrop->base.base, 1);
                (void)my_object_listen(
                    &scene->settings_backdrop->base.base.base,
                    MY_EV_MASK(MY_EV_MOUSE_DOWN), 10,
                    settings_backdrop_clicked, scene);
            }

            scene->settings_dialog = my_ui_panel_new(
                scene->settings_ui, 0.0, 0.0, 420.0, 320.0,
                0.10, 0.11, 0.14, 0.97);
            if (scene->settings_dialog != NULL) {
                my_game_obj_set_z(&scene->settings_dialog->base.base, 1.0);
                my_game_obj_set_pickable(&scene->settings_dialog->base.base, 1);
            }

            if (font != NULL) {
                scene->settings_title = my_ui_label_new(
                    scene->settings_ui, font, "Settings", 0.0, 0.0);
                scene->settings_speed_label = my_ui_label_new(
                    scene->settings_ui, font, "Move speed", 0.0, 0.0);
                scene->settings_scale_label = my_ui_label_new(
                    scene->settings_ui, font, "Player scale", 0.0, 0.0);
                if (scene->settings_title != NULL) {
                    my_ui_label_set_color(scene->settings_title,
                                          0.96, 0.97, 1.0, 1.0);
                }
                if (scene->settings_speed_label != NULL) {
                    my_ui_label_set_color(scene->settings_speed_label,
                                          0.82, 0.86, 0.94, 1.0);
                }
                if (scene->settings_scale_label != NULL) {
                    my_ui_label_set_color(scene->settings_scale_label,
                                          0.82, 0.86, 0.94, 1.0);
                }

                scene->settings_speed = my_ui_slider_new(
                    scene->settings_ui, 0.0, 0.0, 380.0, 12.0, 14.0, 24.0);
                if (scene->settings_speed != NULL) {
                    my_ui_slider_set_value(scene->settings_speed, 0.5);
                }
                scene->settings_scale = my_ui_slider_new(
                    scene->settings_ui, 0.0, 0.0, 380.0, 12.0, 14.0, 24.0);
                if (scene->settings_scale != NULL) {
                    my_ui_slider_set_value(scene->settings_scale, 0.5);
                }

                scene->settings_grid = my_ui_button_new(
                    scene->settings_ui, 0.0, 0.0, 200.0, 32.0, font,
                    "Grid: ON", 0.24, 0.52, 0.38);
                if (scene->settings_grid != NULL) {
                    (void)my_object_listen(&scene->settings_grid->base.base.base,
                                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                                           settings_grid_clicked, scene);
                }
                scene->settings_fullscreen = my_ui_button_new(
                    scene->settings_ui, 0.0, 0.0, 200.0, 32.0, font,
                    "Fullscreen: OFF", 0.30, 0.42, 0.62);
                if (scene->settings_fullscreen != NULL) {
                    (void)my_object_listen(
                        &scene->settings_fullscreen->base.base.base,
                        MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                        settings_fullscreen_clicked, scene);
                }
                scene->settings_close = my_ui_button_new(
                    scene->settings_ui, 0.0, 0.0, 120.0, 32.0, font,
                    "Close", 0.42, 0.44, 0.50);
                if (scene->settings_close != NULL) {
                    (void)my_object_listen(&scene->settings_close->base.base.base,
                                           MY_EV_MASK(MY_EV_MOUSE_UP), 10,
                                           settings_close_clicked, scene);
                }
            }
            demo_settings_layout(scene);
            my_ui_update(scene->settings_ui);
            my_game_obj_set_visible(&scene->settings_ui->base, 0);
        }

        if (scene->settings_ui != NULL) {
            (void)my_object_listen(&window->base.base,
                                   MY_EV_MASK(MY_EV_KEY_DOWN), 1000,
                                   demo_key_events, scene);
        }

        if (font != NULL) {
            my_font_put(font);
        }
    }

    return scene;
}

static void demo_update(demo_scene* scene, double dt) {
    double ax;
    double ay;
    double px;
    double py;
    double scale;
    double half;
    double zoom_axis;
    double yaw_axis;

    if (scene == NULL || scene->player == NULL) {
        return;
    }

    demo_layout_world(scene);

    if (my_input_pressed(scene->input, "reset")) {
        demo_reset(scene);
    }

    if (!scene->settings_open) {
        if (my_input_pressed(scene->input, "camera_reset")) {
            demo_camera_reset(scene);
        }
        if (my_input_pressed(scene->input, "camera_follow")) {
            demo_camera_toggle_follow(scene);
        }
        zoom_axis = my_input_axis(scene->input, "camera_zoom");
        yaw_axis = my_input_axis(scene->input, "camera_yaw");
        if (zoom_axis != 0.0) {
            my_camera_zoom_by(scene->camera,
                              exp(zoom_axis * dt * 2.0));
        }
        if (yaw_axis != 0.0) {
            my_camera_set_rotation(
                scene->camera,
                my_camera_world_rotation(scene->camera) + yaw_axis * dt * 60.0);
        }
    }

    if (scene->settings_speed != NULL) {
        scene->move_speed = 1.0 + 7.0 * my_ui_slider_value(scene->settings_speed);
    } else {
        scene->move_speed = 4.5;
    }

    /* 设置菜单里的 scale 滑块是主滑块的镜像 */
    if (scene->settings_open && scene->settings_scale != NULL) {
        double value = my_ui_slider_value(scene->settings_scale);

        if (value != my_slider_value(scene->slider)) {
            my_slider_set_value(scene->slider, value);
        }
    }

    scale = 0.5 + 1.5 * my_slider_value(scene->slider);
    my_game_obj_set_scale(scene->player, scale, scale);

    /* 像素 HUD：状态文字限频更新，布局由 my_ui_update 统一同步 */
    if (scene->ui_status != NULL) {
        scene->hud_tick++;
        if (scene->hud_tick >= 15 ||
            scene->hud_last_clicks != scene->player_clicks ||
            scene->hud_last_scale != scale) {
            char status[192];
            const char* old = my_ui_label_string(scene->ui_status);

            scene->hud_tick = 0;
            snprintf(status, sizeof(status),
                     "R/Y reset  C follow  Z camera  +/- zoom  Q/E yaw  "
                     "wheel zoom  clicks:%u scale:%.2f",
                     scene->player_clicks, scale);
            if (old == NULL || strcmp(old, status) != 0) {
                (void)my_ui_label_set_text(scene->ui_status, status);
            }
            scene->hud_last_clicks = scene->player_clicks;
            scene->hud_last_scale = scale;
        }
    }

    ax = my_input_axis(scene->input, "move_x");
    ay = my_input_axis(scene->input, "move_y");
    if (ax != 0.0 || ay != 0.0) {
        px = my_game_obj_world_x(scene->player) + ax * scene->move_speed * dt;
        py = my_game_obj_world_y(scene->player) + ay * scene->move_speed * dt;
        half = 0.6 * scale;

        if (px < half) px = half;
        if (px > DEMO_WORLD_W - half) px = DEMO_WORLD_W - half;
        if (py < half) py = half;
        if (py > DEMO_WORLD_H - half) py = DEMO_WORLD_H - half;

        my_game_obj_set_position(scene->player, px, py);
    }

    /* 玩家先动，相机后跟；没有跟随/边界时这步是空操作 */
    my_camera_update(scene->camera, dt);
}

static void demo_draw(demo_scene* scene) {
    my_renderer* renderer = scene->renderer;

    demo_layout_world(scene);
    if (scene->settings_open) {
        demo_settings_layout(scene);
    }
    my_ui_update(scene->ui);
    my_ui_update(scene->settings_ui);

    if (my_renderer_begin(renderer, 1) != MY_OK) {
        return;
    }

    /* 相机 pass：世界画在 camera_view 的像素矩形里 */
    if (scene->camera_view != NULL &&
        my_camera_view_begin_render(scene->camera_view, renderer, 1) == MY_OK) {
        if (scene->show_grid) {
            draw_grid(renderer, scene->camera_view);
        }
        my_camera_view_draw_scene(scene->camera_view, renderer);
        my_camera_view_end_render(scene->camera_view, renderer);
    }

    /* UI pass：永远最后画，盖在相机区域上面 */
    if (scene->ui != NULL) {
        my_renderer_draw_ui(renderer, (my_game_obj*)scene->ui);
    }
    if (scene->settings_ui != NULL) {
        my_renderer_draw_ui(renderer, (my_game_obj*)scene->settings_ui);
    }
    my_renderer_end(renderer);
}

static void show_fatal(const char* title, const char* detail) {
    char message[512];

    printf("[demo] %s: %s\n", title, detail);
    snprintf(message, sizeof(message), "%s\n\n%s", title, detail);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "microYoukai", message, NULL);
}

static int run_demo(int frames, const char* shot_path, const char* texture_path,
                    int start_settings) {
    my_window* self;
    demo_scene* scene;
    Uint32 last;
    int frame = 0;

    self = my_window_new("microYoukai - WASD move | C follow | Z camera | Settings | ESC quit",
                         WIN_PIXEL_W, WIN_PIXEL_H);
    if (self == NULL) {
        show_fatal("窗口创建失败（可能缺少显卡驱动）", SDL_GetError());
        return 1;
    }

    scene = demo_create(self, texture_path);
    if (scene == NULL) {
        show_fatal("初始化失败", SDL_GetError());
        my_window_destroy(self);
        return 1;
    }
    if (start_settings) {
        demo_settings_show(scene, 1);
    }

    printf("=== microYoukai interactive demo ===\n");
    printf("  GL     : %s\n", my_renderer_gl_version(scene->renderer));
    printf("  device : %s\n", my_renderer_gl_renderer(scene->renderer));
    printf("  view   : %.2f x %.2f m (ppm %.2f)\n",
           self->base.width, self->base.height, my_window_ppm(self));
    printf("--- controls ---\n");
    printf("  W A S D / arrow keys : move the checker square\n");
    printf("  left stick           : move (gamepad; Y resets)\n");
    printf("  click the 3 color buttons : retint the square (console logs)\n");
    printf("  drag the bottom slider    : resize the square\n");
    printf("  C / Z                     : camera follow / reset\n");
    printf("  + - / wheel               : camera zoom (visible height)\n");
    printf("  Q / E                     : camera yaw (roll)\n");
    printf("  top-right Settings        : open the pixel UI settings menu\n");
    printf("  R / Y : reset        ESC : close settings / quit\n");
    printf("----------------\n");

    last = SDL_GetTicks();
    while (!my_window_should_close(self)) {
        Uint32 now;
        double dt;

        my_input_begin_frame(scene->input);
        my_window_pump(self);

        now = SDL_GetTicks();
        dt = (double)(now - last) / 1000.0;
        last = now;
        if (dt > 0.1) {
            dt = 0.1;
        }
        demo_update(scene, dt);

        demo_draw(scene);

        if (shot_path != NULL && frame == 1) {
            if (save_screenshot(shot_path, self->pixel_width, self->pixel_height) == 0) {
                printf("[demo] screenshot: %s\n", shot_path);
            } else {
                printf("[demo] screenshot failed: %s\n", SDL_GetError());
            }
        }

        my_window_present(self);
        SDL_Delay(16);

        frame++;
        if (frames != 0 && frame >= frames) {
            break;
        }
    }

    printf("[demo] frames=%d, objects=%d, draw calls=%d\n",
           frame, my_renderer_object_count(scene->renderer),
           my_renderer_draw_calls(scene->renderer));
    printf("[demo] player clicks=%u, slider=%.2f\n",
           scene->player_clicks, my_slider_value(scene->slider));

    demo_free(scene);
    my_window_destroy(self);
    return 0;
}

/* ==========================================================================
 * 自动交互测试（--autotest）
 * 用 SDL_PushEvent 注入输入，不需要人点；返回非 0 表示有失败
 * ========================================================================== */
static int auto_fail = 0;

static int capture_calls;
static int target_calls;
static int capture_phase_ok;
static int target_phase_ok;
static int capture_before_target;

static int capture_probe(my_object* self, my_event* ev, void* userdata) {
    (void)self;
    (void)userdata;
    if (ev->type == MY_EV_MOUSE_DOWN) {
        capture_calls++;
        if (ev->phase == MY_EV_PHASE_CAPTURE) {
            capture_phase_ok = 1;
        }
        if (target_calls == 0) {
            capture_before_target = 1;
        }
    }
    return MY_EV_CONTINUE;
}

static int target_probe(my_object* self, my_event* ev, void* userdata) {
    (void)self;
    (void)userdata;
    if (ev->type == MY_EV_MOUSE_DOWN) {
        target_calls++;
        if (ev->phase == MY_EV_PHASE_TARGET) {
            target_phase_ok = 1;
        }
    }
    return MY_EV_CONTINUE;
}

static int capture_eat(my_object* self, my_event* ev, void* userdata) {
    (void)self;
    (void)userdata;
    if (ev->type == MY_EV_MOUSE_DOWN) {
        capture_calls++;
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

static void auto_check(int cond, const char* name) {
    printf("[%s] %s\n", cond ? " OK " : "FAIL", name);
    if (!cond) {
        auto_fail++;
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

static int push_mouse(my_window* self, Uint32 type, double wx, double wy, int button) {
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

/* 合成手柄事件：没有真实设备也能测输入映射 */
static int push_gamepad_button(my_window* self, int button, int down) {
    SDL_Event e;

    (void)self;
    memset(&e, 0, sizeof(e));
    e.type = down ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP;
    e.cbutton.which = 0;
    e.cbutton.button = (Uint8)button;
    e.cbutton.state = down ? SDL_PRESSED : SDL_RELEASED;
    return SDL_PushEvent(&e) == 1 ? 0 : -1;
}

static int push_gamepad_axis(my_window* self, int axis, int value) {
    SDL_Event e;

    (void)self;
    memset(&e, 0, sizeof(e));
    e.type = SDL_CONTROLLERAXISMOTION;
    e.caxis.which = 0;
    e.caxis.axis = (Uint8)axis;
    e.caxis.value = (Sint16)value;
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

static int drag_ui_slider(my_window* self, my_ui_slider* slider, double value) {
    double x;
    double y;

    if (slider == NULL) {
        return -1;
    }
    x = my_game_obj_world_x(&slider->base.base) +
        value * slider->base.base.width;
    y = my_game_obj_world_y(&slider->base.base) -
        0.5 * slider->base.base.height;

    if (push_mouse(self, SDL_MOUSEMOTION, x, y, 0) != 0) return -1;
    my_window_pump(self);
    if (push_mouse(self, SDL_MOUSEBUTTONDOWN, x, y, 1) != 0) return -1;
    my_window_pump(self);
    if (push_mouse(self, SDL_MOUSEBUTTONUP, x, y, 1) != 0) return -1;
    my_window_pump(self);
    return 0;
}

static int run_autotest(void) {
    my_window* self;
    demo_scene* scene;
    my_dispatcher* dispatcher;
    my_dispatcher* world_dispatcher;
    double px;
    double py;
    double knob_x;
    double x_before;
    double target_value;
    unsigned int clicks_before;
    int ok = 1;

    self = my_window_new("microYoukai - autotest", WIN_PIXEL_W, WIN_PIXEL_H);
    if (self == NULL) {
        printf("[autotest] window failed: %s\n", SDL_GetError());
        return 1;
    }
    scene = demo_create(self, NULL);
    if (scene == NULL) {
        printf("[autotest] scene failed: %s\n", SDL_GetError());
        my_window_destroy(self);
        return 1;
    }
    dispatcher = my_window_dispatcher(self);
    world_dispatcher = my_scene_dispatcher(scene->world);
    printf("=== autotest ===\n");

    if (scene->ui_help != NULL) {
        auto_check(my_ui_label_valid(scene->ui_help) &&
                   scene->ui_help->text != NULL &&
                   my_text_pixel_width(scene->ui_help->text) > 0 &&
                   my_text_pixel_height(scene->ui_help->text) > 0,
                   "UI label rendered to a texture");
    } else {
        printf("[autotest] UI text skipped (no usable system font)\n");
    }

    /* 先把 SDL 里启动阶段积压的事件（窗口显示/光标位置）排空，
     * 否则它们会排在我们注入的事件之后，把 hover 覆盖掉。 */
    SDL_PumpEvents();
    {
        SDL_Event drain;
        while (SDL_PollEvent(&drain)) {
        }
    }

    /* 1. 悬停 */
    px = my_game_obj_world_x(&scene->buttons[0]->base);
    py = my_game_obj_world_y(&scene->buttons[0]->base);
    ok &= push_mouse(self, SDL_MOUSEMOTION, px, py, 0) == 0;
    my_window_pump(self);
    auto_check(my_button_hovered(scene->buttons[0]) == 1, "hover enters button 0");

    /* 2. 按下 + 抬起 = 点击 */
    clicks_before = my_button_clicks(scene->buttons[0]);
    ok &= push_mouse(self, SDL_MOUSEBUTTONDOWN, px, py, 1) == 0;
    my_window_pump(self);
    auto_check(my_button_pressed(scene->buttons[0]) == 1, "button 0 pressed");
    ok &= push_mouse(self, SDL_MOUSEBUTTONUP, px, py, 1) == 0;
    my_window_pump(self);
    auto_check(my_button_clicks(scene->buttons[0]) == clicks_before + 1,
               "button 0 click counted");
    auto_check(scene->player->render.r == scene->buttons[0]->base_r &&
               scene->player->render.g == scene->buttons[0]->base_g,
               "player color changed by button listener");
    auto_check(my_dispatcher_focus(dispatcher) == &scene->camera_view->base.base,
               "UI focus stays on camera view");
    auto_check(my_dispatcher_focus(world_dispatcher) == &scene->buttons[0]->base,
               "world focus moved to button 0");

    /* 3. 移出后 hover 清除 */
    ok &= push_mouse(self, SDL_MOUSEMOTION, 0.5, 0.5, 0) == 0;
    my_window_pump(self);
    auto_check(my_button_hovered(scene->buttons[0]) == 0, "hover leaves button 0");

    /* 3b. 按下后拖出按钮再松手：不应该算点击 */
    {
        unsigned int before = my_button_clicks(scene->buttons[0]);

        ok &= push_mouse(self, SDL_MOUSEMOTION, px, py, 0) == 0;
        my_window_pump(self);
        ok &= push_mouse(self, SDL_MOUSEBUTTONDOWN, px, py, 1) == 0;
        my_window_pump(self);
        ok &= push_mouse(self, SDL_MOUSEMOTION, 0.5, 0.5, 0) == 0;
        my_window_pump(self);
        ok &= push_mouse(self, SDL_MOUSEBUTTONUP, 0.5, 0.5, 1) == 0;
        my_window_pump(self);
        auto_check(my_button_clicks(scene->buttons[0]) == before,
                   "release outside does not count as click");
        auto_check(my_button_pressed(scene->buttons[0]) == 0,
                   "button pressed state resets");
    }

    /* 4. 输入映射 + 移动 */
    my_input_begin_frame(scene->input);
    ok &= push_key(self, SDL_KEYDOWN, SDLK_d) == 0;
    my_window_pump(self);
    auto_check(my_input_axis(scene->input, "move_x") > 0.9, "D maps to +move_x");
    auto_check(my_input_pressed(scene->input, "move_x") == 1, "move_x pressed edge");
    x_before = my_game_obj_world_x(scene->player);
    demo_update(scene, 0.2);
    auto_check(my_game_obj_world_x(scene->player) > x_before + 0.1,
               "player moved right by input axis");
    ok &= push_key(self, SDL_KEYUP, SDLK_d) == 0;
    my_window_pump(self);
    auto_check(my_input_axis(scene->input, "move_x") == 0.0, "D release clears axis");

    /* 5. 滑块拖动（指针捕获 + 子节点冒泡） */
    knob_x = my_game_obj_world_x(&scene->slider->base) +
             (my_slider_value(scene->slider) - 0.5) *
             (scene->slider->base.width - scene->slider->knob_width);
    ok &= push_mouse(self, SDL_MOUSEMOTION, knob_x, 1.2, 0) == 0;
    my_window_pump(self);
    ok &= push_mouse(self, SDL_MOUSEBUTTONDOWN, knob_x, 1.2, 1) == 0;
    my_window_pump(self);
    target_value = 0.85;
    knob_x = my_game_obj_world_x(&scene->slider->base) +
             (target_value - 0.5) *
             (scene->slider->base.width - scene->slider->knob_width);
    ok &= push_mouse(self, SDL_MOUSEMOTION, knob_x, 1.2, 0) == 0;
    my_window_pump(self);
    ok &= push_mouse(self, SDL_MOUSEBUTTONUP, knob_x, 1.2, 1) == 0;
    my_window_pump(self);
    auto_check(my_slider_value(scene->slider) > 0.80 &&
               my_slider_value(scene->slider) < 0.90,
               "slider drag updates value (capture works)");
    auto_check(my_dispatcher_pressed(world_dispatcher) == NULL,
               "capture released on mouse up");

    /* 6. 点击玩家拿到焦点 */
    px = my_game_obj_world_x(scene->player);
    py = my_game_obj_world_y(scene->player);
    ok &= push_mouse(self, SDL_MOUSEMOTION, px, py, 0) == 0;
    my_window_pump(self);
    ok &= push_mouse(self, SDL_MOUSEBUTTONDOWN, px, py, 1) == 0;
    my_window_pump(self);
    auto_check(my_dispatcher_focus(world_dispatcher) == scene->player,
               "clicking player moves focus");
    auto_check(scene->player_clicks == 1, "player instance listener fired");
    ok &= push_mouse(self, SDL_MOUSEBUTTONUP, px, py, 1) == 0;
    my_window_pump(self);

    /* 6b. capture 阶段：窗口先看到，目标随后 */
    {
        my_listener* cap = NULL;
        my_listener* tgt = NULL;

        capture_calls = 0;
        target_calls = 0;
        capture_phase_ok = 0;
        target_phase_ok = 0;
        capture_before_target = 0;

        cap = my_object_listen_capture(&scene->world->base.base,
                                       MY_EV_MASK(MY_EV_MOUSE_DOWN),
                                       500, capture_probe, NULL);
        tgt = my_object_listen(&scene->player->base,
                               MY_EV_MASK(MY_EV_MOUSE_DOWN),
                               500, target_probe, NULL);

        px = my_game_obj_world_x(scene->player);
        py = my_game_obj_world_y(scene->player);
        ok &= push_mouse(self, SDL_MOUSEMOTION, px, py, 0) == 0;
        my_window_pump(self);
        ok &= push_mouse(self, SDL_MOUSEBUTTONDOWN, px, py, 1) == 0;
        my_window_pump(self);
        ok &= push_mouse(self, SDL_MOUSEBUTTONUP, px, py, 1) == 0;
        my_window_pump(self);

        auto_check(cap != NULL && tgt != NULL,
                   "capture and target listeners registered");
        auto_check(capture_calls == 1 && target_calls == 1,
                   "capture and target both run");
        auto_check(capture_phase_ok && target_phase_ok && capture_before_target,
                   "capture phase runs before target");

        if (cap != NULL) {
            my_object_unlisten(cap);
        }
        if (tgt != NULL) {
            my_object_unlisten(tgt);
        }
    }

    /* 6b-2. 捕获监听器可以消费事件，目标阶段不会执行 */
    {
        my_listener* cap = NULL;
        my_listener* tgt = NULL;

        capture_calls = 0;
        target_calls = 0;
        cap = my_object_listen_capture(&scene->world->base.base,
                                       MY_EV_MASK(MY_EV_MOUSE_DOWN),
                                       600, capture_eat, NULL);
        tgt = my_object_listen(&scene->player->base,
                               MY_EV_MASK(MY_EV_MOUSE_DOWN),
                               600, target_probe, NULL);

        px = my_game_obj_world_x(scene->player);
        py = my_game_obj_world_y(scene->player);
        ok &= push_mouse(self, SDL_MOUSEMOTION, px, py, 0) == 0;
        my_window_pump(self);
        ok &= push_mouse(self, SDL_MOUSEBUTTONDOWN, px, py, 1) == 0;
        my_window_pump(self);
        ok &= push_mouse(self, SDL_MOUSEBUTTONUP, px, py, 1) == 0;
        my_window_pump(self);

        auto_check(capture_calls == 1 && target_calls == 0,
                   "capture listener can consume before target");

        if (cap != NULL) {
            my_object_unlisten(cap);
        }
        if (tgt != NULL) {
            my_object_unlisten(tgt);
        }
    }

    /* 6c. 拾取缓存：重复拾取不重排，位置变化后自动失效 */
    {
        my_game_obj* hit;
        double ox;
        double oy;
        unsigned int before;

        ox = my_game_obj_world_x(scene->player);
        oy = my_game_obj_world_y(scene->player);

        hit = my_dispatcher_pick(world_dispatcher, ox, oy);
        auto_check(hit == scene->player, "pick cache finds the player");
        before = my_dispatcher_pick_rebuilds(world_dispatcher);

        hit = my_dispatcher_pick(world_dispatcher, ox, oy);
        auto_check(hit == scene->player &&
                   my_dispatcher_pick_rebuilds(world_dispatcher) == before,
                   "pick cache reused for repeated picks");

        my_game_obj_set_position(scene->player, ox + 1.0, oy);
        auto_check(my_dispatcher_pick(world_dispatcher, ox, oy) != scene->player,
                   "pick cache invalidated by object move");
        auto_check(my_dispatcher_pick(world_dispatcher, ox + 1.0, oy) == scene->player,
                   "pick cache finds object at new position");
        auto_check(my_dispatcher_pick_rebuilds(world_dispatcher) > before,
                   "pick cache rebuilt after move");

        my_game_obj_set_position(scene->player, ox, oy);
    }

    /* 6d. 手柄映射：用合成 SDL 事件，不需要真实设备 */
    my_input_begin_frame(scene->input);
    ok &= push_gamepad_axis(self, SDL_CONTROLLER_AXIS_LEFTX, 32767) == 0;
    my_window_pump(self);
    auto_check(my_input_axis(scene->input, "move_x") > 0.9,
               "left stick maps to +move_x");

    my_input_begin_frame(scene->input);
    ok &= push_gamepad_axis(self, SDL_CONTROLLER_AXIS_LEFTX, 0) == 0;
    my_window_pump(self);
    auto_check(my_input_axis(scene->input, "move_x") == 0.0,
               "left stick release clears axis");

    my_input_begin_frame(scene->input);
    ok &= push_gamepad_axis(self, SDL_CONTROLLER_AXIS_LEFTY, -32767) == 0;
    my_window_pump(self);
    auto_check(my_input_axis(scene->input, "move_y") > 0.9,
               "left stick Y is inverted for +move_y");
    my_input_begin_frame(scene->input);
    ok &= push_gamepad_axis(self, SDL_CONTROLLER_AXIS_LEFTY, 0) == 0;
    my_window_pump(self);

    my_input_begin_frame(scene->input);
    ok &= push_gamepad_button(self, SDL_CONTROLLER_BUTTON_Y, 1) == 0;
    my_window_pump(self);
    auto_check(my_input_pressed(scene->input, "reset") == 1 &&
               my_input_down(scene->input, "reset") == 1,
               "gamepad Y maps to reset");
    ok &= push_gamepad_button(self, SDL_CONTROLLER_BUTTON_Y, 0) == 0;
    my_window_pump(self);
    auto_check(my_input_released(scene->input, "reset") == 1 &&
               my_input_down(scene->input, "reset") == 0,
               "gamepad Y release clears reset");

    /* 6e. 像素 UI：Reset 按钮 */
    if (scene->ui_reset != NULL) {
        unsigned int before = my_ui_button_clicks(scene->ui_reset);

        my_game_obj_set_position(scene->player, 3.0, 3.0);
        my_slider_set_value(scene->slider, 0.9);
        if (scene->settings_speed != NULL) {
            my_ui_slider_set_value(scene->settings_speed, 0.8);
        }
        if (scene->settings_scale != NULL) {
            my_ui_slider_set_value(scene->settings_scale, 0.9);
        }
        my_ui_update(scene->ui);

        ok &= click_ui_button(self, scene->ui_reset) == 0;

        auto_check(my_game_obj_world_x(scene->player) == 10.0 &&
                   my_slider_value(scene->slider) == 0.5 &&
                   (scene->settings_speed == NULL ||
                    my_ui_slider_value(scene->settings_speed) == 0.5) &&
                   (scene->settings_scale == NULL ||
                    my_ui_slider_value(scene->settings_scale) == 0.5) &&
                   scene->move_speed == 4.5,
                   "UI reset button resets state");
        auto_check(my_ui_button_clicks(scene->ui_reset) == before + 1,
                   "UI button click counted");
    }

    /* 6f. 像素 UI：设置菜单（打开、滑块、开关、ESC、关闭） */
    if (scene->settings_ui != NULL && scene->ui_settings != NULL) {
        int grid_before = scene->show_grid;

        ok &= click_ui_button(self, scene->ui_settings) == 0;
        auto_check(scene->settings_open == 1,
                   "settings button opens the menu");

        if (scene->settings_speed != NULL) {
            ok &= drag_ui_slider(self, scene->settings_speed, 0.85) == 0;
            auto_check(my_ui_slider_value(scene->settings_speed) > 0.8 &&
                       my_ui_slider_value(scene->settings_speed) < 0.9,
                       "settings speed slider drags");
        }

        if (scene->settings_scale != NULL) {
            ok &= drag_ui_slider(self, scene->settings_scale, 0.75) == 0;
            my_input_begin_frame(scene->input);
            demo_update(scene, 0.0);
            auto_check(my_slider_value(scene->slider) > 0.7 &&
                       my_slider_value(scene->slider) < 0.8,
                       "settings scale mirrors world slider");
            auto_check(scene->move_speed > 6.0,
                       "settings speed affects movement");
        }

        if (scene->settings_grid != NULL) {
            ok &= click_ui_button(self, scene->settings_grid) == 0;
            auto_check(scene->show_grid != grid_before,
                       "settings grid toggle flips");
            ok &= click_ui_button(self, scene->settings_grid) == 0;
            auto_check(scene->show_grid == grid_before,
                       "settings grid toggle restores");
        }

        if (scene->settings_fullscreen != NULL) {
            double vx0 = 0.0, vy0 = 0.0, vx1 = 0.0, vy1 = 0.0;

            ok &= click_ui_button(self, scene->settings_fullscreen) == 0;
            auto_check(scene->fullscreen_on == 1 &&
                       (SDL_GetWindowFlags(self->window) & SDL_WINDOW_FULLSCREEN) != 0,
                       "settings fullscreen enters fullscreen");
            demo_draw(scene);
            my_camera_view_visible_rect(scene->camera_view,
                                        &vx0, &vy0, &vx1, &vy1);
            auto_check(my_game_obj_world_y(&scene->buttons[0]->base) + 0.45 < vy1 &&
                       my_game_obj_world_y(&scene->buttons[0]->base) - 0.45 > vy0 &&
                       my_game_obj_world_x(&scene->buttons[0]->base) - 0.8 > vx0 &&
                       my_game_obj_world_x(&scene->buttons[0]->base) + 0.8 < vx1,
                       "world buttons stay in fullscreen camera view");
            auto_check(scene->camera_view->pw == (double)self->pixel_width &&
                       scene->camera_view->ph == (double)self->pixel_height,
                       "fullscreen camera view covers the whole window");
            (void)save_screenshot("obj/fullscreen.png",
                                  self->pixel_width, self->pixel_height);
            ok &= click_ui_button(self, scene->settings_fullscreen) == 0;
            auto_check(scene->fullscreen_on == 0 &&
                       (SDL_GetWindowFlags(self->window) & SDL_WINDOW_FULLSCREEN) == 0,
                       "settings fullscreen exits fullscreen");
        }

        ok &= push_key(self, SDL_KEYDOWN, SDLK_ESCAPE) == 0;
        my_window_pump(self);
        auto_check(scene->settings_open == 0 &&
                   my_window_should_close(self) == 0,
                   "ESC closes settings, not the app");

        ok &= click_ui_button(self, scene->ui_settings) == 0;
        auto_check(scene->settings_open == 1, "settings menu reopens");
        ok &= click_ui_button(self, scene->settings_close) == 0;
        auto_check(scene->settings_open == 0, "close button hides settings");

        if (scene->settings_speed != NULL) {
            my_ui_slider_set_value(scene->settings_speed, 0.5);
        }
        if (scene->settings_scale != NULL) {
            my_ui_slider_set_value(scene->settings_scale, 0.5);
        }
        my_slider_set_value(scene->slider, 0.5);
        scene->move_speed = 4.5;
    }

    /* 6g. 相机：屏幕/世界映射、缩放、旋转、UI 不受影响 */
    {
        double wx = 0.0, wy = 0.0, sx = 0.0, sy = 0.0;
        double vx0 = 0.0, vy0 = 0.0, vx1 = 0.0, vy1 = 0.0;

        demo_camera_reset(scene);
        my_ui_update(scene->ui);

        my_camera_view_pixel_to_world(scene->camera_view, 400.0, 300.0,
                                      &wx, &wy);
        auto_check(fabs(wx - DEMO_WORLD_W * 0.5) < 0.01 &&
                   fabs(wy - DEMO_WORLD_H * 0.5) < 0.01,
                   "camera center maps to view center");

        my_camera_view_world_to_pixel(scene->camera_view,
                                      DEMO_WORLD_W * 0.5,
                                      DEMO_WORLD_H * 0.5, &sx, &sy);
        auto_check(fabs(sx - 400.0) < 0.51 && fabs(sy - 300.0) < 0.51,
                   "view center maps back to camera center");

        my_camera_set_view_height(scene->camera, 4.8);
        my_ui_update(scene->ui);
        my_camera_view_visible_rect(scene->camera_view,
                                    &vx0, &vy0, &vx1, &vy1);
        auto_check(fabs((vy1 - vy0) - 4.8) < 0.01 &&
                   fabs((vx1 - vx0) - 6.4) < 0.01,
                   "camera view height controls visible metres");
        my_camera_view_world_to_pixel(scene->camera_view,
                                      DEMO_WORLD_W * 0.5,
                                      DEMO_WORLD_H * 0.5 + 1.2, &sx, &sy);
        auto_check(fabs(sx - 400.0) < 0.51 && fabs(sy - 150.0) < 0.51,
                   "zoom maps 1.2m above centre to 150px");
    }

    /* 6h. 相机移动后：世界点击按相机映射，UI 仍固定在屏幕上 */
    {
        double sx = 0.0, sy = 0.0;
        unsigned int before;

        demo_camera_reset(scene);
        my_camera_set_position(scene->camera,
                               my_game_obj_world_x(&scene->buttons[0]->base),
                               my_game_obj_world_y(&scene->buttons[0]->base));
        my_camera_set_view_height(scene->camera, 4.8);
        my_ui_update(scene->ui);

        my_camera_view_world_to_pixel(scene->camera_view,
                                      my_game_obj_world_x(&scene->buttons[0]->base),
                                      my_game_obj_world_y(&scene->buttons[0]->base),
                                      &sx, &sy);
        before = my_button_clicks(scene->buttons[0]);
        ok &= push_mouse_pixel(self, SDL_MOUSEMOTION,
                               (int)(sx + 0.5), (int)(sy + 0.5), 0) == 0;
        my_window_pump(self);
        ok &= push_mouse_pixel(self, SDL_MOUSEBUTTONDOWN,
                               (int)(sx + 0.5), (int)(sy + 0.5), 1) == 0;
        my_window_pump(self);
        ok &= push_mouse_pixel(self, SDL_MOUSEBUTTONUP,
                               (int)(sx + 0.5), (int)(sy + 0.5), 1) == 0;
        my_window_pump(self);
        auto_check(my_button_clicks(scene->buttons[0]) == before + 1,
                   "camera-mapped world click reaches button 0");
        auto_check(my_dispatcher_focus(dispatcher) ==
                       &scene->camera_view->base.base,
                   "camera view owns UI focus for world clicks");

        /* UI 按钮的屏幕位置不受相机影响 */
        demo_camera_reset(scene);
        my_camera_set_position(scene->camera, -100.0, -100.0);
        my_ui_update(scene->ui);
        before = my_ui_button_clicks(scene->ui_reset);
        ok &= click_ui_button(self, scene->ui_reset) == 0;
        auto_check(my_ui_button_clicks(scene->ui_reset) == before + 1,
                   "UI stays fixed and clickable while camera moves");
        demo_camera_reset(scene);
        my_ui_update(scene->ui);
    }

    /* 6i. 相机旋转：世界->像素->世界往返 */
    {
        double wx = 0.0, wy = 0.0;
        double sx = 0.0, sy = 0.0;

        demo_camera_reset(scene);
        my_camera_set_rotation(scene->camera, 90.0);
        my_ui_update(scene->ui);
        my_camera_view_world_to_pixel(scene->camera_view, 7.4, 4.8, &sx, &sy);
        my_camera_view_pixel_to_world(scene->camera_view, sx, sy, &wx, &wy);
        auto_check(fabs(wx - 7.4) < 0.01 && fabs(wy - 4.8) < 0.01,
                   "rotated camera pixel/world roundtrip");
        auto_check(fabs(sx - 400.0) > 1.0 || fabs(sy - 300.0) > 1.0,
                   "rotation actually changes the mapping");

        my_camera_set_view_height(scene->camera, 7.2);
        my_camera_set_rotation(scene->camera, 25.0);
        my_ui_update(scene->ui);
        demo_draw(scene);
        (void)save_screenshot("obj/camera-rotated.png",
                              self->pixel_width, self->pixel_height);

        demo_camera_reset(scene);
        my_ui_update(scene->ui);
    }

    /* 6j. 跟随、死区、边界 */
    {
        demo_camera_reset(scene);
        my_camera_set_position(scene->camera, 0.0, 0.0);
        my_camera_follow(scene->camera, scene->player, 0.0);
        my_camera_update(scene->camera, 0.0);
        auto_check(fabs(my_camera_world_x(scene->camera) -
                        my_game_obj_world_x(scene->player)) < 0.01 &&
                   fabs(my_camera_world_y(scene->camera) -
                        my_game_obj_world_y(scene->player)) < 0.01,
                   "camera follow snaps to target");

        my_camera_set_position(scene->camera, 0.0, 0.0);
        my_camera_set_deadzone(scene->camera, 4.0, 4.0);
        my_camera_update(scene->camera, 0.0);
        /* player 在 (10,2)：x 差 10 > 2，y 差 2 正好在死区边缘 */
        auto_check(fabs(my_camera_world_x(scene->camera) - 8.0) < 0.01 &&
                   fabs(my_camera_world_y(scene->camera) - 0.0) < 0.01,
                   "camera deadzone limits follow");
        my_camera_set_deadzone(scene->camera, 0.0, 0.0);
        my_camera_clear_follow(scene->camera);

        my_camera_set_bounds(scene->camera, -5.0, -5.0, 5.0, 5.0);
        my_camera_set_position(scene->camera, 20.0, 20.0);
        my_camera_update(scene->camera, 0.0);
        auto_check(fabs(my_camera_world_x(scene->camera) - 5.0) < 0.01 &&
                   fabs(my_camera_world_y(scene->camera) - 5.0) < 0.01,
                   "camera bounds clamp the centre");
        my_camera_clear_bounds(scene->camera);
        demo_camera_reset(scene);
        my_ui_update(scene->ui);
    }

    /* 6k. 多机位：同一 scene，两个 view 各用各的矩形/相机 */
    {
        my_camera* camera2 = my_camera_new("camera2");
        my_camera_view* view2 = NULL;

        if (camera2 != NULL) {
            my_camera_set_position(camera2, 2.5, 8.0);
            my_camera_set_view_height(camera2, 4.8);
            view2 = my_camera_view_new(scene->ui, camera2, scene->world,
                                        600.0, 450.0, 160.0, 120.0);
        }
        auto_check(view2 != NULL, "second camera view created");
        if (view2 != NULL) {
            double wx = 0.0, wy = 0.0, sx = 0.0, sy = 0.0;

            my_ui_update(scene->ui);
            auto_check(fabs(view2->px - 600.0) < 0.51 &&
                       fabs(view2->py - 450.0) < 0.51 &&
                       fabs(view2->pw - 160.0) < 0.51 &&
                       fabs(view2->ph - 120.0) < 0.51,
                       "second camera view keeps its pixel rect");
            my_camera_view_pixel_to_world(view2, 680.0, 510.0, &wx, &wy);
            auto_check(fabs(wx - 2.5) < 0.01 && fabs(wy - 8.0) < 0.01,
                       "second camera maps its own centre");
            my_camera_view_world_to_pixel(view2, 2.5, 8.0, &sx, &sy);
            auto_check(fabs(sx - 680.0) < 0.51 && fabs(sy - 510.0) < 0.51,
                       "second camera maps back to its own centre");

            if (my_renderer_begin(scene->renderer, 1) == MY_OK) {
                if (my_camera_view_begin_render(scene->camera_view,
                                                scene->renderer, 1) == MY_OK) {
                    if (scene->show_grid) {
                        draw_grid(scene->renderer, scene->camera_view);
                    }
                    (void)my_camera_view_draw_scene(scene->camera_view,
                                                   scene->renderer);
                    my_camera_view_end_render(scene->camera_view,
                                              scene->renderer);
                }
                if (my_camera_view_begin_render(view2, scene->renderer, 1) ==
                    MY_OK) {
                    if (scene->show_grid) {
                        draw_grid(scene->renderer, view2);
                    }
                    (void)my_camera_view_draw_scene(view2, scene->renderer);
                    my_camera_view_end_render(view2, scene->renderer);
                }
                (void)my_renderer_draw_ui(scene->renderer,
                                          (my_game_obj*)scene->ui);
                my_renderer_end(scene->renderer);
                (void)save_screenshot("obj/camera-split.png",
                                      self->pixel_width, self->pixel_height);
            }
            my_camera_view_destroy(view2);
        }
        my_camera_destroy(camera2);
        my_ui_update(scene->ui);
    }

    /* 7. 焦点对象被销毁：派发器必须忘掉它（不能悬垂） */
    {
        my_game_obj* temp = my_game_obj_new("temp", 0.5, 0.5);

        if (temp != NULL) {
            if (my_game_obj_add_child((my_game_obj*)self, temp) == MY_OK) {
                my_dispatcher_set_focus(dispatcher, temp);
                my_object_destroy(&temp->base);
                auto_check(my_dispatcher_focus(dispatcher) == NULL,
                           "destroyed focus target is cleared");
            }
        }
    }

    /* 8. 渲染一帧并存图 */
    demo_draw(scene);
    auto_check(save_screenshot("obj/autotest.png", self->pixel_width,
                               self->pixel_height) == 0,
               "autotest screenshot saved");

    /* 9. ESC 退出 */
    ok &= push_key(self, SDL_KEYDOWN, SDLK_ESCAPE) == 0;
    my_window_pump(self);
    auto_check(my_window_should_close(self) == 1, "ESC requests close");
    auto_check(my_dispatcher_dropped(dispatcher) == 0, "no events dropped");
    (void)ok;

    demo_free(scene);
    my_window_destroy(self);

    printf("=== autotest: %s (%d failure%s) ===\n",
           auto_fail == 0 ? "PASS" : "FAIL",
           auto_fail, auto_fail == 1 ? "" : "s");
    return auto_fail == 0 ? 0 : 1;
}

/* ==========================================================================
 * 三、入口
 * ========================================================================== */
int main(int argc, char* argv[]) {
    int frames = DEFAULT_FRAMES;
    int selftest = 0;
    int autotest = 0;
    int settings = 0;
    const char* shot = NULL;
    const char* texture = NULL;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--selftest") == 0) {
            selftest = 1;
        } else if (strcmp(argv[i], "--autotest") == 0) {
            autotest = 1;
        } else if (strcmp(argv[i], "--settings") == 0) {
            settings = 1;
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            frames = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc) {
            shot = argv[++i];
        } else if (strcmp(argv[i], "--texture") == 0 && i + 1 < argc) {
            texture = argv[++i];
        }
    }

    if (selftest) {
        return run_selftest();
    }
    if (autotest) {
        return run_autotest();
    }
    return run_demo(frames, shot, texture, settings);
}
