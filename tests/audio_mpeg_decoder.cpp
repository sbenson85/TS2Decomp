// Tests of the MPEG audio decoder against its contract (lane 261226zn, docs/contracts/mpeg-decoder.md, section 7): CMpegBase
// (src/audio/CMpegBase.h), which minimp3 decodes for, beside the game's own library (0xc94c52, 0xc94c95, 0xc94ce8, 0xc94e29,
// 0xc94fc4), and both below cHitMp3Decoder.
//
// The streams are the ISO conformance streams in minimp3's archive (TS2_MPEG_STREAMS, where the build put it) and the MPEG
// sounds in the game copy's packages (TS2_GAME_COPY), both read at run time: nothing of them is in the repository. Edited copies
// have a frame lost, a checksum added, or random contents.
//
// Exact: the results, the headers' members, the sizes, the position, the number of samples of every call, and silence.
// Within a bound (RMS over each stream, in a 16-bit sample's steps): the samples of the frames that both decode.
//   ours to ISO's own output (the .pcm files beside the streams): the full accuracy of ISO/IEC 11172-4, 2^-15/sqrt(12) of full
//     scale, 0.29 steps, and no sample off by more than two. Measured: 0.13 at worst, and one step.
//   ours to the game's library with its floating-point synthesis filter: the limited accuracy, 2^-11/sqrt(12), 4.62 steps.
//     Measured: 0.71 at worst, two steps.
//   ours to the game's library with its MMX filter, which every PC runs: 8 steps, more than the limited accuracy, since that
//     filter isn't within it itself (6.96 at worst from ISO's output). Measured: 6.96 at worst.
//
// Narrowed (docs/contracts/mpeg-decoder.md, section 5):
// 0xc94fc4: headers with a reserved layer, bit rate or sample rate go to ours alone. 0xc94fd0 looks them up past its tables'
//   rows, and the data source refuses them before (0xb388ad).
// 0xc94ce8: of a frame of layer II, which the original leaves as the buffer was (0xc94d06), and of the samples beyond a frame that
//   is shorter than the first one, ours are silence. Damaged frames go to ours alone, and the samples of the frames after a jump
//   aren't compared: what the original makes of them (0xc9519f) is noise. Nor are, in MpegDecoder_Playing, those of the two frames
//   after a rewind, where the streams' block types don't fit together; MpegDecoder_Rewind has a stream where they do.
// 0xc94ce8: four streams aren't held to the game's samples, only to ISO's (kGameIsWrong), because the game's library is far off
//   there: it takes 7 for the mark of a band without intensity in MPEG-2 too (0xc98bf0), its band table for 24 kHz has 330 for 332
//   (0xea8d0e, read at 0xc956d2), and what is too loud for its MMX filter's 16-bit input becomes the lowest value (0xc954f3).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "audio/CMpegBase.h"
#include "audio/cHitMp3DecoderDataSource.h"

#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "game/game.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace {

// The game's library takes a frame's bytes out of four at a time (0xc95264), and drops the up to three behind the frame. Ours doesn't
// read them (MpegDecoder_BadInput).
template <typename T>
struct ReadableBehind {
    using value_type = T;
    ReadableBehind() = default;
    template <typename U>
    ReadableBehind(const ReadableBehind<U> &) {}
    T *allocate(size_t count) { return static_cast<T *>(::operator new(count * sizeof(T) + 3)); }
    void deallocate(T *memory, size_t) { ::operator delete(memory); }
    bool operator==(const ReadableBehind &) const { return true; }
};
using Bytes = std::vector<uint8_t, ReadableBehind<uint8_t>>;
using FrameInfo = cHitMp3DecoderDataSource::FrameInfo;

// In a 16-bit sample's steps.
constexpr double kFullAccuracy = 1 / 3.4641016151377544;     // 2^-15/sqrt(12) of full scale
constexpr double kLimitedAccuracy = 16 / 3.4641016151377544; // 2^-11/sqrt(12)
constexpr double kMmxAccuracy = 8;                           // what the game's MMX filter leaves room for
constexpr int kMaxSamples = 2304;                            // of a frame, with both channels

// ---- the original ----

int __cdecl NoPrintf(const char *, ...) { return 0; }
// The library reports a refused header by the image's printf, whose runtime isn't set up here.
struct NoMessages : shape::CodePatch {
    NoMessages() : CodePatch(0x89e722, shape::CodeOf(&NoPrintf)) {}
};

// The library's choice of synthesis filter: the flag and the tables that the start-up code (0xc94c78) makes.
class MmxFilter {
public:
    MmxFilter(const difftest::Context &ctx, bool on) : mTables(kTables, kTables + 0x4000), mFlag(*GameAddress<uint32_t>(0x11032d8))
    {
        *GameAddress<uint32_t>(0x11032d8) = on;
        if (on) ctx.Original<void(__cdecl *)()>(0xc98e00)();
    }
    ~MmxFilter()
    {
        std::copy(mTables.begin(), mTables.end(), kTables);
        *GameAddress<uint32_t>(0x11032d8) = mFlag;
    }

private:
    uint8_t *const kTables = GameAddress<uint8_t>(0x11033b8);
    const Bytes mTables;
    const uint32_t mFlag;
};

