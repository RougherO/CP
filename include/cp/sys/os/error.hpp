#pragma once
/// @file
/// @brief The error of the OS call that just failed.
#include <system_error>

#ifndef _WIN32
#  include <cerrno>
#else
#  include "cp/sys/os/windows.hpp"
#endif

namespace cp::sys::os {

/// @brief The error the last failed OS call on this thread reported: `errno`, or `GetLastError()` on Windows.
inline auto last_error() noexcept -> std::error_code {
#ifndef _WIN32
    return { errno, std::system_category() };
#else
    return { static_cast<int>(::GetLastError()), std::system_category() };
#endif
}

}  // namespace cp::sys::os
