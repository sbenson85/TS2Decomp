// Differential tests for the UI modes (src/ui/cTSUIMode.*, standalone shape): the constructors the toolbar's mode switch
// calls (Build 0x619442, Buy 0x6194e1, Reward 0x619f86, Options 0x619e26, Neighborhood 0x619c09, Painting 0x619ee4), their
// destructors and deleting destructors (0x61a29d.. / 0x61aac7..), the pause hold 0x61942b, the build mode's display
// 0x620f67, the tool helpers (0x62056c, 0x61b75f, 0x61b61e, 0x620643, 0x61b843) and Album's deleting destructor 0x61aaa8 (on the
// game's vtable: the switch builds Album inline).
//
// The world is nine fakes: the toolbar (cell 0x10cc28c: PushPause, PopPause, the user tool handler, the undo manager),
// the handler, the undo manager, the message server (logs the messages the modes post), the world DB (the level range),
// the scene graph system (floor manager, terrain), the floor manager, a floor and the terrain.
#include "code_patch.h"
#include "difftest.h"
#include "free_scope.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZWin.h"
#include "rz/cRZString.h"
#include "ui/cTSUIMode.h"

#include <cstring>
#include <new>
#include <random>

namespace ui_modes_test {

using svcfx::Blob;
using svcfx::F;
using svcfx::Obj;

constexpr uint32_t kTag = 0x7e600000;
enum : unsigned { kToolbar = 1, kHandler, kUndo, kServer, kWorld, kState, kFloors, kFloor, kTerrain };
constexpr uint32_t kToolbarCell = 0x10cc28c;
constexpr uint32_t kStateCell = 0x10cc458;
constexpr uint32_t kWorldCell = 0x10cc45c;

template <const OwnedVTable &Table> const void *Own() { return &Table; }
const vtpair::Entry kPairs[] = {
    {"cITSUIModeObject", cITSUIModeObject::kVTable, &Own<ts2_cITSUIModeObject_vftable>},
    {"cTSUIModeBuild", cTSUIModeBuild::kVTable, &Own<ts2_cTSUIModeBuild_vftable>},
    {"cTSUIModeBuy", cTSUIModeBuy::kVTable, &Own<ts2_cTSUIModeBuy_vftable>},
    {"cTSUIModeReward", cTSUIModeReward::kVTable, &Own<ts2_cTSUIModeReward_vftable>},
    {"cTSUIModeOptions", cTSUIModeOptions::kVTable, &Own<ts2_cTSUIModeOptions_vftable>},
    {"cTSUIModeNeighborhood", cTSUIModeNeighborhood::kVTable, &Own<ts2_cTSUIModeNeighborhood_vftable>},
    {"cTSUIModePainting", cTSUIModePainting::kVTable, &Own<ts2_cTSUIModePainting_vftable>},
    {"cTSUIModeCAS", cTSUIModeCAS::kVTable, &Own<ts2_cTSUIModeCAS_vftable>},
    {"cTSUIModeCinematic", cTSUIModeCinematic::kVTable, &Own<ts2_cTSUIModeCinematic_vftable>},
    {"cTSUIModeLive", cTSUIModeLive::kVTable, &Own<ts2_cTSUIModeLive_vftable>},
    {"cTSUIModeNone", cTSUIModeNone::kVTable, &Own<ts2_cTSUIModeNone_vftable>},
};
REGISTER_VT_PAIRS(kPairs);

std::mt19937 gRng;
uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct World {
    bool handler, undo, floors, terrain;
    uint32_t floorMask; // which levels have a floor
    int32_t minLevel, maxLevel;
} gWorld;

uint32_t ToolbarHandler(Obj *, uint32_t *) { return gWorld.handler ? svcfx::P(&F(kHandler)) : 0; }
uint32_t ToolbarUndo(Obj *, uint32_t *) { return gWorld.undo ? svcfx::P(&F(kUndo)) : 0; }
uint32_t StateFloors(Obj *, uint32_t *) { return gWorld.floors ? svcfx::P(&F(kFloors)) : 0; }
uint32_t StateTerrain(Obj *, uint32_t *) { return gWorld.terrain ? svcfx::P(&F(kTerrain)) : 0; }
uint32_t FloorsGet(Obj *, uint32_t *a)
{
    return (gWorld.floorMask >> (uint32_t(a[0]) & 15) & 1) ? svcfx::P(&F(kFloor)) : 0;
}

void BuildWorld(svcfx::Globals &globals)
{
    svcfx::ResetAll();
    svcfx::ClearMessageKinds();
    for (uint32_t id : {0x323a2b18u, 0xb2506ce0u}) svcfx::DeclareMessage(id, "----");
    svcfx::DeclareMessage(0x6cc07514, "dd--");
    gWorld = {Draw(8) != 0, Draw(6) != 0, Draw(6) != 0, Draw(6) != 0, uint32_t(gRng()), int32_t(Draw(3)) - 1,
              int32_t(Draw(5)) + 1};
    F(kToolbar).Set(18, 0);
    F(kToolbar).Set(19, 0);
    F(kToolbar).Set(36, 0, 0u, &ToolbarHandler);
    F(kToolbar).Set(47, 0, 0u, &ToolbarUndo);
    F(kToolbar).Set(52, "d");
    F(kHandler).Set(6, "dddd");
    F(kHandler).Set(7, "ddd");
    F(kHandler).Set(8, "dd");
    F(kUndo).Set(7, 0);
    svcfx::UseAsMessageServer(F(kServer));
    F(kWorld).Set(88, 0, uint32_t(gWorld.minLevel));
    F(kWorld).Set(89, 0, uint32_t(gWorld.maxLevel));
    F(kState).Set(38, 0, 0u, &StateFloors);
    F(kState).Set(39, 0, 0u, &StateTerrain);
    F(kFloors).Set(10, "ddd");
    F(kFloors).Set(19, "d", 0u, &FloorsGet);
    F(kFloor).Set(11, "dd");
    F(kTerrain).Set(19, "d");
    globals.Set(kToolbarCell, &F(kToolbar));
    globals.Set(kStateCell, &F(kState));
    globals.Set(kWorldCell, &F(kWorld));
    globals.Set(svcfx::kMessageServerCell, &F(kServer));
}

void Finish(Blob &b)
{
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    svcfx::CaptureFakes(b);
    svcfx::gRanges.clear();
}

// The modes the cycle test builds.
enum class Kind { Build, Buy, Reward, Options, Neighborhood, Painting };
struct Mode {
    const char *name;
    Kind kind;
    uint32_t ctor, deleting, size;
    uint32_t dumpWords; // words dumped after the object is made: the vtable, then the tool class when it has one
};
const Mode kModes[] = {
    {"Build", Kind::Build, 0x619442, 0x61aac7, cTSUIModeBuild::kSize, 2},
    {"Buy", Kind::Buy, 0x6194e1, 0x61aae6, cTSUIModeBuy::kSize, 2},
    {"Reward", Kind::Reward, 0x619f86, 0x61abde, cTSUIModeReward::kSize, 2},
    {"Options", Kind::Options, 0x619e26, 0x61aba0, cTSUIModeOptions::kSize, 1},
    {"Neighborhood", Kind::Neighborhood, 0x619c09, 0x61ab62, cTSUIModeNeighborhood::kSize, 1},
    {"Painting", Kind::Painting, 0x619ee4, 0x61abbf, cTSUIModePainting::kSize, 1},
};

cITSUIModeObject *ConstructOurs(Kind kind, void *mem)
{
    switch (kind) {
    case Kind::Build: return cTSUIModeAdapters::ConstructBuild(mem);
    case Kind::Buy: return cTSUIModeAdapters::ConstructBuy(mem);
    case Kind::Reward: return cTSUIModeAdapters::ConstructReward(mem);
    case Kind::Options: return cTSUIModeAdapters::ConstructOptions(mem);
    case Kind::Neighborhood: return cTSUIModeAdapters::ConstructNeighborhood(mem);
    default: return cTSUIModeAdapters::ConstructPainting(mem);
    }
}

} // namespace ui_modes_test