// The game's object, which has the members where ours has them.
class GameMpeg {
public:
    explicit GameMpeg(const difftest::Context &ctx) : mContext(ctx) { ctx.Original<void *(__thiscall *)(void *)>(0xc94c52)(mMemory); }
    ~GameMpeg() { mContext.Original<void(__thiscall *)(void *)>(0xc94c95)(mMemory); }
    CMpegBase *operator->() { return static_cast<CMpegBase *>(static_cast<void *>(mMemory)); }
    void Start(const uint8_t *data) { mContext.Original<int(__thiscall *)(void *, const uint8_t *, uint32_t)>(0xc94e29)(mMemory, data, 0); }
    bool ReadHeader(uint32_t header) { return mContext.Original<int(__thiscall *)(void *, uint32_t)>(0xc94fc4)(mMemory, header) == 0; }
    bool DecodeFrame(int16_t *samples) { return mContext.Original<int(__thiscall *)(void *, int16_t *)>(0xc94ce8)(mMemory, samples) == 0; }

private:
    const difftest::Context &mContext;
    alignas(16) uint8_t mMemory[sizeof(CMpegBase)] = {};
};
class OurMpeg {
public:
    CMpegBase *operator->() { return mMpeg.get(); }
    void Start(const uint8_t *data) { mMpeg->Start(data, 0); }
    bool ReadHeader(uint32_t header) { return mMpeg->ReadHeader(header); }
    bool DecodeFrame(int16_t *samples) { return mMpeg->DecodeFrame(samples); }

private:
    std::unique_ptr<CMpegBase> mMpeg = std::make_unique<CMpegBase>();
};

// cHitMp3Decoder over the game's library.
class GameDecoder {
public:
    explicit GameDecoder(const difftest::Context &ctx) : mContext(ctx)
    {
        ctx.Original<void *(__thiscall *)(void *)>(0xc94c52)(mMemory);
        ctx.Original<void(__thiscall *)(void *)>(0xb38dcc)(mMemory);
    }
    ~GameDecoder() { mContext.Original<void *(__thiscall *)(void *, uint32_t)>(0xb381cd)(mMemory, 0); }
    bool SetInput(const uint8_t *data, int32_t size, int32_t maxSamples)
    {
        return mContext.Original<int(__thiscall *)(void *, const uint8_t *, int32_t, int32_t)>(0xb38509)(mMemory, data, size,
                                                                                                          maxSamples) == 0;
    }
    int32_t Decode(int16_t *const *channels, int32_t samples)
    {
        return mContext.Original<int32_t(__thiscall *)(void *, int16_t *const *, int32_t)>(0xb3830e)(mMemory, channels, samples);
    }

private:
    const difftest::Context &mContext;
    alignas(16) uint8_t mMemory[sizeof(cHitMp3Decoder)] = {};
};

// ---- the streams ----

struct Stream {
    std::string name;
    std::vector<Bytes> frames;
    std::vector<int16_t> reference; // ISO's output, if there is one
};

// The frames one after the other from `data`'s first.
std::vector<Bytes> SplitFrames(const Bytes &data, size_t limit)
{
    std::vector<Bytes> frames;
    size_t at = 0;
    while (frames.size() < limit && at + 4 <= data.size()) {
        FrameInfo info;
        if (!cHitMp3DecoderDataSource::ReadFrameHeader(&data[at], &info) || info.mBitRate == 0) {
            if (!frames.empty()) break;
            ++at;
            continue;
        }
        if (at + info.mSize > data.size()) break;
        frames.emplace_back(data.begin() + at, data.begin() + at + info.mSize);
        at += info.mSize;
    }
    return frames;
}

Bytes ReadFile(const std::filesystem::path &path)
{
    std::ifstream file(path, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(file), {});
}

Stream IsoStream(const char *name)
{
    const std::filesystem::path path = std::filesystem::path(TS2_MPEG_STREAMS) / name;
    const Bytes output = ReadFile(std::filesystem::path(path).concat(".pcm"));
    Stream stream{name, SplitFrames(ReadFile(std::filesystem::path(path).concat(".bit")), 1000), std::vector<int16_t>(output.size() / 2)};
    std::memcpy(stream.reference.data(), output.data(), output.size() / 2 * 2);
    return stream;
}

std::vector<Stream> IsoStreams()
{
    std::vector<Stream> streams;
    for (const char *name : {"M2L3_bitrate_16_all", "M2L3_bitrate_22_all", "M2L3_bitrate_24_all", "M2L3_compl24", "M2L3_noise", "l3-compl",
                             "l3-he_32khz", "l3-he_44khz", "l3-he_48khz", "l3-he_mode", "l3-hecommon", "l3-si", "l3-si_block", "l3-si_huff",
                             "l3-sin1k0db", "l3-test45", "l3-test46"})
        streams.push_back(IsoStream(name));
    return streams;
}

