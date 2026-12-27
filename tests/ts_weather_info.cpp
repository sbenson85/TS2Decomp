// Differential tests for cTSWeatherInfo (src/ts/cTSWeatherInfo.*): the season and weather of a neighbourhood or lot.
//
// Standalone shape (docs/standalone-shape.md): the original side's object is built by the original factory 0x4f4570 (the game's
// vtables), ours by our Create (the factory hook's entry), and both are called through their own vtable slots, as the game's
// callers reach them. WeatherInfo_Slots covers the shared bodies and the face thunks.
//
// Fakes: LookupLotWeatherConstant (a tuning table; both sides' by shape::StandIn), the message server's cell (MessageSend logs the
// message), an input stream with scripted reads and an output stream that records, a source object for CopyFrom, and copies of the
// object's vtable with recording SetDirty / SendChangeMessage / AddRef slots. Every comparison covers the result, the event log
// and the object's whole state (its name by text).
//
// The original's Read reads most fields through an uninitialised local, so a failing read that writes nothing leaves stack junk
// there; only the three fields it reads in place (and the version, preset to 0) are made to fail.
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "game_allocator.h"
#include "rz/GeneralAllocator.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "shape.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSWeatherInfo.h"

#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using Blob = std::vector<uint32_t>;
using Weather = cTSWeatherInfo;

enum : uint32_t {
    evLookup = 1, evSend, evSetDirty, evAddRef, evReadVersion, evReadInt, evReadName, evWriteVersion, evWriteInt, evWriteName, evError,
    evSource, evChange,
};
Blob gEv;
void Ev(std::initializer_list<uint32_t> words) { gEv.insert(gEv.end(), words); }
void EvText(const char *text)
{
    gEv.push_back(uint32_t(std::strlen(text)));
    for (; *text; ++text) gEv.push_back(uint8_t(*text));
}

constexpr uint32_t kSerialFace = 4, kDescribeFace = 8, kUnknownFace = 0xc;
constexpr uint32_t kFaces[4] = {0, kSerialFace, kDescribeFace, kUnknownFace};
constexpr uint32_t kGameTables[4] = {Weather::kVTable, Weather::kSerialVTable, Weather::kDescribeVTable, Weather::kUnknownVTable};
constexpr unsigned kSlots = 42;

