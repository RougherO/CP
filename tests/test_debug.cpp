// CP_CHECK; a failing check runs in a child process whose standard streams are pipes.
#include <string>
#include <type_traits>

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>

#include "cp/debug/check.hpp"
#include "fd_helpers.hpp"

TEST_CASE("CP_CHECK evaluates its condition only under CP_DEBUG", "[debug]") {
    int calls    = 0;
    auto counted = [&calls] {
        return ++calls > 0;
    };
    CP_CHECK(counted());
    CP_CHECK(std::is_same_v<int, signed>);  // commas inside the condition
    REQUIRE(calls == CP_DEBUG);
}

#if CP_DEBUG
TEST_CASE("a failed check aborts with its line and condition on standard error", "[debug]") {
    int const check_line = __LINE__ + 1;
    auto child           = test::run_child("", [] { CP_CHECK(1 + 1 == 3); });
    CAPTURE(child.err);
    REQUIRE(child.aborted);
    REQUIRE(child.err.find("test_debug.cpp:" + std::to_string(check_line)) != std::string::npos);
    REQUIRE(child.err.find("check failed: 1 + 1 == 3\n") != std::string::npos);
}
#endif
