// Differential tests for cGZWinToolTip (src/ui/cGZWinToolTip.h, src/ui/cGZWinToolTip.size.cpp,
// src/ui/cGZWinToolTip.cpp) against the original binary.
// Covers:
//   0x960b37 (ctor), 0x960bca (dtor), 0x960bf8 (deleting dtor vf170),
//   0x961028 (QueryInterface) + 0x961068 (+248 thunk),
//   0x960cf6 (DoMessage vf3), 0x960e65 (Activate vf4), 0x9610e8 (Teardown vf5),
//   0x960e3f (Draw vf101), 0x9615f7 (UpdateLayout vf173), 0x9615d2 (ConvertColor vf174),
//   0x96108a (SetFont vf248_4), 0x960c39 (SetRequest vf248_5),
//   0x9611e0 (GZWinToolTipTruncateToWidth), 0x9ce130 (GZWinDrawBufferRectOutline),
//   folded overrides: slots 77/134/135 (0x1474b0), +248 slot 3 GetWindow (0x5b8509).
#include "difftest.h"
#include "drawfx.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cRZCursor.h"
#include "ui/cGZWinToolTip.h"
#include "vt_pairs.h"

#include <cstring>
#include <new>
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
constexpr uint32_t kGraphicSysCell = 0x10f51a4;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kBlockTag = 0x7f000000;

alignas(16) uint8_t gBlock[sizeof(cGZWinToolTip)];

Fake gWm, gKeyboard, gMainWin, gDrawCtx, gBuffer, gGraphicSys, gFontA, gFontB, gCtrlMgr;
cRZString gLocalizedEllipsis;

constexpr Slot kGraphicSysSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {1, Ret::Int, true, "CreateBuffer", "a"},    // 3
};
constexpr Iface kGraphicSysIface{"GraphicSys", 4, kGraphicSysSlots};

constexpr Slot kBufSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"},           // 0
    {0, Ret::Int, true, "AddRef", ""},                     // 1
    {0, Ret::Int, true, "Release", ""},                    // 2
    {4, Ret::Int, true, "Init", "iiii"},                   // 3
    {0, Ret::Int, true, "Shutdown", ""},                   // 4
    {0, Ret::Int, false, "", ""},                          // 5
    {1, Ret::Int, true, "Lock", "i"},                      // 6
    {1, Ret::Int, true, "Unlock", "i"},                    // 7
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
    {3, Ret::Int, true, "FillRect", "iRa"},                // 20
    {2, Ret::Int, false, "", ""},                          // 21
    {3, Ret::Int, false, "", ""},                          // 22
    {1, Ret::Int, false, "", ""},                          // 23
    {0, Ret::Int, false, "", ""},                          // 24
    {2, Ret::Int, false, "", ""},                          // 25
    {1, Ret::Int, false, "", ""},                          // 26
    {0, Ret::Int, false, "", ""},                          // 27
    {6, Ret::Int, true, "DrawLine", "iiiiii"},             // 28
    {4, Ret::Int, false, "", ""},                          // 29
    {3, Ret::Int, true, "ConvertRGBValueToNative", "bbb"}, // 30
};
constexpr Iface kBufIface{"Buffer", 31, kBufSlots};

constexpr Slot kFontSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {0, Ret::Int, false, "", ""},                // 3
    {0, Ret::Int, false, "", ""},                // 4
    {1, Ret::Int, false, "", ""},                // 5
    {1, Ret::Int, false, "", ""},                // 6
    {0, Ret::Int, false, "", ""},                // 7
    {2, Ret::Int, false, "", ""},                // 8
    {0, Ret::Int, false, "", ""},                // 9
    {0, Ret::Int, false, "", ""},                // 10
    {1, Ret::Int, false, "", ""},                // 11
    {0, Ret::Int, false, "", ""},                // 12
    {0, Ret::Int, false, "", ""},                // 13
    {2, Ret::Int, false, "", ""},                // 14
    {0, Ret::Int, false, "", ""},                // 15
    {1, Ret::Int, false, "", ""},                // 16
    {0, Ret::Int, false, "", ""},                // 17
    {1, Ret::Int, false, "", ""},                // 18
    {0, Ret::Int, false, "", ""},                // 19
    {1, Ret::Int, false, "", ""},                // 20
    {1, Ret::Int, false, "", ""},                // 21
    {1, Ret::Int, false, "", ""},                // 22
    {1, Ret::Int, false, "", ""},                // 23
    {1, Ret::Int, false, "", ""},                // 24
    {1, Ret::Int, false, "", ""},                // 25
    {1, Ret::Int, false, "", ""},                // 26
    {2, Ret::Int, false, "", ""},                // 27
    {2, Ret::Int, false, "", ""},                // 28
    {2, Ret::Int, false, "", ""},                // 29
    {2, Ret::Int, false, "", ""},                // 30
    {2, Ret::Int, false, "", ""},                // 31
    {2, Ret::Int, false, "", ""},                // 32
    {2, Ret::Int, false, "", ""},                // 33
    {2, Ret::Int, false, "", ""},                // 34
    {0, Ret::Int, false, "", ""},                // 35
    {2, Ret::Int, false, "", ""},                // 36
    {2, Ret::Int, false, "", ""},                // 37
    {0, Ret::Int, false, "", ""},                // 38
    {0, Ret::Int, false, "", ""},                // 39
    {2, Ret::Int, false, "", ""},                // 40
    {5, Ret::Int, false, "", ""},                // 41
    {4, Ret::Int, true, "FitChars", "siii"},     // 42
    {5, Ret::Int, false, "", ""},                // 43
    {3, Ret::Int, false, "", ""},                // 44
    {3, Ret::Int, false, "", ""},                // 45
    {6, Ret::Int, false, "", ""},                // 46
    {5, Ret::Int, false, "", ""},                // 47
    {3, Ret::Int, true, "GetExtent", "sia"},     // 48
    {2, Ret::Int, true, "GetWidth", "si"},       // 49
    {3, Ret::Int, false, "", ""},                // 50
    {4, Ret::Int, false, "", ""},                // 51
    {9, Ret::Int, false, "", ""},                // 52
    {9, Ret::Int, true, "DrawBox", "iRsiiiiii"}, // 53
};
constexpr Iface kFontIface{"Font", 54, kFontSlots};

