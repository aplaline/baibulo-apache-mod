/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 */
#include "storage.h"

#include <string.h>

#include <apr_strings.h>
#include <apr_lib.h>
#include <apr_file_info.h>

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

static const char *strip(const char *uri, const char *prefix)
{
    apr_size_t len = strlen(prefix);

    while (len > 0 && prefix[len - 1] == '/') {
        len--;   /* "/hello/" behaves like "/hello" */
    }
    if (strncmp(uri, prefix, len) != 0 || (uri[len] != '/' && uri[len] != '\0')) {
        return NULL;
    }
    return uri + len;
}

baibulo_path_status baibulo_resource_path(apr_pool_t *p, const char *uri,
                                          const char *strip_prefix,
                                          const char **relative_path)
{
    const char *rest = uri;
    const char *segment;

    *relative_path = NULL;
    if (uri == NULL || *uri != '/') {
        return BAIBULO_PATH_INVALID;
    }
    if (strip_prefix != NULL && (rest = strip(uri, strip_prefix)) == NULL) {
        return BAIBULO_PATH_NO_PREFIX;
    }
    if (*rest == '\0' || strcmp(rest, "/") == 0) {
        return BAIBULO_PATH_EMPTY;
    }

    for (segment = rest + 1;;) {
        const char *end = strchr(segment, '/');
        apr_size_t len = end ? (apr_size_t)(end - segment) : strlen(segment);

        if (len == 0) {
            /* trailing '/' addresses a folder, "//" inside the path is malformed */
            return end == NULL ? BAIBULO_PATH_EMPTY : BAIBULO_PATH_INVALID;
        }
        if ((len == 1 && segment[0] == '.')
            || (len == 2 && segment[0] == '.' && segment[1] == '.')) {
            return BAIBULO_PATH_INVALID;
        }
        if (end == NULL) {
            break;
        }
        segment = end + 1;
    }

    *relative_path = apr_pstrdup(p, rest + 1);
    return BAIBULO_PATH_OK;
}

const char *baibulo_file_path(apr_pool_t *p, const char *root,
                              const char *relative_path, const char *version)
{
    char *result = NULL;
    const char *path = relative_path;

    if (root == NULL || relative_path == NULL) {
        return NULL;
    }
    if (version != NULL) {
        if (!baibulo_is_valid_version(version)) {
            return NULL;
        }
        path = apr_pstrcat(p, relative_path, "/", version, NULL);
    }
    if (apr_filepath_merge(&result, root, path, APR_FILEPATH_SECUREROOT, p) != APR_SUCCESS) {
        return NULL;
    }
    return result;
}
