#pragma once
/// @file
/// @brief cp::util::Result: a value of `T` (nothing for `void`) or an error `E`, as Rust's `Result`. A plain value
/// converts in; cp::util::Err is the error.
/// @code
/// auto half(int x) -> util::Result<int, std::string> {
///     if (x % 2 != 0) { return util::Err("odd"); }
///     return x / 2;
/// }
/// if (auto h = half(n)) { io::writeln(*h); } else { io::writeln(h.unwrap_err()); }
/// @endcode
/// @par Caveats
/// - unwrap(), `*` and `->` on an error, or unwrap_err() on a value, stop the program under CP_DEBUG; without it,
///   they are undefined behaviour.
/// - Not `[[nodiscard]]`: `io::read(x);` ignores the result on purpose.
/// - `==` compares a result with another of the same type, with an `Err` (equal error) or with a value (equal
///   value); `std::hash` hashes the value or the error.
#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

#include "cp/debug/check.hpp"

namespace cp::util {

/// @brief The type of in_place_err.
struct in_place_err_t {
    explicit constexpr in_place_err_t() = default;
};

/// @brief Builds a result's error in place: `Result<T, E> r(in_place_err, args...);`, as `std::in_place` builds
/// its value.
inline constexpr in_place_err_t in_place_err {};  // NOLINT(readability-identifier-naming): as std::in_place

/// @brief An error on its way into a result: `return Err(e);`.
template <class E>
class Err {
public:
    /// @brief Holds an `E` built from `error`.
    template <class G = E>
        requires std::constructible_from<E, G&&> && (!std::same_as<std::remove_cvref_t<G>, Err>)
    explicit constexpr Err(G&& error) : m_error(std::forward<G>(error)) { }

    /// @brief Holds an `E` built in place from `args`.
    template <class... Args>
        requires std::constructible_from<E, Args&&...>
    explicit constexpr Err(std::in_place_t /*tag*/, Args&&... args) : m_error(std::forward<Args>(args)...) { }

    /// @brief The error.
    [[nodiscard]] constexpr auto error() & noexcept -> E& {
        return m_error;
    }

    /// @brief The error.
    [[nodiscard]] constexpr auto error() const& noexcept -> E const& {
        return m_error;
    }

    /// @brief The error, moved out.
    [[nodiscard]] constexpr auto error() && noexcept -> E&& {
        return std::move(m_error);
    }

private:
    E m_error;
};

/// @brief `Err("odd")` holds a `char const*`; the result it goes into builds its own error from it.
template <class E>
Err(E) -> Err<E>;

template <class T, class E>
class Result;

namespace detail {

/// @brief True for the `Err`s, which a result's value constructor and `==` must not take as the value.
template <class U>
inline constexpr bool is_err_v = false;

template <class E>
inline constexpr bool is_err_v<Err<E>> = true;

/// @brief True for the results, which `==` against a value must not take as the value.
template <class U>
inline constexpr bool is_result_v = false;

template <class T, class E>
inline constexpr bool is_result_v<Result<T, E>> = true;

}  // namespace detail

/// @brief A `T`, or an error `E`.
template <class T, class E>
class Result {
public:
    /// @brief Holds a value-initialised `T`.
    constexpr Result() = default;

    /// @brief Holds a `T` built from `value`; implicit when `U` converts to `T` implicitly.
    template <class U = std::remove_cv_t<T>>
        requires std::constructible_from<T, U&&>
              && (!std::same_as<std::remove_cvref_t<U>, Result>)
              && (!detail::is_err_v<std::remove_cvref_t<U>>)
    explicit(!std::is_convertible_v<U&&, T>) constexpr Result(U&& value)
        : m_value(std::in_place_index<0>, std::forward<U>(value)) { }

    /// @brief Holds an `E` built from the error of `err`.
    template <class G>
        requires std::constructible_from<E, G const&>
    explicit(!std::is_convertible_v<G const&, E>) constexpr Result(Err<G> const& err)
        : m_value(std::in_place_index<1>, err.error()) { }

