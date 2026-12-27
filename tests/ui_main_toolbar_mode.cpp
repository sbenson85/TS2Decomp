// Differential tests for cTSMainToolbar's panel modes (src/ui/cTSMainToolbarMode.size.cpp) and the small bodies beside them:
// 0x621006 (SetPanelMode, slot 25), 0x61acca (StartLot), 0x6224f4 (UpdatePauseIndicator), 0x62177d (SetLivePictures).
//
// The toolbar is a block of memory whose cITSMainToolbar face is a fake (ui_main_toolbar_fixture.h), so what the bodies ask of
// the toolbar itself is logged and answered alike on both sides; so is every service. Stood in for on both sides: the
// constructors of the panel modes (0x619c9d, 0x6195a1, 0x619a89, 0x6194e1, 0x619442, 0x619e26, 0x619c09, 0x619778, 0x619f86,
// 0x619ee4; Album's is inline: its pause hold's, 0x61942b), 0x54aaf0 (the lot's global object), the getters 0x20df9a,
// 0x9c5bd6, 0x20e031 (their cells may be null). The new panel is compared by which constructor made it, its member +0x74
// aside, and the message by its contents.
//
// Not compared: how often the settings service is asked for and given back: 0x621118 holds it for two settings, ours reads
// each with a hold of its own (that every hold is given back is compared). The XBreak check at 0x621272, dropped by contract
// (docs/contracts/xbreak-drm.md).
// Narrowings: SetPanelMode's second argument is a bool at every caller; for a mode without a panel 0x62153b hands the whole
// word on to the simulator, so only 0 and 1 are passed.
#include "ui_main_toolbar_fixture.h"

#include "rz/StaticGetters2.h"
#include "misc/UtilitiesC.h"
#include "ts/cTSObject.h"
#include "ui/UIQueries.h"
#include "ui/cTSUIMode.h"

