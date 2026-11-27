/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 */
#include "compound_version_extractor.h"

#include <string.h>

typedef struct {
    const baibulo_version_extractor *extractors;
    int count;
} compound_data;

static const char *extract(const baibulo_version_extractor *self, apr_pool_t *p,
                           const baibulo_request_info *request)
{
    const compound_data *data = self->data;
    int i;

    for (i = 0; i < data->count; i++) {
        const char *version = baibulo_extract_version(&data->extractors[i], p, request);
        if (version != NULL) {
            return version;
        }
    }
    return NULL;
}

baibulo_version_extractor baibulo_compound_version_extractor(
    apr_pool_t *p, const baibulo_version_extractor *extractors, int count)
{
    compound_data *data = apr_palloc(p, sizeof(*data));
    baibulo_version_extractor *copy = apr_palloc(p, sizeof(*copy) * (apr_size_t)count);
    baibulo_version_extractor result;

    if (count > 0) {
        memcpy(copy, extractors, sizeof(*copy) * (apr_size_t)count);
    }
    data->extractors = copy;
    data->count = count;

    result.extract = extract;
    result.data = data;
    return result;
}
