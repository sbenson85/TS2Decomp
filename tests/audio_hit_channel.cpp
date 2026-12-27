// Differential tests for cHitChannel (lane 261223t, src/gz/cHitChannel.h): the whole class.
//
// The original side is a channel the original constructor (0xb31c80) built, with the game's eight tables; ours one our
// constructor built. Both are made in the same buffer, one after the other, so a pointer to the channel or one of its faces is
// the same word on both sides. Our side has the compiler's tables for the even seeds, and for the odd ones the game's with our
// hooks in them: those go through the hooks' adapters. Everything a channel reaches is a fake at a fixed address: the framework
// (RZFramework's cell 0x10c9378), the sound manager, the COM registry (GZCOM, stood in on both sides), a data source, and two
// "sounds": the one the channel has, and the one the registry makes. A sound has seven faces over one reference count, each
// found by the others' QueryInterface. A slot a fake does not define ends the test. The property sets are real ones: a
// channel's own is what its side creates, the definitions are ours on both sides.
//
// Compared after every call: the result, the log of every call that reaches a fake (with its arguments), every reference
// count, and the channel: every field, the vtable words as pairs (kPairs), the property sets.
//
// RVAs: construction 0xb2a2f6 (the class factory) 0xb31c80 0xb31d48 0xb31df6; cIGZSnd 0xb32945 0xb32a01 0xb32f05 0xb3292f 0xb3293a 0xb32869 0xb32f12
// 0xb32871 0xb32104 0xb32bd7 0xb32879 0xb32f1a 0xb3284a 0xb3291c 0xb32f29 0xb32859 0xb3232a 0xb32eef 0xb32142 0xb32cfa
// 0xb320e3 0xb32b63 0xb32133; its own 0xb328c6 0xb328b7 0xb328a8 0xb32f6d 0xb33037 0xb32e15 0xb32288 0xb32be6 0xb32c34
// 0xb32c82 0xb32b91 0xb32e58; cIGZSnd3D 0xb32150 0xb32d10 0xb322c3 0xb32ea6 0xb31fc4 0xb32a53 0xb32123 0xb32ce1 0xb32113
// 0xb32cc8 0xb32b79 0xb320f1; cIGZSndRegisterSet 0xb32db9 0xb32224 0xb31e3d 0xb32813 0xb32d59 0xb321b7; the others 0xb32b52
// 0xb32095 0xb3209d 0xb32ad4 0xb32b0f; helpers 0xb31e70 0xb32f3a 0xb32338. (0xb32945 and 0xb32a01 also:
// tests/audio_refcount.cpp.)
//
// Narrowings (each also in the function's status row):
// - 0xb31e70 with the 3D register set calls the new sound (0xb31f1d) and its 3D face (0xb31f2e) without asking whether there
//   is one. The registry makes a sound with that face whenever the register is set.
// - 0xb31e70 reads the class id even when the sound manager wrote none (0xb31ebf); the fake manager always writes it.
// - 0xb32f3a hands the data source to the holder unchecked (0xb32f50); 0xb32095 asks it unchecked too (0xb32098). The channel
//   has a holder, or the registry makes a sound with one, where these run.
// - 0xb32f6d converts the pitch to an unsigned number with _ftol3 (0xb32ff3, 0xb3301c), which C++ defines for 0 and up only.
//   The registers' pitches and scales are not negative.
// - 0xb32d10 and 0xb32ea6 convert the coordinates with cvttss2si (0xb32d29, 0xb32ebf), 0xb32a53 both kinds
//   (0xb32a56), 0xb32ce1 and 0xb32cc8 the distances (used at 0xb32cee, 0xb32cd5): they fit an int, others are undefined in C++.
// - 0xb328c6 pushes the looped flag with whatever the upper bytes of the register held (0xb32909). It is a bool; the fake sound
//   logs its low byte.
// - 0xb32338, the fade register (0xb323c2): without a playing sound the original calls itself for ever. Run with one that plays;
//   HitChannel_FadeRegister checks that ours ends.
// - 0xb32338 looks the patch register up and drops the value (0xb32725); ours doesn't. Nothing outside sees it.
#include "audio_hit_fakes.h"

#include "gz/HitRegisters.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cHitChannel.h"
#include "gz/cHitChannelAdapters.h"
#include "gz/cHitTrackPlayer.h" // HitRegisterProperty
#include "gz/cHitTrackPlayerServices.h"
#include "rz/StaticGetters.h"

#include <functional>
#include <iterator>
#include <list>

// Our eight tables, by the compiler's names.
extern "C" const uint8_t ts2_hit_channel_vt0, ts2_hit_channel_vt4, ts2_hit_channel_vt8, ts2_hit_channel_vtc, ts2_hit_channel_vt10,
    ts2_hit_channel_vt14, ts2_hit_channel_vt18, ts2_hit_channel_vt1c;
#pragma comment(linker, "/alternatename:_ts2_hit_channel_vt0=??_7cHitChannel@@6BcIGZSnd@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_channel_vt4=??_7cHitChannel@@6BcIGZSnd3D@gzsnd@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_channel_vt8=??_7cHitChannel@@6BcIGZSndUpdateTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_channel_vtc=??_7cHitChannel@@6BcIGZSndRegisterSet@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_channel_vt10=??_7cHitChannel@@6BcIGZSndViewUpdateTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_channel_vt14=??_7cHitChannel@@6BcIGZSndDataSourceHolder@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_channel_vt18=??_7cHitChannel@@6BcIGZSndGetElapsedTime@@@")
#pragma comment(linker, "/alternatename:_ts2_hit_channel_vt1c=??_7cHitChannel@@6BcIGZSndStreamed@@@")

