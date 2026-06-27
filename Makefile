# --- Toolchain / cross-compilation -------------------------------------------
# Cross-compile by setting CROSS_COMPILE to your toolchain prefix, e.g.:
#   make CROSS_COMPILE=arm-none-eabi-
#   make CROSS_COMPILE=arm-linux-gnueabihf-
# It is prepended to the default tool names. You can still override CC/AR
# directly (e.g. CC=clang) to bypass the prefix entirely.
CROSS_COMPILE ?=

# Unconditional '=' so CROSS_COMPILE is honoured even when CC/AR are exported
# in the environment. A command-line override (make CC=clang) still wins.
CC = $(CROSS_COMPILE)gcc
AR = $(CROSS_COMPILE)ar

# User-tunable base flags.
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -I.

# --- Build type --------------------------------------------------------------
# DEBUG=1 produces an unoptimized build with debug info and assertions and
# without symbol stripping (ideal under gdb/valgrind):
#   make DEBUG=1
#   make DEBUG=1 test
DEBUG ?= 0

# --- Optimization (performance & size) ---------------------------------------
# OPT controls the optimization level:
#   -Os  smallest code (default, best for embedded flash)
#   -O2  faster code
#   -O3  aggressive performance
# Build with LTO=1 to enable link-time optimization (further size/speed gains).
LTO ?= 0

ifeq ($(DEBUG),1)
OPT ?= -O0 -g3
DEBUGFLAGS := -DDEBUG
STRIP :=
else
OPT ?= -Os
DEBUGFLAGS :=
STRIP := -s
endif

ifeq ($(LTO),1)
LTOFLAGS := -flto
# gcc-ar understands LTO objects in the static archive.
AR = $(CROSS_COMPILE)gcc-ar
endif

# -ffunction-sections/-fdata-sections + --gc-sections let the linker drop any
# unused functions/data, so callers only pay for what they actually use.
# These are always applied, even if CFLAGS is overridden on the command line.
OPTFLAGS := $(OPT) $(LTOFLAGS) $(DEBUGFLAGS) -ffunction-sections -fdata-sections
ALL_CFLAGS = $(CFLAGS) $(OPTFLAGS)

# Garbage-collect unused sections; strip symbols unless this is a debug build.
GCSECTIONS := -Wl,--gc-sections
LDFLAGS ?= $(GCSECTIONS) $(STRIP)

# Position-independent code is required for the shared library.
PICFLAGS ?= -fPIC

SRC := src/simple_ini_parser.c
HDR := src/simple_ini_parser.h
OBJ := src/simple_ini_parser.o
PICOBJ := src/simple_ini_parser.pic.o

STATIC_LIB := libsimpleini.a
SHARED_LIB := libsimpleini.so

# Install locations (override on the command line, e.g. PREFIX=/usr/local).
PREFIX ?= /usr/local
LIBDIR ?= $(PREFIX)/lib
INCDIR ?= $(PREFIX)/include

# Default build produces only the libraries. The test and demo binaries are
# opt-in via their own targets (make test / make demo / make apps).
all: $(STATIC_LIB) $(SHARED_LIB)

# --- Libraries ---------------------------------------------------------------
$(OBJ): $(SRC) $(HDR)
	$(CC) $(ALL_CFLAGS) -c $(SRC) -o $@

$(PICOBJ): $(SRC) $(HDR)
	$(CC) $(ALL_CFLAGS) $(PICFLAGS) -c $(SRC) -o $@

$(STATIC_LIB): $(OBJ)
	$(AR) rcs $@ $(OBJ)

$(SHARED_LIB): $(PICOBJ)
	$(CC) $(ALL_CFLAGS) -shared $(LDFLAGS) -o $@ $(PICOBJ)

libs: $(STATIC_LIB) $(SHARED_LIB)

# --- Test / demo binaries (opt-in) -------------------------------------------
# Linked against the static library to exercise the published interface.
# These are NOT built by `make all`; use the targets below explicitly.
tests/test_ini: tests/test_ini.c $(STATIC_LIB)
	$(CC) $(ALL_CFLAGS) $(LDFLAGS) -o $@ tests/test_ini.c $(STATIC_LIB)

tests/ini_demo: tests/ini_demo.c $(STATIC_LIB)
	$(CC) $(ALL_CFLAGS) $(LDFLAGS) -o $@ tests/ini_demo.c $(STATIC_LIB)

# Build the unit-test binary only.
check-build: tests/test_ini

# Build the demo binary only.
demo: tests/ini_demo

# Build both opt-in applications without running them.
apps: tests/test_ini tests/ini_demo

# Build and run the test suite (plus the demo on the sample file).
test: tests/test_ini tests/ini_demo
	./tests/test_ini
	./tests/ini_demo tests/fixtures/sample.ini

# --- Install / uninstall -----------------------------------------------------
install: $(STATIC_LIB) $(SHARED_LIB)
	install -d $(DESTDIR)$(LIBDIR) $(DESTDIR)$(INCDIR)
	install -m 644 $(STATIC_LIB) $(DESTDIR)$(LIBDIR)/
	install -m 755 $(SHARED_LIB) $(DESTDIR)$(LIBDIR)/
	install -m 644 $(HDR) $(DESTDIR)$(INCDIR)/

uninstall:
	rm -f $(DESTDIR)$(LIBDIR)/$(STATIC_LIB) $(DESTDIR)$(LIBDIR)/$(SHARED_LIB)
	rm -f $(DESTDIR)$(INCDIR)/$(notdir $(HDR))

clean:
	rm -f tests/test_ini tests/ini_demo $(OBJ) $(PICOBJ) $(STATIC_LIB) $(SHARED_LIB)

.PHONY: all libs apps demo check-build test install uninstall clean
