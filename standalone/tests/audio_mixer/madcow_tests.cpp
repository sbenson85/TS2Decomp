// The MadCow codecs on synthetic sound blocks and picture bits, and the movie player on a file in memory.
#include "harness.h"

#include "game/owned.h"
#include "gz/cGZMadCowPlayer.h"
#include "ifaces/cIGZGraphicSystem.h"

#include <algorithm>
#include <iterator>
#include <memory>

// The cached graphics system (golden_audio_mixer.cpp defines it): a stand-in while a movie starts up.
TS2_OWNED_STATIC(ifaces::cIGZGraphicSystem *, 10f51a4);

namespace golden {
namespace {

using madcow::CodeTables;
using madcow::PictureDecoder;
using madcow::SampleRing;
using Bytes = std::vector<uint8_t>;

// ---- ADPCM ----

Bytes Block(uint8_t header, uint8_t codes)
{
    Bytes block(15, codes);
    block[0] = header;
    return block;
}

std::vector<int16_t> Drain(SampleRing &ring)
{
    std::vector<int16_t> out(ring.Held());
    ring.Take(out.data(), uint32_t(out.size() * 2));
    return out;
}

void AdpcmMono(Test &t)
{
    SampleRing ring;
    ring.Reset();
    const Bytes plain = Block(0x00, 0x1f);
    t.True("room", ring.DecodeMono(plain.data(), 1));
    t.Eq("held", ring.Held(), 28);
    const std::vector<int16_t> out = Drain(ring);
    t.Eq("high nibble", out[0], 4096);
    t.Eq("low nibble, negative", out[1], -4096);
    t.Eq("emptied", ring.Held(), 0);
    const Bytes predicted = Block(0x10, 0x00); // 240/256 of the last
    ring.DecodeMono(predicted.data(), 1);
    const std::vector<int16_t> next = Drain(ring);
    t.Eq("from the history", next[0], -4096 * 240 >> 8);
    t.Eq("then from itself", next[1], (-4096 * 240 >> 8) * 240 >> 8);
}

void AdpcmClamp(Test &t)
{
    SampleRing ring;
    ring.Reset();
    const Bytes loud = Block(0x20, 0x77); // 460/256 and -208/256
    ring.DecodeMono(loud.data(), 1);
    t.Eq("held at the top", Drain(ring)[27], 32767);
    ring.Reset();
    const Bytes low = Block(0x20, 0x88);
    ring.DecodeMono(low.data(), 1);
    t.Eq("held at the bottom", Drain(ring)[27], -32768);
}

void AdpcmStereo(Test &t)
{
    SampleRing ring;
    ring.Reset();
    const Bytes left = Block(0x04, 0x12), right = Block(0x04, 0x34);
    ring.DecodeStereo(left.data(), right.data(), 1);
    const std::vector<int16_t> out = Drain(ring);
    t.Eq("frames interleaved", out.size(), 56);
    const int expected[4] = {256, 768, 512, 1024};
    for (int i = 0; i < 4; ++i) t.Eq("sample", out[i], expected[i]);
    Bytes noise = Noise(81, 60);
    for (int i = 0; i < 60; i += 15) noise[i] = uint8_t((i / 15) << 4 | 6);
    ring.DecodeStereo(noise.data(), noise.data() + 30, 2);
    t.Eq("digest", Digest(Drain(ring)), 0xc958a8ab9127cbf1ull);
}

void RingWraps(Test &t)
{
    SampleRing ring;
    ring.Reset();
    const uint32_t blocks = SampleRing::kSamples / 28; // exactly the ring
    Bytes data;
    for (uint32_t i = 0; i < blocks; ++i) {
        const Bytes block = Block(0x00, uint8_t((i % 7) << 4 | (i % 5)));
        data.insert(data.end(), block.begin(), block.end());
    }
    t.True("nearly full", ring.DecodeMono(data.data(), blocks - 1));
    t.Eq("held", ring.Held(), SampleRing::kSamples - 28);
    std::vector<int16_t> out(SampleRing::kSamples);
    t.Eq("partial take", ring.Take(out.data(), 1000), 1000);
    t.Eq("left", ring.Held(), SampleRing::kSamples - 28 - 500);
    t.True("wraps round", ring.DecodeMono(data.data(), 10));
    t.Eq("held across the end", ring.Held(), SampleRing::kSamples - 528 + 280);
    const uint32_t held = ring.Held();
    t.Eq("taken across the end", ring.Take(out.data(), 0xffffffff), held * 2);
    t.Eq("the last block", out[held - 2], (9 % 7) << 12);
    t.Eq("empty", ring.Take(out.data(), 10), 0);
    ring.Reset();
    t.True("a full ring refuses", !ring.DecodeMono(data.data(), blocks));
    t.Eq("and reads as empty", ring.Held(), 0);
}

void RingFullStereo(Test &t)
{
    SampleRing ring;
    ring.Reset();
    const Bytes data(15 * 3200, 0);
    t.True("refused", !ring.DecodeStereo(data.data(), data.data(), 3200));
    t.Eq("history decoded to the end", ring.mHistory[1].odd, 0);
}

// ---- picture bits ----

// Bits from the top of 16-bit words, as madcow::BitReader reads them.
struct HighBitWriter {
    std::vector<uint16_t> words;
    int used = 0;
    void Put(uint32_t value, int length)
    {
        for (int i = length - 1; i >= 0; --i, ++used) {
            if (used % 16 == 0) words.push_back(0);
            words.back() |= uint16_t((value >> i & 1) << (15 - used % 16));
        }
    }
    const uint16_t *Data()
    {
        words.resize(words.size() + 8);
        return words.data();
    }
};

void MadBits(Test &t)
{
    HighBitWriter writer;
    writer.Put(0xabc, 12);
    writer.Put(0x1234, 16);
    writer.Put(0x5, 3);
    madcow::BitReader reader;
    reader.Start(writer.Data());
    t.Eq("peek", reader.Peek(12), 0xabc);
    reader.Skip(12);
    t.Eq("across words", reader.Peek(16), 0x1234);
    reader.Skip(16);
    t.Eq("tail", reader.Peek(3), 5);
}

void MadCodeTables(Test &t)
{
    const CodeTables tables = CodeTables::Build();
    t.Eq("zero level", tables.mClamp[0], 64);
    t.Eq("clamped high", tables.mClamp[100], 127);
    t.Eq("clamped low", tables.mClamp[0x80], 0);
    t.Eq("the brightest byte is left black", tables.mClamp[127], 0);
    t.Eq("end of block", CodeTables::Length(tables.mFirst[0x100]), CodeTables::kEndOfBlock);
    const uint32_t one = tables.mFirst[0x180]; // "11" and the sign
    t.Eq("level", CodeTables::Level(one), 1);
    t.Eq("run", CodeTables::Run(one), 0);
    t.Eq("length with sign", CodeTables::Length(one), 3);
    t.Eq("digest", Digest(&tables, sizeof tables), 0xb5c0911eaa16d521ull);
}

void MadVectors(Test &t)
{
    HighBitWriter writer;
    writer.Put(0, 1);    // 0
    writer.Put(0x20, 6); // 1
    writer.Put(0x2f, 6); // 16
    writer.Put(0x30, 6); // -16
    writer.Put(0x3f, 6); // -1
    PictureDecoder decoder;
    decoder.StartPicture(writer.Data(), true, 1);
    const int expected[5] = {0, 1, 16, -16, -1};
    for (const int value : expected) t.Eq("vector", decoder.ReadVector(), value);
}

void MadQuantiser(Test &t)
{
    HighBitWriter writer;
    PictureDecoder decoder;
    decoder.StartPicture(writer.Data(), false, 8);
    t.Eq("first coefficient is in halves", decoder.mQuantiser[0], 32768);
    t.True("intra", !decoder.mInter);
    t.Eq("digest", Digest(decoder.mQuantiser, sizeof decoder.mQuantiser), 0x690fe6d95e3a811dull);
}

// A block's bits: the first coefficient and the end.
void DcBlock(HighBitWriter &writer, int dc)
{
    writer.Put(uint8_t(dc), 8);
    writer.Put(0b10, 2);
}

void MadCoefficients(Test &t)
{
    HighBitWriter writer;
    writer.Put(0x10, 8);
    writer.Put(0b110, 3);    // run 0, level 1
    writer.Put(0b0111, 4);   // run 1, level -1
    writer.Put(0b000001, 6); // escape
    writer.Put(100, 10);     // level
    writer.Put(3, 6);        // run
    writer.Put(0b10, 2);
    DcBlock(writer, -3);
    PictureDecoder decoder;
    decoder.StartPicture(writer.Data(), false, 2);
    t.Eq("count with the zeros", decoder.ReadCoefficients(), 1 + 1 + 2 + 4);
    t.Eq("first", decoder.mCoefficients[0], 16 * decoder.mQuantiser[0]);
    t.Eq("second in the zigzag", decoder.mCoefficients[8], decoder.mQuantiser[8]);
    t.Eq("after a zero", decoder.mCoefficients[2], -decoder.mQuantiser[2]);
    t.Eq("escaped level and run", decoder.mCoefficients[17], 100 * decoder.mQuantiser[17]);
    t.Eq("only its first", decoder.ReadCoefficients(), 1);
    t.Eq("signed", decoder.mCoefficients[0], -3 * decoder.mQuantiser[0]);
}

void MadLongCodes(Test &t)
{
    HighBitWriter writer;
    writer.Put(0, 8);
    writer.Put(0x0a << 1, 11);     // run 0, level 7: begins with six zeros
    writer.Put(0x13 << 1 | 1, 17); // run 1, level -15: begins with nine zeros
    writer.Put(0b10, 2);
    PictureDecoder decoder;
    decoder.StartPicture(writer.Data(), false, 4);
    t.Eq("count", decoder.ReadCoefficients(), 1 + 1 + 2);
    t.Eq("middle code", decoder.mCoefficients[8], 7 * decoder.mQuantiser[8]);
    t.Eq("long code", decoder.mCoefficients[2], -15 * decoder.mQuantiser[2]);
}

void MadTransform(Test &t)
{
    PictureDecoder decoder;
    decoder.mCoefficients[0] = 40 << 16;
    int32_t block[64], filled[64];
    decoder.InverseTransform(block, 8);
    decoder.FillBlock(filled, 8);
    t.Eq("a flat block either way", Digest(block, sizeof block), Digest(filled, sizeof filled));
    decoder.mCoefficients[1] = 30 << 16;
    decoder.mCoefficients[8] = -20 << 16;
    decoder.mCoefficients[63] = 7 << 16;
    decoder.InverseTransform(block, 8);
    t.Eq("digest", Digest(block, sizeof block), 0xf892ffbb1dc7bcc3ull);
    const int32_t in[8] = {1 << 16, 2 << 16, 3 << 16, 4 << 16, 5 << 16, 6 << 16, 7 << 16, 8 << 16};
    int32_t out[16] = {};
    PictureDecoder::Transform(in, out, 2);
    t.Eq("every second place", out[1], 0);
    t.Eq("transform digest", Digest(out, sizeof out), 0x9fc3823a74b46244ull);
}

// A macroblock of flat blocks: a block's first coefficient is half a level.
void FlatMacroblock(HighBitWriter &writer, std::initializer_list<int> blocks)
{
    for (const int dc : blocks) DcBlock(writer, dc);
}

void MadIntraMacroblock(Test &t)
{
    HighBitWriter writer;
    FlatMacroblock(writer, {100, -100, 20, 40, 10, -10});
    PictureDecoder decoder;
    decoder.StartPicture(writer.Data(), false, 8);
    Bytes previous(16 * 16 * 2), current(16 * 16 * 2);
    decoder.DecodeMacroblock(previous.data(), current.data(), 16);
    // Four bytes for two pixels: red, blue, right luma, left luma.
    t.Eq("red difference", current[0], 64 - 5);
    t.Eq("blue difference", current[1], 64 + 5);
    t.Eq("right of the first pair", current[2], 64 + 50);
    t.Eq("left of the first pair", current[3], 64 + 50);
    t.Eq("upper right block", current[8 * 2 + 3], 64 - 50);
    t.Eq("lower left block", current[8 * 32 + 3], 64 + 10);
    t.Eq("lower right block", current[8 * 32 + 16 + 3], 64 + 20);
    t.Eq("digest", Digest(current), 0x417280e81ad77925ull);
}

void MadInterMacroblock(Test &t)
{
    constexpr uint32_t kWidth = 48, kStride = kWidth * 2;
    Bytes previous = Noise(91, kStride * 48), current(kStride * 48);
    for (uint8_t &byte : previous) byte &= 0x7f;
    HighBitWriter writer;
    writer.Put(1, 1);    // everything predicted
    writer.Put(0x22, 6); // x = 3: a pair and a pixel
    writer.Put(0x21, 6); // y = 2
    for (int i = 0; i < 6; ++i) writer.Put(0, 1); // the brightness is the zero level's change
    PictureDecoder decoder;
    decoder.StartPicture(writer.Data(), true, 8);
    const size_t at = 16 * kStride + 32;
    decoder.DecodeMacroblock(previous.data() + at, current.data() + at, kWidth);
    const size_t from = at + 2 * kStride + 4;
    // A change of 0 takes the zero level away, and packing adds it again.
    t.Eq("blue", current[at + 1], previous[from + 1]);
    t.Eq("red", current[at], previous[from]);
    t.Eq("left luma from the right of a pair", current[at + 3], previous[from + 2]);
    t.Eq("right luma from the next pair", current[at + 2], previous[from + 7]);
    t.Eq("digest", Digest(current), 0x2a51fb4caadcec3dull);
}

void MadPartlyPredicted(Test &t)
{
    const Bytes previous(16 * 32, 70);
    Bytes current(16 * 32);
    HighBitWriter writer;
    writer.Put(0x61, 8); // 01, then the blocks predicted: the first of luma and the red difference
    writer.Put(0, 1);    // vector 0, 0
    writer.Put(0, 1);
    writer.Put(0x21, 6); // brightness +2
    DcBlock(writer, 20);
    DcBlock(writer, 40);
    DcBlock(writer, 60);
    DcBlock(writer, -20);
    writer.Put(0x3f, 6); // red -1
    PictureDecoder decoder;
    decoder.StartPicture(writer.Data(), true, 8);
    decoder.DecodeMacroblock(previous.data(), current.data(), 16);
    t.Eq("predicted luma", current[3], 72);
    t.Eq("coded luma", current[16 + 3], 74);
    t.Eq("coded blue", current[1], 54);
    t.Eq("predicted red", current[0], 69);
}

void MadUnchanged(Test &t)
{
    const Bytes previous(16 * 32, 90);
    Bytes current(16 * 32);
    HighBitWriter writer;
    writer.Put(0, 2); // nothing predicted: every block follows
    FlatMacroblock(writer, {2, 4, 6, 8, 10, 12});
    PictureDecoder decoder;
    decoder.StartPicture(writer.Data(), true, 8);
    decoder.DecodeMacroblock(previous.data(), current.data(), 16);
    t.Eq("coded", current[3], 65);
    t.Eq("red", current[0], 70);
}

// ---- colours ----

void Colours32(Test &t)
{
    auto colours = std::make_unique<madcow::ColourTables>();
    colours->Fill(32);
    const uint8_t grey[4] = {64, 64, 64, 64};
    uint32_t out[2] = {};
    colours->ConvertRow32(grey, out, 1);
    t.Eq("opaque", out[0] >> 24, 0xff);
    t.Eq("both pixels", out[0], out[1]);
    const uint32_t r = out[0] >> 16 & 0xff, g = out[0] >> 8 & 0xff, b = out[0] & 0xff;
    t.True("grey", r >= 124 && r <= 132 && g >= 124 && g <= 132 && b >= 124 && b <= 132);
    const uint8_t extremes[8] = {127, 0, 0, 127, 0, 127, 127, 0};
    uint32_t clipped[4] = {};
    colours->ConvertRow32(extremes, clipped, 2);
    t.Eq("digest", Digest(clipped, sizeof clipped), 0x4d7ca6e9ed10da4aull);
    Bytes noise = Noise(93, 64);
    for (uint8_t &byte : noise) byte &= 0x7f;
    std::vector<uint32_t> row(32);
    colours->ConvertRow32(noise.data(), row.data(), 16);
    t.Eq("noise digest", Digest(row), 0x5ffb103c96858348ull);
}

void Colours16(Test &t)
{
    auto colours = std::make_unique<madcow::ColourTables>();
    colours->Fill(16);
    Bytes noise = Noise(94, 64);
    for (uint8_t &byte : noise) byte &= 0x7f;
    uint64_t digest = 0;
    for (uint32_t line = 0; line < 4; ++line) {
        std::vector<uint16_t> row(32, 0);
        colours->ConvertRow16(noise.data(), row.data(), 16, line);
        t.Eq("top bit", std::count_if(row.begin(), row.end(), [](uint16_t p) { return (p & 0x8000) != 0; }), 32);
        digest = Digest(row.data(), row.size() * 2, digest);
    }
    t.Eq("digest", digest, 0xd5a12506a3f6c6a3ull);
    std::vector<uint16_t> odd(8, 0x1111);
    colours->ConvertRow16(noise.data(), odd.data(), 3, 0);
    t.Eq("by two pairs at a time", odd[4], 0x1111);
}

// ---- the player ----

class MemoryFile final : public cIGZFile {
public:
    Bytes data;
    int32_t position = 0;
    bool open = true;
    int32_t refs = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return uint32_t(++refs); }
    uint32_t Release() override { return uint32_t(--refs); }
    bool Open(uint32_t, uint32_t, uint32_t) override { return false; }
    bool IsOpen() const override { return open; }
    bool Close() override { return true; }
    int32_t Position() const override { return position; }
    uint32_t Length() override { return uint32_t(data.size()); }
    bool SetLength(uint32_t) override { return false; }
    int32_t SeekToBegin() override { return position = 0; }
    int32_t SeekToEnd() override { return position = int32_t(data.size()); }
    int32_t SeekToRelativePosition(int32_t offset) override { return position += offset; }
    int32_t SeekToPosition(int32_t to) override { return position = to; }
    int32_t Seek(int32_t to, uint32_t) override { return position = to; }
    // A read past the end is refused and leaves the file at its end.
    bool Read(void *dst, uint32_t length) override
    {
        if (size_t(position) > data.size() || length > data.size() - size_t(position)) {
            position = int32_t(data.size());
            return false;
        }
        std::copy_n(data.begin() + position, length, static_cast<uint8_t *>(dst));
        position += int32_t(length);
        return true;
    }
    bool ReadWithCount(void *, uint32_t &) override { return false; }
    bool Write(const void *, uint32_t) override { return false; }
    bool WriteWithCount(const void *, uint32_t &) override { return false; }
    bool Flush() override { return true; }
    bool SysFlush() override { return true; }
    bool Remove() override { return false; }
    bool Rename(const cIGZString &) override { return false; }
    bool Exists() override { return true; }
    bool Copy(const cIGZString &, uint8_t) override { return false; }
    bool Copy(const cIGZFile *, uint8_t) override { return false; }
    void GetPath(cIGZString &) const override {}
    const cIGZString *GetPath() const override { return nullptr; }
    const char *GetPathCStr() const override { return ""; }
    void SetPath(const cIGZString &) override {}
    void SetPath(const char *) override {}
    bool GetOpenModes(uint32_t *, uint32_t *, uint32_t *) const override { return false; }
    uintptr_t GetBuffering(int32_t *, int32_t *) const override { return 0; }
    bool SetBuffering(int32_t, int32_t) override { return true; }

