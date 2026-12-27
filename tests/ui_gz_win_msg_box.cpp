// Differential tests for cGZWinMsgBox (src/ui/cGZWinMsgBox.h, src/ui/cGZWinMsgBox.size.cpp) against the original.
// Covers:
//   0x952874 (ctor), 0x9528ea (dtor), 0x95294d (deleting dtor vf170),
//   0x9533a9 (QueryInterface) + 0x9533d7 (+248 thunk) + 0x9533e2 (+252 thunk),
//   0x952b74 (Activate vf4), 0x95348c (CreateButton), 0x953411 (Teardown vf5),
//   0x952af1 (Draw vf101), 0x952a1a (OnKeyDown vf151), 0x952a54 (OnMouseDown vf155),
//   0x952abc (OnMouseUp vf157), 0x952a82 (OnMouseMove vf159), 0x9529f0 (OnCommand vf165),
//   0x95296f (GetWindow vf252_3), 0x9529b5 (InitText vf252_4), 0x952976 (InitTextAndCaption vf252_5),
//   0x9529e5 (ShutdownBox vf252_6), 0x9533ed (SetCaptionBackgroundColorRGB vf252_7),
//   and folded slots 8..12 (0x1f9ac0, 0x147770, 0x1457d0, 0x147800, 0x1694c0).
#include "difftest.h"
#include "code_patch.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "rz/MiscHelpersB.h"
#include "ui/cGZWinBtn.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cGZWinText.h"
#include "vt_pairs.h"

#include <array>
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
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kBlockTag = 0x7e000000;

alignas(16) uint8_t gBlock[sizeof(cGZWinMsgBox)];

Fake gWm, gKeyboard, gMainWin, gDrawCtx, gBgBuf, gCtrlMgr;
Fake gBtnFace[4], gBtnWin[4];
Fake gTextFace[2], gTextWin[2];
cRZString gLocalizedLabel;
cGZRect gBgBounds = {0, 0, 64, 64};

// Minimal counted & buffer interfaces.
constexpr Slot kCountedSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
};
constexpr Iface kCounted{"Counted", 3, kCountedSlots};

constexpr Slot kBgBufSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {4, Ret::Int, false, "", ""},                // 3
    {0, Ret::Int, true, "Shutdown", ""},         // 4
    {0, Ret::Int, false, "", ""},                // 5
    {1, Ret::Int, false, "", ""},                // 6
    {1, Ret::Int, false, "", ""},                // 7
    {0, Ret::Int, false, "", ""},                // 8
    {0, Ret::Int, false, "", ""},                // 9
    {0, Ret::Int, false, "", ""},                // 10
    {1, Ret::Int, false, "", ""},                // 11
    {0, Ret::Int, true, "GetBoundsPtr", ""},     // 12
    {0, Ret::Int, false, "", ""},                // 13
    {1, Ret::Int, false, "", ""},                // 14
    {1, Ret::Int, false, "", ""},                // 15
    {0, Ret::Int, false, "", ""},                // 16
    {0, Ret::Int, false, "", ""},                // 17
    {2, Ret::Int, false, "", ""},                // 18
    {6, Ret::Int, false, "", ""},                // 19
    {3, Ret::Int, false, "", ""},                // 20
    {2, Ret::Int, false, "", ""},                // 21
    {3, Ret::Int, false, "", ""},                // 22
    {1, Ret::Int, false, "", ""},                // 23
    {0, Ret::Int, false, "", ""},                // 24
    {2, Ret::Int, false, "", ""},                // 25
    {1, Ret::Int, false, "", ""},                // 26
    {0, Ret::Int, false, "", ""},                // 27
    {6, Ret::Int, false, "", ""},                // 28
    {4, Ret::Int, false, "", ""},                // 29
    {3, Ret::Int, true, "ConvertRGBToNative", "bbb"}, // 30
    {4, Ret::Int, true, "ConvertNativeValueToRGB", "iaaa"}, // 31
    {4, Ret::Int, false, "", ""},                // 32
    {5, Ret::Int, false, "", ""},                // 33
    {0, Ret::Int, false, "", ""},                // 34
    {0, Ret::Int, false, "", ""},                // 35
    {0, Ret::Int, false, "", ""},                // 36
    {0, Ret::Int, false, "", ""},                // 37
    {1, Ret::Int, false, "", ""},                // 38
    {0, Ret::Int, true, "IsReady", ""},          // 39
};
constexpr Iface kBgBufIface{"cIGZBuffer", 40, kBgBufSlots};

void NoteStr(const char *tag, const char *s)
{
    uint32_t h = 2166136261u;
    if (s) {
        for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p; ++p) {
            h ^= *p;
            h *= 16777619u;
        }
    }
    drawfx::Note(tag, h);
}

// Local cIGZWin slot table copying fx_slots::cIGZWin with slot 12 (SetParent) declared as pointer ("a").
constexpr std::array<Slot, fx_slots::cIGZWin.count> MakeWinSlots()
{
    std::array<Slot, fx_slots::cIGZWin.count> s{};
    for (size_t i = 0; i < fx_slots::cIGZWin.count; ++i) s[i] = fx_slots::cIGZWin.slots[i];
    s[12].args = "a"; // SetParent(cIGZWin *)
    return s;
}
constexpr auto kWinSlots = MakeWinSlots();
constexpr Iface kWinIface{"cIGZWin", fx_slots::cIGZWin.count, kWinSlots.data()};

