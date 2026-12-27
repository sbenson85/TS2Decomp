// Differential tests for the MadCow codecs (src/gz/MadCowCodec.h): the ADPCM sound and its ring (0xc603c0..0xc609f0), the
// picture decoder (0xc60a70..0xc61a70, 0xc61e40..0xc626c0) and the colour conversion (0xc5c360, 0xc5d3c0). All streams are
// synthetic (tests/gz_madcow_streams.h). The original decodes in statics and ours in a PictureDecoder, so each step is given
// the same state on both sides and compared by what it leaves there.
//
// Narrowings:
// - 0xc623c0, 0xc62580: inputs below 2^24, far above what a coefficient of 10 bits times a quantiser gives; past that the
//   original's double-to-int conversions (0xc62477, 0xc62663) give 0x80000000 where ours wrap.
// - 0xc616e0: levels and quantisers of a size pictures have, for the same reason; 0xc620e0 is given all of them.
// - 0xc60490, 0xc60610: predictors 0 to 3, all there are; the original reads past its table for others (0xc604ca).
// - 0xc620e0: blocks of at most 64 coefficients; 0xc6234f reads on past the zigzag table for longer ones.
// - 0xc5d3c0: rows of 2 pairs or more, or none: for one pair the original counts down from 0 (0xc5d3ea, 0xc5d94f).
#include "difftest.h"
#include "fuzz_helpers.h"
#include "gz/MadCowCodec.h"
#include "gz_madcow_streams.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>

namespace {

using namespace madcow;
using namespace madstream;

template <class T> T *Static(const difftest::Context &ctx, uint32_t rva) { return ctx.image.At<T>(rva); }

// Whether `count` elements are the same; the first that is not goes into the failure.
template <class A, class B>
bool Same(difftest::Context &ctx, const char *what, const A *original, const B *ours, size_t count, uint32_t round)
{
    for (size_t i = 0; i < count; ++i)
        if (static_cast<uint32_t>(original[i]) != static_cast<uint32_t>(ours[i])) {
            ctx.Fail("round %u: %s[%u] original 0x%x ours 0x%x", round, what, static_cast<unsigned>(i),
                     static_cast<uint32_t>(original[i]), static_cast<uint32_t>(ours[i]));
            return false;
        }
    return true;
}

// Both sides on the same bits, `skip` of them passed over.
void StartBits(difftest::Context &ctx, PictureDecoder &decoder, const uint16_t *data, uint32_t skip)
{
    decoder.mBits.Start(data);
    for (; skip >= 16; skip -= 16) decoder.mBits.Skip(16);
    decoder.mBits.Skip(static_cast<int32_t>(skip));
    *Static<const uint16_t *>(ctx, kNext) = decoder.mBits.mNext;
    *Static<uint32_t>(ctx, kWindow) = decoder.mBits.mWindow;
    *Static<int32_t>(ctx, kCount) = decoder.mBits.mCount;
}

void CompareBits(difftest::Context &ctx, const PictureDecoder &decoder, const uint16_t *data, uint32_t round)
{
    const uint16_t *const next = *Static<const uint16_t *>(ctx, kNext);
    const uint32_t window = *Static<uint32_t>(ctx, kWindow);
    const int32_t count = *Static<int32_t>(ctx, kCount);
    if (next != decoder.mBits.mNext || window != decoder.mBits.mWindow || count != decoder.mBits.mCount)
        ctx.Fail("round %u: bits: original word %d window %08x count %d, ours %d %08x %d", round, static_cast<int>(next - data),
                 window, count, static_cast<int>(decoder.mBits.mNext - data), decoder.mBits.mWindow, decoder.mBits.mCount);
}

std::vector<uint16_t> RandomWords(Rng &rng, size_t count)
{
    std::vector<uint16_t> words(count);
    for (uint16_t &word : words) word = static_cast<uint16_t>(rng());
    return words;
}

std::vector<uint8_t> RandomPlane(Rng &rng, size_t bytes)
{
    std::vector<uint8_t> plane(bytes);
    for (uint8_t &byte : plane) byte = static_cast<uint8_t>(rng() & 0x7f);
    return plane;
}

} // namespace