constexpr Slot kCtrlMgrSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"},   // 0
    {0, Ret::Int, true, "AddRef", ""},             // 1
    {0, Ret::Int, true, "Release", ""},            // 2
    {0, Ret::Int, false, "", ""},                  // 3
    {0, Ret::Int, false, "", ""},                  // 4
    {1, Ret::Int, false, "", ""},                  // 5
    {2, Ret::Int, false, "", ""},                  // 6
    {1, Ret::Int, false, "", ""},                  // 7
    {2, Ret::Int, false, "", ""},                  // 8
    {5, Ret::Int, false, "", ""},                  // 9
    {6, Ret::Int, false, "", ""},                  // 10
    {5, Ret::Int, false, "", ""},                  // 11
    {5, Ret::Int, false, "", ""},                  // 12
    {2, Ret::Int, false, "", ""},                  // 13
    {3, Ret::Int, false, "", ""},                  // 14
    {3, Ret::Int, false, "", ""},                  // 15
    {5, Ret::Int, false, "", ""},                  // 16
    {5, Ret::Int, false, "", ""},                  // 17
    {6, Ret::Int, false, "", ""},                  // 18
    {2, Ret::Int, false, "", ""},                  // 19
    {5, Ret::Int, false, "", ""},                  // 20
    {5, Ret::Int, false, "", ""},                  // 21
    {5, Ret::Int, false, "", ""},                  // 22
    {5, Ret::Int, false, "", ""},                  // 23
    {1, Ret::Int, false, "", ""},                  // 24
    {1, Ret::Int, false, "", ""},                  // 25
    {3, Ret::Int, false, "", ""},                  // 26
    {1, Ret::Int, false, "", ""},                  // 27
    {0, Ret::Int, false, "", ""},                  // 28
    {1, Ret::Int, false, "", ""},                  // 29
    {2, Ret::Int, false, "", ""},                  // 30
    {4, Ret::Int, false, "", ""},                  // 31
    {1, Ret::Int, false, "", ""},                  // 32
    {3, Ret::Int, false, "", ""},                  // 33
    {2, Ret::Int, false, "", ""},                  // 34
    {1, Ret::Int, true, "GetUnidentified8C", "i"}, // 35
};
constexpr Iface kCtrlMgrIface{"CtrlMgr", 36, kCtrlMgrSlots};

constexpr Slot kCountedSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
};
constexpr Iface kCountedIface{"Counted", 3, kCountedSlots};

struct Services {
    Services()
    {
        cells_.Set(kMgrCell, 0u);
        cells_.Set(kCtrlMgrCell, 0u);
        cells_.Set(kGraphicSysCell, 0u);
        cells_.Set(kFrameworkCell, 0u);
        gCells = &cells_;
    }
    ~Services() { gCells = nullptr; }

    static drawfx::Cells *gCells;

private:
    drawfx::Cells cells_;
};
drawfx::Cells *Services::gCells = nullptr;

template <typename Fn> Fn VSlot(void *face, size_t slot)
{
    const uint8_t *vt = nullptr;
    std::memcpy(&vt, face, sizeof(vt));
    Fn fn = nullptr;
    std::memcpy(&fn, vt + slot * sizeof(fn), sizeof(fn));
    return fn;
}

