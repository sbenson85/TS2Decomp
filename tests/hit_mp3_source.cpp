// Differential tests for the data source of MPEG audio (lane 261225zr, src/audio/cHitMp3DecoderDataSource.h):
// cHitMp3DecoderDataSource (factory 0xb382bc, vtable 0xe83880), its parsing of headers, and cHitMp3Decoder.
//
// Each side's source comes from the class's factory and is driven through its own vtable with the same random calls, up to
// the Release that deletes it, with a stream that logs what is asked of it and may fail. The sounds are real frames with
// random contents (layers I and II, whose every bit pattern is a sound; layer III frames are silent ones), behind a tag, among
// other bytes, or cut off. Each side has its own CMpegBase; of these sounds both make the same silence, and in half of the runs one
// stand-in decodes for both (tests/audio_mpeg_decoder.cpp has sounds that aren't silent). Compared: the results, the samples, the
// stream's calls, the object's members, and the blocks left on the heap.
//
// Narrowed:
// 0xb38a8d: Read isn't called while the format has no channels (the original divides by zero).
// 0xb38b54: no frame is shorter than its header (the original asks the stream for 4 GB).
// 0xb38704, 0xb38e2a: the source has a stream whenever it is asked for its position, or to read (the original goes through a
//   null pointer).
// 0xb380c0: the format's block size isn't compared before the first Read (it comes from uninitialised memory).
// 0xb38443: the decoder is given one frame at a time, as the source does (of more it may write more than was asked for).
//   HitMp3Source_Unusual checks all of these with ours alone.
#include "gz_snd_sources_fx.h"

#include "audio/cHitMp3DecoderDataSource.h"
#include "impfx.h"

#include <windows.h>

#include <memory>
#include <string>