// ---- Pictures ----

DIFF_TEST(MadCowCodec_CodeTables, 0xc60bb0)
{
    for (uint32_t rva : {kClamp, kClamp + 128}) std::memset(Static<uint8_t>(ctx, rva), 0, 128);
    ctx.Original<void(__cdecl *)()>(0xc60bb0)();
    const CodeTables ours = CodeTables::Build();
    ++ctx.cases;
    Same(ctx, "clamp", Static<uint8_t>(ctx, kClamp), ours.mClamp, 256, 0);
    Same(ctx, "first", Static<uint32_t>(ctx, kFirst), ours.mFirst, 512, 0);
    Same(ctx, "long", Static<uint32_t>(ctx, kLong), ours.mLong, 256, 0);
    Same(ctx, "middle", Static<uint32_t>(ctx, kMiddle), ours.mMiddle, 256, 0);
    Same(ctx, "vector", Static<uint32_t>(ctx, kVector), ours.mVector, 64, 0);
    if (!*Static<uint8_t>(ctx, kBuilt)) ctx.Fail("the original's flag is not set");
}

DIFF_TEST(MadCowCodec_SkipBits, 0xc60ae0)
{
    const auto skip = ctx.Original<void(__cdecl *)(int32_t)>(0xc60ae0);
    Rng rng(1 + fuzz::SeedOffset());
    PictureDecoder decoder;
    const std::vector<uint16_t> words = RandomWords(rng, 4000);
    StartBits(ctx, decoder, words.data(), 0);
    for (uint32_t round = 0; round < 3000; ++round) {
        ++ctx.cases;
        const int32_t bits = static_cast<int32_t>(Below(rng, 17));
        skip(bits);
        decoder.mBits.Skip(bits);
        CompareBits(ctx, decoder, words.data(), round);
    }
}

DIFF_TEST(MadCowCodec_ReadVector, 0xc60b40)
{
    ctx.Original<void(__cdecl *)()>(kBuildTables)();
    const auto read = ctx.Original<int32_t(__cdecl *)()>(0xc60b40);
    Rng rng(2 + fuzz::SeedOffset());
    PictureDecoder decoder;
    const std::vector<uint16_t> words = RandomWords(rng, 4000);
    StartBits(ctx, decoder, words.data(), Below(rng, 40));
    for (uint32_t round = 0; round < 3000; ++round) {
        ++ctx.cases;
        const int32_t original = read(), ours = decoder.ReadVector();
        if (original != ours) ctx.Fail("round %u: original %d ours %d", round, original, ours);
        CompareBits(ctx, decoder, words.data(), round);
    }
}

// Every quantiser a header can hold; the first call builds the tables.
DIFF_TEST(MadCowCodec_StartPicture, 0xc61a70)
{
    const auto start = ctx.Original<void(__cdecl *)(const uint16_t *, uint32_t, int32_t)>(0xc61a70);
    Rng rng(3 + fuzz::SeedOffset());
    *Static<uint8_t>(ctx, kBuilt) = 0;
    std::memset(Static<uint8_t>(ctx, kFirst), 0, 512 * 4);
    PictureDecoder decoder;
    for (int32_t quantiser = 0; quantiser < 256; ++quantiser) {
        ++ctx.cases;
        const std::vector<uint16_t> words = RandomWords(rng, 4);
        const bool inter = Below(rng, 2) != 0;
        const int32_t untouched = decoder.mCoefficients[0] = static_cast<int32_t>(rng()); // right after the quantiser
        start(words.data(), inter, quantiser);
        decoder.StartPicture(words.data(), inter, quantiser);
        Same(ctx, "quantiser", Static<int32_t>(ctx, kQuantiser), decoder.mQuantiser, 64, quantiser);
        if (decoder.mCoefficients[0] != untouched) ctx.Fail("quantiser %d: the coefficients changed", quantiser);
        if ((*Static<uint8_t>(ctx, kInter) != 0) != decoder.mInter) ctx.Fail("quantiser %d: inter", quantiser);
        CompareBits(ctx, decoder, words.data(), quantiser);
    }
    Same(ctx, "first", Static<uint32_t>(ctx, kFirst), CodeTables::Build().mFirst, 512, 0);
}

