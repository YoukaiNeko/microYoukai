# =============================================================================
# microYoukai demo subproject (C++)
#
# Links against the engine static library:
#   ../../lib/<cfg>/libmicroYoukai.a
# =============================================================================

.DEFAULT_GOAL := all

ROOT := $(patsubst %/,%,$(abspath ../..))
APP  := microYoukai

ifeq ($(OS),Windows_NT)
  HOST_PLATFORM := windows
else
  HOST_PLATFORM := posix
endif
PLATFORM ?= $(HOST_PLATFORM)

ifeq ($(filter $(PLATFORM),windows posix),)
  $(error unsupported PLATFORM '$(PLATFORM)': use PLATFORM=windows or PLATFORM=posix)
endif

SRC    := main.cpp demo_app.cpp demo_autotest.cpp demo_selftest.cpp demo_util.cpp
OBJDIR := obj
INCDIR := $(ROOT)/include
LIBDIR := $(ROOT)/lib
BINDIR := $(CURDIR)/bin

CC ?= cc
CXX ?= c++
LD := $(CXX)

CPPFLAGS += -I$(INCDIR) -MMD -MP
CXXFLAGS += -std=gnu++14 -Wall -Wextra -fno-exceptions -fno-rtti

# Release demo is a GUI subsystem executable on Windows (no console window).
GUI_LDFLAGS :=

# Recursive, so the platform blocks below can append -D_WIN32_WINNT / -DWINVER.
CXXFLAGS_DEBUG   = $(CXXFLAGS) -O0 -g
CXXFLAGS_RELEASE = $(CXXFLAGS) -O2