using namespace ui_modes_test;

DIFF_TEST(UIModes_Display, 0x620f67)
{
    // The build mode's display (0x620f67, __cdecl(bool)), and the pause hold (0x61942b, thiscall; its destructor is inlined
    // into the modes' destructors, so ours runs through the modes' lives in UIModes_Cycle).
    svcfx::Globals globals;
    for (uint32_t seed = 1; seed <= 1500; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            gRng.seed(seed);
            BuildWorld(globals);
            Blob &b = results[side];
            const bool on = Draw(2);
            if (side == 0) {
                using Fn = void(__cdecl *)(bool);
                ctx.Original<Fn>(0x620f67)(on);
            } else {
                cTSUIModeAdapters::SetBuildModeDisplay(on);
            }
            alignas(4) unsigned char hold[4] = {0xa5, 0xa5, 0xa5, 0xa5};
            if (side == 0) {
                using Fn = void *(__thiscall *)(void *);
                ctx.Original<Fn>(0x61942b)(hold);
            } else {
                cTSUIModeAdapters::ConstructPauseHold(hold);
            }
            b.push_back(hold[0]);
            Finish(b);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "UIModes_Display", seed)) break;
    }
}

DIFF_TEST(UIModes_Cycle, 0x619442)
{
    // Also reached: the constructors 0x6194e1 0x619c09 0x619e26 0x619ee4 0x619f86, the destructors 0x61a29d 0x61a2cb
    // 0x61a796 0x61a919 0x61a962 0x61a9f2, the deleting destructors 0x61aac7 0x61aae6 0x61ab62 0x61aba0 0x61abbf 0x61abde,
    // and the tool helpers 0x62056c 0x61b75f 0x61b61e 0x620643 0x61b843 (through the constructors, the destructors and the
    // script's explicit calls).
    svcfx::Globals globals;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    for (const Mode &mode : kModes) {
        for (uint32_t seed = 1; seed <= 1500; ++seed) {
            Blob results[2];
            for (int side = 0; side < 2; ++side) {
                gRng.seed(seed * 7 + uint32_t(mode.kind));
                BuildWorld(globals);
                Blob &b = results[side];
                void *mem = ::operator new(mode.size);
                std::memset(mem, 0xa5, mode.size);
                if (side == 0) {
                    using Fn = void *(__thiscall *)(void *);
                    ctx.Original<Fn>(mode.ctor)(mem);
                } else {
                    ConstructOurs(mode.kind, mem);
                }
                svcfx::AddRange(mem, mode.size, kTag);
                const bool tools = mode.kind == Kind::Build || mode.kind == Kind::Buy || mode.kind == Kind::Reward;
                for (int step = 0; tools && step < 4; ++step) {
                    const uint32_t toolClass = Draw(3) ? 0x1000 + Draw(0x100) : 0;
                    const uint32_t arg = Draw(4);
                    const bool reward = mode.kind == Kind::Reward;
                    const bool build = mode.kind == Kind::Build && Draw(2) != 0; // the build mode's own (0x61b61e)
                    auto *const argument = reinterpret_cast<cIGZUnknown *>(uintptr_t(arg)); // only passed on
                    auto *base = static_cast<cITSUIModeObject *>(mem);
                    if (Draw(3) == 0) { // release
                        if (side == 0) {
                            using Fn = void(__thiscall *)(void *);
                            ctx.Original<Fn>(reward ? 0x620643 : 0x62056c)(mem);
                        } else if (reward) {
                            cTSUIModeAdapters::ReleaseRewardTool(static_cast<cTSUIModeReward *>(base));
                        } else {
                            cTSUIModeAdapters::ReleaseTool(static_cast<cTSUIModeToolHolder *>(base));
                        }
                    } else if (side == 0) {
                        using Fn = void(__thiscall *)(void *, uint32_t, uint32_t);
                        ctx.Original<Fn>(reward ? 0x61b843 : build ? 0x61b61e : 0x61b75f)(mem, toolClass, arg);
                    } else if (build) {
                        cTSUIModeAdapters::SelectBuildTool(static_cast<cTSUIModeBuild *>(base), nullptr, toolClass, argument);
                    } else if (reward) {
                        cTSUIModeAdapters::SelectRewardTool(static_cast<cTSUIModeReward *>(base), nullptr, toolClass, argument);
                    } else {
                        cTSUIModeAdapters::SelectTool(static_cast<cTSUIModeToolHolder *>(base), nullptr, toolClass, argument);
                    }
                }
                svcfx::DumpWords(b, mem, mode.dumpWords * 4, mode.dumpWords == 2 ? "pd" : "p");
                difftest::BeginFrees();
                if (side == 0) {
                    using Fn = void *(__thiscall *)(void *, uint32_t);
                    ctx.Original<Fn>(mode.deleting)(mem, 1);
                } else {
                    delete static_cast<cITSUIModeObject *>(mem);
                }
                b.push_back(difftest::FreedSinceBegin(mem));
                Finish(b);
            }
            if (!svcfx::Same(ctx, results[0], results[1], mode.name, seed)) break;
        }
    }
}

