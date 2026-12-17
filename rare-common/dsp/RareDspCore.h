#pragma once

#include <algorithm>
#include <cstdint>
#include <cmath>

namespace rare::dsp
{

/**
 * Deterministic, real-time-safe Xoroshiro128+ PRNG for repeatable DAW renders.
 */
class SeededRng
{
public:
    explicit SeededRng (uint64_t seed = 0x8B17A4F2C19E3D01ULL) noexcept
    {
        reset (seed);
    }

    void reset (uint64_t seed) noexcept
    {
        auto splitmix64 = [] (uint64_t& x) noexcept -> uint64_t {
            uint64_t z = (x += 0x9E3779B97F4A7C15ULL);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
            return z ^ (z >> 31);
        };
        uint64_t st = seed == 0 ? 0x8B17A4F2C19E3D01ULL : seed;
        s0 = splitmix64 (st);
        s1 = splitmix64 (st);
    }

    inline uint64_t nextU64() noexcept
    {
        const uint64_t a = s0;
        uint64_t b = s1;
        const uint64_t result = a + b;
        b ^= a;
        s0 = ((a << 24) | (a >> 40)) ^ b ^ (b << 16);
        s1 = (b << 37) | (b >> 27);
        return result;
    }

    // Uniform [0, 1)
    inline float nextUniform() noexcept
    {
        return static_cast<float> ((nextU64() >> 40) * (1.0 / 16777216.0));
    }

    // Bipolar [-1, 1)
    inline float nextBipolar() noexcept
    {
        return nextUniform() * 2.0f - 1.0f;
    }

    // TPDF [-1, 1)
    inline float nextTpdf() noexcept
    {
        return (nextUniform() - nextUniform());
    }

private:
    uint64_t s0 = 1;
    uint64_t s1 = 2;
};

/**
 * Simple one-pole DC blocker (double precision).
 */
class DcBlocker
{
public:
    void prepare (double sampleRate, double cutoffHz = 12.0) noexcept
    {
        r = std::exp (-2.0 * 3.14159265358979323846 * cutoffHz / std::max (1.0, sampleRate));
        reset();
    }

    void reset() noexcept
    {
        x1 = 0.0;
        y1 = 0.0;
    }

    inline float process (float x) noexcept
    {
        const double xd = static_cast<double> (x);
        const double y = xd - x1 + r * y1;
        x1 = xd;
        y1 = y;
        return static_cast<float> (y);
    }

private:
    double r = 0.995;
    double x1 = 0.0;
    double y1 = 0.0;
};

/**
 * Double-precision RBJ Audio EQ Cookbook Biquad filter.
 */
class DoubleBiquad
{
public:
    enum class Type
    {
        Bypass,
        LowPass,
        HighPass,
        BandPass,
        Notch,
        Bell,
        LowShelf,
        HighShelf,
        Tilt
    };

    void reset() noexcept
    {
        z1 = 0.0;
        z2 = 0.0;
    }

    void setBypass() noexcept
    {
        b0 = 1.0; b1 = 0.0; b2 = 0.0; a1 = 0.0; a2 = 0.0;
    }

