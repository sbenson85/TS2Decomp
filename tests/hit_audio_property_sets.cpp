// Differential tests for the two HIT property set resources, cHitPropertySetResource and cHitPropertySetTrackResource
// (src/audio/cHitPropertySetResource.*, cHitPropertySetTrackResource.*). See hit_audio_resources.h for how the sides run.
//
// The framework's serializer (0x2425ad Read, 0x242899 Write, tested by gz_property_set_uint32*.cpp) is a stand-in on both sides
// that logs what it is given. The text form of a track (0xb2fac9, 0xb30a8c) runs whole, over a fake record and a logging stream.
//
// Narrowings:
// - 0xb2d4f1 and 0xb2d530 (Clone) with an interface the copy does not have: the image loses the copy (0xb2d529 and 0xb2d568
//   return the refusal and nothing else holds it), ours frees it (DEVIATION(leak-fix)); HitPropertySets_CloneRefused compares
//   the answers and checks ours leaves nothing. The callers ask for interfaces it has.
// - 0xb2fac9 (ReadText): a record holds at least its first word, and the eight bytes after a "2DKT" head when it has one. The
//   image takes 4 from the size unchecked (0xb2fb4a) and skips the eight unchecked (0xb2fb88); a track record is never shorter,
//   the line starts with "TKDT".
#include "hit_audio_resources.h"

#include "audio/HitTrackProperties.h"
#include "audio/cHitPropertySetResource.h"
#include "audio/cHitPropertySetTrackResource.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySetSerializer.h"

#include <array>

