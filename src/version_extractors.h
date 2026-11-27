/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * The extractor chains used for retrieval and upload
 * (GET_VERSION_EXTRACTOR / PUT_VERSION_EXTRACTOR in StaticContentManager).
 */
#ifndef BAIBULO_VERSION_EXTRACTORS_H
#define BAIBULO_VERSION_EXTRACTORS_H

#include "version_extractor.h"

/*
 * Retrieval: query string, "Version" header, Referer's query string,
 * cookie `cookie_name`, `default_version` - in that order.
 */
baibulo_version_extractor baibulo_get_version_extractor(apr_pool_t *p,
                                                        const char *cookie_name,
                                                        const char *default_version);

/*
 * Upload: query string, "Version" header - in that order.
 * Yields NULL when neither is present (the Java ErrorVersionExtractor threw
 * an exception at that point; the caller answers 400 Bad Request instead).
 */
baibulo_version_extractor baibulo_put_version_extractor(apr_pool_t *p);

#endif
