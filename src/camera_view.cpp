/* ===========================================================================
 * src/camera_view.cpp - 相机显示区域：布局、坐标映射、事件桥与渲染
 * =========================================================================== */
#include "my/camera_view.hpp"

#include "my/dispatcher.hpp"
#include "my/renderer.hpp"
#include "my/window.hpp"
#include "my/window_events.hpp"

#include "my_detail.hpp"

#include <cmath>
#include <vector>

namespace my {

namespace {

const double kCameraViewZ = -1000.0;

bool isPointerEvent(EventType type) {
    return type == EventType::MouseMove || type == EventType::MouseDown ||
           type == EventType::MouseUp || type == EventType::Wheel;
}

bool isForwardedKeyEvent(EventType type) {
    return type == EventType::KeyDown || type == EventType::KeyUp ||
           type == EventType::Text ||
           type == EventType::GamepadButtonDown ||
           type == EventType::GamepadButtonUp ||
           type == EventType::GamepadAxis;
}

double min4(double a, double b, double c, double d) {
    double m = a;
    if (b < m) m = b;
    if (c < m) m = c;
    if (d < m) m = d;
    return m;
}

double max4(double a, double b, double c, double d) {
    double m = a;
    if (b > m) m = b;
    if (c > m) m = c;
    if (d > m) m = d;
    return m;
}

} /* namespace */

CameraView::CameraView(Ui& ui, Camera& camera, World* world,
                       double x, double y, double w, double h)
    : UiWidget(ui, "camera.view"),
      camera_(&camera),
      world_(world),
      worldInput_(nullptr),
      eventFn_(),
      fullscreen_(false),
      focusConnection_(),
      pointerConnection_() {
    setRect(x, y, w, h);
    setAlpha(0.0);
    setPickable(true);
    setZ(kCameraViewZ);

    focusConnection_ = ui.window().events().on<WindowFocusEvent>(
        [this](const WindowFocusEvent& ev) {
            handleWindowFocus(ev.focused);
        });
    pointerConnection_ = ui.window().events().on<WindowPointerEvent>(
        [this](const WindowPointerEvent& ev) {
            handleWindowPointer(ev.entered);
        });
    layout();
}

CameraView::CameraView(Ui& ui, Camera& camera, World* world, bool fullscreen)
    : CameraView(ui, camera, world, 0.0, 0.0, 0.0, 0.0) {
    fullscreen_ = fullscreen;
    refresh();
}

CameraView::~CameraView() {
    focusConnection_.disconnect();
    pointerConnection_.disconnect();
}

void CameraView::setCamera(Camera& camera) {
    camera_ = &camera;
    refresh();
}

void CameraView::setWorld(World* world) {
    world_ = world;
}

void CameraView::setRect(double x, double y, double w, double h) {
    fullscreen_ = false;
    UiNode::setRect(x, y, w, h);
}

void CameraView::setAnchor(double ax, double ay) {
    fullscreen_ = false;
    UiNode::setAnchor(ax, ay);
}

void CameraView::setFullscreen(bool on) {
    fullscreen_ = on;
    refresh();
}

void CameraView::refresh() {
    layout();
}

void CameraView::onLayout() {
    if (!fullscreen_) {
        return;
    }
    const double w = static_cast<double>(ui().window().pixelWidth());
    const double h = static_cast<double>(ui().window().pixelHeight());
    setRectDirect(0.0, 0.0, w, h, 0.0, 0.0);
}

void CameraView::ensureLayout() {
    if (!fullscreen_) {
        return;
    }
    const double w = static_cast<double>(ui().window().pixelWidth());
    const double h = static_cast<double>(ui().window().pixelHeight());
    if (std::fabs(pw() - w) > 0.5 || std::fabs(ph() - h) > 0.5) {
        layout();
    }
}

void CameraView::pixelRect(double* px, double* py, double* pw, double* ph) {
    ensureLayout();
    if (px) *px = this->px();
    if (py) *py = this->py();
    if (pw) *pw = this->pw();
    if (ph) *ph = this->ph();
}

void CameraView::handleWindowFocus(bool focused) {
    if (focused) {
        return;
    }
    Event ev;
    ev.window = &ui().window();
    ev.type = EventType::FocusOut;
    if (eventFn_) {
        Event copy = ev;
        copy.flags = 0u;
        copy.target = nullptr;
        (void)eventFn_(*this, copy);
    } else if (worldInput_ != nullptr) {
        worldInput_->clearPointer();
        worldInput_->setFocus(nullptr);
    }
}

void CameraView::handleWindowPointer(bool entered) {
    if (entered) {
        return;
    }
    Event ev;
    ev.window = &ui().window();
    ev.type = EventType::MouseLeave;
    if (eventFn_) {
        Event copy = ev;
        copy.flags = 0u;
        copy.target = nullptr;
        (void)eventFn_(*this, copy);
    } else if (worldInput_ != nullptr) {
        worldInput_->clearPointer();
    }
}

bool CameraView::forwardWorld(Event& ev, EventType type, bool mapPointer) {
    Event copy = ev;
    copy.type = type;
    copy.flags = ev.flags & EventHasPixel;
    copy.target = nullptr;
    if (mapPointer) {
        pixelToWorld(ev.px, ev.py, &copy.wx, &copy.wy);
    }
    if (eventFn_) {
        return eventFn_(*this, copy);
    }
    if (worldInput_ != nullptr) {
        return worldInput_->dispatchNow(copy);
    }
    return false;
}

bool CameraView::onEvent(Event& ev) {
    const bool hasTarget = static_cast<bool>(eventFn_) || worldInput_ != nullptr;

    if (ev.type == EventType::MouseEnter) {
        if (hasTarget) {
            (void)forwardWorld(ev, EventType::MouseMove, true);
        }
        return true;
    }
    if (ev.type == EventType::MouseLeave) {
        if (eventFn_) {
            (void)forwardWorld(ev, EventType::MouseLeave, false);
        } else if (worldInput_ != nullptr) {
            worldInput_->clearHover();
        }
        return true;
    }
    if (isPointerEvent(ev.type)) {
        if (hasTarget) {
            (void)forwardWorld(ev, ev.type, true);
        }
        return true;
    }
    if (isForwardedKeyEvent(ev.type)) {
        if (hasTarget) {
            return forwardWorld(ev, ev.type, false);
        }
        return false;
    }
    if (ev.type == EventType::FocusOut) {
        if (eventFn_) {
            (void)forwardWorld(ev, ev.type, false);
        } else if (worldInput_ != nullptr) {
            worldInput_->setFocus(nullptr);
        }
    }
    return false;
}

void CameraView::pixelToWorld(double px, double py, double* wx, double* wy) {
    ensureLayout();
    if (pw() <= 0.0 || ph() <= 0.0 || camera_ == nullptr) {
        if (wx) *wx = 0.0;
        if (wy) *wy = 0.0;
        return;
    }
    const double visibleH = camera_->viewHeight();
    const double visibleW = visibleH * pw() / ph();
    const double vx = ((px - this->px()) / pw() - 0.5) * visibleW;
    const double vy = (0.5 - (py - this->py()) / ph()) * visibleH;
    camera_->viewToWorld(vx, vy, wx, wy);
}

void CameraView::worldToPixel(double wx, double wy, double* px, double* py) {
    ensureLayout();
    if (pw() <= 0.0 || ph() <= 0.0 || camera_ == nullptr) {
        if (px) *px = 0.0;
        if (py) *py = 0.0;
        return;
    }
    const double visibleH = camera_->viewHeight();
    const double visibleW = visibleH * pw() / ph();
    double vx = 0.0;
    double vy = 0.0;
    camera_->worldToView(wx, wy, &vx, &vy);
    if (px) *px = this->px() + (vx / visibleW + 0.5) * pw();
    if (py) *py = this->py() + (0.5 - vy / visibleH) * ph();
}

void CameraView::visibleRect(double* x0, double* y0, double* x1, double* y1) {
    ensureLayout();
    double ax = 0.0, ay = 0.0, bx = 0.0, by = 0.0;
    double cx = 0.0, cy = 0.0, dx = 0.0, dy = 0.0;
    pixelToWorld(px(), py(), &ax, &ay);
    pixelToWorld(px() + pw(), py(), &bx, &by);
    pixelToWorld(px(), py() + ph(), &cx, &cy);
    pixelToWorld(px() + pw(), py() + ph(), &dx, &dy);
    if (x0) *x0 = min4(ax, bx, cx, dx);
    if (y0) *y0 = min4(ay, by, cy, dy);
    if (x1) *x1 = max4(ax, bx, cx, dx);
    if (y1) *y1 = max4(ay, by, cy, dy);
}

void CameraView::drawGrid(Renderer& renderer, double spacing,
                          double r, double g, double b, double a) {
    double x0 = 0.0, y0 = 0.0, x1 = 0.0, y1 = 0.0;
    visibleRect(&x0, &y0, &x1, &y1);
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    double step = spacing > 0.0 ? spacing : 1.0;
    while ((x1 - x0) / step > 48.0 || (y1 - y0) / step > 48.0) {
        step *= 2.0;
    }
    std::vector<double> lines;
    lines.reserve(256);
    for (double x = std::floor(x0 / step) * step; x <= x1; x += step) {
        lines.push_back(x);
        lines.push_back(y0);
        lines.push_back(x);
        lines.push_back(y1);
    }
    for (double y = std::floor(y0 / step) * step; y <= y1; y += step) {
        lines.push_back(x0);
        lines.push_back(y);
        lines.push_back(x1);
        lines.push_back(y);
    }
    if (!lines.empty()) {
        renderer.drawLines(lines.data(), static_cast<int>(lines.size() / 2),
                           Color(r, g, b, a));
    }
}

void CameraView::drawAxes(Renderer& renderer) {
    double x0 = 0.0, y0 = 0.0, x1 = 0.0, y1 = 0.0;
    visibleRect(&x0, &y0, &x1, &y1);
    if (y0 <= 0.0 && y1 >= 0.0) {
        const double axis[4] = {x0, 0.0, x1, 0.0};
        renderer.drawLines(axis, 2, Color(0.80, 0.25, 0.25, 1.0));
    }
    if (x0 <= 0.0 && x1 >= 0.0) {
        const double axis[4] = {0.0, y0, 0.0, y1};
        renderer.drawLines(axis, 2, Color(0.25, 0.75, 0.35, 1.0));
    }
}

bool CameraView::beginRender(Renderer& renderer, bool clear) {
    if (camera_ == nullptr) {
        return false;
    }
    refresh();
    return renderer.beginCamera(*camera_, px(), py(), pw(), ph(), clear);
}

int CameraView::drawWorld(Renderer& renderer) {
    if (world_ == nullptr) {
        return 0;
    }
    return renderer.drawWorld(*world_);
}

void CameraView::endRender(Renderer& renderer) {
    renderer.endCamera();
}

int CameraView::draw(Renderer& renderer) {
    if (!beginRender(renderer, true)) {
        return 0;
    }
    const int count = drawWorld(renderer);
    endRender(renderer);
    return count;
}

} /* namespace my */
