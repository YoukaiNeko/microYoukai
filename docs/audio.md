# my_audio：音频子系统

> Version: alpha4.3
> Status: alpha
> Backend: SDL2_mixer 2.0.4

`my_audio` 负责设备、解码器、音效播放、音乐流和音量总线。音频是可选能力：
设备不可用时子系统进入静音降级，`my_game` 仍然正常启动和运行。

对应头文件：

- [`include/core/my_audio.h`](../include/core/my_audio.h)
- [`include/core/my_sound.h`](../include/core/my_sound.h)
- [`include/core/my_music.h`](../include/core/my_music.h)

对应实现：

- `src/my_audio.c`
- `src/my_sound.c`
- `src/my_music.c`

---

## 1. 设计边界

音频子系统只覆盖 2D 游戏常用的播放能力：

| 能力 | 状态 |
|---|---|
| WAV / OGG / MP3 解码 | 支持，取决于 SDL2_mixer 构建 |
| 多通道音效混音 | 支持，默认 32 通道，上限 64 |
| 单条音乐流 | 支持 |
| 主音量 / 音乐 / 音效 / UI 总线 | 支持 |
| 暂停 / 恢复 / 停止 | 支持 |
| 音效淡入、音效淡出 | 支持 |
| 音乐淡入、音乐淡出 | 支持 |
| 整段循环 | 支持，`loops` 参数 |
| 任意采样点循环 | 暂不支持 |
| 3D / 距离衰减 / 声像 | 暂不支持 |
| 音频线程回调 | 不暴露 |
| 多设备切换 | 暂不支持 |

设计取舍：

- 一个进程只有一个 `my_audio`，与 `my_window` 的单例约束一致；
- 音频线程只由 SDL2_mixer 使用，业务代码只在主线程调用 `my_audio_*`；
- 音效与音乐是引用计数资源，播放期间由音频子系统额外持有引用；
- 设备打开失败不返回 `NULL`，而是返回可查询的静音对象。

---

## 2. 最小示例

```c
#include "microYoukai.h"

#include <stdio.h>

int main(int argc, char* argv[])
{
    my_game* game;
    my_audio* audio;
    my_sound* click;
    my_music* bgm;

    (void)argc;
    (void)argv;

    game = my_game_new("audio demo", 800, 600);
    if (game == NULL) {
        fprintf(stderr, "game: %s\n", SDL_GetError());
        return 1;
    }

    audio = my_game_audio(game);
    if (!my_audio_available(audio)) {
        fprintf(stderr, "audio disabled: %s\n", my_audio_error(audio));
    }

    click = my_audio_load_sound(audio, "assets/click.wav");
    bgm = my_audio_load_music(audio, "assets/theme.ogg");

    if (click != NULL) {
        int channel = my_audio_play(audio, click, 0, 0.8f);
        (void)channel;
        my_sound_put(click);   /* 播放期间由 my_audio 持有引用 */
    }

    if (bgm != NULL) {
        (void)my_audio_play_music(audio, bgm, -1, 500);
        my_music_put(bgm);
    }

    my_game_mainloop(game);

    my_audio_stop_all(audio, 200);
    my_audio_stop_music(audio, 200);
    my_game_free(game);
    return 0;
}
```

要点：

- `my_game_new` 已经创建并打开了 `my_audio`；
- 设备失败时 `my_audio_available` 返回 0，加载接口返回 `NULL`；
- 播放成功后可以立即 `my_sound_put`，音频子系统会保留到播放结束；
- `my_game_step` 每帧自动调用 `my_audio_update`，不需要手动维护。

---

## 3. 设备与降级

### 3.1 默认参数

| 参数 | 默认值 |
|---|---:|
| 采样率 | 44100 Hz |
| 声道 | 2 |
| chunk size | 2048 帧 |
| 混音通道 | 32 |
| 解码器 | OGG + MP3 |

自定义参数：

```c
my_audio_options options;

my_audio_options_default(&options);
options.frequency = 22050;
options.chunk_size = 1024;
options.mix_channels = 16;

my_audio* audio = my_audio_new(&options);
```

参数非法时会被修正为安全值：

- 采样率超出 8000 到 192000 时回到 44100；
- 声道不是 1 或 2 时回到 2；
- chunk size 超出 256 到 65536 时回到 2048；
- 通道数超过 `MY_AUDIO_MAX_CHANNELS` 时截断到 64。

