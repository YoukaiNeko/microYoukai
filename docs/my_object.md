# my_object 使用指南

> Version: alpha4.3
> Status: alpha

`my_object` 是 microYoukai 的根对象，提供名称、引用计数、父子树与行为表。
其设计参照 Linux 内核的 `kobject`、`kref`、`file_operations`、`list_head`
与 `container_of`。

相关资源：

- 头文件：[`include/core/my_object.h`](../include/core/my_object.h)
- 实现：[`src/my_object.c`](../src/my_object.c)
- 用户 API 总览：[api.md](api.md)
- 文档索引：[docs/README.md](README.md)

编译标准为 `-std=gnu11`。文档中的完整示例与排序片段已编译并运行；其余
片段为说明接口而从示例中裁剪。

---

## 目录

1. [设计约束（R1–R11）](#1-设计约束r1r11)
2. [快速开始](#2-快速开始)
3. [核心模型](#3-核心模型)
4. [API 参考](#4-api-参考)
5. [常见任务](#5-常见任务)
6. [所有权与生命周期](#6-所有权与生命周期)
7. [陷阱与调试](#7-陷阱与调试)
8. [与 Linux 内核的对照](#8-与-linux-内核的对照)
9. [编译与集成](#9-编译与集成)
10. [当前边界（尚未实现）](#10-当前边界尚未实现)

---

## 1. 设计约束（R1–R11）

这 11 条是整个设计的骨架，头文件里也有对应注释。用之前建议先扫一遍——每条都对应一类常见崩溃。

| 编号 | 约束 | 一句话理由 |
|---|---|---|
| R1 | 基类必须是派生结构体的**首成员**（偏移 0，`_Static_assert` 编译期保证） | 向上转型可以直接强转；向下转型用 `MY_CONTAINER_OF` |
| R2 | 根对象带 `MY_OBJECT_MAGIC`，公开 API 入口先校验 | 类型转换错误时尽早暴露，避免在其他位置产生段错误 |
| R3 | 行为集中在 `const my_object_ops`，成员可为 `NULL` | `NULL` = 没有该行为，不要写空壳函数 |
| R4 | 两阶段构造：`my_object_init` 只填字段 | 构造期不做 I/O，失败可干净回滚 |
| R5 | `name` 由对象独占（拷贝） | 避免调用方缓冲区悬垂 |
| R6 | 引用计数；最后一个 `put` 才调 `ops->release` | 谁持有谁负责，释放时机可协商 |
| R7 | 链表是侵入式双向循环链表 | O(1) 删除、零额外分配、可挂多条链 |
| R8 | `add_child` 成功即**转移所有权** | 一棵树只有一个所有者；父不 get 子、子不 get 父 |
| R9 | 返回值 `int`，0 = `MY_OK`，负值 = errno | 没有异常，只有返回码 |
| R10 | `flush` 返回非 `MY_OK` 中止本帧遍历 | 回调里不许销毁自己或正在遍历的兄弟 |
| R11 | 类型/函数/字段小写+下划线，宏全大写 | 与内核命名惯例一致 |

> R1 的"首成员"不是口头约定：`my_game_obj.h` / `my_window.h` 里各有一行 `_Static_assert`，
> 谁把 `base` 挪走就直接编译失败。

---

## 2. 快速开始

一个能跑的最小例子：定义 `my_sprite` 这个"类"，搭一棵树，跑三帧后整棵销毁。

```c
#include "core/my_object.h"

#include <stdio.h>
#include <stdlib.h>

/* ---- 1. 派生类型：基类必须放在第一位（R1） ---- */
#define MY_SPRITE_MAGIC 0x53505254u   /* 'SPRT' */

typedef struct my_sprite {
    my_object base;                   /* 偏移 0 */
    double x, y, z;
    unsigned int texture;
    uint32_t magic;                   /* 防误转（R2） */
} my_sprite;

/* 向下转型：container_of + magic 校验 */
static my_sprite* my_sprite_of(my_object* self) {
    my_sprite* s = MY_CONTAINER_OF(self, my_sprite, base);
    if (s->magic != MY_SPRITE_MAGIC) {
        fprintf(stderr, "my_sprite_of: not a my_sprite\n");
        abort();
    }
    return s;
}

/* ---- 2. 行为表（R3） ---- */
static int sprite_init(my_object* self) {
    my_sprite* s = my_sprite_of(self);
    printf("[init] %-6s at (%.0f, %.0f)\n", my_object_name(self), s->x, s->y);
    return MY_OK;
}

static int sprite_flush(my_object* self, float delta) {
    my_sprite* s = my_sprite_of(self);
    s->x += 60.0 * delta;             /* 以 60 px/s 向右移动 */
    return MY_OK;                     /* MY_OK 继续遍历（R10） */
}

static void sprite_render(my_object* self) {
    my_sprite* s = my_sprite_of(self);
    printf("[draw] %-6s tex=%u at (%.1f, %.1f)\n",
           my_object_name(self), s->texture, s->x, s->y);
}

static void sprite_release(my_object* self) {
    printf("[gone] %s\n", my_object_name(self));
    my_object_free(self);             /* R6：必须释放整块对象 */
}

static const my_object_ops sprite_ops = {
    .type_name = "my_sprite",
    .init      = sprite_init,
    .flush     = sprite_flush,
    .render    = sprite_render,
    .release   = sprite_release,
};

/* ---- 3. 构造：分配 + 两阶段初始化（R4） ---- */
static my_sprite* my_sprite_new(const char* name, double x, double y, unsigned int tex) {
    my_sprite* s = (my_sprite*)calloc(1, sizeof(*s));
    if (s == NULL) {
        return NULL;
    }
    if (my_object_init(&s->base, &sprite_ops, name) != MY_OK) {
        free(s);
        return NULL;
    }
    s->x = x;
    s->y = y;
    s->texture = tex;
    s->magic = MY_SPRITE_MAGIC;
    return s;                         /* refcount = 1，调用者持有 */
}

/* ---- 4. 遍历（引擎的活） ---- */
static void tree_update(my_object* node, float delta, int* running) {
    my_object* child;

    if (my_object_flush(node, delta) != MY_OK) {   /* R10：中止本帧 */
        *running = 0;
        return;
    }
    for (child = my_object_first_child(node); child != NULL;
         child = my_object_next_sibling(child)) {
        tree_update(child, delta, running);
    }
}

static void tree_render(my_object* node) {
    my_object* child;

    my_object_render(node);           /* 真实引擎要按 z 排序后再画 */
    for (child = my_object_first_child(node); child != NULL;
         child = my_object_next_sibling(child)) {
        tree_render(child);
    }
}

/* ---- 5. 组装 ---- */
int main(void) {
    my_object* root = my_object_new(NULL, "window");   /* 无 ops：纯容器 */
    my_sprite* bg, *hero, *hand;
    int frame, running = 1;

    if (root == NULL) {
        return 1;
    }

    bg   = my_sprite_new("bg",    0.0,  0.0, 1);
    hero = my_sprite_new("hero", 10.0, 20.0, 2);
    hand = my_sprite_new("hand",  4.0,  0.0, 3);
    if (bg == NULL || hero == NULL || hand == NULL) {
        return 1;
    }

    /* R8：成功即把 child 的所有权交给 parent */
    if (my_object_add_child(root, &bg->base) != MY_OK ||
        my_object_add_child(root, &hero->base) != MY_OK ||
        my_object_add_child(&hero->base, &hand->base) != MY_OK) {
        return 1;
    }

    /* 根节点没有父节点，不会有人替它 activate：手动激活 */
    my_object_activate(root);

    for (frame = 0; frame < 3 && running; frame++) {
        printf("--- frame %d ---\n", frame);
        tree_update(root, 1.0f / 60.0f, &running);
        tree_render(root);
    }

    /* R8：销毁根 = 销毁整棵树 */
    my_object_destroy(root);
    return 0;
}
```

**实际输出**（`gcc -std=gnu11 -Wall -Wextra`，零警告）：

```text
[init] bg     at (0, 0)
[init] hero   at (10, 20)
[init] hand   at (4, 0)
--- frame 0 ---
[draw] bg     tex=1 at (1.0, 0.0)
[draw] hero   tex=2 at (11.0, 20.0)
[draw] hand   tex=3 at (5.0, 0.0)
--- frame 1 ---
[draw] bg     tex=1 at (2.0, 0.0)
[draw] hero   tex=2 at (12.0, 20.0)
[draw] hand   tex=3 at (6.0, 0.0)
--- frame 2 ---
[draw] bg     tex=1 at (3.0, 0.0)
[draw] hero   tex=2 at (13.0, 20.0)
[draw] hand   tex=3 at (7.0, 0.0)
[gone] bg
[gone] hand
[gone] hero
```

三个可以观察到的行为：

1. **`window` 没有输出**：它 `ops == NULL`，既不 `init` 也不 `draw`。容器节点不需要行为。
2. **`init` 在 `add_child` 时触发**，所以顺序是 `bg → hero → hand`（`hand` 最后挂到 `hero` 上）。
3. **销毁顺序是深度优先**：先 `bg`，再进入 `hero` 的子树销毁 `hand`，最后 `hero`。

---

## 3. 核心模型

### 3.1 一个对象由四部分组成

```
┌───────────────────────────────────────────────┐
│ my_object                                     │
│  magic      类型保险丝（R2）                  │
│  ref        引用计数（R6）                    │
│  ops  ───▶  const my_object_ops（R3，全类型共用）│
│  name       独占字符串（R5）                  │
│  parent     父指针（不持有引用，R8）          │
│  children   子链表头（R7）                    │
│  sibling    自己挂在父链表上的节点（R7）      │
│  private_data  每实例私有数据                 │
└───────────────────────────────────────────────┘
```

### 3.2 继承就是"把基类放在第一位"

```c
typedef struct my_window {
    my_game_obj base;      /* 它自己又把 my_object 放第一位 */
    SDL_Window* window;
} my_window;
```

于是：

```c
my_window* window = ...;
my_object* self = (my_object*)window;         /* 向上转型：零成本，偏移 0 */
```

向下转型要逐层 `container_of`，因为每一层"知道"的只是自己的直接基类：

```c
static my_window* my_window_of(my_object* self) {
    my_game_obj* g = MY_CONTAINER_OF(self, my_game_obj, base);
    return MY_CONTAINER_OF(g, my_window, base);
}
```

这就是内核 `to_platform_device()` 的形态：**每层只知道上一层**。

> 注意：因为约定"基类一律首成员"，这两次 `container_of` 在数值上都是偏移 0，
> 等价于强转；保留它的意义是"成员名写错就编译失败"+"将来布局变了也不会错"。
> 真正必须用它的是**链表节点**（`sibling` 在偏移 28）和将来的内嵌组件。

### 3.3 行为表（ops）

```c
struct my_object_ops {
    const char* type_name;              /* 日志用 */
    int  (*init)(my_object* self);      /* 首次挂载时一次 */
    int  (*flush)(my_object* self, float delta);
    void (*render)(my_object* self);
    void (*release)(my_object* self);   /* 引用归零时 */
};
```

- `NULL` 成员 = 不支持该行为，调用方会安全跳过（`my_object_flush` 自己判空）。
- 表必须 `static const`，**不要放栈上、不要运行期改**。

---

## 4. API 参考

### 4.0 三条 API 风格（先看这个，能省掉一半疑问）

1. **公开结构体的普通字段不写 getter** —— 结构体就是 ABI，直接读 `self->width`、`self->pixel_width`。只为"读一个字段"而加函数是多余的间接层。
2. **要计算或有副作用的才提供函数** —— 例如 `my_window_ppm()`（像素宽/视口宽）、`my_window_view_height()`（按宽高比推导）、`my_window_pixel_to_world()`（换算）。
3. **只有"多个结果 + 错误码"同时需要时才用出参** —— C 只能返回一个值，状态码占掉返回值后，其余结果走指针，且允许传 `NULL` 表示不关心。

> 反例（已删除）：`int my_window_pixel_size(self, int* w, int* h)` —— 它只是把 `self->pixel_width/height` 拷出来，违反第 1 条。

返回值一律 `int` + 负 errno（R9）：

| 宏 | 值 | 含义 |
|---|---|---|
| `MY_OK` | 0 | 成功 |
| `MY_ENOENT` | -2 | 对象不存在（预留给将来的按名查找 API，当前实现未返回） |
| `MY_EIO` | -5 | 输入输出或设备操作失败 |
| `MY_ENOMEM` | -12 | 内存不足 |
| `MY_EBUSY` | -16 | 状态冲突（已挂载 / 重复操作） |
| `MY_ENODEV` | -19 | 设备不可用 |
| `MY_EINVAL` | -22 | 参数非法 |

### 4.1 构造与销毁

| 函数 | 说明 |
|---|---|
| `my_object* my_object_new(const my_object_ops* ops, const char* name)` | 分配 + 初始化，`ref = 1`；`ops` 可为 `NULL`（纯容器）；`name` 会被拷贝，可为 `NULL`；失败返回 `NULL` |
| `int my_object_init(my_object* self, const my_object_ops* ops, const char* name)` | 两阶段构造的第一步：只填字段，**不调用** `ops->init`。用于静态分配或内嵌在更大结构体里的对象 |
| `void my_object_free(my_object* self)` | 释放 `name` 与对象本体，并把 `magic` 清零。**供 `ops->release` 复用**，不要对已挂载的对象直接调 |
| `void my_object_destroy(my_object* self)` | 深度优先销毁整棵子树；有父节点时改为 detach + `put`；`NULL` 安全 |
| `int my_object_valid(const my_object* self)` | `magic` 是否有效，`NULL` 返回 0 |

### 4.2 引用计数

| 函数 | 说明 |
|---|---|
| `void my_object_get(my_object* self)` | 引用 +1 |
| `void my_object_put(my_object* self)` | 引用 -1；归零时调 `ops->release`（没有则 `my_object_free`） |

> 引用归零时若对象仍有 children 或 parent，`put` 会向 `stderr` 输出告警并强制清理。该行为属于安全清理，不是正常路径；正常路径应使用 `destroy` 或 `del_child`。

### 4.3 场景树

| 函数 | 说明 |
|---|---|
| `int my_object_add_child(my_object* parent, my_object* child)` | 追加到同层末尾；成功即**转移所有权**并执行 `child->ops->init`（幂等）。错误：`MY_EINVAL`（空/自己挂自己/成环）、`MY_EBUSY`（已挂载）、或 `init` 的返回值（失败会回滚成未挂载） |
| `int my_object_del_child(my_object* child)` | 从父节点摘下并 `put` 一次；`MY_EINVAL` 表示没有父节点 |
| `int my_object_activate(my_object* self)` | 幂等执行 `ops->init`。根节点（没有父）必须自己调 |
| `my_object* my_object_first_child(const my_object* self)` | 第一个子节点，空树返回 `NULL` |
| `my_object* my_object_next_sibling(const my_object* self)` | 下一个兄弟，末尾返回 `NULL` |
| `int my_object_child_count(const my_object* self)` | 子节点数量 |

### 4.4 属性

| 函数 | 说明 |
|---|---|
| `int my_object_set_name(my_object* self, const char* name)` | 拷贝替换；`NULL` 表示清空；失败 `MY_ENOMEM` |
| `const char* my_object_name(const my_object* self)` | 取名字，可能为 `NULL` |
| `my_object* my_object_parent(const my_object* self)` | 父节点，可能为 `NULL` |
| `int my_object_set_private(my_object* self, void* data)` | 挂私有数据（对应内核 `file->private_data`） |
| `void* my_object_private(const my_object* self)` | 取私有数据 |

### 4.5 回调分发

| 函数 | 说明 |
|---|---|
| `int my_object_flush(my_object* self, float delta)` | 调 `ops->flush`；无实现时返回 `MY_OK` |
| `void my_object_render(my_object* self)` | 调 `ops->render`；无实现时什么也不做 |

---

## 5. 常见任务

### 5.1 派生一个新类型

四步：定义结构体（基类第一位）→ 写 `*_of()` → 写 ops → 写构造函数。

```c
typedef struct my_tag {
    my_object base;
    int value;
    uint32_t magic;
} my_tag;

#define MY_TAG_MAGIC 0x4D595447u /* 'MYTG' */

static my_tag* my_tag_of(my_object* self) {
    my_tag* tag = MY_CONTAINER_OF(self, my_tag, base);
    if (tag->magic != MY_TAG_MAGIC) {
        abort();
    }
    return tag;
}
```

> 真正的 `my_camera` 派生自 `my_game_obj`（不是裸 `my_object`），因为它需要
> 位置/旋转/世界矩阵；相机与多机位结构见 [camera.md](camera.md)。

### 5.2 失败路径：区分"已挂载"和"未挂载"的回收责任

```c
int build_scene(void) {
    my_object* root = NULL;
    my_sprite* hero = NULL;
    int rc = 1;

    root = my_object_new(NULL, "window");
    hero = my_sprite_new("hero", 10, 20, 2);
    if (root == NULL || hero == NULL) {
        goto out;
    }
    if (my_object_add_child(root, &hero->base) != MY_OK) {
        goto out;                         /* hero 还没挂上，下面负责回收 */
    }
    rc = 0;
out:
    my_object_destroy(root);              /* 已挂载的随 root 一起走；NULL 安全 */
    if (hero != NULL && my_object_parent(&hero->base) == NULL) {
        my_object_destroy(&hero->base);   /* 没挂上的自己回收 */
    }
    return rc;
}
```

### 5.3 临时持有：先 get，再 del_child

`del_child` 会放掉"树持有的那一份"，如果之后还想用这个对象，**必须先 get**：

```c
my_object_get(&hero->base);        /* 我也持有一份 */
my_object_del_child(&hero->base);  /* 父节点释放其引用，hero 仍然有效 */
/* ... 继续用 hero ... */
my_object_put(&hero->base);        /* 用完放掉，归零时才 release */
```

### 5.4 判断并处理错误码

```c
int ret = my_object_add_child(root, &hero->base);

switch (ret) {
case MY_OK:     break;
case MY_EBUSY:  /* 已经挂在某棵树上了，先 del_child */
        break;
case MY_EINVAL: /* 成环 / 自己挂自己 / 空指针 */
        break;
default:        /* ops->init 返回的错误 */
        break;
}
```

### 5.5 遍历与"按 z 排序后渲染"

`children` 的顺序 = **添加顺序**。要按 `z` 渲染，先把同层收进数组排序：

```c
static void render_sorted(my_object* node) {
    my_object* child;
    my_sprite* list[64];
    int n = 0, i, j;

    for (child = my_object_first_child(node); child != NULL && n < 64;
         child = my_object_next_sibling(child)) {
        list[n++] = my_sprite_of(child);
    }
    /* 简单插入排序：同层按 z 升序（远 -> 近） */
    for (i = 1; i < n; i++) {
        my_sprite* key = list[i];
        for (j = i - 1; j >= 0 && list[j]->z > key->z; j--) {
            list[j + 1] = list[j];
        }
        list[j + 1] = key;
    }
    for (i = 0; i < n; i++) {
        my_object_render(&list[i]->base);
        render_sorted(&list[i]->base);
    }
}
```

> `my_object` 本身不含变换，`z` 在派生类型里（这里直接用 `my_sprite`）。
> 引擎的几何层用 `my_game_obj`，它自己带 `z` 和世界矩阵。

实测：按 `bg(z=10) hero(z=0) hand(z=5)` 的插入顺序建树，输出为

```text
[draw] hero   z=0
[draw] hand   z=5
[draw] bg     z=10
```

即**同层按 z 从小到大画**；父节点画完后立刻递归画它的子树，所以 `hand` 紧跟 `hero`。

### 5.6 每实例私有数据

不想为了一点附加数据就派生新类型时：

```c
my_object_set_private(&hero->base, physics_body);
physics_body* pb = (physics_body*)my_object_private(&hero->base);
```

（对应内核的 `file->private_data`。类型安全由调用方自己保证。）

---

## 6. 所有权与生命周期

### 6.1 三种状态，谁有权释放

| 状态 | `parent` | 有子节点 | 谁能 `put`/销毁 |
|---|---|---|---|
| 游离 | `NULL` | 无 | 持有它的代码（`put` 或 `destroy`） |
| 游离但有子树 | `NULL` | 有 | 只能 `destroy`（`put` 会告警） |
| 已挂载 | `!= NULL` | 任意 | 只能父节点：`del_child` 或 `destroy(父)` |

### 6.2 引用计数流转

```
                       my_object_new()
        (无) ─────────────────────────────▶ ref = 1
                                              │
                     ┌────────────────────────┼──────────────────────┐
                     │ get()                  │ add_child()          │
                     ▼                        ▼                      │
                 ref = 2                挂到父节点（不额外 get）      │
                     │                        │                      │
                     │ del_child()            │ del_child()          │
                     ▼                        ▼                      │
             ref 减 1 但仍 > 0          ref 减 1 ──▶ 0 ──▶ release() │
                     │                        │                      │
                     └────── put() ───────────┴──────────────────────┘
```

三条硬规则：

1. **父不 get 子、子不 get 父** —— 否则成环，谁都不会归零。
2. **`add_child` 成功表示所有权已转移**，不得再手动 `put`。
3. **最后一个 `put` 才 `release`**，而 `release` 必须释放**整块**派生结构体（用 `my_object_free`）。

---

## 7. 陷阱与调试

| 现象 | 原因 | 对策 |
|---|---|---|
| `my_sprite_of` 里 `abort()` | 强转错类型，或对象不是 `my_sprite` | 检查结构体/宏里的 `member` 名；每个类型一个 magic |
| 段错误在 `my_object_name()` | 对象已被释放（悬垂） | 用 `my_object_valid()` 先判；确认没有提前 `put` |
| `stderr: put() on object with children` | 对有子树的节点直接 `put` | 改用 `my_object_destroy` |
| `stderr: put() on attached object` | 没 `del_child` 就直接 `put` | 先 `del_child`，或交给父节点 |
| `MY_EBUSY` | 同一对象挂了两次 | 先 `del_child` 再挂到新父节点 |
| `MY_EINVAL` | 自己挂自己，或把祖先挂到后代下 | 检查建树逻辑 |
| `init` 只跑了一次（想跑两次） | `activate` 是幂等的 | 需要"重新初始化"就显式调 `ops->init` |
| 遍历中删节点导致崩 | 违反 R10 | 只打 `DEAD` 标记，帧末统一回收 |
| `release` 里又 `put` 同一个对象 | 归零后对象已释放 | `release` 里只做清理 + `my_object_free` |

**调试小技巧**：`my_object_free` 会把 `magic` 清零，所以释放后再访问通常是 `my_object_valid() == 0` 而不是随机的段错误——先判 `valid` 能更快定位悬垂。

---

## 8. 与 Linux 内核的对照

| 内核 | 本项目 | 差异 |
|---|---|---|
| `struct kobject` | `struct my_object` | 没有 kset / sysfs / uevent |
| `struct kobj_type` + `struct file_operations` | `struct my_object_ops` | 类级与实例级行为合并成一张表 |
| `struct kref`（原子） | `struct my_ref`（普通 `long`） | 只保证主线程安全 |
| `container_of()` | `MY_CONTAINER_OF()` | 同义；本项目因"基类首成员"在类转换处退化为强转 |
| `list_head` | `my_list_head` | 同义，只暴露了少量操作 |
| `device_register()` 两阶段 | `my_object_init` + `add_child` | 简化了回滚与引用语义 |
| `-errno` | `MY_E*` | 同义 |

细节见头文件里的 R1–R11 注释。

---

## 9. 编译与集成

### 9.1 单独编译一个测试程序

引擎是静态库，测试程序只需要公开头文件和库：

```sh
cc -std=gnu11 -Wall -Wextra -Iinclude your_program.c \
   -Llib/Debug -lmicroYoukai \
   $(pkg-config --libs sdl2 SDL2_image SDL2_ttf SDL2_mixer) -lGL \
   -o your_program
```

Windows/MinGW 的完整路径与 DLL 复制见 `test/demo/Makefile`。

### 9.2 用项目构建系统

Makefile 用 `$(wildcard src/*.c)` 收集**引擎**源文件并打包为
`lib/<cfg>/libmicroYoukai.a`。放进 `src/` 的源文件会自动参与静态库构建，
但不要放 `main`。

```sh
build.bat                 # Windows：静态库 + Debug/Release demo
make demo                 # 或者只编 Debug demo
```

引擎的 `src/` 里没有 `main`：Demo 入口在 `test/demo/main.c`，它链接
`lib/<cfg>/libmicroYoukai.a`。自己写程序时也应该把 `main` 放在引擎源码之外。

---

## 10. 当前边界（尚未实现）

- **渲染器只支持固定管线**：没有自定义着色器、FBO 或可替换渲染管线；纹理必须是 POT，非 2 次幂图片由 `my_texture` 转换。
- **单线程**：引用计数不是原子操作，不得在其他线程调用 `get` 或 `put`。
- **没有对象注册表**：不能按名字全局查找对象，`name` 目前只用于日志。
- **`flags`、`pick_version` 与 `ref.count` 是内部字段**：外部不要直接读写。
- **几何层（`my_game_obj`）的坐标系**：局部/世界都是米；窗口像素变化只改 `ppm`，不改对象尺寸。
