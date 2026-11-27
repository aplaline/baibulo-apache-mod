/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 */
#include "query_string_version_extractor.h"
#include "query_string.h"

const char *baibulo_version_from_query_string(apr_pool_t *p, const char *query_string)
{
    const char *version = baibulo_query_string_get(p, query_string, BAIBULO_VERSION_PARAM_NAME);
    return (version != NULL && *version != '\0') ? version : NULL;
}

static const char *extract(const baibulo_version_extractor *self, apr_pool_t *p,
                           const baibulo_request_info *request)
{
    (void)self;
    return baibulo_version_from_query_string(p, request->query_string);
}

baibulo_version_extractor baibulo_query_string_version_extractor(void)
{
    baibulo_version_extractor result = { extract, NULL };
    return result;
}
