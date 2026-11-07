/* ===========================================================================
 * include/my_object.h —— my_object：本项目所有 my_* 类型的根对象
 *
 * 写法参照 Linux 内核的 OOP 约定（kobject / kref / file_operations /
 * list_head / container_of），把 C 里靠"约定"维持的东西固化成可检查的规则。
 *
 *   R1  嵌入即继承：基类必须是派生结构体的首成员（偏移 0），
 *       `(my_base*)derived` 与 `&derived->base` 是同一地址；跨层反查用
 *       MY_CONTAINER_OF（对应内核的 container_of）。
 *       is-a（向上转型）用强转，has-a（向下转型）用 container_of。
 *
 *   R2  magic 校验：根对象带 MY_OBJECT_MAGIC，每个公开 API 入口先校验；
 *       派生类型可再各自带一个 magic，用于强转前的误用检查（内核里
 *       struct sock 的 sk_magic 是同一思路，只在 DEBUG 生效）。
 *
 *   R3  vtable 是数据不是语言特性：行为集中在 const my_object_ops，
 *       静态常量实例、可共享、可为 NULL（NULL = 无该行为，不做空实现）。
 *       ops 绝不放在栈上，也不在运行期改。
 *
 *   R4  两阶段构造：my_object_init 只填字段、不分配、不碰外部资源；
 *       my_object_new = 分配 + init。构造期不做 I/O（读图、开窗口一律
 *       放到 ops->init 或首次 flush，对应内核"不在原子上下文里分配"）。
 *
 *   R5  名字由对象独占：set_name 拷贝而非借用指针（kobject_set_name 语义），
 *       避免调用方栈/临时缓冲悬垂。
 *
 *   R6  引用计数 + 延迟释放：my_ref 对应 kref；get/put 成对，最后一个 put
 *       才调 ops->release。release 必须释放整块对象内存（派生结构体更大，
 *       根对象不认识它），可复用 my_object_free。
 *
 *   R7  侵入式双向循环链表：sibling / children 都是 my_list_head，
 *       对应 struct list_head。相比手稿里的 child_head + next_sibling 单链，
 *       O(1) 删除、O(1) 反查、遍历中删除安全。
 *
 *   R8  树的所有权：add_child 成功即把 child 的所有权交给 parent（不再额外
 *       get），del_child / 父节点销毁时 put 一次。因此：
 *         - 有 parent 的对象不许直接 put（先 del_child），调试期断言；
 *         - 有 children 的对象不许直接 put（先 my_object_destroy），
 *           否则调试期告警并强制清理，避免泄漏。
 *       父不 get 子、子不 get 父，避免环。
 *
 *   R9  返回值一律 int + 负 errno（内核约定）：MY_OK=0 成功，
 *       负值是错误码。这解决了手稿里 `int on_flush(...)` 语义空白的问题。
 *
 *   R10 回调纪律：ops->flush 返回 MY_OK 继续遍历，返回其它值表示中止本帧
 *       （引擎记录错误并停），语义等同于内核 notifier 的 stop。回调里不得
 *       destroy 自己或正在遍历的兄弟节点；需要销毁时只置 DEAD 标志，
 *       由引擎在帧末统一回收。
 *
 *   R11 命名与文件：类型/函数/字段一律小写 + 下划线，前缀 my_；
 *       宏与常量全大写 MY_*（内核惯例）；一类型一文件
 *       （my_object.h / my_object.c）；派生类型只 include 直接父层。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_OBJECT_H
#define MICRO_YOUKAI_MY_OBJECT_H

#include <stddef.h>
#include <stdint.h>

/* --------------------------------------------------------------------------
 * R9：错误码
 * -------------------------------------------------------------------------- */
#define MY_OK       0
#define MY_ENOENT   (-2)    /* 对象不存在 */
#define MY_EIO      (-5)    /* 输入输出或设备操作失败 */
#define MY_ENOMEM   (-12)   /* 内存不足 */
#define MY_EBUSY    (-16)   /* 状态冲突：已挂载 / 有子节点 / 重复操作 */
#define MY_ENODEV   (-19)   /* 设备不可用 */
#define MY_EINVAL   (-22)   /* 参数非法 */

/* R2：根对象魔法值（"MYOB"） */
#define MY_OBJECT_MAGIC 0x4D594F42u

/* R1：由成员地址反查宿主结构体（内核 container_of 同义） */
#define MY_CONTAINER_OF(ptr, type, member) \
    ((type*)(void*)((char*)(ptr) - offsetof(type, member)))

typedef struct my_object     my_object;
typedef struct my_object_ops my_object_ops;
typedef struct my_list_head  my_list_head;
typedef struct my_ref        my_ref;

/* --------------------------------------------------------------------------
 * R7：侵入式双向循环链表（对应 struct list_head）
 * 用法：把 my_list_head 当成员嵌进自己的结构体，不需要额外节点分配。
 * -------------------------------------------------------------------------- */
struct my_list_head {
    my_list_head* next;
    my_list_head* prev;
};

#define MY_LIST_HEAD_INIT(name) { &(name), &(name) }

/* 初始化一个空链表头（链表头本身也是循环的一环） */
static inline void my_list_init(my_list_head* head) {
    head->next = head;
    head->prev = head;
}

