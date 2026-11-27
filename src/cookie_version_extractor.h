/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Version extractor retrieving information from the version cookie
 * (CookieVersionExtractor).
 */
#ifndef BAIBULO_COOKIE_VERSION_EXTRACTOR_H
#define BAIBULO_COOKIE_VERSION_EXTRACTOR_H

#include "version_extractor.h"

#define BAIBULO_DEFAULT_COOKIE_NAME "__version"

/* `cookie_name` must outlive the extractor */
baibulo_version_extractor baibulo_cookie_version_extractor(const char *cookie_name);

/*
 * Formats the value of the Set-Cookie header carrying the version.
 * `path` may be NULL in which case no Path attribute is emitted.
 */
const char *baibulo_version_cookie(apr_pool_t *p, const char *cookie_name,
                                   const char *version, const char *path);

/* Returns non-zero if `name` is a valid cookie name (RFC 6265 token) */
int baibulo_is_valid_cookie_name(const char *name);

#endif
