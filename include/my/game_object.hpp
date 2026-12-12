/* ===========================================================================
 * include/my/game_object.hpp - 2D 世界树节点
 *
 * 坐标单位为米；派生类型通过 C++ 继承扩展。
 * 所有权：子节点由父节点以 unique_ptr 独占；外部持有的指针均为观察指针。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_GAME_OBJECT_HPP
#define MICRO_YOUKAI_MY_GAME_OBJECT_HPP

#include "my/event_target.hpp"
#include "my/types.hpp"

#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace my {

class Renderer;
class Input;
class EventBus;

class GameObject : public EventTarget {
public:
    GameObject(std::string name, double width, double height);

    GameObject(const GameObject&) = delete;
    GameObject& operator=(const GameObject&) = delete;

    /* ------------------------------------------------------------------
     * 世界树
     * ------------------------------------------------------------------ */
    GameObject& addChild(std::unique_ptr<GameObject> child);
    std::unique_ptr<GameObject> detachChild(GameObject& child);

    const std::vector<std::unique_ptr<GameObject>>& children() const {
        return children_;
    }
    std::vector<std::unique_ptr<GameObject>>& children() { return children_; }

    GameObject* parentGameObject() const { return parent_; }

    template <typename T, typename... Args>
    T& emplace(Args&&... args) {
        static_assert(std::is_base_of<GameObject, T>::value,
                      "GameObject::emplace requires a GameObject-derived type");
        std::unique_ptr<T> child(new T(std::forward<Args>(args)...));
        T& ref = *child;
        addChild(std::move(child));
        return ref;
    }

    /* ------------------------------------------------------------------
     * 局部变换（相对父节点；米/度）
     * ------------------------------------------------------------------ */
    GameObject& setPosition(double x, double y);
    GameObject& setPosition(Vec2 pos) { return setPosition(pos.x, pos.y); }
    GameObject& setZ(double z);
    GameObject& setRotation(double degrees);
    GameObject& setScale(double sx, double sy);
    GameObject& setSize(double width, double height);
    GameObject& setAnchor(double ax, double ay);

    double x() const { return x_; }
    double y() const { return y_; }
    double z() const { return z_; }
    my::Vec2 getPosition() { return my::Vec2(x(), y()); }
    double rotation() const { return rz_; }
    double scaleX() const { return sx_; }
    double scaleY() const { return sy_; }
    double width() const { return width_; }
    double height() const { return height_; }
    double anchorX() const { return anchorX_; }
    double anchorY() const { return anchorY_; }

    /* ------------------------------------------------------------------
     * 外观
     * ------------------------------------------------------------------ */
    GameObject& setTexture(std::shared_ptr<Texture> texture);
    const std::shared_ptr<Texture>& texture() const { return render_.texture; }
    GameObject& setColor(double r, double g, double b, double a);
    GameObject& setColor(const Color& color);
    GameObject& setAlpha(double alpha);
    GameObject& setUv(double u0, double v0, double u1, double v1);
    GameObject& setFlip(bool flipX, bool flipY);
    GameObject& setVisible(bool visible);
    GameObject& setPickable(bool pickable);

    bool visible() const { return visible_; }
    bool pickable() const { return pickable_; }
    RenderProps& renderProps() { return render_; }
    const RenderProps& renderProps() const { return render_; }

    /* ------------------------------------------------------------------
     * 世界变换
     * ------------------------------------------------------------------ */
    void markDirty();
    const Mat2x3& worldMatrix();
    double worldX();
    double worldY();
    double worldZ();
    double worldRotation();
    void worldScale(double* sx, double* sy);
    void worldToLocal(double wx, double wy, double* lx, double* ly);
    bool contains(double wx, double wy);

    /* 每个节点共享同一个 Input 服务指针 */
    Input* input() const { return input_; }
    void bindInput(Input* input);

    bool enabled() const { return enabled_; }
    GameObject& setEnabled(bool enabled);

    /* 每帧轮询钩子；默认转调旧的 onUpdate，保持兼容。 */
    virtual void onFlush(double dt, EventBus& events);
    virtual void onUpdate(float dt) { (void)dt; }
    virtual void onRender(Renderer& renderer) { (void)renderer; }

    /* World::flush 使用；父节点先于子节点，跳过 disabled 子树。 */
    void flushTree(double dt, EventBus& events);

protected:
    void setWorldDirtyTree();

    std::vector<std::unique_ptr<GameObject>> children_;

private:
    GameObject* parent_;
    Input* input_;

    double x_, y_, z_;
    double rz_;
    double sx_, sy_;
    double width_, height_;
    double anchorX_, anchorY_;
    RenderProps render_;
    bool visible_;
    bool pickable_;
    bool enabled_;

    Mat2x3 world_;
    double worldZ_;
    bool worldDirty_;
};

/* 世界根节点：0 尺寸、不绘制自身、不参与拾取。 */
class World : public GameObject {
public:
    explicit World(std::string name = "world");

    /* 遍历整棵世界树调用 onFlush。 */
    void flush(double dt, EventBus& events);
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_GAME_OBJECT_HPP */