// The constructors of the panel modes by names a stand-in can take the address of.
#define MODE_CONSTRUCTOR(Class)                                                                                         \
    extern "C" const uint8_t ts2test_##Class##_Constructor;                                                             \
    __pragma(comment(linker, "/alternatename:_ts2test_" #Class "_Constructor=??0" #Class "@@QAE@XZ"))
MODE_CONSTRUCTOR(cTSUIModePauseHold)
MODE_CONSTRUCTOR(cTSUIModeNone)
MODE_CONSTRUCTOR(cTSUIModeCAS)
MODE_CONSTRUCTOR(cTSUIModeLive)
MODE_CONSTRUCTOR(cTSUIModeBuy)
MODE_CONSTRUCTOR(cTSUIModeBuild)
MODE_CONSTRUCTOR(cTSUIModeOptions)
MODE_CONSTRUCTOR(cTSUIModeNeighborhood)
MODE_CONSTRUCTOR(cTSUIModeCinematic)
MODE_CONSTRUCTOR(cTSUIModeReward)
MODE_CONSTRUCTOR(cTSUIModePainting)

namespace toolbar_mode_test {

using namespace toolbar_fx;

enum : unsigned {
    kFace, kFramework, kCommandLine, kSettings, kPanel, kWindows, kMainWindow, kLotView, kSimulator, kWorld, kOutside, kUndo,
    kServices, kAccelerators, kLivePicture, kPictureWindow, kServer, kIndicator, kControlPanel, kGame, kGlobals, kObjects,
    kBridge, kPerson, kLot, kGlobalObject, kRecorder, kTables, kLastTable = kTables + 6, kFakeCount,
};
Wide gFakes[kFakeCount];
Wide &W(unsigned i) { return gFakes[i]; }

constexpr uint32_t kSimulatorCell = 0x10cc2ac, kWindowsCell = 0x10f51ac, kServicesCell = 0x10cc2a0, kWorldCell = 0x10cc45c,
                   kGameCell = 0x10cc2a8;

// What 0x54aaf0 answers.
void *__cdecl StandGlobalObject()
{
    Ev(0x54aaf0);
    return W(kGlobalObject).words[0] ? &W(kGlobalObject) : nullptr;
}
void *__cdecl GameNew(size_t size) { return ::operator new(size); }

uint32_t gMade; // the constructor that made the new panel
void *gPanel;
template <uint32_t Rva> void *__fastcall StandConstructor(void *self)
{
    Ev(Rva);
    gMade = Rva;
    gPanel = self;
    return self;
}
void *__fastcall StandPauseHold(void *self)
{
    Ev(0x61942b);
    gMade = 0x61942b;
    gPanel = static_cast<uint8_t *>(self) - 4; // Album's member
    return self;
}

struct StandIns {
    shape::StandIn simulator{0x20df9a, &GetCachedSimulator, &CellGetter<kSimulatorCell>};
    shape::StandIn windows{0x9c5bd6, &GetCachedServiceObjectD, &CellGetter<kWindowsCell>};
    shape::StandIn services{0x20e031, &GetUIServiceManager, &CellGetter<kServicesCell>};
    shape::StandIn globalObject{0x54aaf0, &FindGlobalSimulationObject, &StandGlobalObject};
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::StandIn pauseHold{0x61942b, &ts2test_cTSUIModePauseHold_Constructor, &StandPauseHold};
    shape::StandIn none{0x619c9d, &ts2test_cTSUIModeNone_Constructor, &StandConstructor<0x619c9d>};
    shape::StandIn cas{0x6195a1, &ts2test_cTSUIModeCAS_Constructor, &StandConstructor<0x6195a1>};
    shape::StandIn live{0x619a89, &ts2test_cTSUIModeLive_Constructor, &StandConstructor<0x619a89>};
    shape::StandIn buy{0x6194e1, &ts2test_cTSUIModeBuy_Constructor, &StandConstructor<0x6194e1>};
    shape::StandIn build{0x619442, &ts2test_cTSUIModeBuild_Constructor, &StandConstructor<0x619442>};
    shape::StandIn options{0x619e26, &ts2test_cTSUIModeOptions_Constructor, &StandConstructor<0x619e26>};
    shape::StandIn neighborhood{0x619c09, &ts2test_cTSUIModeNeighborhood_Constructor, &StandConstructor<0x619c09>};
    shape::StandIn cinematic{0x619778, &ts2test_cTSUIModeCinematic_Constructor, &StandConstructor<0x619778>};
    shape::StandIn reward{0x619f86, &ts2test_cTSUIModeReward_Constructor, &StandConstructor<0x619f86>};
    shape::StandIn painting{0x619ee4, &ts2test_cTSUIModePainting_Constructor, &StandConstructor<0x619ee4>};
};

struct Draws {
    std::mt19937 rng;
    explicit Draws(uint32_t seed) : rng(seed * 2654435761u + 13) {}
    uint32_t operator()(uint32_t n) { return static_cast<uint32_t>(rng() % n); }
    Wide *Maybe(unsigned fake, uint32_t oneIn = 4) { return (*this)(oneIn) ? &W(fake) : nullptr; }
};

Block gToolbar;

// Reads a setting: there or not, on or off, each by its name.
void AnswerSettings(Wide &settings, uint32_t bits)
{
    settings.On<9>("ka", [bits](uint32_t *a) {
        uint32_t hash = 0;
        for (const char c : KeyText(a[0])) hash = hash * 31 + static_cast<uint8_t>(c);
        const uint32_t two = bits >> (hash % 13 * 2);
        if (two & 1) At<gz::AnyBoolean>(a[1])->mValue = two >> 1 & 1;
        return 0xff00u | (two & 1);
    });
}

void Build(Draws &draw)
{
    svcfx::ResetAll();
    svcfx::DeclareMessage(0x4c3220e7, "d---");
    for (unsigned i = 0; i < kFakeCount; ++i) {
        W(i).Reset(i);
        svcfx::AddRange(&W(i), sizeof(Wide), 0x70000000u | i << 16);
    }
    gMade = 0;
    gPanel = nullptr;

    Wide &face = W(kFace);
    gToolbar.Reset(face);
    svcfx::AddRange(&gToolbar, sizeof(gToolbar), 0x6d000000);
    face.On<17>("bb");
    face.On<25>("db");
    face.On<27>("d", [](uint32_t *) { return Ev(gToolbar.Word(0x50)), Ev(gToolbar.bytes[0x30]), 0u; }); // SetLevel: the level it starts from
    face.On<28>("", draw(4));
    face.On<29>("d", [](uint32_t *) { return Ev(gToolbar.Word(0x58)), 0u; }); // SetView: before the new mode is stored
    face.On<47>("", P(draw.Maybe(kUndo)));
    // SetBuildMode and SetCeilingMode leave the camera mode they switched to.
    face.On<70>("b", [](uint32_t *a) { return gToolbar.Put(0x2c, a[0] & 0xff ? 1u : 0u), 0u; });
    face.On<72>("b", [](uint32_t *a) { return gToolbar.Put(0x2c, a[0] & 0xff ? 2u : 0u), 0u; });

    UseAsFramework(W(kFramework), W(kCommandLine), {{kSettingsIid, draw.Maybe(kSettings, 6)}});
    const uint32_t startPaused = draw(2), startUnpaused = draw(2);
    W(kCommandLine).On<9>("S", [=](uint32_t *a) {
        return 0x500u | (std::strcmp(At<cIGZString>(a[0])->ToChar(), "startPaused") == 0 ? startPaused : startUnpaused);
    });
    AnswerSettings(W(kSettings), draw.rng());

    W(kPanel).On<0>("d", [](uint32_t *) { return Ev(gToolbar.Word(0x5c)), 0u; }); // the mode asked for is known by then
    W(kWindows).Returns<3>(draw.Maybe(kMainWindow));
    W(kWindows).On<13>("pw");
    W(kWindows).On<38>("p");
    W(kLotView).On<17>("d");
    W(kLotView).On<49>("");
    W(kSimulator).On<26>("", 0x700u | draw(2));
    W(kSimulator).On<49>("d");
    W(kSimulator).On<50>("", draw(6));
    W(kSimulator).On<28>("hh");
    const uint32_t lowest = draw(4) - 2;
    W(kWorld).On<88>("", lowest);
    W(kWorld).On<89>("", lowest + draw(5));
    W(kWorld).Returns<100>(draw.Maybe(kOutside));
    W(kOutside).On<5>("");
    W(kUndo).On<7>("");
    W(kServices).Returns<8>(draw.Maybe(kAccelerators));
    W(kAccelerators).On<4>("pb");
    W(kAccelerators).On<5>("p");
    W(kLivePicture).Returns<7>(&W(kPictureWindow));
    W(kPictureWindow).Returns<6>(draw.Maybe(kWindows, 8));
    W(kServer).On<4>("md");
    W(kIndicator).On<7>("b");
    W(kIndicator).On<9>("d");
    W(kControlPanel).On<3>("w");
    W(kGlobalObject).words[0] = draw(4) != 0;
    W(kGlobalObject).On<239>("sb");
    W(kRecorder).On<86>("", 0x300u | draw(2));

    const uint32_t gameMode[] = {0xbea28c2, 0xbea28c2, 0x2c1805b0, 0xabea28c7};
    W(kGame).On<5>("", gameMode[draw(4)]);
    W(kGame).Returns<9>(draw.Maybe(kLot, 6));
    W(kLot).On<32>("", 1 + draw(3));
    W(kGlobals).Returns<26>(draw.Maybe(kObjects, 6));
    W(kGlobals).Returns<15>(draw.Maybe(kBridge, 6));
    W(kGlobals).On<31>("", 0x200u | draw(2));
    W(kObjects).On<35>("");
    W(kBridge).Returns<9>(draw.Maybe(kPerson, 2));

    *GameAddress<void *>(kFrameworkCell) = &W(kFramework);
    *GameAddress<void *>(kSimulatorCell) = &W(kSimulator);
    *GameAddress<void *>(kWindowsCell) = draw.Maybe(kWindows, 8);
    *GameAddress<void *>(kServicesCell) = draw.Maybe(kServices, 8);
    *GameAddress<void *>(kWorldCell) = &W(kWorld);
    *GameAddress<void *>(kGameCell) = &W(kGame);
    *GameAddress<void *>(svcfx::kAppCell) = &W(kGlobals);
    *GameAddress<void *>(svcfx::kMessageServerCell) = &W(kServer);

    gToolbar.Put(0x2c, draw(3));
    gToolbar.Put(0x50, draw(9) - 4);
    gToolbar.Put(0x54, draw(4));
    gToolbar.Put(0x58, draw(2) ? draw(13) : 3 + draw(2));
    gToolbar.Put(0x5c, draw(13));
    gToolbar.bytes[0x30] = static_cast<uint8_t>(draw(2));
    gToolbar.bytes[0x70] = static_cast<uint8_t>(draw(2));
    gToolbar.Put(0x74, draw.Maybe(kPanel, 3));
    gToolbar.Put(0x78, draw.Maybe(kControlPanel));
    gToolbar.Put(0x8c, draw.Maybe(kLotView));
    gToolbar.Put(0xb8, draw.Maybe(kIndicator));
    gToolbar.Put(0xbc, draw.Maybe(kRecorder, 3));
    gToolbar.Put(0xdc, draw.Maybe(kLivePicture));
    for (unsigned i = 0; i < 7; ++i) gToolbar.Put(0xe8 + 4 * i, draw(8) ? &W(kTables + i) : nullptr);
    if (draw(4) == 0) gToolbar.Put(0xe8, &W(kTables + 1 + draw(6))); // the table it is about to switch to, now and then
    gToolbar.bytes[0x124] = static_cast<uint8_t>(draw(2));
    gToolbar.bytes[0x126] = static_cast<uint8_t>(draw(2));
}

// Runs `call(ours, draw)` once on each side per case and compares the log, the toolbar and the counts.
template <class Call> void Run(difftest::Context &ctx, const char *name, uint32_t cases, Call call)
{
    char flag[4];
    svcfx::gTrace = GetEnvironmentVariableA("TS2_TEST_TRACE", flag, sizeof(flag)) != 0;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    for (const uint32_t cell : {kFrameworkCell, kSimulatorCell, kWindowsCell, kServicesCell, kWorldCell, kGameCell, svcfx::kAppCell,
                                svcfx::kMessageServerCell})
        globals.SetWord(cell, *GameAddress<uint32_t>(cell));
    StandIns standIns;
    for (uint32_t seed = 1; seed <= cases; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            if (svcfx::gTrace) std::fprintf(stderr, "seed %u side %d\n", seed, side);
            Draws draw(seed);
            Build(draw);
            call(side == 1, draw);
            Blob &b = results[side];
            if (gPanel) {
                uint32_t word;
                std::memcpy(&word, &gToolbar.bytes[0x74], 4);
                b.push_back(word == P(gPanel));
                b.push_back(gMade);
                gToolbar.Put(0x74, 0u);
                ::operator delete(gPanel);
            }
            gToolbar.Log(b);
            for (const Wide &fake : gFakes) b.push_back(static_cast<uint32_t>(fake.refs));
            Finish(b);
        }
        if (!svcfx::Same(ctx, results[0], results[1], name, seed)) break;
    }
}

} // namespace toolbar_mode_test

using namespace toolbar_mode_test;
using Layout = cTSMainToolbarLayout;

DIFF_TEST(MainToolbar_SetPanelMode, 0x621006)
{
    Run(ctx, "SetPanelMode", 6000, [&](bool ours, Draws &draw) {
        const uint32_t mode = draw(20) == 0 ? 13 + draw(1000) : draw(13);
        const uint32_t tell = draw(2);
        if (ours)
            gToolbar.Ours().cTSMainToolbar::SetPanelMode(mode, tell != 0);
        else
            ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t)>(0x621006)(gToolbar.Face(), mode, tell);
    });
}

