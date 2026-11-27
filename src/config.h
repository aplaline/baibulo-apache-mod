/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Per-directory configuration and the Baibulo* directives
 * (the servlet init-params in baibulo-java).
 */
#ifndef BAIBULO_CONFIG_H
#define BAIBULO_CONFIG_H

#include "httpd.h"
#include "http_config.h"

#include "cookie_version_extractor.h"
#include "default_version_extractor.h"

#define BAIBULO_VARY "Version, Cookie, Referer"

extern module AP_MODULE_DECLARE_DATA baibulo_module;

typedef struct {
    const char *root;            /* BaibuloRoot (required) */
    int upload_enabled;          /* BaibuloUploadEnabled: -1 unset, 0, 1 */
    const char *strip_prefix;    /* BaibuloStripPrefix: NULL = none */
    int strip_prefix_set;
    const char *default_version; /* BaibuloDefaultVersion */
    const char *cookie_name;     /* BaibuloCookieName */
    const char *cookie_path;     /* BaibuloCookiePath: NULL = no Path attribute */
    int cookie_path_set;
    int vary;                    /* BaibuloVary: -1 unset, 0, 1 */
} baibulo_config;

extern const command_rec baibulo_directives[];

void *baibulo_create_dir_config(apr_pool_t *p, char *dir);
void *baibulo_merge_dir_config(apr_pool_t *p, void *base, void *add);

static inline const baibulo_config *baibulo_get_config(const request_rec *r)
{
    return ap_get_module_config(r->per_dir_config, &baibulo_module);
}

/* Effective values (defaults applied) */

static inline int baibulo_upload_enabled(const baibulo_config *conf)
{
    return conf->upload_enabled == 1;
}

static inline const char *baibulo_default_version(const baibulo_config *conf)
{
    return conf->default_version ? conf->default_version : BAIBULO_DEFAULT_VERSION;
}

static inline const char *baibulo_cookie_name(const baibulo_config *conf)
{
    return conf->cookie_name ? conf->cookie_name : BAIBULO_DEFAULT_COOKIE_NAME;
}

static inline int baibulo_vary_enabled(const baibulo_config *conf)
{
    return conf->vary != 0;
}

#endif
