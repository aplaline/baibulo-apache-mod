/*
 * Unit tests for baibulo_core.c
 *
 * The first four groups are 1:1 ports of the baibulo-java test classes:
 *   QueryStringVersionExtractorTest, VersionHeaderVersionExtractorTest,
 *   RefererHeaderVersionExtractorTest, CookieVersionExtractorTest
 */
#include <stdio.h>
#include <string.h>

#include <apr_general.h>
#include <apr_pools.h>

#include "../../baibulo_core.h"

static apr_pool_t *pool;
static int tests_run = 0, tests_failed = 0;

#define STR_OR_NULL(s) ((s) ? (s) : "(null)")

#define ASSERT_STR_EQ(expected, actual) do {                                   \
    const char *e_ = (expected), *a_ = (actual);                               \
    if (!((e_ == NULL && a_ == NULL) || (e_ && a_ && strcmp(e_, a_) == 0))) {  \
        printf("  FAIL %s:%d: expected '%s' but got '%s'\n", __FILE__,         \
               __LINE__, STR_OR_NULL(e_), STR_OR_NULL(a_));                    \
        failed_ = 1;                                                           \
    }                                                                          \
} while (0)

#define ASSERT_TRUE(cond) do {                                                 \
    if (!(cond)) {                                                             \
        printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);               \
        failed_ = 1;                                                           \
    }                                                                          \
} while (0)

#define ASSERT_INT_EQ(expected, actual) do {                                   \
    int e_ = (int)(expected), a_ = (int)(actual);                              \
    if (e_ != a_) {                                                            \
        printf("  FAIL %s:%d: expected %d but got %d\n", __FILE__, __LINE__,   \
               e_, a_);                                                        \
        failed_ = 1;                                                           \
    }                                                                          \
} while (0)

#define TEST(name) static void name(int *failed_out_)
#define BEGIN int failed_ = 0
#define END *failed_out_ = failed_