DIFF_TEST(UIModes_Album, 0x61aaa8)
{
    // Album objects keep the game's vtable (the switch builds them inline): the pause hold's constructor, then the deleting
    // destructor 0x61aaa8 (it runs 0x61a27c) with and without the free flag.
    svcfx::Globals globals;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    for (uint32_t seed = 1; seed <= 1500; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            gRng.seed(seed);
            BuildWorld(globals);
            Blob &b = results[side];
            auto *mem = static_cast<uint32_t *>(::operator new(8));
            mem[0] = uint32_t(uintptr_t(GameAddress<void>(cTSUIModeAlbum::kVTable)));
            mem[1] = 0xa5a5a5a5;
            {
                using Fn = void *(__thiscall *)(void *);
                void *const pauseHold = &mem[1]; // the member at +4
                ctx.Original<Fn>(0x61942b)(pauseHold);
            }
            svcfx::AddRange(mem, 8, kTag);
            const uint32_t flags = Draw(2);
            difftest::BeginFrees();
            if (side == 0) {
                using Fn = void *(__thiscall *)(void *, uint32_t);
                b.push_back(svcfx::P(ctx.Original<Fn>(0x61aaa8)(mem, flags)) == svcfx::P(mem));
            } else {
                b.push_back(svcfx::P(cTSUIModeAdapters::DeleteAlbum(reinterpret_cast<cTSUIModeAlbum *>(mem), nullptr, flags)) ==
                            svcfx::P(mem));
            }
            const bool freed = difftest::FreedSinceBegin(mem);
            b.push_back(freed);
            if (!freed) {
                // The dead object's vtable word is left out: the original stores the base's table, which our compiler drops
                // as a dead store to an object being destroyed (nothing runs a half-destroyed mode).
                b.push_back(mem[1]);
                ::operator delete(mem);
            }
            Finish(b);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "UIModes_Album", seed)) break;
    }
}