// The first frames of a few of the game's sounds of each kind of header, straight from the packages.
std::vector<Stream> GameStreams()
{
    constexpr uint32_t kSound = 0x2026960b;
    constexpr size_t kPerKind = 4, kFrames = 200, kBytes = 400000;
    std::vector<Stream> streams;
    std::map<uint32_t, size_t> perKind;
    for (const char *pack : {"Base", "EP1", "EP2", "EP3", "EP4", "EP5", "EP6", "EP7", "EP8", "EP9", "SP2", "SP4"}) {
        std::error_code error;
        const std::filesystem::path folder = std::filesystem::path(TS2_GAME_COPY) / pack / "TSData" / "Res" / "Sound";
        for (const auto &entry : std::filesystem::directory_iterator(folder, error)) {
            if (entry.path().extension() != ".package") continue;
            std::ifstream file(entry.path(), std::ios::binary);
            uint32_t header[24] = {};
            file.read(reinterpret_cast<char *>(header), sizeof(header));
            const uint32_t count = header[9], indexAt = header[10], indexSize = header[11];
            if (count == 0) continue;
            std::vector<uint32_t> index(indexSize / 4);
            file.seekg(indexAt);
            file.read(reinterpret_cast<char *>(index.data()), indexSize);
            const size_t words = index.size() / count;
            for (size_t i = 0; i < count; ++i) {
                const uint32_t *const row = &index[i * words];
                if (row[0] != kSound) continue;
                Bytes data(std::min<size_t>(row[words - 1], kBytes));
                if (data.size() < 5000) continue;
                file.seekg(row[words - 2]);
                file.read(reinterpret_cast<char *>(data.data()), data.size());
                const int32_t tag = cHitMp3DecoderDataSource::GetTagSize(data.data());
                if (tag == 0 && (data[0] != 0xff || (data[1] & 0xe6) != 0xe2)) continue; // no MPEG sound of layer III
                if (size_t(tag) >= data.size()) continue;
                data.erase(data.begin(), data.begin() + tag);
                std::vector<Bytes> frames = SplitFrames(data, kFrames);
                if (frames.size() < 20) continue;
                const Bytes &first = frames[1];
                const uint32_t kind = first[1] << 16 | first[2] << 8 & 0xfc00 | first[3] & 0xc0;
                if (++perKind[kind] > kPerKind) continue;
                streams.push_back({std::string(pack) + "/" + entry.path().filename().string() + " " + std::to_string(i), std::move(frames), {}});
            }
        }
    }
    return streams;
}

struct Difference {
    double squares = 0;
    uint64_t samples = 0;
    int largest = 0;
    void Add(int16_t a, int16_t b)
    {
        const int difference = std::abs(a - b);
        squares += double(difference) * difference;
        ++samples;
        largest = std::max(largest, difference);
    }
    double Rms() const { return samples ? std::sqrt(squares / double(samples)) : 0; }
};

FrameInfo InfoOf(const Bytes &frame)
{
    FrameInfo info;
    cHitMp3DecoderDataSource::ReadFrameHeader(frame.data(), &info);
    return info;
}

// Whether the frame's main data begins in the frames before it (9 bits in MPEG-1, 8 in MPEG-2).
bool BeginsBefore(const Bytes &frame)
{
    const size_t at = (frame[1] & 1) == 0 ? 6 : 4;
    return frame[at] != 0 || ((frame[1] & 8) != 0 && (frame[at + 1] & 0x80) != 0);
}

// ---- the comparison by frames ----

// The streams whose samples the game's library gets wrong, with which filter, and why (at the top).
struct GameIsWrong {
    const char *stream;
    bool withoutMmx;
};
constexpr GameIsWrong kGameIsWrong[] = {{"M2L3_compl24", true}, {"l3-test45", true}, {"l3-test46", true}, {"l3-si_huff", false}};
bool IsGameWrong(const Stream &stream, bool mmx)
{
    return std::any_of(std::begin(kGameIsWrong), std::end(kGameIsWrong),
                       [&](const GameIsWrong &wrong) { return stream.name == wrong.stream && (mmx || wrong.withoutMmx); });
}

struct Comparison {
    Difference gameToOurs, gameToIso, oursToIso;
    uint32_t decoded = 0, refused = 0;
};