// Minimal cIGZWinCtrlMgr fake slot table covering slots 9 (CreateButtonKind2), 13 (CreateText), 35 (GetUnidentified8C).
constexpr Slot kCtrlMgrSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {0, Ret::Int, false, "", ""},                // 3
    {0, Ret::Int, false, "", ""},                // 4
    {1, Ret::Int, true, "GetFont", "i"},         // 5
    {2, Ret::Int, false, "", ""},                // 6
    {1, Ret::Int, true, "GetImage", "i"},        // 7
    {2, Ret::Int, false, "", ""},                // 8
    {5, Ret::Int, true, "CreateButtonKind2", "iaaaa"}, // 9
    {6, Ret::Int, false, "", ""},                // 10
    {5, Ret::Int, false, "", ""},                // 11
    {5, Ret::Int, false, "", ""},                // 12
    {2, Ret::Int, true, "CreateText", "ia"},     // 13
    {3, Ret::Int, false, "", ""},                // 14
    {3, Ret::Int, false, "", ""},                // 15
    {5, Ret::Int, false, "", ""},                // 16
    {5, Ret::Int, false, "", ""},                // 17
    {6, Ret::Int, false, "", ""},                // 18
    {2, Ret::Int, false, "", ""},                // 19
    {5, Ret::Int, false, "", ""},                // 20
    {5, Ret::Int, false, "", ""},                // 21
    {5, Ret::Int, false, "", ""},                // 22
    {5, Ret::Int, false, "", ""},                // 23
    {1, Ret::Int, false, "", ""},                // 24
    {1, Ret::Int, false, "", ""},                // 25
    {3, Ret::Int, false, "", ""},                // 26
    {1, Ret::Int, false, "", ""},                // 27
    {0, Ret::Int, false, "", ""},                // 28
    {1, Ret::Int, true, "GetSoundAlias", "i"},   // 29
    {2, Ret::Int, false, "", ""},                // 30
    {4, Ret::Int, false, "", ""},                // 31
    {1, Ret::Int, true, "GetColor", "i"},        // 32
    {4, Ret::Int, false, "", ""},                // 33
    {2, Ret::Int, false, "", ""},                // 34
    {1, Ret::Int, true, "GetString", "i"},       // 35
};
constexpr Iface kCtrlMgrIface{"cIGZWinCtrlMgr", 36, kCtrlMgrSlots};

// Minimal cIGZWinBtn fake (slots 0..33 needed by CreateButton & Activate).
constexpr Slot kBtnSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {0, Ret::Int, true, "GetWindow", ""},        // 3
    {1, Ret::Int, true, "IsStyleSet", "i"},      // 4
    {2, Ret::Int, true, "SetStyle", "ii"},       // 5
    {0, Ret::Int, false, "", ""},                // 6
    {0, Ret::Int, false, "", ""},                // 7
    {0, Ret::Int, false, "", ""},                // 8
    {1, Ret::Int, false, "", ""},                // 9
    {0, Ret::Int, false, "", ""},                // 10
    {0, Ret::Int, false, "", ""},                // 11
    {3, Ret::Int, true, "SetImage", "iaa"},      // 12
    {1, Ret::Int, false, "", ""},                // 13
    {0, Ret::Int, false, "", ""},                // 14
    {0, Ret::Int, false, "", ""},                // 15
    {1, Ret::Int, false, "", ""},                // 16
    {1, Ret::Int, false, "", ""},                // 17
    {1, Ret::Int, false, "", ""},                // 18
    {1, Ret::Int, false, "", ""},                // 19
    {1, Ret::Int, false, "", ""},                // 20
    {1, Ret::Int, false, "", ""},                // 21
    {2, Ret::Int, false, "", ""},                // 22
    {2, Ret::Int, false, "", ""},                // 23
    {2, Ret::Int, false, "", ""},                // 24
    {2, Ret::Int, false, "", ""},                // 25
    {1, Ret::Int, false, "", ""},                // 26
    {1, Ret::Int, false, "", ""},                // 27
    {1, Ret::Int, false, "", ""},                // 28
    {4, Ret::Int, false, "", ""},                // 29
    {2, Ret::Int, false, "", ""},                // 30
    {4, Ret::Int, false, "", ""},                // 31
    {2, Ret::Int, false, "", ""},                // 32
    {0, Ret::Int, true, "SizeToFit", ""},        // 33
};
constexpr Iface kBtnIface{"cIGZWinBtn", 34, kBtnSlots};

// Minimal cIGZWinText fake (slots 0..21 needed by Activate).
constexpr Slot kTextSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {0, Ret::Int, true, "GetWindow", ""},        // 3
    {1, Ret::Int, true, "SetCaption", "a"},      // 4
    {2, Ret::Int, true, "SizeToText", "ii"},     // 5
    {1, Ret::Int, true, "IsStyleSet", "i"},      // 6
    {2, Ret::Int, true, "SetStyle", "ii"},       // 7
    {2, Ret::Int, false, "", ""},                // 8
    {2, Ret::Int, false, "", ""},                // 9
    {1, Ret::Int, false, "", ""},                // 10
    {2, Ret::Int, false, "", ""},                // 11
    {2, Ret::Int, false, "", ""},                // 12
    {1, Ret::Int, false, "", ""},                // 13
    {1, Ret::Int, false, "", ""},                // 14
    {0, Ret::Int, false, "", ""},                // 15
    {1, Ret::Int, true, "SetFill", "i"},         // 16
    {0, Ret::Int, false, "", ""},                // 17
    {1, Ret::Int, false, "", ""},                // 18
    {1, Ret::Int, false, "", ""},                // 19
    {1, Ret::Int, false, "", ""},                // 20
    {1, Ret::Int, true, "SetAlignment", "i"},    // 21
};
constexpr Iface kTextIface{"cIGZWinText", 22, kTextSlots};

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
        cells_.Set(kCtrlMgrCell, 0u);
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
    return (*static_cast<Fn *const *>(face))[slot];
}

