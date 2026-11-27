/*
 * Baibulo - versioned static content server (Apache httpd module)
 *
 * Port of com.aplaline.baibulo.StaticContentManager (baibulo-java).
 *
 *   <Location /assets>
 *       SetHandler baibulo
 *       BaibuloRoot /var/lib/baibulo
 *       BaibuloUploadEnabled Off
 *   </Location>
 *
 * Licensed under the Apache License, Version 2.0
 */
#include "httpd.h"
#include "http_config.h"
#include "http_core.h"
#include "http_log.h"
#include "http_protocol.h"
#include "http_request.h"
#include "mod_core.h"
#include "util_filter.h"

#include <apr_strings.h>
#include <apr_file_io.h>
#include <apr_file_info.h>
#include <apr_buckets.h>

#include <errno.h>

#include "baibulo_core.h"

#define BAIBULO_HANDLER "baibulo"
#define BAIBULO_VARY    "Version, Cookie, Referer"

module AP_MODULE_DECLARE_DATA baibulo_module;

/* ------------------------------------------------------------------------ */
/* Configuration                                                            */
/* ------------------------------------------------------------------------ */

#define UNSET (-1)

typedef struct {
    const char *root;
    int upload_enabled;          /* UNSET / 0 / 1 */
    const char *strip_prefix;
    int strip_prefix_set;
    const char *default_version;
    const char *cookie_name;
    const char *cookie_path;     /* NULL = no Path attribute */
    int cookie_path_set;
    int vary;                    /* UNSET / 0 / 1 */
} baibulo_dir_conf;

static void *create_dir_conf(apr_pool_t *p, char *dir)
{
    baibulo_dir_conf *conf = apr_pcalloc(p, sizeof(*conf));
    (void)dir;
    conf->upload_enabled = UNSET;
    conf->vary = UNSET;
    return conf;
}

static void *merge_dir_conf(apr_pool_t *p, void *base_, void *add_)
{
    baibulo_dir_conf *base = base_, *add = add_;
    baibulo_dir_conf *conf = apr_pcalloc(p, sizeof(*conf));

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
    baibulo_dir_conf *conf = conf_;
    char *root = NULL;

    if (arg[0] != '/'
        || apr_filepath_merge(&root, NULL, arg, 0, cmd->pool) != APR_SUCCESS) {
        return apr_pstrcat(cmd->pool, "BaibuloRoot must be an absolute path: ", arg, NULL);
    }
    conf->root = root;
    return NULL;
}

static const char *set_upload_enabled(cmd_parms *cmd, void *conf_, int flag)
{
    (void)cmd;
    ((baibulo_dir_conf *)conf_)->upload_enabled = flag;
    return NULL;
}

