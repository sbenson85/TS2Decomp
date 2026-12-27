// Differential tests for nTSSG::cCameraEffectsSupport (src/sg/cCameraEffectsSupport.*; lane 261123g): the factory 0x360dc0
// builds the object on each side (the original's or ours), then a seeded run of operations goes through the object's own two
// vtables: Init, Shutdown, rendered frames, input, the behaviour's events, messages (DoMessage on the +8 face), the
// interface's slots, QueryInterface and the counts, the event ids and attributes, Connect / Disconnect; the run ends with the
// last Release or the deleting destructor (slot 19, either flag). Fakes: tests/sg_camera_effects_fx.h. After every operation
// the object's words, the drift counter (0x10d9c6c) and the fakes' calls are logged; at the end the deletes and the fakes'
// counts. Both sides' logs must be the same.
// RVAs verified here: Create 0x360dc0, the constructor 0x360430, the destructor 0x360590, the deleting destructor 0x360630,
// QueryInterface 0x3616f0 (and the +8 thunk 0x361714), the +8 Release thunk 0x361855, OnEvent 0x361060, DoMessage 0x360a70,
// Init 0x361370, Shutdown 0x361b00, SetSuppressDrift 0x362190, StartFlythrough 0x361c40, StopFlythrough 0x362090,
// StartDriftCam 0x361ed0, StopDriftCam 0x362160, OnLotViewChange 0x360e30, OnNeighborhood 0x361180, NeighborhoodCenter
// 0x361950; the base level's constructor 0x360420, destructor 0x360580, deleting destructor 0x360610, GetEventCount 0x3616a0 and GetEventIds 0x360660.
#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "sg_camera_effects_fx.h"

#include "gz/cGZEventReflector.h"
#include "sg/SGBehaviorCopies.h"
#include "sg/cCameraEffectsSupport.h"

#include <cstdint>
#include <climits>
#include <cstring>
#include <memory>
#include <random>

// Our compiler's table of the behaviour template's level: the class is abstract, so no object of its own shows it.
#pragma comment(linker, "/alternatename:_CameraEffectsBehavior_vftable=??_7?$cAbstractBehaviorTypeST@VcICameraEffectsSupport@nTSSG@@U?$CopyTraits@$1?ts2_rva_10d9c7c@@3PAVcIConnectionManager@nGZEvent@@A$1?CameraEffectsRegistryFor@behavior_copies@nGZSceneGraph@@YAPAV?$map@IUcEventAttribute@nGZEvent@@U?$less@I@std@@V?$allocator@U?$pair@$$CBIUcEventAttribute@nGZEvent@@@std@@@4@@std@@IPBUcEventAttribute@3@@Z@behavior_copies@nGZSceneGraph@@@nGZEvent@@6B@")
extern "C" void *const CameraEffectsBehavior_vftable[];

namespace {

using namespace svcfx;
using namespace camfx;
using nTSSG::cCameraEffectsSupport;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }

template <class R, class... A> R Call(void *object, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(void *, A...);
    return reinterpret_cast<Fn>((*static_cast<void *const *const *>(object))[slot])(object, args...);
}
uint32_t Word(const void *p, uint32_t off)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + off, 4);
    return w;
}
bool InImage(const void *p)
{
    const auto at = reinterpret_cast<uintptr_t>(p);
    return at >= reinterpret_cast<uintptr_t>(GameAddress<void>(0x1000)) && at < reinterpret_cast<uintptr_t>(GameAddress<void>(0x1200000));
}

using Create = void *(__cdecl *)();
void *MakeObject(bool original)
{
    if (original) return reinterpret_cast<Create>(GameAddress<void>(0x360dc0))();
    return nTSSG::cCameraEffectsSupportAdapters::Create();
}

