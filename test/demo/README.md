# microYoukai demo

> Version: alpha5.0
> Status: alpha

This subproject is a normal consumer of the engine. It does **not** compile the
engine sources; it includes `../../include` and links:

```text
../../lib/<Debug|Release>/libmicroYoukai.a
```

## Build

From the repository root:

```bat
win32sdk\MinGW\bin\mingw32-make.exe demo
test\demo\bin\Debug\microYoukai.exe
```

## Runtime structure

The demo no longer uses `my_game`. `demo_app.c` assembles:

```text
my_window
my_renderer
my_audio
my_input        attached to window UI dispatcher
my_stage
├── menu scene  world + scene UI + camera/view
├── play scene  world + HUD + camera/view
├── pause scene UI only (modal, world == NULL)
└── debug scene additive world + camera/view
```

Each scene owns its UI layer. `my_scene_enter` attaches it to
`window->ui_root`; `my_scene_leave` detaches it.

## Controls

```text
Enter / Start Game         enter the world scene
WASD / arrows / left stick move
ESC / gamepad Start        pause modal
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
microYoukai.exe --autotest       object/UI/scene-stack tests
microYoukai.exe --selftest       SDL/GL/font/audio smoke test
```

## What autotest covers

- pure `my_object` type system and object graph;
- `my_window` inherits `my_object`; private UI root is not a window child;
- scene owns world/ui/camera/view;
- UI layer attach/detach;
- deferred stage replace/push/pop;
- modal `world == NULL`, lower scene paused but rendered, input barrier;
- additive lower scene update/input/render;
- pixel UI picking and button clicks;
- camera_view forwarding ESC to stage;
- world + UI drawing;
- root pop / NORMAL push errors;
- frame loop and shutdown.

## Files

| File | Purpose |
|---|---|
| `main.c` | command line |
| `demo_app.c` | runtime, scenes, UI, frame loop |
| `demo_autotest.c` | synthetic tests |
| `demo_selftest.c` | SDL/GL/font/audio smoke test |
| `demo_util.c` | font lookup and WAV synthesis |
| `demo_internal.h` | shared demo state |