// Both decoders on the frames.
Comparison CompareFrames(difftest::Context &ctx, const Stream &stream)
{
    GameMpeg game(ctx);
    OurMpeg ours;
    Comparison comparison;
    size_t at = 0;
    for (size_t i = 0; i < stream.frames.size(); ++i) {
        const Bytes &frame = stream.frames[i];
        if (i == 0) {
            game.Start(frame.data());
            ours.Start(frame.data());
        } else {
            game->mInput = ours->mInput = frame.data();
            game->mInputBit = ours->mInputBit = 0;
        }
        static int16_t theirs[kMaxSamples], mine[kMaxSamples];
        const bool gameDid = game.DecodeFrame(theirs), oursDid = ours.DecodeFrame(mine);
        if (gameDid != oursDid || game->mSamplesSize != ours->mSamplesSize || game->mLayer != ours->mLayer ||
            game->mFrameSize != ours->mFrameSize || game->mChannels != ours->mChannels || game->mInputBit != ours->mInputBit) {
            ctx.Fail("%s, frame %u: %d, ours %d; %d bytes of samples, ours %d; layer %d, ours %d; %d bytes, ours %d; %d channels, ours %d; "
                     "read to %u, ours %u", stream.name.c_str(), unsigned(i), gameDid, oursDid, game->mSamplesSize, ours->mSamplesSize,
                     game->mLayer, ours->mLayer, game->mFrameSize, ours->mFrameSize, game->mChannels, ours->mChannels, game->mInputBit,
                     ours->mInputBit);
            return comparison;
        }
        ++ctx.cases;
        ++(gameDid ? comparison.decoded : comparison.refused);
        if (!gameDid) continue; // ISO's output has nothing for it either
        const FrameInfo info = InfoOf(frame);
        for (uint32_t s = 0; s < info.mSamples * info.mChannels; ++s, ++at) {
            comparison.gameToOurs.Add(theirs[s], mine[s]);
            if (at >= stream.reference.size()) continue;
            comparison.gameToIso.Add(theirs[s], stream.reference[at]);
            comparison.oursToIso.Add(mine[s], stream.reference[at]);
        }
    }
    return comparison;
}

// Every stream through both of the game's filters. Answers how many frames both decoded, and how many neither.
Comparison CompareStreams(difftest::Context &ctx, const std::vector<Stream> &streams)
{
    const NoMessages quiet;
    Comparison all;
    double worst[2] = {}, worstToIso = 0;
    for (const bool mmx : {false, true}) {
        const MmxFilter filter(ctx, mmx);
        const double bound = mmx ? kMmxAccuracy : kLimitedAccuracy;
        for (const Stream &stream : streams) {
            const Comparison one = CompareFrames(ctx, stream);
            const bool hasReference = !stream.reference.empty();
            all.decoded += one.decoded;
            all.refused += one.refused;
            const double difference = one.gameToOurs.Rms(), gameToIso = one.gameToIso.Rms(), oursToIso = one.oursToIso.Rms();
            if (hasReference && (one.oursToIso.samples != stream.reference.size() || oursToIso >= kFullAccuracy || one.oursToIso.largest > 2))
                ctx.Fail("%s: ours differs from ISO's output by %.3f RMS, at most %d, in %u samples of %u", stream.name.c_str(), oursToIso,
                         one.oursToIso.largest, unsigned(one.oursToIso.samples), unsigned(stream.reference.size()));
            worstToIso = std::max(worstToIso, oursToIso);
            if (IsGameWrong(stream, mmx)) {
                if (gameToIso < 4 * bound) ctx.Fail("%s, MMX %d: the game's library is right, %.3f from ISO's output", stream.name.c_str(), mmx, gameToIso);
                continue;
            }
            if (difference >= bound || one.gameToOurs.samples == 0)
                ctx.Fail("%s, MMX %d: ours differs by %.3f RMS, at most %d, in %u samples", stream.name.c_str(), mmx, difference,
                         one.gameToOurs.largest, unsigned(one.gameToOurs.samples));
            worst[mmx] = std::max(worst[mmx], difference);
        }
    }
    std::printf("    worst RMS: %.4f, with MMX %.4f; from ISO's output %.4f\n", worst[0], worst[1], worstToIso);
    return all;
}

// ---- the comparison by samples ----

struct Counts {
    uint32_t refused = 0, early = 0, rewound = 0, jumped = 0, limited = 0, compared = 0;
};

