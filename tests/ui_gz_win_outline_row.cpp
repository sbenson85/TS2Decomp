// Differential tests for cGZWinOutline (src/ui/cGZWinOutline.h, src/ui/cGZWinOutline.size.cpp)
// and cWinListBoxRow (src/ui/cWinListBoxRow.h, src/ui/cWinListBoxRow.cpp).
//
// Coverage:
//   ui_gz_win_outline_row_OutlineLifecycle: 0x92f6d9 (Create), 0x95f372 (ctor), 0x95f482 (dtor),
//     0x95f4c3 (deleting dtor + thunk 0x95f4bb), 0x95fb0b (QueryInterface + thunk 0x95fb2d),
//     folded SetStyle/GetStyle/GetWindow, bg colour thunks.
//   ui_gz_win_outline_row_OutlineColorsAndNodes: 0x95fbdf (SetColor), 0x95f9b6 (GetColor),
//     0x95fc53 (SetNativeDarkColor), 0x95fa23 (GetNativeDarkColor), 0x95fa59 (GetNativeLightColor),
//     0x95fca1 (SetNativeLightColor), 0x95fcdf (SetNodes), 0x95fb35 (FitToNodes), 0x6abfc7 (GetNodeBounds),
//     0x95fa87 (GetNodeCount), 0x95fa9b (GetNodes), 0x95fbb3 (SetArea), 0x95f4e5 (BuildScanlines),
//     0x95f69f (ClearScanlines).
//   ui_gz_win_outline_row_OutlineMessageAndDraw: 0x95f65d (DoMessage), 0x95f6b6 (Draw).
//   ui_gz_win_outline_row_RowLifecycleAndEvents: 0xb670a0 (ctor), 0xb675c0 (dtor), 0xb67a90 (deleting dtor),
//     0xb675e0 (Cell::~Cell), 0xb69610 (GetVisualState), 0xb69700 (Activate), 0xb6aaa0 (Teardown),
//     0xb68ce0 (OnKeyDown), 0xb68d00 (OnMouseDown), 0xb68d30 (OnMouseDownR), 0xb68dd0 (OnMouseWheel),
//     0xb68d60 (OnMouseEnter), 0xb68d80 (OnMouseExit).
//   ui_gz_win_outline_row_RowDraw: 0xb68f00 (Draw).
#include "difftest.h"
#include "code_patch.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "rz/MiscHelpersB.h"
#include "ui/cGZWinOutline.h"
#include "ui/cWinListBoxRow.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

