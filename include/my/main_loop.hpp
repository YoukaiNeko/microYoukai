/* ===========================================================================
 * include/my/main_loop.hpp - 默认游戏主循环
 *
 * 用户只需要组装 Window + Stage，然后：
 *
 *   my::Stage stage(*window);
 *   stage.replace(std::unique_ptr<my::Scene>(new GameScene(*window)));
 *   return my::mainLoop(stage);
 *
 * mainLoop 负责输入泵、场景 update/flush、相机更新、UI 布局、渲染、
 * present、场景切换 apply 与关闭检测。需要截图/固定步长等自定义流程时，
 * 可以自己循环调用 runFrame()。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_MAIN_LOOP_HPP
#define MICRO_YOUKAI_MY_MAIN_LOOP_HPP

namespace my {

class Stage;

/* 运行一帧：beginFrame -> pump -> update -> flush -> render -> present。
 * dt 单位为秒；返回 false 表示渲染器无法开始新帧。 */
bool runFrame(Stage& stage, double dt);

/* 默认主循环。maxFrames <= 0 表示一直运行到窗口关闭；
 * 返回 0 表示正常退出，1 表示渲染失败。 */
int mainLoop(Stage& stage, int maxFrames = 0);

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_MAIN_LOOP_HPP */
