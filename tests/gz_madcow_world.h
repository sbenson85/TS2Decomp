#pragma once
// fakes: what a MadCow player is given in tests/gz_madcow_player.cpp: movies made up in memory (tests/gz_madcow_streams.h),
// a sound object, frame buffers, the framework, COM registry, graphics system, sound system and clock. Every call they take
// is a line of the world's log, and Describe() adds the player's whole state, so that a side is the text it produced.
//
//   - MovieFile: cIGZFile as cRZFile answers it: a Read past the end gives false and what there was. One Read can be refused
//     (`readsUntilRefusal`): it gives nothing and the file stays where it is.
//   - FakeSound: cIGZSnd after cGZSndEa (0xe800e4): the data source's holder and the elapsed time are faces of it, it plays
//     when told to (after `refusals` refusals) and says how long it has been playing in milliseconds.
//   - FrameBuffer: cIGZBuffer over plain memory, 16 or 32 bits; a buffer made with format 1 takes the screen's.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "gz_madcow_streams.h"
#include "vt_pairs.h"

#include "gz/cGZMadCowPlayer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZCriticalSection.h"
#include "rz/StaticGetters.h"

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace madworld {

using madstream::Below;
using madstream::Rng;

struct MovieFile;
struct FakeSound;
struct FrameBuffer;

struct World {
    std::vector<std::string> log;
    uint64_t now = 1000; // microseconds
    const uint8_t *player = nullptr; // for its lock's count
    bool soundService = true, framework = true;
    uint32_t screenBits = 32;
    int32_t soundsLeft = 1000, buffersLeft = 1000; // objects the COM registry still makes
    int32_t initsLeft = 1000;                      // buffers that still start
    uint32_t refusals = 0;                         // for sounds the registry makes
    int32_t soundLockDepth = 0;
    std::vector<std::unique_ptr<FakeSound>> sounds;
    std::vector<std::unique_ptr<FrameBuffer>> buffers;

    // A call, with whether the player holds its own lock.
    void Log(const char *format, ...)
    {
        char text[400];
        va_list arguments;
        va_start(arguments, format);
        std::vsnprintf(text, sizeof text, format, arguments);
        va_end(arguments);
        const cRZCriticalSection::Block *lock = nullptr;
        if (player) std::memcpy(&lock, player + 0x48, sizeof lock);
        Add(std::string(text) + (lock && lock->lockCount > 0 ? " [locked]" : ""));
    }
    void Note(const std::string &text) { Add(text); }

private:
    void Add(const std::string &text)
    {
        constexpr size_t kEndless = 100000; // a player that reads forever
        log.push_back(text);
        if (log.size() < kEndless) return;
        std::fprintf(stderr, "gz_madcow_world: endless calls, the last: %s\n", text.c_str());
        std::abort();
    }
};
inline World *gWorld;

inline uint32_t Hash(const void *data, size_t bytes)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < bytes; ++i) hash = (hash ^ static_cast<const uint8_t *>(data)[i]) * 16777619u;
    return hash;
}

// ---- The movie ----

struct MovieFile : cIGZFile {
    std::string name;
    std::vector<uint8_t> bytes;
    size_t position = 0;
    bool open = true;
    int32_t readsUntilRefusal = -1; // -1: none is refused
    int32_t refs = 1;

    bool Unexpected(const char *what) const { return gWorld->Log("%s: unexpected %s", name.c_str(), what), false; }