static constexpr vtpair::Entry kVtPairs[] = {
    {"cGZWinOutline::cIGZWinOutline", cGZWinOutline::kFaceVTable, &cGZWinOutline::OwnFaceVTable},
    {"cGZWinOutline::cGZWin", cGZWinOutline::kVTable, &cGZWinOutline::OwnVTable},
    {"cWinListBoxRow", cWinListBoxRow::kVTable, &cWinListBoxRow::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using drawfx::Fake;
using drawfx::Iface;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr uint32_t kMgrCell = 0x10f51ac;
constexpr uint32_t kCtrlMgrCell = 0x10f51b0;
constexpr uint32_t kGfxCell = 0x10f51a4;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kOutlineBlockTag = 0x7d000000;
constexpr uint32_t kRowBlockTag = 0x7e000000;
constexpr uint32_t kSentinel = 0xcdcdcdcd;

alignas(16) uint8_t gOutlineBlock[sizeof(cGZWinOutline)];
alignas(16) uint8_t gRowBlock[sizeof(cWinListBoxRow)];
std::mt19937 gAnswers;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
void __cdecl GameFree(void *p) { ::operator delete(p); }

struct GameHeap {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch newArr{0x8252b1, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch frees{0x6c4b50, shape::CodeOf(&GameFree)};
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
    {3, Ret::Int, true, "ConvertRGBToNative", "bbb"},  // 34
    {4, Ret::Int, false, "", ""},                       // 35
    {4, Ret::Int, true, "ConvertNativeToRGB", "uaaa"}, // 36
};
constexpr Iface kGfxIface{"cIGZGraphicSystem", 37, kGfxSlots};

constexpr Slot kBufferSlots[] = {
    {2, Ret::Int, false, "", ""},                          // 0
    {0, Ret::Int, true, "AddRef", ""},                     // 1
    {0, Ret::Int, true, "Release", ""},                    // 2
    {4, Ret::Int, false, "", ""},                          // 3
    {0, Ret::Int, false, "", ""},                          // 4
    {0, Ret::Int, false, "", ""},                          // 5
    {1, Ret::Int, true, "Lock", "u"},                      // 6
    {1, Ret::Int, true, "Unlock", "u"},                    // 7
    {0, Ret::Int, false, "", ""},                          // 8
    {0, Ret::Int, true, "GetWidth", ""},                   // 9
    {0, Ret::Int, true, "GetHeight", ""},                  // 10
    {1, Ret::Int, false, "", ""},                          // 11
    {0, Ret::Int, false, "", ""},                          // 12
    {0, Ret::Int, false, "", ""},                          // 13
    {1, Ret::Int, false, "", ""},                          // 14
    {1, Ret::Int, false, "", ""},                          // 15
    {0, Ret::Int, false, "", ""},                          // 16
    {0, Ret::Int, false, "", ""},                          // 17
    {2, Ret::Int, false, "", ""},                          // 18
    {6, Ret::Int, false, "", ""},                          // 19
    {3, Ret::Int, true, "FillRect", "ura"},                // 20
    {2, Ret::Int, false, "", ""},                          // 21
    {3, Ret::Int, false, "", ""},                          // 22
    {1, Ret::Int, false, "", ""},                          // 23
    {0, Ret::Int, false, "", ""},                          // 24
    {2, Ret::Int, false, "", ""},                          // 25
    {1, Ret::Int, false, "", ""},                          // 26
    {0, Ret::Int, false, "", ""},                          // 27
    {6, Ret::Int, false, "", ""},                          // 28
    {4, Ret::Int, true, "Blt", "arra"},                    // 29
    {3, Ret::Int, true, "ConvertRGBValueToNative", "bbb"}, // 30
};
constexpr Iface kBufferIface{"cIGZBuffer", 31, kBufferSlots};

constexpr Slot kFontSlots[] = {
    {2, Ret::Int, false, "", ""},  // 0
    {0, Ret::Int, false, "", ""},  // 1
    {0, Ret::Int, false, "", ""},  // 2
    {0, Ret::Int, false, "", ""},  // 3
    {0, Ret::Int, false, "", ""},  // 4
    {1, Ret::Int, false, "", ""},  // 5
    {1, Ret::Int, false, "", ""},  // 6
    {0, Ret::Int, false, "", ""},  // 7
    {2, Ret::Int, false, "", ""},  // 8
    {0, Ret::Int, false, "", ""},  // 9
    {0, Ret::Int, false, "", ""},  // 10
    {1, Ret::Int, false, "", ""},  // 11
    {0, Ret::Int, false, "", ""},  // 12
    {0, Ret::Int, false, "", ""},  // 13
    {2, Ret::Int, false, "", ""},  // 14
    {0, Ret::Int, false, "", ""},  // 15
    {1, Ret::Int, false, "", ""},  // 16
    {0, Ret::Int, false, "", ""},  // 17
    {1, Ret::Int, false, "", ""},  // 18
    {0, Ret::Int, false, "", ""},  // 19
    {1, Ret::Int, false, "", ""},  // 20
    {1, Ret::Int, false, "", ""},  // 21
    {1, Ret::Int, false, "", ""},  // 22
    {1, Ret::Int, false, "", ""},  // 23
    {1, Ret::Int, false, "", ""},  // 24
    {1, Ret::Int, false, "", ""},  // 25
    {1, Ret::Int, false, "", ""},  // 26
    {2, Ret::Int, false, "", ""},  // 27
    {2, Ret::Int, false, "", ""},  // 28
    {2, Ret::Int, false, "", ""},  // 29
    {2, Ret::Int, false, "", ""},  // 30
    {2, Ret::Int, false, "", ""},  // 31
    {2, Ret::Int, false, "", ""},  // 32
    {2, Ret::Int, false, "", ""},  // 33
    {2, Ret::Int, false, "", ""},  // 34
    {0, Ret::Int, true, "GetLineSpacing", ""},    // 35
    {2, Ret::Int, false, "", ""},  // 36
    {2, Ret::Int, false, "", ""},  // 37
    {0, Ret::Int, false, "", ""},  // 38
    {0, Ret::Int, false, "", ""},  // 39
    {2, Ret::Int, false, "", ""},  // 40
    {5, Ret::Int, false, "", ""},  // 41
    {4, Ret::Int, false, "", ""},  // 42
    {5, Ret::Int, false, "", ""},  // 43
    {3, Ret::Int, false, "", ""},  // 44
    {3, Ret::Int, false, "", ""},  // 45
    {6, Ret::Int, false, "", ""},  // 46
    {5, Ret::Int, false, "", ""},  // 47
    {3, Ret::Int, false, "", ""},  // 48
    {2, Ret::Int, true, "GetWidth", "au"},        // 49
    {3, Ret::Int, false, "", ""},  // 50
    {4, Ret::Int, false, "", ""},  // 51
    {9, Ret::Int, true, "DrawText", "aiiauuuaa"}, // 52
};
constexpr Iface kFontIface{"cIGZFont", 53, kFontSlots};

Fake gWm, gKeyboard, gParent, gDrawCtx, gCtrlMgr, gGfx, gTargetBuf, gImgBufA, gImgBufB, gFont, gTargetWin;
int32_t gParentRect[4] = {0, 0, 200, 100};
uint32_t gImgWidthA = 16, gImgHeightA = 12;
uint32_t gImgWidthB = 64, gImgHeightB = 10;
int32_t gFontLineHeight = 14;
uint32_t gFontCharWidth = 6;
bool gLockFillOk = true;
bool gLockBltOk = true;

void SetupWorld(uint32_t seed)
{
    gAnswers.seed(seed * 104729u + 3u);

    gWm.Reset<fx_slots::cIGZWinMgr>(10);
    gKeyboard.Reset<kCounted>(11);
    gParent.Reset<fx_slots::cIGZWin>(12);
    gDrawCtx.Reset<fx_slots::cIGZDrawContext>(13);
    gCtrlMgr.Reset<kCtrlMgrIface>(14);
    gGfx.Reset<kGfxIface>(15);
    gTargetBuf.Reset<kBufferIface>(16);
    gImgBufA.Reset<kBufferIface>(17);
    gImgBufB.Reset<kBufferIface>(18);
    gFont.Reset<kFontIface>(19);
    gTargetWin.Reset<fx_slots::cIGZWin>(20);

    gWm.Returns(39, P(&gKeyboard));
    gWm.Returns(22, 1u);
    gWm.On(11, [](Fake &, const uint32_t *a) -> uint32_t {
        if (a[1] != 0) {
            const auto *msg = reinterpret_cast<const WindowMessage *>(uintptr_t(a[1]));
            drawfx::Note("wmSend", {msg->id, static_cast<uint32_t>(msg->param1), static_cast<uint32_t>(msg->param2),
                                    static_cast<uint32_t>(msg->param3)});
        }
        return gAnswers() & 1u;
    });
    gWm.On(13, [](Fake &, const uint32_t *a) -> uint32_t {
        if (a[1] != 0) {
            const auto *msg = reinterpret_cast<const WindowMessage *>(uintptr_t(a[1]));
            drawfx::Note("wmPost", {msg->id, static_cast<uint32_t>(msg->param1), static_cast<uint32_t>(msg->param2),
                                    static_cast<uint32_t>(msg->param3)});
        }
        return gAnswers() & 1u;
    });

    gParent.On(3, [](Fake &, const uint32_t *a) -> uint32_t {
        const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
        drawfx::Note("parentMsg", {w[0], w[1], w[2], w[3]});
        return gAnswers() & 1u;
    });
    gTargetWin.On(3, [](Fake &, const uint32_t *a) -> uint32_t {
        const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
        drawfx::Note("targetMsg", {w[0], w[1], w[2], w[3]});
        return gAnswers() & 1u;
    });
    gParent.Returns(6, P(&gWm));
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
        *reinterpret_cast<uint8_t *>(uintptr_t(a[1])) = static_cast<uint8_t>((id >> 16) ^ 0x35u);
        *reinterpret_cast<uint8_t *>(uintptr_t(a[2])) = static_cast<uint8_t>((id >> 8) ^ 0x6au);
        *reinterpret_cast<uint8_t *>(uintptr_t(a[3])) = static_cast<uint8_t>(id ^ 0x9cu);
        return 0u;
    });

    gGfx.On(34, [](Fake &, const uint32_t *a) -> uint32_t {
        return 0xaa000000u | ((a[0] & 0xffu) << 16) | ((a[1] & 0xffu) << 8) | (a[2] & 0xffu);
    });
    gGfx.On(36, [](Fake &, const uint32_t *a) -> uint32_t {
        const uint32_t n = a[0];
        *reinterpret_cast<uint8_t *>(uintptr_t(a[1])) = static_cast<uint8_t>((n >> 16) & 0xffu);
        *reinterpret_cast<uint8_t *>(uintptr_t(a[2])) = static_cast<uint8_t>((n >> 8) & 0xffu);
        *reinterpret_cast<uint8_t *>(uintptr_t(a[3])) = static_cast<uint8_t>(n & 0xffu);
        return 1u;
    });

    gTargetBuf.On(6, [](Fake &, const uint32_t *a) -> uint32_t {
        return (a[0] == cWinListBoxRow::kLockFill) ? (gLockFillOk ? 1u : 0u) : (gLockBltOk ? 1u : 0u);
    });
    gTargetBuf.On(30, [](Fake &, const uint32_t *a) -> uint32_t {
        return 0xbb000000u | ((a[0] & 0xffu) << 16) | ((a[1] & 0xffu) << 8) | (a[2] & 0xffu);
    });

    gImgBufA.On(9, [](Fake &, const uint32_t *) -> uint32_t { return gImgWidthA; });
    gImgBufA.On(10, [](Fake &, const uint32_t *) -> uint32_t { return gImgHeightA; });
    gImgBufB.On(9, [](Fake &, const uint32_t *) -> uint32_t { return gImgWidthB; });
    gImgBufB.On(10, [](Fake &, const uint32_t *) -> uint32_t { return gImgHeightB; });

    gFont.On(35, [](Fake &, const uint32_t *) -> uint32_t { return static_cast<uint32_t>(gFontLineHeight); });
    gFont.On(49, [](Fake &, const uint32_t *a) -> uint32_t { return a[1] * gFontCharWidth; });
    gFont.On(52, [](Fake &, const uint32_t *a) -> uint32_t {
        const char *txt = reinterpret_cast<const char *>(uintptr_t(a[3]));
        const uint32_t len = a[4];
        uint32_t hash = 0;
        for (uint32_t i = 0; i < len; ++i) hash = hash * 31u + static_cast<uint8_t>(txt[i]);
        drawfx::Note("drawTextStr", {len, hash});
        return 1u;
    });

    drawfx::AddRange(gOutlineBlock, sizeof(gOutlineBlock), kOutlineBlockTag);
    drawfx::AddRange(gRowBlock, sizeof(gRowBlock), kRowBlockTag);
    Services::gCells->Set(kMgrCell, P(&gWm));
    Services::gCells->Set(kCtrlMgrCell, P(&gCtrlMgr));
    Services::gCells->Set(kGfxCell, P(&gGfx));
    Services::gCells->Set(kFrameworkCell, 0u);
}

cGZWinOutline *ConstructOutline(difftest::Context &ctx, int side)
{
    std::memset(gOutlineBlock, 0xaa, sizeof(gOutlineBlock));
    if (side == 0) {
        return ctx.Original<cGZWinOutline *(__thiscall *)(void *)>(0x95f372)(gOutlineBlock);
    }
    return ::new (gOutlineBlock) cGZWinOutline;
}

void DestructOutline(difftest::Context &ctx, int side, cGZWinOutline *obj)
{
    if (side == 0) {
        ctx.Original<void(__thiscall *)(void *)>(0x95f482)(obj);
    } else {
        obj->~cGZWinOutline();
    }
}

void NoteOutlineState(const cGZWinOutline *o)
{
    drawfx::Note("outline", {
        o->mOutlineStyle,
        o->mDarkColor,
        o->mLightColor,
        static_cast<uint32_t>(o->mNodeCount),
        o->mScanlinesBuilt ? 1u : 0u,
        static_cast<uint32_t>(o->mNodeBounds.left),
        static_cast<uint32_t>(o->mNodeBounds.top),
        static_cast<uint32_t>(o->mNodeBounds.right),
        static_cast<uint32_t>(o->mNodeBounds.bottom),
        o->mBackgroundColor,
        static_cast<uint32_t>(o->mArea[0]),
        static_cast<uint32_t>(o->mArea[1]),
        static_cast<uint32_t>(o->mArea[2]),
        static_cast<uint32_t>(o->mArea[3]),
        o->mNeedsRedraw ? 1u : 0u,
        static_cast<uint32_t>(o->mScanlines.size()),
    });
    for (int32_t i = 0; i < o->mNodeCount; ++i) {
        drawfx::Note("node", {static_cast<uint32_t>(o->mNodes[i].x), static_cast<uint32_t>(o->mNodes[i].y)});
    }
    for (size_t y = 0; y < o->mScanlines.size(); ++y) {
        for (int32_t x : o->mScanlines[y]) {
            drawfx::Note("scan", {static_cast<uint32_t>(y), static_cast<uint32_t>(x)});
        }
    }
}

cWinListBoxRow *ConstructRow(difftest::Context &ctx, int side, uint32_t param)
{
    std::memset(gRowBlock, 0xaa, sizeof(gRowBlock));
    if (side == 0) {
        return ctx.Original<cWinListBoxRow *(__thiscall *)(void *, uint32_t)>(0xb670a0)(gRowBlock, param);
    }
    return ::new (gRowBlock) cWinListBoxRow(param);
}

void DestructRow(difftest::Context &ctx, int side, cWinListBoxRow *obj)
{
    if (side == 0) {
        ctx.Original<void(__thiscall *)(void *)>(0xb675c0)(obj);
    } else {
        obj->~cWinListBoxRow();
    }
}

void NoteRowState(const cWinListBoxRow *r)
{
    drawfx::Note("row", {
        static_cast<uint32_t>(r->mCells.size()),
        r->mSelected ? 1u : 0u,
        r->mHovered ? 1u : 0u,
        r->mDisabled ? 1u : 0u,
        r->mDrawSelectedBg ? 1u : 0u,
        r->mDrawHoveredBg ? 1u : 0u,
        r->mDrawNormalBg ? 1u : 0u,
        r->mDrawDisabledBg ? 1u : 0u,
        r->mHoverBgColor,
        r->mDisabledBgColor,
        r->mNormalBgColor,
        r->mCellsWidth,
        r->mRowKey,
        r->mUnidentifiedColors[0],
        r->mUnidentifiedColors[3],
        r->mFlags,
        r->mNeedsRedraw ? 1u : 0u,
    });
}

uint32_t ReadVTable(const void *obj)
{
    uint32_t vt = 0;
    std::memcpy(&vt, obj, sizeof(vt));
    return vt;
}

template <typename R, typename... Args>
R VCall(void *face, size_t slot, Args... args)
{
    using Fn = R(__thiscall *)(void *, Args...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// cGZWinOutline: Create, ctor, dtor, deleting dtor, QueryInterface, style, GetWindow, bg colour thunks

DIFF_TEST(ui_gz_win_outline_row_OutlineLifecycle, 0x92f6d9)
{
    Services svc;
    GameHeap heap;

    for (uint32_t seed = 0; seed < 40; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(seed); }, [&] {

                // 1. COM factory Create() -> returns +4 cGZWin face.
                cGZWin *win = nullptr;
                if (side == 0) {
                    win = ctx.Original<cGZWin *(__cdecl *)()>(0x92f6d9)();
                } else {
                    win = cGZWinOutline::Create();
                }
                auto *outline = static_cast<cGZWinOutline *>(win);
                const auto vtSide = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
                const bool vtFaceOk = vtpair::IsTableOf(ReadVTable(static_cast<cIGZWinOutline *>(outline)), vtSide,
                                                        cGZWinOutline::kFaceVTable);
                const bool vtWinOk = vtpair::IsTableOf(ReadVTable(win), vtSide, cGZWinOutline::kVTable);
                drawfx::Note("create", {vtFaceOk ? 1u : 0u, vtWinOk ? 1u : 0u,
                                        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(win) -
                                                              reinterpret_cast<uintptr_t>(outline))});
                NoteOutlineState(outline);

                // 2. QueryInterface through both +0 and +4 faces.
                static constexpr uint32_t kIids[] = {cIGZWinOutline::kIID, 0xa1070001u, 0x00000001u, 0x12345678u};
                for (uint32_t iid : kIids) {
                    void *p0 = reinterpret_cast<void *>(uintptr_t(kSentinel));
                    void *p4 = reinterpret_cast<void *>(uintptr_t(kSentinel));
                    const bool r0 = VCall<bool>(static_cast<cIGZWinOutline *>(outline), 0, iid, &p0);
                    const bool r4 = VCall<bool>(win, 0, iid, &p4);
                    const uint32_t off0 = r0 ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p0) -
                                                                     reinterpret_cast<uintptr_t>(outline))
                                             : 0xffu;
                    const uint32_t off4 = r4 ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p4) -
                                                                     reinterpret_cast<uintptr_t>(outline))
                                             : 0xffu;
                    drawfx::Note("qi", {iid, r0 ? 1u : 0u, off0, r4 ? 1u : 0u, off4, outline->mRefCount});
                }

                // 3. +0 folded slots: SetStyle (3), GetStyle (4), GetWindow (18), bg colour thunks (7, 8).
                auto *face = static_cast<cIGZWinOutline *>(outline);
                VCall<void>(face, 3, (seed & 0x3fu));
                const uint32_t gotStyle = VCall<uint32_t>(face, 4);
                void *gotWin = VCall<void *>(face, 18);
                VCall<void>(face, 8, 0x00112233u ^ seed);
                const uint32_t gotNativeBg = VCall<uint32_t>(face, 7);
                drawfx::Note("faceSlots", {gotStyle, gotWin == win ? 1u : 0u, gotNativeBg, outline->mBackgroundColor});

                // 4. Deleting destructor via +4 slot 170 with flags 0..3.
                const uint32_t flags = seed & 3u;
                shape::DeleteRecorder deletes;
                deletes.Begin();
                void *ret = VCall<void *>(win, 170, flags);
                deletes.End();
                const bool freed = deletes.Deleted(outline);
                deletes.Release();
                drawfx::Note("delDtor", {flags, ret == outline ? 1u : 0u, freed ? 1u : 0u});
                if (!freed) ::operator delete(outline);
            });
            logs[side] = std::move(out.first);
            for (auto &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "OutlineLifecycle", seed, errors)) return;
    }
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinOutline: colours, SetNodes, FitToNodes, GetNodeBounds, GetNodeCount, GetNodes, SetArea, scanlines

