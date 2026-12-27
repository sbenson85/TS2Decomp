// Differential tests for the Speex codec (lane 261226zu, src/audio/cGZSpeexCodec.h): cGZSpeexCodec (factory 0xb1681a, vtables
// 0xe80520 and 0xe80568).
//
// Each side's codec comes from the class's factory and is driven through its own vtables with the same random calls, up to the
// Release that deletes it, over a record that logs what is asked of it and may fail. Each side has its own library: the
// original's the one in the image, ours ts2speex. Compared, to the bit: the results, the encoded bytes, the decoded samples, the
// record's calls, the object's members, and the blocks left on the heap (but for those the original leaks, 0xb16921, 0xb16aa8).
//
// Narrowed:
// 0xb16a1b: no header has a smaller frame than its mode's (the original's library writes past the buffer). SpeexCodec_SmallFrame
//   checks ours alone.
// 0xb16adc: a codec isn't given a sound to encode while it decodes, or the other way around (the original's two halves share a
//   buffer, of which it then loses one and frees the other twice, and the size of a frame). SpeexCodec_BothHalves checks ours alone.
// 0xb16b36: the processor has SSE, as the game's own code needs it (0xb16fba). Only that level is compared.
#include "gz_snd_sources_fx.h"

#include "audio/cGZSpeexCodec.h"

#include <cmath>
#include <cstdlib>

