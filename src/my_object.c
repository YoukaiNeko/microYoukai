/* ===========================================================================
 * src/my_object.c —— my_object 的约定实现
 *
 * 只实现"约定本身"：生命周期、引用计数、场景树链接、回调分发。
 * 不含任何渲染 / 平台 / 业务逻辑 —— 那些属于派生类型各自的 ops 实现。
 * =========================================================================== */
#include "core/my_object.h"

#include "core/my_event.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 内部状态位（外部不要直接读写） */
#define MY_OBJ_F_INITED 0x0001u   /* ops->init 已成功执行过 */
#define MY_OBJ_F_DEAD   0x0002u   /* 已标记待回收（R10） */

/* --------------------------------------------------------------------------
 * 内部工具
 * -------------------------------------------------------------------------- */

/* R5：名字拷贝用，不依赖 strdup（C89） */
static char* my_strdup(const char* s) {
    size_t len;
    char* copy;

    if (s == NULL) {
        return NULL;
    }
    len = strlen(s) + 1u;
    copy = (char*)malloc(len);
    if (copy != NULL) {
        memcpy(copy, s, len);
    }
    return copy;
}

/* R1/R7：把链表节点地址换成宿主 my_object 地址 */
static my_object* my_object_from_sibling(const my_list_head* node) {
    return MY_CONTAINER_OF((my_list_head* )(void* )node, my_object, sibling);
}

/* 把 node 插到 head 之前（即链表尾部，保持添加顺序） */
static void my_list_add_tail(my_list_head* node, my_list_head* head) {
    node->prev       = head->prev;
    node->next       = head;
    head->prev->next = node;
    head->prev       = node;
}

/* 从链表上摘除自身，并恢复成孤立节点 */
static void my_list_del(my_list_head* node) {
    node->prev->next = node->next;
    node->next->prev = node->prev;
    node->next = node;
    node->prev = node;
}

/* R8 辅助：child 是否已经是 parent 的祖先（防止挂出环） */
static int my_object_is_ancestor(const my_object* ancestor, const my_object* node) {
    const my_object *walk;

    for (walk = node; walk != NULL; walk = walk->parent) {
        if (walk == ancestor) {
            return 1;
        }
    }
    return 0;
}

/* R6：最后一个引用释放时调用；派生类型可接 ops->release 做自己的清理 */
static void my_object_release(my_object* self) {
    if (self->ops != NULL && self->ops->release != NULL) {
        self->ops->release(self);          /* 约定：release 必须释放整块内存 */
        return;
    }
    my_object_free(self);                 /* 没有 release 就按根对象回收 */
}

/* --------------------------------------------------------------------------
 * R2：有效性检查
 * -------------------------------------------------------------------------- */
int my_object_valid(const my_object* self) {
    return self != NULL && self->magic == MY_OBJECT_MAGIC;
}

/* --------------------------------------------------------------------------
 * R4：两阶段构造
 * -------------------------------------------------------------------------- */
int my_object_init(my_object* self, const my_object_ops* ops, const char* name) {
    char* copy;

    if (self == NULL) {
        return MY_EINVAL;
    }

    copy = my_strdup(name);              /* R5 */
    if (name != NULL && copy == NULL) {
        return MY_ENOMEM;
    }

    self->magic        = MY_OBJECT_MAGIC;
    self->ref.count    = 1;               /* 调用者持有一个引用 */
    self->ops          = ops;
    self->name         = copy;
    self->parent       = NULL;
    self->private_data = NULL;
    self->flags        = 0;
    self->pick_version = 0;

    my_list_init(&self->children);
    my_list_init(&self->sibling);
    my_list_init(&self->listeners);

    return MY_OK;
}

my_object* my_object_new(const my_object_ops* ops, const char* name) {
    my_object* self = (my_object*)malloc(sizeof(*self));

    if (self == NULL) {
        return NULL;
    }
    if (my_object_init(self, ops, name) != MY_OK) {
        free(self);
        return NULL;
    }
    return self;
}

/* --------------------------------------------------------------------------
 * R6：引用计数
 * -------------------------------------------------------------------------- */
void my_object_get(my_object* self) {
    if (!my_object_valid(self)) {
        return;
    }
    self->ref.count++;
}

void my_object_put(my_object* self) {
    if (!my_object_valid(self)) {
        return;
    }
    if (self->ref.count <= 0) {
        fprintf(stderr, "[my_object] put() on zero refcount: %s\n",
                self->name != NULL ? self->name : "(null)");
        return;
    }

    if (--self->ref.count > 0) {
        return;
    }

    /* R8：正常路径应先 destroy / del_child；这里做兜底清理并提示误用 */
    if (!my_list_empty(&self->children)) {
        fprintf(stderr, "[my_object] put() on object with children: %s\n",
                self->name != NULL ? self->name : "(null)");
        while (!my_list_empty(&self->children)) {
            my_object_destroy(my_object_from_sibling(self->children.next));
        }
    }
    if (self->parent != NULL) {
        fprintf(stderr, "[my_object] put() on attached object: %s\n",
                self->name != NULL ? self->name : "(null)");
        my_list_del(&self->sibling);
        self->parent = NULL;
    }

    my_object_release(self);
}

/* --------------------------------------------------------------------------
 * R6 辅助：供派生类型的 ops->release 复用（释放名字 + 对象本体）
 * -------------------------------------------------------------------------- */
