/* ===========================================================================
 * src/my_window.c —— 视口实现：SDL 窗口 + OpenGL 上下文 + 事件泵
 *
 * 职责边界：
 *   - 负责创建/持有 SDL_Window 与 SDL_GLContext，负责交换缓冲；
 *   - 负责把 SDL 事件翻译成引擎回调（业务侧看不到 SDL_Event）；
 *   - 负责"米 <-> 像素"换算（固定视口宽度，窗口变了就改 ppm）；
 *   - **不**负责渲染场景：渲染器将来只拿 ppm 和世界矩阵。
 * =========================================================================== */
#include "core/my_window.h"

#include <SDL2/SDL_opengl.h>

#include <stdio.h>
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
 * 手柄：槽位表 + instance id 查找
 * SDL 的 ADDED 事件给的是设备索引，REMOVED/按钮/轴给的是 instance id。
 * -------------------------------------------------------------------------- */
static int gamepad_slot_for_id(my_window* self, SDL_JoystickID id) {
    int i;

    if (self == NULL || !self->gamepads_ready) {
        return -1;
    }
    for (i = 0; i < MY_WINDOW_MAX_GAMEPADS; i++) {
        SDL_Joystick* joystick;

        if (self->gamepads[i] == NULL) {
            continue;
        }
        joystick = SDL_GameControllerGetJoystick(self->gamepads[i]);
        if (joystick != NULL && SDL_JoystickInstanceID(joystick) == id) {
            return i;
        }
    }
    return -1;
}

static void gamepad_close_slot(my_window* self, int slot) {
    if (self == NULL || slot < 0 || slot >= MY_WINDOW_MAX_GAMEPADS) {
        return;
    }
    if (self->gamepads[slot] != NULL) {
        SDL_GameControllerClose(self->gamepads[slot]);
        self->gamepads[slot] = NULL;
        if (self->gamepad_count > 0) {
            self->gamepad_count--;
        }
    }
}

static int gamepad_open(my_window* self, int device_index) {
    SDL_GameController* pad;
    SDL_Joystick* joystick;
    SDL_JoystickID id;
    int slot;

    if (self == NULL || !self->gamepads_ready) {
        return -1;
    }
    pad = SDL_GameControllerOpen(device_index);
    if (pad == NULL) {
        return -1;
    }
    joystick = SDL_GameControllerGetJoystick(pad);
    id = joystick != NULL ? SDL_JoystickInstanceID(joystick) : (SDL_JoystickID)-1;
    if (id >= 0) {
        slot = gamepad_slot_for_id(self, id);
        if (slot >= 0) {                /* 已经打开过，别重复占槽 */
            SDL_GameControllerClose(pad);
            return slot;
        }
    }

    for (slot = 0; slot < MY_WINDOW_MAX_GAMEPADS; slot++) {
        if (self->gamepads[slot] == NULL) {
            break;
        }
    }
    if (slot >= MY_WINDOW_MAX_GAMEPADS) {
        SDL_GameControllerClose(pad);
        return -1;
    }
    self->gamepads[slot] = pad;
    self->gamepad_count++;
    return slot;
}

/* 仅用于 Windows 的 Xbox 兼容手柄兜底映射。 */
#ifdef _WIN32
static int text_contains_ci(const char* text, const char* needle) {
    size_t len;

    if (text == NULL || needle == NULL) {
        return 0;
    }
    len = strlen(needle);
    if (len == 0u) {
        return 1;
    }
    for (; *text != '\0'; text++) {
        if (SDL_strncasecmp(text, needle, len) == 0) {
            return 1;
        }
    }
    return 0;
}
#endif

/* SDL 2.0.22 自带的映射表未必包含第三方 Xbox 兼容手柄。对没有映射、
 * 但名字明显是 Xbox 系列的设备，补一个标准 DirectInput 布局的映射。
 * 只映射演示和常用玩法需要的左摇杆、面键、肩键、D-pad、Start/Back。 */