DIFF_TEST(MadCowCodec_ReadCoefficients, 0xc620e0)
{
    const auto read = ctx.Original<int32_t(__cdecl *)()>(0xc620e0);
    Rng rng(4 + fuzz::SeedOffset());
    PictureWriter writer(ctx, rng, 512);
    PictureDecoder decoder;
    uint32_t alone = 0, longest = 0;
    for (uint32_t round = 0; round < 4000; ++round) {
        ++ctx.cases;
        BitWriter bits;
        const uint32_t lead = Below(rng, 32);
        bits.Put(rng(), lead);
        writer.Block(bits, round % 4 == 0 ? 0 : 70);
        const std::vector<uint16_t> words = bits.Words();
        StartBits(ctx, decoder, words.data(), lead);
        for (int32_t i = 0; i < 64; ++i) {
            Static<int32_t>(ctx, kQuantiser)[i] = decoder.mQuantiser[i] = static_cast<int32_t>(Below(rng, 1u << 20));
            Static<int32_t>(ctx, kCoefficients)[i] = decoder.mCoefficients[i] = static_cast<int32_t>(rng());
        }
        const int32_t original = read(), ours = decoder.ReadCoefficients();
        if (original != ours) ctx.Fail("round %u: original %d ours %d", round, original, ours);
        Same(ctx, "coefficients", Static<int32_t>(ctx, kCoefficients), decoder.mCoefficients, 64, round);
        CompareBits(ctx, decoder, words.data(), round);
        alone += ours == 1;
        longest = (std::max)(longest, static_cast<uint32_t>(ours));
    }
    if (alone < 500 || longest != 64) ctx.Fail("weak blocks: %u of one coefficient, the longest %u", alone, longest);
}

DIFF_TEST(MadCowCodec_FillBlock, 0xc60a70)
{
    const auto fill = ctx.Original<void(__cdecl *)(int32_t *, int32_t)>(0xc60a70);
    Rng rng(5 + fuzz::SeedOffset());
    PictureDecoder decoder;
    for (int32_t stride : {8, 16, 11}) {
        ++ctx.cases;
        int32_t original[8 * 16], ours[8 * 16];
        std::fill_n(original, 8 * 16, 0x5a5a5a5a);
        std::fill_n(ours, 8 * 16, 0x5a5a5a5a);
        for (int32_t i = 0; i < 64; ++i)
            Static<int32_t>(ctx, kCoefficients)[i] = decoder.mCoefficients[i] = static_cast<int32_t>(rng());
        fill(original, stride);
        decoder.FillBlock(ours, stride);
        Same(ctx, "block", original, ours, 8 * 16, stride);
    }
}

namespace {

// Eight samples: anything, only the first (the first pass's short cut), only one other, or small ones.
void RandomSamples(Rng &rng, int32_t (&in)[8])
{
    const uint32_t kind = Below(rng, 4), one = Below(rng, 8);
    for (int32_t i = 0; i < 8; ++i) {
        const int32_t large = static_cast<int32_t>(Below(rng, 1u << 25)) - (1 << 24);
        switch (kind) {
        case 0: in[i] = large; break;
        case 1: in[i] = i == 0 ? large : 0; break;
        case 2: in[i] = i == static_cast<int32_t>(one) ? large : 0; break;
        default: in[i] = large >> 18; break;
        }
    }
}

} // namespace

