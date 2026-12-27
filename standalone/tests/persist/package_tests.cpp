// A package file (DBPF, cGZDBSegmentPackedFile) from its first record to its last: what is written over, deleted and
// written again, where the space goes, and when the file is packed together. Offsets and sizes follow from the format:
// a header of 0x60 bytes, the records, an index of 20 bytes a record (24 with resource numbers), and 8 bytes a hole.
#include "fixtures.h"

#include "gz/cGZPersistResourceKeyFilterByGroup.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "gz/cGZPersistResourceKeyFilterByTypes.h"

#include <cstddef>
#include <cstring>

namespace golden {
namespace {

using namespace persist;
using Access = Package::Access;

constexpr uint32_t kHeaderSize = 0x60;
constexpr uint32_t kEntrySize = 20;
constexpr float kNeverCompact = 1e9f;
// The directory of the compressed records, a record itself.
constexpr cGZPersistResourceKey kCompressionDirectory{0xe86b1eefu, 0xe86b1eefu, 0x286b1f03u, 0};

// The free space, "count/bytes": what can be used at once and what waits for the next flush.
std::string FreeSpace(const Package &package)
{
    uint32_t count = 0, total = 0;
    package.File().GetFreeRangeTotals(&count, &total);
    return std::to_string(count) + "/" + std::to_string(total);
}

DBPFHeader HeaderOf(const TemporaryFolder &folder, const char *name)
{
    DBPFHeader header{};
    const Bytes bytes = folder.Read(name);
    if (bytes.size() >= sizeof header) std::memcpy(&header, bytes.data(), sizeof header);
    return header;
}

uint32_t OffsetOf(const Package &package, uint32_t instance)
{
    return package.File().GetRecordOffset(Words(Key(instance)));
}

// The bytes of a record as the file has them.
Bytes StoredBytes(const Package &package, const cGZPersistResourceKey &key)
{
    uint32_t size = package.File().GetRecordStoredSize(Words(key));
    if (size == Package::kNoRecord) return {};
    Bytes bytes(size);
    package.File().ReadRecordData(Words(key), bytes.data(), &size);
    bytes.resize(size);
    return bytes;
}

void Lifecycle(Test &t)
{
    const TemporaryFolder folder;
    const std::string path = folder.Path("life.package");
    t.True("no file opens for reading", !Package(path, Access::kRead).IsOpen());
    {
        const Package package(path, Access::kWrite);
        t.True("a new file opens for writing", package.IsOpen());
        t.True("it can be written", package.Segment().IsWritable());
        t.Equal("records in a new package", package.Segment().GetRecordCount(nullptr), 0);
        for (uint32_t i = 1; i <= 5; ++i) t.True("a record is written", package.Write(Key(i), Bytes(9 * i, uint8_t(i))));
        t.True("one is written over, longer", package.Write(Key(2), BytesOf("the second, written a second time")));
        t.True("one is written over, shorter", package.Write(Key(4), BytesOf("4")));
        t.True("one is deleted", package.Segment().DeleteRecord(Key(3)));
        t.True("it is not deleted twice", !package.Segment().DeleteRecord(Key(3)));
        t.True("an empty record", package.Write(Key(6), {}));
        t.Equal("records before the file is closed", package.Segment().GetRecordCount(nullptr), 5);
    }
    {
        const Package package(path, Access::kRead);
        t.True("it opens again", package.IsOpen());
        t.True("not for writing", !package.Segment().IsWritable());
        t.Equal("records in the file", package.Segment().GetRecordCount(nullptr), 5);
        t.True("the first", package.Read(Key(1)) == Bytes(9, 1));
        t.Equal("the one written over, longer", TextOf(package.Read(Key(2))), "the second, written a second time");
        t.True("the deleted one is gone", !package.Segment().TestForRecord(Key(3)));
        t.Equal("the size of the deleted one", package.Segment().GetRecordSize(Key(3)), Package::kNoRecord);
        t.Equal("the one written over, shorter", TextOf(package.Read(Key(4))), "4");
        t.True("the last", package.Read(Key(5)) == Bytes(45, 5));
        t.Equal("the size of the empty one", package.Segment().GetRecordSize(Key(6)), 0);
        t.True("a file open for reading takes no record", !package.Write(Key(7), BytesOf("no")));
        t.True("and loses none", !package.Segment().DeleteRecord(Key(1)));
    }
    {
        const Package package(path, Access::kWrite);
        t.True("a deleted key can come back", package.Write(Key(3), BytesOf("back")));
    }
    const Package package(path, Access::kRead);
    t.Equal("records in the end", package.Segment().GetRecordCount(nullptr), 6);
    t.Equal("the one that came back", TextOf(package.Read(Key(3))), "back");
}

void FileFormat(Test &t)
{
    const TemporaryFolder folder;
    {
        const Package package(folder.Path("format.package"), Access::kWrite);
        package.File().SetCompressAll(0);
        // The owner's version is given to the package before its file is made.
        package.File().SetUserVersion(3, 14);
        package.Segment().Close();
        std::filesystem::remove(folder.Path("format.package"));
        package.Segment().Open(true, true);
        package.File().SetGroupInfo(0x1234);
        package.Write(Key(1), Bytes(100, 0xaa));
        package.Write(Key(2, kOtherType, kOtherGroup), Bytes(50, 0xbb));
    }
    const Bytes file = folder.Read("format.package");
    const DBPFHeader header = HeaderOf(folder, "format.package");
    if (!t.Equal("the file's size", file.size(), kHeaderSize + 150 + 2 * kEntrySize)) return;
    t.Equal("the first four bytes", TextOf(Bytes(file.begin(), file.begin() + 4)), "DBPF");
    t.Equal("the format's version", header.majorVersion, 1);
    t.Equal("the format's minor version", header.minorVersion, 2);
    t.Equal("the owner's version", header.userVersionMajor, 3);
    t.Equal("the owner's minor version", header.userVersionMinor, 14);
    t.Equal("the group information", header.groupInfo, 0x1234);
    t.Equal("the index's version", header.indexMajorVersion, 7);
    t.Equal("the index's minor version", header.indexMinorVersion, 1);
    t.Equal("the index's records", header.indexCount, 2);
    t.Equal("the index's size", header.indexSize, 2 * kEntrySize);
    t.Equal("the index follows the records", header.indexOffset, kHeaderSize + 150);
    t.Equal("no holes", header.holeCount, 0);

    // The entries: type, group, instance, offset, size.
    uint32_t entries[2][5]{};
    std::memcpy(entries, file.data() + kHeaderSize + 150, sizeof entries);
    const uint32_t first = entries[0][0] == kType ? 0 : 1;
    t.Equal("the first entry's type", Hex(entries[first][0]), Hex(kType));
    t.Equal("its group", Hex(entries[first][1]), Hex(kGroup));
    t.Equal("its instance", entries[first][2], 1);
    t.Equal("its offset", entries[first][3], kHeaderSize);
    t.Equal("its size", entries[first][4], 100);
    t.Equal("the second entry's group", Hex(entries[1 - first][1]), Hex(kOtherGroup));
    t.Equal("the second entry's offset", entries[1 - first][3], kHeaderSize + 100);
    t.Equal("the byte before it", file[kHeaderSize + 99], 0xaa);
    t.Equal("its first byte", file[kHeaderSize + 100], 0xbb);

    {
        const Package package(folder.Path("format.package"), Access::kWrite);
        uint32_t major = 0, minor = 0;
        package.File().GetFileUserVersion(&major, &minor);
        t.Equal("the owner's version, read back", major * 100 + minor, 314);
        t.Equal("the group information, read back", package.File().GetGroupInfo(), 0x1234);
        package.File().SetUserVersion(5, 15);
        package.Write(Key(3), BytesOf("a change"));
    }
    // A file that is there keeps the major version it was made with.
    const DBPFHeader changed = HeaderOf(folder, "format.package");
    t.Equal("the version of a changed file", changed.userVersionMajor * 100 + changed.userVersionMinor, 315);
}

void HolesAndReuse(Test &t)
{
    const TemporaryFolder folder;
    const std::string path = folder.Path("holes.package");
    {
        const Package package(path, Access::kWrite);
        package.File().SetCompactRatio(kNeverCompact);
        for (uint32_t i = 1; i <= 5; ++i) package.Write(Key(i), NoiseBytes(i, 100 * i));
        t.Equal("the fifth record's offset", OffsetOf(package, 5), kHeaderSize + 1000);
        t.Equal("no free space in a new file", FreeSpace(package), "0/0");
        // The second and the third are neighbours: one hole of 500 bytes.
        package.Segment().DeleteRecord(Key(2));
        t.Equal("one deleted", FreeSpace(package), "1/200");
        package.Segment().DeleteRecord(Key(3));
        t.Equal("its neighbour deleted", FreeSpace(package), "1/500");
    }
    // Closing puts the index (three entries) and the list of holes (one) into the hole's start; the rest stays free.
    constexpr uint32_t kUsed = 3 * kEntrySize + 8;
    const DBPFHeader header = HeaderOf(folder, "holes.package");
    const Bytes file = folder.Read("holes.package");
    t.Equal("the index is in the hole", header.indexOffset, kHeaderSize + 100);
    t.Equal("so is the list of holes", header.holeOffset, kHeaderSize + 100 + 3 * kEntrySize);
    t.Equal("holes in the file", header.holeCount, 1);
    t.Equal("their list's size", header.holeSize, 8);
    t.Equal("the file has not grown", file.size(), kHeaderSize + 1500);
    uint32_t hole[2]{};
    if (header.holeOffset + sizeof hole <= file.size()) std::memcpy(hole, file.data() + header.holeOffset, sizeof hole);
    t.Equal("the hole's offset", hole[0], kHeaderSize + 100 + kUsed);
    t.Equal("the hole's size", hole[1], 500 - kUsed);

    {
        const Package package(path, Access::kWrite);
        package.File().SetCompactRatio(kNeverCompact);
        t.Equal("the hole is known when the file is open again", FreeSpace(package), "1/432");
        t.True("a record that fits the hole", package.Write(Key(6), NoiseBytes(6, 400)));
        t.Equal("goes into it", OffsetOf(package, 6), kHeaderSize + 100 + kUsed);
        t.True("one that doesn't fit what is left", package.Write(Key(7), NoiseBytes(7, 160)));
        t.True("goes behind the records", OffsetOf(package, 7) >= kHeaderSize + 1500);
        t.True("one that fits exactly", package.Write(Key(8), NoiseBytes(8, 32)));
        t.Equal("fills the hole", OffsetOf(package, 8), kHeaderSize + 100 + kUsed + 400);
    }
    const Package package(path, Access::kRead);
    t.Equal("records in the end", package.Segment().GetRecordCount(nullptr), 6);
    for (const uint32_t i : {1u, 4u, 5u}) t.True("an old record is whole", package.Read(Key(i)) == NoiseBytes(i, 100 * i));
    t.True("the one in the hole", package.Read(Key(6)) == NoiseBytes(6, 400));
    t.True("the one behind", package.Read(Key(7)) == NoiseBytes(7, 160));
    t.True("the one that fills it", package.Read(Key(8)) == NoiseBytes(8, 32));
}

void SpaceThatWaits(Test &t)
{
    // What a file on disk still refers to is not written over before the file's new index is there.
    const TemporaryFolder folder;
    const std::string path = folder.Path("waits.package");
    {
        const Package package(path, Access::kWrite);
        for (uint32_t i = 0; i < 4; ++i) package.Write(Key(i), NoiseBytes(i + 1, 1000));
    }
    const Package package(path, Access::kWrite);
    package.File().SetCompactRatio(kNeverCompact);
    package.Segment().DeleteRecord(Key(1));
    PackedFileInfo info{};
    package.File().GetInfo(&info);
    t.Equal("the deleted record's space is not free yet", info.totalA, 0);
    t.Equal("it waits", info.totalB, 1000);
    package.Write(Key(4), NoiseBytes(5, 500));
    t.True("a new record goes behind the others", OffsetOf(package, 4) >= kHeaderSize + 4000);
    t.True("the deleted record's bytes are still in the file", [&] {
        Bytes bytes(1000);
        package.File().ReadAt(bytes.data(), kHeaderSize + 1000, 1000);
        return bytes == NoiseBytes(2, 1000);
    }());
    package.Segment().Flush();
    package.Write(Key(5), NoiseBytes(6, 600));
    t.Equal("after a flush the space is used", OffsetOf(package, 5), kHeaderSize + 1000);
    t.True("the new record", package.Read(Key(5)) == NoiseBytes(6, 600));
    t.True("the one after it is whole", package.Read(Key(2)) == NoiseBytes(3, 1000));
}

void BestFit(Test &t)
{
    // Holes of 300, 120 and 200 bytes, with a record between each two.
    const TemporaryFolder folder;
    const Package package(folder.Path("fit.package"), Access::kWrite);
    package.File().SetCompactRatio(kNeverCompact);
    const uint32_t sizes[] = {300, 10, 120, 10, 200, 10};
    for (uint32_t i = 0; i < 6; ++i) package.Write(Key(i), NoiseBytes(i + 1, sizes[i]));
    for (const uint32_t i : {0u, 2u, 4u}) package.Segment().DeleteRecord(Key(i));
    t.Equal("three holes", FreeSpace(package), "3/620");
    package.Write(Key(10), NoiseBytes(10, 110));
    t.Equal("the smallest hole that is big enough", OffsetOf(package, 10), kHeaderSize + 310);
    package.Write(Key(11), NoiseBytes(11, 180));
    t.Equal("the next smallest", OffsetOf(package, 11), kHeaderSize + 440);
    package.Write(Key(12), NoiseBytes(12, 250));
    t.Equal("the big one", OffsetOf(package, 12), kHeaderSize);
    package.Write(Key(13), NoiseBytes(13, 50));
    t.Equal("and the rest of it", OffsetOf(package, 13), kHeaderSize + 250);
    t.Equal("what is left: ten and twenty bytes", FreeSpace(package), "2/30");
}

void FreeRanges(Test &t)
{
    // The free space as such: ranges are given and taken without records.
    const TemporaryFolder folder;
    const Package package(folder.Path("ranges.package"), Access::kWrite);
    package.File().SetCompactRatio(kNeverCompact);
    package.Write(Key(1), NoiseBytes(1, 1000));
    uint32_t offset = 0;
    t.True("space at the end", package.File().AllocateSpace(&offset, 200));
    t.Equal("behind the record", offset, kHeaderSize + 1000);
    package.File().AddFreeRange(kHeaderSize + 1000, 50);
    package.File().AddFreeRange(kHeaderSize + 1100, 50);
    t.Equal("two ranges apart", FreeSpace(package), "2/100");
    package.File().AddFreeRange(kHeaderSize + 1050, 50);
    t.Equal("the space between joins them", FreeSpace(package), "1/150");
    package.File().AddFreeRange(kHeaderSize + 1150, 50);
    t.Equal("one that follows is added", FreeSpace(package), "1/200");
    t.True("no size, no range", package.File().AddFreeRange(kHeaderSize, 0));
    t.Equal("nothing changed", FreeSpace(package), "1/200");
    t.True("a part is taken", package.File().AllocateSpace(&offset, 120));
    t.Equal("from the start", offset, kHeaderSize + 1000);
    t.Equal("the rest stays", FreeSpace(package), "1/80");
    // More than is left at the end of the file: the last range grows with the file.
    t.True("more than there is", package.File().AllocateSpace(&offset, 100));
    t.Equal("from where the last range began", offset, kHeaderSize + 1120);
    t.Equal("nothing is left", FreeSpace(package), "0/0");
    PackedFileInfo info{};
    package.File().GetInfo(&info);
    t.Equal("the file has grown by the difference", info.fileLength, kHeaderSize + 1220);
    t.Equal("the header's size", info.headerBytes, kHeaderSize);
    t.Equal("free ranges in the overview", info.freeA.size() + info.freeB.size(), 0);
}

void Compacting(Test &t)
{
    const TemporaryFolder folder;
    const std::string path = folder.Path("compact.package");
    uint32_t fullSize = 0;
    {
        const Package package(path, Access::kWrite);
        package.File().SetCompactRatio(kNeverCompact);
        for (uint32_t i = 0; i < 40; ++i) package.Write(Key(i), NoiseBytes(i + 1, 200 + i));
        package.Segment().Close();
        fullSize = folder.FileSize("compact.package");
        package.Segment().Open(true, true);
        for (uint32_t i = 0; i < 40; i += 2) package.Segment().DeleteRecord(Key(i));
        package.Segment().Flush();
        t.True("deleting doesn't make the file smaller", folder.FileSize("compact.package") >= fullSize);
        t.True("packing it", package.File().Compact() != 0);
        t.Equal("no free space is left", FreeSpace(package), "0/0");
        t.True("the package is still open for writing", package.Segment().IsWritable());
        t.True("a record of the packed file", package.Read(Key(7)) == NoiseBytes(8, 207));
        t.True("packing a packed file", package.File().Compact() != 0);
    }
    t.Equal("the full file's size", fullSize, kHeaderSize + 40 * 200 + 780 + 40 * kEntrySize);
    // The 20 records with odd numbers: 200 bytes each and 400 more.
    t.Equal("the packed file's size", folder.FileSize("compact.package"), kHeaderSize + 20 * 200 + 400 + 20 * kEntrySize);
    t.Equal("no other file is left", folder.Files(), "compact.package");
    const Package package(path, Access::kRead);
    t.Equal("records in the packed file", package.Segment().GetRecordCount(nullptr), 20);
    uint32_t whole = 0;
    for (uint32_t i = 1; i < 40; i += 2) whole += package.Read(Key(i)) == NoiseBytes(i + 1, 200 + i);
    t.Equal("whole records", whole, 20);
    t.True("a deleted record stays deleted", !package.Segment().TestForRecord(Key(8)));
}

void CompactingByItself(Test &t)
{
    const TemporaryFolder folder;
    for (const char *const name : {"kept.package", "packed.package"}) {
        const Package package(folder.Path(name), Access::kWrite);
        for (uint32_t i = 0; i < 10; ++i) package.Write(Key(i), NoiseBytes(i + 1, 1000));
    }
    // By itself a file is packed when more than 15 % of it is free, against what isn't.
    {
        const Package package(folder.Path("kept.package"), Access::kWrite);
        package.Segment().DeleteRecord(Key(4));
    }
    {
        const Package package(folder.Path("packed.package"), Access::kWrite);
        for (const uint32_t i : {4u, 5u, 6u}) package.Segment().DeleteRecord(Key(i));
    }
    t.True("one record of ten: not packed", folder.FileSize("kept.package") > kHeaderSize + 10000);
    t.Equal("three of ten: packed", folder.FileSize("packed.package"), kHeaderSize + 7000 + 7 * kEntrySize);
    t.Equal("no other file is left", folder.Files(), "kept.package packed.package");
    const Package package(folder.Path("packed.package"), Access::kRead);
    t.True("its last record", package.Read(Key(9)) == NoiseBytes(10, 1000));
}

void Emptied(Test &t)
{
    const TemporaryFolder folder;
    {
        const Package package(folder.Path("empty.package"), Access::kWrite);
        package.File().SetCompactRatio(kNeverCompact);
        for (uint32_t i = 0; i < 3; ++i) package.Write(Key(i), NoiseBytes(i + 1, 500));
        package.Segment().Flush();
        for (uint32_t i = 0; i < 3; ++i) package.Segment().DeleteRecord(Key(i));
        t.True("an emptied package is packed", package.File().Compact() != 0);
    }
    t.Equal("to its header", folder.FileSize("empty.package"), kHeaderSize);
    const Package package(folder.Path("empty.package"), Access::kWrite);
    t.True("it opens", package.IsOpen());
    t.Equal("without records", package.Segment().GetRecordCount(nullptr), 0);
    t.True("and takes new ones", package.Write(Key(9), BytesOf("new")));
    t.Equal("behind the header", OffsetOf(package, 9), kHeaderSize);
}

void Compression(Test &t)
{
    const TemporaryFolder folder;
    const std::string path = folder.Path("compressed.package");
    const Bytes text = RepeatedText(4000), noise = NoiseBytes(77, 600), little(49, 0);
    {
        const Package package(path, Access::kWrite);
        package.Write(Key(1), text);
        package.Write(Key(2), noise);
        package.Write(Key(3), little);
        package.Write(Key(4), Bytes(50, 0));
    }
    const Package package(path, Access::kRead);
    const auto compressed = [&](uint32_t instance) { return package.File().IsRecordCompressed(Words(Key(instance))); };
    t.True("text is compressed", compressed(1));
    t.True("noise is not: it would not get smaller", !compressed(2));
    t.True("49 bytes are not", !compressed(3));
    t.True("50 bytes are", compressed(4));
    t.Equal("the text's full size", package.Segment().GetRecordSize(Key(1)), 4000);
    t.True("the text", package.Read(Key(1)) == text);
    t.True("the noise", package.Read(Key(2)) == noise);
    t.True("the 49 bytes", package.Read(Key(3)) == little);
    t.True("the 50 bytes", package.Read(Key(4)) == Bytes(50, 0));
    t.Equal("the directory counts as a record", package.Segment().GetRecordCount(nullptr), 5);
    t.True("it is there", package.Segment().TestForRecord(kCompressionDirectory));
    t.Equal("it lists two records", package.Segment().GetRecordSize(kCompressionDirectory), 2 * 16);

    // What is in the file: the stored size, the RefPack mark, the full size (three bytes, high byte first).
    const Bytes raw = StoredBytes(package, Key(1));
    if (!t.True("its size in the file is a small part", raw.size() > 9 && raw.size() < 400)) return;
    uint32_t written = 0;
    std::memcpy(&written, raw.data(), 4);
    t.Equal("the stored size", written, raw.size());
    t.Equal("the mark", raw[4] * 256 + raw[5], 0x10fb);
    t.Equal("the full size", (raw[6] << 16) + (raw[7] << 8) + raw[8], 4000);
}

void CompressionByTypeAndGroup(Test &t)
{
    const TemporaryFolder folder;
    const Package package(folder.Path("filtered.package"), Access::kWrite);
    const Bytes text = RepeatedText(1000);
    const auto writeAndAsk = [&](const cGZPersistResourceKey &key) {
        package.Write(key, text);
        return package.File().IsRecordCompressed(Words(key));
    };
    t.True("everything is compressed at first", writeAndAsk(Key(1)));
    package.File().SetCompressAll(0);
    t.True("nothing is when that is taken away", !writeAndAsk(Key(1)));
    package.File().EditCompressedTypes(kType, true);
    t.True("a type to compress", writeAndAsk(Key(2)));
    t.True("another type is not", !writeAndAsk(Key(3, kOtherType)));
    package.File().EditCompressedGroups(kOtherGroup, true);
    t.True("a group to compress", writeAndAsk(Key(4, kOtherType, kOtherGroup)));
    package.File().EditCompressedTypes(kType, false);
    t.True("the type no more", !writeAndAsk(Key(5)));
    t.True("what was compressed stays so", package.File().IsRecordCompressed(Words(Key(2))));
    t.True("until it is written over", !writeAndAsk(Key(2)));
    for (const uint32_t i : {1u, 2u, 5u}) t.True("the text", package.Read(Key(i)) == text);
}

void PackingCompressed(Test &t)
{
    // Packing copies the compressed bytes as they are.
    const TemporaryFolder folder;
    const std::string path = folder.Path("both.package");
    Bytes before;
    {
        const Package package(path, Access::kWrite);
        package.File().SetCompactRatio(kNeverCompact);
        package.File().SetCompressAll(1);
        for (uint32_t i = 0; i < 8; ++i) package.Write(Key(i), RepeatedText(1000 + 100 * i));
        package.File().SetCompressAll(0);
        package.Write(Key(8), RepeatedText(900));
        before = StoredBytes(package, Key(5));
        package.Segment().DeleteRecord(Key(0));
        package.Segment().DeleteRecord(Key(4));
        package.Segment().Flush();
        t.True("the file is packed", package.File().Compact() != 0);
    }
    const Package package(path, Access::kRead);
    t.Equal("records with the directory", package.Segment().GetRecordCount(nullptr), 8);
    t.True("the compressed bytes are the same", !before.empty() && before == StoredBytes(package, Key(5)));
    t.True("a compressed record", package.File().IsRecordCompressed(Words(Key(7))));
    t.True("its text", package.Read(Key(7)) == RepeatedText(1700));
    t.True("the plain one stays plain", !package.File().IsRecordCompressed(Words(Key(8))));
    t.True("its text too", package.Read(Key(8)) == RepeatedText(900));
    t.Equal("the directory lists six", package.Segment().GetRecordSize(kCompressionDirectory), 6 * 16);
}

void ManyRecordsWithResources(Test &t)
{
    // From 64 records on a file that is read keeps its index in another form; resource numbers make its entries longer.
    const TemporaryFolder folder;
    constexpr uint32_t kCount = 300;
    const auto keyAt = [](uint32_t i) { return Key(i / 3, kType, kGroup, i % 3); };
    {
        const Package package(folder.Path("many.package"), Access::kWrite);
        for (uint32_t i = 0; i < kCount; ++i) package.Write(keyAt(i), NoiseBytes(i + 1, 10 + i % 7));
    }
    const DBPFHeader header = HeaderOf(folder, "many.package");
    t.Equal("the minor version in the file", header.indexMinorVersion, 2);
    t.Equal("entries of 24 bytes", header.indexSize, kCount * 24);
    const Package package(folder.Path("many.package"), Access::kRead);
    t.Equal("the package's", package.File().GetIndexMinorVersion(), 2);
    t.Equal("records", package.Segment().GetRecordCount(nullptr), kCount);
    uint32_t whole = 0;
    for (uint32_t i = 0; i < kCount; ++i) whole += package.Read(keyAt(i)) == NoiseBytes(i + 1, 10 + i % 7);
    t.Equal("whole records", whole, kCount);
    t.True("the same key with another resource is no record", !package.Segment().TestForRecord(Key(5, kType, kGroup, 3)));
    t.True("nor is one behind the last", !package.Segment().TestForRecord(keyAt(kCount)));
}

void KeyFilters(Test &t)
{
    const TemporaryFolder folder;
    const Package package(folder.Path("keys.package"), Access::kWrite);
    const auto keyAt = [](uint32_t i) { return Key(i, i % 3 ? kType : kOtherType, i % 4 ? kGroup : kOtherGroup); };
    for (uint32_t i = 0; i < 12; ++i) package.Write(keyAt(i), Bytes(4));
    const cRZAutoRefCount<cIGZPersistResourceKeyFilter> byType(new cGZPersistResourceKeyFilterByType(kOtherType));
    const cRZAutoRefCount<cIGZPersistResourceKeyFilter> byGroup(new cGZPersistResourceKeyFilterByGroup(kOtherGroup));
    const cRZAutoRefCount<cGZPersistResourceKeyFilterByTypes> byTypes(new cGZPersistResourceKeyFilterByTypes);
    t.Equal("of one type", package.Segment().GetRecordCount(byType.Get()), 4);
    t.Equal("of one group", package.Segment().GetRecordCount(byGroup.Get()), 3);
    t.Equal("of no type", package.Segment().GetRecordCount(byTypes.Get()), 0);
    byTypes->AddType(kOtherType);
    t.Equal("of a list with one type", package.Segment().GetRecordCount(byTypes.Get()), 4);
    byTypes->AddType(kType);
    t.Equal("of a list with both", package.Segment().GetRecordCount(byTypes.Get()), 12);
    cIGZPersistResourceKeyList keys;
    t.Equal("the keys of the group", package.Segment().GetResourceKeyList(&keys, byGroup.Get()), 3);
    uint32_t sum = 0, others = 0;
    for (const cGZPersistResourceKey &key : keys) sum += key.instance, others += key.group != kOtherGroup;
    t.Equal("their instances' sum", sum, 0 + 4 + 8);
    t.Equal("keys of other groups", others, 0);
    package.File().SetRefTracking(1);
    t.Equal("types in the package", package.File().CountTypes(), 2);
    t.Equal("groups in the package", package.File().CountGroups(), 2);
    for (const uint32_t i : {0u, 4u, 8u}) package.Segment().DeleteRecord(keyAt(i));
    t.Equal("groups when one is empty", package.File().CountGroups(), 1);
    t.Equal("types after that", package.File().CountTypes(), 2);
}

void Copying(Test &t)
{
    const TemporaryFolder folder;
    const Package from(folder.Path("from.package"), Access::kWrite);
    from.File().SetCompressAll(1);
    for (uint32_t i = 0; i < 6; ++i) from.Write(Key(i, i < 4 ? kType : kOtherType), RepeatedText(500 + i));
    const cRZAutoRefCount<cIGZPersistResourceKeyFilter> filter(new cGZPersistResourceKeyFilterByType(kType));
    {
        const Package to(folder.Path("to.package"), Access::kWrite);
        to.Write(Key(0), BytesOf("in the way"));
        t.Equal("records copied", from.File().CopyRecordsTo(&to.Segment(), filter.Get(), 0, 1), 4);
        t.Equal("records there", to.Segment().GetRecordCount(nullptr), 4);
        t.Equal("records still here", from.Segment().GetRecordCount(nullptr), 6);
        t.True("a copy replaces what was there", to.Read(Key(0)) == RepeatedText(500));
        t.True("a copy is compressed as the record was", to.File().IsRecordCompressed(Words(Key(3))));
        t.Equal("records moved", from.File().CopyRecordsTo(&to.Segment(), nullptr, 0, 0), 6);
        t.Equal("records here after that", from.Segment().GetRecordCount(nullptr), 0);
        t.True("a moved record", to.Read(Key(5, kOtherType)) == RepeatedText(505));
        t.Equal("records fetched back", from.File().CopyRecordsTo(&to.Segment(), filter.Get(), 1, 1), 4);
        t.True("a fetched record", from.Read(Key(2)) == RepeatedText(502));
    }
    cRZString path(folder.Path("file.package").c_str());
    t.Equal("records copied to a new file", from.File().CopyToFile(path.AsInterface(), nullptr, 0, 1), 4);
    const Package file(folder.Path("file.package"), Access::kRead);
    t.True("a record of the new file", file.Read(Key(1)) == RepeatedText(501));
}

void ExportAndImport(Test &t)
{
    const TemporaryFolder folder;
    const Package package(folder.Path("files.package"), Access::kWrite);
    const Bytes text = RepeatedText(3000);
    package.File().SetCompressAll(1);
    package.Write(Key(1), text);
    cRZString out(folder.Path("one.txt").c_str());
    t.True("a record goes to a file", package.File().ExportRecord(Words(Key(1)), out.AsInterface()) != 0);
    t.True("the file has its text", folder.Read("one.txt") == text);
    t.True("a file becomes a record", package.File().ImportFile(Words(Key(2)), out.AsInterface()) != 0);
    t.True("a compressed one", package.File().IsRecordCompressed(Words(Key(2))));
    t.True("with the file's text", package.Read(Key(2)) == text);
    package.File().SetCompressAll(0);
    const Bytes noise = NoiseBytes(5, 0x4000 * 2 + 123);
    folder.Write("two.bin", noise);
    cRZString in(folder.Path("two.bin").c_str());
    t.True("a file of more than two chunks", package.File().ImportFile(Words(Key(3)), in.AsInterface()) != 0);
    t.True("is whole", package.Read(Key(3)) == noise);
    cRZString missing(folder.Path("missing.bin").c_str());
    t.Equal("no file, no record", package.File().ImportFile(Words(Key(4)), missing.AsInterface()), 0);
    t.True("none was made", !package.Segment().TestForRecord(Key(4)));
}

void DamagedFiles(Test &t)
{
    const TemporaryFolder folder;
    {
        const Package package(folder.Path("good.package"), Access::kWrite);
        for (uint32_t i = 0; i < 4; ++i) package.Write(Key(i), NoiseBytes(i + 1, 100));
    }
    const Bytes good = folder.Read("good.package");
    if (!t.Equal("the good file's size", good.size(), kHeaderSize + 400 + 4 * kEntrySize)) return;
    const auto opens = [&](const Bytes &bytes) {
        folder.Write("bad.package", bytes);
        return Package(folder.Path("bad.package"), Access::kRead).IsOpen();
    };
    const auto withWord = [&](size_t offset, uint32_t value) {
        Bytes bytes = good;
        std::memcpy(bytes.data() + offset, &value, 4);
        return bytes;
    };
    const auto size = static_cast<uint32_t>(good.size());
    t.True("the good file opens", opens(good));
    t.True("another mark", !opens(withWord(offsetof(DBPFHeader, magic), 0x46504245u)));
    t.True("a version to come", !opens(withWord(offsetof(DBPFHeader, majorVersion), 2)));
    t.True("an index behind the end", !opens(withWord(offsetof(DBPFHeader, indexOffset), size)));
    t.True("an index that is too long", !opens(withWord(offsetof(DBPFHeader, indexSize), size)));
    t.True("half a header", !opens(Bytes(good.begin(), good.begin() + kHeaderSize / 2)));
    t.True("the index cut off", !opens(Bytes(good.begin(), good.end() - 30)));
    t.True("not a package", !opens(RepeatedText(1000)));
}

} // namespace

Area PackageTests()
{
    return {"packages",
            {{"a package's life: write, write over, delete, open again", Lifecycle},
             {"the file: header, records, index", FileFormat},
             {"holes: deleted neighbours join, new records go in", HolesAndReuse},
             {"space that waits for the next flush", SpaceThatWaits},
             {"holes: the smallest that is big enough", BestFit},
             {"free ranges given and taken", FreeRanges},
             {"packing a file with holes", Compacting},
             {"packing by itself when enough is free", CompactingByItself},
             {"a package with every record deleted", Emptied},
             {"compressed records", Compression},
             {"compression by type and by group", CompressionByTypeAndGroup},
             {"packing a file with compressed records", PackingCompressed},
             {"300 records with resource numbers", ManyRecordsWithResources},
             {"key filters and counts", KeyFilters},
             {"copying and moving records between packages", Copying},
             {"records to files and back", ExportAndImport},
             {"damaged files", DamagedFiles}}};
}

} // namespace golden
