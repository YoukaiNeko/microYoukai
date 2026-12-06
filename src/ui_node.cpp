/* ===========================================================================
 * src/ui_node.cpp - 像素 UI 节点的树、布局与属性
 * =========================================================================== */
#include "my/ui_node.hpp"

#include "my/event.hpp"
#include "my/texture.hpp"

#include "my_detail.hpp"

#include <cassert>
#include <cmath>

namespace my {

namespace detail {

unsigned int gUiPickGeneration = 1u;

void invalidateUiPick() {
    ++gUiPickGeneration;
    if (gUiPickGeneration == 0u) {
        gUiPickGeneration = 1u;
    }
}

unsigned int uiPickGeneration() {
    return gUiPickGeneration;
}

} /* namespace detail */

namespace {

double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

} /* namespace */

UiNode::UiNode(std::string name)
    : EventTarget(std::move(name)),
      children_(),
      rect_(),
      px_(0.0), py_(0.0), pw_(0.0), ph_(0.0),
      z_(0.0), worldZ_(0.0),
      render_(),
      visible_(true), pickable_(true),
      parentNode_(nullptr) {}

UiNode& UiNode::addChild(std::unique_ptr<UiNode> child) {
    assert(child != nullptr);
    assert(child.get() != this);
    assert(child->parentNode() == nullptr);
    if (!child || child.get() == this || child->parentNode() != nullptr) {
        return *this;
    }
    UiNode* raw = child.get();
    raw->setParentNode(this);
    children_.push_back(std::move(child));
    detail::invalidateUiPick();
    raw->layout();
    return *raw;
}

std::unique_ptr<UiNode> UiNode::detachChild(UiNode& child) {
    for (std::vector<std::unique_ptr<UiNode>>::iterator it = children_.begin();
         it != children_.end(); ++it) {
        if (it->get() == &child) {
            std::unique_ptr<UiNode> out = std::move(*it);
            children_.erase(it);
            out->setParentNode(nullptr);
            detail::invalidateUiPick();
            return out;
        }
    }
    return std::unique_ptr<UiNode>();
}

void UiNode::collectChildren(std::vector<UiNode*>& out) const {
    for (std::size_t i = 0; i < children_.size(); ++i) {
        out.push_back(children_[i].get());
    }
}

UiNode& UiNode::setRect(double x, double y, double w, double h) {
    rect_.x = x;
    rect_.y = y;
    rect_.w = w;
    rect_.h = h;
    rect_.ax = 0.0;
    rect_.ay = 0.0;
    detail::invalidateUiPick();
    layout();
    return *this;
}

UiNode& UiNode::setRect(const UiRect& rect) {
    rect_ = rect;
    detail::invalidateUiPick();
    layout();
    return *this;
}

UiNode& UiNode::setPosition(double x, double y) {
    rect_.x = x;
    rect_.y = y;
    detail::invalidateUiPick();
    layout();
    return *this;
}

UiNode& UiNode::setSize(double w, double h) {
    rect_.w = w;
    rect_.h = h;
    detail::invalidateUiPick();
    layout();
    return *this;
}

UiNode& UiNode::setAnchor(double ax, double ay) {
    rect_.ax = ax;
    rect_.ay = ay;
    detail::invalidateUiPick();
    layout();
    return *this;
}

UiNode& UiNode::setZ(double z) {
    z_ = z;
    detail::invalidateUiPick();
    layout();
    return *this;
}

UiNode& UiNode::setVisible(bool visible) {
    visible_ = visible;
    detail::invalidateUiPick();
    return *this;
}

UiNode& UiNode::setPickable(bool pickable) {
    pickable_ = pickable;
    detail::invalidateUiPick();
    return *this;
}

UiNode& UiNode::setTexture(std::shared_ptr<Texture> texture) {
    if (render_.texture == texture) {
        return *this;
    }
    render_.texture = std::move(texture);
    render_.resetUv();
    if (!render_.texture) {
        return *this;
    }
    const int tw = render_.texture->texWidth();
    const int th = render_.texture->texHeight();
    if (tw > 0 && th > 0) {
        render_.u1 = static_cast<double>(render_.texture->width()) /
                     static_cast<double>(tw);
        render_.v1 = static_cast<double>(render_.texture->height()) /
                     static_cast<double>(th);
        if (render_.u1 > 1.0) render_.u1 = 1.0;
        if (render_.v1 > 1.0) render_.v1 = 1.0;
    }
    return *this;
}

UiNode& UiNode::setColor(double r, double g, double b, double a) {
    render_.color = Color(clamp01(r), clamp01(g), clamp01(b), clamp01(a));
    return *this;
}

UiNode& UiNode::setColor(const Color& color) {
    render_.color = Color(clamp01(color.r), clamp01(color.g),
                          clamp01(color.b), clamp01(color.a));
    return *this;
}

UiNode& UiNode::setAlpha(double alpha) {
    render_.color.a = clamp01(alpha);
    return *this;
}

UiNode& UiNode::setUv(double u0, double v0, double u1, double v1) {
    render_.u0 = u0;
    render_.v0 = v0;
    render_.u1 = u1;
    render_.v1 = v1;
    return *this;
}

UiNode& UiNode::setFlip(bool flipX, bool flipY) {
    if (flipX) render_.flags |= RenderFlipX;
    else render_.flags &= ~RenderFlipX;
    if (flipY) render_.flags |= RenderFlipY;
    else render_.flags &= ~RenderFlipY;
    return *this;
}

UiRect UiNode::absoluteRect() const {
    UiRect out;
    out.x = px_;
    out.y = py_;
    out.w = pw_;
    out.h = ph_;
    return out;
}

bool UiNode::contains(double x, double y) const {
    if (!visible_ || pw_ <= 0.0 || ph_ <= 0.0) {
        return false;
    }
    return x >= px_ && x <= px_ + pw_ && y >= py_ && y <= py_ + ph_;
}

void UiNode::layout() {
    onLayout();

    if (parentNode_ != nullptr) {
        const double left =
            (parentNode_->pw_ - rect_.w) * rect_.ax + rect_.x;
        const double top =
            (parentNode_->ph_ - rect_.h) * rect_.ay + rect_.y;
        px_ = parentNode_->px_ + left;
        py_ = parentNode_->py_ + top;
        worldZ_ = parentNode_->worldZ_ + z_;
    } else {
        px_ = rect_.x;
        py_ = rect_.y;
        worldZ_ = z_;
    }
    pw_ = rect_.w > 0.0 ? rect_.w : 0.0;
    ph_ = rect_.h > 0.0 ? rect_.h : 0.0;

    layoutChildren();
}

void UiNode::layoutChildren() {
    std::vector<UiNode*> kids;
    collectChildren(kids);
    for (std::size_t i = 0; i < kids.size(); ++i) {
        if (kids[i] != nullptr) {
            kids[i]->layout();
        }
    }
}

bool UiNode::onEvent(Event& ev) {
    (void)ev;
    return false;
}

} /* namespace my */
