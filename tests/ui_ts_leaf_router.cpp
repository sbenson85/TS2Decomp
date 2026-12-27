// Differential tests for cTSUIKeyboardAndMouseRouter (src/ui/cTSUIKeyboardAndMouseRouter.*, standalone shape): the
// constructor 0x741818 (the hooked entry), QueryInterface 0x743f38, AddRef / Release through the +8 face, FilterMessage
// 0x742b78 and the destructor 0x741896 behind the deleting slot 0x7418ef.
//
// The original side is the original constructor on game memory, ours the hooked adapter's object; both are driven by
// the same script through their own vtables. The target (the object's +0xc field) and the window's user data are
// fakes logging every DoMessage with the message's words; the window is a cIGZWin fake answering GetID and GetUserData.
#include "difftest.h"
#include "drawfx_core.h"
#include "free_recorder.h"
#include "fx_slots.h"
#include "ifaces/cIGZWin.h"
#include "ts_services_fixture.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cIGZWinMessageFilter.h"
#include "gz/cIGZWin.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>

namespace {

template <class T, size_t Off> const void *OwnVTable()
{
    static const T probe{};
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + Off, sizeof(vt));
    return vt;
}

const vtpair::Entry kVtPairs[] = {
    {"cTSUIKeyboardAndMouseRouter", cTSUIKeyboardAndMouseRouter::kRefCountVTable,
     &OwnVTable<cTSUIKeyboardAndMouseRouter, 0>},
    {"cTSUIKeyboardAndMouseRouter+8", cTSUIKeyboardAndMouseRouter::kFilterVTable,
     &OwnVTable<cTSUIKeyboardAndMouseRouter, 8>},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kTag = 0x7e200000;

using GameNew = void *(__cdecl *)(size_t);
using Ctor = void *(__fastcall *)(void *);

inline constexpr drawfx::Slot kTargetSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ui"},
    {0, drawfx::Ret::Int, true, "AddRef", ""},
    {0, drawfx::Ret::Int, true, "Release", ""},
    {1, drawfx::Ret::Int, true, "DoMessage", "W4"},
};
inline constexpr drawfx::Iface kTarget{"cIGZMessageTarget", 4, kTargetSlots};

drawfx::Fake gTarget;   // the object's target (key messages)
drawfx::Fake gUserData; // the window's user data (mouse messages)
drawfx::Fake gWin;
uint32_t gTargetAnswer;

uint32_t OnDoMessage(drawfx::Fake &, const uint32_t *) { return gTargetAnswer; }

void *GameMemory(difftest::Context &ctx, size_t size) { return ctx.Original<GameNew>(0x824632)(size); }

void NoteRouter(const char *label, cTSUIKeyboardAndMouseRouter *router)
{
    const auto *raw = reinterpret_cast<const uint8_t *>(router);
    auto word = [&](unsigned at) { return *reinterpret_cast<const uint32_t *>(raw + at); };
    drawfx::Note(label, {word(4), drawfx::Norm(word(0xc))});
}

} // namespace

DIFF_TEST(TSUIKeyboardAndMouseRouter, 0x741818)
{
    svcfx::AllocatorScope allocator;
    const uint32_t kinds[] = {WindowMessage::kKeyDown, WindowMessage::kKeyUp, WindowMessage::kMouseEnter,
                              WindowMessage::kMouseExit, WindowMessage::kCommand, 0, 0x16, 0xffffffff};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        auto side = [&](bool ours) {
            std::mt19937 rng(seed);
            return drawfx::Side(
                [&] {
                    gTarget.Reset<kTarget>(0x950);
                    gTarget.On(3, OnDoMessage);
                    gUserData.Reset<kTarget>(0x951);
                    gUserData.On(3, OnDoMessage);
                    gWin.Reset<fx_slots::cIGZWin>(0x952);
                    gTargetAnswer = 0;
                },
                [&] {
                    void *const memory = ours ? ::operator new(0x10) : GameMemory(ctx, 0x10);
                    std::memset(memory, 0, 0x10);
                    auto *router = reinterpret_cast<cTSUIKeyboardAndMouseRouter *>(
                        ours ? static_cast<void *>(cTSUIKeyboardAndMouseRouterAdapters::Construct(memory))
                             : ctx.Original<Ctor>(0x741818)(memory));
                    drawfx::AddRange(router, 0x10, kTag);
                    NoteRouter("built", router);
                    // The game's panels store the target straight in the field.
                    router->mTarget = reinterpret_cast<cIGZMessageTarget *>(&gTarget);
                    NoteRouter("target set", router);
                    // The filter face, as the panels hold it.
                    auto *const filter = reinterpret_cast<cIGZWinMessageFilter *>(reinterpret_cast<uint8_t *>(router) + 8);
                    drawfx::Note("hold", filter->AddRef());
                    const int steps = 2 + int(rng() % 14);
                    for (int step = 0; step < steps; ++step) {
                        const unsigned pick = rng() % 10;
                        if (pick == 0) {
                            const uint32_t iids[] = {1, cIGZWinMessageFilter::kIid, 0, 0x834c471e, 0xc6ae7086};
                            void *out = reinterpret_cast<void *>(uintptr_t(0xc7000000));
                            const bool yes = filter->QueryInterface(iids[rng() % 5], &out);
                            drawfx::Note("qi", {yes ? 1u : 0u, drawfx::Norm(drawfx::P(out))});
                            if (yes) filter->Release();
                            continue;
                        }
                        if (pick == 1) {
                            drawfx::Note("add ref", filter->AddRef());
                            drawfx::Note("release", filter->Release());
                            continue;
                        }
                        WindowMessage message;
                        message.id = kinds[rng() % 8];
                        message.param1 = int32_t(rng() % 4 ? rng() % 0x200 : rng());
                        message.param2 = int32_t(rng() % 3 ? rng() % 0x80 : rng());
                        message.param3 = rng() % 5;
                        const WindowMessage before = message;
                        gTargetAnswer = rng() % 3 == 0 ? 0 : (rng() % 2 ? 1u : 0x100u);
                        gWin.Returns(78, uint32_t(rng() % 4 ? rng() % 0x1000 : rng()));
                        gWin.Returns(100, &gUserData);
                        const bool consumed =
                            filter->FilterMessage(reinterpret_cast<ifaces::cIGZWin *>(&gWin), &message);
                        drawfx::Note("filter", {consumed ? 1u : 0u, std::memcmp(&before, &message, sizeof(message)) == 0});
                        NoteRouter("router", router);
                    }
                    drawfx::Note("add ref", filter->AddRef());
                    drawfx::Note("release", filter->Release());
                    difftest::FreeRecorder rec;
                    drawfx::Note("last", filter->Release());
                    rec.Stop();
                    size_t sizes[8];
                    const size_t n = rec.SortedSizes(sizes, 8);
                    drawfx::Note("frees", uint32_t(n));
                    for (size_t i = 0; i < n; ++i) drawfx::Note("freed", uint32_t(sizes[i]));
                });
        };
        auto a = side(false);
        auto b = side(true);
        if (!drawfx::Same(ctx, a.first, b.first, "router", seed, a.second.empty() ? b.second : a.second)) return;
    }
}
