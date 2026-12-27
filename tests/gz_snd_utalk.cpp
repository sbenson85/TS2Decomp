// Differential tests for the data source of speech (lane 261225zr): cGZSndSegmentDataSourceUTalk (constructor 0xb288ea, vtable
// 0xe814b8) with its codec, MicroTalkDecoder (0xb29c79, 0xb299c4).
//
// Each run builds one source with the original's constructor and one with ours, gives both the same stream (a real
// cTSAudioResourceMemorySerialRecord that logs what is asked of it and may fail), and drives them through their own vtables
// with the same random operations, up to the Release that deletes them. The streams are written here code by code, with
// random coefficients, pitches and pulses. Compared: the results, the samples, the stream's calls, the object's words before
// the decoder, and the blocks left on the heap.
//
// Narrowed:
// 0xb28cac: no frame is read past the end of the data (ours has zeroes there).
// 0xb29758: a source that has been closed isn't read (the original goes on in the data it freed).
// 0xb29b86: the first subframe's lag is 216 at most (the original reads what is before its history).
// 0xb28bf5: Read's size is even (the original writes one byte more).
// 0xb28a8a: opening an open source leaks its data in the original only: the count of blocks allows for it. What the second
//   Open leaves in the new data is the heap's in the original, so the source isn't read any more.
// 0xb28a5b, 0xb28a3d: Lock is called with streams that have been read to their end only (it fails).
//   GZSndUTalk_Unusual checks the rest of these with ours alone.
#include "gz_snd_sources_fx.h"

#include "audio/cGZSndSegmentDataSourceUTalk.h"

