# clock-c — GTK4 + SQLite3
# Cross-platform Makefile (Linux / macOS / Windows-MSYS2)

# ---- Host detection -----------------------------------------------------
UNAME_S := $(shell uname -s 2>/dev/null)

ifeq ($(OS),Windows_NT)
    HOST := windows
else ifeq ($(UNAME_S),Darwin)
    HOST := macos
else
    HOST := linux
endif

# Override with: make PLATFORM=macos / linux / windows
PLATFORM ?= $(HOST)

# ---- Toolchain ----------------------------------------------------------
CC      ?= gcc
PKGS    := gtk4
PKGCONF ?= pkg-config

# sqlite3 ships a .pc file on most distros but not all (and not always on
# macOS / MSYS2). Use pkg-config if available, otherwise fall back to -lsqlite3.
SQLITE_PKG := $(shell $(PKGCONF) --exists sqlite3 && echo yes)
ifeq ($(SQLITE_PKG),yes)
    PKGS += sqlite3
    SQLITE_LIBS :=
else
    SQLITE_LIBS := -lsqlite3
endif

# Linux: libevdev for system-wide keystroke capture.
ifeq ($(PLATFORM),linux)
    PKGS += libevdev
endif

# ---- Project layout -----------------------------------------------------
SRC_DIR     := src
INC_DIR     := include
BUILD_DIR   := build
BIN_DIR     := $(BUILD_DIR)/$(PLATFORM)
OBJ_DIR     := $(BIN_DIR)/obj

TARGET_NAME := clock-c
ifeq ($(PLATFORM),windows)
    TARGET := $(BIN_DIR)/$(TARGET_NAME).exe
else
    TARGET := $(BIN_DIR)/$(TARGET_NAME)
endif

# Recursively collect every .c under src/. Filter out files whose name ends
# in _<other-platform>.c so platform-specific sources only build on their
# target. Convention: keystroke_listener_linux.c, foo_macos.c, bar_windows.c.
ALL_SRCS         := $(shell find $(SRC_DIR) -name '*.c')
PLATFORM_SUFFIXES := linux macos windows
OTHER_PLATFORMS  := $(filter-out $(PLATFORM),$(PLATFORM_SUFFIXES))
EXCLUDED_SRCS    := $(foreach p,$(OTHER_PLATFORMS),$(filter %_$(p).c,$(ALL_SRCS)))
SRCS := $(filter-out $(EXCLUDED_SRCS),$(ALL_SRCS))
OBJS := $(SRCS:$(SRC_DIR)/%.c=$(OBJ_DIR)/%.o)
DEPS := $(OBJS:.o=.d)

# ---- Flags --------------------------------------------------------------
WARN     := -Wall -Wextra
INCLUDES := -I$(INC_DIR) -I$(SRC_DIR)
# Fail loudly if any required pkg is missing, instead of silently producing
# an empty -I/-l list (which masks the real error with a confusing one).
$(foreach p,$(PKGS),$(if $(shell $(PKGCONF) --exists $(p) && echo y),,$(error pkg-config can't find '$(p)' — install its -dev/-devel package)))

PKG_CFLAGS := $(shell $(PKGCONF) --cflags $(PKGS))
PKG_LIBS   := $(shell $(PKGCONF) --libs   $(PKGS))

CFLAGS  ?= -O2
CFLAGS  += -std=c11 $(WARN) $(INCLUDES) $(PKG_CFLAGS) -MMD -MP
LDFLAGS += $(PKG_LIBS) $(SQLITE_LIBS)

# Platform-specific tweaks
ifeq ($(PLATFORM),macos)
    CFLAGS  += -DCLOCK_C_MACOS
endif
ifeq ($(PLATFORM),linux)
    CFLAGS  += -DCLOCK_C_LINUX
endif
ifeq ($(PLATFORM),windows)
    CFLAGS  += -DCLOCK_C_WINDOWS
    LDFLAGS += -mwindows
endif

# ---- Targets ------------------------------------------------------------
.PHONY: all run debug release clean rebuild print-config

all: $(TARGET)

$(TARGET): $(OBJS) | $(BIN_DIR)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BIN_DIR):
	@mkdir -p $(BIN_DIR)

run: $(TARGET)
	$(TARGET)

debug: CFLAGS := -g -O0 -std=c11 $(WARN) $(INCLUDES) $(PKG_CFLAGS) -MMD -MP -DDEBUG
debug: clean $(TARGET)

release: CFLAGS := -O3 -DNDEBUG -std=c11 $(WARN) $(INCLUDES) $(PKG_CFLAGS) -MMD -MP
release: clean $(TARGET)

clean:
	rm -rf $(BIN_DIR)

rebuild: clean all

print-config:
	@echo "PLATFORM = $(PLATFORM)"
	@echo "CC       = $(CC)"
	@echo "TARGET   = $(TARGET)"
	@echo "SRCS     = $(SRCS)"

-include $(DEPS)
