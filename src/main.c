/* ===========================================================================
 * src/main.c —— 入口
 *
 * 默认：用 my_window 打开一个窗口，画"米制"网格 + 两个演示对象，
 *       顺便验证 米 -> 像素、父子变换、事件回调。
 * --selftest：库加载冒烟测试（SDL2 / image / ttf / mixer / OpenGL / gettext）。
 *
 * 用法：
 *   microYoukai.exe                 窗口跑 120 帧后自动退出
 *   microYoukai.exe --frames 0      一直开着，ESC / 关窗口退出
 *   microYoukai.exe --frames 600    指定帧数
 *   microYoukai.exe --selftest      库自检
 *
 * 注意：Release 版用 -mwindows 链接，没有控制台；要看输出请用 Debug 版。
 * =========================================================================== */
#include "my_window.h"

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
#define DEFAULT_FRAMES 120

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
 * 二、窗口演示（默认）
 * ========================================================================== */
static void on_close(my_window* self) {
    (void)self;
    printf("[event] close requested\n");
}

static void on_resize(my_window* self, int pixel_width, int pixel_height) {
    printf("[event] resize %dx%d px -> %.3f x %.3f m (ppm %.2f)\n",
           pixel_width, pixel_height,
           self->base.width, my_window_view_height(self), my_window_ppm(self));
}

static void on_key(my_window* self, int keycode, int pressed) {
    (void)self;
    if (pressed) {
        printf("[event] key down sym=%d (%s)\n", keycode,
               SDL_GetKeyName((SDL_Keycode)keycode));
    }
}

static void on_mouse(my_window* self, double world_x, double world_y,
                     int button, int pressed) {
    (void)self;
    printf("[event] mouse %s button=%d world=(%.3f, %.3f) m\n",
           pressed ? "down" : "up", button, world_x, world_y);
}

/* 画一个带锚点的方块（用世界矩阵，验证父子变换） */
static void draw_box(my_game_obj* self, float r, float g, float b) {
    my_mat2x3 m;
    double hw;
    double hh;
    double local[4][2];
    double world[4][2];
    int i;

    if (self->visible == 0) {
        return;
    }

    hw = self->width * 0.5;
    hh = self->height * 0.5;

    local[0][0] = -hw; local[0][1] = -hh;
    local[1][0] =  hw; local[1][1] = -hh;
    local[2][0] =  hw; local[2][1] =  hh;
    local[3][0] = -hw; local[3][1] =  hh;

    my_game_obj_world_matrix(self, &m);
    for (i = 0; i < 4; i++) {
        world[i][0] = m.a * local[i][0] + m.c * local[i][1] + m.e;
        world[i][1] = m.b * local[i][0] + m.d * local[i][1] + m.f;
    }

    glColor4f(r, g, b, (float)self->alpha);
    glBegin(GL_QUADS);
    for (i = 0; i < 4; i++) {
        glVertex2d(world[i][0], world[i][1]);
    }
    glEnd();

    glColor4f(1.0f, 1.0f, 1.0f, (float)self->alpha);
    glBegin(GL_LINE_LOOP);
    for (i = 0; i < 4; i++) {
        glVertex2d(world[i][0], world[i][1]);
    }
    glEnd();
}

/* 米制网格 + 坐标轴：直观看出"1 单位 = 1 米" */
static void draw_grid(my_window* self) {
    double vw = self->view_width;
    double vh = my_window_view_height(self);
    double gx;
    double gy;

    glColor3f(0.18f, 0.20f, 0.24f);
    glBegin(GL_LINES);
    for (gx = 0.0; gx <= vw; gx += 1.0) {
        glVertex2d(gx, 0.0);
        glVertex2d(gx, vh);
    }
    for (gy = 0.0; gy <= vh; gy += 1.0) {
        glVertex2d(0.0, gy);
        glVertex2d(vw, gy);
    }
    glEnd();

    glBegin(GL_LINES);
    glColor3f(0.80f, 0.25f, 0.25f);   /* x 轴：红 */
    glVertex2d(0.0, 0.0);
    glVertex2d(vw, 0.0);
    glColor3f(0.25f, 0.75f, 0.35f);   /* y 轴：绿 */
    glVertex2d(0.0, 0.0);
    glVertex2d(0.0, vh);
    glEnd();
}

static int run_demo(int frames) {
    my_window* self;
    my_game_obj* parent;
    my_game_obj* child;
    int frame = 0;

    self = my_window_new("microYoukai - my_window demo", WIN_PIXEL_W, WIN_PIXEL_H);
    if (self == NULL) {
        printf("[demo] my_window_new failed: %s\n", SDL_GetError());
        return 1;
    }

    self->on_close = on_close;
    self->on_resize = on_resize;
    self->on_key = on_key;
    self->on_mouse = on_mouse;

    parent = my_game_obj_new("parent", 2.0, 2.0);
    child = my_game_obj_new("child", 1.0, 1.0);
    if (parent == NULL || child == NULL) {
        printf("[demo] out of memory\n");
        my_window_destroy(self);
        return 1;
    }

    /* 父：2x2 米，位置 (2,3)，旋转 30°，缩放 2 倍；子：挂在其局部 (1.5,0) */
    my_game_obj_set_position(parent, 2.0, 3.0);
    my_game_obj_set_rotation(parent, 30.0);
    my_game_obj_set_scale(parent, 2.0, 2.0);
    my_game_obj_set_alpha(parent, 0.85);
    my_game_obj_set_position(child, 1.5, 0.0);

    my_game_obj_add_child((my_game_obj*)&self, parent);
    my_game_obj_add_child(parent, child);

    printf("=== my_window demo ===\n");
    printf("  window : %d x %d px\n", self->pixel_width, self->pixel_height);
    printf("  view   : %.2f x %.2f m (ppm %.2f)\n",
           self->base.width, self->base.height, my_window_ppm(self));
    printf("  parent : world (%.2f, %.2f) m, rot %.1f deg\n",
           my_game_obj_world_x(parent), my_game_obj_world_y(parent),
           my_game_obj_world_rotation(parent));
    printf("  child  : world (%.2f, %.2f) m, inherits parent transform\n",
           my_game_obj_world_x(child), my_game_obj_world_y(child));
    printf("  ESC / close to quit; --frames 0 runs forever\n");

    while (!my_window_should_close(self)) {
        my_window_pump(self);
        if (frames != 0 && frame >= frames) {
            break;
        }
        frame++;

        if (my_window_make_current(self) != MY_OK) {
            printf("[demo] make_current failed\n");
            break;
        }

        glViewport(0, 0, self->pixel_width, self->pixel_height);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glOrtho(0.0, self->view_width, 0.0, my_window_view_height(self), -1.0, 1.0);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();

        glClearColor(0.07f, 0.08f, 0.10f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        draw_grid(self);
        draw_box(parent, 0.30f, 0.55f, 0.95f);
        draw_box(child, 0.95f, 0.65f, 0.25f);

        my_window_present(self);
        SDL_Delay(16);
    }

    printf("[demo] frames=%d, shutting down\n", frame);
    my_window_destroy(self);
    return 0;
}

/* ==========================================================================
 * 三、入口
 * ========================================================================== */
int main(int argc, char* argv[]) {
    int frames = DEFAULT_FRAMES;
    int selftest = 0;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--selftest") == 0) {
            selftest = 1;
        } else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            frames = atoi(argv[++i]);
        }
    }

    return selftest ? run_selftest() : run_demo(frames);
}