DIFF_TEST(ui_gz_win_outline_row_OutlineColorsAndNodes, 0x95fcdf)
{
    Services svc;
    GameHeap heap;

    for (uint32_t seed = 0; seed < 80; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed ^ 0x99a1u);
            auto out = drawfx::Side([&] { SetupWorld(seed); }, [&] {
                cGZWinOutline *o = ConstructOutline(ctx, side);
                auto *face = static_cast<cIGZWinOutline *>(o);
                auto *win = static_cast<cGZWin *>(o);
                o->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDrawCtx);

                // Colours: SetColor / GetColor (indices 0, 1, 2, 3) + native dark/light colours.
                for (uint32_t idx : {0u, 1u, 2u, 3u}) {
                    const uint8_t r = static_cast<uint8_t>(rng());
                    const uint8_t g = static_cast<uint8_t>(rng());
                    const uint8_t b = static_cast<uint8_t>(rng());
                    VCall<void>(face, 5, idx, r, g, b);
                    uint8_t gr = 0xcc, gg = 0xcc, gb = 0xcc;
                    VCall<void>(face, 6, idx, &gr, &gg, &gb);
                    drawfx::Note("color", {idx, gr, gg, gb});
                }
                VCall<void>(face, 9, rng() & 0x00ffffffu);
                VCall<void>(face, 12, rng() & 0x00ffffffu);
                drawfx::Note("nativeColors", {VCall<uint32_t>(face, 10), VCall<uint32_t>(face, 11)});

                // Rect mode GetNodeCount / GetNodes before SetNodes.
                VCall<void>(win, 64, 5, 7, 35, 27);
                int32_t rectPairs[8] = {};
                const uint32_t rc = VCall<uint32_t>(face, 16);
                const bool rg = VCall<bool>(face, 17, rectPairs);
                drawfx::Note("rectNodes", {rc, rg ? 1u : 0u, static_cast<uint32_t>(rectPairs[0]),
                                           static_cast<uint32_t>(rectPairs[1]), static_cast<uint32_t>(rectPairs[2]),
                                           static_cast<uint32_t>(rectPairs[3]), static_cast<uint32_t>(rectPairs[4]),
                                           static_cast<uint32_t>(rectPairs[5]), static_cast<uint32_t>(rectPairs[6]),
                                           static_cast<uint32_t>(rectPairs[7])});

                // Exercise polygon SetNodes with deterministic edge cases + random polygons.
                std::vector<int32_t> pts;
                if (seed == 0) {
                    pts = {4, 2, 12, 2, 14, 10, 10, 10, 8, 6, 6, 10, 2, 10};
                } else if (seed == 1) {
                    pts = {10, 3, 4, 3, 2, 12, 14, 12};
                } else if (seed == 2) {
                    pts = {-10, -8, -2, -8, -5, -1};
                } else if (seed == 3) {
                    pts = {2, 0, 10, 0, 10, 5, 16, 5, 16, 12, 2, 12};
                } else if (seed == 4) {
                    // Mixed negative and non-negative X crossings on the same scanlines (proves signed int32_t sort).
                    pts = {-6, 0, 10, 0, 8, 8, -4, 8};
                } else {
                    const uint32_t n = 3u + (rng() % 5u);
                    for (uint32_t i = 0; i < n; ++i) {
                        pts.push_back(static_cast<int32_t>(rng() % 30) - 5);
                        pts.push_back(static_cast<int32_t>(rng() % 24) - 3);
                    }
                }
                const bool fit = (seed % 2 == 0);
                const bool shrink = (seed % 3 == 0);
                const bool snRes =
                    VCall<bool>(face, 13, static_cast<uint32_t>(pts.size() / 2), pts.data(), fit, shrink);
                cGZRect bounds{};
                VCall<void>(face, 15, &bounds);
                const uint32_t pc = VCall<uint32_t>(face, 16);
                std::vector<int32_t> outPts(pc * 2, 0);
                const bool pg = VCall<bool>(face, 17, outPts.data());
                drawfx::Note("polyNodes", {snRes ? 1u : 0u, pc, pg ? 1u : 0u, static_cast<uint32_t>(bounds.left),
                                           static_cast<uint32_t>(bounds.top), static_cast<uint32_t>(bounds.right),
                                           static_cast<uint32_t>(bounds.bottom)});
                NoteOutlineState(o);

                // Exercise FitToNodes both shrink=false and shrink=true explicitly.
                VCall<void>(face, 14, false);
                VCall<void>(face, 14, true);

                // Exercise BuildScanlines idempotency (already built) and height == 0 early return via SetArea.
                if (side == 0) {
                    ctx.Original<void(__thiscall *)(void *)>(0x95f4e5)(o);
                } else {
                    o->BuildScanlines();
                }
                VCall<void>(win, 64, 0, 0, 10, 0);
                NoteOutlineState(o);

                DestructOutline(ctx, side, o);
            });
            logs[side] = std::move(out.first);
            for (auto &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "OutlineColorsAndNodes", seed, errors)) return;
    }
}

