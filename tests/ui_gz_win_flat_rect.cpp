// Differential tests for cGZWinFlatRect (src/ui/cGZWinFlatRect.h, src/ui/cGZWinFlatRect.size.cpp).
//
// Tests Original vs Ours (CreateAndLifecycle) and all three sides Original/Ours/Hooked (ColorsAndStyle, MessageDrawFit):
//   CreateAndLifecycle: 0x92f793 (Create), 0x93a3f9 (ctor), 0x93a436 (dtor), 0x93a456 (deleting dtor),
//     0x93a7f2 (QueryInterface) + 0x62a59d (+0xf8 thunk), +0xf8 GetWindow (0x5b8509) and bg colour thunks.
//   ColorsAndStyle: 0x93a8fd (SetNativeBorderColor), 0x93a829 (SetBorderColor), 0x93a857 (SetColor),
//     0x93a6d2 (GetColor), 0x93aa2d (SetStyle), 0x93a7e8 (GetStyle), 0x93a7db (IsStyleSet),
//     0x93a939 (SetNativeBorderColors), 0x93a749 (GetNativeBorderColors).
//   MessageDrawFit: 0x93a51c (DoMessage), 0x93a56e (Draw), 0x93a478 (FitToArea), 0x93ab40 (SetFitMode),
//     0x93a7ed (GetFitMode).
#include "difftest.h"
#include "code_patch.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cRZCursor.h"
#include "hooked_table.h"
#include "rz/MiscHelpersB.h"
#include "ui/cGZWinFlatRect.h"
#include "vt_pairs.h"

#include <cstdint>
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
constexpr uint32_t kCtrlMgrCell = 0x10f51b0;
constexpr uint32_t kGfxCell = 0x10f51a4;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kBlockTag = 0x7d000000;
constexpr uint32_t kSentinel = 0xcdcdcdcd;
constexpr size_t kWindowSlots = 173;
constexpr size_t kFlatRectSlots = 20;

alignas(16) uint8_t gBlock[sizeof(cGZWinFlatRect)];
cGZWinFlatRect *gObject = nullptr;
std::mt19937 gAnswers;

constexpr Slot kCountedSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "uu"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
};
constexpr Iface kCounted{"Counted", 3, kCountedSlots};

constexpr Slot kCtrlMgrSlots[] = {
    {2, Ret::Int, false, "", ""},  // 0
    {0, Ret::Int, false, "", ""},  // 1
    {0, Ret::Int, false, "", ""},  // 2
    {0, Ret::Int, false, "", ""},  // 3
    {0, Ret::Int, false, "", ""},  // 4
    {1, Ret::Int, false, "", ""},  // 5
    {2, Ret::Int, false, "", ""},  // 6
    {1, Ret::Int, false, "", ""},  // 7
    {2, Ret::Int, false, "", ""},  // 8
    {5, Ret::Int, false, "", ""},  // 9
    {6, Ret::Int, false, "", ""},  // 10
    {5, Ret::Int, false, "", ""},  // 11
    {5, Ret::Int, false, "", ""},  // 12
    {2, Ret::Int, false, "", ""},  // 13
    {3, Ret::Int, false, "", ""},  // 14
    {3, Ret::Int, false, "", ""},  // 15
    {5, Ret::Int, false, "", ""},  // 16
    {5, Ret::Int, false, "", ""},  // 17
    {6, Ret::Int, false, "", ""},  // 18
    {2, Ret::Int, false, "", ""},  // 19
    {5, Ret::Int, false, "", ""},  // 20
    {5, Ret::Int, false, "", ""},  // 21
    {5, Ret::Int, false, "", ""},  // 22
    {5, Ret::Int, false, "", ""},  // 23
    {1, Ret::Int, false, "", ""},  // 24
    {1, Ret::Int, false, "", ""},  // 25
    {3, Ret::Int, false, "", ""},  // 26
    {1, Ret::Int, false, "", ""},  // 27
    {0, Ret::Int, false, "", ""},  // 28
    {1, Ret::Int, false, "", ""},  // 29
    {2, Ret::Int, false, "", ""},  // 30
    {4, Ret::Int, true, "GetColorRGB", "uaaa"}, // 31
};
constexpr Iface kCtrlMgrIface{"cIGZWinCtrlMgr", 32, kCtrlMgrSlots};

