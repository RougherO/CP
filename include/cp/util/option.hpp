#pragma once
/// @file
/// @brief cp::util::Option: a value or nothing, as Rust's `Option`. `Option<T&>` holds a reference, which
/// `std::optional` cannot before C++26.
/// @code
/// util::Option<int> best = util::None;
/// if (best.is_some()) { io::writeln(best.unwrap()); }
/// int k = best.unwrap_or(-1);
/// util::Option<io::writer&> tied = io::out;
/// @endcode
/// @par Caveats
/// - unwrap(), `*` and `->` on `None` stop the program under CP_DEBUG; without it, they are undefined behaviour.
/// - `==` compares an option with another of the same type, with `None`, or with a value (`best == 5`); `std::hash`
///   hashes the value. `Option<T&>` compares and hashes the referenced objects.
#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

#include "cp/debug/check.hpp"

namespace cp::util {

/// @brief The type of None.
struct none_t {
    explicit constexpr none_t() = default;
};

/// @brief An option holding nothing: `Option<int> x = None;`.
inline constexpr none_t None {};  // NOLINT(readability-identifier-naming): Rust's name

template <class T>
class Option;

namespace detail {

/// @brief True for the options, which `==` against a value must not take as the value.
template <class U>
inline constexpr bool is_option_v = false;

template <class T>
inline constexpr bool is_option_v<Option<T>> = true;

}  // namespace detail

/// @brief A `T`, or nothing.
template <class T>
class Option {
public:
    /// @brief None.
    constexpr Option() noexcept = default;

    /// @brief None.
    explicit(false) constexpr Option(none_t /*none*/) noexcept { }

    /// @brief Holds a `T` built from `value`; implicit when `U` converts to `T` implicitly.
    template <class U = std::remove_cv_t<T>>
        requires std::constructible_from<T, U&&> && (!std::same_as<std::remove_cvref_t<U>, Option>)
    explicit(!std::is_convertible_v<U&&, T>) constexpr Option(U&& value)
        : m_value(std::in_place, std::forward<U>(value)) { }

    /// @brief Holds a `T` built in place from `args`, for types that cannot be moved.
    template <class... Args>
        requires std::constructible_from<T, Args&&...>
    explicit constexpr Option(std::in_place_t /*tag*/, Args&&... args)
        : m_value(std::in_place, std::forward<Args>(args)...) { }

    /// @brief Replaces the contents with a `T` built in place from `args`; returns it.
    template <class... Args>
        requires std::constructible_from<T, Args&&...>
    constexpr auto emplace(Args&&... args) -> T& {
        return m_value.emplace(std::forward<Args>(args)...);
    }

    /// @brief True if it holds a value.
    [[nodiscard]] constexpr auto is_some() const noexcept -> bool {
        return m_value.has_value();
    }

    /// @brief True if it holds nothing.
    [[nodiscard]] constexpr auto is_none() const noexcept -> bool {
        return !m_value.has_value();
    }

    /// @brief is_some().
    constexpr explicit operator bool() const noexcept {
        return is_some();
    }

    /// @brief The value.
    [[nodiscard]] constexpr auto unwrap() & -> T& {
        CP_CHECK(is_some());
        return *m_value;  // NOLINT(bugprone-unchecked-optional-access): CP_CHECK above
    }

    /// @brief The value.
    [[nodiscard]] constexpr auto unwrap() const& -> T const& {
        CP_CHECK(is_some());
        return *m_value;  // NOLINT(bugprone-unchecked-optional-access): CP_CHECK above
    }

    /// @brief The value, moved out.
    [[nodiscard]] constexpr auto unwrap() && -> T&& {
        CP_CHECK(is_some());
        return std::move(*m_value);  // NOLINT(bugprone-unchecked-optional-access): CP_CHECK above
    }

    /// @brief The value, or a `T` built from `fallback` if there is none.
    template <class U = std::remove_cv_t<T>>
    constexpr auto unwrap_or(U&& fallback) const& -> T {
        return is_some() ? *m_value : static_cast<T>(std::forward<U>(fallback));
    }

    /// @brief The value moved out, or a `T` built from `fallback` if there is none.
    template <class U = std::remove_cv_t<T>>
    constexpr auto unwrap_or(U&& fallback) && -> T {
        return is_some() ? std::move(*m_value) : static_cast<T>(std::forward<U>(fallback));
    }

