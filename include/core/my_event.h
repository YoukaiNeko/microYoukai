/* ===========================================================================
 * include/my_event.h —— 事件、监听器、派发器
 *
 * 三层：
 *   窗口（my_window_pump）把 SDL 事件翻译成 my_event
 *   派发器（my_dispatcher）负责决定"谁收到"：命中测试、焦点、捕获、冒泡
 *   对象通过 ops->event 或实例监听器处理
 *
 * 约定：
 *   - my_event 是栈上的 POD，不拥有任何资源；text 是内置缓冲，随事件拷贝。
 *   - 处理函数返回 MY_EV_CONSUMED 表示"我处理了，停止冒泡"；返回 MY_EV_CONTINUE 继续。
 *   - 监听器按 priority 从大到小调用；对象销毁时监听器节点自动释放。
 *   - 单线程、单窗口（和 my_window 的约束一致）。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_EVENT_H
#define MICRO_YOUKAI_MY_EVENT_H

#include "my_game_obj.h"

#define MY_EV_TEXT_MAX   64
#define MY_DISPATCH_QUEUE_MAX 64

/* --------------------------------------------------------------------------
 * 事件类型（按位做监听掩码，所以必须 < 32 个）
 * -------------------------------------------------------------------------- */
enum my_event_type {
    MY_EV_NONE = 0,
    MY_EV_QUIT,
    MY_EV_RESIZE,
    MY_EV_FOCUS_IN,
    MY_EV_FOCUS_OUT,
    MY_EV_KEY_DOWN,
    MY_EV_KEY_UP,
    MY_EV_TEXT,
    MY_EV_MOUSE_MOVE,
    MY_EV_MOUSE_DOWN,
    MY_EV_MOUSE_UP,
    MY_EV_MOUSE_ENTER,      /* 合成：指针进入对象 */
    MY_EV_MOUSE_LEAVE,      /* 合成：指针离开对象 */
    MY_EV_WHEEL,
    MY_EV_WINDOW_ENTER,
    MY_EV_WINDOW_LEAVE,
    MY_EV_GAMEPAD_ADDED,         /* 手柄接入；gamepad = 槽位 */
    MY_EV_GAMEPAD_REMOVED,       /* 手柄拔出；gamepad = 槽位 */
    MY_EV_GAMEPAD_BUTTON_DOWN,
    MY_EV_GAMEPAD_BUTTON_UP,
    MY_EV_GAMEPAD_AXIS,          /* gamepad_axis / gamepad_value */
    MY_EV_COUNT
};

#define MY_EV_MASK(type) (1u << (unsigned int)(type))

/* 事件标志 */
#define MY_EVF_HANDLED  (1u << 0)   /* 已被处理，停止冒泡 */
#define MY_EVF_CLICKED  (1u << 1)   /* UI 语义：一次完整点击（按下+在内部抬起） */

/* 派发阶段：先捕获（窗口->父节点），再目标，最后冒泡（父节点->窗口） */
#define MY_EV_PHASE_CAPTURE 1
#define MY_EV_PHASE_TARGET  2
#define MY_EV_PHASE_BUBBLE  3

/* 处理函数返回值 */
#define MY_EV_CONTINUE 0
#define MY_EV_CONSUMED 1

typedef struct my_event my_event;

struct my_event {
    int type;
    unsigned int flags;
    int phase;
    double time_ms;

    struct my_window* window;   /* 弱引用，只用于查询 */

    double px, py;              /* 像素坐标（窗口左上原点） */
    double wx, wy;              /* 世界坐标（米，左下原点） */

    int button;
    int pressed;                /* 0/1 */
    int key;                    /* SDL_Keycode */
    int scancode;
    int repeat;
    int mods;
    double wheel_x, wheel_y;

    int gamepad;                /* 槽位 0..3；-1 = 未知/无 */
    int gamepad_button;         /* SDL_CONTROLLER_BUTTON_* */
    int gamepad_axis;           /* SDL_CONTROLLER_AXIS_* */
    double gamepad_value;       /* 轴值 -1..1 */

    char text[MY_EV_TEXT_MAX];  /* MY_EV_TEXT 时有效 */

    my_game_obj* target;        /* 当前接收者，由派发器填 */
};

/* --------------------------------------------------------------------------
 * 实例监听器：挂在 my_object->listeners 上的侵入式链表节点
 * 生命周期：my_object_listen 分配，my_object_unlisten 释放；
 *           对象销毁时剩余节点由 my_object_free 统一释放。
 * -------------------------------------------------------------------------- */
typedef struct my_listener my_listener;

#define MY_LISTENER_CAPTURE (1u << 0)   /* 只在捕获阶段调用；普通监听器不设 */

struct my_listener {
    my_list_head node;
    unsigned int mask;          /* MY_EV_MASK(...) 的或 */
    unsigned int flags;         /* MY_LISTENER_* */
    int priority;               /* 大的先调用 */
    int (*call)(my_object* self, my_event* ev, void* userdata);
    void* userdata;
};