    void Word(uint32_t value)
    {
        for (int i = 0; i < 4; ++i) data.push_back(uint8_t(value >> 8 * i));
    }
    void Tag(const char *tag) { data.insert(data.end(), tag, tag + 4); }
    // A picture chunk with no real bits: the player only keeps it.
    void Picture(int width, int height)
    {
        Tag("MADk");
        Word(24 + 8);
        Word(0);
        Word(50 << 16); // 50 ms
        Word(uint32_t(width | height << 16));
        Word(0x0800);
        Word(0);
        Word(0);
    }
    void SoundHeader(int channels, int rate, int codec)
    {
        const Bytes values = {'P', 'T', 0, 0, 0xfd, 0x82, 1, uint8_t(channels), 0x84, 2, uint8_t(rate >> 8),
                              uint8_t(rate), 0x85, 1, 200, 0xa0, 1, uint8_t(codec), 0x11, 2, 0, 0, 0xff};
        Tag("SCHl");
        Word(uint32_t(values.size() + 8));
        data.insert(data.end(), values.begin(), values.end());
    }
    void SoundCount(int count)
    {
        Tag("SCCl");
        Word(12);
        Word(uint32_t(count));
    }
    // A channel is 4 bytes of history and then its blocks.
    void Sound(const std::vector<Bytes> &channels)
    {
        const uint32_t each = uint32_t(channels[0].size()) + 4, count = uint32_t(channels.size());
        Tag("SCDl");
        Word((3 + count) * 4 + count * each);
        Word(uint32_t(channels[0].size() / 15 * 28));
        for (uint32_t i = 0; i < count; ++i) Word(i * each);
        for (const Bytes &channel : channels) {
            Word(0);
            data.insert(data.end(), channel.begin(), channel.end());
        }
    }
};

class FakeSound final : public cIGZSnd {
public:
    bool playing = false;
    int plays = 0, stops = 0;
    uint32_t volume = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    bool UnidentifiedSlot5(uint32_t, uint32_t, uint32_t, uint32_t) override { return false; }
    bool Play(uint32_t level, uint32_t, uint32_t) override { return ++plays, volume = level, playing = true; }
    bool IsPlaying() override { return playing; }
    bool Stop() override { return ++stops, playing = false, true; }
    bool Finish() override { return true; }
    bool UnidentifiedSlot10() override { return true; }
    uint32_t UnidentifiedSlot11() override { return 0; }
    uint32_t GetId() override { return 0; }
    void SetId(uint32_t) override {}
    bool Load() override { return true; }
    bool Unload() override { return true; }
    bool IsLoaded() override { return true; }
    bool Pause(uint32_t) override { return true; }
    bool Resume() override { return true; }
    bool IsPaused() override { return false; }
    uint32_t GetVolume() override { return volume; }
    bool SetVolume(uint32_t) override { return true; }
    bool FadeTo(uint32_t, uint32_t, uint32_t, uint32_t) override { return true; }
    bool IsFading() override { return false; }
    uint32_t GetPan() override { return 0x200; }
    bool SetPan(uint32_t) override { return true; }
    uint32_t UnidentifiedSlot26() override { return 0; }
    bool SetPitch(uint32_t) override { return true; }
    uint32_t UnidentifiedSlot28() override { return 0; }
    bool UnidentifiedSlot29(uint32_t, uint32_t) override { return true; }
    bool UnidentifiedSlot30(uint32_t, uint32_t) override { return true; }
    uint32_t UnidentifiedSlot31() override { return 0; }
    void UnidentifiedSlot32(uint32_t) override {}
    bool UnidentifiedSlot33(uint32_t) override { return false; }
    bool UnidentifiedSlot34(int32_t *) override { return false; }
    bool UnidentifiedSlot35(const char *, uint32_t, uint32_t) override { return false; }
    bool UnidentifiedSlot36(cIGZString *, uint32_t) override { return false; }
};

// The player asks the graphics system only for the screen's colour type (its slot 9) when it starts up.
struct Screen {
    static cGZColorType *__fastcall ColorType(void *, void *, cGZColorType *out)
    {
        out->format = 8;
        out->bits = 32;
        return out;
    }
    void *table[10] = {};
    void **object = table;

