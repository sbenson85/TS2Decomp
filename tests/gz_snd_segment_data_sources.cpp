// Differential tests for the sound data sources (lane 261224a, src/gz/cGZSndSegmentDataSources.h):
// cGZSndSegmentDataSourceXA (0xb22549, vtable 0xe80e9c) and cGZSndSegmentWavDataSource (0xb22c42, vtable 0xe80f00).
//
// Each run builds one source with the original's constructor and one with ours, gives both the same stream (a real
// cTSAudioResourceMemorySerialRecord that logs what is asked of it and fails or throws on a roll), and drives them through
// their own vtables with the same random operations, up to the Release that deletes them. Compared after every operation:
// the result, what the stream was asked, the object's bytes (the block both start in is filled with 0xc5) and the samples
// that came out; at the end the blocks left on the heap.
//
// Narrowed:
// 0xb226b9: a block's predictor stays within 0..3 (ours wraps a larger one, the original reads past its tables).
// 0xb22dd1: a format chunk stays within the 0x14 bytes of the format (ours skips the rest, the original writes over the
//   members after it). SndDataSourceWav_LongFormat checks ours alone.
// 0xb22d57: the size of what Lock hands out isn't compared for the .wav source, which doesn't write it (0xb22d7f writes the data's alone).
#include "gz/cGZSndSegmentDataSources.h"

#include "audio/cTSAudioResourceMemory.h"
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"

#include <cstring>
#include <memory>
#include <random>
#include <vector>

namespace sndsource_test {

using Log = std::vector<uint32_t>;
using Source = gzsnd::cIGZSndDataSource;

template <class T> const void *OwnTable()
{
    const T sample;
    return reinterpret_cast<const void *>(uintptr_t(shape::Word(&sample, 0)));
}
const vtpair::Entry kPairs[] = {
    {"cGZSndSegmentDataSourceXA", cGZSndSegmentDataSourceXA::kVTable, &OwnTable<cGZSndSegmentDataSourceXA>},
    {"cGZSndSegmentWavDataSource", cGZSndSegmentWavDataSource::kVTable, &OwnTable<cGZSndSegmentWavDataSource>},
};
REGISTER_VT_PAIRS(kPairs);

// The stream of a sound: `failAt` is the read that fails (0: none). While mThrows is set, a read may throw: `throwAt` is the
// one that does, and so do the ones of no bytes at the end, as the game's record does (0x22e9aa).
class Stream : public cTSAudioResourceMemorySerialRecord {
public:
    Stream(cTSAudioResourceMemoryBuffer *buffer, Log &log, uint32_t failAt, uint32_t throwAt)
        : cTSAudioResourceMemorySerialRecord(buffer), mLog(log), mFailAt(failAt), mThrowAt(throwAt)
    {
    }

    bool GetFieldVoid(void *out, uint32_t size) override
    {
        ++mReads;
        mLog.insert(mLog.end(), {0x27u, size, GetPosition()});
        if (mThrows && mReads >= mThrowAt && mThrowAt) throw 1;
        if (mReads == mFailAt) return false;
        if (size == 0 && !mThrows) return true;
        return cTSAudioResourceMemorySerialRecord::GetFieldVoid(out, size);
    }
    bool SeekAbsolute(uint32_t position) override
    {
        mLog.insert(mLog.end(), {0x55u, position});
        return cTSAudioResourceMemorySerialRecord::SeekAbsolute(position);
    }
    bool Close() override
    {
        mLog.push_back(0x106u);
        if (mSource) mLog.push_back(shape::Word(mSource, 4)); // its references: none left when it is about to go
        return true;
    }

    bool mThrows = false;
    const void *mSource = nullptr; // whose stream it is

private:
    Log &mLog;
    uint32_t mFailAt, mThrowAt, mReads = 0;
};

struct Sound {
    std::vector<uint8_t> mBytes;

