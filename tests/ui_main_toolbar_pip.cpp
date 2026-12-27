// Differential test for cTSWinProcPIP (src/ui/cTSWinProcPIP.size.cpp), the procedure of the live view's picture-in-picture
// window. Each case makes one by the constructor under test, gives it a random state, makes one call through its vtables,
// compares all it did and its members, and releases it.
//
// Covered: 0x76cfc2 (the constructor), 0x76d03c / 0x76d0e0 (the destructor), 0x76dfac (QueryInterface; +8 thunk 0x76dfe9), 0x76d0ff
// (DoWinProcMessage, each of its messages and those the base hands out), 0x76e309, 0x76e896, 0x76e8c7 (OnGenMessage5, 6, 3),
// 0x76e69a (OnCommand), 0x76e45d (OnButtonClick), 0x76e5ff (OnButtonPressed), 0x76d487 (GetCenter), 0x76d766 (Load), 0x76e2de
// (Unload), 0x76e09f (Follow), 0x76d622 (StopFollowing), and through them 0x76deb6 (MoveToCorner) and 0x76dd8a (IsInMainView).
// Every object is a fake (ui_main_toolbar_fixture.h). Stood in for on both sides: 0xb41b50 (LoadUIScript), the getters
// 0x9c5bd6 and 0x20ddfb, 0x7dcc00 (an object's place on the ground) and 0x741eff (the message router's Attach).
//
// Not compared: 0x76cfc2: +0x1c and +0x24 to +0x33 after the constructor, which clears only the two bytes at +0x20 (0x76d002)
// and the distance (0x76cfff) between the counted windows and the places. The question for the cursor manager whose answer is
// dropped (0x76e716, 0x76e75a); whether the walk's new cursor is at its beginning (0x5c2a54); the order in which
// a window's sizes and edges are read (0x76d210, 0x76d21d), which show in where it is moved. The XBreak
// checks at 0x76d638 to 0x76d717, dropped by contract (docs/contracts/xbreak-drm.md).
#include "ui_main_toolbar_fixture.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "gz/cIGZWin.h"
#include "misc/UtilitiesC.h"
#include "rz/StaticGetters2.h"
#include "sg/SgSystemService.h"
#include "sg/cSceneManager.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinProcPIP.h"
#include "world/WorldTileMath.h"

namespace toolbar_pip_test {

using namespace toolbar_fx;
using Pip = cTSWinProcPIP;

enum : unsigned {
    kFramework, kCommandLine, kWindows, kMain, kWindow, kParent, kView, kObjects, kCamera, kMargin, kFrame, kFrameButton,
    kFrameWindow, kPanel, kPanelBody, kCursors, kToolbar, kGlobals, kSystem, kCameras, kController, kControllerFace, kSmooth,
    kSmoothFace, kSceneManager, kScene, kViewCamera, kServer, kObject, kMainObject, kTracker, kHost, kInfo, kModel, kModelFace,
    kCursor, kBegin, kEnd, kNode, kSettings = kNode + 3, kFakeCount,
};
Wide gFakes[kFakeCount];
Wide &W(unsigned i) { return gFakes[i]; }

constexpr uint32_t kWindowsCell = 0x10f51ac, kWinMgrCell = 0x10cc2e4, kStateCell = 0x10cc458, kSceneCell = 0x10cc460,
                   kToolbarCell = 0x10cc28c, kServerCell = 0x10f5198, kWindowManagerId = 0x5a4;

std::mt19937 gRng;
uint32_t Draw(uint32_t n) { return static_cast<uint32_t>(gRng() % n); }
Wide *Maybe(unsigned fake, uint32_t oneIn = 6) { return Draw(oneIn) ? &W(fake) : nullptr; }
float DrawFloat(float range) { return (static_cast<float>(Draw(20001)) / 10000.0f - 1.0f) * range; }

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }

bool __cdecl StandLoad(uint32_t script, void *parent, void *procedure, void *extra, bool flag)
{
    Ev(0xb41b50);
    Ev(script), Ev(Norm(P(parent))), Ev(Norm(P(procedure))), Ev(Norm(P(extra))), Ev(flag);
    return Draw(2) != 0;
}
void __fastcall StandRoute(cTSUIKeyboardAndMouseRouter *router, void *, uint32_t window)
{
    Ev(0x741eff);
    Ev(Norm(P(router->mTarget)));
    Ev(Norm(window));
}

float *__cdecl StandPlace(float *out, const int32_t *fixed, int32_t level)
{
    Ev(0x7dcc00);
    Ev(level);
    for (unsigned i = 0; i < 3; ++i) out[i] = static_cast<float>(fixed[i % 2]) / 256.0f;
    return out;
}

// An object whose cIGZUnknown is a virtual base: its counted face is `face`, reached through the table at +4.
constexpr int32_t kVirtualBase[] = {-4, 8};
void WithVirtualBase(Wide &object, const Wide &face)
{
    object.words[0] = P(kVirtualBase);
    object.FaceAt(0xc, face);
}

uint32_t gLeftNodes;
Pip *gPip;
int32_t gAreas[2][4]; // the panel's and its body's
uint32_t Read(const Wide &window, unsigned slot) { return window.handler[slot](nullptr); }
uint32_t Word(const Pip &pip, uint32_t offset)
{
    uint32_t word;
    std::memcpy(&word, reinterpret_cast<const uint8_t *>(&pip) + offset, 4);
    return word;
}
uint32_t FillFloats(uint32_t out, unsigned count, float range)
{
    for (unsigned i = 0; i < count; ++i) At<float>(out)[i] = DrawFloat(range);
    return out;
}
void LogFloats(uint32_t at, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) Ev(At<const uint32_t>(at)[i]);
}

// The sizes and places of a window.
void AsWindow(Wide &window)
{
    window.Returns<6>(&W(kWindows));
    window.On<49>("", Draw(2000));
    window.On<50>("", Draw(1200));
    window.On<51>("", Draw(2) ? Draw(900) : 0u - Draw(3));
    window.On<52>("", Draw(2) ? Draw(900) : 0u - Draw(3));
    window.On<53>("", Draw(2000));
    window.On<54>("", Draw(1200));
    for (unsigned slot = 49; slot <= 54; ++slot) window.Quiet(slot); // plain getters: what they answer shows in the moves
}

void AsObject(Wide &object)
{
    object.On<104>("", 0x100u | (Draw(4) == 0));
    object.Queries(0x5a6216f6, &W(kTracker));
    object.Returns<61>(&W(kInfo));
    object.On<35>("x", [](uint32_t *a) {
        for (unsigned i = 0; i < 2; ++i) At<uint32_t>(a[0])[i] = Draw(0x4000) - 0x800;
        return a[0];
    });
    object.On<9>("ddx", [](uint32_t *a) {
        if (Draw(4) == 0) return 0x100u;
        *At<void *>(a[2]) = &W(kModel);
        ++W(kModelFace).refs;
        return 0x101u;
    });
    object.On<188>("", 0x100u | (Draw(8) != 0));
}

