/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Version extractor retrieving version information from the "Version"
 * header (VersionHeaderVersionExtractor).
 */
#ifndef BAIBULO_VERSION_HEADER_VERSION_EXTRACTOR_H
#define BAIBULO_VERSION_HEADER_VERSION_EXTRACTOR_H

#include "version_extractor.h"

#define BAIBULO_VERSION_HEADER_NAME "Version"

baibulo_version_extractor baibulo_version_header_version_extractor(void);

#endif