    void Word(uint32_t value) { Raw(&value, 4); }
    void Raw(const void *data, size_t size)
    {
        const auto *bytes = static_cast<const uint8_t *>(data);
        mBytes.insert(mBytes.end(), bytes, bytes + size);
    }
};

Sound MakeXa(std::mt19937 &rng)
{
    Sound sound;
    const uint32_t channels = rng() % 12 == 0 ? rng() % 4 : 1 + rng() % 2;
    const uint32_t blockSize = channels == 2 ? 30 : 15;
    const uint32_t blocks = rng() % 5 == 0 ? 250 + rng() % 40 : rng() % 12;
    const char magic[4] = {rng() % 12 ? 'X' : 'x', rng() % 12 ? 'A' : 'a', char(rng()), char(rng())};
    sound.Raw(magic, 4);
    const uint32_t samples = blocks * 56 * (channels == 2 ? 2 : 1);
    sound.Word(rng() % 4 == 0 ? samples + rng() % 200 : samples - (samples ? rng() % 50 : 0)); // more than there are, or fewer
    gzsnd::SndDataFormat format{};
    format.mFormatTag = rng() % 12 ? 1 : uint16_t(rng() % 4);
    format.mChannels = uint16_t(channels);
    format.mSamplesPerSecond = rng();
    format.mBytesPerSecond = rng();
    format.mBlockAlign = uint16_t(rng());
    format.mBitsPerSample = uint16_t(rng());
    sound.Raw(&format, 0x10);
    for (uint32_t block = 0; block < blocks; ++block) {
        for (uint32_t i = 0; i < blockSize; ++i) {
            uint8_t byte = uint8_t(rng());
            if (i < blockSize / 15) byte = uint8_t((byte & 0x30) | (rng() % 5 == 0 ? rng() % 16 : 5 + rng() % 8));
            sound.mBytes.push_back(byte);
        }
    }
    if (rng() % 20 == 0) sound.mBytes.resize(rng() % 0x19 + 1); // cut off in the headers
    return sound;
}

Sound MakeWav(std::mt19937 &rng)
{
    Sound sound;
    sound.Raw("RIFF", 4);
    sound.Word(rng());
    sound.Raw("WAVE", 4);
    if (rng() % 3 == 0) { // a chunk nobody asks for
        sound.Raw("fact", 4);
        sound.Word(4);
        sound.Word(rng());
    }
    if (rng() % 10) sound.Raw("fmt ", 4);
    static const uint32_t kFormatSizes[] = {0x10, 0x12, 0x14, 0x10, 0};
    const uint32_t formatSize = kFormatSizes[rng() % 5];
    sound.Word(formatSize);
    for (uint32_t i = 0; i < formatSize; ++i) sound.mBytes.push_back(uint8_t(rng()));
    while (sound.mBytes.size() % 4) sound.mBytes.push_back(0);
    if (formatSize == 0x12 && rng() % 2) sound.mBytes.resize(sound.mBytes.size() - 2); // the next chunk isn't found
    if (rng() % 10) sound.Raw("data", 4);
    const uint32_t size = 1 + rng() % 300;
    if (rng() % 10 == 0) return sound; // cut off before the size
    sound.Word(rng() % 3 ? size : 0);
    for (uint32_t i = 0; i < size; ++i) sound.mBytes.push_back(uint8_t(rng()));
    return sound;
}

struct Kind {
    uint32_t mConstructor, mSize;
    uint32_t mLockSlot, mUnlockSlot, mIsLockedSlot, mUnloadSlot; // 0: none
    uint32_t mStream, mLockedData, mLockCount;                   // offsets of members
    std::vector<uint32_t> mPadding;                              // offsets of bytes nobody writes
};
const Kind kXa{0xb22549, 0xfdc, 18, 19, 20, 0, 0x24, 0x44, 0x48, {0x3d, 0x3e, 0x3f, 0x4e, 0x4f}};
const Kind kWav{0xb22c42, 0x38, 19, 20, 21, 18, 0x0c, 0x34, 0x08, {0x12, 0x13, 0x31, 0x32, 0x33}};

template <class R, class... A> R CallSlot(void *object, uint32_t slot, A... arguments)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(object))[slot])(object, arguments...);
}

Source *Build(const difftest::Context &ctx, const Kind &kind, bool ours)
{
    void *const block = ::operator new(kind.mSize);
    std::memset(block, 0xc5, kind.mSize);
    if (!ours) return static_cast<Source *>(ctx.Original<void *(__thiscall *)(void *)>(kind.mConstructor)(block));
    if (&kind == &kXa) return ::new (block) cGZSndSegmentDataSourceXA;
    return ::new (block) cGZSndSegmentWavDataSource;
}

