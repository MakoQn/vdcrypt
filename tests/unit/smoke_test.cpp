#include <catch2/catch_test_macros.hpp>

#include "vdcrypt/application/smoke.hpp"

TEST_CASE("Application smoke banner links domain and application layers", "[smoke]")
{
    REQUIRE(vdcrypt::application::build_smoke_banner() == "vdcrypt-core");
}