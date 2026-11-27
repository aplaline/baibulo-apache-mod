#include "test.h"
#include "query_string.h"

TEST(will_return_null_for_missing_query_string) {
    ASSERT_STR_EQ(NULL, baibulo_query_string_get(pool, NULL, "a"));
}

TEST(will_return_first_value) {
    ASSERT_STR_EQ("1", baibulo_query_string_get(pool, "a=1&a=2", "a"));
}

TEST(will_decode_keys_and_values) {
    ASSERT_STR_EQ("a b/c", baibulo_query_string_get(pool, "k%65y=a+b%2Fc", "key"));
}

TEST(will_keep_malformed_escapes) {
    ASSERT_STR_EQ("100%", baibulo_query_string_get(pool, "a=100%", "a"));
    ASSERT_STR_EQ("%zz", baibulo_query_string_get(pool, "a=%zz", "a"));
}

TEST(will_skip_parameters_without_value) {
    ASSERT_STR_EQ("v1", baibulo_query_string_get(pool, "flag&a=v1", "a"));
    ASSERT_STR_EQ(NULL, baibulo_query_string_get(pool, "a", "a"));
}

TEST(will_not_match_partial_names) {
    ASSERT_STR_EQ(NULL, baibulo_query_string_get(pool, "aa=1&ba=2", "a"));
}

void run_query_string_tests(void)
{
    RUN(will_return_null_for_missing_query_string);
    RUN(will_return_first_value);
    RUN(will_decode_keys_and_values);
    RUN(will_keep_malformed_escapes);
    RUN(will_skip_parameters_without_value);
    RUN(will_not_match_partial_names);
}
