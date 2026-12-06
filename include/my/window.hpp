/* ===========================================================================
 * include/my/window.hpp - SDL 窗口、GL 上下文、输入泵与私有 UI 根
 *
 * 通过 Window::create 创建；实现细节隐藏在 pimpl 中，公共头文件不依赖 SDL。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_WINDOW_HPP
#define MICRO_YOUKAI_MY_WINDOW_HPP

#include "my/event_target.hpp"

#include <memory>
#include <string>

namespace my {

class Ui;
class UiDispatcher;

class Window : public EventTarget {
public:
    static std::unique_ptr<Window> create(const std::string& title,
                                          int pixelWidth, int pixelHeight);
    ~Window() override;

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    int pump();
    bool shouldClose() const { return closeRequested_; }
    void requestClose() { closeRequested_ = true; }

    bool makeCurrent();
    void present();
    bool setFullscreen(bool on);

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
    int msaaSamples_;
    bool vsync_;
    int gamepadCount_;

    std::unique_ptr<Impl> impl_;
    std::unique_ptr<Ui> uiRoot_;
    std::unique_ptr<UiDispatcher> uiDispatcher_;
    Connection defaultConnection_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_WINDOW_HPP */
