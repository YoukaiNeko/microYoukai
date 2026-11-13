# microYoukai alpha5.0 API 速查

> Target: Windows XP+ / POSIX
> Toolchain: SDL2 + OpenGL 1.4+（固定管线，POT 纹理）

统一入口：

```c
#include "microYoukai.h"
```

分层：

- `core.h`：对象、世界、UI 节点、窗口、场景/舞台、渲染、音频、文字、事件、输入；
- `game.h`：像素 UI 控件、相机显示区域。

---

## 1. 类型树

```text
my_object
├── my_game_obj
│   ├── my_world
│   ├── my_camera
│   └── world objects
├── my_ui_node
│   ├── my_ui
│   ├── my_ui_widget
│   │   ├── my_ui_panel
│   │   ├── my_ui_label
│   │   ├── my_ui_button
│   │   ├── my_ui_slider
│   │   └── my_camera_view
│   └── my_text
├── my_window
├── my_scene
└── my_stage
```

---

## 2. `my_object`

纯类型系统：引用计数、对象图、名字、private_data、监听器链表。

```c
typedef struct my_object_type {
    const char* type_name;
    void (*release)(my_object* self);
} my_object_type;

my_object* my_object_new(const my_object_type* type, const char* name);
int  my_object_init(my_object* self, const my_object_type* type,
                    const char* name);
void my_object_get(my_object* self);
void my_object_put(my_object* self);
void my_object_destroy(my_object* self);
void my_object_free(my_object* self);
int  my_object_valid(const my_object* self);

int  my_object_add_child(my_object* parent, my_object* child);
int  my_object_del_child(my_object* child);
my_object* my_object_first_child(const my_object* self);
my_object* my_object_next_sibling(const my_object* self);
int  my_object_child_count(const my_object* self);

int  my_object_set_name(my_object* self, const char* name);
const char* my_object_name(const my_object* self);
```

规则：

- `add_child` 只做链接；分支包装函数负责 activate / 拾取失效；
- `add_child` 成功即转移 child 的所有权；
- `put` 归零时调用 `type->release`；release 必须释放整块对象；
- release 应先调用 `my_event_object_cleanup()` 清理监听器/派发器弱引用；
- `my_object_free()` 只释放名字和对象本体。

---

## 3. `my_game_obj`

2D 世界对象；单位米。

```c
typedef struct my_game_obj_ops {
    const my_object_type* type;
    int  (*init)(my_game_obj* self);
    int  (*flush)(my_game_obj* self, float delta);
    void (*render)(my_game_obj* self);
    int  (*event)(my_game_obj* self, my_event* ev);
} my_game_obj_ops;

my_game_obj* my_game_obj_new(const char* name, double width, double height);
int my_game_obj_init(my_game_obj* self, const my_game_obj_ops* ops,
                     const char* name, double width, double height);
my_world* my_world_new(const char* name);
```

常用：

```c
void my_game_obj_set_position(my_game_obj*, double x, double y);
void my_game_obj_set_z(my_game_obj*, double z);
void my_game_obj_set_rotation(my_game_obj*, double degrees);
void my_game_obj_set_scale(my_game_obj*, double sx, double sy);
void my_game_obj_set_size(my_game_obj*, double w, double h);
void my_game_obj_set_anchor(my_game_obj*, double ax, double ay);
void my_game_obj_set_texture(my_game_obj*, my_texture*);
void my_game_obj_set_color(my_game_obj*, double r, double g, double b, double a);
void my_game_obj_set_visible(my_game_obj*, int visible);
void my_game_obj_set_pickable(my_game_obj*, int pickable);

int my_game_obj_add_child(my_game_obj* parent, my_game_obj* child);
my_game_obj* my_game_obj_parent(const my_game_obj*);
int my_game_obj_contains(my_game_obj*, double wx, double wy);
```

`my_world` 是 0 尺寸世界根；不绘制自身，只绘制子节点。

---

## 4. `my_ui_node`

像素 UI 节点；绝对像素矩形，y 向下。

