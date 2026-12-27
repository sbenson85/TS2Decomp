// Compression (RefPack and the compressor class over it) and package files (cGZDBSegmentPackedFile).
#include "harness.h"
#include "package.h"

#include "rz/RefPack.h"
#include "rz/cRZFastCompression3.h"

#include <algorithm>
#include <cstring>

namespace golden {
namespace {

using Bytes = std::vector<uint8_t>;

// ---- RefPack ----

Bytes Repeated(const char *text, size_t size)
{
    const size_t length = std::strlen(text);
    Bytes bytes(size);
    for (size_t i = 0; i < size; ++i) bytes[i] = static_cast<uint8_t>(text[i % length]);
    return bytes;
}

// Noise with copies of earlier stretches in it, near and far: every kind of back reference the format has.
Bytes NoiseWithCopies(size_t size)
{
    Bytes bytes = NoiseBytes(0x5eed, size);
    const Bytes choices = NoiseBytes(0xc0b1e5, size);
    size_t choice = 0;
    for (size_t at = 64; at + 1200 < size;) {
        const size_t reach = size_t{choices[choice]} << (choices[choice + 1] % 10);
        const size_t length = 3 + (size_t{choices[choice + 2]} << (choices[choice + 3] % 3));
        choice += 4;
        const size_t from = at - std::min(at, reach + 1);
        for (size_t i = 0; i < length; ++i) bytes[at + i] = bytes[from + i];
        at += length + choices[choice - 1] % 40;
    }
    return bytes;
}

// The encoder looks at up to two bytes after its input, so the input gets a tail.
Bytes Compress(const Bytes &data, bool quick)
{
    Bytes source = data;
    source.resize(data.size() + 4);
    Bytes packed(data.size() * 2 + 1024);
    const int32_t flags = quick ? 1 : 0;
    packed.resize(RefPack::Compress(source.data(), static_cast<int32_t>(data.size()), packed.data(), &flags));
    return packed;
}

Bytes Decompress(const Bytes &packed, uint32_t *consumed)
{
    Bytes data(RefPack::GetDecompressedSize(packed.data()));
    data.resize(RefPack::Decompress(packed.data(), consumed, data.data(), static_cast<int32_t>(data.size())));
    return data;
}

void RefPackRoundTrips(Test &t)
{
    struct Case {
        const char *name;
        Bytes data;
        size_t packedSize, quickSize; // golden: the encoder must go on finding the same matches
        const char *packedCrc, *quickCrc;
    };
    const Case cases[] = {
        {"1 byte", Bytes{0x42}, 7, 7, "0xbde57f11", "0xbde57f11"},
        {"3 equal bytes", Bytes(3, 0x11), 9, 9, "0x55e0e847", "0x55e0e847"},
        {"5 bytes", Bytes{1, 2, 3, 4, 5}, 12, 12, "0xe3378f40", "0xe3378f40"},
        {"4096 zero bytes", Bytes(4096, 0), 23, 23, "0xc8c46c2b", "0x6aa60c3c"},
        {"a repeated text", Repeated("Sul sul! Dag dag! ", 5000), 45, 45, "0x10a3edc1", "0xb0b433f9"},
        {"3000 bytes of noise", NoiseBytes(0x1234567, 3000), 3032, 3032, "0xd491cfe8", "0xd491cfe8"},
        {"200000 bytes with copies", NoiseWithCopies(200000), 15425, 17883, "0x85e7cbec", "0xe9e881d4"},
    };
    for (const Case &c : cases) {
        for (const bool quick : {false, true}) {
            const std::string name = std::string(c.name) + (quick ? ", quick: " : ": ");
            const Bytes packed = Compress(c.data, quick);
            t.Equal(name + "packed size", packed.size(), quick ? c.quickSize : c.packedSize);
            t.Equal(name + "packed bytes' CRC", Hex(Crc32(packed)), quick ? c.quickCrc : c.packedCrc);
            t.Equal(name + "size in the header", RefPack::GetDecompressedSize(packed.data()), c.data.size());
            uint32_t consumed = 0;
            const Bytes data = Decompress(packed, &consumed);
            t.Equal(name + "bytes read", consumed, packed.size());
            t.True(name + "the same data", data == c.data);
        }
    }
}

// A stream written by hand from the format's description, with every kind of opcode.
void RefPackDecoding(Test &t)
{
    const Bytes stream = {
        0x10, 0xfb, 0x00, 0x00, 0x1d,                       // signature, 29 bytes
        0xe0, 'a', 'b', 'c', 'd',                           // 4 literals
        0x01, 0x03, 'x',                                    // 1 literal, then 3 bytes from 4 back
        0x80, 0x40, 0x04, 'y',                              // 1 literal, then 4 bytes from 5 back
        0xc0, 0x00, 0x0c, 0x03,                             // 8 bytes from 13 back
        0xc0, 0x00, 0x00, 0x00,                             // 5 bytes from 1 back
        0xff, 'e', 'n', 'd',                                // the last 3 literals
    };
    uint32_t consumed = 0;
    const Bytes data = Decompress(stream, &consumed);
    t.Equal("the data", std::string(data.begin(), data.end()), "abcd" "xbcd" "yxbcd" "abcdxbcd" "ddddd" "end");
    t.Equal("bytes read", consumed, stream.size());
    t.Equal("RecognizeHeader", RefPack::RecognizeHeader(stream.data()), 100);
    const Bytes other = {'D', 'B', 'P', 'F'};
    t.Equal("RecognizeHeader of other data", RefPack::RecognizeHeader(other.data()), 0);
}

void CompressorClass(Test &t)
{
    cRZFastCompression3 compressor;
    const Bytes data = Repeated("motherlode ", 1100);
    Bytes source = data;
    source.resize(data.size() + 4);
    Bytes packed(compressor.GetMaxLengthRequiredForCompressedData(static_cast<uint32_t>(data.size())));
    t.Equal("GetMaxLengthRequiredForCompressedData", packed.size(), 2674);
    uint32_t packedSize = static_cast<uint32_t>(packed.size());
    t.True("CompressData", compressor.CompressData(source.data(), static_cast<uint32_t>(data.size()), packed.data(),
                                                   &packedSize));
    packed.resize(packedSize);
    t.True("HasValidHeader", compressor.HasValidHeader(packed.data(), packedSize));
    t.Equal("GetLengthOfCompressedData", compressor.GetLengthOfCompressedData(packed.data()), packedSize);
    t.Equal("GetLengthOfDecompressedData", compressor.GetLengthOfDecompressedData(packed.data()), data.size());
    t.Equal("the compressed data's CRC", Hex(Crc32(packed)), "0x7c4d0934");

    Bytes back(data.size());
    uint32_t backSize = 0;
    t.True("DecompressData", compressor.DecompressData(packed.data(), packedSize, back.data(),
                                                       static_cast<uint32_t>(back.size()), &backSize));
    t.Equal("DecompressData, the size", backSize, data.size());
    t.True("DecompressData, the data", back == data);
}

// ---- packages ----

constexpr uint32_t kTextType = 0x54455354, kBlobType = 0x424c4f42;
constexpr uint32_t kDirectoryType = 0xe86b1eef; // the record that lists the compressed ones

cGZPersistResourceKey BlobKey(uint32_t instance)
{
    return {kBlobType, 0x7f000001, instance, 0};
}

// Records of many sizes, from empty to larger than the segment reads at once.
Bytes BlobData(uint32_t instance)
{
    static constexpr size_t kSizes[] = {1, 13, 49, 50, 600, 3072, 3073, 20000};
    return NoiseBytes(instance * 7919 + 1, kSizes[instance % 8]);
}

uint32_t Word(const Bytes &bytes, size_t offset)
{
    uint32_t word = 0;
    if (offset + 4 <= bytes.size()) std::memcpy(&word, &bytes[offset], 4);
    return word;
}

void PackageRecords(Test &t)
{
    constexpr uint32_t kCount = 100;
    const TemporaryFile file(".package");
    {
        const Package package(file.Path(), Package::Access::kWrite);
        if (!t.True("open a new package", package.IsOpen())) return;
        for (uint32_t i = 0; i < kCount; ++i) t.True("WriteRecord", package.Write(BlobKey(i), BlobData(i)));
        t.True("a record is there before the file is written", package.Segment().TestForRecord(BlobKey(7)));
        t.True("Flush", package.Segment().Flush() != 0);
    }

    const Bytes bytes = file.Read();
    t.Equal("the signature", std::string(bytes.begin(), bytes.begin() + 4), "DBPF");
    t.Equal("the format's version", Word(bytes, 4), 1);
    t.Equal("the format's minor version", Word(bytes, 8), 2);
    t.Equal("the index's version", Word(bytes, 0x20), 7);
    t.Equal("the index's count", Word(bytes, 0x24), kCount);

    const Package package(file.Path(), Package::Access::kRead);
    if (!t.True("open the package again", package.IsOpen())) return;
    cIGZPersistDBSegment &segment = package.Segment();
    t.Equal("IsWritable", segment.IsWritable(), false);
    t.Equal("GetRecordCount", segment.GetRecordCount(nullptr), kCount);
    for (uint32_t i = 0; i < kCount; ++i) {
        const std::string name = "record " + std::to_string(i);
        t.True(name + ": TestForRecord", segment.TestForRecord(BlobKey(i)));
        t.Equal(name + ": GetRecordSize", segment.GetRecordSize(BlobKey(i)), BlobData(i).size());
        t.True(name + ": the data", package.Read(BlobKey(i)) == BlobData(i));
    }

    // Every word of the key counts.
    const cGZPersistResourceKey missing[] = {{kTextType, 0x7f000001, 7, 0}, {kBlobType, 0x7f000002, 7, 0},
                                             {kBlobType, 0x7f000001, kCount, 0}, {kBlobType, 0x7f000001, 7, 1}};
    for (const cGZPersistResourceKey &key : missing) {
        t.Equal("TestForRecord of a missing key", segment.TestForRecord(key), false);
        t.Equal("GetRecordSize of a missing key", segment.GetRecordSize(key), Package::kNoRecord);
    }
    t.Equal("WriteRecord in a package opened for reading", package.Write(BlobKey(500), {1, 2, 3}), false);

    cIGZPersistResourceKeyList keys;
    segment.GetResourceKeyList(&keys, nullptr);
    std::vector<uint32_t> instances;
    for (const cGZPersistResourceKey &key : keys) instances.push_back(key.instance);
    std::sort(instances.begin(), instances.end());
    bool all = instances.size() == kCount;
    for (uint32_t i = 0; all && i < kCount; ++i) all = instances[i] == i;
    t.True("GetResourceKeyList names each record once", all);
}

void PackageEditing(Test &t)
{
    const TemporaryFile file(".package");
    {
        const Package package(file.Path(), Package::Access::kWrite);
        for (uint32_t i = 0; i < 8; ++i) package.Write(BlobKey(i), BlobData(i));
    }
    const size_t sizeBefore = file.Read().size();
    {
        const Package package(file.Path(), Package::Access::kWrite);
        t.True("DeleteRecord", package.Segment().DeleteRecord(BlobKey(7))); // 20000 bytes
        t.Equal("DeleteRecord again", package.Segment().DeleteRecord(BlobKey(7)), false);
        t.True("WriteRecord over a record", package.Write(BlobKey(2), NoiseBytes(42, 100)));
    }
    {
        // The space the deleted record had is used again.
        const Package package(file.Path(), Package::Access::kWrite);
        t.Equal("the records left", package.Segment().GetRecordCount(nullptr), 7);
        t.True("WriteRecord", package.Write(BlobKey(15), BlobData(15)));
    }
    const Package package(file.Path(), Package::Access::kRead);
    t.True("the file did not grow by the new record", file.Read().size() < sizeBefore + 1000);
    t.True("the record written over", package.Read(BlobKey(2)) == NoiseBytes(42, 100));
    t.True("the new record", package.Read(BlobKey(15)) == BlobData(15));
    t.True("an old record", package.Read(BlobKey(5)) == BlobData(5));
    t.Equal("the deleted record", package.Segment().TestForRecord(BlobKey(7)), false);
}

void PackageCompression(Test &t)
{
    const cGZPersistResourceKey text{kTextType, 1, 1, 0}, noise{kTextType, 1, 2, 0}, small{kTextType, 1, 3, 0},
        plain{kBlobType, 1, 1, 0};
    const Bytes textData = Repeated("No woohoo in the pool. ", 9000), noiseData = NoiseBytes(99, 9000),
                smallData = Repeated("a", 0x31);

    // The same writes make the same file: it holds no dates.
    const TemporaryFile files[] = {TemporaryFile(".package"), TemporaryFile(".package")};
    for (const TemporaryFile &file : files) {
        const Package package(file.Path(), Package::Access::kWrite);
        // Compress records of the text type only; without this every type is.
        package.File().SetCompressAll(0);
        package.File().EditCompressedTypes(kTextType, true);
        package.Write(text, textData);
        package.Write(noise, noiseData);
        package.Write(small, smallData);
        package.Write(plain, textData);
    }
    t.True("two packages with the same records are equal", files[0].Read() == files[1].Read());
    t.Equal("the package's CRC", Hex(Crc32(files[0].Read())), "0x8ad2b583");

    const Package package(files[0].Path(), Package::Access::kRead);
    cGZDBSegmentPackedFile &file = package.File();
    t.Equal("IsRecordCompressed of a text", file.IsRecordCompressed(&text.type), true);
    t.Equal("IsRecordCompressed of noise", file.IsRecordCompressed(&noise.type), false);
    t.Equal("IsRecordCompressed below 50 bytes", file.IsRecordCompressed(&small.type), false);
    t.Equal("IsRecordCompressed of another type", file.IsRecordCompressed(&plain.type), false);
    t.Equal("the text's size in the file", file.GetRecordStoredSize(&text.type), 70);
    t.Equal("the text's size", package.Segment().GetRecordSize(text), 9000);
    t.True("the text", package.Read(text) == textData);
    t.True("the noise", package.Read(noise) == noiseData);
    t.True("the small record", package.Read(small) == smallData);
    t.True("the record of another type", package.Read(plain) == textData);
    t.True("there is a directory of the compressed records",
           package.Segment().TestForRecord({kDirectoryType, kDirectoryType, 0x286b1f03, 0}));
}

} // namespace

Area StorageTests()
{
    return {"Compression and packages",
            {{"RefPack: round trips", &RefPackRoundTrips},
             {"RefPack: decoding a stream written by hand", &RefPackDecoding},
             {"cRZFastCompression3", &CompressorClass},
             {"Package: writing, reading and looking up records", &PackageRecords},
             {"Package: deleting and replacing records", &PackageEditing},
             {"Package: compressed records", &PackageCompression}}};
}

} // namespace golden