void *BuildMsgBox(difftest::Context &ctx, void *memory, bool ours)
{
    if (ours) return ::new (memory) cGZWinMsgBox();
    return ctx.Original<void *(__thiscall *)(void *)>(0x952874)(memory);
}

void SetupBaseWorld(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 23);
    for (uint8_t &b : gBlock) b = static_cast<uint8_t>(rng());
    gWm.Reset<fx_slots::cIGZWinMgr>(10);
    gKeyboard.Reset<kCounted>(11);
    gMainWin.Reset<fx_slots::cIGZWin>(12);
    gDrawCtx.Reset<fx_slots::cIGZDrawContext>(13);
    gBgBuf.Reset<kBgBufIface>(14);
    gCtrlMgr.Reset<kCtrlMgrIface>(15);
    for (int i = 0; i < 4; ++i) {
        gBtnFace[i].Reset<kBtnIface>(20 + i);
        gBtnWin[i].Reset<kWinIface>(30 + i);
        gBtnFace[i].Returns(3, P(&gBtnWin[i]));
        gBtnWin[i].Returns(4, 1u);  // Activate -> true so InsertChild succeeds
        gBtnWin[i].Returns(12, 1u); // SetParent -> true so InsertChild succeeds
    }
    for (int i = 0; i < 2; ++i) {
        gTextFace[i].Reset<kTextIface>(40 + i);
        gTextWin[i].Reset<kWinIface>(50 + i);
        gTextFace[i].Returns(3, P(&gTextWin[i]));
        gTextWin[i].Returns(4, 1u);  // Activate -> true so InsertChild succeeds
        gTextWin[i].Returns(12, 1u); // SetParent -> true so InsertChild succeeds
    }
    drawfx::AddRange(gBlock, sizeof(cGZWinMsgBox), kBlockTag);

    gWm.Returns(39, P(&gKeyboard));
    gWm.Returns(18, 1);
    gWm.Returns(7, 1);
    gWm.Returns(21, 1);
    gWm.Returns(30, 1);
    gWm.Returns(31, 1);
    gWm.Returns(3, P(&gMainWin));
    gBgBounds = {static_cast<int32_t>(rng() % 20), static_cast<int32_t>(rng() % 20),
                 static_cast<int32_t>(30 + rng() % 100), static_cast<int32_t>(30 + rng() % 100)};
    gBgBuf.Returns(12, P(&gBgBounds));
    gBgBuf.Returns(39, 1u); // IsReady -> true so SetActiveChain(false) shuts down mBuffer
    gBgBuf.On(30, [](Fake &, const uint32_t *a) -> uint32_t {
        return ((a[0] & 0xffu) << 16) | ((a[1] & 0xffu) << 8) | (a[2] & 0xffu);
    });
    gBgBuf.On(31, [](Fake &, const uint32_t *a) -> uint32_t {
        const uint32_t v = a[0];
        if (a[1]) *reinterpret_cast<uint8_t *>(uintptr_t(a[1])) = static_cast<uint8_t>((v >> 16) & 0xffu);
        if (a[2]) *reinterpret_cast<uint8_t *>(uintptr_t(a[2])) = static_cast<uint8_t>((v >> 8) & 0xffu);
        if (a[3]) *reinterpret_cast<uint8_t *>(uintptr_t(a[3])) = static_cast<uint8_t>(v & 0xffu);
        return 1u;
    });
    gMainWin.Returns(107, P(&gBgBuf)); // GetTargetBuffer so ConvertRGBToNative runs through gBgBuf::ConvertRGBToNative

    Services::gCells->Set(kMgrCell, P(&gWm));
    Services::gCells->Set(kCtrlMgrCell, 0u);
    Services::gCells->Set(kFrameworkCell, 0u);
}

// Track created fake controls per Activate/CreateButton call.
int gNextBtn = 0;
int gNextText = 0;
int gAllowBtnMask = 0xf;
int gAllowTextMask = 0x3;
int gFailInsertAt = -1;
int gInsertCount = 0;
int gMsgWrapIters = 1;
int gMsgWidthCur = 0;

uint32_t CtrlMgr_CreateButtonKind2(Fake &, const uint32_t *)
{
    if (gNextBtn < 4 && (gAllowBtnMask & (1 << gNextBtn))) {
        Fake &b = gBtnFace[gNextBtn++];
        ++b.refs;
        return P(&b);
    }
    ++gNextBtn;
    return 0;
}

uint32_t CtrlMgr_CreateText(Fake &, const uint32_t *a)
{
    if (a[1]) NoteStr("createText", reinterpret_cast<const cIGZString *>(uintptr_t(a[1]))->ToChar());
    if (gNextText < 2 && (gAllowTextMask & (1 << gNextText))) {
        Fake &t = gTextFace[gNextText++];
        ++t.refs;
        return P(&t);
    }
    ++gNextText;
    return 0;
}

