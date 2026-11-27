/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 */
#include "default_version_extractor.h"

static const char *extract(const baibulo_version_extractor *self, apr_pool_t *p,
                           const baibulo_request_info *request)
{
    (void)p;
    (void)request;
    return self->data;
}

baibulo_version_extractor baibulo_default_version_extractor(const char *version)
{
    baibulo_version_extractor result = { extract, version };
    return result;
}