void Dump(Log &log, const Kind &kind, void *source, bool ours)
{
    std::vector<uint8_t> bytes(static_cast<uint8_t *>(source), static_cast<uint8_t *>(source) + kind.mSize);
    for (const uint32_t offset : kind.mPadding) bytes[offset] = 0;
    std::vector<uint32_t> words(kind.mSize / 4);
    std::memcpy(words.data(), bytes.data(), kind.mSize);
    const uint32_t table = &kind == &kXa ? cGZSndSegmentDataSourceXA::kVTable : cGZSndSegmentWavDataSource::kVTable;
    words[0] = vtpair::IsTableOf(words[0], ours ? vtpair::Side::Ours : vtpair::Side::Original, table);
    words[kind.mStream / 4] = words[kind.mStream / 4] != 0;
    words[kind.mLockedData / 4] = words[kind.mLockedData / 4] != 0;
    log.insert(log.end(), words.begin(), words.end());
}

// Fills a buffer with a sound: the record that Load reads it from is over another one.
void LoadBuffer(cTSAudioResourceMemoryBuffer &buffer, const Sound &sound)
{
    struct Bytes : cTSAudioResourceMemorySerialRecord {
        explicit Bytes(const std::vector<uint8_t> &bytes) : cTSAudioResourceMemorySerialRecord(nullptr), mBytes(bytes) {}
        uint32_t GetSize() override { return uint32_t(mBytes.size()); }
        bool GetFieldVoid(void *out, uint32_t size) override
        {
            std::memcpy(out, mBytes.data(), size);
            return true;
        }
        const std::vector<uint8_t> &mBytes;
    };
    const cRZAutoRefCount<cIGZPersistDBSerialRecord> record(new Bytes(sound.mBytes));
    buffer.Load(record.Get());
}

