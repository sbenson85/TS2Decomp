// Differential tests for cGZWinDlg (src/ui/cGZWinDlg.h, src/ui/cGZWinDlg.size.cpp) against the original image.
// Covers:
//   0x952858 (ctor), 0x970dbd (dtor), 0x95292b (deleting dtor vf170),
//   0x970e4c (QueryInterface) + 0x95339e (+248 adjustor thunk),
//   0x970dfd (OnKeyDown vf151), 0x970ddd (EndDialog vf248_3),
//   and folded overrides slot 150 (OnKeyChar, 0x148260) and slot 152 (OnKeyUp, 0x1477b0).
#include "difftest.h"
#include "code_patch.h"
#include "drawfx.h"
#include "game/game.h"
#include "ui/cGZWinDlg.h"
#include "vt_pairs.h"

#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr uint32_t kMgrCell = 0x10f51ac;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kBlockTag = 0x7d000000;

alignas(16) uint8_t gBlock[sizeof(cGZWinDlg)];
Fake gWm, gKeyboard, gChild, gOwner;
cGZWinDlg *gDestroyTarget = nullptr;

uint32_t Wm_SendWinMessageStruct(Fake &f, const uint32_t *a)
{
    if (a[1]) {
        const auto *m = reinterpret_cast<const WindowMessage *>(uintptr_t(a[1]));
        drawfx::Note("winMsg.id", m->id);
        drawfx::Note("winMsg.a", m->param1);
        drawfx::Note("winMsg.b", m->param2);
        drawfx::Note("winMsg.c", m->param3);
    }
    return f.value[0] & 1u;
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct GameHeap {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
};

class Services {
public:
    Services()
    {
        cells_.Set(kMgrCell, 0u);
        cells_.Set(kFrameworkCell, 0u);
        gCells = &cells_;
    }
    ~Services() { gCells = nullptr; }

    static drawfx::Cells *gCells;

private:
    drawfx::Cells cells_;
};
drawfx::Cells *Services::gCells = nullptr;

constexpr Slot kCountedSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
};
constexpr Iface kCounted{"Counted", 3, kCountedSlots};

void SetupWorld(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 17);
    for (uint8_t &b : gBlock) b = static_cast<uint8_t>(rng());
    gWm.Reset<fx_slots::cIGZWinMgr>(10);
    gKeyboard.Reset<kCounted>(11);
    gChild.Reset<fx_slots::cIGZWin>(12);
    gOwner.Reset<kCounted>(13);
    drawfx::AddRange(gBlock, sizeof(cGZWinDlg), kBlockTag);
    gWm.Returns(39, P(&gKeyboard));
    gWm.Returns(18, 1u);
    gWm.Returns(22, 1u);
    gWm.Returns(38, 0u);
    gWm.Returns(7, rng() & 1u);
    gWm.Returns(10, rng() & 1u);
    gWm.value[0] = rng();
    gWm.On(11, Wm_SendWinMessageStruct);
    Services::gCells->Set(kMgrCell, (rng() % 5 != 0) ? P(&gWm) : 0u);
    Services::gCells->Set(kFrameworkCell, 0u);
}

template <typename Fn> Fn VSlot(void *face, size_t slot)
{
    return (*static_cast<Fn *const *>(face))[slot];
}

void *BuildDlg(difftest::Context &ctx, void *memory, bool ours)
{
    if (ours) return ::new (memory) cGZWinDlg();
    return ctx.Original<void *(__thiscall *)(void *)>(0x952858)(memory);
}

} // namespace

