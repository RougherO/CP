#pragma once
/// @file
/// @brief Short integer names (`i64`, `u128`, `usize`, …) and literals from 32 bits up (`5_i64`, `1_u128`, `3_uz`),
/// in cp::aliases. cp/all.hpp includes them and opens the namespace.
/// @par Caveats
/// - `i128` and `u128` are the compiler's `__int128`: cp's I/O reads and writes them, `std::cout` cannot.
/// - A literal that does not fit its type does not compile (`9223372036854775808_i64`). Literals take decimal, `0x`,
///   `0b` and octal digits, with `'` separators.
/// - A literal is never negative: `-5_i64` is `-(5_i64)`, as with every C++ literal, so the smallest `i128` has no
///   literal; use `std::numeric_limits<i128>::min()`.
/// - No `_i8`/`_i16`/`_u8`/`_u16`: any arithmetic on those types gives an `int` anyway.
/// - `_uz` is C++23's built-in `uz` suffix, available from C++20.
#include <cstddef>
#include <cstdint>

#include "cp/detail/integer.hpp"

namespace cp::aliases {

// NOLINTBEGIN(readability-identifier-naming): contestants' shorthands, as Rust's
using i8                 = std::int8_t;        ///< 8-bit signed integer.
using i16                = std::int16_t;       ///< 16-bit signed integer.
using i32                = std::int32_t;       ///< 32-bit signed integer.
using i64                = std::int64_t;       ///< 64-bit signed integer.
using u8                 = std::uint8_t;       ///< 8-bit unsigned integer.
using u16                = std::uint16_t;      ///< 16-bit unsigned integer.
using u32                = std::uint32_t;      ///< 32-bit unsigned integer.
using u64                = std::uint64_t;      ///< 64-bit unsigned integer.
__extension__ using i128 = __int128;           ///< 128-bit signed integer (`__extension__`: no `-pedantic` warning).
__extension__ using u128 = unsigned __int128;  ///< 128-bit unsigned integer.
using isize              = std::ptrdiff_t;     ///< Signed size: differences of indices and pointers.
using usize              = std::size_t;        ///< Unsigned size.
// NOLINTEND(readability-identifier-naming)

inline namespace literals {

/// @brief A cp::aliases::i32 constant.
template <char... Cs>
constexpr auto operator""_i32() noexcept {
    return detail::int_literal<i32, Cs...>();
}

/// @brief A cp::aliases::i64 constant.
template <char... Cs>
constexpr auto operator""_i64() noexcept {
    return detail::int_literal<i64, Cs...>();
}

/// @brief A cp::aliases::i128 constant.
template <char... Cs>
constexpr auto operator""_i128() noexcept {
    return detail::int_literal<i128, Cs...>();
}

/// @brief A cp::aliases::u32 constant.
template <char... Cs>
constexpr auto operator""_u32() noexcept {
    return detail::int_literal<u32, Cs...>();
}

/// @brief A cp::aliases::u64 constant.
template <char... Cs>
constexpr auto operator""_u64() noexcept {
    return detail::int_literal<u64, Cs...>();
}

/// @brief A cp::aliases::u128 constant.
template <char... Cs>
constexpr auto operator""_u128() noexcept {
    return detail::int_literal<u128, Cs...>();
}

/// @brief A cp::aliases::isize constant.
template <char... Cs>
constexpr auto operator""_iz() noexcept {
    return detail::int_literal<isize, Cs...>();
}

/// @brief A cp::aliases::usize constant (the built-in `uz` suffix from C++23).
template <char... Cs>
constexpr auto operator""_uz() noexcept {
    return detail::int_literal<usize, Cs...>();
}

}  // namespace literals

}  // namespace cp::aliases