namespace {

const vtpair::Entry kPairs[] = {
    {"cHitMp3DecoderDataSource", cHitMp3DecoderDataSource::kVTable, &OwnTable<cHitMp3DecoderDataSource>},
};
REGISTER_VT_PAIRS(kPairs);

using FrameInfo = cHitMp3DecoderDataSource::FrameInfo;
using Bytes = std::vector<uint8_t>;

// The game's new and its new that doesn't throw give zeroes, which is what ours has for what the decoder leaves unset.
struct Mp3Heap : GameHeap {
    shape::CodePatch nothrowNew{0x831a6f, shape::CodeOf(&GameNew)};
};

// In place of the library's DecodeFrame, for some runs: samples that are all different, where random bits give silence, and
// damaged frames.
uint32_t gDamaged;
int32_t gSamplesPerFrame; // of the kind of frame that was made last
const uint8_t *gLastInput; // where the library was to read its last frame
bool __fastcall StandDecodeFrame(CMpegBase *mpeg, void *, int16_t *samples)
{
    gLastInput = mpeg->mInput;
    Log({mpeg->mInputBit});
    LogBytes(mpeg->mInput, 16); // the header and some of the frame
    mpeg->mSamplesSize = gSamplesPerFrame * mpeg->mChannels * 2;
    for (int32_t i = 0; i < mpeg->mSamplesSize / 2; ++i) samples[i] = int16_t(gRng());
    if (Roll(4)) return true;
    ++gDamaged;
    return false;
}
// The game's answers 0, or -1 for a damaged frame.
int32_t __fastcall StandGameDecodeFrame(CMpegBase *mpeg, void *, int16_t *samples) { return StandDecodeFrame(mpeg, nullptr, samples) ? 0 : -1; }
struct StandDecoder {
    shape::CodePatch game{0xc94ce8, shape::CodeOf(&StandGameDecodeFrame)};
    shape::CodePatch ours{shape::MemberCode(&CMpegBase::DecodeFrame), shape::CodeOf(&StandDecodeFrame)};
};

struct FrameKind {
    uint8_t second, third, fourth; // of the header's bytes
    FrameInfo info;
};
uint32_t gFramesByLayer[4];

// A kind of frame that the decoder takes.
FrameKind MakeKind(bool layer3)
{
    for (;;) {
        const uint32_t version = Roll(3) == 0 ? 2 : 3, layerBits = layer3 ? 1 : 2 + Roll(2);
        const uint32_t bitRate = 1 + Roll(14), sampleRate = Roll(3), mode = Roll(4) == 3 ? 3 : 0;
        FrameKind kind;
        kind.second = uint8_t(0xe1 | version << 3 | layerBits << 1); // without a checksum
        kind.third = uint8_t(bitRate << 4 | sampleRate << 2);
        kind.fourth = uint8_t(mode << 6);
        const uint8_t header[4] = {0xff, kind.second, kind.third, kind.fourth};
        gContext->Original<int(__cdecl *)(const uint8_t *, FrameInfo *)>(0xb388ad)(header, &kind.info);
        // Layer II has no such rates for that many channels.
        if (layerBits == 2 && version == 3 && (mode == 3 ? bitRate > 10 : bitRate < 6 && bitRate != 4)) continue;
        gSamplesPerFrame = kind.info.mSamples;
        return kind;
    }
}
void AddFrame(Bytes &bytes, const FrameKind &kind)
{
    const uint8_t header[4] = {0xff, kind.second, kind.third, kind.fourth};
    bytes.insert(bytes.end(), header, header + 4);
    for (int32_t i = 4; i < kind.info.mSize; ++i) bytes.push_back(kind.info.mLayer == 3 ? 0 : uint8_t(gRng()));
    ++gFramesByLayer[kind.info.mLayer];
}
void AddOther(Bytes &bytes, uint32_t size) // no 0xff: no header
{
    for (uint32_t i = 0; i < size; ++i) bytes.push_back(uint8_t(Roll(0xff)));
}
Bytes MakeSound()
{
    Bytes bytes;
    if (Roll(3) == 0) {
        const uint32_t size = Roll(300);
        const uint8_t tag[10] = {'I', 'D', '3', 3, 0, 0, 0, 0, uint8_t(size >> 7), uint8_t(size & 0x7f)};
        bytes.insert(bytes.end(), tag, tag + 10);
        AddOther(bytes, size);
    }
    const bool isLate = Roll(8) == 0; // the second frame's header is about the last that is looked at
    if (!isLate && Roll(3) == 0) AddOther(bytes, Roll(600));
    if (Roll(12) == 0) { // no sound
        AddOther(bytes, 5000);
        return bytes;
    }
    const FrameKind kind = MakeKind(Roll(4) == 0);
    if (isLate) AddOther(bytes, 4091 + Roll(3) - kind.info.mSize);
    else if (Roll(8) == 0) { // a frame before a header without a bit rate isn't the first one
        AddFrame(bytes, kind);
        const uint8_t header[4] = {0xff, kind.second, uint8_t(kind.third & 0x0c), kind.fourth};
        bytes.insert(bytes.end(), header, header + 4);
        AddOther(bytes, Roll(50));
    }
    const uint32_t size = Roll(8) == 0 ? 0 : 4096;
    do AddFrame(bytes, kind);
    while (bytes.size() < size + 2 * kind.info.mSize);
    if (Roll(3) == 0) AddOther(bytes, Roll(200)); // which ends it
    else if (Roll(3) == 0) bytes.resize(bytes.size() - Roll(uint32_t(bytes.size())));
    return bytes;
}

void LogSource(void *source, bool hasRead)
{
    const auto word = [&](uint32_t offset) { return static_cast<const uint32_t *>(source)[offset / 4]; };
    Log({vtpair::IsTableOf(word(0), SideNow(), cHitMp3DecoderDataSource::kVTable), word(4)});
    for (uint32_t offset = 8; offset < 0x20; offset += 4) Log({word(offset)});                   // the frame
    for (const uint32_t pointer : {0xbc, 0xc0, 0xc4, 0x112c}) Log({uint32_t(word(pointer) != 0)}); // what it has
    Log({word(0x10d4), word(0x10d8), word(0x10dc), word(0x10ec) & 0xff, word(0x1110) & 0xffffff});
    Log({word(0x1114), word(0x1118), word(0x111c), hasRead ? word(0x1120) : word(0x1120) >> 16, word(0x1124), word(0x1128)});
}

// The original's decoder, in memory of its own.
struct GameDecoder {
    alignas(16) uint8_t memory[0x4a60] = {};
    GameDecoder()
    {
        gContext->Original<void *(__thiscall *)(void *)>(0xc94c52)(memory);
        gContext->Original<void(__thiscall *)(void *)>(0xb38dcc)(memory);
    }
    ~GameDecoder() { gContext->Original<void *(__thiscall *)(void *, uint32_t)>(0xb381cd)(memory, 0); }
    bool SetInput(const uint8_t *data, int32_t size, int32_t maxSamples)
    {
        return gContext->Original<int(__thiscall *)(void *, const uint8_t *, int32_t, int32_t)>(0xb38509)(memory, data, size,
                                                                                                          maxSamples) == 0;
    }
    int32_t Decode(int16_t *const *channels, int32_t samples)
    {
        return gContext->Original<int32_t(__thiscall *)(void *, int16_t *const *, int32_t)>(0xb3830e)(memory, channels, samples);
    }
};
template <class Decoder> void RunDecoder()
{
    static int16_t samples[2][8192];
    Decoder *const decoder = new Decoder;
    const FrameKind kind = MakeKind(Roll(4) == 0);
    std::vector<Bytes> inputs(1 + Roll(5));
    for (Bytes &input : inputs) {
        AddFrame(input, kind);
        const bool isLast = &input == &inputs.back();
        if (Roll(8) == 0) input[Roll(2)] ^= 0xf0; // no header
        const int32_t maxSamples = isLast && Roll(2) ? int32_t(Roll(1500)) : -1, size = Roll(8) ? int32_t(input.size()) : int32_t(Roll(4));
        Log({0xffff0000, decoder->SetInput(input.data(), size, maxSamples)});
        if (Roll(3) == 0) Log({decoder->SetInput(input.data(), size, maxSamples)}); // it has one now
        for (uint32_t calls = 1 + Roll(6); calls != 0; --calls) {
            std::memset(samples, 0x33, sizeof(samples));
            int16_t *const channels[2] = {Roll(8) ? samples[0] : nullptr, Roll(8) ? samples[1] : nullptr};
            Log({uint32_t(decoder->Decode(channels, int32_t(Roll(6) ? Roll(500) : Roll(3000))))});
            LogBytes(samples, sizeof(samples));
        }
        int16_t *const none[2] = {};
        Log({uint32_t(decoder->Decode(none, 100000))}); // to the end of the input
    }
    delete decoder;
}

} // namespace

