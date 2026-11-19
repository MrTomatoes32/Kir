#include "runtime.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using Byte = std::uint8_t;
using Sha256Digest = std::array<Byte, 32>;
using Sha512Digest = std::array<Byte, 64>;

constexpr std::array<std::uint32_t, 64> SHA256_K = {
    0x428A2F98U, 0x71374491U, 0xB5C0FBCFU, 0xE9B5DBA5U,
    0x3956C25BU, 0x59F111F1U, 0x923F82A4U, 0xAB1C5ED5U,
    0xD807AA98U, 0x12835B01U, 0x243185BEU, 0x550C7DC3U,
    0x72BE5D74U, 0x80DEB1FEU, 0x9BDC06A7U, 0xC19BF174U,
    0xE49B69C1U, 0xEFBE4786U, 0x0FC19DC6U, 0x240CA1CCU,
    0x2DE92C6FU, 0x4A7484AAU, 0x5CB0A9DCU, 0x76F988DAU,
    0x983E5152U, 0xA831C66DU, 0xB00327C8U, 0xBF597FC7U,
    0xC6E00BF3U, 0xD5A79147U, 0x06CA6351U, 0x14292967U,
    0x27B70A85U, 0x2E1B2138U, 0x4D2C6DFCU, 0x53380D13U,
    0x650A7354U, 0x766A0ABBU, 0x81C2C92EU, 0x92722C85U,
    0xA2BFE8A1U, 0xA81A664BU, 0xC24B8B70U, 0xC76C51A3U,
    0xD192E819U, 0xD6990624U, 0xF40E3585U, 0x106AA070U,
    0x19A4C116U, 0x1E376C08U, 0x2748774CU, 0x34B0BCB5U,
    0x391C0CB3U, 0x4ED8AA4AU, 0x5B9CCA4FU, 0x682E6FF3U,
    0x748F82EEU, 0x78A5636FU, 0x84C87814U, 0x8CC70208U,
    0x90BEFFFAU, 0xA4506CEBU, 0xBEF9A3F7U, 0xC67178F2U
};

constexpr std::array<std::uint64_t, 80> SHA512_K = {
    0x428A2F98D728AE22ULL, 0x7137449123EF65CDULL,
    0xB5C0FBCFEC4D3B2FULL, 0xE9B5DBA58189DBBCULL,
    0x3956C25BF348B538ULL, 0x59F111F1B605D019ULL,
    0x923F82A4AF194F9BULL, 0xAB1C5ED5DA6D8118ULL,
    0xD807AA98A3030242ULL, 0x12835B0145706FBEULL,
    0x243185BE4EE4B28CULL, 0x550C7DC3D5FFB4E2ULL,
    0x72BE5D74F27B896FULL, 0x80DEB1FE3B1696B1ULL,
    0x9BDC06A725C71235ULL, 0xC19BF174CF692694ULL,
    0xE49B69C19EF14AD2ULL, 0xEFBE4786384F25E3ULL,
    0x0FC19DC68B8CD5B5ULL, 0x240CA1CC77AC9C65ULL,
    0x2DE92C6F592B0275ULL, 0x4A7484AA6EA6E483ULL,
    0x5CB0A9DCBD41FBD4ULL, 0x76F988DA831153B5ULL,
    0x983E5152EE66DFABULL, 0xA831C66D2DB43210ULL,
    0xB00327C898FB213FULL, 0xBF597FC7BEEF0EE4ULL,
    0xC6E00BF33DA88FC2ULL, 0xD5A79147930AA725ULL,
    0x06CA6351E003826FULL, 0x142929670A0E6E70ULL,
    0x27B70A8546D22FFCull, 0x2E1B21385C26C926ULL,
    0x4D2C6DFC5AC42AEDULL, 0x53380D139D95B3DFULL,
    0x650A73548BAF63DEULL, 0x766A0ABB3C77B2A8ULL,
    0x81C2C92E47EDAEE6ULL, 0x92722C851482353BULL,
    0xA2BFE8A14CF10364ULL, 0xA81A664BBC423001ULL,
    0xC24B8B70D0F89791ULL, 0xC76C51A30654BE30ULL,
    0xD192E819D6EF5218ULL, 0xD69906245565A910ULL,
    0xF40E35855771202AULL, 0x106AA07032BBD1B8ULL,
    0x19A4C116B8D2D0C8ULL, 0x1E376C085141AB53ULL,
    0x2748774CDF8EEB99ULL, 0x34B0BCB5E19B48A8ULL,
    0x391C0CB3C5C95A63ULL, 0x4ED8AA4AE3418ACBULL,
    0x5B9CCA4F7763E373ULL, 0x682E6FF3D6B2B8A3ULL,
    0x748F82EE5DEFB2FCULL, 0x78A5636F43172F60ULL,
    0x84C87814A1F0AB72ULL, 0x8CC702081A6439ECULL,
    0x90BEFFFA23631E28ULL, 0xA4506CEBDE82BDE9ULL,
    0xBEF9A3F7B2C67915ULL, 0xC67178F2E372532BULL,
    0xCA273ECEEA26619CULL, 0xD186B8C721C0C207ULL,
    0xEADA7DD6CDE0EB1EULL, 0xF57D4F7FEE6ED178ULL,
    0x06F067AA72176FBAULL, 0x0A637DC5A2C898A6ULL,
    0x113F9804BEF90DAEULL, 0x1B710B35131C471BULL,
    0x28DB77F523047D84ULL, 0x32CAAB7B40C72493ULL,
    0x3C9EBE0A15C9BEBCULL, 0x431D67C49C100D4CULL,
    0x4CC5D4BECB3E42B6ULL, 0x597F299CFC657E2AULL,
    0x5FCB6FAB3AD6FAECULL, 0x6C44198C4A475817ULL
};

