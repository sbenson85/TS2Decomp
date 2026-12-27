// Differential tests for cHitResourceFactory (src/audio/cHitResourceFactory.h) and the two resources that only it makes,
// cHitResource<cHitList> and cHitResource<cHitTrackPlayer> (src/audio/cHitResource.h). Lane 261223zf. See hit_audio_resources.h for
// how the sides run: the image's factory is made by the image's own creator (0xb2a35c) and called through the game's vtable, and so
// is everything it makes.
//
// The services, the records and the streams are fakes that log. The framework's property set serializer (0x2425ad Read, 0x242899
// Write, tested by gz_property_set_uint32*.cpp) is a stand-in on both sides that logs and answers.
//
// Compared: every result, the calls with their arguments, every fake's count, the resources field by field and their vtables, how
// many lists and players there are (0x10faec0, 0x10faec4), and what is left on the heap.
//
// Not compared:
// - The player's byte +0x6c and words +0x78 and +0x80 until the test sets them: its constructor leaves them as the memory had them
//   (0xb3355d and 0xb33606 set their neighbours; ours clears them). Their copies (0xb2eed4, 0xb2eee6, 0xb2eef2) are compared.
//
// Narrowings:
// - 0xb309fb (Write): the resource has cIHitResource. 0xb30a34 calls it unasked otherwise; the resource manager hands the factory
//   what the factory made.
// - 0xb2f395 (the list's Clone): asked for an interface the list has. The copy is lost otherwise, on both sides (0xb2f3cd).
// - 0xb2f3d4 (the player's Clone): the first one or the copy has no completion function when it goes. The copy shares the
//   function without counting it (0xb2f043, an original bug, on both sides), so two players would release it twice.
#include "hit_audio_resources.h"

#include "audio/HitTrackProperties.h"
#include "audio/cHitMan.h"
#include "audio/cHitPropertySetResource.h"
#include "audio/cHitPropertySetTrackResource.h"
#include "audio/cHitResource.h"
#include "audio/cHitResourceFactory.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZPropertySetSerializer.h"
#include "gz/cGZSndSys.h"
#include "gz/cIGZSndFaces.h"

#include <array>
#include <iterator>
#include <list>
#include <string>

// Our tables of the two resources, by the compiler's names.
extern "C" const uint8_t ts2_hit_list_resource_vt0, ts2_hit_list_resource_vt20, ts2_hit_player_resource_vt0,
    ts2_hit_player_resource_vt4, ts2_hit_player_resource_vt8, ts2_hit_player_resource_vtc, ts2_hit_player_resource_vt10,
    ts2_hit_player_resource_vt14, ts2_hit_player_resource_vt18, ts2_hit_player_resource_vt1c, ts2_hit_player_resource_vtd8;
#pragma comment(linker, "/alternatename:_ts2_hit_list_resource_vt0=??_7?$cHitResource@VcHitList@@@@6BcHitList@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_list_resource_vt20=??_7?$cHitResource@VcHitList@@@@6BcIHitResource@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_resource_vt0=??_7?$cHitResource@VcHitTrackPlayer@@@@6BcIHitTrackPlayer@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_resource_vt4=??_7?$cHitResource@VcHitTrackPlayer@@@@6BcIGZSndRegisterSet@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_resource_vt8=??_7?$cHitResource@VcHitTrackPlayer@@@@6BcIGZSnd3D@gzsnd@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_resource_vtc=??_7?$cHitResource@VcHitTrackPlayer@@@@6BcIGZSnd@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_resource_vt10=??_7?$cHitResource@VcHitTrackPlayer@@@@6BcIGZSndViewUpdateTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_resource_vt14=??_7?$cHitResource@VcHitTrackPlayer@@@@6BcIGZSndUpdateTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_resource_vt18=??_7?$cHitResource@VcHitTrackPlayer@@@@6BcIGZSndMultipleSources@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_resource_vt1c=??_7?$cHitResource@VcHitTrackPlayer@@@@6BcIGZSndCompletionNotification@gzsnd@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_player_resource_vtd8=??_7?$cHitResource@VcHitTrackPlayer@@@@6B@")

