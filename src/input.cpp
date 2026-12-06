/* ===========================================================================
 * src/input.cpp - 输入映射
 * =========================================================================== */
#include "my/input.hpp"

#include "my/dispatcher.hpp"
#include "my/event_bus.hpp"
#include "my/window.hpp"
#include "my/window_events.hpp"

#include <SDL2/SDL.h>

#include <algorithm>
#include <cmath>

namespace my {

namespace {
const std::size_t kMaxActions = 32;
const std::size_t kMaxBindings = 64;

int scancodeForKey(int key) {
    if (key == 0) {
        return 0;
    }
    return static_cast<int>(SDL_GetScancodeFromKey(key));
}

bool held(const std::vector<int>& keys, const std::vector<int>& scancodes,
          int key, int scancode) {
    if (key != 0 && std::find(keys.begin(), keys.end(), key) != keys.end()) {
        return true;
    }
    return scancode != 0 &&
           std::find(scancodes.begin(), scancodes.end(), scancode) !=
               scancodes.end();
}

} /* namespace */

Input::Input()
    : actions_(), bindings_(), keys_(), scancodes_(), mouse_(),
      gamepadButtons_(), gamepadAxes_(), deadzone_(0.2), eventBus_(nullptr),
      windowConnections_(), windowEventsAttached_(false) {
    for (int i = 0; i < 8; ++i) {
        mouse_[i] = false;
    }
    for (int i = 0; i < 32; ++i) {
        gamepadButtons_[i] = false;
    }
    for (int i = 0; i < 8; ++i) {
        gamepadAxes_[i] = 0.0;
    }
}

Input::~Input() {
    detach();
}

int Input::findAction(const std::string& name) const {
    for (std::size_t i = 0; i < actions_.size(); ++i) {
        if (actions_[i].name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int Input::ensureAction(const std::string& name) {
    const int id = findAction(name);
    if (id >= 0) {
        return id;
    }
    if (actions_.size() >= kMaxActions) {
        return -1;
    }
    Action action;
    action.name = name;
    actions_.push_back(action);
    return static_cast<int>(actions_.size()) - 1;
}

bool Input::addBinding(int action, BindKind kind, int code, int negative,
                       int positive, bool invert) {
    if (bindings_.size() >= kMaxBindings) {
        return false;
    }
    Binding binding;
    binding.action = action;
    binding.kind = kind;
    binding.code = code;
    binding.negative = negative;
    binding.positive = positive;
    binding.codeScan = scancodeForKey(code);
    binding.negativeScan = scancodeForKey(negative);
    binding.positiveScan = scancodeForKey(positive);
    binding.invert = invert;
    bindings_.push_back(binding);
    recompute();
    return true;
}

bool Input::bindKey(const std::string& action, int key) {
    const int id = ensureAction(action);
    return id >= 0 && addBinding(id, BindKind::Key, key, 0, 0, false);
}

bool Input::bindKeyPair(const std::string& action, int negative, int positive) {
    const int id = ensureAction(action);
    return id >= 0 &&
           addBinding(id, BindKind::Axis, 0, negative, positive, false);
}

bool Input::bindMouse(const std::string& action, int button) {
    const int id = ensureAction(action);
    return id >= 0 && addBinding(id, BindKind::Mouse, button, 0, 0, false);
}

bool Input::bindGamepadButton(const std::string& action, int button) {
    const int id = ensureAction(action);
    return id >= 0 &&
           addBinding(id, BindKind::GamepadButton, button, 0, 0, false);
}

bool Input::bindGamepadAxis(const std::string& action, int axis,
                            bool invert) {
    const int id = ensureAction(action);
    return id >= 0 &&
           addBinding(id, BindKind::GamepadAxis, axis, 0, 0, invert);
}

namespace {

double applyDeadzone(double value, double deadzone) {
    if (deadzone < 0.0) {
        deadzone = 0.0;
    }
    if (deadzone >= 1.0) {
        return 0.0;
    }
    if (std::fabs(value) <= deadzone) {
        return 0.0;
    }
    double magnitude = (std::fabs(value) - deadzone) / (1.0 - deadzone);
    if (magnitude > 1.0) {
        magnitude = 1.0;
    }
    return value < 0.0 ? -magnitude : magnitude;
}

} /* namespace */

void Input::handleEvent(const Event& ev) {
    bool changed = false;

    switch (ev.type) {
    case EventType::KeyDown:
        if (ev.key != 0 &&
            std::find(keys_.begin(), keys_.end(), ev.key) == keys_.end()) {
            keys_.push_back(ev.key);
            changed = true;
        }
        if (ev.scancode != 0 &&
            std::find(scancodes_.begin(), scancodes_.end(), ev.scancode) ==
                scancodes_.end()) {
            scancodes_.push_back(ev.scancode);
            changed = true;
        }
        break;

    case EventType::KeyUp: {
        std::vector<int>::iterator it =
            std::find(keys_.begin(), keys_.end(), ev.key);
        if (it != keys_.end()) {
            keys_.erase(it);
            changed = true;
        }
        std::vector<int>::iterator scan =
            std::find(scancodes_.begin(), scancodes_.end(), ev.scancode);
        if (scan != scancodes_.end()) {
            scancodes_.erase(scan);
            changed = true;
        }
        break;
    }

    case EventType::MouseDown:
        if (ev.button >= 0 && ev.button < 8) {
            mouse_[ev.button] = true;
            changed = true;
        }
        break;

    case EventType::MouseUp:
        if (ev.button >= 0 && ev.button < 8) {
            mouse_[ev.button] = false;
            changed = true;
        }
        break;

    case EventType::GamepadButtonDown:
    case EventType::GamepadButtonUp:
        if (ev.gamepadButton >= 0 && ev.gamepadButton < 32) {
            gamepadButtons_[ev.gamepadButton] =
                ev.type == EventType::GamepadButtonDown;
            changed = true;
        }
        break;

    case EventType::GamepadAxis:
        if (ev.gamepadAxis >= 0 && ev.gamepadAxis < 8) {
            double value = ev.gamepadValue;
            if (value < -1.0) value = -1.0;
            if (value > 1.0) value = 1.0;
            gamepadAxes_[ev.gamepadAxis] = value;
            changed = true;
        }
        break;

    default:
        break;
    }

    if (changed) {
        recompute();
    }
}

bool Input::down(const std::string& action) const {
    const int id = findAction(action);
    return id >= 0 && actions_[static_cast<std::size_t>(id)].down;
}

bool Input::pressed(const std::string& action) const {
    const int id = findAction(action);
    return id >= 0 && actions_[static_cast<std::size_t>(id)].pressed;
}

bool Input::released(const std::string& action) const {
    const int id = findAction(action);
    return id >= 0 && actions_[static_cast<std::size_t>(id)].released;
}

double Input::axis(const std::string& action) const {
    const int id = findAction(action);
    if (id < 0) {
        return 0.0;
    }
    double value = 0.0;
    for (std::size_t i = 0; i < bindings_.size(); ++i) {
        const Binding& binding = bindings_[i];
        if (binding.action != id) {
            continue;
        }
        switch (binding.kind) {
        case BindKind::Axis:
            if (held(keys_, scancodes_, binding.positive,
                     binding.positiveScan)) {
                value += 1.0;
            }
            if (held(keys_, scancodes_, binding.negative,
                     binding.negativeScan)) {
                value -= 1.0;
            }
            break;
        case BindKind::Key:
            if (held(keys_, scancodes_, binding.code, binding.codeScan)) {
                value += 1.0;
            }
            break;
        case BindKind::Mouse:
            if (binding.code >= 0 && binding.code < 8 &&
                mouse_[binding.code]) {
                value += 1.0;
            }
            break;
        case BindKind::GamepadButton:
            if (binding.code >= 0 && binding.code < 32 &&
                gamepadButtons_[binding.code]) {
                value += 1.0;
            }
            break;
        case BindKind::GamepadAxis:
            if (binding.code >= 0 && binding.code < 8) {
                const double raw =
                    applyDeadzone(gamepadAxes_[binding.code], deadzone_);
                value += binding.invert ? -raw : raw;
            }
            break;
        }
    }
    if (value < -1.0) value = -1.0;
    if (value > 1.0) value = 1.0;
    return value;
}

Vec2 Input::getVector(const std::string& left, const std::string& right,
                      const std::string& up,
                      const std::string& down) const {
    Vec2 result(axis(right) - axis(left), axis(up) - axis(down));
    const double lengthSquared = result.lengthSquared();
    if (lengthSquared > 1.0) {
        const double scale = 1.0 / std::sqrt(lengthSquared);
        result.x *= scale;
        result.y *= scale;
    }
    return result;
}

void Input::beginFrame() {
    for (std::size_t i = 0; i < actions_.size(); ++i) {
        actions_[i].pressed = false;
        actions_[i].released = false;
    }
}

void Input::setDeadzone(double deadzone) {
    if (deadzone < 0.0) deadzone = 0.0;
    if (deadzone > 0.9) deadzone = 0.9;
    deadzone_ = deadzone;
    recompute();
}

Connection Input::attach(UiDispatcher& dispatcher) {
    if (dispatcher.window_ != nullptr) {
        attachWindowEvents(*dispatcher.window_);
    }
    return dispatcher.addNotifier(
        100, [this](Event& ev) {
            handleEvent(ev);
            return false;
        });
}

Connection Input::attach(Window& window) {
    return attach(window.uiDispatcher());
}

void Input::detach() {
    windowConnections_.clear();
    windowEventsAttached_ = false;
}

void Input::attachWindowEvents(Window& window) {
    if (windowEventsAttached_) {
        return;
    }
    windowEventsAttached_ = true;
    windowConnections_.push_back(window.events().on<WindowFocusEvent>(
        [this](const WindowFocusEvent& ev) {
            if (!ev.focused) {
                clearAll();
            }
        }));
    windowConnections_.push_back(window.events().on<WindowPointerEvent>(
        [this](const WindowPointerEvent& ev) {
            if (!ev.entered) {
                clearMouse();
            }
        }));
    windowConnections_.push_back(window.events().on<GamepadConnectionEvent>(
        [this](const GamepadConnectionEvent& ev) {
            if (!ev.connected) {
                clearGamepad();
            }
        }));
}

void Input::clearAll() {
    keys_.clear();
    scancodes_.clear();
    for (int i = 0; i < 8; ++i) {
        mouse_[i] = false;
    }
    for (int i = 0; i < 32; ++i) {
        gamepadButtons_[i] = false;
    }
    for (int i = 0; i < 8; ++i) {
        gamepadAxes_[i] = 0.0;
    }
    recompute();
}

void Input::clearMouse() {
    for (int i = 0; i < 8; ++i) {
        mouse_[i] = false;
    }
    recompute();
}

void Input::clearGamepad() {
    for (int i = 0; i < 32; ++i) {
        gamepadButtons_[i] = false;
    }
    for (int i = 0; i < 8; ++i) {
        gamepadAxes_[i] = 0.0;
    }
    recompute();
}

void Input::recompute() {
    for (std::size_t i = 0; i < actions_.size(); ++i) {
        Action& action = actions_[i];
        bool down = false;
        for (std::size_t j = 0; j < bindings_.size(); ++j) {
            const Binding& binding = bindings_[j];
            if (binding.action != static_cast<int>(i)) {
                continue;
            }
            bool active = false;
            switch (binding.kind) {
            case BindKind::Key:
                active = held(keys_, scancodes_, binding.code,
                              binding.codeScan);
                break;
            case BindKind::Mouse:
                active = binding.code >= 0 && binding.code < 8 &&
                         mouse_[binding.code];
                break;
            case BindKind::Axis:
                active = held(keys_, scancodes_, binding.negative,
                              binding.negativeScan) ||
                         held(keys_, scancodes_, binding.positive,
                              binding.positiveScan);
                break;
            case BindKind::GamepadButton:
                active = binding.code >= 0 && binding.code < 32 &&
                         gamepadButtons_[binding.code];
                break;
            case BindKind::GamepadAxis:
                active = binding.code >= 0 && binding.code < 8 &&
                         std::fabs(gamepadAxes_[binding.code]) > deadzone_;
                break;
            }
            if (active) {
                down = true;
                break;
            }
        }
        const bool wasDown = action.down;
        action.down = down;
        if (!wasDown && down) {
            action.pressed = true;
            emitAction(static_cast<int>(i), true);
        }
        if (wasDown && !down) {
            action.released = true;
            emitAction(static_cast<int>(i), false);
        }
    }
}

void Input::emitAction(int action, bool pressed) {
    if (eventBus_ == nullptr || action < 0 ||
        action >= static_cast<int>(actions_.size())) {
        return;
    }
    ActionEvent ev;
    ev.action = action;
    ev.name = actions_[static_cast<std::size_t>(action)].name.c_str();
    ev.pressed = pressed;
    ev.released = !pressed;
    ev.value = pressed ? axis(ev.name) : 0.0;
    eventBus_->emit(ev);
}

int Input::actionId(const std::string& name) const {
    return findAction(name);
}

int Input::actionCount() const {
    return static_cast<int>(actions_.size());
}

const char* Input::actionName(int index) const {
    if (index < 0 || index >= static_cast<int>(actions_.size())) {
        return nullptr;
    }
    return actions_[static_cast<std::size_t>(index)].name.c_str();
}

} /* namespace my */