namespace {

const vtpair::Entry kPairs[] = {
    {"cGZSpeexCodec", cGZSpeexCodec::kVTable, &OwnTable<cGZSpeexCodec>},
    {"cGZSpeexCodec+4", cGZSpeexCodec::kDataSourceVTable, &OwnTable<cGZSpeexCodec, 1>},
};
REGISTER_VT_PAIRS(kPairs);

using Bytes = std::vector<uint8_t>;
using Samples = std::vector<int16_t>;

// The library's requests (speex.h).
enum Request { kGetFrameSize = 3, kSetQuality = 4, kSetVbr = 12, kGetVbr = 13, kSetVbrQuality = 14, kGetVbrQuality = 15,
               kSetComplexity = 16, kGetComplexity = 17, kGetBitRate = 19, kSetVad = 30, kSetAbr = 32, kSetDtx = 34, kGetVad = 31, kGetAbr = 33, kGetDtx = 35, kGetRate = 25 };

// A record in memory, to write a sound to or read it from. Its streams call the raw read and write.
class Tape : public cTSAudioResourceMemorySerialRecord {
public:
    explicit Tape(Bytes bytes = {}, uint32_t failAt = 0) : cTSAudioResourceMemorySerialRecord(nullptr), mBytes(std::move(bytes)), mFailAt(failAt)
    {
        AddRef(); // the test's
    }
    bool QueryInterface(uint32_t iid, void **out) override
    {
        return (mHasStreams || iid != 0x051b11bd) && cTSAudioResourceMemorySerialRecord::QueryInterface(iid, out);
    }
    bool GetFieldVoid(void *out, uint32_t size) override
    {
        Log({0x27, size, mAt});
        if (++mCalls == mFailAt || size > mBytes.size() - mAt) return false;
        if (size) std::memcpy(out, mBytes.data() + mAt, size);
        mAt += size;
        return true;
    }
    bool SetFieldVoid(const void *data, uint32_t size) override
    {
        Log({0x51, size});
        if (++mCalls == mFailAt) return false;
        const uint8_t *const bytes = static_cast<const uint8_t *>(data);
        mBytes.insert(mBytes.end(), bytes, bytes + size);
        return true;
    }
    bool SeekAbsolute(uint32_t position) override
    {
        Log({0x55, position});
        mAt = position;
        return true;
    }
    bool Close() override
    {
        Log({0x106});
        return true;
    }
    Bytes mBytes;
    bool mHasStreams = true;

private:
    uint32_t mFailAt, mCalls = 0, mAt = 0;
};

cIGZIStream *InputOf(Tape &tape)
{
    void *stream = nullptr;
    tape.QueryInterface(0x051b11bd, &stream);
    tape.Release();
    return static_cast<cIGZIStream *>(stream);
}

// The library's warnings of damaged frames and unknown requests, which the image can't print here.
int __cdecl StandPrint(void *, const char *, ...) { return 0; }
struct Quiet {
    shape::CodePatch print{0x46f6a0, shape::CodeOf(&StandPrint)}; // fprintf
    Quiet() { std::fprintf(stderr, "speex:\n"); } // ours prints: the stream's buffer isn't the codec's
};

// The same random numbers for the library on both sides.
void SeedLibrary(uint32_t seed)
{
    if (gOurs) std::srand(seed);
    else gContext->Original<void(__cdecl *)(unsigned)>(0x83c92b)(seed);
}

cIGZSpeexCodec *MakeCodec()
{
    cGZSpeexCodec *const codec = Make(0xb1681a, &cGZSpeexCodec::Create);
    codec->AddRef();
    return codec;
}

constexpr uint32_t kRates[3] = {8000, 16000, 32000}, kFrameSizes[3] = {160, 320, 640};

// Something like speech: a few harmonics that swell and glide, noise, silence, and now and then too loud.
Samples MakeSound(uint32_t mode, uint32_t count)
{
    Samples samples(count);
    double phase = 0, pitch = 80 + Roll(300), volume = 0;
    double target = 3000;
    const uint32_t kind = Roll(8);
    for (uint32_t i = 0; i < count; ++i) {
        if (i % 1000 == 0) {
            target = Roll(4) == 0 ? 0 : 200 + Roll(kind == 0 ? 60000 : 8000);
            pitch = pitch * (90 + Roll(21)) / 100;
        }
        volume += (target - volume) * 0.01;
        phase += pitch * 2 * 3.14159265358979 / kRates[mode];
        double value = 0;
        for (int harmonic = 1; harmonic <= 9; harmonic += 1 + int(kind & 1)) value += std::sin(phase * harmonic) / harmonic;
        if (kind >= 5) value = value * 0.3 + (double(Roll(2001)) - 1000) / 1000;
        samples[i] = int16_t(std::max(-32768.0, std::min(32767.0, value * volume)));
    }
    return samples;
}

void SetOptions(cIGZSpeexCodec *codec)
{
    const auto set = [&](Request request, int32_t value) { Log({codec->SetEncoderOption(request, value)}); };
    if (Roll(2)) set(kSetQuality, int32_t(Roll(11)));
    if (Roll(3) == 0) set(kSetComplexity, int32_t(1 + Roll(10)));
    if (Roll(4) == 0) {
        set(kSetVbr, 1);
        Log({codec->SetEncoderOption(kSetVbrQuality, float(Roll(101)) / 10)});
    }
    if (Roll(8) == 0) set(kSetAbr, int32_t(8000 + Roll(16000)));
    if (Roll(6) == 0) set(kSetVad, 1);
    if (Roll(6) == 0) set(kSetDtx, 1);
}

void Append(Bytes &bytes, const void *data, size_t size)
{
    const uint8_t *const from = static_cast<const uint8_t *>(data);
    bytes.insert(bytes.end(), from, from + size);
}

// A whole sound, encoded by this side.
Bytes Encode(uint32_t mode, const Samples &samples)
{
    Tape tape;
    cIGZSpeexCodec *const codec = MakeCodec();
    codec->StartEncoding(tape.GetOStream(0), int32_t(mode), uint32_t(samples.size() * 2));
    SetOptions(codec);
    codec->Encode(tape.GetOStream(0), samples.data(), uint32_t(samples.size()));
    codec->StopEncoding(tape.GetOStream(0));
    codec->Release();
    return std::move(tape.mBytes);
}

constexpr uint32_t kHeaderSize = 15;

uint32_t gDamaged; // sounds, counted by the original's side
void SetHeader(Bytes &bytes, uint32_t offset, uint32_t value, uint32_t size)
{
    std::memcpy(bytes.data() + offset, &value, size);
}
// A sound to decode, which may be cut off or damaged.
Bytes MakeTape(uint32_t mode)
{
    Bytes bytes = Encode(mode, MakeSound(mode, Roll(10 * kFrameSizes[mode])));
    switch (Roll(12)) {
    case 0: bytes.resize(Roll(kHeaderSize + 1)); break;
    case 1: bytes.resize(Roll(uint32_t(bytes.size()))); break;
    case 2: bytes[Roll(5)] ^= uint8_t(1 << Roll(8)); break;             // the magic or the version
    case 3: SetHeader(bytes, 13, kFrameSizes[mode] + Roll(300), 2); break; // more samples than the library's
    case 4:                                                               // no mode: the codec's last one
        SetHeader(bytes, 9, Roll(2) ? 3 : 0xffffffff, 4);
        SetHeader(bytes, 13, 640, 2);
        break;
    case 5: case 6: case 7:
        for (uint32_t i = 0; i < 8 && bytes.size() > kHeaderSize; ++i) bytes[kHeaderSize + Roll(uint32_t(bytes.size()) - kHeaderSize)] ^= uint8_t(1 << Roll(8));
        gDamaged += !gOurs;
        break;
    }
    return bytes;
}

// ---- the object ----

void LogCodec(const void *codec)
{
    const auto word = [&](uint32_t offset) { return static_cast<const uint32_t *>(codec)[offset / 4]; };
    Log({vtpair::IsTableOf(word(0), SideNow(), cGZSpeexCodec::kVTable), vtpair::IsTableOf(word(4), SideNow(), cGZSpeexCodec::kDataSourceVTable)});
    Log({word(8), uint32_t(reinterpret_cast<const int32_t *>(word(0x30))[3])});                     // the mode
    for (uint32_t offset = 0x10; offset < 0x30; offset += 4) Log({word(offset)});                   // SpeexBits, but for the buffer
    for (const uint32_t pointer : {0x34, 0x4c, 0x7c, 0x80}) Log({uint32_t(word(pointer) != 0)});    // what it has
    for (const uint32_t vector : {0x40, 0x5c, 0x68}) Log({word(vector + 4) - word(vector), word(vector + 8) - word(vector)});
    for (const uint32_t flag : {0x38, 0x50, 0x84}) Log({word(flag) & 0xff});
    for (const uint32_t number : {0x3c, 0x54, 0x58, 0x74, 0x78, 0x88, 0x8c, 0x90, 0x94, 0x98}) Log({word(number)});
    Log({word(0x9c) & 0xffff});
}
uint32_t ModeOf(const void *codec) { return reinterpret_cast<const uint32_t *>(static_cast<const uint32_t *>(codec)[0x30 / 4])[3]; }

// The original loses a state for each of the mode's bands, and the bits' buffer.
void ExpectLeak(const void *codec)
{
    if (!gOurs) gLeaks += int(ModeOf(codec)) + 2;
}

// The codec's settings, all that the library has.
void LogOptions(cIGZSpeexCodec *codec)
{
    for (const int request : {kGetFrameSize, kGetVbr, kGetComplexity, kGetBitRate, kGetVad, kGetAbr, kGetDtx, kGetRate}) {
        int32_t value = 0x5e5e;
        Log({codec->GetEncoderOption(request, &value), uint32_t(value)});
    }
    if (ModeOf(codec) != cIGZSpeexCodec::kNarrowband) return; // only this mode can tell its variable quality
    float quality = 0.5f;
    Log({codec->GetEncoderOption(kGetVbrQuality, &quality), Bits(quality)});
}

} // namespace