static const char *set_strip_prefix(cmd_parms *cmd, void *conf_, const char *arg)
{
    baibulo_dir_conf *conf = conf_;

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

static const char *set_default_version(cmd_parms *cmd, void *conf_, const char *arg)
{
    if (!baibulo_is_valid_version(arg)) {
        return apr_pstrcat(cmd->pool, "BaibuloDefaultVersion is not a valid version name "
                           "(allowed: [A-Za-z0-9._-], max 128 chars, not starting with '.'): ",
                           arg, NULL);
    }
    ((baibulo_dir_conf *)conf_)->default_version = arg;
    return NULL;
}

static const char *set_cookie_name(cmd_parms *cmd, void *conf_, const char *arg)
{
    if (!baibulo_is_valid_cookie_name(arg)) {
        return apr_pstrcat(cmd->pool, "BaibuloCookieName is not a valid cookie name: ",
                           arg, NULL);
    }
    ((baibulo_dir_conf *)conf_)->cookie_name = arg;
    return NULL;
}

static const char *set_cookie_path(cmd_parms *cmd, void *conf_, const char *arg)
{
    baibulo_dir_conf *conf = conf_;

    if (strcasecmp(arg, "none") == 0) {
        conf->cookie_path = NULL;
    }
    else if (arg[0] != '/' || ap_strchr_c(arg, ';') || ap_strchr_c(arg, ',')
             || ap_strchr_c(arg, ' ')) {
        return apr_pstrcat(cmd->pool, "BaibuloCookiePath must be 'none' or a path starting "
                           "with '/' (no ';', ',' or spaces): ", arg, NULL);
    }
    else {
        conf->cookie_path = arg;
    }
    conf->cookie_path_set = 1;
    return NULL;
}

static const char *set_vary(cmd_parms *cmd, void *conf_, int flag)
{
    (void)cmd;
    ((baibulo_dir_conf *)conf_)->vary = flag;
    return NULL;
}

static const command_rec baibulo_cmds[] = {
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

/* effective values */
#define CONF_UPLOAD_ENABLED(c)  ((c)->upload_enabled == 1)
#define CONF_DEFAULT_VERSION(c) ((c)->default_version ? (c)->default_version : BAIBULO_DEFAULT_VERSION)
#define CONF_COOKIE_NAME(c)     ((c)->cookie_name ? (c)->cookie_name : BAIBULO_DEFAULT_COOKIE_NAME)
#define CONF_VARY(c)            ((c)->vary != 0)

/* ------------------------------------------------------------------------ */
/* Request helpers                                                          */
/* ------------------------------------------------------------------------ */

typedef struct {
    apr_pool_t *pool;
    const char *joined;
} cookie_join_ctx;

static int join_cookie_header(void *ctx_, const char *key, const char *value)
{
    cookie_join_ctx *ctx = ctx_;
    (void)key;
    ctx->joined = ctx->joined ? apr_pstrcat(ctx->pool, ctx->joined, "; ", value, NULL) : value;
    return 1;
}

static void collect_request_info(request_rec *r, baibulo_request_info *info)
{
    cookie_join_ctx ctx = { r->pool, NULL };

    apr_table_do(join_cookie_header, &ctx, r->headers_in, "Cookie", NULL);

    info->query_string = r->args;
    info->version_header = apr_table_get(r->headers_in, BAIBULO_VERSION_HEADER_NAME);
    info->referer_header = apr_table_get(r->headers_in, BAIBULO_REFERER_HEADER_NAME);
    info->cookie_header = ctx.joined;
}

/* Sends a plain-text status message (mirrors sendStatusAndMessage in Java) */
static int send_message(request_rec *r, int status, const char *message)
{
    ap_log_rerror(APLOG_MARK, APLOG_INFO, 0, r, "%s", message);
    r->status = status;
    ap_set_content_type(r, "text/plain; charset=utf-8");
    ap_rputs(message, r);
    ap_rputs("\n", r);
    return OK;
}

/*
 * Maps the request URI to a path relative to the storage root.
 * Returns OK or an HTTP error status.
 */
static int resolve_resource(request_rec *r, const baibulo_dir_conf *conf, const char **rel)
{
    switch (baibulo_resource_path(r->pool, r->uri, conf->strip_prefix, rel)) {
    case BAIBULO_PATH_OK:
        return OK;
    case BAIBULO_PATH_EMPTY:
    case BAIBULO_PATH_NO_PREFIX:
        return HTTP_NOT_FOUND;
    case BAIBULO_PATH_INVALID:
    default:
        ap_log_rerror(APLOG_MARK, APLOG_WARNING, 0, r,
                      "Rejecting invalid resource path %s", r->uri);
        return HTTP_BAD_REQUEST;
    }
}

/*
 * Determines the Content-Type from the logical resource name (not the version
 * file) by running the type_checker hooks (mod_mime) against it.
 */
static void set_content_type_from_name(request_rec *r, const char *logical_name,
                                       const apr_finfo_t *finfo)
{
    char *saved_filename = r->filename;
    apr_finfo_t saved_finfo = r->finfo;

    r->filename = apr_pstrdup(r->pool, logical_name);
    r->finfo = *finfo;
    r->content_type = NULL;
    ap_run_type_checker(r);

    r->filename = saved_filename;
    r->finfo = saved_finfo;
}

/* ------------------------------------------------------------------------ */
/* Retrieval                                                                */
/* ------------------------------------------------------------------------ */

static int retrieve(request_rec *r, const baibulo_dir_conf *conf)
{
    baibulo_request_info info;
    const char *rel, *version, *file, *logical;
    apr_finfo_t finfo;
    apr_file_t *fd;
    apr_bucket_brigade *bb;
    apr_status_t rv;
    int status;

    if (CONF_VARY(conf)) {
        apr_table_mergen(r->err_headers_out, "Vary", BAIBULO_VARY);
    }

    if ((status = resolve_resource(r, conf, &rel)) != OK) {
        return status;
    }

    collect_request_info(r, &info);
    version = baibulo_get_version(r->pool, &info, CONF_COOKIE_NAME(conf),
                                  CONF_DEFAULT_VERSION(conf));
    if (!baibulo_is_valid_version(version)) {
        return send_message(r, HTTP_BAD_REQUEST,
                            apr_pstrcat(r->pool, "Invalid version name for resource ",
                                        r->uri, NULL));
    }

    file = baibulo_file_path(r->pool, conf->root, rel, version);
    logical = baibulo_file_path(r->pool, conf->root, rel, NULL);
    if (file == NULL || logical == NULL) {
        return HTTP_BAD_REQUEST;
    }

    ap_log_rerror(APLOG_MARK, APLOG_INFO, 0, r, "Retrieving %s in version %s", r->uri, version);

    rv = apr_stat(&finfo, file, APR_FINFO_NORM, r->pool);
    if (rv != APR_SUCCESS || finfo.filetype != APR_REG) {
        return send_message(r, HTTP_NOT_FOUND,
                            apr_pstrcat(r->pool, "Resource ", r->uri,
                                        " not found in version ", version, NULL));
    }

    rv = apr_file_open(&fd, file, APR_FOPEN_READ | APR_FOPEN_BINARY
                       | APR_FOPEN_SENDFILE_ENABLED, APR_OS_DEFAULT, r->pool);
    if (rv != APR_SUCCESS) {
        ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Unable to open %s", file);
        return HTTP_FORBIDDEN;
    }

    apr_table_addn(r->err_headers_out, "Set-Cookie",
                   baibulo_version_cookie(r->pool, CONF_COOKIE_NAME(conf), version,
                                          conf->cookie_path));

    set_content_type_from_name(r, logical, &finfo);

    r->filename = apr_pstrdup(r->pool, file);
    r->finfo = finfo;
    ap_update_mtime(r, finfo.mtime);
    ap_set_last_modified(r);
    ap_set_etag(r);
    ap_set_content_length(r, finfo.size);

    if ((status = ap_meets_conditions(r)) != OK) {
        apr_file_close(fd);
        return status;
    }

    bb = apr_brigade_create(r->pool, r->connection->bucket_alloc);
    apr_brigade_insert_file(bb, fd, 0, finfo.size, r->pool);
    APR_BRIGADE_INSERT_TAIL(bb, apr_bucket_eos_create(r->connection->bucket_alloc));

    return ap_pass_brigade_fchk(r, bb, "mod_baibulo: unable to send %s", file);
}

/* ------------------------------------------------------------------------ */
/* Upload                                                                   */
/* ------------------------------------------------------------------------ */

static int status_for_fs_error(apr_status_t rv)
{
    if (APR_STATUS_IS_ENOTDIR(rv) || APR_STATUS_IS_EEXIST(rv)
        || rv == APR_FROM_OS_ERROR(EISDIR)) {
        /* resource name collides with an existing version file or folder */
        return HTTP_CONFLICT;
    }
    if (APR_STATUS_IS_EACCES(rv)) {
        return HTTP_FORBIDDEN;
    }
    return HTTP_INTERNAL_SERVER_ERROR;
}

/* Streams the request body into `fd`. Returns OK or an HTTP error status. */
static int read_body_to_file(request_rec *r, apr_file_t *fd, const char *tmp_name)
{
    apr_bucket_brigade *bb = apr_brigade_create(r->pool, r->connection->bucket_alloc);
    int seen_eos = 0;
    apr_status_t rv;

    do {
        apr_bucket *b;

        rv = ap_get_brigade(r->input_filters, bb, AP_MODE_READBYTES,
                            APR_BLOCK_READ, HUGE_STRING_LEN);
        if (rv != APR_SUCCESS) {
            ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Error reading request body");
            return ap_map_http_request_error(rv, HTTP_BAD_REQUEST);
        }

        for (b = APR_BRIGADE_FIRST(bb); b != APR_BRIGADE_SENTINEL(bb); b = APR_BUCKET_NEXT(b)) {
            const char *data;
            apr_size_t len;

            if (APR_BUCKET_IS_EOS(b)) {
                seen_eos = 1;
                break;
            }
            if (APR_BUCKET_IS_METADATA(b)) {
                continue;
            }
            rv = apr_bucket_read(b, &data, &len, APR_BLOCK_READ);
            if (rv != APR_SUCCESS) {
                ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Error reading request body");
                return HTTP_BAD_REQUEST;
            }
            rv = apr_file_write_full(fd, data, len, NULL);
            if (rv != APR_SUCCESS) {
                ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Error writing %s", tmp_name);
                return HTTP_INTERNAL_SERVER_ERROR;
            }
        }
        apr_brigade_cleanup(bb);
    } while (!seen_eos);

    return OK;
}

static int store(request_rec *r, const baibulo_dir_conf *conf)
{
    baibulo_request_info info;
    const char *rel, *version, *file;
    char *dir, *tmp_name, *slash;
    apr_file_t *fd;
    apr_finfo_t finfo;
    apr_status_t rv;
    int status;

    if (!CONF_UPLOAD_ENABLED(conf)) {
        ap_discard_request_body(r);
        return send_message(r, HTTP_FORBIDDEN, "Upload disabled");
    }

    if ((status = resolve_resource(r, conf, &rel)) != OK) {
        ap_discard_request_body(r);
        return status;
    }

    collect_request_info(r, &info);
    version = baibulo_put_version(r->pool, &info);
    if (version == NULL) {
        ap_discard_request_body(r);
        return send_message(r, HTTP_BAD_REQUEST, "No version information found");
    }
    if (!baibulo_is_valid_version(version)) {
        ap_discard_request_body(r);
        return send_message(r, HTTP_BAD_REQUEST,
                            "Invalid version name (allowed: [A-Za-z0-9._-], "
                            "max 128 chars, not starting with '.')");
    }

    file = baibulo_file_path(r->pool, conf->root, rel, version);
    if (file == NULL) {
        ap_discard_request_body(r);
        return HTTP_BAD_REQUEST;
    }

    ap_log_rerror(APLOG_MARK, APLOG_INFO, 0, r, "Storing %s in %s", r->uri, file);

    dir = apr_pstrdup(r->pool, file);
    slash = strrchr(dir, '/');
    *slash = '\0';

    rv = apr_dir_make_recursive(dir, APR_OS_DEFAULT, r->pool);
    if (rv == APR_SUCCESS
        && (rv = apr_stat(&finfo, dir, APR_FINFO_TYPE, r->pool)) == APR_SUCCESS
        && finfo.filetype != APR_DIR) {
        rv = APR_ENOTDIR;
    }
    if (rv != APR_SUCCESS) {
        ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Unable to create folder %s", dir);
        ap_discard_request_body(r);
        return status_for_fs_error(rv);
    }

    /* write to a temporary file first, then atomically rename it into place */
    tmp_name = apr_pstrcat(r->pool, dir, "/.baibulo-XXXXXX", NULL);
    rv = apr_file_mktemp(&fd, tmp_name, APR_FOPEN_CREATE | APR_FOPEN_WRITE
                         | APR_FOPEN_EXCL | APR_FOPEN_BINARY, r->pool);
    if (rv != APR_SUCCESS) {
        ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Unable to create temp file in %s", dir);
        ap_discard_request_body(r);
        return status_for_fs_error(rv);
    }

    status = read_body_to_file(r, fd, tmp_name);
    rv = apr_file_close(fd);
    if (status == OK && rv != APR_SUCCESS) {
        ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Error closing %s", tmp_name);
        status = HTTP_INTERNAL_SERVER_ERROR;
    }
    if (status == OK) {
        apr_file_perms_set(tmp_name, APR_FPROT_UREAD | APR_FPROT_UWRITE
                           | APR_FPROT_GREAD | APR_FPROT_WREAD);
        rv = apr_file_rename(tmp_name, file, r->pool);
        if (rv != APR_SUCCESS) {
            ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Unable to rename %s to %s",
                          tmp_name, file);
            status = status_for_fs_error(rv);
        }
    }
    if (status != OK) {
        apr_file_remove(tmp_name, r->pool);
        return status;
    }

    return send_message(r, HTTP_CREATED,
                        apr_pstrcat(r->pool, "Resource ", r->uri,
                                    " created in version ", version, NULL));
}

/* ------------------------------------------------------------------------ */
/* Handler                                                                  */
/* ------------------------------------------------------------------------ */

static int baibulo_handler(request_rec *r)
{
    baibulo_dir_conf *conf;

    if (r->handler == NULL || strcmp(r->handler, BAIBULO_HANDLER) != 0) {
        return DECLINED;
    }

    conf = ap_get_module_config(r->per_dir_config, &baibulo_module);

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
        return retrieve(r, conf);
    case M_PUT:
    case M_POST:
        return store(r, conf);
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
    create_dir_conf,
    merge_dir_conf,
    NULL,
    NULL,
    baibulo_cmds,
    register_hooks,
    0
};
