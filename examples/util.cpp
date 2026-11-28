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
