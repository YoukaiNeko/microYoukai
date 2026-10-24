# =============================================================================
# microYoukai - unified build system (POSIX and Windows/MinGW)
#
# Targets
#   make                 build Debug and Release
#   make debug           console build   -> bin/Debug/microYoukai[.exe]
#   make release         optimised build -> bin/Release/microYoukai[.exe]
#   make clean           remove obj/ and bin/
#   make rebuild         clean, then all
#   make install         POSIX only: install the release binary under
#                        $(DESTDIR)$(PREFIX)/bin
#   make uninstall       POSIX only: remove that binary
#   make help            print this list
#
# On Windows every build also stages the runtime DLLs next to the binary
# (bin/Debug, bin/Release), so the executable runs in place.
#
# Platform selection
#   Windows is detected via $(OS)=$(Windows_NT). The host can be overridden
#   explicitly:  make PLATFORM=posix   /   make PLATFORM=windows
#
# Layout
#   src/        C sources            include/    public headers
#   obj/<cfg>/  object files         bin/<cfg>/  linked binaries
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

APP    := microYoukai
SRCDIR := src
INCDIR := include
OBJDIR := obj
BINDIR := bin

SRCS := $(wildcard $(SRCDIR)/*.c)

# -----------------------------------------------------------------------------
# Toolchain defaults (the platform block below may override the whole line)
# -----------------------------------------------------------------------------
CC ?= cc
CXX ?= c++
# make predefines LD=ld, so an unconditional assignment is required here;
# the link driver has to be the C compiler, not the bare linker.
LD := $(CC)

# -----------------------------------------------------------------------------
# Common flags
# -----------------------------------------------------------------------------
CPPFLAGS += -I$(INCDIR) -MMD -MP
CFLAGS   += -std=gnu11 -Wall -Wextra

# Per-configuration flags; platform blocks below append to these. Deliberately
# recursive (=, not :=) so flags added by the platform blocks - the XP defines
# and anything configure() writes - are picked up when the rules run.
CFLAGS_DEBUG    = $(CFLAGS) -O0 -g
CFLAGS_RELEASE  = $(CFLAGS) -O2
LDFLAGS_RELEASE = -s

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

  # cc1.exe / as.exe load their runtime DLLs from the toolchain's own bin/.
  export PATH := $(MINGW);$(PATH)

  CPPFLAGS += -I$(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/include \
              -I$(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/include/SDL2 \
              -I$(SDKDIR)/SDL2_image-2.0.5/i686-w64-mingw32/include \
              -I$(SDKDIR)/SDL2_ttf-2.0.18/i686-w64-mingw32/include \
              -I$(SDKDIR)/SDL2_mixer-2.0.4/i686-w64-mingw32/include \
              -I$(SDKDIR)/gettext1.0-iconv1.19-shared-32-dev-gcc/include

  CFLAGS += -D_WIN32_WINNT=0x0501 -DWINVER=0x0501

  LDFLAGS += -Wl,--major-subsystem-version,5 -Wl,--minor-subsystem-version,1 \
             -static-libgcc -static-libstdc++ \
             -L$(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/lib \
             -L$(SDKDIR)/SDL2_image-2.0.5/i686-w64-mingw32/lib \
             -L$(SDKDIR)/SDL2_ttf-2.0.18/i686-w64-mingw32/lib \
             -L$(SDKDIR)/SDL2_mixer-2.0.4/i686-w64-mingw32/lib \
             -L$(SDKDIR)/gettext1.0-iconv1.19-shared-32-dev-gcc/lib

  LDLIBS += -lmingw32 -lSDL2main -lSDL2 -lSDL2_image -lSDL2_ttf -lSDL2_mixer \
            -lopengl32 -lintl -liconv -luser32 -lgdi32 -lwinmm -ldxguid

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

  # Release is a GUI binary; Debug keeps the console for printf output.
  LDFLAGS_RELEASE += -mwindows

  MKDIRP = cmd /c if not exist "$(subst /,\,$(1))" md "$(subst /,\,$(1))"
  RMDIRP = cmd /c if exist "$(subst /,\,$(1))" rd /s /q "$(subst /,\,$(1))"

  INSTALL_HINT := not available on Windows (POSIX only)

  # ---------------------------------------------------------------------------
  # Runtime staging
  #
  # Windows has no library search path for a plain build tree, so the DLLs the
  # binary imports are copied next to it after every link. xcopy /d makes the
  # step incremental: unchanged DLLs are not rewritten.
  # The gcc/C++ runtimes are linked statically and are therefore not copied.
  # ---------------------------------------------------------------------------
  SDL2_BINDIR       := $(SDKDIR)/SDL2-devel-2.0.22-mingw/SDL2-2.0.22/i686-w64-mingw32/bin
  SDL2_IMAGE_BINDIR := $(SDKDIR)/SDL2_image-2.0.5/i686-w64-mingw32/bin
  SDL2_TTF_BINDIR   := $(SDKDIR)/SDL2_ttf-2.0.18/i686-w64-mingw32/bin
  SDL2_MIXER_BINDIR := $(SDKDIR)/SDL2_mixer-2.0.4/i686-w64-mingw32/bin
  GETTEXT_BINDIR    := $(SDKDIR)/gettext1.0-iconv1.19-shared-32-dev-gcc/bin

  COPY_DLLS = cmd /c xcopy /y /d /q "$(subst /,\,$(1))\*.dll" "$(subst /,\,$(2))\" >nul
  COPY_FILE = cmd /c copy /y "$(subst /,\,$(1))" "$(subst /,\,$(2))\" >nul

  # $(1) is the destination directory (bin/Debug or bin/Release).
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
#
# Follows the usual ./configure && make flow:
#   - configure writes config.mk with the flags discovered on this machine;
#   - when config.mk is absent, pkg-config is queried directly instead.
# Libraries are kept in LDLIBS so they appear after the objects on the link
# line; config.mk is post-processed for the same reason.
# -----------------------------------------------------------------------------
ifeq ($(PLATFORM),posix)
  EXE :=
  PKG_CONFIG  ?= pkg-config
  PKG_MODULES := sdl2 SDL2_image SDL2_ttf SDL2_mixer

  ifneq ($(wildcard config.mk),)
    include config.mk
    # configure() records libraries in LDFLAGS; move them behind the objects
    # (an immediate assignment, because LDFLAGS is cleared on the next line).
    LDLIBS := $(LDLIBS) $(LDFLAGS)
    LDFLAGS :=
  else
    CPPFLAGS += $(shell $(PKG_CONFIG) --cflags $(PKG_MODULES) 2>/dev/null)
    LDLIBS   += $(shell $(PKG_CONFIG) --libs   $(PKG_MODULES) 2>/dev/null)
  endif

  LDLIBS += -lGL

  MKDIRP = mkdir -p $(1)
  RMDIRP = rm -rf $(1)

  PREFIX  ?= /usr/local
  DESTDIR ?=
  INSTALL_HINT := install into $(DESTDIR)$(PREFIX)/bin
endif

# -----------------------------------------------------------------------------
# Build output
# -----------------------------------------------------------------------------
DEBUG_OBJDIR   := $(OBJDIR)/Debug
RELEASE_OBJDIR := $(OBJDIR)/Release
DEBUG_BINDIR   := $(BINDIR)/Debug
RELEASE_BINDIR := $(BINDIR)/Release

OBJS_DEBUG   := $(patsubst $(SRCDIR)/%.c,$(DEBUG_OBJDIR)/%.o,$(SRCS))
OBJS_RELEASE := $(patsubst $(SRCDIR)/%.c,$(RELEASE_OBJDIR)/%.o,$(SRCS))

TARGET_DEBUG   := $(DEBUG_BINDIR)/$(APP)$(EXE)
TARGET_RELEASE := $(RELEASE_BINDIR)/$(APP)$(EXE)

# -----------------------------------------------------------------------------
# Build rules
# -----------------------------------------------------------------------------
all: debug release

debug: $(TARGET_DEBUG)
release: $(TARGET_RELEASE)

# Code::Blocks drives this Makefile through these capitalised targets.
Debug: debug
Release: release

$(TARGET_DEBUG): $(OBJS_DEBUG) | $(DEBUG_BINDIR)
	$(LD) -o $@ $^ $(LDFLAGS) $(LDLIBS)

$(TARGET_RELEASE): $(OBJS_RELEASE) | $(RELEASE_BINDIR)
	$(LD) -o $@ $^ $(LDFLAGS) $(LDFLAGS_RELEASE) $(LDLIBS)

$(DEBUG_OBJDIR)/%.o: $(SRCDIR)/%.c | $(DEBUG_OBJDIR) $(BUILDTMP)
	$(CC) $(CPPFLAGS) $(CFLAGS_DEBUG) -c $< -o $@

$(RELEASE_OBJDIR)/%.o: $(SRCDIR)/%.c | $(RELEASE_OBJDIR) $(BUILDTMP)
	$(CC) $(CPPFLAGS) $(CFLAGS_RELEASE) -c $< -o $@

$(DEBUG_OBJDIR) $(RELEASE_OBJDIR) $(DEBUG_BINDIR) $(RELEASE_BINDIR) $(BUILDTMP):
	@$(call MKDIRP,$@)

ifeq ($(PLATFORM),windows)
# Post-link staging, so `make debug` / `make release` leave a binary that runs
# in place (bin/<cfg>/microYoukai.exe) without touching PATH.
debug: stage_debug
release: stage_release

stage_debug: $(TARGET_DEBUG)
	$(call stage_runtime_dlls,$(DEBUG_BINDIR))

stage_release: $(TARGET_RELEASE)
	$(call stage_runtime_dlls,$(RELEASE_BINDIR))
endif

clean:
	@$(call RMDIRP,$(OBJDIR))
	@$(call RMDIRP,$(BINDIR))

# Recursive invocation, so `make -j rebuild` still cleans before it builds.
rebuild:
	@$(MAKE) clean
	@$(MAKE) all

# -----------------------------------------------------------------------------
# Install (POSIX only; Windows builds are meant to be run from bin/)
# -----------------------------------------------------------------------------
ifeq ($(PLATFORM),posix)
install: $(TARGET_RELEASE)
	@$(call MKDIRP,$(DESTDIR)$(PREFIX)/bin)
	install -m 755 $(TARGET_RELEASE) $(DESTDIR)$(PREFIX)/bin/$(APP)

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(APP)
else
# Windows: there is no install prefix; the binary runs from bin/ together with
# the runtime DLLs. Fail loudly instead of pretending the target succeeded.
install uninstall:
	@echo install/uninstall are POSIX targets; run bin/Release/$(APP)$(EXE) in place
	@exit 1
endif

help:
	@echo microYoukai build targets
	@echo   all       build Debug and Release (default)
	@echo   debug     build obj/Debug and bin/Debug/$(APP)$(EXE)
	@echo   release   build obj/Release and bin/Release/$(APP)$(EXE)
	@echo   clean     remove obj/ and bin/
	@echo   rebuild   clean followed by all
	@echo   install   $(INSTALL_HINT)
	@echo   help      this message
	@echo   platform: $(PLATFORM)

.PHONY: all debug release Debug Release clean rebuild help install uninstall \
        stage_debug stage_release

# Do not leave a half-written object or binary behind after a failed recipe.
.DELETE_ON_ERROR:

# Header dependencies generated by -MMD.
-include $(OBJS_DEBUG:.o=.d) $(OBJS_RELEASE:.o=.d)