namespace {

using namespace hitfx;

const vtpair::Entry kPairs[] = {
    {"cHitResourceFactory", cHitResourceFactory::kVTable, [] { return OurTable<cHitResourceFactory, 0>(); }},
    {"cHitResource<cHitList>", 0xe81f18, [] { return static_cast<const void *>(&ts2_hit_list_resource_vt0); }},
    {"cHitResource<cHitList>+0x20", 0xe81f7c, [] { return static_cast<const void *>(&ts2_hit_list_resource_vt20); }},
    {"cHitResource<cHitTrackPlayer>", 0xe81cd0, [] { return static_cast<const void *>(&ts2_hit_player_resource_vt0); }},
    {"cHitResource<cHitTrackPlayer>+4", 0xe81d68, [] { return static_cast<const void *>(&ts2_hit_player_resource_vt4); }},
    {"cHitResource<cHitTrackPlayer>+8", 0xe81d90, [] { return static_cast<const void *>(&ts2_hit_player_resource_vt8); }},
    {"cHitResource<cHitTrackPlayer>+0xc", 0xe81dd8, [] { return static_cast<const void *>(&ts2_hit_player_resource_vtc); }},
    {"cHitResource<cHitTrackPlayer>+0x10", 0xe81e70, [] { return static_cast<const void *>(&ts2_hit_player_resource_vt10); }},
    {"cHitResource<cHitTrackPlayer>+0x14", 0xe81e84, [] { return static_cast<const void *>(&ts2_hit_player_resource_vt14); }},
    {"cHitResource<cHitTrackPlayer>+0x18", 0xe81e98, [] { return static_cast<const void *>(&ts2_hit_player_resource_vt18); }},
    {"cHitResource<cHitTrackPlayer>+0x1c", 0xe81ebc, [] { return static_cast<const void *>(&ts2_hit_player_resource_vt1c); }},
    {"cHitResource<cHitTrackPlayer>+0xd8", 0xe81ed8, [] { return static_cast<const void *>(&ts2_hit_player_resource_vtd8); }},
};
REGISTER_VT_PAIRS(kPairs);

enum : unsigned { kFramework, kSounds, kSoundManager, kHitMan, kFields, kCompletion, kOther, kEnd = kOther + 12 };
static_assert(kEnd <= svcfx::kFakes);

template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }
template <class T> T &Member(void *object, uint32_t offset) { return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset); }

int gSide;
constexpr uint32_t kAnyString = 0x0b8bea18; // its GetType

// ---- the services, and the content of a record ----

std::vector<uint8_t> gContent;
size_t gContentAt;

uint32_t ReadContent(uint32_t out, uint32_t size)
{
    if (gContentAt + size > gContent.size()) Unexpected("a read past the record");
    std::memcpy(At<void>(out), gContent.data() + gContentAt, size);
    gContentAt += size;
    return 1;
}
void PutWord(uint32_t word)
{
    for (int i = 0; i < 4; ++i) gContent.push_back(uint8_t(word >> 8 * i));
}

// What a record of `type` holds.
void MakeContent(uint32_t type, std::mt19937 &rng)
{
    const difftest::NotCounted bookkeeping;
    gContent.clear();
    gContentAt = 0;
    if (type == cHitMan::kHitListType) {
        const bool wide = rng() % 2;
        const uint32_t count = rng() % 5;
        PutWord(wide ? 0x38 : 1); // the version: 64-bit ids or 32-bit ones
        PutWord(count);
        for (uint32_t i = 0; i < count * (wide ? 2 : 1); ++i) PutWord(rng());
    } else {
        const std::string line = "TKDT,1,,5,6,7,8,9,1,1,0,2,ETKD";
        PutWord(uint32_t(line.size()));
        gContent.insert(gContent.end(), line.begin(), line.end());
    }
}