// Slot `slot` of the vtable at `face`, called with `this` = face.
template <class R, class... A> R CallSlot(const void *face, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(const void *, A...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}

// ---- fakes ----
int16_t gSeasonDays = 5;
void __cdecl FakeLookup(int32_t index, int16_t *out)
{
    Ev({evLookup, uint32_t(index), uint32_t(*out)});
    *out = gSeasonDays;
}

struct Fake {
    void **vt;
};
void *gServerVT[16];
Fake gServer{gServerVT};
uint32_t __fastcall MessageSend(Fake *, void *, cRZMessage2Standard *message)
{
    Ev({evSend, message->mRefCount, message->mFlags, message->mType, message->mData[0], message->mData[1], message->mData[2], message->mData[3],
        uint32_t(message->mString != nullptr), uint32_t(message->mObject != nullptr)});
    return 1;
}

void __fastcall FakeSetDirty(uint8_t *self, void *, uint32_t dirty)
{
    Ev({evSetDirty, dirty & 0xff});
    self[0x44] = uint8_t(dirty) | 0x40;
}
void __fastcall FakeSendChange(void *, void *, uint32_t type, uint32_t value, uint32_t old, uint32_t data3, uint32_t data4)
{
    Ev({evChange, type, value, old, data3, data4});
}
uint32_t __fastcall FakeAddRef(uint8_t *self, void *)
{
    Ev({evAddRef});
    return ++*reinterpret_cast<uint32_t *>(self + 0x10);
}

struct Stream {
    void **vt;
    uint32_t version = 3;
    bool versionFails = false;
    uint32_t failMask = 0; // the integer reads, by ordinal, that leave their output alone
    uint32_t ordinal = 0;
    uint32_t error = 0;
    std::string name;
    uint32_t ints[12] = {};
} gStream;
void *gInVT[24], *gOutVT[24];
uint32_t __fastcall GetUint32(Stream *s, void *, uint32_t *out)
{
    Ev({evReadVersion, *out});
    if (!s->versionFails) *out = s->version;
    return 0x7700u | !s->versionFails;
}
uint32_t __fastcall GetSint32(Stream *s, void *, int32_t *out)
{
    const uint32_t n = s->ordinal++;
    Ev({evReadInt, n});
    if (s->failMask >> n & 1) return 0x5500;
    *out = int32_t(s->ints[n % 12]);
    return 1;
}
uint32_t __fastcall GetGZStr(Stream *s, void *, cIGZString *out)
{
    Ev({evReadName, s->ordinal});
    EvText(out->ToChar());
    out->FromChar(s->name.c_str());
    return 1;
}
uint32_t __fastcall SetUint32(Stream *, void *, uint32_t v)
{
    Ev({evWriteVersion, v});
    return 1;
}
uint32_t __fastcall SetSint32(Stream *, void *, int32_t v)
{
    Ev({evWriteInt, uint32_t(v)});
    return 0;
}
uint32_t __fastcall SetGZStr(Stream *, void *, const cIGZString *s)
{
    Ev({evWriteName});
    EvText(s->ToChar());
    return 1;
}
uint32_t __fastcall GetError(Stream *s, void *)
{
    Ev({evError});
    return s->error;
}

// CopyFrom's source: every getter logs its slot and answers a scripted word (with junk above GetDaytime's byte).
uint32_t gSourceWords[kSlots];
void *gSourceVT[kSlots];
Fake gSource{gSourceVT};
template <unsigned Slot> uint32_t __fastcall SourceGet(Fake *, void *)
{
    Ev({evSource, Slot});
    return gSourceWords[Slot];
}
uint32_t __fastcall SourceOther(Fake *, void *)
{
    Ev({evSource, 0xbad});
    return 0;
}
template <unsigned... I> void FillSource(std::integer_sequence<unsigned, I...>)
{
    for (void *&s : gSourceVT) s = reinterpret_cast<void *>(&SourceOther);
    ((gSourceVT[17 + 2 * I] = reinterpret_cast<void *>(&SourceGet<17 + 2 * I>)), ...);
}

struct Globals {
    difftest::Context &ctx;
    shape::StandIn lookup{0x55d4d0, &LookupLotWeatherConstant, &FakeLookup};
    void *savedServer;
    bool builtAllocator = false;
    explicit Globals(difftest::Context &c) : ctx(c)
    {
        auto *allocator = GameAddress<GeneralAllocator>(0x10cb098);
        const auto *bytes = reinterpret_cast<const uint8_t *>(allocator);
        bool zero = true;
        for (size_t i = 0; i < sizeof(GeneralAllocator); ++i) zero = zero && bytes[i] == 0;
        if (zero) allocator->Construct(nullptr, 0, 0, 0, nullptr, nullptr), builtAllocator = true;
        gServerVT[3] = reinterpret_cast<void *>(&MessageSend);
        savedServer = ts2_rva_10f519c;
        ts2_rva_10f519c = &gServer;
        gInVT[8] = reinterpret_cast<void *>(&GetSint32);
        gInVT[9] = reinterpret_cast<void *>(&GetUint32);
        gInVT[15] = reinterpret_cast<void *>(&GetGZStr);
        gInVT[18] = reinterpret_cast<void *>(&GetError);
        gOutVT[8] = reinterpret_cast<void *>(&SetSint32);
        gOutVT[9] = reinterpret_cast<void *>(&SetUint32);
        gOutVT[15] = reinterpret_cast<void *>(&SetGZStr);
        gOutVT[18] = reinterpret_cast<void *>(&GetError);
        FillSource(std::make_integer_sequence<unsigned, 12>{});
        gSeasonDays = 5;
    }
    ~Globals()
    {
        ts2_rva_10f519c = savedServer;
        if (builtAllocator) difftest_alloc::ShutdownAndRelease(GameAddress<GeneralAllocator>(0x10cb098));
    }
};

// ---- the object under test ----
const char *const kNames[] = {"", "WeatherInfo", "weatherINFO", "a name well past the sixteen bytes a string keeps inline", "x"};

struct World {
    uint8_t *obj = nullptr;
    int side = 0;
    void *vt[kSlots]; // a copy of the object's own +0 vtable, when a slot of it is replaced
    World(difftest::Context &ctx, int s) : side(s)
    {
        obj = reinterpret_cast<uint8_t *>(side == 0 ? ctx.Original<Weather *(__cdecl *)()>(0x4f4570)() : Weather::Create());
    }
    uint32_t &At(uint32_t offset) { return *reinterpret_cast<uint32_t *>(obj + offset); }
    cRZString &Name() { return *reinterpret_cast<cRZString *>(obj + 0x24); }
    uint8_t *Face(uint32_t offset) { return obj + offset; }
    void Fill(uint32_t seed)
    {
        std::mt19937 r(seed * 7919u + 13);
        At(0x10) = 2 + r() % 5;
        for (uint32_t o = 0x14; o < 0x24; o += 4) At(o) = r();
        Name().FromChar(kNames[r() % 5]);
        obj[0x44] = uint8_t(r() % 3);
        for (uint32_t o = 0x48; o < 0x74; o += 4) At(o) = r() % 3 ? r() % 4 : r();
        obj[0x74] = uint8_t(r());
        gEv.clear();
    }
    void Replace(unsigned slot, const void *fn)
    {
        void **&word = shape::VTableAt(obj, 0);
        if (word != vt) std::memcpy(vt, word, sizeof(vt)), mOwn = word, word = vt;
        vt[slot] = const_cast<void *>(fn);
    }
    // The events, then everything the object holds. The vtable words as flags: the side's own table, ours not the game's.
    void Capture(Blob &b)
    {
        b.insert(b.end(), gEv.begin(), gEv.end());
        if (mOwn) shape::VTableAt(obj, 0) = mOwn, mOwn = nullptr;
        const auto &ours = shape::Ours<Weather, 4>(kFaces);
        for (int f = 0; f < 4; ++f) {
            void **const game = shape::GameVTable(kGameTables[f]);
            b.push_back(shape::VTableAt(obj, kFaces[f]) == (side == 0 ? game : ours.face[f]) && ours.face[f] != game);
        }
        for (uint32_t o = 0x10; o < 0x24; o += 4) b.push_back(At(o));
        const char *name = Name().ToChar();
        b.push_back(uint32_t(std::strlen(name)));
        for (; *name; ++name) b.push_back(uint8_t(*name));
        b.push_back(obj[0x44]);
        for (uint32_t o = 0x48; o < 0x74; o += 4) b.push_back(At(o));
        b.push_back(obj[0x74]);
    }
    ~World()
    {
        if (!obj) return;
        Name().~cRZString();
        std::free(obj);
    }

private:
    void **mOwn = nullptr;
};

void Same(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    if (a == b) return;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s %#x: differ at word %u (sizes %u/%u): %08x vs %08x", what, seed, unsigned(i), unsigned(a.size()), unsigned(b.size()),
             i < a.size() ? a[i] : 0, i < b.size() ? b[i] : 0);
}

