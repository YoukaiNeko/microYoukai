/* ===========================================================================
 * src/stage.cpp - 场景栈
 * =========================================================================== */
#include "my/stage.hpp"

#include "my/input.hpp"
#include "my/renderer.hpp"
#include "my/window.hpp"

#include <algorithm>

namespace my {

Stage::Stage(Window& window)
    : window_(&window), scenes_(), commands_(), audio_(nullptr),
      applying_(false) {}

Window& Stage::window() const {
    return *window_;
}

Input& Stage::input() const {
    return window_->input();
}

Renderer& Stage::renderer() const {
    return window_->renderer();
}

Stage::~Stage() {
    commands_.clear();
    clearInternal();
}

bool Stage::contains(const Scene* scene) const {
    if (scene == nullptr) {
        return false;
    }
    for (std::size_t i = 0; i < scenes_.size(); ++i) {
        if (scenes_[i].get() == scene) {
            return true;
        }
    }
    for (std::size_t i = 0; i < commands_.size(); ++i) {
        if (commands_[i].op != CommandOp::Pop &&
            commands_[i].scene.get() == scene) {
            return true;
        }
    }
    return false;
}

int Stage::effectiveCount() const {
    int count = static_cast<int>(scenes_.size());
    for (std::size_t i = 0; i < commands_.size(); ++i) {
        switch (commands_[i].op) {
        case CommandOp::Push:
            ++count;
            break;
        case CommandOp::Pop:
            --count;
            break;
        case CommandOp::Replace:
            count = 1;
            break;
        }
    }
    return count > 0 ? count : 0;
}

bool Stage::push(std::unique_ptr<Scene> scene, SceneMode mode) {
    if (!scene) {
        return false;
    }
    if (mode != SceneMode::Additive && mode != SceneMode::Modal) {
        return false;
    }
    if (contains(scene.get())) {
        return false;
    }
    Command command;
    command.op = CommandOp::Push;
    command.scene = std::move(scene);
    command.mode = mode;
    commands_.push_back(std::move(command));
    return true;
}

bool Stage::pop() {
    if (effectiveCount() <= 1) {
        return false;
    }
    Command command;
    command.op = CommandOp::Pop;
    command.mode = SceneMode::Normal;
    commands_.push_back(std::move(command));
    return true;
}

bool Stage::replace(std::unique_ptr<Scene> scene) {
    if (!scene) {
        return false;
    }
    if (contains(scene.get())) {
        return false;
    }
    Command command;
    command.op = CommandOp::Replace;
    command.scene = std::move(scene);
    command.mode = SceneMode::Normal;
    commands_.push_back(std::move(command));
    return true;
}

bool Stage::pushInternal(std::unique_ptr<Scene> scene, SceneMode mode) {
    if (!scene) {
        return false;
    }
    scene->setMode(mode);
    Scene* raw = scene.get();
    scenes_.push_back(std::move(scene));
    raw->enter();
    refresh();
    return true;
}

void Stage::popInternal() {
    if (scenes_.empty()) {
        return;
    }
    std::unique_ptr<Scene> top = std::move(scenes_.back());
    scenes_.pop_back();
    top->leave();
    top.reset();
    refresh();
}

void Stage::clearInternal() {
    while (!scenes_.empty()) {
        std::unique_ptr<Scene> top = std::move(scenes_.back());
        scenes_.pop_back();
        top->leave();
        top.reset();
    }
}

int Stage::topModalIndex() const {
    for (int i = static_cast<int>(scenes_.size()) - 1; i >= 0; --i) {
        if (scenes_[static_cast<std::size_t>(i)]->mode() ==
            SceneMode::Modal) {
            return i;
        }
    }
    return -1;
}

void Stage::refresh() {
    const int modal = topModalIndex();
    for (int i = 0; i < static_cast<int>(scenes_.size()); ++i) {
        Scene* scene = scenes_[static_cast<std::size_t>(i)].get();
        if (i < modal) {
            scene->pause();
            scene->dispatcher().clearPointer();
            scene->dispatcher().setFocus(nullptr);
        } else {
            scene->resume();
        }
        if (scene->ui() != nullptr) {
            scene->ui()->setZ(1000.0 + static_cast<double>(i) * 100.0);
        }
    }
}

void Stage::apply() {
    if (applying_) {
        return;
    }
    if (commands_.empty()) {
        return;
    }
    applying_ = true;
    std::vector<Command> commands;
    commands.swap(commands_);

    for (std::size_t i = 0; i < commands.size(); ++i) {
        Command& command = commands[i];
        switch (command.op) {
        case CommandOp::Push:
            (void)pushInternal(std::move(command.scene), command.mode);
            break;

        case CommandOp::Pop:
            popInternal();
            break;

        case CommandOp::Replace:
            clearInternal();
            (void)pushInternal(std::move(command.scene), SceneMode::Normal);
            break;
        }
    }
    applying_ = false;
}

Scene* Stage::at(int index) {
    if (index < 0 || index >= static_cast<int>(scenes_.size())) {
        return nullptr;
    }
    return scenes_[static_cast<std::size_t>(index)].get();
}

Scene* Stage::top() {
    return scenes_.empty() ? nullptr : scenes_.back().get();
}

Scene* Stage::bottom() {
    return scenes_.empty() ? nullptr : scenes_.front().get();
}

} /* namespace my */
