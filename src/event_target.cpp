/* ===========================================================================
 * src/event_target.cpp - 事件目标、监听器与 RAII 连接
 * =========================================================================== */
#include "my/event_target.hpp"

#include "my_detail.hpp"

#include <algorithm>

namespace my {

namespace {

bool typeInRange(EventType type) {
    return type > EventType::None && type < EventType::Count;
}

} /* namespace */

/* --------------------------------------------------------------------------
 * Connection
 * -------------------------------------------------------------------------- */
Connection::Connection(std::shared_ptr<detail::ListenState> state)
    : state_(std::move(state)) {}

Connection::~Connection() {
    disconnect();
}

Connection::Connection(Connection&& other) noexcept
    : state_(std::move(other.state_)) {}

Connection& Connection::operator=(Connection&& other) noexcept {
    if (this != &other) {
        disconnect();
        state_ = std::move(other.state_);
    }
    return *this;
}

void Connection::disconnect() {
    if (!state_ || !state_->detach) {
        return;
    }
    std::function<void()> detach = std::move(state_->detach);
    state_->detach = nullptr;
    detach();
}

bool Connection::connected() const {
    return state_ && static_cast<bool>(state_->detach);
}

/* --------------------------------------------------------------------------
 * EventTarget
 * -------------------------------------------------------------------------- */
EventTarget::EventTarget(std::string name)
    : name_(std::move(name)), listeners_() {}

EventTarget::~EventTarget() {
    detail::notifyEventTargetGone(this);
    for (std::size_t i = 0; i < listeners_.size(); ++i) {
        if (listeners_[i]) {
            listeners_[i]->detach = nullptr;
        }
    }
    listeners_.clear();
}

EventTarget& EventTarget::setName(std::string name) {
    name_ = std::move(name);
    return *this;
}

bool EventTarget::onEvent(Event& ev) {
    (void)ev;
    return false;
}

Connection EventTarget::makeConnection(std::uint32_t mask, bool capture,
                                       int priority, Handler handler) {
    std::shared_ptr<detail::ListenState> state(new detail::ListenState());
    state->mask = mask;
    state->priority = priority;
    state->capture = capture;
    state->handler = std::move(handler);

    detail::ListenState* raw = state.get();
    state->detach = [this, raw]() { removeListener(raw); };

    std::vector<std::shared_ptr<detail::ListenState>>::iterator it =
        listeners_.begin();
    for (; it != listeners_.end(); ++it) {
        if ((*it)->priority < priority) {
            break;
        }
    }
    listeners_.insert(it, state);
    return Connection(state);
}

Connection EventTarget::listen(EventType type, int priority, Handler handler) {
    return makeConnection(eventMask(type), false, priority, std::move(handler));
}

Connection EventTarget::listen(std::uint32_t mask, int priority,
                               Handler handler) {
    return makeConnection(mask, false, priority, std::move(handler));
}

Connection EventTarget::listenCapture(EventType type, int priority,
                                      Handler handler) {
    return makeConnection(eventMask(type), true, priority, std::move(handler));
}

Connection EventTarget::listenCapture(std::uint32_t mask, int priority,
                                      Handler handler) {
    return makeConnection(mask, true, priority, std::move(handler));
}

void EventTarget::removeListener(detail::ListenState* state) {
    for (std::vector<std::shared_ptr<detail::ListenState>>::iterator it =
             listeners_.begin();
         it != listeners_.end(); ++it) {
        if (it->get() == state) {
            listeners_.erase(it);
            return;
        }
    }
}

bool EventTarget::deliver(Event& ev, int phase) {
    ev.target = this;
    ev.phase = phase;

    bool consumed = false;
    if (phase != PhaseCapture && onEvent(ev)) {
        consumed = true;
    }

    if (!typeInRange(ev.type)) {
        if (consumed) {
            ev.flags |= EventHandled;
        }
        return consumed;
    }

    std::vector<std::shared_ptr<detail::ListenState>> snapshot = listeners_;
    for (std::size_t i = 0; i < snapshot.size(); ++i) {
        const std::shared_ptr<detail::ListenState>& state = snapshot[i];
        if (!state || !state->handler || !state->detach) {
            continue;
        }
        if (phase == PhaseCapture && !state->capture) {
            continue;
        }
        if (phase != PhaseCapture && state->capture) {
            continue;
        }
        if ((state->mask & eventMask(ev.type)) == 0u) {
            continue;
        }
        if (state->handler(ev)) {
            consumed = true;
            break;
        }
    }

    if (consumed) {
        ev.flags |= EventHandled;
    }
    return consumed;
}

} /* namespace my */
