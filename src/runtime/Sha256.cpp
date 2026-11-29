#include "runtime/Sha256.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <vector>

namespace runtime
{
namespace
{
constexpr std::array<std::uint32_t, 64> RoundConstants = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

constexpr std::uint32_t RotateRight(std::uint32_t value, int bits)
{
    return (value >> bits) | (value << (32 - bits));
}

/** Incremental SHA-256: feed blocks with Update, then Finish. */
class Hasher
{
  public:
    void Update(const unsigned char* data, std::size_t size)
    {
        total += size;
        while (size > 0)
        {
            const std::size_t take = std::min<std::size_t>(size, block.size() - filled);
            std::copy_n(data, take, block.begin() + static_cast<std::ptrdiff_t>(filled));
            filled += take;
            data += take;
            size -= take;
            if (filled == block.size())
            {
                Compress();
                filled = 0;
            }
        }
    }

    std::string Finish()
    {
        const std::uint64_t bits = total * 8;
        const unsigned char one = 0x80;
        Update(&one, 1);
        const unsigned char zero = 0;
        while (filled != 56)
            Update(&zero, 1);
        for (int shift = 56; shift >= 0; shift -= 8)
        {
            const auto byte = static_cast<unsigned char>(bits >> shift);
            Update(&byte, 1);
        }
        static constexpr char Digits[] = "0123456789abcdef";
        std::string hex;
        for (const std::uint32_t word : state)
            for (int shift = 28; shift >= 0; shift -= 4)
                hex += Digits[(word >> shift) & 0xF];
        return hex;
    }

  private:
    void Compress()
    {
        std::array<std::uint32_t, 64> w{};
        for (std::size_t i = 0; i < 16; ++i)
            w[i] = (std::uint32_t{block[i * 4]} << 24) | (std::uint32_t{block[i * 4 + 1]} << 16) |
                   (std::uint32_t{block[i * 4 + 2]} << 8) | std::uint32_t{block[i * 4 + 3]};
        for (std::size_t i = 16; i < 64; ++i)
        {
            const std::uint32_t s0 = RotateRight(w[i - 15], 7) ^ RotateRight(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = RotateRight(w[i - 2], 17) ^ RotateRight(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        auto working = state;
        for (std::size_t i = 0; i < 64; ++i)
        {
            const std::uint32_t s1 =
                RotateRight(working[4], 6) ^ RotateRight(working[4], 11) ^ RotateRight(working[4], 25);
            const std::uint32_t choice = (working[4] & working[5]) ^ (~working[4] & working[6]);
            const std::uint32_t t1 = working[7] + s1 + choice + RoundConstants[i] + w[i];
            const std::uint32_t s0 =
                RotateRight(working[0], 2) ^ RotateRight(working[0], 13) ^ RotateRight(working[0], 22);
            const std::uint32_t majority =
                (working[0] & working[1]) ^ (working[0] & working[2]) ^ (working[1] & working[2]);
            const std::uint32_t t2 = s0 + majority;
            working[7] = working[6];
            working[6] = working[5];
            working[5] = working[4];
            working[4] = working[3] + t1;
            working[3] = working[2];
            working[2] = working[1];
            working[1] = working[0];
            working[0] = t1 + t2;
        }
        for (std::size_t i = 0; i < 8; ++i)
            state[i] += working[i];
    }

    std::array<std::uint32_t, 8> state = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                          0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<unsigned char, 64> block{};
    std::size_t filled = 0;
    std::uint64_t total = 0;
};
} // namespace

std::string Sha256Hex(std::span<const std::byte> data)
{
    Hasher hasher;
    hasher.Update(reinterpret_cast<const unsigned char*>(data.data()), data.size());
    return hasher.Finish();
}

std::optional<std::string> Sha256File(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return std::nullopt;
    Hasher hasher;
    std::vector<char> buffer(1 << 16);
    while (input.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) || input.gcount() > 0)
        hasher.Update(reinterpret_cast<const unsigned char*>(buffer.data()), static_cast<std::size_t>(input.gcount()));
    if (input.bad())
        return std::nullopt;
    return hasher.Finish();
}
} // namespace runtime