// The original has a body for each pass; the first one's short cut for a row with only its first coefficient changes nothing.
DIFF_TEST(MadCowCodec_TransformFirstPass, 0xc623c0)
{
    const auto transform = ctx.Original<void(__cdecl *)(const int32_t *, int32_t *)>(0xc623c0);
    Rng rng(6 + fuzz::SeedOffset());
    for (uint32_t round = 0; round < 4000; ++round) {
        ++ctx.cases;
        int32_t in[8], original[64] = {}, ours[64] = {};
        RandomSamples(rng, in);
        transform(in, original);
        PictureDecoder::Transform(in, ours, 8);
        Same(ctx, "out", original, ours, 64, round);
    }
}

DIFF_TEST(MadCowCodec_TransformSecondPass, 0xc62580)
{
    const auto transform = ctx.Original<void(__cdecl *)(const int32_t *, int32_t *)>(0xc62580);
    Rng rng(7 + fuzz::SeedOffset());
    for (uint32_t round = 0; round < 4000; ++round) {
        ++ctx.cases;
        int32_t in[8], original[10] = {}, ours[10] = {};
        RandomSamples(rng, in);
        transform(in, original + 1);
        PictureDecoder::Transform(in, ours + 1, 1);
        Same(ctx, "out", original, ours, 10, round);
    }
}

DIFF_TEST(MadCowCodec_InverseTransform, 0xc626c0)
{
    const auto transform = ctx.Original<void(__cdecl *)(int32_t *, int32_t)>(0xc626c0);
    Rng rng(8 + fuzz::SeedOffset());
    PictureDecoder decoder;
    for (uint32_t round = 0; round < 1000; ++round) {
        ++ctx.cases;
        for (int32_t i = 0; i < 64; ++i)
            Static<int32_t>(ctx, kCoefficients)[i] = decoder.mCoefficients[i] =
                Below(rng, 3) == 0 ? static_cast<int32_t>(Below(rng, 1u << 22)) - (1 << 21) : 0;
        int32_t original[8 * 16] = {}, ours[8 * 16] = {};
        const int32_t stride = round % 2 == 0 ? 8 : 16;
        transform(original, stride);
        decoder.InverseTransform(ours, stride);
        Same(ctx, "block", original, ours, 8 * 16, round);
    }
}

DIFF_TEST(MadCowCodec_CopyPredictedLuma, 0xc610f0)
{
    const auto copy = ctx.Original<void(__cdecl *)(const uint8_t *, int32_t, int32_t, int32_t *, char)>(0xc610f0);
    Rng rng(9 + fuzz::SeedOffset());
    for (uint32_t round = 0; round < 600; ++round) {
        ++ctx.cases;
        const uint32_t pairs = 8 + Below(rng, 40); // a line, in pairs of pixels
        const std::vector<uint8_t> plane = RandomPlane(rng, pairs * 4 * 9);
        const bool odd = Below(rng, 2) != 0;
        const int32_t change = static_cast<int32_t>(Below(rng, 256)) - 128;
        int32_t original[16 * 8], ours[16 * 8];
        for (int32_t i = 0; i < 16 * 8; ++i) original[i] = ours[i] = static_cast<int32_t>(rng());
        copy(plane.data(), odd, static_cast<int32_t>(pairs), original, static_cast<char>(change));
        PictureDecoder::CopyPredictedLuma(plane.data(), pairs * 4, odd, change, ours);
        Same(ctx, "block", original, ours, 16 * 8, round);
    }
}

