/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 */
#include "cookie_version_extractor.h"

#include <string.h>

#include <apr_strings.h>

static int is_blank(char c)
{
    return c == ' ' || c == '\t';
}

/* Finds the value of cookie `name` in a "Cookie" header ("a=b; c=d") */
static const char *find_cookie(apr_pool_t *p, const char *header, const char *name)
{
    apr_size_t name_len = strlen(name);
    const char *pos = header;

    while (*pos != '\0') {
        const char *end, *eq;
        apr_size_t pair_len;

        while (is_blank(*pos) || *pos == ';' || *pos == ',') {
            pos++;
        }
        if (*pos == '\0') {
            break;
        }

        end = strchr(pos, ';');
        pair_len = end ? (apr_size_t)(end - pos) : strlen(pos);
        eq = memchr(pos, '=', pair_len);

        if (eq != NULL) {
            const char *key_end = eq;
            while (key_end > pos && is_blank(key_end[-1])) {
                key_end--;
            }
            if ((apr_size_t)(key_end - pos) == name_len && strncmp(pos, name, name_len) == 0) {
                const char *value = eq + 1;
                const char *value_end = pos + pair_len;
                while (is_blank(*value)) value++;
                while (value_end > value && is_blank(value_end[-1])) value_end--;
                if (value_end - value >= 2 && *value == '"' && value_end[-1] == '"') {
                    value++;
                    value_end--;
                }
                return apr_pstrmemdup(p, value, (apr_size_t)(value_end - value));
            }
        }

        if (end == NULL) {
            break;
        }
        pos = end + 1;
    }
    return NULL;
}

static const char *extract(const baibulo_version_extractor *self, apr_pool_t *p,
                           const baibulo_request_info *request)
{
    const char *version;

    if (request->cookie_header == NULL) {
        return NULL;
    }
    version = find_cookie(p, request->cookie_header, self->data);
    return (version != NULL && *version != '\0') ? version : NULL;
}

baibulo_version_extractor baibulo_cookie_version_extractor(const char *cookie_name)
{
    baibulo_version_extractor result = { extract, cookie_name };
    return result;
}

const char *baibulo_version_cookie(apr_pool_t *p, const char *cookie_name,
                                   const char *version, const char *path)
{
    if (path != NULL) {
        return apr_pstrcat(p, cookie_name, "=", version, "; Path=", path, NULL);
    }
    return apr_pstrcat(p, cookie_name, "=", version, NULL);
}

int baibulo_is_valid_cookie_name(const char *name)
{
    const char *c;

    if (name == NULL || *name == '\0') {
        return 0;
    }
    for (c = name; *c != '\0'; c++) {
        if (*c <= 32 || *c >= 127 || strchr("()<>@,;:\\\"/[]?={}", *c) != NULL) {
            return 0;
        }
    }
    return 1;
}
