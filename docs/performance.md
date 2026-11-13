# 性能评估与优化方向

> Version: alpha5.0
> Scope: 世界渲染、UI 渲染、场景栈、拾取缓存、内存占用

性能数据与硬件、驱动、分辨率、MSAA、纹理和场景内容强相关，不能当作目标机器
的帧率承诺。alpha5.0 的结构变化比绝对数字更重要。

## 1. 渲染路径

```text
world pass:
  收集 my_game_obj 子树
  按 world_z 稳定排序
  相机包围圆裁剪
  按连续纹理段合批
  客户端顶点数组 + 固定管线

UI pass:
  收集 my_ui_node 子树
  按 world_z 稳定排序
  跳过 alpha == 0 的布局节点
  像素坐标直接生成四边形
  按纹理合批
```

- UI 不再做像素/米换算；
- UI 与世界的顶点使用同一套批处理结构；
- UI pass 的投影是像素坐标，y 向下；
- 每个 UI 层独立排序，但窗口 root 会一次收集所有 attached 层。

## 2. 对象规模

alpha5.0 的 `my_game_obj` 增加了一个 `const my_game_obj_ops*` 指针，去掉了
`my_object_ops*` 与 `pick_version`；`my_ui_node` 是新的像素节点类型。

| 类型 | 说明 |
|---|---|
| `my_object` | 引用计数、对象图、监听器 |
| `my_game_obj` | 世界变换、尺寸、渲染属性、world cache |
| `my_ui_node` | 像素 rect、绝对矩形、z、渲染属性 |

大规模对象数时应优先：

- 减少每帧 `set_*` 调用；
- 避免频繁 attach/detach UI 层；
- 复用纹理；
- 控制同一帧的纹理切换次数。

## 3. 拾取

- 世界派发器：按 `world_z` 缓存 `my_game_obj*` 列表；
- UI 派发器：按 `world_z` 缓存 `my_ui_node*` 列表；
- 缓存失效条件：
  - z/尺寸/锚点/visible/pickable；
  - 树结构变化；
  - UI 每帧布局后主动失效（保证 resize 后命中正确）。
- 纯位置/旋转/缩放变化不失效，命中测试读实时变换。

## 4. 场景栈

- `push/pop/replace` 只入队，帧末统一 apply；
- modal 下层跳过 update，但仍绘制；
- additive 层各自拥有 camera/view，绘制时 `clear=0`；
- 场景 UI 层 enter attach、leave detach，避免隐藏层参与 UI 收集/命中。

## 5. 内存

- 所有对象使用引用计数，最后一个 put 立即释放；
- scene 强引用 world/ui/camera，不形成对象图环；
- camera_view 强引用 camera/world，scene 销毁时先销毁 UI 层；
- 纹理/字体/音频资源由各自引用计数管理；
- 没有全局 `my_game` 单例，运行时对象由应用显式持有。

## 6. 优化优先级

1. 减少每帧纹理切换（图集/批处理）；
2. 避免 UI 每帧重建文本纹理；
3. 控制场景栈层数；
4. 对大量静态世界对象做可见性分组；
5. 仅在需要时调用 `my_ui_update`（窗口 resize、布局变化、文本变化）。

## 7. 测量建议

- 使用 `my_renderer_object_count` / `my_renderer_draw_calls` 观察批次数；
- 使用 `my_dispatcher_pick_rebuilds` / `my_ui_dispatcher_pick_rebuilds` 观察
  拾取缓存重建频率；
- 在 Debug 下检查 `[my_object]` 误用告警；
- Release + vsync 下测帧时间，避免把固定 sleep 当成渲染成本。
