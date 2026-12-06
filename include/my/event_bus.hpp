/* ===========================================================================
 * include/my/event_bus.hpp - 类型化玩法事件总线
 *
 * 与输入/UI 的树形 Event 分开：这里只处理“边沿事件”，按 C++ 类型订阅，
 * 不依赖 RTTI，不占用 EventType 的 32 位掩码。
 *
 *   struct Defeated { GameObject* enemy; int score; };
 *   my::Connection c = bus.on<Defeated>([](const Defeated& e) { ... });
 *   bus.emit(Defeated{enemy, 100});
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_EVENT_BUS_HPP
#define MICRO_YOUKAI_MY_EVENT_BUS_HPP

#include "my/event_target.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace my {

namespace detail {

/* 进程内递增的类型 ID；由 event_bus.cpp 提供，避免依赖 RTTI。 */
std::size_t nextEventTypeId();

} /* namespace detail */

/* 每个 C++ 事件类型一个稳定 ID。 */
template <typename T>
std::size_t eventTypeId() {
    static const std::size_t id = detail::nextEventTypeId();
    return id;
}

class EventBus {
public:
    EventBus();
    ~EventBus();

    EventBus(const EventBus&) = delete;
    EventBus& operator=(const EventBus&) = delete;

    template <typename T>
    Connection on(std::function<void(const T&)> handler) {
        const std::size_t id = eventTypeId<T>();
        std::shared_ptr<Slot<T>> slot(new Slot<T>());
        slot->handler = std::move(handler);

        std::shared_ptr<detail::ListenState> state(new detail::ListenState());
        state->detach = [this, id, slot]() {
            if (!slot->alive) {
                return;
            }
            slot->alive = false;
            removeSlot(id, slot);
        };
        slot->state = state;
        slots_[id].push_back(slot);
        return Connection(state);
    }

    template <typename T>
    void emit(const T& event) {
        const std::size_t id = eventTypeId<T>();
        std::unordered_map<std::size_t,
                           std::vector<std::shared_ptr<SlotBase>>>::iterator
            it = slots_.find(id);
        if (it == slots_.end()) {
            return;
        }
        /* 快照：回调中增删订阅不会使本次遍历失效。 */
        std::vector<std::shared_ptr<SlotBase>> snapshot = it->second;
        for (std::size_t i = 0; i < snapshot.size(); ++i) {
            if (!snapshot[i] || !snapshot[i]->alive) {
                continue;
            }
            static_cast<Slot<T>*>(snapshot[i].get())->handler(event);
        }
    }

    /* 摘除全部订阅；之后的 Connection 析构仍然安全。 */
    void clear();

private:
    struct SlotBase {
        std::shared_ptr<detail::ListenState> state;
        bool alive;

        SlotBase() : state(), alive(true) {}
        virtual ~SlotBase() {}
    };

    template <typename T>
    struct Slot : SlotBase {
        std::function<void(const T&)> handler;

        Slot() : handler() {}
    };

    void removeSlot(std::size_t id,
                    const std::shared_ptr<SlotBase>& slot);

    std::unordered_map<std::size_t, std::vector<std::shared_ptr<SlotBase>>>
        slots_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_EVENT_BUS_HPP */