constexpr Slot kGfxSlots[] = {
    {2, Ret::Int, false, "", ""},  // 0
    {0, Ret::Int, false, "", ""},  // 1
    {0, Ret::Int, false, "", ""},  // 2
    {1, Ret::Int, false, "", ""},  // 3
    {2, Ret::Int, false, "", ""},  // 4
    {0, Ret::Int, false, "", ""},  // 5
    {1, Ret::Int, false, "", ""},  // 6
    {0, Ret::Int, false, "", ""},  // 7
    {0, Ret::Int, false, "", ""},  // 8
    {1, Ret::Int, false, "", ""},  // 9
    {1, Ret::Int, false, "", ""},  // 10
    {1, Ret::Int, false, "", ""},  // 11
    {0, Ret::Int, false, "", ""},  // 12
    {0, Ret::Int, false, "", ""},  // 13
    {0, Ret::Int, false, "", ""},  // 14
    {2, Ret::Int, false, "", ""},  // 15
    {1, Ret::Int, false, "", ""},  // 16
    {0, Ret::Int, false, "", ""},  // 17
    {0, Ret::Int, false, "", ""},  // 18
    {0, Ret::Int, false, "", ""},  // 19
    {0, Ret::Int, false, "", ""},  // 20
    {2, Ret::Int, false, "", ""},  // 21
    {1, Ret::Int, false, "", ""},  // 22
    {1, Ret::Int, false, "", ""},  // 23
    {2, Ret::Int, false, "", ""},  // 24
    {0, Ret::Int, false, "", ""},  // 25
    {2, Ret::Int, false, "", ""},  // 26
    {0, Ret::Int, false, "", ""},  // 27
    {3, Ret::Int, false, "", ""},  // 28
    {2, Ret::Int, false, "", ""},  // 29
    {1, Ret::Int, false, "", ""},  // 30
    {3, Ret::Int, false, "", ""},  // 31
    {0, Ret::Int, false, "", ""},  // 32
    {2, Ret::Int, false, "", ""},  // 33
    {3, Ret::Int, true, "ConvertRGBToNative", "bbb"},   // 34
    {4, Ret::Int, false, "", ""},                        // 35
    {4, Ret::Int, true, "ConvertNativeToRGB", "uaaa"},  // 36
};
constexpr Iface kGfxIface{"cIGZGraphicSystem", 37, kGfxSlots};

Fake gWm, gKeyboard, gParent, gDrawCtx, gCtrlMgr, gGfx;
int32_t gParentRect[4] = {0, 0, 200, 100};

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct GameHeap {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
};

struct Services {
    Services()
    {
        cells.Set(kMgrCell, 0u);
        cells.Set(kCtrlMgrCell, 0u);
        cells.Set(kGfxCell, 0u);
        cells.Set(kFrameworkCell, 0u);
        gCells = &cells;
    }
    ~Services() { gCells = nullptr; }

    static drawfx::Cells *gCells;
    drawfx::Cells cells;
};
drawfx::Cells *Services::gCells = nullptr;

enum class Who { Original, Ours, Hooked };