uint32_t TextFace_SetCaption(Fake &, const uint32_t *a)
{
    if (a[0]) NoteStr("textSetCaption", reinterpret_cast<const cIGZString *>(uintptr_t(a[0]))->ToChar());
    return 1;
}

uint32_t BtnWin_SetCaption(Fake &, const uint32_t *a)
{
    if (a[0]) {
        const auto *s = reinterpret_cast<const cIGZString *>(uintptr_t(a[0]));
        NoteStr("btnCaption", s->ToChar());
    }
    return 1;
}

uint32_t TextWin_SetWidth(Fake &, const uint32_t *a)
{
    gMsgWidthCur = static_cast<int32_t>(a[0]);
    return 0;
}

uint32_t TextWin_GetHeight(Fake &f, const uint32_t *)
{
    // If wrap iterations remain (based on gMsgWidthCur vs threshold), return a height >= width/2.
    if (gMsgWidthCur < static_cast<int32_t>(f.value[0])) return (gMsgWidthCur / 2) + 5;
    return static_cast<int32_t>(f.value[1]);
}

std::vector<void *> gFallbackAllocs;

void FreeFallbacks()
{
    for (void *p : gFallbackAllocs) ::operator delete(p);
    gFallbackAllocs.clear();
}

void *__fastcall StandInBtnCtor(void *mem, void *)
{
    drawfx::Note("FallbackBtnCtor", 1u);
    gFallbackAllocs.push_back(mem);
    Fake &b = gBtnFace[gNextBtn < 4 ? gNextBtn++ : 3];
    b.Embed(mem); // cIGZWinBtn face of cGZWinBtn is at +0
    return mem;
}

void *__fastcall StandInTextCtor(void *mem, void *)
{
    drawfx::Note("FallbackTextCtor", 1u);
    gFallbackAllocs.push_back(mem);
    Fake &t = gTextFace[gNextText < 2 ? gNextText++ : 1];
    t.Embed(static_cast<uint8_t *>(mem) + 0xf8); // cIGZWinText face of cGZWinText is at +0xf8
    return mem;
}

// Window manager's IsWindowRegistered (slot 22): returns false on call #gFailInsertAt to trigger InsertChild failure.
uint32_t Wm_IsWindowRegistered(Fake &, const uint32_t *)
{
    ++gInsertCount;
    return (gInsertCount == gFailInsertAt) ? 0u : 1u;
}

} // namespace

uint32_t __fastcall StandInConvertRGB(cGZWin *, void *, uint8_t r, uint8_t g, uint8_t b)
{
    return 0xff000000u | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
}

void __fastcall StandInSetNativeBg(cGZWin *self, void *, uint32_t native)
{
    drawfx::Note("SetNativeBg", native);
    self->mBackgroundColor = native & 0x00ffffffu;
}

bool __fastcall StandInSetActiveInChildren(cGZWin *, void *, bool on)
{
    drawfx::Note("SetActiveInChildren", on ? 1u : 0u);
    return true;
}