    /// @brief Holds an `E` built from the error of `err`, moved out.
    template <class G>
        requires std::constructible_from<E, G&&>
    explicit(!std::is_convertible_v<G&&, E>) constexpr Result(Err<G>&& err)
        : m_value(std::in_place_index<1>, std::move(err).error()) { }

    /// @brief Holds a `T` built in place from `args`.
    template <class... Args>
        requires std::constructible_from<T, Args&&...>
    explicit constexpr Result(std::in_place_t /*tag*/, Args&&... args)
        : m_value(std::in_place_index<0>, std::forward<Args>(args)...) { }

    /// @brief Holds an `E` built in place from `args`.
    template <class... Args>
        requires std::constructible_from<E, Args&&...>
    explicit constexpr Result(in_place_err_t /*tag*/, Args&&... args)
        : m_value(std::in_place_index<1>, std::forward<Args>(args)...) { }

    /// @brief Replaces the contents with a `T` built in place from `args`; returns it.
    template <class... Args>
        requires std::constructible_from<T, Args&&...>
    constexpr auto emplace(Args&&... args) -> T& {
        return m_value.template emplace<0>(std::forward<Args>(args)...);
    }

    /// @brief True if it holds a value.
    [[nodiscard]] constexpr auto is_ok() const noexcept -> bool {
        return m_value.index() == 0;
    }

    /// @brief True if it holds an error.
    [[nodiscard]] constexpr auto is_err() const noexcept -> bool {
        return m_value.index() == 1;
    }

    /// @brief is_ok().
    constexpr explicit operator bool() const noexcept {
        return is_ok();
    }

    /// @brief The value.
    [[nodiscard]] constexpr auto unwrap() & -> T& {
        CP_CHECK(is_ok());
        return *std::get_if<0>(&m_value);
    }

    /// @brief The value.
    [[nodiscard]] constexpr auto unwrap() const& -> T const& {
        CP_CHECK(is_ok());
        return *std::get_if<0>(&m_value);
    }

    /// @brief The value, moved out.
    [[nodiscard]] constexpr auto unwrap() && -> T&& {
        CP_CHECK(is_ok());
        return std::move(*std::get_if<0>(&m_value));
    }

    /// @brief The error.
    [[nodiscard]] constexpr auto unwrap_err() & -> E& {
        CP_CHECK(is_err());
        return *std::get_if<1>(&m_value);
    }

    /// @brief The error.
    [[nodiscard]] constexpr auto unwrap_err() const& -> E const& {
        CP_CHECK(is_err());
        return *std::get_if<1>(&m_value);
    }

    /// @brief The error, moved out.
    [[nodiscard]] constexpr auto unwrap_err() && -> E&& {
        CP_CHECK(is_err());
        return std::move(*std::get_if<1>(&m_value));
    }

    /// @brief The value, or a `T` built from `fallback` if there is an error.
    template <class U = std::remove_cv_t<T>>
    constexpr auto unwrap_or(U&& fallback) const& -> T {
        return is_ok() ? *std::get_if<0>(&m_value) : static_cast<T>(std::forward<U>(fallback));
    }

    /// @brief The value moved out, or a `T` built from `fallback` if there is an error.
    template <class U = std::remove_cv_t<T>>
    constexpr auto unwrap_or(U&& fallback) && -> T {
        return is_ok() ? std::move(*std::get_if<0>(&m_value)) : static_cast<T>(std::forward<U>(fallback));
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

    /// @brief Equal if both hold equal values or both hold equal errors.
    friend constexpr auto operator==(Result const& lhs, Result const& rhs) -> bool {
        return lhs.m_value == rhs.m_value;
    }

    /// @brief True if `lhs` holds an error equal to that of `err`.
    template <class G>
    friend constexpr auto operator==(Result const& lhs, Err<G> const& err) -> bool {
        return lhs.is_err() && *std::get_if<1>(&lhs.m_value) == err.error();
    }

    /// @brief True if `lhs` holds a value equal to `value`.
    template <class U>
        requires(!detail::is_result_v<U> && !detail::is_err_v<U>)
    friend constexpr auto operator==(Result const& lhs, U const& value) -> bool {
        return lhs.is_ok() && *std::get_if<0>(&lhs.m_value) == value;
    }

    /// @brief Exchanges the contents of `lhs` and `rhs`.
    friend constexpr void swap(Result& lhs, Result& rhs) noexcept(noexcept(lhs.m_value.swap(rhs.m_value))) {
        lhs.m_value.swap(rhs.m_value);
    }

private:
    friend struct std::hash<Result>;

    std::variant<T, E> m_value;
};

/// @brief Success, or an error `E`.
template <class E>
class Result<void, E> {
public:
    /// @brief Success.
    constexpr Result() noexcept = default;

