/* ===========================================================================
 * src/scene.cpp - 场景上下文
 * =========================================================================== */
#include "my/scene.hpp"

#include "my/input.hpp"
#include "my/window.hpp"

namespace my {

Scene::Scene(Window& window, std::string name, bool uiOnly)
    : EventTarget(std::move(name)),
      window_(&window),
      dispatcher_(window),
      events_(),
      world_(),
      camera_(nullptr),
      ui_(),
      view_(nullptr),
      cameras_(),
      views_(),
      mode_(SceneMode::Normal),
      entered_(false),
      paused_(false),
      updateCount_(0) {
    if (uiOnly) {
        ui_.reset(new Ui(window));
        return;
    }

    world_.reset(new World("world"));
    camera_ = &world_->emplace<Camera>("camera");
    ui_.reset(new Ui(window));

    camera_->setPosition(window.viewWidth() * 0.5,
                         window.viewHeight() * 0.5);
    camera_->setViewHeight(window.viewHeight());
    cameras_.push_back(camera_);

    view_ = &ui_->emplace<CameraView>(*camera_, world_.get(), true);
    views_.push_back(view_);
    view_->setWorldInput(&dispatcher_);
    view_->setEventFn(
        [this](CameraView&, Event& ev) { return dispatch(ev); });
    dispatcher_.setRoot(world_.get());
}

Scene::~Scene() {
    leave();
    view_ = nullptr;
    views_.clear();
    ui_.reset();
    cameras_.clear();
    camera_ = nullptr;
    events_.clear();
    world_.reset();
}

Camera* Scene::createCamera(const std::string& name) {
    if (world_ == nullptr) {
        return nullptr;
    }
    Camera& camera = world_->emplace<Camera>(name);
    if (camera_ != nullptr) {
        camera.setViewHeight(camera_->viewHeight());
        camera.setClearColor(camera_->clearR(), camera_->clearG(),
                             camera_->clearB(), camera_->clearA());
    }
    cameras_.push_back(&camera);
    return &camera;
}

CameraView& Scene::createView(Camera& camera, double x, double y, double w,
                              double h) {
    CameraView& view = ui_->emplace<CameraView>(camera, world_.get(), x, y, w,
                                                h);
    view.setWorldInput(&dispatcher_);
    view.setEventFn(
        [this](CameraView&, Event& ev) { return dispatch(ev); });
    views_.push_back(&view);
    return view;
}

CameraView& Scene::createView(Camera& camera) {
    CameraView& view =
        ui_->emplace<CameraView>(camera, world_.get(), true);
    view.setWorldInput(&dispatcher_);
    view.setEventFn(
        [this](CameraView&, Event& ev) { return dispatch(ev); });
    views_.push_back(&view);
    return view;
}

void Scene::updateCameras(double dt) {
    for (std::size_t i = 0; i < cameras_.size(); ++i) {
        if (cameras_[i] != nullptr) {
            cameras_[i]->update(dt);
        }
    }
}

bool Scene::dispatch(Event& ev) {
    ev.window = window_;
    if (dispatcher_.dispatchNow(ev)) {
        return true;
    }
    /* 场景自身的监听器不在 world 树中，单独在目标阶段调用。 */
    return deliver(ev, PhaseTarget);
}

void Scene::enter() {
    if (entered_) {
        return;
    }
    entered_ = true;
    paused_ = false;
    if (ui_ && window_ != nullptr) {
        window_->uiRoot().attach(*ui_);
    }
    onEnter();
}

void Scene::leave() {
    if (!entered_) {
        return;
    }
    onLeave();
    if (ui_ && window_ != nullptr) {
        window_->uiRoot().detach(*ui_);
    }
    entered_ = false;
    paused_ = false;
}

void Scene::pause() {
    if (!entered_ || paused_) {
        return;
    }
    paused_ = true;
    onPause();
}

void Scene::resume() {
    if (!entered_ || !paused_) {
        return;
    }
    paused_ = false;
    onResume();
}

void Scene::update(double dt) {
    if (!entered_ || paused_) {
        return;
    }
    ++updateCount_;
    onUpdate(dt);
}

void Scene::flush(double dt, Input& input) {
    if (!entered_ || paused_ || world_ == nullptr) {
        return;
    }
    world_->bindInput(&input);
    world_->flush(dt, events_);
}

} /* namespace my */
