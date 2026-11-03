/* ===========================================================================
 * src/main.c —— 入口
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
 *   microYoukai.exe --autotest      自动交互测试（不点鼠标）
 *   microYoukai.exe --selftest      库自检
 *
 * 要求 OpenGL 2.0+（有 GLSL）。只有 1.1 软件实现时会打印
 * "OpenGL 2.0+ is required ... Install or update the graphics driver."
 *
 * 注意：Release 版用 -mwindows 链接，没有控制台；要看输出请用 Debug 版。
 * =========================================================================== */
#include "my_window.h"
#include "my_renderer.h"
#include "my_texture.h"
#include "my_button.h"
#include "my_slider.h"
#include "my_input.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL_mixer.h>

#include <iconv.h>
#include <libintl.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIN_PIXEL_W 800
#define WIN_PIXEL_H 600
#define DEFAULT_FRAMES 0        /* 0 = 一直运行，直到 ESC / 关窗口 */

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

    my_game_obj* player;
    my_button* buttons[3];
    my_slider* slider;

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

/* 米制网格 + 坐标轴 */
static void draw_grid(my_renderer* renderer, my_window* self) {
    double vw = self->view_width;
    double vh = my_window_view_height(self);
    double lines[256];
    double axes[4];
    int count = 0;
    int max_count = (int)(sizeof(lines) / sizeof(lines[0]));
    double x;
    double y;

    for (x = 0.0; x <= vw && count + 4 <= max_count; x += 1.0) {
        lines[count++] = x;
        lines[count++] = 0.0;
        lines[count++] = x;
        lines[count++] = vh;
    }
    for (y = 0.0; y <= vh && count + 4 <= max_count; y += 1.0) {
        lines[count++] = 0.0;
        lines[count++] = y;
        lines[count++] = vw;
        lines[count++] = y;
    }
    /* count 是 double 的个数，顶点数 = count / 2 */
    my_renderer_draw_lines(renderer, lines, count / 2, 0.18, 0.20, 0.24, 1.0);

    /* 坐标轴略微内缩，避免正好压在视口边界上被裁掉 */
    axes[0] = 0.015; axes[1] = 0.015;
    axes[2] = vw;    axes[3] = 0.015;
    my_renderer_draw_lines(renderer, axes, 2, 0.80, 0.25, 0.25, 1.0);

    axes[0] = 0.015; axes[1] = 0.015;
    axes[2] = 0.015; axes[3] = vh;
    my_renderer_draw_lines(renderer, axes, 2, 0.25, 0.75, 0.35, 1.0);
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

static void demo_free(demo_scene* scene) {
    if (scene == NULL) {
        return;
    }
    if (scene->input_node != NULL) {
        my_input_detach(scene->input_node);
        scene->input_node = NULL;
    }
    my_input_free(scene->input);
    my_renderer_free(scene->renderer);
    free(scene);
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
    scene->window = window;
    scene->renderer = my_renderer_new(window);
    if (scene->renderer == NULL) {
        free(scene);
        return NULL;
    }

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
    my_input_bind_mouse(scene->input, "select", 1);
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
    if (my_game_obj_add_child((my_game_obj*)window, scene->player) != MY_OK) {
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
        my_game_obj_set_position(&scene->buttons[i]->base, 2.5 + 2.0 * (double)i, 8.0);
        if (my_game_obj_add_child((my_game_obj*)window,
                                  &scene->buttons[i]->base) != MY_OK) {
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
    if (my_game_obj_add_child((my_game_obj*)window, &scene->slider->base) != MY_OK) {
        my_object_destroy(&scene->slider->base.base);
        demo_free(scene);
        return NULL;
    }
    my_slider_set_value(scene->slider, 0.5);

    return scene;
}

static void demo_update(demo_scene* scene, double dt) {
    double ax;
    double ay;
    double px;
    double py;
    double vw;
    double vh;
    double scale;
    double half;

    if (scene == NULL || scene->player == NULL) {
        return;
    }

    scale = 0.5 + 1.5 * my_slider_value(scene->slider);
    my_game_obj_set_scale(scene->player, scale, scale);

    if (my_input_pressed(scene->input, "reset")) {
        my_game_obj_set_position(scene->player, 10.0, 2.0);
        my_game_obj_set_color(scene->player, 1.0, 1.0, 1.0, 1.0);
        my_game_obj_set_alpha(scene->player, 1.0);
        my_slider_set_value(scene->slider, 0.5);
        printf("[demo] reset by R\n");
    }

    ax = my_input_axis(scene->input, "move_x");
    ay = my_input_axis(scene->input, "move_y");
    if (ax == 0.0 && ay == 0.0) {
        return;
    }

    px = my_game_obj_world_x(scene->player) + ax * 4.0 * dt;
    py = my_game_obj_world_y(scene->player) + ay * 4.0 * dt;
    vw = scene->window->view_width;
    vh = my_window_view_height(scene->window);
    half = 0.6 * scale;

    if (px < half) px = half;
    if (px > vw - half) px = vw - half;
    if (py < half) py = half;
    if (py > vh - half) py = vh - half;

    my_game_obj_set_position(scene->player, px, py);
}

static void demo_draw(demo_scene* scene) {
    my_renderer* renderer = scene->renderer;

    if (my_renderer_begin(renderer, 1) != MY_OK) {
        return;
    }
    draw_grid(renderer, scene->window);
    my_renderer_draw_children(renderer, (my_game_obj*)scene->window);
    my_renderer_end(renderer);
}

static void show_fatal(const char* title, const char* detail) {
    char message[512];

    printf("[demo] %s: %s\n", title, detail);
    snprintf(message, sizeof(message), "%s\n\n%s", title, detail);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "microYoukai", message, NULL);
}

static int run_demo(int frames, const char* shot_path, const char* texture_path) {
    my_window* self;
    demo_scene* scene;
    Uint32 last;
    int frame = 0;

    self = my_window_new("microYoukai - WASD move | click buttons | drag slider | R reset | ESC quit",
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

    printf("=== microYoukai interactive demo ===\n");
    printf("  GL     : %s\n", my_renderer_gl_version(scene->renderer));
    printf("  device : %s\n", my_renderer_gl_renderer(scene->renderer));
    printf("  view   : %.2f x %.2f m (ppm %.2f)\n",
           self->base.width, self->base.height, my_window_ppm(self));
    printf("--- controls ---\n");
    printf("  W A S D / arrow keys : move the checker square\n");
    printf("  click the 3 color buttons : retint the square (console logs)\n");
    printf("  drag the bottom slider    : resize the square\n");
    printf("  R : reset        ESC : quit\n");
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

static void auto_check(int cond, const char* name) {
    printf("[%s] %s\n", cond ? " OK " : "FAIL", name);
    if (!cond) {
        auto_fail++;
    }
}

static int push_mouse(my_window* self, Uint32 type, double wx, double wy, int button) {
    SDL_Event e;
    int px = 0;
    int py = 0;
    Uint32 window_id = SDL_GetWindowID(self->window);

    my_window_world_to_pixel(self, wx, wy, &px, &py);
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

static int run_autotest(void) {
    my_window* self;
    demo_scene* scene;
    my_dispatcher* dispatcher;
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
    printf("=== autotest ===\n");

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
    auto_check(my_dispatcher_focus(dispatcher) == &scene->buttons[0]->base,
               "focus moved to button 0");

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
    auto_check(my_dispatcher_pressed(dispatcher) == NULL, "capture released on mouse up");

    /* 6. 点击玩家拿到焦点 */
    px = my_game_obj_world_x(scene->player);
    py = my_game_obj_world_y(scene->player);
    ok &= push_mouse(self, SDL_MOUSEMOTION, px, py, 0) == 0;
    my_window_pump(self);
    ok &= push_mouse(self, SDL_MOUSEBUTTONDOWN, px, py, 1) == 0;
    my_window_pump(self);
    auto_check(my_dispatcher_focus(dispatcher) == scene->player,
               "clicking player moves focus");
    auto_check(scene->player_clicks == 1, "player instance listener fired");
    ok &= push_mouse(self, SDL_MOUSEBUTTONUP, px, py, 1) == 0;
    my_window_pump(self);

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
    const char* shot = NULL;
    const char* texture = NULL;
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
    return run_demo(frames, shot, texture);
}
