# my_object：纯类型系统

> Version: alpha5.0
> Status: alpha

`my_object` 是 microYoukai 所有类型的根对象，但 alpha5.0 把它收缩为**纯类型系统**：

- 引用计数；
- 父子/兄弟对象图；
- 名字与 `private_data`；
- 实例监听器链表节点；
- 类型描述 `type_name` + `release`。

它**不再包含** `init/flush/render/event`。这些行为属于两个分支：

```c
const my_game_obj_ops*   /* 世界对象 */
const my_ui_node_ops*    /* 像素 UI 节点 */
```

相关文件：

- [`include/core/my_object.h`](../include/core/my_object.h)
- [`src/my_object.c`](../src/my_object.c)
- [`include/core/my_game_obj.h`](../include/core/my_game_obj.h)
- [`include/core/my_ui_node.h`](../include/core/my_ui_node.h)

---

## 1. 类型描述

```c
struct my_object_type {
    const char* type_name;
    void (*release)(my_object* self);
};
```

- `type_name` 用于日志/诊断；
- `release` 在引用归零时调用，必须释放整块派生对象；
- 分支对象把自己的类型指针放进自己的 ops 表。

## 2. 对象结构

```c
struct my_object {
    uint32_t magic;
    my_ref ref;
    const my_object_type* type;

    char* name;
    my_object* parent;

    my_list_head children;
    my_list_head sibling;
    my_list_head listeners;

    void* private_data;
    unsigned int flags;
};
```

没有 `ops`、没有 `pick_version`。拾取缓存版本属于世界/UI 分支。

## 3. 生命周期

```c
my_object* my_object_new(const my_object_type* type, const char* name);
int my_object_init(my_object* self, const my_object_type* type,
                   const char* name);
void my_object_get(my_object* self);
void my_object_put(my_object* self);
void my_object_destroy(my_object* self);
void my_object_free(my_object* self);
```

- `init` 只填字段，不调用任何行为；
- `new = 分配 + init`，初始引用为 1；
- `put` 归零时调用 `type->release`；
- `destroy` 深度优先销毁子树，再解除父关系；
- `my_object_free` 只释放名字和对象本体，**不清理监听器/派发器弱引用**。

派生 release 必须：

```c
static void my_type_release(my_object* self)
{
    /* 1. 释放本类型资源（纹理、字体、camera/world 引用等） */
    /* 2. 清理事件系统 */
    my_event_object_cleanup(self);
    /* 3. 释放对象本体 */
    my_object_free(self);
}
```

## 4. 对象图

```c
int my_object_add_child(my_object* parent, my_object* child);
int my_object_del_child(my_object* child);
my_object* my_object_first_child(const my_object* self);
my_object* my_object_next_sibling(const my_object* self);
```

规则：

- `add_child` 只链接，不 activate、不失效拾取；
- 成功即转移 child 所有权；
- 分支包装函数负责额外动作：
  - `my_game_obj_add_child`：激活 child、标脏、失效世界拾取；
  - `my_ui_node_add_child`：布局、失效 UI 拾取；
- 父不 get 子，子不 get 父。

## 5. 实例监听器

监听器节点仍存放在 `my_object->listeners`，但监听器 API 在 `my_event.h`：

```c
my_listener* my_object_listen(my_object* self, unsigned int mask,
                              int priority,
                              int (*call)(my_object*, my_event*, void*),
                              void* userdata);
void my_object_unlisten(my_listener* listener);
```

监听器随对象 release 由 `my_event_object_cleanup()` 释放。

## 6. 世界分支

```c
struct my_game_obj {
    my_object base;
    const my_game_obj_ops* ops;
    /* 变换、尺寸、渲染属性、visible/pickable、world matrix */
};
```

- `my_world` 是 `my_game_obj` 世界根；
- `my_camera` 是 `my_game_obj`；
- 世界对象父链只能是 `my_game_obj`。

## 7. UI 分支

```c
struct my_ui_node {
    my_object base;
    const my_ui_node_ops* ops;
    /* 像素 rect、绝对 px/py/pw/ph、z/world_z、渲染属性 */
};
```

- `my_ui` 是 UI 根/层；
- `my_ui_widget` 是控件基类；
- `my_text` 是像素文本节点；
- `my_camera_view` 是 UI 桥。

## 8. 规则摘要

| 规则 | 内容 |
|---|---|
| R1 | 基类必须是首成员，偏移 0 |
| R2 | magic 校验 |
| R3 | 类型描述是静态 const 数据 |
| R4 | init 只填字段，不做 I/O |
| R5 | 名字拷贝，不借用指针 |
| R6 | 最后一个 put 调 type->release |
| R7 | 侵入式双向循环链表 |
| R8 | add_child 转移所有权 |
| R9 | 返回 `MY_OK` / 负 errno |
| R10 | 回调中不销毁正在遍历的节点 |
| R11 | 小写下划线，一类型一文件 |