// Runs `body(world, blob)` on a filled object of each side and compares what it pushed, the events and the object.
template <class F> void OnBoth(difftest::Context &ctx, const char *what, uint32_t seed, F &&body)
{
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        World w(ctx, side);
        w.Fill(seed);
        body(w, blobs[side]);
        w.Capture(blobs[side]);
    }
    Same(ctx, blobs[0], blobs[1], what, seed);
}

// A setter `slot` of the field at `offset`: the same value, others, notified or not (the byte alone counts).
void RunSetter(difftest::Context &ctx, const char *name, uint32_t rva, unsigned slot, uint32_t offset)
{
    Globals globals(ctx);
    if (shape::SlotOf(Weather::kVTable, kSlots, rva) != slot) return ctx.Fail("%s is not slot %u", name, slot);
    const uint32_t notify[] = {0, 1, 0x100, 0x80, 0x7f00ff01};
    for (uint32_t seed = 0; seed < 8; ++seed)
        for (uint32_t n : notify)
            for (uint32_t pick = 0; pick < 5; ++pick)
                for (int recorded = 0; recorded < 2; ++recorded)
                    OnBoth(ctx, name, seed, [&](World &w, Blob &) {
                        const uint32_t old = w.At(offset);
                        const uint32_t values[] = {old, old + 1, 0, 0xffffffffu, old ^ 0x80000000u};
                        if (recorded) w.Replace(41, reinterpret_cast<const void *>(&FakeSendChange));
                        CallSlot<void>(w.obj, slot, values[pick], n);
                        CallSlot<void>(w.obj, slot, values[pick], n); // unchanged now: nothing more
                    });
}