// 0x952874 (ctor), 0x9528ea (dtor), 0x95294d (deleting dtor), 0x9533a9/0x9533d7/0x9533e2 (QI),
// 0x95296f (GetWindow), 0x9529b5 (InitText), 0x952976 (InitTextAndCaption), 0x9529e5 (ShutdownBox),
// 0x9533ed (SetCaptionBackgroundColorRGB), and folded slots 8..12.
DIFF_TEST(cGZWinMsgBox_LifecycleAndQI, 0x952874)
{
    Services services;
    GameHeap heap;
    shape::StandIn rgbHook(0x931c34, &cGZWinAdapters::ConvertRGBToNative, &StandInConvertRGB);
    using QIFn = bool(__thiscall *)(void *, uint32_t, void **);
    using GetWinFn = cIGZWin *(__thiscall *)(void *);
    using InitTextFn = bool(__thiscall *)(void *, const cIGZString *, uint32_t);
    using InitTextCapFn = bool(__thiscall *)(void *, const cIGZString *, const cIGZString *, uint32_t);
    using ShutdownBoxFn = bool(__thiscall *)(void *);
    using SetCapRgbFn = void(__thiscall *)(void *, uint8_t, uint8_t, uint8_t);
    using SetCapNatFn = void(__thiscall *)(void *, uint32_t);
    using GetPtrFn = void *(__thiscall *)(void *);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);

    const uint32_t iids[] = {
        1u,          // cIGZUnknown
        0x22ba0121u, // cIGZWin
        0xe98b2f57u, // cIGZMessageTarget
        cIGZWinDlg::kIID,
        cIGZWinMsgBox::kIID,
        0x99887766u,
    };

    for (uint32_t seed = 0; seed < 120; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { SetupBaseWorld(seed); },
                                    [&] {
                                        std::mt19937 rng(seed * 4127u + 11);
                                        const uint32_t flags = seed % 2;
                                        void *memory = gBlock;
                                        if (flags & 1) {
                                            memory = ::operator new(sizeof(cGZWinMsgBox));
                                            drawfx::AddRange(memory, sizeof(cGZWinMsgBox), kBlockTag + 0x10000);
                                        }
                                        void *const obj = BuildMsgBox(ctx, memory, side == 1);
                                        auto *const box = static_cast<cGZWinMsgBox *>(obj);
                                        void *const dlgFace = static_cast<uint8_t *>(obj) + 0xf8;
                                        void *const msgFace = static_cast<uint8_t *>(obj) + 0xfc;

                                        drawfx::Note("ctor is this", obj == memory);
                                        drawfx::Note("initCapBg", box->mCaptionBgColor);
                                        drawfx::Note("initStyle", box->mBoxStyle);
                                        drawfx::Note("initPtrs0",
                                                     !box->mFirstButton && !box->mLastButton && !box->mCaptionLabel &&
                                                         !box->mMessageLabel && !box->mBackgroundBuffer);
                                        // Note: original ctor 0x952874 leaves mBevelLightColor (+0x13c) and
                                        // mBevelShadowColor (+0x140) uninitialized; ours zeroes them, so those two
                                        // words are not compared right after construction.

                                        // QI on all 3 faces (+0, +248, +252).
                                        void *const faces[3] = {obj, dlgFace, msgFace};
                                        for (int f = 0; f < 3; ++f) {
                                            for (uint32_t iid : iids) {
                                                void *outPtr = reinterpret_cast<void *>(0xdeadbeefu);
                                                const bool ok = VSlot<QIFn>(faces[f], 0)(faces[f], iid, &outPtr);
                                                drawfx::Note("qi ok", ok);
                                                if (ok) {
                                                    drawfx::Note("qi off",
                                                                 static_cast<uint32_t>(static_cast<uint8_t *>(outPtr) -
                                                                                       static_cast<uint8_t *>(obj)));
                                                }
                                            }
                                        }

                                        // GetWindow (slot 3, 0x95296f).
                                        drawfx::Note("getWin is this", VSlot<GetWinFn>(msgFace, 3)(msgFace) == obj);

                                        // SetCaptionBackgroundColorRGB (slot 7, 0x9533ed) and Native (slot 8, 0x1f9ac0).
                                        VSlot<SetCapRgbFn>(msgFace, 7)(msgFace, static_cast<uint8_t>(rng()),
                                                                       static_cast<uint8_t>(rng()),
                                                                       static_cast<uint8_t>(rng()));
                                        drawfx::Note("capBgRgb", box->mCaptionBgColor);

                                        const uint32_t nativeCol = rng();
                                        VSlot<SetCapNatFn>(msgFace, 8)(msgFace, nativeCol);
                                        drawfx::Note("capBgNat", box->mCaptionBgColor);

                                        // InitText (0x9529b5) vs InitTextAndCaption (0x952976).
                                        const cRZString msgStr("Hello message");
                                        const cRZString capStr("Title");
                                        box->mFirstButton = reinterpret_cast<cIGZWinBtn *>(&gBtnFace[0]);
                                        box->mLastButton = reinterpret_cast<cIGZWinBtn *>(&gBtnFace[1]);
                                        box->mCaptionLabel = reinterpret_cast<cIGZWinText *>(&gTextFace[0]);
                                        box->mMessageLabel = reinterpret_cast<cIGZWinText *>(&gTextFace[1]);
                                        box->mBackgroundBuffer = reinterpret_cast<cIGZBuffer *>(&gBgBuf);

                                        // Verify folded getter slots 9..12 before clearing.
                                        drawfx::Note("s9", P(VSlot<GetPtrFn>(msgFace, 9)(msgFace)));
                                        drawfx::Note("s10", P(VSlot<GetPtrFn>(msgFace, 10)(msgFace)));
                                        drawfx::Note("s11", P(VSlot<GetPtrFn>(msgFace, 11)(msgFace)));
                                        drawfx::Note("s12", P(VSlot<GetPtrFn>(msgFace, 12)(msgFace)));

                                        const uint32_t styleVal = rng();
                                        if (seed % 2 == 0) {
                                            drawfx::Note("initText",
                                                         VSlot<InitTextFn>(msgFace, 4)(msgFace, &msgStr, styleVal));
                                        } else {
                                            drawfx::Note("initTextCap", VSlot<InitTextCapFn>(msgFace, 5)(
                                                                            msgFace, &msgStr, &capStr, styleVal));
                                        }
                                        drawfx::Note("afterStyle", box->mBoxStyle);
                                        drawfx::Note("afterCapBg", box->mCaptionBgColor);
                                        NoteStr("afterText", box->mMessageText.ToChar());
                                        NoteStr("afterCaption", box->mCaption.ToChar());
                                        drawfx::Note("afterPtrs0",
                                                     !box->mFirstButton && !box->mLastButton && !box->mCaptionLabel &&
                                                         !box->mMessageLabel && !box->mBackgroundBuffer);

                                        // ShutdownBox (slot 6, 0x9529e5).
                                        drawfx::Note("shutdownBox", VSlot<ShutdownBoxFn>(msgFace, 6)(msgFace));

                                        // Deleting destructor (slot 170, 0x95294d -> dtor 0x9528ea).
                                        void *const delRet = VSlot<DelDtorFn>(obj, 170)(obj, flags);
                                        drawfx::Note("del is this", delRet == obj);
                                    });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinMsgBox_LifecycleAndQI", seed, errors)) break;
    }
}