static void gamepad_add_xbox_fallback_mapping(int device_index) {
#ifdef _WIN32
    SDL_JoystickGUID guid;
    char guid_text[33];
    char mapping[512];
    const char* name;

    name = SDL_JoystickNameForIndex(device_index);
    if (!text_contains_ci(name, "xbox") &&
        !text_contains_ci(name, "xinput") &&
        !text_contains_ci(name, "x-box") &&
        !text_contains_ci(name, "360")) {
        return;
    }

    guid = SDL_JoystickGetDeviceGUID(device_index);
    SDL_JoystickGetGUIDString(guid, guid_text, (int)sizeof(guid_text));
    (void)snprintf(mapping, sizeof(mapping),
                   "%s,Xbox Compatible,a:b0,b:b1,back:b6,start:b7,x:b2,y:b3,"
                   "leftshoulder:b4,rightshoulder:b5,leftstick:b8,"
                   "rightstick:b9,dpup:h0.1,dpdown:h0.4,dpleft:h0.8,"
                   "dpright:h0.2,leftx:a0,lefty:a1,platform:Windows,",
                   guid_text);
    if (SDL_GameControllerAddMapping(mapping) >= 0) {
        SDL_Log("microYoukai: added Xbox fallback mapping for '%s'", name);
    }
#else
    (void)device_index;
#endif
}

/* 先尝试 SDL 映射；没有映射的 Xbox 兼容手柄补一个兜底映射后再试。 */
static int window_gamepads_open_device(my_window* self, int device_index) {
    if (!SDL_IsGameController(device_index)) {
        gamepad_add_xbox_fallback_mapping(device_index);
    }
    if (!SDL_IsGameController(device_index)) {
        return -1;
    }
    return gamepad_open(self, device_index);
}

static void window_gamepads_load_mapping_file(void) {
    FILE* file = fopen("gamecontrollerdb.txt", "rb");

    if (file == NULL) {
        return;
    }
    fclose(file);
    (void)SDL_GameControllerAddMappingsFromFile("gamecontrollerdb.txt");
}

static void window_gamepads_init(my_window* self) {
    int i;
    int count;

#ifdef _WIN32
    /* SDL 2.0.22 默认启用 RAWINPUT 手柄驱动；该驱动在 Windows XP 上
     * 无法枚举设备（SDL issue #6400），而本引擎最多支持 4 个手柄，
     * 不需要 RAWINPUT。固定关闭，强制走 DirectInput/XInput。 */
    (void)SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_RAWINPUT, "0",
                                  SDL_HINT_OVERRIDE);
#endif

    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        self->gamepads_ready = 0;
        return;                         /* 没有手柄子系统不影响键鼠 */
    }
    self->gamepads_ready = 1;
    SDL_GameControllerEventState(SDL_ENABLE);
    window_gamepads_load_mapping_file();

    count = SDL_NumJoysticks();
    for (i = 0; i < count; i++) {
        (void)window_gamepads_open_device(self, i);
    }
}

static void window_gamepads_free(my_window* self) {
    int i;

    for (i = 0; i < MY_WINDOW_MAX_GAMEPADS; i++) {
        if (self->gamepads[i] != NULL) {
            SDL_GameControllerClose(self->gamepads[i]);
            self->gamepads[i] = NULL;
        }
    }
    self->gamepad_count = 0;
    if (self->gamepads_ready) {
        SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
        self->gamepads_ready = 0;
    }
}

int my_window_gamepad_count(const my_window* self) {
    return my_window_valid(self) ? self->gamepad_count : 0;
}

const char* my_window_gamepad_name(const my_window* self, int slot) {
    const char* name;

    if (!my_window_valid(self) || slot < 0 ||
        slot >= MY_WINDOW_MAX_GAMEPADS || self->gamepads[slot] == NULL) {
        return "";
    }
    name = SDL_GameControllerName(self->gamepads[slot]);
    return name != NULL ? name : "";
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
}

/* --------------------------------------------------------------------------
 * R6：引用归零时释放整块对象（GL -> 窗口 -> 名字 -> 对象本体）
 * -------------------------------------------------------------------------- */
static void window_release(my_object* self) {
    my_game_obj* game;
    my_window* window;

    game = MY_CONTAINER_OF(self, my_game_obj, base);
    window = MY_CONTAINER_OF(game, my_window, base);

    window_gamepads_free(window);

    /* 派发器先走一步：它可能还握着 focus/hover/pressed 的弱引用 */
    my_dispatcher_free(&window->input);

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
    NULL,               /* event：窗口用监听器处理默认动作 */
};