namespace {

using Adapters = cHitChannelAdapters;

const vtpair::Entry kPairs[] = {
    {"cHitChannel +0", 0xe82164, [] { return static_cast<const void *>(&ts2_hit_channel_vt0); }},
    {"cHitChannel +4", 0xe82240, [] { return static_cast<const void *>(&ts2_hit_channel_vt4); }},
    {"cHitChannel +8", 0xe82288, [] { return static_cast<const void *>(&ts2_hit_channel_vt8); }},
    {"cHitChannel +c", 0xe8229c, [] { return static_cast<const void *>(&ts2_hit_channel_vtc); }},
    {"cHitChannel +10", 0xe822c4, [] { return static_cast<const void *>(&ts2_hit_channel_vt10); }},
    {"cHitChannel +14", 0xe822d8, [] { return static_cast<const void *>(&ts2_hit_channel_vt14); }},
    {"cHitChannel +18", 0xe822f0, [] { return static_cast<const void *>(&ts2_hit_channel_vt18); }},
    {"cHitChannel +1c", 0xe82304, [] { return static_cast<const void *>(&ts2_hit_channel_vt1c); }},
};
REGISTER_VT_PAIRS(kPairs);
constexpr unsigned kFaces = 8;
constexpr unsigned kSlots[kFaces] = {54, 17, 4, 9, 4, 5, 4, 5};
constexpr uint32_t kSize = 0x44;

constexpr uint32_t kParentPatch = 0xff4c97be, kParentPatchHigh = 0xffff3067;

// ---- the sounds ----

struct Sound : Fake {
    Face snd, sound3D, holder, extent, effects, elapsed, streamed;
    bool has3D, hasHolder, hasExtent, hasEffects, hasElapsed, hasStreamed; // what QueryInterface answers
    bool playing, loaded, loads, plays, takesPitch, answer;
    uint32_t pitch, id;
    float sizes[3];
};
Sound gSounds[2]; // the channel's, and what the registry makes
Object gFramework, gManager, gRegistry, gSource;
bool gRegistryAnswers;
uint8_t *gChannel;

Sound &SoundOf(Face *face) { return *static_cast<Sound *>(face->owner); }
uint32_t IndexOf(Face *face) { return uint32_t(&SoundOf(face) - gSounds); }

uint32_t __fastcall SoundQuery(Face *face, void *, uint32_t iid, void **out)
{
    Sound &sound = SoundOf(face);
    if (iid == cIGZSndDataSourceHolder::kIid) Log({0x100, IndexOf(face)}); // the original initialises the sound first
    Face *found = nullptr;
    if (iid == cIGZSnd::kIid) found = &sound.snd;
    else if (iid == gzsnd::cIGZSnd3D::kIid && sound.has3D) found = &sound.sound3D;
    else if (iid == cIGZSndDataSourceHolder::kIid && sound.hasHolder) found = &sound.holder;
    else if (iid == cIGZSndEa3d::kIid && sound.hasExtent) found = &sound.extent;
    else if (iid == cIGZSndEaEffects::kIid && sound.hasEffects) found = &sound.effects;
    else if (iid == cIGZSndGetElapsedTime::kIid && sound.hasElapsed) found = &sound.elapsed;
    else if (iid == cIGZSndStreamed::kIid && sound.hasStreamed) found = &sound.streamed;
    if (!found) return Bool(false);
    ++sound.refs;
    *out = found;
    return Bool(true);
}
// Slots that only log: with no argument, one, or three. They answer the sound's `answer`.
template <uint32_t Code> uint32_t __fastcall Event0(Face *face, void *)
{
    Log({Code, IndexOf(face)});
    return Bool(SoundOf(face).answer);
}
template <uint32_t Code> uint32_t __fastcall Event1(Face *face, void *, uint32_t a)
{
    Log({Code, IndexOf(face), a});
    return Bool(SoundOf(face).answer);
}
template <uint32_t Code> uint32_t __fastcall Event3(Face *face, void *, uint32_t a, uint32_t b, uint32_t c)
{
    Log({Code, IndexOf(face), a, b, c});
    return Bool(SoundOf(face).answer);
}
uint32_t __fastcall SoundPlay(Face *face, void *, uint32_t volume, uint32_t looped, uint32_t c)
{
    Log({0x106, IndexOf(face), volume, looped & 0xff, c});
    return Bool(SoundOf(face).plays);
}
uint32_t __fastcall SoundIsPlaying(Face *face, void *) { return Bool(SoundOf(face).playing); }
uint32_t __fastcall SoundGetId(Face *face, void *) { return SoundOf(face).id; }
uint32_t __fastcall SoundLoad(Face *face, void *)
{
    Log({0x114, IndexOf(face)});
    SoundOf(face).loaded = SoundOf(face).loads;
    return Bool(SoundOf(face).loads);
}
uint32_t __fastcall SoundIsLoaded(Face *face, void *) { return Bool(SoundOf(face).loaded); }
uint32_t __fastcall SoundGetPitch(Face *face, void *) { return SoundOf(face).pitch; }
uint32_t __fastcall SoundSetPitch(Face *face, void *, uint32_t pitch)
{
    Log({0x127, IndexOf(face), pitch});
    return Bool(SoundOf(face).takesPitch);
}
uint32_t __fastcall SoundSlot28(Face *face, void *) { return SoundOf(face).id * 3 + 1; }
uint32_t __fastcall Set3DFlag(Face *face, void *, uint32_t flag)
{
    Log({0x315, IndexOf(face), flag & 0xff});
    return Bool(true);
}
Face *__fastcall HolderGetSource(Face *face, void *) { return SoundOf(face).answer ? &gSource.face : nullptr; }
uint32_t __fastcall GetExtent(Face *face, void *, float *width, float *height, float *scaled)
{
    const float *const sizes = SoundOf(face).sizes;
    *width = sizes[0];
    *height = sizes[1];
    *scaled = sizes[2];
    return kDirty;
}
uint32_t __fastcall GetExtentLength(Face *face, void *, float *length)
{
    *length = SoundOf(face).sizes[0] * 2;
    return kDirty;
}
uint32_t __fastcall GetElapsed(Face *face, void *, uint32_t *elapsed)
{
    *elapsed = SoundOf(face).id + 9;
    return Bool(SoundOf(face).answer);
}

Table gSndTable{S(0, &SoundQuery), S(3, &Event0<0x103>), S(4, &Event0<0x104>), S(6, &SoundPlay), S(7, &SoundIsPlaying),
                S(9, &Event0<0x109>), S(12, &SoundGetId), S(13, &Event1<0x113>), S(14, &SoundLoad), S(15, &Event0<0x115>),
                S(16, &SoundIsLoaded), S(17, &Event1<0x117>), S(18, &Event0<0x118>), S(21, &Event1<0x121>), S(25, &Event1<0x125>),
                S(26, &SoundGetPitch), S(27, &SoundSetPitch), S(28, &SoundSlot28)};
Table gSound3DTable{S(5, &Event3<0x305>), S(7, &Event3<0x307>), S(12, &Event1<0x312>), S(14, &Event1<0x314>), S(15, &Set3DFlag)};
uint32_t __fastcall HolderSetSource(Face *face, void *, Face *source, uint32_t unused)
{
    Log({0x403, IndexOf(face), P(source), unused});
    return Bool(true);
}
Table gHolderTable{S(3, &HolderSetSource), S(4, &HolderGetSource)};
Table gExtentTable{S(4, &Event3<0x504>), S(5, &GetExtent), S(6, &Event1<0x506>), S(7, &GetExtentLength)};
Table gEffectsTable{S(3, &Event1<0x603>), S(4, &Event1<0x604>), S(5, &Event1<0x605>), S(6, &Event1<0x606>), S(7, &Event1<0x607>)};
Table gElapsedTable{S(3, &GetElapsed)};
Table gStreamedTable{S(3, &Event1<0x703>), S(4, &Event1<0x704>)};

// ---- the services ----

bool gHasManager;
uint32_t __fastcall GetSystemService(Face *, void *, uint32_t id, uint32_t iid, void **out)
{
    if (id != 0x1af85bfb || iid != 0x3af85bb7 || !gHasManager) return Bool(false);
    ++gManager.refs;
    *out = &gManager.face;
    return Bool(true);
}
constexpr uint32_t kClass2D = 0x2d2d2d2d, kClass3D = 0x3d3d3d3d;
template <uint32_t ClassId> uint32_t __fastcall GetClassId(Face *, void *, uint32_t *out)
{
    *out = ClassId;
    return Bool(true);
}
constexpr unsigned kDefinitions = 6;
cGZPropertySetUint32 *gDefinitions[kDefinitions]; // each may name the next one as its parent
uint32_t __fastcall OpenThroughResources(Face *, void *, const uint32_t *key, uint32_t iid, void **out)
{
    Log({0x203, key[0], key[1], key[2], key[3], iid});
    const uint32_t index = key[2] & 0xff;
    if (index == 0 || index >= kDefinitions) return Bool(false);
    gDefinitions[index]->AddRef();
    *out = static_cast<cIGZPropertySetUint32 *>(gDefinitions[index]);
    return Bool(true);
}
uint32_t __fastcall GetClassObject(Face *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Log({0x903, classId, iid, P(*out)});
    if (!gRegistryAnswers) return Bool(false);
    ++gSounds[1].refs;
    *out = &gSounds[1].snd;
    return Bool(true);
}
Face *__cdecl StandGZCOM() { return &gRegistry.face; }

Table gFrameworkTable{S(5, &GetSystemService)};
Table gManagerTable{S(3, &OpenThroughResources), S(9, &GetClassId<kClass2D>), S(11, &GetClassId<kClass3D>)};
Table gRegistryTable{S(3, &GetClassObject)};
Table gSourceTable{};
const std::pair<Object *, Table *> kObjects[] = {
    {&gFramework, &gFrameworkTable}, {&gManager, &gManagerTable}, {&gRegistry, &gRegistryTable}, {&gSource, &gSourceTable}};

struct Environment {
    GameHeap heap;
    Cell<void *> framework{0x10c9378};
    shape::StandIn registry{0x1ae18d, &GZCOM, &StandGZCOM};
    Environment()
    {
        for (auto &definition : gDefinitions) {
            definition = new cGZPropertySetUint32;
            definition->AddRef();
        }
    }
    ~Environment()
    {
        for (auto &definition : gDefinitions) definition->Release();
    }
};

void ResetFakes(std::mt19937 &rng)
{
    gLog.clear();
    *GameAddress<void *>(0x10c9378) = &gFramework.face;
    for (const auto &[object, table] : kObjects) {
        object->refs = 100;
        object->face = {table->slot, object};
    }
    for (Sound &sound : gSounds) {
        const bool made = &sound == &gSounds[1];
        sound.refs = 100;
        sound.snd = {gSndTable.slot, &sound};
        sound.sound3D = {gSound3DTable.slot, &sound};
        sound.holder = {gHolderTable.slot, &sound};
        sound.extent = {gExtentTable.slot, &sound};
        sound.effects = {gEffectsTable.slot, &sound};
        sound.elapsed = {gElapsedTable.slot, &sound};
        sound.streamed = {gStreamedTable.slot, &sound};
        sound.has3D = made || rng() % 3 != 0;
        sound.hasHolder = true;
        sound.hasExtent = rng() % 3 != 0;
        sound.hasEffects = rng() % 3 != 0;
        sound.hasElapsed = rng() % 3 != 0;
        sound.hasStreamed = rng() % 3 != 0;
        sound.playing = rng() % 2 != 0;
        sound.loaded = rng() % 4 != 0;
        sound.loads = rng() % 4 != 0;
        sound.plays = rng() % 2 != 0;
        sound.takesPitch = rng() % 2 != 0;
        sound.answer = rng() % 2 != 0;
        sound.pitch = 0x300 + rng() % 0x200;
        sound.id = rng();
        for (float &size : sound.sizes) size = float(rng() % 1000) / 8;
    }
    gRegistryAnswers = true;
    gHasManager = true;
}

// ---- values ----

constexpr uint32_t kProperties[] = {
    hit::kArgument0, hit::kPatch, hit::kVolume, hit::kExternalVolume, hit::kExternalPan, hit::kPitch, hit::kPaused,
    hit::kPlayIn3D, hit::kHeadRelative, hit::kMinDistance, hit::kMaxDistance, hit::kPositionX, hit::kPositionY,
    hit::kPositionZ, hit::kFadeOn, hit::kInterruptible, hit::kLooped, hit::kVelocityX, hit::kVelocityY,
    hit::kVelocityZ, hit::kUnidentified43, hit::kDryLevel, hit::kWetLevel, hit::kLowPass, hit::kHighPass,
    hit::kPlaybackRate, hit::kExtent, hit::kExtentWidth, hit::kExtentHeight, hit::kExtentScaled, hit::kPitchScale,
    kParentPatch, 0x12345678};
uint32_t RandomProperty(std::mt19937 &rng) { return kProperties[rng() % std::size(kProperties)]; }
uint32_t PropertyValue(uint32_t property, std::mt19937 &rng)
{
    switch (property) {
    case hit::kPitch: return rng() % 0x800;
    case hit::kPitchScale: return rng() % 5;
    case hit::kPaused: return rng() % 3;
    case hit::kPlayIn3D:
    case hit::kLooped:
    case hit::kHeadRelative: return rng() % 2;
    case hit::kInterruptible: return rng() % 3;
    case kParentPatch: return rng() % (kDefinitions + 2);
    case hit::kMinDistance:
    case hit::kMaxDistance: return rng() % 2 ? rng() % 500 : 0;
    default: break;
    }
    switch (rng() % 4) {
    case 0: return 0;
    case 1: return 0u - rng() % 2000;
    default: return rng() % 3000;
    }
}
float FloatValue(uint32_t property, std::mt19937 &rng)
{
    const bool pitch = property == hit::kPitch || property == hit::kPitchScale;
    return rng() % 6 == 0 ? 0.0f : float(rng() % 4000) / 1000 - (pitch ? 0.0f : 2.0f);
}
float Coordinate(std::mt19937 &rng) { return rng() % 6 == 0 ? -0.5f : float(int32_t(rng() % 2000001) - 1000000) / 64; }
// A register by its number (when it has one) or its property.
uint32_t NumberOrProperty(uint32_t property, std::mt19937 &rng)
{
    if (rng() % 2)
        for (uint32_t number = 0; number < 0x5b; ++number)
            if (HitRegisterProperty(number) == property) return number;
    return property;
}
void SetValue(cIGZPropertySetUint32 *set, uint32_t property, uint32_t value)
{
    gz::AnyUint32 any(value);
    set->SetProperty(&property, &any);
}

// ---- a side's channel ----

alignas(8) uint8_t gBuffer[kSize + 16];
uint32_t &W(uint32_t offset) { return *reinterpret_cast<uint32_t *>(gChannel + offset); }
cHitChannel *Whole() { return reinterpret_cast<cHitChannel *>(gChannel); } // for its own slots, through its table
cIGZSnd *Snd() { return reinterpret_cast<cIGZSnd *>(gChannel); }
gzsnd::cIGZSnd3D *Snd3D() { return reinterpret_cast<gzsnd::cIGZSnd3D *>(gChannel + 4); }
cIGZSndUpdateTarget *Target() { return reinterpret_cast<cIGZSndUpdateTarget *>(gChannel + 8); }
cIGZSndRegisterSet *Registers() { return reinterpret_cast<cIGZSndRegisterSet *>(gChannel + 0xc); }
cIGZSndDataSourceHolder *Holder() { return reinterpret_cast<cIGZSndDataSourceHolder *>(gChannel + 0x14); }
cIGZSndGetElapsedTime *Elapsed() { return reinterpret_cast<cIGZSndGetElapsedTime *>(gChannel + 0x18); }
cIGZSndStreamed *Streamed() { return reinterpret_cast<cIGZSndStreamed *>(gChannel + 0x1c); }
using SetList = std::list<cRZAutoRefCount<cIGZPropertySetUint32>>; // the same library's on both sides
SetList &Sets() { return *reinterpret_cast<SetList *>(gChannel + 0x3c); }

const std::array<HookedTable, kFaces> &HookedTables()
{
    static const std::array<HookedTable, kFaces> tables = [] {
        std::array<HookedTable, kFaces> made;
        for (unsigned face = 0; face < kFaces; ++face) made[face] = MakeHookedTable(kPairs[face].gameRva, kSlots[face]);
        return made;
    }();
    return tables;
}
bool gHooked;

void BuildChannel(std::mt19937 &rng)
{
    gChannel = gBuffer;
    std::memset(gBuffer, 0, sizeof(gBuffer));
    Pick(0xb31c80, &Adapters::Construct)(gChannel, nullptr);
    if (gOurs && gHooked)
        for (unsigned face = 0; face < kFaces; ++face) W(face * 4) = P(HookedTables()[face].data());
    Snd()->AddRef();

    for (unsigned i = 0; i < kDefinitions; ++i) {
        gDefinitions[i]->Clear();
        for (unsigned n = rng() % 8; n; --n) {
            const uint32_t property = RandomProperty(rng);
            if (property != kParentPatch) SetValue(gDefinitions[i], property, PropertyValue(property, rng));
        }
        if (rng() % 4) SetValue(gDefinitions[i], kParentPatch, rng() % 5 ? i + 1 : 0); // the last one's isn't found
        if (rng() % 3 == 0) SetValue(gDefinitions[i], kParentPatchHigh, rng());
    }
    for (unsigned n = rng() % 12; n; --n) {
        const uint32_t property = RandomProperty(rng);
        Registers()->SetRegister(property, PropertyValue(property, rng), true);
    }
    if (rng() % 3 == 0) Registers()->SetRegister(kParentPatchHigh, rng(), true);
    if (rng() % 3 == 0) Registers()->SetRegisterFloat(hit::kPitchScale, FloatValue(hit::kPitchScale, rng), true);
    for (unsigned n = rng() % 3; n; --n) {
        gDefinitions[n]->AddRef();
        *Sets().emplace_back().AsPPVoid() = static_cast<cIGZPropertySetUint32 *>(gDefinitions[n]);
    }
    if (rng() % 8 == 0) Sets().emplace_back(); // a place without a set
    if (rng() % 3) {
        gSounds[0].refs += 2;
        W(0x2c) = P(&gSounds[0].snd);
        W(0x30) = P(&gSounds[0].holder);
    }
    if (rng() % 2) Holder()->SetDataSource(reinterpret_cast<cIGZUnknown *>(&gSource.face), rng());
    W(0x24) = rng() % 0x800;
}

void DumpSet(Words &out, cIGZPropertySetUint32 *set)
{
    std::map<uint32_t, std::pair<uint32_t, uint32_t>> values;
    uint32_t key;
    void *value;
    for (bool more = set->GetFirst(&key, &value); more; more = set->GetNext(&key, &value))
        values[key] = {static_cast<cIGZAny *>(value)->GetType(), static_cast<uint32_t *>(value)[1]};
    out.push_back(uint32_t(values.size()));
    for (const auto &[k, v] : values) out.insert(out.end(), {k, v.first, v.second});
}
Words DumpChannel()
{
    Words out;
    for (unsigned f = 0; f < kFaces; ++f)
        out.push_back((gOurs && gHooked && W(f * 4) == P(HookedTables()[f].data())) ||
                      vtpair::IsTableOf(W(f * 4), gOurs ? vtpair::Side::Ours : vtpair::Side::Original, kPairs[f].gameRva));
    for (uint32_t at = 0x20; at < 0x3c; at += 4) out.push_back(at == 0x28 ? gChannel[at] : W(at));
    out.push_back(uint32_t(Sets().size()));
    for (auto it = Sets().begin(); it != Sets().end(); ++it) {
        if (it == Sets().begin()) DumpSet(out, it->Get());
        else out.push_back(P(it->Get()));
    }
    return out;
}
Words DumpFakes()
{
    Words out;
    for (const auto &[object, table] : kObjects) out.push_back(uint32_t(object->refs));
    for (const Sound &sound : gSounds) out.push_back(uint32_t(sound.refs));
    return out;
}

using Body = std::function<Words(std::mt19937 &rng)>;
void RunBoth(difftest::Context &ctx, uint32_t seed, const Body &body)
{
    struct Outcome {
        Words results, log, channel, fakes;
    } outcome[2];
    ++ctx.cases;
    for (int side = 0; side < 2; ++side) {
        gOurs = side == 1;
        gHooked = seed % 2 != 0;
        gContext = &ctx;
        std::mt19937 rng(seed * 2654435761u + 17);
        char mark[64];
        std::snprintf(mark, sizeof(mark), "%s: seed %u", gOurs ? "ours" : "original", seed);
        ctx.Mark(mark);
        ResetFakes(rng);
        BuildChannel(rng);
        gLog.clear();
        Outcome &out = outcome[side];
        out.results = body(rng);
        out.channel = DumpChannel();
        out.fakes = DumpFakes();
        Pick(0xb31d48, &Adapters::Destruct)(Whole(), nullptr);
        out.log = gLog;
        const Words after = DumpFakes();
        out.fakes.insert(out.fakes.end(), after.begin(), after.end());
        for (cGZPropertySetUint32 *definition : gDefinitions) { // nobody kept one
            definition->AddRef();
            out.fakes.push_back(definition->Release());
        }
    }
    Differs(ctx, "results", outcome[0].results, outcome[1].results, seed) || Differs(ctx, "calls", outcome[0].log, outcome[1].log, seed) ||
        Differs(ctx, "channel", outcome[0].channel, outcome[1].channel, seed) || Differs(ctx, "fakes", outcome[0].fakes, outcome[1].fakes, seed);
}
void RunSeeds(difftest::Context &ctx, unsigned seeds, const Body &body)
{
    const Environment environment;
    for (uint32_t seed = 1; seed <= seeds && ctx.failures.empty(); ++seed) RunBoth(ctx, seed, body);
}

// Whether a change of this register would send the original round for ever (see the narrowings).
bool EndlessFade(uint32_t property) { return property == hit::kFadeOn && !Snd()->IsPlaying(); }
// Three floats' places, written or not; now and then one that isn't asked for.
struct Triple {
    float value[3] = {77.5f, 78.5f, 79.5f};
    float *at[3];
    explicit Triple(std::mt19937 &rng)
    {
        for (int i = 0; i < 3; ++i) at[i] = rng() % 4 ? &value[i] : nullptr;
    }
    void Put(Words &out) const
    {
        for (const float v : value) out.push_back(Bits(v));
    }
};

// The channel's slots, each a function that calls one through the channel's own table.
const std::function<void(Words &, std::mt19937 &)> kSlotCalls[] = {
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->Init()); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->Shutdown()); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->UnidentifiedSlot5(1, 2, 3, 4)); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->Play(1, 2, 3)); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->IsPlaying()); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->Stop()); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->Finish()); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->GetId()); },
    [](Words &, std::mt19937 &rng) { Snd()->SetId(rng()); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->Load()); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->Unload()); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->IsLoaded()); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Snd()->Pause(rng())); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->Resume()); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->IsPaused()); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->GetVolume()); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Snd()->SetVolume(rng() % 0x800)); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->GetPan()); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Snd()->SetPan(rng() % 0x400)); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->UnidentifiedSlot26()); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Snd()->SetPitch(rng() % 0x800)); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd()->UnidentifiedSlot28()); },
    [](Words &out, std::mt19937 &) { // the ones that do nothing
        int32_t word = 5;
        out.insert(out.end(), {Snd()->UnidentifiedSlot10(), Snd()->UnidentifiedSlot11(), Snd()->FadeTo(1, 2, 3, 4), Snd()->IsFading(),
                               Snd()->UnidentifiedSlot29(1, 2), Snd()->UnidentifiedSlot30(1, 2), Snd()->UnidentifiedSlot31(),
                               Snd()->UnidentifiedSlot33(1), Snd()->UnidentifiedSlot34(&word), Snd()->UnidentifiedSlot35("x", 1, 2),
                               Snd()->UnidentifiedSlot36(nullptr, 1), Whole()->UnidentifiedSlot46(1, 2), uint32_t(word)});
        Snd()->UnidentifiedSlot32(1);
        Snd3D()->UnidentifiedSlot10(nullptr);
        Target()->Update(3);
    },
    [](Words &out, std::mt19937 &) { // the faces
        out.insert(out.end(), {P(Whole()->AsUpdateTarget()) - P(gChannel), P(Whole()->GetRegisterSet()) - P(gChannel),
                               P(Snd3D()->AsSnd()) - P(gChannel)});
    },
    [](Words &out, std::mt19937 &) { // QueryInterface, from different faces
        for (const uint32_t iid : {cIGZSnd::kIid, gzsnd::cIGZSnd3D::kIid, cIGZSndUpdateTarget::kIid, cIGZSndRegisterSet::kIid,
                                   cIGZSndViewUpdateTarget::kIid, cIGZSndDataSourceHolder::kIid, cIGZSndGetElapsedTime::kIid,
                                   cIGZSndStreamed::kIid, 1u, 0x99u}) {
            void *face = gChannel;
            out.push_back(Snd()->QueryInterface(iid, &face));
            out.push_back(P(face) - P(gChannel));
            out.push_back(Streamed()->QueryInterface(iid, &face));
            out.push_back(P(face) - P(gChannel));
        }
        out.push_back(Holder()->AddRef());
        out.push_back(Elapsed()->Release());
    },
    [](Words &out, std::mt19937 &) { out.push_back(Whole()->Start()); },
    [](Words &out, std::mt19937 &) { out.push_back(Whole()->StopSound()); },
    [](Words &out, std::mt19937 &) { out.push_back(Whole()->FinishSound()); },
    [](Words &out, std::mt19937 &) { out.push_back(Whole()->IsSoundPlaying()); },
    [](Words &out, std::mt19937 &) { out.push_back(Whole()->ApplyPitch()); },
    [](Words &out, std::mt19937 &) { out.push_back(Whole()->UpdateSound()); },
    [](Words &, std::mt19937 &rng) { Whole()->SetExtent(Coordinate(rng)); },
    [](Words &out, std::mt19937 &) {
        float length = 3.5f;
        Whole()->GetExtentLength(&length);
        out.push_back(Bits(length));
    },
    [](Words &out, std::mt19937 &rng) { out.push_back(Whole()->SetDryLevel(Coordinate(rng))); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Whole()->SetWetLevel(Coordinate(rng))); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Whole()->SetLowPass(rng())); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Whole()->SetHighPass(rng())); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Whole()->SetUnidentifiedEffect(Coordinate(rng))); },
    [](Words &out, std::mt19937 &rng) {
        const Triple place(rng);
        Snd3D()->GetPosition(place.at[0], place.at[1], place.at[2]);
        place.Put(out);
    },
    [](Words &out, std::mt19937 &rng) {
        const float x = Coordinate(rng), y = Coordinate(rng), z = Coordinate(rng);
        out.push_back(Snd3D()->SetPosition(x, y, z));
    },
    [](Words &out, std::mt19937 &rng) {
        const Triple values(rng);
        Snd3D()->UnidentifiedSlot6(values.at[0], values.at[1], values.at[2]);
        values.Put(out);
    },
    [](Words &out, std::mt19937 &rng) {
        const float a = Coordinate(rng), b = Coordinate(rng), c = Coordinate(rng);
        out.push_back(Snd3D()->UnidentifiedSlot7(a, b, c));
    },
    [](Words &out, std::mt19937 &rng) {
        const Triple place(rng), values(rng);
        Snd3D()->UnidentifiedSlot8(place.at[0], place.at[1], place.at[2], values.at[0], values.at[1], values.at[2]);
        place.Put(out);
        values.Put(out);
    },
    [](Words &out, std::mt19937 &rng) {
        float v[6];
        for (float &value : v) value = Coordinate(rng);
        out.push_back(Snd3D()->UnidentifiedSlot9(v[0], v[1], v[2], v[3], v[4], v[5]));
    },
    [](Words &out, std::mt19937 &) {
        float least = 4.5f, most = 5.5f;
        Snd3D()->GetMinDistance(&least);
        Snd3D()->GetMaxDistance(&most);
        out.insert(out.end(), {Bits(least), Bits(most)});
    },
    [](Words &out, std::mt19937 &rng) { out.push_back(Snd3D()->SetMinDistance(Coordinate(rng))); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Snd3D()->SetMaxDistance(Coordinate(rng))); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Snd3D()->UnidentifiedSlot15(rng() % 2 ? rng() : 0x100)); },
    [](Words &out, std::mt19937 &) { out.push_back(Snd3D()->UnidentifiedSlot16()); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Registers()->GetRegister(NumberOrProperty(RandomProperty(rng), rng))); },
    [](Words &, std::mt19937 &rng) {
        const uint32_t id = NumberOrProperty(RandomProperty(rng), rng);
        Registers()->NotifyRegisterChanged(id, rng() % 2);
    },
    [](Words &out, std::mt19937 &rng) { out.push_back(Registers()->HasRegister(NumberOrProperty(RandomProperty(rng), rng))); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Bits(Registers()->GetRegisterFloat(NumberOrProperty(RandomProperty(rng), rng)))); },
    [](Words &out, std::mt19937 &rng) { out.push_back(Registers()->GetRegister(rng() % 0x140)); }, // any number, and just past them
    [](Words &out, std::mt19937 &rng) {
        out.push_back(Holder()->SetDataSource(rng() % 2 ? reinterpret_cast<cIGZUnknown *>(&gSource.face) : nullptr, rng()));
    },
    [](Words &out, std::mt19937 &) {
        if (W(0x30)) out.push_back(P(Holder()->GetDataSource()));
    },
    [](Words &out, std::mt19937 &) {
        uint32_t elapsed = 0x77;
        out.push_back(Elapsed()->GetElapsedTime(&elapsed));
        out.push_back(elapsed);
    },
    [](Words &, std::mt19937 &rng) { Streamed()->UnidentifiedSlot3(rng()); },
    [](Words &, std::mt19937 &rng) { Streamed()->UnidentifiedSlot4(Coordinate(rng)); },
};

} // namespace

