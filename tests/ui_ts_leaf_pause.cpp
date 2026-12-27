// Differential tests for cTSUIPauseIndicator and its button handler (src/ui/cTSUIPauseIndicator.*,
// cTSUIPauseButtonHandler.*, standalone shape): the constructor 0x774b40 (the hooked entry), QueryInterface 0x775169,
// AddRef / Release 0x77518b, Load 0x774ee6, Shutdown 0x7755d2, Attach 0x774ccd, Detach 0x774e10, SetVisible 0x7754b4,
// Layout 0x7751a2, SetState 0x775483, the destructor 0x774b99 behind the deleting slot 0x774cae, and the handler's
// constructor 0x774b28, command slot 0x774ebf and destructor 0x774b8e behind the deleting slot 0x774c8c.
//
// The original side is the original constructor on game memory, ours the hooked adapter's object; both are driven by one
// script through their own vtables. The world is a set of fakes: the layout script (hands out eight windows by id), the
// eight windows (geometry kept in the fake's words, so the layout arithmetic is visible), the script's parent, the window
// the indicator is attached to, the button face of the first window and the main toolbar the unpause command reaches.
// LoadUIScript (0xb41b50), cGZWin's constructor/destructor and the toolbar getter (0x20de51) are stood in on both sides.
#include "difftest.h"
#include "drawfx_core.h"
#include "free_recorder.h"
#include "fx_slots.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters2.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "ui/cTSUIPauseIndicator.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>

// cGZWin's constructor/destructor on our side, named for the linker so the stand-ins below replace them on both sides;
// the two vtables our compiler emitted.
#pragma comment(linker, "/alternatename:_PAUSEFX_GZWinCtor=??0cGZWin@@QAE@XZ")
#pragma comment(linker, "/alternatename:_PAUSEFX_GZWinDtor=??1cGZWin@@UAE@XZ")
#pragma comment(linker, "/alternatename:_PAUSEFX_IndicatorVTable=??_7cTSUIPauseIndicator@@6B@")
#pragma comment(linker, "/alternatename:_PAUSEFX_HandlerVTable=??_7cTSUIPauseButtonHandler@@6B@")
extern "C" const uint8_t PAUSEFX_GZWinCtor, PAUSEFX_GZWinDtor;
extern "C" const char PAUSEFX_IndicatorVTable[];
extern "C" const char PAUSEFX_HandlerVTable[];

