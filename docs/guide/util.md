# util: Option and Result

`#include "cp/util/util.hpp"`. When a function may have no answer, or may fail, say so in its return type instead
of a sentinel such as `-1` or a `bool` out-parameter: `util::Option<T>` is a value or nothing, `util::Result<T, E>`
a value or an error that says why. Their interface is Rust's `Option` and `Result`; underneath they are
`std::optional` and `std::variant`, so they cost what those cost. Every `io::read` returns a `Result`.

<!-- example: util.cpp -->
```cpp
// util::Option and util::Result: a value or nothing, and a value or an error, as in Rust.
#include "cp/util/util.hpp"

#include <string>
#include <vector>

#include "cp/io/io.hpp"
using namespace cp;

auto find(std::vector<int> const& values, int target) -> util::Option<int> {
    for (int i = 0; i < std::ssize(values); ++i) {
        if (values[i] == target) {
            return i;
        }
    }
    return util::None;
}

auto divide(long long dividend, long long divisor) -> util::Result<long long, std::string> {
    if (divisor == 0) {
        return util::Err("division by zero");
    }
    return dividend / divisor;
}

auto main() -> int {
    std::vector<int> values { 3, 1, 4 };
    if (auto at = find(values, 4)) {
        io::writeln(*at);  // 2
    }
    io::writeln(find(values, 9).unwrap_or(-1));  // -1

    auto quotient = divide(1, 0);
    if (quotient.is_err()) {
        io::writeln(quotient.unwrap_err());  // division by zero
    }
    io::writeln(quotient.unwrap_or(0));  // 0
}
```

## Option

| | |
|---|---|
| `Option<int> x = 5;`, `= util::None` | a value, or nothing |
| `is_some()`, `is_none()`, `if (x)` | whether there is a value |
| `unwrap()`, `*x`, `x->` | the value |
| `unwrap_or(d)` | the value, or `d` |
| `Option<T>(std::in_place, args...)`, `emplace(args...)` | a value built in place, for types that cannot be moved |
| `==` (an option, `None` or a value), `swap`, `std::hash` | by the value |

`Option<T&>` refers to an object instead of holding one: `util::Option<io::writer&> tied = io::out;`. It is a
single pointer; `==` and `std::hash` look at the object it refers to.

## Result

| | |
|---|---|
| `Result<int, E> r = 5;`, `= util::Err(e)` | a value, or an error |
| `is_ok()`, `is_err()`, `if (r)` | whether there is a value |
| `unwrap()`, `*r`, `r->` | the value |
| `unwrap_err()` | the error |
| `unwrap_or(d)` | the value, or `d` |
| `Result<T, E>(std::in_place, args...)`, `(util::in_place_err, args...)`, `emplace(args...)` | a value or an error built in place, for types that cannot be moved |
| `==` (a result, a value or an `Err`), `swap`, `std::hash` | by the contents |

`Result<void, E>` is success or an error: `return {};` or `return util::Err(e);`.

## When there is nothing to unwrap

`unwrap()`, `*` and `->` on `None` or on an error, and `unwrap_err()` on a value, are bugs. Under `CP_DEBUG` the
program stops with `check failed` and the line in cp's header; without it they are undefined behaviour, as with
`std::optional`. Check first with `if`, or use `unwrap_or`.

## Why not std::optional and std::expected

`std::optional` cannot hold a reference before C++26, `std::expected` exists only from C++23, and its
`[[nodiscard]]` would make every `io::read(x);` a warning.
