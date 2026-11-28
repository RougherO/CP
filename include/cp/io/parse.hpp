#pragma once
/// @file
/// @brief Integers in bases 2–36 and floating-point numbers, read from text.
#include <algorithm>
#include <charconv>
#include <concepts>
#include <limits>
#include <system_error>
#include <type_traits>

#include "cp/debug/check.hpp"

namespace cp::io::detail {

/// @brief The value of digit `character` in bases up to 36, either case; 36 if it is not a digit.
constexpr auto digit_value(char character) noexcept -> unsigned {
    constexpr unsigned k_decimal_digits = 10;
    constexpr unsigned k_letters        = 'z' - 'a' + 1;

    unsigned const byte = static_cast<unsigned char>(character);
    if (byte - '0' < k_decimal_digits) {
        return byte - '0';
    }
    unsigned const letter = (byte | ('a' - 'A')) - 'a';  // 'A'-'Z' and 'a'-'z' to 0-25
    return std::min(letter, k_letters) + k_decimal_digits;
}

/// @brief Reads the integer in `base` at `cursor`, with an optional sign, and moves `cursor` past it. On failure,
/// changes nothing.
/// @pre A byte that is not a digit follows the number.
template <std::integral T>
// NOLINTNEXTLINE(readability-magic-numbers): decimal unless told otherwise
[[gnu::always_inline]] inline auto parse_int(char const*& cursor, T& value, unsigned base = 10) noexcept -> std::errc {
    CP_CHECK(2 <= base && base <= 36);
    using U                 = std::make_unsigned_t<T>;
    bool const negative     = std::numeric_limits<T>::is_signed && *cursor == '-';
    bool const has_sign     = negative || *cursor == '+';
    char const* const first = cursor + static_cast<int>(has_sign);  // branch-free

    // magnitude * base + digit fits if magnitude < limit, or == limit and digit <= last_digit
    auto const largest    = static_cast<U>(static_cast<U>(std::numeric_limits<T>::max()) + static_cast<U>(negative));
    auto const limit      = static_cast<U>(largest / base);
    auto const last_digit = static_cast<U>(largest % base);

    U magnitude     = 0;
    char const* end = first;
    for (;; ++end) {
        unsigned const digit = digit_value(*end);
        if (digit >= base) {
            break;
        }
        if (magnitude >= limit) [[unlikely]] {
            if (magnitude > limit || digit > last_digit) {
                return std::errc::result_out_of_range;
            }
        }
        magnitude = static_cast<U>((magnitude * base) + digit);
    }
    if (end == first) {
        return std::errc::invalid_argument;
    }

    if (negative) {
        magnitude = static_cast<U>(U {} - magnitude);
    }
    value  = static_cast<T>(magnitude);
    cursor = end;
    return {};
}

/// @brief Reads the floating-point number at `cursor`, ending by `last`, with an optional sign, and moves `cursor`
/// past it. On failure, changes nothing.
template <std::floating_point F>
[[gnu::always_inline]] inline auto parse_float(char const*& cursor,
                                               char const* last,
                                               F& value,
                                               std::chars_format format = std::chars_format::general) noexcept
    -> std::errc {
    char const* first = cursor;
    if (first != last && *first == '+' && first[1] != '-') {  // from_chars rejects '+'; "+-1" stays rejected
        ++first;
    }
    auto const [stop, error] = std::from_chars(first, last, value, format);
    if (error != std::errc {}) {
        return error;
    }
    cursor = stop;
    return {};
}

}  // namespace cp::io::detail
