/* ===========================================================================
 * include/my/event_target.hpp - 事件目标与监听器生命周期
 *
 * 职责：
 *   - 名字；
 *   - 事件监听器与取消订阅的 RAII 句柄；
 *   - 派发器可调用的虚函数 onEvent。
 *
 * 这不是 C 时代的“对象类型系统”：没有 typeName、没有手动 vtable、
 * 没有 magic/引用计数。派生关系只用于事件派发和 C++ 虚函数。
 *
 * 所有权：
 *   - EventTarget 自身由具体容器（World/UI 树、Scene、Stage、Window）
 *     以 unique_ptr/shared_ptr 持有；
 *   - 派发器只保存观察指针，不延长生命周期。
 *
 * 约束：
 *   - 单线程模型；
 *   - 不在对象析构后继续使用 Connection；Connection 可以安全地比对象活得久。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_EVENT_TARGET_HPP
#define MICRO_YOUKAI_MY_EVENT_TARGET_HPP

#include "my/event.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace my {

class EventTarget;

namespace detail {

/* 监听器/通知器共享的存储；detach 由拥有者清空，避免悬空回调。 */
struct ListenState {
    std::uint32_t mask;
    int priority;
    bool capture;
    std::function<bool(Event&)> handler;
    std::function<void()> detach;

    ListenState()
        : mask(0u), priority(0), capture(false), handler(), detach() {}
};

} /* namespace detail */

/* 取消订阅句柄。析构、disconnect 或重新赋值都会安全地摘除监听器。 */
class Connection {
public:
    Connection() = default;
    ~Connection();

    Connection(Connection&& other) noexcept;
    Connection& operator=(Connection&& other) noexcept;

    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;

    void disconnect();
    bool connected() const;
    explicit operator bool() const { return connected(); }

private:
    friend class EventTarget;
    friend class UiDispatcher;
    friend class Dispatcher;
    friend class EventBus;

    explicit Connection(std::shared_ptr<detail::ListenState> state);

    std::shared_ptr<detail::ListenState> state_;
};

/* 可接收事件的 C++ 基类：名字 + 监听器 + onEvent。 */
class EventTarget {
public:
    using Handler = std::function<bool(Event&)>;

    explicit EventTarget(std::string name = std::string());
    virtual ~EventTarget();

    EventTarget(const EventTarget&) = delete;
    EventTarget& operator=(const EventTarget&) = delete;

    const std::string& name() const { return name_; }
    EventTarget& setName(std::string name);

    /* 事件回调；返回 true 表示事件被消费。 */
    virtual bool onEvent(Event& ev);

    Connection listen(EventType type, int priority, Handler handler);
    Connection listen(std::uint32_t mask, int priority, Handler handler);
    Connection listenCapture(EventType type, int priority, Handler handler);
    Connection listenCapture(std::uint32_t mask, int priority, Handler handler);

protected:
    /* 派发器内部使用：按阶段调用 onEvent 与监听器。 */
    bool deliver(Event& ev, int phase);

private:
    friend class Dispatcher;
    friend class UiDispatcher;
    friend class Scene;

    Connection makeConnection(std::uint32_t mask, bool capture, int priority,
                              Handler handler);
    void removeListener(detail::ListenState* state);

    std::string name_;
    std::vector<std::shared_ptr<detail::ListenState>> listeners_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_EVENT_TARGET_HPP */