void SetUpServices()
{
    F(kFramework).Set(5, "ddx", 0, [](Obj *, uint32_t *a) {
        if (a[0] != cGZSndSys::kServiceId) return 0u;
        *At<void *>(a[2]) = &F(kSounds);
        ++F(kSounds).refs;
        return 1u;
    });
    F(kHitMan).Set(27, "dd", 0, [](Obj *, uint32_t *a) { return a[1] + a[0] / 2; }); // Random
    F(kFields).Set(52, "", uint32_t(gContent.size()));
    F(kFields).Set(13, "x", 0, [](Obj *, uint32_t *a) { return ReadContent(a[0], 4); });
    F(kFields).Set(27, "xd", 0, [](Obj *, uint32_t *a) { return ReadContent(a[0], a[1]); });
}

// The stream a record is read by: the fields of the record are one interface further.
class ContentStream : public InStream {
public:
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid != 0xc56b8f08) return InStream::QueryInterface(riid, out);
        ++F(kFields).refs;
        *out = &F(kFields);
        return true;
    }
};

const void *gStream; // the one the serializer is given
uint32_t gSerializerAnswer;
uint32_t __fastcall StandRead(void *, void *, void *stream, void *)
{
    Ev(0x51);
    Ev(stream == gStream);
    return gSerializerAnswer;
}
uint32_t __fastcall StandWrite(void *, void *, void *stream, void *, uint8_t binary)
{
    Ev(0x52);
    Ev(stream == gStream);
    Ev(binary);
    return gSerializerAnswer;
}
void *const *SerializerTable()
{
    static cGZPropertySetSerializerUint32 serializer;
    return shape::VTableAt(&serializer, 0);
}

struct Environment {
    Heap heap;
    svcfx::Globals globals;
    int32_t lists = *GameAddress<int32_t>(0x10faec0), players = *GameAddress<int32_t>(0x10faec4);
    shape::StandIn read{0x2425ad, shape::VirtualMemberCode(&cGZPropertySetSerializerUint32::Read, SerializerTable()), &StandRead};
    shape::StandIn write{0x242899, shape::VirtualMemberCode(&cGZPropertySetSerializerUint32::Write, SerializerTable()), &StandWrite};

    explicit Environment(difftest::Context &ctx) : heap(ctx)
    {
        globals.Set(0x10c9378, &F(kFramework));
        globals.Set(0x10f51bc, &F(kHitMan));
        globals.Set(0x10f51b8, &F(kSoundManager));
        gContent.reserve(256);
    }
    ~Environment()
    {
        *GameAddress<int32_t>(0x10faec0) = lists;
        *GameAddress<int32_t>(0x10faec4) = players;
    }
    void LogAlive() const
    {
        Ev(uint32_t(*GameAddress<int32_t>(0x10faec0) - lists));
        Ev(uint32_t(*GameAddress<int32_t>(0x10faec4) - players));
    }
};

cHitResourceFactory *MakeFactory(difftest::Context &ctx, int side)
{
    gSide = side;
    auto *const factory = side ? cHitResourceFactory::Create() : ctx.Original<cHitResourceFactory *(__cdecl *)()>(0xb2a35c)();
    LogVTable(factory, 0, side, cHitResourceFactory::kVTable);
    Ev(factory->mRefCount);
    Ev(factory->AddRef());
    return factory;
}

// ---- the resources ----

constexpr uint32_t kTypes[] = {
    cHitPropertySetTrackResource::kTextType, cHitPropertySetTrackResource::kXmlType, cHitMan::kHitListType,
    cHitMan::kTrackPlayerType,               cHitPropertySetResource::kXmlType,      cHitPropertySetResource::kBinaryType,
    0x12345678,
};
constexpr uint32_t kInterfaces[] = {
    cIHitResource::kIid, cIHitResource::kPersistResourceIid, 1, 0xebb10cdd /* cIGZPropertySetUint32 */, cIHitList::kIid,
    cIHitTrackPlayer::kIid, cIGZSnd::kIid, 0x99,
};

