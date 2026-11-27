#include "test.h"
#include "version_extractors.h"

TEST(get_version_follows_priority_order) {
    baibulo_request_info request = {
        "version=Q", "H", "http://x/?version=R", "__version=C"
    };
    baibulo_version_extractor extractor =
        baibulo_get_version_extractor(pool, "__version", "release");

    ASSERT_STR_EQ("Q", extract(extractor, &request));
    request.query_string = "a=1";
    ASSERT_STR_EQ("H", extract(extractor, &request));
    request.version_header = NULL;
    ASSERT_STR_EQ("R", extract(extractor, &request));
    request.referer_header = "http://x/";
    ASSERT_STR_EQ("C", extract(extractor, &request));
    request.cookie_header = NULL;
    ASSERT_STR_EQ("release", extract(extractor, &request));
}

TEST(put_version_uses_query_then_header_only) {
    baibulo_request_info request = {
        "version=Q", "H", "http://x/?version=R", "__version=C"
    };
    baibulo_version_extractor extractor = baibulo_put_version_extractor(pool);

    ASSERT_STR_EQ("Q", extract(extractor, &request));
    request.query_string = NULL;
    ASSERT_STR_EQ("H", extract(extractor, &request));
    request.version_header = NULL;
    ASSERT_STR_EQ(NULL, extract(extractor, &request));
}

void run_version_extractors_tests(void)
{
    RUN(get_version_follows_priority_order);
    RUN(put_version_uses_query_then_header_only);
}
