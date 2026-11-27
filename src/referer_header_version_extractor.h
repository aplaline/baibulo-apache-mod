/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Version extractor retrieving version information from the "version"
 * query string parameter of the "Referer" header (RefererHeaderVersionExtractor).
 */
#ifndef BAIBULO_REFERER_HEADER_VERSION_EXTRACTOR_H
#define BAIBULO_REFERER_HEADER_VERSION_EXTRACTOR_H

#include "version_extractor.h"

#define BAIBULO_REFERER_HEADER_NAME "Referer"

baibulo_version_extractor baibulo_referer_header_version_extractor(void);

#endif
