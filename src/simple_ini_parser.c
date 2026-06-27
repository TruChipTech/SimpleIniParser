/*
 * simple_ini_parser.c
 *
 * Author: Anand
 * Company: truchipinfo@gmail.com
 * Date: 2026-06-27
 * Version: V1.0.1
 *
 * Implementation of a tiny, allocation-free in-memory INI store for embedded
 * systems: load INI text, read values back as typed data, and modify/add
 * entries.
 */

#include "simple_ini_parser.h"

/*
 * Self-contained: no <ctype.h>, <stdlib.h>, <string.h> or <stdio.h>.
 * Everything needed (trim, compare, number parsing/formatting) is local.
 */

/* ----------------------------------------------------------------------- *
 * Small local helpers.
 * ----------------------------------------------------------------------- */

static int ini_is_space(char c) {
    return c == ' ' || c == '\t' || c == '\f' || c == '\v';
}

static char ini_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

/** @brief Case-insensitive string equality. */
static int ini_ieq(const char *a, const char *b) {
    while (*a && *b) {
        if (ini_lower(*a) != ini_lower(*b)) {
            return 0;
        }
        ++a; ++b;
    }
    return *a == '\0' && *b == '\0';
}

/** @brief Exact string equality (case-sensitive). */
static int ini_eq(const char *a, const char *b) {
    while (*a && *b) {
        if (*a != *b) {
            return 0;
        }
        ++a; ++b;
    }
    return *a == '\0' && *b == '\0';
}

