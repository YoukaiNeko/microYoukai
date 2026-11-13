/* ===========================================================================
 * include/core/my_scene.h - 场景上下文（世界 + UI 层 + 相机 + 显示区域）
 *
 * 场景是“游戏状态”，不是世界树，也不是 UI 树：
 *
 *   my_scene (my_object)
 *   ├── my_world*        世界根（my_game_obj）
 *   ├── my_ui*           场景 UI 层
 *   ├── my_camera*       场景相机
 *   ├── my_camera_view*  场景显示区域（UI 节点）
 *   └── my_dispatcher    世界事件派发器
 *
 * scene 强引用 world/ui/camera；world/ui/camera 不作为 scene 的 my_object 子节点。
 * enter 时把 UI 层 attach 到 window->ui_root；leave 时 detach。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_SCENE_H
#define MICRO_YOUKAI_MY_SCENE_H

#include "my_camera.h"
#include "my_event.h"
#include "my_game_obj.h"
#include "my_ui_node.h"

#define MY_SCENE_MAGIC 0x4D595343u /* 'MYSC' */

typedef struct my_scene my_scene;
typedef struct my_scene_ops my_scene_ops;
typedef struct my_ui my_ui;
typedef struct my_camera_view my_camera_view;

typedef enum my_scene_mode {
    MY_SCENE_MODE_NORMAL = 0,
    MY_SCENE_MODE_ADDITIVE = 1,
    MY_SCENE_MODE_MODAL = 2
} my_scene_mode;

struct my_scene_ops {
    void (*enter)(my_scene* self);
    void (*leave)(my_scene* self);
    void (*pause)(my_scene* self);
    void (*resume)(my_scene* self);
    void (*update)(my_scene* self, double dt);
};

struct my_scene {
    my_object base;                 /* R1：首成员 */

    struct my_window* window;       /* 弱引用 */
    my_world* world;                /* 强引用，可为 NULL（纯 UI modal） */
    my_ui* ui;                      /* 强引用，场景 UI 层 */
    my_camera* camera;              /* 强引用，可为 NULL */
    my_camera_view* view;           /* 弱引用，由 ui 拥有；可为 NULL */
    my_dispatcher input;            /* 世界派发器，root = world */

    const my_scene_ops* ops;
    void* userdata;
    my_scene_mode mode;
    int entered;
    int paused;
    unsigned long update_count;

    uint32_t magic;
};

_Static_assert(offsetof(my_scene, base) == 0,
               "my_scene: base must be the first member");

/* 完整场景：创建 world + ui + camera + fullscreen camera_view。 */
my_scene* my_scene_new(struct my_window* window, const char* name);

/* 纯 UI 场景：只有 ui 层，world/camera/view 为 NULL，适合 modal 对话框。 */
my_scene* my_scene_new_ui(struct my_window* window, const char* name);

void my_scene_destroy(my_scene* self);
int my_scene_valid(const my_scene* self);
void my_scene_get(my_scene* self);
void my_scene_put(my_scene* self);

my_world* my_scene_world(my_scene* self);
my_ui* my_scene_ui(my_scene* self);
my_camera* my_scene_camera(my_scene* self);
my_camera_view* my_scene_view(my_scene* self);
my_dispatcher* my_scene_dispatcher(my_scene* self);

int my_scene_dispatch(my_scene* self, my_event* ev);

void my_scene_set_ops(my_scene* self, const my_scene_ops* ops, void* userdata);
const my_scene_ops* my_scene_get_ops(const my_scene* self);
void* my_scene_userdata(const my_scene* self);

void my_scene_enter(my_scene* self);
void my_scene_leave(my_scene* self);
void my_scene_pause(my_scene* self);
void my_scene_resume(my_scene* self);
void my_scene_update(my_scene* self, double dt);

int my_scene_entered(const my_scene* self);
int my_scene_paused(const my_scene* self);
int my_scene_active(const my_scene* self);
my_scene_mode my_scene_get_mode(const my_scene* self);
void my_scene_set_mode(my_scene* self, my_scene_mode mode);
unsigned long my_scene_update_count(const my_scene* self);

#endif /* MICRO_YOUKAI_MY_SCENE_H */
