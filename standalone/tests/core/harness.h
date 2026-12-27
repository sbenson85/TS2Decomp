#pragma once
// golden_core's test harness: a test is a function that compares what the engine did with values written in the test.
// A failed comparison is recorded and the test goes on, so one run shows everything that differs.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace golden {

class Test {
public:
    // `actual` must equal `expected`; `what` names the value in the report.
    template <class A, class E> bool Equal(const std::string &what, const A &actual, const E &expected)
    {
        ++mChecks;
        const std::string got = Show(actual), want = Show(expected);
        if (got == want) return true;
        mFailures.push_back(what + "\n           got  " + got + "\n           want " + want);
        return false;
    }
    bool True(const std::string &what, bool condition) { return Equal(what, condition, true); }
    void Fail(const std::string &what) { ++mChecks, mFailures.push_back(what); }

    size_t Checks() const { return mChecks; }
    const std::vector<std::string> &Failures() const { return mFailures; }

private:
    // Values are compared as they are reported. Floating-point values show every bit (hexadecimal floats), one-byte
    // integers show as numbers.
    template <class T> static std::string Show(const T &value)
    {
        std::ostringstream out;
        if constexpr (std::is_same_v<T, bool>)
            out << (value ? "true" : "false");
        else if constexpr (std::is_floating_point_v<T>)
            out << std::hexfloat << static_cast<double>(value);
        else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>)
            out << static_cast<int64_t>(value);
        else
            out << value;
        return out.str();
    }

    size_t mChecks = 0;
    std::vector<std::string> mFailures;
};

struct TestCase {
    const char *name;
    void (*run)(Test &);
};

struct Area {
    const char *name;
    std::vector<TestCase> tests;
};

// The areas, one per file of this folder.
Area TextTests();
Area StorageTests();
Area ValueTests();
Area LuaTests();
Area SimAnticsTests();
// Tests on the files of an installed game (--game-dir), which it only reads.
Area GameFilesTests(const std::filesystem::path &gameDir);

// CRC-32 (IEEE 802.3, zlib's): the digest of outputs too long to write in a test.
uint32_t Crc32(const void *data, size_t size);
inline uint32_t Crc32(const std::vector<uint8_t> &bytes) { return Crc32(bytes.data(), bytes.size()); }
std::string Hex(uint32_t value);

// Test data that looks random and is the same everywhere (xorshift32, independent of the engine's generators).
std::vector<uint8_t> NoiseBytes(uint32_t seed, size_t count);

// A file name of our own in the system's temporary folder. The file is deleted at the end, if a test made one.
class TemporaryFile {
public:
    explicit TemporaryFile(const char *extension);
    ~TemporaryFile();
    TemporaryFile(const TemporaryFile &) = delete;
    TemporaryFile &operator=(const TemporaryFile &) = delete;

    std::string Path() const { return mPath.string(); }
    std::vector<uint8_t> Read() const;
    void Write(const std::string &text) const;

private:
    std::filesystem::path mPath;
};

} // namespace golden