/** @brief Copy with truncation; @return 0 if it fit, -1 if truncated. */
static int ini_copy(char *dst, const char *src, size_t dst_size) {
    size_t i = 0;
    if (dst_size == 0) {
        return -1;
    }
    while (src[i] != '\0' && i + 1 < dst_size) {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = '\0';
    return src[i] == '\0' ? 0 : -1;
}

/** @brief Trim leading/trailing blanks in place; returns pointer into @p s. */
static char *ini_trim(char *s) {
    char *end;
    while (*s != '\0' && ini_is_space(*s)) {
        ++s;
    }
    end = s;
    while (*end != '\0') {
        ++end;
    }
    while (end > s && ini_is_space(end[-1])) {
        --end;
    }
    *end = '\0';
    return s;
}

/* ----------------------------------------------------------------------- *
 * Number / boolean conversion (libc-free).
 * ----------------------------------------------------------------------- */

static long ini_to_long(const char *s, long fallback) {
    int neg = 0;
    long val = 0;
    int any = 0;

    while (ini_is_space(*s)) ++s;
    if (*s == '+' || *s == '-') {
        neg = (*s == '-');
        ++s;
    }
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {  /* hex */
        s += 2;
        while (*s) {
            int d;
            if (*s >= '0' && *s <= '9') d = *s - '0';
            else if (*s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
            else if (*s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
            else break;
            val = val * 16 + d;
            any = 1;
            ++s;
        }
    } else {                                            /* decimal */
        while (*s >= '0' && *s <= '9') {
            val = val * 10 + (*s - '0');
            any = 1;
            ++s;
        }
    }
    if (!any) {
        return fallback;
    }
    return neg ? -val : val;
}

static double ini_to_double(const char *s, double fallback) {
    int neg = 0;
    double val = 0.0;
    int any = 0;

    while (ini_is_space(*s)) ++s;
    if (*s == '+' || *s == '-') {
        neg = (*s == '-');
        ++s;
    }
    while (*s >= '0' && *s <= '9') {
        val = val * 10.0 + (*s - '0');
        any = 1;
        ++s;
    }
    if (*s == '.') {
        double scale = 0.1;
        ++s;
        while (*s >= '0' && *s <= '9') {
            val += (*s - '0') * scale;
            scale *= 0.1;
            any = 1;
            ++s;
        }
    }
    if (!any) {
        return fallback;
    }
    if (*s == 'e' || *s == 'E') {       /* exponent */
        int eneg = 0, exp = 0, i;
        double factor = 1.0;
        ++s;
        if (*s == '+' || *s == '-') { eneg = (*s == '-'); ++s; }
        while (*s >= '0' && *s <= '9') { exp = exp * 10 + (*s - '0'); ++s; }
        for (i = 0; i < exp; ++i) factor *= 10.0;
        val = eneg ? val / factor : val * factor;
    }
    return neg ? -val : val;
}

/** @brief Format a long into @p buf (decimal). */
static void ini_from_long(long v, char *buf, size_t size) {
    char tmp[24];
    size_t n = 0, i = 0;
    unsigned long u;
    int neg = (v < 0);

    u = neg ? (unsigned long)(-(v + 1)) + 1u : (unsigned long)v;
    do {
        tmp[n++] = (char)('0' + (u % 10));
        u /= 10;
    } while (u != 0);
    if (neg && i + 1 < size) buf[i++] = '-';
    while (n > 0 && i + 1 < size) {
        buf[i++] = tmp[--n];
    }
    buf[i] = '\0';
}

/* ----------------------------------------------------------------------- *
 * Value cleanup: strip quotes / inline comments from a raw value in place.
 * ----------------------------------------------------------------------- */
static void ini_clean_value(char *value) {
    char *src = value;
    char *dst = value;
    char quote;

    while (*src != '\0' && ini_is_space(*src)) {
        ++src;
    }
    if (*src == '"' || *src == '\'') {
        quote = *src++;
        while (*src != '\0' && *src != quote) {
            if (quote == '"' && *src == '\\' && src[1] != '\0') {
                char e = src[1];
                src += 2;
                switch (e) {
                    case 'n': *dst++ = '\n'; break;
                    case 'r': *dst++ = '\r'; break;
                    case 't': *dst++ = '\t'; break;
                    case '\\': *dst++ = '\\'; break;
                    case '"': *dst++ = '"'; break;
                    case '\'': *dst++ = '\''; break;
                    default: *dst++ = e; break;
                }
                continue;
            }
            *dst++ = *src++;
        }
        *dst = '\0';
        return;
    }
    while (*src != '\0') {
        if ((*src == ';' || *src == '#') &&
            (dst == value || ini_is_space(dst[-1]))) {
            break;
        }
        *dst++ = *src++;
    }
    *dst = '\0';
    while (dst > value && ini_is_space(dst[-1])) {
        --dst;
    }
    *dst = '\0';
}

/* ----------------------------------------------------------------------- *
 * Entry lookup.
 * ----------------------------------------------------------------------- */
/** @brief Find an entry index, or -1 if absent (avoids const casts). */
static long ini_find(const ini_doc *doc, const char *section,
                     const char *key) {
    size_t i;
    for (i = 0; i < doc->count; ++i) {
        const ini_entry *e = &doc->entries[i];
        if (ini_eq(e->section, section) && ini_eq(e->key, key)) {
            return (long)i;
        }
    }
    return -1;
}

/* ----------------------------------------------------------------------- *
 * Lifecycle / loading.
 * ----------------------------------------------------------------------- */
void ini_init(ini_doc *doc) {
    doc->count = 0;
}

/* Process one logical line into the document. */
static ini_status ini_handle_line(ini_doc *doc, char *line, char *section) {
    char *trimmed = ini_trim(line);
    char *sep;
    char *key;
    char *value;

    if (trimmed[0] == '\0' || trimmed[0] == ';' || trimmed[0] == '#') {
        return INI_OK;
    }

    if (trimmed[0] == '[') {
        char *close = trimmed;
        while (*close != '\0' && *close != ']') {
            ++close;
        }
        if (*close != ']') {
            return INI_ERR_SYNTAX;
        }
        *close = '\0';
        if (ini_copy(section, ini_trim(trimmed + 1), INI_MAX_SECTION) != 0) {
            return INI_ERR_TOO_LONG;
        }
        return INI_OK;
    }

    sep = trimmed;
    while (*sep != '\0' && *sep != '=' && *sep != ':') {
        ++sep;
    }
    if (*sep == '\0') {
        return INI_ERR_SYNTAX;
    }
    *sep = '\0';
    key = ini_trim(trimmed);
    value = sep + 1;
    if (key[0] == '\0') {
        return INI_ERR_SYNTAX;
    }
    ini_clean_value(value);
    return ini_set(doc, section, key, value);
}

ini_status ini_load(ini_doc *doc, const char *data, size_t size) {
    char line[INI_MAX_VALUE + INI_MAX_KEY + 8];
    char section[INI_MAX_SECTION];
    size_t i = 0;

    section[0] = '\0';

    while (i < size) {
        size_t len = 0;
        ini_status rc;

        while (i < size && data[i] != '\n' && data[i] != '\r') {
            if (len + 1 < sizeof line) {
                line[len++] = data[i];
            } else {
                return INI_ERR_TOO_LONG;
            }
            ++i;
        }
        line[len] = '\0';

        rc = ini_handle_line(doc, line, section);
        if (rc != INI_OK) {
            return rc;
        }

        /* advance past the line terminator (handles LF, CR, CRLF) */
        if (i < size && data[i] == '\r') {
            ++i;
            if (i < size && data[i] == '\n') ++i;
        } else if (i < size && data[i] == '\n') {
            ++i;
        }
    }
    return INI_OK;
}

/* ----------------------------------------------------------------------- *
 * Getters.
 * ----------------------------------------------------------------------- */
int ini_has(const ini_doc *doc, const char *section, const char *key) {
    return ini_find(doc, section, key) >= 0;
}

const char *ini_get_string(const ini_doc *doc, const char *section,
                           const char *key, const char *fallback) {
    long i = ini_find(doc, section, key);
    return i >= 0 ? doc->entries[i].value : fallback;
}

long ini_get_int(const ini_doc *doc, const char *section,
                 const char *key, long fallback) {
    long i = ini_find(doc, section, key);
    return i >= 0 ? ini_to_long(doc->entries[i].value, fallback) : fallback;
}

double ini_get_double(const ini_doc *doc, const char *section,
                      const char *key, double fallback) {
    long i = ini_find(doc, section, key);
    return i >= 0 ? ini_to_double(doc->entries[i].value, fallback) : fallback;
}

int ini_get_bool(const ini_doc *doc, const char *section,
                 const char *key, int fallback) {
    long i = ini_find(doc, section, key);
    const char *v;
    if (i < 0) {
        return fallback;
    }
    v = doc->entries[i].value;
    if (ini_ieq(v, "true") || ini_ieq(v, "yes") ||
        ini_ieq(v, "on") || ini_eq(v, "1")) {
        return 1;
    }
    if (ini_ieq(v, "false") || ini_ieq(v, "no") ||
        ini_ieq(v, "off") || ini_eq(v, "0")) {
        return 0;
    }
    return fallback;
}

/* ----------------------------------------------------------------------- *
 * Setters.
 * ----------------------------------------------------------------------- */
ini_status ini_set(ini_doc *doc, const char *section,
                   const char *key, const char *value) {
    long i = ini_find(doc, section, key);
    ini_entry *e;

    if (i < 0) {
        if (doc->count >= INI_MAX_ENTRIES) {
            return INI_ERR_FULL;
        }
        e = &doc->entries[doc->count];
        if (ini_copy(e->section, section, INI_MAX_SECTION) != 0 ||
            ini_copy(e->key, key, INI_MAX_KEY) != 0) {
            return INI_ERR_TOO_LONG;
        }
        if (ini_copy(e->value, value, INI_MAX_VALUE) != 0) {
            return INI_ERR_TOO_LONG;
        }
        doc->count++;
        return INI_OK;
    }

    if (ini_copy(doc->entries[i].value, value, INI_MAX_VALUE) != 0) {
        return INI_ERR_TOO_LONG;
    }
    return INI_OK;
}

ini_status ini_set_int(ini_doc *doc, const char *section,
                       const char *key, long value) {
    char buf[24];
    ini_from_long(value, buf, sizeof buf);
    return ini_set(doc, section, key, buf);
}

ini_status ini_set_bool(ini_doc *doc, const char *section,
                        const char *key, int value) {
    return ini_set(doc, section, key, value ? "true" : "false");
}

ini_status ini_remove(ini_doc *doc, const char *section, const char *key) {
    long found = ini_find(doc, section, key);
    size_t idx;
    if (found < 0) {
        return INI_ERR_NOT_FOUND;
    }
    idx = (size_t)found;
    for (; idx + 1 < doc->count; ++idx) {
        doc->entries[idx] = doc->entries[idx + 1];
    }
    doc->count--;
    return INI_OK;
}

const char *ini_strerror(ini_status status) {
    switch (status) {
        case INI_OK: return "ok";
        case INI_ERR_SYNTAX: return "syntax error";
        case INI_ERR_TOO_LONG: return "value too long for storage";
        case INI_ERR_FULL: return "document is full";
        case INI_ERR_NOT_FOUND: return "key not found";
        default: return "unknown error";
    }
}
