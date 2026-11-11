# microYoukai demo

> Version: alpha4.3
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

or build both configurations:

```bat
win32sdk\MinGW\bin\mingw32-make.exe demo-all
```

The subproject can also be driven directly:

```bat
win32sdk\MinGW\bin\mingw32-make.exe -C test\demo debug
```

The demo Makefile rebuilds the parent library first (incrementally), then
compiles the demo units and links them against the archive, the SDL2 libraries
and OpenGL. The executable and its runtime DLLs stay inside this subproject:
`test/demo/bin/Debug` and `test/demo/bin/Release`.

The demo is split into:

| File | Responsibility |
|---|---|
| `main.c` | command-line parsing |
| `demo_app.c` | scene stack, UI, audio, frame loop |
| `demo_autotest.c` | synthetic-event and subsystem tests |
| `demo_selftest.c` | SDL/GL/image/font/audio smoke test |
| `demo_util.c` | font lookup and in-memory WAV generation |

There is no software-rendering directory and no second executable. The engine
creates the system OpenGL context and requires OpenGL 1.4+. If the machine only
has GDI Generic 1.1 and needs software rendering, provide Mesa yourself:

```text
test\demo\bin\Debug\
├── microYoukai.exe
├── opengl32.dll     copy from Mesa
└── dxtn.dll         Mesa dependency
```

Windows resolves `opengl32.dll` from the application directory first, so the
normal import uses this file. Delete both DLLs to return to the system driver.
There is no engine flag, environment variable or rebuild step on Windows.

POSIX users can select Mesa at run time instead:

```sh
LIBGL_ALWAYS_SOFTWARE=1 ./test/demo/bin/Debug/microYoukai
```

POSIX build:

```sh
make demo
./test/demo/bin/Debug/microYoukai
```

## What it demonstrates

The demo is intentionally a **scene-stack** example, not a collection of every
control in the engine:

- `my_game` as the high-level runtime: window, renderer, root scene, camera,
  input, main loop and cleanup;
- `my_scene_ops`: `enter / leave / pause / resume / update`;
- root scene replacement for the start menu -> world transition;
- `MODAL` pause scene: lower world update and input stop, lower world still
  renders;
- `ADDITIVE` debug scene (F3): update/render/input run alongside the world;
- deferred scene switching at the end of a frame (safe from callbacks);
- stack queries (`my_game_scene_count`, `my_game_scene_at`, top/root);
- scene input order: top-down, additive can consume, modal is a barrier;
- one shared `my_camera` + full-screen `my_camera_view`;
- screen-space UI roots for menu, HUD and pause, shown/hidden by scene
  lifecycle;
- `my_audio`: an in-memory generated WAV click on scene transitions;
- `--autotest` / `--selftest`.

The former world-space button, slider and settings-menu showcase has been
removed from the demo. Those controls remain available in the engine API.

## Controls

| Input | Action |
|---|---|
| `Enter` / `Start Game` | replace the menu root with the world scene |
| `W A S D` / arrows / left stick | move the player and collect coins |
| `ESC` / gamepad `Start` | open pause modal; press again to resume |
| `F3` | toggle additive debug scene |
| `R` / gamepad `Y` | reset player, coins, score and camera |
| `C` | toggle camera follow |
| `Z` | reset camera to world centre, 1x, 0 degrees |
| `+` / `-` / mouse wheel | camera zoom (visible height) |
| `Q` / `E` | camera roll |
| Pause menu | Resume / Main Menu / Quit |

`Main Menu` performs a full-stack replace while a modal is open, which is used
by the autotest to verify stack teardown order.

## Tests

```bat
win32sdk\MinGW\bin\mingw32-make.exe autotest
win32sdk\MinGW\bin\mingw32-make.exe selftest
```

`--autotest` writes:

- `obj/scene-menu.png`
- `obj/scene-world.png`
- `obj/scene-modal.png`
- `obj/scene-additive.png`

It covers version consistency, scene lifecycle idempotence, invalid push/pop,
deferred replacement, pause/resume callbacks, modal update freeze and input
barrier, additive concurrent updates, top-down input order, event consumption,
ESC/F3 input, UI-driven scene transitions, camera follow, full-stack
replacement, 16-cycle stack stress, audio resources/channels/music, POT texture
conversion and content UVs, transparent layout-node skipping, synthetic
gamepad axis/button events, and shutdown cleanup.

The audio checks run with `SDL_AUDIODRIVER=dummy` unless the caller already set
a driver, so they work on machines without an audio device.
