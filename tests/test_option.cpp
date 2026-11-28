#include <any>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "cp/util/option.hpp"

using cp::util::None;
using cp::util::Option;

TEST_CASE("Option<T&> refers to its object", "[option]") {
    int target       = 1;
    int fallback     = 0;
    Option<int&> ref = target;
    ref.unwrap()     = 2;
    REQUIRE(target == 2);
    REQUIRE(&Option<int&>(None).unwrap_or(fallback) == &fallback);
}

TEST_CASE("unwrap() on a temporary moves the value out", "[option]") {
    Option<std::vector<int>> held = std::vector<int>(1000, 7);
    int const* data               = held.unwrap().data();
    std::vector<int> taken        = std::move(held).unwrap();
    REQUIRE(taken.data() == data);
}

TEST_CASE("copying a non-const option copies it, even into a T built from anything", "[option]") {
    Option<std::any> source;
    Option<std::any> copy(source);
    source.emplace(1);
    REQUIRE(copy.is_none());
}

TEST_CASE("a type that cannot be moved is built in place and replaced by emplace", "[option]") {
    struct Pinned {
        explicit Pinned(int initial) : value(initial) { }

        Pinned(Pinned&&) = delete;
        int value;
    };

    Option<Pinned> held(std::in_place, 1);
    held.emplace(2);
    REQUIRE(held->value == 2);
}

TEST_CASE("compares, hashes and swaps by the value", "[option]") {
    Option<std::string> some = "a";
    Option<std::string> other;
    REQUIRE((some == "a" && some != other && other == None));
    REQUIRE(std::hash<Option<std::string>> {}(some) == std::hash<std::string> {}("a"));
    swap(some, other);
    REQUIRE((some == None && other == "a"));

    std::string target = "a";
    REQUIRE(Option<std::string&>(target) == other.unwrap());
}
