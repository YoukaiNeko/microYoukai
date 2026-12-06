/* ===========================================================================
 * include/my/event.hpp - 事件值类型
 *
 * 事件是单帧内传递的值对象；派发器只决定“谁收到”，不解释业务。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_EVENT_HPP
#define MICRO_YOUKAI_MY_EVENT_HPP

#include <cstdint>

namespace my {

class EventTarget;
class Window;

enum class EventType : int {
    None = 0,
    Quit,
    Resize,
    FocusIn,
    FocusOut,
    KeyDown,
    KeyUp,
    Text,
    MouseMove,
    MouseDown,
    MouseUp,
    MouseEnter,
    MouseLeave,
    Wheel,
    WindowEnter,
    WindowLeave,
    GamepadAdded,
    GamepadRemoved,
    GamepadButtonDown,
    GamepadButtonUp,
    GamepadAxis,
    Count
};

constexpr unsigned int eventMask(EventType type) {
    return 1u << static_cast<unsigned int>(type);
}

enum EventFlags : unsigned int {
    EventHandled = 1u << 0,
    EventClicked = 1u << 1,
    EventHasPixel = 1u << 2
};

enum EventPhase : int {
    PhaseNone = 0,
    PhaseCapture = 1,
    PhaseTarget = 2,
    PhaseBubble = 3
};

constexpr int kTextCapacity = 64;

/* 事件负载。字段按事件类型解释；坐标同时保留像素与世界两套。 */
struct Event {
    EventType type;
    unsigned int flags;
    int phase;
    double timeMs;

    Window* window;

    double px, py; /* 窗口像素，左上原点 */
    double wx, wy; /* 世界米，左下原点 */

    int button;
    int pressed;
    int key;
    int scancode;
    int repeat;
    int mods;
    double wheelX, wheelY;

    int gamepad;
    int gamepadButton;
    int gamepadAxis;
    double gamepadValue;

    char text[kTextCapacity];

    EventTarget* target;

    Event()
        : type(EventType::None), flags(0u), phase(0), timeMs(0.0),
          window(nullptr), px(0.0), py(0.0), wx(0.0), wy(0.0),
          button(0), pressed(0), key(0), scancode(0), repeat(0), mods(0),
          wheelX(0.0), wheelY(0.0), gamepad(-1), gamepadButton(-1),
          gamepadAxis(-1), gamepadValue(0.0), text(), target(nullptr) {}

    bool handled() const { return (flags & EventHandled) != 0u; }
    bool clicked() const { return (flags & EventClicked) != 0u; }
    bool hasPixel() const { return (flags & EventHasPixel) != 0u; }
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_EVENT_HPP */