void appendBigEndian64(
    std::vector<Byte>& output,
    std::uint64_t value
) {
    for (int shift = 56; shift >= 0; shift -= 8) {
        output.push_back(
            static_cast<Byte>(value >> shift)
        );
    }
}

std::uint32_t loadBigEndian32(const Byte* input) {
    return
        (static_cast<std::uint32_t>(input[0]) << 24) |
        (static_cast<std::uint32_t>(input[1]) << 16) |
        (static_cast<std::uint32_t>(input[2]) << 8) |
        static_cast<std::uint32_t>(input[3]);
}

std::uint64_t loadBigEndian64(const Byte* input) {
    std::uint64_t value = 0;

    for (std::size_t i = 0; i < 8; ++i) {
        value = (value << 8) | input[i];
    }

    return value;
}

Sha256Digest sha256Digest(std::string_view input) {
    if constexpr (sizeof(std::size_t) > sizeof(std::uint64_t)) {
        if (input.size() > std::numeric_limits<std::uint64_t>::max() / 8U) {
            throw std::length_error("SHA-256 input is too large");
        }
    }

    std::vector<Byte> data;
    if (input.size() > data.max_size() - 72U) {
        throw std::length_error("SHA-256 input is too large");
    }

    data.reserve(input.size() + 72U);
    for (char value : input) {
        data.push_back(static_cast<Byte>(static_cast<unsigned char>(value)));
    }

    const std::uint64_t bitLength =
        static_cast<std::uint64_t>(input.size()) * 8U;

    data.push_back(0x80U);
    while ((data.size() % 64U) != 56U) {
        data.push_back(0U);
    }
    appendBigEndian64(data, bitLength);

    std::array<std::uint32_t, 8> state = {
        0x6A09E667U, 0xBB67AE85U, 0x3C6EF372U, 0xA54FF53AU,
        0x510E527FU, 0x9B05688CU, 0x1F83D9ABU, 0x5BE0CD19U
    };

    for (std::size_t offset = 0; offset < data.size(); offset += 64U) {
        std::array<std::uint32_t, 64> words{};

        for (std::size_t i = 0; i < 16U; ++i) {
            words[i] = loadBigEndian32(data.data() + offset + i * 4U);
        }

        for (std::size_t i = 16U; i < words.size(); ++i) {
            const std::uint32_t x = words[i - 15U];
            const std::uint32_t y = words[i - 2U];
            const std::uint32_t sigma0 =
                std::rotr(x, 7) ^ std::rotr(x, 18) ^ (x >> 3);
            const std::uint32_t sigma1 =
                std::rotr(y, 17) ^ std::rotr(y, 19) ^ (y >> 10);

            words[i] = words[i - 16U] + sigma0 + words[i - 7U] + sigma1;
        }

        std::uint32_t a = state[0];
        std::uint32_t b = state[1];
        std::uint32_t c = state[2];
        std::uint32_t d = state[3];
        std::uint32_t e = state[4];
        std::uint32_t f = state[5];
        std::uint32_t g = state[6];
        std::uint32_t h = state[7];

        for (std::size_t i = 0; i < words.size(); ++i) {
            const std::uint32_t sum1 =
                std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
            const std::uint32_t choose = (e & f) ^ ((~e) & g);
            const std::uint32_t temporary1 =
                h + sum1 + choose + SHA256_K[i] + words[i];
            const std::uint32_t sum0 =
                std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22);
            const std::uint32_t majority =
                (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temporary2 = sum0 + majority;

            h = g;
            g = f;
            f = e;
            e = d + temporary1;
            d = c;
            c = b;
            b = a;
            a = temporary1 + temporary2;
        }

        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }

    Sha256Digest digest{};
    for (std::size_t i = 0; i < state.size(); ++i) {
        digest[i * 4U] = static_cast<Byte>(state[i] >> 24);
        digest[i * 4U + 1U] = static_cast<Byte>(state[i] >> 16);
        digest[i * 4U + 2U] = static_cast<Byte>(state[i] >> 8);
        digest[i * 4U + 3U] = static_cast<Byte>(state[i]);
    }

    return digest;
}

