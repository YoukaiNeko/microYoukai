/* ===========================================================================
 * src/event_bus.cpp - 类型化玩法事件总线
 * =========================================================================== */
#include "my/event_bus.hpp"

namespace my {

namespace detail {

namespace {
std::size_t gNextEventTypeId = 1u;
} /* namespace */

std::size_t nextEventTypeId() {
    std::size_t id = gNextEventTypeId++;
    if (gNextEventTypeId == 0u) {
        gNextEventTypeId = 1u;
    }
    return id;
}

} /* namespace detail */

EventBus::EventBus() : slots_() {}

EventBus::~EventBus() {
    clear();
}

void EventBus::clear() {
    for (std::unordered_map<
             std::size_t,
             std::vector<std::shared_ptr<SlotBase>>>::iterator it =
             slots_.begin();
         it != slots_.end(); ++it) {
        for (std::size_t i = 0; i < it->second.size(); ++i) {
            const std::shared_ptr<SlotBase>& slot = it->second[i];
            if (!slot) {
                continue;
            }
            slot->alive = false;
            if (slot->state) {
                slot->state->detach = nullptr;
            }
        }
    }
    slots_.clear();
}

void EventBus::removeSlot(std::size_t id,
                          const std::shared_ptr<SlotBase>& slot) {
    std::unordered_map<std::size_t,
                       std::vector<std::shared_ptr<SlotBase>>>::iterator
        it = slots_.find(id);
    if (it == slots_.end()) {
        return;
    }
    std::vector<std::shared_ptr<SlotBase>>& list = it->second;
    for (std::vector<std::shared_ptr<SlotBase>>::iterator s = list.begin();
         s != list.end(); ++s) {
        if (s->get() == slot.get()) {
            list.erase(s);
            break;
        }
    }
    if (list.empty()) {
        slots_.erase(it);
    }
}

} /* namespace my */
