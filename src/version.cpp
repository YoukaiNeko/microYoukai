/* ===========================================================================
 * src/version.cpp - 库版本信息
 * =========================================================================== */
#include "my/version.hpp"

namespace my {

const char* versionString() {
    return MY_VERSION_STRING;
}

unsigned int versionNumber() {
    return MY_VERSION_NUMBER;
}

} /* namespace my */