DIFF_TEST(SpeexCodec_SimdLevel, 0xb16b36)
{
    // Also: 0xb16899.
    const Cell<uint32_t> level(0x10fad10);
    *level.at = 0x5e5e;
    ctx.Original<void(__cdecl *)()>(0xb16b36)();
    const uint32_t ours = cGZSpeexCodec::FindSimdLevel();
    if (*level.at != ours) ctx.Fail("level %u, ours %u", *level.at, ours);
    ++ctx.cases;
}

DIFF_TEST(SpeexCodec_Encode, 0xb16a69)
{
    // Also reached: 0xb1681a, 0xb16899, 0xb16921, 0xb16965, 0xb16af9, 0xb16be2, 0xb16f22, 0xb16f55, 0xb16f80, 0xb16fd9, 0xb17080.
    const Quiet quiet;
    uint32_t started[3] = {}, failed = 0, restarted = 0, abandoned = 0;
    CompareSides(ctx, 300, [&](uint32_t seed) {
        SeedLibrary(seed);
        cIGZSpeexCodec *const codec = MakeCodec();
        LogCodec(codec);
        bool hasLost = false; // an encoder whose header wasn't written
        for (uint32_t sounds = 1 + Roll(3); sounds != 0; --sounds) {
            Tape tape({}, Roll(4) == 0 ? 1 + Roll(20) : 0);
            cIGZOStream *const out = tape.GetOStream(0);
            const int32_t mode = Roll(8) ? int32_t(Roll(3)) : Roll(2) ? 3 : -1;
            if (hasLost) {
                ExpectLeak(codec);
                restarted += !gOurs;
            } else {
                float quality = 3; // it has no encoder
                Log({codec->SetEncoderOption(kSetQuality, 3), codec->SetEncoderOption(kSetVbrQuality, quality)});
                Log({codec->GetEncoderOption(kGetVbrQuality, &quality), Bits(quality), codec->StopEncoding(out)});
                int16_t sample = 1;
                Log({codec->Encode(out, &sample, 1)});
                LogOptions(codec);
            }
            const bool isStarted = codec->StartEncoding(out, mode, gRng());
            Log({isStarted});
            LogCodec(codec);
            hasLost = !isStarted;
            LogOptions(codec);
            if (!isStarted) {
                failed += !gOurs;
                continue;
            }
            started[ModeOf(codec)] += !gOurs;
            if (Roll(4) == 0) Log({codec->StartEncoding(out, 0, 5)}); // it is encoding
            SetOptions(codec);
            LogOptions(codec);
            const uint32_t frame = kFrameSizes[ModeOf(codec)];
            const Samples sound = MakeSound(ModeOf(codec), Roll(12 * frame));
            for (uint32_t at = 0; at < sound.size();) {
                const uint32_t left = uint32_t(sound.size()) - at;
                const uint32_t count = std::min(left, Roll(6) == 0 ? frame : Roll(2 * frame));
                Log({codec->Encode(out, sound.data() + at, count)});
                at += count;
                LogCodec(codec);
                if (Roll(12) == 0) SetOptions(codec);
            }
            if (sounds == 1 && Roll(4) == 0) { // deleted as it is
                ExpectLeak(codec);
                abandoned += !gOurs;
            } else {
                Log({codec->StopEncoding(out)});
            }
            LogCodec(codec);
            LogBytes(tape.mBytes.data(), tape.mBytes.size());
        }
        if (hasLost) ExpectLeak(codec);
        Log({codec->Release()});
    });
    for (const uint32_t count : started) fuzz::RequireOccurred(ctx, "a sound of each mode", count);
    fuzz::RequireOccurred(ctx, "a header that wasn't written", failed);
    fuzz::RequireOccurred(ctx, "another sound after it", restarted);
    fuzz::RequireOccurred(ctx, "a codec deleted while it encodes", abandoned);
}

