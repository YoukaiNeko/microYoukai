/* ===========================================================================
 * src/window.cpp - SDL 窗口、GL 上下文、输入泵与私有 UI 根
 * =========================================================================== */
#include "my/window.hpp"

#include "my/dispatcher.hpp"
#include "my/input.hpp"
#include "my/renderer.hpp"
#include "my/ui.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace my {

namespace {

const int kMaxGamepads = 4;
Window* gWindow = nullptr;

bool glVersionOk(const char* text) {
    int major = 0;
    int minor = 0;
    if (text == nullptr) {
        return false;
    }
    if (std::sscanf(text, "%d.%d", &major, &minor) != 2) {
        return false;
    }
    return major > 1 || (major == 1 && minor >= 4);
}

#ifdef _WIN32
bool textContainsCI(const char* text, const char* needle) {
    if (text == nullptr || needle == nullptr) {
        return false;
    }
    const std::size_t len = std::strlen(needle);
    if (len == 0u) {
        return true;
    }
    for (; *text != '\0'; ++text) {
        if (SDL_strncasecmp(text, needle, len) == 0) {
            return true;
        }
    }
    return false;
}
#endif

std::string controllerName(SDL_GameController* pad) {
    if (pad == nullptr) {
        return std::string();
    }
    const char* name = SDL_GameControllerName(pad);
    return name != nullptr ? std::string(name) : std::string();
}

void addXboxFallbackMapping(int deviceIndex) {
#ifdef _WIN32
    const char* name = SDL_JoystickNameForIndex(deviceIndex);
    if (!textContainsCI(name, "xbox") && !textContainsCI(name, "xinput") &&
        !textContainsCI(name, "x-box") && !textContainsCI(name, "360")) {
        return;
    }
    SDL_JoystickGUID guid = SDL_JoystickGetDeviceGUID(deviceIndex);
    char guidText[33];
    char mapping[512];
    SDL_JoystickGetGUIDString(guid, guidText, static_cast<int>(sizeof(guidText)));
    std::snprintf(mapping, sizeof(mapping),
                  "%s,Xbox Compatible,a:b0,b:b1,back:b6,start:b7,x:b2,y:b3,"
                  "leftshoulder:b4,rightshoulder:b5,leftstick:b8,"
                  "rightstick:b9,dpup:h0.1,dpdown:h0.4,dpleft:h0.8,"
                  "dpright:h0.2,leftx:a0,lefty:a1,platform:Windows,",
                  guidText);
    if (SDL_GameControllerAddMapping(mapping) >= 0) {
        SDL_Log("microYoukai: added Xbox fallback mapping for '%s'", name);
    }
#else
    (void)deviceIndex;
#endif
}

} /* namespace */

struct Window::Impl {
    SDL_Window* window;
    SDL_GLContext gl;
    SDL_GameController* gamepads[kMaxGamepads];
    bool gamepadsReady;

    Impl() : window(nullptr), gl(nullptr), gamepads(), gamepadsReady(false) {}
};

Window::Window(std::string title, int pixelWidth, int pixelHeight)
    : EventTarget(title),
      title_(std::move(title)),
      pixelWidth_(pixelWidth),
      pixelHeight_(pixelHeight),
      viewWidth_(12.8),
      fullscreen_(false),
      closeRequested_(false),
      focused_(true),
      pointerInside_(false),
      msaaSamples_(0),
      vsync_(false),
      gamepadCount_(0),
      impl_(new Impl()),
      uiRoot_(),
      events_(),
      uiDispatcher_(),
      renderer_(),
      input_(),
      inputConnection_() {}

Window::~Window() {
    shutdown();
}

std::unique_ptr<Window> Window::create(const std::string& title,
                                       int pixelWidth, int pixelHeight) {
    if (pixelWidth <= 0 || pixelHeight <= 0) {
        SDL_SetError("my::Window: invalid pixel size");
        return std::unique_ptr<Window>();
    }
    std::unique_ptr<Window> window(new Window(title, pixelWidth, pixelHeight));
    if (!window->initialize()) {
        return std::unique_ptr<Window>();
    }
    return window;
}