// The event registry (0x361720, a function-local static on each side), built before the sides run so its blocks are in
// neither side's heap. Ours is built for real; the original's first-use build cannot run here (thread-safe init and atexit
// are the CRT's, traps in the harness), so its static is planted with a copy of ours and its guards marked done (as
// tests/sg_event_registries.cpp does; that file checks the two builds agree). Restored at the end.
class PlantedRegistry {
public:
    PlantedRegistry()
    {
        std::memcpy(saved_, GameAddress<void>(kMap), sizeof saved_);
        guards_[0] = *GameAddress<int32_t>(kMapGuard), guards_[1] = *GameAddress<int32_t>(kHolderGuard);
        once_ = *GameAddress<uint8_t>(kOnce);
        const nGZEvent::cEventAttributeMap *ours = nGZSceneGraph::behavior_copies::CameraEffectsRegistryFor(0, nullptr);
        placed_ = ::new (GameAddress<void>(kMap)) nGZEvent::cEventAttributeMap(*ours);
        *GameAddress<int32_t>(kMapGuard) = INT_MIN;
        *GameAddress<int32_t>(kHolderGuard) = INT_MIN;
        *GameAddress<uint8_t>(kOnce) = 1;
    }
    ~PlantedRegistry()
    {
        std::destroy_at(placed_);
        std::memcpy(GameAddress<void>(kMap), saved_, sizeof saved_);
        *GameAddress<int32_t>(kMapGuard) = guards_[0], *GameAddress<int32_t>(kHolderGuard) = guards_[1];
        *GameAddress<uint8_t>(kOnce) = once_;
    }
    PlantedRegistry(const PlantedRegistry &) = delete;
    PlantedRegistry &operator=(const PlantedRegistry &) = delete;

private:
    static constexpr uint32_t kMap = 0x10d9c70, kMapGuard = 0x10d9c78, kOnce = 0x10d9c80, kHolderGuard = 0x10d9c88;
    uint8_t saved_[sizeof(nGZEvent::cEventAttributeMap)];
    int32_t guards_[2];
    uint8_t once_;
    nGZEvent::cEventAttributeMap *placed_;
};

const uint32_t kMessageTypes[] = {cCameraEffectsSupport::kDriftSettingMessage,     cCameraEffectsSupport::kResumeMessage,
                                  cCameraEffectsSupport::kPauseMessage,            cCameraEffectsSupport::kResetSpecialEventMessage,
                                  cCameraEffectsSupport::kNeighborhoodOpenedMessage, cCameraEffectsSupport::kNeighborhoodResumedMessage,
                                  cCameraEffectsSupport::kLotViewMessage,          cCameraEffectsSupport::kFlythroughSettingMessage,
                                  cCameraEffectsSupport::kSpecialEventSettingMessage, cCameraEffectsSupport::kStopFlythroughMessage};
constexpr unsigned kMessageTypeCount = sizeof(kMessageTypes) / sizeof(kMessageTypes[0]);
const char *const kNames[] = {"", "Pleasantview", "Strange Town", "a b  c", "Riverblossom Hills Downtown"};
const uint32_t kIids[] = {nTSSG::cICameraEffectsSupport::kIid, 1, cCameraEffectsSupport::kIidBehavior2,
                          cCameraEffectsSupport::kIidBehaviorType, 0x12345678};

enum Op : unsigned {
    kInit, kShutdown, kFrames, kOtherFrame, kMouse, kKey, kBehaviorEvent, kMessage, kSuppress, kLotView, kQuery,
    kCounts, kEmptySlots, kEventIds, kEventAttribute, kConnect, kOpCount
};