namespace {

const void *IndicatorVTable() { return PAUSEFX_IndicatorVTable; }
const void *HandlerVTable() { return PAUSEFX_HandlerVTable; }

const vtpair::Entry kVtPairs[] = {
    {"cTSUIPauseIndicator", cTSUIPauseIndicator::kVTable, &IndicatorVTable},
    {"cTSUIPauseButtonHandler", cTSUIPauseButtonHandler::kVTable, &HandlerVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kTag = 0x7e400000;
constexpr int kWindows = cTSUIPauseIndicator::kWindowCount;

using GameNew = void *(__cdecl *)(size_t);
using Ctor = void *(__fastcall *)(void *);

constexpr drawfx::Slot Unsettled() { return {0, drawfx::Ret::Int, false, "", ""}; }

// The layout script (cIGZScriptableControlSet): FindWindowById slot 7, SetOwnsWindows slot 9.
inline constexpr drawfx::Slot kScriptSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ui"},
    {0, drawfx::Ret::Int, true, "AddRef", ""},
    {0, drawfx::Ret::Int, true, "Release", ""},
    Unsettled(), Unsettled(), Unsettled(), Unsettled(),
    {1, drawfx::Ret::Int, true, "FindWindowById", "u"},
    Unsettled(),
    {1, drawfx::Ret::Int, true, "SetOwnsWindows", "b"},
    Unsettled(),
};
inline constexpr drawfx::Iface kScript{"cIGZScriptableControlSet", 11, kScriptSlots};

// The main toolbar (cITSMainToolbar): SetPaused slot 17.
inline constexpr drawfx::Slot kToolbarSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ui"},
    {0, drawfx::Ret::Int, true, "AddRef", ""},
    {0, drawfx::Ret::Int, true, "Release", ""},
    Unsettled(), Unsettled(), Unsettled(), Unsettled(), Unsettled(), Unsettled(), Unsettled(), Unsettled(),
    Unsettled(), Unsettled(), Unsettled(), Unsettled(), Unsettled(), Unsettled(),
    {2, drawfx::Ret::Int, true, "SetPaused", "bb"},
};
inline constexpr drawfx::Iface kToolbar{"cITSMainToolbar", 18, kToolbarSlots};

// The button's window: cIGZWin with slot 99 (SetUserData, takes a pointer) declared locally.
struct BtnWinSlots {
    drawfx::Slot s[173];
    constexpr BtnWinSlots() : s() {
        for (int i = 0; i < 173; ++i) s[i] = fx_slots::kcIGZWinSlots[i];
        s[99] = {1, drawfx::Ret::Int, true, "SetUserData", "a"};
    }
};
inline constexpr BtnWinSlots kBtnWinSlots;
inline constexpr drawfx::Iface kBtnWinIface{"cIGZWin", 173, kBtnWinSlots.s, false, fx_slots::kDeclare};

drawfx::Fake gScript;
drawfx::Fake gWin[kWindows];
drawfx::Fake gScriptParent; // the window the pieces start in
drawfx::Fake gParent;       // the window the indicator is attached to
drawfx::Fake gBtn;          // the first window's button face
drawfx::Fake gBtnWin;       // the button's window
drawfx::Fake gToolbar;

int32_t gArea[4];
bool gLoadFails;
uint32_t gPresent; // bit i: window i is in the script
bool gToolbarOn;
uint32_t gHandler; // the handler the button window was given as user data (raw, 0 when none)

// A window's geometry lives in its fake's words: left, top, width, height, has-a-parent.
uint32_t OnGetWidth(drawfx::Fake &self, const uint32_t *) { return self.value[2]; }
uint32_t OnGetHeight(drawfx::Fake &self, const uint32_t *) { return self.value[3]; }
uint32_t OnGetLeft(drawfx::Fake &self, const uint32_t *) { return self.value[0]; }
uint32_t OnGetTop(drawfx::Fake &self, const uint32_t *) { return self.value[1]; }
uint32_t OnGetRight(drawfx::Fake &self, const uint32_t *) { return self.value[0] + self.value[2]; }
uint32_t OnGetBottom(drawfx::Fake &self, const uint32_t *) { return self.value[1] + self.value[3]; }
uint32_t OnSetWidth(drawfx::Fake &self, const uint32_t *args) { self.value[2] = args[0]; return 0; }
uint32_t OnSetHeight(drawfx::Fake &self, const uint32_t *args) { self.value[3] = args[0]; return 0; }
uint32_t OnMoveTo(drawfx::Fake &self, const uint32_t *args)
{
    self.value[0] = args[0];
    self.value[1] = args[1];
    return 0;
}
uint32_t OnGetParent(drawfx::Fake &self, const uint32_t *) { return self.value[4] ? uint32_t(uintptr_t(&gScriptParent)) : 0; }
uint32_t OnFindWindow(drawfx::Fake &, const uint32_t *args)
{
    const uint32_t index = args[0] - cTSUIPauseIndicator::kFirstWindowId;
    if (index >= uint32_t(kWindows) || !(gPresent >> index & 1)) return 0;
    return uint32_t(uintptr_t(&gWin[index]));
}
uint32_t OnSetUserData(drawfx::Fake &, const uint32_t *args)
{
    gHandler = args[0];
    // The handler's address is the allocator's choice: note only whether one was given.
    drawfx::Note("user data given", uint32_t(args[0] != 0));
    return 0;
}

bool __cdecl StandLoadUIScript(uint32_t instance, cIGZUnknown *scriptArg, cIGZWinProc *proc,
                               cIGZScriptableControlSet **out, bool screenSized)
{
    drawfx::Note("load ui script",
                 {instance, uint32_t(uintptr_t(scriptArg)), uint32_t(uintptr_t(proc)), uint32_t(screenSized)});
    if (gLoadFails) return false;
    if (out) {
        *out = reinterpret_cast<cIGZScriptableControlSet *>(&gScript);
        reinterpret_cast<cIGZUnknown *>(&gScript)->AddRef();
    }
    return true;
}

void *__cdecl StandToolbar() { return gToolbarOn ? static_cast<void *>(&gToolbar) : nullptr; }

// cGZWin's constructor and destructor reduced to what the handler needs: a zeroed object of its own vtable.
void __fastcall StandGZWinCtor(void *self, void *)
{
    std::memset(static_cast<uint8_t *>(self) + 4, 0, 0xf4);
}
void __fastcall StandGZWinDtor(void *, void *) {}

void BuildWorld(std::mt19937 &rng)
{
    gScript.Reset<kScript>(0x9a0);
    gScript.On(7, OnFindWindow);
    gScriptParent.Reset<fx_slots::cIGZWin>(0x9a1);
    gParent.Reset<fx_slots::cIGZWin>(0x9a2);
    gParent.Returns(56, gArea);
    gBtnWin.Reset<kBtnWinIface>(0x9a3);
    gBtnWin.On(99, OnSetUserData);
    gBtn.Reset<fx_slots::cIGZWinBtn>(0x9a4);
    gBtn.Returns(3, &gBtnWin);
    gToolbar.Reset<kToolbar>(0x9a5);
    for (int i = 0; i < kWindows; ++i) {
        gWin[i].Reset<fx_slots::cIGZWin>(0x9b0 + i);
        gWin[i].On(49, OnGetWidth);
        gWin[i].On(50, OnGetHeight);
        gWin[i].On(51, OnGetLeft);
        gWin[i].On(52, OnGetTop);
        gWin[i].On(53, OnGetRight);
        gWin[i].On(54, OnGetBottom);
        gWin[i].On(60, OnSetWidth);
        gWin[i].On(61, OnSetHeight);
        gWin[i].On(66, OnMoveTo);
        gWin[i].On(11, OnGetParent);
        gWin[i].value[0] = rng() % 50;
        gWin[i].value[1] = rng() % 50;
        gWin[i].value[2] = 4 + rng() % 40;
        gWin[i].value[3] = 4 + rng() % 40;
        gWin[i].value[4] = rng() % 5 != 0;
    }
    gWin[0].AddFace(cIGZWinBtn::kIID, gBtn);
    gPresent = rng() % 4 == 0 ? rng() & 0xffu : 0xffu;
    gLoadFails = rng() % 8 == 0;
    gToolbarOn = rng() % 4 != 0;
    gHandler = 0;
    // InsertChild, RemoveChild: the indicator discards the answer, so either one must do.
    gScriptParent.Returns(20, rng() % 2);
    for (unsigned slot : {19u, 20u}) gParent.Returns(slot, rng() % 2);
}

void NoteWorld()
{
    for (int i = 0; i < kWindows; ++i)
        drawfx::Note("window", {gWin[i].value[0], gWin[i].value[1], gWin[i].value[2], gWin[i].value[3],
                                uint32_t(gWin[i].refs)});
    drawfx::Note("refs", {uint32_t(gScript.refs), uint32_t(gScriptParent.refs), uint32_t(gParent.refs),
                          uint32_t(gBtn.refs), uint32_t(gBtnWin.refs), uint32_t(gToolbar.refs)});
}

void NoteIndicator(cTSUIPauseIndicator *indicator)
{
    const auto *raw = reinterpret_cast<const uint8_t *>(indicator);
    auto word = [&](unsigned at) { return *reinterpret_cast<const uint32_t *>(raw + at); };
    drawfx::Note("indicator", {drawfx::Norm(word(0x04)), drawfx::Norm(word(0x08)), drawfx::Norm(word(0x0c)),
                               drawfx::Norm(word(0x10)), drawfx::Norm(word(0x14)), drawfx::Norm(word(0x18)),
                               drawfx::Norm(word(0x1c)), drawfx::Norm(word(0x20)), drawfx::Norm(word(0x24)), word(0x28),
                               word(0x2c), raw[0x30], word(0x34) != 0, drawfx::Norm(word(0x38))});
}

void *GameMemory(difftest::Context &ctx, size_t size) { return ctx.Original<GameNew>(0x824632)(size); }

} // namespace

