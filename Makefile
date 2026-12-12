# =============================================================================
# microYoukai - engine static library build (POSIX and Windows/MinGW)
#
# Targets
#   make                 build the Debug and Release packages
#   make debug           build/Debug   (library + headers + runtime files)
#   make release         build/Release (library + headers + runtime files)
#   make clean           remove build/
#   make rebuild         clean, then all
#   make install         POSIX only: install the release library + headers
#   make uninstall       POSIX only: remove them
#   make help            print this list
#
# Each configuration directory is a self-contained package that can be zipped
# and uploaded as a GitHub release:
#   build/<cfg>/lib/       libmicroYoukai.a
#   build/<cfg>/include/   public headers (a copy of include/)
#   build/<cfg>/bin/       runtime files of the dependencies (DLLs, licences)
#   build/<cfg>/obj/       object files
#
# The engine is a static archive; executables belong to their own subprojects
# (test/demo, test/humanization). Those have separate Makefiles and separate
# build trees, and link build/<cfg>/lib/libmicroYoukai.a.
#
# Platform selection
#   Windows is detected via $(OS)=$(Windows_NT). The host can be overridden
#   explicitly:  make PLATFORM=posix   /   make PLATFORM=windows
#
# Layout
#   src/             C++ sources compiled into the library (no main)
#   include/         public headers
#   build/<cfg>/     per-configuration output (see above)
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
APP_VERSION := alpha7.1
SRCDIR      := src
INCDIR      := include
BUILD       := build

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
  BUILDTMP := $(BUILD)/tmp
  export TMP  := $(subst /,\,$(abspath $(BUILDTMP)))
  export TEMP := $(TMP)

  # Dependency runtime directories. Every file in them is published in the
  # package's bin/ directory: the DLLs the executables load, plus the licence
  # texts that have to travel with them.
  SDL2_BINDIR       := $(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/bin
  SDL2_IMAGE_BINDIR := $(SDKDIR)/SDL2_image-2.0.5/i686-w64-mingw32/bin
  SDL2_TTF_BINDIR   := $(SDKDIR)/SDL2_ttf-2.0.18/i686-w64-mingw32/bin
  SDL2_MIXER_BINDIR := $(SDKDIR)/SDL2_mixer-2.0.4/i686-w64-mingw32/bin
  GETTEXT_BINDIR    := $(SDKDIR)/gettext1.0-iconv1.19-shared-32-dev-gcc/bin

  # Dependency development files. They are merged into the package's include/
  # and lib/ directories, so the result is a complete SDK: headers, import
  # libraries (both .dll.a and the static archives) and the runtime DLLs.
  SDL2_INCDIR       := $(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/include
  SDL2_IMAGE_INCDIR := $(SDKDIR)/SDL2_image-2.0.5/i686-w64-mingw32/include
  SDL2_TTF_INCDIR   := $(SDKDIR)/SDL2_ttf-2.0.18/i686-w64-mingw32/include
  SDL2_MIXER_INCDIR := $(SDKDIR)/SDL2_mixer-2.0.4/i686-w64-mingw32/include
  GETTEXT_INCDIR    := $(SDKDIR)/gettext1.0-iconv1.19-shared-32-dev-gcc/include

  SDL2_LIBDIR       := $(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/lib
  SDL2_IMAGE_LIBDIR := $(SDKDIR)/SDL2_image-2.0.5/i686-w64-mingw32/lib
  SDL2_TTF_LIBDIR   := $(SDKDIR)/SDL2_ttf-2.0.18/i686-w64-mingw32/lib
  SDL2_MIXER_LIBDIR := $(SDKDIR)/SDL2_mixer-2.0.4/i686-w64-mingw32/lib
  GETTEXT_LIBDIR    := $(SDKDIR)/gettext1.0-iconv1.19-shared-32-dev-gcc/lib

  MKDIRP = cmd /c if not exist "$(subst /,\,$(1))" md "$(subst /,\,$(1))"
  RMDIRP = cmd /c if exist "$(subst /,\,$(1))" rd /s /q "$(subst /,\,$(1))"
  RM_FILE = cmd /c if exist "$(subst /,\,$(1))" del /q "$(subst /,\,$(1))"
  # /d keeps the staging step cheap: only files newer than the copy are moved.
  COPY_TREE  = cmd /c xcopy /y /d /q /s /e /i "$(subst /,\,$(1))" "$(subst /,\,$(2))" >nul 2>nul
  COPY_FILES = cmd /c xcopy /y /d /q "$(subst /,\,$(1))\*" "$(subst /,\,$(2))\" >nul 2>nul

  # $(1) is the configuration directory, e.g. build/Debug.
  # Precompiled headers (.gch) are build artefacts, not part of the package:
  # a stale one next to a header would be picked up by the consumer's compiler.
  define stage_package
	@$(call MKDIRP,$(1)/include)
	@$(call COPY_TREE,$(INCDIR),$(1)/include)
	@$(call COPY_TREE,$(SDL2_INCDIR),$(1)/include)
	@$(call COPY_TREE,$(SDL2_IMAGE_INCDIR),$(1)/include)
	@$(call COPY_TREE,$(SDL2_TTF_INCDIR),$(1)/include)
	@$(call COPY_TREE,$(SDL2_MIXER_INCDIR),$(1)/include)
	@$(call COPY_TREE,$(GETTEXT_INCDIR),$(1)/include)
	@cmd /c if exist "$(subst /,\,$(1))\include\my\*.gch" del /q "$(subst /,\,$(1))\include\my\*.gch"
	@$(call MKDIRP,$(1)/lib)
	@$(call COPY_TREE,$(SDL2_LIBDIR),$(1)/lib)
	@$(call COPY_TREE,$(SDL2_IMAGE_LIBDIR),$(1)/lib)
	@$(call COPY_TREE,$(SDL2_TTF_LIBDIR),$(1)/lib)
	@$(call COPY_TREE,$(SDL2_MIXER_LIBDIR),$(1)/lib)
	@$(call COPY_TREE,$(GETTEXT_LIBDIR),$(1)/lib)
	@$(call MKDIRP,$(1)/bin)
	@$(call COPY_FILES,$(SDL2_BINDIR),$(1)/bin)
	@$(call COPY_FILES,$(SDL2_IMAGE_BINDIR),$(1)/bin)
	@$(call COPY_FILES,$(SDL2_TTF_BINDIR),$(1)/bin)
	@$(call COPY_FILES,$(SDL2_MIXER_BINDIR),$(1)/bin)
	@$(call COPY_FILES,$(GETTEXT_BINDIR),$(1)/bin)
  endef

  INSTALL_HINT := not available on Windows (POSIX only)
endif

# -----------------------------------------------------------------------------
# POSIX
#
# Follows the usual ./configure && make flow:
#   - configure writes config.mk with the flags discovered on this machine;
#   - when config.mk is absent, pkg-config is queried directly instead.
# The subproject Makefiles consume the same pkg-config modules.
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
  COPY_TREE  = mkdir -p "$(2)" && cp -R "$(1)/." "$(2)/"
  COPY_FILES = mkdir -p "$(2)" && cp -f "$(1)"/* "$(2)"/

  # $(1) is the configuration directory, e.g. build/Debug.
  # Precompiled headers are build artefacts, not part of the package.
  define stage_package
	@$(call MKDIRP,$(1)/include)
	@$(call COPY_TREE,$(INCDIR),$(1)/include)
	@find "$(1)/include" -name '*.gch' -delete 2>/dev/null || true
	@$(call MKDIRP,$(1)/bin)
  endef

  PREFIX  ?= /usr/local
  DESTDIR ?=
  INSTALL_HINT := install library and headers into $(DESTDIR)$(PREFIX)
endif

# -----------------------------------------------------------------------------
# Build output
# -----------------------------------------------------------------------------
DEBUG_BUILDDIR   := $(BUILD)/Debug
RELEASE_BUILDDIR := $(BUILD)/Release
DEBUG_OBJDIR     := $(DEBUG_BUILDDIR)/obj
RELEASE_OBJDIR   := $(RELEASE_BUILDDIR)/obj
DEBUG_LIBDIR     := $(DEBUG_BUILDDIR)/lib
RELEASE_LIBDIR   := $(RELEASE_BUILDDIR)/lib

OBJS_DEBUG   := $(patsubst $(SRCDIR)/%.cpp,$(DEBUG_OBJDIR)/%.o,$(SRCS))
OBJS_RELEASE := $(patsubst $(SRCDIR)/%.cpp,$(RELEASE_OBJDIR)/%.o,$(SRCS))

LIB_DEBUG   := $(DEBUG_LIBDIR)/lib$(APP).a
LIB_RELEASE := $(RELEASE_LIBDIR)/lib$(APP).a

# -----------------------------------------------------------------------------
# Build rules: static library
# -----------------------------------------------------------------------------
all: debug release

debug: $(LIB_DEBUG) stage-debug
release: $(LIB_RELEASE) stage-release

# Code::Blocks drives this Makefile through these capitalised targets.
Debug: debug
Release: release

$(LIB_DEBUG): $(OBJS_DEBUG) | $(DEBUG_LIBDIR)
	$(info Linking  (DEBUG) $^ -> $@)
	@$(call RM_FILE,$@)
	@$(AR) rcs $@ $^

$(LIB_RELEASE): $(OBJS_RELEASE) | $(RELEASE_LIBDIR)
	$(info Linking  (RELEASE) $^ -> $@)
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

# Publish headers and dependency runtime files next to the archive. Phony, so
# the package stays complete even when the library itself is up to date.
stage-debug:
	$(call stage_package,$(DEBUG_BUILDDIR))

stage-release:
	$(call stage_package,$(RELEASE_BUILDDIR))

# -----------------------------------------------------------------------------
# Clean / rebuild
# -----------------------------------------------------------------------------
clean:
	@$(call RMDIRP,$(BUILD))

# Recursive invocation, so `make -j rebuild` still cleans before it builds.
rebuild:
	@$(MAKE) clean
	@$(MAKE) all

# -----------------------------------------------------------------------------
# Install (POSIX only; Windows builds are meant to be used from build/<cfg>/)
# -----------------------------------------------------------------------------
ifeq ($(PLATFORM),posix)
install: release
	@$(call MKDIRP,$(DESTDIR)$(PREFIX)/lib)
	@$(call MKDIRP,$(DESTDIR)$(PREFIX)/include/microYoukai)
	install -m 644 $(LIB_RELEASE) $(DESTDIR)$(PREFIX)/lib/lib$(APP).a
	cp -R $(INCDIR)/. $(DESTDIR)$(PREFIX)/include/microYoukai/

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/lib/lib$(APP).a
	rm -rf $(DESTDIR)$(PREFIX)/include/microYoukai
else
# Windows: there is no install prefix; use the package in build/<cfg>/.
install uninstall:
	@echo install/uninstall are POSIX targets; use build/Debug or build/Release in place
	@exit 1
endif

help:
	@echo microYoukai build targets ($(APP_VERSION))
	@echo   all          build the Debug and Release packages
	@echo   debug        $(DEBUG_BUILDDIR)/{lib,include,bin}
	@echo   release      $(RELEASE_BUILDDIR)/{lib,include,bin}
	@echo   clean        remove $(BUILD)/
	@echo   rebuild      clean followed by all
	@echo   install      $(INSTALL_HINT)
	@echo   help         this message
	@echo   platform: $(PLATFORM)

.PHONY: all debug release Debug Release stage-debug stage-release clean \
        rebuild help install uninstall

# Do not leave a half-written object or binary behind after a failed recipe.
.DELETE_ON_ERROR:

# Header dependencies generated by -MMD.
-include $(OBJS_DEBUG:.o=.d) $(OBJS_RELEASE:.o=.d)