namespace ui_modes_ext_test {

enum : unsigned {
    kExtToolbar = 1,
    kExtHandler,
    kExtUndo,
    kExtServer,
    kExtState,
    kExtGlobals,
    kExtSim,
    kExtObjectTable,
    kExtUISvcMgr,
    kExtNotif,
    kExtStrategy,
    kExtActionQueue,
    kExtSvc10,
    kExtServiceD,
    kExtMainWin,
    kExtCursorMgr,
    kExtFramework,
    kExtCom,
    kExtSimEditor,
    kExtSimEditorWin,
    kExtSettings,
    kExtView,
    kExtCamera,
};

constexpr uint32_t kGlobalsCell = 0x10cc288;
constexpr uint32_t kUISvcMgrCell = 0x10cc2a0;
constexpr uint32_t kServiceDCell = 0x10f51ac;
constexpr uint32_t kFrameworkCell = 0x10c9378;

const char *const kCameraNames[] = {
    "",
    "Live",
    "Animated",
    "animated",
    "ANIMATED",
    "Sims1",
    "LongCameraControllerNameForHeapAlloc",
};

struct ExtWorld {
    bool toolbar;
    bool handler;
    bool undo;
    bool msgServer;
    bool uiSvcMgr;
    bool svc9;
    bool svc10;
    bool notif;
    bool strategy;
    bool objectTable;
    bool objectsVisible;
    bool settings;
    uint8_t livePip;
    bool view;
    bool activeCamera;
    uint32_t cameraNameIdx;
    uint32_t exitCameraNameIdx;
    bool cameraChangedOnExit;
    bool cursorMgr;
    bool comCreatesEditor;
    bool editorQiOk;
    int32_t simSpeed;
    bool simPaused;
} gExt;

void LogCString(const char *text)
{
    svcfx::Ev(0x73000001u);
    if (!text) {
        svcfx::Ev(0xffffffffu);
        return;
    }
    const size_t len = std::strlen(text);
    svcfx::Ev(static_cast<uint32_t>(len));
    for (size_t i = 0; i < len; ++i) svcfx::Ev(static_cast<uint8_t>(text[i]));
}

void LogServiceString(const GZServiceString *s)
{
    LogCString(s ? s->c_str() : nullptr);
}

uint32_t ExtToolbarHandler(Obj *, uint32_t *) { return gExt.handler ? svcfx::P(&F(kExtHandler)) : 0; }
uint32_t ExtToolbarUndo(Obj *, uint32_t *) { return gExt.undo ? svcfx::P(&F(kExtUndo)) : 0; }
uint32_t ExtStateView(Obj *, uint32_t *) { return gExt.view ? svcfx::P(&F(kExtView)) : 0; }
uint32_t ExtGlobalsSim(Obj *, uint32_t *) { return svcfx::P(&F(kExtSim)); }
uint32_t ExtGlobalsObjectTable(Obj *, uint32_t *) { return gExt.objectTable ? svcfx::P(&F(kExtObjectTable)) : 0; }
uint32_t ExtUISvc0(Obj *, uint32_t *) { return gExt.notif ? svcfx::P(&F(kExtNotif)) : 0; }
uint32_t ExtUISvc9(Obj *, uint32_t *) { return gExt.svc9 ? svcfx::P(&F(kExtActionQueue)) : 0; }
uint32_t ExtUISvc10(Obj *, uint32_t *) { return gExt.svc10 ? svcfx::P(&F(kExtSvc10)) : 0; }
uint32_t ExtNotifStrategy(Obj *, uint32_t *) { return gExt.strategy ? svcfx::P(&F(kExtStrategy)) : 0; }
uint32_t ExtServiceDMainWin(Obj *, uint32_t *) { return svcfx::P(&F(kExtMainWin)); }
uint32_t ExtServiceDCursorMgr(Obj *, uint32_t *) { return gExt.cursorMgr ? svcfx::P(&F(kExtCursorMgr)) : 0; }

uint32_t ExtFrameworkGetService(Obj *, uint32_t *a)
{
    svcfx::Ev(a[0]);
    svcfx::Ev(a[1]);
    if (a[0] == 0x0ac1887eu) {
        if (!gExt.settings) return 0;
        *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = svcfx::P(&F(kExtSettings));
        return 1;
    }
    if (a[0] == 0x0bd09b0bu) {
        if (!gExt.uiSvcMgr) return 0;
        *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = svcfx::P(&F(kExtUISvcMgr));
        return 1;
    }
    return 0;
}

uint32_t ExtComGetClassObject(Obj *, uint32_t *a)
{
    svcfx::Ev(a[0]);
    svcfx::Ev(a[1]);
    if (!gExt.comCreatesEditor) return 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = svcfx::P(&F(kExtSimEditor));
    return 1;
}

uint32_t ExtSimEditorQI(Obj *, uint32_t *a)
{
    svcfx::Ev(a[0]);
    if (!gExt.editorQiOk || a[0] != cIGZWin::kIid) return 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = svcfx::P(&F(kExtSimEditorWin));
    return 1;
}

uint32_t ExtSettingsSetProperty(Obj *, uint32_t *a)
{
    LogServiceString(reinterpret_cast<const GZServiceString *>(uintptr_t(a[0])));
    const auto *any = reinterpret_cast<const gz::AnyBoolean *>(uintptr_t(a[1]));
    uint32_t vt = 0;
    std::memcpy(&vt, any, sizeof(vt));
    svcfx::Ev(vtpair::ToGame(vt));
    svcfx::Ev(any->mValue);
    return 1;
}

uint32_t ExtSettingsGetPropertyValue(Obj *, uint32_t *a)
{
    LogServiceString(reinterpret_cast<const GZServiceString *>(uintptr_t(a[0])));
    auto *any = reinterpret_cast<gz::AnyBoolean *>(uintptr_t(a[1]));
    uint32_t vt = 0;
    std::memcpy(&vt, any, sizeof(vt));
    svcfx::Ev(vtpair::ToGame(vt));
    svcfx::Ev(any->mValue);
    any->mValue = gExt.livePip;
    return 1;
}

uint32_t ExtViewActivate(Obj *, uint32_t *a)
{
    LogCString(reinterpret_cast<const char *>(uintptr_t(a[0])));
    return 1;
}

uint32_t ExtViewGetActive(Obj *, uint32_t *)
{
    return gExt.activeCamera ? svcfx::P(&F(kExtCamera)) : 0;
}

uint32_t ExtCameraGetName(Obj *, uint32_t *)
{
    const char *const name =
        kCameraNames[gExt.cameraChangedOnExit ? gExt.exitCameraNameIdx : gExt.cameraNameIdx];
    return uint32_t(reinterpret_cast<uintptr_t>(name));
}

enum class ExtKind { CAS, Live, None, Cinematic };
struct ExtMode {
    const char *name;
    ExtKind kind;
    uint32_t ctor;
    uint32_t deleting;
    uint32_t size;
};
const ExtMode kExtModes[] = {
    {"CAS", ExtKind::CAS, 0x6195a1, 0x61ab05, cTSUIModeCAS::kSize},
    {"Live", ExtKind::Live, 0x619a89, 0x61ab43, cTSUIModeLive::kSize},
    {"None", ExtKind::None, 0x619c9d, 0x61ab81, cTSUIModeNone::kSize},
    {"Cinematic", ExtKind::Cinematic, 0x619778, 0x61ab24, cTSUIModeCinematic::kSize},
};

void BuildExtWorld(svcfx::Globals &globals, ExtKind kind)
{
    svcfx::ResetAll();
    svcfx::ClearMessageKinds();
    svcfx::DeclareMessage(0x8b, "----");
    svcfx::DeclareMessage(0x8c, "----");
    svcfx::DeclareMessage(0xcbccdece, "d---");
    svcfx::DeclareMessage(0x4b46aebf, "d---");
    svcfx::DeclareMessage(0x6cc07514, "dd--");
    svcfx::DeclareMessage(0xcd91ece9, "d---");
    svcfx::DeclareMessage(0x8e00d3c9, "d---");

    const uint8_t pipChoices[] = {0, 1, 2, 0xff};
    gExt.toolbar = (kind == ExtKind::Live) ? true : (Draw(5) != 0);
    gExt.handler = Draw(5) != 0;
    gExt.undo = Draw(5) != 0;
    gExt.msgServer = (kind == ExtKind::None) ? (Draw(4) != 0) : true;
    gExt.uiSvcMgr = (kind == ExtKind::None || kind == ExtKind::Cinematic) ? true : (Draw(5) != 0);
    gExt.svc9 = Draw(5) != 0;
    gExt.svc10 = Draw(5) != 0;
    gExt.notif = Draw(5) != 0;
    gExt.strategy = Draw(5) != 0;
    gExt.objectTable = Draw(5) != 0;
    gExt.objectsVisible = Draw(2) != 0;
    gExt.settings = Draw(5) != 0;
    gExt.livePip = pipChoices[Draw(4)];
    gExt.view = Draw(5) != 0;
    gExt.activeCamera = Draw(4) != 0;
    gExt.cameraNameIdx = Draw(static_cast<uint32_t>(sizeof(kCameraNames) / sizeof(kCameraNames[0])));
    gExt.exitCameraNameIdx = Draw(static_cast<uint32_t>(sizeof(kCameraNames) / sizeof(kCameraNames[0])));
    gExt.cameraChangedOnExit = false;
    gExt.cursorMgr = Draw(5) != 0;
    gExt.comCreatesEditor = Draw(5) != 0;
    gExt.editorQiOk = Draw(5) != 0;
    gExt.simSpeed = static_cast<int32_t>(Draw(5));
    gExt.simPaused = Draw(2) != 0;

    F(kExtToolbar).Set(16, "ddd");
    F(kExtToolbar).Set(17, "dd");
    F(kExtToolbar).Set(36, 0, 0u, &ExtToolbarHandler);
    F(kExtToolbar).Set(47, 0, 0u, &ExtToolbarUndo);
    F(kExtToolbar).Set(78, 0);
    F(kExtToolbar).Set(79, 0);
    F(kExtHandler).Set(6, "dddd");
    F(kExtHandler).Set(7, "ddd");
    F(kExtHandler).Set(8, "dd");
    F(kExtUndo).Set(7, 0);
    svcfx::UseAsMessageServer(F(kExtServer));
    F(kExtState).Set(53, 0, 0u, &ExtStateView);
    F(kExtGlobals).Set(3, 0, 0u, &ExtGlobalsSim);
    F(kExtGlobals).Set(26, 0, 0u, &ExtGlobalsObjectTable);
    F(kExtSim).Set(21, 0, static_cast<uint32_t>(gExt.simSpeed));
    F(kExtSim).Set(26, 0, gExt.simPaused ? 1u : 0u);
    F(kExtObjectTable).Set(80, "d");
    F(kExtObjectTable).Set(81, 0, gExt.objectsVisible ? 1u : 0u);
    F(kExtUISvcMgr).Set(3, 0, 0u, &ExtUISvc0);
    F(kExtUISvcMgr).Set(11, 0, 0u, &ExtUISvc9);
    F(kExtUISvcMgr).Set(12, 0, 0u, &ExtUISvc10);
    F(kExtNotif).Set(10, "d");
    F(kExtNotif).Set(11, 0, 0u, &ExtNotifStrategy);
    F(kExtStrategy).Set(6, "dd");
    F(kExtActionQueue).Set(4, "d");
    F(kExtSvc10).Set(18, "d");
    F(kExtServiceD).Set(3, 0, 0u, &ExtServiceDMainWin);
    F(kExtServiceD).Set(33, 0, 0u, &ExtServiceDCursorMgr);
    F(kExtMainWin).Set(19, "p");
    F(kExtMainWin).Set(21, "p");
    F(kExtCursorMgr).Set(14, 0);
    F(kExtCursorMgr).Set(15, 0);
    F(kExtFramework).Set(5, "ddx", 0u, &ExtFrameworkGetService);
    F(kExtCom).Set(3, "ddx", 0u, &ExtComGetClassObject);
    F(kExtSimEditor).Set(0, "dx", 0u, &ExtSimEditorQI);
    F(kExtSimEditorWin).Set(28, 0);
    F(kExtSimEditorWin).Set(83, "dd");
    F(kExtSimEditorWin).Set(84, "d");
    F(kExtSettings).Set(3, "xx", 0u, &ExtSettingsSetProperty);
    F(kExtSettings).Set(9, "xx", 0u, &ExtSettingsGetPropertyValue);
    F(kExtView).Set(20, "x", 0u, &ExtViewActivate);
    F(kExtView).Set(37, 0, 0u, &ExtViewGetActive);
    F(kExtCamera).Set(12, 0, 0u, &ExtCameraGetName);

    svcfx::gFrameworkIndex = kExtCom;
    globals.Set(kToolbarCell, gExt.toolbar ? &F(kExtToolbar) : nullptr);
    globals.Set(kStateCell, &F(kExtState));
    globals.Set(kGlobalsCell, &F(kExtGlobals));
    globals.Set(kUISvcMgrCell, gExt.uiSvcMgr ? &F(kExtUISvcMgr) : nullptr);
    globals.Set(kServiceDCell, &F(kExtServiceD));
    globals.Set(kFrameworkCell, &F(kExtFramework));
    globals.Set(svcfx::kMessageServerCell, gExt.msgServer ? &F(kExtServer) : nullptr);
}

cITSUIModeObject *ConstructExtOurs(ExtKind kind, void *mem)
{
    switch (kind) {
    case ExtKind::CAS: return cTSUIModeAdapters::ConstructCAS(mem);
    case ExtKind::Live: return cTSUIModeAdapters::ConstructLive(mem);
    case ExtKind::None: return cTSUIModeAdapters::ConstructNone(mem);
    default: return cTSUIModeAdapters::ConstructCinematic(mem);
    }
}

void DumpExtObject(Blob &b, ExtKind kind, const void *mem)
{
    svcfx::DumpWords(b, mem, 4, "p"); // vtable word (paired via vtpair::SameWords)
    switch (kind) {
    case ExtKind::CAS: {
        const auto *cas = static_cast<const cTSUIModeCAS *>(mem);
        cIGZUnknown *const editor = cTSUIModeLayout::SimEditor(*cas);
        svcfx::DumpWords(b, &editor, 4, "p");
        break;
    }
    case ExtKind::Live:
        break;
    case ExtKind::None: {
        const auto *none = static_cast<const cTSUIModeNone *>(mem);
        b.push_back(cTSUIModeLayout::ObjectsHidden(*none));
        const gz::AnyBoolean &pip = cTSUIModeLayout::LivePIP(*none);
        svcfx::DumpWords(b, &pip, 4, "p"); // AnyBoolean vtable
        b.push_back(pip.mValue);
        break;
    }
    case ExtKind::Cinematic: {
        const auto *cine = static_cast<const cTSUIModeCinematic *>(mem);
        const cRZString &str = cTSUIModeLayout::CameraName(*cine);
        uint32_t strVt = 0;
        std::memcpy(&strVt, &str, 4);
        b.push_back(vtpair::ToGame(strVt));
        const char *text = str.ToChar();
        const size_t len = std::strlen(text);
        b.push_back(static_cast<uint32_t>(len));
        for (size_t i = 0; i < len; ++i) b.push_back(static_cast<uint8_t>(text[i]));
        b.push_back(static_cast<uint32_t>(cTSUIModeLayout::Speed(*cine)));
        b.push_back(cTSUIModeLayout::Paused(*cine));
        b.push_back(cTSUIModeLayout::ObjectsHidden(*cine));
        const gz::AnyBoolean &pip = cTSUIModeLayout::LivePIP(*cine);
        svcfx::DumpWords(b, &pip, 4, "p"); // AnyBoolean vtable
        b.push_back(pip.mValue);
        break;
    }
    }
}

} // namespace ui_modes_ext_test

