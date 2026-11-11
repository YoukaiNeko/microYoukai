/* ===========================================================================
 * test/demo/demo_selftest.c - SDL、图像、字体、音频与 OpenGL 加载自检
 * =========================================================================== */
#include "demo.h"
#include "demo_internal.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL_mixer.h>

#include <iconv.h>
#include <libintl.h>

#include <stdio.h>
#include <string.h>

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

    path = demo_find_font_path();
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

int run_selftest(void) {
    typedef const GLubyte* (APIENTRY *get_string_fn)(GLenum);
    typedef void (APIENTRY *clear_color_fn)(GLclampf, GLclampf, GLclampf,
                                            GLclampf);
    typedef void (APIENTRY *clear_fn)(GLbitfield);
    SDL_Window* window = NULL;
    SDL_GLContext gl = NULL;
    get_string_fn get_string = NULL;
    clear_color_fn clear_color = NULL;
    clear_fn clear = NULL;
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
                              DEMO_WINDOW_W, DEMO_WINDOW_H,
                              SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
    if (window != NULL) {
        gl = SDL_GL_CreateContext(window);
    }
    if (gl != NULL) {
        char detail[256];

        get_string = (get_string_fn)SDL_GL_GetProcAddress("glGetString");
        clear_color = (clear_color_fn)SDL_GL_GetProcAddress("glClearColor");
        clear = (clear_fn)SDL_GL_GetProcAddress("glClear");
        if (get_string != NULL) {
            snprintf(detail, sizeof(detail), "%s | %s",
                     get_string(GL_VERSION), get_string(GL_RENDERER));
            check("OpenGL", detail);
        } else {
            warn("OpenGL", "glGetString is unavailable");
        }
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
            if (clear_color != NULL && clear != NULL) {
                clear_color(0.10f, 0.20f, 0.35f, 1.0f);
                clear(GL_COLOR_BUFFER_BIT);
            }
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