template <class T> void LogPropertySet(cIHitResource *resource)
{
    T *const set = static_cast<T *>(resource);
    LogVTable(set, 0, gSide, T::kVTable);
    LogVTable(set, 0x18, gSide, T::kResourceVTable);
    for (cGZPropertyEntry &entry : set->mEntries) {
        Ev(entry.mKey);
        const uint32_t type = reinterpret_cast<cIGZAny *>(entry.mValue)->GetType();
        Ev(type);
        const uint32_t value = shape::Word(entry.mValue, 4);
        if (type == kAnyString) propfx::LogText(At<cIGZString>(value)->ToChar());
        else Ev(value);
    }
}

void LogList(cHitListResource *list)
{
    LogVTable(list, 0, gSide, 0xe81f18);
    LogVTable(list, 0x20, gSide, 0xe81f7c);
    Ev(Member<uint32_t>(list, 4));
    for (const uint32_t offset : {0x8, 0x10}) {
        const auto &sounds = Member<std::list<uint64_t>>(list, offset);
        Ev(uint32_t(sounds.size()));
        for (const uint64_t sound : sounds) {
            Ev(uint32_t(sound));
            Ev(uint32_t(sound >> 32));
        }
    }
    Ev(Member<uint32_t>(list, 0x18));
    Ev(Member<uint8_t>(list, 0x1c));
}

using References = std::vector<void *>;
constexpr struct {
    uint32_t offset, vtable;
    uint32_t queryInterface, addRef, release; // the face's first three slots
} kPlayerFaces[] = {
    {0, 0xe81cd0, 0xb2f96b, 0xb2f0db, 0xb30890},    {4, 0xe81d68, 0xb2f9a6, 0xb2f0e0, 0xb30895},    {8, 0xe81d90, 0xb2f9ae, 0xb2f0e8, 0xb3089d},
    {0xc, 0xe81dd8, 0xb2f9d6, 0xb2f110, 0xb308c5},  {0x10, 0xe81e70, 0xb2f9b6, 0xb2f0f0, 0xb308a5}, {0x14, 0xe81e84, 0xb2f9be, 0xb2f0f8, 0xb308ad},
    {0x18, 0xe81e98, 0xb2f9c6, 0xb2f100, 0xb308b5}, {0x1c, 0xe81ebc, 0xb2f9ce, 0xb2f108, 0xb308bd}, {0xd8, 0xe81ed8, 0xb2f9de, 0xb2f118, 0xb308cd},
};

// By the layout of cHitTrackPlayer.h.
void LogPlayer(void *player, bool whole)
{
    for (const auto &face : kPlayerFaces) LogVTable(player, face.offset, gSide, face.vtable);
    propfx::LogText(Member<cRZString>(player, 0x20).ToChar());
    for (const uint32_t at : {0x44, 0x48, 0x4c, 0x50, 0x54, 0x58, 0x5c, 0x60, 0x68, 0x70, 0x74, 0x7c}) Ev(Member<uint32_t>(player, at));
    for (const uint32_t at : {0x64, 0xb0, 0xb1, 0xb2, 0xd4, 0xd5}) Ev(Member<uint8_t>(player, at));
    if (whole) {
        Ev(Member<uint8_t>(player, 0x6c));
        for (const uint32_t at : {0x78, 0x80}) Ev(Member<uint32_t>(player, at));
    }
    for (const uint32_t at : {0x40, 0x8c, 0x90, 0x94, 0x98, 0x9c, 0xa0, 0xa4, 0xc0, 0xc4, 0xd0}) Ev(svcfx::Norm(Member<uint32_t>(player, at)));
    const auto &stack = Member<std::list<uint32_t>>(player, 0x84);
    Ev(uint32_t(stack.size()));
    for (const uint32_t address : stack) Ev(address);
    const auto &children = Member<std::list<void *>>(player, 0xa8);
    Ev(uint32_t(children.size()));
    for (const void *const child : children) Ev(svcfx::Norm(P(child)));
    const auto &sets = Member<References>(player, 0xb4);
    Ev(uint32_t(sets.size()));
    for (const void *const set : sets) Ev(svcfx::Norm(P(set)));
    const auto &sources = Member<cIGZSndMultipleSources::SourceIdSet>(player, 0xc8);
    Ev(uint32_t(sources.size()));
    for (const uint32_t source : sources) Ev(source);
}

