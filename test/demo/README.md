# microYoukai demo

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

or build both configurations:

```bat
win32sdk\MinGW\bin\mingw32-make.exe demo-all
```

The subproject can also be driven directly:

```bat
win32sdk\MinGW\bin\mingw32-make.exe -C test\demo debug
```

The demo Makefile rebuilds the parent library first (incrementally), then
compiles `main.c` and links it against the archive and the SDL2 libraries.
The executable and its runtime DLLs stay inside this subproject:
`test/demo/bin/Debug` and `test/demo/bin/Release`.

POSIX:

```sh
make demo
./test/demo/bin/Debug/microYoukai
```

## What it demonstrates

- `my_game` as the high-level runtime: default window/renderer/scene/camera/UI,
  input, main loop, automatic camera follow update and automatic cleanup;
- `my_scene` as a separate virtual world;
- `my_camera` + `my_camera_view` with a full-screen camera, follow, zoom,
  rotation, dead zone and center bounds;
- a second `my_camera_view` (picture-in-picture) sharing the same scene;
- `my_ui` HUD and modal settings menu;
- world controls (`my_button`, `my_slider`), input mapping and event capture;
- `my_camera_view_draw_grid` / `draw_axes` and `my_renderer_screenshot`;
- `--autotest` / `--selftest`.

## Controls

| Input | Action |
|---|---|
| `W A S D` / arrows / left stick | move the player |
| mouse click on the three colour blocks | retint the player |
| drag the bottom slider | scale the player |
| `C` | toggle camera follow |
| `Z` | reset the camera |
| `+` / `-` / mouse wheel | camera zoom (visible height) |
| `Q` / `E` | camera roll |
| `R` / gamepad `Y` | reset the demo |
| `ESC` | close settings, otherwise quit |

## Tests

```bat
win32sdk\MinGW\bin\mingw32-make.exe autotest
win32sdk\MinGW\bin\mingw32-make.exe selftest
```

`--autotest` writes `obj/autotest.png`, `obj/camera-split.png`,
`obj/camera-rotated.png`, and (when the fullscreen test runs)
`obj/fullscreen.png`.