void BuildWorld()
{
    svcfx::ResetAll();
    for (unsigned i = 0; i < kFakeCount; ++i) {
        W(i).Reset(i);
        svcfx::AddRange(&W(i), sizeof(Wide), 0x70000000u | i << 16);
    }
    UseAsFramework(W(kFramework), W(kCommandLine), {{kSettingsIid, Maybe(kSettings)}, {kWindowManagerId, &W(kWindows)}});
    W(kSettings).On<9>("ka", [](uint32_t *a) {
        if (Draw(4) == 0) return 0xff00u;
        At<gz::AnyBoolean>(a[1])->mValue = static_cast<uint8_t>(Draw(2));
        return 0xff01u;
    });
    W(kWindows).Returns<3>(Maybe(kMain, 10));
    W(kWindows).On<13>("pw");
    W(kWindows).Returns<33>(&W(kCursors));
    W(kWindows).Quiet(33);
    W(kWindows).On<34>("xx", [](uint32_t *a) {
        const bool still = Draw(4) == 0; // where it was when the drag began
        *At<uint32_t>(a[0]) = still ? Read(W(kWindow), 51) + Word(*gPip, 0x24) : Draw(2000);
        *At<uint32_t>(a[1]) = still ? Read(W(kWindow), 52) + Word(*gPip, 0x28) : Draw(1200);
        return 1u;
    });
    W(kCursors).On<9>("d", 0x4321);

    AsWindow(W(kMain));
    AsWindow(W(kWindow));
    W(kMain).On<39>("d", P(Maybe(kPanel, 3)));
    for (int32_t &edge : gAreas[0]) edge = static_cast<int32_t>(Draw(2000));
    for (int32_t &edge : gAreas[1]) edge = static_cast<int32_t>(Draw(1200));
    W(kPanel).On<39>("d", P(Maybe(kPanelBody)));
    W(kPanel).On<59>("", P(gAreas[0]));
    W(kPanelBody).On<59>("", P(gAreas[1]));
    W(kWindow).Returns<11>(Maybe(kParent));
    W(kParent).On<21>("p", 0x100u | Draw(2));
    W(kWindow).On<28>("");
    W(kWindow).On<38>("d", [margin = P(Maybe(kMargin)), frame = P(Maybe(kFrame))](uint32_t *a) {
        return a[0] == 0xa4 ? margin : a[0] == 0xa2 ? frame : 0u;
    });
    W(kWindow).On<43>("ddx", [](uint32_t *a) { return Wide::Hand(a[0] == 0xa1 ? &W(kView) : &W(kFrameButton), a[2]); });
    W(kWindow).On<66>("dd");
    W(kWindow).On<83>("dd");
    W(kWindow).On<84>("d");
    W(kWindow).On<85>("");
    W(kWindow).On<86>("", 0x100u | (Draw(4) != 0));
    W(kWindow).On<105>("");
    W(kMargin).On<51>("", Draw(400));
    W(kMargin).On<52>("", Draw(300));
    W(kFrame).On<98>("db");
    W(kFrameButton).Returns<3>(&W(kFrameWindow));

    W(kView).OnFloat<4>("", DrawFloat(2.0f));
    W(kView).On<5>("", 0x100u | Draw(2));
    W(kView).Returns<6>(&W(kViewCamera));
    W(kView).On<7>("db");
    W(kView).On<8>("p");
    W(kView).On<9>("xxd", [](uint32_t *a) { return LogFloats(a[0], 7), LogFloats(a[1], 3), 1u; });
    W(kView).On<10>("dd");
    W(kViewCamera).On<132>("dd");
    W(kCamera).On<140>("xd", [](uint32_t *a) { return FillFloats(a[0], 7, 10.0f); });
    W(kCamera).On<143>("xxd", [](uint32_t *a) {
        LogFloats(a[1], 3);
        return FillFloats(a[0], 3, 1.2f);
    });

    W(kObjects).On<29>("d", [](uint32_t *) { return P(Maybe(kObject)); });
    AsObject(W(kObject));
    AsObject(W(kMainObject));
    W(kTracker).Returns<6>(&W(kHost));
    W(kHost).Returns<11>(&W(kMainObject));
    W(kInfo).On<38>("", 0x100u | Draw(2));
    WithVirtualBase(W(kModel), W(kModelFace));
    W(kModel).On<44>("xdx", [](uint32_t *a) {
        Ev(At<const uint32_t>(a[2])[1]); // the filter's interface
        gLeftNodes = Draw(4);
        for (unsigned i = 0; i < 3; ++i) At<uint32_t>(a[0])[i] = P(&W(kCursor + i)), ++W(kCursor + i).refs;
        return a[0];
    });
    W(kCursor).On<4>("p", [](uint32_t *a) { return 0x100u | (a[0] == P(&W(kBegin)) || gLeftNodes == 0); });
    W(kCursor).Quiet(4);
    W(kCursor).On<5>("", [](uint32_t *) { return P(&W(kNode + Draw(3))); });
    W(kCursor).On<6>("", [](uint32_t *) { return --gLeftNodes; });
    for (unsigned i = 0; i < 3; ++i) {
        W(kNode + i).On<70>("", 0x100u | (Draw(4) == 0));
        W(kNode + i).On<72>("x", [](uint32_t *a) {
            if (Draw(2)) return FillFloats(a[0], 6, 30.0f);
            for (unsigned edge = 0; edge < 3; ++edge) { // one of several of the same size
                At<float>(a[0])[edge] = static_cast<float>(Draw(8));
                At<float>(a[0])[edge + 3] = At<float>(a[0])[edge] + 40.0f;
            }
            return a[0];
        });
    }

    W(kToolbar).On<37>("d");
    W(kToolbar).On<41>("pd");
    W(kToolbar).On<43>("", Draw(2) * 77);
    W(kGlobals).Returns<26>(&W(kObjects));
    W(kSystem).Returns<33>(&W(kSceneManager));
    W(kSystem).Returns<53>(&W(kCameras));
    W(kCameras).Returns<37>(&W(kController));
    W(kSceneManager).Returns<18>(Maybe(kCamera));
    W(kSceneManager).Returns<17>(Maybe(kScene));
    WithVirtualBase(W(kController), W(kControllerFace));
    WithVirtualBase(W(kSmooth), W(kSmoothFace));
    W(kControllerFace).On<4>("ddx", [](uint32_t *a) { return LogFloats(a[2] + 4, 3), 1u; });
    W(kControllerFace).On<0>("dx", [](uint32_t *a) {
        if (Draw(4) == 0) return 0x100u;
        *At<void *>(a[1]) = &W(kSmooth);
        ++W(kSmoothFace).refs;
        return 0x101u;
    });
    W(kSmooth).OnFloat<25>("", DrawFloat(100.0f));
    W(kSmooth).OnFloat<26>("", DrawFloat(10.0f));
    W(kSmooth).OnFloat<27>("", DrawFloat(1000.0f));
    W(kSmooth).On<21>("x", [](uint32_t *a) { return FillFloats(a[0], 3, 200.0f); });
    W(kSmooth).On<15>("p");
    W(kServer).On<4>("wb");

    *GameAddress<void *>(kFrameworkCell) = &W(kFramework);
    *GameAddress<void *>(kWindowsCell) = &W(kWindows);
    *GameAddress<void *>(kWinMgrCell) = &W(kWindows);
    *GameAddress<void *>(kStateCell) = &W(kSystem);
    *GameAddress<void *>(kSceneCell) = &W(kSceneManager);
    *GameAddress<void *>(kToolbarCell) = &W(kToolbar);
    *GameAddress<void *>(kServerCell) = &W(kServer);
    *GameAddress<void *>(svcfx::kAppCell) = Maybe(kGlobals);
}

