#pragma once
/// @file
/// @brief `<windows.h>`, without its `min`/`max` macros and its rarely used parts.
#ifdef _WIN32
#  ifndef NOMINMAX  // else <windows.h> defines `min`/`max` macros that break `std::min(a, b)`
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>  // IWYU pragma: export
#endif
