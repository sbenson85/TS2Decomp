#pragma once
// golden_world's checks. A check compares what our code answered with a value written down in the suite, exactly: whole
// numbers and text as they are, floats by their IEEE-754 bits (no rounding, no tolerance, so -0 and +0 differ).
//
// Every check prints one [PASS] or [FAIL] line; a failed one also prints both values, the actual one in the form the
// suite writes it. Long answers are pinned by a digest (FNV-1a, 64 bits) beside the few numbers a reader can check.
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <type_traits>
#include <vector>

namespace golden {

// A float written by its bits: for results that no short decimal names.
constexpr float Bits(uint32_t bits) { return std::bit_cast<float>(bits); }

class Digest {
public:
    void Add(uint32_t word)
    {
        for (int shift = 0; shift < 32; shift += 8) mValue = (mValue ^ uint8_t(word >> shift)) * 0x100000001b3ull;
        ++mCount;
    }
    void Add(int32_t word) { Add(uint32_t(word)); }
    void Add(bool word) { Add(uint32_t(word)); }
    void Add(float value) { Add(std::bit_cast<uint32_t>(value)); }
    void Add(const float *values, size_t count)
    {
        for (size_t i = 0; i < count; ++i) Add(values[i]);
    }

    // "<words>:<hash>"
    std::string Text() const
    {
        char text[40];
        std::snprintf(text, sizeof text, "%u:%016llx", unsigned(mCount), static_cast<unsigned long long>(mValue));
        return text;
    }

private:
    uint64_t mValue = 0xcbf29ce484222325ull;
    uint32_t mCount = 0;
};

class Report {
public:
    // With `breakExpectations` every expected value is changed before it is compared, so that every check must fail:
    // the run that shows no check passes whatever it is given.
    explicit Report(bool breakExpectations) : mBreak(breakExpectations) {}

    void Suite(const char *name)
    {
        mSuite = name;
        std::printf("== %s\n", name);
    }

    template <class T>
        requires std::is_integral_v<T>
    void Equal(const char *what, T actual, std::type_identity_t<T> expected)
    {
        if (mBreak) expected = std::is_same_v<T, bool> ? T(!expected) : T(expected ^ 1);
        Result(what, actual == expected, std::to_string(actual), std::to_string(expected));
    }
    void Equal(const char *what, const std::string &actual, std::string expected)
    {
        if (mBreak) expected += '?';
        Result(what, actual == expected, actual, expected);
    }
    void Equal(const char *what, const Digest &actual, const char *expected) { Equal(what, actual.Text(), expected); }

    void Floats(const char *what, const float *actual, std::initializer_list<float> expected)
    {
        std::vector<float> wanted(expected);
        if (mBreak) wanted.back() = std::bit_cast<float>(std::bit_cast<uint32_t>(wanted.back()) ^ 1);
        const bool same = std::memcmp(actual, wanted.data(), wanted.size() * sizeof(float)) == 0;
        Result(what, same, FloatText(actual, wanted.size()), FloatText(wanted.data(), wanted.size()));
    }
    void Float(const char *what, float actual, float expected) { Floats(what, &actual, {expected}); }

    // A list of whole numbers: "1 2 3".
    template <class Range> static std::string List(const Range &values)
    {
        std::string text;
        for (const auto value : values) text += (text.empty() ? "" : " ") + std::to_string(value);
        return text;
    }

    uint32_t Checks() const { return mChecks; }
    uint32_t Failures() const { return mFailures; }

private:
    void Result(const char *what, bool passed, const std::string &actual, const std::string &expected)
    {
        ++mChecks;
        std::printf("[%s] %s: %s\n", passed ? "PASS" : "FAIL", mSuite, what);
        if (passed) return;
        ++mFailures;
        std::printf("       expected %s\n       actual   %s\n", expected.c_str(), actual.c_str());
    }

    static std::string FloatText(const float *values, size_t count)
    {
        std::string text;
        for (size_t i = 0; i < count; ++i) {
            char part[48];
            std::snprintf(part, sizeof part, "%s%.9g (0x%08x)", i ? ", " : "", double(values[i]),
                          unsigned(std::bit_cast<uint32_t>(values[i])));
            text += part;
        }
        return text;
    }

    const bool mBreak;
    const char *mSuite = "";
    uint32_t mChecks = 0, mFailures = 0;
};

} // namespace golden