void Put(Pip &pip, uint32_t offset, uint32_t word) { std::memcpy(reinterpret_cast<uint8_t *>(&pip) + offset, &word, 4); }
void Hold(Pip &pip, uint32_t offset, Wide *object)
{
    Put(pip, offset, P(object));
    if (object) ++object->refs;
}
void LogPip(Blob &b, const Pip &pip)
{
    for (uint32_t offset = 4; offset < Pip::kSize; offset += 4) {
        uint32_t word;
        std::memcpy(&word, reinterpret_cast<const uint8_t *>(&pip) + offset, 4);
        if (offset == 8) continue; // the second face's table
        if (offset == 0x20) word &= 0xffff;
        b.push_back(offset >= 0xc && offset < 0x1c ? Norm(word) : word);
    }
}

// Something in every member. The original needs what it does not look for: `op` says which may be missing.
enum Op : uint32_t {
    kQuery, kLoad, kUnload, kAttach, kDetach, kScreenChange, kUpdate, kUpdate2, kIdle, kIdle2, kOtherMessage, kCommand, kCommand2,
    kCommand3, kClick, kPressed, kCenter, kFollow, kFollow2, kFollow3, kStop, kGetWindow, kOpCount,
};
void Fill(Pip &pip, uint32_t op, uint32_t command)
{
    const bool windowOptional = op == kUnload || op == kAttach || op == kDetach || op == kScreenChange || op == kFollow ||
                                op == kStop || (op >= kCommand && op <= kCommand3 && command == 0x287259f8);
    const bool viewOptional = op == kUpdate || op == kFollow2 || op == kFollow || op == kStop || op == kDetach;
    Hold(pip, 0xc, windowOptional ? Maybe(kWindow) : &W(kWindow));
    Hold(pip, 0x10, viewOptional ? Maybe(kView) : &W(kView));
    Hold(pip, 0x14, op == kUpdate || op == kDetach ? Maybe(kObjects) : &W(kObjects));
    Hold(pip, 0x18, op == kUpdate || op == kDetach || op == kFollow ? Maybe(kCamera) : &W(kCamera));
    Put(pip, 0x1c, Draw(3) ? Draw(3000) : 0);
    Put(pip, 0x20, Draw(2) | (Draw(3) == 0 ? 0x100 : 0));
    for (uint32_t offset = 0x24; offset < 0x34; offset += 4) Put(pip, offset, Draw(500));
    for (uint32_t offset = 0x34; offset < Pip::kSize; offset += 4) Put(pip, offset, FloatWord(DrawFloat(50.0f)));
    if (Draw(6) == 0)
        for (uint32_t offset = 0x38; offset < 0x50; offset += 4) Put(pip, offset, 0);
}

