// Packages (DBPF, cGZDBSegmentPackedFile) whose header, index or contents are cut off or wrong.
#include "fuzz.h"

#include "tests/core/package.h"

#include <windows.h>

namespace golden {
namespace {

using namespace fuzz;
using Access = Package::Access;

constexpr uint32_t kType = 0x7e570003u, kGroup = 0x0a0b0c0du;
constexpr size_t kIndexCount = 0x24, kIndexOffset = 0x28, kIndexSize = 0x2c, kHoleCount = 0x30, kHoleOffset = 0x34;

cGZPersistResourceKey Key(uint32_t instance) { return {kType, kGroup, instance, 0}; }

Bytes Record(uint32_t instance)
{
    Bytes bytes(40 * instance);
    for (size_t i = 0; i < bytes.size(); ++i) bytes[i] = static_cast<uint8_t>("abcab"[(i + instance) % 5]);
    return bytes;
}

// A package of four records, the longer ones compressed.
Bytes SamplePackage()
{
    const TempFile file(".package");
    {
        const Package package(file.Path(), Access::kWrite);
        for (uint32_t i = 1; i <= 4; ++i) package.Write(Key(i), Record(i));
    }
    return file.Read();
}

void Put(Bytes &bytes, size_t at, uint32_t value)
{
    if (at + 4 <= bytes.size()) std::memcpy(&bytes[at], &value, 4);
}
uint32_t Get(const Bytes &bytes, size_t at)
{
    uint32_t value = 0;
    if (at + 4 <= bytes.size()) std::memcpy(&value, &bytes[at], 4);
    return value;
}

struct Outcome {
    bool opened = false;
    uint32_t count = 0;
    uint32_t whole = 0; // records that read back as written
};

Outcome Look(const Bytes &bytes)
{
    const TempFile file(".package");
    file.Write(bytes);
    const Package package(file.Path(), Access::kRead);
    Outcome outcome;
    outcome.opened = package.IsOpen();
    if (!outcome.opened) return outcome;
    outcome.count = package.Segment().GetRecordCount(nullptr);
    for (uint32_t i = 1; i <= 4; ++i) {
        const uint32_t size = package.Segment().GetRecordSize(Key(i));
        if (size != Package::kNoRecord && size <= 0x10000) outcome.whole += package.Read(Key(i)) == Record(i);
    }
    return outcome;
}

void Sample(Test &t)
{
    const Bytes bytes = SamplePackage();
    const Outcome outcome = Look(bytes);
    t.True("the sample opens", outcome.opened);
    t.True("its records", outcome.count >= 4);
    t.Equal("whole", outcome.whole, 4);
    t.True("an index inside the file", Get(bytes, kIndexOffset) + Get(bytes, kIndexSize) <= bytes.size());
}

void EveryTruncation(Test &t)
{
    const Bytes bytes = SamplePackage();
    const uint32_t indexEnd = Get(bytes, kIndexOffset) + Get(bytes, kIndexSize);
    size_t openedShort = 0, cuts = 0;
    for (size_t length = 0; length < indexEnd; length += length < 0x70 ? 1 : 7, ++cuts)
        openedShort += Look(Bytes(bytes.begin(), bytes.begin() + length)).opened;
    t.True("there are cuts to try", cuts > 100);
    t.Equal("files cut before the end of the index that open", openedShort, 0);
}

void HeaderFields(Test &t)
{
    const Bytes bytes = SamplePackage();
    const auto opens = [&](size_t at, uint32_t value) {
        Bytes changed = bytes;
        Put(changed, at, value);
        return Look(changed).opened;
    };
    t.True("another signature", !opens(0, 0x46504245u));
    t.True("a version of the future", !opens(4, 2));
    t.True("2^27 entries", !opens(kIndexCount, 0x7ffffffu));
    t.True("2^32 - 1 entries", !opens(kIndexCount, 0xffffffffu));
    t.True("an index past the end", !opens(kIndexOffset, static_cast<uint32_t>(bytes.size())));
    t.True("an index at 4 GB", !opens(kIndexOffset, 0xffffff00u));
    t.True("an index longer than the file", !opens(kIndexSize, static_cast<uint32_t>(bytes.size())));
    t.True("2^27 holes", !opens(kHoleCount, 0x7ffffffu));
    t.True("holes past the end", !opens(kHoleOffset, static_cast<uint32_t>(bytes.size()) + 1));
}

void MoreEntriesThanThereAre(Test &t)
{
    const Bytes bytes = SamplePackage();
    const uint32_t count = Get(bytes, kIndexCount);
    for (const uint32_t claimed : {count + 1000, count + 100000}) {
        Bytes changed = bytes;
        Put(changed, kIndexCount, claimed);
        t.True("an index cut short by its count is not read", !Look(changed).opened);
    }
}

void RecordsPointingAway(Test &t)
{
    const Bytes bytes = SamplePackage();
    const uint32_t index = Get(bytes, kIndexOffset), count = Get(bytes, kIndexCount);
    t.True("there is an index", count >= 4 && index + count * 20 <= bytes.size());
    for (const uint32_t away : {static_cast<uint32_t>(bytes.size()), 0x7fffffffu}) {
        Bytes changed = bytes;
        for (uint32_t i = 0; i < count; ++i) Put(changed, index + i * 20 + 12, away);
        t.Equal("records that point outside the file give nothing back", Look(changed).whole, 0);
    }
    Bytes longer = bytes;
    for (uint32_t i = 0; i < count; ++i) Put(longer, index + i * 20 + 16, 0x4000);
    t.Equal("records longer than the file give nothing back", Look(longer).whole, 0);
}

void DamagedPackages(Test &t)
{
    const Bytes bytes = SamplePackage();
    const uint32_t index = Get(bytes, kIndexOffset);
    Random random(0x2024);
    size_t looked = 0, whole = 0;
    for (int i = 0; i < 150; ++i) {
        // Damage to the stored records only: the header and the index stay, the decompression sees what is wrong.
        Bytes changed = bytes;
        for (int n = 0; n < 3; ++n) changed[0x60 + random.Below(index - 0x60)] ^= static_cast<uint8_t>(1 + random.Below(255));
        const Outcome outcome = Look(changed);
        looked += outcome.opened;
        whole += outcome.whole;
    }
    t.Equal("packages with damaged records still open", looked, 150);
    t.True("some records are lost", whole < 600);
    t.True("others are read", whole > 0);
}

void BadFiles(Test &t)
{
    t.True("an empty file, for reading", !Look({}).opened);
    t.True("text", !Look(BytesOf("no package at all, only words that go on for a while")).opened);
    Random random(3);
    t.True("noise", !Look(random.Noise(4096)).opened);
    Bytes header = BytesOf("DBPF");
    header.resize(0x60);
    const Outcome zeros = Look(header);
    t.True("a header of zeros is an empty package", zeros.opened);
    t.Equal("with no record", zeros.count, 0);
}

void RefusedWrites(Test &t)
{
    const Bytes bytes = SamplePackage();
    const TempFile file(".package");
    file.Write(bytes);
    SetFileAttributesA(file.Path().c_str(), FILE_ATTRIBUTE_READONLY);
    {
        const Package writing(file.Path(), Access::kWrite);
        t.True("a read-only file does not open for writing", !writing.IsOpen());
    }
    {
        const Package reading(file.Path(), Access::kRead);
        t.True("it opens for reading", reading.IsOpen());
        t.True("takes no record", !reading.Write(Key(9), BytesOf("no")));
        t.True("and loses none", !reading.Segment().DeleteRecord(Key(1)));
    }
    SetFileAttributesA(file.Path().c_str(), FILE_ATTRIBUTE_NORMAL);
    t.True("the file is as it was", file.Read() == bytes);
}

} // namespace

Area PackageFuzz()
{
    return {"packages",
            {{"a sound package", Sample},
             {"a file cut before the end of its index", EveryTruncation},
             {"header fields out of range", HeaderFields},
             {"an index count the file cannot hold", MoreEntriesThanThereAre},
             {"records that point outside the file", RecordsPointingAway},
             {"damaged record bytes", DamagedPackages},
             {"files that are no package", BadFiles},
             {"a file that refuses writes", RefusedWrites}}};
}

} // namespace golden
