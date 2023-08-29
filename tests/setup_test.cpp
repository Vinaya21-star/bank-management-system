#include <gtest/gtest.h>

// Shows that the build and the test runner work before there is any code.
TEST(Setup, BuildsAsCpp20) { EXPECT_GE(__cplusplus, 202002L); }