DIFF_TEST(TSUIPauseIndicator, 0x774b40)
{
    svcfx::AllocatorScope allocator;
    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&PAUSEFX_GZWinCtor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&PAUSEFX_GZWinDtor), &StandGZWinDtor};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadUIScript};
    shape::StandIn toolbar{0x20de51, &GetCachedSingletonB, &StandToolbar};
    const uint32_t commands[] = {cTSUIPauseButtonHandler::kUnpauseCommand, 0, 1, 0x287259f7, 0xffffffff};
    uint32_t attached[2] = {};
    for (uint32_t seed : fuzz::Seeds(1500)) {
        auto side = [&](bool ours) {
            std::mt19937 rng(seed);
            return drawfx::Side([&] { BuildWorld(rng); }, [&] {
                void *const memory = ours ? ::operator new(cTSUIPauseIndicator::kSize) : GameMemory(ctx, 0x3c);
                std::memset(memory, 0, cTSUIPauseIndicator::kSize);
                auto *const indicator = reinterpret_cast<cTSUIPauseIndicator *>(
                    ours ? static_cast<void *>(cTSUIPauseIndicatorAdapters::Construct(memory))
                         : ctx.Original<Ctor>(0x774b40)(memory));
                drawfx::AddRange(indicator, cTSUIPauseIndicator::kSize, kTag);
                cITSUIPauseIndicator *const api = indicator;
                NoteIndicator(indicator);
                drawfx::Note("hold", api->AddRef());
                const int steps = 3 + int(rng() % 22);
                for (int step = 0; step < steps; ++step) {
                    switch (rng() % 11) {
                    case 0:
                    case 1:
                        drawfx::Note("load", api->Load());
                        break;
                    case 2:
                    case 3: {
                        for (int32_t &edge : gArea) edge = int32_t(rng() % 400);
                        if (rng() % 3 != 0) {
                            gArea[2] += gArea[0];
                            gArea[3] += gArea[1];
                        }
                        const bool yes = api->Attach(rng() % 8 == 0 ? nullptr : reinterpret_cast<cIGZWin *>(&gParent));
                        attached[ours] += yes;
                        drawfx::Note("attach", yes);
                        break;
                    }
                    case 4:
                        drawfx::Note("detach", api->Detach());
                        break;
                    case 5:
                        drawfx::Note("visible", api->SetVisible(rng() % 2 != 0));
                        break;
                    case 6: {
                        int32_t area[4];
                        for (int32_t &edge : area) edge = int32_t(rng() % 300);
                        if (rng() % 3 != 0) {
                            area[2] += area[0];
                            area[3] += area[1];
                        }
                        drawfx::Note("layout", api->Layout(area));
                        break;
                    }
                    case 7:
                        api->SetState(rng() % 4);
                        break;
                    case 8:
                        drawfx::Note("shutdown", api->Shutdown());
                        gHandler = 0; // the handler is freed
                        break;
                    case 9: {
                        const uint32_t iids[] = {1, cITSUIPauseIndicator::kIid, 0, 0xdeadbeef, 0xcc365db6};
                        void *out = reinterpret_cast<void *>(uintptr_t(0xc7000000));
                        const bool yes = api->QueryInterface(iids[rng() % 5], &out);
                        drawfx::Note("qi", {yes ? 1u : 0u, drawfx::Norm(drawfx::P(out))});
                        if (yes) api->Release();
                        break;
                    }
                    default:
                        if (gHandler) {
                            auto *const handler = reinterpret_cast<cTSUIPauseButtonHandler *>(uintptr_t(gHandler));
                            drawfx::Note("command", handler->OnCommand(commands[rng() % 5], uint32_t(rng())));
                        } else {
                            drawfx::Note("add ref", api->AddRef());
                            drawfx::Note("release", api->Release());
                        }
                        break;
                    }
                    NoteWorld();
                    NoteIndicator(indicator);
                }
                drawfx::Note("add ref", api->AddRef());
                drawfx::Note("release", api->Release());
                difftest::FreeRecorder rec;
                drawfx::Note("last", api->Release());
                rec.Stop();
                size_t sizes[8];
                const size_t n = rec.SortedSizes(sizes, 8);
                drawfx::Note("frees", uint32_t(n));
                for (size_t i = 0; i < n; ++i) drawfx::Note("freed", uint32_t(sizes[i]));
                NoteWorld();
            });
        };
        auto a = side(false);
        auto b = side(true);
        if (!drawfx::Same(ctx, a.first, b.first, "pause indicator", seed, a.second.empty() ? b.second : a.second)) return;
    }
    fuzz::RequireBothRan(ctx, "Attach on a loaded indicator", attached[0], attached[1]);
}