DIFF_TEST(SpeexCodec_Decode, 0xb169e5)
{
    // Also reached: 0xb16a3b, 0xb16d4a, 0xb16db9, 0xb16e42.
    const Quiet quiet;
    uint32_t decoded[3] = {}, refused = 0, abandoned = 0;
    gDamaged = 0;
    CompareSides(ctx, 500, [&](uint32_t seed) {
        std::vector<Bytes> tapes(1 + Roll(3));
        for (Bytes &bytes : tapes) bytes = MakeTape(Roll(3));
        gLog.clear();
        SeedLibrary(seed);
        cIGZSpeexCodec *const codec = MakeCodec();
        for (const Bytes &bytes : tapes) {
            Tape tape(bytes, Roll(8) ? 0 : 1 + Roll(20));
            cIGZIStream *const in = InputOf(tape);
            Samples out(3000, 0x3333);
            uint32_t count = 10;
            Log({codec->Decode(in, out.data(), &count), count, codec->StopDecoding()}); // there is nothing yet
            const bool isStarted = codec->StartDecoding(in);
            Log({isStarted, codec->GetSamplesSize()});
            LogCodec(codec);
            if (!isStarted) {
                refused += !gOurs;
                continue;
            }
            if (Roll(4) == 0) Log({codec->StartDecoding(in)}); // which reads nothing
            for (uint32_t calls = Roll(12); calls != 0; --calls) {
                count = Roll(6) == 0 ? 0 : Roll(3) == 0 ? Roll(3000) : Roll(400);
                std::fill(out.begin(), out.end(), int16_t(0x3333));
                const bool answer = codec->Decode(in, out.data(), &count);
                Log({answer, count});
                LogBytes(out.data(), out.size() * 2);
                LogCodec(codec);
                if (!gOurs) decoded[ModeOf(codec)] += count;
            }
            if (&bytes == &tapes.back() && Roll(4) == 0) { // deleted as it is
                ExpectLeak(codec);
                abandoned += !gOurs;
                continue;
            }
            Log({codec->StopDecoding(), codec->StopDecoding()});
            LogCodec(codec);
        }
        Log({codec->Release()});
    });
    for (const uint32_t count : decoded) fuzz::RequireOccurred(ctx, "samples of each mode", count);
    fuzz::RequireOccurred(ctx, "a header that was refused", refused);
    fuzz::RequireOccurred(ctx, "damaged frames", gDamaged);
    fuzz::RequireOccurred(ctx, "a codec deleted while it decodes", abandoned);
}