void Call(Blob &b, Pip &pip, uint32_t op, uint32_t command)
{
    static constexpr uint32_t kControls[] = {0xa1, 0xa2, 0xa2, 0xa3, 0xa4, 0xa5, 0xa5, 2, 3};
    cITSWinProcPIP &face = pip;
    auto *const window = As<ifaces::cIGZWin>(&W(kWindow));
    WindowMessage message{};
    message.param1 = static_cast<int32_t>(command);
    message.param2 = static_cast<int32_t>(kControls[Draw(9)]);
    message.param3 = Draw(3);
    switch (op) {
    case kQuery: {
        static constexpr uint32_t kIids[] = {1, cITSWinProcPIP::kIid, cITSWinProcPIP::kIid, 0x62ba7b41, 0};
        const uint32_t iid = kIids[Draw(5)];
        void *out = &out;
        cIGZUnknown *const from = Draw(2) ? static_cast<cIGZUnknown *>(static_cast<cITSWinProcPIP *>(&pip))
                                          : reinterpret_cast<cIGZUnknown *>(&pip);
        const bool got = from->QueryInterface(iid, Draw(8) ? &out : nullptr);
        b.push_back(got);
        b.push_back(out == &out ? 0xffff : out ? P(out) - P(&pip) : 0xfffe);
        if (got) face.Release();
        break;
    }
    case kLoad: b.push_back(face.Load()); break;
    case kUnload: b.push_back(face.Unload()); break;
    case kAttach: b.push_back(pip.OnGenMessage5(Draw(8) ? window : nullptr, &message)); break;
    case kDetach: b.push_back(pip.OnGenMessage6(window, &message)); break;
    case kScreenChange: b.push_back(pip.OnGenMessage3(window, 0)); break;
    case kUpdate: case kUpdate2:
        message.id = 0xa2bf8acd;
        b.push_back(pip.DoWinProcMessage(window, &message));
        break;
    case kIdle: case kIdle2:
        message.id = 0xa2bf8acf;
        b.push_back(pip.DoWinProcMessage(window, &message));
        break;
    case kOtherMessage: // the base's: OnCommand among them
        message.id = Draw(2) ? 3 : 0x20 + Draw(0x20);
        message.param1 = 0xcbf96c9;
        b.push_back(pip.DoWinProcMessage(window, &message));
        break;
    case kCommand: case kCommand2: case kCommand3: b.push_back(pip.OnCommand(window, &message)); break;
    case kClick: b.push_back(pip.OnButtonClick(Draw(8) ? window : nullptr, &message)); break;
    case kPressed: b.push_back(pip.OnButtonPressed(Draw(8) ? window : nullptr, &message)); break;
    case kCenter: {
        const nGZCompGeom::Vec3 center = pip.GetCenter(As<nGZSceneGraph::cICompositionTreeNode>(&W(kModel)));
        LogFloats(P(&center), 3);
        break;
    }
    case kFollow: case kFollow2: case kFollow3: face.Follow(Draw(8) ? 1 + Draw(3000) : 0); break;
    case kStop: face.StopFollowing(); break;
    default: b.push_back(Norm(P(face.GetWindow()))); break;
    }
}

} // namespace toolbar_pip_test

