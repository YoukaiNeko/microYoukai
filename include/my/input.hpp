/* ===========================================================================
 * include/my/input.hpp - 原始事件到具名动作的映射
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_INPUT_HPP
#define MICRO_YOUKAI_MY_INPUT_HPP

#include "my/event_target.hpp"
#include "my/types.hpp"

#include <string>
#include <vector>

namespace my {

class UiDispatcher;
class EventBus;
class Window;

/* 动作边沿事件；成功订阅后由 Input 在 pressed/released 时发出。
 * action 是 Input 内部稳定索引，name 在 Input 存活期间有效。 */
struct ActionEvent {
    int action;
    const char* name;
    bool pressed;
    bool released;
    double value;

    ActionEvent()
        : action(-1), name(nullptr), pressed(false), released(false),
          value(0.0) {}
};

class Input {
public:
    Input();
    ~Input();

    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;

    bool bindKey(const std::string& action, int key);
    bool bindKeyPair(const std::string& action, int negative, int positive);
    bool bindMouse(const std::string& action, int button);
    bool bindGamepadButton(const std::string& action, int button);
    bool bindGamepadAxis(const std::string& action, int axis, bool invert);
    bool bindGamepadAxis(const std::string& action, int axis) {
        return bindGamepadAxis(action, axis, false);
    }

    void setDeadzone(double deadzone);
    double deadzone() const { return deadzone_; }

    /* 挂到窗口 UI 派发器的通知链；Connection 析构时自动摘链。
     * 同时订阅窗口焦点/指针/手柄插拔事件来清空持续状态。 */
    Connection attach(UiDispatcher& dispatcher);
    Connection attach(Window& window);

    /* 摘除窗口生命周期事件订阅；原始输入通知链由返回的 Connection 管理。 */
    void detach();

    /* 动作边沿事件出口；不拥有 EventBus。 */
    void setEventBus(EventBus* bus) { eventBus_ = bus; }
    EventBus* eventBus() const { return eventBus_; }

    void beginFrame();

    bool down(const std::string& action) const;
    bool pressed(const std::string& action) const;
    bool released(const std::string& action) const;
    double axis(const std::string& action) const;

    /* 四个动作名由使用者注册，引擎不内置任何方向名。
     * 返回长度 <= 1 的二维向量，斜向自动归一化。 */
    Vec2 getVector(const std::string& left, const std::string& right,
                   const std::string& up, const std::string& down) const;

    int actionCount() const;
    const char* actionName(int index) const;
    int actionId(const std::string& name) const;

private:
    friend class UiDispatcher;

    enum class BindKind : int {
        Key = 1,
        Mouse,
        Axis,
        GamepadButton,
        GamepadAxis
    };

    struct Action {
        std::string name;
        bool down;
        bool pressed;
        bool released;

        Action() : down(false), pressed(false), released(false) {}
    };

    struct Binding {
        int action;
        BindKind kind;
        int code;
        int negative;
        int positive;
        int codeScan;
        int negativeScan;
        int positiveScan;
        bool invert;

        Binding()
            : action(-1), kind(BindKind::Key), code(0), negative(0),
              positive(0), codeScan(0), negativeScan(0), positiveScan(0),
              invert(false) {}
    };

    int findAction(const std::string& name) const;
    int ensureAction(const std::string& name);
    bool addBinding(int action, BindKind kind, int code, int negative,
                    int positive, bool invert);
    void attachWindowEvents(Window& window);
    void handleEvent(const Event& ev);
    void clearAll();
    void clearMouse();
    void clearGamepad();
    void recompute();
    void emitAction(int action, bool pressed);

    std::vector<Action> actions_;
    std::vector<Binding> bindings_;
    std::vector<int> keys_;
    std::vector<int> scancodes_;
    bool mouse_[8];
    bool gamepadButtons_[32];
    double gamepadAxes_[8];
    double deadzone_;
    EventBus* eventBus_;
    std::vector<Connection> windowConnections_;
    bool windowEventsAttached_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_INPUT_HPP */