// The class's own thunks and where the game's vtables hold them: the tests that call a slot through a face reach these on the
// original side, and what the compiler made for our class on ours.
struct Thunk {
    uint32_t rva;
    uint32_t vtable;
    unsigned slots; // in the vtable
    unsigned slot;
};
constexpr Thunk kThunks[] = {
    {0x4f4440, Weather::kVTable, kSlots, 1},     // AddRef
    {0x4f4960, Weather::kVTable, kSlots, 2},     // Release
    {0x4f4710, Weather::kVTable, kSlots, 11},    // GetRefCount
    {0x4f47aa, Weather::kSerialVTable, 6, 0},    // QueryInterface
    {0x4f4448, Weather::kSerialVTable, 6, 1},    // AddRef
    {0x4f4968, Weather::kSerialVTable, 6, 2},    // Release
    {0x4f47b2, Weather::kDescribeVTable, 5, 0},  // QueryInterface
    {0x4f4450, Weather::kDescribeVTable, 5, 1},  // AddRef
    {0x4f4970, Weather::kDescribeVTable, 5, 2},  // Release
    {0x4f4706, Weather::kDescribeVTable, 5, 3},  // Describe
    {0x4f47ba, Weather::kUnknownVTable, 6, 0},   // QueryInterface
    {0x4f4458, Weather::kUnknownVTable, 6, 1},   // AddRef
    {0x4f4978, Weather::kUnknownVTable, 6, 2},   // Release
    {0x4f439c, Weather::kUnknownVTable, 6, 3},   // the deleting destructor
};

} // namespace

// The factory's defaults, and the season length it asks the tuning table for (sign-extended).
DIFF_TEST(WeatherInfo_Create, 0x4f4570)
{
    Globals globals(ctx);
    for (int days : {0, 5, 7, 32767, -1, -32768}) {
        gSeasonDays = int16_t(days);
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            gEv.clear();
            World w(ctx, side);
            blobs[side].push_back(uint32_t(_msize(w.obj) >= Weather::kSize));
            w.Capture(blobs[side]);
            blobs[side].push_back(CallSlot<uint32_t>(w.obj, 1));
        }
        Same(ctx, blobs[0], blobs[1], "Create", uint32_t(days));
        if (blobs[1].back() != 1) ctx.Fail("Create: the first AddRef of a new object does not answer 1");
    }
}

DIFF_TEST(WeatherInfo_QueryInterface, 0x4f4720)
{
    Globals globals(ctx);
    const uint32_t ids[] = {0xd21be2b7, 0x456b8543, 0x456b8f1d, 0xe4fda3d4, 0x51f85085, 1, 0, 2, 0xd21be2b6, 0xd21be2b8, 0x456b8542,
                            0x456b8544, 0x456b8f1c, 0x456b8f1e, 0xe4fda3d3, 0xe4fda3d5, 0x51f85084, 0x51f85086, 0xffffffff, 0xb21be28b};
    for (uint32_t face : kFaces)
        for (uint32_t id : ids)
            for (int mode = 0; mode < 3; ++mode) // plain, AddRef recorded, no out pointer
                OnBoth(ctx, "QueryInterface", face << 24 | uint32_t(mode) << 16 | (id & 0xffff), [&](World &w, Blob &b) {
                    if (mode == 1) w.Replace(1, reinterpret_cast<const void *>(&FakeAddRef));
                    void *out = reinterpret_cast<void *>(0x5678);
                    b.push_back(CallSlot<uint8_t>(w.Face(face), 0, id, mode == 2 ? nullptr : &out));
                    b.push_back(out == reinterpret_cast<void *>(0x5678) ? 0xdeadbeefu : uint32_t(static_cast<uint8_t *>(out) - w.obj));
                });
}