// ---------------------------------------------------------------------------------------------------------
// cGZWinOutline: DoMessage and Draw (rectangle + polygon, fill + bevel styles + degenerate cases)

DIFF_TEST(ui_gz_win_outline_row_OutlineMessageAndDraw, 0x95f6b6)
{
    Services svc;
    GameHeap heap;

    for (uint32_t seed = 0; seed < 80; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(seed); }, [&] {
                cGZWinOutline *o = ConstructOutline(ctx, side);
                auto *face = static_cast<cIGZWinOutline *>(o);
                auto *win = static_cast<cGZWin *>(o);
                o->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDrawCtx);

                // DoMessage: null parent vs non-null parent, mouse types 7..14 vs boundary types 6, 15, 0.
                VCall<void>(win, 64, 10, 20, 40, 50);
                for (bool hasParent : {false, true}) {
                    o->mParent = hasParent ? reinterpret_cast<ifaces::cIGZWin *>(&gParent) : nullptr;
                    for (uint32_t msgId : {0u, 6u, 7u, 10u, 14u, 15u}) {
                        WindowMessage msg{};
                        msg.id = msgId;
                        msg.param1 = 100 + static_cast<int32_t>(seed);
                        msg.param2 = 200 + static_cast<int32_t>(seed);
                        msg.param3 = 3;
                        const bool r = VCall<bool>(win, 3, reinterpret_cast<cGZMessage *>(&msg));
                        drawfx::Note("doMsg", {hasParent ? 1u : 0u, msgId, r ? 1u : 0u,
                                               static_cast<uint32_t>(msg.param1), static_cast<uint32_t>(msg.param2)});
                    }
                }
                o->mParent = nullptr;

                // Draw: degenerate zero-width and zero-height rects.
                if (seed == 0) {
                    VCall<void>(win, 64, 10, 10, 10, 30);
                    drawfx::Note("drawZeroW", VCall<bool>(win, 101));
                    VCall<void>(win, 64, 10, 10, 30, 10);
                    drawfx::Note("drawZeroH", VCall<bool>(win, 101));
                }

                // Draw: rect mode across all bevel/fill styles (including dark == light).
                VCall<void>(win, 64, 3, 5, 23, 19);
                if (seed % 5 == 0) {
                    o->mDarkColor = 0xff123456u;
                    o->mLightColor = 0xff123456u;
                } else {
                    o->mDarkColor = 0xff112233u;
                    o->mLightColor = 0xffddeeffu;
                }
                static constexpr uint32_t kRectStyles[] = {
                    0u,
                    cIGZWinOutline::kStyleFlat,
                    cIGZWinOutline::kStyleSunken,
                    cIGZWinOutline::kStyleRaised,
                    cIGZWinOutline::kStyleFlat | cIGZWinOutline::kStyleFill,
                    cIGZWinOutline::kStyleSunken | cIGZWinOutline::kStyleFill,
                    cIGZWinOutline::kStyleRaised | cIGZWinOutline::kStyleFill,
                };
                for (uint32_t st : kRectStyles) {
                    o->mOutlineStyle = st;
                    const bool dr = VCall<bool>(win, 101);
                    drawfx::Note("drawRect", {st, dr ? 1u : 0u});
                }

                // Draw: polygon mode (concave + horizontal edges + <3 nodes + scanlines not built + borderless).
                static constexpr int32_t kPoly[] = {2, 1, 14, 1, 14, 10, 9, 10, 7, 5, 5, 10, 2, 10};
                VCall<bool>(face, 13, 7u, kPoly, false, false);
                static constexpr uint32_t kPolyStyles[] = {
                    cIGZWinOutline::kStylePolygon | cIGZWinOutline::kStyleFill,
                    cIGZWinOutline::kStylePolygon | cIGZWinOutline::kStyleFlat | cIGZWinOutline::kStyleFill,
                    cIGZWinOutline::kStylePolygon | cIGZWinOutline::kStyleSunken | cIGZWinOutline::kStyleFill,
                    cIGZWinOutline::kStylePolygon | cIGZWinOutline::kStyleRaised | cIGZWinOutline::kStyleFill,
                    cIGZWinOutline::kStylePolygon | cIGZWinOutline::kStyleFlat,
                };
                for (uint32_t st : kPolyStyles) {
                    o->mOutlineStyle = st;
                    const bool dr = VCall<bool>(win, 101);
                    drawfx::Note("drawPoly", {st, dr ? 1u : 0u});
                }

                // Polygon with scanlines cleared (mScanlinesBuilt == false) and with < 3 nodes.
                o->mScanlinesBuilt = false;
                o->mOutlineStyle = cIGZWinOutline::kStylePolygon | cIGZWinOutline::kStyleFill | cIGZWinOutline::kStyleFlat;
                drawfx::Note("drawNoScan", VCall<bool>(win, 101));

                static constexpr int32_t kTwoPts[] = {1, 1, 8, 8};
                VCall<bool>(face, 13, 2u, kTwoPts, false, false);
                o->mOutlineStyle = cIGZWinOutline::kStylePolygon | cIGZWinOutline::kStyleFill | cIGZWinOutline::kStyleRaised;
                drawfx::Note("drawTwoPts", VCall<bool>(win, 101));

                DestructOutline(ctx, side, o);
            });
            logs[side] = std::move(out.first);
            for (auto &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "OutlineMessageAndDraw", seed, errors)) return;
    }
}