template <typename R, typename... Args> R Call(void *face, size_t slot, Args... args)
{
    using Fn = R(__thiscall *)(void *, Args...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}

void *FlatRectFace(void *obj) { return static_cast<uint8_t *>(obj) + 0xf8; }
uint32_t &TableWord(void *obj, bool flatFace) { return static_cast<uint32_t *>(obj)[flatFace ? 0xf8 / 4 : 0]; }

const hookedtable::HookedTable &HookedWindow()
{
    static const hookedtable::HookedTable table(cGZWinFlatRect::kVTable, kWindowSlots);
    return table;
}
const hookedtable::HookedTable &HookedFlatRect()
{
    static const hookedtable::HookedTable table(cGZWinFlatRect::kFlatRectVTable, kFlatRectSlots);
    return table;
}

void SetupWorld(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 19);
    gAnswers.seed(seed * 104729u + 3);
    for (uint8_t &b : gBlock) b = static_cast<uint8_t>(rng());

    gWm.Reset<fx_slots::cIGZWinMgr>(10);
    gKeyboard.Reset<kCounted>(15);
    gParent.Reset<fx_slots::cIGZWin>(11);
    gDrawCtx.Reset<fx_slots::cIGZDrawContext>(12);
    gCtrlMgr.Reset<kCtrlMgrIface>(13);
    gGfx.Reset<kGfxIface>(14);

    gWm.Returns(39, P(&gKeyboard));
    gWm.Returns(22, 1u);
    gParent.On(3, [](Fake &, const uint32_t *a) -> uint32_t {
        const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
        drawfx::Note("parentMsg", {w[0], w[1], w[2], w[3]});
        return gAnswers() & 1u;
    });
    gParent.On(55, [](Fake &, const uint32_t *a) -> uint32_t {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gParentRect, 16);
        return 0u;
    });
    gParent.Returns(56, P(gParentRect));
    gParent.On(58, [](Fake &, const uint32_t *a) -> uint32_t {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gParentRect, 16);
        return 0u;
    });
    gParent.Returns(59, P(gParentRect));
    gParent.Returns(112, P(gParentRect));
    gCtrlMgr.On(31, [](Fake &, const uint32_t *a) -> uint32_t {
        const uint32_t id = a[0];
        *reinterpret_cast<uint8_t *>(uintptr_t(a[1])) = static_cast<uint8_t>((id >> 16) ^ 0x33u);
        *reinterpret_cast<uint8_t *>(uintptr_t(a[2])) = static_cast<uint8_t>((id >> 8) ^ 0x55u);
        *reinterpret_cast<uint8_t *>(uintptr_t(a[3])) = static_cast<uint8_t>(id ^ 0x77u);
        return 0u;
    });
    gGfx.On(34, [](Fake &, const uint32_t *a) -> uint32_t {
        return 0x10000000u | ((a[0] & 0xffu) << 16) | ((a[1] & 0xffu) << 8) | (a[2] & 0xffu);
    });
    gGfx.On(36, [](Fake &, const uint32_t *a) -> uint32_t {
        const uint32_t n = a[0];
        *reinterpret_cast<uint8_t *>(uintptr_t(a[1])) = static_cast<uint8_t>((n >> 16) ^ 0x11u);
        *reinterpret_cast<uint8_t *>(uintptr_t(a[2])) = static_cast<uint8_t>((n >> 8) ^ 0x22u);
        *reinterpret_cast<uint8_t *>(uintptr_t(a[3])) = static_cast<uint8_t>(n ^ 0x44u);
        return 1u;
    });

    drawfx::AddRange(gBlock, sizeof(gBlock), kBlockTag);
    Services::gCells->Set(kMgrCell, P(&gWm));
    Services::gCells->Set(kCtrlMgrCell, P(&gCtrlMgr));
    Services::gCells->Set(kGfxCell, P(&gGfx));
    Services::gCells->Set(kFrameworkCell, 0u);
}

void NoteFlatRectState(const cGZWinFlatRect *obj)
{
    drawfx::Note("flatState", {obj->mFitMode, obj->mFlatRectStyle, obj->mBorderColors[0], obj->mBorderColors[1],
                               obj->mBorderColors[2], obj->mBorderColors[3], obj->mRefCount, obj->mFlags});
    drawfx::Note("area", {static_cast<uint32_t>(obj->mArea[0]), static_cast<uint32_t>(obj->mArea[1]),
                          static_cast<uint32_t>(obj->mArea[2]), static_cast<uint32_t>(obj->mArea[3])});
}

