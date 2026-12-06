/* ===========================================================================
 * src/renderer.cpp - OpenGL 1.4+ 渲染器
 *
 * 世界顶点在 CPU 侧变换后按纹理合批；UI 使用像素投影。
 * =========================================================================== */
#include "my/renderer.hpp"

#include "my/camera.hpp"
#include "my/game_object.hpp"
#include "my/texture.hpp"
#include "my/types.hpp"
#include "my/ui_node.hpp"
#include "my/window.hpp"

#include <SDL2/SDL_image.h>
#include <SDL2/SDL_opengl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif

namespace my {

namespace {

struct DrawItem {
    GameObject* object;
    double z;
    int seq;
};

struct UiDrawItem {
    UiNode* node;
    double z;
    int seq;
};

struct BatchVertex {
    float x, y, u, v;
    float r, g, b, a;
};

bool glIs14OrNewer(const char* text) {
    int major = 0;
    int minor = 0;
    if (text == nullptr) {
        return false;
    }
    if (std::sscanf(text, "%d.%d", &major, &minor) != 2) {
        return false;
    }
    return major > 1 || (major == 1 && minor >= 4);
}

unsigned int createWhiteTexture() {
    static const unsigned char pixel[4] = {255u, 255u, 255u, 255u};
    GLuint id = 0;
    glGenTextures(1, &id);
    if (id == 0u) {
        return 0u;
    }
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, pixel);
    return id;
}

} /* namespace */

struct Renderer::Impl {
    unsigned int white;
    std::vector<DrawItem> items;
    std::vector<UiDrawItem> uiItems;
    std::vector<BatchVertex> verts;
    unsigned int batchTexture;

    bool cullEnabled;
    double cullCx, cullCy;
    double cullC, cullS;
    double cullHalfW, cullHalfH;

    int objects;
    int calls;
    char version[64];
    char renderer[64];

    Impl()
        : white(0u), items(), uiItems(), verts(), batchTexture(0u),
          cullEnabled(false), cullCx(0.0), cullCy(0.0),
          cullC(1.0), cullS(0.0), cullHalfW(0.0), cullHalfH(0.0),
          objects(0), calls(0), version(), renderer() {}
};

Renderer::Renderer(Window& window)
    : window_(&window), impl_(new Impl()) {}

Renderer::~Renderer() {
    if (window_ != nullptr && window_->makeCurrent() &&
        impl_ && impl_->white != 0u) {
        GLuint white = impl_->white;
        glDeleteTextures(1, &white);
    }
}

std::unique_ptr<Renderer> Renderer::create(Window& window) {
    if (!window.makeCurrent()) {
        SDL_SetError("my::Renderer: cannot make the GL context current");
        return std::unique_ptr<Renderer>();
    }
    const char* version =
        reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const char* device =
        reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    if (version == nullptr) {
        SDL_SetError("my::Renderer: OpenGL is not available");
        return std::unique_ptr<Renderer>();
    }
    if (!glIs14OrNewer(version)) {
        SDL_SetError("my::Renderer: OpenGL 1.4+ is required, driver reports "
                     "'%s' (%s)",
                     version, device != nullptr ? device : "unknown");
        return std::unique_ptr<Renderer>();
    }

    std::unique_ptr<Renderer> renderer(new Renderer(window));
    std::strncpy(renderer->impl_->version, version,
                 sizeof(renderer->impl_->version) - 1u);
    if (device != nullptr) {
        std::strncpy(renderer->impl_->renderer, device,
                     sizeof(renderer->impl_->renderer) - 1u);
    }
    renderer->impl_->white = createWhiteTexture();
    if (renderer->impl_->white == 0u) {
        SDL_SetError("my::Renderer: failed to create the white texture");
        return std::unique_ptr<Renderer>();
    }
    return renderer;
}

/* --------------------------------------------------------------------------
 * 矩阵上传
 * -------------------------------------------------------------------------- */