// 0x952af1 (Draw), 0x953411 (Teardown), 0x952a1a (OnKeyDown), 0x952a54 (OnMouseDown),
// 0x952abc (OnMouseUp), 0x952a82 (OnMouseMove), 0x9529f0 (OnCommand).
DIFF_TEST(cGZWinMsgBox_HandlersAndDraw, 0x952af1)
{
    Services services;
    GameHeap heap;
    using DrawFn = bool(__thiscall *)(void *);
    using TeardownFn = bool(__thiscall *)(void *);
    using KeyDownFn = bool(__thiscall *)(void *, uint32_t, uint32_t);
    using MouseFn = bool(__thiscall *)(void *, int32_t, int32_t, uint32_t);
    using CmdFn = bool(__thiscall *)(void *, uint32_t, uint32_t);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);

    const uint32_t keys[] = {0xd, 0x1b, 0x73, 0x20, 0x41};
    const uint32_t mods[] = {0, 4, 1, 7};

    for (uint32_t seed = 0; seed < 160; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { SetupBaseWorld(seed); },
                                    [&] {
                                        std::mt19937 rng(seed * 6311u + 19);
                                        void *const obj = BuildMsgBox(ctx, gBlock, side == 1);
                                        auto *const box = static_cast<cGZWinMsgBox *>(obj);

                                        // Draw (0x952af1): with and without mBackgroundBuffer.
                                        box->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDrawCtx);
                                        box->mLocalArea[0] = static_cast<int32_t>(rng() % 50);
                                        box->mLocalArea[1] = static_cast<int32_t>(rng() % 50);
                                        box->mLocalArea[2] = box->mLocalArea[0] + 100 + static_cast<int32_t>(rng() % 200);
                                        box->mLocalArea[3] = box->mLocalArea[1] + 50 + static_cast<int32_t>(rng() % 100);
                                        box->mBackgroundColor = rng() & 0x00ffffffu;
                                        box->mBevelLightColor = rng();
                                        box->mBevelShadowColor = rng();
                                        box->mBackgroundBuffer =
                                            (seed % 2 == 0) ? reinterpret_cast<cIGZBuffer *>(&gBgBuf) : nullptr;
                                        drawfx::Note("draw", VSlot<DrawFn>(obj, 101)(obj));

                                        // OnKeyDown (0x952a1a) & OnCommand (0x9529f0).
                                        const uint32_t key = keys[seed % std::size(keys)];
                                        const uint32_t mod = mods[(seed / std::size(keys)) % std::size(mods)];
                                        drawfx::Note("onKeyDown", VSlot<KeyDownFn>(obj, 151)(obj, key, mod));
                                        drawfx::Note("onCmdMatch",
                                                     VSlot<CmdFn>(obj, 165)(obj, cGZWinMsgBox::kCommandButtonClick,
                                                                            rng()));
                                        drawfx::Note("onCmdOther", VSlot<CmdFn>(obj, 165)(obj, rng() | 1u, rng()));

                                        // OnMouseMove (0x952a82) and OnMouseUp (0x952abc) before dragging.
                                        drawfx::Note("moveBefore",
                                                     VSlot<MouseFn>(obj, 159)(obj, static_cast<int32_t>(rng()),
                                                                              static_cast<int32_t>(rng()), rng()));
                                        drawfx::Note("upBefore",
                                                     VSlot<MouseFn>(obj, 157)(obj, static_cast<int32_t>(rng()),
                                                                              static_cast<int32_t>(rng()), rng()));

                                        // OnMouseDown (0x952a54) -> OnMouseMove (dragging) -> OnMouseUp (dragging).
                                        const int32_t downX = static_cast<int32_t>(rng() % 400) - 200;
                                        const int32_t downY = static_cast<int32_t>(rng() % 400) - 200;
                                        drawfx::Note("down", VSlot<MouseFn>(obj, 155)(obj, downX, downY, rng()));
                                        drawfx::Note("dragX", static_cast<uint32_t>(box->mDragOrigin[0]));
                                        drawfx::Note("dragY", static_cast<uint32_t>(box->mDragOrigin[1]));

                                        const int32_t moveX = static_cast<int32_t>(rng() % 400) - 200;
                                        const int32_t moveY = static_cast<int32_t>(rng() % 400) - 200;
                                        drawfx::Note("moveDrag", VSlot<MouseFn>(obj, 159)(obj, moveX, moveY, rng()));
                                        drawfx::Note("area0", static_cast<uint32_t>(box->mArea[0]));
                                        drawfx::Note("area1", static_cast<uint32_t>(box->mArea[1]));

                                        drawfx::Note("upDrag", VSlot<MouseFn>(obj, 157)(obj, moveX, moveY, rng()));
                                        drawfx::Note("flagDragAfter", (box->mFlags & cGZWin::kFlagDragging) != 0);

                                        // Teardown (0x953411): all 16 combinations of the 4 child pointers.
                                        // Even seeds: pre-populated kFlagOwnBuffer + mBuffer so SetActiveChain(false) releases mBuffer.
                                        // Odd seeds: non-activated box with no own buffer; SetActiveChain(false) must leave
                                        // kFlagOwnBuffer unset and mBuffer null (unlike SetActiveChain(true), which sets kFlagOwnBuffer).
                                        const uint32_t mask = seed & 0xfu;
                                        if (mask & 1) box->mFirstButton = reinterpret_cast<cIGZWinBtn *>(&gBtnFace[0]);
                                        if (mask & 2) box->mLastButton = reinterpret_cast<cIGZWinBtn *>(&gBtnFace[1]);
                                        if (mask & 4) box->mCaptionLabel = reinterpret_cast<cIGZWinText *>(&gTextFace[0]);
                                        if (mask & 8) box->mMessageLabel = reinterpret_cast<cIGZWinText *>(&gTextFace[1]);
                                        if (seed % 2 == 0) {
                                            box->mFlags |= cGZWin::kFlagOwnBuffer;
                                            if (seed % 4 == 0) box->mFlags &= ~cGZWin::kFlagVisible;
                                            box->mBuffer = reinterpret_cast<cIGZBuffer *>(&gBgBuf);
                                        } else {
                                            box->mFlags &= ~(cGZWin::kFlagActivated | cGZWin::kFlagOwnBuffer);
                                            box->mBuffer = nullptr;
                                        }
                                        drawfx::Note("teardown", VSlot<TeardownFn>(obj, 5)(obj));
                                        drawfx::Note("ptrsCleared",
                                                     !box->mFirstButton && !box->mLastButton && !box->mCaptionLabel &&
                                                         !box->mMessageLabel);
                                        drawfx::Note("visibleCleared", (box->mFlags & cGZWin::kFlagVisible) == 0);
                                        drawfx::Note("ownBuffer", (box->mFlags & cGZWin::kFlagOwnBuffer) != 0);
                                        drawfx::Note("bufferCleared", box->mBuffer == nullptr);

                                        box->mDrawContext = nullptr;
                                        VSlot<DelDtorFn>(obj, 170)(obj, 0);
                                    });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinMsgBox_HandlersAndDraw", seed, errors)) break;
    }
}