// Each slot in turn, then two others on the channel it leaves.
DIFF_TEST(HitChannel_Slots, 0xb328c6, 0xb33037, 0xb32f6d, 0xb32879, 0xb32224, 0xb321b7)
{
    RunSeeds(ctx, 6000, [](std::mt19937 &rng) {
        Words out;
        static unsigned next[2];
        kSlotCalls[next[gOurs]++ % std::size(kSlotCalls)](out, rng);
        for (int i = 0; i < 2; ++i) kSlotCalls[rng() % std::size(kSlotCalls)](out, rng);
        return out;
    });
}

// A register set, quietly or not, as a whole number and as a float: every register the channel reacts to.
DIFF_TEST(HitChannel_SetRegister, 0xb32db9, 0xb32d59, 0xb32338)
{
    RunSeeds(ctx, 6000, [](std::mt19937 &rng) {
        Words out;
        for (int i = 0; i < 3; ++i) {
            const uint32_t property = RandomProperty(rng);
            const uint32_t id = NumberOrProperty(property, rng);
            const bool quiet = rng() % 4 == 0 || EndlessFade(property);
            if (rng() % 3) out.push_back(Registers()->SetRegister(id, PropertyValue(property, rng), quiet));
            else out.push_back(Registers()->SetRegisterFloat(id, property == kParentPatch ? 0.0f : FloatValue(property, rng), quiet));
        }
        return out;
    });
}