namespace {

const vtpair::Entry kPairs[] = {
    {"cGZSndSegmentDataSourceUTalk", cGZSndSegmentDataSourceUTalk::kVTable, &OwnTable<cGZSndSegmentDataSourceUTalk>},
};
REGISTER_VT_PAIRS(kPairs);

using Bytes = std::vector<uint8_t>;

class BitWriter {
public:
    void Write(uint32_t bits, uint32_t count)
    {
        for (; count != 0; --count, bits >>= 1, ++mCount) {
            if (mCount % 8 == 0) mBytes.push_back(0);
            mBytes.back() |= uint8_t((bits & 1) << mCount % 8);
        }
    }
    Bytes mBytes;
    uint32_t mCount = 0;
};

// The pulses' codes: how many bits, how often a random one is this, and whether the codes for loud pulses come next.
struct Code {
    uint8_t bits, length;
    enum { kPulse, kZeroes, kLarge } kind;
    bool loud;
};
constexpr Code kQuiet[] = {
    {0x00, 2, Code::kPulse, false}, {0x02, 2, Code::kPulse, false}, {0x01, 2, Code::kPulse, false}, {0x03, 4, Code::kPulse, true},
    {0x0b, 4, Code::kPulse, true},  {0x07, 5, Code::kPulse, true},  {0x17, 5, Code::kPulse, true},  {0x0f, 6, Code::kPulse, true},
    {0x2f, 6, Code::kPulse, true},  {0x1f, 7, Code::kPulse, true},  {0x5f, 7, Code::kPulse, true},  {0x3f, 8, Code::kPulse, true},
    {0xbf, 8, Code::kPulse, true},  {0x7f, 8, Code::kLarge, true},  {0xff, 8, Code::kZeroes, false},
};
constexpr Code kLoud[] = {
    {0x00, 2, Code::kPulse, false}, {0x02, 3, Code::kPulse, false}, {0x06, 3, Code::kPulse, false}, {0x01, 3, Code::kPulse, true},
    {0x05, 3, Code::kPulse, true},  {0x03, 4, Code::kPulse, true},  {0x0b, 4, Code::kPulse, true},  {0x07, 5, Code::kPulse, true},
    {0x17, 5, Code::kPulse, true},  {0x0f, 6, Code::kPulse, true},  {0x2f, 6, Code::kPulse, true},  {0x1f, 7, Code::kPulse, true},
    {0x5f, 7, Code::kPulse, true},  {0x3f, 7, Code::kLarge, true},  {0x7f, 7, Code::kZeroes, false},
};

constexpr uint32_t kHeaderSize = 3 * 4 + sizeof(gzsnd::SndDataFormat);
uint32_t gPulseFrames, gNoiseFrames, gReduced;

Bytes MakeSpeech(uint32_t frames, bool quiet)
{
    BitWriter out;
    const bool reduced = Roll(2) != 0;
    const uint32_t threshold = Roll(16);
    out.Write(reduced, 1);
    out.Write(threshold, 4);
    out.Write(quiet ? Roll(4) : Roll(16), 4);
    out.Write(quiet ? Roll(20) : Roll(64), 6);
    const uint32_t step = reduced ? 2 : 1;
    gReduced += reduced;
    for (uint32_t frame = 0; frame < frames; ++frame) {
        const uint32_t first = Roll(64);
        const bool multipulse = first < 32 - threshold;
        (multipulse ? gPulseFrames : gNoiseFrames) += 1;
        out.Write(first, 6);
        for (uint32_t i = 1; i < 12; ++i) out.Write(quiet && i < 4 ? 20 + Roll(24) : gRng(), i < 4 ? 6 : 5);
        for (uint32_t subframe = 0; subframe < 4; ++subframe) {
            out.Write(subframe != 0 ? Roll(256) : Roll(8) ? Roll(217) : 216, 8); // 216: the history's first sample
            out.Write(quiet ? Roll(10) : Roll(16), 4);
            out.Write(quiet ? Roll(24) : Roll(64), 6);
            if (reduced) out.Write(Roll(4), 2);
            if (!multipulse) {
                for (uint32_t i = 0; i < 108; i += step)
                    if (Roll(2)) out.Write(1 | Roll(2) << 1, 2);
                    else out.Write(0, 1);
                continue;
            }
            bool loud = false;
            for (uint32_t i = 0; i < 108;) {
                const Code &code = (loud ? kLoud : kQuiet)[Roll(15)];
                loud = code.loud;
                out.Write(code.bits, code.length);
                uint32_t count = 1;
                if (code.kind == Code::kZeroes) {
                    const uint32_t zeroes = Roll(64); // which may be more than there is room for
                    out.Write(zeroes, 6);
                    count = zeroes + 7;
                } else if (code.kind == Code::kLarge) {
                    for (uint32_t more = Roll(5); more != 0; --more) out.Write(1, 1);
                    out.Write(0, 1);
                    out.Write(Roll(2), 1);
                }
                i += count * step;
            }
        }
    }
    out.mBytes.resize(out.mBytes.size() + 8); // the bits are read ahead
    return out.mBytes;
}

// A frame of silence but for sample `at`, which is 32768 or -32768: a gain of 128 and a pulse of 256.
Bytes MakeLoudest(uint32_t at, bool positive)
{
    BitWriter out;
    out.Write(0, 5);
    out.Write(15, 4); // the first gain: 8 * 16
    out.Write(0, 6);
    for (uint32_t i = 0; i < 12; ++i) i < 4 ? out.Write(0, 6) : out.Write(16, 5); // coefficients of 0
    for (uint32_t i = 0; i < 432; ++i) {
        if (i % 108 == 0) out.Write(0, 18); // lag, pitch and gain
        if (i != at) {
            out.Write(0, 2);
            continue;
        }
        out.Write(0x7f, 8); // a pulse of 7, and one more for each 1
        for (uint32_t more = 256 - 7; more != 0; --more) out.Write(1, 1);
        out.Write(0, 1);
        out.Write(positive, 1);
    }
    out.mBytes.resize(out.mBytes.size() + 8);
    return out.mBytes;
}

Bytes MakeStream(const Bytes &speech, uint32_t dataSize, bool good)
{
    Bytes bytes;
    const auto add = [&](const void *data, size_t size) {
        bytes.insert(bytes.end(), static_cast<const uint8_t *>(data), static_cast<const uint8_t *>(data) + size);
    };
    add(good || Roll(10) ? "UTM0" : "UTM1", 4);
    add(&dataSize, 4);
    const uint32_t formatSize = good || Roll(10) ? 0x14 : 0x10;
    add(&formatSize, 4);
    for (uint32_t i = 0; i < 0x14; ++i) bytes.push_back(uint8_t(gRng()));
    add(speech.data(), speech.size());
    if (!good && Roll(20) == 0) bytes.resize(Roll(kHeaderSize));
    return bytes;
}

void *Build()
{
    constexpr size_t kSize = sizeof(cGZSndSegmentDataSourceUTalk);
    void *const block = ::operator new(kSize);
    std::memset(block, 0, kSize); // the original's constructor leaves the decoder
    return gOurs ? ::new (block) cGZSndSegmentDataSourceUTalk
                 : gContext->Original<void *(__thiscall *)(void *)>(0xb288ea)(block);
}

void LogSource(void *source)
{
    uint32_t words[0x4c / 4];
    std::memcpy(words, source, sizeof(words));
    words[0] = vtpair::IsTableOf(words[0], SideNow(), cGZSndSegmentDataSourceUTalk::kVTable);
    for (const uint32_t pointer : {0x08, 0x24, 0x2c}) words[pointer / 4] = words[pointer / 4] != 0;
    words[0x3c / 4] &= 0xffff; // two flags
    words[0x48 / 4] &= 0xff;
    gLog.insert(gLog.end(), words, words + std::size(words));
}

} // namespace