DIFF_TEST(UIModes_ExtCycle, 0x6195a1)
{
    // Also reached: ctors 0x619778 0x619a89 0x619c9d, dtors 0x61a2f9 0x61a3d9 0x61a67f 0x61a817,
    // deleting destructors 0x61ab05 0x61ab24 0x61ab43 0x61ab81 (flags 0 and 1, plus AllocationCounter::Blocks()).
    using namespace ui_modes_ext_test;
    svcfx::Globals globals;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    for (const ExtMode &mode : kExtModes) {
        // Warm first-call static initialisations before comparing AllocationCounter::Blocks().
        for (int side = 0; side < 2; ++side) {
            gRng.seed(0x12345u + uint32_t(mode.kind));
            BuildExtWorld(globals, mode.kind);
            void *mem = ::operator new(mode.size);
            std::memset(mem, 0xa5, mode.size);
            if (side == 0) {
                ctx.Original<void *(__thiscall *)(void *)>(mode.ctor)(mem);
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(mode.deleting)(mem, 1);
            } else {
                delete ConstructExtOurs(mode.kind, mem);
            }
            svcfx::gEv.clear();
            svcfx::gRanges.clear();
        }
        for (uint32_t seed = 1; seed <= 800; ++seed) {
            Blob results[2];
            for (int side = 0; side < 2; ++side) {
                gRng.seed(seed * 13 + uint32_t(mode.kind) * 97u);
                BuildExtWorld(globals, mode.kind);
                const uint32_t flags = (seed & 1) ? 1u : 0u;
                Blob &b = results[side];
                b.reserve(256);
                difftest::AllocationCounter allocs;
                const long long blocksBefore = allocs.Blocks();
                void *mem = ::operator new(mode.size);
                std::memset(mem, 0xa5, mode.size);
                if (side == 0) {
                    using CtorFn = void *(__thiscall *)(void *);
                    ctx.Original<CtorFn>(mode.ctor)(mem);
                } else {
                    ConstructExtOurs(mode.kind, mem);
                }
                const long long blocksAfterCtor = allocs.Blocks();
                svcfx::AddRange(mem, mode.size, kTag);
                DumpExtObject(b, mode.kind, mem);
                b.push_back(static_cast<uint32_t>(blocksAfterCtor - blocksBefore));
                gExt.cameraChangedOnExit = true;
                difftest::BeginFrees();
                void *ret = nullptr;
                if (side == 0) {
                    using DtorFn = void *(__thiscall *)(void *, uint32_t);
                    ret = ctx.Original<DtorFn>(mode.deleting)(mem, flags);
                } else {
                    ret = VirtualCall<void *(__thiscall *)(void *, uint32_t), 0>(mem, flags);
                }
                const bool freed = difftest::FreedSinceBegin(mem);
                b.push_back(svcfx::P(ret) == svcfx::P(mem));
                b.push_back(freed);
                if (!freed) ::operator delete(mem);
                const long long blocksAfterDtor = allocs.Blocks();
                b.push_back(static_cast<uint32_t>(blocksAfterDtor - blocksBefore));
                if (blocksAfterDtor != blocksBefore) {
                    ctx.Fail("%s seed %u side %d: leaked %lld block(s)", mode.name, seed, side,
                             blocksAfterDtor - blocksBefore);
                }
                Finish(b);
            }
            if (!svcfx::Same(ctx, results[0], results[1], mode.name, seed)) break;
        }
    }
}

