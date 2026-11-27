/* Port of QueryStringVersionExtractorTest */
#include "test.h"
#include "query_string_version_extractor.h"

TEST(query_will_return_null_if_no_query_string_available) {
    baibulo_request_info request = { 0 };
    ASSERT_STR_EQ(NULL, extract(baibulo_query_string_version_extractor(), &request));
}

TEST(query_will_return_null_if_no_version_specified) {
    baibulo_request_info request = { .query_string = "x=1&y=2" };
    ASSERT_STR_EQ(NULL, extract(baibulo_query_string_version_extractor(), &request));
}

TEST(query_will_retrieve_version_information) {
    baibulo_request_info request = { .query_string = "x=1&y=2&version=TST-1234" };
    ASSERT_STR_EQ("TST-1234", extract(baibulo_query_string_version_extractor(), &request));
}

TEST(query_will_return_null_for_empty_version) {
    baibulo_request_info request = { .query_string = "version=" };
    ASSERT_STR_EQ(NULL, extract(baibulo_query_string_version_extractor(), &request));
}

void run_query_string_version_extractor_tests(void)
{
    RUN(query_will_return_null_if_no_query_string_available);
    RUN(query_will_return_null_if_no_version_specified);
    RUN(query_will_retrieve_version_information);
    RUN(query_will_return_null_for_empty_version);
}