const void *ReadVptr(const void *obj, size_t offset = 0)
{
    const void *vptr = nullptr;
    std::memcpy(&vptr, static_cast<const uint8_t *>(obj) + offset, sizeof(vptr));
    return vptr;
}

void WritePtr(uintptr_t addr, void *ptr)
{
    std::memcpy(reinterpret_cast<void *>(addr), &ptr, sizeof(ptr));
}

void NoteStr(const char *tag, const std::string &s)
{
    drawfx::Call c{};
    c.note = tag;
    c.text = s;
    drawfx::gLog.push_back(std::move(c));
}

uint32_t gMainRight = 800;
uint32_t gMainBottom = 600;
uint32_t gBufW = 256;
uint32_t gBufH = 64;
bool gLockFillOk = true;
bool gLockOutlineOk = true;
int gDrawLineFailAt = -1;
int gDrawLineCount = 0;
int gFitCall = 0;
uint32_t gFitCountFirst = 0;
uint32_t gFitCountSecond = 0;
uint32_t gEllipsisWidth = 12;
cGZRect gExtentRect = {0, 0, 50, 14};
cGZRect gExtentIter = {0, 0, 50, 14};
bool gUseLocalizedEllipsis = false;

void SetupWorld(bool withWinMgr = true, bool withGraphicSys = false, bool withCtrlMgr = false)
{
    std::memset(gBlock, 0xaa, sizeof(gBlock));
    gDrawLineCount = 0;
    gFitCall = 0;
    gExtentIter = gExtentRect;

    gWm.Reset<fx_slots::cIGZWinMgr>(10);
    gKeyboard.Reset<kCountedIface>(11);
    gMainWin.Reset<fx_slots::cIGZWin>(12);
    gDrawCtx.Reset<fx_slots::cIGZDrawContext>(13);
    gBuffer.Reset<kBufIface>(14);
    gGraphicSys.Reset<kGraphicSysIface>(15);
    gFontA.Reset<kFontIface>(16);
    gFontB.Reset<kFontIface>(17);
    gCtrlMgr.Reset<kCtrlMgrIface>(18);

    drawfx::AddRange(gBlock, sizeof(cGZWinToolTip), kBlockTag);

    gWm.Returns(3, P(&gMainWin));
    gWm.Returns(12, 1u);
    gWm.Returns(13, 1u);

    gMainWin.Returns(53, gMainRight);
    gMainWin.Returns(54, gMainBottom);
    gMainWin.Settle<31, 1>("w");
    gMainWin.On(31, [](Fake &, const uint32_t *a) -> uint32_t {
        auto *child = reinterpret_cast<cGZWin *>(uintptr_t(a[0]));
        const bool raisable = child && (child->mFlags & cGZWin::kFlagRaisable) != 0;
        drawfx::Note("raisableAtBringToFront", raisable);
        return raisable ? 1u : 0u;
    });

    gGraphicSys.On(3, [](Fake &, const uint32_t *a) -> uint32_t {
        WritePtr(uintptr_t(a[0]), &gBuffer);
        return 1u;
    });

    gBuffer.Returns(3, 1u);
    gBuffer.Returns(4, 1u);
    gBuffer.On(6, [](Fake &, const uint32_t *a) -> uint32_t {
        if (a[0] == 0x8001u) return gLockFillOk ? 1u : 0u;
        if (a[0] == 0x8004u) return gLockOutlineOk ? 1u : 0u;
        return 1u;
    });
    gBuffer.Returns(7, 1u);
    gBuffer.Returns(9, gBufW);
    gBuffer.Returns(10, gBufH);
    gBuffer.Returns(20, 1u);
    gBuffer.On(28, [](Fake &, const uint32_t *) -> uint32_t {
        const int idx = gDrawLineCount++;
        return idx == gDrawLineFailAt ? 0u : 1u;
    });
    gBuffer.On(30, [](Fake &, const uint32_t *a) -> uint32_t {
        const uint32_t r = a[0] & 0xffu;
        const uint32_t g = a[1] & 0xffu;
        const uint32_t b = a[2] & 0xffu;
        return 0xff000000u | (r << 16) | (g << 8) | b;
    });

    gFontA.On(42, [](Fake &, const uint32_t *) -> uint32_t {
        const uint32_t res = (gFitCall == 0) ? gFitCountFirst : gFitCountSecond;
        ++gFitCall;
        return res;
    });
    gFontA.On(48, [](Fake &, const uint32_t *a) -> uint32_t {
        *reinterpret_cast<cGZRect *>(uintptr_t(a[2])) = gExtentIter;
        gExtentIter.right += 7;
        gExtentIter.bottom += 3;
        return 0u;
    });
    gFontA.Returns(49, gEllipsisWidth);
    gFontA.Returns(53, 1u);

    gCtrlMgr.Returns(35, gUseLocalizedEllipsis ? P(&gLocalizedEllipsis) : 0u);

    Services::gCells->Set(kFrameworkCell, 0u);
    Services::gCells->Set(kMgrCell, withWinMgr ? P(&gWm) : 0u);
    Services::gCells->Set(kGraphicSysCell, withGraphicSys ? P(&gGraphicSys) : 0u);
    Services::gCells->Set(kCtrlMgrCell, withCtrlMgr ? P(&gCtrlMgr) : 0u);
}