    void setCoefficients (Type type, double sampleRate, double freqHz, double q, double gainDb = 0.0) noexcept
    {
        if (type == Type::Bypass || sampleRate <= 0.0)
        {
            setBypass();
            return;
        }

        constexpr double pi = 3.14159265358979323846;
        const double nyquist = sampleRate * 0.495;
        const double f = std::clamp (freqHz, 10.0, nyquist);
        const double Q = std::clamp (q, 0.1, 30.0);
        const double w0 = 2.0 * pi * f / sampleRate;
        const double cosw = std::cos (w0);
        const double sinw = std::sin (w0);
        const double alpha = sinw / (2.0 * Q);
        const double A = std::pow (10.0, gainDb / 40.0);

        double nb0 = 1.0, nb1 = 0.0, nb2 = 0.0, na0 = 1.0, na1 = 0.0, na2 = 0.0;

        switch (type)
        {
            case Type::Bypass:
                break;

            case Type::LowPass:
                nb0 = (1.0 - cosw) * 0.5;
                nb1 = 1.0 - cosw;
                nb2 = (1.0 - cosw) * 0.5;
                na0 = 1.0 + alpha;
                na1 = -2.0 * cosw;
                na2 = 1.0 - alpha;
                break;

            case Type::HighPass:
                nb0 = (1.0 + cosw) * 0.5;
                nb1 = -(1.0 + cosw);
                nb2 = (1.0 + cosw) * 0.5;
                na0 = 1.0 + alpha;
                na1 = -2.0 * cosw;
                na2 = 1.0 - alpha;
                break;

            case Type::BandPass:
                nb0 = alpha;
                nb1 = 0.0;
                nb2 = -alpha;
                na0 = 1.0 + alpha;
                na1 = -2.0 * cosw;
                na2 = 1.0 - alpha;
                break;

            case Type::Notch:
                nb0 = 1.0;
                nb1 = -2.0 * cosw;
                nb2 = 1.0;
                na0 = 1.0 + alpha;
                na1 = -2.0 * cosw;
                na2 = 1.0 - alpha;
                break;

            case Type::Bell:
                nb0 = 1.0 + alpha * A;
                nb1 = -2.0 * cosw;
                nb2 = 1.0 - alpha * A;
                na0 = 1.0 + alpha / A;
                na1 = -2.0 * cosw;
                na2 = 1.0 - alpha / A;
                break;

            case Type::LowShelf:
            {
                const double beta = 2.0 * std::sqrt (A) * alpha;
                nb0 = A * ((A + 1.0) - (A - 1.0) * cosw + beta);
                nb1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosw);
                nb2 = A * ((A + 1.0) - (A - 1.0) * cosw - beta);
                na0 = (A + 1.0) + (A - 1.0) * cosw + beta;
                na1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosw);
                na2 = (A + 1.0) + (A - 1.0) * cosw - beta;
                break;
            }

            case Type::HighShelf:
            case Type::Tilt:
            {
                const double effGain = (type == Type::Tilt) ? gainDb : gainDb;
                const double At = std::pow (10.0, effGain / 40.0);
                const double beta = 2.0 * std::sqrt (At) * alpha;
                nb0 = At * ((At + 1.0) + (At - 1.0) * cosw + beta);
                nb1 = -2.0 * At * ((At - 1.0) + (At + 1.0) * cosw);
                nb2 = At * ((At + 1.0) + (At - 1.0) * cosw - beta);
                na0 = (At + 1.0) - (At - 1.0) * cosw + beta;
                na1 = 2.0 * ((At - 1.0) - (At + 1.0) * cosw);
                na2 = (At + 1.0) - (At - 1.0) * cosw - beta;
                if (type == Type::Tilt)
                {
                    const double tiltComp = std::pow (10.0, -effGain / 40.0);
                    nb0 *= tiltComp; nb1 *= tiltComp; nb2 *= tiltComp;
                }
                break;
            }

            default:
                break;
        }

        const double invA0 = 1.0 / na0;
        b0 = nb0 * invA0;
        b1 = nb1 * invA0;
        b2 = nb2 * invA0;
        a1 = na1 * invA0;
        a2 = na2 * invA0;
    }

    inline float process (float x) noexcept
    {
        const double xd = static_cast<double> (x);
        const double y = b0 * xd + z1;
        z1 = b1 * xd - a1 * y + z2;
        z2 = b2 * xd - a2 * y;
        return static_cast<float> (y);
    }

    // Exact analytical magnitude in dB at frequency f
    double magnitudeDb (double freqHz, double sampleRate) const noexcept
    {
        constexpr double pi = 3.14159265358979323846;
        const double w = 2.0 * pi * freqHz / std::max (1.0, sampleRate);
        const double cw = std::cos (w);
        const double sw = std::sin (w);
        const double c2w = std::cos (2.0 * w);
        const double s2w = std::sin (2.0 * w);

        const double numRe = b0 + b1 * cw + b2 * c2w;
        const double numIm = -(b1 * sw + b2 * s2w);
        const double denRe = 1.0 + a1 * cw + a2 * c2w;
        const double denIm = -(a1 * sw + a2 * s2w);

        const double numMag2 = numRe * numRe + numIm * numIm;
        const double denMag2 = std::max (1e-24, denRe * denRe + denIm * denIm);
        return 10.0 * std::log10 (std::max (1e-12, numMag2 / denMag2));
    }

private:
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;
};

} // namespace rare::dsp
