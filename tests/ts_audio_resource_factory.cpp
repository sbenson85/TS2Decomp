// Differential tests for the resources of the audio system (lane 261225zq): cTSAudioResourceFactory, the two resources only it
// makes, cTSAudioResourceSoundPlaylist and cTSAudioResourceSoundMetaData, and cTSAudioResourceFileNameToResKeyConverter, all
// in src/audio/. See hit_audio_resources.h for how the sides run: the image's factory and converter are made by the image's own
// creators (0x22ecd9, 0x233ce5) and called through the game's vtables, and so is everything they make.
//
// The records and streams are fakes that log. The framework's property set serializer (0x2425ad Read, 0x242899 Write, tested by
// gz_property_set_uint32*.cpp) is a stand-in on both sides that logs and answers.
//
// Compared: every result, the calls with their arguments, every fake's count, the resources field by field and their vtables,
// and what is left on the heap.
//
// Narrowings:
// - 0x22ed4f (Write): the resource has cITSAudioResource. 0x22ed98 calls it unasked otherwise; the resource manager hands the
//   factory what the factory made.
// - 0x242fda (Read of a playlist): a record is made of words, as Write makes it, and of two at least: 0x243040 takes the
//   version of a shorter one from behind its buffer. AudioResourcePlaylist_ShortRecord has what ours does then
//   (DEVIATION(ub-fix) in the source).
#include "fuzz_helpers.h"
#include "hit_audio_resources.h"

#include "audio_music_fixture.h"

#include "audio/cTSAudioResourceFactory.h"
#include "audio/cTSAudioResourceFileNameToResKeyConverter.h"
#include "audio/cTSAudioResourceSoundMetaData.h"
#include "audio/cTSAudioResourceSoundPlaylist.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySetSerializer.h"

#include <array>
#include <iterator>
#include <string>

namespace {

using namespace hitfx;
using Factory = cTSAudioResourceFactory;
using Playlist = cTSAudioResourceSoundPlaylist;
using MetaData = cTSAudioResourceSoundMetaData;
using Converter = cTSAudioResourceFileNameToResKeyConverter;

const vtpair::Entry kPairs[] = {
    {"cTSAudioResourceFactory", 0xdab434, [] { return OurTable<Factory, 0>(); }},
    {"cTSAudioResourceFactory+8", 0xdab450, [] { return OurTable<Factory, 8>(); }},
    {"cTSAudioResourceSoundPlaylist", 0xdadc94, [] { return OurTable<Playlist, 0>(); }},
    {"cTSAudioResourceSoundPlaylist+8", 0xdadcb0, [] { return OurTable<Playlist, 8>(); }},
    {"cTSAudioResourceSoundPlaylist+0x48", 0xdadcf0, [] { return OurTable<Playlist, 0x48>(); }},
    {"cTSAudioResourceSoundPlaylist+0x4c", 0xdadd24, [] { return OurTable<Playlist, 0x4c>(); }},
    {"cTSAudioResourceSoundMetaData", 0xdadb94, [] { return OurTable<MetaData, 0>(); }},
    {"cTSAudioResourceSoundMetaData+0x18", 0xdadbd4, [] { return OurTable<MetaData, 0x18>(); }},
    {"cTSAudioResourceSoundMetaData+0x1c", 0xdadc08, [] { return OurTable<MetaData, 0x1c>(); }},
    {"cTSAudioResourceFileNameToResKeyConverter", 0xdabc10, [] { return OurTable<Converter, 0>(); }},
};
REGISTER_VT_PAIRS(kPairs);

enum : unsigned { kSegment, kExtensions, kFields };

template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }
void *Face(void *object, uint32_t offset) { return static_cast<uint8_t *>(object) + offset; }

int gSide;

// ---- the record a resource is read from ----

std::vector<uint32_t> gContent;

void MakeContent(std::mt19937 &rng)
{
    const difftest::NotCounted bookkeeping;
    const uint32_t versions[] = {1, 1, 0x38, 0x38, 0x38, 0, 0x39};
    gContent = {versions[rng() % std::size(versions)], uint32_t(rng())}; // the number of sounds is not looked at
    for (uint32_t i = rng() % 9; i > 0; --i) gContent.push_back(rng() % 4 ? rng() : 0);
}

// The stream of the record; its fields are one interface further.
class ContentStream : public InStream {
public:
    bool hasFields = true;
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid != 0xc56b8f08 || !hasFields) return InStream::QueryInterface(riid, out);
        ++F(kFields).refs;
        *out = &F(kFields);
        return true;
    }
};

