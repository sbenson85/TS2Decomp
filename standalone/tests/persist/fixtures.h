#pragma once
// What golden_persist's areas share: golden_core's harness, folders and keys of our own, and the engine's services that
// some of the classes under test ask for.
#include "tests/core/harness.h"
#include "tests/core/package.h"

#include "gz/cIGZPersistDBRecord.h"
#include "gz/cRZAutoRefCount.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace golden {

// The areas, one per file of this folder.
Area PackageTests();
Area RecordTests();
Area SegmentTests();
Area PropertyTests();
Area ParsingTests();
Area FileTests();
Area ScriptInterfaceTests();

} // namespace golden

namespace golden::persist {

using Bytes = std::vector<uint8_t>;

inline Bytes BytesOf(std::string_view text) { return {text.begin(), text.end()}; }
inline std::string TextOf(const Bytes &bytes) { return {bytes.begin(), bytes.end()}; }

// A record type, group and compressible text that no game file has.
constexpr uint32_t kType = 0x7e570001u;
constexpr uint32_t kOtherType = 0x7e570002u;
constexpr uint32_t kGroup = 0x0a0b0c0du;
constexpr uint32_t kOtherGroup = 0x0a0b0c0eu;

inline cGZPersistResourceKey Key(uint32_t instance, uint32_t type = kType, uint32_t group = kGroup, uint32_t resource = 0)
{
    return {type, group, instance, resource};
}
inline const uint32_t *Words(const cGZPersistResourceKey &key) { return &key.type; }

// `count` bytes of text that compresses well.
Bytes RepeatedText(size_t count);

// An empty folder in the system's temporary folder, removed with everything in it at the end of the scope, however the
// scope ends.
class TemporaryFolder {
public:
    TemporaryFolder();
    ~TemporaryFolder();
    TemporaryFolder(const TemporaryFolder &) = delete;
    TemporaryFolder &operator=(const TemporaryFolder &) = delete;

    std::string Path() const { return mPath.string(); }
    std::string Path(const char *name) const { return (mPath / name).string(); }
    // The names of the files in it, in order, with a space between them.
    std::string Files() const;
    uint32_t FileSize(const char *name) const;
    Bytes Read(const char *name) const;
    void Write(const char *name, const Bytes &bytes) const;

private:
    std::filesystem::path mPath;
};

// The framework and the COM registry, there while one of these is: the interpreter's threads and the property sets' XML
// come from the registry.
class Services {
public:
    Services();
    ~Services();
    Services(const Services &) = delete;
    Services &operator=(const Services &) = delete;
};

} // namespace golden::persist