DIFF_TEST(MadCowCodec_CopyPredictedChroma, 0xc60e20)
{
    const auto copy = ctx.Original<void(__cdecl *)(const uint8_t *, int32_t, int32_t, int32_t *, char)>(0xc60e20);
    Rng rng(10 + fuzz::SeedOffset());
    for (uint32_t round = 0; round < 600; ++round) {
        ++ctx.cases;
        const uint32_t pairs = 8 + Below(rng, 40);
        const std::vector<uint8_t> plane = RandomPlane(rng, pairs * 4 * 17);
        const int32_t component = static_cast<int32_t>(Below(rng, 2));
        const int32_t change = static_cast<int32_t>(Below(rng, 256)) - 128;
        int32_t original[8 * 9], ours[8 * 9];
        for (int32_t i = 0; i < 8 * 9; ++i) original[i] = ours[i] = static_cast<int32_t>(rng());
        copy(plane.data(), component, static_cast<int32_t>(pairs), original, static_cast<char>(change));
        PictureDecoder::CopyPredictedChroma(plane.data() + component, pairs * 8, change, ours);
        Same(ctx, "block", original, ours, 8 * 9, round);
    }
}

// Any samples: also those past the clamp's range, and its forgotten byte 127.
DIFF_TEST(MadCowCodec_PackRow, 0xc61e40)
{
    ctx.Original<void(__cdecl *)()>(kBuildTables)();
    const auto pack = ctx.Original<void(__cdecl *)(const int32_t *, const int32_t *, uint8_t *)>(0xc61e40);
    Rng rng(11 + fuzz::SeedOffset());
    for (uint32_t round = 0; round < 1000; ++round) {
        ++ctx.cases;
        int32_t luma[16], chroma[128];
        for (int32_t &sample : luma) sample = static_cast<int32_t>(rng());
        for (int32_t &sample : chroma) sample = static_cast<int32_t>(rng());
        if (round % 8 == 0) luma[Below(rng, 16)] = 127 << 16;
        uint8_t original[40] = {}, ours[40] = {};
        pack(luma, chroma, original);
        PictureDecoder::PackRow(luma, chroma, chroma + 64, ours);
        Same(ctx, "pixels", original, ours, 40, round);
    }
}

DIFF_TEST(MadCowCodec_DecodeMacroblock, 0xc616e0)
{
    const auto start = ctx.Original<void(__cdecl *)(const uint16_t *, uint32_t, int32_t)>(0xc61a70);
    const auto decode = ctx.Original<void(__cdecl *)(const uint8_t *, uint8_t *, uint32_t)>(0xc616e0);
    Rng rng(12 + fuzz::SeedOffset());
    PictureWriter writer(ctx, rng, 24);
    auto decoder = std::make_unique<PictureDecoder>();
    for (uint32_t round = 0; round < 1500; ++round) {
        ++ctx.cases;
        const uint32_t width = 64 + 16 * Below(rng, 3), height = 64;
        const std::vector<uint8_t> previous = RandomPlane(rng, width * height * 2);
        const bool inter = Below(rng, 4) != 0;
        BitWriter bits;
        writer.Macroblock(bits, inter, -16, 16, -16, 16, 12);
        const std::vector<uint16_t> words = bits.Words();
        const int32_t quantiser = static_cast<int32_t>(Below(rng, 16));
        std::vector<uint8_t> original(width * height * 2, 0xcd), ours = original;
        const uint32_t place = (24 * width + 16 + 2 * Below(rng, 4)) * 2; // room for any vector around it
        start(words.data(), inter, quantiser);
        decoder->StartPicture(words.data(), inter, quantiser);
        decode(previous.data() + place, original.data() + place, width);
        decoder->DecodeMacroblock(previous.data() + place, ours.data() + place, width);
        if (!Same(ctx, "plane", original.data(), ours.data(), original.size(), round)) return;
        CompareBits(ctx, *decoder, words.data(), round);
    }
}

// ---- Colours ----

namespace {

constexpr uint32_t kLumaColours = 0x10ffff8, kBlueDifference = 0x11001f8, kRedDifference = 0x11003f8;
constexpr uint32_t kRed = 0x11005f8, kGreen = 0x1100ae0, kBlue = 0x1100f18;

void FillColours(difftest::Context &ctx, uint32_t bits)
{
    ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xc5c360)(nullptr, bits);
}

} // namespace

