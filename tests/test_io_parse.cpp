#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "cp/aliases/aliases.hpp"
#include "cp/io/parse.hpp"

namespace io = cp::io;

using Catch::Generators::as;
using Catch::Generators::table;

namespace {

constexpr int k_untouched = 7;  // the value before a parse; a failure must leave it

template <class T>
struct Parsed {
    std::errc error;
    T value;
    std::size_t length;  // how far the cursor moved
};

// A literal or std::string `text` is followed by a '\0', as the reader's input is.
template <class T>
auto read_int(std::string_view text, unsigned base = 10) -> Parsed<T> {
    char const* cursor    = text.data();
    T value               = k_untouched;
    std::errc const error = io::detail::parse_int(cursor, value, base);
    return { error, value, static_cast<std::size_t>(cursor - text.data()) };
}

template <class F>
auto read_float(std::string_view text, std::chars_format format = std::chars_format::general) -> Parsed<F> {
    char const* cursor    = text.data();
    F value               = k_untouched;
    std::errc const error = io::detail::parse_float(cursor, text.data() + text.size(), value, format);
    return { error, value, static_cast<std::size_t>(cursor - text.data()) };
}

template <class T>
void check_parsed(Parsed<T> const& parsed, T value, std::size_t length) {
    CHECK(parsed.error == std::errc {});
    CHECK(parsed.value == value);
    CHECK(parsed.length == length);
}

template <class T>
void check_failed(Parsed<T> const& parsed, std::errc error) {
    CHECK(parsed.error == error);
    CHECK(parsed.value == k_untouched);
    CHECK(parsed.length == 0);
}

// The decimal digits of `value` >= 0.
template <class T>
auto decimal(T value) -> std::string {
    std::string digits;
    do {
        digits.push_back(static_cast<char>('0' + static_cast<int>(value % 10)));
        value /= 10;
    } while (value != 0);
    std::ranges::reverse(digits);
    return digits;
}

// The decimal digits of one more than `digits`.
auto plus_one(std::string digits) -> std::string {
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (*it != '9') {
            ++*it;
            return digits;
        }
        *it = '0';
    }
    return '1' + digits;
}

}  // namespace

TEMPLATE_TEST_CASE("integer limits parse; one past them is out of range",
                   "[io][parse]",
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
    using Limits               = std::numeric_limits<TestType>;
    std::string const max_text = decimal(Limits::max());
    check_parsed(read_int<TestType>(max_text), Limits::max(), max_text.size());
    check_failed(read_int<TestType>(plus_one(max_text)), std::errc::result_out_of_range);

    if constexpr (Limits::is_signed) {
        std::string const min_text = "-" + plus_one(max_text);
        check_parsed(read_int<TestType>(min_text), Limits::min(), min_text.size());
        check_failed(read_int<TestType>("-" + plus_one(plus_one(max_text))), std::errc::result_out_of_range);
    } else {
        check_failed(read_int<TestType>("-1"), std::errc::invalid_argument);
    }
}

TEST_CASE("integer signs", "[io][parse]") {
    check_parsed(read_int<int>("-5"), -5, 2);
    check_parsed(read_int<int>("+5"), 5, 2);
}

TEST_CASE("text without digits is not an integer", "[io][parse]") {
    auto const text = GENERATE(as<std::string_view> {}, "+-1", "-", "+", "", " 5");
    check_failed(read_int<int>(text), std::errc::invalid_argument);
}

TEST_CASE("an integer ends at the first byte that is not a digit", "[io][parse]") {
    check_parsed(read_int<int>("12abc"), 12, 2);
    check_parsed(read_int<int>("1g", 16), 1, 1);
}

TEST_CASE("leading zeros do not count toward the limit", "[io][parse]") {
    std::string const text = std::string(30, '0') + "127";
    check_parsed(read_int<std::int8_t>(text), std::int8_t { 127 }, text.size());
}

TEST_CASE("integers in bases 2 to 36", "[io][parse]") {
    auto const [text, base, value] = GENERATE(table<std::string_view, unsigned, int>({
        { "1011", 2, 11 },
        { "ff", 16, 255 },
        { "FF", 16, 255 },
        { "zZ", 36, 1295 },
    }));
    check_parsed(read_int<int>(text, base), value, text.size());
}

TEST_CASE("a base bounds digits and range", "[io][parse]") {
    check_parsed(read_int<std::int8_t>("-80", 16), std::int8_t { -128 }, 3);
    check_failed(read_int<std::int8_t>("80", 16), std::errc::result_out_of_range);
    check_failed(read_int<int>("8", 8), std::errc::invalid_argument);
}

TEST_CASE("digit values", "[io][parse]") {
    auto const [digit, value] = GENERATE(table<char, unsigned>({
        { '0', 0 },
        { '9', 9 },
        { 'a', 10 },
        { 'A', 10 },
        { 'z', 35 },
        { 'Z', 35 },
    }));
    CHECK(io::detail::digit_value(digit) == value);
}

TEST_CASE("bytes next to the digit ranges are not digits", "[io][parse]") {
    char const outside = GENERATE('/', ':', '@', '[', '`', '{', '\0', '\xff');
    CHECK(io::detail::digit_value(outside) == 36);
}

TEST_CASE("floating-point numbers", "[io][parse]") {
    auto const [text, value] = GENERATE(table<std::string_view, double>({
        { "1.5", 1.5 },
        { "-2.5e3", -2500.0 },
        { "+0.25", 0.25 },
    }));
    check_parsed(read_float<double>(text), value, text.size());
}

TEST_CASE("infinity and NaN", "[io][parse]") {
    CHECK(std::isinf(read_float<double>("inf").value));
    CHECK(std::isnan(read_float<double>("nan").value));
}

TEST_CASE("floats that fail", "[io][parse]") {
    check_failed(read_float<double>("+-1"), std::errc::invalid_argument);
    check_failed(read_float<double>("+"), std::errc::invalid_argument);
    check_failed(read_float<double>("1e400"), std::errc::result_out_of_range);
    check_failed(read_float<float>("1e39"), std::errc::result_out_of_range);
}

TEST_CASE("the float format and the end of the text bound a float", "[io][parse]") {
    check_parsed(read_float<double>("1e5", std::chars_format::fixed), 1.0, 1);
    check_failed(read_float<double>("1.5", std::chars_format::scientific), std::errc::invalid_argument);
    check_parsed(read_float<double>(std::string_view("123").substr(0, 2)), 12.0, 2);  // a digit follows the end
}