DIFF_TEST(SpeexSource_Run, 0xb16c0b)
{
    // Also reached: 0xb16987, 0xb169b0, 0xb16bcd, 0xb16c04, 0xb16d02 (from the source through 0xb16d42), 0xb16eeb, 0xb16f22 (through
    // 0xb16f37), 0xb16f3f.
    const Quiet quiet;
    uint32_t bytesRead = 0, supported = 0, unsupported = 0, abandoned = 0, rates[3] = {};
    CompareSides(ctx, 500, [&](uint32_t seed) {
        std::vector<Tape *> tapes(3);
        for (Tape *&tape : tapes) {
            tape = new Tape(MakeTape(Roll(3)), Roll(8) ? 0 : 1 + Roll(20));
            tape->mHasStreams = Roll(12) != 0;
        }
        gLog.clear();
        SeedLibrary(seed);
        cIGZSpeexCodec *const codec = MakeCodec();
        LogQueries(codec, {1, 0x3afd825f, 0x4d4df5aa, 0x3afd825e, 0});
        void *found = nullptr;
        codec->QueryInterface(gzsnd::cIGZSndDataSource::kIid, &found);
        gzsnd::cIGZSndDataSource *const source = static_cast<gzsnd::cIGZSndDataSource *>(found);
        const auto state = [&](uint32_t offset) { return static_cast<const uint8_t *>(static_cast<const void *>(codec))[offset]; };
        Log({codec->Init(), codec->Shutdown()});
        if (Roll(8)) source->SetStream(tapes[0]);
        Bytes out(6000);
        for (uint32_t operations = 5 + Roll(20); operations != 0; --operations) {
            const uint32_t operation = Roll(18);
            Log({0xffff0000 | operation, source->IsOpen()});
            switch (operation) {
            case 0: case 1: {
                const bool answer = operation ? source->Open() : source->Rewind();
                Log({answer});
                if (answer && !gOurs) ++rates[ModeOf(codec)];
                break;
            }
            case 2: case 3: {
                const bool answer = source->IsSupported();
                Log({answer});
                if (!gOurs) ++(answer ? supported : unsupported);
                break;
            }
            case 4: case 5: case 6: case 7: case 8: case 9: {
                const uint32_t size = Roll(3) ? Roll(700) : Roll(uint32_t(out.size()));
                std::fill(out.begin(), out.end(), uint8_t(0x33));
                const uint32_t read = source->Read(out.data(), size);
                if (!gOurs) bytesRead += read;
                Log({read});
                LogBytes(out.data(), out.size());
                break;
            }
            case 10: Log({source->Close()}); break;
            case 11: source->SetStream(Roll(4) ? tapes[Roll(uint32_t(tapes.size()))] : nullptr); break;
            case 12: if (Roll(2)) Log({source->SetSupported(Roll(2) != 0)}); break;
            case 13: { // behind the source's back
                Tape &tape = *tapes[Roll(uint32_t(tapes.size()))];
                const bool isStarting = Roll(2) != 0 && tape.mHasStreams;
                Log({isStarting ? codec->StartDecoding(InputOf(tape)) : codec->StopDecoding()});
                break;
            }
            case 14: {
                cRZString name("before");
                Log({source->SetFileName("a name"), source->GetFileName(&name), Hash(name.mString.c_str())});
                break;
            }
            case 15: Log({source->GetPosition(), source->SetPosition(Roll(100))}); break;
            case 16: LogQueries(source, {1, 0x3afd825f, 0x4d4df5aa, 0x3afd825e, 0}); break;
            default: Log({source->GetDataSize(), P(source->GetFormat()) - P(codec), source->AddRef(), source->Release()}); break;
            }
            LogCodec(codec);
        }
        if (state(0x50)) {
            ExpectLeak(codec);
            abandoned += !gOurs;
        }
        Log({source->Release(), codec->Release()});
        for (Tape *const tape : tapes) Log({tape->Release()}); // the last reference
    });
    fuzz::RequireOccurred(ctx, "samples were read", bytesRead);
    fuzz::RequireOccurred(ctx, "a sound was supported", supported);
    fuzz::RequireOccurred(ctx, "a sound wasn't supported", unsupported);
    fuzz::RequireOccurred(ctx, "a source deleted while it is open", abandoned);
    for (const uint32_t count : rates) fuzz::RequireOccurred(ctx, "a source of each mode", count);
}

