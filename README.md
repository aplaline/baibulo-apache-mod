# Baibulo - Apache httpd module

Baibulo (version in Chewa) is a versioned static content server and manager. It is a version of implementation of approach presented on RailsConf 2014 by Luke Melia.

This is a port of the [Java implementation](https://github.com/aplaline/baibulo-java) to a native Apache httpd 2.4 module (`mod_baibulo`). It speaks the same HTTP protocol and uses the same on-disk storage layout, so existing tools (cURL, `baibulo-deploy`) and existing content keep working.

## Usage

The solution comes in the form of an Apache handler called `baibulo`. The following is a basic usage example:

```apache
LoadModule baibulo_module modules/mod_baibulo.so

<Location /assets>
    SetHandler baibulo
    BaibuloRoot /var/lib/baibulo
    BaibuloUploadEnabled On
</Location>
```

The `<Location>` determines what will be the root URL for all content. So for example if the location is `/assets` and the file name is `image.png` then the full URL will be `/assets/image.png`.

### Configuration directives

All directives can be used in the server config, `<VirtualHost>`, `<Directory>`, `<Location>` and (with `AllowOverride FileInfo`) in `.htaccess`. Settings are inherited and can be overridden by nested sections.

| Directive | Default | Description |
|---|---|---|
| `BaibuloRoot <absolute-path>` | *(required)* | The root folder on the filesystem that all versioned files will be stored in. Requests handled by `baibulo` without a root fail with `500`. |
| `BaibuloUploadEnabled On\|Off` | `Off` | Enables uploading of new content using `PUT`/`POST`. Keeping it `Off` (for example in production) provides a secure way of serving content to the general public. Nothing stands in the way of having an additional virtual host on an internal IP address that allows for upload - after all this is just file system that is being used as storage. |
| `BaibuloStripPrefix <prefix>\|none` | `none` | URL prefix removed from the request path before it is mapped to the storage. Use it to stay compatible with content uploaded through the Java servlet, which never included the webapp context path in the storage path (see [Storage options](#storage-options)). The prefix must match whole path segments; requests outside of it return `404`. |
| `BaibuloDefaultVersion <version>` | `release` | The version served when the request does not specify any. |
| `BaibuloCookieName <name>` | `__version` | Name of the cookie the version is read from and written to. |
| `BaibuloCookiePath <path>\|none` | `none` | `Path` attribute of the version cookie. With `none` no `Path` attribute is sent (same as the Java implementation), so browsers scope the cookie to the folder of the requested asset. Set it to e.g. `/` to make the version stick for the whole site. |
| `BaibuloVary On\|Off` | `On` | Sends `Vary: Version, Cookie, Referer` with every retrieval response so that caches (browser, proxies, CDNs) do not mix up versions. |

Request body size for uploads can be limited with the standard [`LimitRequestBody`](https://httpd.apache.org/docs/2.4/mod/core.html#limitrequestbody) directive. Content types are determined by `mod_mime` from the name of the resource (e.g. `image.png`), so `TypesConfig` and `AddType` apply as usual.

### Examples

A public, read-only server and an upload endpoint reachable only from the internal network, sharing the same storage:

```apache
<VirtualHost *:80>
    ServerName static.example.com

    <Location /assets>
        SetHandler baibulo
        BaibuloRoot /var/lib/baibulo
        BaibuloCookiePath /
    </Location>
</VirtualHost>

<VirtualHost 10.0.0.5:8080>
    ServerName deploy.internal

    <Location /assets>
        SetHandler baibulo
        BaibuloRoot /var/lib/baibulo
        BaibuloUploadEnabled On
        LimitRequestBody 104857600
        Require ip 10.0.0.0/8
    </Location>
</VirtualHost>
```

Migrating from the Java servlet deployed in the `hello` context with `url-pattern` `/assets/*` (files are stored under `<root>/assets/...`):

```apache
<Location /hello/assets>
    SetHandler baibulo
    BaibuloRoot /tmp/baibulo
    BaibuloStripPrefix /hello
</Location>
```

Custom version cookie and default version:

```apache
<Location /app>
    SetHandler baibulo
    BaibuloRoot /var/lib/baibulo
    BaibuloDefaultVersion stable
    BaibuloCookieName app_version
    BaibuloCookiePath /
</Location>
```

## Deployment

The deployment can be done either using cURL or with a dedicated utility called `baibulo-deploy` written as a Node.js package. See https://github.com/aplaline/baibulo-deploy for further information about that utility.

For now let's concentrate on how to deploy a single file in a specific version using cURL.

```
curl -v -X PUT \
  --data-binary "@image.png" \
  -H "Version: TST-1234" \
  http://localhost/assets/image.png
```

Alternatively to the `Version` header you can use the query string parameter named `version` like so:

```
curl -v -X PUT \
  --data-binary "@image.png" \
  http://localhost/assets/image.png?version=TST-1234
```

`POST` works the same way as `PUT` (the request body is stored as-is). A successful upload returns `201 Created`. Files are first written to a temporary file and then atomically renamed into place, so clients never see partially uploaded content.

## Specifying version when uploading assets

When uploading assets Baibulo has a 2 step process that tries to figure out what version should the asset be in:

1. Query string parameter named `version`
2. Header `Version`

If none is specified the upload fails with `400 Bad Request`.

Version names may only contain letters, digits, `.`, `_` and `-`, may not start with `.` and may be at most 128 characters long. Anything else is rejected with `400 Bad Request` - both on upload and on retrieval.

## Retrieval rules

When retrieving content Baibulo has 4 stages at which it tries to determine the version which should be served:

1. Query string parameter named `version`
2. Header `Version`
3. Header `Referer` and its query string parameter `version`
4. Cookie `__version` (name configurable with `BaibuloCookieName`)

If none will be found then the version name `release` (configurable with `BaibuloDefaultVersion`) will be used.

When the resource exists in the requested version it is served with the version cookie set, so subsequent requests for related assets (images, scripts, styles) get the same version. Otherwise `404 Not Found` is returned.

Being a native httpd module, retrieval also supports `HEAD`, `Last-Modified`/`ETag` with conditional requests (`304 Not Modified`), byte ranges (`206 Partial Content`) and zero-copy `sendfile`.

## Storage options

Baibulo stores the content of static assets in folders with the name of the file and underneeth it there are files with the actual version name. For a simple `index.html` in version TST-1234 (mimicing a Jira ticket number) the structure would look like that:

```
/
 /index.html
   /TST-1234
```

The path below `BaibuloRoot` is the request URI (after removing `BaibuloStripPrefix`, if set). With the configuration from the [Usage](#usage) section, uploading `/assets/image.png` in version `TST-1234` creates `/var/lib/baibulo/assets/image.png/TST-1234` - exactly what the Java servlet mapped to `/assets/*` does, so both implementations can share the same storage.

All paths are validated: `.` and `..` segments and invalid version names are rejected, and the resulting file is guaranteed to stay below `BaibuloRoot`.

In the future there will be options to store the assets in other storages, such as SQL and NoSQL databases, maybe even in S3 or other cloud storages.

## Development

The module is written in C against the Apache httpd 2.4 API and APR. You need the httpd development files (`apxs`), e.g. on Debian/Ubuntu:

```
$ sudo apt install apache2 apache2-dev
```

Project layout - the sources in `src/` follow the classes of the Java implementation:

| File(s) in `src/` | Java counterpart | Purpose |
|---|---|---|
| `mod_baibulo.c` | `StaticContentManager` (`doGet`/`doPut`/`doPost`) | module declaration, `baibulo` handler, dispatch by HTTP method |
| `static_content_manager.c/.h` | `StaticContentManager` | retrieval and upload of versioned content |
| `config.c/.h` | servlet `init-param`s | per-directory configuration and the `Baibulo*` directives |
| `storage.c/.h` | `getFileForResourceInVersion` | mapping URIs and versions to files, path and version validation |
| `version_extractor.h` | `VersionExtractor` | version extractor interface |
| `compound_version_extractor.c/.h` | `CompoundVersionExtractor` | chain of extractors, first match wins |
| `query_string_version_extractor.c/.h` | `QueryStringVersionExtractor` | `version` query string parameter |
| `version_header_version_extractor.c/.h` | `VersionHeaderVersionExtractor` | `Version` header |
| `referer_header_version_extractor.c/.h` | `RefererHeaderVersionExtractor` | `version` parameter of the `Referer` header |
| `cookie_version_extractor.c/.h` | `CookieVersionExtractor` | version cookie (reading and `Set-Cookie`) |
| `default_version_extractor.c/.h` | `ReleaseVersionExtractor` | fallback version (`release` or `BaibuloDefaultVersion`) |
| `version_extractors.c/.h` | `GET_/PUT_VERSION_EXTRACTOR` | the retrieval and upload extractor chains |
| `query_string.c/.h` | `QueryString` | query string parsing |

There is no counterpart of `ErrorVersionExtractor`: when the upload chain finds no version the handler answers `400 Bad Request` instead of throwing.

Everything except `mod_baibulo.c`, `config.c` and `static_content_manager.c` depends only on APR, so it is unit-tested without httpd.

- `tests/unit` - unit tests, one file per source file (including ports of the Java test classes)
- `tests/integration` - starts a throwaway httpd with the module on a free port and exercises it with cURL
- `conf` - `baibulo.load`/`baibulo.conf` snippets for Debian-style `a2enmod`
- `.github/workflows/test.yml` - runs `make test` on every push and pull request

Building and testing:

```
$ make              # builds .libs/mod_baibulo.so
$ make unit-test
$ make integration-test
$ make test         # both
```

## Installation

Instead of deploying to Maven Central the module is installed into the local Apache httpd:

```
$ make
$ sudo make install
```

`make install` uses `apxs` to copy `mod_baibulo.so` into the httpd modules folder. On Debian/Ubuntu it also installs `baibulo.load` and `baibulo.conf` into `/etc/apache2/mods-available`, after which the module can be enabled with:

```
$ sudo a2enmod baibulo
$ sudo systemctl reload apache2
```

On other systems add `LoadModule baibulo_module modules/mod_baibulo.so` to `httpd.conf` yourself.