// The answers for one operation (camfx::gDraw and the fakes' return words), from the side's generator.
void DrawAnswers(std::mt19937 &r, unsigned op, uint32_t messageType)
{
    gDraw.services = ~0u;
    if (r() % 3 == 0) gDraw.services &= ~(r() & (1u << kView | 1u << kRender | 1u << kSettings));
    if (op == kShutdown) gDraw.services |= 1u << kSettings; // ORIGINAL-BUG (Shutdown): no settings is used anyway
    gDraw.qi = r() % 4 ? ~0u : r();
    gDraw.settingPresent = r() % 4 != 0;
    gDraw.settingValue = r() % 3 ? r() & 1 : r() & 0xff;
    gDraw.hasSetting = r() & 1;
    gDraw.hasEffect = r() % 4 != 0;
    gDraw.created = r() % 5 != 0;
    gDraw.running = r() % 3 == 0;
    gDraw.mouseKind = r() % 2 ? 0xd : r() % 16;
    gDraw.tileSize = float(1 + r() % 40) * 0.75f;
    gDraw.height = float(int(r() % 400) - 50) * 0.25f;
    gDraw.water = float(int(r() % 400) - 50) * 0.25f;
    for (float &c : gDraw.cameraAt) c = float(int(r() % 20000) - 10000) * 0.125f;
    F(5).ret[3] = r() % 5 ? P(&F(9)) : 0;
    F(9).ret[37] = r() % 4 ? P(&gCamera) : 0;
    F(12).ret[5] = r() % 4 ? cCameraEffectsSupport::kDriftViewKind : r();
    F(14).ret[3] = r() % 4 ? P(&F(15)) : 0;
    F(15).ret[21] = r() % 6;
    F(16).ret[52] = 1 + r() % 300;
    F(16).ret[53] = 1 + r() % 300;
    F(18).ret[26] = r() % 8;
    F(18).ret[28] = r() % 3 ? r() % 8 : 0;
    F(20).ret[6] = r() & 1;
    F(21).ret[4] = messageType;
    F(21).ret[13] = r() % 4 != 0;
    F(21).ret[14] = r() % 2 ? r() % 4 : 0;
    F(21).ret[15] = r() % 5 ? P(gSettingValue) : 0;
    gSettingValue[4] = uint8_t(r() % 3 ? r() & 1 : r());
    const unsigned resource = r() % 3;
    F(22).ret[17] = resource == 0 ? P(&F(22)) : resource == 1 ? P(&F(10)) : 0;
    F(23).ret[36] = r();
    if (messageType == cCameraEffectsSupport::kLotViewMessage) {
        // ORIGINAL-BUG (OnLotViewChange): the lot view face, the lot's face and the singleton's object are used unchecked.
        gDraw.qi |= 1u << 0 | 1u << 1;
        if (F(21).ret[14]) F(14).ret[3] = P(&F(15));
    }
}

// The object's state: its vtables as the side's own, then its words and the drift counter.
void LogObject(Blob &b, void *self, const void *mainVt, const void *faceVt)
{
    b.push_back(Word(self, 0) == P(mainVt));
    b.push_back(Word(self, 8) == P(faceVt));
    b.push_back(Word(self, 4));
    DumpWords(b, static_cast<uint8_t *>(self) + 0xc, 0x2c, "dd pp dddd pd d");
    b.push_back(*GameAddress<uint32_t>(0x10d9c6c));
}

void LogIdRange(void *self)
{
    nGZEvent::cAttributeIDRange range{};
    Call<void *>(self, 13, &range);
    unsigned steps = 0;
    while (steps < 12 && !range.mCurrent->IsEqual(range.mEnd)) {
        Ev(range.mCurrent->Get());
        range.mCurrent->Next();
        ++steps;
    }
    Ev(steps);
    nGZEvent::ReleaseIteratorRange(reinterpret_cast<cIGZUnknown *const *>(&range));
}