    /// @brief Success.
    explicit constexpr Result(std::in_place_t /*tag*/) noexcept { }

    /// @brief Holds an `E` built from the error of `err`.
    template <class G>
        requires std::constructible_from<E, G const&>
    explicit(!std::is_convertible_v<G const&, E>) constexpr Result(Err<G> const& err)
        : m_error(std::in_place, err.error()) { }

    /// @brief Holds an `E` built from the error of `err`, moved out.
    template <class G>
        requires std::constructible_from<E, G&&>
    explicit(!std::is_convertible_v<G&&, E>) constexpr Result(Err<G>&& err)
        : m_error(std::in_place, std::move(err).error()) { }

    /// @brief Holds an `E` built in place from `args`.
    template <class... Args>
        requires std::constructible_from<E, Args&&...>
    explicit constexpr Result(in_place_err_t /*tag*/, Args&&... args)
        : m_error(std::in_place, std::forward<Args>(args)...) { }

    /// @brief Now success.
    constexpr void emplace() noexcept {
        m_error.reset();
    }

    /// @brief True on success.
    [[nodiscard]] constexpr auto is_ok() const noexcept -> bool {
        return !m_error.has_value();
    }

    /// @brief True if it holds an error.
    [[nodiscard]] constexpr auto is_err() const noexcept -> bool {
        return m_error.has_value();
    }

    /// @brief is_ok().
    constexpr explicit operator bool() const noexcept {
        return is_ok();
    }

    /// @brief Nothing; stops the program under CP_DEBUG if it holds an error.
    constexpr void unwrap() const {
        CP_CHECK(is_ok());
    }

    /// @brief The error.
    [[nodiscard]] constexpr auto unwrap_err() & -> E& {
        CP_CHECK(is_err());
        return *m_error;  // NOLINT(bugprone-unchecked-optional-access): CP_CHECK above
    }

    /// @brief The error.
    [[nodiscard]] constexpr auto unwrap_err() const& -> E const& {
        CP_CHECK(is_err());
        return *m_error;  // NOLINT(bugprone-unchecked-optional-access): CP_CHECK above
    }

    /// @brief The error, moved out.
    [[nodiscard]] constexpr auto unwrap_err() && -> E&& {
        CP_CHECK(is_err());
        return std::move(*m_error);  // NOLINT(bugprone-unchecked-optional-access): CP_CHECK above
    }

    /// @brief Equal if both succeeded or both hold equal errors.
    friend constexpr auto operator==(Result const& lhs, Result const& rhs) -> bool {
        return lhs.m_error == rhs.m_error;
    }

    /// @brief True if `lhs` holds an error equal to that of `err`.
    template <class G>
    friend constexpr auto operator==(Result const& lhs, Err<G> const& err) -> bool {
        return lhs.m_error == err.error();
    }

    /// @brief Exchanges the contents of `lhs` and `rhs`.
    friend constexpr void swap(Result& lhs, Result& rhs) noexcept(noexcept(lhs.m_error.swap(rhs.m_error))) {
        lhs.m_error.swap(rhs.m_error);
    }

private:
    friend struct std::hash<Result>;

    std::optional<E> m_error;  // none on success
};

}  // namespace cp::util

/// @brief Hash of a result: of its value or its error, told apart.
template <class T, class E>
struct std::hash<cp::util::Result<T, E>> {
    /// @brief Hash of `held`.
    auto operator()(cp::util::Result<T, E> const& held) const -> std::size_t {
        if constexpr (std::is_void_v<T>) {
            return std::hash<std::optional<E>> {}(held.m_error);
        } else {
            return std::hash<std::variant<T, E>> {}(held.m_value);
        }
    }
};
