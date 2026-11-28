#pragma once
/// @file
/// @brief Integers written as decimal text.
#include <algorithm>
#include <array>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>

#include "cp/aliases/aliases.hpp"

#ifdef __SSE2__
#  include <bit>

#  include <emmintrin.h>
#endif

namespace cp::io::detail {

/// @brief 2^`bits` / `divisor`, rounded up: `x * reciprocal(bits, divisor) >> bits` is `x / divisor`.
constexpr auto reciprocal(int bits, std::uint64_t divisor) noexcept -> std::uint64_t {
    return ((std::uint64_t { 1 } << bits) / divisor) + 1;
}

/// @brief Writes the digits of `value`; returns the end.
template <std::unsigned_integral U>
    requires(std::numeric_limits<U>::digits <= std::numeric_limits<std::uint32_t>::digits)
[[gnu::always_inline]] inline auto write_digits(char* first, U value) noexcept -> char* {
    constexpr std::size_t k_base  = 10;
    static constexpr auto k_pairs = [] {  // "00", "01", …, "99"
        std::array<char, 2 * k_base * k_base> pairs {};
        for (std::size_t pair = 0; pair < k_base * k_base; ++pair) {
            pairs[2 * pair]       = static_cast<char>('0' + (pair / k_base));
            pairs[(2 * pair) + 1] = static_cast<char>('0' + (pair % k_base));
        }
        return pairs;
    }();

    // Scale: number / 10^k in fixed point, leaving one or two digits before the point and `pairs` pairs after it.
    constexpr int k_fraction_bits = std::numeric_limits<std::uint32_t>::digits;
    constexpr std::uint64_t k_1e2 = 100;
    constexpr std::uint64_t k_1e4 = 10'000;
    constexpr std::uint64_t k_1e6 = 1'000'000;
    constexpr std::uint64_t k_1e8 = 100'000'000;
    constexpr int k_1e6_bits      = 48;  // more bits than 32 for precision; with the +1 after the shift, exact for
    constexpr int k_1e8_bits      = 57;  // every u32 (checked exhaustively)
    std::uint64_t const number    = value;
    std::uint64_t scaled          = 0;
    int pairs                     = 0;

    if (number < k_1e2) {
        scaled = number << k_fraction_bits;
    } else if (number < k_1e4) {
        scaled = number * reciprocal(k_fraction_bits, k_1e2);
        pairs  = 1;
    } else if (number < k_1e6) {
        scaled = number * reciprocal(k_fraction_bits, k_1e4);
        pairs  = 2;
    } else if (number < k_1e8) {
        scaled = ((number * reciprocal(k_1e6_bits, k_1e6)) >> (k_1e6_bits - k_fraction_bits)) + 1;
        pairs  = 3;
    } else {
        scaled = ((number * reciprocal(k_1e8_bits, k_1e8)) >> (k_1e8_bits - k_fraction_bits)) + 1;
        pairs  = 4;
    }

    // The digits before the point: one or two.
    auto const leading = static_cast<std::size_t>(scaled >> k_fraction_bits);
    if (leading < k_base) {
        *first++ = static_cast<char>('0' + leading);
    } else {
        first = std::copy_n(&k_pairs[2 * leading], 2, first);
    }

    // The digits after it, two at a time.
    for (; pairs > 0; --pairs) {
        scaled = std::uint64_t { static_cast<std::uint32_t>(scaled) } * k_1e2;  // the next two digits move up
        first  = std::copy_n(&k_pairs[2 * static_cast<std::size_t>(scaled >> k_fraction_bits)], 2, first);
    }
    return first;
}

#ifdef __SSE2__
// NOLINTBEGIN(portability-simd-intrinsics): the SSE2 path; the #else branch is the portable one
/// @brief The 8 digits of `value`, one per 16-bit lane, most significant first (Muła's method).
/// @pre `value` < 10^8.
inline auto digit_lanes(std::uint32_t value) noexcept -> __m128i {
    // Lane by lane, 4 * half * reciprocal(bits, 10^k) >> 16, then * 2^(30 - bits) >> 16: the half divided by 10^k.
    constexpr std::array<std::uint16_t, 8> k_reciprocals {
        reciprocal(23, 1000), reciprocal(19, 100), reciprocal(17, 10), 1U << 15,
        reciprocal(23, 1000), reciprocal(19, 100), reciprocal(17, 10), 1U << 15,
    };
    constexpr std::array<std::uint16_t, 8> k_shifts {
        1U << (30 - 23), 1U << (30 - 19), 1U << (30 - 17), 1U << (30 - 15),
        1U << (30 - 23), 1U << (30 - 19), 1U << (30 - 17), 1U << (30 - 15),
    };
    constexpr std::uint32_t k_1e4 = 10'000;
    constexpr int k_1e4_bits      = 45;  // the most whose reciprocal fits a 32-bit lane
    constexpr std::int16_t k_base = 10;
    constexpr int k_lane_bits     = std::numeric_limits<std::uint16_t>::digits;

    // Two 4-digit halves: value / 10^4 and value % 10^4.
    __m128i const whole = _mm_cvtsi32_si128(static_cast<int>(value));
    __m128i const high  = _mm_srli_epi64(
        _mm_mul_epu32(whole, _mm_set1_epi32(static_cast<int>(reciprocal(k_1e4_bits, k_1e4)))), k_1e4_bits);
    __m128i const low = _mm_sub_epi32(whole, _mm_mul_epu32(high, _mm_set1_epi32(k_1e4)));

    // Each half copied into four lanes and divided by 1000, 100, 10 and 1: its leading 1, 2, 3 and 4 digits.
    __m128i const halves   = _mm_slli_epi64(_mm_unpacklo_epi16(high, low), 2);  // 4 * each half
    __m128i const spread   = _mm_unpacklo_epi32(_mm_unpacklo_epi16(halves, halves), _mm_unpacklo_epi16(halves, halves));
    __m128i const prefixes = _mm_mulhi_epu16(_mm_mulhi_epu16(spread, std::bit_cast<__m128i>(k_reciprocals)),
                                             std::bit_cast<__m128i>(k_shifts));

    // Each digit: its prefix minus 10 times the prefix before it.
    return _mm_sub_epi16(prefixes, _mm_slli_epi64(_mm_mullo_epi16(prefixes, _mm_set1_epi16(k_base)), k_lane_bits));
}

/// @brief Writes the digits of `value`; returns the end.
/// @pre std::numeric_limits<U>::digits10 + 1 bytes are writable at `first`; those past the end may change.
template <std::unsigned_integral U>
    requires(std::numeric_limits<U>::digits == std::numeric_limits<std::uint64_t>::digits)
[[gnu::always_inline]] inline auto write_digits(char* first, U value) noexcept -> char* {
    // Up to 10 digits: the 32-bit path is faster.
    if (value <= std::numeric_limits<std::uint32_t>::max()) {
        return write_digits(first, static_cast<std::uint32_t>(value));
    }

    // The last 16 digits as characters, leading zeros included; `top` holds the digits before them (up to 4).
    constexpr std::uint64_t k_1e8 = 100'000'000;
    std::uint64_t const top       = value / (k_1e8 * k_1e8);
    std::uint64_t const low       = value - (top * k_1e8 * k_1e8);
    std::uint64_t const middle    = low / k_1e8;
    __m128i const digits =
        _mm_add_epi8(_mm_packus_epi16(digit_lanes(static_cast<std::uint32_t>(middle)),
                                      digit_lanes(static_cast<std::uint32_t>(low - (middle * k_1e8)))),
                     _mm_set1_epi8('0'));
    constexpr std::size_t k_lane_width = sizeof(__m128i);
    alignas(__m128i) std::array<char, 2 * k_lane_width> buffer {};
    _mm_store_si128(reinterpret_cast<__m128i*>(buffer.data()), digits);

    // 17 to 20 digits: the top digits, then all 16.
    if (top != 0) {
        first = write_digits(first, static_cast<std::uint32_t>(top));
        return std::copy_n(buffer.data(), k_lane_width, first);
    }

    // 10 to 16 digits: the 16 without their leading zeros.
    auto const zeros         = static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpeq_epi8(digits, _mm_set1_epi8('0'))));
    auto const leading_zeros = static_cast<std::size_t>(std::countr_one(zeros));
    std::copy_n(buffer.data() + leading_zeros, k_lane_width, first);  // branch-free
    return first + (k_lane_width - leading_zeros);
}

