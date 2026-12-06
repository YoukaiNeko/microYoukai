/* ===========================================================================
 * include/my/version.hpp - 库版本信息
 *
 * alpha6.0 起公共 API 为 C++（namespace my），旧 C ABI 不再提供。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_VERSION_HPP
#define MICRO_YOUKAI_MY_VERSION_HPP

#define MY_VERSION_MAJOR 6
#define MY_VERSION_MINOR 0
#define MY_VERSION_PATCH 0

#define MY_VERSION_STATUS "alpha"
#define MY_VERSION_STRING "alpha6.0"

/* 0xMMmmpp：主版本、次版本与补丁号打包为一个整数。 */
#define MY_VERSION_NUMBER \
    ((static_cast<unsigned int>(MY_VERSION_MAJOR) << 16) | \
     (static_cast<unsigned int>(MY_VERSION_MINOR) << 8) | \
     static_cast<unsigned int>(MY_VERSION_PATCH))

namespace my {

/* 返回规范版本字符串，例如 "alpha6.0"。 */
const char* versionString();

/* 返回 MY_VERSION_NUMBER。 */
unsigned int versionNumber();

} /* namespace my */

#endif /* MICRO_YOUKAI_MY_VERSION_HPP */