    bool QueryInterface(uint32_t, void **) override { return Unexpected("QueryInterface"); }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override { return --refs; }
    bool Open(uint32_t, uint32_t, uint32_t) override { return Unexpected("Open"); }
    bool IsOpen() const override { return gWorld->Log("%s: IsOpen", name.c_str()), open; }
    bool Close() override { return Unexpected("Close"); }
    int32_t Position() const override { return static_cast<int32_t>(position); }
    uint32_t Length() override { return gWorld->Log("%s: Length", name.c_str()), static_cast<uint32_t>(bytes.size()); }
    bool SetLength(uint32_t) override { return Unexpected("SetLength"); }
    int32_t SeekToBegin() override { return gWorld->Log("%s: SeekToBegin", name.c_str()), position = 0, 0; }
    int32_t SeekToEnd() override { return Unexpected("SeekToEnd"); }
    int32_t SeekToRelativePosition(int32_t offset) override
    {
        gWorld->Log("%s: on by %d", name.c_str(), offset);
        position = static_cast<size_t>(static_cast<int64_t>(position) + offset);
        return static_cast<int32_t>(position);
    }
    int32_t SeekToPosition(int32_t to) override
    {
        gWorld->Log("%s: SeekToPosition %d", name.c_str(), to);
        position = static_cast<size_t>(to);
        return to;
    }
    int32_t Seek(int32_t, uint32_t) override { return Unexpected("Seek"); }
    bool Read(void *out, uint32_t length) override
    {
        if (readsUntilRefusal >= 0 && readsUntilRefusal-- == 0) {
            gWorld->Log("%s: %u at %u refused", name.c_str(), length, static_cast<uint32_t>(position));
            return false;
        }
        const size_t left = position < bytes.size() ? bytes.size() - position : 0;
        const size_t read = length < left ? length : left;
        std::memcpy(out, bytes.data() + position, read);
        gWorld->Log("%s: %u at %u%s", name.c_str(), length, static_cast<uint32_t>(position), read == length ? "" : " fails");
        position += read;
        return read == length;
    }
    bool ReadWithCount(void *, uint32_t &) override { return Unexpected("ReadWithCount"); }
    bool Write(const void *, uint32_t) override { return Unexpected("Write"); }
    bool WriteWithCount(const void *, uint32_t &) override { return Unexpected("WriteWithCount"); }
    bool Flush() override { return Unexpected("Flush"); }
    bool SysFlush() override { return Unexpected("SysFlush"); }
    bool Remove() override { return Unexpected("Remove"); }
    bool Rename(const cIGZString &) override { return Unexpected("Rename"); }
    bool Exists() override { return Unexpected("Exists"); }
    bool Copy(const cIGZString &, uint8_t) override { return Unexpected("Copy"); }
    bool Copy(const cIGZFile *, uint8_t) override { return Unexpected("Copy"); }
    void GetPath(cIGZString &) const override { Unexpected("GetPath"); }
    const cIGZString *GetPath() const override { return Unexpected("GetPath"), nullptr; }
    const char *GetPathCStr() const override { return Unexpected("GetPathCStr"), ""; }
    void SetPath(const cIGZString &) override { Unexpected("SetPath"); }
    void SetPath(const char *) override { Unexpected("SetPath"); }
    bool GetOpenModes(uint32_t *, uint32_t *, uint32_t *) const override { return Unexpected("GetOpenModes"); }
    uintptr_t GetBuffering(int32_t *, int32_t *) const override { return Unexpected("GetBuffering"); }
    bool SetBuffering(int32_t, int32_t) override { return Unexpected("SetBuffering"); }
};

struct MovieShape {
    uint32_t width = 32, height = 32;
    uint32_t pictures = 5;
    uint32_t duration = 0x215555; // 33.3 ms
    uint32_t channels = 0;        // 0: no sound
    uint32_t blocks = 20;         // of each sound chunk
    uint32_t codec = 10;
    bool headerEnds = true;     // the sound header with its end tag
    bool unreferred = true;     // MADe pictures too
    bool strangeOffsets = false; // sound chunks whose channels do not follow each other
};

// The bytes of a movie: the first picture, the sound's header and count, then the other pictures with sound between them.
class MovieWriter {
public:
    MovieWriter(const difftest::Context &ctx, Rng &rng) : mRng(rng), mPictures(ctx, rng, 24) {}

    std::vector<uint8_t> Movie(const MovieShape &shape)
    {
        mBytes.clear();
        mChunks.clear();
        for (uint32_t i = 0; i < shape.pictures; ++i) {
            const bool complete = i == 0 || Below(mRng, 5) == 0;
            Picture(shape, complete ? "MADk" : shape.unreferred && Below(mRng, 3) == 0 ? "MADe" : "MADm");
            if (shape.channels != 0) {
                if (i == 0) {
                    SoundHeader(shape);
                    Tagged("SCCl", {shape.pictures});
                }
                Sound(shape);
            }
            if (Below(mRng, 6) == 0) Unknown();
        }
        if (shape.channels != 0) Tagged("SCEl", {});
        return mBytes;
    }

    void Picture(const MovieShape &shape, const char *tag)
    {
        const std::vector<uint16_t> bits = mPictures.Picture(shape.width, shape.height, tag[3] != 'k', 6);
        const auto size = static_cast<uint32_t>(bits.size() * 2);
        Tagged(tag, {}, 0x18 + size);
        Word(mRng());
        Word(shape.duration);
        Word(shape.width | shape.height << 16);
        Word((1 + Below(mRng, 12)) << 8 | (mRng() & 0xffff00ff)); // the quantiser between bytes nothing reads
        const auto *data = reinterpret_cast<const uint8_t *>(bits.data());
        mBytes.insert(mBytes.end(), data, data + size);
    }

