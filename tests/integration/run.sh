#!/usr/bin/env bash
#
# Integration tests: starts a throwaway httpd with mod_baibulo on a free port
# and exercises it with curl.
#
#   HTTPD=/usr/sbin/apache2 MODULE=$PWD/.libs/mod_baibulo.so tests/integration/run.sh
#
set -u

HTTPD="${HTTPD:-$(apxs -q SBINDIR)/$(apxs -q TARGET)}"
MODULE="${MODULE:-$(pwd)/.libs/mod_baibulo.so}"
MODULES_DIR="${MODULES_DIR:-$(apxs -q LIBEXECDIR)}"
MIME_TYPES="${MIME_TYPES:-/etc/mime.types}"

WORK="$(mktemp -d)"
ROOT="$WORK/storage"
mkdir -p "$ROOT" "$WORK/htdocs"
PORT="$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1])')"
BASE="http://127.0.0.1:$PORT"

passed=0
failed=0

cleanup() {
    if [ -f "$WORK/httpd.pid" ]; then
        kill "$(cat "$WORK/httpd.pid")" 2>/dev/null
        sleep 0.5
    fi
    if [ "$failed" -ne 0 ]; then
        echo "--- error log ---"
        cat "$WORK/error.log" 2>/dev/null
    fi
    rm -rf "$WORK"
}
trap cleanup EXIT

mpm_load=""
if ! "$HTTPD" -l | grep -q 'mpm_'; then
    mpm_load="LoadModule mpm_event_module $MODULES_DIR/mod_mpm_event.so"
fi

cat > "$WORK/httpd.conf" <<EOF
ServerRoot "$WORK"
ServerName localhost
Listen 127.0.0.1:$PORT
PidFile "$WORK/httpd.pid"
ErrorLog "$WORK/error.log"
LogLevel warn baibulo:info
DocumentRoot "$WORK/htdocs"
$mpm_load
LoadModule authz_core_module $MODULES_DIR/mod_authz_core.so
LoadModule mime_module $MODULES_DIR/mod_mime.so
LoadModule baibulo_module $MODULE
TypesConfig "$MIME_TYPES"

<Location /assets>
    SetHandler baibulo
    BaibuloRoot "$ROOT"
    BaibuloUploadEnabled On
</Location>

<Location /readonly/assets>
    SetHandler baibulo
    BaibuloRoot "$ROOT"
    BaibuloStripPrefix /readonly
</Location>

<Location /hello/assets>
    SetHandler baibulo
    BaibuloRoot "$ROOT"
    BaibuloStripPrefix /hello
    BaibuloCookiePath /hello
    BaibuloVary Off
</Location>

<Location /custom>
    SetHandler baibulo
    BaibuloRoot "$ROOT"
    BaibuloUploadEnabled On
    BaibuloCookieName app_version
    BaibuloCookiePath /
    BaibuloDefaultVersion stable
</Location>

<Location /noroot>
    SetHandler baibulo
</Location>
EOF

"$HTTPD" -f "$WORK/httpd.conf" -k start || { echo "httpd failed to start"; failed=1; exit 1; }
for _ in $(seq 1 50); do
    curl -s -o /dev/null "$BASE/" && break
    sleep 0.1
done

# ---- helpers ---------------------------------------------------------------

check() {   # name expected actual
    if [ "$2" == "$3" ]; then
        passed=$((passed + 1)); echo "ok   $1"
    else
        failed=$((failed + 1)); echo "FAIL $1"; echo "     expected: '$2'"; echo "     actual:   '$3'"
    fi
}

check_contains() {   # name needle haystack
    if [[ "$3" == *"$2"* ]]; then
        passed=$((passed + 1)); echo "ok   $1"
    else
        failed=$((failed + 1)); echo "FAIL $1"; echo "     expected to contain: '$2'"; echo "     actual: '$3'"
    fi
}

check_not_contains() {   # name needle haystack
    if [[ "$3" != *"$2"* ]]; then
        passed=$((passed + 1)); echo "ok   $1"
    else
        failed=$((failed + 1)); echo "FAIL $1"; echo "     expected not to contain: '$2'"; echo "     actual: '$3'"
    fi
}

status() { curl -s -o /dev/null -w '%{http_code}' "$@"; }
body()   { curl -s "$@"; }
headers() { curl -s -D - -o /dev/null "$@" | tr -d '\r'; }

# ---- upload ----------------------------------------------------------------

printf 'release content' > "$WORK/release.txt"
printf 'tst content' > "$WORK/tst.txt"
printf '<h1>v2</h1>' > "$WORK/index.html"

check "PUT with Version header -> 201" 201 \
    "$(status -X PUT --data-binary "@$WORK/tst.txt" -H 'Version: TST-1234' "$BASE/assets/file.txt")"
