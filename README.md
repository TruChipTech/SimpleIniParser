# SimpleIniParser

A tiny **in-memory INI store** for embedded systems. You feed it INI text, it
parses everything into a fixed-capacity document, and then you:

- **read values back** converted to the type you want — string, int, double, bool;
- **modify** existing fields;
- **add** new entries (and remove them).

No dynamic memory: the document is a plain struct you own. No `<stdlib.h>`,
`<stdio.h>` or `<ctype.h>` are used by the library — only `<stddef.h>` for
`size_t`. All limits are fixed at compile time, so the RAM footprint is known
up front.

---

## At a glance

```c
#include "simple_ini_parser.h"

static const char text[] =
    "[network]\n"
    "host = example.com\n"
    "port = 8080\n"
    "enabled = yes\n";

ini_doc doc;
ini_init(&doc);
ini_load(&doc, text, sizeof text - 1);

const char *host = ini_get_string(&doc, "network", "host", "localhost");
long        port = ini_get_int   (&doc, "network", "port", 80);
int      enabled = ini_get_bool  (&doc, "network", "enabled", 0);

ini_set_int(&doc, "network", "port", 9090);   /* modify existing */
ini_set(&doc, "network", "gateway", "10.0.0.1"); /* add new */
```

---

## Building

The default build produces only the libraries; the test and demo binaries are opt-in.

```sh
make            # build libsimpleini.a and libsimpleini.so
make libs       # same
make apps       # build test + demo binaries (no run)
make demo       # build the demo only
make test       # build + run unit tests, then run the demo
make clean      # remove all build artifacts
```

### Cross-compiling

Set `CROSS_COMPILE` to your toolchain prefix (it is prepended to `gcc`/`ar`):

```sh
make CROSS_COMPILE=arm-none-eabi-          # bare-metal ARM
make CROSS_COMPILE=arm-linux-gnueabihf-    # ARM Linux
make CROSS_COMPILE=riscv64-unknown-elf-    # RISC-V
make CC=clang                              # or override the compiler directly
```

For a bare-metal target, add your MCU flags, e.g.:

```sh
make CROSS_COMPILE=arm-none-eabi- \
     CFLAGS="-std=c99 -Wall -Wextra -Werror -ffreestanding -mcpu=cortex-m4 -mthumb -I." \
     LTO=1
```

On bare metal link the **static** library (`libsimpleini.a`); the shared
`.so` is generally only meaningful on a hosted OS.

### Optimization (performance & size)

| Option | Default | Effect |
|---|---|---|
| `OPT=-Os` | `-Os` | Smallest code (best for flash). |
| `OPT=-O2` / `-O3` | — | Tuned for speed. |
| `LTO=1` | `0` | Link-time optimization (further size/speed gains). |

Dead-code elimination (`-ffunction-sections -fdata-sections` +
`--gc-sections`) and symbol stripping (`-s`) are applied automatically, so a
caller only links the functions it actually uses. These stay in effect even if
you override `CFLAGS`.

```sh
make OPT=-O2                                       # speed
make CROSS_COMPILE=arm-none-eabi- OPT=-Os LTO=1   # embedded + smallest
```

### Debug build

`DEBUG=1` builds with `-O0 -g3 -DDEBUG` and keeps symbols (no stripping),
ready for gdb/valgrind:

```sh
make DEBUG=1            # libraries with debug info
make DEBUG=1 test      # debug build + run tests
make DEBUG=1 apps      # debuggable test/demo binaries
```

It composes with the other options, e.g.
`make DEBUG=1 CROSS_COMPILE=arm-none-eabi-`. The default (no `DEBUG`) is the
optimized, stripped release build.

### Install / link

```sh
sudo make install                 # PREFIX=/usr/local by default
make install PREFIX=$HOME/.local  # custom prefix (also DESTDIR=, LIBDIR=, INCDIR=)

cc myapp.c libsimpleini.a -o myapp        # static
cc myapp.c -lsimpleini -o myapp           # shared/installed (add -L/-I if needed)
```

---

## Compile-time limits

Override with `-D` (e.g. `make CFLAGS="... -DINI_MAX_ENTRIES=128"`):

| Macro | Default | Meaning |
|---|---|---|
| `INI_MAX_ENTRIES` | `64` | Maximum number of key/value pairs in a document. |
| `INI_MAX_SECTION` | `64` | Max section-name length (incl. NUL). |
| `INI_MAX_KEY` | `64` | Max key length (incl. NUL). |
| `INI_MAX_VALUE` | `128` | Max value length (incl. NUL). |

