# Changelog

## V1.0.1 — 2026-06-27

- Cross-compile support via `CROSS_COMPILE` toolchain prefix.
- Build options: optimization level (`OPT`), link-time optimization (`LTO=1`),
  and a debug build (`DEBUG=1`); dead-code elimination and stripping by default.
- Fixed a `const`-discarding cast in entry lookup; builds clean under pedantic
  warnings.

## V1.0.0 — 2026-06-27

- Initial release.
- In-memory INI store: `ini_load`, typed getters (string/int/double/bool),
  and mutation (`ini_set`, `ini_set_int`, `ini_set_bool`, `ini_remove`).
- Static and shared libraries; libc-free implementation.
