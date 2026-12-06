/* ===========================================================================
 * include/my/dispatcher.hpp - 世界与 UI 事件派发器
 *
 * 两个派发器共享队列/监听/拾取逻辑，但目标树不同：
 *   Dispatcher   -> GameObject 树，世界坐标；
 *   UiDispatcher -> UiNode 树，窗口像素坐标。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_DISPATCHER_HPP
#define MICRO_YOUKAI_MY_DISPATCHER_HPP

#include "my/event.hpp"
#include "my/event_target.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <vector>

namespace my {

class Window;
class World;
class GameObject;
class UiNode;

class Dispatcher {
public:
    explicit Dispatcher(Window& window);
    ~Dispatcher();

    Dispatcher(const Dispatcher&) = delete;
    Dispatcher& operator=(const Dispatcher&) = delete;

    void setRoot(World* root);
    World* root() const { return root_; }

    void push(const Event& ev);
    int flush();
    bool dispatchNow(Event& ev);

    Connection addNotifier(int priority,
                           std::function<bool(Event&)> handler);

    GameObject* focus() const { return focus_; }
    GameObject* hover() const { return hover_; }
    GameObject* pressed() const { return pressed_; }
    void setFocus(GameObject* object);
    void clearHover();
    void clearPointer();

    GameObject* pick(double wx, double wy);
    unsigned int dropped() const { return dropped_; }
    unsigned int pickRebuilds() const { return pickRebuilds_; }

    /* 引擎内部：目标销毁时清理观察指针。 */
    void onEventTargetGone(EventTarget* target);

private:
    friend class Input;

    bool notifyAll(Event& ev);
    bool route(Event& ev);
    void dispatchPointer(Event& ev);
    void dispatchKey(Event& ev);
    void updateHover(GameObject* hit, Event& ev);
    void updateFocus(GameObject* target, Event& ev);
    void synthetic(const Event& source, EventType type, GameObject* target);
    bool dispatchChain(GameObject* target, Event& ev);
    void clearHoverEvent();
    void rebuildPicks();
    GameObject* pickInternal(double wx, double wy);

    Window* window_;
    World* root_;
    Event queue_[64];
    int queueHead_;
    int queueTail_;
    int queueCount_;
    unsigned int dropped_;

    GameObject* focus_;
    GameObject* hover_;
    GameObject* pressed_;

    std::vector<std::shared_ptr<detail::ListenState>> notifiers_;

    struct PickItem {
        GameObject* object;
        double z;
        int seq;
    };
    std::vector<PickItem> picks_;
    unsigned int generation_;
    unsigned int rootVersion_;
    unsigned int pickRebuilds_;
    bool pickReady_;
    bool pickFailed_;
};

class UiDispatcher {
public:
    explicit UiDispatcher(Window& window);
    ~UiDispatcher();

    UiDispatcher(const UiDispatcher&) = delete;
    UiDispatcher& operator=(const UiDispatcher&) = delete;

    void setRoot(UiNode* root);
    UiNode* root() const { return root_; }

    void push(const Event& ev);
    int flush();
    bool dispatchNow(Event& ev);

    Connection addNotifier(int priority,
                           std::function<bool(Event&)> handler);

    UiNode* focus() const { return focus_; }
    UiNode* hover() const { return hover_; }
    UiNode* pressed() const { return pressed_; }
    void setFocus(UiNode* node);
    void clearHover();
    void clearPointer();

    UiNode* pick(double px, double py);
    unsigned int dropped() const { return dropped_; }
    unsigned int pickRebuilds() const { return pickRebuilds_; }

    /* 引擎内部：目标销毁时清理观察指针。 */
    void onEventTargetGone(EventTarget* target);

private:
    friend class Input;

    bool notifyAll(Event& ev);
    bool route(Event& ev);
    void dispatchPointer(Event& ev);
    void dispatchKey(Event& ev);
    void updateHover(UiNode* hit, Event& ev);
    void updateFocus(UiNode* target, Event& ev);
    void synthetic(const Event& source, EventType type, UiNode* target);
    bool dispatchChain(UiNode* target, Event& ev);
    bool dispatchWindowListeners(Event& ev, int phase);
    void clearHoverEvent();
    void rebuildPicks();
    UiNode* pickInternal(double px, double py);

    Window* window_;
    UiNode* root_;
    Event queue_[64];
    int queueHead_;
    int queueTail_;
    int queueCount_;
    unsigned int dropped_;

    UiNode* focus_;
    UiNode* hover_;
    UiNode* pressed_;

    std::vector<std::shared_ptr<detail::ListenState>> notifiers_;

    struct PickItem {
        UiNode* node;
        double z;
        int seq;
    };
    std::vector<PickItem> picks_;
    unsigned int generation_;
    unsigned int pickRebuilds_;
    bool pickReady_;

    Connection windowFocusConnection_;
    Connection windowPointerConnection_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_DISPATCHER_HPP */