void Window::refreshView(int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    pixelWidth_ = width;
    pixelHeight_ = height;
}

bool Window::initialize() {
    if (gWindow != nullptr) {
        SDL_SetError("my::Window: only one window is supported");
        return false;
    }
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        return false;
    }

    static const int sampleAttempts[] = {4, 2, 0};
    bool created = false;
    for (std::size_t i = 0;
         i < sizeof(sampleAttempts) / sizeof(sampleAttempts[0]); ++i) {
        const int samples = sampleAttempts[i];
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, samples > 0 ? 1 : 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, samples);

        impl_->window = SDL_CreateWindow(
            title_.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
            pixelWidth_, pixelHeight_,
            SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
        if (impl_->window == nullptr) {
            continue;
        }
        impl_->gl = SDL_GL_CreateContext(impl_->window);
        if (impl_->gl != nullptr) {
            created = true;
            break;
        }
        SDL_DestroyWindow(impl_->window);
        impl_->window = nullptr;
    }
    if (!created) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return false;
    }

    /* SDL2 桌面平台默认开启文本输入，中文输入法会截获字母键。
     * 游戏窗口默认关闭 IME；需要文本输入的控件再显式打开。 */
    SDL_StopTextInput();

    const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    if (!glVersionOk(version)) {
        SDL_SetError("my::Window: OpenGL 1.4 or newer is required");
        SDL_GL_DeleteContext(impl_->gl);
        impl_->gl = nullptr;
        SDL_DestroyWindow(impl_->window);
        impl_->window = nullptr;
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return false;
    }

    GLint samples = 0;
    glGetIntegerv(GL_SAMPLES, &samples);
    msaaSamples_ = samples > 0 ? static_cast<int>(samples) : 0;
    vsync_ = SDL_GL_SetSwapInterval(1) == 0;

    /* 渲染器跟窗口同生命周期；必须在 GL 上下文仍有效时创建/销毁。 */
    renderer_ = Renderer::create(*this);
    if (!renderer_) {
        shutdown();
        return false;
    }

    uiDispatcher_.reset(new UiDispatcher(*this));
    uiRoot_.reset(new Ui(*this));
    uiRoot_->setZ(0.0);
    uiRoot_->setPickable(false);
    uiDispatcher_->setRoot(uiRoot_.get());

    /* 输入服务自动挂到窗口：原始输入 + 窗口焦点/指针/手柄事件。 */
    input_.reset(new Input());
    inputConnection_ = input_->attach(*this);

    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0) {
        impl_->gamepadsReady = true;
        SDL_GameControllerEventState(SDL_ENABLE);
        SDL_GameControllerAddMappingsFromFile("gamecontrollerdb.txt");
        const int count = SDL_NumJoysticks();
        for (int i = 0; i < count; ++i) {
            if (!SDL_IsGameController(i)) {
                addXboxFallbackMapping(i);
            }
            if (SDL_IsGameController(i)) {
                SDL_GameController* pad = SDL_GameControllerOpen(i);
                if (pad != nullptr) {
                    for (int slot = 0; slot < kMaxGamepads; ++slot) {
                        if (impl_->gamepads[slot] == nullptr) {
                            impl_->gamepads[slot] = pad;
                            ++gamepadCount_;
                            break;
                        }
                    }
                }
            }
        }
    }

    gWindow = this;
    return true;
}