// A resource by the class its type stands for: `type` is what the factory was asked for.
void LogResource(cIHitResource *resource, uint32_t type)
{
    LogKey(resource->GetKey());
    Ev(resource->GetRefCount());
    switch (type) {
    case cHitPropertySetTrackResource::kTextType:
    case cHitPropertySetTrackResource::kXmlType: return LogPropertySet<cHitPropertySetTrackResource>(resource);
    case cHitPropertySetResource::kXmlType:
    case cHitPropertySetResource::kBinaryType: return LogPropertySet<cHitPropertySetResource>(resource);
    case cHitMan::kHitListType: return LogList(static_cast<cHitListResource *>(resource));
    default: LogPlayer(static_cast<cHitTrackPlayerResource *>(resource), false);
    }
}

// What a creation gave out, logged and let go. `out`, by reference as the call that sets it is an argument too, was kUntouched before.
void LogMade(bool answered, void *const &out, uint32_t type)
{
    Ev(answered);
    Ev(P(out) == kUntouched);
    if (P(out) == kUntouched) return;
    cIHitResource *resource = nullptr;
    Ev(CallSlot<bool>(out, 0, cIHitResource::kIid, &resource));
    LogResource(resource, type);
    Ev(resource->Release());
    Ev(CallSlot<uint32_t>(out, 2));
}

} // namespace

DIFF_TEST(HitResourceFactory_Slots, 0xb2a35c, 0xb2ed40, 0xb2ed93, 0xb2f0bc, 0xb2f9e9, 0xb2f14d, 0xb2f21d, 0xb309fb, 0xb2f135, 0xb2f205, 0xb2ecb5,
          0xb2ecdf)
{
    CheckSlots(ctx, cHitResourceFactory::kVTable, {{0, 0xb2f9e9}, {1, 0x148fb0}, {2, 0x1a84c0}, {3, 0xb2f14d}, {4, 0xb2f21d}, {5, 0x1474b0},
                                                   {6, 0xb309fb}, {7, 0xb2f0bc}, {8, 0xb2f135}, {9, 0xb2f205}});
    Environment environment(ctx);
    const testhelp::AtexitRedirect atexit(ctx); // the image's track text registers its two static strings
    for (uint32_t seed = 0; seed < 2000 && ctx.failures.empty(); ++seed) {
        Compare(ctx, "factory", seed, [&](int side) {
            std::mt19937 rng(seed);
            const uint32_t type = kTypes[rng() % std::size(kTypes)];
            MakeContent(type, rng);
            SetUpServices();
            cHitResourceFactory *const factory = MakeFactory(ctx, side);
            for (int step = 0; step < 4; ++step) {
                const uint32_t riid = kInterfaces[rng() % 3 ? rng() % 3 : rng() % std::size(kInterfaces)];
                const uint32_t a = rng(), b = rng();
                gSerializerAnswer = rng() % 3 ? 0x5501 : 0x5500;
                void *out = At<void>(kUntouched);
                const unsigned operation = rng() % 8;
                Ev(operation);
                switch (operation) {
                case 0: {
                    const bool answered = CallSlot<bool>(factory, 0, std::array{1u, cHitResourceFactory::kIid, 0x99u}[rng() % 3], &out);
                    Ev(answered);
                    Ev(out == factory);
                    if (answered) Ev(CallSlot<uint32_t>(factory, 2));
                    break;
                }
                case 1: CallPlainSlots(factory, {Slot{5, 2, 'b'}}, rng); break;
                case 2: LogMade(CallSlot<bool>(factory, 4, type, riid, &out, a, b), out, type); break;
                case 3: LogMade(CallSlot<bool>(factory, 9, type, riid, &out), out, type); break;
                case 4:
                case 5: {
                    ContentStream stream;
                    stream.answers = rng() % 6 != 0;
                    gStream = &stream;
                    gContentAt = 0;
                    Record record;
                    record.key = RandomKey(rng);
                    record.key.type = type;
                    record.stream = &stream;
                    LogMade(operation == 4 ? CallSlot<bool>(factory, 3, static_cast<cIGZPersistDBRecord *>(&record), riid, &out, a, b)
                                           : CallSlot<bool>(factory, 8, static_cast<cIGZPersistDBRecord *>(&record), riid, &out),
                            out, type);
                    Ev(uint32_t(stream.refs));
                    break;
                }
                default: {
                    if (!CallSlot<bool>(factory, 9, type, 1u, &out)) break;
                    OutStream stream;
                    stream.answers = rng() % 6 != 0;
                    gStream = &stream;
                    Ev(CallSlot<bool>(factory, 6, out, static_cast<cIGZUnknown *>(&stream)));
                    Ev(uint32_t(stream.refs));
                    Ev(CallSlot<uint32_t>(out, 2));
                }
                }
                environment.LogAlive();
            }
            Ev(factory->Release());
        });
    }
}

