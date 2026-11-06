/* ===========================================================================
 * src/my_version.c - 库版本信息
 * =========================================================================== */
#include "core/my_version.h"

const char* my_version_string(void) {
    return MY_VERSION_STRING;
}

unsigned int my_version_number(void) {
    return MY_VERSION_NUMBER;
}
