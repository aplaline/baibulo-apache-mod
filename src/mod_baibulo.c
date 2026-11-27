/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 *
 * Module entry point: registers the "baibulo" handler and dispatches requests
 * by method (the doGet/doPut/doPost of the StaticContentManager servlet).
 *
 *   <Location /assets>
 *       SetHandler baibulo
 *       BaibuloRoot /var/lib/baibulo
 *       BaibuloUploadEnabled Off
 *   </Location>
 */
#include "httpd.h"
#include "http_config.h"
#include "http_log.h"
#include "http_protocol.h"
#include "http_request.h"
#include "mod_core.h"

#include "config.h"
#include "static_content_manager.h"

#define BAIBULO_HANDLER "baibulo"

static int baibulo_handler(request_rec *r)
{
    const baibulo_config *conf;

    if (r->handler == NULL || strcmp(r->handler, BAIBULO_HANDLER) != 0) {
        return DECLINED;
    }

    conf = baibulo_get_config(r);

    r->allowed |= (AP_METHOD_BIT << M_GET) | (AP_METHOD_BIT << M_PUT)
                | (AP_METHOD_BIT << M_POST) | (AP_METHOD_BIT << M_OPTIONS);
    ap_allow_methods(r, REPLACE_ALLOW, "GET", "HEAD", "PUT", "POST", "OPTIONS", NULL);

    if (conf->root == NULL) {
        ap_log_rerror(APLOG_MARK, APLOG_ERR, 0, r,
                      "SetHandler baibulo used without BaibuloRoot for %s", r->uri);
        return HTTP_INTERNAL_SERVER_ERROR;
    }

    switch (r->method_number) {
    case M_GET:              /* also HEAD */
        return baibulo_retrieve(r, conf);
    case M_PUT:
    case M_POST:
        return baibulo_store(r, conf);
    case M_OPTIONS:
        return ap_send_http_options(r);
    default:
        return HTTP_METHOD_NOT_ALLOWED;
    }
}

static void register_hooks(apr_pool_t *p)
{
    (void)p;
    ap_hook_handler(baibulo_handler, NULL, NULL, APR_HOOK_MIDDLE);
}

AP_DECLARE_MODULE(baibulo) = {
    STANDARD20_MODULE_STUFF,
    baibulo_create_dir_config,
    baibulo_merge_dir_config,
    NULL,
    NULL,
    baibulo_directives,
    register_hooks,
    0
};
