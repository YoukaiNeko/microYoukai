#!/bin/sh
# =============================================================================
# microYoukai - POSIX build helper
#
# Follows the usual autotools flow: run ./configure once (it writes config.mk),
# then make. This script does both, and forwards its arguments to make.
#
# Usage:
#   ./build.sh               configure if needed, then build Debug + Release
#   ./build.sh debug         console build
#   ./build.sh release       optimised build
#   ./build.sh clean         remove obj/ and bin/
#   ./build.sh install       install into $(PREFIX)/bin  (default /usr/local)
#
# Extra arguments are forwarded, e.g.  ./build.sh release -j4
# =============================================================================
set -e
cd "$(dirname "$0")"

if [ ! -f config.mk ] && [ -x ./configure ]; then
    echo "[build] config.mk missing, running ./configure"
    ./configure
fi

exec make "$@"
