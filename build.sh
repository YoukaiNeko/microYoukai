#!/bin/sh
# =============================================================================
# microYoukai - POSIX build helper (engine library only)
#
# Follows the usual autotools flow: run ./configure once (it writes config.mk),
# then make. This script does both, and forwards its arguments to make.
#
# The demo and humanization programs are separate projects with their own
# Makefiles; build the engine here first, then run make inside their
# directories.
#
# Usage:
#   ./build.sh               configure if needed, then build both packages
#   ./build.sh debug         build/Debug   (lib + include + bin)
#   ./build.sh release       build/Release (lib + include + bin)
#   ./build.sh clean         remove build/
#   ./build.sh install       install library + headers (default /usr/local)
#
# Extra arguments are forwarded, e.g.  ./build.sh all -j4
# =============================================================================
set -e
cd "$(dirname "$0")"

if [ ! -f config.mk ] && [ -x ./configure ]; then
    echo "[build] config.mk missing, running ./configure"
    ./configure
fi

if [ "$#" -eq 0 ]; then
    set -- all
fi

exec make "$@"