DIFF_TEST(HitMp3Source_Headers, 0xb388ad)
{
    // Also: 0xb386a3.
    uint32_t frames = 0, tags = 0;
    for (const uint32_t seed : fuzz::Seeds(200000)) {
        std::mt19937 rng(seed);
        uint8_t bytes[10];
        for (uint8_t &byte : bytes) byte = uint8_t(rng());
        if (rng() % 16) bytes[0] = 0xff, bytes[1] |= 0xe0;
        FrameInfo theirs, mine;
        std::memset(&theirs, 0x33, sizeof(theirs));
        std::memset(&mine, 0x33, sizeof(mine));
        const bool isFrame = ctx.Original<int(__cdecl *)(const uint8_t *, FrameInfo *)>(0xb388ad)(bytes, &theirs) == 0;
        const bool answer = cHitMp3DecoderDataSource::ReadFrameHeader(bytes, &mine);
        if (isFrame != answer || std::memcmp(&theirs, &mine, sizeof(mine)) != 0) {
            ctx.Fail("seed %u: header %02x %02x %02x %02x: %d, ours %d", seed, bytes[0], bytes[1], bytes[2], bytes[3], isFrame, answer);
            return;
        }
        frames += isFrame;

        std::memcpy(bytes, "ID3", 3);
        if (rng() % 4 == 0) bytes[rng() % 3] ^= 0x20;
        const int32_t theirSize = ctx.Original<int32_t(__cdecl *)(const uint8_t *)>(0xb386a3)(bytes);
        const int32_t size = cHitMp3DecoderDataSource::GetTagSize(bytes);
        if (theirSize != size) return ctx.Fail("seed %u: a tag of %d bytes, ours %d", seed, theirSize, size);
        tags += size != 0;
        ++ctx.cases;
    }
    fuzz::RequireOccurred(ctx, "a frame", frames);
    fuzz::RequireOccurred(ctx, "a tag", tags);
}