Sha512Digest sha512Digest(std::string_view input) {
    std::vector<Byte> data;
    if (input.size() > data.max_size() - 144U) {
        throw std::length_error("SHA-512 input is too large");
    }

    data.reserve(input.size() + 144U);
    for (char value : input) {
        data.push_back(static_cast<Byte>(static_cast<unsigned char>(value)));
    }

    const std::uint64_t inputBytes =
        static_cast<std::uint64_t>(input.size());
    const std::uint64_t bitLengthHigh = inputBytes >> 61;
    const std::uint64_t bitLengthLow = inputBytes << 3;

    data.push_back(0x80U);
    while ((data.size() % 128U) != 112U) {
        data.push_back(0U);
    }
    appendBigEndian64(data, bitLengthHigh);
    appendBigEndian64(data, bitLengthLow);

    std::array<std::uint64_t, 8> state = {
        0x6A09E667F3BCC908ULL, 0xBB67AE8584CAA73BULL,
        0x3C6EF372FE94F82BULL, 0xA54FF53A5F1D36F1ULL,
        0x510E527FADE682D1ULL, 0x9B05688C2B3E6C1FULL,
        0x1F83D9ABFB41BD6BULL, 0x5BE0CD19137E2179ULL
    };

    for (std::size_t offset = 0; offset < data.size(); offset += 128U) {
        std::array<std::uint64_t, 80> words{};

        for (std::size_t i = 0; i < 16U; ++i) {
            words[i] = loadBigEndian64(data.data() + offset + i * 8U);
        }

        for (std::size_t i = 16U; i < words.size(); ++i) {
            const std::uint64_t x = words[i - 15U];
            const std::uint64_t y = words[i - 2U];
            const std::uint64_t sigma0 =
                std::rotr(x, 1) ^ std::rotr(x, 8) ^ (x >> 7);
            const std::uint64_t sigma1 =
                std::rotr(y, 19) ^ std::rotr(y, 61) ^ (y >> 6);

            words[i] = words[i - 16U] + sigma0 + words[i - 7U] + sigma1;
        }

        std::uint64_t a = state[0];
        std::uint64_t b = state[1];
        std::uint64_t c = state[2];
        std::uint64_t d = state[3];
        std::uint64_t e = state[4];
        std::uint64_t f = state[5];
        std::uint64_t g = state[6];
        std::uint64_t h = state[7];

        for (std::size_t i = 0; i < words.size(); ++i) {
            const std::uint64_t sum1 =
                std::rotr(e, 14) ^ std::rotr(e, 18) ^ std::rotr(e, 41);
            const std::uint64_t choose = (e & f) ^ ((~e) & g);
            const std::uint64_t temporary1 =
                h + sum1 + choose + SHA512_K[i] + words[i];
            const std::uint64_t sum0 =
                std::rotr(a, 28) ^ std::rotr(a, 34) ^ std::rotr(a, 39);
            const std::uint64_t majority =
                (a & b) ^ (a & c) ^ (b & c);
            const std::uint64_t temporary2 = sum0 + majority;

            h = g;
            g = f;
            f = e;
            e = d + temporary1;
            d = c;
            c = b;
            b = a;
            a = temporary1 + temporary2;
        }

        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }

    Sha512Digest digest{};
    for (std::size_t i = 0; i < state.size(); ++i) {
        for (std::size_t j = 0; j < 8U; ++j) {
            digest[i * 8U + j] = static_cast<Byte>(
                state[i] >> (56U - static_cast<unsigned int>(j * 8U))
            );
        }
    }

    return digest;
}

