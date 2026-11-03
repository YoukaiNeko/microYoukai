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
    MY_EV_COUNT
};

#define MY_EV_MASK(type) (1u << (unsigned int)(type))

/* 事件标志 */
#define MY_EVF_HANDLED  (1u << 0)   /* 已被处理，停止冒泡 */
#define MY_EVF_CLICKED  (1u << 1)   /* UI 语义：一次完整点击（按下+在内部抬起） */

/* 派发阶段 */
#define MY_EV_PHASE_TARGET 1
#define MY_EV_PHASE_BUBBLE 2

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
    char text[MY_EV_TEXT_MAX];  /* MY_EV_TEXT 时有效 */

    my_game_obj* target;        /* 当前接收者，由派发器填 */
};

/* --------------------------------------------------------------------------
 * 实例监听器：挂在 my_object->listeners 上的侵入式链表节点
 * 生命周期：my_object_listen 分配，my_object_unlisten 释放；
 *           对象销毁时剩余节点由 my_object_free 统一释放。
 * -------------------------------------------------------------------------- */
typedef struct my_listener my_listener;

struct my_listener {
    my_list_head node;
    unsigned int mask;          /* MY_EV_MASK(...) 的或 */
    int priority;               /* 大的先调用 */
    int (*call)(my_object* self, my_event* ev, void* userdata);
    void* userdata;
};

my_listener* my_object_listen(my_object* self, unsigned int mask, int priority,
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

    my_event queue[MY_DISPATCH_QUEUE_MAX];
    int queue_head;
    int queue_tail;
    int queue_count;
    unsigned int dropped;

    my_game_obj* focus;         /* 弱引用，派发前用 magic 校验 */
    my_game_obj* hover;
    my_game_obj* pressed;       /* 指针捕获的目标 */

    my_list_head notifiers;

    my_pick_item* picks;
    int pick_count;
    int pick_capacity;
};

void my_dispatcher_init(my_dispatcher* self, struct my_window* window);
void my_dispatcher_free(my_dispatcher* self);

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
my_game_obj* my_dispatcher_pick(my_dispatcher* self, double wx, double wy);

unsigned int my_dispatcher_dropped(const my_dispatcher* self);

/* 内部：对象销毁时清理 focus/hover/pressed（由 my_object_free 调用） */
void my_event_target_gone(my_object* obj);

#endif /* MICRO_YOUKAI_MY_EVENT_H */
