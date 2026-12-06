# =============================================================================
# microYoukai - engine static library build (POSIX and Windows/MinGW)
#
# Targets
#   make                 build Debug and Release static libraries
#   make debug           lib/Debug/libmicroYoukai.a
#   make release         lib/Release/libmicroYoukai.a
#   make demo            build test/demo (Debug) against the Debug library
#   make demo-release    build test/demo (Release) against the Release library
#   make demo-all        build both demo configurations
#   make autotest        build the Debug demo and run its synthetic tests
#   make selftest        build the Debug demo and run the SDL/GL smoke test
#   make clean           remove obj/, lib/, and test/demo build output
#   make rebuild         clean, then build the libraries
#   make install         POSIX only: install the release library + headers
#   make uninstall       POSIX only: remove them
#   make help            print this list
#
# The engine is a static archive. The executable demo lives in test/demo and
# links libmicroYoukai.a plus SDL2 / SDL2_image / SDL2_ttf / SDL2_mixer / GL.
#
# Platform selection
#   Windows is detected via $(OS)=$(Windows_NT). The host can be overridden
#   explicitly:  make PLATFORM=posix   /   make PLATFORM=windows
#
# Layout
#   src/             C++ sources compiled into the library (no main)
#   include/         public headers
#   obj/<cfg>/       library object files
#   lib/<cfg>/       libmicroYoukai.a
#   test/demo/       demo subproject (own Makefile + main.cpp)
#   test/demo/bin/   demo executable and runtime DLLs (per configuration)
#
# Run make from this directory: the layout below is relative to it.
# build.bat / build.sh change into the project directory for you.
# =============================================================================

.DEFAULT_GOAL := all

# -----------------------------------------------------------------------------
# Host platform
# -----------------------------------------------------------------------------
ifeq ($(OS),Windows_NT)
  HOST_PLATFORM := windows
else
  HOST_PLATFORM := posix
endif
PLATFORM ?= $(HOST_PLATFORM)

ifeq ($(filter $(PLATFORM),windows posix),)
  $(error unsupported PLATFORM '$(PLATFORM)': use make PLATFORM=posix or make PLATFORM=windows)
endif

# -----------------------------------------------------------------------------
# Project layout
# PROJDIR is the directory holding this Makefile, so the default SDK location
# stays correct no matter where make is invoked from.
# -----------------------------------------------------------------------------
PROJDIR := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))

APP         := microYoukai
APP_VERSION := alpha5.0
SRCDIR      := src
INCDIR := include
OBJDIR := obj
LIBDIR := lib
# Demo binaries belong to the demo subproject, not to the engine build.
BINDIR := test/demo/bin

