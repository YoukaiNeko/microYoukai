#include <SDL.h>
#include <SDL_image.h>
#include <SDL_mixer.h>
#include <SDL_ttf.h>
#include <stdio.h>
#include <myk.h>

#define MYK_WINDOW_TITLE "microYoukai!"
#define MYK_WINDOW_WIDTH 1024
#define MYK_WINDOW_HEIGHT 768


static SDL_Window* myk_window = NULL;
static SDL_Renderer* myk_renderer = NULL;

static int myk_gfx_init() {
    /////////////////////////////////////////////////////////////
    //             INIT MK_WINDOW AND MK_RENDERER              //
    /////////////////////////////////////////////////////////////
    if (SDL_Init(SDL_INIT_VIDEO) != 0) goto ERRCLEAN;
    myk_window = SDL_CreateWindow(MYK_WINDOW_TITLE,
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        MYK_WINDOW_WIDTH,
        MYK_WINDOW_HEIGHT,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (myk_window == NULL) goto ERRCLEAN;
    myk_renderer = SDL_CreateRenderer(myk_window,
        -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    // If the hardware render disabled, switch to soft render automatically
    if (myk_renderer == NULL) {
        myk_renderer = SDL_CreateRenderer(myk_window,
            -1,
            SDL_RENDERER_ACCELERATED |
            SDL_RENDERER_PRESENTVSYNC|
            SDL_RENDERER_SOFTWARE);
        if (myk_renderer == NULL) goto ERRCLEAN;
    }
    if (SDL_RenderSetLogicalSize(myk_renderer, 1024, 768) != 0) goto ERRCLEAN;
    return 0;

    ERRCLEAN:
        printf("an error in myk_gfx_init(): %s\n", SDL_GetError());
        SDL_DestroyRenderer(myk_renderer);
        SDL_DestroyWindow(myk_window);
        return -1;
}

static int myk_main_window_loop() {
    int running = 1;
    SDL_Event event;
    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = 0;
        }
        SDL_SetRenderDrawColor(myk_renderer, 128, 128, 128, 255);
        SDL_RenderClear(myk_renderer);
        SDL_RenderPresent(myk_renderer);
    }
    SDL_DestroyRenderer(myk_renderer);
    SDL_DestroyWindow(myk_window);
    return 0;
}

int myk_start() {
    if (myk_gfx_init()) return -1;
    return myk_main_window_loop();
}

void myk_quit() {
    FREE_GLOBAL_MYKGAMEOBJ_LINKEDLIST();
    SDL_Quit();
}