namespace {

// A resource the factory made, with one reference.
template <class Resource> Resource *MakeResource(difftest::Context &ctx, int side, uint32_t type)
{
    cHitResourceFactory *const factory = MakeFactory(ctx, side);
    cIHitResource *resource = nullptr;
    Ev(CallSlot<bool>(factory, 9, type, cIHitResource::kIid, &resource));
    Ev(factory->Release());
    return static_cast<Resource *>(resource);
}

// The key and the count through the resource's face, and every face's own cIGZUnknown.
template <size_t N> void CallCommon(void *object, uint32_t resourceOffset, const uint32_t (&faces)[N], std::mt19937 &rng)
{
    auto *const resource = reinterpret_cast<cIHitResource *>(static_cast<uint8_t *>(object) + resourceOffset);
    switch (rng() % 5) {
    case 0:
        for (const uint32_t face : faces) {
            void *out = At<void>(kUntouched);
            const bool answered = CallSlot<bool>(static_cast<uint8_t *>(object) + face, 0, kInterfaces[rng() % std::size(kInterfaces)], &out);
            Ev(answered);
            Ev(P(out) == kUntouched ? kUntouched : P(out) - P(object));
            if (answered) Ev(CallSlot<uint32_t>(out, 2));
        }
        break;
    case 1: {
        void *const face = static_cast<uint8_t *>(object) + faces[rng() % N];
        Ev(CallSlot<uint32_t>(face, 1));
        Ev(resource->GetRefCount());
        Ev(CallSlot<uint32_t>(face, 2));
        break;
    }
    case 2: Ev(resource->SetKey(RandomKey(rng))); break;
    case 3: Ev(CallSlot<bool>(resource, 8 + rng() % 3, uint32_t(rng()))); break;
    default:
        LogKey(resource->GetKey());
        for (const unsigned slot : {5u, 6u, 7u}) Ev(CallSlot<uint32_t>(resource, slot));
    }
}

// The copy's count is the first one's (an original bug, on both sides): the test sets it to the one reference it holds.
template <class Log> void DropCopy(void *copy, uint32_t countOffset, void *face, Log &&log)
{
    log(copy);
    Member<uint32_t>(copy, countOffset) = 1;
    Ev(CallSlot<uint32_t>(face, 2));
}

} // namespace