// cHitMp3Decoder over each library, asked for the same amounts of a stream's samples. Only the last input has a limit: it can leave
// samples of its frame behind, after which 0xb38443 writes more than it is asked for (tests/hit_mp3_source.cpp).
void ComparePlaying(difftest::Context &ctx, const Stream &stream, uint32_t seed, bool compareSamples, Counts &counts)
{
    constexpr int32_t kRoom = 3000;
    constexpr int kFramesAfterJump = 32;  // the bit reservoir of the smallest frames, and the overlap
    constexpr int kFramesAfterRewind = 2; // the overlap, with the delay of the synthesis filter
    std::mt19937 rng(seed);
    const auto roll = [&](uint32_t sides) { return rng() % sides; };
    GameDecoder game(ctx);
    const auto ours = std::make_unique<cHitMp3Decoder>();
    size_t frame = roll(3) ? 0 : roll(uint32_t(stream.frames.size()));
    int unlike = 0; // the frames to go until both play the same again
    for (uint32_t steps = 60; steps != 0; --steps) {
        Bytes input = stream.frames[frame];
        if (roll(20) == 0) input[1] = uint8_t(roll(2) ? 0xe3 : 0xff); // MPEG-2.5, layer I
        if (roll(20) == 0) input[2] &= 0x0f;                          // free format
        const int32_t maxSamples = steps == 1 ? int32_t(roll(1500)) : -1;
        const int32_t size = roll(20) ? int32_t(input.size()) : int32_t(roll(4));
        const bool taken = game.SetInput(input.data(), size, maxSamples);
        if (ours->SetInput(input.data(), size, maxSamples) != taken) return ctx.Fail("%s, seed %u: taken %d", stream.name.c_str(), seed, taken);
        if (!taken) {
            ++counts.refused;
            continue;
        }
        counts.limited += maxSamples >= 0;
        if (roll(8) == 0) {
            const bool again[2] = {game.SetInput(input.data(), size, -1), ours->SetInput(input.data(), size, -1)};
            if (again[0] || again[1]) return ctx.Fail("%s, seed %u: a frame taken too early, %d and %d", stream.name.c_str(), seed, again[0], again[1]);
            ++counts.early;
        }
        for (;;) {
            static int16_t samples[2][2][kRoom];
            std::memset(samples, 0x33, sizeof(samples));
            const bool has[2] = {roll(16) != 0, roll(16) != 0};
            int16_t *const theirs[2] = {has[0] ? samples[0][0] : nullptr, has[1] ? samples[0][1] : nullptr};
            int16_t *const mine[2] = {has[0] ? samples[1][0] : nullptr, has[1] ? samples[1][1] : nullptr};
            const int32_t wanted = int32_t(1 + roll(kRoom));
            const int32_t count = game.Decode(theirs, wanted), ourCount = ours->Decode(mine, wanted);
            if (count != ourCount) return ctx.Fail("%s, seed %u: %d samples, ours %d", stream.name.c_str(), seed, count, ourCount);
            ++ctx.cases;
            for (int channel = 0; channel < 2; ++channel)
                for (int32_t s = 0; s < kRoom; ++s) {
                    const int16_t a = samples[0][channel][s], b = samples[1][channel][s];
                    const bool isSample = s < count;
                    if (isSample && (unlike > 0 || !compareSamples)) continue;
                    if (isSample ? std::abs(a - b) > 2 : a != b)
                        return ctx.Fail("%s, seed %u: sample %d of %d of channel %d is %d, ours %d", stream.name.c_str(), seed, s, count, channel, a, b);
                    counts.compared += isSample;
                }
            if (count < wanted) break;
        }
        if (unlike > 0) --unlike;
        if (++frame == stream.frames.size() || roll(25) == 0) {
            frame = 0;
            // Where the last frame's block type isn't what comes before the first one's, the two libraries window its overlap differently.
            unlike = std::max(unlike, BeginsBefore(stream.frames[0]) ? kFramesAfterJump : kFramesAfterRewind);
            ++counts.rewound;
        } else if (roll(25) == 0) {
            frame = roll(uint32_t(stream.frames.size()));
            unlike = kFramesAfterJump;
            ++counts.jumped;
        }
    }
}

uint32_t HeaderAt(const uint8_t *frame) { return uint32_t{frame[0]} << 24 | frame[1] << 16 | frame[2] << 8 | frame[3]; }

// ---- bad input ----

// Room that ends where nothing can be read.
class GuardedRoom {
public:
    GuardedRoom() : mPages(static_cast<uint8_t *>(VirtualAlloc(nullptr, 3 * kPage, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)))
    {
        DWORD old;
        VirtualProtect(mPages + 2 * kPage, kPage, PAGE_NOACCESS, &old);
    }
    ~GuardedRoom() { VirtualFree(mPages, 0, MEM_RELEASE); }
    GuardedRoom(const GuardedRoom &) = delete;
    GuardedRoom &operator=(const GuardedRoom &) = delete;
    uint8_t *Put(const Bytes &bytes) { return std::copy(bytes.begin(), bytes.end(), mPages + 2 * kPage - bytes.size()) - bytes.size(); }

private:
    static constexpr size_t kPage = 0x1000;
    uint8_t *const mPages;
};

} // namespace

DIFF_TEST(MpegDecoder_Headers, 0xc94fc4)
{
    const NoMessages quiet;
    GameMpeg game(ctx);
    OurMpeg ours;
    uint32_t frames = 0, reserved = 0;
    const auto compare = [&](uint32_t header) {
        const bool isReserved = (header >> 17 & 3) == 0 || (header >> 12 & 15) == 15 || (header >> 10 & 3) == 3;
        if (header >> 20 == 0xfff && isReserved) {
            ++reserved;
            if (ours.ReadHeader(header)) ctx.Fail("header %08x: ours takes it", header);
            return;
        }
        const bool isFrame = game.ReadHeader(header), oursIs = ours.ReadHeader(header);
        if (isFrame != oursIs || game->mLayer != ours->mLayer || game->mFrameSize != ours->mFrameSize || game->mChannels != ours->mChannels)
            ctx.Fail("header %08x: %d, ours %d; layer %d, ours %d; %d bytes, ours %d; %d channels, ours %d", header, isFrame, oursIs,
                     game->mLayer, ours->mLayer, game->mFrameSize, ours->mFrameSize, game->mChannels, ours->mChannels);
        frames += isFrame;
        ++ctx.cases;
    };
    for (uint32_t bits = 0; bits < 1 << 20; ++bits) compare(0xfff00000 | bits);
    for (uint32_t bit = 20; bit < 32; ++bit) compare(0xfffb9000 ^ 1u << bit); // the sync word
    for (const uint32_t seed : fuzz::Seeds(20000)) compare(std::mt19937(seed)());
    fuzz::RequireOccurred(ctx, "a frame", frames);
    fuzz::RequireOccurred(ctx, "a reserved header", reserved);
}