    // One of the values has a tag nobody knows, and bytes that would be a number of channels.
    void SoundHeader(const MovieShape &shape)
    {
        std::vector<uint8_t> values = {'P', 'T', 0, 0, 0x06, 1, 0x65, 0xfd, 0x80, 1, 3, 0x82, 1, static_cast<uint8_t>(shape.channels),
                                       0x8b, 3, 0x82, 1, 7, 0x84, 2, 0x56, static_cast<uint8_t>(0x22 + Below(mRng, 9)), 0x85, 3, 1, 2,
                                       static_cast<uint8_t>(mRng()), 0xfc, 0xa0, 1, static_cast<uint8_t>(shape.codec), 0x8a, 0};
        if (shape.headerEnds) values.insert(values.end(), {0xff, 0x82, 1});
        Tagged("SCHl", {}, 8 + static_cast<uint32_t>(values.size()));
        mBytes.insert(mBytes.end(), values.begin(), values.end());
    }

    void Sound(const MovieShape &shape)
    {
        const uint32_t channelBytes = shape.blocks * madcow::SampleRing::kBytesPerBlock;
        uint32_t offsets[2] = {0, channelBytes + 4};
        uint32_t size = 12 + shape.channels * (4 + 4 + channelBytes);
        const uint32_t strange = shape.strangeOffsets && shape.channels == 2 ? Below(mRng, 3) : 0;
        uint32_t written = channelBytes;
        if (strange == 1) { // both where the first begins: the size is told by the end
            offsets[1] = 0;
            size = 20 + 4 + channelBytes;
        } else if (strange == 2) { // backwards: no sound at all
            offsets[0] = 50, offsets[1] = 20;
            size = 20 + 20;
            written = 0;
        }
        Tagged("SCDl", {shape.blocks * madcow::SampleRing::kSamplesPerBlock}, size);
        for (uint32_t i = 0; i < shape.channels; ++i) Word(offsets[i]);
        for (uint32_t i = 0; i < shape.channels; ++i) {
            Word(mRng());
            const std::vector<uint8_t> data = madstream::AdpcmBlocks(mRng, shape.blocks, true);
            mBytes.insert(mBytes.end(), data.begin(), data.begin() + written);
        }
    }

    // A chunk nobody knows: its size is in words.
    void Unknown()
    {
        const uint32_t words = 2 + Below(mRng, 5);
        Tagged("MVIx", {}, words);
        for (uint32_t i = 2; i < words; ++i) Word(mRng());
    }

    void Tagged(const char *tag, std::initializer_list<uint32_t> words, uint32_t size = 0)
    {
        mChunks.push_back(static_cast<uint32_t>(mBytes.size()));
        mBytes.insert(mBytes.end(), tag, tag + 4);
        Word(size != 0 ? size : 8 + 4 * static_cast<uint32_t>(words.size()));
        for (uint32_t word : words) Word(word);
    }

    // Whether the original reads forever in a movie cut off at `length` (tests/gz_madcow_player.cpp, Narrowings): there is
    // nothing in it, or one to three bytes are left where it looks for a chunk.
    bool ReadsForever(uint32_t length) const
    {
        for (const uint32_t begin : mChunks)
            if (length > begin && length < begin + 4) return true;
        return length == 0;
    }

    std::vector<uint8_t> mBytes;
    std::vector<uint32_t> mChunks; // of mBytes: where each begins

private:
    void Word(uint32_t word)
    {
        for (uint32_t i = 0; i < 4; ++i) mBytes.push_back(static_cast<uint8_t>(word >> 8 * i));
    }

    Rng &mRng;
    madstream::PictureWriter mPictures;
};

// ---- The sound ----

