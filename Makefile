ifeq ($(OS),Windows_NT)
$(error This script only for POSIX systems. for NT, please run 'make -f Makefile.win all')
else
endif

CC = gcc
LD = gcc
RM = rm -rf
MKDIR = mkdir -p

SRCDIR = src
OBJDIR = obj
BINDIR = bin
TARGET = $(BINDIR)/microYoukai

SRCS = $(wildcard $(SRCDIR)/*.c)
OBJS = $(patsubst $(SRCDIR)/%.c, $(OBJDIR)/%.o, $(SRCS))

# 包含 configure 生成的配置
-include config.mk

# 若没有 config.mk，则回退到直接使用 pkg-config
ifeq ($(wildcard config.mk),)
    $(warning config.mk not found, using pkg-config directly)
    CFLAGS += $(shell pkg-config --cflags sdl2 SDL2_image SDL2_mixer SDL2_ttf 2>/dev/null)
    LDFLAGS += $(shell pkg-config --libs sdl2 SDL2_image SDL2_mixer SDL2_ttf 2>/dev/null)
endif

# 通用标志（可根据需要调整）
CFLAGS += -Wall -g -Iinclude
LDFLAGS +=

all: $(TARGET)

$(TARGET): $(OBJS) | $(BINDIR)
	$(LD) -o $@ $^ $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.c | $(OBJDIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJDIR):
	$(MKDIR) $(OBJDIR)

$(BINDIR):
	$(MKDIR) $(BINDIR)

clean:
	$(RM) $(OBJDIR) $(BINDIR)

rebuild: clean all

.PHONY: all clean rebuild