DIFF_TEST(HitListResource_Slots, 0xb2ecb5, 0xb2ed4d, 0xb2f92b, 0xb30883, 0xb2f06e, 0xb2f43a, 0xb2fa21, 0xb30999, 0xb2f395, 0xb2edb9,
          0xb2ee24)
{
    CheckSlots(ctx, 0xe81f18, {{0, 0xb2f92b}, {2, 0xb30883}, {17, 0xb2f06e}, {18, 0x147a30}, {19, 0xb3790f}, {20, 0xb37b5b}, {21, 0x18a7a0},
                               {22, 0x18a7a0}, {23, 0x18a7a0}});
    CheckSlots(ctx, 0xe81f7c, {{0, 0xb2f963}, {1, 0x9cbd98}, {2, 0xb30888}, {3, 0xb2d97e}, {4, 0xb2e573}, {5, 0x147a30}, {6, 0x46390},
                               {7, 0x145770}, {8, 0x437fc0}, {9, 0x1eefc0}, {10, 0x1eeb70}, {11, 0xb2f43a}, {12, 0xb2fa21}, {13, 0xb30999},
                               {14, 0xb2f395}});
    static constexpr uint32_t kFaces[] = {0, 0x20};
    Environment environment(ctx);
    for (uint32_t seed = 0; seed < 600 && ctx.failures.empty(); ++seed) {
        Compare(ctx, "list resource", seed, [&](int side) {
            std::mt19937 rng(seed);
            MakeContent(cHitMan::kHitListType, rng);
            SetUpServices();
            auto *const list = MakeResource<cHitListResource>(ctx, side, cHitMan::kHitListType);
            auto *const resource = static_cast<cIHitResource *>(list);
            for (int step = 0; step < 12; ++step) {
                const unsigned operation = rng() % 8;
                Ev(operation);
                switch (operation) {
                case 0: {
                    ContentStream stream;
                    gContentAt = 0;
                    Ev(CallSlot<bool>(resource, 12, static_cast<cIGZIStream *>(&stream), uint32_t(rng()), uint32_t(rng())));
                    Ev(uint32_t(stream.refs));
                    break;
                }
                case 1: {
                    OutStream stream;
                    Ev(CallSlot<bool>(resource, 13, static_cast<cIGZOStream *>(&stream), uint32_t(rng()), uint32_t(rng())));
                    break;
                }
                case 2: {
                    if (rng() % 2) Ev(resource->AddRef());
                    const uint32_t riid = std::array{cIHitResource::kIid, 1u, cIHitList::kIid}[rng() % 3];
                    void *out = At<void>(kUntouched);
                    Ev(CallSlot<bool>(resource, 14, riid, &out));
                    void *whole = nullptr;
                    CallSlot<bool>(out, 0, cIHitList::kIid, &whole);
                    CallSlot<uint32_t>(whole, 2);
                    Ev(whole != list);
                    LogKey(static_cast<cHitListResource *>(whole)->GetKey());
                    DropCopy(whole, 4, out, [](void *copy) { LogList(static_cast<cHitListResource *>(copy)); });
                    if (Member<uint32_t>(list, 4) == 2) Ev(resource->Release());
                    break;
                }
                case 3: CallPlainSlots(list, {Slot{21, 1, 'b'}, Slot{22, 1, 'b'}, Slot{23, 1, 'b'}, Slot{18, 0, 'w'}}, rng); break;
                case 4: Ev(CallSlot<bool>(list, 4, uint32_t(rng()), uint32_t(rng()))); break;
                case 5:
                    if (list->GetCount()) Ev(uint32_t(CallSlot<uint64_t>(list, 8)));
                    break;
                default: CallCommon(list, 0x20, kFaces, rng);
                }
                LogKey(resource->GetKey());
                LogList(list);
                environment.LogAlive();
            }
            Ev(resource->Release());
            environment.LogAlive();
        });
    }
}

namespace {

void *Reference(unsigned i)
{
    ++F(kOther + i).refs;
    return &F(kOther + i);
}

// Every field a running track has, whatever it holds: a copy takes them all.
void FillPlayer(void *player, std::mt19937 &rng)
{
    Member<cRZString>(player, 0x20) = rng() % 2 ? "a name longer than sixteen bytes" : "short";
    for (const uint32_t at : {0x44, 0x48, 0x4c, 0x50, 0x54, 0x58, 0x60, 0x68, 0x70, 0x74, 0x78, 0x7c, 0x80}) Member<uint32_t>(player, at) = rng();
    for (const uint32_t at : {0x64, 0xb0, 0xb1, 0xb2, 0xd4, 0xd5}) Member<uint8_t>(player, at) = rng() % 2;
    Member<uint8_t>(player, 0x6c) = uint8_t(rng());
    unsigned next = 0;
    for (const uint32_t at : {0x40, 0x8c, 0x90, 0x94, 0x98, 0xc0, 0xc4})
        if (void *&reference = Member<void *>(player, at); !reference && rng() % 4) reference = Reference(next++);
    for (const uint32_t at : {0x9c, 0xa0, 0xa4}) { // the services its constructor took: every player has the same ones otherwise
        void *&service = Member<void *>(player, at);
        if (rng() % 2) continue;
        if (service) CallSlot<uint32_t>(service, 2);
        service = Reference(rng() % 12);
    }
    for (uint32_t i = rng() % 4; i > 0; --i) Member<std::list<uint32_t>>(player, 0x84).push_back(rng());
    for (uint32_t i = rng() % 4; i > 0; --i) Member<std::list<void *>>(player, 0xa8).push_back(Reference(rng() % 12));
    for (void *&set : Member<References>(player, 0xb4))
        if (!set && rng() % 2) set = Reference(rng() % 12);
    for (uint32_t i = rng() % 4; i > 0; --i) Member<cIGZSndMultipleSources::SourceIdSet>(player, 0xc8).insert(rng() % 100);
    if (rng() % 2) Member<void *>(player, 0xd0) = &F(kCompletion);
}

} // namespace

