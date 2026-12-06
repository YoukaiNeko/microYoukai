/* ===========================================================================
 * src/my_detail.hpp - 引擎实现内部共享声明（不对外安装）
 * =========================================================================== */
#ifndef MICRO_YOUKAI_SRC_MY_DETAIL_HPP
#define MICRO_YOUKAI_SRC_MY_DETAIL_HPP

namespace my {

class EventTarget;

namespace detail {

void invalidateWorldPick();
unsigned int worldPickGeneration();

void invalidateUiPick();
unsigned int uiPickGeneration();

/* 事件目标销毁前清空所有派发器中的观察指针。 */
void notifyEventTargetGone(EventTarget* target);

} /* namespace detail */
} /* namespace my */

#endif /* MICRO_YOUKAI_SRC_MY_DETAIL_HPP */