// Ours only: an encoder and a decoder in one codec, which share the bits and the size of a frame. In every order they end in, the
// decoded samples and the encoded bytes are those of a codec with only one of them, and nothing is freed twice or left.
DIFF_TEST(SpeexCodec_BothHalves, 0xb16a3b)
{
    gOurs = true;
    gContext = &ctx;
    const auto encode = [&](cIGZSpeexCodec *codec, Tape &tape, const Samples &sound) {
        SeedLibrary(1);
        if (!codec->Encode(tape.GetOStream(0), sound.data(), uint32_t(sound.size())) || !codec->StopEncoding(tape.GetOStream(0))) ctx.Fail("not encoded");
    };
    const auto decode = [&](cIGZSpeexCodec *codec, Tape &tape, uint32_t size) {
        SeedLibrary(1);
        Samples out(size);
        uint32_t count = size;
        if (!codec->Decode(InputOf(tape), out.data(), &count) || count != size) ctx.Fail("not decoded: %u of %u", count, size);
        return out;
    };
    enum End { kDeleted, kEncoderFirst, kDecoderFirst, kDecoderFirstThenDeleted, kEnds };
    for (uint32_t variant = 0; variant < 3 * 3 * 2 * kEnds; ++variant) {
        const uint32_t decoderMode = variant % 3, encoderMode = variant / 3 % 3, end = variant / 18;
        const bool isDecoderFirst = variant / 9 % 2 == 0;
        ctx.Mark("a variant");
        Words().swap(gLog);
        const difftest::AllocationCounter counter;
        {
            constexpr uint32_t kFrames = 4;
            gRng.seed(variant + 1);
            const Samples sound = MakeSound(encoderMode, kFrames * kFrameSizes[encoderMode] - 7);
            const Bytes bytes = Encode(decoderMode, MakeSound(decoderMode, kFrames * kFrameSizes[decoderMode]));

            Tape alone(bytes), aloneEncoded;
            cIGZSpeexCodec *codec = MakeCodec();
            codec->StartDecoding(InputOf(alone));
            const Samples whole = decode(codec, alone, kFrames * kFrameSizes[decoderMode]);
            codec->Release();
            codec = MakeCodec();
            codec->StartEncoding(aloneEncoded.GetOStream(0), int32_t(encoderMode), 5);
            encode(codec, aloneEncoded, sound);
            codec->Release();

            Tape in(bytes), encoded;
            codec = MakeCodec();
            if (isDecoderFirst && !codec->StartDecoding(InputOf(in))) ctx.Fail("variant %u: no decoder", variant);
            if (!codec->StartEncoding(encoded.GetOStream(0), int32_t(encoderMode), 5)) ctx.Fail("variant %u: no encoder", variant);
            if (!isDecoderFirst && !codec->StartDecoding(InputOf(in))) ctx.Fail("variant %u: no decoder", variant);
            if (end == kEncoderFirst) codec->StopEncoding(encoded.GetOStream(0));
            if (end == kDeleted || end == kEncoderFirst) {
                // The size of a frame is the last one's to start; a decoder never gives more than its own.
                const uint32_t frame = kFrameSizes[decoderMode], given = isDecoderFirst ? std::min(frame, kFrameSizes[encoderMode]) : frame;
                const Samples part = decode(codec, in, kFrames * given);
                for (uint32_t i = 0; i < kFrames; ++i)
                    if (std::memcmp(&whole[i * frame], &part[i * given], given * 2) != 0) ctx.Fail("variant %u: frame %u differs", variant, i);
            } else {
                codec->StopDecoding();
                codec->StopDecoding();
                if (end == kDecoderFirst && isDecoderFirst) {
                    encode(codec, encoded, sound);
                    if (encoded.mBytes != aloneEncoded.mBytes) ctx.Fail("variant %u: the bytes differ", variant);
                }
            }
            codec->Release();
            Words().swap(gLog);
        }
        if (counter.Blocks() != 0) ctx.Fail("variant %u: %d blocks left", variant, int(counter.Blocks()));
        ++ctx.cases;
    }
}

