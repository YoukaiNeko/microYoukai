# my_audio：音频子系统

> Version: alpha5.0
> Status: alpha
> Backend: SDL2_mixer 2.0.4

`my_audio` 负责设备、解码器、音效播放、音乐流和音量总线。音频是可选能力：
设备不可用时进入静音降级，应用仍可继续运行。

对应头文件：

- [`include/core/my_audio.h`](../include/core/my_audio.h)
- [`include/core/my_sound.h`](../include/core/my_sound.h)
- [`include/core/my_music.h`](../include/core/my_music.h)

---

## 1. 创建与释放

```c
my_audio* audio = my_audio_new(NULL);
if (audio == NULL) {
    /* 内存不足/参数错误/已有另一个 my_audio */
}
if (!my_audio_available(audio)) {
    printf("silent: %s\n", my_audio_error(audio));
}

/* 每帧推进播放期引用和淡入淡出 */
my_audio_update(audio);

my_audio_free(audio);
```

alpha5.0 不再由 `my_game` 自动创建音频；应用显式创建、更新、释放。

## 2. 加载

```c
my_sound* click = my_audio_load_sound(audio, "click.wav");
my_music* bgm = my_audio_load_music(audio, "bgm.ogg");

/* 从内存 */
SDL_RWops* rw = SDL_RWFromConstMem(data, size);
my_sound* sound = my_audio_load_sound_rw(audio, rw, 1);
```

- `freesrc != 0` 时 SDL_mixer 接管 `SDL_RWops`；
- 加载失败返回 `NULL`，原因在 `my_audio_error()`。

## 3. 播放

```c
my_audio_play(audio, click, 0, 0.35f);
my_audio_play_music(audio, bgm, 1, 0.8f);
my_audio_stop(audio, channel, 0);
my_audio_pause(audio, channel);
my_audio_resume(audio, channel);
```

- 音效通道 0..N-1；`-1` 表示自动分配；
- 播放时音频子系统临时增加资源引用；
- `my_audio_update()` 回收已结束播放的临时引用。

## 4. 音量

```c
my_audio_set_master_volume(audio, 0.9f);
my_audio_set_bus_volume(audio, MY_AUDIO_BUS_SFX, 0.8f);
my_audio_set_bus_volume(audio, MY_AUDIO_BUS_MUSIC, 0.6f);
my_audio_set_bus_volume(audio, MY_AUDIO_BUS_UI, 0.7f);
```

最终音量 = 资源/通道音量 × 总线音量 × MASTER。

## 5. 资源所有权

- `my_audio` 拥有设备和当前音乐的一次强引用；
- `my_sound` 可在 `my_audio_free` 后回收；
- `my_music` 必须在 `my_audio_free` 前释放；
- 播放期引用由 `my_audio_update` 回收。

## 6. 与场景/UI 的关系

- 音频不属于 scene，也不属于 window；
- 场景 `enter/leave` 可以播放/停止音乐，但必须保证 `my_audio` 在场景销毁时
  仍有效；
- demo 在 `demo_create` 创建音频，在 `demo_free` 中先释放音效，再释放音频。