template <typename Digest>
std::string toHex(const Digest& digest) {
    constexpr char HEX[] = "0123456789abcdef";

    std::string result;
    result.reserve(digest.size() * 2U);

    for (Byte value : digest) {
        result.push_back(HEX[value >> 4]);
        result.push_back(HEX[value & 0x0FU]);
    }

    return result;
}

template <std::size_t BlockSize, typename Digest, typename HashFunction>
Digest hmacDigest(
    std::string_view key,
    std::string_view message,
    HashFunction hashFunction
) {
    std::array<Byte, BlockSize> normalizedKey{};

    if (key.size() > BlockSize) {
        const Digest keyDigest = hashFunction(key);
        std::copy(
            keyDigest.begin(),
            keyDigest.end(),
            normalizedKey.begin()
        );
    }
    else {
        std::copy(key.begin(), key.end(), normalizedKey.begin());
    }

    std::string inner;
    inner.resize(BlockSize);

    std::string outer;
    outer.resize(BlockSize);

    for (std::size_t i = 0; i < BlockSize; ++i) {
        inner[i] = static_cast<char>(normalizedKey[i] ^ 0x36U);
        outer[i] = static_cast<char>(normalizedKey[i] ^ 0x5CU);
    }

    inner.append(message.data(), message.size());
    const Digest innerDigest = hashFunction(inner);

    outer.append(
        reinterpret_cast<const char*>(innerDigest.data()),
        innerDigest.size()
    );

    return hashFunction(outer);
}

bool constantTimeEquals(
    std::string_view left,
    std::string_view right
) {
    const std::size_t length = std::max(left.size(), right.size());
    std::uint32_t difference = left.size() == right.size() ? 0U : 1U;

    for (std::size_t i = 0; i < length; ++i) {
        const Byte leftByte = i < left.size()
            ? static_cast<Byte>(static_cast<unsigned char>(left[i]))
            : 0U;
        const Byte rightByte = i < right.size()
            ? static_cast<Byte>(static_cast<unsigned char>(right[i]))
            : 0U;

        difference |= static_cast<std::uint32_t>(leftByte ^ rightByte);
    }

    return difference == 0U;
}

void checkArgumentCount(
    const std::vector<RegisterValue>& arguments,
    std::size_t expected,
    const char* functionName
) {
    if (arguments.size() != expected) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects " + std::to_string(expected) +
            " argument(s), received " + std::to_string(arguments.size())
        );
    }
}

const std::string& getStringArgument(
    const std::vector<RegisterValue>& arguments,
    std::size_t index,
    const char* functionName
) {
    if (index >= arguments.size()) {
        throw std::runtime_error(
            std::string(functionName) + " argument index out of range"
        );
    }

    const std::string* value =
        std::get_if<std::string>(&arguments[index]);

    if (value == nullptr) {
        throw std::runtime_error(
            std::string(functionName) +
            " expects a string at argument " + std::to_string(index)
        );
    }

    return *value;
}

}

void registerRuntimeHash(Runtime& runtime) {
    runtime.registerFunction(
        "sha256",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "sha256");
            return toHex(sha256Digest(getStringArgument(arguments, 0, "sha256")));
        }
    );

    runtime.registerFunction(
        "sha512",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 1, "sha512");
            return toHex(sha512Digest(getStringArgument(arguments, 0, "sha512")));
        }
    );

    runtime.registerFunction(
        "hmacSha256",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "hmacSha256");
            const std::string& key = getStringArgument(arguments, 0, "hmacSha256");
            const std::string& message = getStringArgument(arguments, 1, "hmacSha256");

            return toHex(hmacDigest<64U, Sha256Digest>(
                key,
                message,
                sha256Digest
            ));
        }
    );

    runtime.registerFunction(
        "hmacSha512",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "hmacSha512");
            const std::string& key = getStringArgument(arguments, 0, "hmacSha512");
            const std::string& message = getStringArgument(arguments, 1, "hmacSha512");

            return toHex(hmacDigest<128U, Sha512Digest>(
                key,
                message,
                sha512Digest
            ));
        }
    );

    runtime.registerFunction(
        "hashEquals",
        [](VM&, const std::vector<RegisterValue>& arguments) -> RegisterValue {
            checkArgumentCount(arguments, 2, "hashEquals");
            return constantTimeEquals(
                getStringArgument(arguments, 0, "hashEquals"),
                getStringArgument(arguments, 1, "hashEquals")
            );
        }
    );
}