/* 链表是否为空 */
static inline int my_list_empty(const my_list_head* head) {
    return head->next == (const my_list_head*)head;
}

/* --------------------------------------------------------------------------
 * R6：引用计数（当前约定仅在主线程使用）
 * 跨线程时必须换成原子操作，不要在回调里依赖它做同步。
 * -------------------------------------------------------------------------- */
struct my_ref {
    long count;
};

/* --------------------------------------------------------------------------
 * 事件前向声明（定义在 my_event.h，避免头文件循环）
 * -------------------------------------------------------------------------- */
struct my_event;

/* --------------------------------------------------------------------------
 * R3：行为表（对应 file_operations / kobject_type）
 * 全部可空：没有实现就等于"没有该行为"，不要写空壳函数。
 * -------------------------------------------------------------------------- */
struct my_object_ops {
    const char* type_name;                      /* 调试/日志用类型名，建议非空 */

    /* 首次挂载（add_child / set_root）时调用一次；返回非 MY_OK 则挂载失败 */
    int  (*init)(my_object* self);

    /* 每帧：delta 单位秒；返回非 MY_OK 表示中止本帧遍历（R10） */
    int  (*flush)(my_object* self, float delta);

    /* 渲染回调：由引擎按 z 排序后调用，无返回值 */
    void (*render)(my_object* self);

    /* 引用归零时调用：必须释放整块对象内存（R6），可调用 my_object_free */
    void (*release)(my_object* self);

    /* 事件处理：返回 MY_EV_CONSUMED 表示已处理、停止冒泡（见 my_event.h）。
     * 放在最后，老的 5 项位置初始化仍然兼容 */
    int  (*event)(my_object* self, struct my_event* ev);
};

/* --------------------------------------------------------------------------
 * 根对象
 * -------------------------------------------------------------------------- */
struct my_object {
    uint32_t magic;                 /* R2 */
    my_ref   ref;                   /* R6 */
    const my_object_ops* ops;       /* R3 */

    char*      name;                 /* R5：本对象独占，可能为 NULL */
    my_object* parent;              /* 可空；不持有对象引用（R8） */

    my_list_head children;          /* 子节点链表的头（嵌在本对象里） */
    my_list_head sibling;           /* 挂到 parent->children 上的节点 */
    my_list_head listeners;         /* 实例事件监听器（my_listener）链表头 */

    void* private_data;             /* 每实例私有数据 */
    unsigned int flags;             /* 内部状态位，外部不要直接改 */
    unsigned int pick_version;      /* 根节点子树拾取版本，由 setter 递增 */
};

/* ==========================================================================
 * 生命周期
 * ========================================================================== */

/* 分配并初始化一个根对象；name 会被拷贝，可为 NULL。失败返回 NULL */
my_object* my_object_new(const my_object_ops* ops, const char* name);

/* R4 两阶段构造的第一步：只填字段，不分配、不调用 ops->init。
 * 供内嵌在更大结构体里（或静态分配）的对象使用；返回错误码 */
int my_object_init(my_object* self, const my_object_ops* ops, const char* name);

/* R6：增加引用 */
void my_object_get(my_object* self);

/* R6：减少引用，归零时调 ops->release。
 * R8：对象仍有 parent 或仍有 children 时属于误用（调试期会告警并清理） */
void my_object_put(my_object* self);

/* R8：销毁整棵子树 —— 深度优先销毁所有子节点，再解除与父节点的关系并 put */
void my_object_destroy(my_object* self);

/* R6 辅助：释放名字与对象自身，供派生类型的 ops->release 复用 */
void my_object_free(my_object* self);

/* R2 辅助：magic 是否有效（供派生类型强转前检查） */
int my_object_valid(const my_object* self);

/* ==========================================================================
 * 场景树
 * ========================================================================== */

/* 把 child 挂到 parent 末尾（同层渲染顺序 = 添加顺序）。
 * R8：成功即转移所有权；child 必须尚未挂载。失败时状态不变 */
int my_object_add_child(my_object* parent, my_object* child);

/* 解除 child 与父节点的关系，并对 child 做一次 put（R8） */
int my_object_del_child(my_object* child);

/* 首次挂载时执行 ops->init，幂等（引擎的 set_root 也调用它） */
int my_object_activate(my_object* self);

/* 遍历：同层按添加顺序。空树返回 NULL */
my_object *my_object_first_child(const my_object* self);
my_object *my_object_next_sibling(const my_object* self);
int        my_object_child_count(const my_object* self);

/* ==========================================================================
 * 属性
 * ========================================================================== */

/* R5：拷贝名字；传 NULL 表示清空 */
int         my_object_set_name(my_object* self, const char* name);
const char *my_object_name(const my_object* self);
my_object  *my_object_parent(const my_object* self);
int         my_object_set_private(my_object* self, void* data);
void       *my_object_private(const my_object* self);

/* ==========================================================================
 * 回调分发（引擎遍历时调用；对象为空或无对应 ops 时安全返回 MY_OK）
 * ========================================================================== */
int  my_object_flush(my_object* self, float delta);
void my_object_render(my_object* self);

#endif /* MICRO_YOUKAI_MY_OBJECT_H */