DIFF_TEST(GZSndUTalk_Run, 0xb288ea)
{
    // Also reached: 0xb22ae2, 0xb22bf1, 0xb28941, 0xb28954, 0xb28976, 0xb289c4, 0xb289d0, 0xb289f7, 0xb28a6d, 0xb28acc, 0xb28b66,
    // 0xb28c5e, 0xb28c6e, 0xb28c88, 0xb28cc5, 0xb2972a, 0xb29774, 0xb297ce, 0xb2991f, 0xb299c4, 0xb29c79.
    const GameHeap heap; // zeroes, for the data that the stream fails to give
    uint32_t samples = 0, ends = 0;
    gPulseFrames = gNoiseFrames = gReduced = 0;
    CompareSides(ctx, 1500, [&](uint32_t) {
        void *const source = Build();
        LogSource(source);
        CallSlot<uint32_t>(source, 1);
        uint32_t framesLeft = 0;
        bool hasOpened = false;
        Stream *stream = nullptr;
        const auto setStream = [&] {
            framesLeft = 1 + Roll(6);
            const Bytes speech = MakeSpeech(framesLeft, Roll(4) != 0);
            const Bytes bytes = MakeStream(speech, Roll(5000), Roll(3) != 0);
            stream = new Stream(bytes, Roll(8) ? 0 : 1 + Roll(6));
            CallSlot<void>(source, 3, static_cast<cIGZPersistDBSerialRecord *>(stream));
        };
        const auto triedToOpen = [&](bool wasOpen, bool hadStream) {
            hasOpened |= CallSlot<bool>(source, 8);
            // Without the data it is all zeroes, whose frames have 1000 bits.
            if (hadStream && stream->HasFailed()) framesLeft = std::min(framesLeft, static_cast<uint32_t *>(source)[0x30 / 4] / 140);
            if (!wasOpen) return;
            framesLeft = 0;
            if (!gOurs) ++gLeaks;
        };
        setStream();
        std::vector<uint8_t> out(0x2000);
        for (uint32_t i = 0, operations = 4 + Roll(20); i < operations; ++i) {
            const uint32_t operation = Roll(16);
            Log({0xffff0000 | operation});
            auto *const words = static_cast<uint32_t *>(source);
            const bool isOpen = CallSlot<bool>(source, 8), hasStream = words[2] != 0;
            switch (operation) {
            case 0: case 1:
                if (isOpen && !hasStream) break;
                Log({CallSlot<bool>(source, operation ? 6 : 11)}); // Open, Rewind
                triedToOpen(isOpen, hasStream);
                break;
            case 2: case 3: case 4: case 5: case 6: case 7: {
                const uint32_t size = Roll(12) == 0 ? 0 : Roll(3) ? 2 + 2 * Roll(500) : 2 * Roll(uint32_t(out.size()) / 2);
                const uint32_t frames = (size / 2 + 431) / 432;
                const bool isFinished = static_cast<uint8_t *>(source)[0x48] != 0;
                if ((isOpen && !isFinished && frames > framesLeft) || (hasOpened && !isOpen)) break;
                framesLeft -= std::min(framesLeft, frames);
                std::fill(out.begin(), out.end(), uint8_t(0x33));
                Log({CallSlot<uint32_t>(source, 10, static_cast<void *>(out.data()), size)});
                LogBytes(out.data(), out.size());
                samples += size / 2;
                ends += !isFinished && static_cast<uint8_t *>(source)[0x48] != 0;
                break;
            }
            case 8: Log({CallSlot<bool>(source, 13)}); break;
            case 9: Log({CallSlot<bool>(source, 14, Roll(2) != 0)}); break;
            case 10: Log({CallSlot<bool>(source, 16, gRng()), CallSlot<uint32_t>(source, 15)}); break;
            case 11: {
                if (!hasStream) break;
                void *data = nullptr;
                uint32_t size = 0x5e5e;
                Log({CallSlot<bool>(source, 18, &data, &size), P(data), size});
                triedToOpen(isOpen, true);
                break;
            }
            case 12: { // Unlock, with what a Lock would have left
                words[0x24 / 4] = P(::operator new(8));
                words[0x28 / 4] = 1 + Roll(2);
                Log({CallSlot<bool>(source, 20)});
                while (CallSlot<bool>(source, 20)) Log({CallSlot<bool>(source, 19), words[0x24 / 4] != 0});
                break;
            }
            case 13:
                if (Roll(3)) break;
                Log({CallSlot<bool>(source, 7)});
                break;
            case 14:
                if (hasStream && !isOpen && Roll(3)) break;
                Log({CallSlot<bool>(source, 7)});
                setStream();
                break;
            default:
                LogQueries(source, {1, 0x3afd825f, 0x3afd825e, 0});
                Log({CallSlot<bool>(source, 4, "a name"), CallSlot<bool>(source, 5, nullptr), CallSlot<uint32_t>(source, 9)});
                Log({P(CallSlot<void *>(source, 12)) - P(source)});
                Log({CallSlot<uint32_t>(source, 1), CallSlot<uint32_t>(source, 2)});
                break;
            }
            LogSource(source);
        }
        Log({CallSlot<uint32_t>(source, 2)});
    });
    fuzz::RequireOccurred(ctx, "samples were read", samples);
    fuzz::RequireOccurred(ctx, "a sound came to its end", ends);
    fuzz::RequireOccurred(ctx, "a frame had pulses", gPulseFrames);
    fuzz::RequireOccurred(ctx, "a frame had noise", gNoiseFrames);
    fuzz::RequireOccurred(ctx, "a stream had every second pulse", gReduced);
}

