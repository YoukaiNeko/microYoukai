/* ===========================================================================
 * test/demo/demo_selftest.cpp - SDL/图像/字体/音频/OpenGL 加载自检
 * =========================================================================== */
#include "demo.h"
#include "demo_internal.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>
#include <SDL2/SDL_opengl.h>
#include <SDL2/SDL_ttf.h>

#include <iconv.h>
#include <libintl.h>

#include <cstdio>
#include <cstring>

namespace {

int gFail = 0;
int gWarn = 0;

void pass(const char* item, const char* detail) {
    std::printf("[ OK ] %-24s %s\n", item, detail != nullptr ? detail : "");
}

void fail(const char* item, const char* detail) {
    std::printf("[FAIL] %-24s %s\n", item, detail != nullptr ? detail : "");
    ++gFail;
}

void warn(const char* item, const char* detail) {
    std::printf("[WARN] %-24s %s\n", item, detail != nullptr ? detail : "");
    ++gWarn;
}

void printLibraryVersions() {
    SDL_version v;
    SDL_GetVersion(&v);
    std::printf("       SDL2             %d.%d.%d\n", v.major, v.minor,
                v.patch);
    const SDL_version* iv = IMG_Linked_Version();
    if (iv != nullptr) {
        std::printf("       SDL2_image       %d.%d.%d\n", iv->major,
                    iv->minor, iv->patch);
    }
    const SDL_version* tv = TTF_Linked_Version();
    if (tv != nullptr) {
        std::printf("       SDL2_ttf         %d.%d.%d\n", tv->major,
                    tv->minor, tv->patch);
    }
    const SDL_version* mv = Mix_Linked_Version();
    if (mv != nullptr) {
        std::printf("       SDL2_mixer       %d.%d.%d\n", mv->major,
                    mv->minor, mv->patch);
    }
    std::printf("       platform         %s\n", SDL_GetPlatform());
    std::printf("       cpu / ram        %d core / %d MB\n",
                SDL_GetCPUCount(), SDL_GetSystemRAM());
}

void testImage() {
    static unsigned char buffer[64 * 1024];
    SDL_Surface* source =
        SDL_CreateRGBSurface(0, 32, 32, 32, 0, 0, 0, 0);
    if (source == nullptr) {
        fail("SDL2_image", SDL_GetError());
        return;
    }
    SDL_FillRect(source, nullptr,
                 SDL_MapRGB(source->format, 0x18, 0x80, 0xC0));

    SDL_RWops* rw = SDL_RWFromMem(buffer, static_cast<int>(sizeof(buffer)));
    if (rw == nullptr || SDL_SaveBMP_RW(source, rw, 0) != 0) {
        fail("SDL2_image", SDL_GetError());
        SDL_FreeSurface(source);
        return;
    }
    const long length = static_cast<long>(rw->seek(rw, 0, RW_SEEK_CUR));
    SDL_RWclose(rw);

    SDL_Surface* back =
        IMG_Load_RW(SDL_RWFromMem(buffer, static_cast<int>(length)), 1);
    if (back == nullptr) {
        fail("SDL2_image", SDL_GetError());
        SDL_FreeSurface(source);
        return;
    }
    char detail[128];
    std::snprintf(detail, sizeof(detail), "bmp roundtrip %dx%d, %ld bytes",
                  back->w, back->h, length);
    pass("SDL2_image", detail);
    SDL_FreeSurface(back);
    SDL_FreeSurface(source);
}

void testTtf() {
    if (TTF_Init() != 0) {
        fail("SDL2_ttf", TTF_GetError());
        return;
    }
    const char* path = demoFindFontPath();
    TTF_Font* font = path != nullptr ? TTF_OpenFont(path, 24) : nullptr;
    if (font == nullptr) {
        warn("SDL2_ttf", "TTF_Init ok, but no system font found");
        return;
    }
    SDL_Color white = {255, 255, 255, 255};
    SDL_Surface* text = TTF_RenderUTF8_Blended(font, "microYoukai", white);
    if (text == nullptr) {
        fail("SDL2_ttf", TTF_GetError());
        TTF_CloseFont(font);
        return;
    }
    char detail[256];
    std::snprintf(detail, sizeof(detail),
                  "rendered \"microYoukai\" %dx%d (ttf %d.%d.%d)", text->w,
                  text->h, TTF_Linked_Version()->major,
                  TTF_Linked_Version()->minor,
                  TTF_Linked_Version()->patch);
    pass("SDL2_ttf", detail);
    SDL_FreeSurface(text);
    TTF_CloseFont(font);
}

void testMixer() {
    const int flags = MIX_INIT_OGG | MIX_INIT_MP3 | MIX_INIT_FLAC |
                      MIX_INIT_MOD;
    const int got = Mix_Init(flags);
    if (got == 0) {
        fail("SDL2_mixer", Mix_GetError());
        return;
    }
    char detail[256];
    int n = std::snprintf(detail, sizeof(detail), "decoders:");
    if ((got & MIX_INIT_OGG) != 0 && n > 0) {
        n += std::snprintf(detail + n, sizeof(detail) - static_cast<std::size_t>(n),
                           " ogg");
    }
    if ((got & MIX_INIT_MP3) != 0 && n > 0) {
        n += std::snprintf(detail + n, sizeof(detail) - static_cast<std::size_t>(n),
                           " mp3");
    }
    if ((got & MIX_INIT_FLAC) != 0 && n > 0) {
        n += std::snprintf(detail + n, sizeof(detail) - static_cast<std::size_t>(n),
                           " flac");
    }
    if ((got & MIX_INIT_MOD) != 0 && n > 0) {
        std::snprintf(detail + n, sizeof(detail) - static_cast<std::size_t>(n),
                      " mod");
    }
    pass("SDL2_mixer", detail);

    if (Mix_OpenAudio(44100, AUDIO_S16SYS, 2, 2048) != 0) {
        warn("SDL2_mixer", Mix_GetError());
        return;
    }
    int frequency = 0;
    int channels = 0;
    Uint16 format = 0;
    Mix_QuerySpec(&frequency, &format, &channels);
    std::snprintf(detail, sizeof(detail),
                  "audio device %d Hz, %d channels, %d allocated", frequency,
                  channels, Mix_AllocateChannels(-1));
    pass("mixer audio", detail);
}

void testI18n() {
    const char* message = gettext("microYoukai");
    if (message == nullptr) {
        fail("gettext", "gettext() returned NULL");
        return;
    }
    iconv_t cd = iconv_open("UTF-8", "UTF-8");
    if (cd == reinterpret_cast<iconv_t>(-1)) {
        fail("iconv", "iconv_open() failed");
        return;
    }
    iconv_close(cd);
    pass("gettext / iconv", "libintl + libiconv loaded and callable");
}

} /* namespace */

