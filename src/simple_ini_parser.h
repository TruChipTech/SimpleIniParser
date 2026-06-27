/*
 * simple_ini_parser.h
 *
 * Author: Anand
 * Company: truchipinfo@gmail.com
 * Date: 2026-06-27
 * Version: V1.0.0
 *
 * Public API for a tiny, allocation-free in-memory INI store for embedded
 * systems: load INI text, read values back as typed data, and modify/add
 * entries.
 */

#ifndef SIMPLE_INI_PARSER_H
#define SIMPLE_INI_PARSER_H

/** @brief Library version string. */
#define SIMPLE_INI_PARSER_VERSION "V1.0.0"

/**
 * @file simple_ini_parser.h
 * @brief Tiny in-memory INI store for embedded systems.
 *
 * Workflow:
 *   1. Declare an ::ini_doc and ini_init() it (or load straight away).
 *   2. ini_load() parses an in-memory INI buffer into the document.
 *   3. Read values back, converted to the type you need
 *      (ini_get_string / ini_get_int / ini_get_bool / ini_get_double).
 *   4. ini_set() / ini_set_int() / ini_set_bool() modify an existing
 *      key or add a brand-new one.
 *
 * @par Properties
 * - No dynamic memory: the document is a fixed-capacity struct you own.
 * - No `<stdlib.h>`/`<stdio.h>`/`<ctype.h>`; only `<stddef.h>` for `size_t`.
 * - Storage and limits are set at compile time (see the macros below).
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @name Compile-time capacity limits
 * Override with `-D...` on the build line. Total static size of an
 * ::ini_doc is roughly
 * `INI_MAX_ENTRIES * (INI_MAX_SECTION + INI_MAX_KEY + INI_MAX_VALUE)` bytes.
 * @{
 */
#ifndef INI_MAX_ENTRIES
#define INI_MAX_ENTRIES 64   /**< Maximum number of key/value pairs. */
#endif
#ifndef INI_MAX_SECTION
#define INI_MAX_SECTION 64   /**< Max section name length, incl. NUL. */
#endif
#ifndef INI_MAX_KEY
#define INI_MAX_KEY 64       /**< Max key length, incl. NUL. */
#endif
#ifndef INI_MAX_VALUE
#define INI_MAX_VALUE 128    /**< Max value length, incl. NUL. */
#endif
/** @} */

/** @brief Result / error codes. ::INI_OK is 0; errors are negative. */
typedef enum {
    INI_OK = 0,                   /**< Success. */
    INI_ERR_SYNTAX = -1,          /**< Malformed line in the input. */
    INI_ERR_TOO_LONG = -2,        /**< A section/key/value exceeded its limit. */
    INI_ERR_FULL = -3,            /**< Document is at #INI_MAX_ENTRIES. */
    INI_ERR_NOT_FOUND = -4        /**< Requested section/key does not exist. */
} ini_status;

/** @brief One stored key/value pair. Treat as opaque. */
typedef struct {
    char section[INI_MAX_SECTION];
    char key[INI_MAX_KEY];
    char value[INI_MAX_VALUE];
} ini_entry;

/** @brief Fixed-capacity INI document. Declare one and pass it by pointer. */
typedef struct {
    ini_entry entries[INI_MAX_ENTRIES];
    size_t count;
} ini_doc;

/* ----------------------------------------------------------------------- *
 * Lifecycle
 * ----------------------------------------------------------------------- */

/** @brief Reset @p doc to an empty document. */
void ini_init(ini_doc *doc);

/**
 * @brief Parse an in-memory INI buffer, appending its entries to @p doc.
 *
 * Supports `[sections]` (with a global `""` section for keys before any
 * header), `key = value` / `key : value`, `;`/`#` comments and inline
 * comments, single/double quoted values, and LF/CRLF/CR line endings.
 *
 * @param doc  Destination document (call ini_init() first, or reuse to merge).
 * @param data Read-only INI text; not modified, need not be NUL-terminated.
 * @param size Number of bytes in @p data.
 * @return ::INI_OK, or ::INI_ERR_SYNTAX / ::INI_ERR_TOO_LONG / ::INI_ERR_FULL.
 */
ini_status ini_load(ini_doc *doc, const char *data, size_t size);

/* ----------------------------------------------------------------------- *
 * Typed getters. @p section may be "" for the global section.
 * Each returns @p fallback when the key is absent or unconvertible.
 * ----------------------------------------------------------------------- */

/** @brief Non-zero if @p section / @p key exists. */
int ini_has(const ini_doc *doc, const char *section, const char *key);

/** @brief Get the raw string value, or @p fallback if absent. */
const char *ini_get_string(const ini_doc *doc, const char *section,
                           const char *key, const char *fallback);

/** @brief Get the value as a long (decimal, or `0x` hex). */
long ini_get_int(const ini_doc *doc, const char *section,
                 const char *key, long fallback);

/** @brief Get the value as a double. */
double ini_get_double(const ini_doc *doc, const char *section,
                      const char *key, double fallback);

/**
 * @brief Get the value as a boolean.
 * Recognises (case-insensitive): true/false, yes/no, on/off, 1/0.
 * @return 1 for true, 0 for false, or @p fallback if absent/unrecognised.
 */
int ini_get_bool(const ini_doc *doc, const char *section,
                 const char *key, int fallback);

/* ----------------------------------------------------------------------- *
 * Mutation. Updates an existing key in place, otherwise adds a new entry.
 * ----------------------------------------------------------------------- */

/**
 * @brief Set @p key in @p section to a string value (add or overwrite).
 * @return ::INI_OK, ::INI_ERR_TOO_LONG or ::INI_ERR_FULL.
 */
ini_status ini_set(ini_doc *doc, const char *section,
                   const char *key, const char *value);

/** @brief Set @p key to an integer value (formatted as decimal). */
ini_status ini_set_int(ini_doc *doc, const char *section,
                       const char *key, long value);

/** @brief Set @p key to "true" or "false". */
ini_status ini_set_bool(ini_doc *doc, const char *section,
                        const char *key, int value);

/**
 * @brief Remove @p key from @p section.
 * @return ::INI_OK or ::INI_ERR_NOT_FOUND.
 */
ini_status ini_remove(ini_doc *doc, const char *section, const char *key);

/** @brief Human-readable description of a status code (static string). */
const char *ini_strerror(ini_status status);

#ifdef __cplusplus
}
#endif

#endif /* SIMPLE_INI_PARSER_H */