/* 窗口级默认动作：所有对象都不处理时才轮到它（优先级最低） */
static int window_default_event(my_object* self, my_event* ev, void* userdata) {
    my_window* window = (my_window*)userdata;

    (void)self;
    /* 捕获阶段先于焦点对象；ESC 必须留给业务，不能在这里提前关窗 */
    if (ev->phase == MY_EV_PHASE_CAPTURE) {
        return MY_EV_CONTINUE;
    }
    if (ev->type == MY_EV_QUIT) {
        my_window_request_close(window);
        return MY_EV_CONSUMED;
    }
    if (ev->type == MY_EV_KEY_DOWN && ev->key == SDLK_ESCAPE) {
        my_window_request_close(window);
        return MY_EV_CONSUMED;
    }
    return MY_EV_CONTINUE;
}

/* --------------------------------------------------------------------------
 * 构造
 * -------------------------------------------------------------------------- */

/* 尝试创建“窗口 + GL 上下文”。samples > 0 时请求 MSAA。
 * 返回 1 成功，0 失败；失败时已清理窗口。 */
static int window_try_create(my_window* self, const char* title,
                             int pixel_width, int pixel_height, int samples) {
    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;

    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, samples > 0 ? 1 : 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, samples);

    self->window = SDL_CreateWindow(title,
                                    SDL_WINDOWPOS_CENTERED,
                                    SDL_WINDOWPOS_CENTERED,
                                    pixel_width, pixel_height, flags);
    if (self->window == NULL) {
        return 0;
    }
    self->gl = SDL_GL_CreateContext(self->window);
    if (self->gl == NULL) {
        SDL_DestroyWindow(self->window);
        self->window = NULL;
        return 0;
    }
    return 1;
}

static int window_gl_version_ok(void) {
    const char* text = (const char*)glGetString(GL_VERSION);
    int major = 0;
    int minor = 0;

    if (text == NULL || sscanf(text, "%d.%d", &major, &minor) != 2) {
        return 0;
    }
    return major > 1 || (major == 1 && minor >= 4);
}

my_window* my_window_new(const char* title, int pixel_width, int pixel_height) {
    static const int sample_attempts[] = { 4, 2, 0 };
    my_window* self;
    double view_height;
    int i;
    int created = 0;
    GLint actual_samples = 0;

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

    /* 先请求 4x MSAA，失败依次退到 2x、关闭。老驱动/XP 上不会因此起不来。 */
    for (i = 0; i < (int)(sizeof(sample_attempts) / sizeof(sample_attempts[0]));
         i++) {
        if (window_try_create(self, title, pixel_width, pixel_height,
                              sample_attempts[i])) {
            created = 1;
            break;
        }
    }
    if (!created) {
        free(self);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return NULL;
    }
    if (!window_gl_version_ok()) {
        SDL_GL_DeleteContext(self->gl);
        SDL_DestroyWindow(self->window);
        free(self);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        SDL_SetError("my_window_new: OpenGL 1.4 or newer is required");
        return NULL;
    }

    /* 以驱动实际给到的样本数为准，而不是请求值。 */
    glGetIntegerv(GL_SAMPLES, &actual_samples);
    self->msaa_samples = actual_samples > 0 ? (int)actual_samples : 0;
    self->vsync = SDL_GL_SetSwapInterval(1) == 0;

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

    my_dispatcher_init(&self->input, self);
    (void)my_object_listen(&self->base.base,
                           MY_EV_MASK(MY_EV_QUIT) | MY_EV_MASK(MY_EV_KEY_DOWN),
                           -1000, window_default_event, self);
    window_gamepads_init(self);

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
}

int my_window_should_close(my_window* self) {
    return my_window_valid(self) ? self->close_requested : 1;
}

static void event_begin(my_event* ev, my_window* self, int type) {
    memset(ev, 0, sizeof(*ev));
    ev->type = type;
    ev->window = self;
    ev->time_ms = (double)SDL_GetTicks();
    ev->gamepad = -1;
}

