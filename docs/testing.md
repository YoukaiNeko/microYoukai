# 构建与测试规范

本文定义 alpha4.3 的构建矩阵、测试分层与质量门禁。

## 1. 构建矩阵

| 配置 | 库 | Demo | 编译器设置 |
|---|---|---|---|
| Debug | `lib/Debug/libmicroYoukai.a` | `test/demo/bin/Debug/microYoukai.exe` | `-O0 -g` |
| Release | `lib/Release/libmicroYoukai.a` | `test/demo/bin/Release/microYoukai.exe` | `-O2`，Windows 下 `-mwindows` |
| POSIX | `lib/<cfg>/libmicroYoukai.a` | `test/demo/bin/<cfg>/microYoukai` | 由 `configure` 生成 `config.mk` |

Windows 构建要求：

- 使用仓库自带 MinGW；
- PE 子系统版本 5.01；
- 运行期 DLL 由 demo Makefile 复制；
- SDL2、SDL2_image、SDL2_ttf、SDL2_mixer、OpenGL 1.4+（固定管线、POT 纹理）；
- 引擎链接 `-lopengl32`；需要软件渲染时由测试者手动把 Mesa DLL 放到 exe 旁。

POSIX 构建要求：

- `pkg-config` 可解析 `sdl2`、`SDL2_image`、`SDL2_ttf`、`SDL2_mixer`；
- 链接 `-lGL`；软件渲染由 `LIBGL_ALWAYS_SOFTWARE=1` 等 Mesa 环境变量控制；
- 字体路径可由 demo 的候选列表找到。

## 2. 测试分层

### 2.1 编译检查

目标：

- Debug 与 Release 均无警告；
- 静态库归档成功；
- demo 链接成功；
- 公共头文件可独立包含。

### 2.2 库加载自检：`--selftest`

覆盖：

- SDL video/audio 初始化；
- OpenGL 上下文与版本字符串；
- SDL2_image BMP 往返；
- SDL2_ttf 字体加载与文字渲染；
- SDL2_mixer 解码器与音频设备；
- gettext/iconv；
- 窗口事件循环与正常关闭。

输出要求：

```text
=== result: PASS (0 fail, 0 warn) ===
```

### 2.3 合成事件测试：`--autotest`

覆盖范围：

| 领域 | 检查 |
|---|---|
| 场景生命周期 | enter/leave/pause/resume 幂等、update 跳过、计数 |
| 场景栈 | 根替换、延迟应用、栈查询、重复 push、pop 根失败 |
| modal | 下层暂停、输入屏障、多 modal 叠加、恢复 |
| additive | 并行 update、输入自上而下、消费停止 |
| 输入 | ESC、F3、UI 按钮、世界指针事件、焦点切换 |
| 相机 | 跟随、坐标映射、view 绑定 |
| 音频 | 设备格式、解码器、RWops 加载、通道播放/音量/暂停/停止、音乐播放/停止、静音降级 |
| 渲染 | 同纹理对象合批、相机裁剪屏幕外对象、透明布局节点不中断批次 |
| 纹理 | 非 2 次幂表面转 POT、内容尺寸/纹理尺寸、默认内容 UV |
| 手柄 | Windows RAWINPUT 关闭、合成轴/按钮事件进入输入映射、释放清状态 |
| 拾取 | 位置移动不重建缓存、z 变化触发重建 |
| UI | 菜单/HUD/暂停显隐、按钮点击、全栈替换 |
| 稳定性 | 16 轮 additive/modal 压栈弹栈、关闭清理 |
| 截图 | 菜单、世界、modal、additive |

`--autotest` 在创建 `my_game` 之前设置 `SDL_AUDIODRIVER=dummy`（若调用者
未显式设置），以便没有声卡的环境也能覆盖音频播放路径；音频不可用时测试
会验证 `MY_ENODEV` 静音降级分支。

输出要求：

```text
=== autotest: PASS (0 failures) ===
```

### 2.4 运行期检查

运行 demo 并检查：

- 不出现 `[my_object]` 生命周期告警；
- 不出现 `[my_scene]` 或 `[my_game]` 内部告警；
- ESC/F3/Pause/Resume/Main Menu 行为符合文档；
- 音频输出存在时不出现爆音、持续失真或关闭时的解码器崩溃；
- Debug 与 Release 均可启动、截图和退出。

## 3. 质量门禁

提交前必须执行：

```bat
win32sdk\MinGW\bin\mingw32-make.exe clean
win32sdk\MinGW\bin\mingw32-make.exe demo-all -j4
win32sdk\MinGW\bin\mingw32-make.exe autotest
win32sdk\MinGW\bin\mingw32-make.exe selftest
```

需要验证软件渲染时，手动把 Mesa 的 `opengl32.dll` 和 `dxtn.dll` 放到
`test\demo\bin\Debug\`，再运行同一 exe；测试后删除这两个 DLL。

通过标准：

1. `demo-all` 返回 0，且构建日志无 `warning:` 或 `error:`；
2. `autotest` 返回 0，零失败；
3. `selftest` 返回 0，零失败、零警告；
4. 可选手动 Mesa 路径下 `--autotest` 也返回 0，且日志中的 `GL` 行为
   Mesa / llvmpipe；
5. 运行期无对象生命周期告警；
6. README、API 文档与 CHANGELOG 已同步。

## 4. 截图约定

`--autotest` 输出到仓库根目录的 `obj/`：

| 文件 | 内容 |
|---|---|
| `obj/scene-menu.png` | 开始菜单根场景 |
| `obj/scene-world.png` | 游戏世界根场景 |
| `obj/scene-modal.png` | 暂停 modal 覆盖世界 |
| `obj/scene-additive.png` | additive 调试层 |

截图用于人工检查层级、UI 可见性、相机映射和模板切换结果；自动化只检查
文件写入成功。

## 5. 失败排查顺序

1. 公共头文件包含顺序或缺失 include；
2. 对象所有权与 `destroy` / `put` 是否重复；
3. 场景栈是否在回调中直接销毁；
4. 相机 view 是否绑定到有效场景；
5. UI 根是否被隐藏导致无法命中；
6. OpenGL 驱动是否满足 1.4+；
7. 运行目录是否包含 SDL2 / SDL2_mixer 运行期 DLL 与解码器 DLL；
8. 音频资源是否在 `my_audio_free` 之前释放。

## 6. alpha4.3 当前结果

| 项目 | 结果 |
|---|---|
| Debug 构建 | 通过，无警告 |
| Release 构建 | 通过，无警告 |
| `--autotest`（dummy 音频） | 通过，186 项检查，0 失败 |
| `--autotest`（真实音频设备） | 通过，186 项检查，0 失败 |
| `--selftest` | 通过，0 失败、0 警告 |
| Release `--autotest` | 通过，0 失败 |
| 手动 Mesa 路径（exe 旁 `opengl32.dll`） | 通过，186 项检查，GL 3.0 Mesa / llvmpipe |
| 系统 OpenGL | 通过，NVIDIA 4.6 |
| 运行期生命周期告警 | 无 |
