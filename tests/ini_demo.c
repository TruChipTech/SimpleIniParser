/*
 * ini_demo.c
 *
 * Author: Anand
 * Company: truchipinfo@gmail.com
 * Date: 2026-06-27
 * Version: V1.0.1
 *
 * Demo: load an INI file into memory, read a few typed values, then modify
 * and add entries.
 *
 *   make demo
 *   ./tests/ini_demo tests/fixtures/sample.ini
 */
#include "../src/simple_ini_parser.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    static char buf[8192];
    ini_doc doc;
    ini_status rc;
    FILE *f;
    size_t n;

    if (argc != 2) {
        fprintf(stderr, "usage: %s <file.ini>\n", argv[0]);
        return 2;
    }
    f = fopen(argv[1], "rb");
    if (!f) {
        fprintf(stderr, "cannot open %s\n", argv[1]);
        return 1;
    }
    n = fread(buf, 1, sizeof buf, f);
    fclose(f);

    ini_init(&doc);
    rc = ini_load(&doc, buf, n);
    if (rc != INI_OK) {
        fprintf(stderr, "parse error: %s\n", ini_strerror(rc));
        return 1;
    }

    printf("loaded %lu entries\n", (unsigned long)doc.count);

    /* read values back as different types */
    printf("host    = %s\n", ini_get_string(&doc, "network", "host", "<none>"));
    printf("port    = %ld\n", ini_get_int(&doc, "network", "port", 0));
    printf("timeout = %ld\n", ini_get_int(&doc, "network", "timeout", -1));
    printf("enabled = %d\n", ini_get_bool(&doc, "server", "enabled", 0));

    /* modify an existing field and add a new one */
    ini_set_int(&doc, "network", "port", 9090);
    ini_set(&doc, "network", "gateway", "10.0.0.1");

    printf("--- after modify/add ---\n");
    printf("port    = %ld\n", ini_get_int(&doc, "network", "port", 0));
    printf("gateway = %s\n", ini_get_string(&doc, "network", "gateway", "<none>"));
    printf("entries = %lu\n", (unsigned long)doc.count);
    return 0;
}