```c
typedef struct my_ui_node_ops {
    const my_object_type* type;
    int  (*init)(my_ui_node* self);
    void (*layout)(my_ui_node* self);
    int  (*event)(my_ui_node* self, my_event* ev);
} my_ui_node_ops;

my_ui_node* my_ui_node_new(const my_ui_node_ops* ops, const char* name);
int my_ui_node_init(my_ui_node* self, const my_ui_node_ops* ops,
                    const char* name);
```

常用：

```c
void my_ui_node_set_rect(my_ui_node*, double x, double y, double w, double h);
void my_ui_node_set_anchor(my_ui_node*, double ax, double ay);
void my_ui_node_set_z(my_ui_node*, double z);
void my_ui_node_set_texture(my_ui_node*, my_texture*);
void my_ui_node_set_color(my_ui_node*, double r, double g, double b, double a);
void my_ui_node_set_visible(my_ui_node*, int visible);
void my_ui_node_set_pickable(my_ui_node*, int pickable);
void my_ui_node_layout(my_ui_node*);
int  my_ui_node_contains(const my_ui_node*, double px, double py);
```

UI 树节点不能挂 `my_game_obj`，世界树节点不能挂 `my_ui_node`。

---

## 5. `my_window`

```c
my_window* my_window_new(const char* title, int pixel_width, int pixel_height);
void my_window_destroy(my_window* self);
int my_window_pump(my_window* self);

my_ui_dispatcher* my_window_ui_dispatcher(my_window*);
my_ui* my_window_ui_root(my_window*);
```

- 继承 `my_object`，不继承 `my_game_obj`；
- 私有 `ui_root` 不是 window 的 `my_object` 子节点；
- 输入泵把 SDL 事件推到 UI 派发器；
- 窗口监听器（ESC/关闭）由 UI 派发器在根派发后调用。

---

## 6. `my_scene`

```c
my_scene* my_scene_new(my_window* window, const char* name);
my_scene* my_scene_new_ui(my_window* window, const char* name);
void my_scene_destroy(my_scene* self);

my_world* my_scene_world(my_scene*);
my_ui* my_scene_ui(my_scene*);
my_camera* my_scene_camera(my_scene*);
my_camera_view* my_scene_view(my_scene*);
my_dispatcher* my_scene_dispatcher(my_scene*);
```

生命周期：

```c
typedef struct my_scene_ops {
    void (*enter)(my_scene*);
    void (*leave)(my_scene*);
    void (*pause)(my_scene*);
    void (*resume)(my_scene*);
    void (*update)(my_scene*, double dt);
} my_scene_ops;

void my_scene_set_ops(my_scene*, const my_scene_ops*, void* userdata);
void my_scene_enter(my_scene*);
void my_scene_leave(my_scene*);
void my_scene_pause(my_scene*);
void my_scene_resume(my_scene*);
void my_scene_update(my_scene*, double dt);
```

- `my_scene_new` 创建 world + ui + camera + fullscreen view；
- `my_scene_new_ui` 只创建 UI 层，适合 modal；
- enter/leave attach/detach UI 层；
- world/ui/camera 不是 scene 的 `my_object` 子节点。

---

## 7. `my_stage`

```c
my_stage* my_stage_new(my_window*);
void my_stage_free(my_stage*);

int my_stage_push(my_stage*, my_scene*, my_scene_mode mode);
int my_stage_pop(my_stage*);
int my_stage_replace(my_stage*, my_scene*);
int my_stage_apply(my_stage*);

int my_stage_scene_count(const my_stage*);
my_scene* my_stage_scene_at(const my_stage*, int index);
my_scene* my_stage_top(const my_stage*);
my_scene* my_stage_bottom(const my_stage*);
```

模式：

```c
MY_SCENE_MODE_NORMAL
MY_SCENE_MODE_ADDITIVE
MY_SCENE_MODE_MODAL
```

- push 只接受 ADDITIVE / MODAL；
- replace 接管新根场景；
- 根场景不能 pop；
- push/replace 成功即接管 scene 引用；
- 切换在 `my_stage_apply()` 生效；
- stage 不做 update/draw/input；这些由应用遍历 stage 完成。

---

## 8. `my_camera` / `my_camera_view`