DIFF_TEST(MpegDecoder_IsoStreams, 0xc94ce8)
{
    // Also: 0xc94c52, 0xc94c95, 0xc94e29, 0xc94fc4.
    const std::vector<Stream> streams = IsoStreams();
    std::map<uint32_t, uint32_t> rates;
    uint32_t midSide = 0, intensity = 0, both = 0, stereo = 0, checksums = 0, rateChanges = 0, channelChanges = 0;
    for (const Stream &stream : streams) {
        if (stream.frames.empty() || stream.reference.empty()) return ctx.Fail("%s: not in %s", stream.name.c_str(), TS2_MPEG_STREAMS);
        FrameInfo last = InfoOf(stream.frames[0]);
        for (const Bytes &frame : stream.frames) {
            const FrameInfo info = InfoOf(frame);
            ++rates[info.mSamplesPerSecond];
            const uint32_t mode = frame[3] >> 4;
            stereo += mode < 4;
            intensity += mode == 5;
            midSide += mode == 6;
            both += mode == 7;
            checksums += (frame[1] & 1) == 0;
            rateChanges += last.mBitRate != info.mBitRate;
            channelChanges += last.mChannels != info.mChannels;
            last = info;
        }
    }
    for (const uint32_t rate : {16000, 22050, 24000, 32000, 44100, 48000}) fuzz::RequireOccurred(ctx, "a frame of each sample rate", rates[rate]);
    fuzz::RequireOccurred(ctx, "plain stereo", stereo);
    fuzz::RequireOccurred(ctx, "intensity stereo", intensity);
    fuzz::RequireOccurred(ctx, "middle and side", midSide);
    fuzz::RequireOccurred(ctx, "both", both);
    fuzz::RequireOccurred(ctx, "a checksum", checksums);
    fuzz::RequireOccurred(ctx, "another bit rate", rateChanges);
    fuzz::RequireOccurred(ctx, "another number of channels", channelChanges);

    const Comparison all = CompareStreams(ctx, streams);
    fuzz::RequireOccurred(ctx, "a frame was decoded", all.decoded);
    fuzz::RequireOccurred(ctx, "a frame was refused", all.refused);
}

DIFF_TEST(MpegDecoder_GameSounds, 0xc94ce8)
{
    const std::vector<Stream> streams = GameStreams();
    if (streams.size() < 20) return ctx.Fail("%u MPEG sounds in %s", unsigned(streams.size()), TS2_GAME_COPY);
    fuzz::RequireOccurred(ctx, "a frame was decoded", CompareStreams(ctx, streams).decoded);
}

DIFF_TEST(MpegDecoder_Playing, 0xb3830e)
{
    // Also: 0xb381cd, 0xb38509, 0xb38dcc.
    const NoMessages quiet;
    const MmxFilter filter(ctx, false); // the exact one
    Counts counts;
    for (const char *name : {"M2L3_bitrate_22_all", "M2L3_noise", "l3-compl", "l3-he_48khz", "l3-he_mode", "l3-hecommon", "l3-si_block", "l3-sin1k0db"}) {
        const Stream stream = IsoStream(name);
        if (stream.frames.empty()) return ctx.Fail("%s: not in %s", name, TS2_MPEG_STREAMS);
        // Of a stream that changes its channels the game plays the frame before again (at the top).
        for (const uint32_t seed : fuzz::Seeds(60)) ComparePlaying(ctx, stream, seed, stream.name != "l3-he_mode", counts);
    }
    fuzz::RequireOccurred(ctx, "an input was refused", counts.refused);
    fuzz::RequireOccurred(ctx, "an input came too early", counts.early);
    fuzz::RequireOccurred(ctx, "a stream was rewound", counts.rewound);
    fuzz::RequireOccurred(ctx, "a stream jumped", counts.jumped);
    fuzz::RequireOccurred(ctx, "an input had a limit", counts.limited);
    fuzz::RequireOccurred(ctx, "samples were compared", counts.compared);
}