int run_selftest() {
    typedef const GLubyte*(APIENTRY* GetStringFn)(GLenum);
    typedef void(APIENTRY* ClearColorFn)(GLclampf, GLclampf, GLclampf,
                                         GLclampf);
    typedef void(APIENTRY* ClearFn)(GLbitfield);

    std::printf("=== microYoukai smoke test (%s) ===\n", MY_VERSION_STRING);
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fail("SDL_Init(VIDEO)", SDL_GetError());
        return 1;
    }
    pass("SDL_Init(VIDEO)", "");

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        warn("SDL_Init(AUDIO)", SDL_GetError());
    } else {
        pass("SDL_Init(AUDIO)", "");
    }

    printLibraryVersions();

    SDL_Window* window = SDL_CreateWindow(
        "microYoukai smoke test", SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED, DEMO_WINDOW_W, DEMO_WINDOW_H,
        SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
    SDL_GLContext gl =
        window != nullptr ? SDL_GL_CreateContext(window) : nullptr;
    GetStringFn getString = nullptr;
    ClearColorFn clearColor = nullptr;
    ClearFn clear = nullptr;
    if (gl != nullptr) {
        getString = reinterpret_cast<GetStringFn>(
            SDL_GL_GetProcAddress("glGetString"));
        clearColor = reinterpret_cast<ClearColorFn>(
            SDL_GL_GetProcAddress("glClearColor"));
        clear = reinterpret_cast<ClearFn>(
            SDL_GL_GetProcAddress("glClear"));
        if (getString != nullptr) {
            char detail[256];
            std::snprintf(detail, sizeof(detail), "%s | %s",
                          getString(GL_VERSION), getString(GL_RENDERER));
            pass("OpenGL", detail);
        } else {
            warn("OpenGL", "glGetString is unavailable");
        }
    } else {
        warn("OpenGL", SDL_GetError());
    }

    testImage();
    testTtf();
    testMixer();
    testI18n();

    if (gl != nullptr) {
        for (int i = 0; i < 3; ++i) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
            }
            if (clearColor != nullptr && clear != nullptr) {
                clearColor(0.10f, 0.20f, 0.35f, 1.0f);
                clear(GL_COLOR_BUFFER_BIT);
            }
            SDL_GL_SwapWindow(window);
            SDL_Delay(16);
        }
        pass("event loop", "window opened and closed normally");
    }

    if (gl != nullptr) {
        SDL_GL_DeleteContext(gl);
    }
    if (window != nullptr) {
        SDL_DestroyWindow(window);
    }

    Mix_CloseAudio();
    Mix_Quit();
    TTF_Quit();
    IMG_Quit();
    SDL_Quit();

    std::printf("=== result: %s (%d fail, %d warn) ===\n",
                gFail == 0 ? "PASS" : "FAIL", gFail, gWarn);
    return gFail == 0 ? 0 : 1;
}
