#pragma once
/// @file
/// @brief CP_CHECK: under CP_DEBUG, stops the program at the check's line when a condition is false; nothing at all
/// otherwise. Solutions and cp itself use it.
/// @par Caveats
/// - Without CP_DEBUG the condition is not evaluated, but it still has to compile.
/// - The report goes straight to standard error: `file:line: function: check failed: cond`. Output still in
///   cp::io::out's buffer is lost, as with `assert` and `std::cout`.
/// - In a constant expression, a failed check is a compile error.
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <string>
#include <string_view>

#include "cp/config.hpp"

namespace cp::detail {

/// @brief `loc` as `file:line`, the file without its directory: `main.cpp:12`.
inline auto location_text(std::source_location loc) -> std::string {
    std::string_view file = loc.file_name();
    file.remove_prefix(file.find_last_of("/\\") + 1);  // npos + 1 == 0: no directory
    return std::string(file).append(":").append(std::to_string(loc.line()));
}

/// @brief Writes `file:line: function: msg` to standard error and aborts.
[[noreturn, gnu::noinline]] inline void check_failed(std::string_view msg, std::source_location loc) {
    std::string const report =
        location_text(loc).append(": ").append(loc.function_name()).append(": ").append(msg) + '\n';
    static_cast<void>(std::fwrite(report.data(), sizeof(char), report.size(), stderr));  // a failed write: still abort
    std::abort();
}

/// @brief Calls check_failed if `cond` is false: what CP_CHECK expands to.
constexpr void check(bool cond, std::string_view msg, std::source_location loc = std::source_location::current()) {
    if (!cond) [[unlikely]] {
        check_failed(msg, loc);
    }
}

}  // namespace cp::detail

/// @def CP_CHECK
/// @brief `CP_CHECK(cond)`: under CP_DEBUG, stops the program with `check failed: cond` and the line of the check if
/// `cond` is false.
#if CP_DEBUG
#  define CP_CHECK(...) ::cp::detail::check(static_cast<bool>(__VA_ARGS__), "check failed: " #__VA_ARGS__)
#else
#  define CP_CHECK(...) static_cast<void>(sizeof(static_cast<bool>(__VA_ARGS__)))  // compiled, never evaluated
#endif