// A rewind doesn't touch the decoder: the first frame overlaps with the last one before it, and no samples are dropped again.
DIFF_TEST(MpegDecoder_Rewind, 0xb3830e)
{
    const NoMessages quiet;
    const MmxFilter filter(ctx, false);
    const Stream stream = IsoStream("l3-he_44khz");
    if (stream.frames.size() < 100) return ctx.Fail("no streams in %s", TS2_MPEG_STREAMS);
    for (const size_t last : {size_t(20), size_t(60), stream.frames.size() - 1}) {
        GameDecoder game(ctx);
        const auto ours = std::make_unique<cHitMp3Decoder>();
        static int16_t samples[2][1152];
        const auto play = [&](const Bytes &frame) {
            int16_t *const theirs[2] = {samples[0], nullptr}, *const mine[2] = {samples[1], nullptr};
            game.SetInput(frame.data(), int32_t(frame.size()), -1);
            ours->SetInput(frame.data(), int32_t(frame.size()), -1);
            const int32_t count = game.Decode(theirs, 1152), ourCount = ours->Decode(mine, 1152);
            if (count != ourCount) ctx.Fail("%d samples, ours %d", count, ourCount);
            ++ctx.cases;
            return count;
        };
        for (size_t i = 0; i <= last; ++i) play(stream.frames[i]);
        const int32_t count = play(stream.frames[0]);
        Difference difference, fresh;
        for (int32_t s = 0; s < count; ++s) {
            difference.Add(samples[0][s], samples[1][s]);
            fresh.Add(samples[1][s], stream.reference[s]);
        }
        if (count != 1152) ctx.Fail("%d samples after a rewind", count);
        if (difference.largest > 2 || fresh.Rms() < 100)
            ctx.Fail("after %u frames and a rewind: ours differs by up to %d, and from a new decoder's samples by %.1f RMS", unsigned(last),
                     difference.largest, fresh.Rms());
    }
}

// Ours only.
DIFF_TEST(MpegDecoder_Unusual, 0xc94ce8)
{
    // Also: 0xc94e29.
    const Stream stream = IsoStream("l3-hecommon"), sameKind = IsoStream("l3-he_44khz"), other = IsoStream("M2L3_noise");
    if (stream.frames.empty() || sameKind.frames.size() < 20 || other.frames.empty()) return ctx.Fail("no streams in %s", TS2_MPEG_STREAMS);
    static int16_t samples[2][kMaxSamples];
    const auto isSilent = [](const int16_t *from, int32_t count) { return std::all_of(from, from + count, [](int16_t s) { return s == 0; }); };

    // A decoder that starts again is as good as new, also with frames whose headers don't tell it of another stream.
    {
        CMpegBase used, fresh;
        used.Start(sameKind.frames[0].data(), 0);
        for (size_t i = 0; i < 20; ++i) {
            used.mInput = sameKind.frames[i].data();
            used.mInputBit = 0;
            used.DecodeFrame(samples[0]);
        }
        used.Start(stream.frames[0].data(), 0);
        fresh.Start(stream.frames[0].data(), 0);
        for (size_t i = 0; i < 4; ++i) {
            if (i != 0) {
                used.mInput = fresh.mInput = stream.frames[i].data();
                used.mInputBit = fresh.mInputBit = 0;
            }
            const bool did[2] = {used.DecodeFrame(samples[0]), fresh.DecodeFrame(samples[1])};
            if (did[0] != did[1] || std::memcmp(samples[0], samples[1], used.mSamplesSize) != 0 || used.mSamplesSize != fresh.mSamplesSize)
                ctx.Fail("frame %u after a new start: %d, new %d, or other samples", unsigned(i), did[0], did[1]);
            ++ctx.cases;
        }
    }

    // One frame behind the other, without moving the input.
    {
        Bytes joined;
        for (size_t i = 0; i < 3; ++i) joined.insert(joined.end(), stream.frames[i].begin(), stream.frames[i].end());
        CMpegBase mpeg, apart;
        mpeg.Start(joined.data(), 0);
        apart.Start(stream.frames[0].data(), 0);
        for (size_t i = 0; i < 3; ++i) {
            apart.mInput = stream.frames[i].data();
            apart.mInputBit = 0;
            if (mpeg.DecodeFrame(samples[0]) != apart.DecodeFrame(samples[1]) || std::memcmp(samples[0], samples[1], mpeg.mSamplesSize) != 0)
                ctx.Fail("frame %u of three is another one", unsigned(i));
            ++ctx.cases;
        }
        if (mpeg.mInputBit != joined.size() * 8) ctx.Fail("read to %u of %u", mpeg.mInputBit, unsigned(joined.size() * 8));
    }

    // Layer II, MPEG-1 and MPEG-2, stereo and mono, is silence.
    for (const uint32_t header : {0xfffd9000u, 0xfffd90c0u, 0xfff59000u, 0xfff590c0u}) {
        const int32_t count = (header & 0xc0) == 0xc0 ? 1152 : 2304;
        Bytes frame(2000, 0x5a);
        for (int i = 0; i < 4; ++i) frame[i] = uint8_t(header >> (24 - 8 * i));
        CMpegBase mpeg;
        mpeg.Start(frame.data(), 0);
        std::memset(samples[0], 0x33, sizeof(samples[0]));
        if (!mpeg.DecodeFrame(samples[0]) || mpeg.mSamplesSize != count * 2 || !isSilent(samples[0], count))
            ctx.Fail("layer II, %08x: %d bytes of samples, or no silence", header, mpeg.mSamplesSize);
        if (count < kMaxSamples && samples[0][count] != 0x3333) ctx.Fail("layer II, %08x: more than its samples", header);
        ++ctx.cases;
    }

    // A damaged frame is refused, and played as silence of its length; so is one without the frames that it begins in. The sound goes
    // on after them. Of a shorter frame than the first one, the rest is silence.
    {
        Bytes damaged = stream.frames[8];
        std::fill(damaged.begin() + 6, damaged.begin() + 38, uint8_t(0xff)); // the side information, after the checksum
        cHitMp3Decoder decoder;
        uint32_t loud = 0;
        for (size_t i = 0; i < stream.frames.size(); ++i) {
            const Bytes &frame = i == 8 ? damaged : stream.frames[i];
            std::memset(samples, 0x33, sizeof(samples));
            int16_t *const channels[2] = {samples[0], samples[1]};
            const bool taken = decoder.SetInput(frame.data(), int32_t(frame.size()), -1);
            const int32_t count = decoder.Decode(channels, kMaxSamples), expected = i == 0 ? 1152 - 1105 : 1152;
            if (!taken || count != expected) ctx.Fail("frame %u: taken %d, %d samples", unsigned(i), taken, count);
            const bool silent = isSilent(samples[0], count) && isSilent(samples[1], count);
            if (i == 8 && !silent) ctx.Fail("a damaged frame isn't silent");
            loud += i > 8 && !silent;
            ++ctx.cases;
        }
        if (loud < 10) ctx.Fail("%u frames after the damaged one play", loud);

        CMpegBase mpeg;
        mpeg.Start(stream.frames[0].data(), 0);
        mpeg.mInput = other.frames[4].data();
        std::memset(samples[0], 0x33, sizeof(samples[0]));
        mpeg.DecodeFrame(samples[0]);
        if (mpeg.mSamplesSize != kMaxSamples * 2 || !isSilent(samples[0] + kMaxSamples / 2, kMaxSamples / 2)) ctx.Fail("a short frame's rest isn't silent");
        ++ctx.cases;

        // Nothing is decoded where there is no frame.
        const uint8_t none[4] = {'T', 'A', 'G', 0};
        mpeg.mInput = none;
        mpeg.mInputBit = 0;
        if (mpeg.DecodeFrame(samples[0]) || mpeg.mInputBit != 0) ctx.Fail("a tag was decoded");
        ++ctx.cases;
    }
}