// AddRef and Release through each face; at one the object goes: its long name's block first, then its own.
DIFF_TEST(WeatherInfo_Release, 0x4f4960)
{
    Globals globals(ctx);
    for (uint32_t face : kFaces)
        for (uint32_t count = 0; count < 4; ++count) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                World w(ctx, side);
                w.Fill(count);
                w.Name().FromChar(kNames[3]);
                w.At(0x10) = count;
                Blob &b = blobs[side];
                shape::DeleteRecorder deletes;
                deletes.Begin();
                const uint32_t r = CallSlot<uint32_t>(w.Face(face), 2);
                deletes.End();
                b.insert(b.end(), {r, uint32_t(deletes.Count()), uint32_t(deletes.Is(1, w.obj, Weather::kSize))});
                if (deletes.Deleted(w.obj)) w.obj = nullptr;
                else w.Capture(b);
                deletes.Release();
            }
            Same(ctx, blobs[0], blobs[1], "Release", face << 8 | count);
        }
}

DIFF_TEST(WeatherInfo_DeletingDestructor, 0x4f43b0)
{
    Globals globals(ctx);
    if (shape::SlotOf(Weather::kUnknownVTable, 6, 0x4f439c) != 3) ctx.Fail("the deleting destructor's thunk is not slot 3 of +0xc");
    for (uint32_t flags = 0; flags < 4; ++flags)
        for (int name = 0; name < 5; ++name) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                World w(ctx, side);
                w.Fill(flags);
                w.Name().FromChar(kNames[name]);
                Blob &b = blobs[side];
                shape::DeleteRecorder deletes;
                deletes.Begin();
                void *const r = CallSlot<void *>(w.Face(kUnknownFace), 3, flags);
                deletes.End();
                b.insert(b.end(), {uint32_t(r == w.obj), uint32_t(deletes.Count()),
                                   uint32_t(deletes.Is(deletes.Count() - 1, w.obj, Weather::kSize)), uint32_t(deletes.Deleted(w.obj))});
                if (!(flags & 1)) std::free(w.obj);
                w.obj = nullptr;
                deletes.Release();
            }
            Same(ctx, blobs[0], blobs[1], "DeletingDestructor", flags << 8 | uint32_t(name));
            if (blobs[1][3] != (flags & 1)) ctx.Fail("DeletingDestructor: flags %u", flags);
        }
}

DIFF_TEST(WeatherInfo_GetName, 0x4f46f0)
{
    Globals globals(ctx);
    for (uint32_t seed = 0; seed < 40; ++seed)
        for (int describe = 0; describe < 2; ++describe) // slot 12, or Describe's thunk on the +8 face
            OnBoth(ctx, "GetName", seed, [&](World &w, Blob &b) {
                cRZString out("before");
                cIGZString *target = &out;
                b.push_back(describe ? CallSlot<uint8_t>(w.Face(kDescribeFace), 3, target) : CallSlot<uint8_t>(w.obj, 12, target));
                EvText(out.ToChar());
            });
}

// A name equal but for its case changes nothing; another is kept and marks the object through SetDirty.
DIFF_TEST(WeatherInfo_SetName, 0x4f4ad0)
{
    Globals globals(ctx);
    for (uint32_t seed = 0; seed < 40; ++seed)
        for (const char *name : kNames)
            for (int recorded = 0; recorded < 2; ++recorded)
                OnBoth(ctx, "SetName", seed, [&](World &w, Blob &) {
                    if (recorded) w.Replace(15, reinterpret_cast<const void *>(&FakeSetDirty));
                    cRZString text(name);
                    CallSlot<void>(w.obj, 13, static_cast<const cIGZString *>(&text));
                });
}

