/* ===========================================================================
 * include/my/renderer.hpp - OpenGL 1.4+ 渲染器（世界 pass / UI pass）
 *
 * 由 Window 自动创建并持有；通过 window.renderer() 使用。
 * 实现细节隐藏在 pimpl 中。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_RENDERER_HPP
#define MICRO_YOUKAI_MY_RENDERER_HPP

#include "my/types.hpp"

#include <memory>
#include <string>

namespace my {

class Window;
class Camera;
class GameObject;
class UiNode;
struct Mat2x3;

class Renderer {
public:
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool begin(bool clear);
    void end();

    bool beginCamera(Camera& camera, double px, double py, double pw,
                     double ph, bool clear);
    void endCamera();

    int drawWorld(GameObject& world);
    int drawTree(GameObject& root);
    int drawChildren(GameObject& root);
    int drawCamera(Camera& camera, GameObject& world, double px, double py,
                   double pw, double ph);
    int drawUi(UiNode& root);

    void drawObject(GameObject& object);
    void drawLines(const double* points, int count, const Color& color);

    bool screenshot(const std::string& path);

    int objectCount() const;
    int drawCalls() const;
    const char* glVersion() const;
    const char* glRenderer() const;

private:
    friend class Window;

    struct Impl;

    static std::unique_ptr<Renderer> create(Window& window);
    explicit Renderer(Window& window);

    void flushBatches(unsigned int mode);
    int batchAppend(GameObject& object);
    int uiBatchAppend(UiNode& node);
    bool objectInView(GameObject& object, const struct Mat2x3& world);
    void collectWorld(GameObject& object, bool includeSelf);
    int drawSubtree(GameObject& root, bool includeSelf);
    void collectUi(UiNode& node, bool includeSelf);

    Window* window_;
    std::unique_ptr<Impl> impl_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_RENDERER_HPP */