struct FakeSound : cIGZSnd {
    struct Holder : cIGZSndDataSourceHolder {
        FakeSound *sound;
        bool QueryInterface(uint32_t, void **) override { return gWorld->Log("holder: unexpected QueryInterface"), false; }
        uint32_t AddRef() override { return sound->AddRef(); }
        uint32_t Release() override { return sound->Release(); }
        bool SetDataSource(cIGZUnknown *source, uint32_t unused) override
        {
            gWorld->Log("%s: data source %s, %u", sound->name.c_str(),
                        !source ? "none" : reinterpret_cast<const uint8_t *>(source) == gWorld->player + 4 ? "the player" : "strange",
                        unused);
            if (sound->countsSource) {
                if (source) source->AddRef();
                if (sound->source) sound->source->Release();
            }
            sound->source = source;
            return true;
        }
        cIGZUnknown *GetDataSource() override { return gWorld->Log("holder: unexpected GetDataSource"), nullptr; }
    };
    struct Clock : cIGZSndGetElapsedTime {
        FakeSound *sound;
        bool QueryInterface(uint32_t, void **) override { return gWorld->Log("clock: unexpected QueryInterface"), false; }
        uint32_t AddRef() override { return sound->AddRef(); }
        uint32_t Release() override { return sound->Release(); }
        bool GetElapsedTime(uint32_t *elapsed) override
        {
            *elapsed = static_cast<uint32_t>((gWorld->now - sound->began) / 1000);
            gWorld->Log("%s: %u ms", sound->name.c_str(), *elapsed);
            return true;
        }
    };

    std::string name;
    Holder holder;
    Clock clock;
    bool hasHolder = true, hasClock = true; // a sound with no clock never plays
    bool countsSource = false;
    uint32_t refusals = 0;
    bool playing = false;
    uint64_t began = 0;
    cIGZUnknown *source = nullptr;
    int32_t refs = 1;

    explicit FakeSound(std::string text) : name(std::move(text)) { holder.sound = clock.sound = this; }

    uint32_t Unexpected(const char *what) const { return gWorld->Log("%s: unexpected %s", name.c_str(), what), 0; }

    bool QueryInterface(uint32_t riid, void **out) override
    {
        gWorld->Log("%s: QueryInterface %08x", name.c_str(), riid);
        if (riid == cIGZSndDataSourceHolder::kIid && hasHolder)
            *out = static_cast<cIGZSndDataSourceHolder *>(&holder);
        else if (riid == cIGZSndGetElapsedTime::kIid && hasClock)
            *out = static_cast<cIGZSndGetElapsedTime *>(&clock);
        else
            return false;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override { return --refs; }
    bool Init() override { return gWorld->Log("%s: Init", name.c_str()), true; }
    bool Shutdown() override { return gWorld->Log("%s: Shutdown", name.c_str()), playing = false, true; }
    bool Play(uint32_t volume, uint32_t mode, uint32_t c) override
    {
        gWorld->Log("%s: Play %x %u %u", name.c_str(), volume, mode, c);
        if (refusals != 0) return --refusals, false;
        playing = hasClock;
        began = gWorld->now;
        return playing;
    }
    bool IsPlaying() override { return gWorld->Log("%s: IsPlaying", name.c_str()), playing; }
    bool Stop() override { return gWorld->Log("%s: Stop", name.c_str()), playing = false, true; }
    bool UnidentifiedSlot5(uint32_t, uint32_t, uint32_t, uint32_t) override { return Unexpected("slot 5") != 0; }
    bool Finish() override { return Unexpected("Finish") != 0; }
    bool UnidentifiedSlot10() override { return Unexpected("slot 10") != 0; }
    uint32_t UnidentifiedSlot11() override { return Unexpected("slot 11"); }
    uint32_t GetId() override { return Unexpected("GetId"); }
    void SetId(uint32_t) override { Unexpected("SetId"); }
    bool Load() override { return Unexpected("Load") != 0; }
    bool Unload() override { return Unexpected("Unload") != 0; }
    bool IsLoaded() override { return Unexpected("IsLoaded") != 0; }
    bool Pause(uint32_t) override { return Unexpected("Pause") != 0; }
    bool Resume() override { return Unexpected("Resume") != 0; }
    bool IsPaused() override { return Unexpected("IsPaused") != 0; }
    uint32_t GetVolume() override { return Unexpected("GetVolume"); }
    bool SetVolume(uint32_t) override { return Unexpected("SetVolume") != 0; }
    bool FadeTo(uint32_t, uint32_t, uint32_t, uint32_t) override { return Unexpected("FadeTo") != 0; }
    bool IsFading() override { return Unexpected("IsFading") != 0; }
    uint32_t GetPan() override { return Unexpected("GetPan"); }
    bool SetPan(uint32_t) override { return Unexpected("SetPan") != 0; }
    uint32_t UnidentifiedSlot26() override { return Unexpected("slot 26"); }
    bool SetPitch(uint32_t) override { return Unexpected("SetPitch") != 0; }
    uint32_t UnidentifiedSlot28() override { return Unexpected("slot 28"); }
    bool UnidentifiedSlot29(uint32_t, uint32_t) override { return Unexpected("slot 29") != 0; }
    bool UnidentifiedSlot30(uint32_t, uint32_t) override { return Unexpected("slot 30") != 0; }
    uint32_t UnidentifiedSlot31() override { return Unexpected("slot 31"); }
    void UnidentifiedSlot32(uint32_t) override { Unexpected("slot 32"); }
    bool UnidentifiedSlot33(uint32_t) override { return Unexpected("slot 33") != 0; }
    bool UnidentifiedSlot34(int32_t *) override { return Unexpected("slot 34") != 0; }
    bool UnidentifiedSlot35(const char *, uint32_t, uint32_t) override { return Unexpected("slot 35") != 0; }
    bool UnidentifiedSlot36(cIGZString *, uint32_t) override { return Unexpected("slot 36") != 0; }
};

// ---- The buffers ----

struct FrameBuffer : cIGZBuffer {
    static constexpr uint32_t kStride = 80 * 4 + 12; // room for the largest frame a test has
    static constexpr uint32_t kRows = 80;