DIFF_TEST(HitTrackPlayerResource_Slots, 0xb2ecdf, 0xb2f96b, 0xb2f0db, 0xb30890, 0xb2f09a, 0xb2f442, 0xb2f3d4, 0xb2edda, 0xb2ee6d)
{
    for (const auto &face : kPlayerFaces) CheckSlots(ctx, face.vtable, {{0, face.queryInterface}, {1, face.addRef}, {2, face.release}});
    CheckSlots(ctx, 0xe81cd0, {{20, 0xb2f09a}, {34, 0x18a7a0}, {35, 0x18a7a0}, {36, 0x18a7a0}});
    CheckSlots(ctx, 0xe81ed8, {{3, 0xb2d97e}, {4, 0xb2e573}, {5, 0x147a30}, {6, 0x46390},
                               {7, 0x145770}, {8, 0x437fc0}, {9, 0x1eefc0}, {10, 0x1eeb70}, {11, 0xb2f442}, {12, 0x1474a0}, {13, 0x1474a0},
                               {14, 0xb2f3d4}});
    static constexpr uint32_t kFaces[] = {0, 4, 8, 0xc, 0x10, 0x14, 0x18, 0x1c, 0xd8};
    Environment environment(ctx);
    for (uint32_t seed = 0; seed < 600 && ctx.failures.empty(); ++seed) {
        Compare(ctx, "player resource", seed, [&](int side) {
            std::mt19937 rng(seed);
            SetUpServices();
            auto *const player = MakeResource<cHitTrackPlayerResource>(ctx, side, cHitMan::kTrackPlayerType);
            auto *const resource = static_cast<cIHitResource *>(player);
            LogPlayer(player, false);
            FillPlayer(player, rng);
            for (int step = 0; step < 8; ++step) {
                const unsigned operation = rng() % 4;
                Ev(operation);
                switch (operation) {
                case 0: {
                    if (rng() % 2) Ev(resource->AddRef());
                    void *out = At<void>(kUntouched);
                    Ev(CallSlot<bool>(resource, 14, cIHitResource::kIid, &out));
                    auto *const copy = static_cast<cHitTrackPlayerResource *>(static_cast<cIHitResource *>(out));
                    Ev(copy != player);
                    LogKey(copy->GetKey());
                    LogPlayer(copy, true);
                    Member<void *>(copy, 0xd0) = nullptr;
                    DropCopy(copy, 0x5c, out, [](void *) {});
                    if (Member<uint32_t>(player, 0x5c) == 2) Ev(resource->Release());
                    break;
                }
                case 1: CallPlainSlots(resource, {Slot{12, 3, 'b'}, Slot{13, 3, 'b'}}, rng); break;
                case 2: CallPlainSlots(player, {Slot{34, 1, 'b'}, Slot{35, 1, 'b'}, Slot{36, 1, 'b'}}, rng); break;
                default: CallCommon(player, 0xd8, kFaces, rng);
                }
                LogKey(resource->GetKey());
                LogPlayer(player, true);
                environment.LogAlive();
            }
            Ev(resource->Release());
            environment.LogAlive();
        });
    }
}
