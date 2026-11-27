/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 */
#include "config.h"
#include "storage.h"

#include <apr_strings.h>

#define UNSET (-1)

void *baibulo_create_dir_config(apr_pool_t *p, char *dir)
{
    baibulo_config *conf = apr_pcalloc(p, sizeof(*conf));
    (void)dir;
    conf->upload_enabled = UNSET;
    conf->vary = UNSET;
    return conf;
}

void *baibulo_merge_dir_config(apr_pool_t *p, void *base_, void *add_)
{
    const baibulo_config *base = base_, *add = add_;
    baibulo_config *conf = apr_pcalloc(p, sizeof(*conf));

    conf->root = add->root ? add->root : base->root;
    conf->upload_enabled = add->upload_enabled != UNSET ? add->upload_enabled
                                                        : base->upload_enabled;
    conf->strip_prefix_set = add->strip_prefix_set || base->strip_prefix_set;
    conf->strip_prefix = add->strip_prefix_set ? add->strip_prefix : base->strip_prefix;
    conf->default_version = add->default_version ? add->default_version
                                                 : base->default_version;
    conf->cookie_name = add->cookie_name ? add->cookie_name : base->cookie_name;
    conf->cookie_path_set = add->cookie_path_set || base->cookie_path_set;
    conf->cookie_path = add->cookie_path_set ? add->cookie_path : base->cookie_path;
    conf->vary = add->vary != UNSET ? add->vary : base->vary;
    return conf;
}

static const char *set_root(cmd_parms *cmd, void *conf_, const char *arg)
{
    baibulo_config *conf = conf_;
    char *root = NULL;

    if (arg[0] != '/' || apr_filepath_merge(&root, NULL, arg, 0, cmd->pool) != APR_SUCCESS) {
        return apr_pstrcat(cmd->pool, "BaibuloRoot must be an absolute path: ", arg, NULL);
    }
    conf->root = root;
    return NULL;
}

static const char *set_upload_enabled(cmd_parms *cmd, void *conf, int flag)
{
    (void)cmd;
    ((baibulo_config *)conf)->upload_enabled = flag;
    return NULL;
}

static const char *set_strip_prefix(cmd_parms *cmd, void *conf_, const char *arg)
{
    baibulo_config *conf = conf_;

    if (strcasecmp(arg, "none") == 0) {
        conf->strip_prefix = NULL;
    }
    else if (arg[0] != '/') {
        return apr_pstrcat(cmd->pool, "BaibuloStripPrefix must start with '/': ", arg, NULL);
    }
    else {
        conf->strip_prefix = arg;
    }
    conf->strip_prefix_set = 1;
    return NULL;
}

static const char *set_default_version(cmd_parms *cmd, void *conf, const char *arg)
{
    if (!baibulo_is_valid_version(arg)) {
        return apr_pstrcat(cmd->pool, "BaibuloDefaultVersion is not a valid version name "
                           "(allowed: [A-Za-z0-9._-], max 128 chars, not starting with '.'): ",
                           arg, NULL);
    }
    ((baibulo_config *)conf)->default_version = arg;
    return NULL;
}

static const char *set_cookie_name(cmd_parms *cmd, void *conf, const char *arg)
{
    if (!baibulo_is_valid_cookie_name(arg)) {
        return apr_pstrcat(cmd->pool, "BaibuloCookieName is not a valid cookie name: ",
                           arg, NULL);
    }
    ((baibulo_config *)conf)->cookie_name = arg;
    return NULL;
}

static const char *set_cookie_path(cmd_parms *cmd, void *conf_, const char *arg)
{
    baibulo_config *conf = conf_;

    if (strcasecmp(arg, "none") == 0) {
        conf->cookie_path = NULL;
    }
    else if (arg[0] != '/' || strpbrk(arg, ";, \t") != NULL) {
        return apr_pstrcat(cmd->pool, "BaibuloCookiePath must be 'none' or a path starting "
                           "with '/' (no ';', ',' or whitespace): ", arg, NULL);
    }
    else {
        conf->cookie_path = arg;
    }
    conf->cookie_path_set = 1;
    return NULL;
}

static const char *set_vary(cmd_parms *cmd, void *conf, int flag)
{
    (void)cmd;
    ((baibulo_config *)conf)->vary = flag;
    return NULL;
}

const command_rec baibulo_directives[] = {
    AP_INIT_TAKE1("BaibuloRoot", set_root, NULL, OR_FILEINFO | ACCESS_CONF,
                  "Absolute path of the folder all versioned files are stored in"),
    AP_INIT_FLAG("BaibuloUploadEnabled", set_upload_enabled, NULL, OR_FILEINFO | ACCESS_CONF,
                 "Allow uploading content with PUT/POST (default Off)"),
    AP_INIT_TAKE1("BaibuloStripPrefix", set_strip_prefix, NULL, OR_FILEINFO | ACCESS_CONF,
                  "URL prefix removed from the request path before mapping it to "
                  "the storage (default none)"),
    AP_INIT_TAKE1("BaibuloDefaultVersion", set_default_version, NULL, OR_FILEINFO | ACCESS_CONF,
                  "Version served when the request does not specify one (default 'release')"),
    AP_INIT_TAKE1("BaibuloCookieName", set_cookie_name, NULL, OR_FILEINFO | ACCESS_CONF,
                  "Name of the cookie carrying the version (default '__version')"),
    AP_INIT_TAKE1("BaibuloCookiePath", set_cookie_path, NULL, OR_FILEINFO | ACCESS_CONF,
                  "Path attribute of the version cookie or 'none' (default none)"),
    AP_INIT_FLAG("BaibuloVary", set_vary, NULL, OR_FILEINFO | ACCESS_CONF,
                 "Send 'Vary: " BAIBULO_VARY "' on retrieval (default On)"),
    { NULL }
};