DIFF_TEST(WeatherInfo_SetSeason, 0x4f4bd0) { RunSetter(ctx, "SetSeason", 0x4f4bd0, 18, 0x48); }
DIFF_TEST(WeatherInfo_SetSeasonQuadrant, 0x4f4c90) { RunSetter(ctx, "SetSeasonQuadrant", 0x4f4c90, 20, 0x4c); }
DIFF_TEST(WeatherInfo_SetSeasonDaysStandard, 0x4f4c50) { RunSetter(ctx, "SetSeasonDaysStandard", 0x4f4c50, 22, 0x50); }
DIFF_TEST(WeatherInfo_SetSeasonDaysAdditional, 0x4f4c10) { RunSetter(ctx, "SetSeasonDaysAdditional", 0x4f4c10, 24, 0x54); }
DIFF_TEST(WeatherInfo_SetPrecipitationType, 0x4f4b90) { RunSetter(ctx, "SetPrecipitationType", 0x4f4b90, 26, 0x58); }
DIFF_TEST(WeatherInfo_SetPrecipitationIntensity, 0x4f4b50) { RunSetter(ctx, "SetPrecipitationIntensity", 0x4f4b50, 28, 0x5c); }
DIFF_TEST(WeatherInfo_SetAccumulationLevel, 0x4f4a40) { RunSetter(ctx, "SetAccumulationLevel", 0x4f4a40, 30, 0x60); }
DIFF_TEST(WeatherInfo_SetAccumulationType, 0x4f4a80) { RunSetter(ctx, "SetAccumulationType", 0x4f4a80, 32, 0x64); }
DIFF_TEST(WeatherInfo_SetSkyClarity, 0x4f4cd0) { RunSetter(ctx, "SetSkyClarity", 0x4f4cd0, 36, 0x6c); }
DIFF_TEST(WeatherInfo_SetPondFrozenState, 0x4f4b10) { RunSetter(ctx, "SetPondFrozenState", 0x4f4b10, 38, 0x70); }

// The temperature has no announcement; the slot takes the one argument.
DIFF_TEST(WeatherInfo_SetTemperature, 0x4f4d10)
{
    Globals globals(ctx);
    for (uint32_t seed = 0; seed < 20; ++seed)
        for (uint32_t pick = 0; pick < 4; ++pick)
            OnBoth(ctx, "SetTemperature", seed, [&](World &w, Blob &) {
                const uint32_t old = w.At(0x68), values[] = {old, old + 1, 0u - old, 0x80000000u};
                w.Replace(41, reinterpret_cast<const void *>(&FakeSendChange));
                CallSlot<void>(w.obj, 34, values[pick]);
            });
}

DIFF_TEST(WeatherInfo_SetDaytime, 0x4f4ac0)
{
    Globals globals(ctx);
    for (uint32_t value : {0u, 1u, 0x100u, 0xffu, 0x12345680u})
        OnBoth(ctx, "SetDaytime", value, [&](World &w, Blob &b) {
            CallSlot<void>(w.obj, 40, value);
            b.push_back(CallSlot<uint8_t>(w.obj, 39));
        });
}

DIFF_TEST(WeatherInfo_SendChangeMessage, 0x4f4980)
{
    Globals globals(ctx);
    std::mt19937 r(5);
    for (uint32_t seed = 0; seed < 40; ++seed) {
        const uint32_t a[] = {seed % 5 ? uint32_t(r()) : 0u, seed % 3 ? uint32_t(r()) : 0u, r(), r(), seed % 4 ? uint32_t(r()) : 0u};
        OnBoth(ctx, "SendChangeMessage", seed, [&](World &w, Blob &) { CallSlot<void>(w.obj, 41, a[0], a[1], a[2], a[3], a[4]); });
    }
}

DIFF_TEST(WeatherInfo_CopyFrom, 0x4f4470)
{
    Globals globals(ctx);
    std::mt19937 r(9);
    for (uint32_t seed = 0; seed < 60; ++seed) {
        for (uint32_t &word : gSourceWords) word = seed % 2 ? r() : r() % 3;
        const uint32_t notify = seed % 3 == 0 ? 0 : seed % 3 == 1 ? 1 : 0x300;
        OnBoth(ctx, "CopyFrom", seed, [&](World &w, Blob &) { CallSlot<void>(w.obj, 16, static_cast<void *>(&gSource), notify); });
    }
}

DIFF_TEST(WeatherInfo_Write, 0x4f4d30)
{
    Globals globals(ctx);
    for (uint32_t seed = 0; seed < 60; ++seed)
        OnBoth(ctx, "Write", seed, [&](World &w, Blob &b) {
            gStream.vt = gOutVT;
            gStream.error = seed % 4 == 0 ? 1 : seed % 4 == 1 ? 0x80 : 0;
            b.push_back(CallSlot<uint8_t>(w.Face(kSerialFace), 3, static_cast<void *>(&gStream)));
        });
}

