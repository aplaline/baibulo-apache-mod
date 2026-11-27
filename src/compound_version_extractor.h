/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Version extractor that delegates in chain to other version extractors
 * and returns the first found version (CompoundVersionExtractor).
 */
#ifndef BAIBULO_COMPOUND_VERSION_EXTRACTOR_H
#define BAIBULO_COMPOUND_VERSION_EXTRACTOR_H

#include "version_extractor.h"

/* `extractors` is copied into `p`, so it may live on the caller's stack */
baibulo_version_extractor baibulo_compound_version_extractor(
    apr_pool_t *p, const baibulo_version_extractor *extractors, int count);

#endif
