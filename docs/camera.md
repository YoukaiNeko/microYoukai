# 相机与相机显示区域

> Version: alpha7.1

## 1. 分工

```text
my::Camera        世界中的观察位置（米），World 的子节点
my::CameraView    像素 UI 中的显示矩形（UiWidget）
my::Scene         持有 world；camera 由 world 拥有，view 由场景 UI 拥有
```

- `Camera` 继承 `GameObject`，位置是可见区域中心；
- `Camera` 是普通世界节点，可以挂到移动平台/角色下；
- `CameraView` 继承 `UiWidget`，默认 z = -1000；
- 一个相机可以被多个 view 显示；
- 一个场景可以有多个相机和多个 view；
- `CameraView` 不自己绘制世界，渲染循环显式调用 `drawWorld()`。

## 2. Camera

```cpp
Camera(std::string name = "camera");

Camera& setPosition(double x, double y);
Camera& setRotation(double degrees);
Camera& setViewHeight(double metres);
double viewHeight() const;
void zoomBy(double factor);
Camera& setClearColor(double r, double g, double b, double a);

void follow(GameObject* target, double speed);
void clearFollow();
void setFollowOffset(double x, double y);
void setDeadzone(double width, double height);
void setBounds(double x0, double y0, double x1, double y1);
void update(double dt);

void worldToView(double wx, double wy, double* vx, double* vy);
void viewToWorld(double vx, double vy, double* wx, double* wy);
```

- `viewHeight` 是可见高度，宽度由显示区域宽高比推导；
- `follow` 的 target 是观察指针，必须比相机活得久；
- `followSpeed = 0` 表示立即吸附；
- `deadzone` 以相机中心为基准；
- `bounds` 限制的是相机中心，不是可见矩形。

## 3. CameraView

```cpp
CameraView(Ui& ui, Camera& camera, World* world,
           double x, double y, double w, double h);
CameraView(Ui& ui, Camera& camera, World* world, bool fullscreen);

void setCamera(Camera& camera);
void setWorld(World* world);
void setWorldInput(Dispatcher* dispatcher);
void setEventFn(CameraViewEventFn fn);
void setFullscreen(bool on);

void pixelToWorld(double px, double py, double* wx, double* wy);
void worldToPixel(double wx, double wy, double* px, double* py);
void visibleRect(double* x0, double* y0, double* x1, double* y1);

bool beginRender(Renderer& renderer, bool clear);
int drawWorld(Renderer& renderer);
void endRender(Renderer& renderer);
int draw(Renderer& renderer);
```

- `CameraView` 由 `Ui` 树拥有，`Scene` 只保存观察指针；
- 构造时订阅 `WindowFocusEvent` / `WindowPointerEvent`，窗口失焦或鼠标离开
  时把合成的 `FocusOut` / `MouseLeave` 转发给场景世界输入；
- 指针事件在这里从像素换算成世界坐标；
- fullscreen view 会随窗口尺寸自动布局。

## 4. 场景默认配置

`Scene(Window&, name)` 创建：

```text
World("world")
└── Camera("camera")                 普通 GameObject，world 拥有
Ui(window)
└── CameraView(ui, camera, world, fullscreen = true)
```

相机初始位置是窗口可见区中心，`viewHeight` 等于窗口 `viewHeight()`。
`scene.camera()` / `scene.view()` 都是观察指针。

## 5. 多机位

```cpp
my::Camera* minimap = scene.createCamera("minimap");
minimap->setPosition(10.0, 10.0);
minimap->setViewHeight(4.0);

my::CameraView& miniView =
    scene.createView(*minimap, 10.0, 10.0, 200.0, 150.0);
```

- `createCamera` 在 world 下创建普通 `Camera` 节点；
- `createView` 在场景 UI 层创建 `CameraView`；
- 同一个 camera 可被主视图和小地图同时使用；
- `scene.views()` 返回全部 view，按创建顺序；
- `beginRender` 使用 view 的像素矩形设置 scissor 与投影；
- `drawWorld` 在相机 pass 内绘制世界；
- `clear` 只对第一个 world pass 为 true。

## 6. 渲染顺序

```cpp
bool first = true;
for each scene:
    for each view in scene.views():
        if (!view->world()) continue;
        if (!view->beginRender(*renderer, first)) continue;
        view->drawWorld(*renderer);
        view->endRender(*renderer);
        first = false;
renderer->drawUi(window->uiRoot());
```

UI pass 必须在所有 world pass 之后，否则相机 view 会覆盖控件。