# The demo's main() is not part of the engine archive.
SRCS := $(filter-out $(SRCDIR)/main.cpp,$(wildcard $(SRCDIR)/*.cpp))

# -----------------------------------------------------------------------------
# Toolchain defaults (the platform block below may override the whole line)
# -----------------------------------------------------------------------------
CC ?= cc
CXX ?= c++
# make predefines LD=ld, so an unconditional assignment is required here;
# the link driver has to be the C compiler, not the bare linker.
LD := $(CC)
AR ?= ar

# -----------------------------------------------------------------------------
# Common flags
# -----------------------------------------------------------------------------
CPPFLAGS += -I$(INCDIR) -MMD -MP
CXXFLAGS += -std=gnu++14 -Wall -Wextra -fno-exceptions -fno-rtti

# Per-configuration flags; platform blocks below append to these. Deliberately
# recursive (=, not :=) so flags added by the platform blocks - the XP defines
# and anything configure() writes - are picked up when the rules run.
CXXFLAGS_DEBUG    = $(CXXFLAGS) -O0 -g
CXXFLAGS_RELEASE  = $(CXXFLAGS) -O2

# -----------------------------------------------------------------------------
# Windows / MinGW
#
# Everything the build needs lives inside the repository (win32sdk/), including
# the compiler, so no PATH setup is required and no system MinGW is picked up.
# The target OS is Windows XP: only XP-level Win32 APIs are declared, the PE
# subsystem version is pinned to 5.01, and the gcc/C++ runtimes are linked
# statically because XP has no libgcc_s_*.dll / libstdc++-6.dll.
# -----------------------------------------------------------------------------
ifeq ($(PLATFORM),windows)
  EXE    := .exe
  SDKDIR ?= $(PROJDIR)/win32sdk
  MINGW  := $(SDKDIR)/MinGW/bin

  CC  := $(MINGW)/gcc.exe
  CXX := $(MINGW)/g++.exe
  LD  := $(MINGW)/g++.exe
  AR  := $(MINGW)/ar.exe

  # cc1.exe / as.exe load their runtime DLLs from the toolchain's own bin/.
  export PATH := $(MINGW);$(PATH)

  CPPFLAGS += -I$(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/include \
              -I$(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/include/SDL2 \
              -I$(SDKDIR)/SDL2_image-2.0.5/i686-w64-mingw32/include \
              -I$(SDKDIR)/SDL2_ttf-2.0.18/i686-w64-mingw32/include \
              -I$(SDKDIR)/SDL2_mixer-2.0.4/i686-w64-mingw32/include \
              -I$(SDKDIR)/gettext1.0-iconv1.19-shared-32-dev-gcc/include

  CXXFLAGS += -D_WIN32_WINNT=0x0501 -DWINVER=0x0501

  # ---------------------------------------------------------------------------
  # Compiler temporaries
  #
  # cc1 writes its intermediate files into %TMP%/%TEMP%. On locked-down
  # machines - and inside a sandboxed shell - the system temp directory is not
  # writable, and the compile dies with "Cannot create temporary file in
  # ...\Temp\: Permission denied". Keeping the temporaries inside the build
  # tree makes the build independent of the environment.
  # ---------------------------------------------------------------------------
  BUILDTMP := $(OBJDIR)/tmp
  export TMP  := $(subst /,\,$(abspath $(BUILDTMP)))
  export TEMP := $(TMP)

  MKDIRP = cmd /c if not exist "$(subst /,\,$(1))" md "$(subst /,\,$(1))"
  RMDIRP = cmd /c if exist "$(subst /,\,$(1))" rd /s /q "$(subst /,\,$(1))"
  RM_FILE = cmd /c if exist "$(subst /,\,$(1))" del /q "$(subst /,\,$(1))"

  INSTALL_HINT := not available on Windows (POSIX only)
endif

# -----------------------------------------------------------------------------
# POSIX
#
# Follows the usual ./configure && make flow:
#   - configure writes config.mk with the flags discovered on this machine;
#   - when config.mk is absent, pkg-config is queried directly instead.
# The demo Makefile consumes the same pkg-config modules.
# -----------------------------------------------------------------------------
ifeq ($(PLATFORM),posix)
  EXE :=
  PKG_CONFIG  ?= pkg-config
  PKG_MODULES := sdl2 SDL2_image SDL2_ttf SDL2_mixer

  ifneq ($(wildcard config.mk),)
    include config.mk
  else
    CPPFLAGS += $(shell $(PKG_CONFIG) --cflags $(PKG_MODULES) 2>/dev/null)
  endif

  MKDIRP = mkdir -p $(1)
  RMDIRP = rm -rf $(1)
  RM_FILE = rm -f $(1)

  PREFIX  ?= /usr/local
  DESTDIR ?=
  INSTALL_HINT := install library and headers into $(DESTDIR)$(PREFIX)
endif

# -----------------------------------------------------------------------------
# Build output
# -----------------------------------------------------------------------------
DEBUG_OBJDIR   := $(OBJDIR)/Debug
RELEASE_OBJDIR := $(OBJDIR)/Release
DEBUG_LIBDIR   := $(LIBDIR)/Debug
RELEASE_LIBDIR := $(LIBDIR)/Release

OBJS_DEBUG   := $(patsubst $(SRCDIR)/%.cpp,$(DEBUG_OBJDIR)/%.o,$(SRCS))
OBJS_RELEASE := $(patsubst $(SRCDIR)/%.cpp,$(RELEASE_OBJDIR)/%.o,$(SRCS))

LIB_DEBUG   := $(DEBUG_LIBDIR)/lib$(APP).a
LIB_RELEASE := $(RELEASE_LIBDIR)/lib$(APP).a

# -----------------------------------------------------------------------------
# Build rules: static library
# -----------------------------------------------------------------------------
all: debug release

debug: $(LIB_DEBUG)
release: $(LIB_RELEASE)

# Code::Blocks drives this Makefile through these capitalised targets.
Debug: debug
Release: release

$(LIB_DEBUG): $(OBJS_DEBUG) | $(DEBUG_LIBDIR)
	$(info Linking (DEBUG) $^ -> $@)
	@$(call RM_FILE,$@)
	@$(AR) rcs $@ $^

$(LIB_RELEASE): $(OBJS_RELEASE) | $(RELEASE_LIBDIR)
	$(info Linking (RELEASE) $^ -> $@)
	@$(call RM_FILE,$@)
	@$(AR) rcs $@ $^

$(DEBUG_OBJDIR)/%.o: $(SRCDIR)/%.cpp | $(DEBUG_OBJDIR) $(BUILDTMP)
	$(info Compiling (DEBUG) $< -> $@)
	@$(CXX) $(CPPFLAGS) $(CXXFLAGS_DEBUG) -c $< -o $@

$(RELEASE_OBJDIR)/%.o: $(SRCDIR)/%.cpp | $(RELEASE_OBJDIR) $(BUILDTMP)
	$(info Compiling (RELEASE) $< -> $@)
	@$(CXX) $(CPPFLAGS) $(CXXFLAGS_RELEASE) -c $< -o $@

$(DEBUG_OBJDIR) $(RELEASE_OBJDIR) $(DEBUG_LIBDIR) $(RELEASE_LIBDIR) $(BUILDTMP):
	@$(call MKDIRP,$@)

# -----------------------------------------------------------------------------
# Demo subproject
# -----------------------------------------------------------------------------
demo: debug
	$(MAKE) -C test/demo debug LIB_READY=1

demo-release: release
	$(MAKE) -C test/demo release LIB_READY=1

demo-all: all
	$(MAKE) -C test/demo all LIB_READY=1

autotest: demo
	$(BINDIR)/Debug/$(APP)$(EXE) --autotest

selftest: demo
	$(BINDIR)/Debug/$(APP)$(EXE) --selftest

# -----------------------------------------------------------------------------
# Clean / rebuild
# -----------------------------------------------------------------------------
clean:
	@$(call RMDIRP,$(OBJDIR))
	@$(call RMDIRP,$(LIBDIR))
	@$(call RMDIRP,$(BINDIR))
	-@$(MAKE) -C test/demo clean

# Recursive invocation, so `make -j rebuild` still cleans before it builds.
rebuild:
	@$(MAKE) clean
	@$(MAKE) all

# -----------------------------------------------------------------------------
# Install (POSIX only; Windows builds are meant to be used from the build tree)
# -----------------------------------------------------------------------------
ifeq ($(PLATFORM),posix)
install: $(LIB_RELEASE)
	@$(call MKDIRP,$(DESTDIR)$(PREFIX)/lib)
	@$(call MKDIRP,$(DESTDIR)$(PREFIX)/include/microYoukai)
	install -m 644 $(LIB_RELEASE) $(DESTDIR)$(PREFIX)/lib/lib$(APP).a
	cp -R include/. $(DESTDIR)$(PREFIX)/include/microYoukai/

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/lib/lib$(APP).a
	rm -rf $(DESTDIR)$(PREFIX)/include/microYoukai
else
# Windows: there is no install prefix; use the library from lib/<cfg>/.
install uninstall:
	@echo install/uninstall are POSIX targets; use lib/Debug or lib/Release in place
	@exit 1
endif

help:
	@echo microYoukai build targets ($(APP_VERSION))
	@echo   all          build Debug and Release static libraries
	@echo   debug        lib/Debug/lib$(APP).a
	@echo   release      lib/Release/lib$(APP).a
	@echo   demo         build test/demo (Debug)
	@echo   demo-release build test/demo (Release)
	@echo   demo-all     build both demo configurations
	@echo   autotest     build the Debug demo and run synthetic tests
	@echo   selftest     build the Debug demo and run library smoke tests
	@echo   clean        remove obj/, lib/, and test/demo build output
	@echo   rebuild      clean followed by all
	@echo   install      $(INSTALL_HINT)
	@echo   help         this message
	@echo   platform: $(PLATFORM)

.PHONY: all debug release Debug Release clean rebuild help install uninstall \
        demo demo-release demo-all autotest selftest

# Do not leave a half-written object or binary behind after a failed recipe.
.DELETE_ON_ERROR:

# Header dependencies generated by -MMD.
-include $(OBJS_DEBUG:.o=.d) $(OBJS_RELEASE:.o=.d)
