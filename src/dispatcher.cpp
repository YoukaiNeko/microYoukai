/* ===========================================================================
 * src/dispatcher.cpp - 世界/UI 事件派发器
 * =========================================================================== */
#include "my/dispatcher.hpp"

#include "my/game_object.hpp"
#include "my/ui_node.hpp"
#include "my/window.hpp"
#include "my/window_events.hpp"

#include "my_detail.hpp"

#include <algorithm>
#include <vector>

namespace my {

namespace {

std::vector<Dispatcher*>& worldDispatchers() {
    static std::vector<Dispatcher*> value;
    return value;
}

std::vector<UiDispatcher*>& uiDispatchers() {
    static std::vector<UiDispatcher*> value;
    return value;
}

void eraseDispatcher(std::vector<Dispatcher*>& list, Dispatcher* item) {
    std::vector<Dispatcher*>::iterator it =
        std::find(list.begin(), list.end(), item);
    if (it != list.end()) {
        list.erase(it);
    }
}

void eraseDispatcher(std::vector<UiDispatcher*>& list, UiDispatcher* item) {
    std::vector<UiDispatcher*>::iterator it =
        std::find(list.begin(), list.end(), item);
    if (it != list.end()) {
        list.erase(it);
    }
}

} /* namespace */

namespace detail {

void notifyEventTargetGone(EventTarget* target) {
    std::vector<Dispatcher*>& world = worldDispatchers();
    for (std::size_t i = 0; i < world.size(); ++i) {
        world[i]->onEventTargetGone(target);
    }
    std::vector<UiDispatcher*>& ui = uiDispatchers();
    for (std::size_t i = 0; i < ui.size(); ++i) {
        ui[i]->onEventTargetGone(target);
    }
}

} /* namespace detail */

/* ==========================================================================
 * Dispatcher（世界）
 * ========================================================================== */
Dispatcher::Dispatcher(Window& window)
    : window_(&window),
      root_(nullptr),
      queue_(),
      queueHead_(0),
      queueTail_(0),
      queueCount_(0),
      dropped_(0u),
      focus_(nullptr),
      hover_(nullptr),
      pressed_(nullptr),
      notifiers_(),
      picks_(),
      generation_(0u),
      rootVersion_(0u),
      pickRebuilds_(0u),
      pickReady_(false),
      pickFailed_(false) {
    worldDispatchers().push_back(this);
}

Dispatcher::~Dispatcher() {
    for (std::size_t i = 0; i < notifiers_.size(); ++i) {
        if (notifiers_[i]) {
            notifiers_[i]->detach = nullptr;
        }
    }
    eraseDispatcher(worldDispatchers(), this);
}

void Dispatcher::onEventTargetGone(EventTarget* target) {
    if (static_cast<EventTarget*>(focus_) == target) focus_ = nullptr;
    if (static_cast<EventTarget*>(hover_) == target) hover_ = nullptr;
    if (static_cast<EventTarget*>(pressed_) == target) pressed_ = nullptr;
    pickReady_ = false;
}

void Dispatcher::setRoot(World* root) {
    root_ = root;
    focus_ = nullptr;
    hover_ = nullptr;
    pressed_ = nullptr;
    pickReady_ = false;
    ++rootVersion_;
    detail::invalidateWorldPick();
}

Connection Dispatcher::addNotifier(int priority,
                                   std::function<bool(Event&)> handler) {
    std::shared_ptr<detail::ListenState> state(new detail::ListenState());
    state->mask = ~0u;
    state->priority = priority;
    state->capture = false;
    state->handler = std::move(handler);

    detail::ListenState* raw = state.get();
    state->detach = [this, raw]() {
        for (std::vector<std::shared_ptr<detail::ListenState>>::iterator it =
                 notifiers_.begin();
             it != notifiers_.end(); ++it) {
            if (it->get() == raw) {
                notifiers_.erase(it);
                return;
            }
        }
    };

    std::vector<std::shared_ptr<detail::ListenState>>::iterator it =
        notifiers_.begin();
    for (; it != notifiers_.end(); ++it) {
        if ((*it)->priority < priority) {
            break;
        }
    }
    notifiers_.insert(it, state);
    return Connection(state);
}

bool Dispatcher::notifyAll(Event& ev) {
    std::vector<std::shared_ptr<detail::ListenState>> snapshot = notifiers_;
    for (std::size_t i = 0; i < snapshot.size(); ++i) {
        if (snapshot[i] && snapshot[i]->handler && snapshot[i]->detach &&
            snapshot[i]->handler(ev)) {
            ev.flags |= EventHandled;
            return true;
        }
    }
    return false;
}

void Dispatcher::push(const Event& ev) {
    if (queueCount_ >= 64) {
        queueHead_ = (queueHead_ + 1) % 64;
        --queueCount_;
        ++dropped_;
    }
    queue_[queueTail_] = ev;
    queueTail_ = (queueTail_ + 1) % 64;
    ++queueCount_;
}

int Dispatcher::flush() {
    int count = 0;
    while (queueCount_ > 0) {
        Event ev = queue_[queueHead_];
        queueHead_ = (queueHead_ + 1) % 64;
        --queueCount_;
        (void)dispatchNow(ev);
        ++count;
    }
    return count;
}

void Dispatcher::clearHoverEvent() {
    GameObject* old = hover_;
    hover_ = nullptr;
    if (old == nullptr) {
        return;
    }
    Event ev;
    ev.window = window_;
    ev.target = static_cast<EventTarget*>(old);
    ev.type = EventType::MouseLeave;
    (void)dispatchChain(old, ev);
}

void Dispatcher::clearHover() {
    clearHoverEvent();
}

void Dispatcher::clearPointer() {
    pressed_ = nullptr;
    clearHoverEvent();
}

void Dispatcher::setFocus(GameObject* object) {
    Event ev;
    ev.window = window_;
    updateFocus(object, ev);
}

GameObject* Dispatcher::pick(double wx, double wy) {
    if (!pickReady_ ||
        generation_ != detail::worldPickGeneration()) {
        rebuildPicks();
    }
    if (pickFailed_) {
        return nullptr;
    }
    for (int i = static_cast<int>(picks_.size()) - 1; i >= 0; --i) {
        if (picks_[static_cast<std::size_t>(i)].object->contains(wx, wy)) {
            return picks_[static_cast<std::size_t>(i)].object;
        }
    }
    return nullptr;
}

void Dispatcher::rebuildPicks() {
    picks_.clear();
    pickFailed_ = false;
    if (root_ != nullptr) {
        std::vector<GameObject*> stack;
        const std::vector<std::unique_ptr<GameObject>>& kids = root_->children();
        for (std::size_t i = kids.size(); i > 0; --i) {
            stack.push_back(kids[i - 1].get());
        }
        while (!stack.empty()) {
            GameObject* object = stack.back();
            stack.pop_back();
            if (object == nullptr || !object->visible()) {
                continue;
            }
            if (object->pickable() && object->width() > 0.0 &&
                object->height() > 0.0) {
                picks_.push_back(PickItem{object, object->worldZ(),
                                          static_cast<int>(picks_.size())});
            }
            const std::vector<std::unique_ptr<GameObject>>& children =
                object->children();
            for (std::size_t i = children.size(); i > 0; --i) {
                stack.push_back(children[i - 1].get());
            }
        }
    }
    if (!pickFailed_ && picks_.size() > 1) {
        std::stable_sort(picks_.begin(), picks_.end(),
                         [](const PickItem& a, const PickItem& b) {
                             return a.z < b.z;
                         });
    }
    generation_ = detail::worldPickGeneration();
    pickReady_ = !pickFailed_;
    ++pickRebuilds_;
}

bool Dispatcher::dispatchNow(Event& ev) {
    ev.window = window_;
    ev.target = nullptr;
    ev.phase = PhaseNone;
    ev.flags &= ~EventHandled;

    if (notifyAll(ev)) {
        return true;
    }
    return route(ev);
}

void Dispatcher::updateHover(GameObject* hit, Event& ev) {
    GameObject* old = hover_;
    if (old == hit) {
        return;
    }
    hover_ = hit;
    if (old != nullptr) {
        synthetic(ev, EventType::MouseLeave, old);
    }
    if (hit != nullptr) {
        synthetic(ev, EventType::MouseEnter, hit);
    }
}

void Dispatcher::updateFocus(GameObject* target, Event& ev) {
    GameObject* old = focus_;
    if (old == target) {
        return;
    }
    focus_ = target;
    if (old != nullptr) {
        synthetic(ev, EventType::FocusOut, old);
    }
    if (target != nullptr) {
        synthetic(ev, EventType::FocusIn, target);
    }
}

void Dispatcher::synthetic(const Event& source, EventType type,
                           GameObject* target) {
    Event ev = source;
    ev.type = type;
    ev.flags = 0u;
    ev.target = nullptr;
    ev.window = window_;
    (void)dispatchChain(target, ev);
}

bool Dispatcher::dispatchChain(GameObject* target, Event& ev) {
    if (target == nullptr) {
        return false;
    }

    std::vector<GameObject*> ancestors;
    for (GameObject* node = target->parentGameObject(); node != nullptr;
         node = node->parentGameObject()) {
        ancestors.push_back(node);
    }
    for (int i = static_cast<int>(ancestors.size()) - 1; i >= 0; --i) {
        GameObject* node = ancestors[static_cast<std::size_t>(i)];
        if (node->deliver(ev, PhaseCapture) || ev.handled()) {
            return true;
        }
    }

    if (target->deliver(ev, PhaseTarget) || ev.handled()) {
        return true;
    }

    for (GameObject* node = target->parentGameObject(); node != nullptr;
         node = node->parentGameObject()) {
        if (node->deliver(ev, PhaseBubble) || ev.handled()) {
            return true;
        }
        if (node == root_) {
            break;
        }
    }
    return false;
}

void Dispatcher::dispatchPointer(Event& ev) {
    GameObject* hit = pick(ev.wx, ev.wy);

    switch (ev.type) {
    case EventType::MouseMove:
        updateHover(hit, ev);
        if (pressed_ != nullptr) {
            (void)dispatchChain(pressed_, ev);
        } else if (hit != nullptr) {
            (void)dispatchChain(hit, ev);
        } else {
            (void)dispatchChain(root_, ev);
        }
        break;

    case EventType::MouseDown:
        updateHover(hit, ev);
        updateFocus(hit, ev);
        pressed_ = hit;
        (void)dispatchChain(hit != nullptr ? hit : root_, ev);
        break;

    case EventType::MouseUp:
        if (pressed_ != nullptr) {
            (void)dispatchChain(pressed_, ev);
        } else {
            (void)dispatchChain(hit != nullptr ? hit : root_, ev);
        }
        pressed_ = nullptr;
        updateHover(hit, ev);
        break;

    case EventType::Wheel:
        (void)dispatchChain(hit != nullptr ? hit : root_, ev);
        break;

    default:
        (void)dispatchChain(root_, ev);
        break;
    }
}

void Dispatcher::dispatchKey(Event& ev) {
    GameObject* target = focus_;
    if (target == nullptr) {
        target = root_;
    }
    (void)dispatchChain(target, ev);
}

bool Dispatcher::route(Event& ev) {
    switch (ev.type) {
    case EventType::MouseMove:
    case EventType::MouseDown:
    case EventType::MouseUp:
    case EventType::Wheel:
    case EventType::MouseEnter:
    case EventType::MouseLeave:
        dispatchPointer(ev);
        break;

    case EventType::KeyDown:
    case EventType::KeyUp:
    case EventType::Text:
    case EventType::GamepadButtonDown:
    case EventType::GamepadButtonUp:
    case EventType::GamepadAxis:
        dispatchKey(ev);
        break;

    case EventType::FocusOut:
        pressed_ = nullptr;
        (void)dispatchChain(root_, ev);
        break;

    default:
        (void)dispatchChain(root_, ev);
        break;
    }
    return ev.handled();
}

/* ==========================================================================
 * UiDispatcher（像素 UI）
 * ========================================================================== */
UiDispatcher::UiDispatcher(Window& window)
    : window_(&window),
      root_(nullptr),
      queue_(),
      queueHead_(0),
      queueTail_(0),
      queueCount_(0),
      dropped_(0u),
      focus_(nullptr),
      hover_(nullptr),
      pressed_(nullptr),
      notifiers_(),
      picks_(),
      generation_(0u),
      pickRebuilds_(0u),
      pickReady_(false),
      windowFocusConnection_(),
      windowPointerConnection_() {
    uiDispatchers().push_back(this);

    /* 窗口焦点/指针离开是类型化边沿事件；UI 树自身仍用 Event 做像素路由。 */
    windowFocusConnection_ = window.events().on<WindowFocusEvent>(
        [this](const WindowFocusEvent& ev) {
            if (!ev.focused) {
                clearPointer();
                setFocus(nullptr);
            }
        });
    windowPointerConnection_ = window.events().on<WindowPointerEvent>(
        [this](const WindowPointerEvent& ev) {
            if (!ev.entered) {
                clearHover();
            }
        });
}

UiDispatcher::~UiDispatcher() {
    windowFocusConnection_.disconnect();
    windowPointerConnection_.disconnect();
    for (std::size_t i = 0; i < notifiers_.size(); ++i) {
        if (notifiers_[i]) {
            notifiers_[i]->detach = nullptr;
        }
    }
    eraseDispatcher(uiDispatchers(), this);
}

void UiDispatcher::onEventTargetGone(EventTarget* target) {
    if (static_cast<EventTarget*>(focus_) == target) focus_ = nullptr;
    if (static_cast<EventTarget*>(hover_) == target) hover_ = nullptr;
    if (static_cast<EventTarget*>(pressed_) == target) pressed_ = nullptr;
    pickReady_ = false;
}

void UiDispatcher::setRoot(UiNode* root) {
    root_ = root;
    focus_ = nullptr;
    hover_ = nullptr;
    pressed_ = nullptr;
    pickReady_ = false;
    detail::invalidateUiPick();
}

Connection UiDispatcher::addNotifier(int priority,
                                     std::function<bool(Event&)> handler) {
    std::shared_ptr<detail::ListenState> state(new detail::ListenState());
    state->mask = ~0u;
    state->priority = priority;
    state->capture = false;
    state->handler = std::move(handler);

    detail::ListenState* raw = state.get();
    state->detach = [this, raw]() {
        for (std::vector<std::shared_ptr<detail::ListenState>>::iterator it =
                 notifiers_.begin();
             it != notifiers_.end(); ++it) {
            if (it->get() == raw) {
                notifiers_.erase(it);
                return;
            }
        }
    };

    std::vector<std::shared_ptr<detail::ListenState>>::iterator it =
        notifiers_.begin();
    for (; it != notifiers_.end(); ++it) {
        if ((*it)->priority < priority) {
            break;
        }
    }
    notifiers_.insert(it, state);
    return Connection(state);
}

bool UiDispatcher::notifyAll(Event& ev) {
    std::vector<std::shared_ptr<detail::ListenState>> snapshot = notifiers_;
    for (std::size_t i = 0; i < snapshot.size(); ++i) {
        if (snapshot[i] && snapshot[i]->handler && snapshot[i]->detach &&
            snapshot[i]->handler(ev)) {
            ev.flags |= EventHandled;
            return true;
        }
    }
    return false;
}

void UiDispatcher::push(const Event& ev) {
    if (queueCount_ >= 64) {
        queueHead_ = (queueHead_ + 1) % 64;
        --queueCount_;
        ++dropped_;
    }
    queue_[queueTail_] = ev;
    queueTail_ = (queueTail_ + 1) % 64;
    ++queueCount_;
}

int UiDispatcher::flush() {
    int count = 0;
    while (queueCount_ > 0) {
        Event ev = queue_[queueHead_];
        queueHead_ = (queueHead_ + 1) % 64;
        --queueCount_;
        (void)dispatchNow(ev);
        ++count;
    }
    return count;
}

void UiDispatcher::clearHoverEvent() {
    UiNode* old = hover_;
    hover_ = nullptr;
    if (old == nullptr) {
        return;
    }
    Event ev;
    ev.window = window_;
    ev.target = static_cast<EventTarget*>(old);
    ev.type = EventType::MouseLeave;
    (void)dispatchChain(old, ev);
}

void UiDispatcher::clearHover() {
    clearHoverEvent();
}

void UiDispatcher::clearPointer() {
    pressed_ = nullptr;
    clearHoverEvent();
}

void UiDispatcher::setFocus(UiNode* node) {
    Event ev;
    ev.window = window_;
    updateFocus(node, ev);
}

UiNode* UiDispatcher::pick(double px, double py) {
    if (!pickReady_ || generation_ != detail::uiPickGeneration()) {
        rebuildPicks();
    }
    for (int i = static_cast<int>(picks_.size()) - 1; i >= 0; --i) {
        if (picks_[static_cast<std::size_t>(i)].node->contains(px, py)) {
            return picks_[static_cast<std::size_t>(i)].node;
        }
    }
    return nullptr;
}

void UiDispatcher::rebuildPicks() {
    picks_.clear();
    if (root_ != nullptr) {
        std::vector<UiNode*> roots;
        root_->collectChildren(roots);
        std::vector<UiNode*> stack(roots.rbegin(), roots.rend());
        while (!stack.empty()) {
            UiNode* node = stack.back();
            stack.pop_back();
            if (node == nullptr || !node->visible()) {
                continue;
            }
            if (node->pickable() && node->pw() > 0.0 && node->ph() > 0.0) {
                picks_.push_back(PickItem{node, node->worldZ(),
                                          static_cast<int>(picks_.size())});
            }
            std::vector<UiNode*> kids;
            node->collectChildren(kids);
            for (std::size_t i = kids.size(); i > 0; --i) {
                stack.push_back(kids[i - 1]);
            }
        }
    }
    if (picks_.size() > 1) {
        std::stable_sort(picks_.begin(), picks_.end(),
                         [](const PickItem& a, const PickItem& b) {
                             return a.z < b.z;
                         });
    }
    generation_ = detail::uiPickGeneration();
    pickReady_ = true;
    ++pickRebuilds_;
}

bool UiDispatcher::dispatchNow(Event& ev) {
    ev.window = window_;
    ev.target = nullptr;
    ev.phase = PhaseNone;
    ev.flags &= ~EventHandled;

    if (notifyAll(ev)) {
        return true;
    }
    if (dispatchWindowListeners(ev, PhaseCapture)) {
        return true;
    }
    if (route(ev)) {
        return true;
    }
    return dispatchWindowListeners(ev, PhaseBubble);
}

bool UiDispatcher::dispatchWindowListeners(Event& ev, int phase) {
    if (window_ == nullptr) {
        return false;
    }
    return window_->deliver(ev, phase);
}

void UiDispatcher::updateHover(UiNode* hit, Event& ev) {
    UiNode* old = hover_;
    if (old == hit) {
        return;
    }
    hover_ = hit;
    if (old != nullptr) {
        synthetic(ev, EventType::MouseLeave, old);
    }
    if (hit != nullptr) {
        synthetic(ev, EventType::MouseEnter, hit);
    }
}

void UiDispatcher::updateFocus(UiNode* target, Event& ev) {
    UiNode* old = focus_;
    if (old == target) {
        return;
    }
    focus_ = target;
    if (old != nullptr) {
        synthetic(ev, EventType::FocusOut, old);
    }
    if (target != nullptr) {
        synthetic(ev, EventType::FocusIn, target);
    }
}

void UiDispatcher::synthetic(const Event& source, EventType type,
                             UiNode* target) {
    Event ev = source;
    ev.type = type;
    ev.flags = 0u;
    ev.target = nullptr;
    ev.window = window_;
    (void)dispatchChain(target, ev);
}

bool UiDispatcher::dispatchChain(UiNode* target, Event& ev) {
    if (target == nullptr) {
        return false;
    }

    std::vector<UiNode*> ancestors;
    for (UiNode* node = target->parentNode(); node != nullptr;
         node = node->parentNode()) {
        ancestors.push_back(node);
    }
    for (int i = static_cast<int>(ancestors.size()) - 1; i >= 0; --i) {
        UiNode* node = ancestors[static_cast<std::size_t>(i)];
        if (node->deliver(ev, PhaseCapture) || ev.handled()) {
            return true;
        }
    }

    if (target->deliver(ev, PhaseTarget) || ev.handled()) {
        return true;
    }

    for (UiNode* node = target->parentNode(); node != nullptr;
         node = node->parentNode()) {
        if (node->deliver(ev, PhaseBubble) || ev.handled()) {
            return true;
        }
        if (node == root_) {
            break;
        }
    }
    return false;
}

void UiDispatcher::dispatchPointer(Event& ev) {
    UiNode* hit = pick(ev.px, ev.py);

    switch (ev.type) {
    case EventType::MouseMove:
        updateHover(hit, ev);
        if (pressed_ != nullptr) {
            (void)dispatchChain(pressed_, ev);
        } else if (hit != nullptr) {
            (void)dispatchChain(hit, ev);
        } else {
            (void)dispatchChain(root_, ev);
        }
        break;

    case EventType::MouseDown:
        updateHover(hit, ev);
        updateFocus(hit, ev);
        pressed_ = hit;
        (void)dispatchChain(hit != nullptr ? hit : root_, ev);
        break;

    case EventType::MouseUp:
        if (pressed_ != nullptr) {
            (void)dispatchChain(pressed_, ev);
        } else {
            (void)dispatchChain(hit != nullptr ? hit : root_, ev);
        }
        pressed_ = nullptr;
        updateHover(hit, ev);
        break;

    case EventType::Wheel:
        (void)dispatchChain(hit != nullptr ? hit : root_, ev);
        break;

    default:
        (void)dispatchChain(root_, ev);
        break;
    }
}

void UiDispatcher::dispatchKey(Event& ev) {
    UiNode* target = focus_;
    if (target == nullptr) {
        target = root_;
    }
    (void)dispatchChain(target, ev);
}

bool UiDispatcher::route(Event& ev) {
    switch (ev.type) {
    case EventType::MouseMove:
    case EventType::MouseDown:
    case EventType::MouseUp:
    case EventType::Wheel:
    case EventType::MouseEnter:
    case EventType::MouseLeave:
        dispatchPointer(ev);
        break;

    case EventType::KeyDown:
    case EventType::KeyUp:
    case EventType::Text:
    case EventType::GamepadButtonDown:
    case EventType::GamepadButtonUp:
    case EventType::GamepadAxis:
        dispatchKey(ev);
        break;

    case EventType::FocusOut:
        pressed_ = nullptr;
        (void)dispatchChain(root_, ev);
        break;

    default:
        (void)dispatchChain(root_, ev);
        break;
    }
    return ev.handled();
}

} /* namespace my */