DIFF_TEST(WeatherInfo_Read, 0x4f47d0)
{
    Globals globals(ctx);
    std::mt19937 r(11);
    const uint32_t versions[] = {0, 1, 2, 3, 4, 0x80000000u, 0xffffffffu};
    // Ordinals 2, 3 and 8 are the reads the original makes in place.
    const uint32_t fails[] = {0, 0, 1u << 2, 1u << 3, 1u << 8, 0x10c};
    for (uint32_t seed = 0; seed < 240; ++seed) {
        gStream.version = versions[seed % 7];
        gStream.versionFails = seed % 23 == 3;
        gStream.failMask = fails[r() % 6];
        gStream.error = seed % 5 == 0 ? 1 : seed % 5 == 1 ? 0x80 : 0;
        gStream.name = kNames[r() % 5];
        for (uint32_t &v : gStream.ints) v = r();
        gSeasonDays = int16_t(r());
        OnBoth(ctx, "Read", seed, [&](World &w, Blob &b) {
            gStream.vt = gInVT;
            gStream.ordinal = 0;
            b.push_back(CallSlot<uint8_t>(w.Face(kSerialFace), 4, static_cast<void *>(&gStream)));
        });
    }
}

// The class id, through the serializable face's slot.
DIFF_TEST(WeatherInfo_GetGZCLSID, 0x4f46e0)
{
    Globals globals(ctx);
    OnBoth(ctx, "GetGZCLSID", 0, [&](World &w, Blob &b) {
        b.push_back(CallSlot<uint32_t>(w.Face(kSerialFace), 5));
    });
}

// The rest: the persist key, the getters, the dirty byte, the counts and DescribeMore, most of them bodies the game shares with
// other classes; each called through the object's own slot.
DIFF_TEST(WeatherInfo_Slots, 0x4f4710)
{
    Globals globals(ctx);
    for (const Thunk &thunk : kThunks)
        if (shape::SlotOf(thunk.vtable, thunk.slots, thunk.rva) != thunk.slot)
            return ctx.Fail("thunk %x is not slot %u of vtable %x", thunk.rva, thunk.slot, thunk.vtable);
    std::mt19937 r(21);
    for (uint32_t seed = 0; seed < 40; ++seed) {
        const uint32_t arg = r();
        const cGZPersistResourceKey key = {r(), r(), r(), r()};
        const auto run = [&](uint32_t face, unsigned slot, auto &&call) {
            OnBoth(ctx, "Slots", face << 16 | slot, [&](World &w, Blob &b) { call(w.Face(face), slot, b); });
        };
        const auto word = [](void *face, unsigned slot, Blob &b) { b.push_back(CallSlot<uint32_t>(face, slot)); };
        const auto byte = [](void *face, unsigned slot, Blob &b) { b.push_back(CallSlot<uint8_t>(face, slot)); };
        const auto setWord = [&](void *face, unsigned slot, Blob &b) { b.push_back(CallSlot<uint8_t>(face, slot, arg)); };
        for (uint32_t face : kFaces) run(face, 1, word);
        for (unsigned slot : {5u, 6u, 7u, 11u, 17u, 19u, 21u, 23u, 25u, 27u, 29u, 31u, 33u, 35u, 37u}) run(0, slot, word);
        for (unsigned slot : {8u, 9u, 10u}) run(0, slot, setWord);
        for (unsigned slot : {14u, 39u}) run(0, slot, byte);
        for (unsigned slot : {4u, 5u}) run(kUnknownFace, slot, word);
        run(0, 15, [&](void *face, unsigned slot, Blob &) { CallSlot<void>(face, slot, arg); });
        run(0, 3, [](void *face, unsigned slot, Blob &b) {
            cGZPersistResourceKey out = {1, 2, 3, 4};
            b.push_back(CallSlot<void *>(face, slot, static_cast<void *>(&out)) == &out);
            b.insert(b.end(), {out.type, out.group, out.instance, out.resource});
        });
        run(0, 4, [&](void *face, unsigned slot, Blob &b) { b.push_back(CallSlot<uint8_t>(face, slot, &key)); });
        run(kDescribeFace, 4, [](void *face, unsigned slot, Blob &b) { b.push_back(CallSlot<uint8_t>(face, slot, nullptr)); });
    }
}