cGZWinToolTip *BuildToolTip(difftest::Context &ctx, void *memory, bool ours)
{
    if (ours) return ::new (memory) cGZWinToolTip();
    return ctx.Original<cGZWinToolTip *(__thiscall *)(void *)>(0x960b37)(memory);
}

using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
using VoidBoolFn = bool(__thiscall *)(void *);
using DoMsgFn = bool(__thiscall *)(void *, cGZMessage *);
using ConvertColorFn = void(__thiscall *)(void *, uint32_t *, uint32_t);
using SetFontFn = bool(__thiscall *)(void *, cIGZFont *, int8_t, int8_t);
using SetRequestFn = bool(__thiscall *)(void *, const GZWinTooltipRequest *);
using GetWinFn = cIGZWin *(__thiscall *)(void *);
using HitPtFn = bool(__thiscall *)(void *, int32_t, int32_t);

} // namespace

// 0x960b37 (ctor), 0x960bca (dtor), 0x960bf8 (deleting dtor slot 170).
DIFF_TEST(cGZWinToolTip_Lifecycle, 0x960b37)
{
    Services svc;
    for (uint32_t flags : {0u, 1u}) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] { SetupWorld(true, false, false); },
                [&] {
                    cGZWinToolTip *mem = static_cast<cGZWinToolTip *>(::operator new(sizeof(cGZWinToolTip)));
                    std::memset(mem, 0xaa, sizeof(cGZWinToolTip));
                    drawfx::AddRange(mem, sizeof(cGZWinToolTip), kBlockTag + 0x1000u);
                    cGZWinToolTip *tt = BuildToolTip(ctx, mem, side == 1);
                    const bool vtOk = (side == 0)
                                          ? (ReadVptr(tt) == ctx.image.At(cGZWinToolTip::kVTable) &&
                                             ReadVptr(tt, 0xf8) == ctx.image.At(cGZWinToolTip::kToolTipVTable))
                                          : (ReadVptr(tt) == cGZWinToolTip::OwnVTable() &&
                                             ReadVptr(tt, 0xf8) == cGZWinToolTip::OwnToolTipVTable());
                    drawfx::Note("vtOk", vtOk);
                    drawfx::Note("fontNull", tt->mFont == nullptr);
                    drawfx::Note("padX", static_cast<uint32_t>(tt->mPadX));
                    drawfx::Note("padY", static_cast<uint32_t>(tt->mPadY));
                    drawfx::Note("bufNull", tt->mBuffer == nullptr);
                    // mBufferRect (+0x108..+0x117) is intentionally left uninitialized by 0x960b37.
                    drawfx::Note("anchor0", static_cast<uint32_t>(tt->mAnchorRect.left));
                    drawfx::Note("anchor3", static_cast<uint32_t>(tt->mAnchorRect.bottom));
                    drawfx::Note("textColor", tt->mTextColor);
                    drawfx::Note("bgColor", tt->mBgColor);
                    drawfx::Note("borderColor", tt->mBorderColor);
                    drawfx::Note("tipFlags", tt->mTipFlags);

                    tt->mBuffer = reinterpret_cast<cIGZBuffer *>(&gBuffer);
                    tt->mFont = reinterpret_cast<cIGZFont *>(&gFontA);
                    difftest::FreeRecorder frees;
                    void *res = VSlot<DelDtorFn>(tt, 170)(tt, flags);
                    if ((flags & 1u) == 0u) {
                        ::operator delete(mem);
                    }
                    drawfx::Note("samePtr", res == mem);
                    drawfx::Note("frees", static_cast<uint32_t>(frees.Count()));
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinToolTip_Lifecycle", flags, errors)) break;
    }
}

