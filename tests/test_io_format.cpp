#include <array>
#include <charconv>
#include <cstdint>
#include <limits>
#include <string>
#include <system_error>
#include <type_traits>
#include <vector>

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include "cp/aliases/aliases.hpp"
#include "cp/io/format.hpp"
#include "cp/io/parse.hpp"

namespace io = cp::io;

using Catch::Generators::random;
using Catch::Generators::range;
using Catch::Generators::take;

namespace {

// format_int's text, written into exactly the bytes its precondition asks for: ASan stops a write past them.
template <class T>
auto formatted(T value) -> std::string {
    std::vector<char> buffer(std::numeric_limits<std::make_unsigned_t<T>>::digits10 + 2);
    char* const end = io::detail::format_int(buffer.data(), value);
    return { buffer.data(), end };
}

template <class T>
auto expected(T value) -> std::string {
    std::array<char, 64> buffer {};
    auto const [end, error] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    REQUIRE(error == std::errc {});
    return { buffer.data(), end };
}

}  // namespace

TEMPLATE_TEST_CASE("integer limits and zero",
                   "[io][format]",
                   std::int8_t,
                   std::uint8_t,
                   std::int16_t,
                   std::uint16_t,
                   std::int32_t,
                   std::uint32_t,
                   std::int64_t,
                   std::uint64_t,
                   cp::aliases::i128,
                   cp::aliases::u128) {
    using Limits         = std::numeric_limits<TestType>;
    TestType const value = GENERATE(Limits::min(), Limits::max(), TestType {});
    CHECK(formatted(value) == expected(value));
}

TEST_CASE("every digit count, at its boundaries", "[io][format]") {
    int const digits    = GENERATE(range(1, 20));
    std::uint64_t power = 1;
    for (int i = 1; i < digits; ++i) {
        power *= 10;
    }
    std::uint64_t const value = GENERATE_COPY(power - 1, power, power + 1);
    CHECK(formatted(value) == expected(value));
}

TEST_CASE("random integers", "[io][format]") {
    SECTION("int64") {
        auto const value = GENERATE(
            take(1000, random(std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::max())));
        CHECK(formatted(value) == expected(value));
    }
    SECTION("int32") {
        auto const value = GENERATE(
            take(1000, random(std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max())));
        CHECK(formatted(value) == expected(value));
    }
    SECTION("uint64 below 10^16") {
        auto const value = GENERATE(take(1000, random(std::uint64_t { 0 }, std::uint64_t { 9'999'999'999'999'999 })));
        CHECK(formatted(value) == expected(value));
    }
}

TEST_CASE("formatting then parsing gives the value back", "[io][format]") {
    auto const value = GENERATE(
        take(1000, random(std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::max())));
    std::string const text = formatted(value) + ' ';  // parse_int stops at a byte that is not a digit
    char const* cursor     = text.data();
    std::int64_t parsed    = 0;
    REQUIRE(io::detail::parse_int(cursor, parsed) == std::errc {});
    CHECK(parsed == value);
}
