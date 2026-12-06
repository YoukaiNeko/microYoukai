/* ===========================================================================
 * include/my/window_events.hpp - 窗口生命周期边沿事件
 *
 * 这些事件只描述“刚刚发生的边沿”，当前状态仍由 Window 的字段/查询函数提供：
 *   - 关闭请求：WindowCloseEvent + Window::shouldClose()
 *   - 尺寸：WindowResizeEvent + Window::pixelWidth()/viewWidth()
 *   - 焦点：WindowFocusEvent + Window::focused()
 *   - 指针进出：WindowPointerEvent + Window::pointerInside()
 *   - 手柄插拔：GamepadConnectionEvent + Window::gamepadCount()
 *
 * 点击标题栏 “X” 与键盘 Alt+F4 都由 SDL 归一化为同一个关闭路径，
 * 因此订阅者只会收到一个 WindowCloseEvent，不需要区分来源。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_WINDOW_EVENTS_HPP
#define MICRO_YOUKAI_MY_WINDOW_EVENTS_HPP

#include <string>

namespace my {

class Window;

/* 关闭窗口的请求。accepted 默认为 true；把它设为 false 可以取消关闭。
 * accepted 只在 emit 期间有效，订阅者不要保存这个指针。 */
struct WindowCloseEvent {
    Window* window;
    bool* accepted;

    WindowCloseEvent() : window(nullptr), accepted(nullptr) {}
    WindowCloseEvent(Window* owner, bool* accept)
        : window(owner), accepted(accept) {}
};

/* 窗口像素尺寸改变；字段在 emit 时已经生效。 */
struct WindowResizeEvent {
    Window* window;
    int width;
    int height;
    double viewWidth;
    double viewHeight;

    WindowResizeEvent()
        : window(nullptr), width(0), height(0), viewWidth(0.0),
          viewHeight(0.0) {}
    WindowResizeEvent(Window* owner, int w, int h, double vw, double vh)
        : window(owner), width(w), height(h), viewWidth(vw), viewHeight(vh) {}
};

/* 窗口获得/失去焦点。失去焦点时 Input 会清空按键/鼠标/手柄状态。 */
struct WindowFocusEvent {
    Window* window;
    bool focused;

    WindowFocusEvent() : window(nullptr), focused(false) {}
    WindowFocusEvent(Window* owner, bool hasFocus)
        : window(owner), focused(hasFocus) {}
};

/* 鼠标进入/离开窗口客户区。离开时鼠标按住状态会被清空。 */
struct WindowPointerEvent {
    Window* window;
    bool entered;

    WindowPointerEvent() : window(nullptr), entered(false) {}
    WindowPointerEvent(Window* owner, bool inside)
        : window(owner), entered(inside) {}
};

/* 手柄插拔；slot 是 Window 内的 0..3 槽位。 */
struct GamepadConnectionEvent {
    Window* window;
    int slot;
    bool connected;
    std::string name;

    GamepadConnectionEvent()
        : window(nullptr), slot(-1), connected(false), name() {}
    GamepadConnectionEvent(Window* owner, int index, bool isConnected,
                           const std::string& controllerName)
        : window(owner), slot(index), connected(isConnected),
          name(controllerName) {}
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_WINDOW_EVENTS_HPP */