namespace {

void uploadWindowProjection(Window& window) {
    const float vw = static_cast<float>(window.viewWidth());
    const float vh = static_cast<float>(window.viewHeight());
    float proj[16];
    std::memset(proj, 0, sizeof(proj));
    proj[0] = 2.0f / vw;
    proj[5] = 2.0f / vh;
    proj[10] = 1.0f;
    proj[12] = -1.0f;
    proj[13] = -1.0f;
    proj[15] = 1.0f;
    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(proj);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

void uploadUiProjection(Window& window) {
    const float w = static_cast<float>(window.pixelWidth());
    const float h = static_cast<float>(window.pixelHeight());
    float proj[16];
    std::memset(proj, 0, sizeof(proj));
    proj[0] = 2.0f / w;
    proj[5] = -2.0f / h;
    proj[10] = 1.0f;
    proj[12] = -1.0f;
    proj[13] = 1.0f;
    proj[15] = 1.0f;
    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(proj);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

void uploadCameraProjection(Camera& camera, int pixelW, int pixelH) {
    const float visibleH = static_cast<float>(camera.viewHeight());
    const float visibleW = visibleH * static_cast<float>(pixelW) /
                           static_cast<float>(pixelH);
    float proj[16];
    std::memset(proj, 0, sizeof(proj));
    proj[0] = 2.0f / visibleW;
    proj[5] = 2.0f / visibleH;
    proj[10] = 1.0f;
    proj[15] = 1.0f;
    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(proj);
    glMatrixMode(GL_MODELVIEW);
}

void uploadCameraView(Camera& camera) {
    Mat2x3 view;
    camera.viewMatrix(&view);
    float transform[16];
    std::memset(transform, 0, sizeof(transform));
    transform[0] = static_cast<float>(view.a);
    transform[1] = static_cast<float>(view.b);
    transform[4] = static_cast<float>(view.c);
    transform[5] = static_cast<float>(view.d);
    transform[10] = 1.0f;
    transform[12] = static_cast<float>(view.e);
    transform[13] = static_cast<float>(view.f);
    transform[15] = 1.0f;
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(transform);
}

} /* namespace */

/* --------------------------------------------------------------------------
 * 帧开始/结束
 * -------------------------------------------------------------------------- */
bool Renderer::begin(bool clear) {
    if (window_ == nullptr || !window_->makeCurrent()) {
        return false;
    }
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, window_->pixelWidth(), window_->pixelHeight());
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_MULTISAMPLE);
    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glShadeModel(GL_SMOOTH);
    glBindTexture(GL_TEXTURE_2D, impl_->white);
    uploadWindowProjection(*window_);

    impl_->objects = 0;
    impl_->calls = 0;
    impl_->verts.clear();
    impl_->batchTexture = 0u;
    impl_->cullEnabled = false;

