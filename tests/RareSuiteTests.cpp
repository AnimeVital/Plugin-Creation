#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <dsp/RareDspCore.h>
#include <dsp/ModulatedDelay.h>
#include <util/Sha256.h>
#include <cmath>
#include <string>
#include <vector>

TEST_CASE ("SeededRng determinism and distribution", "[rare_dsp]")
{
    rare::dsp::SeededRng a (0x8B17A4F2C19E3D01ULL);
    rare::dsp::SeededRng b (0x8B17A4F2C19E3D01ULL);
    rare::dsp::SeededRng c (0x123456789ABCDEF0ULL);

    bool diff = false;
    for (int i = 0; i < 256; ++i)
    {
        const float va = a.nextBipolar();
        const float vb = b.nextBipolar();
        const float vc = c.nextBipolar();
        REQUIRE (va == vb);
        REQUIRE (va >= -1.0f);
        REQUIRE (va <= 1.0f);
        if (va != vc) diff = true;
    }
    REQUIRE (diff);
}

TEST_CASE ("DoubleBiquad Bell & Cut frequency response accuracy", "[rare_dsp]")
{
    rare::dsp::DoubleBiquad bell;
    bell.setCoefficients (rare::dsp::DoubleBiquad::Type::Bell, 48000.0, 1000.0, 1.5, 6.0);
    REQUIRE (bell.magnitudeDb (1000.0, 48000.0) == Catch::Approx (6.0).margin (0.05));
    REQUIRE (std::abs (bell.magnitudeDb (40.0, 48000.0)) < 0.25);

    rare::dsp::DoubleBiquad hp;
    hp.setCoefficients (rare::dsp::DoubleBiquad::Type::HighPass, 192000.0, 20.0, 0.707);
    float peak = 0.0f;
    for (int i = 0; i < 4096; ++i)
    {
        const float x = (i == 0) ? 1.0f : 0.0f;
        const float y = hp.process (x);
        REQUIRE (std::isfinite (y));
        peak = std::max (peak, std::abs (y));
    }
    REQUIRE (peak <= 2.0f);
}

TEST_CASE ("ModulatedDelay pass-through when depth is zero and stereo spread decorrelates", "[rare_dsp]")
{
    rare::dsp::ModulatedDelay md;
    md.prepare (48000.0, 2, 60.0);

    rare::dsp::ModulatedDelay::Params off;
    off.depth = 0.0f;
    for (int i = 0; i < 128; ++i)
    {
        float l = std::sin (i * 0.1f);
        float r = std::cos (i * 0.1f);
        const float origL = l, origR = r;
        md.processFrame (l, r, off);
        REQUIRE (l == origL);
        REQUIRE (r == origR);
    }

    rare::dsp::ModulatedDelay::Params wide;
    wide.drift = 0.6f;
    wide.wow = 0.7f;
    wide.flutter = 0.2f;
    wide.depth = 1.0f;
    wide.stereoSpread = 1.0f;
    float maxDiff = 0.0f;
    for (int i = 0; i < 4096; ++i)
    {
        float l = std::sin (i * 0.05f);
        float r = l;
        md.processFrame (l, r, wide);
        REQUIRE (std::isfinite (l));
        REQUIRE (std::isfinite (r));
        if (i > 1000)
            maxDiff = std::max (maxDiff, std::abs (l - r));
    }
    REQUIRE (maxDiff > 0.05f);
}

TEST_CASE ("Sha256 matches FIPS 180-4 NIST test vectors", "[rare_updater]")
{
    REQUIRE (rare::util::Sha256::hashBytes ("", 0)
             == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    REQUIRE (rare::util::Sha256::hashBytes ("abc", 3)
             == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const std::string longMsg = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    REQUIRE (rare::util::Sha256::hashBytes (longMsg.data(), longMsg.size())
             == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}