void RunOp(std::mt19937 &r, void *self, void *face, unsigned op)
{
    switch (op) {
    case kInit: Ev(Call<bool>(self, 15)); break;
    case kShutdown: Ev(Call<bool>(self, 16)); break;
    case kFrames: {
        uint32_t data[2] = {r(), 1};
        const unsigned n = 1 + r() % 40;
        for (unsigned i = 0; i < n; ++i) Call<void>(self, 3, cCameraEffectsSupport::kRenderSceneEvent, r(), static_cast<void *>(data), r());
        break;
    }
    case kOtherFrame: {
        uint32_t data[2] = {r(), r() % 3 ? 0 : r()};
        Call<void>(self, 3, cCameraEffectsSupport::kRenderSceneEvent, r(), static_cast<void *>(data), r());
        break;
    }
    case kMouse:
    case kKey:
        Call<void>(self, 3, op == kMouse ? cCameraEffectsSupport::kMouseEvent : cCameraEffectsSupport::kKeyEvent, r(),
                   static_cast<void *>(&F(11)), r());
        break;
    case kBehaviorEvent: Call<void>(self, 3, r() % 2 ? 0x5b51e806u : r(), r(), static_cast<void *>(nullptr), r()); break;
    case kMessage: Ev(Call<bool>(face, 3, static_cast<void *>(&F(21)))); break;
    case kSuppress: Call<void>(self, 17, r() % 3 == 0); break;
    case kLotView: Ev(Call<bool>(self, 18)); break;
    case kQuery: {
        const uint32_t iid = kIids[r() % 5];
        void *on = r() % 2 ? face : self;
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        // A null out for the behaviour's iids (the base answers false); the class's own iid writes *out unchecked in
        // both, so it keeps a valid out (narrowing: a null out there is beyond what the game ensures).
        if (iid != nTSSG::cICameraEffectsSupport::kIid && r() % 4 == 0) {
            Ev(Call<bool>(on, 0, iid, static_cast<void **>(nullptr)));
            break;
        }
        const bool got = Call<bool>(on, 0, iid, &out);
        Ev(got);
        Ev(NormOut(P(out)));
        if (got && iid != cCameraEffectsSupport::kIidBehaviorType) Ev(Call<uint32_t>(out, 2));
        break;
    }
    case kCounts: {
        void *on = r() % 2 ? face : self;
        Ev(Call<uint32_t>(on, 1));
        Ev(Call<uint32_t>(r() % 2 ? face : self, 2));
        break;
    }
    case kEmptySlots:
        Call<void>(self, 7, r(), r(), r());
        Call<void>(self, 10, r(), r(), r());
        Ev(Call<uint32_t>(self, 11));
        Ev(Call<uint32_t>(self, 12));
        break;
    case kEventIds: LogIdRange(self); break;
    case kEventAttribute: {
        const uint32_t ids[] = {cCameraEffectsSupport::kMouseEvent, cCameraEffectsSupport::kKeyEvent, 0, r()};
        nGZEvent::cEventAttribute a{};
        Call<void *>(self, 14, &a, ids[r() % 4]);
        Ev(a.mId);
        Ev(a.mName ? uint32_t(std::strlen(a.mName)) : 0xffffffffu);
        Ev(a.mName ? Hash(a.mName, std::strlen(a.mName)) : 0);
        Ev(a.mCount), Ev(a.mTypeId), Ev(a.mKind), Ev(a.mDataSize);
        break;
    }
    case kConnect: {
        const uint32_t events[] = {cCameraEffectsSupport::kMouseEvent, cCameraEffectsSupport::kRenderSceneEvent, r()};
        Call<void>(self, r() % 2 ? 8 : 9, events[r() % 3], static_cast<void *>(&F(1)), r());
        break;
    }
    }
}

// One seed on one side.
void RunSide(Blob &b, bool original, uint32_t seed, shape::DeleteRecorder &deletes)
{
    ResetAll();
    std::mt19937 r(seed * 2654435761u + 17);
    Globals g;
    gFrameworkIndex = 0;
    BuildFakes();
    PlugCells(g);
    g.Set(0x10cc28c, r() % 6 ? &F(18) : nullptr);
    g.SetWord(0x10d9c6c, r() % 12);
    NameBuild(kNames[r() % 5]);

    void *const face = MakeObject(original);
    void *const self = static_cast<uint8_t *>(face) - 8;
    const void *mainVt = reinterpret_cast<const void *>(uintptr_t(Word(self, 0)));
    const void *faceVt = reinterpret_cast<const void *>(uintptr_t(Word(self, 8)));
    b.push_back(original ? mainVt == GameAddress<void>(0xdbb2a4) && faceVt == GameAddress<void>(0xdbb2f8)
                         : !InImage(mainVt) && !InImage(faceVt));
    Ev(Call<uint32_t>(face, 1)); // the factory leaves the count at 0
    LogObject(b, self, mainVt, faceVt);

    const unsigned ops = 4 + r() % 28;
    for (unsigned i = 0; i < ops; ++i) {
        unsigned op = i == 0 && r() % 4 ? unsigned(kInit) : r() % 24;
        if (op >= kOpCount) op = op % 3 == 0 ? kFrames : op % 3 == 1 ? kMessage : kMouse; // weighted
        const uint32_t type = r() % 8 ? kMessageTypes[r() % kMessageTypeCount] : r();
        DrawAnswers(r, op, op == kMessage ? type : 0);
        Ev(0xc0de0000 | op);
        RunOp(r, self, face, op);
        LogObject(b, self, mainVt, faceVt);
    }

    // The end: the last Release (either face), or the deleting destructor (slot 19) with either flag.
    DrawAnswers(r, kCounts, 0);
    const unsigned end = r() % 4;
    deletes.Release();
    deletes.Begin();
    if (end < 2) {
        uint32_t left = Word(self, 4) & 0x7fffffff;
        for (; left > 1; --left) Call<uint32_t>(self, 2);
        Ev(Call<uint32_t>(end ? face : self, 2));
    } else {
        Call<void *>(self, 19, uint32_t(end == 3));
    }
    deletes.End();
    b.push_back(end);
    b.push_back(uint32_t(deletes.Count()));
    b.push_back(deletes.Deleted(self));
    b.push_back(deletes.Count() > 0 && deletes.Is(deletes.Count() - 1, self, cCameraEffectsSupport::kSize));
    if (end == 2) ::operator delete(self); // destroyed, not freed
    deletes.Release();

    NameFree();
    b.insert(b.end(), gEv.begin(), gEv.end());
    CaptureFakes(b);
    gEv.clear();
}

} // namespace