// ---------------------------------------------------------------------------------------------------------
// cWinListBoxRow: ctor, dtor, deleting dtor, Cell::~Cell, GetVisualState, Activate, Teardown, input handlers

DIFF_TEST(ui_gz_win_outline_row_RowLifecycleAndEvents, 0xb670a0)
{
    Services svc;
    GameHeap heap;

    for (uint32_t seed = 0; seed < 60; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(seed); }, [&] {
                cWinListBoxRow *r = ConstructRow(ctx, side, 0x12340000u | seed);
                const auto vtSide = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
                drawfx::Note("rowVt", vtpair::IsTableOf(ReadVTable(r), vtSide, cWinListBoxRow::kVTable) ? 1u : 0u);
                NoteRowState(r);

                // GetVisualState: all 8 combinations of (mDisabled, mSelected, mHovered).
                for (uint32_t mask = 0; mask < 8; ++mask) {
                    r->mDisabled = (mask & 4u) != 0;
                    r->mSelected = (mask & 2u) != 0;
                    r->mHovered = (mask & 1u) != 0;
                    uint32_t st = 0;
                    if (side == 0) {
                        st = ctx.Original<uint32_t(__thiscall *)(void *)>(0xb69610)(r);
                    } else {
                        st = r->GetVisualState();
                    }
                    drawfx::Note("vstate", {mask, st});
                }

                // Activate: first call succeeds and sets kFlagBlended; second call sees already activated.
                r->mFlags &= ~(cGZWin::kFlagActivated | cGZWin::kFlagBlended);
                const bool act1 = VCall<bool>(r, 4);
                const uint32_t f1 = r->mFlags;
                const bool act2 = VCall<bool>(r, 4);
                const uint32_t f2 = r->mFlags;
                drawfx::Note("activate", {act1 ? 1u : 0u, f1, act2 ? 1u : 0u, f2});

                // Input handlers: OnKeyDown (151), OnMouseDown (155), OnMouseDownR (156),
                // OnMouseWheel (160), OnMouseEnter (162), OnMouseExit (163).
                r->mParent = reinterpret_cast<ifaces::cIGZWin *>(&gParent);
                r->mUserData = P(&gTargetWin);
                r->mID = 0x5500u + seed;

                const bool kd = VCall<bool>(r, 151, 0x41u + (seed & 0xfu), 0x3u);
                const bool md = VCall<bool>(r, 155, 10, 20, 0x11u ^ seed);
                const bool mdr = VCall<bool>(r, 156, 15, 25, 0x22u ^ seed);
                const bool mw = VCall<bool>(r, 160, -5, 12, 0x00030005u | (seed << 8), -120);
                r->mNeedsRedraw = false;
                const bool me = VCall<bool>(r, 162, 0x7u);
                const bool hovAfterEnter = r->mHovered;
                const bool rdAfterEnter = r->mNeedsRedraw;
                r->mNeedsRedraw = false;
                const bool mx = VCall<bool>(r, 163, 0x7u);
                const bool hovAfterExit = r->mHovered;
                const bool rdAfterExit = r->mNeedsRedraw;
                drawfx::Note("events", {kd ? 1u : 0u, md ? 1u : 0u, mdr ? 1u : 0u, mw ? 1u : 0u,
                                        me ? 1u : 0u, hovAfterEnter ? 1u : 0u, rdAfterEnter ? 1u : 0u,
                                        mx ? 1u : 0u, hovAfterExit ? 1u : 0u, rdAfterExit ? 1u : 0u});

                // Populate mCells (short + long heap strings, null + non-null mImage) and test Teardown (slot 5).
                r->mCells.resize(2);
                r->mCells[0].mText.FromChar("short", 5);
                r->mCells[0].mUnidentified20.FromChar("this string exceeds the 15-byte SSO buffer!", 43);
                r->mCells[0].mImage = reinterpret_cast<cIGZBuffer *>(&gImgBufA);
                r->mCells[1].mText.FromChar("another long string exceeding SSO capacity", 42);
                r->mCells[1].mUnidentified20.FromChar("ok", 2);
                r->mCells[1].mImage = nullptr;

                const bool td = VCall<bool>(r, 5);
                drawfx::Note("teardown", {td ? 1u : 0u, static_cast<uint32_t>(r->mCells.size())});
                r->mParent = nullptr;

                // Deleting dtor with flags = 0 (placement block).
                VCall<void *>(r, 170, 0u);

                // Heap-allocated row + deleting dtor with flags 0..3.
                void *raw = ::operator new(sizeof(cWinListBoxRow));
                cWinListBoxRow *heapRow = nullptr;
                if (side == 0) {
                    heapRow = ctx.Original<cWinListBoxRow *(__thiscall *)(void *, uint32_t)>(0xb670a0)(raw, seed);
                } else {
                    heapRow = ::new (raw) cWinListBoxRow(seed);
                }
                const uint32_t flags = seed & 3u;
                shape::DeleteRecorder deletes;
                deletes.Begin();
                void *ret = VCall<void *>(heapRow, 170, flags);
                deletes.End();
                const bool freed = deletes.Deleted(heapRow);
                deletes.Release();
                drawfx::Note("rowDelDtor", {flags, ret == heapRow ? 1u : 0u, freed ? 1u : 0u});
                if (!freed) ::operator delete(heapRow);

                // Direct Cell::~Cell differential test (0xb675e0) with null and non-null mImage.
                for (bool withImg : {false, true}) {
                    alignas(8) uint8_t cellMem[sizeof(cWinListBoxRow::Cell)];
                    auto *cell = ::new (cellMem) cWinListBoxRow::Cell{};
                    cell->mText.FromChar("cell text over sixteen bytes long", 33);
                    cell->mUnidentified20.FromChar("aux text over sixteen bytes long!", 33);
                    cell->mImage = withImg ? reinterpret_cast<cIGZBuffer *>(&gImgBufB) : nullptr;
                    if (side == 0) {
                        ctx.Original<void(__thiscall *)(void *)>(0xb675e0)(cell);
                    } else {
                        cell->~Cell();
                    }
                }
            });
            logs[side] = std::move(out.first);
            for (auto &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "RowLifecycleAndEvents", seed, errors)) return;
    }
}