// 0x961028 / 0x961068 / 0x5b8509 / 0x1474b0: QueryInterface on both faces, GetWindow, and folded return-false slots.
DIFF_TEST(cGZWinToolTip_QueryInterfaceAndFolded, 0x961028)
{
    Services svc;
    const uint32_t iids[] = {cIGZWinToolTip::kIID, 0xe98b2f57u, 0x1u, 0xa2bf1249u, 0xdeadbeefu};
    uint32_t seed = 0;
    for (uint32_t iid : iids) {
        for (bool viaSecondary : {false, true}) {
            drawfx::Log logs[2];
            std::vector<std::string> errors;
            for (int side = 0; side < 2; ++side) {
                auto out = drawfx::Side(
                    [&] { SetupWorld(true, false, false); },
                    [&] {
                        cGZWinToolTip *tt = BuildToolTip(ctx, gBlock, side == 1);
                        void *face = viaSecondary ? static_cast<void *>(reinterpret_cast<uint8_t *>(tt) + 0xf8)
                                                  : static_cast<void *>(tt);
                        void *queried = reinterpret_cast<void *>(0x12345678u);
                        const bool ok = VSlot<QiFn>(face, 0)(face, iid, &queried);
                        drawfx::Note("ok", ok);
                        drawfx::Note("off", ok ? static_cast<uint32_t>(reinterpret_cast<uint8_t *>(queried) -
                                                                       reinterpret_cast<uint8_t *>(tt))
                                               : 0xffffffffu);
                        drawfx::Note("refs", tt->mRefCount);
                        if (viaSecondary) {
                            drawfx::Note("getWinSame", VSlot<GetWinFn>(face, 3)(face) == static_cast<cIGZWin *>(tt));
                        }
                        drawfx::Note("csp", VSlot<HitPtFn>(tt, 77)(tt, 10, 20));
                        drawfx::Note("cp", VSlot<HitPtFn>(tt, 134)(tt, 10, 20));
                        drawfx::Note("cpp", VSlot<HitPtFn>(tt, 135)(tt, 10, 20));
                        VSlot<DelDtorFn>(tt, 170)(tt, 0);
                    });
                logs[side] = std::move(out.first);
                for (std::string &e : out.second) errors.push_back(std::move(e));
            }
            if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinToolTip_QI", seed++, errors)) return;
        }
    }
}

// 0x960e65 (Activate), 0x9610e8 (Teardown), 0x960e3f (Draw), 0x9615d2 (ConvertColor).
DIFF_TEST(cGZWinToolTip_ActivateTeardownDrawColor, 0x960e65)
{
    Services svc;
    for (int mode : {0, 1, 2}) { // 0: already active, 1: no gfx sys, 2: with gfx sys
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] { SetupWorld(true, mode == 2, false); },
                [&] {
                    cGZWinToolTip *tt = BuildToolTip(ctx, gBlock, side == 1);
                    if (mode == 0) tt->mFlags |= cGZWin::kFlagActivated;
                    drawfx::Note("actOk", VSlot<VoidBoolFn>(tt, 4)(tt));
                    drawfx::Note("hasBuf", tt->mBuffer != nullptr);
                    drawfx::Note("flags", tt->mFlags);
                    if (tt->mBuffer) {
                        uint32_t converted = 0xdeadbeefu;
                        VSlot<ConvertColorFn>(tt, 174)(tt, &converted, 0xaa112233u);
                        drawfx::Note("converted", converted);
                        tt->mBufferRect = {0, 0, 40, 16};
                        tt->mLocalArea[0] = 1;
                        tt->mLocalArea[1] = 2;
                        tt->mLocalArea[2] = 41;
                        tt->mLocalArea[3] = 18;
                        tt->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDrawCtx);
                        drawfx::Note("drawOk", VSlot<VoidBoolFn>(tt, 101)(tt));
                    }
                    drawfx::Note("tdOk", VSlot<VoidBoolFn>(tt, 5)(tt));
                    drawfx::Note("bufNull", tt->mBuffer == nullptr);
                    drawfx::Note("fontNull", tt->mFont == nullptr);
                    VSlot<DelDtorFn>(tt, 170)(tt, 0);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinToolTip_ActTdDraw", mode, errors)) break;
    }
}

// 0x96108a: SetFont (+248 slot 4), including the padY-vs-mPadX ORIGINAL-BUG branch.
DIFF_TEST(cGZWinToolTip_SetFont, 0x96108a)
{
    Services svc;
    struct Case {
        int prevFont;
        int nextFont;
        int8_t prevX, prevY;
        int8_t nextX, nextY;
    };
    const Case cases[] = {
        {0, 1, 2, 5, 2, 5}, // font changed
        {1, 1, 2, 5, 2, 5}, // same font, padY != mPadX (ORIGINAL-BUG polls IsActivated!)
        {1, 1, 2, 5, 2, 2}, // same font, both equal mPadX (no IsActivated!)
        {1, 1, 2, 5, 3, 2}, // same font, padX != mPadX
        {1, 2, 2, 2, 2, 2}, // font A -> B
        {1, 0, 2, 2, 2, 2}, // font A -> null
    };
    uint32_t seed = 0;
    for (const auto &c : cases) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] { SetupWorld(true, false, false); },
                [&] {
                    cGZWinToolTip *tt = BuildToolTip(ctx, gBlock, side == 1);
                    tt->mFont = (c.prevFont == 1) ? reinterpret_cast<cIGZFont *>(&gFontA) : nullptr;
                    tt->mPadX = c.prevX;
                    tt->mPadY = c.prevY;
                    cIGZFont *nf = (c.nextFont == 1)   ? reinterpret_cast<cIGZFont *>(&gFontA)
                                   : (c.nextFont == 2) ? reinterpret_cast<cIGZFont *>(&gFontB)
                                                       : nullptr;
                    void *tipFace = reinterpret_cast<uint8_t *>(tt) + 0xf8;
                    drawfx::Note("ok", VSlot<SetFontFn>(tipFace, 4)(tipFace, nf, c.nextX, c.nextY));
                    drawfx::Note("sameFont", tt->mFont == nf);
                    drawfx::Note("padX", static_cast<uint32_t>(tt->mPadX));
                    drawfx::Note("padY", static_cast<uint32_t>(tt->mPadY));
                    tt->mFont = nullptr;
                    VSlot<DelDtorFn>(tt, 170)(tt, 0);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinToolTip_SetFont", seed++, errors)) break;
    }
}