namespace {

using namespace hitfx;

template <class T, uint32_t kOffset> const void *OurSetTable()
{
    return OurTable<T, kOffset>(cGZPersistResourceKey{});
}
const vtpair::Entry kPairs[] = {
    {"cHitPropertySetResource", cHitPropertySetResource::kVTable, &OurSetTable<cHitPropertySetResource, 0>},
    {"cHitPropertySetResource+0x18", cHitPropertySetResource::kResourceVTable, &OurSetTable<cHitPropertySetResource, 0x18>},
    {"cHitPropertySetTrackResource", cHitPropertySetTrackResource::kVTable, &OurSetTable<cHitPropertySetTrackResource, 0>},
    {"cHitPropertySetTrackResource+0x18", cHitPropertySetTrackResource::kResourceVTable,
     &OurSetTable<cHitPropertySetTrackResource, 0x18>},
};
REGISTER_VT_PAIRS(kPairs);

// What the tests need of each class.
template <class T> struct Traits;
template <> struct Traits<cHitPropertySetResource> {
    static constexpr uint32_t kConstructor = 0xb2ceab;
    static constexpr auto *kOurs = &cHitPropertySetResourceAdapters::Construct;
    static constexpr uint32_t kUnidentified[] = {19, 20, 21};
};
template <> struct Traits<cHitPropertySetTrackResource> {
    static constexpr uint32_t kConstructor = 0xb2ced5;
    static constexpr auto *kOurs = &cHitPropertySetTrackResourceAdapters::Construct;
    static constexpr uint32_t kUnidentified[] = {18, 19, 20};
};

template <class T> T *Make(difftest::Context &ctx, int side, const cGZPersistResourceKey &key)
{
    void *const block = RawBlock(sizeof(T));
    void *const made = side ? Traits<T>::kOurs(block, nullptr, key)
                            : ctx.Original<void *(__thiscall *)(void *, const cGZPersistResourceKey &)>(Traits<T>::kConstructor)(block, key);
    Ev(made == block);
    return static_cast<T *>(block);
}

// The object by its fields, which both sides lay out alike.
template <class T> void LogObject(const T *object, int side)
{
    LogVTable(object, 0, side, T::kVTable);
    LogVTable(object, 0x18, side, T::kResourceVTable);
    Ev(object->mRefCount);
    Ev(uint32_t(object->mEntries.size()));
    for (const cGZPropertyEntry &entry : object->mEntries) {
        Ev(entry.mKey);
        Ev(shape::Word(entry.mValue, 0));
        Ev(shape::Word(entry.mValue, 4));
    }
    LogKey(object->mKey);
}

template <class T> void SetNumber(T *object, uint32_t property, uint32_t value)
{
    gz::AnyUint32 number(value);
    CallSlot<bool>(object, 3, &property, &number);
}

// ---- the serializer ----

const void *gSerializerSet; // the set the calls must name
void *gStream;
uint32_t gSerializerAnswer;

uint32_t LogSerializer(uint32_t event, const void *self, const void *stream, const void *set, uint32_t binary)
{
    Ev(event);
    Ev(shape::Word(self, 4)); // built: no delegates, no references
    Ev(shape::Word(self, 8));
    Ev(shape::Word(self, 0xc));
    Ev(stream == gStream);
    Ev(set == gSerializerSet);
    Ev(binary);
    return gSerializerAnswer;
}
uint32_t __fastcall StandRead(void *self, void *, void *stream, void *set) { return LogSerializer(0x51, self, stream, set, 0); }
uint32_t __fastcall StandWrite(void *self, void *, void *stream, void *set, uint8_t binary)
{
    return LogSerializer(0x52, self, stream, set, binary);
}
struct Serializer {
    static void *const *OurVTable()
    {
        static cGZPropertySetSerializerUint32 serializer;
        return shape::VTableAt(&serializer, 0);
    }
    shape::StandIn read{0x2425ad, shape::VirtualMemberCode(&cGZPropertySetSerializerUint32::Read, OurVTable()), &StandRead};
    shape::StandIn write{0x242899, shape::VirtualMemberCode(&cGZPropertySetSerializerUint32::Write, OurVTable()), &StandWrite};
};

// ---- the stream a track's text is read from ----

constexpr unsigned kRecord = 0;
std::vector<uint8_t> gRecordBytes;
size_t gRecordAt;

uint32_t RecordRead(void *out, uint32_t size)
{
    Ev(size);
    if (gRecordAt + size > gRecordBytes.size()) Unexpected("a read past the record");
    std::memcpy(out, gRecordBytes.data() + gRecordAt, size);
    gRecordAt += size;
    return 1;
}
class TextStream : public InStream {
public:
    bool hasRecord = true;
    bool QueryInterface(uint32_t riid, void **out) override
    {
        Ev(riid);
        if (riid != 0xc56b8f08 || !hasRecord) return false;
        *out = &F(kRecord);
        ++F(kRecord).refs;
        return true;
    }
};
void SetUpRecord(const std::vector<uint8_t> &bytes)
{
    gRecordBytes.assign(bytes.begin(), bytes.end());
    gRecordAt = 0;
    F(kRecord).Set(52, "", uint32_t(bytes.size()));
    F(kRecord).Set(13, "x", 0, [](Obj *, uint32_t *a) { return RecordRead(reinterpret_cast<void *>(uintptr_t(a[0])), 4); });
    F(kRecord).Set(27, "xd", 0, [](Obj *, uint32_t *a) { return RecordRead(reinterpret_cast<void *>(uintptr_t(a[0])), a[1]); });
}

void PutText(std::vector<uint8_t> &bytes, const std::string &text) { bytes.insert(bytes.end(), text.begin(), text.end()); }
void PutWord(std::vector<uint8_t> &bytes, uint32_t word)
{
    for (int i = 0; i < 4; ++i) bytes.push_back(uint8_t(word >> 8 * i));
}
// The four forms of a record: with or without its length first, with or without the "2DKT" head.
std::vector<uint8_t> RecordOf(const std::string &line, bool head, uint32_t headWord, bool length)
{
    std::vector<uint8_t> text;
    if (head) {
        PutText(text, "2DKT");
        PutWord(text, headWord);
    }
    PutText(text, line);
    if (!length) return text;
    std::vector<uint8_t> bytes;
    PutWord(bytes, uint32_t(text.size()));
    bytes.insert(bytes.end(), text.begin(), text.end());
    return bytes;
}

std::string RandomNumber(std::mt19937 &rng)
{
    char text[24];
    switch (rng() % 6) {
    case 0: return "";
    case 1: return "0";
    case 2: std::snprintf(text, sizeof(text), "0x%08x", unsigned(rng())); return text;
    case 3: std::snprintf(text, sizeof(text), "%u", unsigned(rng() % 2000)); return text;
    case 4: std::snprintf(text, sizeof(text), "%d", -int(rng() % 100)); return text;
    default: return "1";
    }
}

// A track's line of `version`, with a number for each field of that version, sometimes cut short.
std::string RandomLine(std::mt19937 &rng, const char *version, unsigned fields, uint32_t instance)
{
    std::string line = rng() % 6 ? "TKDT," : ",,,,,"; // no side looks at the four letters
    line += version;
    line += rng() % 3 ? ",," : ",a name longer than sixteen bytes,";
    const unsigned written = rng() % 4 ? fields : rng() % (fields + 1);
    for (unsigned i = 0; i < written; ++i) {
        if (i == 0 && rng() % 8 == 0) line += "0x" + [&] { char t[12]; std::snprintf(t, 12, "%x", instance); return std::string(t); }();
        else line += RandomNumber(rng);
        line += ",";
    }
    return line + "ETKD";
}

constexpr uint32_t kFieldOrder[] = {
    0xffaec905, 0xff5f15e1, 0xff4dcd0d, 0xff050a94, 0xffb0333d, 0xff706616, 0xffcc156f, 0xffcc3b29, 0xff891eaa,
    0xffae9ddb, 0xfff7b8df, 0xff90aac8, 0xff3c2160, 0xffd7ee4d, 0xff59fdd8, 0xff2d7cd1, 0xff0246fe, 0xffff4e79,
    0xff595ffd, 0xff8dcfd8, 0xff69510b, 0xff099db2, 0xff53dbf3, 0xff3ec880, 0xff47f685, 0xffcaa344, 0xff303b1b,
};

constexpr uint32_t kTypes[] = {0xebfee345, 0xebfee349, 0x0b8d821a, 0x0b9eb87e, 0, 0xebfee33f};
constexpr uint32_t kInterfaces[] = {1, 0x3b93c5e7, 0x456b8f1d, 0xebb10cdd, 0x4bb0d269};

// One interface asked for on one face, the answer given back.
template <class T> void Query(T *object, void *face, uint32_t riid)
{
    void *out = reinterpret_cast<void *>(uintptr_t(kUntouched));
    const bool answered = CallSlot<bool>(face, 0, riid, &out);
    Ev(answered);
    Ev(P(out) == kUntouched ? kUntouched : P(out) - P(object));
    Ev(object->mRefCount);
    if (answered) Ev(CallSlot<uint32_t>(out, 2));
}

template <class T> void RunSlots(difftest::Context &ctx, const char *what)
{
    Heap heap(ctx);
    const Serializer serializer;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Compare(ctx, what, seed, [&](int side) {
            std::mt19937 rng(seed);
            cGZPersistResourceKey key = RandomKey(rng);
            key.type = kTypes[seed % std::size(kTypes)];
            T *const object = Make<T>(ctx, side, key);
            LogObject(object, side);
            void *const resource = reinterpret_cast<uint8_t *>(object) + 0x18;
            void *const faces[] = {object, resource};
            for (void *const face : faces) Ev(CallSlot<uint32_t>(face, 1));
            for (uint32_t i = rng() % 5; i > 0; --i) SetNumber(object, 0xff000000 | rng() % 8, rng());

            for (int step = 0; step < 24; ++step) {
                const unsigned operation = rng() % 12;
                void *const face = faces[rng() % 2];
                const uint32_t a = rng(), b = rng();
                InStream stream;
                gStream = &stream;
                gSerializerSet = object;
                gSerializerAnswer = rng() % 2 ? 0x5501 : 0x5500;
                Ev(operation);
                switch (operation) {
                case 0: Query(object, face, kInterfaces[rng() % std::size(kInterfaces)]); break;
                case 1:
                    Ev(CallSlot<uint32_t>(face, 1));
                    Ev(CallSlot<uint32_t>(resource, 11));
                    Ev(CallSlot<uint32_t>(face, 2));
                    break;
                case 2: {
                    cGZPersistResourceKey out{};
                    Ev(CallSlot<void *>(resource, 3, &out) == &out);
                    LogKey(out);
                    for (unsigned slot = 5; slot <= 7; ++slot) Ev(CallSlot<uint32_t>(resource, slot));
                    break;
                }
                case 3: {
                    cGZPersistResourceKey other = RandomKey(rng);
                    other.type = kTypes[rng() % std::size(kTypes)];
                    Ev(CallSlot<bool>(resource, 4, &other));
                    break;
                }
                case 4: Ev(CallSlot<bool>(resource, 9 + rng() % 2, a)); break;
                case 5: Ev(CallSlot<bool>(resource, 8, kTypes[rng() % std::size(kTypes)])); break;
                case 6: {
                    SetNumber(object, 0xff000000 | rng() % 8, a);
                    Ev(CallSlot<uint32_t>(object, 11));
                    cRZString text("before");
                    propfx::LogText(CallSlot<const char *>(object, 14, b, static_cast<cIGZString *>(&text)));
                    propfx::LogText(text.ToChar());
                    break;
                }
                case 7:
                    // The text form runs in the tests below: here only the types the serializer serves.
                    if (object->mKey.type != 0x0b8d821a) Ev(CallSlot<bool>(resource, 12, gStream, a, b));
                    break;
                case 8:
                    if (object->mKey.type != 0x0b8d821a) Ev(CallSlot<bool>(resource, 13, gStream, a, b));
                    break;
                case 9:
                    if constexpr (std::is_same_v<T, cHitPropertySetResource>) {
                        Ev(CallSlot<bool>(object, 15 + rng() % 4, gStream, a, b));
                    } else {
                        Ev(CallSlot<bool>(object, 17, gStream, a, b));
                    }
                    break;
                case 10:
                    for (const unsigned slot : Traits<T>::kUnidentified) CallPlainSlots(object, {Slot{slot, 1, 'b'}}, rng);
                    break;
                case 11: {
                    const uint32_t riid = kInterfaces[rng() % 4];
                    void *out = nullptr;
                    Ev(CallSlot<bool>(resource, 14, riid, &out));
                    auto *const clone = reinterpret_cast<T *>(static_cast<uint8_t *>(out) - (riid == 0x3b93c5e7 || riid == 0x456b8f1d ? 0x18 : 0));
                    Ev(clone != object);
                    LogObject(clone, side);
                    Ev(CallSlot<uint32_t>(out, 2));
                    break;
                }
                }
                LogObject(object, side);
            }
            for (void *const face : faces) Ev(CallSlot<uint32_t>(face, 2)); // the second deletes it
        });
    }
}

} // namespace