DIFF_TEST(HitMp3Decoder_Run, 0xb3830e)
{
    // Also reached: 0xb381cd, 0xb38509, 0xb38dcc.
    std::memset(gFramesByLayer, 0, sizeof(gFramesByLayer));
    gDamaged = 0;
    const auto run = [&](uint32_t) { gOurs ? RunDecoder<cHitMp3Decoder>() : RunDecoder<GameDecoder>(); };
    CompareSides(ctx, 400, run);
    const StandDecoder stand;
    CompareSides(ctx, 400, run);
    fuzz::RequireOccurred(ctx, "a damaged frame", gDamaged);
    for (const uint32_t layer : {1, 2, 3}) fuzz::RequireOccurred(ctx, "a frame of each layer", gFramesByLayer[layer]);
}

DIFF_TEST(HitMp3Source_Run, 0xb382bc)
{
    // Also reached: 0xb3800d, 0xb38151, 0xb38200, 0xb38225, 0xb382f1, 0xb38575, 0xb38623, 0xb386e2, 0xb386fe, 0xb3870c, 0xb38713,
    // 0xb3871a, 0xb389f4, 0xb38a1a, 0xb38a56, 0xb38ca3, 0xb38db1, 0xb38de2, 0xb38dea, 0xb38e03, 0xb38e1a, 0xb38e33.
    const Mp3Heap heap;
    uint32_t bytesRead = 0, supported = 0;
    const auto run = [&](uint32_t) {
        void *const source = Make(0xb382bc, &cHitMp3DecoderDataSource::Create);
        const auto word = [&](uint32_t offset) { return static_cast<const uint32_t *>(source)[offset / 4]; };
        bool hasRead = false;
        LogSource(source, false);
        CallSlot<uint32_t>(source, 1);
        const auto setStream = [&] {
            CallSlot<void>(source, 3, static_cast<cIGZPersistDBSerialRecord *>(new Stream(MakeSound(), Roll(8) ? 0 : 1 + Roll(20))));
        };
        setStream();
        Bytes out(0x6000);
        for (uint32_t i = 0, operations = 4 + Roll(20); i < operations; ++i) {
            const uint32_t operation = Roll(18);
            Log({0xffff0000 | operation});
            const bool hasStream = word(0x112c) != 0, isOpen = CallSlot<bool>(source, 8);
            const bool hasChannels = word(0x1114) >> 16 != 0;
            switch (operation) {
            case 0: case 1: {
                if (!hasStream || !hasChannels) break;
                hasRead = hasRead || !isOpen;
                const bool answer = CallSlot<bool>(source, operation ? 13 : 6);
                Log({answer});
                supported += answer;
                break;
            }
            case 2: case 3: case 4: case 5: case 6: case 7: {
                if (!hasStream || !isOpen || !hasChannels) break;
                const uint32_t size = Roll(3) ? Roll(200) : Roll(uint32_t(out.size()));
                std::fill(out.begin(), out.end(), uint8_t(0x33));
                const uint32_t read = CallSlot<uint32_t>(source, 10, static_cast<void *>(out.data()), size);
                bytesRead += read;
                hasRead = true;
                Log({read});
                LogBytes(out.data(), out.size());
                break;
            }
            case 8: if (hasStream) Log({CallSlot<bool>(source, 11)}); break;
            case 9: if (hasStream) Log({CallSlot<uint32_t>(source, 15), CallSlot<bool>(source, 16, Roll(6000))}); break;
            case 10: Log({CallSlot<bool>(source, 14, Roll(2) != 0)}); break;
            case 11: CallSlot<void>(source, 23); break;
            case 12: {
                if (!hasStream) break;
                FrameInfo frame;
                std::memset(&frame, 0x33, sizeof(frame));
                Log({CallSlot<bool>(source, 22, &frame)});
                LogBytes(&frame, sizeof(frame));
                break;
            }
            case 13: {
                uint8_t bytes[16] = {};
                Log({CallSlot<bool>(source, 21, static_cast<void *>(bytes), 16u)});
                LogBytes(bytes, sizeof(bytes));
                break;
            }
            case 14: {
                Log({CallSlot<bool>(source, 4, Roll(2) ? "a name" : "a much longer name than the other one")});
                cRZString name("before");
                Log({CallSlot<bool>(source, 5, static_cast<cIGZString *>(&name)), Hash(name.mString.c_str())});
                break;
            }
            case 15:
                if (Roll(3)) break;
                Log({CallSlot<bool>(source, 7)});
                if (Roll(4)) setStream();
                break;
            case 16: if (Roll(3) == 0) setStream(); break;
            default:
                LogQueries(source, {1, 0x3afd825f, 0x3afd825e, 0});
                Log({CallSlot<uint32_t>(source, 1), CallSlot<uint32_t>(source, 2), CallSlot<uint32_t>(source, 9)});
                Log({P(CallSlot<void *>(source, 12)) - P(source), CallSlot<bool>(source, 18, 1u, 2u), CallSlot<bool>(source, 19)});
                Log({CallSlot<bool>(source, 20)});
                break;
            }
            LogSource(source, hasRead);
        }
        Log({CallSlot<uint32_t>(source, 2)});
    };
    CompareSides(ctx, 600, run);
    const StandDecoder stand;
    CompareSides(ctx, 600, run);
    fuzz::RequireOccurred(ctx, "samples were read", bytesRead);
    fuzz::RequireOccurred(ctx, "a sound was supported", supported);
}