void *ConstructInBlock(difftest::Context &ctx, void *memory, Who who)
{
    if (who == Who::Ours) return ::new (memory) cGZWinFlatRect();
    return ctx.Original<void *(__thiscall *)(void *)>(0x93a3f9)(memory);
}

void InstallTables(void *memory, Who who)
{
    if (who == Who::Hooked) {
        TableWord(memory, false) = HookedWindow().Word();
        TableWord(memory, true) = HookedFlatRect().Word();
    }
}

void DestroyInBlock(void *obj)
{
    Call<void *>(obj, 170, 0u);
}

} // namespace

DIFF_TEST(cGZWinFlatRect_CreateAndLifecycle, 0x92f793)
{
    Services services;
    GameHeap heap;

    // 1. COM factory 0x92f793 + deleting destructor 0x93a456 (flags 0..3).
    for (uint32_t seed = 0; seed < 80; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(seed); }, [&] {
                const bool ours = side == 1;
                const vtpair::Side vtSide = ours ? vtpair::Side::Ours : vtpair::Side::Original;
                cGZWinFlatRect *obj = ours ? cGZWinFlatRect::Create()
                                           : ctx.Original<cGZWinFlatRect *(__cdecl *)()>(0x92f793)();
                drawfx::AddRange(obj, sizeof(cGZWinFlatRect), kBlockTag + 0x1000u);
                drawfx::Note("created", drawfx::Ptr(obj));
                drawfx::Note("vtables",
                             {vtpair::IsTableOf(TableWord(obj, false), vtSide, cGZWinFlatRect::kVTable),
                              vtpair::IsTableOf(TableWord(obj, true), vtSide, cGZWinFlatRect::kFlatRectVTable)});
                NoteFlatRectState(obj);

                // QueryInterface from both faces (+0 and +0xf8 thunk 0x62a59d) + GetWindow (+0xf8 slot 3).
                const uint32_t iids[] = {cIGZWinFlatRect::kIID, 0xa1070001u, 0x00000001u, 0xdeadbeefu};
                for (uint32_t iid : iids) {
                    for (int face = 0; face < 2; ++face) {
                        void *raw = reinterpret_cast<void *>(uintptr_t(kSentinel));
                        const bool ok = Call<bool>(face ? FlatRectFace(obj) : obj, 0, iid, &raw);
                        drawfx::Note("qi", {uint32_t(face), iid, ok,
                                            P(raw) == kSentinel ? kSentinel : drawfx::Ptr(raw), obj->mRefCount});
                    }
                }
                void *winPtr = Call<void *>(FlatRectFace(obj), 3);
                drawfx::Note("getWin", drawfx::Ptr(winPtr));

                // Background colour thunks (+0xf8 slots 4..7).
                Call<void>(FlatRectFace(obj), 5, uint8_t(seed * 7u), uint8_t(seed * 13u), uint8_t(seed * 29u));
                uint8_t r = 0xaa, g = 0xbb, b = 0xcc;
                Call<void>(FlatRectFace(obj), 7, &r, &g, &b);
                drawfx::Note("bgRgb", {r, g, b, obj->mBackgroundColor});

                // Deleting destructor with flags 0..3.
                const uint32_t flags = seed & 3u;
                shape::DeleteRecorder deletes;
                deletes.Begin();
                void *ret = Call<void *>(obj, 170, flags);
                deletes.End();
                const bool freed = deletes.Deleted(obj);
                deletes.Release();
                drawfx::Note("delDtor", {flags, drawfx::Ptr(ret), freed ? 1u : 0u});
                if (!freed) ::operator delete(obj);
            });
            logs[side] = std::move(out.first);
            for (auto &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinFlatRect_CreateAndLifecycle", seed, errors)) return;
    }
}