DIFF_TEST(MadCowCodec_ColourTables, 0xc5c360)
{
    for (uint32_t bits : {16u, 32u, 24u, 0u, 8u}) {
        ++ctx.cases;
        FillColours(ctx, bits);
        ColourTables ours;
        ours.Fill(bits);
        Same(ctx, "luma", Static<uint32_t>(ctx, kLumaColours), ours.mLuma, 128, bits);
        Same(ctx, "blue difference", Static<uint32_t>(ctx, kBlueDifference), ours.mBlueDifference, 128, bits);
        Same(ctx, "red difference", Static<uint32_t>(ctx, kRedDifference), ours.mRedDifference, 128, bits);
        Same(ctx, "red", Static<uint32_t>(ctx, kRed), ours.mRed, std::size(ours.mRed), bits);
        Same(ctx, "green", Static<uint32_t>(ctx, kGreen), ours.mGreen, std::size(ours.mGreen), bits);
        Same(ctx, "blue", Static<uint32_t>(ctx, kBlue), ours.mBlue, std::size(ours.mBlue), bits);
    }
}

// The 32-bit rows have no function of their own in the original: tests/gz_madcow_player.cpp compares whole frames.
DIFF_TEST(MadCowCodec_ConvertRow16, 0xc5d3c0)
{
    const auto convert =
        ctx.Original<void(__thiscall *)(void *, const uint8_t *, uint16_t *, int32_t, uint32_t)>(0xc5d3c0);
    Rng rng(13 + fuzz::SeedOffset());
    FillColours(ctx, 16);
    ColourTables ours;
    ours.Fill(16);
    for (uint32_t round = 0; round < 800; ++round) {
        ++ctx.cases;
        constexpr int32_t kCounts[] = {0, -2, 2, 3, 8, 40};
        const int32_t pairs = kCounts[Below(rng, 6)];
        const std::vector<uint8_t> source = RandomPlane(rng, 40 * 4);
        uint16_t a[84], b[84];
        std::fill_n(a, 84, uint16_t{0x5a5a});
        std::fill_n(b, 84, uint16_t{0x5a5a});
        const uint32_t row = Below(rng, 9);
        convert(nullptr, source.data(), a, pairs, row);
        ours.ConvertRow16(source.data(), b, pairs, row);
        Same(ctx, "pixels", a, b, 84, round);
    }
}

// ---- Sound ----

namespace {

// A sample ring built and destroyed by the side's own constructor and destructor.
struct RingPair {
    explicit RingPair(difftest::Context &context) : ctx(context)
    {
        std::memset(original, 0xcd, sizeof original);
        std::memset(mine, 0xcd, sizeof mine);
        ctx.Original<void *(__thiscall *)(void *)>(0xc603c0)(original);
        new (mine) SampleRing;
    }
    ~RingPair()
    {
        ctx.Original<void(__thiscall *)(void *)>(0xc60400)(original);
        Ours().~SampleRing();
    }
    SampleRing &Original() { return *std::launder(reinterpret_cast<SampleRing *>(original)); }
    SampleRing &Ours() { return *std::launder(reinterpret_cast<SampleRing *>(mine)); }

    bool Reset()
    {
        const bool a = ctx.Original<bool(__thiscall *)(void *)>(0xc609f0)(original), b = Ours().Reset();
        return a && b;
    }

    // The positions, the history and (`samples`) what the ring holds.
    void Compare(uint32_t round, bool samples)
    {
        const SampleRing &a = Original(), &b = Ours();
        const int32_t places[][2] = {{Place(a, a.mRead), Place(b, b.mRead)},
                                     {Place(a, a.mWrite), Place(b, b.mWrite)},
                                     {static_cast<int32_t>(a.mSamples.size()), static_cast<int32_t>(b.mSamples.size())},
                                     {static_cast<int32_t>(a.mUnidentified1c), static_cast<int32_t>(b.mUnidentified1c)},
                                     {a.mLock.mBlock->lockCount, b.mLock.mBlock->lockCount}};
        for (const auto &[left, right] : places)
            if (left != right) ctx.Fail("round %u: field %d: original %d ours %d", round, static_cast<int>(&left - places[0]) / 2, left, right);
        Same(ctx, "history", &a.mHistory[0].odd, &b.mHistory[0].odd, 4, round);
        if (samples && a.mSamples != b.mSamples) ctx.Fail("round %u: the samples differ", round);
    }

