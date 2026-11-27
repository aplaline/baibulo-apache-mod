/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 */
#include "query_string.h"

#include <string.h>

static int hex_value(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* application/x-www-form-urlencoded decoding of [start, start + len) */
static char *url_decode(apr_pool_t *p, const char *start, apr_size_t len)
{
    char *out = apr_palloc(p, len + 1);
    apr_size_t i, j = 0;

    for (i = 0; i < len; i++) {
        char c = start[i];
        if (c == '+') {
            out[j++] = ' ';
        }
        else if (c == '%' && i + 2 < len
                 && hex_value(start[i + 1]) >= 0
                 && hex_value(start[i + 2]) >= 0) {
            out[j++] = (char)(hex_value(start[i + 1]) * 16 + hex_value(start[i + 2]));
            i += 2;
        }
        else {
            out[j++] = c;
        }
    }
    out[j] = '\0';
    return out;
}

const char *baibulo_query_string_get(apr_pool_t *p, const char *qs, const char *name)
{
    const char *pos = qs;

    if (qs == NULL || name == NULL) {
        return NULL;
    }

    while (*pos != '\0') {
        const char *end = strchr(pos, '&');
        apr_size_t pair_len = end ? (apr_size_t)(end - pos) : strlen(pos);
        const char *eq = memchr(pos, '=', pair_len);

        if (eq != NULL) {
            const char *key = url_decode(p, pos, (apr_size_t)(eq - pos));
            if (strcmp(key, name) == 0) {
                return url_decode(p, eq + 1, pair_len - (apr_size_t)(eq - pos) - 1);
            }
        }

        if (end == NULL) {
            break;
        }
        pos = end + 1;
    }
    return NULL;
}