// 0x960cf6: DoMessage (slot 3) covering all 5 tooltip messages and unknown message.
DIFF_TEST(cGZWinToolTip_DoMessage, 0x960cf6)
{
    Services svc;
    const uint32_t msgs[] = {cGZWinToolTip::kMsgShow,         cGZWinToolTip::kMsgHide,
                             cGZWinToolTip::kMsgSetTextColor, cGZWinToolTip::kMsgSetBgColor,
                             cGZWinToolTip::kMsgSetBorderColor, 0x12345678u};
    uint32_t seed = 0;
    for (uint32_t id : msgs) {
        for (bool hasBuf : {false, true}) {
            for (bool hasText : {false, true}) {
                drawfx::Log logs[2];
                std::vector<std::string> errors;
                for (int side = 0; side < 2; ++side) {
                    auto out = drawfx::Side(
                        [&] {
                            gLockFillOk = true;
                            gLockOutlineOk = true;
                            gExtentRect = {0, 0, 50, 14};
                            SetupWorld(true, false, false);
                        },
                        [&] {
                            cGZWinToolTip *tt = BuildToolTip(ctx, gBlock, side == 1);
                            if (hasBuf) {
                                tt->mBuffer = reinterpret_cast<cIGZBuffer *>(&gBuffer);
                                tt->mFont = reinterpret_cast<cIGZFont *>(&gFontA);
                            }
                            if (hasText) tt->mCaption.mString = "Hi";
                            if (id == cGZWinToolTip::kMsgShow) {
                                tt->mFlags &= ~cGZWin::kFlagRaisable;
                                tt->mFlags |= cGZWin::kFlagDrawsItself;
                                tt->mParent = reinterpret_cast<ifaces::cIGZWin *>(&gMainWin);
                            }
                            cGZMessage msg{};
                            msg.mId = id;
                            msg.mData1 = 0x112233u;
                            drawfx::Note("ok", VSlot<DoMsgFn>(tt, 3)(tt, &msg));
                            drawfx::Note("textColor", tt->mTextColor);
                            drawfx::Note("bgColor", tt->mBgColor);
                            drawfx::Note("borderColor", tt->mBorderColor);
                            drawfx::Note("flags", tt->mFlags);
                            tt->mParent = nullptr;
                            tt->mBuffer = nullptr;
                            tt->mFont = nullptr;
                            VSlot<DelDtorFn>(tt, 170)(tt, 0);
                        });
                    logs[side] = std::move(out.first);
                    for (std::string &e : out.second) errors.push_back(std::move(e));
                }
                if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinToolTip_DoMessage", seed++, errors)) return;
            }
        }
    }
}

