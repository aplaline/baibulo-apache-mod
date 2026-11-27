/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Static version extractor always returning the same version - "release"
 * by default (ReleaseVersionExtractor, configurable with BaibuloDefaultVersion).
 */
#ifndef BAIBULO_DEFAULT_VERSION_EXTRACTOR_H
#define BAIBULO_DEFAULT_VERSION_EXTRACTOR_H

#include "version_extractor.h"

#define BAIBULO_DEFAULT_VERSION "release"

/* `version` must outlive the extractor */
baibulo_version_extractor baibulo_default_version_extractor(const char *version);

#endif
