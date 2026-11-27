/*
 * Baibulo - versioned static content server (Apache httpd module)
 *
 * Core logic: version extraction, validation and path building.
 *
 * Licensed under the Apache License, Version 2.0
 */
#include "baibulo_core.h"

#include <string.h>

#include <apr_strings.h>
#include <apr_lib.h>
#include <apr_uri.h>
#include <apr_file_info.h>

/* ------------------------------------------------------------------------ */
/* Helpers                                                                  */
/* ------------------------------------------------------------------------ */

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

static const char *non_empty(const char *s)
{
    return (s != NULL && *s != '\0') ? s : NULL;
}

/* ------------------------------------------------------------------------ */
/* Query string                                                             */
/* ------------------------------------------------------------------------ */

const char *baibulo_query_param(apr_pool_t *p, const char *qs, const char *name)
{
    const char *pos;
    apr_size_t name_len;

    if (qs == NULL || name == NULL) {
        return NULL;
    }

    name_len = strlen(name);
    pos = qs;
    while (*pos != '\0') {
        const char *end = strchr(pos, '&');
        const char *eq;
        apr_size_t pair_len = end ? (apr_size_t)(end - pos) : strlen(pos);

        eq = memchr(pos, '=', pair_len);
        if (eq != NULL) {
            const char *key = url_decode(p, pos, (apr_size_t)(eq - pos));
            if (strlen(key) == name_len && strcmp(key, name) == 0) {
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

/* ------------------------------------------------------------------------ */
/* Version extractors                                                       */
/* ------------------------------------------------------------------------ */

const char *baibulo_version_from_query(apr_pool_t *p, const char *query_string)
{
    return non_empty(baibulo_query_param(p, query_string, BAIBULO_VERSION_PARAM_NAME));
}

const char *baibulo_version_from_header(const char *version_header)
{
    return non_empty(version_header);
}

const char *baibulo_version_from_referer(apr_pool_t *p, const char *referer)
{
    apr_uri_t uri;

    if (referer == NULL || *referer == '\0') {
        return NULL;
    }
    if (apr_uri_parse(p, referer, &uri) != APR_SUCCESS) {
        return NULL;
    }
    return baibulo_version_from_query(p, uri.query);
}

const char *baibulo_version_from_cookie(apr_pool_t *p, const char *cookie_header,
                                        const char *cookie_name)
{
    const char *pos;
    apr_size_t name_len;

    if (cookie_header == NULL || cookie_name == NULL) {
        return NULL;
    }

    name_len = strlen(cookie_name);
    pos = cookie_header;
    while (*pos != '\0') {
        const char *end, *eq, *value_end;
        apr_size_t pair_len;

        while (*pos == ' ' || *pos == '\t' || *pos == ';' || *pos == ',') {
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
            while (key_end > pos && (key_end[-1] == ' ' || key_end[-1] == '\t')) {
                key_end--;
            }
            if ((apr_size_t)(key_end - pos) == name_len
                && strncmp(pos, cookie_name, name_len) == 0) {
                const char *value = eq + 1;
                value_end = pos + pair_len;
                while (*value == ' ' || *value == '\t') value++;
                while (value_end > value && (value_end[-1] == ' ' || value_end[-1] == '\t')) {
                    value_end--;
                }
                if (value_end - value >= 2 && *value == '"' && value_end[-1] == '"') {
                    value++;
                    value_end--;
                }
                return non_empty(apr_pstrmemdup(p, value, (apr_size_t)(value_end - value)));
            }
        }

        if (end == NULL) {
            break;
        }
        pos = end + 1;
    }
    return NULL;
}

const char *baibulo_get_version(apr_pool_t *p, const baibulo_request_info *info,
                                const char *cookie_name, const char *default_version)
{
    const char *version;

    if ((version = baibulo_version_from_query(p, info->query_string)) != NULL) {
        return version;
    }
    if ((version = baibulo_version_from_header(info->version_header)) != NULL) {
        return version;
    }
    if ((version = baibulo_version_from_referer(p, info->referer_header)) != NULL) {
        return version;
    }
    if ((version = baibulo_version_from_cookie(p, info->cookie_header, cookie_name)) != NULL) {
        return version;
    }
    return default_version;
}

const char *baibulo_put_version(apr_pool_t *p, const baibulo_request_info *info)
{
    const char *version;

    if ((version = baibulo_version_from_query(p, info->query_string)) != NULL) {
        return version;
    }
    return baibulo_version_from_header(info->version_header);
}

/* ------------------------------------------------------------------------ */
/* Validation                                                               */
/* ------------------------------------------------------------------------ */

int baibulo_is_valid_version(const char *version)
{
    apr_size_t len = 0;
    const char *c;

    if (version == NULL || *version == '\0' || *version == '.') {
        return 0;
    }
    for (c = version; *c != '\0'; c++, len++) {
        if (!(apr_isalnum(*c) || *c == '.' || *c == '_' || *c == '-')) {
            return 0;
        }
    }
    return len <= BAIBULO_MAX_VERSION_LENGTH;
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

/* ------------------------------------------------------------------------ */
/* Paths                                                                    */
/* ------------------------------------------------------------------------ */

baibulo_path_status baibulo_resource_path(apr_pool_t *p, const char *uri,
                                          const char *strip_prefix,
                                          const char **relative_path)
{
    const char *rest = uri;
    const char *seg;

    *relative_path = NULL;
    if (uri == NULL || *uri != '/') {
        return BAIBULO_PATH_INVALID;
    }

    if (strip_prefix != NULL) {
        apr_size_t plen = strlen(strip_prefix);
        while (plen > 0 && strip_prefix[plen - 1] == '/') {
            plen--;   /* "/hello/" behaves like "/hello" */
        }
        if (strncmp(uri, strip_prefix, plen) != 0
            || (uri[plen] != '/' && uri[plen] != '\0')) {
            return BAIBULO_PATH_NO_PREFIX;
        }
        rest = uri + plen;
    }

    if (*rest == '\0' || strcmp(rest, "/") == 0) {
        return BAIBULO_PATH_EMPTY;
    }

    /* validate each segment */
    seg = rest + 1;
    for (;;) {
        const char *end = strchr(seg, '/');
        apr_size_t len = end ? (apr_size_t)(end - seg) : strlen(seg);

        if (len == 0) {
            /* "//" inside the path or a trailing '/' */
            return end == NULL ? BAIBULO_PATH_EMPTY : BAIBULO_PATH_INVALID;
        }
        if ((len == 1 && seg[0] == '.') || (len == 2 && seg[0] == '.' && seg[1] == '.')) {
            return BAIBULO_PATH_INVALID;
        }
        if (end == NULL) {
            break;
        }
        seg = end + 1;
    }

    *relative_path = apr_pstrdup(p, rest + 1);
    return BAIBULO_PATH_OK;
}

const char *baibulo_file_path(apr_pool_t *p, const char *root,
                              const char *relative_path, const char *version)
{
    char *result = NULL;
    const char *rel = relative_path;

    if (root == NULL || relative_path == NULL) {
        return NULL;
    }
    if (version != NULL) {
        if (!baibulo_is_valid_version(version)) {
            return NULL;
        }
        rel = apr_pstrcat(p, relative_path, "/", version, NULL);
    }
    if (apr_filepath_merge(&result, root, rel,
                           APR_FILEPATH_SECUREROOT,
                           p) != APR_SUCCESS) {
        return NULL;
    }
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
