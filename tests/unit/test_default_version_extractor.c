#include "test.h"
#include "default_version_extractor.h"

TEST(default_will_always_return_configured_version) {
    baibulo_request_info request = { .query_string = "version=x", .version_header = "y" };
    ASSERT_STR_EQ("release", extract(baibulo_default_version_extractor(BAIBULO_DEFAULT_VERSION),
                                     &request));
    ASSERT_STR_EQ("stable", extract(baibulo_default_version_extractor("stable"), &request));
}

void run_default_version_extractor_tests(void)
{
    RUN(default_will_always_return_configured_version);
}