void SetUpRecord()
{
    F(kFields).Set(52, "", uint32_t(gContent.size() * 4)); // GetSize
    F(kFields).Set(27, "xd", 0, [](Obj *, uint32_t *a) {   // GetFieldVoid
        if (a[1] > gContent.size() * 4) Unexpected("a read past the record");
        std::memcpy(At<void>(a[0]), gContent.data(), a[1]);
        return 0x5501u;
    });
}

// ---- the serializer ----

const void *gStream; // the one it is given
uint32_t gSerializerAnswer;
uint32_t LogSerializer(uint32_t event, const void *self, const void *stream, uint32_t set, uint32_t binary)
{
    Ev(event);
    for (const uint32_t at : {4, 8, 0xc}) Ev(shape::Word(self, at)); // built: no delegates, no references
    Ev(stream == gStream);
    Ev(vtpair::IsTableOf(shape::Word(At<void>(set), 0), gSide ? vtpair::Side::Ours : vtpair::Side::Original, 0xdadb94));
    Ev(binary);
    return gSerializerAnswer;
}
uint32_t __fastcall StandRead(void *self, void *, void *stream, uint32_t set) { return LogSerializer(0x51, self, stream, set, 0); }
uint32_t __fastcall StandWrite(void *self, void *, void *stream, uint32_t set, uint8_t binary)
{
    return LogSerializer(0x52, self, stream, set, binary);
}
struct Environment {
    Heap heap;
    musicfx::Seeds seeds;
    static void *const *SerializerTable()
    {
        static cGZPropertySetSerializerUint32 serializer;
        return shape::VTableAt(&serializer, 0);
    }
    shape::StandIn read{0x2425ad, shape::VirtualMemberCode(&cGZPropertySetSerializerUint32::Read, SerializerTable()), &StandRead};
    shape::StandIn write{0x242899, shape::VirtualMemberCode(&cGZPropertySetSerializerUint32::Write, SerializerTable()), &StandWrite};
    explicit Environment(difftest::Context &ctx) : heap(ctx) {}
};

// ---- the resources ----

constexpr uint32_t kInterfaces[] = {
    cITSAudioResource::kIid, 0x456b8f1d /* cIGZPersistResource */, 1, cITSAudioSoundPlaylist::kIid, 0xebb10cdd /* the property set */, 0x99,
};
constexpr uint32_t kTypes[] = {Playlist::kType, Playlist::kType, Playlist::kType, MetaData::kType, MetaData::kType, 0x12345678};

struct ClassFacts {
    std::array<uint32_t, 4> faces; // 0 past the first: no more
    uint32_t persist, resource;    // the faces of those interfaces
    unsigned deletingSlot;
};
constexpr ClassFacts kPlaylistFacts{{0, 8, 0x48, 0x4c}, 0x48, 0x4c, 3};
constexpr ClassFacts kMetaDataFacts{{0, 0x18, 0x1c, 0}, 0x18, 0x1c, 13};

void LogResource(void *object, uint32_t type)
{
    if (type == Playlist::kType) {
        auto *const playlist = static_cast<Playlist *>(object);
        LogVTable(object, 0, gSide, 0xdadc94);
        LogVTable(object, 8, gSide, 0xdadcb0);
        LogVTable(object, 0x48, gSide, 0xdadcf0);
        LogVTable(object, 0x4c, gSide, 0xdadd24);
        LogKey(playlist->mKey);
        for (const uint32_t at : {4, 0xc, 0x18, 0x1c}) Ev(shape::Word(object, at));
        Ev(uint8_t(shape::Word(object, 0x10))); // whether Init ran
        Ev(uint32_t(playlist->mSoundIds.size()));
        for (const uint64_t id : playlist->mSoundIds) Ev(uint32_t(id)), Ev(uint32_t(id >> 32));
    } else {
        auto *const data = static_cast<MetaData *>(object);
        LogVTable(object, 0, gSide, 0xdadb94);
        LogVTable(object, 0x18, gSide, 0xdadbd4);
        LogVTable(object, 0x1c, gSide, 0xdadc08);
        LogKey(data->mKey);
        Ev(data->mRefCount);
        for (const cGZPropertyEntry &entry : data->mEntries) Ev(entry.mKey), Ev(shape::Word(entry.mValue, 4));
    }
}

uint32_t gRead, gWritten, gFailedReads;

