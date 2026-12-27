#pragma once
// golden_audio_mixer's harness: a case compares what the mixer and the movie codecs did with values written in it. A
// failed comparison is recorded and the case goes on; a case that compares nothing fails.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace golden {

class Test {
public:
    // Integers, booleans, enums and digests: `actual` must be `expected`.
    template <class A, class E> void Eq(const char *what, A actual, E expected, int line = __builtin_LINE())
    {
        ++checks;
        const auto got = static_cast<unsigned long long>(actual), want = static_cast<unsigned long long>(expected);
        if (got == want) return;
        ++failures;
        std::printf("    line %d: %s: got 0x%llx, expected 0x%llx\n", line, what, got, want);
    }
    void True(const char *what, bool condition, int line = __builtin_LINE()) { Eq(what, condition, true, line); }

    size_t checks = 0;
    size_t failures = 0;
};

struct Case {
    const char *name;
    void (*run)(Test &);
};

// The areas, one per file of this folder.
std::vector<Case> DecoderCases();
std::vector<Case> DspCases();
std::vector<Case> LibraryCases();
std::vector<Case> MixCases();
std::vector<Case> MadCowCases();

// FNV-1a.
inline uint64_t Digest(const void *data, size_t size, uint64_t hash = 0xcbf29ce484222325ull)
{
    const auto *bytes = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 0x100000001b3ull;
    return hash;
}
template <class T> uint64_t Digest(const std::vector<T> &values) { return Digest(values.data(), values.size() * sizeof(T)); }

inline uint32_t Bits(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

// Data that looks random and is the same everywhere (xorshift32).
inline std::vector<uint8_t> Noise(uint32_t seed, size_t count)
{
    std::vector<uint8_t> bytes(count);
    for (uint8_t &byte : bytes) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        byte = static_cast<uint8_t>(seed >> 24);
    }
    return bytes;
}

} // namespace golden
