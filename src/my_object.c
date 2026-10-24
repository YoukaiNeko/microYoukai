/* ===========================================================================
 * src/my_object.c —— my_object 的约定实现
 *
 * 只实现"约定本身"：生命周期、引用计数、场景树链接、回调分发。
 * 不含任何渲染 / 平台 / 业务逻辑 —— 那些属于派生类型各自的 ops 实现。
 * =========================================================================== */
#include "my_object.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 内部状态位（外部不要直接读写） */
#define MY_OBJ_F_INITED 0x0001u   /* ops->init 已成功执行过 */
#define MY_OBJ_F_DEAD   0x0002u   /* 已标记待回收（R10） */

/* --------------------------------------------------------------------------
 * 内部工具
 * -------------------------------------------------------------------------- */

/* R5：名字拷贝用，不依赖 strdup（C89 / 老 MinGW 也可用） */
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
static void my_object_release(my_object* obj) {
    if (obj->ops != NULL && obj->ops->release != NULL) {
        obj->ops->release(obj);          /* 约定：release 必须释放整块内存 */
        return;
    }
    my_object_free(obj);                 /* 没有 release 就按根对象回收 */
}

/* --------------------------------------------------------------------------
 * R2：有效性检查
 * -------------------------------------------------------------------------- */
int my_object_valid(const my_object* obj) {
    return obj != NULL && obj->magic == MY_OBJECT_MAGIC;
}

/* --------------------------------------------------------------------------
 * R4：两阶段构造
 * -------------------------------------------------------------------------- */
int my_object_init(my_object* obj, const my_object_ops* ops, const char* name) {
    char* copy;

    if (obj == NULL) {
        return MY_EINVAL;
    }

    copy = my_strdup(name);              /* R5 */
    if (name != NULL && copy == NULL) {
        return MY_ENOMEM;
    }

    obj->magic        = MY_OBJECT_MAGIC;
    obj->ref.count    = 1;               /* 调用者持有一个引用 */
    obj->ops          = ops;
    obj->name         = copy;
    obj->parent       = NULL;
    obj->private_data = NULL;
    obj->flags        = 0;

    my_list_init(&obj->children);
    my_list_init(&obj->sibling);

    return MY_OK;
}

my_object* my_object_new(const my_object_ops* ops, const char* name) {
    my_object* obj = (my_object*)malloc(sizeof(*obj));

    if (obj == NULL) {
        return NULL;
    }
    if (my_object_init(obj, ops, name) != MY_OK) {
        free(obj);
        return NULL;
    }
    return obj;
}

/* --------------------------------------------------------------------------
 * R6：引用计数
 * -------------------------------------------------------------------------- */
void my_object_get(my_object* obj) {
    if (!my_object_valid(obj)) {
        return;
    }
    obj->ref.count++;
}

void my_object_put(my_object* obj) {
    if (!my_object_valid(obj)) {
        return;
    }
    if (obj->ref.count <= 0) {
        fprintf(stderr, "[my_object] put() on zero refcount: %s\n",
                obj->name != NULL ? obj->name : "(null)");
        return;
    }

    if (--obj->ref.count > 0) {
        return;
    }

    /* R8：正常路径应先 destroy / del_child；这里做兜底清理并提示误用 */
    if (!my_list_empty(&obj->children)) {
        fprintf(stderr, "[my_object] put() on object with children: %s\n",
                obj->name != NULL ? obj->name : "(null)");
        while (!my_list_empty(&obj->children)) {
            my_object_destroy(my_object_from_sibling(obj->children.next));
        }
    }
    if (obj->parent != NULL) {
        fprintf(stderr, "[my_object] put() on attached object: %s\n",
                obj->name != NULL ? obj->name : "(null)");
        my_list_del(&obj->sibling);
        obj->parent = NULL;
    }

    my_object_release(obj);
}

/* --------------------------------------------------------------------------
 * R6 辅助：供派生类型的 ops->release 复用（释放名字 + 对象本体）
 * -------------------------------------------------------------------------- */
void my_object_free(my_object* obj) {
    if (obj == NULL) {
        return;
    }
    free(obj->name);
    obj->name  = NULL;
    obj->magic = 0;                      /* R2：释放后立即失效，便于抓悬垂指针 */
    free(obj);
}