    std::string name;
    cGZRect bounds = {};
    cGZColorType type{9, 32};
    std::vector<uint8_t> pixels = std::vector<uint8_t>(kStride * (kRows + 1), 0x5a);
    int32_t refs = 1;
    int32_t locks = 0;
    int32_t locksLeft = 1000; // that succeed

    explicit FrameBuffer(std::string text) : name(std::move(text)) {}

    uint32_t Unexpected(const char *what) const { return gWorld->Log("%s: unexpected %s", name.c_str(), what), 0; }
    std::string Pixels() const
    {
        char text[120];
        std::snprintf(text, sizeof text, "%s: %dx%d %08x, %d references, %d locks", name.c_str(), bounds.right, bounds.bottom,
                      Hash(pixels.data(), pixels.size()), refs, locks);
        return text;
    }

    bool QueryInterface(uint32_t, void **) override { return Unexpected("QueryInterface") != 0; }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override { return --refs; }
    bool Init(uint32_t width, uint32_t height, uint32_t format, uint32_t bits) override
    {
        gWorld->Log("%s: Init %u %u %u %u", name.c_str(), width, height, format, bits);
        if (gWorld->initsLeft-- <= 0) return false;
        bounds = {0, 0, static_cast<int32_t>(width), static_cast<int32_t>(height)};
        type = gWorld->screenBits == 16 ? cGZColorType(6, 16) : cGZColorType(9, 32);
        return true;
    }
    bool Shutdown() override { return gWorld->Log("%s: Shutdown", name.c_str()), true; }
    bool Uninitialize() override { return Unexpected("Uninitialize") != 0; }
    bool Lock(uint32_t flags) override
    {
        gWorld->Log("%s: Lock %x", name.c_str(), flags);
        if (locksLeft-- <= 0) return false;
        ++locks;
        return true;
    }
    bool Unlock(uint32_t flags) override { return gWorld->Log("%s: Unlock %x", name.c_str(), flags), --locks, true; }
    bool IsLocked() override { return Unexpected("IsLocked") != 0; }
    uint32_t GetWidth() override { return static_cast<uint32_t>(bounds.right); }
    uint32_t GetHeight() override { return static_cast<uint32_t>(bounds.bottom); }
    cGZRect GetBounds() override { return Unexpected("GetBounds"), bounds; }
    const cGZRect *GetBoundsPtr() override { return &bounds; }
    uint32_t GetMemoryUsage() override { return Unexpected("GetMemoryUsage"); }
    cGZColorType GetColorType() override { return Unexpected("GetColorType"), type; }
    cGZColorType GetNativeColorType() override { return gWorld->Log("%s: GetNativeColorType", name.c_str()), type; }
    uint32_t GetBitsPerPixel() override { return type.bits; }
    uint32_t GetBytesPerPixel() override { return Unexpected("GetBytesPerPixel"); }
    bool Fill(uint32_t, const cGZRect *) override { return Unexpected("Fill") != 0; }
    bool FillCoords(uint32_t, int32_t, int32_t, int32_t, int32_t, const cGZRect *) override { return Unexpected("FillCoords") != 0; }
    bool FillRect(uint32_t, const cGZRect *, const cGZRect *) override { return Unexpected("FillRect") != 0; }
    uint32_t GetPixel(uint32_t, uint32_t) override { return Unexpected("GetPixel"); }
    void SetPixel(uint32_t, uint32_t, uint32_t) override { Unexpected("SetPixel"); }
    void SetTransparency(uint32_t) override { Unexpected("SetTransparency"); }
    bool GetTransparency() override { return Unexpected("GetTransparency") != 0; }
    bool IsPixelTransparent(uint32_t, uint32_t) override { return Unexpected("IsPixelTransparent") != 0; }
    bool GetTransparentColor(uint32_t *) override { return Unexpected("GetTransparentColor") != 0; }
    void RemoveTransparency() override { Unexpected("RemoveTransparency"); }
    bool DrawLine(int32_t, int32_t, int32_t, int32_t, uint32_t, int32_t) override { return Unexpected("DrawLine") != 0; }
    bool Blt(cIGZBuffer *, const cGZRect *, const cGZRect *, const cGZRect *) override { return Unexpected("Blt") != 0; }
    uint32_t ConvertRGBValueToNative(uint8_t, uint8_t, uint8_t) override { return Unexpected("ConvertRGBValueToNative"); }
    bool ConvertNativeValueToRGB(uint32_t, uint8_t *, uint8_t *, uint8_t *) override { return Unexpected("ConvertNativeValueToRGB") != 0; }
    uint32_t ConvertRGBAValueToNative(uint8_t, uint8_t, uint8_t, uint8_t) override { return Unexpected("ConvertRGBAValueToNative"); }
    bool ConvertNativeValueToRGBA(uint32_t, uint8_t *, uint8_t *, uint8_t *, uint8_t *) override { return Unexpected("ConvertNativeValueToRGBA") != 0; }
    void *GetColorSurfaceBits() override { return pixels.data(); }
    uint32_t GetColorSurfaceStride() override { return kStride; }
    uint32_t GetChangeCounter() override { return Unexpected("GetChangeCounter"); }
    cIGZUnknown *GetHardwareCache() override { return Unexpected("GetHardwareCache"), nullptr; }
    bool SetHardwareCache(cIGZUnknown *) override { return Unexpected("SetHardwareCache") != 0; }
    bool IsReady() override { return Unexpected("IsReady") != 0; }
};

// ---- The services ----

// An object with only the slots a player calls; any other call stops the test.
struct Service {
    void *const *table;
};
inline void __fastcall NoSuchSlot(Service *)
{
    std::fprintf(stderr, "gz_madcow_world: a service's slot that has no stand-in was called\n");
    std::abort();
}
template <unsigned N> struct ServiceTable {
    void *slots[N];
    ServiceTable(std::initializer_list<std::pair<unsigned, const void *>> given)
    {
        for (void *&slot : slots) slot = const_cast<void *>(shape::CodeOf(&NoSuchSlot));
        for (const auto &[slot, code] : given) slots[slot] = const_cast<void *>(code);
    }
};

struct SoundLock : cIGZCriticalSection {
    int32_t Release() override { return gWorld->Log("sound lock: unexpected Release"), 0; }
    int32_t Lock() override { return gWorld->Log("sound lock: locked"), ++gWorld->soundLockDepth; }
    int32_t Unlock() override { return gWorld->Log("sound lock: unlocked"), --gWorld->soundLockDepth; }
    int32_t TryLock() override { return gWorld->Log("sound lock: unexpected TryLock"), 0; }
    int32_t IsValid() override { return 1; }
    int32_t IsLocked() override { return gWorld->soundLockDepth; }
};
inline SoundLock gSoundLock;

inline uint32_t __fastcall ReleaseSoundSystem(Service *) { return gWorld->Log("sound system: Release"), 1; }
inline cIGZCriticalSection *__fastcall GetSoundLock(Service *) { return gWorld->Log("sound system: GetLock"), &gSoundLock; }
inline ServiceTable<55> gSoundSystemTable{{2, shape::CodeOf(&ReleaseSoundSystem)}, {41, shape::CodeOf(&GetSoundLock)}};
inline Service gSoundSystem{gSoundSystemTable.slots};

inline bool __fastcall GetSystemService(Service *, void *, uint32_t id, uint32_t iid, void **out)
{
    gWorld->Log("framework: service %08x %08x", id, iid);
    if (id != 0x23cecba0 || iid != 0x106077d2 || !gWorld->soundService) return false;
    *out = &gSoundSystem;
    return true;
}
inline ServiceTable<64> gFrameworkTable{{5, shape::CodeOf(&GetSystemService)}};
inline Service gFramework{gFrameworkTable.slots};

inline cGZColorType *__fastcall GetScreenColorType(Service *, void *, cGZColorType *out)
{
    gWorld->Log("graphics: GetScreenColorType");
    *out = {gWorld->screenBits == 16 ? 6u : 9u, gWorld->screenBits};
    return out;
}
inline ServiceTable<69> gGraphicsTable{{9, shape::CodeOf(&GetScreenColorType)}};
inline Service gGraphics{gGraphicsTable.slots};

inline uint32_t __fastcall GetClassObject(Service *, void *, uint32_t classId, uint32_t iid, void **out)
{
    gWorld->Log("registry: %08x %08x", classId, iid);
    if (classId == 0xa99b181a && iid == cIGZSnd::kIid && gWorld->soundsLeft > 0) {
        --gWorld->soundsLeft;
        auto &sound = gWorld->sounds.emplace_back(std::make_unique<FakeSound>("made sound " + std::to_string(gWorld->sounds.size())));
        sound->refusals = gWorld->refusals;
        *out = static_cast<cIGZSnd *>(sound.get());
        return true;
    }
    if (classId == 0xc470d325 && iid == cIGZBuffer::kIid && gWorld->buffersLeft > 0) {
        --gWorld->buffersLeft;
        *out = static_cast<cIGZBuffer *>(
            gWorld->buffers.emplace_back(std::make_unique<FrameBuffer>("frame " + std::to_string(gWorld->buffers.size()))).get());
        return true;
    }
    return false;
}
inline ServiceTable<16> gRegistryTable{{3, shape::CodeOf(&GetClassObject)}};
inline Service gRegistry{gRegistryTable.slots};
inline Service *__cdecl StandGZCOM() { return &gRegistry; }

inline int32_t __cdecl StandCounter(uint64_t *out) { return *out = gWorld->now, 1; }
inline void StandCounterOurs(uint64_t *out) { *out = gWorld->now; }

// The game's globals set to these fakes for a scope.
struct Environment {
    Environment()
    {
        cells.Set(0x10c9378, gWorld->framework ? static_cast<const void *>(&gFramework) : nullptr);
        cells.Set(0x10f51a4, static_cast<const void *>(&gGraphics));
        cells.Set(cRZStopwatch::kOverheadRva, 0u);
        cells.Set(cRZStopwatch::kOverheadRva + 4, 0u);
        for (uint32_t i = 0; i < 5; ++i) cells.Set(cRZStopwatch::kScalesRva + 4 * i, 0x3f800000u); // a count is a microsecond
        cRZStopwatch::sPerformanceCounterOverride = &StandCounterOurs;
    }
    ~Environment() { cRZStopwatch::sPerformanceCounterOverride = saved; }

