/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 */
#include "version_header_version_extractor.h"

static const char *extract(const baibulo_version_extractor *self, apr_pool_t *p,
                           const baibulo_request_info *request)
{
    const char *version = request->version_header;
    (void)self;
    (void)p;
    return (version != NULL && *version != '\0') ? version : NULL;
}

baibulo_version_extractor baibulo_version_header_version_extractor(void)
{
    baibulo_version_extractor result = { extract, NULL };
    return result;
}