DIFF_TEST(HitChannel_OnRegisterChanged, 0xb32338)
{
    RunSeeds(ctx, 4000, [](std::mt19937 &rng) {
        const uint32_t property = RandomProperty(rng);
        if (EndlessFade(property)) return Words{};
        return Words{Pick(0xb32338, &Adapters::OnRegisterChanged)(Whole(), nullptr, property) ? 1u : 0u};
    });
}

// Ours ends where the original doesn't: the fade register goes back to 0.
DIFF_TEST(HitChannel_FadeRegister, 0xb32338)
{
    const Environment environment;
    std::mt19937 rng(5);
    ResetFakes(rng);
    gContext = &ctx;
    gOurs = true;
    gHooked = false;
    BuildChannel(rng);
    Snd()->Shutdown();
    ++ctx.cases;
    if (!Registers()->SetRegister(hit::kFadeOn, 1, false)) ctx.Fail("the change isn't answered with true");
    if (Registers()->GetRegister(hit::kFadeOn) != 0) ctx.Fail("the fade register is still set");
    Adapters::Destruct(Whole(), nullptr);
}

// The sound made: 2D or 3D, with or without a holder; none only when it isn't to be a 3D one.
DIFF_TEST(HitChannel_CreateSound, 0xb31e70, 0xb32f3a)
{
    RunSeeds(ctx, 3000, [](std::mt19937 &rng) {
        Words out;
        const bool is3D = Registers()->GetRegister(hit::kPlayIn3D) != 0;
        if (rng() % 3 == 0) {
            out.push_back(Pick(0xb32f3a, &Adapters::PrepareSound)(Whole(), nullptr));
            return out;
        }
        gRegistryAnswers = is3D || rng() % 4 != 0;
        gSounds[1].hasHolder = rng() % 3 != 0;
        out.push_back(Pick(0xb31e70, &Adapters::CreateSound)(Whole(), nullptr));
        return out;
    });
}