#define RUN(name) do {                                                         \
    int f_ = 0;                                                                \
    tests_run++;                                                               \
    name(&f_);                                                                 \
    if (f_) { tests_failed++; printf("FAIL %s\n", #name); }                    \
    else { printf("ok   %s\n", #name); }                                       \
    apr_pool_clear(pool);                                                      \
} while (0)

/* ---- QueryStringVersionExtractorTest ---------------------------------- */

TEST(query_will_return_null_if_no_query_string_available) {
    BEGIN;
    ASSERT_STR_EQ(NULL, baibulo_version_from_query(pool, NULL));
    END;
}

TEST(query_will_return_null_if_no_version_specified) {
    BEGIN;
    ASSERT_STR_EQ(NULL, baibulo_version_from_query(pool, "x=1&y=2"));
    END;
}

TEST(query_will_retrieve_version_information) {
    BEGIN;
    ASSERT_STR_EQ("TST-1234", baibulo_version_from_query(pool, "x=1&y=2&version=TST-1234"));
    END;
}

TEST(query_will_return_first_value_and_decode_it) {
    BEGIN;
    ASSERT_STR_EQ("a b/c", baibulo_version_from_query(pool, "version=a+b%2Fc&version=2"));
    ASSERT_STR_EQ("v1", baibulo_version_from_query(pool, "flag&version=v1"));
    ASSERT_STR_EQ(NULL, baibulo_version_from_query(pool, "version="));
    ASSERT_STR_EQ(NULL, baibulo_version_from_query(pool, "myversion=1"));
    ASSERT_STR_EQ("100%", baibulo_version_from_query(pool, "version=100%"));
    END;
}

/* ---- VersionHeaderVersionExtractorTest -------------------------------- */

TEST(header_will_return_null_if_no_version_specified) {
    BEGIN;
    ASSERT_STR_EQ(NULL, baibulo_version_from_header(NULL));
    END;
}

TEST(header_will_retrieve_version_information) {
    BEGIN;
    ASSERT_STR_EQ("TST-1234", baibulo_version_from_header("TST-1234"));
    END;
}

/* ---- RefererHeaderVersionExtractorTest -------------------------------- */

TEST(referer_will_return_null_if_no_version_specified) {
    BEGIN;
    ASSERT_STR_EQ(NULL, baibulo_version_from_referer(pool, NULL));
    ASSERT_STR_EQ(NULL, baibulo_version_from_referer(pool, "http://www.test.com/one?two=3"));
    ASSERT_STR_EQ(NULL, baibulo_version_from_referer(pool, "http://www.test.com/one"));
    END;
}

TEST(referer_will_retrieve_version_information) {
    BEGIN;
    ASSERT_STR_EQ("TST-1234", baibulo_version_from_referer(
                      pool, "http://www.test.com/one?two=3&version=TST-1234"));
    ASSERT_STR_EQ("TST-1234", baibulo_version_from_referer(
                      pool, "http://www.test.com/one?version=TST-1234#frag"));
    END;
}

/* ---- CookieVersionExtractorTest --------------------------------------- */

TEST(cookie_will_return_null_if_no_version_specified) {
    BEGIN;
    ASSERT_STR_EQ(NULL, baibulo_version_from_cookie(pool, NULL, "__version"));
    END;
}

TEST(cookie_will_return_null_if_no_version_specified_but_other_cookies_exist) {
    BEGIN;
    ASSERT_STR_EQ(NULL, baibulo_version_from_cookie(pool, "a=b", "__version"));
    ASSERT_STR_EQ(NULL, baibulo_version_from_cookie(pool, "x__version=1; __version2=2",
                                                    "__version"));
    END;
}

TEST(cookie_will_retrieve_version_information) {
    BEGIN;
    ASSERT_STR_EQ("TST-1234", baibulo_version_from_cookie(pool, "__version=TST-1234",
                                                          "__version"));
    ASSERT_STR_EQ("TST-1234", baibulo_version_from_cookie(
                      pool, "a=b; __version=TST-1234; c=d", "__version"));
    ASSERT_STR_EQ("TST-1234", baibulo_version_from_cookie(
                      pool, "a=b;__version = \"TST-1234\" ", "__version"));
    ASSERT_STR_EQ("v", baibulo_version_from_cookie(pool, "custom=v", "custom"));
    END;
}

TEST(cookie_will_format_version_cookie) {
    BEGIN;
    ASSERT_STR_EQ("__version=TST-1234",
                  baibulo_version_cookie(pool, "__version", "TST-1234", NULL));
    ASSERT_STR_EQ("__version=TST-1234; Path=/",
                  baibulo_version_cookie(pool, "__version", "TST-1234", "/"));
    END;
}

/* ---- Compound extraction ---------------------------------------------- */

TEST(get_version_follows_priority_order) {
    baibulo_request_info info = {
        "version=Q", "H", "http://x/?version=R", "__version=C"
    };
    BEGIN;
    ASSERT_STR_EQ("Q", baibulo_get_version(pool, &info, "__version", "release"));
    info.query_string = "a=1";
    ASSERT_STR_EQ("H", baibulo_get_version(pool, &info, "__version", "release"));
    info.version_header = NULL;
    ASSERT_STR_EQ("R", baibulo_get_version(pool, &info, "__version", "release"));
    info.referer_header = "http://x/";
    ASSERT_STR_EQ("C", baibulo_get_version(pool, &info, "__version", "release"));
    info.cookie_header = NULL;
    ASSERT_STR_EQ("release", baibulo_get_version(pool, &info, "__version", "release"));
    END;
}

TEST(put_version_uses_query_then_header_only) {
    baibulo_request_info info = {
        "version=Q", "H", "http://x/?version=R", "__version=C"
    };
    BEGIN;
    ASSERT_STR_EQ("Q", baibulo_put_version(pool, &info));
    info.query_string = NULL;
    ASSERT_STR_EQ("H", baibulo_put_version(pool, &info));
    info.version_header = NULL;
    ASSERT_STR_EQ(NULL, baibulo_put_version(pool, &info));
    END;
}

/* ---- Validation -------------------------------------------------------- */

TEST(version_validation) {
    char long_version[BAIBULO_MAX_VERSION_LENGTH + 2];
    BEGIN;
    ASSERT_TRUE(baibulo_is_valid_version("TST-1234"));
    ASSERT_TRUE(baibulo_is_valid_version("release"));
    ASSERT_TRUE(baibulo_is_valid_version("1.0.7_rc-1"));
    ASSERT_TRUE(!baibulo_is_valid_version(NULL));
    ASSERT_TRUE(!baibulo_is_valid_version(""));
    ASSERT_TRUE(!baibulo_is_valid_version("."));
    ASSERT_TRUE(!baibulo_is_valid_version(".."));
    ASSERT_TRUE(!baibulo_is_valid_version(".hidden"));
    ASSERT_TRUE(!baibulo_is_valid_version("../../etc/passwd"));
    ASSERT_TRUE(!baibulo_is_valid_version("a/b"));
    ASSERT_TRUE(!baibulo_is_valid_version("a b"));
    ASSERT_TRUE(!baibulo_is_valid_version("a;b"));
    memset(long_version, 'a', sizeof(long_version) - 1);
    long_version[sizeof(long_version) - 1] = '\0';
    ASSERT_TRUE(!baibulo_is_valid_version(long_version));
    long_version[sizeof(long_version) - 2] = '\0';
    ASSERT_TRUE(baibulo_is_valid_version(long_version));
    END;
}

TEST(cookie_name_validation) {
    BEGIN;
    ASSERT_TRUE(baibulo_is_valid_cookie_name("__version"));
    ASSERT_TRUE(!baibulo_is_valid_cookie_name(""));
    ASSERT_TRUE(!baibulo_is_valid_cookie_name("a=b"));
    ASSERT_TRUE(!baibulo_is_valid_cookie_name("a b"));
    ASSERT_TRUE(!baibulo_is_valid_cookie_name("a;b"));
    END;
}

/* ---- Paths ------------------------------------------------------------- */

TEST(resource_path_without_prefix) {
    const char *rel;
    BEGIN;
    ASSERT_INT_EQ(BAIBULO_PATH_OK, baibulo_resource_path(pool, "/assets/image.png", NULL, &rel));
    ASSERT_STR_EQ("assets/image.png", rel);
    ASSERT_INT_EQ(BAIBULO_PATH_EMPTY, baibulo_resource_path(pool, "/", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_EMPTY, baibulo_resource_path(pool, "/assets/", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_INVALID, baibulo_resource_path(pool, "/a/../b", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_INVALID, baibulo_resource_path(pool, "/a/./b", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_INVALID, baibulo_resource_path(pool, "/..", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_INVALID, baibulo_resource_path(pool, "/a//b", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_INVALID, baibulo_resource_path(pool, "a/b", NULL, &rel));
    END;
}

TEST(resource_path_with_prefix) {
    const char *rel;
    BEGIN;
    ASSERT_INT_EQ(BAIBULO_PATH_OK,
                  baibulo_resource_path(pool, "/hello/assets/image.png", "/hello", &rel));
    ASSERT_STR_EQ("assets/image.png", rel);
    ASSERT_INT_EQ(BAIBULO_PATH_OK,
                  baibulo_resource_path(pool, "/hello/assets/image.png", "/hello/", &rel));
    ASSERT_STR_EQ("assets/image.png", rel);
    ASSERT_INT_EQ(BAIBULO_PATH_NO_PREFIX,
                  baibulo_resource_path(pool, "/helloworld/x", "/hello", &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_NO_PREFIX,
                  baibulo_resource_path(pool, "/other/x", "/hello", &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_EMPTY, baibulo_resource_path(pool, "/hello", "/hello", &rel));
    END;
}

TEST(file_path_stays_below_root) {
    BEGIN;
    ASSERT_STR_EQ("/srv/b/assets/image.png/TST-1",
                  baibulo_file_path(pool, "/srv/b", "assets/image.png", "TST-1"));
    ASSERT_STR_EQ("/srv/b/assets/image.png",
                  baibulo_file_path(pool, "/srv/b", "assets/image.png", NULL));
    ASSERT_STR_EQ(NULL, baibulo_file_path(pool, "/srv/b", "../etc/passwd", NULL));
    ASSERT_STR_EQ(NULL, baibulo_file_path(pool, "/srv/b", "/etc/passwd", NULL));
    ASSERT_STR_EQ(NULL, baibulo_file_path(pool, "/srv/b", "assets/image.png", ".."));
    ASSERT_STR_EQ(NULL, baibulo_file_path(pool, "/srv/b", "assets", "../../x"));
    END;
}

int main(void)
{
    apr_initialize();
    apr_pool_create(&pool, NULL);

    RUN(query_will_return_null_if_no_query_string_available);
    RUN(query_will_return_null_if_no_version_specified);
    RUN(query_will_retrieve_version_information);
    RUN(query_will_return_first_value_and_decode_it);
    RUN(header_will_return_null_if_no_version_specified);
    RUN(header_will_retrieve_version_information);
    RUN(referer_will_return_null_if_no_version_specified);
    RUN(referer_will_retrieve_version_information);
    RUN(cookie_will_return_null_if_no_version_specified);
    RUN(cookie_will_return_null_if_no_version_specified_but_other_cookies_exist);
    RUN(cookie_will_retrieve_version_information);
    RUN(cookie_will_format_version_cookie);
    RUN(get_version_follows_priority_order);
    RUN(put_version_uses_query_then_header_only);
    RUN(version_validation);
    RUN(cookie_name_validation);
    RUN(resource_path_without_prefix);
    RUN(resource_path_with_prefix);
    RUN(file_path_stays_below_root);

    printf("\n%d tests, %d failed\n", tests_run, tests_failed);

    apr_pool_destroy(pool);
    apr_terminate();
    return tests_failed == 0 ? 0 : 1;
}
