/*
 * Minimal unit test harness.
 *
 *   TEST(name) { ASSERT_STR_EQ("a", actual); }
 *   void run_xyz_tests(void) { RUN(name); }
 */
#ifndef BAIBULO_TEST_H
#define BAIBULO_TEST_H

#include <stdio.h>
#include <string.h>

#include <apr_pools.h>

#include "version_extractor.h"

/* Pool cleared after every test (defined in test_main.c) */
extern apr_pool_t *pool;
extern int tests_run, tests_failed;

#define STR_OR_NULL(s) ((s) ? (s) : "(null)")

#define FAIL_AT(...) do {                                                      \
    printf("  FAIL %s:%d: ", __FILE__, __LINE__);                              \
    printf(__VA_ARGS__);                                                       \
    printf("\n");                                                              \
    *failed_ = 1;                                                              \
} while (0)

#define ASSERT_STR_EQ(expected, actual) do {                                   \
    const char *e_ = (expected), *a_ = (actual);                               \
    if (!((e_ == NULL && a_ == NULL) || (e_ && a_ && strcmp(e_, a_) == 0)))    \
        FAIL_AT("expected '%s' but got '%s'", STR_OR_NULL(e_), STR_OR_NULL(a_)); \
} while (0)

#define ASSERT_INT_EQ(expected, actual) do {                                   \
    int e_ = (int)(expected), a_ = (int)(actual);                              \
    if (e_ != a_) FAIL_AT("expected %d but got %d", e_, a_);                   \
} while (0)

#define ASSERT_TRUE(cond) do { if (!(cond)) FAIL_AT("%s", #cond); } while (0)

#define TEST(name) static void name(int *failed_)

#define RUN(name) do {                                                         \
    int f_ = 0;                                                                \
    tests_run++;                                                               \
    name(&f_);                                                                 \
    if (f_) { tests_failed++; printf("FAIL %s\n", #name); }                    \
    else { printf("ok   %s\n", #name); }                                       \
    apr_pool_clear(pool);                                                      \
} while (0)

/* Runs a single extractor against a request */
static inline const char *extract(baibulo_version_extractor extractor,
                                  const baibulo_request_info *request)
{
    return baibulo_extract_version(&extractor, pool, request);
}

/* Test suites */
void run_query_string_tests(void);
void run_query_string_version_extractor_tests(void);
void run_version_header_version_extractor_tests(void);
void run_referer_header_version_extractor_tests(void);
void run_cookie_version_extractor_tests(void);
void run_default_version_extractor_tests(void);
void run_compound_version_extractor_tests(void);
void run_version_extractors_tests(void);
void run_storage_tests(void);

#endif