    if (clear) {
        glClearColor(0.07f, 0.08f, 0.10f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    return true;
}

void Renderer::end() {
    flushBatches(GL_TRIANGLES);
    impl_->cullEnabled = false;
    glDisable(GL_SCISSOR_TEST);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisable(GL_TEXTURE_2D);
}

/* --------------------------------------------------------------------------
 * 批处理
 * -------------------------------------------------------------------------- */
void Renderer::flushBatches(GLenum mode) {
    if (impl_->verts.empty()) {
        return;
    }
    glBindTexture(GL_TEXTURE_2D,
                  impl_->batchTexture != 0u ? impl_->batchTexture
                                            : impl_->white);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, static_cast<GLsizei>(sizeof(BatchVertex)),
                    &impl_->verts[0].x);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glTexCoordPointer(2, GL_FLOAT, static_cast<GLsizei>(sizeof(BatchVertex)),
                      &impl_->verts[0].u);
    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(4, GL_FLOAT, static_cast<GLsizei>(sizeof(BatchVertex)),
                   &impl_->verts[0].r);
    glDrawArrays(mode, 0, static_cast<GLsizei>(impl_->verts.size()));
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    ++impl_->calls;
    impl_->verts.clear();
    impl_->batchTexture = 0u;
}

void batchVertex(BatchVertex& v, double x, double y, double u, double vv,
                 const RenderProps& props) {
    v.x = static_cast<float>(x);
    v.y = static_cast<float>(y);
    v.u = static_cast<float>(u);
    v.v = static_cast<float>(vv);
    v.r = static_cast<float>(props.color.r);
    v.g = static_cast<float>(props.color.g);
    v.b = static_cast<float>(props.color.b);
    v.a = static_cast<float>(props.color.a);
}

int Renderer::batchAppend(GameObject& object) {
    if (!object.visible() || object.width() <= 0.0 ||
        object.height() <= 0.0) {
        return 0;
    }
    const RenderProps& props = object.renderProps();
    if (props.color.a <= 0.0) {
        return 0;
    }

    unsigned int texture = impl_->white;
    if (props.texture && props.texture->id() != 0u) {
        texture = props.texture->id();
    }
    if (!impl_->verts.empty() && impl_->batchTexture != texture) {
        flushBatches(GL_TRIANGLES);
    }
    impl_->verts.resize(impl_->verts.size() + 6);

    const double x0 = -object.anchorX() * object.width();
    const double y0 = -object.anchorY() * object.height();
    const double x1 = x0 + object.width();
    const double y1 = y0 + object.height();

    double u0 = props.u0;
    double u1 = props.u1;
    double v0 = props.v0;
    double v1 = props.v1;
    if ((props.flags & RenderFlipX) != 0u) {
        const double tmp = u0;
        u0 = u1;
        u1 = tmp;
    }
    if ((props.flags & RenderFlipY) != 0u) {
        const double tmp = v0;
        v0 = v1;
        v1 = tmp;
    }

    const Mat2x3& world = object.worldMatrix();
    const double p[4][2] = {
        {world.a * x0 + world.c * y0 + world.e,
         world.b * x0 + world.d * y0 + world.f},
        {world.a * x1 + world.c * y0 + world.e,
         world.b * x1 + world.d * y0 + world.f},
        {world.a * x0 + world.c * y1 + world.e,
         world.b * x0 + world.d * y1 + world.f},
        {world.a * x1 + world.c * y1 + world.e,
         world.b * x1 + world.d * y1 + world.f}};

    const std::size_t base = impl_->verts.size() - 6u;
    BatchVertex* v = &impl_->verts[base];
    batchVertex(v[0], p[0][0], p[0][1], u0, v0, props);
    batchVertex(v[1], p[1][0], p[1][1], u1, v0, props);
    batchVertex(v[2], p[2][0], p[2][1], u0, v1, props);
    batchVertex(v[3], p[1][0], p[1][1], u1, v0, props);
    batchVertex(v[4], p[2][0], p[2][1], u0, v1, props);
    batchVertex(v[5], p[3][0], p[3][1], u1, v1, props);

    impl_->batchTexture = texture;
    ++impl_->objects;
    return 1;
}

int Renderer::uiBatchAppend(UiNode& node) {
    if (!node.visible() || node.pw() <= 0.0 || node.ph() <= 0.0) {
        return 0;
    }
    const RenderProps& props = node.renderProps();
    if (props.color.a <= 0.0) {
        return 0;
    }

    unsigned int texture = impl_->white;
    if (props.texture && props.texture->id() != 0u) {
        texture = props.texture->id();
    }
    if (!impl_->verts.empty() && impl_->batchTexture != texture) {
        flushBatches(GL_TRIANGLES);
    }
    impl_->verts.resize(impl_->verts.size() + 6);

    const double x0 = node.px();
    const double y0 = node.py();
    const double x1 = node.px() + node.pw();
    const double y1 = node.py() + node.ph();

    double u0 = props.u0;
    double u1 = props.u1;
    double v0 = props.v0;
    double v1 = props.v1;
    if ((props.flags & RenderFlipX) != 0u) {
        const double tmp = u0;
        u0 = u1;
        u1 = tmp;
    }
    if ((props.flags & RenderFlipY) != 0u) {
        const double tmp = v0;
        v0 = v1;
        v1 = tmp;
    }

    const std::size_t base = impl_->verts.size() - 6u;
    BatchVertex* v = &impl_->verts[base];
    batchVertex(v[0], x0, y0, u0, v1, props);
    batchVertex(v[1], x1, y0, u1, v1, props);
    batchVertex(v[2], x0, y1, u0, v0, props);
    batchVertex(v[3], x1, y0, u1, v1, props);
    batchVertex(v[4], x0, y1, u0, v0, props);
    batchVertex(v[5], x1, y1, u1, v0, props);

    impl_->batchTexture = texture;
    ++impl_->objects;
    return 1;
}

/* --------------------------------------------------------------------------
 * 世界 pass
 * -------------------------------------------------------------------------- */
bool Renderer::objectInView(GameObject& object, const Mat2x3& world) {
    if (!impl_->cullEnabled) {
        return true;
    }
    if (!object.visible() || object.width() <= 0.0 ||
        object.height() <= 0.0 || object.renderProps().color.a <= 0.0) {
        return false;
    }
    const double lx = object.width() * (0.5 - object.anchorX());
    const double ly = object.height() * (0.5 - object.anchorY());
    const double wx = world.a * lx + world.c * ly + world.e;
    const double wy = world.b * lx + world.d * ly + world.f;
    const double dx = wx - impl_->cullCx;
    const double dy = wy - impl_->cullCy;
    const double vx = impl_->cullC * dx + impl_->cullS * dy;
    const double vy = -impl_->cullS * dx + impl_->cullC * dy;
    const double sx2 = world.a * world.a + world.b * world.b;
    const double sy2 = world.c * world.c + world.d * world.d;
    const double scale2 = sx2 > sy2 ? sx2 : sy2;
    const double radius2 = 0.25 * (object.width() * object.width() +
                                   object.height() * object.height()) *
                           scale2;
    const double ex = std::fabs(vx) - impl_->cullHalfW;
    if (ex > 0.0 && ex * ex > radius2) {
        return false;
    }
    const double ey = std::fabs(vy) - impl_->cullHalfH;
    if (ey > 0.0 && ey * ey > radius2) {
        return false;
    }
    return true;
}

void Renderer::collectWorld(GameObject& object, bool includeSelf) {
    if (!object.visible()) {
        return;
    }
    if (includeSelf) {
        const Mat2x3& world = object.worldMatrix();
        if (objectInView(object, world)) {
            impl_->items.push_back(
                DrawItem{&object, object.worldZ(),
                         static_cast<int>(impl_->items.size())});
        }
    }
    const std::vector<std::unique_ptr<GameObject>>& children = object.children();
    for (std::size_t i = 0; i < children.size(); ++i) {
        collectWorld(*children[i], true);
    }
}

int Renderer::drawSubtree(GameObject& root, bool includeSelf) {
    impl_->items.clear();
    collectWorld(root, includeSelf);
    if (impl_->items.size() > 1) {
        std::stable_sort(impl_->items.begin(), impl_->items.end(),
                         [](const DrawItem& a, const DrawItem& b) {
                             return a.z < b.z;
                         });
    }
    int drawn = 0;
    for (std::size_t i = 0; i < impl_->items.size(); ++i) {
        if (batchAppend(*impl_->items[i].object) > 0) {
            ++drawn;
        }
    }
    flushBatches(GL_TRIANGLES);
    return drawn;
}

int Renderer::drawWorld(GameObject& world) {
    return drawSubtree(world, false);
}

int Renderer::drawTree(GameObject& root) {
    return drawSubtree(root, true);
}

int Renderer::drawChildren(GameObject& root) {
    return drawSubtree(root, false);
}

void Renderer::drawObject(GameObject& object) {
    flushBatches(GL_TRIANGLES);
    if (batchAppend(object) > 0) {
        flushBatches(GL_TRIANGLES);
    }
}

/* --------------------------------------------------------------------------
 * 相机 pass
 * -------------------------------------------------------------------------- */
bool Renderer::beginCamera(Camera& camera, double px, double py, double pw,
                           double ph, bool clear) {
    if (window_ == nullptr || !window_->makeCurrent() || pw <= 0.0 ||
        ph <= 0.0) {
        return false;
    }
    double x0 = px;
    double y0 = py;
    double x1 = px + pw;
    double y1 = py + ph;
    if (x0 < 0.0) x0 = 0.0;
    if (y0 < 0.0) y0 = 0.0;
    if (x1 > static_cast<double>(window_->pixelWidth())) {
        x1 = static_cast<double>(window_->pixelWidth());
    }
    if (y1 > static_cast<double>(window_->pixelHeight())) {
        y1 = static_cast<double>(window_->pixelHeight());
    }
    if (x1 <= x0 || y1 <= y0) {
        return false;
    }

    const int vx = static_cast<int>(std::floor(x0));
    const int vy = static_cast<int>(std::floor(y0));
    const int vw = static_cast<int>(std::ceil(x1)) - vx;
    const int vh = static_cast<int>(std::ceil(y1)) - vy;
    if (vw <= 0 || vh <= 0) {
        return false;
    }

    glViewport(vx, window_->pixelHeight() - (vy + vh), vw, vh);
    glEnable(GL_SCISSOR_TEST);
    glScissor(vx, window_->pixelHeight() - (vy + vh), vw, vh);

    if (clear) {
        glClearColor(static_cast<float>(camera.clearR()),
                     static_cast<float>(camera.clearG()),
                     static_cast<float>(camera.clearB()),
                     static_cast<float>(camera.clearA()));
        glClear(GL_COLOR_BUFFER_BIT);
    }

    uploadCameraProjection(camera, vw, vh);
    uploadCameraView(camera);

    const Mat2x3& cameraWorld = camera.worldMatrix();
    const double length = std::hypot(cameraWorld.a, cameraWorld.b);
    impl_->cullCx = cameraWorld.e;
    impl_->cullCy = cameraWorld.f;
    if (length > 1e-12) {
        impl_->cullC = cameraWorld.a / length;
        impl_->cullS = cameraWorld.b / length;
    } else {
        impl_->cullC = 1.0;
        impl_->cullS = 0.0;
    }
    impl_->cullHalfH = camera.viewHeight() * 0.5;
    impl_->cullHalfW = impl_->cullHalfH * static_cast<double>(vw) /
                       static_cast<double>(vh);
    impl_->cullEnabled = true;
    return true;
}

void Renderer::endCamera() {
    if (window_ == nullptr) {
        return;
    }
    if (!impl_->verts.empty()) {
        flushBatches(GL_TRIANGLES);
    }
    impl_->cullEnabled = false;
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, window_->pixelWidth(), window_->pixelHeight());
    uploadWindowProjection(*window_);
}

