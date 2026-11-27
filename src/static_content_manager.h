/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Retrieval and upload of versioned content (StaticContentManager).
 * Both functions return an HTTP status / OK as expected from a handler.
 */
#ifndef BAIBULO_STATIC_CONTENT_MANAGER_H
#define BAIBULO_STATIC_CONTENT_MANAGER_H

#include "httpd.h"

#include "config.h"

/* GET / HEAD */
int baibulo_retrieve(request_rec *r, const baibulo_config *conf);

/* PUT / POST */
int baibulo_store(request_rec *r, const baibulo_config *conf);

#endif
