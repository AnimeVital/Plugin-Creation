#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

namespace rare::util
{

/**
 * Zero-dependency, FIPS 180-4 compliant SHA-256 implementation for cross-platform
 * installer verification in Rare Updater (Windows, macOS, Linux).
 */
class Sha256
{
public:
    Sha256() noexcept { reset(); }

    void reset() noexcept
    {
        state = {
            0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
            0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U
        };
        bitLen = 0;
        bufLen = 0;
    }

    void update (const uint8_t* data, size_t len) noexcept
    {
        for (size_t i = 0; i < len; ++i)
        {
            buf[bufLen++] = data[i];
            if (bufLen == 64)
            {
                transform (buf.data());
                bitLen += 512;
                bufLen = 0;
            }
        }
    }

    std::string finalHex() noexcept
    {
        bitLen += static_cast<uint64_t> (bufLen) * 8ULL;
        buf[bufLen++] = 0x80;

        if (bufLen > 56)
        {
            while (bufLen < 64) buf[bufLen++] = 0;
            transform (buf.data());
            bufLen = 0;
        }
        while (bufLen < 56) buf[bufLen++] = 0;

        for (int i = 7; i >= 0; --i)
            buf[bufLen++] = static_cast<uint8_t> ((bitLen >> (i * 8)) & 0xFFU);

        transform (buf.data());

        char hex[65];
        for (int i = 0; i < 8; ++i)
            std::snprintf (hex + i * 8, 9, "%08x", state[static_cast<size_t> (i)]);
        hex[64] = '\0';
        return std::string (hex);
    }

    static std::string hashBytes (const void* data, size_t len) noexcept
    {
        Sha256 h;
        h.update (static_cast<const uint8_t*> (data), len);
        return h.finalHex();
    }

    static std::string hashFile (const std::string& path)
    {
        std::ifstream f (path, std::ios::binary);
        if (! f.is_open())
            return {};
        Sha256 h;
        uint8_t chunk[16384];
        while (f.good())
        {
            f.read (reinterpret_cast<char*> (chunk), sizeof (chunk));
            const auto n = static_cast<size_t> (f.gcount());
            if (n > 0)
                h.update (chunk, n);
        }
        return h.finalHex();
    }

private:
    static inline uint32_t rotr (uint32_t x, uint32_t n) noexcept
    {
        return (x >> n) | (x << (32U - n));
    }

    void transform (const uint8_t block[64]) noexcept
    {
        static constexpr uint32_t k[64] = {
            0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
            0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
            0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
            0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
            0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
            0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
            0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
            0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U
        };

        uint32_t w[64];
        for (int i = 0; i < 16; ++i)
        {
            w[i] = (static_cast<uint32_t> (block[i * 4]) << 24)
                 | (static_cast<uint32_t> (block[i * 4 + 1]) << 16)
                 | (static_cast<uint32_t> (block[i * 4 + 2]) << 8)
                 | (static_cast<uint32_t> (block[i * 4 + 3]));
        }
        for (int i = 16; i < 64; ++i)
        {
            const uint32_t s0 = rotr (w[i - 15], 7) ^ rotr (w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr (w[i - 2], 17) ^ rotr (w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
        uint32_t e = state[4], f = state[5], g = state[6], h = state[7];

        for (int i = 0; i < 64; ++i)
        {
            const uint32_t S1 = rotr (e, 6) ^ rotr (e, 11) ^ rotr (e, 25);
            const uint32_t ch = (e & f) ^ ((~e) & g);
            const uint32_t temp1 = h + S1 + ch + k[i] + w[i];
            const uint32_t S0 = rotr (a, 2) ^ rotr (a, 13) ^ rotr (a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t temp2 = S0 + maj;

            h = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }

        state[0] += a; state[1] += b; state[2] += c; state[3] += d;
        state[4] += e; state[5] += f; state[6] += g; state[7] += h;
    }

    std::array<uint32_t, 8> state {};
    std::array<uint8_t, 64> buf {};
    uint64_t bitLen = 0;
    size_t bufLen = 0;
};

} // namespace rare::util
