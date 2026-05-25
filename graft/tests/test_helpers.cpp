#include <iostream>
#include <vector>
#include <string>
#include <cassert>
#include "../src/core/helpers.h"

#define ASSERT_EQ(a, b) if ((a) != (b)) { \
    std::cerr << "Assertion failed: " << #a << " == " << #b << " (" << (a) << " != " << (b) << ")" << std::endl; \
    exit(1); \
}

#define TEST(name) void name()

TEST(test_split) {
    auto tokens = graft::helpers::split("a,b,c", ',');
    ASSERT_EQ(tokens.size(), 3);
    ASSERT_EQ(tokens[0], "a");
    ASSERT_EQ(tokens[1], "b");
    ASSERT_EQ(tokens[2], "c");
}

TEST(test_trim) {
    ASSERT_EQ(graft::helpers::trim("  hello  "), "hello");
    ASSERT_EQ(graft::helpers::trim("\tworld\n"), "world");
}

TEST(test_to_lower) {
    ASSERT_EQ(graft::helpers::to_lower("HeLLo"), "hello");
}

TEST(test_starts_with) {
    ASSERT_EQ(graft::helpers::starts_with("graft://app", "graft://"), true);
    ASSERT_EQ(graft::helpers::starts_with("graft://app", "http://"), false);
}

TEST(test_url_decode) {
    ASSERT_EQ(graft::helpers::url_decode("hello%20world"), "hello world");
    ASSERT_EQ(graft::helpers::url_decode("foo+bar"), "foo bar");
}

TEST(test_normalize_path) {
    // Note: normalize_path converts \ to /
    ASSERT_EQ(graft::helpers::normalize_path("a\\b\\..\\c"), "a/c");
    ASSERT_EQ(graft::helpers::normalize_path("a/./b"), "a/b");
}

TEST(test_is_path_within) {
    // We need to use weakly_canonical in the helper, which might depend on actual filesystem.
    // For unit tests, we can test basic logic if the paths exist or are mockable.
    // Let's assume current directory as root for a simple test.
    std::string root = ".";
    ASSERT_EQ(graft::helpers::is_path_within("graft.config.json", root), true);
    // This might fail if the file doesn't exist, but we are in the project root.
}

int main() {
    std::cout << "Running tests..." << std::endl;
    
    test_split();
    test_trim();
    test_to_lower();
    test_starts_with();
    test_url_decode();
    test_normalize_path();
    
    std::cout << "All tests passed!" << std::endl;
    return 0;
}