int Renderer::drawCamera(Camera& camera, GameObject& world, double px,
                         double py, double pw, double ph) {
    if (!beginCamera(camera, px, py, pw, ph, true)) {
        return 0;
    }
    const int count = drawWorld(world);
    endCamera();
    return count;
}

/* --------------------------------------------------------------------------
 * UI pass
 * -------------------------------------------------------------------------- */
void Renderer::collectUi(UiNode& node, bool includeSelf) {
    if (!node.visible()) {
        return;
    }
    if (includeSelf && node.pw() > 0.0 && node.ph() > 0.0 &&
        node.renderProps().color.a > 0.0) {
        impl_->uiItems.push_back(
            UiDrawItem{&node, node.worldZ(),
                       static_cast<int>(impl_->uiItems.size())});
    }
    std::vector<UiNode*> children;
    node.collectChildren(children);
    for (std::size_t i = 0; i < children.size(); ++i) {
        collectUi(*children[i], true);
    }
}

int Renderer::drawUi(UiNode& root) {
    if (window_ == nullptr || !window_->makeCurrent()) {
        return 0;
    }
    impl_->cullEnabled = false;
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, window_->pixelWidth(), window_->pixelHeight());
    uploadUiProjection(*window_);

    impl_->uiItems.clear();
    collectUi(root, false);
    if (impl_->uiItems.size() > 1) {
        std::stable_sort(impl_->uiItems.begin(), impl_->uiItems.end(),
                         [](const UiDrawItem& a, const UiDrawItem& b) {
                             return a.z < b.z;
                         });
    }
    int drawn = 0;
    for (std::size_t i = 0; i < impl_->uiItems.size(); ++i) {
        if (uiBatchAppend(*impl_->uiItems[i].node) > 0) {
            ++drawn;
        }
    }
    flushBatches(GL_TRIANGLES);
    return drawn;
}

