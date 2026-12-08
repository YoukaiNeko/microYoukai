/* ===========================================================================
 * include/my/stage.hpp - 场景栈
 *
 * push/replace 接收 unique_ptr，失败时由 Stage 销毁；切换延迟到 apply()。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_STAGE_HPP
#define MICRO_YOUKAI_MY_STAGE_HPP

#include "my/scene.hpp"

#include <memory>
#include <vector>

namespace my {

class Window;
class Input;
class Renderer;
class Audio;

class Stage {
public:
    explicit Stage(Window& window);
    ~Stage();

    Stage(const Stage&) = delete;
    Stage& operator=(const Stage&) = delete;

    /* 运行时入口：mainLoop(stage) 通过这些访问器拿到窗口服务。 */
    Window& window() const;
    Input& input() const;
    Renderer& renderer() const;

    /* 可选音频服务；Stage 不拥有 Audio，调用者保证其生命周期。 */
    void setAudio(Audio* audio) { audio_ = audio; }
    Audio* audio() const { return audio_; }

    /* 成功即接管 scene；失败时 scene 被销毁。 */
    bool push(std::unique_ptr<Scene> scene, SceneMode mode);
    bool pop();
    bool replace(std::unique_ptr<Scene> scene);

    void apply();

    int count() const { return static_cast<int>(scenes_.size()); }
    Scene* at(int index);
    Scene* top();
    Scene* bottom();

private:
    enum class CommandOp {
        Push = 1,
        Pop,
        Replace
    };

    struct Command {
        CommandOp op;
        std::unique_ptr<Scene> scene;
        SceneMode mode;

        Command() : op(CommandOp::Push), scene(), mode(SceneMode::Normal) {}
    };

    bool contains(const Scene* scene) const;
    int effectiveCount() const;
    int topModalIndex() const;
    void refresh();
    bool pushInternal(std::unique_ptr<Scene> scene, SceneMode mode);
    void popInternal();
    void clearInternal();

    Window* window_;
    std::vector<std::unique_ptr<Scene>> scenes_;
    std::vector<Command> commands_;
    Audio* audio_;
    bool applying_;
};

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_STAGE_HPP */
