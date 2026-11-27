#include "test.h"
#include "compound_version_extractor.h"
#include "default_version_extractor.h"
#include "version_header_version_extractor.h"

TEST(compound_will_return_null_when_empty) {
    baibulo_request_info request = { 0 };
    ASSERT_STR_EQ(NULL, extract(baibulo_compound_version_extractor(pool, NULL, 0), &request));
}

TEST(compound_will_return_first_found_version) {
    baibulo_request_info request = { .version_header = "H" };
    baibulo_version_extractor chain[] = {
        baibulo_version_header_version_extractor(),
        baibulo_default_version_extractor("D"),
    };
    ASSERT_STR_EQ("H", extract(baibulo_compound_version_extractor(pool, chain, 2), &request));
    request.version_header = NULL;
    ASSERT_STR_EQ("D", extract(baibulo_compound_version_extractor(pool, chain, 2), &request));
}

TEST(compound_will_copy_the_chain) {
    baibulo_request_info request = { 0 };
    baibulo_version_extractor chain[] = { baibulo_default_version_extractor("D") };
    baibulo_version_extractor compound = baibulo_compound_version_extractor(pool, chain, 1);
    chain[0] = baibulo_default_version_extractor("changed");
    ASSERT_STR_EQ("D", extract(compound, &request));
}

void run_compound_version_extractor_tests(void)
{
    RUN(compound_will_return_null_when_empty);
    RUN(compound_will_return_first_found_version);
    RUN(compound_will_copy_the_chain);
}