// 0x95348c (CreateButton): all 7 valid button IDs + unknown ID, with/without ctrlMgr, localized string vs fallback,
// CreateButtonKind2 returning fake vs null (fallback new cGZWinBtn), and InsertChild succeeding vs failing.
DIFF_TEST(cGZWinMsgBox_CreateButton, 0x95348c)
{
    Services services;
    GameHeap heap;
    shape::StandIn rgbHook(0x931c34, &cGZWinAdapters::ConvertRGBToNative, &StandInConvertRGB);
    shape::StandIn btnCtorHook(0x93536f, &cGZWinBtn_Constructor, &StandInBtnCtor);
    using CreateBtnFn = cIGZWinBtn *(__thiscall *)(cGZWinMsgBox *, uint32_t);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    const auto origCreateBtn = ctx.Original<CreateBtnFn>(0x95348c);

    const uint32_t btnIds[] = {
        cGZWinMsgBox::kButtonAbort,
        cGZWinMsgBox::kButtonCancel,
        cGZWinMsgBox::kButtonIgnore,
        cGZWinMsgBox::kButtonNo,
        cGZWinMsgBox::kButtonOK,
        cGZWinMsgBox::kButtonRetry,
        cGZWinMsgBox::kButtonYes,
        0x11223344u,
    };

    for (uint32_t seed = 0; seed < 128; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    SetupBaseWorld(seed);
                    gLocalizedLabel = "LocBtn";
                    gNextBtn = 0;
                    gInsertCount = 0;
                    const bool hasCtrlMgr = (seed & 1) != 0;
                    const bool hasLocStr = (seed & 2) != 0;
                    const bool ctrlCreatesBtn = (seed & 4) != 0;
                    const bool failInsert = (seed & 8) != 0;
                    gAllowBtnMask = ctrlCreatesBtn ? 0xf : 0;
                    gFailInsertAt = failInsert ? 1 : -1;
                    gWm.On(22, Wm_IsWindowRegistered);
                    gCtrlMgr.On(9, CtrlMgr_CreateButtonKind2);
                    gCtrlMgr.Returns(35, hasLocStr ? P(&gLocalizedLabel) : 0);
                    for (int i = 0; i < 4; ++i) gBtnWin[i].On(90, BtnWin_SetCaption);
                    Services::gCells->Set(kCtrlMgrCell, hasCtrlMgr ? P(&gCtrlMgr) : 0u);
                },
                [&] {
                    void *const obj = BuildMsgBox(ctx, gBlock, side == 1);
                    auto *const box = static_cast<cGZWinMsgBox *>(obj);
                    const uint32_t btnId = btnIds[(seed >> 4) % std::size(btnIds)];
                    cIGZWinBtn *const btn =
                        side == 0 ? origCreateBtn(box, btnId) : box->CreateButton(btnId);
                    drawfx::Note("btnNonNull", btn != nullptr);
                    drawfx::Note("fakeBtnRefs", static_cast<uint32_t>(gBtnFace[0].refs));
                    box->mChildren->windows.clear();
                    VSlot<DelDtorFn>(obj, 170)(obj, 0);
                    FreeFallbacks();
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinMsgBox_CreateButton", seed, errors)) break;
    }
}

