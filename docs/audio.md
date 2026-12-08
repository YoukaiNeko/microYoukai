# 音频子系统

> Version: alpha7.1
> Backend: SDL2_mixer 2.0.4

`my::Audio` 负责设备、解码器、音效播放、音乐流和音量总线。音频是可选能力：
设备不可用时进入静音降级，应用仍可继续运行。

相关头文件：

- [`include/my/audio.hpp`](../include/my/audio.hpp)
- [`include/my/sound.hpp`](../include/my/sound.hpp)
- [`include/my/music.hpp`](../include/my/music.hpp)

## 1. 创建与释放

```cpp
auto audio = my::Audio::create();
if (!audio->available()) {
    std::printf("silent: %s\n", audio->error().c_str());
}
```

`Audio::create()` 在以下情况返回空指针：

- 已经存在另一个 `Audio`（单例约束）；
- 内存不足等不可恢复错误。

设备打开失败不属于失败：对象仍然有效，`available() == false`，播放接口返回
`-1`，错误文本在 `error()`。

`Audio` 由应用以 `std::unique_ptr` 持有，析构时停止通道、释放当前音乐并关闭
设备。使用默认主循环时把非拥有指针交给 Stage：

```cpp
my::Stage stage(*window);
stage.setAudio(audio.get());
return my::mainLoop(stage);   // 每帧自动 audio->update()
```

自定义循环仍需自己调用 `audio->update()`。

## 2. 资源

```cpp
std::shared_ptr<my::Sound> click = audio->loadSound("click.wav");
std::shared_ptr<my::Music> bgm = audio->loadMusic("bgm.ogg");
```

- 资源使用 `std::shared_ptr`；`Audio` 在播放期间额外持有引用；
- 加载失败返回空指针，原因在 `audio->error()`；
- `Sound` 可以在 `Audio` 之后释放（只释放 PCM 缓冲）；
- `Music` 必须在 `Audio` 之前释放，否则析构会跳过 `Mix_FreeMusic()`。

`loadSound(SDL_RWops*, bool freesrc)` / `loadMusic(SDL_RWops*, bool freesrc)`
遵循 SDL_RWops 所有权：`freesrc == true` 时由 SDL_mixer 关闭。

## 3. 音量总线

```cpp
enum class AudioBus { Master, Music, Sfx, Ui, Count };

audio->setMasterVolume(1.0f);
audio->setBusVolume(my::AudioBus::Sfx, 0.8f);
audio->setMusicVolume(0.6f);
```

最终音量 = 资源/通道音量 × 所属总线音量 × Master。

## 4. 音效通道

```cpp
int channel = audio->play(click, 0, 0.35f);
audio->stop(channel);
audio->pause(channel);
audio->resume(channel);

bool playing = audio->channelPlaying(channel);
audio->stopAll();
audio->pauseAll();
```

- `play()` 返回通道下标（>= 0）；失败返回 `-1`；
- `loops` 与 SDL_mixer 一致：0 播放一次，-1 无限循环；
- 播放期间 `Audio` 持有 `shared_ptr<Sound>`，调用者可以立即释放自己的引用；
- 每帧调用 `audio->update()` 回收已结束的通道。

## 5. 音乐

```cpp
audio->playMusic(bgm, -1, 200);
audio->pauseMusic();
audio->resumeMusic();
audio->stopMusic(200);
```

同一时间只有一条音乐流；开始新音乐时旧音乐立即停止并释放引用。

## 6. 每帧维护

```cpp
audio->update();
```

`update()` 负责：

- 回收已经停止的音效通道；
- 推进淡入音量；
- 回收已经结束的音乐引用。

应用必须在主循环每帧调用一次。