// NOLINTEND(portability-simd-intrinsics)
#else
/// @brief Writes the digits of `value`; returns the end.
/// @pre std::numeric_limits<U>::digits10 + 1 bytes are writable at `first`.
template <std::unsigned_integral U>
    requires(std::numeric_limits<U>::digits == std::numeric_limits<std::uint64_t>::digits)
[[gnu::always_inline]] inline auto write_digits(char* first, U value) noexcept -> char* {
    if (value <= std::numeric_limits<std::uint32_t>::max()) {
        return write_digits(first, static_cast<std::uint32_t>(value));
    }
    return std::to_chars(first, first + std::numeric_limits<U>::digits10 + 1, value).ptr;
}
#endif

/// @brief Writes the digits of `value`; returns the end.
/// @pre std::numeric_limits<U>::digits10 + 1 bytes are writable at `first`; those past the end may change.
template <std::unsigned_integral U>
    requires(std::numeric_limits<U>::digits == std::numeric_limits<aliases::u128>::digits)
auto write_digits(char* first, U value) noexcept -> char* {
    if (value <= std::numeric_limits<std::uint64_t>::max()) {
        return write_digits(first, static_cast<std::uint64_t>(value));
    }
    return std::to_chars(first, first + std::numeric_limits<U>::digits10 + 1, value).ptr;
}

/// @brief Writes `value` in decimal at `first`, with '-' if negative; returns the end.
/// @pre std::numeric_limits<std::make_unsigned_t<T>>::digits10 + 2 bytes are writable at `first`; those past the end
/// may change.
template <std::integral T>
[[gnu::always_inline]] inline auto format_int(char* first, T value) noexcept -> char* {
    // The sign: written always, kept only if negative.
    bool const negative  = std::cmp_less(value, 0);
    *first               = '-';
    first               += static_cast<int>(negative);  // branch-free

    // The digits of the magnitude.
    using U        = std::make_unsigned_t<T>;
    auto magnitude = static_cast<U>(value);
    if (negative) {
        magnitude = static_cast<U>(U {} - magnitude);
    }
    return write_digits(first, magnitude);
}

}  // namespace cp::io::detail
