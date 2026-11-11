/* ===========================================================================
 * include/core/my_version.h - 库版本信息
 *
 * 当前公开版本为 alpha4.3。数值分量用于功能判断，字符串形式用于展示。
 * =========================================================================== */
#ifndef MICRO_YOUKAI_MY_VERSION_H
#define MICRO_YOUKAI_MY_VERSION_H

#define MY_VERSION_MAJOR  4
#define MY_VERSION_MINOR  3
#define MY_VERSION_PATCH  0

#define MY_VERSION_STATUS "alpha"
#define MY_VERSION_STRING "alpha4.3"

/* 0xMMmmpp：主版本、次版本与补丁号打包为一个整数。 */
#define MY_VERSION_NUMBER \
    (((unsigned int)MY_VERSION_MAJOR << 16) | \
     ((unsigned int)MY_VERSION_MINOR << 8) | \
     (unsigned int)MY_VERSION_PATCH)

/* 返回规范版本字符串，例如 "alpha4.3"。 */
const char* my_version_string(void);

/* 返回 MY_VERSION_NUMBER。 */
unsigned int my_version_number(void);

#endif /* MICRO_YOUKAI_MY_VERSION_H */