    Screen()
    {
        table[9] = reinterpret_cast<void *>(&ColorType);
        ts2_rva_10f51a4 = reinterpret_cast<ifaces::cIGZGraphicSystem *>(&object);
    }
    ~Screen() { ts2_rva_10f51a4 = nullptr; }
};

// A player with a sound, playing the file.
struct Movie {
    Screen screen;
    FakeSound sound;
    cGZMadCowPlayer player;

    void Begin(MemoryFile &file, uint32_t mode = 2)
    {
        player.Init();
        player.SetSound(&sound);
        player.Open(&file, mode);
        player.Play();
        player.SetSoundEnabled(true); // without a sound system Play turns it off
    }
    std::vector<int16_t> Read(uint32_t samples)
    {
        std::vector<int16_t> out(samples, int16_t(-1));
        out.resize(player.Read(out.data(), samples * 2) / 2);
        return out;
    }
};

std::vector<int16_t> Direct(const Bytes &left, const Bytes *right = nullptr)
{
    SampleRing ring;
    ring.Reset();
    if (right)
        ring.DecodeStereo(left.data(), right->data(), uint32_t(left.size() / 15));
    else
        ring.DecodeMono(left.data(), uint32_t(left.size() / 15));
    return Drain(ring);
}

Bytes Blocks(uint32_t seed, int count)
{
    Bytes data = Noise(seed, size_t(count) * 15);
    for (int i = 0; i < count; ++i) data[15 * i] = uint8_t((i % 4) << 4 | 5);
    return data;
}

void PlayerSize(Test &t)
{
    MemoryFile file;
    file.Tag("ABCD");
    file.Word(4); // an unknown chunk's size is in words, the tag and size among them
    file.Word(0);
    file.Word(0);
    file.Picture(96, 64);
    file.Picture(96, 64);
    Movie movie;
    movie.player.Init();
    movie.player.SetSound(&movie.sound);
    movie.player.Open(&file, 2);
    uint32_t width = 0, height = 0;
    t.True("found", movie.player.GetSize(&width, &height));
    t.Eq("width", width, 96);
    t.Eq("height", height, 64);
    t.Eq("stops at the first picture", file.position, 16 + 32);
    MemoryFile closed;
    closed.open = false;
    Movie other;
    other.player.Init();
    other.player.Open(&closed, 2);
    uint32_t untouched = 7;
    t.True("not open", !other.player.GetSize(&untouched, &untouched));
    t.Eq("untouched", untouched, 7);
}

void PlayerMono(Test &t)
{
    const Bytes blocks = Blocks(95, 4);
    MemoryFile file;
    file.SoundHeader(1, 22050, 10);
    file.SoundCount(1);
    file.Sound({blocks});
    Movie movie;
    movie.Begin(file);
    const std::vector<int16_t> out = movie.Read(112);
    t.Eq("samples", out.size(), 112);
    t.Eq("as the ring decodes them", Digest(out), Digest(Direct(blocks)));
    t.Eq("channels", movie.player.GetFormat()->mChannels, 1);
    t.Eq("rate", movie.player.GetFormat()->mSamplesPerSecond, 22050);
    t.Eq("block align", movie.player.GetFormat()->mBlockAlign, 2);
    t.Eq("bytes per second", movie.player.GetFormat()->mBytesPerSecond, 44100);
}

void PlayerStereo(Test &t)
{
    const Bytes left = Blocks(96, 3), right = Blocks(97, 3);
    MemoryFile file;
    file.SoundHeader(2, 22050, 10);
    file.SoundCount(1);
    file.Sound({left, right});
    Movie movie;
    movie.Begin(file);
    const std::vector<int16_t> out = movie.Read(168);
    t.Eq("samples", out.size(), 168);
    t.Eq("interleaved", Digest(out), Digest(Direct(left, &right)));
    t.Eq("Play without a sound system starts none", movie.sound.plays, 0);
}

void PlayerStartsSound(Test &t)
{
    MemoryFile file;
    file.SoundHeader(1, 22050, 10);
    file.Sound({Blocks(99, 1000)}); // 28,000 samples
    file.Sound({Blocks(98, 5000)}); // 140,000 more
    Movie movie;
    movie.Begin(file);
    movie.sound.playing = false;
    movie.sound.plays = 0;
    movie.Read(10);
    t.Eq("not after a thousand blocks", movie.sound.plays, 0);
    movie.Read(30000);
    t.Eq("once three seconds wait", movie.sound.plays, 1);
    t.Eq("full volume", movie.sound.volume, 0x400);
}

void PlayerShortFile(Test &t)
{
    MemoryFile file;
    file.SoundHeader(1, 22050, 10);
    file.Sound({Blocks(100, 2)});
    const size_t whole = file.data.size();
    file.Sound({Blocks(101, 2)});
    file.data.resize(whole + 30); // the second chunk's samples are cut short
    Movie movie;
    movie.Begin(file);
    const std::vector<int16_t> out = movie.Read(1000);
    t.Eq("what there was", out.size(), 56);
    t.Eq("then nothing", movie.Read(10).size(), 0);
    t.Eq("let go", file.refs, 0);
}

void PlayerUnknownCodec(Test &t)
{
    MemoryFile file;
    file.SoundHeader(1, 22050, 7);
    file.Sound({Blocks(102, 2)});
    Movie movie;
    movie.Begin(file);
    t.Eq("gives up on the file", movie.Read(56).size(), 0);
    t.Eq("let go", file.refs, 0);
}

void PlayerNoFile(Test &t)
{
    Movie movie;
    movie.player.Init();
    int16_t out[4];
    t.Eq("nothing before play", movie.player.Read(out, 8), 0);
    t.True("play with nothing queued", movie.player.Play());
    movie.player.SetSoundEnabled(false);
    t.True("not playing", !movie.player.IsPlaying());
}

void PlayerQueue(Test &t)
{
    MemoryFile first, second;
    first.SoundHeader(1, 22050, 10);
    first.Sound({Blocks(103, 2)});
    second.SoundHeader(2, 11025, 10);
    second.Sound({Blocks(104, 1), Blocks(105, 1)});
    Movie movie;
    movie.Begin(first);
    movie.player.Open(&second, 2);
    movie.sound.playing = true;
    t.True("playing", movie.player.IsPlaying());
    t.True("not twice", !movie.player.Play());
    t.Eq("held by the queue", second.refs, 1);
    // Half of what the first chunk holds: asking for more reads on, and the next header empties the ring.
    t.Eq("the first file's sound", movie.Read(28).size(), 28);
    t.Eq("nothing from the second", movie.Read(1000).size(), 0);
    // Going on to the next file without a sound system turns the sound off: its chunks are read and not decoded.
    t.Eq("second read to its end", second.position, second.data.size());
    t.Eq("its format", movie.player.GetFormat()->mSamplesPerSecond, 11025);
    t.Eq("both let go", first.refs + second.refs, 0);
    t.True("over", !movie.player.IsPlaying());
}

void PlayerStop(Test &t)
{
    MemoryFile file, kept;
    file.SoundHeader(1, 22050, 10);
    kept.SoundHeader(1, 22050, 10);
    {
        Movie movie;
        movie.Begin(file, 2);
        t.True("stop", movie.player.Stop());
        t.Eq("sound stopped", movie.sound.stops, 1);
        t.Eq("file let go", file.refs, 0);
    }
    Movie movie;
    movie.Begin(kept, cGZMadCowPlayer::kModeKeepPlaying);
    movie.player.Stop();
    t.Eq("keeps playing", movie.sound.stops, 0);
    t.Eq("keeps the file", kept.refs, 1);
    movie.player.Shutdown();
    t.Eq("shutdown lets it go", kept.refs, 0);
}

void PlayerFaces(Test &t)
{
    cGZMadCowPlayer player;
    void *face = nullptr;
    t.True("decoder", player.QueryInterface(cIGZVideoDecoder::kIid, &face));
    t.True("source", player.QueryInterface(gzsnd::cIGZSndDataSource::kIid, &face));
    t.True("not a buffer", !player.QueryInterface(0x20732180, &face));
    t.Eq("counted", player.AddRef(), 3);
    t.Eq("released", player.Release(), 2);
    t.Eq("unknown length", player.GetDataSize(), 0xffffffff);
}

} // namespace

