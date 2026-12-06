/* ===========================================================================
 * include/my/scene.hpp - 场景上下文（世界 + UI 层 + 相机 + 显示区域）
 *
 * 场景拥有 world/ui/camera；Stage 以 unique_ptr<Scene> 拥有场景。
 * 用户通过继承 Scene 并覆写 onEnter/onUpdate 等钩子实现玩法。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_SCENE_HPP
#define MICRO_YOUKAI_MY_SCENE_HPP

#include "my/camera.hpp"
#include "my/camera_view.hpp"
#include "my/dispatcher.hpp"
#include "my/event_bus.hpp"
#include "my/event_target.hpp"
#include "my/ui.hpp"

#include <memory>
#include <string>
#include <vector>

namespace my {

class Window;
class World;
class CameraView;
class Input;

enum class SceneMode : int {
    Normal = 0,
    Additive = 1,
    Modal = 2
};

class Scene : public EventTarget {
public:
    /* uiOnly = true 时 world/camera/view 为 null，适合 modal 对话框。 */
    Scene(Window& window, std::string name, bool uiOnly = false);
    ~Scene() override;

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    Window& window() const { return *window_; }
    World* world() const { return world_.get(); }
    Ui* ui() const { return ui_.get(); }

    /* 默认相机是 world 下的普通 GameObject；场景可以有多个相机。 */
    Camera* camera() const { return camera_; }
    CameraView* view() const { return view_; }
    const std::vector<CameraView*>& views() const { return views_; }
    Dispatcher& dispatcher() { return dispatcher_; }

    /* 场景级通用服务。 */
    EventBus& events() { return events_; }
    const EventBus& events() const { return events_; }

    /* 在 world 下新建相机；调用者只持有观察指针，world 拥有它。
     * uiOnly 场景没有 world，返回 nullptr。 */
    Camera* createCamera(const std::string& name = "camera");

    /* 在场景 UI 层新建一个相机显示区域；UI 层拥有它。 */
    CameraView& createView(Camera& camera, double x, double y, double w,
                           double h);
    CameraView& createView(Camera& camera);

    /* 更新场景内所有相机（follow/zoom/bounds）。 */
    void updateCameras(double dt);

    bool dispatch(Event& ev);

    SceneMode mode() const { return mode_; }
    void setMode(SceneMode mode) { mode_ = mode; }

    bool entered() const { return entered_; }
    bool paused() const { return paused_; }
    bool active() const { return entered_ && !paused_; }
    unsigned long updateCount() const { return updateCount_; }

    void update(double dt);

    /* 遍历 world 树，对每个启用的 GameObject 调用 onFlush。 */
    void flush(double dt, Input& input);

    virtual void onEnter() {}
    virtual void onLeave() {}
    virtual void onPause() {}
    virtual void onResume() {}
    virtual void onUpdate(double dt) { (void)dt; }

private:
    friend class Stage;

    void enter();
    void leave();
    void pause();
    void resume();

    Window* window_;
    Dispatcher dispatcher_;
    EventBus events_;
    std::unique_ptr<World> world_;
    Camera* camera_;
    std::shared_ptr<Ui> ui_;
    CameraView* view_;
    std::vector<Camera*> cameras_;
    std::vector<CameraView*> views_;
    SceneMode mode_;
    bool entered_;
    bool paused_;
    unsigned long updateCount_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_SCENE_HPP */