// The samples next to what 16 bits hold: 32768 is the end of the sound, -32768 is a sample.
DIFF_TEST(GZSndUTalk_Limits, 0xb28b66)
{
    const GameHeap heap;
    uint32_t ends = 0, samples = 0;
    CompareSides(ctx, 40, [&](uint32_t) {
        void *const source = Build();
        CallSlot<uint32_t>(source, 1);
        const uint32_t at = Roll(432);
        const bool positive = Roll(2) != 0;
        CallSlot<void>(source, 3, static_cast<cIGZPersistDBSerialRecord *>(new Stream(MakeStream(MakeLoudest(at, positive), 864, true))));
        Log({CallSlot<bool>(source, 6)});
        std::vector<uint8_t> out(864, uint8_t(0x33));
        Log({CallSlot<uint32_t>(source, 10, static_cast<void *>(out.data()), uint32_t(out.size()))});
        LogBytes(out.data(), out.size());
        LogSource(source);
        const bool isEnd = static_cast<uint8_t *>(source)[0x48] != 0;
        const uint32_t sample = out[2 * at] | out[2 * at + 1] << 8;
        if (isEnd != positive || sample != (positive ? 0u : 0x8000u)) ctx.Fail("sample %u, positive %d: ended %d, %04x", at, positive, isEnd, sample);
        (isEnd ? ends : samples) += 1;
        Log({CallSlot<uint32_t>(source, 2)});
    });
    fuzz::RequireOccurred(ctx, "a sound came to its end", ends);
    fuzz::RequireOccurred(ctx, "the lowest sample was read", samples);
}