void my_object_free(my_object* self) {
    if (self == NULL) {
        return;
    }
    /* 缓存/弱引用都可能还指向这个对象，先统一失效 */
    my_event_pick_invalidate();
    my_event_target_gone(self);

    /* 实例监听器随对象一起释放 */
    while (!my_list_empty(&self->listeners)) {
        my_listener* listener = MY_CONTAINER_OF(self->listeners.next,
                                                my_listener, node);
        my_object_unlisten(listener);
    }

    free(self->name);
    self->name  = NULL;
    self->magic = 0;                      /* R2：释放后立即失效，便于抓悬垂指针 */
    free(self);
}

/* --------------------------------------------------------------------------
 * R8：销毁整棵子树
 * -------------------------------------------------------------------------- */
void my_object_destroy(my_object* self) {
    if (!my_object_valid(self)) {
        return;
    }

    /* 深度优先：先清空自己持有的子节点，每个子节点都会被 del_child 掉一次 put */
    while (!my_list_empty(&self->children)) {
        my_object *child = my_object_from_sibling(self->children.next);
        my_object_destroy(child);
    }

    /* 再解除与父节点的关系（del_child 内部会对自己 put 一次） */
    if (self->parent != NULL) {
        (void)my_object_del_child(self);
        return;
    }

    my_object_put(self);
}

/* --------------------------------------------------------------------------
 * 场景树
 * -------------------------------------------------------------------------- */
int my_object_add_child(my_object* parent, my_object* child) {
    int ret;

    if (!my_object_valid(parent) || !my_object_valid(child)) {
        return MY_EINVAL;
    }
    if (parent == child) {
        return MY_EINVAL;
    }
    if (child->parent != NULL) {          /* 已挂载：一棵树里只能有一个父 */
        return MY_EBUSY;
    }
    if (my_object_is_ancestor(child, parent)) {   /* 不许挂出环 */
        return MY_EINVAL;
    }

    /* R7：尾部插入，保证同层渲染顺序 = 添加顺序 */
    my_list_add_tail(&child->sibling, &parent->children);
    child->parent = parent;

    ret = my_object_activate(child);
    if (ret != MY_OK) {                   /* 挂载失败要回滚，状态保持"未挂载" */
        my_list_del(&child->sibling);
        child->parent = NULL;
        return ret;
    }
    my_event_pick_invalidate_obj(parent);
    return MY_OK;
}

int my_object_del_child(my_object* child) {
    my_object* parent;

    if (!my_object_valid(child)) {
        return MY_EINVAL;
    }
    if (child->parent == NULL) {
        return MY_EINVAL;
    }

    parent = child->parent;
    my_list_del(&child->sibling);
    child->parent = NULL;

    my_event_pick_invalidate_obj(parent);
    my_event_pick_invalidate_obj(child);
    my_object_put(child);                 /* R8：树持有的那一个引用在这里放掉 */
    return MY_OK;
}

int my_object_activate(my_object* self) {
    int ret;

    if (!my_object_valid(self)) {
        return MY_EINVAL;
    }
    if (self->flags & MY_OBJ_F_INITED) {
        return MY_OK;                     /* 幂等：只执行一次 */
    }
    if (self->ops == NULL || self->ops->init == NULL) {
        self->flags |= MY_OBJ_F_INITED;
        return MY_OK;
    }

    self->flags |= MY_OBJ_F_INITED;        /* 先置位，防止 init 里重入递归 */
    ret = self->ops->init(self);
    if (ret != MY_OK) {
        self->flags &= ~MY_OBJ_F_INITED;
        return ret;
    }
    /* init 可能改了尺寸/可见性，拾取缓存不能继续用 */
    my_event_pick_invalidate_obj(self);
    return MY_OK;
}

my_object* my_object_first_child(const my_object* self) {
    if (!my_object_valid(self) || my_list_empty(&self->children)) {
        return NULL;
    }
    return my_object_from_sibling(self->children.next);
}

my_object* my_object_next_sibling(const my_object* self) {
    if (!my_object_valid(self) || self->parent == NULL) {
        return NULL;
    }
    if (self->sibling.next == &self->parent->children) {
        return NULL;
    }
    return my_object_from_sibling(self->sibling.next);
}

int my_object_child_count(const my_object* self) {
    const my_list_head* node;
    int count = 0;

    if (!my_object_valid(self)) {
        return 0;
    }
    for (node = self->children.next; node != &self->children; node = node->next) {
        count++;
    }
    return count;
}

/* --------------------------------------------------------------------------
 * 属性
 * -------------------------------------------------------------------------- */
int my_object_set_name(my_object* self, const char* name) {
    char *copy;

    if (!my_object_valid(self)) {
        return MY_EINVAL;
    }

    copy = my_strdup(name);               /* R5：先拷贝再替换，失败不动原值 */
    if (name != NULL && copy == NULL) {
        return MY_ENOMEM;
    }

    free(self->name);
    self->name = copy;
    return MY_OK;
}

const char* my_object_name(const my_object* self) {
    return my_object_valid(self) ? self->name : NULL;
}

my_object* my_object_parent(const my_object* self) {
    return my_object_valid(self) ? self->parent : NULL;
}

int my_object_set_private(my_object* self, void* data) {
    if (!my_object_valid(self)) {
        return MY_EINVAL;
    }
    self->private_data = data;
    return MY_OK;
}

void* my_object_private(const my_object* self) {
    return my_object_valid(self) ? self->private_data : NULL;
}

/* --------------------------------------------------------------------------
 * R10：回调分发
 * -------------------------------------------------------------------------- */
int my_object_flush(my_object* self, float delta) {
    if (!my_object_valid(self) || self->ops == NULL || self->ops->flush == NULL) {
        return MY_OK;
    }
    return self->ops->flush(self, delta);
}

void my_object_render(my_object* self) {
    if (!my_object_valid(self) || self->ops == NULL || self->ops->render == NULL) {
        return;
    }
    self->ops->render(self);
}