std::vector<Case> MadCowCases()
{
    return {
        {"adpcm mono", &AdpcmMono},
        {"adpcm clamps", &AdpcmClamp},
        {"adpcm stereo", &AdpcmStereo},
        {"sample ring wraps and fills", &RingWraps},
        {"sample ring full, stereo", &RingFullStereo},
        {"picture bit reader", &MadBits},
        {"picture code tables", &MadCodeTables},
        {"motion vectors", &MadVectors},
        {"quantiser", &MadQuantiser},
        {"coefficients and escapes", &MadCoefficients},
        {"middle and long codes", &MadLongCodes},
        {"inverse transform", &MadTransform},
        {"intra macroblock", &MadIntraMacroblock},
        {"inter macroblock with motion", &MadInterMacroblock},
        {"partly predicted macroblock", &MadPartlyPredicted},
        {"inter macroblock, nothing predicted", &MadUnchanged},
        {"colours, 32 bit", &Colours32},
        {"colours, 16 bit dithered", &Colours16},
        {"player finds the size", &PlayerSize},
        {"player reads mono sound", &PlayerMono},
        {"player reads stereo sound", &PlayerStereo},
        {"player starts the sound", &PlayerStartsSound},
        {"player on a short file", &PlayerShortFile},
        {"player on an unknown codec", &PlayerUnknownCodec},
        {"player without a file", &PlayerNoFile},
        {"player goes through its queue", &PlayerQueue},
        {"player stop", &PlayerStop},
        {"player interfaces", &PlayerFaces},
    };
}

} // namespace golden
