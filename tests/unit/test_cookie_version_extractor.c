/* Port of CookieVersionExtractorTest */
#include "test.h"
#include "cookie_version_extractor.h"

#define EXTRACTOR baibulo_cookie_version_extractor(BAIBULO_DEFAULT_COOKIE_NAME)

TEST(cookie_will_return_null_if_no_version_specified) {
    baibulo_request_info request = { 0 };
    ASSERT_STR_EQ(NULL, extract(EXTRACTOR, &request));
}

TEST(cookie_will_return_null_if_no_version_specified_but_other_cookies_exist) {
    baibulo_request_info other = { .cookie_header = "a=b" };
    baibulo_request_info similar = { .cookie_header = "x__version=1; __version2=2" };
    ASSERT_STR_EQ(NULL, extract(EXTRACTOR, &other));
    ASSERT_STR_EQ(NULL, extract(EXTRACTOR, &similar));
}

TEST(cookie_will_retrieve_version_information) {
    baibulo_request_info request = { .cookie_header = "__version=TST-1234" };
    ASSERT_STR_EQ("TST-1234", extract(EXTRACTOR, &request));
}

TEST(cookie_will_retrieve_version_among_other_cookies) {
    baibulo_request_info request = { .cookie_header = "a=b; __version=TST-1234; c=d" };
    ASSERT_STR_EQ("TST-1234", extract(EXTRACTOR, &request));
}

TEST(cookie_will_trim_whitespace_and_quotes) {
    baibulo_request_info request = { .cookie_header = "a=b;__version = \"TST-1234\" " };
    ASSERT_STR_EQ("TST-1234", extract(EXTRACTOR, &request));
}

TEST(cookie_will_use_configured_cookie_name) {
    baibulo_request_info request = { .cookie_header = "__version=1; custom=v" };
    ASSERT_STR_EQ("v", extract(baibulo_cookie_version_extractor("custom"), &request));
}

TEST(cookie_will_set_version_cookie) {
    ASSERT_STR_EQ("__version=TST-1234",
                  baibulo_version_cookie(pool, "__version", "TST-1234", NULL));
    ASSERT_STR_EQ("__version=TST-1234; Path=/",
                  baibulo_version_cookie(pool, "__version", "TST-1234", "/"));
}

TEST(cookie_name_validation) {
    ASSERT_TRUE(baibulo_is_valid_cookie_name("__version"));
    ASSERT_TRUE(!baibulo_is_valid_cookie_name(""));
    ASSERT_TRUE(!baibulo_is_valid_cookie_name("a=b"));
    ASSERT_TRUE(!baibulo_is_valid_cookie_name("a b"));
    ASSERT_TRUE(!baibulo_is_valid_cookie_name("a;b"));
}

void run_cookie_version_extractor_tests(void)
{
    RUN(cookie_will_return_null_if_no_version_specified);
    RUN(cookie_will_return_null_if_no_version_specified_but_other_cookies_exist);
    RUN(cookie_will_retrieve_version_information);
    RUN(cookie_will_retrieve_version_among_other_cookies);
    RUN(cookie_will_trim_whitespace_and_quotes);
    RUN(cookie_will_use_configured_cookie_name);
    RUN(cookie_will_set_version_cookie);
    RUN(cookie_name_validation);
}