// Ours only: the header says that a frame has fewer samples than the library decodes.
DIFF_TEST(SpeexCodec_SmallFrame, 0xb169e5)
{
    gOurs = true;
    gContext = &ctx;
    for (uint32_t mode = 0; mode < 3; ++mode) {
        gRng.seed(mode + 1);
        Bytes bytes = Encode(mode, MakeSound(mode, 4 * kFrameSizes[mode]));
        const uint32_t frame = kFrameSizes[mode], little = 100;
        Samples whole(4 * frame), cut(4 * little);
        for (Samples *const out : {&whole, &cut}) {
            SeedLibrary(1);
            Tape tape(bytes);
            cIGZSpeexCodec *const codec = MakeCodec();
            uint32_t count = uint32_t(out->size());
            if (!codec->StartDecoding(InputOf(tape)) || !codec->Decode(InputOf(tape), out->data(), &count)) ctx.Fail("mode %u: not decoded", mode);
            const uint32_t *const words = static_cast<const uint32_t *>(static_cast<const void *>(codec));
            if ((words[0x6c / 4] - words[0x68 / 4]) / 2 < frame) ctx.Fail("mode %u: no room for a frame", mode);
            codec->Release();
            SetHeader(bytes, 13, little, 2);
        }
        for (uint32_t i = 0; i < 4; ++i)
            if (std::memcmp(&whole[i * frame], &cut[i * little], little * 2) != 0) ctx.Fail("mode %u: frame %u differs", mode, i);
        ++ctx.cases;
    }
    gLog.clear();
}
