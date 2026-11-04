/* ===========================================================================
 * include/core/my_scene.h —— my_scene：独立于窗口的虚拟世界根
 *
 * 分层：
 *   - 窗口（my_window）只负责屏幕空间：UI、相机显示区域；
 *   - 世界对象挂在 my_scene 下，不占窗口场景树；
 *   - my_camera 是虚拟世界里的机位，my_camera_view 是屏幕上的显示矩形。
 *
 * 一个 scene 可以被多个 camera_view 同时观察；scene 自己不做渲染，
 * 由 my_renderer 的 camera pass 绘制它的子节点。
 *
 * 所有权：
 *   - my_scene_new 返回引用计数 1；
 *   - my_scene_destroy 销毁整个场景（子对象一起走），并放掉调用者那一份；
 *   - my_camera_view 会强引用 scene，所以 view 还活着时 scene 不会提前释放。
 *
 * 事件：
 *   - scene 内嵌一个 my_dispatcher，根是 scene 自己；
 *   - 相机显示区域把屏幕坐标换算成世界坐标后，调 my_scene_dispatch；
 *   - focus/hover/pressed 都是 per-scene 的，不会和 UI 的派发器混在一起。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_SCENE_H
#define MICRO_YOUKAI_MY_SCENE_H

#include "my_event.h"

#define MY_SCENE_MAGIC 0x4D595343u /* 'MYSC' */

typedef struct my_scene my_scene;

struct my_scene {
    my_game_obj base;               /* R1：场景根也是 game_obj，可挂子节点 */
    struct my_window* window;       /* 弱引用；事件里的 window 指针用 */
    my_dispatcher input;            /* 世界自己的命中/焦点/捕获 */
    uint32_t magic;
};

_Static_assert(offsetof(my_scene, base) == 0,
               "my_scene: base must be the first member");

/* 创建一个空场景；window 用于事件回填（单窗口约束下通常就是那个窗口） */
my_scene* my_scene_new(struct my_window* window, const char* name);
void my_scene_destroy(my_scene* self);
int my_scene_valid(const my_scene* self);

/* 强引用，供 my_camera_view 等长期持有 */
void my_scene_get(my_scene* self);
void my_scene_put(my_scene* self);

my_dispatcher* my_scene_dispatcher(my_scene* self);

/* 把已经是世界坐标的事件派发进场景；相机显示区域负责做坐标换算 */
int my_scene_dispatch(my_scene* self, my_event* ev);

#endif /* MICRO_YOUKAI_MY_SCENE_H */