static void push_pointer(my_window* self, int type, int px, int py,
                         int button, int pressed) {
    my_event ev;

    event_begin(&ev, self, type);
    ev.px = (double)px;
    ev.py = (double)py;
    my_window_pixel_to_world(self, px, py, &ev.wx, &ev.wy);
    ev.button = button;
    ev.pressed = pressed;
    my_dispatcher_push(&self->input, &ev);
}

int my_window_pump(my_window* self) {
    SDL_Event e;
    my_event ev;
    int count = 0;

    if (!my_window_valid(self)) {
        return 0;
    }

    while (SDL_PollEvent(&e)) {
        count++;

        switch (e.type) {
        case SDL_QUIT:
            event_begin(&ev, self, MY_EV_QUIT);
            my_dispatcher_push(&self->input, &ev);
            break;

        case SDL_WINDOWEVENT:
            switch (e.window.event) {
            case SDL_WINDOWEVENT_CLOSE:
                event_begin(&ev, self, MY_EV_QUIT);
                my_dispatcher_push(&self->input, &ev);
                break;

            case SDL_WINDOWEVENT_RESIZED:
            case SDL_WINDOWEVENT_SIZE_CHANGED:
                refresh_view(self, e.window.data1, e.window.data2);
                event_begin(&ev, self, MY_EV_RESIZE);
                ev.px = (double)e.window.data1;
                ev.py = (double)e.window.data2;
                ev.wx = self->view_width;
                ev.wy = my_window_view_height(self);
                my_dispatcher_push(&self->input, &ev);
                break;

            case SDL_WINDOWEVENT_FOCUS_GAINED:
                event_begin(&ev, self, MY_EV_FOCUS_IN);
                my_dispatcher_push(&self->input, &ev);
                break;

            case SDL_WINDOWEVENT_FOCUS_LOST:
                event_begin(&ev, self, MY_EV_FOCUS_OUT);
                my_dispatcher_push(&self->input, &ev);
                break;

            case SDL_WINDOWEVENT_ENTER:
                event_begin(&ev, self, MY_EV_WINDOW_ENTER);
                my_dispatcher_push(&self->input, &ev);
                break;

            case SDL_WINDOWEVENT_LEAVE:
                event_begin(&ev, self, MY_EV_WINDOW_LEAVE);
                my_dispatcher_push(&self->input, &ev);
                break;

            default:
                break;
            }
            break;

        case SDL_KEYDOWN:
        case SDL_KEYUP:
            event_begin(&ev, self,
                        e.type == SDL_KEYDOWN ? MY_EV_KEY_DOWN : MY_EV_KEY_UP);
            ev.key = (int)e.key.keysym.sym;
            ev.scancode = e.key.keysym.scancode;
            ev.repeat = e.key.repeat;
            ev.mods = (int)SDL_GetModState();
            ev.pressed = e.type == SDL_KEYDOWN;
            my_dispatcher_push(&self->input, &ev);
            break;

        case SDL_TEXTINPUT:
            event_begin(&ev, self, MY_EV_TEXT);
            strncpy(ev.text, e.text.text, MY_EV_TEXT_MAX - 1u);
            ev.text[MY_EV_TEXT_MAX - 1u] = '\0';
            my_dispatcher_push(&self->input, &ev);
            break;

        case SDL_MOUSEMOTION:
            push_pointer(self, MY_EV_MOUSE_MOVE, e.motion.x, e.motion.y, 0, 0);
            break;

        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            push_pointer(self,
                         e.type == SDL_MOUSEBUTTONDOWN ? MY_EV_MOUSE_DOWN
                                                       : MY_EV_MOUSE_UP,
                         e.button.x, e.button.y, e.button.button,
                         e.type == SDL_MOUSEBUTTONDOWN);
            break;

        case SDL_MOUSEWHEEL: {
            int mx = 0;
            int my_pos = 0;

            SDL_GetMouseState(&mx, &my_pos);
            event_begin(&ev, self, MY_EV_WHEEL);
            ev.px = (double)mx;
            ev.py = (double)my_pos;
            my_window_pixel_to_world(self, mx, my_pos, &ev.wx, &ev.wy);
            ev.wheel_x = (double)e.wheel.x;
            ev.wheel_y = (double)e.wheel.y;
            my_dispatcher_push(&self->input, &ev);
            break;
        }

        case SDL_CONTROLLERDEVICEADDED: {
            int slot;

            slot = gamepad_open(self, (int)e.cdevice.which);
            if (slot >= 0) {
                event_begin(&ev, self, MY_EV_GAMEPAD_ADDED);
                ev.gamepad = slot;
                my_dispatcher_push(&self->input, &ev);
            }
            break;
        }

        case SDL_JOYDEVICEADDED: {
            int index = (int)e.jdevice.which;

            /* 已识别的控制器走 SDL_CONTROLLERDEVICEADDED，避免重复打开。
             * 只在这里处理“原本不是 GameController”的 Xbox 兼容设备。 */
            if (!SDL_IsGameController(index)) {
                int slot;

                gamepad_add_xbox_fallback_mapping(index);
                if (SDL_IsGameController(index)) {
                    slot = gamepad_open(self, index);
                    if (slot >= 0) {
                        event_begin(&ev, self, MY_EV_GAMEPAD_ADDED);
                        ev.gamepad = slot;
                        my_dispatcher_push(&self->input, &ev);
                    }
                }
            }
            break;
        }

        case SDL_CONTROLLERDEVICEREMOVED: {
            int slot;

            slot = gamepad_slot_for_id(self, (SDL_JoystickID)e.cdevice.which);
            if (slot >= 0) {
                gamepad_close_slot(self, slot);
                event_begin(&ev, self, MY_EV_GAMEPAD_REMOVED);
                ev.gamepad = slot;
                my_dispatcher_push(&self->input, &ev);
            }
            break;
        }

        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP:
            event_begin(&ev, self,
                        e.type == SDL_CONTROLLERBUTTONDOWN
                            ? MY_EV_GAMEPAD_BUTTON_DOWN
                            : MY_EV_GAMEPAD_BUTTON_UP);
            ev.gamepad = gamepad_slot_for_id(self, e.cbutton.which);
            ev.gamepad_button = e.cbutton.button;
            ev.pressed = e.type == SDL_CONTROLLERBUTTONDOWN;
            my_dispatcher_push(&self->input, &ev);
            break;

        case SDL_CONTROLLERAXISMOTION: {
            double value = (double)e.caxis.value / 32767.0;

            if (value < -1.0) {
                value = -1.0;
            }
            if (value > 1.0) {
                value = 1.0;
            }
            event_begin(&ev, self, MY_EV_GAMEPAD_AXIS);
            ev.gamepad = gamepad_slot_for_id(self, e.caxis.which);
            ev.gamepad_axis = e.caxis.axis;
            ev.gamepad_value = value;
            my_dispatcher_push(&self->input, &ev);
            break;
        }

        default:
            break;
        }
    }

    my_dispatcher_flush(&self->input);
    return count;
}

