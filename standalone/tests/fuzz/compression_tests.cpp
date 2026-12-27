// RefPack and cRZFastCompression3. The decoder checks only its output against the room it was given; input that runs out
// or reaches back before the output faults, and the compressor class catches the fault and answers false. Inputs and
// outputs here are placed against unreadable pages, so those faults happen at the first byte too far.
#include "fuzz.h"

#include "rz/RefPack.h"
#include "rz/cRZFastCompression3.h"

namespace golden {
namespace {

using namespace fuzz;

Bytes SampleText(size_t count)
{
    static constexpr std::string_view kLine = "an ordinary line that repeats; ";
    Bytes bytes(count);
    Random random(5);
    for (size_t i = 0; i < count; ++i)
        bytes[i] = random.Below(9) == 0 ? static_cast<uint8_t>(random.Next()) : static_cast<uint8_t>(kLine[i % kLine.size()]);
    return bytes;
}

// The class's form: a 4-byte total length, then the RefPack stream.
Bytes Compressed(const Bytes &data)
{
    cRZFastCompression3 compressor;
    Bytes source = data;
    source.resize(data.size() + 8);
    Bytes packed(compressor.GetMaxLengthRequiredForCompressedData(static_cast<uint32_t>(data.size())));
    uint32_t size = 0;
    compressor.CompressData(source.data(), static_cast<uint32_t>(data.size()), packed.data(), &size);
    packed.resize(size);
    return packed;
}

struct Decoded {
    bool ok;
    uint32_t size;
    Bytes data;
};

Decoded Decompress(const Bytes &packed, uint32_t capacity, bool outputAtStart = false)
{
    cRZFastCompression3 compressor;
    const Guarded in(packed);
    const Guarded out(capacity, outputAtStart);
    uint32_t size = 0xdeadbeef;
    const bool ok = compressor.DecompressData(in.Data(), in.Size(), out.Data(), capacity, &size);
    return {ok, ok ? size : 0, ok ? Bytes(out.Data(), out.Data() + capacity) : Bytes()};
}

Bytes Stream(std::initializer_list<int> bytes)
{
    Bytes out = {0, 0, 0, 0}; // the length prefix, which decompression does not read
    for (const int byte : bytes) out.push_back(static_cast<uint8_t>(byte));
    out[0] = static_cast<uint8_t>(out.size());
    return out;
}

void Whole(Test &t)
{
    const Bytes data = SampleText(700);
    const Decoded decoded = Decompress(Compressed(data), 700);
    t.True("a whole stream decodes", decoded.ok);
    t.Equal("its size", decoded.size, 700);
    t.True("its bytes", decoded.data == data);
}

void EveryTruncation(Test &t)
{
    const Bytes packed = Compressed(SampleText(700));
    size_t accepted = 0;
    for (size_t length = 0; length < packed.size(); ++length)
        accepted += Decompress(Bytes(packed.begin(), packed.begin() + length), 700).ok;
    t.True("there are cuts to try", packed.size() > 100);
    t.Equal("streams cut short that decode", accepted, 0);
}

void EveryCapacity(Test &t)
{
    const Bytes packed = Compressed(SampleText(300));
    size_t accepted = 0;
    for (uint32_t capacity = 0; capacity < 300; ++capacity) accepted += Decompress(packed, capacity).ok;
    t.Equal("outputs too small that are taken", accepted, 0);
    t.True("the exact room is", Decompress(packed, 300).ok);
}

void BadReferences(Test &t)
{
    // A match of 3 bytes from 1024 back, before anything was written.
    t.True("a reference before the output", !Decompress(Stream({0x10, 0xfb, 0, 0, 3, 0x60, 0xff, 0xfc}), 3, true).ok);
    // The longest reach the 4-byte form has: 131072 back.
    t.True("the longest reach", !Decompress(Stream({0x10, 0xfb, 0, 0, 5, 0xd0, 0xff, 0xff, 0x00, 0xfc}), 5, true).ok);
    t.True("a match longer than the room",
           !Decompress(Stream({0x10, 0xfb, 0, 0, 4, 0xe0, 'a', 'b', 'c', 'd', 0xcc, 0, 0, 0xff, 0xfc}), 4).ok);
    t.True("no end code", !Decompress(Stream({0x10, 0xfb, 0, 0, 4, 0xe0, 'a', 'b', 'c', 'd'}), 4).ok);
    t.True("a literal run cut off", !Decompress(Stream({0x10, 0xfb, 0, 0, 112, 0xfb, 'a'}), 112).ok);
    const Decoded good = Decompress(Stream({0x10, 0xfb, 0, 0, 4, 0xe0, 'a', 'b', 'c', 'd', 0xfc}), 4);
    t.True("the same forms, well made", good.ok && good.data == BytesOf("abcd"));
}

void Claims(Test &t)
{
    // The header's size is what the answer says, not what was decoded into it.
    const Decoded more = Decompress(Stream({0x10, 0xfb, 0xff, 0xff, 0xff, 0xfd, 'x'}), 16);
    t.True("a huge claimed size still decodes", more.ok);
    t.Equal("the claim is passed on", more.size, 0x00ffffffu);
    const Decoded nothing = Decompress(Stream({0x10, 0xfb, 0, 0, 0, 0xfc}), 16);
    t.True("an empty stream", nothing.ok);
    t.Equal("is empty", nothing.size, 0);
}

void Headers(Test &t)
{
    cRZFastCompression3 compressor;
    const Bytes packed = Compressed(SampleText(200));
    t.True("a good header", compressor.HasValidHeader(packed.data(), static_cast<uint32_t>(packed.size())));
    for (uint32_t size = 0; size < 7; ++size) t.True("too short to be one", !compressor.HasValidHeader(packed.data(), size));
    Bytes wrong = packed;
    wrong[5] = 0xfa;
    t.True("a wrong signature", !compressor.HasValidHeader(wrong.data(), static_cast<uint32_t>(wrong.size())));
    Bytes huge = packed;
    huge[3] = 0x7f;
    t.True("a compressed size above 16 MB", !compressor.HasValidHeader(huge.data(), static_cast<uint32_t>(huge.size())));
    for (size_t length = 0; length < 9; ++length) {
        const Guarded cut(Bytes(packed.begin(), packed.begin() + length));
        t.Equal("the stored size of a cut buffer", compressor.GetLengthOfCompressedData(cut.Data()) != 0, length >= 4);
        t.Equal("its unpacked size", compressor.GetLengthOfDecompressedData(cut.Data()), length >= 9 ? 200u : 0u);
    }
}

void DamagedStreams(Test &t)
{
    const Bytes data = SampleText(600);
    const Bytes packed = Compressed(data);
    Random random(0x1234);
    size_t taken = 0, refused = 0, same = 0;
    for (int i = 0; i < 600; ++i) {
        const Decoded decoded = Decompress(random.Damage(packed), 600);
        ++(decoded.ok ? taken : refused);
        same += decoded.ok && decoded.data == data;
    }
    t.Equal("every damaged stream got an answer", taken + refused, 600);
    t.True("some are refused", refused != 0);
    t.True("most that decode differ from the original", same * 2 < taken);
    t.True("the original still decodes", Decompress(packed, 600).data == data);
}

void NoiseStreams(Test &t)
{
    Random random(99);
    size_t taken = 0, refused = 0;
    for (int i = 0; i < 600; ++i) {
        Bytes noise = random.Noise(4 + random.Below(64));
        if (noise.size() > 8 && (i & 1)) noise[4] = 0x10, noise[5] = 0xfb;
        ++(Decompress(noise, random.Below(512)).ok ? taken : refused);
    }
    t.Equal("every buffer of noise got an answer", taken + refused, 600);
    t.True("noise is mostly refused", refused > 500);
}

// CompressData reads a few bytes past its source, as the original does; a source that ends at an unreadable page faults
// inside and is answered with false and a size of 0.
void CompressionFault(Test &t)
{
    cRZFastCompression3 compressor;
    const Guarded source(SampleText(4096));
    Bytes packed(compressor.GetMaxLengthRequiredForCompressedData(8192));
    uint32_t size = 77;
    t.True("a source shorter than said", !compressor.CompressData(source.Data(), 8192, packed.data(), &size));
    t.Equal("no size", size, 0);
    const Guarded target(16);
    size = 77;
    const Bytes data = SampleText(4096);
    Bytes padded = data;
    padded.resize(data.size() + 8);
    t.True("a target too small", !compressor.CompressData(padded.data(), 4096, target.Data(), &size));
    t.Equal("no size either", size, 0);
    t.True("the compressor still works", Decompress(Compressed(data), 4096).data == data);
}

} // namespace

Area CompressionFuzz()
{
    return {"RefPack",
            {{"a whole stream", Whole},
             {"a stream cut at every byte", EveryTruncation},
             {"an output of every size too small", EveryCapacity},
             {"references and runs that do not fit", BadReferences},
             {"sizes a header only claims", Claims},
             {"short and wrong headers", Headers},
             {"damaged streams", DamagedStreams},
             {"noise as a stream", NoiseStreams},
             {"faults while compressing", CompressionFault}}};
}

} // namespace golden
