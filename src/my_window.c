/* ===========================================================================
 * src/my_window.c —— 视口实现：SDL 窗口 + OpenGL 上下文 + 事件泵
 *
 * 职责边界：
 *   - 负责创建/持有 SDL_Window 与 SDL_GLContext，负责交换缓冲；
 *   - 负责把 SDL 事件翻译成引擎回调（业务侧看不到 SDL_Event）；
 *   - 负责"米 <-> 像素"换算（固定视口宽度，窗口变了就改 ppm）；
 *   - **不**负责渲染场景：渲染器将来只拿 ppm 和世界矩阵。
 * =========================================================================== */
#include "my_window.h"

#include <stdlib.h>
#include <string.h>

/* 单窗口约束 */
static my_window* g_current = NULL;

/* --------------------------------------------------------------------------
 * 工具
 * -------------------------------------------------------------------------- */
static char* my_strdup(const char* s) {
    size_t len;
    char* copy;

    if (s == NULL) {
        return NULL;
    }
    len = strlen(s) + 1u;
    copy = (char*)malloc(len);
    if (copy != NULL) {
        memcpy(copy, s, len);
    }
    return copy;
}

int my_window_valid(const my_window* self) {
    return self != NULL && self->magic == MY_WINDOW_MAGIC;
}

/* --------------------------------------------------------------------------
 * 视口尺寸刷新：像素变了 -> 米制视口高度按宽高比重算 -> 标脏
 * 注意：这里只改"窗口自己"的 width/height（视口米数），场景对象不受影响。
 * -------------------------------------------------------------------------- */
static void refresh_view(my_window* self, int pixel_width, int pixel_height) {
    if (pixel_width <= 0 || pixel_height <= 0) {
        return;
    }

    self->pixel_width = pixel_width;
    self->pixel_height = pixel_height;

    self->base.width = self->view_width;
    self->base.height = my_window_view_height(self);
    my_game_obj_mark_dirty(&self->base);

    if (self->on_resize != NULL) {
        self->on_resize(self, pixel_width, pixel_height);
    }
}

/* --------------------------------------------------------------------------
 * R6：引用归零时释放整块对象（GL -> 窗口 -> 名字 -> 对象本体）
 * -------------------------------------------------------------------------- */
static void window_release(my_object* self) {
    my_game_obj* game;
    my_window* window;

    game = MY_CONTAINER_OF(self, my_game_obj, base);
    window = MY_CONTAINER_OF(game, my_window, base);

    if (window->gl != NULL) {
        SDL_GL_DeleteContext(window->gl);
        window->gl = NULL;
    }
    if (window->window != NULL) {
        SDL_DestroyWindow(window->window);
        window->window = NULL;
    }
    free(window->title);
    window->title = NULL;

    if (g_current == window) {
        g_current = NULL;
    }
    SDL_QuitSubSystem(SDL_INIT_VIDEO);

    my_object_free(self);
}

static const my_object_ops g_window_ops = {
    "my_window",
    NULL,               /* init */
    NULL,               /* flush */
    NULL,               /* render */
    window_release,
};

/* --------------------------------------------------------------------------
 * 构造
 * -------------------------------------------------------------------------- */
my_window* my_window_new(const char* title, int pixel_width, int pixel_height) {
    my_window* self;
    double view_height;

    if (g_current != NULL) {
        SDL_SetError("my_window: only one window is supported");
        return NULL;
    }
    if (pixel_width <= 0 || pixel_height <= 0) {
        SDL_SetError("my_window: invalid pixel size");
        return NULL;
    }
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        return NULL;
    }

    self = (my_window*)calloc(1, sizeof(*self));
    if (self == NULL) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return NULL;
    }

    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);

    self->window = SDL_CreateWindow(title,
                                    SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                    pixel_width, pixel_height,
                                    SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (self->window == NULL) {
        free(self);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return NULL;
    }

    self->gl = SDL_GL_CreateContext(self->window);
    if (self->gl == NULL) {
        SDL_DestroyWindow(self->window);
        free(self);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return NULL;
    }
    SDL_GL_SetSwapInterval(1);      /* 失败也无所谓（部分驱动/XP 不支持） */

    self->pixel_width = pixel_width;
    self->pixel_height = pixel_height;
    self->view_width = MY_WINDOW_DEFAULT_VIEW_WIDTH;
    view_height = self->view_width * (double)pixel_height / (double)pixel_width;

    if (my_game_obj_init(&self->base, &g_window_ops, title,
                         self->view_width, view_height) != MY_OK) {
        SDL_GL_DeleteContext(self->gl);
        SDL_DestroyWindow(self->window);
        free(self);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return NULL;
    }

    self->title = my_strdup(title);
    self->magic = MY_WINDOW_MAGIC;

    g_current = self;
    return self;
}

