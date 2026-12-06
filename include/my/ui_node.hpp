/* ===========================================================================
 * include/my/ui_node.hpp - 像素空间 UI 树节点
 *
 * rect 相对父节点可用区域；px/py/pw/ph 是布局后的窗口绝对像素矩形。
 * 所有权：子节点由父节点以 unique_ptr 独占。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_UI_NODE_HPP
#define MICRO_YOUKAI_MY_UI_NODE_HPP

#include "my/event_target.hpp"
#include "my/types.hpp"

#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace my {

class UiNode : public EventTarget {
public:
    explicit UiNode(std::string name = "node");

    UiNode(const UiNode&) = delete;
    UiNode& operator=(const UiNode&) = delete;

    /* ------------------------------------------------------------------
     * UI 树
     * ------------------------------------------------------------------ */
    UiNode& addChild(std::unique_ptr<UiNode> child);
    std::unique_ptr<UiNode> detachChild(UiNode& child);

    const std::vector<std::unique_ptr<UiNode>>& children() const {
        return children_;
    }
    std::vector<std::unique_ptr<UiNode>>& children() { return children_; }

    UiNode* parentNode() const { return parentNode_; }

    /* 根 UI 层可以在这里叠加不拥有所有权的场景层。 */
    virtual void collectChildren(std::vector<UiNode*>& out) const;

    template <typename T, typename... Args>
    T& emplace(Args&&... args) {
        static_assert(std::is_base_of<UiNode, T>::value,
                      "UiNode::emplace requires a UiNode-derived type");
        std::unique_ptr<T> child(new T(std::forward<Args>(args)...));
        T& ref = *child;
        addChild(std::move(child));
        return ref;
    }

    /* ------------------------------------------------------------------
     * 布局与属性
     * ------------------------------------------------------------------ */
    UiNode& setRect(double x, double y, double w, double h);
    UiNode& setRect(const UiRect& rect);
    UiNode& setPosition(double x, double y);
    UiNode& setSize(double w, double h);
    UiNode& setAnchor(double ax, double ay);
    UiNode& setZ(double z);
    UiNode& setVisible(bool visible);
    UiNode& setPickable(bool pickable);

    const UiRect& rect() const { return rect_; }
    UiRect absoluteRect() const;
    double px() const { return px_; }
    double py() const { return py_; }
    double pw() const { return pw_; }
    double ph() const { return ph_; }
    double z() const { return z_; }
    double worldZ() const { return worldZ_; }
    bool visible() const { return visible_; }
    bool pickable() const { return pickable_; }

    UiNode& setTexture(std::shared_ptr<Texture> texture);
    const std::shared_ptr<Texture>& texture() const { return render_.texture; }
    UiNode& setColor(double r, double g, double b, double a);
    UiNode& setColor(const Color& color);
    UiNode& setAlpha(double alpha);
    UiNode& setUv(double u0, double v0, double u1, double v1);
    UiNode& setFlip(bool flipX, bool flipY);

    RenderProps& renderProps() { return render_; }
    const RenderProps& renderProps() const { return render_; }

    bool contains(double px, double py) const;

    /* 深度优先布局：自身 onLayout -> 绝对矩形 -> 子节点。 */
    void layout();
    void layoutChildren();

    virtual void onLayout() {}
    bool onEvent(Event& ev) override;

protected:
    void setParentNode(UiNode* parent) { parentNode_ = parent; }

    /* 布局实现内部使用：直接写入相对/绝对矩形，不触发递归布局。 */
    void setRectDirect(double x, double y, double w, double h,
                       double ax, double ay);
    void setAbsoluteRect(double x, double y, double w, double h);

    std::vector<std::unique_ptr<UiNode>> children_;

private:
    UiRect rect_;
    double px_, py_, pw_, ph_;
    double z_;
    double worldZ_;
    RenderProps render_;
    bool visible_;
    bool pickable_;
    UiNode* parentNode_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_UI_NODE_HPP */
