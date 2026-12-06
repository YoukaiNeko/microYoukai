# 性能与内存

> Version: alpha7.0

性能数据与硬件、驱动、分辨率、MSAA、纹理和场景内容强相关，不能当作目标
机器的帧率承诺。alpha7.0 的结构变化比绝对数字更重要。

## 1. 渲染路径

```text
world pass:
  收集 GameObject 子树
  按 worldZ 稳定排序
  相机包围圆裁剪
  按连续纹理段合批
  客户端顶点数组 + 固定管线

UI pass:
  收集 UiNode 子树（含 Scene UI 层）
  按 worldZ 稳定排序
  按纹理合批
```

- 顶点在 CPU 侧变换到世界空间；
- 每个纹理段一次 `glDrawArrays`；
- UI pass 在所有 world pass 之后；
- `Renderer::objectCount()` / `drawCalls()` 可用于帧内统计。

## 2. 拾取缓存

`Dispatcher` 与 `UiDispatcher` 都会缓存拾取列表：

- 树结构、变换、可见性、z 变化会递增全局 generation；
- 下一次 `pick()` 在 generation 变化时重建；
- 重建按 z 稳定排序，命中从后向前扫描；
- `pickRebuilds()` 可用于诊断重建频率。

与 alpha5.0 相同，频繁修改可见性或 z 会增加重建次数。

## 3. 对象与所有权开销

- 每个 `GameObject`/`UiNode` 有 `std::vector<std::unique_ptr<...>>` 子节点；
- 子节点创建/销毁涉及一次堆分配；
- `emplace<T>` 使用一次 `new` + `vector::push_back`；
- 纹理/字体/音效/音乐使用 `shared_ptr`，引用计数原子操作在单线程下可忽略；
- `Connection` 只持有一个 `shared_ptr<ListenState>`，取消订阅 O(n)。

## 4. 内存与生命周期

- 父节点销毁时递归销毁整棵子树；
- `Scene` 析构顺序为 UI（含 CameraView）→ world（含 Camera）；
- `Stage` 析构先 `leave()` 再销毁场景；
- 纹理析构要求当前 GL 上下文有效，因此应在 `Window` 之前释放；
- 音乐析构要求 `Audio` 仍然有效。

## 5. 优化优先级

1. 减少每帧纹理切换（合并图集）；
2. 减少 UI 可见性/位置的频繁变更，避免拾取重建；
3. 避免每帧创建/销毁对象，复用对象池；
4. 对大量静态对象使用批处理友好的纹理；
5. 在 XP 目标机上降低分辨率/MSAA，而不是引入新 GL 特性。

## 6. XP 运行时

- 32 位 TDM-GCC 5.1；
- 静态链接 libstdc++/libgcc；
- 不使用 C++17 文件系统、线程库或异常表；
- `-fno-exceptions -fno-rtti` 降低二进制体积；
- 只依赖 OpenGL 1.4 固定管线，不要求 VBO/VAO/GLSL。