`my_game_new` 始终使用默认音频参数。需要自定义设备参数时，应使用
`my_window`、`my_renderer` 与 `my_audio_new(&options)` 自行组装底层运行时；
当前 `my_game` 不接受外部注入的 `my_audio`。

### 3.2 失败回退

`my_audio_new` 只在以下情况返回 `NULL`：

- 内存不足；
- 进程内已经存在另一个 `my_audio`。

以下情况返回有效对象，但 `my_audio_available` 为 0：

- `SDL_InitSubSystem(SDL_INIT_AUDIO)` 失败；
- `Mix_Init` 没有可用解码器；
- `Mix_OpenAudio` 打不开设备；
- `Mix_AllocateChannels` 失败。

静音状态下：

- `my_audio_load_sound` / `my_audio_load_music` 返回 `NULL`；
- `my_audio_play` / `my_audio_play_music` 返回 `MY_ENODEV`；
- `my_audio_update`、停止、暂停接口为空操作；
- `my_audio_error` 返回最后一次失败原因。

`my_game` 不会因为音频失败而启动失败。

---

## 4. 资源与所有权

### 4.1 my_sound

`my_sound` 封装一个 `Mix_Chunk`，适合短音效、UI 声音和不需要流式读取的音频。

```c
my_sound* sound = my_audio_load_sound(audio, "assets/hit.wav");
if (sound == NULL) {
    fprintf(stderr, "sound: %s\n", my_audio_error(audio));
}

double seconds = my_sound_duration(sound);
printf("%s: %.2f s\n", my_sound_name(sound), seconds);

my_sound_put(sound);
```

`my_sound_duration` 在格式不支持或对象无效时返回 0。

### 4.2 my_music

`my_music` 封装一个 `Mix_Music`，用于背景音乐。OGG / MP3 由 SDL2_mixer
按格式流式读取。

```c
my_music* music = my_audio_load_music(audio, "assets/theme.ogg");
if (music != NULL) {
    my_audio_play_music(audio, music, -1, 800);
    my_music_put(music);
}
```

同一时间只有一条音乐流。开始新音乐会立即停止旧音乐并释放旧引用。

### 4.3 所有权规则

| 操作 | 所有权 |
|---|---|
| `my_audio_load_sound` 成功 | 调用者获得 1 个引用 |
| `my_audio_load_music` 成功 | 调用者获得 1 个引用 |
| `my_audio_play` 成功 | 音频子系统额外持有 1 个引用 |
| `my_audio_play_music` 成功 | 音频子系统额外持有 1 个引用 |
| 播放结束 / 停止 / 淡出完成 | `my_audio_update` 释放额外引用 |
| `my_audio_free` | 释放当前音乐与全部播放中的引用 |

约束：

- `my_sound` / `my_music` 不是场景树节点，不能传给 `my_object_add_child`；
- `my_game_free` 在场景与 UI 之后释放音频，因此场景 `leave` 回调中停止声音
  或释放音乐是安全的；
- 必须在创建它们的 `my_audio` 释放前调用 `my_music_put`；`my_sound` 的
  `Mix_Chunk` 不依赖解码器，可以在音频关闭后释放；
- 若先释放 `my_audio` 再释放音乐，音乐析构会跳过 `Mix_FreeMusic` 以避免
  访问已卸载的解码器，但这会泄漏底层数据，属于误用。

---

## 5. 音量总线

四条总线：

| 总线 | 用途 |
|---|---|
| `MY_AUDIO_BUS_MASTER` | 全局倍率，不能作为播放目标 |
| `MY_AUDIO_BUS_MUSIC` | 背景音乐 |
| `MY_AUDIO_BUS_SFX` | 游戏音效 |
| `MY_AUDIO_BUS_UI` | 按钮、提示等界面声音 |

最终音量：

```text
通道/资源音量 * 所属总线音量 * MASTER 音量
```

示例：

```c
my_audio_set_master_volume(audio, 0.8f);
my_audio_set_bus_volume(audio, MY_AUDIO_BUS_MUSIC, 0.5f);
my_audio_set_bus_volume(audio, MY_AUDIO_BUS_SFX, 0.9f);
my_audio_set_bus_volume(audio, MY_AUDIO_BUS_UI, 0.7f);

float master = my_audio_master_volume(audio);
float music = my_audio_bus_volume(audio, MY_AUDIO_BUS_MUSIC);
```

改变总线音量会立即更新正在播放的通道和音乐（正在淡入的通道在下一帧
`my_audio_update` 中更新）。

在 UI 总线上播放：

