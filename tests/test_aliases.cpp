#include <limits>

#include <catch2/catch_test_macros.hpp>

#include "cp/aliases/aliases.hpp"

using namespace cp::aliases;  // NOLINT(google-build-using-namespace)

TEST_CASE("literals parse every base and reach 128 bits", "[aliases]") {
    STATIC_REQUIRE(340'282'366'920'938'463'463'374'607'431'768'211'455_u128 == ~u128 { 0 });
    STATIC_REQUIRE(170'141'183'460'469'231'731'687'303'715'884'105'727_i128 == std::numeric_limits<i128>::max());
    STATIC_REQUIRE(18'446'744'073'709'551'616_u128 == u128 { 1 } << 64);
    STATIC_REQUIRE(0xffff'ffff'ffff'ffff'ffff'ffff'ffff'ffff_u128 == ~u128 { 0 });
    STATIC_REQUIRE(0b1000_u128 == 8);
    STATIC_REQUIRE(017_u128 == 15);
}
