/* ===========================================================================
 * include/my/ui.hpp - 像素 UI 层、控件基类与面板
 *
 * Ui 既可以是窗口私有根，也可以是场景层；根不拥有场景层，只保存观察指针。
 * UiWidget 是带 sync 回调的控件基类。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_UI_HPP
#define MICRO_YOUKAI_MY_UI_HPP

#include "my/ui_node.hpp"

#include <string>

namespace my {

class Window;

class Ui : public UiNode {
public:
    explicit Ui(Window& window);
    ~Ui() override;

    Window& window() const { return *window_; }
    bool attached() const { return attached_; }

    /* 仅根 UI 可 attach/detach 场景层。层仍由调用者（通常 Scene）持有。 */
    bool attach(Ui& layer);
    bool detach(Ui& layer);

    /* 布局整棵 UI 树（窗口根或单个场景层均可）。 */
    void update();

    void collectChildren(std::vector<UiNode*>& out) const override;
    void onLayout() override;

    /* 创建控件并把 Ui& 作为构造首参注入。 */
    template <typename T, typename... Args>
    T& emplace(Args&&... args) {
        static_assert(std::is_base_of<UiNode, T>::value,
                      "Ui::emplace requires a UiNode-derived type");
        std::unique_ptr<T> child(new T(*this, std::forward<Args>(args)...));
        T& ref = *child;
        UiNode::addChild(std::move(child));
        return ref;
    }

private:
    bool isRoot() const { return parentNode() == nullptr; }
    void fillWindow();

    Window* window_;
    bool attached_;
    std::vector<Ui*> layers_;
};

class UiWidget : public UiNode {
public:
    UiWidget(Ui& ui, std::string name);

    Ui& ui() const { return *ui_; }

    /* 重新同步尺寸并布局。 */
    void refresh();

    virtual void sync() {}

    void onLayout() override;

private:
    Ui* ui_;
};

class UiPanel : public UiWidget {
public:
    UiPanel(Ui& ui, double x, double y, double w, double h,
            double r, double g, double b, double a);

    void setColor(double r, double g, double b, double a);
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_UI_HPP */
