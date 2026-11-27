/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Version extractor retrieving version information from the "version"
 * query string parameter (QueryStringVersionExtractor).
 */
#ifndef BAIBULO_QUERY_STRING_VERSION_EXTRACTOR_H
#define BAIBULO_QUERY_STRING_VERSION_EXTRACTOR_H

#include "version_extractor.h"

#define BAIBULO_VERSION_PARAM_NAME "version"

baibulo_version_extractor baibulo_query_string_version_extractor(void);

/* Shared with the Referer extractor: "version" parameter of a raw query string */
const char *baibulo_version_from_query_string(apr_pool_t *p, const char *query_string);

#endif
