/*
 * test_ini.c
 *
 * Author: Anand
 * Company: truchipinfo@gmail.com
 * Date: 2026-06-27
 * Version: V1.0.0
 *
 * Unit tests for the in-memory INI store: load, typed getters, modify, add,
 * remove and error handling.
 */

#include "../src/simple_ini_parser.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char SAMPLE[] =
    "; global config\n"
    "app_name = SimpleIniParser\n"
    "[network]\n"
    "host = \"example.com\"   ; inline comment\n"
    "port = 8080\n"
    "ratio = 0.25\n"
    "mask = 0xFF\n"
    "[server]\n"
    "enabled = yes\n"
    "password = 'p@ss #word'\n";

static void test_load_and_get(void) {
    ini_doc doc;
    ini_init(&doc);
    assert(ini_load(&doc, SAMPLE, sizeof SAMPLE - 1) == INI_OK);

    /* string (incl. global section "") */
    assert(strcmp(ini_get_string(&doc, "", "app_name", "?"),
                  "SimpleIniParser") == 0);
    assert(strcmp(ini_get_string(&doc, "network", "host", "?"),
                  "example.com") == 0);
    /* quotes preserve comment chars */
    assert(strcmp(ini_get_string(&doc, "server", "password", "?"),
                  "p@ss #word") == 0);

    /* int (decimal + hex) */
    assert(ini_get_int(&doc, "network", "port", -1) == 8080);
    assert(ini_get_int(&doc, "network", "mask", -1) == 255);

    /* double */
    {
        double r = ini_get_double(&doc, "network", "ratio", 0.0);
        assert(r > 0.249 && r < 0.251);
    }

    /* bool */
    assert(ini_get_bool(&doc, "server", "enabled", 0) == 1);

    /* fallbacks for missing keys */
    assert(ini_get_int(&doc, "network", "missing", 42) == 42);
    assert(strcmp(ini_get_string(&doc, "nope", "x", "def"), "def") == 0);
    assert(ini_has(&doc, "network", "host"));
    assert(!ini_has(&doc, "network", "nope"));
}

static void test_modify(void) {
    ini_doc doc;
    ini_init(&doc);
    assert(ini_load(&doc, SAMPLE, sizeof SAMPLE - 1) == INI_OK);

    size_t before = doc.count;

    /* overwrite an existing field - count unchanged */
    assert(ini_set_int(&doc, "network", "port", 9090) == INI_OK);
    assert(ini_get_int(&doc, "network", "port", 0) == 9090);
    assert(doc.count == before);

    /* type-aware setters */
    assert(ini_set_bool(&doc, "server", "enabled", 0) == INI_OK);
    assert(ini_get_bool(&doc, "server", "enabled", 1) == 0);
}

static void test_add(void) {
    ini_doc doc;
    ini_init(&doc);
    assert(ini_load(&doc, SAMPLE, sizeof SAMPLE - 1) == INI_OK);

    size_t before = doc.count;

    /* new key in existing section */
    assert(ini_set(&doc, "network", "gateway", "10.0.0.1") == INI_OK);
    assert(strcmp(ini_get_string(&doc, "network", "gateway", "?"),
                  "10.0.0.1") == 0);

    /* new key in a brand-new section */
    assert(ini_set_int(&doc, "limits", "max", 100) == INI_OK);
    assert(ini_get_int(&doc, "limits", "max", 0) == 100);

    assert(doc.count == before + 2);
}

static void test_remove(void) {
    ini_doc doc;
    ini_init(&doc);
    assert(ini_load(&doc, SAMPLE, sizeof SAMPLE - 1) == INI_OK);

    assert(ini_remove(&doc, "network", "port") == INI_OK);
    assert(!ini_has(&doc, "network", "port"));
    /* sibling key in same section survives */
    assert(ini_has(&doc, "network", "host"));
    assert(ini_remove(&doc, "network", "port") == INI_ERR_NOT_FOUND);
}

static void test_errors(void) {
    ini_doc doc;
    ini_init(&doc);
    assert(ini_load(&doc, "[unterminated\n", 14) == INI_ERR_SYNTAX);
    ini_init(&doc);
    assert(ini_load(&doc, "novalue\n", 8) == INI_ERR_SYNTAX);
}

int main(void) {
    test_load_and_get();
    test_modify();
    test_add();
    test_remove();
    test_errors();
    puts("all ini tests passed");
    return 0;
}