// Every slot of the object through its vtables: 0xb2ceab, 0xb2d218, 0xb2d4f1, 0xb2e226, 0xb2fa29, 0xb309a1, 0xb30853, 0xb3139d and
// 0xb30a5a, with the folded 0xb2d97e, 0xb2e573, 0x437fc0, 0x242060 (the key) and 0x1bf41f, 0x1bf336 (the set).
DIFF_TEST(HitPropertySetResource_Slots, 0xb2ceab)
{
    CheckSlots(ctx, cHitPropertySetResource::kVTable,
               {{0, 0xb2e226}, {11, 0x1bf41f}, {13, 0xb2d218}, {14, 0x1bf336}, {15, 0xb30853}, {16, 0xb30853},
                {17, 0xb3139d}, {18, 0xb30a5a}, {19, 0x18a7a0}, {21, 0x18a7a0}});
    CheckSlots(ctx, cHitPropertySetResource::kResourceVTable,
               {{0, 0xb2e25e}, {3, 0xb2d97e}, {4, 0xb2e573}, {8, 0x437fc0}, {11, 0x242060}, {12, 0xb2fa29}, {13, 0xb309a1}, {14, 0xb2d4f1}});
    RunSlots<cHitPropertySetResource>(ctx, "resource");
}

// 0xb2ced5, 0xb2d244, 0xb2d530, 0xb2e226, 0xb2fa56 and 0xb309ce (all but the text form), 0xb313cf, and the folded key accessors.
DIFF_TEST(HitPropertySetTrackResource_Slots, 0xb2ced5)
{
    CheckSlots(ctx, cHitPropertySetTrackResource::kVTable,
               {{0, 0xb2e226}, {11, 0x1bf41f}, {13, 0xb2d244}, {14, 0x1bf336}, {15, 0xb2fac9}, {16, 0xb30a8c},
                {17, 0xb313cf}, {18, 0x18a7a0}, {20, 0x18a7a0}});
    CheckSlots(ctx, cHitPropertySetTrackResource::kResourceVTable,
               {{0, 0xb2e25e}, {3, 0xb2d97e}, {4, 0xb2e573}, {8, 0x437fc0}, {11, 0x242060}, {12, 0xb2fa56}, {13, 0xb309ce}, {14, 0xb2d530}});
    RunSlots<cHitPropertySetTrackResource>(ctx, "track resource");
}