check "PUT with query string -> 201" 201 \
    "$(status -X PUT --data-binary "@$WORK/release.txt" "$BASE/assets/file.txt?version=release")"
check "POST stores raw body -> 201" 201 \
    "$(status -X POST --data-binary "@$WORK/index.html" -H 'Content-Type: application/octet-stream' "$BASE/assets/sub/index.html?version=v2")"
check "PUT response message" "Resource /assets/file.txt created in version TST-1234" \
    "$(body -X PUT --data-binary "@$WORK/tst.txt" -H 'Version: TST-1234' "$BASE/assets/file.txt")"
check "query string wins over header on upload" 201 \
    "$(status -X PUT --data-binary 'q' -H 'Version: header' "$BASE/assets/prio.txt?version=query")"
check "file stored in <root>/<uri>/<version>" "q" "$(cat "$ROOT/assets/prio.txt/query" 2>/dev/null)"
check "stored file has the uploaded content" "tst content" "$(cat "$ROOT/assets/file.txt/TST-1234" 2>/dev/null)"
check "no temp files left behind" "" "$(find "$ROOT" -name '.baibulo-*')"
check "PUT without version -> 400" 400 \
    "$(status -X PUT --data-binary 'x' "$BASE/assets/file.txt")"
check "PUT ignores cookie as version source -> 400" 400 \
    "$(status -X PUT --data-binary 'x' -H 'Cookie: __version=X' "$BASE/assets/file.txt")"
check "PUT with invalid version -> 400" 400 \
    "$(status -X PUT --data-binary 'x' "$BASE/assets/file.txt?version=..%2F..%2Fevil")"
check "PUT with dot version -> 400" 400 \
    "$(status -X PUT --data-binary 'x' -H 'Version: ..' "$BASE/assets/file.txt")"
check "traversal version did not write outside root" "" "$(ls "$WORK" | grep evil)"
check "PUT on upload-disabled location -> 403" 403 \
    "$(status -X PUT --data-binary 'x' -H 'Version: v' "$BASE/readonly/assets/file.txt")"
check "upload disabled message" "Upload disabled" \
    "$(body -X PUT --data-binary 'x' -H 'Version: v' "$BASE/readonly/assets/file.txt")"
check "PUT to folder of a version file -> 409" 409 \
    "$(status -X PUT --data-binary 'x' -H 'Version: v' "$BASE/assets/file.txt/TST-1234/nested")"
check "PUT to location root -> 404" 404 \
    "$(status -X PUT --data-binary 'x' -H 'Version: v' "$BASE/assets/")"

# ---- retrieval ---------------------------------------------------------------

check "GET defaults to release" "release content" "$(body "$BASE/assets/file.txt")"
check "GET by query string" "tst content" "$(body "$BASE/assets/file.txt?version=TST-1234")"
check "GET by Version header" "tst content" "$(body -H 'Version: TST-1234' "$BASE/assets/file.txt")"
check "GET by Referer query string" "tst content" \
    "$(body -H 'Referer: http://example.com/page?x=1&version=TST-1234' "$BASE/assets/file.txt")"
check "GET by cookie" "tst content" "$(body -H 'Cookie: a=b; __version=TST-1234' "$BASE/assets/file.txt")"
check "query wins over header" "release content" \
    "$(body -H 'Version: TST-1234' "$BASE/assets/file.txt?version=release")"
check "header wins over referer" "release content" \
    "$(body -H 'Version: release' -H 'Referer: http://x/?version=TST-1234' "$BASE/assets/file.txt")"
check "referer wins over cookie" "release content" \
    "$(body -H 'Referer: http://x/?version=release' -H 'Cookie: __version=TST-1234' "$BASE/assets/file.txt")"
check "upload-disabled location still serves" "tst content" \
    "$(body "$BASE/readonly/assets/file.txt?version=TST-1234")"

h="$(headers "$BASE/assets/file.txt?version=TST-1234")"
check_contains "sets version cookie without Path by default" "Set-Cookie: __version=TST-1234" "$h"
check_not_contains "no Path attribute by default" "Path=" "$h"
check_contains "Vary header" "Vary: Version,Cookie,Referer" "$h"
check_contains "content type from logical name" "Content-Type: text/plain" "$h"
check_contains "Content-Length" "Content-Length: 11" "$h"
check_contains "Last-Modified" "Last-Modified:" "$h"
check_contains "ETag" "ETag:" "$h"
check_contains "html content type" "Content-Type: text/html" "$(headers "$BASE/assets/sub/index.html?version=v2")"

check "GET missing version -> 404" 404 "$(status "$BASE/assets/file.txt?version=nope")"
check "404 message without filesystem path" "Resource /assets/file.txt not found in version nope" \
    "$(body "$BASE/assets/file.txt?version=nope")"
