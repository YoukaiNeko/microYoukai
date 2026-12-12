# microYoukai demo

> Version: alpha7.1
> Status: alpha

This subproject is a normal consumer of the engine package. It does **not**
compile the engine sources, and it does not read the SDK in `win32sdk/` (only
the MinGW compiler comes from there). All inputs come from the engine package:

```text
../../build/<Debug|Release>/include   engine + dependency headers
../../build/<Debug|Release>/lib       libmicroYoukai.a + dependency libraries
../../build/<Debug|Release>/bin       dependency runtime files
```

## Build

Build the engine package first (from the repository root), then this
subproject. Each configuration gets its own runnable directory: the executable
plus every dependency runtime file (DLLs and their `LICENSE.*.txt`).

```bat
win32sdk\MinGW\bin\mingw32-make.exe all
test\demo\build.bat
test\demo\build\Debug\bin\microYoukai.exe
```

When engine headers or sources change, rebuild the package in the repository
root first (it refreshes `build/<cfg>/{include,lib,bin}`), then rebuild this
subproject.

## Runtime structure

`demo_app.cpp` assembles the C++ runtime. The demo keeps its own loop because
it implements `--frames` / `--shot`; normal games use `my::mainLoop(stage)`.

```text
my::Window
├── my::Renderer    owned by Window
└── my::Input       owned by Window, attached to UI dispatcher
my::Audio           owned by the app
my::Stage
├── MenuScene      world + scene UI + camera/view
├── PlayScene      world + HUD + camera/view
├── PauseScene     UI only (modal, world == nullptr)
└── DebugScene     additive world + camera/view
```

Each scene is a `my::Scene` subclass and owns its UI layer. `Scene::enter()`
attaches it to `window->uiRoot()`; `Scene::leave()` detaches it. All listeners
and input attachments are RAII `my::Connection` members.

## Controls

```text
Enter / Start Game         enter the world scene
WASD / arrows / left stick move
ESC / gamepad Start        pause/resume, or quit from the menu
F3                         toggle additive debug scene
C / Z                      camera follow / reset
+/- / wheel                camera zoom
Q / E                      camera yaw
R / gamepad Y              reset world
```

## Modes

```bat
microYoukai.exe                  run continuously
microYoukai.exe --frames 300     run a fixed number of frames
microYoukai.exe --shot out.png   save the first frame
microYoukai.exe --scene play     start the play scene (also pause/debug)
microYoukai.exe --autotest       object/UI/scene-stack tests
microYoukai.exe --selftest       SDL/GL/font/audio smoke test
```

Release Windows 构建使用 `-mwindows`（GUI 子系统），正常运行时不会弹出控制台。
需要终端输出时使用 Debug 构建。

## What autotest covers

- `EventTarget`/`GameObject` tree ownership, detach, world transforms, hit testing;
- `Connection` listen/disconnect;
- Window UI root ownership and dispatcher focus;
- scene owns world/ui/camera/view;
- UI layer attach/detach;
- deferred stage replace/push/pop;
- modal `world == nullptr`, lower scene paused but rendered, input barrier;
- additive lower scene update/input/render;
- pixel UI picking, button clicks, label layout;
- camera_view forwarding pointer input into world input;
- world + UI drawing;
- root pop / NORMAL push failures;
- frame loop and shutdown.

## Files

| File | Purpose |
|---|---|
| `main.cpp` | command line |
| `demo_app.cpp` | runtime, scenes, UI, frame loop |
| `demo_autotest.cpp` | synthetic tests |
| `demo_selftest.cpp` | SDL/GL/font/audio smoke test |
| `demo_util.cpp` | font lookup and WAV synthesis |
| `demo_internal.hpp` | shared demo state |