// Ours only: odd sizes, frames past the end, opening again, and a Lock that works.
DIFF_TEST(GZSndUTalk_Unusual, 0xb28b66)
{
    // Also: 0xb289f7, 0xb28a6d.
    gOurs = true;
    gContext = &ctx;
    for (const uint32_t seed : fuzz::Seeds(50)) {
        gRng.seed(seed);
        gLog.clear();
        const Bytes bytes = MakeStream(MakeSpeech(1, true), 100, true);
        const difftest::AllocationCounter counter;
        {
            const cRZAutoRefCount<cGZSndSegmentDataSourceUTalk> source(new cGZSndSegmentDataSourceUTalk);
            source->SetStream(new Stream(bytes));
            uint8_t odd[8] = {0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33};
            const bool opened = source->Open();
            const uint32_t read = source->Read(odd, 5);
            if (!opened || read != 4 || odd[5] != 0x33) ctx.Fail("seed %u: opened %d, %u of 5 bytes, then %02x", seed, opened, read, odd[5]);
            std::vector<uint8_t> frames(432 * 2 * 5);
            source->Read(frames.data(), uint32_t(frames.size()));
            if (!source->Open()) ctx.Fail("seed %u: not opened again", seed);
            source->Read(frames.data(), uint32_t(frames.size()));
            source->Close();
            std::fill(frames.begin(), frames.end(), uint8_t(0x33));
            const uint32_t readClosed = source->Read(frames.data(), 100);
            if (readClosed != 0 || frames[0] != 0 || frames[99] != 0 || frames[100] != 0x33) ctx.Fail("seed %u: %u bytes when closed", seed, readClosed);
        }
        {
            // A stream that starts again at its end: Lock reads it whole.
            struct Endless : Stream {
                using Stream::Stream;
                bool GetFieldVoid(void *out, uint32_t size) override
                {
                    if (GetPosition() == GetSize()) SeekAbsolute(0);
                    return Stream::GetFieldVoid(out, size);
                }
            };
            const cRZAutoRefCount<cGZSndSegmentDataSourceUTalk> source(new cGZSndSegmentDataSourceUTalk);
            source->SetStream(new Endless(bytes));
            void *data = nullptr;
            uint32_t size = 0;
            const bool locked = source->Lock(&data, &size);
            if (!locked || size != bytes.size()) ctx.Fail("seed %u: locked %d, %u bytes", seed, locked, size);
        }
        gLog = Words();
        if (counter.Blocks() != 0) ctx.Fail("seed %u: %d blocks left", seed, int(counter.Blocks()));
        ++ctx.cases;
    }
}