DIFF_TEST(cGZWinFlatRect_ColorsAndStyle, 0x93aa2d)
{
    Services services;
    GameHeap heap;

    for (uint32_t seed = 0; seed < 300; ++seed) {
        drawfx::Log logs[3];
        std::vector<std::string> errors;
        for (int side = 0; side < 3; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(seed); }, [&] {
                const Who who = Who(side);
                std::mt19937 rng(seed * 31337u + 11);
                gObject = static_cast<cGZWinFlatRect *>(ConstructInBlock(ctx, gBlock, who));
                InstallTables(gBlock, who);
                void *face = FlatRectFace(gObject);

                for (int step = 0; step < 12; ++step) {
                    switch (rng() % 9) {
                    case 0: { // SetNativeBorderColor (0x93a8fd)
                        Services::gCells->Set(kGfxCell, P(&gGfx));
                        Call<void>(face, 8, rng());
                        break;
                    }
                    case 1: { // SetBorderColor (0x93a829)
                        Call<void>(face, 9, uint32_t(rng()), uint32_t(rng()), uint32_t(rng()));
                        break;
                    }
                    case 2: { // SetColor (0x93a857) including out-of-range indices
                        const uint32_t idx = rng() % 6;
                        Call<void>(face, 10, idx, uint32_t(rng()), uint32_t(rng()), uint32_t(rng()));
                        break;
                    }
                    case 3: { // GetColor (0x93a6d2) including out-of-range indices
                        const uint32_t idx = rng() % 6;
                        uint8_t r = 0xa1, g = 0xb2, b = 0xc3;
                        Call<void>(face, 11, idx, &r, &g, &b);
                        drawfx::Note("getColor", {idx, r, g, b});
                        break;
                    }
                    case 4: { // SetStyle (0x93aa2d) with and without ctrlMgr
                        Services::gCells->Set(kCtrlMgrCell, (rng() % 3) ? P(&gCtrlMgr) : 0u);
                        static constexpr uint32_t kStyles[] = {
                            0u, 0x05u, 0x10u, 0x20u, 0x30u, 0x40u, 0x50u, 0x60u, 0xffu, 0x12340010u, 0xdead0020u};
                        const uint32_t bits = kStyles[rng() % std::size(kStyles)];
                        const bool res = Call<bool>(face, 12, bits);
                        drawfx::Note("setStyle", {bits, res});
                        break;
                    }
                    case 5: { // GetStyle (0x93a7e8)
                        drawfx::Note("getStyle", Call<uint8_t>(face, 13));
                        break;
                    }
                    case 6: { // IsStyleSet (0x93a7db) with wide upper bits
                        const uint32_t mask = (rng() & 0xffff0000u) | (1u << (rng() % 8));
                        drawfx::Note("isStyleSet", {mask, Call<bool>(face, 14, mask)});
                        break;
                    }
                    case 7: { // SetNativeBorderColors (0x93a939) with null & non-null gfx
                        Services::gCells->Set(kGfxCell, (rng() % 4) ? P(&gGfx) : 0u);
                        Call<void>(face, 15, rng(), rng(), rng(), rng());
                        break;
                    }
                    case 8: { // GetNativeBorderColors (0x93a749) with null & non-null gfx
                        Services::gCells->Set(kGfxCell, (rng() % 4) ? P(&gGfx) : 0u);
                        uint32_t l = kSentinel, t = kSentinel, r = kSentinel, b = kSentinel;
                        Call<void>(face, 16, &l, &t, &r, &b);
                        drawfx::Note("getNative", {l, t, r, b});
                        break;
                    }
                    }
                    NoteFlatRectState(gObject);
                }

                DestroyInBlock(gObject);
                gObject = nullptr;
            });
            logs[side] = std::move(out.first);
            for (auto &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinFlatRect_ColorsAndStyle", seed, errors)) return;
        if (!drawfx::Same(ctx, logs[0], logs[2], "cGZWinFlatRect_ColorsAndStyle (hooked)", seed, errors)) return;
    }
}

