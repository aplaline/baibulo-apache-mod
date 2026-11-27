/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Mapping of request URIs and versions to files in the storage folder
 * (getFileForResourceInVersion in StaticContentManager), including the
 * validation that keeps every path below the storage root.
 *
 *   <root>/<uri without strip prefix>/<version>
 */
#ifndef BAIBULO_STORAGE_H
#define BAIBULO_STORAGE_H

#include <apr_pools.h>

#define BAIBULO_MAX_VERSION_LENGTH 128

typedef enum {
    BAIBULO_PATH_OK = 0,
    BAIBULO_PATH_EMPTY,       /* nothing left to address (e.g. "/assets/") */
    BAIBULO_PATH_NO_PREFIX,   /* URI does not start with the configured strip prefix */
    BAIBULO_PATH_INVALID      /* traversal attempt or otherwise malformed path */
} baibulo_path_status;

/*
 * Returns non-zero if `version` is safe to use as a file name:
 * 1..128 chars of [A-Za-z0-9._-], not starting with '.'.
 */
int baibulo_is_valid_version(const char *version);

/*
 * Turns the request URI into a path relative to the storage root
 * (without leading '/'). If `strip_prefix` is not NULL it is removed from the
 * beginning of the URI first (it must match whole path segments).
 * Rejects empty, "." and ".." segments.
 */
baibulo_path_status baibulo_resource_path(apr_pool_t *p, const char *uri,
                                          const char *strip_prefix,
                                          const char **relative_path);

/*
 * Safely joins `root`, `relative_path` and (optionally) `version` into an
 * absolute file name that is guaranteed to stay below `root`.
 * Pass version = NULL to get the logical resource name (used for MIME lookup).
 * Returns NULL if the version is invalid or the path would escape `root`.
 */
const char *baibulo_file_path(apr_pool_t *p, const char *root,
                              const char *relative_path, const char *version);

#endif