// The resource's own functions, through every face.
void UseResource(void *object, uint32_t type, std::mt19937 &rng)
{
    const ClassFacts &facts = type == Playlist::kType ? kPlaylistFacts : kMetaDataFacts;
    const auto anyFace = [&] {
        const uint32_t offset = facts.faces[rng() % 4];
        return Face(object, offset);
    };
    void *const persist = Face(object, facts.persist), *const resource = Face(object, facts.resource);
    for (uint32_t step = rng() % 8; step > 0; --step) {
        const unsigned operation = rng() % 9;
        Ev(operation);
        switch (operation) {
        case 0: {
            void *out = At<void>(kUntouched);
            const bool answered = CallSlot<bool>(anyFace(), 0, kInterfaces[rng() % std::size(kInterfaces)], &out);
            Ev(answered);
            Ev(P(out) == kUntouched ? kUntouched : P(out) - P(object));
            if (answered) Ev(CallSlot<uint32_t>(anyFace(), 2));
            break;
        }
        case 1: {
            const cGZPersistResourceKey key = RandomKey(rng);
            const bool byResource = rng() % 2;
            Ev(CallSlot<bool>(byResource ? resource : persist, byResource ? 3 : 4, &key));
            break;
        }
        case 2: {
            cGZPersistResourceKey key{};
            Ev(CallSlot<void *>(persist, 3, &key) == &key);
            LogKey(key);
            break;
        }
        case 3: CallPlainSlots(persist, {{5, 0, 'w'}, {6, 0, 'w'}, {7, 0, 'w'}, {11, 0, 'w'}}, rng); break;
        case 4: CallPlainSlots(persist, {{8, 1, 'b'}, {9, 1, 'b'}, {10, 1, 'b'}}, rng); break;
        case 5: {
            OutStream stream;
            gStream = &stream;
            gSerializerAnswer = rng() % 3 ? 0x5501 : 0x5500;
            Ev(CallSlot<bool>(resource, 5, static_cast<cIGZOStream *>(&stream), uint32_t(rng()), uint32_t(rng())));
            Ev(uint32_t(stream.refs));
            break;
        }
        case 6: {
            MakeContent(rng);
            SetUpRecord();
            ContentStream stream;
            stream.hasFields = rng() % 5 != 0;
            gStream = &stream;
            gSerializerAnswer = rng() % 3 ? 0x5501 : 0x5500;
            const bool read = CallSlot<bool>(resource, 4, static_cast<cIGZIStream *>(&stream), uint32_t(rng()), uint32_t(rng()));
            gRead += read;
            Ev(read);
            Ev(uint32_t(stream.refs));
            break;
        }
        case 7:
            if (type == MetaData::kType) {
                uint32_t key = rng() % 5;
                gz::AnyUint32 number(rng());
                Ev(CallSlot<bool>(object, 3, &key, &number));
            } else {
                Ev(CallSlot<bool>(Face(object, 8), 7, uint64_t(rng()) << 32 | rng()));
            }
            break;
        default: {
            const uint32_t count = CallSlot<uint32_t>(anyFace(), 1);
            Ev(count);
            Ev(CallSlot<uint32_t>(anyFace(), 2));
        }
        }
        LogResource(object, type);
    }
}

// What a creation gave out: logged, used and let go. By reference: the call that sets `out` is an argument too.
void UseMade(bool answered, void *const &out, uint32_t riid, uint32_t type, std::mt19937 &rng)
{
    Ev(answered);
    Ev(P(out) == kUntouched);
    if (P(out) == kUntouched) return;
    gFailedReads += !answered;
    void *persist = nullptr;
    Ev(CallSlot<bool>(out, 0, 0x456b8f1du, &persist));
    const ClassFacts &facts = type == Playlist::kType ? kPlaylistFacts : kMetaDataFacts;
    void *const object = static_cast<uint8_t *>(persist) - facts.persist;
    Ev(riid);
    Ev(P(out) - P(object));
    LogResource(object, type);
    Ev(CallSlot<uint32_t>(persist, 2));
    UseResource(object, type, rng);
    if (rng() % 3) {
        Ev(CallSlot<uint32_t>(out, 2));
    } else {
        Ev(CallSlot<void *>(object, facts.deletingSlot, 0u) == object);
        ::operator delete(object);
    }
}

} // namespace