```c
my_camera* my_camera_new(const char* name);
void my_camera_set_position(my_camera*, double x, double y);
void my_camera_set_rotation(my_camera*, double degrees);
void my_camera_set_view_height(my_camera*, double metres);
void my_camera_follow(my_camera*, my_game_obj* target, double speed);
void my_camera_update(my_camera*, double dt);

void my_camera_view_pixel_to_world(my_camera_view*, double px, double py,
                                   double* wx, double* wy);
void my_camera_view_world_to_pixel(my_camera_view*, double wx, double wy,
                                   double* px, double* py);
int  my_camera_view_begin_render(my_camera_view*, my_renderer*, int clear);
int  my_camera_view_draw_world(my_camera_view*, my_renderer*);
void my_camera_view_end_render(my_camera_view*, my_renderer*);
```

`my_camera_view`：

- 是 `my_ui_widget`；
- 强引用 camera / world；
- 默认 z=-1000；
- 不自己绘制世界，渲染循环显式调用 `draw_world`；
- 指针事件在这里从像素换算成世界坐标。

---

## 9. `my_renderer`

```c
int my_renderer_begin(my_renderer*, int clear);
void my_renderer_end(my_renderer*);

int my_renderer_begin_camera(my_renderer*, my_camera*,
                             double px, double py, double pw, double ph,
                             int clear);
void my_renderer_end_camera(my_renderer*);
int my_renderer_draw_world(my_renderer*, my_game_obj* world);
int my_renderer_draw_ui(my_renderer*, my_ui_node* root);

void my_renderer_draw_lines(my_renderer*, const double* points, int count,
                            double r, double g, double b, double a);
int my_renderer_screenshot(my_renderer*, const char* path);
```

- world pass 使用米制投影；
- UI pass 使用像素投影，y 向下；
- 两者都按 `world_z` 稳定排序；
- UI pass 必须在所有 world pass 之后。

---

## 10. 事件

```c
typedef struct my_event {
    int type;
    unsigned int flags;
    int phase;
    double px, py;      /* UI 像素 */
    double wx, wy;      /* 世界米 */
    my_object* target;
    /* ... key/button/gamepad/text ... */
} my_event;
```

派发器：

```c
void my_dispatcher_init(my_dispatcher*, my_window*);
void my_dispatcher_set_root(my_dispatcher*, my_game_obj*);
int  my_dispatcher_dispatch_now(my_dispatcher*, my_event*);

void my_ui_dispatcher_init(my_ui_dispatcher*, my_window*);
void my_ui_dispatcher_set_root(my_ui_dispatcher*, my_ui_node*);
int  my_ui_dispatcher_dispatch_now(my_ui_dispatcher*, my_event*);
```

监听器：

```c
my_listener* my_object_listen(my_object*, unsigned int mask, int priority,
                              int (*call)(my_object*, my_event*, void*),
                              void* userdata);
void my_object_unlisten(my_listener*);
```

规则：

- UI 派发器用 `px/py` 和 `my_ui_node`；
- 世界派发器用 `wx/wy` 和 `my_game_obj`；
- `my_camera_view` 是两者之间的桥；
- modal 输入屏障由应用层事件路由实现（遍历 stage，遇到 modal 停止）。

---

## 11. 输入 / 音频 / 文字

```c
my_input* my_input_new(void);
my_notifier* my_input_attach(my_input*, my_ui_dispatcher*);
void my_input_begin_frame(my_input*);
void my_input_bind_key_pair(my_input*, const char* action, int neg, int pos);
double my_input_axis(const my_input*, const char* action);

my_audio* my_audio_new(const my_audio_config*);
void my_audio_update(my_audio*);
void my_audio_free(my_audio*);

my_text* my_text_new(my_font*, const char*);
int my_text_set_text(my_text*, const char*);
```

`my_text` 是 `my_ui_node` 派生；尺寸是 TTF 像素尺寸。

---

## 12. 错误码

```c
MY_OK       0
MY_ENOENT  -2
MY_EIO     -5
MY_ENOMEM  -12
MY_EBUSY   -16
MY_ENODEV  -19
MY_EINVAL  -22
```

所有公共入口返回 `MY_OK` 或负 errno；构造失败返回 `NULL`，原因在
`SDL_GetError()`。
