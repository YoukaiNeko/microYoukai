# =============================================================================
# microYoukai demo subproject (C++)
#
# Builds its own executable only. It does not drive the engine build, and it
# does not use the SDK inside win32sdk/: the only external inputs are the
# engine packages produced by the project root:
#   ../../build/<cfg>/include   engine + dependency headers
#   ../../build/<cfg>/lib       libmicroYoukai.a + dependency import libraries
#   ../../build/<cfg>/bin       dependency runtime files (copied next to the exe)
# The MinGW compiler is the only thing still taken from win32sdk/.
#
# Every configuration directory is a self-contained, runnable package:
#   test/demo/build/<cfg>/bin/   microYoukai.exe + dependency runtime files
#   test/demo/build/<cfg>/obj/   object files
# =============================================================================

.DEFAULT_GOAL := all

ROOT  := $(patsubst %/,%,$(abspath ../..))
APP   := microYoukai
BUILD := build

ifeq ($(OS),Windows_NT)
  HOST_PLATFORM := windows
else
  HOST_PLATFORM := posix
endif
PLATFORM ?= $(HOST_PLATFORM)

ifeq ($(filter $(PLATFORM),windows posix),)
  $(error unsupported PLATFORM '$(PLATFORM)': use PLATFORM=windows or PLATFORM=posix)
endif

SRC := main.cpp demo_app.cpp demo_autotest.cpp demo_selftest.cpp demo_util.cpp

CC ?= cc
CXX ?= c++
LD := $(CXX)

CPPFLAGS += -MMD -MP
CXXFLAGS += -std=gnu++14 -Wall -Wextra -fno-exceptions -fno-rtti
CXXFLAGS += -pipe

# Release demo is a GUI subsystem executable on Windows (no console window).
GUI_LDFLAGS :=

# Recursive, so the platform blocks below can append -D_WIN32_WINNT / -DWINVER.
CXXFLAGS_DEBUG   = $(CXXFLAGS) -O0 -g
CXXFLAGS_RELEASE = $(CXXFLAGS) -O2

# -----------------------------------------------------------------------------
# Windows / MinGW
#
# Only the compiler is taken from win32sdk/; headers, libraries and runtime
# files come from the engine package in build/<cfg>/.
# -----------------------------------------------------------------------------
ifeq ($(PLATFORM),windows)
  EXE    := .exe
  SDKDIR ?= $(ROOT)/win32sdk
  MINGW  := $(SDKDIR)/MinGW/bin

  CC  := $(MINGW)/gcc.exe
  CXX := $(MINGW)/g++.exe
  LD  := $(MINGW)/g++.exe

  export PATH := $(MINGW);$(PATH)

  CXXFLAGS += -D_WIN32_WINNT=0x0501 -DWINVER=0x0501

  LDFLAGS += -Wl,--major-subsystem-version,5 -Wl,--minor-subsystem-version,1 \
             -static-libgcc -static-libstdc++

  GUI_LDFLAGS := -mwindows

  COMMON_LDLIBS := -lmingw32 -lSDL2main -lSDL2 -lSDL2_image -lSDL2_ttf \
                   -lSDL2_mixer -lintl -liconv -lopengl32 -luser32 -lgdi32 \
                   -lwinmm -ldxguid

  BUILDTMP := $(BUILD)/tmp
  export TMP  := $(subst /,\,$(abspath $(BUILDTMP)))
  export TEMP := $(TMP)

  MKDIRP = cmd /c if not exist "$(subst /,\,$(1))" md "$(subst /,\,$(1))"
  RMDIRP = cmd /c if exist "$(subst /,\,$(1))" rd /s /q "$(subst /,\,$(1))"
  COPY_FILES = cmd /c xcopy /y /d /q "$(subst /,\,$(1))\*" "$(subst /,\,$(2))\" >nul 2>nul

  # $(1) is this project's configuration directory, $(2) is the engine package
  # configuration whose runtime files are published next to the executable.
  define stage_runtime
	@$(call MKDIRP,$(1)/bin)
	@$(call COPY_FILES,$(ROOT)/build/$(2)/bin,$(1)/bin)
  endef
endif

# -----------------------------------------------------------------------------
# POSIX
# -----------------------------------------------------------------------------
ifeq ($(PLATFORM),posix)
  EXE :=
  PKG_CONFIG  ?= pkg-config
  PKG_MODULES := sdl2 SDL2_image SDL2_ttf SDL2_mixer

  ifneq ($(wildcard $(ROOT)/config.mk),)
    include $(ROOT)/config.mk
  else
    CPPFLAGS += $(shell $(PKG_CONFIG) --cflags $(PKG_MODULES) 2>/dev/null)
  endif

  COMMON_LDLIBS := $(shell $(PKG_CONFIG) --libs $(PKG_MODULES) 2>/dev/null) -lGL

  MKDIRP = mkdir -p $(1)
  RMDIRP = rm -rf $(1)

  # $(1) is this project's configuration directory.
  define stage_runtime
	@$(call MKDIRP,$(1)/bin)
  endef