DIFF_TEST(SG_CameraEffects_Support, 0x360dc0)
{
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    AllocatorScope allocator;
    PlantedRegistry registry;
    shape::DeleteRecorder deletes;
    for (uint32_t seed = 1; seed <= 600; ++seed) {
        Blob sides[2];
        for (int side = 0; side < 2; ++side) RunSide(sides[side], side == 0, seed, deletes);
        if (!Same(ctx, sides[0], sides[1], "CameraEffectsSupport", seed)) return;
    }
}

// Every slot of ours (the 20 of the main table, the 4 of the +8 face) is our own code.
DIFF_TEST(SG_CameraEffects_Slots, 0x360630)
{
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    void *const face = MakeObject(false);
    void *const self = static_cast<uint8_t *>(face) - 8;
    const auto *const main = *static_cast<void *const *const *>(self);
    const auto *const target = *static_cast<void *const *const *>(face);
    for (unsigned i = 0; i < 20; ++i, ++ctx.cases)
        if (InImage(main[i])) ctx.Fail("main slot %u is the image's", i);
    for (unsigned i = 0; i < 4; ++i, ++ctx.cases)
        if (InImage(target[i])) ctx.Fail("+8 slot %u is the image's", i);
    Call<void *>(self, 19, 1u);
}

// 0x360610: slot 19 of the behaviour level's own table (0xdbb250), which an object carries only while the class's constructor or
// destructor runs: nothing in the game calls it then. Called here on objects that are just that level, a table and a count.
DIFF_TEST(SG_CameraEffects_BaseDeletingDestructor, 0x360610)
{
    void *const *const tables[2] = {GameAddress<void *>(0xdbb250), CameraEffectsBehavior_vftable};
    if (tables[0][19] != GameAddress<void>(0x360610)) ctx.Fail("the game's table holds another function");
    if (InImage(tables[1][19])) ctx.Fail("our table holds the game's function");
    constexpr uint32_t kSize = 8;
    shape::DeleteRecorder deletes;
    uint32_t kept = 0, deleted = 0;
    for (const uint32_t seed : fuzz::Seeds(64)) {
        std::mt19937 r(seed);
        const uint32_t count = r(), flags = r();
        for (unsigned side = 0; side < 2; ++side) {
            auto *const object = static_cast<uint32_t *>(::operator new(kSize));
            object[0] = P(tables[side]);
            object[1] = count;
            deletes.Begin();
            void *const answer = Call<void *>(object, 19, flags);
            deletes.End();
            const bool freed = flags & 1;
            if (answer != object || object[0] != P(tables[side]) || object[1] != count || deletes.Count() != int(freed) ||
                (freed && !deletes.Is(0, object, kSize)))
                ctx.Fail("seed %u side %u flags %08x: answer %p for %p, %d deletes", seed, side, flags, answer, static_cast<void *>(object),
                         deletes.Count());
            deletes.Release();
            if (!freed) ::operator delete(object);
        }
        ++(flags & 1 ? deleted : kept);
        ++ctx.cases;
    }
    fuzz::RequireOccurred(ctx, "an object left in place", kept);
    fuzz::RequireOccurred(ctx, "an object deleted", deleted);
}