    /// @brief unwrap().
    constexpr auto operator*() & -> T& {
        return unwrap();
    }

    /// @brief unwrap().
    constexpr auto operator*() const& -> T const& {
        return unwrap();
    }

    /// @brief unwrap(), moved out.
    constexpr auto operator*() && -> T&& {
        return std::move(*this).unwrap();
    }

    /// @brief The value's members.
    constexpr auto operator->() -> T* {
        return std::addressof(unwrap());
    }

    /// @brief The value's members.
    constexpr auto operator->() const -> T const* {
        return std::addressof(unwrap());
    }

    /// @brief Equal if both are `None` or both hold equal values.
    friend constexpr auto operator==(Option const& lhs, Option const& rhs) -> bool {
        return lhs.m_value == rhs.m_value;
    }

    /// @brief True if `lhs` is `None`.
    friend constexpr auto operator==(Option const& lhs, none_t /*none*/) noexcept -> bool {
        return lhs.is_none();
    }

    /// @brief True if `lhs` holds a value equal to `value`.
    template <class U>
        requires(!detail::is_option_v<U>)
    friend constexpr auto operator==(Option const& lhs, U const& value) -> bool {
        return lhs.m_value == value;
    }

    /// @brief Exchanges the contents of `lhs` and `rhs`.
    friend constexpr void swap(Option& lhs, Option& rhs) noexcept(noexcept(lhs.m_value.swap(rhs.m_value))) {
        lhs.m_value.swap(rhs.m_value);
    }

private:
    std::optional<T> m_value;
};

/// @brief A reference to a `T`, or nothing.
template <class T>
class Option<T&> {
public:
    /// @brief None.
    constexpr Option() noexcept = default;

    /// @brief None.
    explicit(false) constexpr Option(none_t /*none*/) noexcept { }

    /// @brief Refers to `ref`.
    explicit(false) constexpr Option(T& ref) noexcept : m_ptr(std::addressof(ref)) { }

    /// @brief True if it refers to something.
    [[nodiscard]] constexpr auto is_some() const noexcept -> bool {
        return m_ptr != nullptr;
    }

    /// @brief True if it refers to nothing.
    [[nodiscard]] constexpr auto is_none() const noexcept -> bool {
        return m_ptr == nullptr;
    }

    /// @brief is_some().
    constexpr explicit operator bool() const noexcept {
        return is_some();
    }

    /// @brief The referenced object.
    [[nodiscard]] constexpr auto unwrap() const -> T& {
        CP_CHECK(is_some());
        return *m_ptr;
    }

    /// @brief The referenced object, or `fallback` if there is none.
    constexpr auto unwrap_or(T& fallback) const noexcept -> T& {
        return is_some() ? *m_ptr : fallback;
    }

    /// @brief unwrap().
    constexpr auto operator*() const -> T& {
        return unwrap();
    }

    /// @brief The referenced object's members.
    constexpr auto operator->() const -> T* {
        return std::addressof(unwrap());
    }

    /// @brief Equal if both are `None` or both refer to equal objects.
    friend constexpr auto operator==(Option const& lhs, Option const& rhs) -> bool {
        return lhs.is_some() == rhs.is_some() && (lhs.is_none() || *lhs.m_ptr == *rhs.m_ptr);
    }

    /// @brief True if `lhs` is `None`.
    friend constexpr auto operator==(Option const& lhs, none_t /*none*/) noexcept -> bool {
        return lhs.is_none();
    }

    /// @brief True if `lhs` refers to an object equal to `value`.
    template <class U>
        requires(!detail::is_option_v<U>)
    friend constexpr auto operator==(Option const& lhs, U const& value) -> bool {
        return lhs.is_some() && *lhs.m_ptr == value;
    }

private:
    T* m_ptr = nullptr;
};

}  // namespace cp::util

/// @brief Hash of an option: of its value (of the referenced object for `Option<T&>`), or 0 for `None`.
template <class T>
    requires std::is_default_constructible_v<std::hash<std::remove_cvref_t<T>>>
struct std::hash<cp::util::Option<T>> {
    /// @brief Hash of `held`.
    auto operator()(cp::util::Option<T> const& held) const -> std::size_t {
        return held.is_some() ? std::hash<std::remove_cvref_t<T>> {}(held.unwrap()) : 0;
    }
};
