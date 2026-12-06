/* ===========================================================================
 * include/my/camera_view.hpp - 相机在像素 UI 中的显示区域
 *
 * 持有 Camera/World 的观察指针；场景负责它们的生命周期。
 * 事件桥：UI 像素事件在这里换算成世界坐标并交给场景。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_CAMERA_VIEW_HPP
#define MICRO_YOUKAI_MY_CAMERA_VIEW_HPP

#include "my/camera.hpp"
#include "my/ui.hpp"

#include <functional>

namespace my {

class World;
class Renderer;
class Dispatcher;
class Window;
class CameraView;

using CameraViewEventFn = std::function<bool(CameraView&, Event&)>;

class CameraView : public UiWidget {
public:
    CameraView(Ui& ui, Camera& camera, World* world,
               double x, double y, double w, double h);
    CameraView(Ui& ui, Camera& camera, World* world, bool fullscreen);
    ~CameraView() override;

    Camera* camera() const { return camera_; }
    World* world() const { return world_; }
    void setCamera(Camera& camera);
    void setWorld(World* world);
    void setWorldInput(Dispatcher* dispatcher) { worldInput_ = dispatcher; }

    void setEventFn(CameraViewEventFn fn) { eventFn_ = std::move(fn); }
    const CameraViewEventFn& eventFn() const { return eventFn_; }

    void setRect(double x, double y, double w, double h);
    void setAnchor(double ax, double ay);
    void setFullscreen(bool on);
    bool fullscreen() const { return fullscreen_; }
    void refresh();
    void pixelRect(double* px, double* py, double* pw, double* ph);

    void pixelToWorld(double px, double py, double* wx, double* wy);
    void worldToPixel(double wx, double wy, double* px, double* py);
    void visibleRect(double* x0, double* y0, double* x1, double* y1);

    void drawGrid(Renderer& renderer, double spacing,
                  double r, double g, double b, double a);
    void drawAxes(Renderer& renderer);

    bool beginRender(Renderer& renderer, bool clear);
    int drawWorld(Renderer& renderer);
    void endRender(Renderer& renderer);
    int draw(Renderer& renderer);

    void onLayout() override;
    bool onEvent(Event& ev) override;

private:
    void ensureLayout();
    bool forwardWorld(Event& ev, EventType type, bool mapPointer);
    void handleWindowFocus(bool focused);
    void handleWindowPointer(bool entered);

    Camera* camera_;
    World* world_;
    Dispatcher* worldInput_;
    CameraViewEventFn eventFn_;
    bool fullscreen_;
    Connection focusConnection_;
    Connection pointerConnection_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_CAMERA_VIEW_HPP */
