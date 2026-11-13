/* ===========================================================================
 * include/core/my_stage.h - 轻量场景栈
 *
 * 只负责：
 *   - push / pop / replace；
 *   - NORMAL / ADDITIVE / MODAL 策略；
 *   - 延迟到帧末统一应用；
 *   - enter/leave、pause/resume 与 UI 层 attach/detach。
 *
 * 不拥有 window/renderer/audio/input，也不规定绘制顺序；应用负责
 * update/draw/事件路由。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_STAGE_H
#define MICRO_YOUKAI_MY_STAGE_H

#include "my_object.h"
#include "my_scene.h"

#define MY_STAGE_MAGIC 0x4D595354u /* 'MYST' */

typedef struct my_stage my_stage;
struct my_window;

my_stage* my_stage_new(struct my_window* window);
void my_stage_free(my_stage* self);
int my_stage_valid(const my_stage* self);

/* 成功时接管调用者持有的 scene 引用；失败/入队失败时调用者仍需 destroy。 */
int my_stage_push(my_stage* self, my_scene* scene, my_scene_mode mode);
int my_stage_pop(my_stage* self);
int my_stage_replace(my_stage* self, my_scene* scene);

/* 立即应用排队的切换。 */
int my_stage_apply(my_stage* self);

int my_stage_scene_count(const my_stage* self);
my_scene* my_stage_scene_at(const my_stage* self, int index);
my_scene* my_stage_top(const my_stage* self);
my_scene* my_stage_bottom(const my_stage* self);

#endif /* MICRO_YOUKAI_MY_STAGE_H */