DIFF_TEST(MainToolbar_StartLot, 0x61acca)
{
    Run(ctx, "StartLot", 4000, [&](bool ours, Draws &) {
        if (ours)
            Layout::StartLot(gToolbar.Ours());
        else
            ctx.Original<void(__thiscall *)(void *)>(0x61acca)(gToolbar.bytes);
    });
}

DIFF_TEST(MainToolbar_UpdatePauseIndicator, 0x6224f4)
{
    Run(ctx, "UpdatePauseIndicator", 600, [&](bool ours, Draws &draw) {
        if (draw(6) == 0) *GameAddress<void *>(kSimulatorCell) = nullptr;
        if (draw(4) == 0) gToolbar.Put(0x58, 1); // Create-a-Sim
        if (ours)
            Layout::UpdatePauseIndicator(gToolbar.Ours());
        else
            ctx.Original<void(__thiscall *)(void *)>(0x6224f4)(gToolbar.bytes);
    });
}

DIFF_TEST(MainToolbar_SetLivePictures, 0x62177d)
{
    Run(ctx, "SetLivePictures", 200, [&](bool ours, Draws &draw) {
        W(kFace).On<44>("d");
        const uint32_t on = draw(2);
        if (ours)
            Layout::SetLivePictures(gToolbar.Ours(), on != 0);
        else
            ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x62177d)(gToolbar.bytes, on);
    });
}
