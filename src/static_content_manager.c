/*
 * Baibulo - versioned static content server (Apache httpd module)
 * Licensed under the Apache License, Version 2.0
 */
#include "static_content_manager.h"
#include "storage.h"
#include "version_extractors.h"
#include "version_header_version_extractor.h"
#include "referer_header_version_extractor.h"
#include "cookie_version_extractor.h"

#include "http_log.h"
#include "http_protocol.h"
#include "http_request.h"
#include "util_filter.h"

#include <errno.h>

#include <apr_strings.h>
#include <apr_file_io.h>
#include <apr_file_info.h>
#include <apr_buckets.h>

APLOG_USE_MODULE(baibulo);

#define INVALID_VERSION_MESSAGE \
    "Invalid version name (allowed: [A-Za-z0-9._-], max 128 chars, not starting with '.')"

/* ------------------------------------------------------------------------ */
/* Helpers                                                                  */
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

static baibulo_request_info request_info(request_rec *r)
{
    baibulo_request_info info;
    cookie_join_ctx cookies = { r->pool, NULL };

    apr_table_do(join_cookie_header, &cookies, r->headers_in, "Cookie", NULL);

    info.query_string = r->args;
    info.version_header = apr_table_get(r->headers_in, BAIBULO_VERSION_HEADER_NAME);
    info.referer_header = apr_table_get(r->headers_in, BAIBULO_REFERER_HEADER_NAME);
    info.cookie_header = cookies.joined;
    return info;
}

/* Sends a plain-text status message (sendStatusAndMessage) */
static int send_message(request_rec *r, int status, const char *message)
{
    ap_log_rerror(APLOG_MARK, APLOG_INFO, 0, r, "%s", message);
    r->status = status;
    ap_set_content_type(r, "text/plain; charset=utf-8");
    ap_rputs(message, r);
    ap_rputs("\n", r);
    return OK;
}

/* Maps the request URI to a path relative to the storage root */
static int resolve_resource(request_rec *r, const baibulo_config *conf, const char **rel)
{
    switch (baibulo_resource_path(r->pool, r->uri, conf->strip_prefix, rel)) {
    case BAIBULO_PATH_OK:
        return OK;
    case BAIBULO_PATH_EMPTY:
    case BAIBULO_PATH_NO_PREFIX:
        return HTTP_NOT_FOUND;
    case BAIBULO_PATH_INVALID:
    default:
        ap_log_rerror(APLOG_MARK, APLOG_WARNING, 0, r, "Rejecting invalid resource path %s",
                      r->uri);
        return HTTP_BAD_REQUEST;
    }
}

/* ------------------------------------------------------------------------ */
/* Retrieval                                                                */
/* ------------------------------------------------------------------------ */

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

/* Streams `file` with caching headers, conditional request and range support */
static int send_file(request_rec *r, const char *file, const apr_finfo_t *finfo)
{
    apr_file_t *fd;
    apr_bucket_brigade *bb;
    apr_status_t rv;
    int status;

    rv = apr_file_open(&fd, file, APR_FOPEN_READ | APR_FOPEN_BINARY | APR_FOPEN_SENDFILE_ENABLED,
                       APR_OS_DEFAULT, r->pool);
    if (rv != APR_SUCCESS) {
        ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Unable to open %s", file);
        return HTTP_FORBIDDEN;
    }

    r->filename = apr_pstrdup(r->pool, file);
    r->finfo = *finfo;
    ap_update_mtime(r, finfo->mtime);
    ap_set_last_modified(r);
    ap_set_etag(r);
    ap_set_content_length(r, finfo->size);

    if ((status = ap_meets_conditions(r)) != OK) {
        apr_file_close(fd);
        return status;
    }

    bb = apr_brigade_create(r->pool, r->connection->bucket_alloc);
    apr_brigade_insert_file(bb, fd, 0, finfo->size, r->pool);
    APR_BRIGADE_INSERT_TAIL(bb, apr_bucket_eos_create(r->connection->bucket_alloc));

    return ap_pass_brigade_fchk(r, bb, "mod_baibulo: unable to send %s", file);
}

