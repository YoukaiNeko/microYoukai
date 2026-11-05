#!/bin/sh
# =============================================================================
# microYoukai - POSIX build helper
#
# Follows the usual autotools flow: run ./configure once (it writes config.mk),
# then make. This script does both, and forwards its arguments to make.
#
# Usage:
#   ./build.sh               configure if needed, then build libraries + demos
#   ./build.sh debug         Debug static library
#   ./build.sh release       Release static library
#   ./build.sh demo          Debug demo (links the static library)
#   ./build.sh demo-all      Debug and Release demos
#   ./build.sh clean         remove obj/, lib/, test/demo build output
#   ./build.sh install       install library + headers (default /usr/local)
#
# Extra arguments are forwarded, e.g.  ./build.sh demo-release -j4
# =============================================================================
set -e
cd "$(dirname "$0")"

if [ ! -f config.mk ] && [ -x ./configure ]; then
    echo "[build] config.mk missing, running ./configure"
    ./configure
fi

if [ "$#" -eq 0 ]; then
    set -- all demo-all
fi

exec make "$@"