    drawfx::Cells cells;
    shape::StandIn registry{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::CodePatch counter{0x1c95c4, shape::CodeOf(&StandCounter)};
    cRZStopwatch::CounterFn saved = cRZStopwatch::sPerformanceCounterOverride;
};

// ---- The player ----

template <class T> const T &At(const void *object, size_t offset)
{
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(object) + offset);
}

struct OriginalPicture { // the header is a vector of its own in the original
    std::vector<uint8_t> header;
    std::vector<uint8_t> data;
    const uint8_t *Header() const { return header.data(); }
};
struct OurPicture {
    uint8_t header[0x18];
    std::vector<uint8_t> data;
    const uint8_t *Header() const { return header; }
};

template <class Picture> std::string DescribePictures(const void *player)
{
    std::string text = "  pictures";
    char part[80];
    for (const auto &[number, picture] : At<std::map<uint32_t, Picture>>(player, 0xe8)) {
        std::snprintf(part, sizeof part, " %u:%08x/%u:%08x", number, Hash(picture.Header(), 0x18), static_cast<uint32_t>(picture.data.size()),
                      Hash(picture.data.data(), picture.data.size()));
        text += part;
    }
    return text;
}

// The player's fields, pointers as what they point at. `ours`: which side's picture records.
inline void Describe(const void *player, bool ours, const std::vector<const MovieFile *> &files, bool pictures = true)
{
    char text[600];
    const auto fileName = [&files](const void *at) -> std::string {
        if (!at) return "none";
        for (const MovieFile *file : files)
            if (static_cast<const cIGZFile *>(file) == at) return file->name;
        return "strange";
    };
    const auto soundOf = [player](size_t offset) -> const char * { return At<void *>(player, offset) ? "some" : "none"; };

    struct Queued {
        uint32_t mode;
        const void *file;
    };
    std::string queue;
    for (const Queued &queued : At<std::deque<Queued>>(player, 8)) queue += " " + fileName(queued.file) + "/" + std::to_string(queued.mode);
    std::snprintf(text, sizeof text, "  count %d init %u file %s lock %s length %u stoppable %u %x %x queue%s", At<int32_t>(player, 0x1c),
                  At<uint8_t>(player, 0x20), fileName(At<void *>(player, 0x40)).c_str(), soundOf(0x4c), At<uint32_t>(player, 0x50),
                  At<uint8_t>(player, 0x54), At<uint32_t>(player, 0x58), At<uint32_t>(player, 0x5c), queue.c_str());
    gWorld->Note(text);

    using Triple = std::array<uint32_t, 3>;
    std::vector<Triple> words = At<std::vector<Triple>>(player, 0x60);
    std::string heap;
    if (!words.empty()) heap = " first " + std::to_string(words.front()[0]);
    std::sort(words.begin(), words.end());
    for (const Triple &word : words)
        heap += " " + std::to_string(word[0]) + "," + std::to_string(word[1]) + "," + std::to_string(word[2]);
    gWorld->Note("  words" + heap);

    const auto &planes = At<std::array<std::vector<uint8_t>, 2>>(player, 0x7c);
    std::snprintf(text, sizeof text, "  planes %u:%08x %u:%08x current %u previous %u header %u pairs %u rows %u time %llu decoded %u",
                  static_cast<uint32_t>(planes[0].size()), Hash(planes[0].data(), planes[0].size()), static_cast<uint32_t>(planes[1].size()),
                  Hash(planes[1].data(), planes[1].size()), At<uint32_t>(player, 0x94), At<uint32_t>(player, 0x98), At<uint8_t>(player, 0x9c),
                  At<uint32_t>(player, 0xa0), At<uint32_t>(player, 0xa4), At<uint64_t>(player, 0xa8), At<uint32_t>(player, 0xb0));
    gWorld->Note(text);

    std::string rest = "  rest";
    for (size_t offset : {0xb8, 0xbc, 0xc0, 0xc4, 0xc8, 0xcc, 0xd0, 0xd4, 0xd8, 0xdc, 0xe0, 0xfc, 0x100, 0x104, 0x108, 0x124, 0x128, 0x12c, 0x130,
                          0x134})
        rest += " " + std::to_string(At<uint32_t>(player, offset));
    std::snprintf(text, sizeof text, "%s silenced %u spare %u enabled %u frame %s sound %s clock %s channels %08x %08x", rest.c_str(),
                  At<uint8_t>(player, 0xb4), static_cast<uint32_t>(At<std::vector<uint8_t>>(player, 0x70).size()), At<uint8_t>(player, 0xf8),
                  soundOf(0xe4), soundOf(0xf0), soundOf(0xf4),
                  Hash(At<std::vector<uint8_t>>(player, 0x10c).data(), At<std::vector<uint8_t>>(player, 0x10c).size()),
                  Hash(At<std::vector<uint8_t>>(player, 0x118).data(), At<std::vector<uint8_t>>(player, 0x118).size()));
    gWorld->Note(text);

    const auto &ring = At<madcow::SampleRing>(player, 0x138);
    const int16_t *const begin = ring.mSamples.data();
    std::snprintf(text, sizeof text, "  ring %u read %d write %d history %d %d %d %d", static_cast<uint32_t>(ring.mSamples.size()),
                  begin ? static_cast<int>(ring.mRead - begin) : -1, begin ? static_cast<int>(ring.mWrite - begin) : -1, ring.mHistory[0].odd,
                  ring.mHistory[0].even, ring.mHistory[1].odd, ring.mHistory[1].even);
    gWorld->Note(text);
    if (pictures) gWorld->Note(ours ? DescribePictures<OurPicture>(player) : DescribePictures<OriginalPicture>(player));
}

// The first line the two sides differ in.
inline bool SameLogs(difftest::Context &ctx, const std::vector<std::string> &original, const std::vector<std::string> &ours, const char *what,
                     uint32_t seed)
{
    size_t i = 0;
    while (i < original.size() && i < ours.size() && original[i] == ours[i]) ++i;
    if (i == original.size() && i == ours.size()) return true;
    std::string step = "(start)";
    for (size_t k = 0; k < i; ++k)
        if (original[k].starts_with("> ")) step = original[k];
    ctx.Fail("%s seed %u, line %u of %u/%u, %.80s: original %.200s | ours %.200s", what, seed, static_cast<uint32_t>(i),
             static_cast<uint32_t>(original.size()), static_cast<uint32_t>(ours.size()), step.c_str(),
             i < original.size() ? original[i].c_str() : "(no more)", i < ours.size() ? ours[i].c_str() : "(no more)");
    return false;
}

} // namespace madworld