/* --------------------------------------------------------------------------
 * 调试线段与截图
 * -------------------------------------------------------------------------- */
void Renderer::drawLines(const double* points, int count, const Color& color) {
    if (points == nullptr || count < 2) {
        return;
    }
    flushBatches(GL_TRIANGLES);
    impl_->verts.resize(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        BatchVertex& v = impl_->verts[static_cast<std::size_t>(i)];
        v.x = static_cast<float>(points[i * 2]);
        v.y = static_cast<float>(points[i * 2 + 1]);
        v.u = 0.0f;
        v.v = 0.0f;
        v.r = static_cast<float>(color.r);
        v.g = static_cast<float>(color.g);
        v.b = static_cast<float>(color.b);
        v.a = static_cast<float>(color.a);
    }
    impl_->batchTexture = impl_->white;
    flushBatches(GL_LINES);
}

bool Renderer::screenshot(const std::string& path) {
    if (window_ == nullptr || !window_->makeCurrent()) {
        return false;
    }
    const int width = window_->pixelWidth();
    const int height = window_->pixelHeight();
    if (width <= 0 || height <= 0) {
        return false;
    }

    const std::size_t rowBytes = static_cast<std::size_t>(width) * 3u;
    unsigned char* pixels =
        static_cast<unsigned char*>(std::malloc(rowBytes *
                                                static_cast<std::size_t>(height)));
    if (pixels == nullptr) {
        SDL_SetError("my::Renderer::screenshot: out of memory");
        return false;
    }

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    while (glGetError() != GL_NO_ERROR) {
    }
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);

    if (glGetError() != GL_NO_ERROR) {
        SDL_SetError("my::Renderer::screenshot: glReadPixels failed");
        std::free(pixels);
        return false;
    }

    SDL_Surface* surface =
        SDL_CreateRGBSurfaceWithFormat(0, width, height, 24,
                                       SDL_PIXELFORMAT_RGB24);
    if (surface == nullptr) {
        std::free(pixels);
        return false;
    }
    if (SDL_LockSurface(surface) != 0) {
        SDL_FreeSurface(surface);
        std::free(pixels);
        return false;
    }
    for (int y = 0; y < height; ++y) {
        std::memcpy(static_cast<unsigned char*>(surface->pixels) +
                        static_cast<std::size_t>(y) *
                            static_cast<std::size_t>(surface->pitch),
                    pixels + static_cast<std::size_t>(height - 1 - y) *
                                 rowBytes,
                    rowBytes);
    }
    SDL_UnlockSurface(surface);
    const bool ok = IMG_SavePNG(surface, path.c_str()) == 0;
    SDL_FreeSurface(surface);
    std::free(pixels);
    return ok;
}

int Renderer::objectCount() const {
    return impl_ ? impl_->objects : 0;
}

int Renderer::drawCalls() const {
    return impl_ ? impl_->calls : 0;
}

const char* Renderer::glVersion() const {
    return impl_ ? impl_->version : "";
}

const char* Renderer::glRenderer() const {
    return impl_ ? impl_->renderer : "";
}

} /* namespace my */