    difftest::Context &ctx;
    alignas(SampleRing) uint8_t original[sizeof(SampleRing)];
    alignas(SampleRing) uint8_t mine[sizeof(SampleRing)];

private:
    static int32_t Place(const SampleRing &ring, const int16_t *at)
    {
        return at ? static_cast<int32_t>(at - ring.mSamples.data()) : -1;
    }
};

} // namespace

DIFF_TEST(MadCowCodec_RingConstruct, 0xc603c0)
{
    ++ctx.cases;
    RingPair ring(ctx);
    ring.Compare(0, true);
    if (!vtpair::Same(*reinterpret_cast<uint32_t *>(ring.original + 0x14), *reinterpret_cast<uint32_t *>(ring.mine + 0x14)))
        ctx.Fail("the locks' tables differ");
}

DIFF_TEST(MadCowCodec_RingDestroy, 0xc60400)
{
    for (bool filled : {false, true}) {
        ++ctx.cases;
        RingPair ring(ctx);
        if (filled) ring.Reset();
    }
}

DIFF_TEST(MadCowCodec_RingReset, 0xc609f0)
{
    Rng rng(14 + fuzz::SeedOffset());
    RingPair ring(ctx);
    const auto decode = ctx.Original<bool(__thiscall *)(void *, const uint8_t *, uint32_t)>(0xc60490);
    for (uint32_t round = 0; round < 4; ++round) {
        ++ctx.cases;
        if (round == 3) // a larger ring keeps its size
            for (SampleRing *side : {&ring.Original(), &ring.Ours()}) side->mSamples.resize(SampleRing::kSamples + 100);
        if (!ring.Reset()) ctx.Fail("round %u: false", round);
        ring.Compare(round, true);
        const std::vector<uint8_t> data = AdpcmBlocks(rng, 20, true);
        decode(ring.original, data.data(), 20);
        ring.Ours().DecodeMono(data.data(), 20);
    }
}

namespace {

// Random decoding and taking, so that the ring wraps and fills up. `stereo`, `mono`: how often of 8.
void PlayRing(difftest::Context &ctx, uint32_t seed, uint32_t rounds, uint32_t stereo, uint32_t mono, uint32_t mostTaken)
{
    const auto held = ctx.Original<uint32_t(__thiscall *)(void *)>(0xc60460);
    const auto take = ctx.Original<uint32_t(__thiscall *)(void *, void *, uint32_t)>(0xc60920);
    const auto decodeMono = ctx.Original<bool(__thiscall *)(void *, const uint8_t *, uint32_t)>(0xc60490);
    const auto decodeStereo = ctx.Original<bool(__thiscall *)(void *, const uint8_t *, const uint8_t *, uint32_t)>(0xc60610);
    Rng rng(seed + fuzz::SeedOffset());
    RingPair ring(ctx);
    ring.Reset();
    uint32_t full = 0, wrapped = 0;
    for (uint32_t round = 0; round < rounds; ++round) {
        ++ctx.cases;
        const uint32_t action = Below(rng, 8);
        if (action < stereo + mono) {
            const uint32_t blocks = Below(rng, 8) == 0 ? 0 : 1 + Below(rng, 600);
            const bool loud = Below(rng, 2) != 0;
            const std::vector<uint8_t> left = AdpcmBlocks(rng, blocks, loud), right = AdpcmBlocks(rng, blocks, !loud);
            bool a, b;
            if (action < stereo) {
                a = decodeStereo(ring.original, left.data(), right.data(), blocks);
                b = ring.Ours().DecodeStereo(left.data(), right.data(), blocks);
            } else {
                a = decodeMono(ring.original, left.data(), blocks);
                b = ring.Ours().DecodeMono(left.data(), blocks);
            }
            if (a != b) ctx.Fail("round %u: decoded: original %d ours %d", round, a, b);
            full += !b;
        } else {
            const uint32_t bytes = Below(rng, 6) == 0 ? Below(rng, 8) : Below(rng, mostTaken); // odd ones too
            std::vector<uint8_t> a(bytes + 8, 0x5a), b(bytes + 8, 0x5a);
            wrapped += ring.Ours().mWrite < ring.Ours().mRead;
            const uint32_t left = take(ring.original, a.data(), bytes), right = ring.Ours().Take(b.data(), bytes);
            if (left != right) ctx.Fail("round %u: taken: original %u ours %u", round, left, right);
            if (a != b) ctx.Fail("round %u: the samples taken differ", round);
        }
        const uint32_t a = held(ring.original), b = ring.Ours().Held();
        if (a != b) ctx.Fail("round %u: held: original %u ours %u", round, a, b);
        ring.Compare(round, round % 16 == 0);
        if (!ctx.failures.empty()) return;
    }
    if (full == 0 || wrapped == 0) ctx.Fail("weak rounds: %u full, %u wrapped", full, wrapped);
}

} // namespace

