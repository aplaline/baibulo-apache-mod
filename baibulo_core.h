/*
 * Baibulo - versioned static content server (Apache httpd module)
 *
 * Core logic that does not depend on httpd itself, only on APR/APR-util,
 * so it can be unit-tested without a running server.
 *
 * Licensed under the Apache License, Version 2.0
 */
#ifndef BAIBULO_CORE_H
#define BAIBULO_CORE_H

#include <apr_pools.h>

#define BAIBULO_VERSION_PARAM_NAME   "version"
#define BAIBULO_VERSION_HEADER_NAME  "Version"
#define BAIBULO_REFERER_HEADER_NAME  "Referer"
#define BAIBULO_DEFAULT_COOKIE_NAME  "__version"
#define BAIBULO_DEFAULT_VERSION      "release"
#define BAIBULO_MAX_VERSION_LENGTH   128

/* Inputs the version extractors work on (any field may be NULL) */
typedef struct {
    const char *query_string;    /* raw (still URL-encoded) query string, without '?' */
    const char *version_header;  /* value of the "Version" header */
    const char *referer_header;  /* value of the "Referer" header */
    const char *cookie_header;   /* value of the "Cookie" header(s), joined with "; " */
} baibulo_request_info;

/* Result codes of baibulo_resource_path() */
typedef enum {
    BAIBULO_PATH_OK = 0,
    BAIBULO_PATH_EMPTY,       /* nothing left to address (e.g. "/assets/") */
    BAIBULO_PATH_NO_PREFIX,   /* URI does not start with the configured strip prefix */
    BAIBULO_PATH_INVALID      /* traversal attempt or otherwise malformed path */
} baibulo_path_status;

/*
 * Returns the (URL-decoded) value of the first occurrence of parameter `name`
 * in the raw query string `qs`, or NULL if not present.
 */
const char *baibulo_query_param(apr_pool_t *p, const char *qs, const char *name);

/* Individual version extractors - each returns NULL if no version found */
const char *baibulo_version_from_query(apr_pool_t *p, const char *query_string);
const char *baibulo_version_from_header(const char *version_header);
const char *baibulo_version_from_referer(apr_pool_t *p, const char *referer);
const char *baibulo_version_from_cookie(apr_pool_t *p, const char *cookie_header,
                                        const char *cookie_name);

/*
 * Version used for retrieval: query string, "Version" header, Referer's query
 * string, cookie, `default_version` - in that order. Never returns NULL
 * (unless default_version is NULL).
 */
const char *baibulo_get_version(apr_pool_t *p, const baibulo_request_info *info,
                                const char *cookie_name, const char *default_version);

/*
 * Version used for upload: query string, "Version" header - in that order.
 * Returns NULL if none found.
 */
const char *baibulo_put_version(apr_pool_t *p, const baibulo_request_info *info);

/*
 * Returns non-zero if `version` is safe to use as a file name:
 * 1..128 chars of [A-Za-z0-9._-], not starting with '.'.
 */
int baibulo_is_valid_version(const char *version);

/* Returns non-zero if `name` is a valid cookie name (RFC 6265 token) */
int baibulo_is_valid_cookie_name(const char *name);

/*
 * Turns the request URI into a path relative to the storage root
 * (without leading '/'). If `strip_prefix` is not NULL it is removed from the
 * beginning of the URI first (it must match a whole path segment).
 * Rejects empty, "." and ".." segments.
 */
baibulo_path_status baibulo_resource_path(apr_pool_t *p, const char *uri,
                                          const char *strip_prefix,
                                          const char **relative_path);

/*
 * Safely joins `root`, `relative_path` and (optionally) `version` into an
 * absolute file name that is guaranteed to stay below `root`.
 * Pass version = NULL to get the logical resource name (used for MIME lookup).
 * Returns NULL if the resulting path would escape `root`.
 */
const char *baibulo_file_path(apr_pool_t *p, const char *root,
                              const char *relative_path, const char *version);

/*
 * Formats the value of the Set-Cookie header carrying the version.
 * `path` may be NULL in which case no Path attribute is emitted.
 */
const char *baibulo_version_cookie(apr_pool_t *p, const char *cookie_name,
                                   const char *version, const char *path);

#endif /* BAIBULO_CORE_H */