int baibulo_retrieve(request_rec *r, const baibulo_config *conf)
{
    baibulo_request_info info = request_info(r);
    baibulo_version_extractor extractor;
    const char *rel, *version, *file;
    apr_finfo_t finfo;
    int status;

    if (baibulo_vary_enabled(conf)) {
        apr_table_mergen(r->err_headers_out, "Vary", BAIBULO_VARY);
    }

    if ((status = resolve_resource(r, conf, &rel)) != OK) {
        return status;
    }

    extractor = baibulo_get_version_extractor(r->pool, baibulo_cookie_name(conf),
                                              baibulo_default_version(conf));
    version = baibulo_extract_version(&extractor, r->pool, &info);
    if ((file = baibulo_file_path(r->pool, conf->root, rel, version)) == NULL) {
        return send_message(r, HTTP_BAD_REQUEST, INVALID_VERSION_MESSAGE);
    }

    ap_log_rerror(APLOG_MARK, APLOG_INFO, 0, r, "Retrieving %s in version %s", r->uri, version);

    if (apr_stat(&finfo, file, APR_FINFO_NORM, r->pool) != APR_SUCCESS
        || finfo.filetype != APR_REG) {
        return send_message(r, HTTP_NOT_FOUND,
                            apr_pstrcat(r->pool, "Resource ", r->uri,
                                        " not found in version ", version, NULL));
    }

    apr_table_addn(r->err_headers_out, "Set-Cookie",
                   baibulo_version_cookie(r->pool, baibulo_cookie_name(conf), version,
                                          conf->cookie_path));
    set_content_type_from_name(r, baibulo_file_path(r->pool, conf->root, rel, NULL), &finfo);

    return send_file(r, file, &finfo);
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

/* Creates the folder holding all versions of the resource */
static int make_resource_folder(request_rec *r, const char *dir)
{
    apr_finfo_t finfo;
    apr_status_t rv = apr_dir_make_recursive(dir, APR_OS_DEFAULT, r->pool);

    if (rv == APR_SUCCESS
        && (rv = apr_stat(&finfo, dir, APR_FINFO_TYPE, r->pool)) == APR_SUCCESS
        && finfo.filetype != APR_DIR) {
        rv = APR_ENOTDIR;
    }
    if (rv != APR_SUCCESS) {
        ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Unable to create folder %s", dir);
        return status_for_fs_error(rv);
    }
    return OK;
}

/* Streams the request body into `fd` */
static int read_body_to_file(request_rec *r, apr_file_t *fd, const char *name)
{
    apr_bucket_brigade *bb = apr_brigade_create(r->pool, r->connection->bucket_alloc);
    int seen_eos = 0;
    apr_status_t rv;

    do {
        apr_bucket *b;

        rv = ap_get_brigade(r->input_filters, bb, AP_MODE_READBYTES, APR_BLOCK_READ,
                            HUGE_STRING_LEN);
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
            if ((rv = apr_bucket_read(b, &data, &len, APR_BLOCK_READ)) != APR_SUCCESS) {
                ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Error reading request body");
                return HTTP_BAD_REQUEST;
            }
            if ((rv = apr_file_write_full(fd, data, len, NULL)) != APR_SUCCESS) {
                ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Error writing %s", name);
                return HTTP_INTERNAL_SERVER_ERROR;
            }
        }
        apr_brigade_cleanup(bb);
    } while (!seen_eos);

    return OK;
}

/*
 * Saves the request body as `file` (in folder `dir`): writes a temporary file
 * first and atomically renames it into place, so readers never see partial content.
 */
static int save_body_to_file(request_rec *r, const char *dir, const char *file)
{
    char *tmp_name = apr_pstrcat(r->pool, dir, "/.baibulo-XXXXXX", NULL);
    apr_file_t *fd;
    apr_status_t rv;
    int status;

    rv = apr_file_mktemp(&fd, tmp_name,
                         APR_FOPEN_CREATE | APR_FOPEN_WRITE | APR_FOPEN_EXCL | APR_FOPEN_BINARY,
                         r->pool);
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
        if ((rv = apr_file_rename(tmp_name, file, r->pool)) != APR_SUCCESS) {
            ap_log_rerror(APLOG_MARK, APLOG_ERR, rv, r, "Unable to rename %s to %s",
                          tmp_name, file);
            status = status_for_fs_error(rv);
        }
    }
    if (status != OK) {
        apr_file_remove(tmp_name, r->pool);
    }
    return status;
}

/* Rejects the upload, discarding the body so the connection can be reused */
static int reject(request_rec *r, int status, const char *message)
{
    ap_discard_request_body(r);
    return message ? send_message(r, status, message) : status;
}

int baibulo_store(request_rec *r, const baibulo_config *conf)
{
    baibulo_request_info info = request_info(r);
    baibulo_version_extractor extractor = baibulo_put_version_extractor(r->pool);
    const char *rel, *version, *file;
    char *dir;
    int status;

    if (!baibulo_upload_enabled(conf)) {
        return reject(r, HTTP_FORBIDDEN, "Upload disabled");
    }
    if ((status = resolve_resource(r, conf, &rel)) != OK) {
        return reject(r, status, NULL);
    }
    if ((version = baibulo_extract_version(&extractor, r->pool, &info)) == NULL) {
        return reject(r, HTTP_BAD_REQUEST, "No version information found");
    }
    if ((file = baibulo_file_path(r->pool, conf->root, rel, version)) == NULL) {
        return reject(r, HTTP_BAD_REQUEST, INVALID_VERSION_MESSAGE);
    }

    ap_log_rerror(APLOG_MARK, APLOG_INFO, 0, r, "Storing %s in %s", r->uri, file);

    dir = apr_pstrdup(r->pool, file);
    *strrchr(dir, '/') = '\0';
    if ((status = make_resource_folder(r, dir)) != OK) {
        return reject(r, status, NULL);
    }
    if ((status = save_body_to_file(r, dir, file)) != OK) {
        return status;
    }

    return send_message(r, HTTP_CREATED,
                        apr_pstrcat(r->pool, "Resource ", r->uri,
                                    " created in version ", version, NULL));
}