// 0x952b74 (Activate, slot 4): already activated, all 6 styles + invalid style + high-word garbage,
// with/without caption, with/without ctrlMgr, fallback new cGZWinText, wrap loop iterations,
// InsertChild failure on caption/message/buttons, wide buttons, null/non-null main window.
DIFF_TEST(cGZWinMsgBox_Activate, 0x952b74)
{
    Services services;
    GameHeap heap;
    shape::StandIn rgbHook(0x931c34, &cGZWinAdapters::ConvertRGBToNative, &StandInConvertRGB);
    shape::CodePatch setBgOrig(0x932c3a, shape::CodeOf(&StandInSetNativeBg));
    shape::CodePatch setBgOurs(shape::OurVirtualBody<cGZWin>(&cGZWin::SetNativeBackgroundColor),
                               shape::CodeOf(&StandInSetNativeBg));
    shape::StandIn activeKidsHook(0x9335b5, &cGZWin::SetActiveInChildren, &StandInSetActiveInChildren);
    shape::StandIn btnCtorHook(0x93536f, &cGZWinBtn_Constructor, &StandInBtnCtor);
    shape::StandIn textCtorHook(0x949ed1, &cGZWinText_Constructor, &StandInTextCtor);
    using ActivateFn = bool(__thiscall *)(void *);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);

    for (uint32_t seed = 0; seed < 240; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    SetupBaseWorld(seed);
                    std::mt19937 rng(seed * 8191u + 31);
                    gLocalizedLabel = "Btn";
                    gNextBtn = 0;
                    gNextText = 0;
                    gInsertCount = 0;
                    gMsgWidthCur = 0;

                    // Test both ctrlMgr-created controls and fallback new cGZWinText / new cGZWinBtn.
                    const bool useCtrlMgrCreate = (seed % 6) != 5;
                    gAllowBtnMask = useCtrlMgrCreate ? 0xf : 0;
                    gAllowTextMask = useCtrlMgrCreate ? 0x3 : 0;
                    gFailInsertAt = (seed % 19 == 0) ? static_cast<int>(1 + (rng() % 4)) : -1;
                    gWm.On(22, Wm_IsWindowRegistered);

                    gCtrlMgr.On(9, CtrlMgr_CreateButtonKind2);
                    gCtrlMgr.On(13, CtrlMgr_CreateText);
                    gCtrlMgr.Returns(35, (rng() % 2) ? P(&gLocalizedLabel) : 0);
                    Services::gCells->Set(kCtrlMgrCell, (seed % 11 == 0) ? 0u : P(&gCtrlMgr));

                    for (int i = 0; i < 2; ++i) gTextFace[i].On(4, TextFace_SetCaption);
                    // Caption label fake (index 0) and message label fake (index 1).
                    const int32_t capW = (rng() % 2) ? static_cast<int32_t>(50 + rng() % 350) : 80;
                    const int32_t capH = static_cast<int32_t>(16 + rng() % 20);
                    gTextWin[0].Returns(49, static_cast<uint32_t>(capW)); // GetWidth
                    gTextWin[0].Returns(50, static_cast<uint32_t>(capH)); // GetHeight
                    gTextWin[0].Returns(54, static_cast<uint32_t>(8 + capH)); // GetBottom

                    // Message label: trigger 1..3 wrap iterations via TextWin_SetWidth / TextWin_GetHeight.
                    gTextWin[1].On(60, TextWin_SetWidth);
                    gTextWin[1].On(50, TextWin_GetHeight);
                    gTextWin[1].value[0] = 200u + (rng() % 3) * 32u; // wrap threshold
                    gTextWin[1].value[1] = 20u + (rng() % 40u);      // final height
                    gTextWin[1].Returns(49, 180);

                    // Buttons: sometimes wider than normal to hit `contentWidth < buttonX + lastWin->GetWidth()`.
                    for (int i = 0; i < 4; ++i) {
                        const uint32_t bw = (seed % 7 == 0) ? 160u : 100u;
                        gBtnWin[i].Returns(49, bw);
                        gBtnWin[i].Returns(50, 24);
                    }

                    // Main window: sometimes null.
                    gMainWin.Returns(49, 800 + (rng() % 3));
                    gMainWin.Returns(50, 600 + (rng() % 3));
                    gWm.Returns(3, (seed % 13 == 0) ? 0 : P(&gMainWin));
                },
                [&] {
                    std::mt19937 rng(seed * 9973u + 41);
                    void *const obj = BuildMsgBox(ctx, gBlock, side == 1);
                    auto *const box = static_cast<cGZWinMsgBox *>(obj);

                    const uint32_t styleLow = (seed % 17 == 0) ? 6u : (seed % 6u);
                    const uint32_t styleHigh = (rng() & 0xffff0000u);
                    const cRZString msg("Sample message text for layout");
                    const cRZString cap("Sample Caption");
                    if (seed % 3 != 0) {
                        box->InitTextAndCaption(&msg, &cap, styleHigh | styleLow);
                    } else {
                        box->InitText(&msg, styleHigh | styleLow);
                    }
                    if (seed % 23 == 0) {
                        box->mFlags |= cGZWin::kFlagActivated; // already activated early return
                    }

                    const bool ok = VSlot<ActivateFn>(obj, 4)(obj);
                    drawfx::Note("activate", ok);
                    drawfx::Note("id", box->mID);
                    drawfx::Note("area0", static_cast<uint32_t>(box->mArea[0]));
                    drawfx::Note("area1", static_cast<uint32_t>(box->mArea[1]));
                    drawfx::Note("area2", static_cast<uint32_t>(box->mArea[2]));
                    drawfx::Note("area3", static_cast<uint32_t>(box->mArea[3]));
                    if (ok && (seed % 23 != 0)) {
                        drawfx::Note("bevelLight", box->mBevelLightColor);
                        drawfx::Note("bevelShadow", box->mBevelShadowColor);
                    }
                    drawfx::Note("bgColor", box->mBackgroundColor);
                    drawfx::Note("activated", (box->mFlags & cGZWin::kFlagActivated) != 0);

                    box->mChildren->windows.clear();
                    VSlot<DelDtorFn>(obj, 170)(obj, 0);
                    FreeFallbacks();
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinMsgBox_Activate", seed, errors)) break;
    }
}
