/* ===========================================================================
 * include/core/my_scene.h - 虚拟世界根与场景生命周期
 *
 * 分层边界：
 *   - my_window 只拥有屏幕空间树：UI 控件与相机显示区域。
 *   - my_scene 拥有世界树；世界对象不属于窗口场景树。
 *   - my_camera 描述世界中的一个观察位置；my_camera_view 将该观察结果映射
 *     到屏幕上的像素矩形。
 *
 * 一个场景可以被多个相机显示区域同时观察。场景本身不执行渲染；
 * my_renderer 在相机 pass 中绘制其子节点。
 *
 * 场景栈（由 my_game 管理）：
 *
 *   enter -> update -> pause -> update 跳过 -> resume -> update
 *     |                                                    |
 *     +--------------------- leave <-----------------------+
 *
 *   - enter 与 leave 在场景进入或离开栈时各调用一次。
 *   - pause 与 resume 由上层 modal 场景触发。暂停场景不执行 update，
 *     但仍然参与渲染。
 *   - 仅当 entered 非零且 paused 为零时调用 update。
 *
 * my_scene_ops 与 my_object_ops 分离：
 *   - my_object_ops 描述节点如何参与场景树。
 *   - my_scene_ops 描述世界如何参与场景栈。
 *   场景内部对象继续使用 my_object_ops 与实例监听器。
 *
 * 所有权：
 *   - my_scene_new 返回引用计数为 1 的对象。
 *   - my_scene_destroy 销毁整棵世界树，并释放调用者持有的引用。
 *   - my_camera_view 与场景栈持有强引用；任一持有者存在时，场景不会被提前
 *     释放。
 *   - my_game_push_scene 或 my_game_replace_scene 成功后，调用者持有的引用
 *     转移给场景栈；失败时调用者继续持有该引用。
 *
 * 事件：
 *   - 每个场景内嵌一个 my_dispatcher，根节点为场景对象。
 *   - my_game 将相机显示区域事件转换为世界坐标，并从栈顶向下派发。
 *   - focus、hover 与 pressed 状态按场景隔离，不与窗口 UI 派发器共享。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_SCENE_H
#define MICRO_YOUKAI_MY_SCENE_H

#include "my_event.h"

#define MY_SCENE_MAGIC 0x4D595343u /* 'MYSC' */

typedef struct my_scene my_scene;
typedef struct my_scene_ops my_scene_ops;

/* 场景层策略。
 *
 *   NORMAL   根场景。由 my_game_replace_scene 使用，不能直接 push。
 *   ADDITIVE 叠加层。下层场景继续 update、render 并接收输入。
 *   MODAL    模态层。下层场景停止 update 与输入，但继续参与渲染。
 *
 * 输入从栈顶向下派发，并在第一个 modal 层停止。存在多个 modal 层时，
 * 最上层 modal 及其上方所有场景构成活动区；其下方所有场景（包括更低的
 * modal 场景）均被暂停。
 */
typedef enum my_scene_mode {
    MY_SCENE_MODE_NORMAL = 0,
    MY_SCENE_MODE_ADDITIVE = 1,
    MY_SCENE_MODE_MODAL = 2
} my_scene_mode;

/* 场景生命周期回调。所有回调均可为 NULL。
 *
 * enter/leave   场景进入或离开栈时调用一次。enter 用于绑定输入和显示 UI；
 *               leave 用于撤销对应操作。
 * pause/resume  被 modal 场景覆盖或恢复时调用。暂停场景不执行 update。
 * update        在 entered && !paused 时每帧调用一次，dt 单位为秒。
 *
 * 回调中不得直接销毁场景。切换场景应使用 my_game_push_scene、
 * my_game_pop_scene 或 my_game_replace_scene；这些操作在当前帧末尾统一
 * 应用。
 */
struct my_scene_ops {
    void (*enter)(my_scene* self);
    void (*leave)(my_scene* self);
    void (*pause)(my_scene* self);
    void (*resume)(my_scene* self);
    void (*update)(my_scene* self, double dt);
};

struct my_scene {
    my_game_obj base;               /* R1：场景根同时是 game object */
    struct my_window* window;       /* 弱引用，用于事件回填 */
    my_dispatcher input;            /* 世界命中、焦点与捕获 */

    const my_scene_ops* ops;        /* 可为 NULL 的生命周期回调 */
    void* userdata;                 /* 原样传递给 ops 回调 */
    my_scene_mode mode;             /* 由场景栈管理器写入 */
    int entered;                    /* 非零表示当前位于场景栈中 */
    int paused;                     /* 非零表示被 modal 场景暂停 */
    unsigned long update_count;     /* 已完成的 update 次数，用于诊断 */

    uint32_t magic;
};

_Static_assert(offsetof(my_scene, base) == 0,
               "my_scene: base must be the first member");

/* 创建空场景。window 用于事件回填。 */
my_scene* my_scene_new(struct my_window* window, const char* name);
void my_scene_destroy(my_scene* self);
int my_scene_valid(const my_scene* self);

/* 相机显示区域与场景栈使用的强引用接口。 */
void my_scene_get(my_scene* self);
void my_scene_put(my_scene* self);

my_dispatcher* my_scene_dispatcher(my_scene* self);

/* 派发一个 wx/wy 已为世界坐标的事件。my_camera_view 负责屏幕坐标到
 * 世界坐标的转换。 */
int my_scene_dispatch(my_scene* self, my_event* ev);

/* ==========================================================================
 * 场景生命周期
 * ========================================================================== */

/* 绑定生命周期回调。若需要在 enter 中观察创建期状态，应在场景进入栈之前
 * 调用。userdata 不被接管。场景已 enter 后再修改 ops 不会重放 enter。 */
void my_scene_set_ops(my_scene* self, const my_scene_ops* ops, void* userdata);
const my_scene_ops* my_scene_get_ops(const my_scene* self);
void* my_scene_userdata(const my_scene* self);

/* 生命周期通知。my_game 自动调用；底层用户和测试也可直接调用。
 * 四个函数均为幂等操作。 */
void my_scene_enter(my_scene* self);
void my_scene_leave(my_scene* self);
void my_scene_pause(my_scene* self);
void my_scene_resume(my_scene* self);

/* 仅在 entered && !paused 时调用 update 回调，并在调用前递增
 * update_count。 */
void my_scene_update(my_scene* self, double dt);

int my_scene_entered(const my_scene* self);
int my_scene_paused(const my_scene* self);
int my_scene_active(const my_scene* self);
my_scene_mode my_scene_get_mode(const my_scene* self);
unsigned long my_scene_update_count(const my_scene* self);

#endif /* MICRO_YOUKAI_MY_SCENE_H */
