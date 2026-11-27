/* Port of RefererHeaderVersionExtractorTest */
#include "test.h"
#include "referer_header_version_extractor.h"

TEST(referer_will_return_null_if_no_version_specified) {
    baibulo_request_info request = { .version_header = "http://www.test.com/one?two=3" };
    ASSERT_STR_EQ(NULL, extract(baibulo_referer_header_version_extractor(), &request));
}

TEST(referer_will_return_null_if_referer_has_no_version) {
    baibulo_request_info with_query = { .referer_header = "http://www.test.com/one?two=3" };
    baibulo_request_info without_query = { .referer_header = "http://www.test.com/one" };
    ASSERT_STR_EQ(NULL, extract(baibulo_referer_header_version_extractor(), &with_query));
    ASSERT_STR_EQ(NULL, extract(baibulo_referer_header_version_extractor(), &without_query));
}

TEST(referer_will_retrieve_version_information) {
    baibulo_request_info request = {
        .referer_header = "http://www.test.com/one?two=3&version=TST-1234"
    };
    ASSERT_STR_EQ("TST-1234", extract(baibulo_referer_header_version_extractor(), &request));
}

TEST(referer_will_ignore_fragment) {
    baibulo_request_info request = {
        .referer_header = "http://www.test.com/one?version=TST-1234#fragment"
    };
    ASSERT_STR_EQ("TST-1234", extract(baibulo_referer_header_version_extractor(), &request));
}

void run_referer_header_version_extractor_tests(void)
{
    RUN(referer_will_return_null_if_no_version_specified);
    RUN(referer_will_return_null_if_referer_has_no_version);
    RUN(referer_will_retrieve_version_information);
    RUN(referer_will_ignore_fragment);
}
