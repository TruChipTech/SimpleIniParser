CC ?= cc
AR ?= ar
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -I.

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
	$(CC) $(CFLAGS) -c $(SRC) -o $@

$(PICOBJ): $(SRC) $(HDR)
	$(CC) $(CFLAGS) $(PICFLAGS) -c $(SRC) -o $@

$(STATIC_LIB): $(OBJ)
	$(AR) rcs $@ $(OBJ)

$(SHARED_LIB): $(PICOBJ)
	$(CC) -shared -o $@ $(PICOBJ)

libs: $(STATIC_LIB) $(SHARED_LIB)

# --- Test / demo binaries (opt-in) -------------------------------------------
# Linked against the static library to exercise the published interface.
# These are NOT built by `make all`; use the targets below explicitly.
tests/test_ini: tests/test_ini.c $(STATIC_LIB)
	$(CC) $(CFLAGS) -o $@ tests/test_ini.c $(STATIC_LIB)

tests/ini_demo: tests/ini_demo.c $(STATIC_LIB)
	$(CC) $(CFLAGS) -o $@ tests/ini_demo.c $(STATIC_LIB)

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
