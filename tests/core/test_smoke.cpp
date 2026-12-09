#include "clipclean/Version.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <ebur128.h>
#include <nlohmann/json.hpp>
#include <pocketfft_hdronly.h>

#include <complex>
#include <vector>

TEST_CASE("version is not empty")
{
    REQUIRE_FALSE(clipclean::version().empty());
}

TEST_CASE("pinned dependencies compile and link")
{
    SECTION("pocketfft forward then inverse returns the input")
    {
        const std::vector<double> in{1.0, -2.0, 3.0, 0.5, 0.0, 4.0, -1.0, 2.0};
        std::vector<std::complex<double>> spectrum(in.size() / 2 + 1);
        std::vector<double> out(in.size());
        const pocketfft::shape_t shape{in.size()};
        const pocketfft::stride_t realStride{sizeof(double)};
        const pocketfft::stride_t complexStride{sizeof(std::complex<double>)};

        pocketfft::r2c(shape, realStride, complexStride, 0, pocketfft::FORWARD, in.data(),
                       spectrum.data(), 1.0);
        pocketfft::c2r(shape, complexStride, realStride, 0, pocketfft::BACKWARD, spectrum.data(),
                       out.data(), 1.0 / static_cast<double>(in.size()));

        for (std::size_t i = 0; i < in.size(); ++i)
            REQUIRE(out[i] == Catch::Approx(in[i]).margin(1e-12));
    }

    SECTION("libebur128 creates a state")
    {
        ebur128_state* st = ebur128_init(2, 48000, EBUR128_MODE_I | EBUR128_MODE_TRUE_PEAK);
        REQUIRE(st != nullptr);
        ebur128_destroy(&st);
    }

    SECTION("nlohmann json parses")
    {
        const auto j = nlohmann::json::parse(R"({"format":"clipclean-chain","version":1})");
        REQUIRE(j.at("version") == 1);
    }
}
