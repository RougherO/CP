#pragma once
/// @file
/// @brief Included first by every cp header: rejects compilers cp cannot work with and defines CP_DEBUG, the
/// solution's debug switch.
#include <version>  // the __cpp_lib_* feature-test macros, for every cp header

// NOLINTNEXTLINE(readability-magic-numbers): C++20's value
static_assert(__cplusplus >= 202'002L, "cp: C++20 or later required");
#ifndef __GNUC__  // Clang defines it too
#  error "cp: GCC or Clang required"
#endif
#ifndef __SIZEOF_INT128__
#  error "cp: needs __int128 (64-bit GCC or Clang)"
#endif

/// @def CP_DEBUG
/// @brief Debug mode. At 1, CP_CHECK tests its condition, CP_DUMP prints, cp's types check their preconditions and
/// reading reports a malformed token; a failed check stops the program at its line. At 0, the default, all of it
/// compiles away and costs a submission nothing. Turn it on with `-DCP_DEBUG=1`.
#ifndef CP_DEBUG
#  define CP_DEBUG 0
#endif