A document is roughly
`INI_MAX_ENTRIES * (INI_MAX_SECTION + INI_MAX_KEY + INI_MAX_VALUE)` bytes —
about 16 KB at the defaults. Size it to your platform.

---

## Accepted INI syntax

- `[sections]`, plus a **global section** (`""`) for keys before any header
- `key = value` and `key : value`
- `;` and `#` comment lines, and inline comments after a value
- single (`'...'`) and double (`"..."`) quoted values (preserve spaces / comment chars)
- a few escapes inside double quotes: `\\ \" \n \r \t`
- empty values (`key =`)
- LF, CRLF and lone-CR line endings

Lookups are **case-sensitive** for section and key names.

---

## API reference

### Types

```c
typedef struct { ini_entry entries[INI_MAX_ENTRIES]; size_t count; } ini_doc;

typedef enum {
    INI_OK = 0,
    INI_ERR_SYNTAX    = -1,  /* malformed line in the input            */
    INI_ERR_TOO_LONG  = -2,  /* section/key/value exceeded its limit   */
    INI_ERR_FULL      = -3,  /* document already holds INI_MAX_ENTRIES */
    INI_ERR_NOT_FOUND = -4   /* key not present (ini_remove)           */
} ini_status;
```

### Lifecycle

| Function | Description |
|---|---|
| `void ini_init(ini_doc *doc)` | Reset a document to empty. |
| `ini_status ini_load(ini_doc *doc, const char *data, size_t size)` | Parse a buffer and append its entries. `data` is read-only and need not be NUL-terminated. Call on a fresh doc, or again to merge. |

### Getters

Each takes a `section` (use `""` for global) and returns `fallback` when the
key is missing (or, for typed getters, unconvertible).

| Function | Returns |
|---|---|
| `int ini_has(doc, section, key)` | Non-zero if the key exists. |
| `const char *ini_get_string(doc, section, key, fallback)` | Raw string value. |
| `long ini_get_int(doc, section, key, fallback)` | Decimal, or `0x`-prefixed hex. |
| `double ini_get_double(doc, section, key, fallback)` | Floating point (supports `e` exponent). |
| `int ini_get_bool(doc, section, key, fallback)` | `1`/`0`. Accepts `true/false`, `yes/no`, `on/off`, `1/0` (case-insensitive). |

> The string returned by `ini_get_string` points into the document and stays
> valid until that key is overwritten or removed.

### Setters / mutation

All updates an existing key in place, or add a new entry if it is absent.

| Function | Description |
|---|---|
| `ini_status ini_set(doc, section, key, value)` | Set a string value. |
| `ini_status ini_set_int(doc, section, key, long value)` | Set an integer (stored as decimal text). |
| `ini_status ini_set_bool(doc, section, key, int value)` | Store `"true"` / `"false"`. |
| `ini_status ini_remove(doc, section, key)` | Delete a key; `INI_ERR_NOT_FOUND` if absent. |

Setters return `INI_ERR_FULL` if the document is full or `INI_ERR_TOO_LONG` if
a string does not fit its buffer.

### Misc

```c
const char *ini_strerror(ini_status status);   /* static string, never NULL */
```

---

## Worked example: load a config into a struct

```c
#include "simple_ini_parser.h"
#include <string.h>

struct config { char host[64]; int port; int verbose; double scale; };

void load_config(struct config *c, const char *text, size_t len) {
    ini_doc doc;
    ini_init(&doc);
    if (ini_load(&doc, text, len) != INI_OK) return;

    strncpy(c->host, ini_get_string(&doc, "net", "host", "localhost"),
            sizeof c->host - 1);
    c->port    = (int)ini_get_int (&doc, "net", "port", 8080);
    c->verbose = ini_get_bool     (&doc, "log", "verbose", 0);
    c->scale   = ini_get_double   (&doc, "ui",  "scale", 1.0);
}
```

The `tests/ini_demo` program shows load → typed reads → modify → add against a
real file:

```sh
make demo
./tests/ini_demo tests/fixtures/sample.ini
```

---

## Project layout

```
src/simple_ini_parser.h   public API (single header, Doxygen-documented)
src/simple_ini_parser.c   implementation (libc-free)
tests/test_ini.c          unit tests
tests/ini_demo.c          load / get / modify / add demo
tests/fixtures/           sample .ini files
Makefile                  libraries (default) + opt-in apps + install
```

---

## License

See [LICENSE](LICENSE).
