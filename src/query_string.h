/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Utility to access query string parameters (QueryString).
 */
#ifndef BAIBULO_QUERY_STRING_H
#define BAIBULO_QUERY_STRING_H

#include <apr_pools.h>

/*
 * Returns the URL-decoded value of the first occurrence of parameter `name`
 * in the raw query string `qs` (may be NULL), or NULL if not present.
 */
const char *baibulo_query_string_get(apr_pool_t *p, const char *qs, const char *name);

#endif