# -----------------------------------------------------------------------------
# Windows / MinGW
# -----------------------------------------------------------------------------
ifeq ($(PLATFORM),windows)
  EXE    := .exe
  SDKDIR ?= $(ROOT)/win32sdk
  MINGW  := $(SDKDIR)/MinGW/bin

  CC  := $(MINGW)/gcc.exe
  CXX := $(MINGW)/g++.exe
  LD  := $(MINGW)/g++.exe

  export PATH := $(MINGW);$(PATH)

  CPPFLAGS += -I$(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/include \
              -I$(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/include/SDL2 \
              -I$(SDKDIR)/SDL2_image-2.0.5/i686-w64-mingw32/include \
              -I$(SDKDIR)/SDL2_ttf-2.0.18/i686-w64-mingw32/include \
              -I$(SDKDIR)/SDL2_mixer-2.0.4/i686-w64-mingw32/include \
              -I$(SDKDIR)/gettext1.0-iconv1.19-shared-32-dev-gcc/include

  CXXFLAGS += -D_WIN32_WINNT=0x0501 -DWINVER=0x0501

  LDFLAGS += -Wl,--major-subsystem-version,5 -Wl,--minor-subsystem-version,1 \
             -static-libgcc -static-libstdc++ \
             -L$(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/lib \
             -L$(SDKDIR)/SDL2_image-2.0.5/i686-w64-mingw32/lib \
             -L$(SDKDIR)/SDL2_ttf-2.0.18/i686-w64-mingw32/lib \
             -L$(SDKDIR)/SDL2_mixer-2.0.4/i686-w64-mingw32/lib \
             -L$(SDKDIR)/gettext1.0-iconv1.19-shared-32-dev-gcc/lib

  GUI_LDFLAGS := -mwindows

  COMMON_LDLIBS := -lmingw32 -lSDL2main -lSDL2 -lSDL2_image -lSDL2_ttf \
                   -lSDL2_mixer -lintl -liconv -lopengl32 -luser32 -lgdi32 \
                   -lwinmm -ldxguid

  SDL2_BINDIR       := $(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/bin
  SDL2_IMAGE_BINDIR := $(SDKDIR)/SDL2_image-2.0.5/i686-w64-mingw32/bin
  SDL2_TTF_BINDIR   := $(SDKDIR)/SDL2_ttf-2.0.18/i686-w64-mingw32/bin
  SDL2_MIXER_BINDIR := $(SDKDIR)/SDL2_mixer-2.0.4/i686-w64-mingw32/bin
  GETTEXT_BINDIR    := $(SDKDIR)/gettext1.0-iconv1.19-shared-32-dev-gcc/bin

  BUILDTMP := $(OBJDIR)/tmp
  export TMP  := $(subst /,\,$(abspath $(BUILDTMP)))
  export TEMP := $(TMP)

  MKDIRP = cmd /c if not exist "$(subst /,\,$(1))" md "$(subst /,\,$(1))"
  RMDIRP = cmd /c if exist "$(subst /,\,$(1))" rd /s /q "$(subst /,\,$(1))"
  COPY_DLLS = cmd /c xcopy /y /d /q "$(subst /,\,$(1))\*.dll" "$(subst /,\,$(2))\" >nul
  COPY_FILE = cmd /c copy /y "$(subst /,\,$(1))" "$(subst /,\,$(2))\" >nul

  define stage_runtime_dlls
	@$(call COPY_DLLS,$(SDL2_BINDIR),$(1))
	@$(call COPY_DLLS,$(SDL2_IMAGE_BINDIR),$(1))
	@$(call COPY_DLLS,$(SDL2_TTF_BINDIR),$(1))
	@$(call COPY_DLLS,$(SDL2_MIXER_BINDIR),$(1))
	@$(call COPY_FILE,$(GETTEXT_BINDIR)/libintl-8.dll,$(1))
	@$(call COPY_FILE,$(GETTEXT_BINDIR)/libiconv-2.dll,$(1))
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
endif

# -----------------------------------------------------------------------------
# Outputs
# -----------------------------------------------------------------------------
DEBUG_OBJDIR   := $(OBJDIR)/Debug
RELEASE_OBJDIR := $(OBJDIR)/Release
DEBUG_BINDIR   := $(BINDIR)/Debug
RELEASE_BINDIR := $(BINDIR)/Release

DEBUG_OBJ := $(addprefix $(DEBUG_OBJDIR)/,$(SRC:.cpp=.o))
RELEASE_OBJ := $(addprefix $(RELEASE_OBJDIR)/,$(SRC:.cpp=.o))
DEBUG_TARGET := $(DEBUG_BINDIR)/$(APP)$(EXE)
RELEASE_TARGET := $(RELEASE_BINDIR)/$(APP)$(EXE)

DEBUG_LIB := $(LIBDIR)/Debug/lib$(APP).a
RELEASE_LIB := $(LIBDIR)/Release/lib$(APP).a

LDLIBS_DEBUG := -L$(LIBDIR)/Debug -lmicroYoukai $(COMMON_LDLIBS)
LDLIBS_RELEASE := -L$(LIBDIR)/Release -lmicroYoukai $(COMMON_LDLIBS)

# -----------------------------------------------------------------------------
# Public targets
# -----------------------------------------------------------------------------
all: debug release

debug:
ifneq ($(LIB_READY),1)
	$(MAKE) -C $(ROOT) debug
endif
	$(MAKE) -f Makefile _debug

release:
ifneq ($(LIB_READY),1)
	$(MAKE) -C $(ROOT) release
endif
	$(MAKE) -f Makefile _release

_debug: $(DEBUG_TARGET)
	$(call stage_runtime_dlls,$(DEBUG_BINDIR))

_release: $(RELEASE_TARGET)
	$(call stage_runtime_dlls,$(RELEASE_BINDIR))

$(DEBUG_TARGET): $(DEBUG_OBJ) $(DEBUG_LIB) | $(DEBUG_BINDIR)
	$(LD) -o $@ $(DEBUG_OBJ) $(LDFLAGS) $(LDLIBS_DEBUG)

$(RELEASE_TARGET): $(RELEASE_OBJ) $(RELEASE_LIB) | $(RELEASE_BINDIR)
	$(LD) -o $@ $(RELEASE_OBJ) $(LDFLAGS) $(GUI_LDFLAGS) -s $(LDLIBS_RELEASE)

$(DEBUG_OBJDIR)/%.o: %.cpp | $(DEBUG_OBJDIR) $(BUILDTMP)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS_DEBUG) -c $< -o $@

$(RELEASE_OBJDIR)/%.o: %.cpp | $(RELEASE_OBJDIR) $(BUILDTMP)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS_RELEASE) -c $< -o $@

$(DEBUG_LIB):
	$(MAKE) -C $(ROOT) debug

$(RELEASE_LIB):
	$(MAKE) -C $(ROOT) release

$(DEBUG_OBJDIR) $(RELEASE_OBJDIR) $(DEBUG_BINDIR) $(RELEASE_BINDIR) $(BUILDTMP):
	@$(call MKDIRP,$@)

run: debug
	$(DEBUG_TARGET)

clean:
	@$(call RMDIRP,$(OBJDIR))
	@$(call RMDIRP,$(DEBUG_BINDIR))
	@$(call RMDIRP,$(RELEASE_BINDIR))

help:
	@echo microYoukai demo targets
	@echo   all       build Debug and Release demos
	@echo   debug     $(DEBUG_TARGET)
	@echo   release   $(RELEASE_TARGET)
	@echo   run       build and run the Debug demo
	@echo   clean     remove demo objects and binaries
	@echo   platform: $(PLATFORM)

.PHONY: all debug release _debug _release run clean help
.DELETE_ON_ERROR:
-include $(DEBUG_OBJ:.o=.d) $(RELEASE_OBJ:.o=.d)