void Window::shutdown() {
    /* 先拆依赖 GL 上下文的渲染器、输入订阅，再拆 UI 与窗口资源。 */
    inputConnection_.disconnect();
    input_.reset();
    renderer_.reset();

    events_.clear();
    uiDispatcher_.reset();
    uiRoot_.reset();

    if (impl_) {
        for (int i = 0; i < kMaxGamepads; ++i) {
            if (impl_->gamepads[i] != nullptr) {
                SDL_GameControllerClose(impl_->gamepads[i]);
                impl_->gamepads[i] = nullptr;
            }
        }
        gamepadCount_ = 0;
        if (impl_->gamepadsReady) {
            SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
            impl_->gamepadsReady = false;
        }
        if (impl_->gl != nullptr) {
            SDL_GL_DeleteContext(impl_->gl);
            impl_->gl = nullptr;
        }
        if (impl_->window != nullptr) {
            SDL_DestroyWindow(impl_->window);
            impl_->window = nullptr;
        }
    }
    if (gWindow == this) {
        gWindow = nullptr;
    }
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

void Window::cloneEvent(Event& out, EventType type) const {
    out = Event();
    out.type = type;
    out.window = const_cast<Window*>(this);
    out.timeMs = static_cast<double>(SDL_GetTicks());
    out.gamepad = -1;
}

void Window::requestClose() {
    if (closeRequested_) {
        return;
    }
    /* 先置位，避免关闭处理器里再次 requestClose() 造成递归；
     * 处理器把 accepted 设为 false 时再撤销。 */
    closeRequested_ = true;
    bool accepted = true;
    WindowCloseEvent ev(this, &accepted);
    events_.emit(ev);
    if (!accepted) {
        closeRequested_ = false;
    }
}

int Window::pump() {
    SDL_Event e;
    Event ev;
    int count = 0;

    bool close = false;
    bool resized = false;
    WindowResizeEvent resizeEvent;
    bool focusChanged = false;
    bool focused = focused_;
    bool pointerChanged = false;
    bool entered = pointerInside_;
    std::vector<GamepadConnectionEvent> gamepadEvents;

    while (SDL_PollEvent(&e)) {
        ++count;
        switch (e.type) {
        case SDL_QUIT:
            close = true;
            break;

        case SDL_WINDOWEVENT:
            switch (e.window.event) {
            case SDL_WINDOWEVENT_CLOSE:
                close = true;
                break;
            case SDL_WINDOWEVENT_RESIZED:
            case SDL_WINDOWEVENT_SIZE_CHANGED:
                if (e.window.data1 > 0 && e.window.data2 > 0) {
                    refreshView(e.window.data1, e.window.data2);
                    resized = true;
                    resizeEvent = WindowResizeEvent(
                        this, e.window.data1, e.window.data2, viewWidth_,
                        viewHeight());
                }
                break;
            case SDL_WINDOWEVENT_FOCUS_GAINED:
                focusChanged = true;
                focused = true;
                break;
            case SDL_WINDOWEVENT_FOCUS_LOST:
                focusChanged = true;
                focused = false;
                break;
            case SDL_WINDOWEVENT_ENTER:
                pointerChanged = true;
                entered = true;
                break;
            case SDL_WINDOWEVENT_LEAVE:
                pointerChanged = true;
                entered = false;
                break;
            default:
                break;
            }
            break;

        case SDL_KEYDOWN:
        case SDL_KEYUP:
            cloneEvent(ev, e.type == SDL_KEYDOWN ? EventType::KeyDown
                                                 : EventType::KeyUp);
            ev.key = static_cast<int>(e.key.keysym.sym);
            ev.scancode = static_cast<int>(e.key.keysym.scancode);
            ev.repeat = e.key.repeat;
            ev.mods = static_cast<int>(SDL_GetModState());
            ev.pressed = e.type == SDL_KEYDOWN;
            if (uiDispatcher_) uiDispatcher_->push(ev);
            break;

        case SDL_TEXTINPUT:
            cloneEvent(ev, EventType::Text);
            std::strncpy(ev.text, e.text.text, kTextCapacity - 1);
            ev.text[kTextCapacity - 1] = '\0';
            if (uiDispatcher_) uiDispatcher_->push(ev);
            break;

        case SDL_MOUSEMOTION:
            cloneEvent(ev, EventType::MouseMove);
            ev.px = static_cast<double>(e.motion.x);
            ev.py = static_cast<double>(e.motion.y);
            ev.flags |= EventHasPixel;
            pixelToWorld(e.motion.x, e.motion.y, &ev.wx, &ev.wy);
            if (uiDispatcher_) uiDispatcher_->push(ev);
            break;

        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            cloneEvent(ev, e.type == SDL_MOUSEBUTTONDOWN
                               ? EventType::MouseDown
                               : EventType::MouseUp);
            ev.px = static_cast<double>(e.button.x);
            ev.py = static_cast<double>(e.button.y);
            ev.flags |= EventHasPixel;
            pixelToWorld(e.button.x, e.button.y, &ev.wx, &ev.wy);
            ev.button = e.button.button;
            ev.pressed = e.type == SDL_MOUSEBUTTONDOWN;
            if (uiDispatcher_) uiDispatcher_->push(ev);
            break;

        case SDL_MOUSEWHEEL: {
            int mx = 0;
            int my = 0;
            SDL_GetMouseState(&mx, &my);
            cloneEvent(ev, EventType::Wheel);
            ev.px = static_cast<double>(mx);
            ev.py = static_cast<double>(my);
            ev.flags |= EventHasPixel;
            pixelToWorld(mx, my, &ev.wx, &ev.wy);
            ev.wheelX = static_cast<double>(e.wheel.x);
            ev.wheelY = static_cast<double>(e.wheel.y);
            if (uiDispatcher_) uiDispatcher_->push(ev);
            break;
        }

        case SDL_CONTROLLERDEVICEADDED: {
            const int device = static_cast<int>(e.cdevice.which);
            SDL_GameController* pad = SDL_GameControllerOpen(device);
            if (pad != nullptr) {
                bool placed = false;
                for (int slot = 0; slot < kMaxGamepads; ++slot) {
                    if (impl_->gamepads[slot] == nullptr) {
                        impl_->gamepads[slot] = pad;
                        ++gamepadCount_;
                        gamepadEvents.push_back(GamepadConnectionEvent(
                            this, slot, true, controllerName(pad)));
                        placed = true;
                        break;
                    }
                }
                if (!placed) {
                    SDL_GameControllerClose(pad);
                }
            }
            break;
        }

        case SDL_CONTROLLERDEVICEREMOVED: {
            const SDL_JoystickID id = e.cdevice.which;
            for (int slot = 0; slot < kMaxGamepads; ++slot) {
                SDL_GameController* pad = impl_->gamepads[slot];
                if (pad == nullptr) {
                    continue;
                }
                SDL_Joystick* joystick = SDL_GameControllerGetJoystick(pad);
                if (joystick != nullptr &&
                    SDL_JoystickInstanceID(joystick) == id) {
                    const std::string name = controllerName(pad);
                    SDL_GameControllerClose(pad);
                    impl_->gamepads[slot] = nullptr;
                    if (gamepadCount_ > 0) {
                        --gamepadCount_;
                    }
                    gamepadEvents.push_back(GamepadConnectionEvent(
                        this, slot, false, name));
                    break;
                }
            }
            break;
        }

        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP: {
            cloneEvent(ev, e.type == SDL_CONTROLLERBUTTONDOWN
                               ? EventType::GamepadButtonDown
                               : EventType::GamepadButtonUp);
            ev.gamepadButton = e.cbutton.button;
            ev.pressed = e.type == SDL_CONTROLLERBUTTONDOWN;
            for (int slot = 0; slot < kMaxGamepads; ++slot) {
                SDL_GameController* pad = impl_->gamepads[slot];
                if (pad == nullptr) {
                    continue;
                }
                SDL_Joystick* joystick = SDL_GameControllerGetJoystick(pad);
                if (joystick != nullptr &&
                    SDL_JoystickInstanceID(joystick) == e.cbutton.which) {
                    ev.gamepad = slot;
                    break;
                }
            }
            if (uiDispatcher_) uiDispatcher_->push(ev);
            break;
        }

        case SDL_CONTROLLERAXISMOTION: {
            double value = static_cast<double>(e.caxis.value) / 32767.0;
            if (value < -1.0) value = -1.0;
            if (value > 1.0) value = 1.0;
            cloneEvent(ev, EventType::GamepadAxis);
            ev.gamepadAxis = e.caxis.axis;
            ev.gamepadValue = value;
            for (int slot = 0; slot < kMaxGamepads; ++slot) {
                SDL_GameController* pad = impl_->gamepads[slot];
                if (pad == nullptr) {
                    continue;
                }
                SDL_Joystick* joystick = SDL_GameControllerGetJoystick(pad);
                if (joystick != nullptr &&
                    SDL_JoystickInstanceID(joystick) == e.caxis.which) {
                    ev.gamepad = slot;
                    break;
                }
            }
            if (uiDispatcher_) uiDispatcher_->push(ev);
            break;
        }

        default:
            break;
        }
    }

    /* 先把原始输入按队列派发完，再发窗口生命周期边沿。
     * 这样“离开窗口/失去焦点”一定在处理完本帧鼠标/按键之后清状态。 */
    if (uiDispatcher_) {
        uiDispatcher_->flush();
    }

    if (resized) {
        events_.emit(resizeEvent);
    }
    if (focusChanged) {
        focused_ = focused;
        events_.emit(WindowFocusEvent(this, focused));
    }
    if (pointerChanged) {
        pointerInside_ = entered;
        events_.emit(WindowPointerEvent(this, entered));
    }
    for (std::size_t i = 0; i < gamepadEvents.size(); ++i) {
        events_.emit(gamepadEvents[i]);
    }
    if (close) {
        requestClose();
    }
    return count;
}

bool Window::makeCurrent() {
    if (!impl_ || impl_->window == nullptr || impl_->gl == nullptr) {
        return false;
    }
    return SDL_GL_MakeCurrent(impl_->window, impl_->gl) == 0;
}

void Window::present() {
    if (impl_ && impl_->window != nullptr) {
        SDL_GL_SwapWindow(impl_->window);
    }
}

Renderer& Window::renderer() const {
    return *renderer_;
}

Input& Window::input() const {
    return *input_;
}

bool Window::setFullscreen(bool on) {
    if (!impl_ || impl_->window == nullptr) {
        return false;
    }
    int result;
    if (on) {
        result = SDL_SetWindowFullscreen(impl_->window, SDL_WINDOW_FULLSCREEN);
        if (result != 0) {
            SDL_ClearError();
            result = SDL_SetWindowFullscreen(impl_->window,
                                             SDL_WINDOW_FULLSCREEN_DESKTOP);
        }
    } else {
        result = SDL_SetWindowFullscreen(impl_->window, 0);
    }
    if (result != 0) {
        return false;
    }
    fullscreen_ = on;
    int w = 0;
    int h = 0;
    SDL_GetWindowSize(impl_->window, &w, &h);
    refreshView(w, h);
    return true;
}

bool Window::setTextInputEnabled(bool enabled) {
    if (!impl_ || impl_->window == nullptr) {
        return false;
    }
    if (enabled) {
        SDL_StartTextInput();
    } else {
        SDL_StopTextInput();
    }
    return textInputEnabled() == enabled;
}

bool Window::textInputEnabled() const {
    return impl_ && SDL_IsTextInputActive() != SDL_FALSE;
}

double Window::viewHeight() const {
    if (pixelWidth_ <= 0) {
        return 0.0;
    }
    return viewWidth_ * static_cast<double>(pixelHeight_) /
           static_cast<double>(pixelWidth_);
}

void Window::setViewWidth(double metres) {
    if (metres > 0.0) {
        viewWidth_ = metres;
    }
}

double Window::ppm() const {
    if (viewWidth_ <= 0.0) {
        return 1.0;
    }
    return static_cast<double>(pixelWidth_) / viewWidth_;
}

void Window::pixelToWorld(int px, int py, double* wx, double* wy) const {
    const double scale = ppm();
    if (wx) *wx = static_cast<double>(px) / scale;
    if (wy) *wy = static_cast<double>(pixelHeight_ - py) / scale;
}

void Window::worldToPixel(double wx, double wy, int* px, int* py) const {
    const double scale = ppm();
    if (px) *px = static_cast<int>(wx * scale);
    if (py) *py = pixelHeight_ - static_cast<int>(wy * scale);
}

std::string Window::gamepadName(int slot) const {
    if (!impl_ || slot < 0 || slot >= kMaxGamepads ||
        impl_->gamepads[slot] == nullptr) {
        return std::string();
    }
    const char* name = SDL_GameControllerName(impl_->gamepads[slot]);
    return name != nullptr ? std::string(name) : std::string();
}

Ui& Window::uiRoot() const {
    return *uiRoot_;
}

UiDispatcher& Window::uiDispatcher() const {
    return *uiDispatcher_;
}

} /* namespace my */