using namespace toolbar_pip_test;

DIFF_TEST(WinProcPIP_Run, 0x76d0ff)
{
    char flag[4];
    svcfx::gTrace = GetEnvironmentVariableA("TS2_TEST_TRACE", flag, sizeof(flag)) != 0;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    for (const uint32_t cell : {kFrameworkCell, kWindowsCell, kWinMgrCell, kStateCell, kSceneCell, kToolbarCell, kServerCell, svcfx::kAppCell})
        globals.SetWord(cell, *GameAddress<uint32_t>(cell));
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn load(0xb41b50, &LoadUIScript, &StandLoad);
    shape::StandIn route(0x741eff, &cTSUIKeyboardAndMouseRouter::Attach, &StandRoute);
    shape::StandIn place(0x7dcc00, &worldmath::FixedToPosition, &StandPlace);
    shape::StandIn windows(0x9c5bd6, &GetCachedServiceObjectD, &CellGetter<kWindowsCell>);
    shape::StandIn app(0x20ddfb, &TSGlobals, &CellGetter<svcfx::kAppCell>);
    for (uint32_t seed = 1; seed <= 20000; ++seed) {
        static constexpr uint32_t kCommands[] = {0x1000, 0x2000, 0xcbf96c9, 0x287259f0, 0x287259f6, 0x287259f8, 0x287259f8, 0x4c3220e7, 0xecc077c5, 5};
        Blob results[2];
        uint32_t op = 0;
        for (int side = 0; side < 2; ++side) {
            gRng.seed(seed * 2654435761u + 11);
            op = seed % kOpCount;
            const uint32_t command = kCommands[Draw(10)];
            if (svcfx::gTrace) std::fprintf(stderr, "seed %u side %d op %u command %08x\n", seed, side, op, command);
            BuildWorld();
            if ((op == kLoad || (op == kCommand && command == 0x287259f8)) && Draw(4) == 0) *GameAddress<void *>(kWindowsCell) = nullptr;
            Pip *pip;
            if (side == 1) {
                pip = new Pip;
            } else {
                void *const block = ::operator new(Pip::kSize);
                std::memset(block, 0xcd, Pip::kSize);
                pip = static_cast<Pip *>(ctx.Original<void *(__thiscall *)(void *)>(0x76cfc2)(block));
            }
            gPip = pip;
            svcfx::AddRange(pip, Pip::kSize, 0x6c000000);
            Put(*pip, 0x1c, 0); // not written by the original, as the next four
            for (uint32_t offset = 0x24; offset < 0x34; offset += 4) Put(*pip, offset, 0);
            Blob &b = results[side];
            static_cast<cITSWinProcPIP *>(pip)->AddRef();
            LogPip(b, *pip);
            Fill(*pip, op, command);
            if (Draw(8) == 0) gAreas[0][2] = static_cast<int32_t>(Read(W(kMain), 49) - Word(*pip, 0x2c)); // the panel ends just there
            if (const uint32_t corner = Draw(12); corner < 4) { // in its corner already, or on one of its edges
                if (corner != 2) W(kWindow).On<51>("", Read(W(kMain), 49) - Word(*pip, 0x2c));
                if (corner != 3) W(kWindow).On<52>("", Read(W(kMain), 50) - Word(*pip, 0x30));
            }
            if (op == kIdle && (Word(*pip, 0x20) & 0xff) != 0 && Draw(4) == 0) *GameAddress<void *>(kWindowsCell) = nullptr;
            Call(b, *pip, op, command);
            LogPip(b, *pip);
            b.push_back(static_cast<cITSWinProcPIP *>(pip)->Release());
            for (const Wide &fake : gFakes) b.push_back(static_cast<uint32_t>(fake.refs));
            Finish(b);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "PIP", seed)) {
            ctx.Fail("  operation %u", op);
            break;
        }
    }
}