// A channel whose sound is gone (Shutdown keeps the holder), when no new one is made.
DIFF_TEST(HitChannel_NoSound, 0xb328c6, 0xb32879, 0xb32f3a, 0xb3292f, 0xb3293a)
{
    RunSeeds(ctx, 300, [](std::mt19937 &rng) {
        Words out;
        if (!W(0x30)) return out;
        Registers()->SetRegister(hit::kPlayIn3D, 0, true);
        Snd()->Shutdown();
        gRegistryAnswers = false;
        out.push_back(Whole()->Start());
        out.push_back(Snd()->Load());
        out.push_back(Snd()->UnidentifiedSlot5(1, 2, 3, 4));
        out.push_back(Snd()->Play(1, 2, 3));
        out.push_back(Pick(0xb32f3a, &Adapters::PrepareSound)(Whole(), nullptr));
        out.push_back(rng() % 2 ? Snd()->IsLoaded() : Snd()->IsPlaying());
        return out;
    });
}

// The constructor on dirty memory, with and without a sound manager; the destructor; Release's end, which frees the channel.
DIFF_TEST(HitChannel_Lifetime, 0xb31c80, 0xb31d48, 0xb31df6, 0xb32a01)
{
    const Environment environment;
    gContext = &ctx;
    for (uint32_t seed = 0; seed < 200 && ctx.failures.empty(); ++seed) {
        Words out[2];
        ++ctx.cases;
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            gHooked = seed % 2 != 0;
            std::mt19937 rng(seed);
            ResetFakes(rng);
            gHasManager = rng() % 4 != 0;
            gChannel = static_cast<uint8_t *>(::operator new(kSize));
            for (uint32_t at = 0; at < kSize; ++at) gChannel[at] = uint8_t(rng());
            out[side].push_back(P(Pick(0xb31c80, &Adapters::Construct)(gChannel, nullptr)) == P(gChannel));
            const Words made = [] {
                const bool hooked = std::exchange(gHooked, false);
                Words words = DumpChannel();
                gHooked = hooked;
                return words;
            }();
            out[side].insert(out[side].end(), made.begin(), made.end());
            if (gOurs && gHooked)
                for (unsigned face = 0; face < kFaces; ++face) W(face * 4) = P(HookedTables()[face].data());
            if (rng() % 2) {
                gSounds[0].refs += 2;
                W(0x2c) = P(&gSounds[0].snd);
                W(0x30) = P(&gSounds[0].holder);
                Holder()->SetDataSource(reinterpret_cast<cIGZUnknown *>(&gSource.face), 2);
            }
            switch (rng() % 3) {
            case 0:
                Snd()->AddRef();
                Snd()->AddRef();
                out[side].push_back(Snd()->Release());
                out[side].push_back(W(0x20));
                out[side].push_back(Registers()->Release()); // the last one frees it
                break;
            case 1:
                Pick(0xb31df6, &Adapters::DeletingDestructor)(Whole(), nullptr, 1);
                break;
            default:
                out[side].push_back(P(Pick(0xb31df6, &Adapters::DeletingDestructor)(Whole(), nullptr, 0)) == P(gChannel));
                ::operator delete(gChannel);
            }
            const Words fakes = DumpFakes();
            out[side].insert(out[side].end(), fakes.begin(), fakes.end());
            out[side].insert(out[side].end(), gLog.begin(), gLog.end());
        }
        Differs(ctx, "outcomes", out[0], out[1], seed);
    }
}

