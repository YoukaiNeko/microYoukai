/* ===========================================================================
 * include/core/my_object.h - my_object：所有 my_* 类型的纯类型系统基类
 *
 * 这一层只负责“对象是什么”，不负责“对象做什么”：
 *   - 引用计数；
 *   - 父子/兄弟对象图；
 *   - 名字与 private_data；
 *   - 实例监听器链表节点；
 *   - 类型描述（type_name + release）。
 *
 * 行为回调（init/flush/render/event）属于各分支自己的 ops：
 *   - my_game_obj_ops：2D 世界对象；
 *   - my_ui_node_ops：像素 UI 节点。
 *
 * 约定：
 *   R1 嵌入即继承：基类必须是派生结构体的首成员，偏移 0。
 *   R2 magic 校验：根对象带 MY_OBJECT_MAGIC。
 *   R3 类型描述是数据：const my_object_type，静态常量、可共享。
 *   R4 两阶段构造：init 只填字段；new = 分配 + init。
 *   R5 名字由对象独占，set_name 拷贝。
 *   R6 引用计数：最后一个 put 调 type->release；release 必须释放整块内存。
 *   R7 侵入式双向循环链表。
 *   R8 树的所有权：add_child 成功即把 child 的所有权交给 parent；
 *      del_child / 父节点销毁时 put 一次。父不 get 子、子不 get 父。
 *      本层 add_child 只做链接，不触发分支的 activate/拾取失效。
 *   R9 返回值一律 int + 负 errno。
 *   R10 回调不得在遍历中销毁节点；需要时置 DEAD，由引擎帧末回收。
 *   R11 命名小写下划线，一类型一文件。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_OBJECT_H
#define MICRO_YOUKAI_MY_OBJECT_H

#include <stddef.h>
#include <stdint.h>

/* R9：错误码 */
#define MY_OK       0
#define MY_ENOENT   (-2)
#define MY_EIO      (-5)
#define MY_ENOMEM   (-12)
#define MY_EBUSY    (-16)
#define MY_ENODEV   (-19)
#define MY_EINVAL   (-22)

/* R2：根对象魔法值（"MYOB"） */
#define MY_OBJECT_MAGIC 0x4D594F42u

/* R1：由成员地址反查宿主结构体 */
#define MY_CONTAINER_OF(ptr, type, member) \
    ((type*)(void*)((char*)(ptr) - offsetof(type, member)))

typedef struct my_object      my_object;
typedef struct my_object_type my_object_type;
typedef struct my_list_head   my_list_head;
typedef struct my_ref         my_ref;

/* R7：侵入式双向循环链表 */
struct my_list_head {
    my_list_head* next;
    my_list_head* prev;
};

#define MY_LIST_HEAD_INIT(name) { &(name), &(name) }

static inline void my_list_init(my_list_head* head) {
    head->next = head;
    head->prev = head;
}

static inline int my_list_empty(const my_list_head* head) {
    return head->next == (const my_list_head*)head;
}

/* R6：引用计数（当前约定仅在主线程使用） */
struct my_ref {
    long count;
};

/* 事件前向声明（定义在 my_event.h） */
struct my_event;

/* --------------------------------------------------------------------------
 * R3：类型描述
 *
 * release 是唯一必须由类型系统调用的行为；它负责释放整块派生对象内存。
 * init/flush/render/event 不在这里，放到 my_game_obj_ops / my_ui_node_ops。
 * -------------------------------------------------------------------------- */
struct my_object_type {
    const char* type_name;                  /* 调试/日志用，建议非空 */
    void (*release)(my_object* self);       /* 引用归零时调用 */
};

/* --------------------------------------------------------------------------
 * 根对象
 * -------------------------------------------------------------------------- */
struct my_object {
    uint32_t magic;                 /* R2 */
    my_ref   ref;                   /* R6 */
    const my_object_type* type;     /* R3 */

    char*      name;                /* R5：本对象独占，可能为 NULL */
    my_object* parent;              /* 可空；不持有对象引用（R8） */

    my_list_head children;          /* 子节点链表头 */
    my_list_head sibling;           /* 挂到 parent->children 上的节点 */
    my_list_head listeners;         /* 实例监听器（my_listener）链表头 */

    void* private_data;
    unsigned int flags;             /* 内部状态位，外部不要直接改 */
};

/* ==========================================================================
 * 生命周期
 * ========================================================================== */

/* 分配并初始化一个根对象；name 会被拷贝，可为 NULL。失败返回 NULL */
my_object* my_object_new(const my_object_type* type, const char* name);

/* 两阶段构造第一步：只填字段，不分配、不调用任何回调。 */
int my_object_init(my_object* self, const my_object_type* type, const char* name);

void my_object_get(my_object* self);
void my_object_put(my_object* self);

/* 销毁整棵子树：深度优先销毁子节点，再解除与父节点的关系并 put。 */
void my_object_destroy(my_object* self);

/* 释放名字与对象自身；供派生类型的 release 在完成资源清理后复用。
 * 注意：本函数不清理监听器和事件派发器弱引用，派生 release 应先调用
 * my_event_object_cleanup()。 */
void my_object_free(my_object* self);

int my_object_valid(const my_object* self);
const char* my_object_type_name(const my_object* self);

/* ==========================================================================
 * 对象图
 * ========================================================================== */

/* 只做链接；不调用分支 activate，也不让拾取缓存失效。
 * 分支包装函数（my_game_obj_add_child / my_ui_node_add_child）负责那些事。 */
int my_object_add_child(my_object* parent, my_object* child);
int my_object_del_child(my_object* child);

my_object *my_object_first_child(const my_object* self);
my_object *my_object_next_sibling(const my_object* self);
int        my_object_child_count(const my_object* self);

/* ==========================================================================
 * 属性
 * ========================================================================== */
int         my_object_set_name(my_object* self, const char* name);
const char *my_object_name(const my_object* self);
my_object  *my_object_parent(const my_object* self);
int         my_object_set_private(my_object* self, void* data);
void       *my_object_private(const my_object* self);

#endif /* MICRO_YOUKAI_MY_OBJECT_H */