Log Run(const difftest::Context &ctx, const Kind &kind, uint32_t seed, bool ours)
{
    Log log;
    std::mt19937 rng(seed);
    const Sound sound = &kind == &kXa ? MakeXa(rng) : MakeWav(rng);

    cRZAutoRefCount<cTSAudioResourceMemoryBuffer> buffer(new cTSAudioResourceMemoryBuffer);
    LoadBuffer(*buffer.Get(), sound);

    Stream *stream = nullptr;
    const auto newStream = [&] {
        const uint32_t failAt = rng() % 4 == 0 ? 1 + rng() % 5 : 0;
        const uint32_t throwAt = rng() % 4 == 0 ? 3 + rng() % 2 : 0;
        return stream = new Stream(buffer.Get(), log, failAt, throwAt);
    };

    Source *const source = Build(ctx, kind, ours);
    Dump(log, kind, source, ours);
    log.push_back(source->AddRef());
    source->SetStream(newStream());
    stream->mSource = source;

    std::vector<uint8_t> out(0x4000);
    bool ready = false; // the stream is at the .xa file's blocks (see 0xb226b9 above: what else is there isn't in range)
    bool stale = false; // a new stream since it was opened: Open leaves that one where it is
    const auto opened = [&](bool answer) {
        if (!answer) stale = true; // and a second Open answers true
        ready = answer && !stale;
        return answer;
    };
    const uint32_t operations = 5 + rng() % 25;
    for (uint32_t i = 0; i < operations; ++i) {
        const uint32_t operation = rng() % 22;
        const uint32_t a = rng(), b = rng();
        log.push_back(0xf0000000u | operation);
        auto *const words = reinterpret_cast<uint32_t *>(source);
        const bool hasStream = words[kind.mStream / 4] != 0;
        const bool rereads = hasStream || (source->IsOpen() && source->GetPosition() == 0); // Open needs a stream
        const bool locked = CallSlot<bool>(source, kind.mIsLockedSlot);
        std::fill(out.begin(), out.end(), uint8_t(0x33));
        switch (operation) {
        case 0: case 1:
            if (rereads) log.push_back(opened(source->Open()));
            break;
        case 2: case 3: case 4: case 5: case 6: case 7: case 8: {
            if (!locked && !(hasStream && (ready || &kind == &kWav))) break;
            if (locked && words[kind.mLockedData / 4] == 0) break; // Unlock without a Lock: there is nothing to read
            const uint32_t size = a % 5 == 0 ? 0x2000 + b % 0x2000 : a % 7 == 0 ? 0x80000000u : b % 200;
            if (&kind == &kWav && source->GetPosition() > source->GetDataSize()) break; // SetPosition beyond the end
            if (size > out.size() && source->GetDataSize() > out.size()) break;
            const bool throws = &kind == &kXa && hasStream; // only the reading of blocks catches
            if (throws) stream->mThrows = true;
            log.push_back(source->Read(out.data(), size));
            if (throws) stream->mThrows = false;
            for (size_t w = 0; w < out.size(); w += 4) log.push_back(*reinterpret_cast<const uint32_t *>(&out[w]));
            break;
        }
        case 9:
            if (rereads) log.push_back(opened(source->Rewind()));
            break;
        case 10: {
            const gzsnd::SndDataFormat *const format = source->GetFormat();
            log.push_back(uint32_t(reinterpret_cast<const uint8_t *>(format) - reinterpret_cast<const uint8_t *>(source)));
            break;
        }
        case 11:
            if (rereads) {
                const bool supported = source->IsSupported(); // true without an Open when it is known already
                if (!supported) opened(false);
                log.push_back(supported);
            }
            break;
        case 12: log.push_back(source->SetSupported(a & 1)); break;
        case 13:
            log.push_back(source->GetPosition());
            log.push_back(source->GetDataSize());
            log.push_back(source->IsOpen());
            break;
        case 14:
            // Locked, the position is where the samples are read from.
            // Past the end an .xa source reads nothing.
            log.push_back(source->SetPosition(source->GetDataSize() ? a % (source->GetDataSize() + (&kind == &kXa ? 20 : 0)) : 0));
            break;
        case 15: {
            if (!rereads) break;
            void *data = reinterpret_cast<void *>(uintptr_t(0x5e5e));
            uint32_t size = 0x5e5e;
            if (source->GetDataSize() == 0) break; // the size isn't known yet: Read would take more than there is
            ready = false;
            stale = true;
            log.push_back(CallSlot<bool>(source, kind.mLockSlot, &data, &size));
            log.push_back(data == nullptr ? 0 : data == reinterpret_cast<void *>(uintptr_t(0x5e5e)) ? 1 : 2);
            log.push_back(size);
            if (void *const samples = reinterpret_cast<void *>(uintptr_t(words[kind.mLockedData / 4])))
                std::memset(samples, 0x44, source->GetDataSize()); // nobody has written them
            break;
        }
        case 16:
            if (locked) log.push_back(CallSlot<bool>(source, kind.mUnlockSlot));
            break;
        case 17:
            if (kind.mUnloadSlot) log.push_back(CallSlot<bool>(source, kind.mUnloadSlot));
            else log.push_back(source->Close());
            ready = stale = false;
            break;
        case 18: case 19:
            ready = false;
            if (a % 3 == 0) log.push_back(source->Close());
            stale = source->IsOpen();
            source->SetStream(newStream());
            stream->mSource = source;
            break;
        case 20: {
            static const uint32_t kIids[] = {1, Source::kIid, 0, 2, 0x3afd825e};
            void *found = reinterpret_cast<void *>(uintptr_t(0x5e5e));
            const bool ok = source->QueryInterface(kIids[a % 5], &found);
            log.push_back(ok);
            log.push_back(found == source ? 1 : found == reinterpret_cast<void *>(uintptr_t(0x5e5e)) ? 2 : 3);
            if (ok) log.push_back(source->Release());
            log.push_back(source->SetFileName("a sound"));
            log.push_back(source->GetFileName(nullptr));
            break;
        }
        default: { // an .xa source holds its samples only within a Lock: hand it some, so that Read takes them from there
            if (&kind != &kXa || locked || words[kind.mLockedData / 4] || source->GetDataSize() == 0) break;
            auto *const samples = static_cast<uint8_t *>(::operator new(source->GetDataSize()));
            for (uint32_t w = 0; w < source->GetDataSize(); ++w) samples[w] = uint8_t(w * 7);
            words[kind.mLockedData / 4] = shape::P(samples);
            words[kind.mLockCount / 4] = 1 + a % 2;
            break;
        }
        }
        log.push_back(CallSlot<bool>(source, kind.mIsLockedSlot));
        Dump(log, kind, source, ours);
    }

    // Released to the end; what the source leaves behind is the same on both sides.
    if (rng() % 2) log.push_back(source->AddRef()), log.push_back(source->Release());
    log.push_back(source->Release());
    return log;
}

