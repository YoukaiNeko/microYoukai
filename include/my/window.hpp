/* ===========================================================================
 * include/my/window.hpp - SDL 窗口、GL 上下文、渲染器、输入泵与私有 UI 根
 *
 * 通过 Window::create 创建；Renderer 与 Input 由 Window 自动创建并绑定，
 * 用户通过 window.renderer() / window.input() 使用。实现细节隐藏在 pimpl 中，
 * 公共头文件不依赖 SDL。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_WINDOW_HPP
#define MICRO_YOUKAI_MY_WINDOW_HPP

#include "my/event_bus.hpp"
#include "my/event_target.hpp"
#include "my/window_events.hpp"

#include <memory>
#include <string>

namespace my {

class Ui;
class UiDispatcher;
class Renderer;
class Input;

class Window : public EventTarget {
public:
    static std::unique_ptr<Window> create(const std::string& title,
                                          int pixelWidth, int pixelHeight);
    ~Window() override;

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    int pump();

    /* 关闭请求是一个边沿事件：SDL_QUIT 与 WINDOWEVENT_CLOSE（标题栏 X、
     * Alt+F4）都归一化为同一个 WindowCloseEvent。默认 accepted == true，
     * 因此收到事件后 shouldClose() 变为 true；订阅者可以把它设为 false
     * 来取消关闭（例如先弹出保存对话框）。 */
    bool shouldClose() const { return closeRequested_; }
    void requestClose();
    void cancelClose() { closeRequested_ = false; }

    /* 窗口生命周期边沿事件；当前状态用 focused()/pointerInside() 轮询。 */
    EventBus& events() { return events_; }
    const EventBus& events() const { return events_; }
    bool focused() const { return focused_; }
    bool pointerInside() const { return pointerInside_; }

    bool makeCurrent();
    void present();
    bool setFullscreen(bool on);

    /* Window 自动创建并持有渲染器和输入服务；它们与窗口同生命周期。 */
    Renderer& renderer() const;
    Input& input() const;

    int pixelWidth() const { return pixelWidth_; }
    int pixelHeight() const { return pixelHeight_; }
    double viewWidth() const { return viewWidth_; }
    double viewHeight() const;
    void setViewWidth(double metres);

    int msaaSamples() const { return msaaSamples_; }
    bool vsync() const { return vsync_; }

    /* IME/文本输入默认关闭，避免输入法吞掉 WASD 等游戏按键。
     * 需要输入文字的控件应先 setTextInputEnabled(true)，用完后关闭。 */
    bool setTextInputEnabled(bool enabled);
    bool textInputEnabled() const;

    int gamepadCount() const { return gamepadCount_; }
    std::string gamepadName(int slot) const;

    double ppm() const;
    void pixelToWorld(int px, int py, double* wx, double* wy) const;
    void worldToPixel(double wx, double wy, int* px, int* py) const;

    Ui& uiRoot() const;
    UiDispatcher& uiDispatcher() const;

    const std::string& title() const { return title_; }

private:
    struct Impl;

    Window(std::string title, int pixelWidth, int pixelHeight);

    bool initialize();
    void shutdown();
    void refreshView(int width, int height);
    void cloneEvent(Event& out, EventType type) const;

    std::string title_;
    int pixelWidth_;
    int pixelHeight_;
    double viewWidth_;
    bool fullscreen_;
    bool closeRequested_;
    bool focused_;
    bool pointerInside_;
    int msaaSamples_;
    bool vsync_;
    int gamepadCount_;

    std::unique_ptr<Impl> impl_;
    std::unique_ptr<Ui> uiRoot_;
    EventBus events_;
    std::unique_ptr<UiDispatcher> uiDispatcher_;
    std::unique_ptr<Renderer> renderer_;
    std::unique_ptr<Input> input_;
    Connection inputConnection_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_WINDOW_HPP */