namespace {
// The heap's free blocks of `size` bytes, filled with other bytes on each side: a factory's new object shows what its
// constructor leaves unwritten as a difference every time, not by the luck of what was freed before.
void DirtyHeap(size_t size, int side)
{
    void *blocks[64];
    for (void *&block : blocks) block = std::memset(::operator new(size), side ? 0x5a : 0xa5, size);
    for (void *const block : blocks) ::operator delete(block);
}
} // namespace

// The class factory: a new channel without a reference, on its first face; the last Release frees it.
DIFF_TEST(HitChannel_Create, 0xb2a2f6)
{
    const Environment environment;
    gContext = &ctx;
    for (uint32_t seed = 0; seed < 8 && ctx.failures.empty(); ++seed) {
        Words out[2];
        ++ctx.cases;
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            gHooked = false;
            std::mt19937 rng(seed);
            ResetFakes(rng);
            gHasManager = seed % 2 != 0;
            DirtyHeap(kSize, side);
            cIGZSnd *const made = Pick(0xb2a2f6, &cHitChannel::Create)();
            if (!made) return ctx.Fail("no channel (ours %d)", side);
            gChannel = reinterpret_cast<uint8_t *>(made);
            out[side] = DumpChannel();
            made->AddRef();
            out[side].push_back(made->Release());
            const Words fakes = DumpFakes();
            out[side].insert(out[side].end(), fakes.begin(), fakes.end());
            out[side].insert(out[side].end(), gLog.begin(), gLog.end());
        }
        Differs(ctx, "outcomes", out[0], out[1], seed);
    }
}
