/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Version extractor interface (VersionExtractor in baibulo-java).
 */
#ifndef BAIBULO_VERSION_EXTRACTOR_H
#define BAIBULO_VERSION_EXTRACTOR_H

#include <apr_pools.h>

/* Parts of the HTTP request the extractors work on (any field may be NULL) */
typedef struct {
    const char *query_string;    /* raw (still URL-encoded) query string, without '?' */
    const char *version_header;  /* value of the "Version" header */
    const char *referer_header;  /* value of the "Referer" header */
    const char *cookie_header;   /* value of the "Cookie" header(s), joined with "; " */
} baibulo_request_info;

typedef struct baibulo_version_extractor baibulo_version_extractor;

/* Returns the version found in the request or NULL if there is none */
typedef const char *(*baibulo_extract_version_fn)(const baibulo_version_extractor *self,
                                                  apr_pool_t *p,
                                                  const baibulo_request_info *request);

struct baibulo_version_extractor {
    baibulo_extract_version_fn extract;
    const void *data;            /* extractor specific state */
};

static inline const char *baibulo_extract_version(const baibulo_version_extractor *extractor,
                                                  apr_pool_t *p,
                                                  const baibulo_request_info *request)
{
    return extractor->extract(extractor, p, request);
}

#endif