// 0xb2d4f1 and 0xb2d530 asked for an interface the copy does not have (see Narrowings).
DIFF_TEST(HitPropertySets_CloneRefused, 0xb2d4f1)
{
    Heap heap(ctx);
    const auto refuse = [&]<class T>(T *, const char *what) {
        bool answer[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::ResetAll();
            void *out = nullptr;
            const long long left = castest::BlocksOf([&] {
                T *const object = Make<T>(ctx, side, cGZPersistResourceKey{1, 2, 3, 4});
                SetNumber(object, 5, 6);
                CallSlot<uint32_t>(object, 1);
                answer[side] = CallSlot<bool>(reinterpret_cast<uint8_t *>(object) + 0x18, 14, 0x4bb0d269u, &out);
                CallSlot<uint32_t>(object, 2);
            });
            ++ctx.cases;
            if (answer[side] || out) ctx.Fail("%s: side %d does not refuse", what, side);
            if (side && left) ctx.Fail("%s: ours leaves %lld blocks", what, left);
        }
    };
    refuse(static_cast<cHitPropertySetResource *>(nullptr), "resource");
    refuse(static_cast<cHitPropertySetTrackResource *>(nullptr), "track resource");
}

// A track read from its text: slot 15 (0xb2fac9), directly and through slot 12 (0xb2fa56).
DIFF_TEST(HitPropertySetTrackResource_ReadText, 0xb2fac9)
{
    Heap heap(ctx);
    gRecordBytes.reserve(4096); // outside what the heap check counts
    static const char *const kVersions[] = {"2", "1", "0", "", "3", "0x2", "4294967295"};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        Compare(ctx, "read text", seed, [&](int side) {
            std::mt19937 rng(seed);
            cGZPersistResourceKey key = RandomKey(rng);
            key.type = 0x0b8d821a;
            if (rng() % 2) key.instance %= 2000;
            auto *const object = Make<cHitPropertySetTrackResource>(ctx, side, key);
            CallSlot<uint32_t>(object, 1);
            if (rng() % 4 == 0) SetNumber(object, kFieldOrder[rng() % std::size(kFieldOrder)], rng());
            const unsigned version = seed % std::size(kVersions);
            unsigned fields = version == 1 ? 21 : version == 2 || version == 3 ? 20 : 27;
            if (rng() % 4 == 0) fields = 27; // more than an old version reads
            const std::string line = RandomLine(rng, kVersions[version], fields, key.instance);
            const bool head = rng() % 2, length = rng() % 2;
            const uint32_t headWord = std::array{0u, 0x2c2c2c2cu, uint32_t(rng())}[rng() % 3]; // an end or commas in it would show
            SetUpRecord(RecordOf(line, head, headWord, length));
            TextStream stream;
            stream.hasRecord = rng() % 16 != 0;
            const uint32_t a = rng(), b = rng();
            if (rng() % 2) Ev(CallSlot<bool>(object, 15, static_cast<cIGZIStream *>(&stream), a, b));
            else Ev(CallSlot<bool>(reinterpret_cast<uint8_t *>(object) + 0x18, 12, static_cast<cIGZIStream *>(&stream), a, b));
            LogObject(object, side);
            Ev(CallSlot<uint32_t>(object, 2));
        });
    }
}