DIFF_TEST(UIModes_ExtDeletingFlags, 0x61ab05)
{
    // Replaces DeletingDestructors_UIModes: verifies deleting-destructor flags handling (0, 1, 2, 3, ~1, ~0, random),
    // return value (this), exact freed size, and non-freeing behavior for flags without bit 0 on real vtables.
    using namespace ui_modes_ext_test;
    static const uint32_t kDelFlags[] = {0u, 1u, 2u, 3u, 0xfffffffeu, 0xffffffffu};
    svcfx::Globals globals;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::DeleteRecorder deletes;
    for (const ExtMode &mode : kExtModes) {
        for (uint32_t i = 0; i < 10; ++i) {
            const uint32_t flags = i < 6 ? kDelFlags[i] : (0x20000000u ^ (i * 0x11111111u) ^ (i & 1));
            Blob results[2];
            for (int side = 0; side < 2; ++side) {
                gRng.seed(0x9000u + i * 17u + uint32_t(mode.kind));
                BuildExtWorld(globals, mode.kind);
                Blob &b = results[side];
                b.reserve(64);
                void *mem = ::operator new(mode.size);
                std::memset(mem, 0xa5, mode.size);
                if (side == 0) {
                    ctx.Original<void *(__thiscall *)(void *)>(mode.ctor)(mem);
                } else {
                    ConstructExtOurs(mode.kind, mem);
                }
                svcfx::AddRange(mem, mode.size, kTag);
                svcfx::gEv.clear();
                gExt.cameraChangedOnExit = true;
                deletes.Begin();
                void *ret = nullptr;
                if (side == 0) {
                    ret = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(mode.deleting)(mem, flags);
                } else {
                    ret = VirtualCall<void *(__thiscall *)(void *, uint32_t), 0>(mem, flags);
                }
                deletes.End();
                const bool wantFree = (flags & 1) != 0;
                const bool deletedThis = deletes.Deleted(mem);
                uint32_t freedSize = 0;
                for (int k = 0; k < deletes.Count(); ++k) {
                    if (deletes.At(k).block == mem) freedSize = deletes.At(k).size;
                }
                deletes.Release();
                if (!deletedThis) ::operator delete(mem);
                if (deletedThis != wantFree || freedSize != (wantFree ? mode.size : 0u)) {
                    ctx.Fail("%s flags 0x%x side %d: freed=%d (want %d) size=0x%x (want 0x%x)", mode.name, flags, side,
                             deletedThis, wantFree, freedSize, wantFree ? mode.size : 0u);
                }
                b.push_back(svcfx::P(ret) == svcfx::P(mem));
                b.push_back(deletedThis);
                b.push_back(freedSize);
                Finish(b);
            }
            if (!svcfx::Same(ctx, results[0], results[1], mode.name, i)) break;
        }
    }
}