```c
int channel = my_audio_play_bus(audio, click, MY_AUDIO_BUS_UI, 0, 0.8f);
```

`MY_AUDIO_BUS_MASTER` 只能用于音量控制，传给 `my_audio_play_bus` 返回
`MY_EINVAL`。

---

## 6. 音效通道

### 6.1 播放

```c
int channel = my_audio_play(audio, sound, 0, 0.8f);
if (channel < 0) {
    /* MY_ENODEV / MY_EINVAL / MY_EBUSY */
}
```

`loops` 与 SDL_mixer 一致：

| loops | 行为 |
|---:|---|
| 0 | 播放一次 |
| 1 | 播放两次 |
| -1 | 无限循环 |

失败返回：

| 返回值 | 含义 |
|---|---|
| `MY_ENODEV` | 音频设备不可用 |
| `MY_EINVAL` | 参数非法，或播放总线为 MASTER |
| `MY_EBUSY` | 没有空闲通道 |

播放成功返回通道下标。通道下标会被后续播放复用，不能作为长期对象标识。

### 6.2 淡入与停止

```c
int channel = my_audio_play_fade(audio, sound, 0, 0.7f, 120);
if (channel >= 0) {
    my_audio_stop(audio, channel, 250);   /* 250 ms 淡出 */
}
```

- `my_audio_play_fade` 在 SFX 总线上淡入；
- `my_audio_stop(..., 0)` 立即停止；
- `my_audio_stop(..., ms)` 淡出，淡出完成后由 `my_audio_update` 回收引用。

### 6.3 暂停与恢复

```c
my_audio_pause(audio, channel);
int paused = my_audio_channel_paused(audio, channel);
my_audio_resume(audio, channel);
```

暂停不释放引用。暂停中的通道仍占用混音通道，并计入
`my_audio_playing_channels`。

### 6.4 通道音量

```c
my_audio_set_channel_volume(audio, channel, 0.4f);

float base = my_audio_channel_volume(audio, channel);
float effective = my_audio_channel_effective_volume(audio, channel);
my_audio_bus bus = my_audio_channel_bus(audio, channel);
```

`base` 不含总线倍率，`effective` 含总线和 MASTER 倍率。

### 6.5 全局控制

```c
my_audio_pause_all(audio);
my_audio_resume_all(audio);
my_audio_stop_all(audio, 300);
```

`my_audio_pause_all` / `my_audio_resume_all` 只作用于音效通道，不改变音乐
状态。暂停游戏时通常同时调用：

```c
my_audio_pause_all(audio);
my_audio_pause_music(audio);
```

---

## 7. 音乐

### 7.1 播放与循环

```c
my_audio_play_music(audio, music, -1, 1000);  /* 无限循环，1 秒淡入 */
```

`loops` 语义与音效相同。

### 7.2 停止与淡出

```c
my_audio_stop_music(audio, 800);   /* 800 ms 淡出 */
```

`my_audio_stop_music(..., 0)` 立即停止。淡出完成后，`my_audio_update` 释放
当前音乐的引用。

### 7.3 暂停与音量

```c
my_audio_pause_music(audio);
my_audio_resume_music(audio);
my_audio_set_music_volume(audio, 0.6f);

int playing = my_audio_music_playing(audio);
int paused = my_audio_music_paused(audio);
my_music* current = my_audio_current_music(audio);  /* 借用指针 */
```

---

## 8. 场景中的使用方式

音频是全局子系统，不随场景树自动销毁。推荐把场景音频资源放在场景
`userdata` 中，在 `enter` 加载、在 `leave` 停止并释放。

```c
typedef struct world_audio {
    my_audio* audio;
    my_sound* hit;
    my_music* theme;
} world_audio;

static void world_enter(my_scene* self)
{
    world_audio* wa = (world_audio*)my_scene_userdata(self);

    wa->hit = my_audio_load_sound(wa->audio, "assets/hit.wav");
    wa->theme = my_audio_load_music(wa->audio, "assets/world.ogg");
    if (wa->theme != NULL) {
        my_audio_play_music(wa->audio, wa->theme, -1, 500);
        my_music_put(wa->theme);
        wa->theme = NULL;
    }
}

static void world_leave(my_scene* self)
{
    world_audio* wa = (world_audio*)my_scene_userdata(self);

    my_audio_stop_all(wa->audio, 150);
    my_audio_stop_music(wa->audio, 300);
    my_sound_put(wa->hit);
    my_music_put(wa->theme);
    wa->hit = NULL;
    wa->theme = NULL;
}
```

