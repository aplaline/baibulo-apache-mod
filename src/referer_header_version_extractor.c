/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 */
#include "referer_header_version_extractor.h"
#include "query_string_version_extractor.h"

#include <apr_uri.h>

static const char *extract(const baibulo_version_extractor *self, apr_pool_t *p,
                           const baibulo_request_info *request)
{
    apr_uri_t referer;
    (void)self;

    if (request->referer_header == NULL || *request->referer_header == '\0') {
        return NULL;
    }
    if (apr_uri_parse(p, request->referer_header, &referer) != APR_SUCCESS) {
        return NULL;
    }
    return baibulo_version_from_query_string(p, referer.query);
}

baibulo_version_extractor baibulo_referer_header_version_extractor(void)
{
    baibulo_version_extractor result = { extract, NULL };
    return result;
}