// 0x22ecd9 0x22eabc 0x22eae2 0x22eaf4 0x22eb13 0x22ebd8 0x22ed1c 0x22ed4f; the playlist's 0x242edd 0x242f26 0x242f46 0x242f85
// 0x242fda 0x243110; the definition's 0x241eea 0x241fb0 0x242007 0x2424fa 0x2427be 0x242e50; both's 0x242036 0x242862 0x242060.
DIFF_TEST(TSAudioResourceFactory_Run, 0x22ecd9)
{
    CheckSlots(ctx, 0xdab434, {{0, 0x22ed1c}, {3, 0x22eaf4}});
    CheckSlots(ctx, 0xdab450, {{3, 0x22eb13}, {4, 0x22ebd8}, {5, 0x1474b0}, {6, 0x22ed4f}});
    CheckSlots(ctx, 0xdadc94, {{0, 0x242f85}, {3, 0x242f46}});
    CheckSlots(ctx, 0xdadcf0, {{3, 0x242036}, {4, 0x242862}});
    CheckSlots(ctx, 0xdadd24, {{4, 0x242fda}, {5, 0x243110}});
    CheckSlots(ctx, 0xdadb94, {{0, 0x2424fa}, {13, 0x242007}});
    CheckSlots(ctx, 0xdadbd4, {{3, 0x242036}, {4, 0x242862}, {11, 0x242060}});
    CheckSlots(ctx, 0xdadc08, {{4, 0x2427be}, {5, 0x242e50}});
    Environment environment(ctx);
    gContent.reserve(16);
    gRead = gWritten = gFailedReads = 0;
    for (const uint32_t seed : fuzz::Seeds(6000)) {
        if (!ctx.failures.empty()) break;
        Compare(ctx, "factory", seed, [&](int side) {
            gSide = side;
            std::mt19937 rng(seed);
            void *const factory = side ? static_cast<void *>(Factory::Create()) : ctx.Original<void *(__cdecl *)()>(0x22ecd9)();
            void *const object = static_cast<uint8_t *>(factory) - 8;
            LogVTable(object, 0, side, 0xdab434);
            LogVTable(object, 8, side, 0xdab450);
            Ev(shape::Word(object, 4));
            Ev(CallSlot<uint32_t>(factory, 1));
            for (int step = 0; step < 4; ++step) {
                const uint32_t type = kTypes[rng() % std::size(kTypes)];
                const uint32_t riid = kInterfaces[rng() % std::size(kInterfaces)];
                const uint32_t a = rng(), b = rng();
                void *out = At<void>(kUntouched);
                const unsigned operation = rng() % 6;
                Ev(operation);
                switch (operation) {
                case 0: {
                    void *const face = rng() % 2 ? factory : object;
                    const bool answered = CallSlot<bool>(face, 0, std::array{1u, Factory::kFactoryIid, 0x99u}[rng() % 3], &out);
                    Ev(answered);
                    Ev(P(out) == kUntouched ? kUntouched : P(out) - P(object));
                    if (answered) Ev(CallSlot<uint32_t>(face, 2));
                    break;
                }
                case 1: CallPlainSlots(factory, {Slot{5, 2, 'b'}}, rng); break;
                case 2: UseMade(CallSlot<bool>(factory, 4, type, riid, &out, a, b), out, riid, type, rng); break;
                case 3: {
                    void *made = nullptr;
                    if (!CallSlot<bool>(factory, 4, type, 1u, &made, a, b)) break;
                    OutStream stream;
                    stream.answers = rng() % 6 != 0;
                    gStream = &stream;
                    gSerializerAnswer = rng() % 3 ? 0x5501 : 0x5500;
                    const bool written = CallSlot<bool>(factory, 6, made, static_cast<cIGZUnknown *>(&stream));
                    gWritten += written;
                    Ev(written);
                    Ev(uint32_t(stream.refs));
                    Ev(CallSlot<uint32_t>(made, 2));
                    break;
                }
                default: {
                    MakeContent(rng);
                    SetUpRecord();
                    ContentStream stream;
                    stream.answers = rng() % 6 != 0;
                    stream.hasFields = rng() % 6 != 0;
                    gStream = &stream;
                    gSerializerAnswer = rng() % 3 ? 0x5501 : 0x5500;
                    Record record;
                    record.key = RandomKey(rng);
                    record.key.type = type;
                    record.stream = &stream;
                    UseMade(CallSlot<bool>(factory, 3, static_cast<cIGZPersistDBRecord *>(&record), riid, &out, a, b), out, riid, type,
                            rng);
                    Ev(uint32_t(stream.refs));
                }
                }
            }
            if (rng() % 2) {
                Ev(CallSlot<uint32_t>(rng() % 2 ? factory : object, 2));
            } else {
                Ev(CallSlot<void *>(object, 3, 0u) == object);
                ::operator delete(object);
            }
        });
    }
    fuzz::RequireOccurred(ctx, "a resource read by itself", gRead, 300);
    fuzz::RequireOccurred(ctx, "a resource written", gWritten, 500);
    fuzz::RequireOccurred(ctx, "a resource given out though it was not read", gFailedReads, 100);
}