check_not_contains "404 does not set cookie" "Set-Cookie" "$(headers "$BASE/assets/file.txt?version=nope")"
check_contains "404 still sends Vary" "Vary: Version,Cookie,Referer" "$(headers "$BASE/assets/file.txt?version=nope")"
check "GET missing resource -> 404" 404 "$(status "$BASE/assets/missing.txt")"
check "GET resource folder as version -> 404" 404 "$(status "$BASE/assets/sub?version=index.html")"
check "GET with traversal version in query -> 400" 400 \
    "$(status "$BASE/assets/file.txt?version=..%2F..%2F..%2Fetc%2Fpasswd")"
check "GET with traversal version in cookie -> 400" 400 \
    "$(status -H 'Cookie: __version=../../etc/passwd' "$BASE/assets/file.txt")"
check "GET with traversal version in header -> 400" 400 \
    "$(status -H 'Version: ../../../etc/passwd' "$BASE/assets/file.txt")"
check "GET with hidden version -> 400" 400 \
    "$(status "$BASE/assets/file.txt?version=.baibulo-abc")"
check "GET with traversal path is rejected" 1 \
    "$(s=$(status --path-as-is "$BASE/assets/../../../etc/passwd"); [ "$s" == 400 ] || [ "$s" == 404 ] && echo 1)"

# ---- HTTP features -----------------------------------------------------------

h="$(curl -s -I "$BASE/assets/file.txt" | tr -d '\r')"
check_contains "HEAD -> 200" "200 OK" "$h"
check_contains "HEAD has Content-Length" "Content-Length: 15" "$h"
check "HEAD has no body" "0" "$(curl -s -I -o /dev/null -w '%{size_download}' "$BASE/assets/file.txt")"
check "Range request -> 206" 206 "$(status -H 'Range: bytes=0-6' "$BASE/assets/file.txt")"
check "Range body" "release" "$(body -H 'Range: bytes=0-6' "$BASE/assets/file.txt")"
etag="$(headers "$BASE/assets/file.txt" | sed -n 's/^ETag: //p')"
check "If-None-Match -> 304" 304 "$(status -H "If-None-Match: $etag" "$BASE/assets/file.txt")"
lm="$(headers "$BASE/assets/file.txt" | sed -n 's/^Last-Modified: //p')"
check "If-Modified-Since -> 304" 304 "$(status -H "If-Modified-Since: $lm" "$BASE/assets/file.txt")"
check "DELETE -> 405" 405 "$(status -X DELETE "$BASE/assets/file.txt")"
check_contains "405 lists allowed methods" "Allow:" "$(headers -X DELETE "$BASE/assets/file.txt")"
check_contains "OPTIONS Allow header lists PUT" "PUT" "$(headers -X OPTIONS "$BASE/assets/file.txt" | grep -i '^Allow:')"

# ---- configuration options -----------------------------------------------------

check "StripPrefix maps /hello/assets to the same storage" "tst content" \
    "$(body "$BASE/hello/assets/file.txt?version=TST-1234")"
h="$(headers "$BASE/hello/assets/file.txt?version=TST-1234")"
check_contains "CookiePath sets Path attribute" "Set-Cookie: __version=TST-1234; Path=/hello" "$h"
check_not_contains "BaibuloVary Off" "Vary:" "$h"
check "StripPrefix location is read-only by default" 403 \
    "$(status -X PUT --data-binary 'x' -H 'Version: v' "$BASE/hello/assets/file.txt")"

check "PUT to custom location" 201 \
    "$(status -X PUT --data-binary 'stable!' -H 'Version: stable' "$BASE/custom/app.js")"
check "custom DefaultVersion" "stable!" "$(body "$BASE/custom/app.js")"
check "custom cookie name is read" 404 "$(status -H 'Cookie: app_version=other' "$BASE/custom/app.js")"
check "default cookie name is ignored on custom location" "stable!" \
    "$(body -H 'Cookie: __version=other' "$BASE/custom/app.js")"
check_contains "custom cookie name + Path=/" "Set-Cookie: app_version=stable; Path=/" \
    "$(headers "$BASE/custom/app.js")"
check_contains "javascript content type" "javascript" "$(headers "$BASE/custom/app.js" | grep Content-Type)"

check "missing BaibuloRoot -> 500" 500 "$(status "$BASE/noroot/file.txt")"

# ---- larger upload ---------------------------------------------------------------

head -c 5000000 /dev/urandom > "$WORK/big.bin"
check "large chunked upload -> 201" 201 \
    "$(status -X PUT -H 'Transfer-Encoding: chunked' --data-binary "@$WORK/big.bin" -H 'Version: big' "$BASE/assets/big.bin")"
curl -s "$BASE/assets/big.bin?version=big" -o "$WORK/big.out"
check "large file round-trips intact" "$(sha256sum < "$WORK/big.bin")" "$(sha256sum < "$WORK/big.out")"

echo
echo "$passed passed, $failed failed"
[ "$failed" -eq 0 ]