my_dispatcher* my_window_dispatcher(my_window* self) {
    return my_window_valid(self) ? &self->input : NULL;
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
    int ret;

    if (!my_window_valid(self) || self->window == NULL) {
        return MY_EINVAL;
    }

    if (on) {
        /* 先试独占全屏；某些驱动/分辨率不支持 ChangeDisplaySettingsEx，
         * 这时退回桌面全屏（无分辨率切换，Windows 上更可靠）。 */
        ret = SDL_SetWindowFullscreen(self->window, SDL_WINDOW_FULLSCREEN);
        if (ret != 0) {
            SDL_ClearError();
            ret = SDL_SetWindowFullscreen(self->window,
                                          SDL_WINDOW_FULLSCREEN_DESKTOP);
        }
    } else {
        ret = SDL_SetWindowFullscreen(self->window, 0);
    }
    if (ret != 0) {
        return MY_EINVAL;
    }
    self->fullscreen = on != 0;

    SDL_GetWindowSize(self->window, &w, &h);
    refresh_view(self, w, h);
    return MY_OK;
}

int my_window_msaa_samples(my_window* self) {
    return my_window_valid(self) ? self->msaa_samples : 0;
}

int my_window_vsync(my_window* self) {
    return my_window_valid(self) ? self->vsync : 0;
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