// Ours only.
DIFF_TEST(HitMp3Source_Unusual, 0xb38a56)
{
    // Also: 0xb3830e, 0xb386fe, 0xb38ca3, 0xb38e1a.
    gOurs = true;
    gContext = &ctx;
    gRng.seed(1);
    const FrameKind kind{0xfd, 0x90, 0, {2, 522, 1152, 2, 44100, 160}}; // MPEG-1 layer II, 160 kbit/s
    Bytes sound{'I', 'D', '3', 3, 0, 0, 0, 0, 0, 5, 1, 2, 3, 4, 5};
    for (int i = 0; i < 10; ++i) AddFrame(sound, kind);

    // The same samples from a file as from a stream.
    Bytes samples[2];
    char path[MAX_PATH] = "";
    for (const wchar_t c : difftest::SandboxPath(L"sound.mp3")) path[std::strlen(path)] = char(c);
    const HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    DWORD written = 0;
    WriteFile(file, sound.data(), DWORD(sound.size()), &written, nullptr);
    CloseHandle(file);
    const auto real = [](const char *name) { return reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("kernel32.dll"), name)); };
    std::vector<std::unique_ptr<Cell<void *>>> imports;
    for (const char *name : {"CreateFileA", "CreateFileW", "ReadFile", "SetFilePointer", "CloseHandle", "GetFileSize", "GetLastError"}) {
        imports.push_back(std::make_unique<Cell<void *>>(impfx::FindImport(name)));
        *imports.back()->at = real(name);
    }
    for (int fromFile = 0; fromFile < 2; ++fromFile) {
        const cRZAutoRefCount<cHitMp3DecoderDataSource> source(cHitMp3DecoderDataSource::Create());
        if (source->GetFormat()->mBlockAlign != 4) ctx.Fail("a block of %u bytes", source->GetFormat()->mBlockAlign);
        if (fromFile) source->SetFileName(path);
        else source->SetStream(new Stream(sound));
        const bool supported = source->IsSupported();
        samples[fromFile].resize(1152 * 4 * 11);
        const uint32_t read = source->Read(samples[fromFile].data(), uint32_t(samples[fromFile].size()));
        if (!supported || read != 1152 * 10 * 4) ctx.Fail("from a file %d: supported %d, %u bytes", fromFile, supported, read);
        if (!source->SetPosition(20) || source->GetPosition() != 20) ctx.Fail("from a file %d: at %u", fromFile, source->GetPosition());
        source->Close();
        ++ctx.cases;
    }
    if (samples[0] != samples[1]) ctx.Fail("the file's samples are others than the stream's");

    // A tag at the end takes the format's channels: nothing more is read, and the frame without a bit rate ends a sound too.
    for (const uint8_t rate : {0x90, 0x02}) {
        Bytes ended(sound);
        const uint8_t header[4] = {uint8_t(rate == 0x90 ? 'T' : 0xff), 0xfd, rate, 0};
        ended.insert(ended.end(), header, header + 4);
        ended.resize(ended.size() + 128);
        const cRZAutoRefCount<cHitMp3DecoderDataSource> source(cHitMp3DecoderDataSource::Create());
        auto *const stream = new Stream(ended);
        source->SetStream(stream);
        source->Open();
        std::vector<uint8_t> out(1152 * 4 * 11);
        const uint32_t first = source->Read(out.data(), uint32_t(out.size())), second = source->Read(out.data(), 100);
        const bool isTag = rate == 0x90;
        if (first != (isTag ? 0u : (1152 * 10 - 481 - 1) * 4u) || second != 0) ctx.Fail("%02x: %u bytes, then %u", rate, first, second);
        if (stream->mLargestRead > 4096) ctx.Fail("%02x: %u bytes at once", rate, stream->mLargestRead);
        ++ctx.cases;
    }

    // A layer I frame of the header's four bytes only gives nothing; the sound goes on after it.
    {
        const StandDecoder stand;
        gSamplesPerFrame = kind.info.mSamples;
        uint32_t reads[2];
        for (const bool hasShort : {false, true}) {
            Bytes joined(sound);
            const uint8_t header[4] = {0xff, 0xff, 0x02, 0};
            if (hasShort) joined.insert(joined.end(), header, header + 4);
            for (int i = 0; i < 10; ++i) AddFrame(joined, kind);
            const cRZAutoRefCount<cHitMp3DecoderDataSource> source(cHitMp3DecoderDataSource::Create());
            source->SetStream(new Stream(joined));
            source->Open();
            std::vector<uint8_t> out(1152 * 4 * 22);
            gRng.seed(2);
            reads[hasShort] = source->Read(out.data(), uint32_t(out.size()));
        }
        if (reads[0] != (1152 * 20 - 481 - 1) * 4 || reads[1] != reads[0]) ctx.Fail("%u bytes, and %u with a short frame", reads[0], reads[1]);
        ++ctx.cases;
    }

    // A decoder is one block, before and after it has decoded.
    {
        Bytes frame;
        AddFrame(frame, kind);
        const difftest::AllocationCounter counter;
        auto decoder = std::make_unique<cHitMp3Decoder>();
        decoder->SetInput(frame.data(), int32_t(frame.size()), -1);
        int16_t *const none[2] = {};
        const int32_t count = decoder->Decode(none, 5000);
        const size_t allocations = counter.Allocations();
        decoder.reset();
        if (count != 1152 - 481 || allocations != 1 || counter.Blocks() != 0)
            ctx.Fail("%d samples, %u blocks, %d left", count, unsigned(allocations), int(counter.Blocks()));
        ++ctx.cases;
    }

    // Two frames at once stay within what was asked for, and the second is read where it is.
    const StandDecoder stand;
    gSamplesPerFrame = kind.info.mSamples;
    cHitMp3Decoder decoder;
    Bytes two;
    AddFrame(two, kind);
    AddFrame(two, kind);
    std::vector<int16_t> pcm(4000, 0x3333);
    int16_t *const channels[2] = {pcm.data(), nullptr};
    const bool taken = decoder.SetInput(two.data(), int32_t(two.size()), -1);
    const int32_t count = decoder.Decode(channels, 1000);
    if (!taken || count != 1000 || pcm[1000] != 0x3333) ctx.Fail("taken %d, %d samples, then %04x", taken, count, uint16_t(pcm[1000]));
    if (gLastInput != two.data() + kind.info.mSize) ctx.Fail("the second frame was read at %d", int(gLastInput - two.data()));
    ++ctx.cases;
    gLog = Words();
}
