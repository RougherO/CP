#include <any>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "cp/util/result.hpp"

using cp::util::Err;
using cp::util::in_place_err;
using cp::util::Result;

TEST_CASE("with one type for both, a plain value is the value and Err(x) the error", "[result]") {
    Result<int, int> good = 5;
    Result<int, int> bad  = Err(5);
    REQUIRE((good.is_ok() && bad.is_err() && good != bad));
}

TEST_CASE("copying a non-const result or Err copies it, even into a T built from anything", "[result]") {
    Result<std::any, int> source = Err(1);
    Result<std::any, int> copy(source);
    source.emplace(1);
    REQUIRE(copy.is_err());

    Err<int> error(2);
    Result<std::any, int> from_error(error);
    REQUIRE(from_error == Err(2));
    Err<int> error_copy(error);
    REQUIRE(error_copy.error() == 2);
}

TEST_CASE("unwrap() and unwrap_err() on a temporary move the contents out", "[result]") {
    Result<std::vector<int>, std::vector<int>> good = std::vector<int>(1000, 7);
    Result<std::vector<int>, std::vector<int>> bad  = Err(std::vector<int>(1000, 7));
    int const* good_data                            = good.unwrap().data();
    int const* bad_data                             = bad.unwrap_err().data();
    std::vector<int> value                          = std::move(good).unwrap();
    std::vector<int> error                          = std::move(bad).unwrap_err();
    REQUIRE((value.data() == good_data && error.data() == bad_data));
}

TEST_CASE("types that cannot be moved are built in place", "[result]") {
    struct Pinned {
        explicit Pinned(int initial) : value(initial) { }

        Pinned(Pinned&&) = delete;
        int value;
    };

    Result<Pinned, Pinned> good(std::in_place, 1);
    Result<Pinned, Pinned> bad(in_place_err, 2);
    good.emplace(3);
    REQUIRE((good->value == 3 && bad.unwrap_err().value == 2));
}

TEST_CASE("compares, hashes and swaps by the contents", "[result]") {
    Result<int, std::string> good = 1;
    Result<int, std::string> bad  = Err("odd");
    REQUIRE((good == 1 && bad == Err("odd") && good != bad));
    REQUIRE(std::hash<Result<int, std::string>> {}(good) != std::hash<Result<int, std::string>> {}(bad));
    swap(good, bad);
    REQUIRE((good.is_err() && bad == 1));

    Result<void, int> done;
    Result<void, int> failed = Err(4);
    REQUIRE((done.is_ok() && failed == Err(4) && done != failed));
    failed.emplace();
    REQUIRE(failed == done);
}