void my_window_destroy(my_window* self) {
    if (!my_window_valid(self)) {
        return;
    }
    /* R8：窗口是场景树根，销毁它会连同子树一起走 */
    my_object_destroy(&self->base.base);
}

/* --------------------------------------------------------------------------
 * 帧循环
 * -------------------------------------------------------------------------- */
void my_window_request_close(my_window* self) {
    if (!my_window_valid(self) || self->close_requested) {
        return;
    }
    self->close_requested = 1;
    if (self->on_close != NULL) {
        self->on_close(self);
    }
}

int my_window_should_close(my_window* self) {
    return my_window_valid(self) ? self->close_requested : 1;
}

int my_window_pump(my_window* self) {
    SDL_Event e;
    int count = 0;

    if (!my_window_valid(self)) {
        return 0;
    }

    while (SDL_PollEvent(&e)) {
        count++;

        switch (e.type) {
        case SDL_QUIT:
            my_window_request_close(self);
            break;

        case SDL_WINDOWEVENT:
            if (e.window.event == SDL_WINDOWEVENT_RESIZED ||
                e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                refresh_view(self, e.window.data1, e.window.data2);
            }
            break;

        case SDL_KEYDOWN:
            if (e.key.keysym.sym == SDLK_ESCAPE) {
                my_window_request_close(self);
            }
            if (self->on_key != NULL) {
                self->on_key(self, (int)e.key.keysym.sym, 1);
            }
            break;

        case SDL_KEYUP:
            if (self->on_key != NULL) {
                self->on_key(self, (int)e.key.keysym.sym, 0);
            }
            break;

        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP: {
            double world_x = 0.0;
            double world_y = 0.0;

            my_window_pixel_to_world(self, e.button.x, e.button.y, &world_x, &world_y);
            if (self->on_mouse != NULL) {
                self->on_mouse(self, world_x, world_y, e.button.button,
                               e.type == SDL_MOUSEBUTTONDOWN);
            }
            break;
        }

        default:
            break;
        }
    }
    return count;
}

int my_window_make_current(my_window* self) {
    if (!my_window_valid(self) || self->gl == NULL) {
        return MY_EINVAL;
    }
    return SDL_GL_MakeCurrent(self->window, self->gl) == 0 ? MY_OK : MY_EINVAL;
}

void my_window_present(my_window* self) {
    if (my_window_valid(self) && self->window != NULL) {
        SDL_GL_SwapWindow(self->window);
    }
}

int my_window_set_fullscreen(my_window* self, int on) {
    int w = 0;
    int h = 0;

    if (!my_window_valid(self) || self->window == NULL) {
        return MY_EINVAL;
    }
    if (SDL_SetWindowFullscreen(self->window, on ? SDL_WINDOW_FULLSCREEN : 0) != 0) {
        return MY_EINVAL;
    }
    self->fullscreen = on != 0;

    SDL_GetWindowSize(self->window, &w, &h);
    refresh_view(self, w, h);
    return MY_OK;
}

/* --------------------------------------------------------------------------
 * 视口与坐标换算
 * -------------------------------------------------------------------------- */
void my_window_set_view_width(my_window* self, double metres) {
    if (!my_window_valid(self) || metres <= 0.0) {
        return;
    }
    self->view_width = metres;
    refresh_view(self, self->pixel_width, self->pixel_height);
}

double my_window_ppm(my_window* self) {
    if (!my_window_valid(self) || self->view_width <= 0.0) {
        return 1.0;
    }
    return (double)self->pixel_width / self->view_width;
}

double my_window_view_height(my_window* self) {
    if (!my_window_valid(self) || self->pixel_width <= 0) {
        return 0.0;
    }
    return self->view_width * (double)self->pixel_height / (double)self->pixel_width;
}

void my_window_pixel_to_world(my_window* self, int px, int py,
                              double* world_x, double* world_y) {
    double ppm = my_window_ppm(self);

    if (world_x != NULL) {
        *world_x = (double)px / ppm;
    }
    if (world_y != NULL) {
        /* 像素 y 向下、世界 y 向上，原点在左下角 */
        *world_y = (double)(self->pixel_height - py) / ppm;
    }
}

void my_window_world_to_pixel(my_window* self, double world_x, double world_y,
                              int* px, int* py) {
    double ppm = my_window_ppm(self);

    if (px != NULL) {
        *px = (int)(world_x * ppm);
    }
    if (py != NULL) {
        *py = self->pixel_height - (int)(world_y * ppm);
    }
}

SDL_Window* my_window_sdl(my_window* self) {
    return my_window_valid(self) ? self->window : NULL;
}