更简单的做法是把 `my_audio*` 和资源放在业务自己的应用结构体中，由应用
生命周期统一管理。场景切换时只停止该场景启动的声音，不销毁仍要跨场景
播放的音乐。

> 示例中的 `my_audio_stop_all` 会停止全部 SFX 通道，而不只是当前场景的
> 声音。多个场景同时播放音效时，应记录通道下标并调用 `my_audio_stop`，
> 或者等待后续的音频组 API。`my_audio_stop_music` 同样作用于全局音乐流。

---

## 9. 独立使用 my_audio

不使用 `my_game` 时，需要自己初始化 SDL 视频/音频、创建窗口，并每帧调用
`my_audio_update`：

```c
my_audio* audio = my_audio_new(NULL);
if (audio == NULL) {
    fprintf(stderr, "audio: %s\n", SDL_GetError());
}

while (!done) {
    /* 事件泵、update、draw ... */
    my_audio_update(audio);
    SDL_Delay(16);
}

my_audio_free(audio);
```

`my_audio_update` 的职责：

- 回收已经结束播放的音效引用；
- 回收已经结束或淡出完成的音乐引用；
- 推进音效淡入。

如果忘记调用，已完成播放的资源引用会保留到 `my_audio_free`，不会崩溃，
但会延迟释放。

---

## 10. 格式与 Windows XP

推荐格式：

| 用途 | 格式 | 原因 |
|---|---|---|
| 短音效 | WAV PCM 16-bit | 解码简单、延迟低 |
| 长音效 / 环境声 | OGG Vorbis | 体积小、可流式 |
| 背景音乐 | OGG Vorbis | 体积小、循环稳定 |
| 兼容旧素材 | MP3 | 由 mpg123 解码 |

Windows XP 构建使用仓库内的 SDL2_mixer 2.0.4：

- `SDL2_mixer.dll` 与 OGG / MP3 / FLAC 依赖 DLL 由 demo Makefile 自动复制；
- 目标 PE 子系统仍为 5.01；
- 不引入新的编译期或运行期依赖。

`my_audio_decoder_flags` 返回 `Mix_Init` 成功初始化的位掩码，可用于诊断
当前构建实际支持哪些解码器：

```c
int flags = my_audio_decoder_flags(audio);
if ((flags & MIX_INIT_OGG) == 0) {
    /* OGG 不可用，回退到 WAV */
}
```

需要包含 `<SDL2/SDL_mixer.h>` 才能使用 `MIX_INIT_*` 常量。

---

## 11. 线程与实时约束

- 所有 `my_audio_*`、`my_sound_*`、`my_music_*` 接口只在主线程调用；
- SDL2_mixer 在内部音频线程解码和混音；
- 本模块不向业务暴露音频线程回调；
- 不要在 `my_scene_ops` 的 `update` 中做阻塞式文件加载；加载应放在
  `enter`、加载界面或资源系统；
- 引用计数不是原子操作，不跨线程共享 `my_sound` / `my_music`。

---

## 12. 测试

`--autotest` 使用 SDL dummy 音频驱动覆盖：

- 设备打开与格式查询；
- OGG 解码器存在性；
- 内存 WAV 生成；
- `my_audio_load_sound_rw` 与时长；
- 通道播放、音量、暂停、恢复、停止与回收；
- MASTER 总线拒绝作为播放目标；
- 缺失文件的错误文本；
- `my_audio_load_music_rw`、播放、暂停、恢复、停止与引用释放；
- 设备不可用时的静音降级路径。

`--selftest` 另行检查 SDL2_mixer 解码器和真实设备打开情况。

运行：

```bat
test\demo\bin\Debug\microYoukai.exe --autotest
test\demo\bin\Debug\microYoukai.exe --selftest
```

---

## 13. 当前限制

- 不支持任意采样点循环；`loops` 只能循环整段音频；
- 只有一条音乐流，不能同时交叉淡化两首音乐；
- 不支持 3D 定位、距离衰减、声像或多 listener；
- 不支持音频设备热插拔或运行期切换设备；
- 不支持把音频对象挂到场景树并自动随场景销毁；
- 不支持从 ZIP/PAK 读取音频；当前只有文件路径与 `SDL_RWops` 两种入口。

后续若要扩展，优先在现有 `my_audio` 之上增加：

1. 资源缓存与统一资源层；
2. 音频组 / 场景组，自动停止离开场景的声音；
3. 2D 定位与 listener；
4. 可替换混音器或 DSP 回调。