/* --------------------------------------------------------------------------
 * R8：销毁整棵子树
 * -------------------------------------------------------------------------- */
void my_object_destroy(my_object* obj) {
    if (!my_object_valid(obj)) {
        return;
    }

    /* 深度优先：先清空自己持有的子节点，每个子节点都会被 del_child 掉一次 put */
    while (!my_list_empty(&obj->children)) {
        my_object *child = my_object_from_sibling(obj->children.next);
        my_object_destroy(child);
    }

    /* 再解除与父节点的关系（del_child 内部会对自己 put 一次） */
    if (obj->parent != NULL) {
        (void)my_object_del_child(obj);
        return;
    }

    my_object_put(obj);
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
    return MY_OK;
}

int my_object_del_child(my_object* child) {
    if (!my_object_valid(child)) {
        return MY_EINVAL;
    }
    if (child->parent == NULL) {
        return MY_EINVAL;
    }

    my_list_del(&child->sibling);
    child->parent = NULL;

    my_object_put(child);                 /* R8：树持有的那一个引用在这里放掉 */
    return MY_OK;
}

int my_object_activate(my_object* obj) {
    int ret;

    if (!my_object_valid(obj)) {
        return MY_EINVAL;
    }
    if (obj->flags & MY_OBJ_F_INITED) {
        return MY_OK;                     /* 幂等：只执行一次 */
    }
    if (obj->ops == NULL || obj->ops->init == NULL) {
        obj->flags |= MY_OBJ_F_INITED;
        return MY_OK;
    }

    obj->flags |= MY_OBJ_F_INITED;        /* 先置位，防止 init 里重入递归 */
    ret = obj->ops->init(obj);
    if (ret != MY_OK) {
        obj->flags &= ~MY_OBJ_F_INITED;
        return ret;
    }
    return MY_OK;
}

my_object* my_object_first_child(const my_object* obj) {
    if (!my_object_valid(obj) || my_list_empty(&obj->children)) {
        return NULL;
    }
    return my_object_from_sibling(obj->children.next);
}

my_object* my_object_next_sibling(const my_object* obj) {
    if (!my_object_valid(obj) || obj->parent == NULL) {
        return NULL;
    }
    if (obj->sibling.next == &obj->parent->children) {
        return NULL;
    }
    return my_object_from_sibling(obj->sibling.next);
}

int my_object_child_count(const my_object* obj) {
    const my_list_head* node;
    int count = 0;

    if (!my_object_valid(obj)) {
        return 0;
    }
    for (node = obj->children.next; node != &obj->children; node = node->next) {
        count++;
    }
    return count;
}

/* --------------------------------------------------------------------------
 * 属性
 * -------------------------------------------------------------------------- */
int my_object_set_name(my_object* obj, const char* name) {
    char *copy;

    if (!my_object_valid(obj)) {
        return MY_EINVAL;
    }

    copy = my_strdup(name);               /* R5：先拷贝再替换，失败不动原值 */
    if (name != NULL && copy == NULL) {
        return MY_ENOMEM;
    }

    free(obj->name);
    obj->name = copy;
    return MY_OK;
}

const char* my_object_name(const my_object* obj) {
    return my_object_valid(obj) ? obj->name : NULL;
}

my_object* my_object_parent(const my_object* obj) {
    return my_object_valid(obj) ? obj->parent : NULL;
}

int my_object_set_private(my_object* obj, void* data) {
    if (!my_object_valid(obj)) {
        return MY_EINVAL;
    }
    obj->private_data = data;
    return MY_OK;
}

void* my_object_private(const my_object* obj) {
    return my_object_valid(obj) ? obj->private_data : NULL;
}

/* --------------------------------------------------------------------------
 * R10：回调分发
 * -------------------------------------------------------------------------- */
int my_object_flush(my_object* obj, float delta) {
    if (!my_object_valid(obj) || obj->ops == NULL || obj->ops->flush == NULL) {
        return MY_OK;
    }
    return obj->ops->flush(obj, delta);
}

void my_object_render(my_object* obj) {
    if (!my_object_valid(obj) || obj->ops == NULL || obj->ops->render == NULL) {
        return;
    }
    obj->ops->render(obj);
}