endif

# -----------------------------------------------------------------------------
# Outputs
# -----------------------------------------------------------------------------
DEBUG_BUILDDIR   := $(BUILD)/Debug
RELEASE_BUILDDIR := $(BUILD)/Release
DEBUG_OBJDIR     := $(DEBUG_BUILDDIR)/obj
RELEASE_OBJDIR   := $(RELEASE_BUILDDIR)/obj
DEBUG_BINDIR     := $(DEBUG_BUILDDIR)/bin
RELEASE_BINDIR   := $(RELEASE_BUILDDIR)/bin

DEBUG_OBJ := $(addprefix $(DEBUG_OBJDIR)/,$(SRC:.cpp=.o))
RELEASE_OBJ := $(addprefix $(RELEASE_OBJDIR)/,$(SRC:.cpp=.o))
DEBUG_TARGET := $(DEBUG_BINDIR)/$(APP)$(EXE)
RELEASE_TARGET := $(RELEASE_BINDIR)/$(APP)$(EXE)

DEBUG_INCDIR := $(ROOT)/build/Debug/include
RELEASE_INCDIR := $(ROOT)/build/Release/include
DEBUG_LIBDIR := $(ROOT)/build/Debug/lib
RELEASE_LIBDIR := $(ROOT)/build/Release/lib

CPPFLAGS_DEBUG := $(CPPFLAGS) -I$(DEBUG_INCDIR) -I$(DEBUG_INCDIR)/SDL2
CPPFLAGS_RELEASE := $(CPPFLAGS) -I$(RELEASE_INCDIR) -I$(RELEASE_INCDIR)/SDL2

DEBUG_LIB := $(DEBUG_LIBDIR)/lib$(APP).a
RELEASE_LIB := $(RELEASE_LIBDIR)/lib$(APP).a

LDLIBS_DEBUG := -L$(DEBUG_LIBDIR) -lmicroYoukai $(COMMON_LDLIBS)
LDLIBS_RELEASE := -L$(RELEASE_LIBDIR) -lmicroYoukai $(COMMON_LDLIBS)

# -----------------------------------------------------------------------------
# Public targets
# -----------------------------------------------------------------------------
all: debug release

debug: $(DEBUG_TARGET) stage-debug
release: $(RELEASE_TARGET) stage-release

Debug: debug
Release: release

$(DEBUG_TARGET): $(DEBUG_OBJ) $(DEBUG_LIB) | $(DEBUG_BINDIR)
	$(LD) -o $@ $(DEBUG_OBJ) $(LDFLAGS) $(LDLIBS_DEBUG)

$(RELEASE_TARGET): $(RELEASE_OBJ) $(RELEASE_LIB) | $(RELEASE_BINDIR)
	$(LD) -o $@ $(RELEASE_OBJ) $(LDFLAGS) $(GUI_LDFLAGS) -s $(LDLIBS_RELEASE)

$(DEBUG_OBJDIR)/%.o: %.cpp | $(DEBUG_OBJDIR) $(BUILDTMP)
	$(CXX) $(CPPFLAGS_DEBUG) $(CXXFLAGS_DEBUG) -c $< -o $@

$(RELEASE_OBJDIR)/%.o: %.cpp | $(RELEASE_OBJDIR) $(BUILDTMP)
	$(CXX) $(CPPFLAGS_RELEASE) $(CXXFLAGS_RELEASE) -c $< -o $@

# The engine package is built by the project root, not by this Makefile.
$(DEBUG_LIB):
	@echo [demo] error: $(DEBUG_LIB) is missing
	@echo [demo]        build the engine first:  make -C $(ROOT) debug
	@exit 1

$(RELEASE_LIB):
	@echo [demo] error: $(RELEASE_LIB) is missing
	@echo [demo]        build the engine first:  make -C $(ROOT) release
	@exit 1

$(DEBUG_OBJDIR) $(RELEASE_OBJDIR) $(DEBUG_BINDIR) $(RELEASE_BINDIR) $(BUILDTMP):
	@$(call MKDIRP,$@)

# Publish the dependency runtime files next to the executable. Phony, so the
# package stays complete even when the executable is up to date.
stage-debug:
	$(call stage_runtime,$(DEBUG_BUILDDIR),Debug)

stage-release:
	$(call stage_runtime,$(RELEASE_BUILDDIR),Release)

run: debug
	$(DEBUG_TARGET)

clean:
	@$(call RMDIRP,$(BUILD))

help:
	@echo microYoukai demo targets
	@echo   all       build Debug and Release demos
	@echo   debug     $(DEBUG_TARGET)
	@echo   release   $(RELEASE_TARGET)
	@echo   run       build and run the Debug demo
	@echo   clean     remove $(BUILD)/
	@echo   platform: $(PLATFORM)
	@echo   engine package: $(ROOT)/build/Debug and .../Release

.PHONY: all debug release Debug Release stage-debug stage-release run clean help
.DELETE_ON_ERROR:
-include $(DEBUG_OBJ:.o=.d) $(RELEASE_OBJ:.o=.d)