void Compare(difftest::Context &ctx, const Kind &kind, uint32_t seeds)
{
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        long long blocks[2];
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            const difftest::AllocationCounter counter;
            logs[side] = Run(ctx, kind, seed, side == 1);
            blocks[side] = counter.Blocks();
        }
        const Log &theirs = logs[0], &mine = logs[1];
        ++ctx.cases;
        if (theirs == mine && blocks[0] == blocks[1]) continue;
        if (theirs == mine) {
            ctx.Fail("seed %u: %d blocks left, ours %d", seed, int(blocks[0]), int(blocks[1]));
            return;
        }
        size_t at = 0;
        while (at < theirs.size() && at < mine.size() && theirs[at] == mine[at]) ++at;
        size_t operation = at;
        while (operation > 0 && (theirs[operation - 1] >> 8) != 0xf00000) --operation;
        ctx.Fail("seed %u: word %u of %u/%u (%u after operation %x): %08x, ours %08x", seed, unsigned(at), unsigned(theirs.size()),
                 unsigned(mine.size()), unsigned(at - operation), operation ? theirs[operation - 1] & 0xff : ~0u,
                 at < theirs.size() ? theirs[at] : 0, at < mine.size() ? mine[at] : 0);
        return;
    }
}

} // namespace sndsource_test

using namespace sndsource_test;

DIFF_TEST(SndDataSourceXa_Run, 0xb22549)
{
    // Also reached: 0xb225cd, 0xb225e0, 0xb22602, 0xb2263c, 0xb22668, 0xb22758, 0xb22914, 0xb2298f, 0xb22997, 0xb22a05, 0xb22ae2,
    // 0xb22b06, 0xb22b5c, 0xb22bf1, 0xb22c18, 0xb22c28.
    Compare(ctx, kXa, 3000);
}

DIFF_TEST(SndDataSourceWav_Run, 0xb22c42)
{
    // Also reached: 0xb22c79, 0xb22c8c, 0xb22cab, 0xb22cd5, 0xb22d01, 0xb22d57, 0xb22d85, 0xb22ae2, 0xb22bf1, 0xb22e1e, 0xb22e76,
    // 0xb22e84, 0xb22e94, 0xb22eb2, 0xb22ed5.
    Compare(ctx, kWav, 3000);
}

// Ours only: after a format longer than the one it keeps (a WAVEFORMATEXTENSIBLE), the source finds the samples.
DIFF_TEST(SndDataSourceWav_LongFormat, 0xb22d85)
{
    Sound sound;
    sound.Raw("RIFF", 4);
    sound.Word(0);
    sound.Raw("WAVEfmt ", 8);
    sound.Word(0x28);
    for (uint8_t i = 0; i < 0x18; ++i) sound.mBytes.push_back(i);
    sound.Raw("data\1\0\0\0 the format", 0x10); // which looks like the samples' chunk
    sound.Raw("data", 4);
    sound.Word(8);
    sound.Raw("samples", 8);

    cRZAutoRefCount<cTSAudioResourceMemoryBuffer> buffer(new cTSAudioResourceMemoryBuffer);
    LoadBuffer(*buffer.Get(), sound);
    Log log;
    const cRZAutoRefCount<cGZSndSegmentWavDataSource> source(new cGZSndSegmentWavDataSource);
    source->SetStream(new Stream(buffer.Get(), log, 0, 0));
    char samples[8] = {};
    const bool opened = source->Open();
    const uint32_t read = source->Read(samples, sizeof(samples));
    ++ctx.cases;
    if (!opened || source->GetDataSize() != 8 || read != 8 || std::memcmp(samples, "samples", 8) != 0)
        ctx.Fail("opened %d, %u bytes, %u read", opened, source->GetDataSize(), read);
}