/* 普通监听器：目标阶段 + 冒泡阶段调用。
 * 返回值 MY_EV_CONSUMED 停止冒泡。 */
my_listener* my_object_listen(my_object* self, unsigned int mask, int priority,
                              int (*call)(my_object*, my_event*, void*),
                              void* userdata);

/* 捕获监听器：沿窗口到目标父节点的路径先调用，早于目标/冒泡；
 * 在目标阶段也会调用一次。返回 MY_EV_CONSUMED 可以拦截整个事件。 */
my_listener* my_object_listen_capture(my_object* self, unsigned int mask,
                                      int priority,
                                      int (*call)(my_object*, my_event*, void*),
                                      void* userdata);
void my_object_unlisten(my_listener* listener);

/* --------------------------------------------------------------------------
 * 全局通知链（内核 notifier 风格）：在场景派发之前看到所有事件。
 * 用于输入映射、调试日志等"旁观者"。
 * -------------------------------------------------------------------------- */
typedef struct my_notifier my_notifier;

struct my_notifier {
    my_list_head node;
    int priority;
    int (*call)(my_notifier* self, my_event* ev);
    void* data;
};

/* --------------------------------------------------------------------------
 * 派发器：一个窗口一个，内嵌在 my_window 里
 * -------------------------------------------------------------------------- */
typedef struct my_dispatcher my_dispatcher;

typedef struct my_pick_item {
    my_game_obj* obj;
    double z;
    int seq;
} my_pick_item;

struct my_dispatcher {
    struct my_window* window;
    my_game_obj* root;          /* 事件树的根：窗口（UI）或 my_scene（世界） */

    my_event queue[MY_DISPATCH_QUEUE_MAX];
    int queue_head;
    int queue_tail;
    int queue_count;
    unsigned int dropped;

    my_game_obj* focus;         /* 弱引用，派发前用 magic 校验 */
    my_game_obj* hover;
    my_game_obj* pressed;       /* 指针捕获的目标 */

    my_list_head notifiers;
    my_list_head active_link;   /* 引擎内部的“所有派发器”链表，用于清理弱引用 */

    my_pick_item* picks;        /* 拾取缓存：按 world_z 排好序的对象列表 */
    int pick_count;
    int pick_capacity;
    unsigned int pick_generation; /* 全局强制失效代号 */
    unsigned int pick_root_version; /* 根子树版本，局部失效 */
    unsigned int pick_rebuilds;   /* 重建次数，调试用 */
    int pick_ready;
    int pick_failed;
};

/* 下面三个生命周期/队列函数主要由 my_window 使用：
 *   init/free  由 my_window_new / window_release 调用；
 *   push/flush 由 my_window_pump 成对调用。
 * 自己内嵌派发器或注入合成事件时才需要直接使用。 */
void my_dispatcher_init(my_dispatcher* self, struct my_window* window);
void my_dispatcher_free(my_dispatcher* self);

/* 改变事件树的根。窗口派发器默认根是窗口；my_scene 的派发器根是 scene。
 * root == NULL 时退回 window。切换根会让拾取缓存失效。 */
void my_dispatcher_set_root(my_dispatcher* self, my_game_obj* root);

void my_dispatcher_push(my_dispatcher* self, const my_event* ev);
int  my_dispatcher_flush(my_dispatcher* self);
int  my_dispatcher_dispatch_now(my_dispatcher* self, my_event* ev);

my_notifier* my_dispatcher_notifier_add(my_dispatcher* self, int priority,
                                        int (*call)(my_notifier*, my_event*),
                                        void* data);
void my_dispatcher_notifier_del(my_notifier* self);

my_game_obj* my_dispatcher_focus(const my_dispatcher* self);
my_game_obj* my_dispatcher_hover(const my_dispatcher* self);
my_game_obj* my_dispatcher_pressed(const my_dispatcher* self);
void my_dispatcher_set_focus(my_dispatcher* self, my_game_obj* obj);
void my_dispatcher_clear_hover(my_dispatcher* self);
/* 窗口失焦/指针离开窗口时用：丢掉 hover 和 pressed，避免拖拽卡死 */
void my_dispatcher_clear_pointer(my_dispatcher* self);
my_game_obj* my_dispatcher_pick(my_dispatcher* self, double wx, double wy);

unsigned int my_dispatcher_dropped(const my_dispatcher* self);
unsigned int my_dispatcher_pick_rebuilds(const my_dispatcher* self);

/* 内部：对象销毁时清理 focus/hover/pressed（由 my_object_free 调用） */
void my_event_target_gone(my_object* obj);

/* 内部：z 排序、可见性、可拾取性或树结构变化时让拾取缓存失效。
 * 纯位置/旋转/缩放/锚点变化不需要失效：命中测试读取实时 world transform。
 * my_event_pick_invalidate 强制所有派发器失效；
 * my_event_pick_invalidate_obj 只递增该对象所在根子树的版本。 */
void my_event_pick_invalidate(void);
void my_event_pick_invalidate_obj(my_object* obj);

#endif /* MICRO_YOUKAI_MY_EVENT_H */