// ---------------------------------------------------------------------------------------------------------
// cWinListBoxRow: Draw (all background fill states, lock fail/ok, image + text cells, alignments, clipping)

DIFF_TEST(ui_gz_win_outline_row_RowDraw, 0xb68f00)
{
    Services svc;
    GameHeap heap;

    for (uint32_t seed = 0; seed < 80; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(seed); }, [&] {
                cWinListBoxRow *r = ConstructRow(ctx, side, seed);
                r->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&gTargetBuf);
                r->mLocalArea[0] = 4;
                r->mLocalArea[1] = 6;
                r->mLocalArea[2] = 204;
                r->mLocalArea[3] = 30; // height = 24
                r->mArea[0] = 0;
                r->mArea[1] = 0;
                r->mArea[2] = 200;
                r->mArea[3] = 24;
                r->mBackgroundColor = 0x00123456u;
                r->mHoverBgColor = 0xff224466u;
                r->mDisabledBgColor = 0xff335577u;
                r->mNormalBgColor = 0xff446688u;

                gLockFillOk = (seed % 7 != 0);
                gLockBltOk = (seed % 5 != 0);
                r->mDisabled = (seed & 1u) != 0;
                r->mSelected = (seed & 2u) != 0;
                r->mHovered = (seed & 4u) != 0;
                r->mDrawDisabledBg = (seed & 8u) != 0;
                r->mDrawSelectedBg = (seed & 16u) != 0;
                r->mDrawHoveredBg = (seed & 32u) != 0;
                r->mDrawNormalBg = (seed % 3 == 0);

                r->mCells.resize(7);
                for (auto &c : r->mCells) {
                    c.mImage = nullptr;
                    c.mFourStateImage = false;
                    c.mFont = nullptr;
                    c.mColumnWidth = 40;
                    c.mTextColors[0] = 0x00102030u;
                    c.mTextColors[1] = 0x00405060u;
                    c.mTextColors[2] = 0x00708090u;
                    c.mTextColors[3] = 0x00a0b0c0u;
                    c.mAlignment = cWinListBoxRow::kAlignLeft;
                }

                // Cell 0: 1-state image, alignment cycles 0/1/2
                r->mCells[0].mImage = reinterpret_cast<cIGZBuffer *>(&gImgBufA);
                r->mCells[0].mFourStateImage = false;
                r->mCells[0].mColumnWidth = 30;
                r->mCells[0].mAlignment = seed % 3u;

                // Cell 1: 4-state image, alignment cycles 0/1/2
                r->mCells[1].mImage = reinterpret_cast<cIGZBuffer *>(&gImgBufB);
                r->mCells[1].mFourStateImage = true;
                r->mCells[1].mColumnWidth = 26;
                r->mCells[1].mAlignment = (seed + 1u) % 3u;

                // Cell 2: image too wide / too tall -> skipped (RAII restore of gImgHeightA)
                struct RestoreHeight {
                    uint32_t saved;
                    ~RestoreHeight() { gImgHeightA = saved; }
                } restoreHeight{gImgHeightA};
                r->mCells[2].mImage = reinterpret_cast<cIGZBuffer *>(&gImgBufA);
                r->mCells[2].mColumnWidth = (seed % 2 == 0) ? 8u : 30u;
                gImgHeightA = (seed % 2 == 0) ? 12u : 30u;

                // Cell 3: text with font, alignment cycles 0/1/2
                r->mCells[3].mText.FromChar("Hi", 2);
                r->mCells[3].mFont = reinterpret_cast<cIGZFont *>(&gFont);
                r->mCells[3].mColumnWidth = 40;
                r->mCells[3].mAlignment = (seed + 2u) % 3u;

                // Cell 4: text too wide -> skipped
                r->mCells[4].mText.FromChar("TooWideText", 11);
                r->mCells[4].mFont = reinterpret_cast<cIGZFont *>(&gFont);
                r->mCells[4].mColumnWidth = 20;

                // Cell 5: empty text -> skipped
                r->mCells[5].mFont = reinterpret_cast<cIGZFont *>(&gFont);
                r->mCells[5].mColumnWidth = 12;

                // Cell 6: non-empty text with null font -> skipped
                r->mCells[6].mText.FromChar("NoFont", 6);
                r->mCells[6].mFont = nullptr;
                r->mCells[6].mColumnWidth = 15;

                const bool res = VCall<bool>(r, 101);
                drawfx::Note("rowDraw", res ? 1u : 0u);

                DestructRow(ctx, side, r);
            });
            logs[side] = std::move(out.first);
            for (auto &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "RowDraw", seed, errors)) return;
    }
}
