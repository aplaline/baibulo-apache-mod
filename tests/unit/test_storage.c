#include "test.h"
#include "storage.h"

TEST(version_validation) {
    char long_version[BAIBULO_MAX_VERSION_LENGTH + 2];

    ASSERT_TRUE(baibulo_is_valid_version("TST-1234"));
    ASSERT_TRUE(baibulo_is_valid_version("release"));
    ASSERT_TRUE(baibulo_is_valid_version("1.0.7_rc-1"));
    ASSERT_TRUE(!baibulo_is_valid_version(NULL));
    ASSERT_TRUE(!baibulo_is_valid_version(""));
    ASSERT_TRUE(!baibulo_is_valid_version("."));
    ASSERT_TRUE(!baibulo_is_valid_version(".."));
    ASSERT_TRUE(!baibulo_is_valid_version(".hidden"));
    ASSERT_TRUE(!baibulo_is_valid_version("../../etc/passwd"));
    ASSERT_TRUE(!baibulo_is_valid_version("a/b"));
    ASSERT_TRUE(!baibulo_is_valid_version("a b"));
    ASSERT_TRUE(!baibulo_is_valid_version("a;b"));

    memset(long_version, 'a', sizeof(long_version) - 1);
    long_version[sizeof(long_version) - 1] = '\0';
    ASSERT_TRUE(!baibulo_is_valid_version(long_version));
    long_version[sizeof(long_version) - 2] = '\0';
    ASSERT_TRUE(baibulo_is_valid_version(long_version));
}

TEST(resource_path_without_prefix) {
    const char *rel;

    ASSERT_INT_EQ(BAIBULO_PATH_OK, baibulo_resource_path(pool, "/assets/image.png", NULL, &rel));
    ASSERT_STR_EQ("assets/image.png", rel);
    ASSERT_INT_EQ(BAIBULO_PATH_OK, baibulo_resource_path(pool, "/a/.well-known/...", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_EMPTY, baibulo_resource_path(pool, "/", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_EMPTY, baibulo_resource_path(pool, "/assets/", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_INVALID, baibulo_resource_path(pool, "/a/../b", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_INVALID, baibulo_resource_path(pool, "/a/./b", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_INVALID, baibulo_resource_path(pool, "/..", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_INVALID, baibulo_resource_path(pool, "/a//b", NULL, &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_INVALID, baibulo_resource_path(pool, "a/b", NULL, &rel));
}

TEST(resource_path_with_prefix) {
    const char *rel;

    ASSERT_INT_EQ(BAIBULO_PATH_OK,
                  baibulo_resource_path(pool, "/hello/assets/image.png", "/hello", &rel));
    ASSERT_STR_EQ("assets/image.png", rel);
    ASSERT_INT_EQ(BAIBULO_PATH_OK,
                  baibulo_resource_path(pool, "/hello/assets/image.png", "/hello/", &rel));
    ASSERT_STR_EQ("assets/image.png", rel);
    ASSERT_INT_EQ(BAIBULO_PATH_NO_PREFIX,
                  baibulo_resource_path(pool, "/helloworld/x", "/hello", &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_NO_PREFIX,
                  baibulo_resource_path(pool, "/other/x", "/hello", &rel));
    ASSERT_INT_EQ(BAIBULO_PATH_EMPTY, baibulo_resource_path(pool, "/hello", "/hello", &rel));
}

TEST(file_path_stays_below_root) {
    ASSERT_STR_EQ("/srv/b/assets/image.png/TST-1",
                  baibulo_file_path(pool, "/srv/b", "assets/image.png", "TST-1"));
    ASSERT_STR_EQ("/srv/b/assets/image.png",
                  baibulo_file_path(pool, "/srv/b", "assets/image.png", NULL));
    ASSERT_STR_EQ(NULL, baibulo_file_path(pool, "/srv/b", "../etc/passwd", NULL));
    ASSERT_STR_EQ(NULL, baibulo_file_path(pool, "/srv/b", "/etc/passwd", NULL));
    ASSERT_STR_EQ(NULL, baibulo_file_path(pool, "/srv/b", "assets/image.png", ".."));
    ASSERT_STR_EQ(NULL, baibulo_file_path(pool, "/srv/b", "assets", "../../x"));
}

void run_storage_tests(void)
{
    RUN(version_validation);
    RUN(resource_path_without_prefix);
    RUN(resource_path_with_prefix);
    RUN(file_path_stays_below_root);
}