// Ours only: whatever is behind a header, no byte after the frame is read, and none after the samples written.
DIFF_TEST(MpegDecoder_BadInput, 0xc94ce8)
{
    const std::vector<Bytes> real = IsoStream("l3-he_mode").frames;
    if (real.empty()) return ctx.Fail("no streams in %s", TS2_MPEG_STREAMS);
    GuardedRoom room;
    uint32_t decoded = 0, refused = 0;
    for (const uint32_t seed : fuzz::Seeds(1500)) {
        std::mt19937 rng(seed);
        CMpegBase mpeg;
        struct {
            int16_t samples[kMaxSamples];
            uint32_t after;
        } out;
        for (int i = 0; i < 12; ++i) {
            Bytes frame;
            if (rng() % 2) {
                frame = real[rng() % real.size()];
                for (uint32_t flips = 1 + rng() % 8; flips != 0; --flips) frame[4 + rng() % (frame.size() - 4)] ^= uint8_t(1 << rng() % 8);
            } else {
                const uint8_t second = uint8_t(0xf2 | (rng() % 2) << 3 | rng() % 2);
                const uint8_t header[4] = {0xff, second, uint8_t((1 + rng() % 14) << 4 | (rng() % 3) << 2 | rng() % 4), uint8_t(rng())};
                FrameInfo info;
                cHitMp3DecoderDataSource::ReadFrameHeader(header, &info);
                frame.assign(header, header + 4);
                const bool isSparse = rng() % 2 != 0; // which has more frames with a sane side information
                while (frame.size() < size_t(info.mSize)) frame.push_back(uint8_t(isSparse ? rng() & rng() & rng() : rng()));
                if (rng() % 2) frame[4] = 0; // no frames before
            }
            const uint8_t *const at = room.Put(frame);
            if (!mpeg.ReadHeader(HeaderAt(at))) return ctx.Fail("seed %u: a header was refused", seed);
            if (i == 0) mpeg.Start(at, 0);
            mpeg.mInput = at;
            mpeg.mInputBit = 0;
            out.after = 0x33333333;
            ++(mpeg.DecodeFrame(out.samples) ? decoded : refused);
            if (out.after != 0x33333333) return ctx.Fail("seed %u: written past the samples", seed);
            if (mpeg.mInputBit != frame.size() * 8) return ctx.Fail("seed %u: read to %u of %u", seed, mpeg.mInputBit, unsigned(frame.size() * 8));
            ++ctx.cases;
        }
    }
    fuzz::RequireOccurred(ctx, "a bad frame was decoded", decoded);
    fuzz::RequireOccurred(ctx, "a bad frame was refused", refused);
}