// Ours only: a record without its two words is refused, and no sound comes of it.
DIFF_TEST(AudioResourcePlaylist_ShortRecord, 0x242fda)
{
    Environment environment(ctx);
    for (uint32_t words = 0; words < 2; ++words) {
        svcfx::ResetAll();
        gContent.assign(words, 1);
        SetUpRecord();
        ContentStream stream;
        Playlist playlist;
        ++ctx.cases;
        if (playlist.Read(&stream, 0, 0) || !playlist.mSoundIds.empty() || stream.refs || F(kFields).refs != 1000)
            ctx.Fail("a record of %u words was read", words);
    }
}

// ---- cTSAudioResourceFileNameToResKeyConverter ----

namespace {

const char *const kFileNames[] = {
    "music.mp3",
    "abcdef01.mp3",
    "ABCDEF01.xa",
    "name_0012abcd.wav",
    "0012abcd_name.wav",
    "12345678abcdef09.xa",
    "00000000.mp3",
    "name00000000.mp3",
    "00000000name.mp3",
    "1234567.mp3",
    "g1234567.mp3",
    "1234567g.mp3",
    "0x123456.mp3",
    "123456780x123456.mp3",
    "C:\\Sounds\\ffffffff.MP3",
    "C:\\Sounds\\two.dots.8badf00d.xa",
    "C:\\deadbeef\\Short.wav",
    "C:\\Sounds\\noextension",
    "Sub\\MiXeD cAsE name.mp3",
    ".mp3",
};

uint32_t ExtensionType(Obj *, uint32_t *a)
{
    const std::string extension = At<const cIGZString>(a[0])->ToChar();
    propfx::LogText(extension.c_str());
    if (extension.empty() || extension == ".wav") return 0x5500;
    *At<uint32_t>(a[1]) = uint32_t(extension.size()) * 0x01010101u + uint8_t(extension[1]);
    return 0x5501;
}

} // namespace

// 0x233ce5 0x233993 0x2339a0 0x2339a7 0x2339c6 0x233b39 0x233c13 0x233ea0 and the folded 0x234055 0x148fb0 0x1f6db0 0x1f6b00
// 0x147110.
DIFF_TEST(AudioResourceFileNameToResKeyConverter_Run, 0x233ce5)
{
    CheckSlots(ctx, 0xdabc10,
               {{0, 0x234055}, {1, 0x148fb0}, {2, 0x1f6db0}, {3, 0x1f6b00}, {4, 0x2339c6}, {5, 0x147110}, {6, 0x2339a7}, {7, 0x233b39},
                {8, 0x233c13}, {9, 0x233ea0}});
    Heap heap(ctx);
    const CurrentDirectory current;
    for (const uint32_t seed : fuzz::Seeds(std::size(kFileNames) * 10)) {
        Compare(ctx, "converter", seed, [&](int side) {
            std::mt19937 rng(seed);
            Converter *const converter = side ? Converter::Create() : ctx.Original<Converter *(__cdecl *)()>(0x233ce5)();
            LogVTable(converter, 0, side, 0xdabc10);
            Ev(converter->mRefCount);
            Ev(CallSlot<uint32_t>(converter, 1));
            void *out = At<void>(kUntouched);
            const bool answered = CallSlot<bool>(converter, 0, std::array{1u, cIGZFileNameToResKeyConverter::kIid, 0u}[rng() % 3], &out);
            Ev(answered);
            Ev(out == converter);
            if (answered) Ev(CallSlot<uint32_t>(converter, 2));

            const cRZString text(kFileNames[seed % std::size(kFileNames)]);
            const cIGZString *const name = &text;
            F(kSegment).Set(12, "", rng() % 5 ? static_cast<const void *>(&F(kExtensions)) : nullptr);
            F(kSegment).Set(11, "", uint32_t(rng()));
            F(kExtensions).Set(4, "xx", 0, &ExtensionType);
            Ev(CallSlot<bool>(converter, 3, name, &F(kSegment)));
            Ev(CallSlot<bool>(converter, 7, name));
            Ev(CallSlot<bool>(converter, 8, name));
            const uint64_t id = CallSlot<uint64_t>(converter, 9, name);
            Ev(uint32_t(id));
            Ev(uint32_t(id >> 32));
            cGZPersistResourceKey key{kUntouched, kUntouched, kUntouched, kUntouched};
            Ev(CallSlot<bool>(converter, 4, name, &key, &F(kSegment)));
            LogKey(key);
            CallPlainSlots(converter, {{5, 4, 'b'}}, rng);

            if (rng() % 2) {
                Ev(CallSlot<uint32_t>(converter, 2));
            } else {
                Ev(CallSlot<void *>(converter, 6, 0u) == converter);
                ::operator delete(converter);
            }
        });
    }
}