DIFF_TEST(cGZWinFlatRect_MessageDrawFit, 0x93a56e)
{
    Services services;
    GameHeap heap;

    for (uint32_t seed = 0; seed < 400; ++seed) {
        drawfx::Log logs[3];
        std::vector<std::string> errors;
        for (int side = 0; side < 3; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(seed); }, [&] {
                const Who who = Who(side);
                std::mt19937 rng(seed * 65537u + 7);
                gObject = static_cast<cGZWinFlatRect *>(ConstructInBlock(ctx, gBlock, who));
                InstallTables(gBlock, who);
                void *face = FlatRectFace(gObject);

                gObject->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDrawCtx);
                gObject->mParent = (rng() % 4) ? reinterpret_cast<ifaces::cIGZWin *>(&gParent) : nullptr;
                gObject->mArea[0] = int32_t(rng() % 100) - 20;
                gObject->mArea[1] = int32_t(rng() % 100) - 20;
                gObject->mArea[2] = gObject->mArea[0] + int32_t(rng() % 150) + 1;
                gObject->mArea[3] = gObject->mArea[1] + int32_t(rng() % 150) + 1;
                gObject->mLocalArea[0] = int32_t(rng() % 40) - 10;
                gObject->mLocalArea[1] = int32_t(rng() % 40) - 10;
                gObject->mLocalArea[2] = gObject->mLocalArea[0] + int32_t(rng() % 120) + 2;
                gObject->mLocalArea[3] = gObject->mLocalArea[1] + int32_t(rng() % 120) + 2;
                gObject->mBackgroundColor = rng();

                for (int step = 0; step < 10; ++step) {
                    switch (rng() % 5) {
                    case 0: { // DoMessage (0x93a51c): mouse types 7..14, non-mouse <7 and >=15, null/non-null parent
                        gObject->mParent = (rng() % 4) ? reinterpret_cast<ifaces::cIGZWin *>(&gParent) : nullptr;
                        static constexpr uint32_t kTypes[] = {0u, 3u, 6u, 7u, 8u, 11u, 14u, 15u, 20u};
                        WindowMessage msg{kTypes[rng() % std::size(kTypes)], rng() % 200u, rng() % 200u, rng() % 8u};
                        const bool handled = Call<bool>(gObject, 3, &msg);
                        drawfx::Note("doMsg", {handled, msg.id, static_cast<uint32_t>(msg.param1),
                                               static_cast<uint32_t>(msg.param2), msg.param3});
                        break;
                    }
                    case 1: { // Draw (0x93a56e): all style bit combinations
                        gObject->mFlatRectStyle = static_cast<uint8_t>(rng() & 0xffu);
                        for (uint32_t &c : gObject->mBorderColors) c = 0xff000000u | (rng() & 0xffffffu);
                        const bool res = Call<bool>(gObject, 101);
                        drawfx::Note("draw", {res, gObject->mFlatRectStyle});
                        break;
                    }
                    case 2: { // SetFitMode (0x93ab40)
                        static constexpr uint8_t kModes[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 255};
                        const uint8_t mode = kModes[rng() % std::size(kModes)];
                        const bool res = Call<bool>(face, 18, uint32_t(mode) | (rng() & 0xffffff00u));
                        drawfx::Note("setFit", {mode, res});
                        break;
                    }
                    case 3: { // GetFitMode (0x93a7ed)
                        drawfx::Note("getFit", Call<uint8_t>(face, 19));
                        break;
                    }
                    case 4: { // FitToArea (0x93a478): including inverted areas to exercise clamping
                        cGZRect area{
                            int32_t(rng() % 160) - 40,
                            int32_t(rng() % 160) - 40,
                            int32_t(rng() % 160) - 40,
                            int32_t(rng() % 160) - 40,
                        };
                        const bool res = Call<bool>(face, 17, &area);
                        drawfx::Note("fitToArea", {res, gObject->mFitMode});
                        break;
                    }
                    }
                    NoteFlatRectState(gObject);
                }

                gObject->mParent = nullptr;
                DestroyInBlock(gObject);
                gObject = nullptr;
            });
            logs[side] = std::move(out.first);
            for (auto &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinFlatRect_MessageDrawFit", seed, errors)) return;
        if (!drawfx::Same(ctx, logs[0], logs[2], "cGZWinFlatRect_MessageDrawFit (hooked)", seed, errors)) return;
    }
}