// 0x960c39: SetRequest (+248 slot 5) and 0x9611e0: GZWinToolTipTruncateToWidth.
DIFF_TEST(cGZWinToolTip_SetRequestAndTruncate, 0x960c39)
{
    Services svc;
    uint32_t seed = 0;
    for (int textCase : {0, 1, 2, 3, 4}) {
        for (uint32_t reqFlags : {0u, 0x00001234u, 0x00100000u}) {
            for (bool hasBuf : {false, true}) {
                drawfx::Log logs[2];
                std::vector<std::string> errors;
                for (int side = 0; side < 2; ++side) {
                    auto out = drawfx::Side(
                        [&] {
                            gUseLocalizedEllipsis = (textCase == 4);
                            gLocalizedEllipsis.mString = "..!";
                            gFitCountFirst = (textCase == 1) ? 9u : (textCase == 2) ? 0u : 5u;
                            gFitCountSecond = 4u;
                            gEllipsisWidth = 12u;
                            SetupWorld(true, false, textCase == 4);
                        },
                        [&] {
                            cGZWinToolTip *tt = BuildToolTip(ctx, gBlock, side == 1);
                            tt->mFont = reinterpret_cast<cIGZFont *>(&gFontA);
                            if (hasBuf) tt->mBuffer = reinterpret_cast<cIGZBuffer *>(&gBuffer);
                            cRZString src("Hello   \t");
                            GZWinTooltipRequest req{};
                            req.version = 1;
                            req.flags = reqFlags;
                            req.text = (textCase == 0) ? nullptr : &src;
                            req.area[0] = 10;
                            req.area[1] = 20;
                            req.area[2] = 30;
                            req.area[3] = 40;
                            req.color[0] = 0x112233u;
                            req.color[1] = 0x445566u;
                            req.color[2] = 0x778899u;
                            void *tipFace = reinterpret_cast<uint8_t *>(tt) + 0xf8;
                            drawfx::Note("ok", VSlot<SetRequestFn>(tipFace, 5)(tipFace, &req));
                            NoteStr("caption", tt->mCaption.mString);
                            drawfx::Note("tipFlags", tt->mTipFlags);
                            drawfx::Note("anchor0", static_cast<uint32_t>(tt->mAnchorRect.left));
                            drawfx::Note("anchor3", static_cast<uint32_t>(tt->mAnchorRect.bottom));
                            drawfx::Note("textColor", tt->mTextColor);
                            drawfx::Note("bgColor", tt->mBgColor);
                            drawfx::Note("borderColor", tt->mBorderColor);
                            tt->mBuffer = nullptr;
                            tt->mFont = nullptr;
                            VSlot<DelDtorFn>(tt, 170)(tt, 0);
                        });
                    logs[side] = std::move(out.first);
                    for (std::string &e : out.second) errors.push_back(std::move(e));
                }
                if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinToolTip_SetRequest", seed++, errors)) return;
            }
        }
    }
    // Truncate case where ellipsisWidth >= maxWidth (clears text), including exact boundary ellipsisWidth == maxWidth.
    for (uint32_t ew : {100u, 300u}) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    gEllipsisWidth = ew;
                    gFitCountFirst = 3u;
                    gFitCountSecond = 2u;
                    SetupWorld(true, false, false);
                },
                [&] {
                    cRZString s("LongTooltipText");
                    using Fn = bool(__cdecl *)(cRZString *, uint32_t, cIGZFont *);
                    const bool ok = (side == 0)
                                        ? ctx.Original<Fn>(0x9611e0)(&s, 100u, reinterpret_cast<cIGZFont *>(&gFontA))
                                        : GZWinToolTipTruncateToWidth(&s, 100u, reinterpret_cast<cIGZFont *>(&gFontA));
                    drawfx::Note("ok", ok);
                    NoteStr("text", s.mString);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        drawfx::Same(ctx, logs[0], logs[1], "cGZWinToolTip_TruncateWide", ew, errors);
    }
}

// 0x9ce130: GZWinDrawBufferRectOutline (all edges ok + fail at each of 0..3, thickness 1 and 2).
DIFF_TEST(cGZWinToolTip_DrawBufferRectOutline, 0x9ce130)
{
    Services svc;
    for (int32_t thickness : {1, 2}) {
        for (int failAt : {-1, 0, 1, 2, 3}) {
            if (thickness == 1 && failAt != -1) continue;
            drawfx::Log logs[2];
            std::vector<std::string> errors;
            for (int side = 0; side < 2; ++side) {
                auto out = drawfx::Side(
                    [&] {
                        gDrawLineFailAt = failAt;
                        SetupWorld(true, false, false);
                    },
                    [&] {
                        cGZRect r{10, 20, 110, 60};
                        using Fn = bool(__cdecl *)(cIGZBuffer *, const cGZRect *, uint32_t, int32_t);
                        const bool ok = (side == 0)
                                            ? ctx.Original<Fn>(0x9ce130)(reinterpret_cast<cIGZBuffer *>(&gBuffer), &r,
                                                                         0x00ff00aa, thickness)
                                            : GZWinDrawBufferRectOutline(reinterpret_cast<cIGZBuffer *>(&gBuffer), &r,
                                                                         0x00ff00aa, thickness);
                        drawfx::Note("ok", ok);
                    });
                logs[side] = std::move(out.first);
                for (std::string &e : out.second) errors.push_back(std::move(e));
            }
            const uint32_t seed = static_cast<uint32_t>(thickness * 10 + failAt + 1);
            if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinToolTip_RectOutline", seed, errors)) return;
        }
    }
}