DIFF_TEST(MadCowCodec_DecodeMono, 0xc60490) { PlayRing(ctx, 15, 500, 0, 5, 30000); }
DIFF_TEST(MadCowCodec_DecodeStereo, 0xc60610) { PlayRing(ctx, 16, 500, 5, 0, 80000); }
DIFF_TEST(MadCowCodec_Take, 0xc60920) { PlayRing(ctx, 17, 500, 2, 3, 60000); }

// The ring's ends: exactly to the end, exactly around, one byte short of a sample.
DIFF_TEST(MadCowCodec_Held, 0xc60460)
{
    const auto held = ctx.Original<uint32_t(__thiscall *)(void *)>(0xc60460);
    const auto take = ctx.Original<uint32_t(__thiscall *)(void *, void *, uint32_t)>(0xc60920);
    constexpr uint32_t kEnd = SampleRing::kSamples;
    constexpr uint32_t kPlaces[] = {0, 1, 2, kEnd - 2, kEnd - 1};
    RingPair ring(ctx);
    ring.Reset();
    Rng rng(18 + fuzz::SeedOffset());
    for (uint32_t i = 0; i < kEnd; ++i)
        ring.Original().mSamples[i] = ring.Ours().mSamples[i] = static_cast<int16_t>(rng());
    std::vector<uint8_t> a(kEnd * 2 + 8), b(kEnd * 2 + 8);
    for (uint32_t read : kPlaces)
        for (uint32_t write : kPlaces) {
            const uint32_t waiting = (write + kEnd - read) % kEnd * 2, toEnd = (kEnd - read) * 2;
            for (uint32_t bytes : {0u, 1u, waiting, waiting + 1, waiting - 1, toEnd, toEnd + 1, toEnd - 1, toEnd + 2}) {
                if (bytes > kEnd * 2) continue;
                ++ctx.cases;
                for (SampleRing *side : {&ring.Original(), &ring.Ours()}) {
                    side->mRead = side->mSamples.data() + read;
                    side->mWrite = side->mSamples.data() + write;
                }
                const uint32_t round = read * 10 + write;
                if (held(ring.original) != waiting / 2 || ring.Ours().Held() != waiting / 2)
                    ctx.Fail("from %u to %u: held %u, %u", read, write, held(ring.original), ring.Ours().Held());
                const uint32_t left = take(ring.original, a.data(), bytes), right = ring.Ours().Take(b.data(), bytes);
                if (left != right || std::memcmp(a.data(), b.data(), left) != 0)
                    ctx.Fail("from %u to %u, %u bytes: original %u ours %u", read, write, bytes, left, right);
                ring.Compare(round, false);
            }
        }
}