// 0x952858, 0x970dbd, 0x95292b, 0x970e4c, 0x95339e, folded slots 150 (0x148260) & 152 (0x1477b0).
DIFF_TEST(cGZWinDlg_LifecycleAndQI, 0x952858)
{
    Services services;
    GameHeap heap;
    using QIFn = bool(__thiscall *)(void *, uint32_t, void **);
    using AddRefFn = uint32_t(__thiscall *)(void *);
    using KeyCharFn = bool(__thiscall *)(void *, uint32_t);
    using KeyUpFn = bool(__thiscall *)(void *, uint32_t, uint32_t);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);

    const uint32_t iids[] = {
        1u,           // cIGZUnknown
        0x22ba0121u,  // cIGZWin
        0xe98b2f57u,  // cIGZMessageTarget
        cIGZWinDlg::kIID,
        0x12345678u,
        0u,
    };

    for (uint32_t seed = 0; seed < 120; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(seed); },
                                    [&] {
                                        std::mt19937 rng(seed * 3571u + 5);
                                        const uint32_t flags = seed % 2;
                                        void *memory = gBlock;
                                        if (flags & 1) {
                                            memory = ::operator new(sizeof(cGZWinDlg));
                                            drawfx::AddRange(memory, sizeof(cGZWinDlg), kBlockTag + 0x10000);
                                        }
                                        void *const obj = BuildDlg(ctx, memory, side == 1);
                                        void *const dlgFace = static_cast<uint8_t *>(obj) + 0xf8;
                                        drawfx::Note("ctor is this", obj == memory);
                                        drawfx::Note("vt0 ok", vtpair::IsTableOf(*static_cast<uint32_t *>(obj),
                                                                                 side == 1 ? vtpair::Side::Ours
                                                                                           : vtpair::Side::Original,
                                                                                 cGZWinDlg::kVTable));
                                        drawfx::Note("vt248 ok", vtpair::IsTableOf(*static_cast<uint32_t *>(dlgFace),
                                                                                   side == 1 ? vtpair::Side::Ours
                                                                                             : vtpair::Side::Original,
                                                                                   cGZWinDlg::kDlgVTable));

                                        // QueryInterface on both +0 (0x970e4c) and +248 (0x95339e).
                                        for (int faceIdx = 0; faceIdx < 2; ++faceIdx) {
                                            void *const face = faceIdx == 0 ? obj : dlgFace;
                                            for (uint32_t iid : iids) {
                                                void *outPtr = reinterpret_cast<void *>(0xdeadbeefu);
                                                const bool ok = VSlot<QIFn>(face, 0)(face, iid, &outPtr);
                                                drawfx::Note("qi ok", ok);
                                                if (ok) {
                                                    const ptrdiff_t diff = static_cast<uint8_t *>(outPtr) -
                                                                           static_cast<uint8_t *>(obj);
                                                    drawfx::Note("qi off", static_cast<uint32_t>(diff));
                                                } else {
                                                    drawfx::Note("qi untouched",
                                                                 outPtr == reinterpret_cast<void *>(0xdeadbeefu));
                                                }
                                            }
                                        }
                                        drawfx::Note("addref", VSlot<AddRefFn>(obj, 1)(obj));

                                        // Folded overrides: slot 150 (OnKeyChar) and slot 152 (OnKeyUp).
                                        drawfx::Note("onKeyChar", VSlot<KeyCharFn>(obj, 150)(obj, rng()));
                                        drawfx::Note("onKeyUp", VSlot<KeyUpFn>(obj, 152)(obj, rng(), rng()));

                                        // Attach an owner and a child so ~cGZWinDlg's Teardown() (releases owner)
                                        // is observably ordered BEFORE ~cGZWin's DestroyChildren() (destroys child).
                                        auto *const dlgObj = static_cast<cGZWinDlg *>(obj);
                                        if (dlgObj->mWinMgr) {
                                            dlgObj->mFlags = (dlgObj->mFlags & ~cGZWin::kFlagVisible) | cGZWin::kFlagActivated;
                                            dlgObj->mOwner = reinterpret_cast<cIGZUnknown *>(&gOwner);
                                            gOwner.refs = 1;
                                            gDestroyTarget = dlgObj;
                                            dlgObj->mChildren->windows.push_back(
                                                reinterpret_cast<ifaces::cIGZWin *>(&gChild));
                                            gWm.On(21, [](Fake &, const uint32_t *) -> uint32_t {
                                                drawfx::Note("ownerRefsAtDestroyChild",
                                                             static_cast<uint32_t>(gOwner.refs));
                                                if (gDestroyTarget && gDestroyTarget->mChildren)
                                                    gDestroyTarget->mChildren->windows.clear();
                                                return 1u;
                                            });
                                        }

                                        // Deleting destructor (slot 170, 0x95292b -> dtor 0x970dbd).
                                        void *const delRet = VSlot<DelDtorFn>(obj, 170)(obj, flags);
                                        drawfx::Note("del is this", delRet == obj);
                                    });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinDlg_LifecycleAndQI", seed, errors)) break;
    }
}

// 0x970dfd (OnKeyDown, slot 151) and 0x970ddd (EndDialog, +248 slot 3).
DIFF_TEST(cGZWinDlg_OnKeyDownAndEndDialog, 0x970dfd)
{
    Services services;
    GameHeap heap;
    using KeyDownFn = bool(__thiscall *)(void *, uint32_t, uint32_t);
    using EndDlgFn = bool(__thiscall *)(void *, uint32_t);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);

    for (uint32_t seed = 0; seed < 200; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    SetupWorld(seed);
                    Services::gCells->Set(kMgrCell, P(&gWm));
                },
                [&] {
                    std::mt19937 rng(seed * 5381u + 9);
                    void *const obj = BuildDlg(ctx, gBlock, side == 1);
                    auto *const dlg = static_cast<cGZWinDlg *>(obj);

                    const uint32_t key = rng() & 0xffffu;
                    const uint32_t mods = rng() & 0xffffu;
                    // Use a real cGZWin child with a message hook so HasKey runs directly and the sent
                    // WindowMessage (id, key, mods, 0) is logged when SendWindowMessage dispatches to it.
                    struct KeyLogChild : cGZWin {
                        bool DoMessage(cGZMessage *m) override
                        {
                            const auto *wm = reinterpret_cast<const WindowMessage *>(m);
                            drawfx::Note("childMsg.id", wm->id);
                            drawfx::Note("childMsg.p1", wm->param1);
                            drawfx::Note("childMsg.p2", wm->param2);
                            drawfx::Note("childMsg.p3", wm->param3);
                            return true;
                        }
                    };
                    KeyLogChild childWin;
                    childWin.mKey = (rng() % 3 != 0) ? childWin.PackKey(key, mods) : (childWin.PackKey(key, mods) ^ 1u);
                    if (rng() % 4 != 0) {
                        dlg->mChildren->windows.push_back(As<ifaces::cIGZWin>(static_cast<cIGZWin *>(&childWin)));
                    }

                    const bool handled = VSlot<KeyDownFn>(obj, 151)(obj, key, mods);
                    drawfx::Note("onKeyDown", handled);

                    void *const dlgFace = static_cast<uint8_t *>(obj) + 0xf8;
                    const uint32_t resultCode = rng();
                    const bool ended = VSlot<EndDlgFn>(dlgFace, 3)(dlgFace, resultCode);
                    drawfx::Note("endDialog", ended);

                    dlg->mChildren->windows.clear();
                    VSlot<DelDtorFn>(obj, 170)(obj, 0);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinDlg_OnKeyDownAndEndDialog", seed, errors)) break;
    }
}