// A track written as text: slot 16 (0xb30a8c), directly and through slot 13 (0xb309ce).
DIFF_TEST(HitPropertySetTrackResource_WriteText, 0xb30a8c)
{
    Heap heap(ctx);
    const testhelp::AtexitRedirect atexit(ctx); // the image registers its two static strings
    // The image builds them on the first call: outside the comparison.
    {
        auto *const object = Make<cHitPropertySetTrackResource>(ctx, 0, cGZPersistResourceKey{});
        OutStream stream;
        CallSlot<bool>(object, 16, static_cast<cIGZOStream *>(&stream), 0u, 0u);
        CallSlot<uint32_t>(object, 2);
    }
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Compare(ctx, "write text", seed, [&](int side) {
            std::mt19937 rng(seed);
            cGZPersistResourceKey key = RandomKey(rng);
            key.type = 0x0b8d821a;
            auto *const object = Make<cHitPropertySetTrackResource>(ctx, side, key);
            CallSlot<uint32_t>(object, 1);
            const uint32_t share = rng() % 5; // none to all of the fields
            for (const uint32_t property : kFieldOrder) {
                if (rng() % 4 >= share) continue;
                if (rng() % 10) {
                    SetNumber(object, property, rng() % 2 ? rng() : rng() % 100);
                } else { // a value that is no unsigned number is not written
                    gz::AnySint32 other(static_cast<int32_t>(rng()));
                    CallSlot<bool>(object, 3, &property, &other);
                }
            }
            OutStream stream;
            const uint32_t a = rng(), b = rng();
            if (rng() % 2) Ev(CallSlot<bool>(object, 16, static_cast<cIGZOStream *>(&stream), a, b));
            else Ev(CallSlot<bool>(reinterpret_cast<uint8_t *>(object) + 0x18, 13, static_cast<cIGZOStream *>(&stream), a, b));
            LogObject(object, side);
            Ev(CallSlot<uint32_t>(object, 2));
        });
    }
}
