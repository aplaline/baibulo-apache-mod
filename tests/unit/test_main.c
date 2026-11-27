#include <apr_general.h>

#include "test.h"

apr_pool_t *pool;
int tests_run = 0, tests_failed = 0;

int main(void)
{
    apr_initialize();
    apr_pool_create(&pool, NULL);

    run_query_string_tests();
    run_query_string_version_extractor_tests();
    run_version_header_version_extractor_tests();
    run_referer_header_version_extractor_tests();
    run_cookie_version_extractor_tests();
    run_default_version_extractor_tests();
    run_compound_version_extractor_tests();
    run_version_extractors_tests();
    run_storage_tests();

    printf("\n%d tests, %d failed\n", tests_run, tests_failed);

    apr_pool_destroy(pool);
    apr_terminate();
    return tests_failed == 0 ? 0 : 1;
}