// 0x9615f7: UpdateLayout (slot 173) — all placement flags, multi-line split, clamping, and lock failures.
DIFF_TEST(cGZWinToolTip_UpdateLayout, 0x9615f7)
{
    Services svc;
    const uint32_t placeFlags[] = {
        0u,
        cGZWinToolTip::kPlaceTopLeft,
        cGZWinToolTip::kPlaceLeftTop,
        cGZWinToolTip::kPlaceLeftCenter,
        cGZWinToolTip::kPlaceLeftBottom,
        cGZWinToolTip::kPlaceRightTop,
        cGZWinToolTip::kPlaceRightCenter,
        cGZWinToolTip::kPlaceRightBottom,
        cGZWinToolTip::kPlaceAboveLeft,
        cGZWinToolTip::kPlaceAboveCenter,
        cGZWinToolTip::kPlaceAboveRight,
        cGZWinToolTip::kPlaceBelowLeft,
        cGZWinToolTip::kPlaceBelowCenter,
        cGZWinToolTip::kPlaceBelowRight,
    };
    uint32_t seed = 0;
    for (uint32_t pf : placeFlags) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    gLockFillOk = true;
                    gLockOutlineOk = true;
                    gExtentRect = {0, 0, 60, 14};
                    SetupWorld(true, false, false);
                },
                [&] {
                    cGZWinToolTip *tt = BuildToolTip(ctx, gBlock, side == 1);
                    tt->mBuffer = reinterpret_cast<cIGZBuffer *>(&gBuffer);
                    tt->mFont = reinterpret_cast<cIGZFont *>(&gFontA);
                    tt->mCaption.mString = "Line1\nLine2";
                    tt->mPadX = 3;
                    tt->mPadY = 2;
                    tt->mAnchorRect = {200, 150, 260, 180};
                    tt->mTipFlags = pf;
                    drawfx::Note("ok", VSlot<VoidBoolFn>(tt, 173)(tt));
                    drawfx::Note("bl", static_cast<uint32_t>(tt->mBufferRect.left));
                    drawfx::Note("bt", static_cast<uint32_t>(tt->mBufferRect.top));
                    drawfx::Note("br", static_cast<uint32_t>(tt->mBufferRect.right));
                    drawfx::Note("bb", static_cast<uint32_t>(tt->mBufferRect.bottom));
                    drawfx::Note("a0", static_cast<uint32_t>(tt->mArea[0]));
                    drawfx::Note("a1", static_cast<uint32_t>(tt->mArea[1]));
                    drawfx::Note("a2", static_cast<uint32_t>(tt->mArea[2]));
                    drawfx::Note("a3", static_cast<uint32_t>(tt->mArea[3]));
                    tt->mBuffer = nullptr;
                    tt->mFont = nullptr;
                    VSlot<DelDtorFn>(tt, 170)(tt, 0);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinToolTip_UpdateLayout", seed++, errors)) return;
    }

    // Buffer clamping, lock failures, screen-edge clamping, and leading/doubled newline split.
    for (int edge : {0, 1, 2, 3, 4}) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    gExtentRect = {0, 0, (edge == 0) ? 300 : 80, (edge == 0) ? 100 : 20};
                    gLockFillOk = (edge != 1);
                    gLockOutlineOk = (edge != 2);
                    SetupWorld(true, false, false);
                },
                [&] {
                    cGZWinToolTip *tt = BuildToolTip(ctx, gBlock, side == 1);
                    tt->mBuffer = reinterpret_cast<cIGZBuffer *>(&gBuffer);
                    tt->mFont = reinterpret_cast<cIGZFont *>(&gFontA);
                    tt->mCaption.mString = (edge == 4) ? "\nA\n\nB" : "Clamp";
                    tt->mPadX = 2;
                    tt->mPadY = 2;
                    if (edge == 3) {
                        tt->mAnchorRect = {790, 595, 810, 610};
                        tt->mTipFlags = cGZWinToolTip::kPlaceRightBottom;
                    } else {
                        tt->mAnchorRect = {0, 0, 1, 1};
                        tt->mTipFlags = cGZWinToolTip::kPlaceAboveLeft;
                    }
                    drawfx::Note("ok", VSlot<VoidBoolFn>(tt, 173)(tt));
                    drawfx::Note("br", static_cast<uint32_t>(tt->mBufferRect.right));
                    drawfx::Note("bb", static_cast<uint32_t>(tt->mBufferRect.bottom));
                    drawfx::Note("a0", static_cast<uint32_t>(tt->mArea[0]));
                    drawfx::Note("a1", static_cast<uint32_t>(tt->mArea[1]));
                    drawfx::Note("a2", static_cast<uint32_t>(tt->mArea[2]));
                    drawfx::Note("a3", static_cast<uint32_t>(tt->mArea[3]));
                    tt->mBuffer = nullptr;
                    tt->mFont = nullptr;
                    VSlot<DelDtorFn>(tt, 170)(tt, 0);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinToolTip_UpdateLayoutEdge", edge, errors)) break;
    }
}
