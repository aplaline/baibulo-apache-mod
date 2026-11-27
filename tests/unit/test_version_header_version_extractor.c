/* Port of VersionHeaderVersionExtractorTest */
#include "test.h"
#include "version_header_version_extractor.h"

TEST(header_will_return_null_if_no_version_specified) {
    baibulo_request_info request = { 0 };
    ASSERT_STR_EQ(NULL, extract(baibulo_version_header_version_extractor(), &request));
}

TEST(header_will_retrieve_version_information) {
    baibulo_request_info request = { .version_header = "TST-1234" };
    ASSERT_STR_EQ("TST-1234", extract(baibulo_version_header_version_extractor(), &request));
}

TEST(header_will_return_null_for_empty_header) {
    baibulo_request_info request = { .version_header = "" };
    ASSERT_STR_EQ(NULL, extract(baibulo_version_header_version_extractor(), &request));
}

void run_version_header_version_extractor_tests(void)
{
    RUN(header_will_return_null_if_no_version_specified);
    RUN(header_will_retrieve_version_information);
    RUN(header_will_return_null_for_empty_header);
}
