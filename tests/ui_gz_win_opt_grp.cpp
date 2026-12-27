// Differential tests for cGZWinOptGrp (src/ui/cGZWinOptGrp.*), through drawfx recording fakes (tests/drawfx.h).
// Every case builds the same randomized object and fake world twice, runs the original on side 0 and ours on side 1,
// and compares the call log, return values, out-parameters, refcounts, and post-call object bytes.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "rz/cRZString.h"
#include "ui/cGZWinOptGrp.h"
#include "vt_pairs.h"

#include <array>
#include <bit>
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

constexpr Slot kUnknown{0, Ret::Int, false, "", ""};

// RAII guard for mapped game image bytes so tests never poison later tests in the same shard.
template <size_t N>
struct ScopedImageBytes {
    uint8_t *dst;
    uint8_t saved[N];
    explicit ScopedImageBytes(uint32_t rva) : dst(GameAddress<uint8_t>(rva)) { std::memcpy(saved, dst, N); }
    ~ScopedImageBytes() { std::memcpy(dst, saved, N); }
    ScopedImageBytes(const ScopedImageBytes &) = delete;
    ScopedImageBytes &operator=(const ScopedImageBytes &) = delete;
};

constexpr std::array<Slot, 173> MakeOptGrpWinSlots()
{
    std::array<Slot, 173> s{};
    for (size_t i = 0; i < 173; ++i) s[i] = fx_slots::cIGZWin.slots[i];
    // Slot 21 (DestroyWindow): 1 arg (ret 4; unsettled in fx_slots.h because 0x93061f tail-jumps to cGZWinMgr).
    s[21] = {1, Ret::Int, true, "DestroyWindow", "a"};
    // Slot 37 (VisitChildren): 3 args, normalize callback pointer (arg 1) and userData (arg 2) via AddRange.
    s[37] = {3, Ret::Int, true, "VisitChildren", "iaa"};
    return s;
}
constexpr std::array<Slot, 173> kOptGrpWinSlots = MakeOptGrpWinSlots();
constexpr Iface kOptGrpWin{"cGZWinOptGrp", 173, kOptGrpWinSlots.data()};

constexpr Slot kOptGrpFaceSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ia"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {0, Ret::Int, true, "GetWindow", ""},
    {1, Ret::Int, true, "IsFlagSet", "i"},
    {2, Ret::Int, true, "SetFlag", "ib"},
    {2, Ret::Int, true, "SetGutters", "ii"},
    {2, Ret::Int, true, "GetGutters", "aa"},
    {1, Ret::Int, true, "SetLabelFont", "i"},
    {1, Ret::Int, true, "SetButtonFont", "i"},
    {1, Ret::Int, true, "GetLabelFontId", "a"},
    {1, Ret::Int, true, "SetLabelFontId", "i"},
    {1, Ret::Int, true, "GetButtonFontId", "a"},
    {1, Ret::Int, true, "SetButtonFontId", "i"},
    {2, Ret::Int, true, "SetColor", "ii"},
    {2, Ret::Int, true, "GetColor", "ia"},
    {2, Ret::Int, true, "GetColorRGB", "ia"},
    {2, Ret::Int, true, "GetColorRGBValue", "ia"},
    {2, Ret::Int, true, "SetColorRGB", "ii"},
    {2, Ret::Int, true, "SetColorRGBValue", "ii"},
    {1, Ret::Int, true, "ResetColor", "i"},
    {0, Ret::Int, true, "GetInitialSelection", ""},
    {1, Ret::Int, true, "SetInitialSelection", "i"},
    {5, Ret::Int, true, "AddOption", "iiaia"},
    {1, Ret::Int, true, "RemoveOption", "i"},
    {3, Ret::Int, true, "MoveOption", "iii"},
    {3, Ret::Int, true, "SetOptionSize", "iii"},
    {2, Ret::Int, true, "GetOption", "ia"},
    {1, Ret::Int, true, "SetBackImage", "i"},
    {4, Ret::Int, true, "SetOutlineColors", "iiii"},
    {4, Ret::Int, true, "GetOutlineColors", "aaaa"},
    {1, Ret::Int, true, "SetUnidentified100", "i"},
    {0, Ret::Int, true, "SizeToFit", ""},
    {1, Ret::Int, true, "UnidentifiedSlot33", "i"},
    {1, Ret::Int, true, "UnidentifiedSlot34", "i"},
    {1, Ret::Int, true, "GetSizeLimits", "a"},
    {2, Ret::Int, true, "SetAutofill", "ii"},
    {2, Ret::Int, true, "GetAutofill", "aa"},
};
constexpr Iface kOptGrpFace{"cIGZWinOptGrp", 38, kOptGrpFaceSlots};

constexpr std::array<Slot, 13> MakeImageSlots()
{
    std::array<Slot, 13> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[12] = {0, Ret::Int, true, "GetRect", ""};
    return s;
}
constexpr std::array<Slot, 13> kImageSlots = MakeImageSlots();
constexpr Iface kImage{"cIGZLegacyImage", 13, kImageSlots.data()};

constexpr std::array<Slot, 13> MakeFontSlots()
{
    std::array<Slot, 13> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[12] = {0, Ret::Int, true, "GetColour", ""};
    return s;
}
constexpr std::array<Slot, 13> kFontSlots = MakeFontSlots();
constexpr Iface kFont{"cIGZFont", 13, kFontSlots.data()};

constexpr std::array<Slot, 27> MakeCtrlMgrSlots()
{
    std::array<Slot, 27> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[5] = {1, Ret::Int, true, "GetFont", "i"};
    s[26] = {3, Ret::Int, true, "CreateControl", "iia"};
    return s;
}
constexpr std::array<Slot, 27> kCtrlMgrSlots = MakeCtrlMgrSlots();
constexpr Iface kCtrlMgr{"cIGZWinCtrlMgr", 27, kCtrlMgrSlots.data()};

constexpr std::array<Slot, 8> MakeFrameworkSlots()
{
    std::array<Slot, 8> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[5] = {3, Ret::Int, true, "GetSystemService", "iia"};
    return s;
}
constexpr std::array<Slot, 8> kFrameworkSlots = MakeFrameworkSlots();
constexpr Iface kFramework{"cIGZFrameWork", 8, kFrameworkSlots.data()};

constexpr std::array<Slot, 20> MakeTextSlots()
{
    std::array<Slot, 20> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[3] = {0, Ret::Int, true, "GetWindow", ""};
    s[4] = {1, Ret::Int, true, "SetCaption", "i"};
    s[5] = {2, Ret::Int, true, "SizeToText", "bb"};
    s[7] = {2, Ret::Int, true, "SetStyle", "ib"};
    s[8] = {2, Ret::Int, true, "SetColorRGB", "ii"};
    s[16] = {1, Ret::Int, true, "SetFill", "b"};
    s[18] = {1, Ret::Int, true, "SetFont", "i"};
    s[19] = {1, Ret::Int, true, "SetFontID", "i"};
    return s;
}
constexpr std::array<Slot, 20> kTextSlots = MakeTextSlots();
constexpr Iface kText{"cIGZWinText", 20, kTextSlots.data()};

constexpr std::array<Slot, 50> MakeBtnSlots()
{
    std::array<Slot, 50> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[3] = {0, Ret::Int, true, "GetWindow", ""};
    s[5] = {2, Ret::Int, true, "SetStyle", "ii"};
    s[12] = {3, Ret::Int, true, "SetImage", "iia"};
    s[19] = {1, Ret::Int, true, "SetFont", "i"};
    s[23] = {2, Ret::Int, true, "SetColor", "ii"};
    s[26] = {1, Ret::Int, true, "ResetColor", "i"};
    s[47] = {1, Ret::Int, true, "SetButtonID", "i"};
    s[49] = {1, Ret::Int, true, "SetCaption", "i"};
    return s;
}
constexpr std::array<Slot, 50> kBtnSlots = MakeBtnSlots();
constexpr Iface kBtn{"cIGZWinBtn", 50, kBtnSlots.data()};

constexpr size_t kBlock = 0x154;
constexpr uint32_t kBlockTag = 0x7e000000;
alignas(16) uint8_t gBlock[kBlock];

Fake gWin, gFace;
Fake gImages[2], gFonts[2], gDc, gWm, gOwner, gCtrlMgr, gFramework;
Fake gLabelText, gLabelWin;
Fake gBtnFaces[4], gBtnWins[4];
Fake gNonBtnWin;
int32_t gImageRects[2][4];
int32_t gLimitsOut[4];
uint32_t gCallCounter = 0;

uint32_t gMapHead[6];
uint32_t gListHead0[3];
uint32_t gListHead1[3];
uint32_t gChildHead[3];
uint32_t gChildNodes[5][3];
uint32_t gChildren[3];

cGZWinOptGrp *Obj() { return reinterpret_cast<cGZWinOptGrp *>(gBlock); }
cIGZWinOptGrp *Face() { return reinterpret_cast<cIGZWinOptGrp *>(gBlock + 0xf8); }
void Set32(uint32_t offset, uint32_t value) { std::memcpy(gBlock + offset, &value, 4); }
void Set8(uint32_t offset, uint8_t value) { gBlock[offset] = value; }
uint32_t Get32(uint32_t offset)
{
    uint32_t v;
    std::memcpy(&v, gBlock + offset, 4);
    return v;
}

void NoteRect(const char *label, uint32_t p)
{
    if (!p) return drawfx::Note(label, 0xdead);
    const auto *r = reinterpret_cast<const int32_t *>(uintptr_t(p));
    for (int i = 0; i < 4; ++i) drawfx::Note(label, uint32_t(r[i]));
}

uint32_t DcFillRect(Fake &f, const uint32_t *a)
{
    NoteRect("fill", a[0]);
    return f.ret[36];
}
uint32_t DcDrawClipped(Fake &f, const uint32_t *a)
{
    NoteRect("clip", a[1]);
    NoteRect("target", a[2]);
    return f.ret[40];
}
uint32_t ImageGetRect0(Fake &, const uint32_t *) { return P(gImageRects[0]); }
uint32_t ImageGetRect1(Fake &, const uint32_t *) { return P(gImageRects[1]); }
uint32_t ColorFromRgbCb(Fake &, const uint32_t *a) { return a[0] ^ 0x55aa3311u; }
uint32_t ColorToRgbCb(Fake &, const uint32_t *a) { return (a[0] ^ 0x1133aa55u) | 0xff000000u; }
uint32_t VaryingBgColor(Fake &f, const uint32_t *) { return f.ret[142] ^ ((++gCallCounter) * 0x010101u); }

uint32_t FrameworkGetService(Fake &f, const uint32_t *a)
{
    if (a[0] == 0xc2c2eb0fu && a[1] == 0x22c2eb1fu && f.value[0]) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &f.value[0], 4);
        return 1;
    }
    return 0;
}
uint32_t CtrlGetFont(Fake &f, const uint32_t *a)
{
    if (a[0] == cGZWinOptGrp::kPrimaryFontId) return f.value[0];
    if (a[0] == cGZWinOptGrp::kFallbackFontId) return f.value[1];
    return f.value[2];
}
uint32_t CtrlCreateControl(Fake &f, const uint32_t *a)
{
    if (a[0] == cGZWinOptGrp::kControlTypeText && a[1] == cIGZWinText::kIID && f.value[3]) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &f.value[3], 4);
        return 1;
    }
    if (a[0] == cGZWinOptGrp::kControlTypeButton && a[1] == cIGZWinBtn::kIID && f.value[4]) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &f.value[4], 4);
        return 1;
    }
    return 0;
}

uint32_t WinGetChildInterface(Fake &f, const uint32_t *a)
{
    if (a[0] == cGZWinOptGrp::kCaptionLabelId && a[1] == cIGZWinText::kIID && f.value[0]) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &f.value[0], 4);
        return 1;
    }
    if (a[1] == cIGZWinBtn::kIID) {
        if (a[0] == f.value[1] && f.value[2]) {
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &f.value[2], 4);
            return 1;
        }
        if (a[0] == f.value[3] && f.value[4]) {
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &f.value[4], 4);
            return 1;
        }
    }
    return 0;
}

uint32_t WinGetChildFromId(Fake &f, const uint32_t *a)
{
    if (a[0] == cGZWinOptGrp::kCaptionLabelId) return f.value[5];
    if (a[0] == f.value[1]) return f.value[6];
    return 0;
}

uint32_t WinIsFlagSet(Fake &f, const uint32_t *a) { return (f.value[7] & a[0]) != 0; }

uint32_t FaceGetSizeLimits(Fake &f, const uint32_t *a)
{
    if (!f.ret[35]) return 0;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gLimitsOut, 16);
    return 1;
}

uint32_t ChildWinQI(Fake &f, const uint32_t *a)
{
    if (a[0] == cIGZWinBtn::kIID && f.value[0]) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &f.value[0], 4);
        return 1;
    }
    return 0;
}

uint32_t OptGrpParentQI(Fake &f, const uint32_t *a)
{
    if (a[0] == cIGZWinOptGrp::kIID && f.value[0]) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &f.value[0], 4);
        return 1;
    }
    return 0;
}

uint32_t OptGrpFaceIsFlagSet(Fake &f, const uint32_t *a) { return (f.value[0] & a[0]) != 0; }
uint32_t WmIsRegistered(Fake &f, const uint32_t *a) { return a[0] != 0 && f.value[0] != 0; }

uint32_t WinVisitChildren(Fake &, const uint32_t *a)
{
    uint32_t tag = 0;
    const uint32_t cb = a[1];
    if (cb == P(GameAddress<void>(0x95bf81)) ||
        cb == P(reinterpret_cast<const void *>(&cGZWinOptGrp::ApplyButtonColorsCallback))) {
        tag = 1;
    } else if (cb == P(GameAddress<void>(0x95c060)) ||
               cb == P(reinterpret_cast<const void *>(&cGZWinOptGrp::SetChildFontCallback))) {
        tag = 2;
    } else if (cb == P(GameAddress<void>(0x95c06e)) ||
               cb == P(reinterpret_cast<const void *>(&cGZWinOptGrp::SetChildEnabledCallback))) {
        tag = 3;
    }
    drawfx::Note("visit.iid", a[0]);
    drawfx::Note("visit.cb", tag);
    drawfx::Note("visit.data", drawfx::Norm(a[2]));
    return 1;
}

int32_t Small(std::mt19937 &rng, int32_t lo, int32_t hi) { return lo + int32_t(rng() % uint32_t(hi - lo + 1)); }

void SetChildrenList(const uint32_t *ptrs, uint32_t count)
{
    gChildHead[0] = P(gChildHead);
    gChildHead[1] = P(gChildHead);
    gChildHead[2] = 0;
    uint32_t prev = P(gChildHead);
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t cur = P(gChildNodes[i]);
        gChildNodes[i][0] = P(gChildHead);
        gChildNodes[i][1] = prev;
        gChildNodes[i][2] = ptrs[i];
        if (i == 0) {
            gChildHead[0] = cur;
        } else {
            gChildNodes[i - 1][0] = cur;
        }
        gChildHead[1] = cur;
        prev = cur;
    }
    gChildren[0] = P(gChildHead);
    gChildren[1] = count;
    gChildren[2] = 1;
    Set32(0x54, P(gChildren));
}

void Build(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 97);
    gCallCounter = 0;
    for (uint8_t &b : gBlock) b = uint8_t(rng());

    gWin.Reset<kOptGrpWin>(1);
    gFace.Reset<kOptGrpFace>(2);
    for (int i = 0; i < 2; ++i) {
        gImages[i].Reset<kImage>(10 + i);
        gFonts[i].Reset<kFont>(20 + i);
    }
    gDc.Reset<fx_slots::cIGZDrawContext>(13);
    gWm.Reset<fx_slots::cIGZWinMgr>(14);
    gOwner.Reset<fx_slots::cIGZWin>(15);
    gCtrlMgr.Reset<kCtrlMgr>(16);
    gFramework.Reset<kFramework>(17);
    gLabelText.Reset<kText>(18);
    gLabelWin.Reset<fx_slots::cIGZWin>(19);
    gNonBtnWin.Reset<fx_slots::cIGZWin>(29);
    for (int i = 0; i < 4; ++i) {
        gBtnFaces[i].Reset<kBtn>(30 + i);
        gBtnWins[i].Reset<fx_slots::cIGZWin>(40 + i);
        gBtnFaces[i].Returns(3, P(&gBtnWins[i]));
        gBtnWins[i].value[0] = P(&gBtnFaces[i]);
        gBtnWins[i].On(0, ChildWinQI);
        gBtnWins[i].Returns(49, uint32_t(Small(rng, 10, 80)));
        gBtnWins[i].Returns(50, uint32_t(Small(rng, 10, 40)));
        gBtnWins[i].Returns(53, uint32_t(Small(rng, 10, 200)));
        gBtnWins[i].Returns(54, uint32_t(Small(rng, 10, 200)));
    }
    gNonBtnWin.value[0] = 0;
    gNonBtnWin.On(0, ChildWinQI);
    gNonBtnWin.Returns(53, uint32_t(Small(rng, 5, 220)));
    gNonBtnWin.Returns(54, uint32_t(Small(rng, 5, 220)));

    gLabelText.Returns(3, P(&gLabelWin));
    gLabelWin.Returns(49, uint32_t(Small(rng, 10, 120)));
    gLabelWin.Returns(50, uint32_t(Small(rng, 8, 30)));

    gWin.Embed(gBlock);
    gFace.Embed(gBlock + 0xf8);
    drawfx::AddRange(gBlock, kBlock, kBlockTag);
    drawfx::AddRange(GameAddress<void>(0x95bf81), 1, 0x7f000001u);
    drawfx::AddRange(reinterpret_cast<const void *>(&cGZWinOptGrp::ApplyButtonColorsCallback), 1, 0x7f000001u);
    drawfx::AddRange(GameAddress<void>(0x95c060), 1, 0x7f000002u);
    drawfx::AddRange(reinterpret_cast<const void *>(&cGZWinOptGrp::SetChildFontCallback), 1, 0x7f000002u);
    drawfx::AddRange(GameAddress<void>(0x95c06e), 1, 0x7f000003u);
    drawfx::AddRange(reinterpret_cast<const void *>(&cGZWinOptGrp::SetChildEnabledCallback), 1, 0x7f000003u);

    const auto coin = [&] { return rng() % 2 == 0; };
    Set32(0x04, P(&gWm));
    SetChildrenList(nullptr, 0);
    Set32(0x5c, coin() ? P(&gOwner) : rng());
    Set32(0x84, rng());
    Set32(0x88, P(&gDc));
    Set32(0x94, coin() ? P(&gOwner) : 0);
    gMapHead[0] = gMapHead[1] = gMapHead[2] = P(gMapHead);
    gMapHead[3] = 0x0101;
    gListHead0[0] = gListHead0[1] = P(gListHead0);
    gListHead1[0] = gListHead1[1] = P(gListHead1);
    Set32(0x98, P(gMapHead));
    Set32(0x9c, 0);
    Set32(0xa0, P(gListHead0));
    Set32(0xa4, 0);
    Set32(0xa8, P(gListHead1));
    Set32(0xac, 0);

    const int32_t l = Small(rng, -40, 80), t = Small(rng, -40, 80);
    const int32_t w = Small(rng, 10, 240), h = Small(rng, 10, 240);
    Set32(0x34, uint32_t(l));
    Set32(0x38, uint32_t(t));
    Set32(0x3c, uint32_t(l + w));
    Set32(0x40, uint32_t(t + h));
    Set32(0xc8, uint32_t(l));
    Set32(0xcc, uint32_t(t));
    Set32(0xd0, uint32_t(l + w));
    Set32(0xd4, uint32_t(t + h));
    Set32(0xe8, rng());

    // OptGrp fields.
    uint32_t flags = 0;
    if (coin()) flags |= cIGZWinOptGrp::kFlagMainCaption;
    if (coin()) flags |= cIGZWinOptGrp::kFlagItemCaption;
    if (coin()) flags |= cIGZWinOptGrp::kFlagDrawFill;
    if (coin()) flags |= cIGZWinOptGrp::kFlagOutline;
    if (coin()) flags |= cGZWinOptGrp::kFlagCustomLabelNormalColor;
    if (coin()) flags |= cGZWinOptGrp::kFlagCustomLabelDisabledColor;
    if (coin()) flags |= cGZWinOptGrp::kFlagCustomButtonNormalColor;
    if (coin()) flags |= cGZWinOptGrp::kFlagCustomButtonHilitedColor;
    if (coin()) flags |= cGZWinOptGrp::kFlagCustomButtonDisabledColor;
    Set32(0xfc, flags);
    Set32(0x100, rng());
    Set32(0x104, rng() % 3 == 0 ? cGZWinOptGrp::kAutofillManual : cGZWinOptGrp::kAutofillAutomatic);
    Set32(0x108, uint32_t(Small(rng, 16, 160)));
    Set8(0x10c, uint8_t(Small(rng, 0, 12)));
    Set8(0x10d, uint8_t(Small(rng, 0, 12)));
    Set32(0x110, coin() ? 101u : 0u);
    Set32(0x114, coin() ? P(&gImages[0]) : 0u);
    Set32(0x118, coin() ? 0x11223344u : 0u);
    Set32(0x11c, coin() ? 0x55667788u : 0u);
    Set32(0x120, coin() ? P(&gFonts[0]) : 0u);
    Set32(0x124, coin() ? P(&gFonts[1]) : 0u);
    for (int i = 0; i < 9; ++i) {
        Set32(0x128 + i * 4, (rng() % 3 == 0) ? cGZWinOptGrp::kUnsetColor : (rng() & 0x00ffffffu));
    }

    for (int i = 0; i < 2; ++i) {
        gImageRects[i][0] = Small(rng, 0, 16);
        gImageRects[i][1] = Small(rng, 0, 16);
        gImageRects[i][2] = gImageRects[i][0] + Small(rng, 16, 128);
        gImageRects[i][3] = gImageRects[i][1] + Small(rng, 16, 128);
        gFonts[i].Returns(12, rng());
    }
    gImages[0].On(12, ImageGetRect0);
    gImages[1].On(12, ImageGetRect1);

    gDc.On(36, DcFillRect);
    gDc.On(40, DcDrawClipped);

    gWin.Returns(19, coin() ? 1u : 0u);
    gWin.Returns(24, coin() ? 1u : 0u);
    gWin.Returns(49, uint32_t(w));
    gWin.Returns(50, uint32_t(h));
    gWin.Returns(78, rng());
    gWin.Returns(89, rng());
    gWin.Returns(142, rng());
    gWin.Returns(166, coin() ? 1u : 0u);
    gWin.Returns(168, coin() ? 1u : 0u);
    gWin.On(37, WinVisitChildren);
    gWin.On(38, WinGetChildFromId);
    gWin.On(43, WinGetChildInterface);
    gWin.On(82, WinIsFlagSet);
    gWin.On(142, VaryingBgColor);
    gWin.On(143, ColorFromRgbCb);
    gWin.On(144, ColorToRgbCb);

    gWin.value[0] = coin() ? P(&gLabelText) : 0u;
    gWin.value[1] = 101u;
    gWin.value[2] = coin() ? P(&gBtnFaces[0]) : 0u;
    gWin.value[3] = 102u;
    gWin.value[4] = coin() ? P(&gBtnFaces[1]) : 0u;
    gWin.value[5] = coin() ? P(&gLabelWin) : 0u;
    gWin.value[6] = coin() ? P(&gBtnWins[0]) : 0u;
    gWin.value[7] = rng();
    gWm.value[0] = coin() ? 1u : 0u;
    gWm.On(22, WmIsRegistered);

    gLimitsOut[0] = Small(rng, 10, 60);
    gLimitsOut[1] = Small(rng, 10, 60);
    gLimitsOut[2] = gLimitsOut[0] + Small(rng, 20, 200);
    gLimitsOut[3] = gLimitsOut[1] + Small(rng, 20, 200);
    gFace.Returns(16, coin() ? 1u : 0u);
    gFace.Returns(35, coin() ? 1u : 0u);
    gFace.On(35, FaceGetSizeLimits);

    gFramework.value[0] = coin() ? P(&gCtrlMgr) : 0u;
    gFramework.On(5, FrameworkGetService);

    gCtrlMgr.value[0] = coin() ? P(&gFonts[0]) : 0u;
    gCtrlMgr.value[1] = coin() ? P(&gFonts[1]) : 0u;
    gCtrlMgr.value[2] = coin() ? P(&gFonts[0]) : 0u;
    gCtrlMgr.value[3] = coin() ? P(&gLabelText) : 0u;
    gCtrlMgr.value[4] = coin() ? P(&gBtnFaces[2]) : 0u;
    gCtrlMgr.On(5, CtrlGetFont);
    gCtrlMgr.On(26, CtrlCreateControl);
}

template <class... Args>
uint32_t Orig(difftest::Context &ctx, uint32_t rva, void *self, Args... args)
{
    return ctx.Original<uint32_t(__thiscall *)(void *, Args...)>(rva)(self, args...);
}

template <class Fn>
void Compare(difftest::Context &ctx, const char *what, uint32_t count, Fn &&run, bool compareBytes = true)
{
    static uint8_t after[2][kBlock];
    for (uint32_t seed = 0; seed < count; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] { Build(seed); },
                [&] {
                    std::mt19937 rng(seed * 2654435761u + 19);
                    run(side, seed, rng);
                    for (int i = 0; i < 2; ++i) {
                        drawfx::Note("image.refs", uint32_t(gImages[i].refs));
                        drawfx::Note("font.refs", uint32_t(gFonts[i].refs));
                    }
                    std::memcpy(after[side], gBlock, kBlock);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], what, seed, errors)) break;
        if (compareBytes && std::memcmp(after[0], after[1], kBlock) != 0) {
            for (uint32_t i = 0; i < kBlock; ++i) {
                if (after[0][i] != after[1][i]) {
                    ctx.Fail("%s seed %u: byte +%#x differs: orig %02x ours %02x", what, seed, i, after[0][i],
                             after[1][i]);
                    return;
                }
            }
        }
    }
}

constexpr uint32_t kHeapWords[] = {0x54, 0x98, 0xa0, 0xa8};
bool HeapWord(uint32_t offset)
{
    for (uint32_t w : kHeapWords)
        if (offset >= w && offset < w + 4) return true;
    return false;
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
struct GameHeap {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
};

void Lifetime(difftest::Context &ctx, const char *what, bool ctor0, bool ctor1, bool dtor0, bool dtor1)
{
    GameHeap heap;
    static uint8_t afterCtor[2][kBlock];
    static uint8_t afterDtor[2][kBlock];
    for (uint32_t seed = 0; seed < 80; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            const bool origCtor = side == 0 ? ctor0 : ctor1;
            const bool origDtor = side == 0 ? dtor0 : dtor1;
            auto out = drawfx::Side(
                [&] { Build(seed); },
                [&] {
                    std::mt19937 rng(seed * 2654435761u + 7);
                    const uint32_t result =
                        origCtor ? Orig(ctx, 0x95b137, Obj()) : P(new (Obj()) cGZWinOptGrp());
                    drawfx::Note("result", drawfx::Norm(result));
                    std::memcpy(afterCtor[side], gBlock, kBlock);
                    Set32(0x114, rng() % 2 ? P(&gImages[0]) : 0);
                    Set32(0x120, rng() % 2 ? P(&gFonts[0]) : 0);
                    Set32(0x124, rng() % 2 ? P(&gFonts[1]) : 0);
                    Set32(0xe8, Get32(0xe8) | (rng() % 2 ? 0x4000u : 0));
                    Set32(0x04, P(&gWm));
                    if (origDtor) Orig(ctx, 0x95b1d5, Obj());
                    else Obj()->cGZWinOptGrp::~cGZWinOptGrp();
                    for (Fake &image : gImages) drawfx::Note("image.refs", uint32_t(image.refs));
                    for (Fake &font : gFonts) drawfx::Note("font.refs", uint32_t(font.refs));
                    std::memcpy(afterDtor[side], gBlock, kBlock);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], what, seed, errors)) break;
        bool failed = false;
        for (int pass = 0; pass < 2 && !failed; ++pass) {
            const uint8_t(*a)[kBlock] = pass == 0 ? afterCtor : afterDtor;
            for (uint32_t i = 0; i < kBlock; ++i) {
                if (i >= 0x10e && i < 0x110) continue; // 2 uninitialized padding bytes after mGutterY
                if (!HeapWord(i) && a[0][i] != a[1][i] &&
                    !vtpair::Same(vtpair::WordAt(a[0], i & ~3u), vtpair::WordAt(a[1], i & ~3u))) {
                    ctx.Fail("%s seed %u (%s): byte +%#x differs: orig %02x ours %02x", what, seed,
                             pass == 0 ? "ctor" : "dtor", i, a[0][i], a[1][i]);
                    failed = true;
                    break;
                }
            }
        }
        if (failed) break;
    }
}

// ---- Lifecycle: ctor 0x95b137, dtor 0x95b1d5, deleting dtor 0x95b213, factory 0x95b2b2 ----

DIFF_TEST(cGZWinOptGrp_Construct, 0x95b137) { Lifetime(ctx, "Construct", true, false, true, false); }
DIFF_TEST(cGZWinOptGrp_Destroy, 0x95b1d5) { Lifetime(ctx, "Destroy", false, false, true, false); }

DIFF_TEST(cGZWinOptGrp_Create, 0x95b2b2)
{
    GameHeap heap;
    for (uint32_t seed = 0; seed < 30; ++seed) {
        cIGZWinOptGrp *faces[2] = {};
        uint8_t bytes[2][cGZWinOptGrp::kSize] = {};
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    gWm.Reset<fx_slots::cIGZWinMgr>(14);
                    for (unsigned s : {29u, 30u, 31u}) gWm.Returns(s, 0u);
                },
                [&] {
                    faces[side] = side == 0 ? ctx.Original<cIGZWinOptGrp *(__cdecl *)()>(0x95b2b2)()
                                            : cGZWinOptGrp::Create();
                    if (!faces[side]) return;
                    auto *const base = reinterpret_cast<uint8_t *>(faces[side]) - 0xf8;
                    std::memcpy(bytes[side], base, cGZWinOptGrp::kSize);
                    const uint32_t wm = P(&gWm);
                    std::memcpy(base + 0x04, &wm, 4);
                    if (side == 0) Orig(ctx, 0x95b213, base, 1u);
                    else delete reinterpret_cast<cGZWinOptGrp *>(base);
                });
            if (!faces[side]) {
                ctx.Fail("Create seed %u side %d returned null", seed, side);
                return;
            }
        }
        if (!vtpair::Same(vtpair::WordAt(bytes[0], 0), vtpair::WordAt(bytes[1], 0)) ||
            !vtpair::Same(vtpair::WordAt(bytes[0], 0xf8), vtpair::WordAt(bytes[1], 0xf8))) {
            ctx.Fail("Create seed %u vtable mismatch", seed);
            return;
        }
        if (std::memcmp(bytes[0] + 0xfc, bytes[1] + 0xfc, 0x10e - 0xfc) != 0 ||
            std::memcmp(bytes[0] + 0x110, bytes[1] + 0x110, cGZWinOptGrp::kSize - 0x110) != 0) {
            ctx.Fail("Create seed %u fields differ", seed);
            return;
        }
        ++ctx.cases;
    }
}

DIFF_TEST(cGZWinOptGrp_DeletingDtor, 0x95b213)
{
    GameHeap heap;
    for (uint32_t seed = 0; seed < 24; ++seed) {
        const bool freeMem = (seed % 2 == 0);
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] { Build(seed); },
                [&] {
                    auto *mem = static_cast<uint8_t *>(::operator new(cGZWinOptGrp::kSize));
                    if (side == 0) Orig(ctx, 0x95b137, mem);
                    else new (mem) cGZWinOptGrp();
                    auto *opt = reinterpret_cast<cGZWinOptGrp *>(mem);
                    opt->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gWm);
                    if (seed & 2) opt->mBackImage = reinterpret_cast<cIGZLegacyImage *>(&gImages[0]);
                    if (seed & 4) {
                        uint32_t p = P(&gFonts[0]);
                        std::memcpy(&opt->mLabelFont, &p, 4);
                    }
                    if (freeMem) {
                        if (side == 0) Orig(ctx, 0x95b213, mem, 1u);
                        else delete opt;
                    } else {
                        if (side == 0) Orig(ctx, 0x95b213, mem, 0u);
                        else opt->~cGZWinOptGrp();
                        ::operator delete(mem);
                    }
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "DeletingDtor", seed, errors)) break;
    }
}

// ---- QueryInterface 0x95b829 (and +0xf8 thunk 0x95b861) ----

DIFF_TEST(cGZWinOptGrp_QueryInterface, 0x95b829)
{
    const uint32_t iids[] = {cIGZWinOptGrp::kIID, 1u, 0x22ba0121u, 0xe98b2f57u, 0x12345678u};
    Compare(ctx, "QueryInterface", 60, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t riid = iids[seed % 5];
        const bool nullOut = (riid == cIGZWinOptGrp::kIID && (seed / 5) % 2 == 1);
        const bool viaFace = (seed / 10) % 2 == 1;
        void *outPtr = reinterpret_cast<void *>(uintptr_t(0xaaaa5555u));
        void **ppv = nullOut ? nullptr : &outPtr;
        uint32_t res = 0;
        if (side == 0) {
            res = viaFace ? Orig(ctx, 0x95b861, gBlock + 0xf8, riid, ppv) : Orig(ctx, 0x95b829, gBlock, riid, ppv);
        } else {
            res = uint32_t(Obj()->cGZWinOptGrp::QueryInterface(riid, ppv));
        }
        drawfx::Note("ret", res & 0xffu);
        drawfx::Note("out", drawfx::Norm(P(outPtr)));
    });
}

// ---- Folded & trivial face accessors (0x5b8509, 0x95b544/0x936a5c, 0x148ba0, 0x1eefc0, 0x18a7a0) ----

DIFF_TEST(cGZWinOptGrp_FaceAccessors, 0x5b8509)
{
    cGZWinOptGrp obj;
    cIGZWinOptGrp *face = static_cast<cIGZWinOptGrp *>(&obj);
    if (face->GetWindow() != reinterpret_cast<ifaces::cIGZWin *>(static_cast<cGZWin *>(&obj))) {
        ctx.Fail("GetWindow mismatch");
    }

    // Verify cIGZWinOptGrp::IsFlagSet (slot 4, mOptGrpFlags) and cGZWin::IsFlagSet (slot 82, mFlags) are independent.
    obj.mFlags = 0x2u;
    obj.mOptGrpFlags = 0x8u;
    if (!static_cast<cGZWin *>(&obj)->IsFlagSet(0x2u) || static_cast<cGZWin *>(&obj)->IsFlagSet(0x8u) ||
        !face->IsFlagSet(0x8u) || face->IsFlagSet(0x2u)) {
        ctx.Fail("IsFlagSet disambiguation mismatch");
    }

    obj.mSelection = 0x12345678u;
    if (face->GetInitialSelection() != 0x12345678) ctx.Fail("GetInitialSelection mismatch");

    if (!face->SetUnidentified100(0xdeadcafeu) || obj.mUnidentified100 != 0xdeadcafeu) {
        ctx.Fail("SetUnidentified100 mismatch");
    }
    if (face->UnidentifiedSlot33(0x42u) || face->UnidentifiedSlot34(0x43u)) {
        ctx.Fail("UnidentifiedSlot33/34 returned true");
    }
    ++ctx.cases;
}

// ---- cGZWin overrides: OnKeyDown 0x937545, OnKeyUp 0x93755f, OnCommand 0x95b2d9 ----

DIFF_TEST(cGZWinOptGrp_OnKeyDownUp, 0x937545)
{
    Compare(ctx, "OnKeyDownUp", 40, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t key = seed * 17u + 3u;
        const uint32_t mod = seed * 31u + 1u;
        const bool isUp = (seed % 2 == 1);
        uint32_t res = 0;
        if (isUp) {
            res = side == 0 ? Orig(ctx, 0x93755f, Obj(), key, mod) : uint32_t(Obj()->cGZWinOptGrp::OnKeyUp(key, mod));
        } else {
            res = side == 0 ? Orig(ctx, 0x937545, Obj(), key, mod) : uint32_t(Obj()->cGZWinOptGrp::OnKeyDown(key, mod));
        }
        drawfx::Note("ret", res & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_OnCommand, 0x95b2d9)
{
    Compare(ctx, "OnCommand", 40, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t cmd = (seed % 2 == 0) ? cGZWinOptGrp::kCommandButtonClick : (seed * 997u);
        const uint32_t param = (seed % 3 == 0) ? 102u : 999u;
        const uint32_t res =
            side == 0 ? Orig(ctx, 0x95b2d9, Obj(), cmd, param) : uint32_t(Obj()->cGZWinOptGrp::OnCommand(cmd, param));
        drawfx::Note("ret", res & 0xffu);
    });
}

// ---- Draw 0x95b2fb ----

DIFF_TEST(cGZWinOptGrp_Draw, 0x95b2fb)
{
    Compare(ctx, "Draw", 80, [&](int side, uint32_t, std::mt19937 &) {
        const uint32_t res = side == 0 ? Orig(ctx, 0x95b2fb, Obj()) : uint32_t(Obj()->cGZWinOptGrp::Draw());
        drawfx::Note("ret", res & 0xffu);
    });
}

// ---- Activate 0x95b59e, Teardown 0x95bcc3 ----

DIFF_TEST(cGZWinOptGrp_Activate, 0x95b59e)
{
    ScopedImageBytes<4> saveFw(0x10c9378);
    Compare(ctx, "Activate", 120, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t fw = (seed % 5 == 0) ? 0u : P(&gFramework);
        std::memcpy(GameAddress<uint8_t>(0x10c9378), &fw, 4);
        if (seed % 4 == 0) gWin.value[7] |= cGZWin::kFlagActivated;
        else gWin.value[7] &= ~cGZWin::kFlagActivated;
        if (seed % 3 == 0) Set32(0x120, 0);
        if (seed % 3 == 1) Set32(0x124, 0);
        const uint32_t res = side == 0 ? Orig(ctx, 0x95b59e, Obj()) : uint32_t(Obj()->cGZWinOptGrp::Activate());
        drawfx::Note("ret", res & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_Teardown, 0x95bcc3)
{
    Compare(ctx, "Teardown", 40, [&](int side, uint32_t, std::mt19937 &) {
        const uint32_t res = side == 0 ? Orig(ctx, 0x95bcc3, Obj()) : uint32_t(Obj()->cGZWinOptGrp::Teardown());
        drawfx::Note("ret", res & 0xffu);
    });
}

// ---- SetArea 0x95b86c, SetFlag (cGZWin) 0x95ba91, SetCaption 0x95b9d9 ----

DIFF_TEST(cGZWinOptGrp_SetArea, 0x95b86c)
{
    Compare(ctx, "SetArea", 100, [&](int side, uint32_t seed, std::mt19937 &rng) {
        const int32_t l = Small(rng, -50, 100);
        const int32_t t = Small(rng, -50, 100);
        int32_t r = l + Small(rng, -20, 300);
        int32_t b = t + Small(rng, -20, 300);
        if (seed % 7 == 0) {
            r = l + int32_t(gWin.ret[49]);
            b = t + int32_t(gWin.ret[50]);
        } else if (seed % 7 == 1) {
            r = l - 5;
            b = t - 5;
        }
        if (side == 0) Orig(ctx, 0x95b86c, Obj(), l, t, r, b);
        else Obj()->cGZWinOptGrp::SetArea(l, t, r, b);
    });
}

DIFF_TEST(cGZWinOptGrp_WinSetFlag, 0x95ba91)
{
    Compare(ctx, "WinSetFlag", 50, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t mask = (seed % 3 == 0) ? 4u : cGZWin::kFlagEnabled;
        const uint32_t val = (seed % 2 == 0) ? 0x12340001u : 0x56780000u;
        const uint32_t res =
            side == 0 ? Orig(ctx, 0x95ba91, Obj(), mask, val) : Obj()->cGZWinOptGrp::SetFlag(mask, val);
        drawfx::Note("ret", res);
    });
}

DIFF_TEST(cGZWinOptGrp_SetCaption, 0x95b9d9)
{
    Compare(
        ctx, "SetCaption", 40,
        [&](int side, uint32_t seed, std::mt19937 &) {
            auto *cap = reinterpret_cast<cRZString *>(gBlock + 0x60);
            cap->Construct();
            cRZString str;
            str.Construct();
            str.FromChar(seed % 2 == 0 ? "Hello" : "Option Group");
            const auto *arg = reinterpret_cast<const cIGZString *>(&str);
            // cGZWin::SetCaption (0x932bdd) is void in the original (leaves eax indeterminate), so compare side effects.
            if (side == 0) Orig(ctx, 0x95b9d9, Obj(), arg);
            else Obj()->cGZWinOptGrp::SetCaption(arg);
            drawfx::Note("cap.len", cap->Strlen());
            str.Destruct();
            cap->Destruct();
        },
        false);
}

// ---- cIGZWinOptGrp::SetFlag 0x95c4d1 (thunk 0x95bbc8) ----

DIFF_TEST(cGZWinOptGrp_OptSetFlag, 0x95c4d1)
{
    ScopedImageBytes<4> saveFw(0x10c9378);
    const uint32_t masks[] = {cIGZWinOptGrp::kFlagMainCaption, cIGZWinOptGrp::kFlagItemCaption,
                              cIGZWinOptGrp::kFlagDrawFill, cIGZWinOptGrp::kFlagOutline,
                              cGZWinOptGrp::kFlagCustomLabelNormalColor};
    Compare(ctx, "OptSetFlag", 80, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t fw = (seed % 4 == 0) ? 0u : P(&gFramework);
        std::memcpy(GameAddress<uint8_t>(0x10c9378), &fw, 4);
        const uint32_t mask = masks[seed % 5];
        const bool on = (seed / 5) % 2 == 1;
        const uint32_t rawOn = (seed * 0x100u) | uint32_t(on);
        const uint32_t res =
            side == 0 ? Orig(ctx, 0x95c4d1, Obj(), mask, rawOn) : uint32_t(Obj()->cGZWinOptGrp::SetFlag(mask, on));
        drawfx::Note("ret", res & 0xffu);
    });
}

// ---- Gutters 0x95bb00 / 0x95b4e5 ----

DIFF_TEST(cGZWinOptGrp_Gutters, 0x95bb00)
{
    Compare(ctx, "Gutters", 40, [&](int side, uint32_t seed, std::mt19937 &) {
        const int32_t gx = int32_t(seed * 37u + 1u);
        const int32_t gy = int32_t(seed * 53u + 2u);
        int32_t ox = -1, oy = -1;
        const uint32_t r1 =
            side == 0 ? Orig(ctx, 0x95bb00, Face(), gx, gy) : uint32_t(Obj()->cGZWinOptGrp::SetGutters(gx, gy));
        const uint32_t r2 =
            side == 0 ? Orig(ctx, 0x95b4e5, Face(), &ox, &oy) : uint32_t(Obj()->cGZWinOptGrp::GetGutters(&ox, &oy));
        drawfx::Note("r1", r1 & 0xffu);
        drawfx::Note("r2", r2 & 0xffu);
        drawfx::Note("ox", uint32_t(ox));
        drawfx::Note("oy", uint32_t(oy));
    });
}

DIFF_TEST(cGZWinOptGrp_GetGutters, 0x95b4e5)
{
    Compare(ctx, "GetGutters", 20, [&](int side, uint32_t, std::mt19937 &) {
        int32_t ox = -1, oy = -1;
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b4e5, Face(), &ox, &oy) : uint32_t(Obj()->cGZWinOptGrp::GetGutters(&ox, &oy));
        drawfx::Note("ret", r & 0xffu);
        drawfx::Note("ox", uint32_t(ox));
        drawfx::Note("oy", uint32_t(oy));
    });
}

// ---- Fonts: 0x95bb1b, 0x95b963, 0x95b4fe, 0x95bb95, 0x95b453, 0x95b9a6 ----

DIFF_TEST(cGZWinOptGrp_LabelFont, 0x95bb1b)
{
    Compare(ctx, "LabelFont", 40, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t fontArg = (seed % 3 == 0) ? 0u : P(&gFonts[seed % 2]);
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95bb1b, Face(), fontArg)
                      : uint32_t(Obj()->cGZWinOptGrp::SetLabelFont(
                            reinterpret_cast<cIGZFont *>(static_cast<uintptr_t>(fontArg))));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_LabelFontId, 0x95bb95)
{
    ScopedImageBytes<4> saveCache(0x10f51b0);
    Compare(ctx, "LabelFontId", 30, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t cm = P(&gCtrlMgr);
        std::memcpy(GameAddress<uint8_t>(0x10f51b0), &cm, 4);
        const uint32_t fontId = (seed % 2 == 0) ? 0u : (0x2000u + seed);
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95bb95, Face(), fontId) : uint32_t(Obj()->cGZWinOptGrp::SetLabelFontId(fontId));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_GetLabelFontId, 0x95b4fe)
{
    Compare(ctx, "GetLabelFontId", 16, [&](int side, uint32_t, std::mt19937 &) {
        uint32_t outId = 0xdeadbeefu;
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b4fe, Face(), &outId) : uint32_t(Obj()->cGZWinOptGrp::GetLabelFontId(&outId));
        drawfx::Note("ret", r & 0xffu);
        drawfx::Note("id", outId);
    });
}

DIFF_TEST(cGZWinOptGrp_ButtonFont, 0x95b963)
{
    Compare(ctx, "ButtonFont", 40, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t fontArg = (seed % 3 == 0) ? 0u : P(&gFonts[seed % 2]);
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b963, Face(), fontArg)
                      : uint32_t(Obj()->cGZWinOptGrp::SetButtonFont(
                            reinterpret_cast<cIGZFont *>(static_cast<uintptr_t>(fontArg))));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_ButtonFontId, 0x95b9a6)
{
    ScopedImageBytes<4> saveCache(0x10f51b0);
    Compare(ctx, "ButtonFontId", 30, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t cm = P(&gCtrlMgr);
        std::memcpy(GameAddress<uint8_t>(0x10f51b0), &cm, 4);
        const uint32_t fontId = (seed % 2 == 0) ? 0u : (0x4000u + seed);
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b9a6, Face(), fontId) : uint32_t(Obj()->cGZWinOptGrp::SetButtonFontId(fontId));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_GetButtonFontId, 0x95b453)
{
    Compare(ctx, "GetButtonFontId", 16, [&](int side, uint32_t, std::mt19937 &) {
        uint32_t outId = 0xdeadbeefu;
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b453, Face(), &outId) : uint32_t(Obj()->cGZWinOptGrp::GetButtonFontId(&outId));
        drawfx::Note("ret", r & 0xffu);
        drawfx::Note("id", outId);
    });
}

// ---- Colors: 0x95bad9, 0x95b4b2, 0x95b48e, 0x95b461, 0x95ba37, 0x95ba22, 0x95b269, 0x95bbd3, 0x95b54f ----

DIFF_TEST(cGZWinOptGrp_SetColor, 0x95bad9)
{
    Compare(ctx, "SetColor", 27, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t idx = seed % 9;
        const uint32_t col = seed * 0x13579bu;
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95bad9, Face(), idx, col) : uint32_t(Obj()->cGZWinOptGrp::SetColor(idx, col));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_GetColor, 0x95b4b2)
{
    Compare(ctx, "GetColor", 33, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t idx = seed % 11;
        uint32_t out = 0x99u;
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b4b2, Face(), idx, &out) : uint32_t(Obj()->cGZWinOptGrp::GetColor(idx, &out));
        drawfx::Note("ret", r & 0xffu);
        drawfx::Note("out", out);
    });
}

DIFF_TEST(cGZWinOptGrp_GetColorRGB, 0x95b48e)
{
    Compare(ctx, "GetColorRGB", 33, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t idx = seed % 11;
        uint32_t out = 0x77u;
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b48e, Face(), idx, &out) : uint32_t(Obj()->cGZWinOptGrp::GetColorRGB(idx, &out));
        drawfx::Note("ret", r & 0xffu);
        drawfx::Note("out", out);
    });
}

DIFF_TEST(cGZWinOptGrp_GetColorRGBValue, 0x95b461)
{
    Compare(ctx, "GetColorRGBValue", 33, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t idx = seed % 11;
        uint32_t out = 0x88u;
        const uint32_t r = side == 0 ? Orig(ctx, 0x95b461, Face(), idx, &out)
                                     : uint32_t(Obj()->cGZWinOptGrp::GetColorRGBValue(idx, &out));
        drawfx::Note("ret", r & 0xffu);
        drawfx::Note("out", out);
    });
}

DIFF_TEST(cGZWinOptGrp_SetColorRGB, 0x95ba37)
{
    Compare(ctx, "SetColorRGB", 36, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t idx = seed % 9;
        const uint32_t col = (seed * 0x010203u) & 0x00ffffffu;
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95ba37, Face(), idx, col) : uint32_t(Obj()->cGZWinOptGrp::SetColorRGB(idx, col));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_SetColorRGBValue, 0x95ba22)
{
    Compare(ctx, "SetColorRGBValue", 27, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t idx = seed % 9;
        const uint32_t col = seed * 0x2468acu;
        const uint32_t r = side == 0 ? Orig(ctx, 0x95ba22, Face(), idx, col)
                                     : uint32_t(Obj()->cGZWinOptGrp::SetColorRGBValue(idx, col));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_ResetColor, 0x95b269)
{
    Compare(ctx, "ResetColor", 40, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t idx = seed % 8;
        const uint32_t r = side == 0 ? Orig(ctx, 0x95b269, Face(), idx) : uint32_t(Obj()->cGZWinOptGrp::ResetColor(idx));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_OutlineColors, 0x95bbd3)
{
    Compare(ctx, "SetOutlineColors", 24, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t c0 = seed * 11u + 1u, c1 = seed * 13u + 2u, c2 = seed * 17u + 3u, c3 = seed * 19u + 4u;
        const uint32_t r = side == 0 ? Orig(ctx, 0x95bbd3, Face(), c0, c1, c2, c3)
                                     : uint32_t(Obj()->cGZWinOptGrp::SetOutlineColors(c0, c1, c2, c3));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_GetOutlineColors, 0x95b54f)
{
    Compare(ctx, "GetOutlineColors", 40, [&](int side, uint32_t seed, std::mt19937 &) {
        if (seed % 5 == 0) {
            for (int i = 5; i < 9; ++i) Set32(0x128 + i * 4, 0x102030u + uint32_t(i));
        }
        uint32_t out[4] = {1, 2, 3, 4};
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b54f, Face(), &out[0], &out[1], &out[2], &out[3])
                      : uint32_t(Obj()->cGZWinOptGrp::GetOutlineColors(&out[0], &out[1], &out[2], &out[3]));
        drawfx::Note("ret", r & 0xffu);
        for (int i = 0; i < 4; ++i) drawfx::Note("c", out[i]);
    });
}

// ---- Selection & options: 0x95bc1c, 0x95b61e, 0x95b759, 0x95b7a7, 0x95b7e8, 0x95b526, 0x95b93a ----

DIFF_TEST(cGZWinOptGrp_SetInitialSelection, 0x95bc1c)
{
    Compare(ctx, "SetInitialSelection", 50, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t id = (seed % 3 == 0) ? 102u : ((seed % 3 == 1) ? 101u : 999u);
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95bc1c, Face(), id) : uint32_t(Obj()->cGZWinOptGrp::SetInitialSelection(id));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_AddOption, 0x95b61e)
{
    ScopedImageBytes<4> saveFw(0x10c9378);
    Compare(ctx, "AddOption", 100, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t fw = (seed % 6 == 0) ? 0u : P(&gFramework);
        std::memcpy(GameAddress<uint8_t>(0x10c9378), &fw, 4);
        if (seed % 4 == 0) Set32(0x124, 0);
        cRZString label;
        label.Construct();
        label.FromChar("OptionA");
        const int32_t id = (seed % 5 == 0) ? 0 : ((seed % 5 == 1) ? 101 : int32_t(200 + seed));
        const int32_t unused = int32_t(seed * 7u);
        auto *img = (seed % 2 == 0) ? reinterpret_cast<cIGZLegacyImage *>(&gImages[0]) : nullptr;
        const int32_t rect[4] = {1, 2, 30, 40};
        const uint32_t r = side == 0 ? Orig(ctx, 0x95b61e, Face(), id, &label, unused, img, rect)
                                     : uint32_t(Obj()->cGZWinOptGrp::AddOption(id, &label, unused, img, rect));
        drawfx::Note("ret", r & 0xffu);
        label.Destruct();
    });
}

DIFF_TEST(cGZWinOptGrp_RemoveOption, 0x95b759)
{
    Compare(ctx, "RemoveOption", 40, [&](int side, uint32_t seed, std::mt19937 &) {
        if (seed % 4 == 0) {
            const uint32_t c = P(&gBtnWins[0]);
            SetChildrenList(&c, 1);
            gWin.value[6] = c;
        }
        const int32_t id = (seed % 2 == 0) ? 101 : 999;
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b759, Face(), id) : uint32_t(Obj()->cGZWinOptGrp::RemoveOption(id));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_MoveOption, 0x95b7a7)
{
    Compare(ctx, "MoveOption", 30, [&](int side, uint32_t seed, std::mt19937 &) {
        if (seed % 3 == 0) {
            const uint32_t c = P(&gBtnWins[0]);
            SetChildrenList(&c, 1);
            gWin.value[6] = c;
        }
        const int32_t id = (seed % 2 == 0) ? 101 : 999;
        const int32_t x = int32_t(seed * 3u), y = int32_t(seed * 5u);
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b7a7, Face(), id, x, y) : uint32_t(Obj()->cGZWinOptGrp::MoveOption(id, x, y));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_SetOptionSize, 0x95b7e8)
{
    Compare(ctx, "SetOptionSize", 30, [&](int side, uint32_t seed, std::mt19937 &) {
        if (seed % 3 == 0) {
            const uint32_t c = P(&gBtnWins[0]);
            SetChildrenList(&c, 1);
            gWin.value[6] = c;
        }
        const int32_t id = (seed % 2 == 0) ? 101 : 999;
        const int32_t x = int32_t(seed * 4u + 10u), y = int32_t(seed * 6u + 10u);
        const uint32_t r = side == 0 ? Orig(ctx, 0x95b7e8, Face(), id, x, y)
                                     : uint32_t(Obj()->cGZWinOptGrp::SetOptionSize(id, x, y));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_GetOption, 0x95b526)
{
    Compare(ctx, "GetOption", 30, [&](int side, uint32_t seed, std::mt19937 &) {
        const int32_t id = (seed % 3 == 0) ? 101 : ((seed % 3 == 1) ? 102 : 999);
        auto *opt = reinterpret_cast<cIGZWinOptionItem *>(uintptr_t(0x55aa55aau));
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b526, Face(), id, &opt) : uint32_t(Obj()->cGZWinOptGrp::GetOption(id, &opt));
        drawfx::Note("ret", r & 0xffu);
        drawfx::Note("opt", drawfx::Norm(P(opt)));
    });
}

DIFF_TEST(cGZWinOptGrp_SetBackImage, 0x95b93a)
{
    Compare(ctx, "SetBackImage", 30, [&](int side, uint32_t seed, std::mt19937 &) {
        auto *img = (seed % 2 == 0) ? reinterpret_cast<cIGZLegacyImage *>(&gImages[1]) : nullptr;
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b93a, Face(), img) : uint32_t(Obj()->cGZWinOptGrp::SetBackImage(img));
        drawfx::Note("ret", r & 0xffu);
    });
}

// ---- SizeToFit 0x95b235, GetSizeLimits 0x95b50c, SetAutofill 0x95b920, GetAutofill 0x95b43c ----

DIFF_TEST(cGZWinOptGrp_SizeToFit, 0x95b235)
{
    Compare(ctx, "SizeToFit", 30, [&](int side, uint32_t, std::mt19937 &) {
        const uint32_t r = side == 0 ? Orig(ctx, 0x95b235, Face()) : uint32_t(Obj()->cGZWinOptGrp::SizeToFit());
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_GetSizeLimits, 0x95b50c)
{
    Compare(ctx, "GetSizeLimits", 60, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t kids[4] = {P(&gBtnWins[0]), P(&gNonBtnWin), P(&gBtnWins[1]), P(&gBtnWins[2])};
        SetChildrenList(kids, seed % 5);
        int32_t out[4] = {};
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95b50c, Face(), out) : uint32_t(Obj()->cGZWinOptGrp::GetSizeLimits(out));
        drawfx::Note("ret", r & 0xffu);
        for (int i = 0; i < 4; ++i) drawfx::Note("lim", uint32_t(out[i]));
    });
}

DIFF_TEST(cGZWinOptGrp_Autofill, 0x95b920)
{
    const uint32_t sizes[] = {0u, 1u, 128u, 0xffffffffu, 0x80000000u};
    Compare(ctx, "SetAutofill", 30, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t type = seed % 3;
        const uint32_t size = sizes[seed % 5];
        if (side == 0) Orig(ctx, 0x95b920, Face(), type, size);
        else Obj()->cGZWinOptGrp::SetAutofill(type, size);
        uint32_t ot = 0, os = 0;
        const uint32_t r = side == 0 ? Orig(ctx, 0x95b43c, Face(), &ot, &os)
                                     : uint32_t(Obj()->cGZWinOptGrp::GetAutofill(&ot, &os));
        drawfx::Note("ret", r & 0xffu);
        drawfx::Note("t", ot);
        drawfx::Note("s", os);
    });
}

DIFF_TEST(cGZWinOptGrp_GetAutofill, 0x95b43c)
{
    Compare(ctx, "GetAutofill", 16, [&](int side, uint32_t, std::mt19937 &) {
        uint32_t ot = 0, os = 0;
        const uint32_t r = side == 0 ? Orig(ctx, 0x95b43c, Face(), &ot, &os)
                                     : uint32_t(Obj()->cGZWinOptGrp::GetAutofill(&ot, &os));
        drawfx::Note("ret", r & 0xffu);
        drawfx::Note("t", ot);
        drawfx::Note("s", os);
    });
}

// ---- Internal helpers & callbacks: 0x95bd09, 0x95bdcf, 0x95be7e, 0x95c08e, 0x95c298, 0x95c34c,
//      0x95c53b, 0x95c563, 0x95c5d7, 0x95c63d, 0x95bf81, 0x95c060, 0x95c06e ----

DIFF_TEST(cGZWinOptGrp_EnsureButtonFont, 0x95bd09)
{
    ScopedImageBytes<4> saveFw(0x10c9378);
    Compare(ctx, "EnsureButtonFont", 60, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t fw = (seed % 5 == 0) ? 0u : P(&gFramework);
        std::memcpy(GameAddress<uint8_t>(0x10c9378), &fw, 4);
        if (seed % 2 == 0) Set32(0x124, 0);
        if (seed % 3 == 0) gCtrlMgr.value[0] = 0;
        if (seed % 4 == 0) gCtrlMgr.value[1] = 0;
        const uint32_t r = side == 0 ? Orig(ctx, 0x95bd09, Obj()) : uint32_t(Obj()->EnsureButtonFont());
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_EnsureLabelFont, 0x95bdcf)
{
    ScopedImageBytes<4> saveFw(0x10c9378);
    Compare(ctx, "EnsureLabelFont", 60, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t fw = (seed % 5 == 0) ? 0u : P(&gFramework);
        std::memcpy(GameAddress<uint8_t>(0x10c9378), &fw, 4);
        if (seed % 2 == 0) Set32(0x120, 0);
        if (seed % 3 == 0) gCtrlMgr.value[0] = 0;
        if (seed % 4 == 0) gCtrlMgr.value[1] = 0;
        const uint32_t r = side == 0 ? Orig(ctx, 0x95bdcf, Obj()) : uint32_t(Obj()->EnsureLabelFont());
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_CreateCaptionLabel, 0x95be7e)
{
    ScopedImageBytes<4> saveFw(0x10c9378);
    Compare(ctx, "CreateCaptionLabel", 60, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t fw = (seed % 5 == 0) ? 0u : P(&gFramework);
        std::memcpy(GameAddress<uint8_t>(0x10c9378), &fw, 4);
        if (seed % 3 == 0) Set32(0x120, 0);
        const uint32_t r = side == 0 ? Orig(ctx, 0x95be7e, Obj()) : uint32_t(Obj()->CreateCaptionLabel());
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_ComputeAutomaticSizeLimits, 0x95c08e)
{
    Compare(ctx, "ComputeAutomaticSizeLimits", 80, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t kids[5] = {P(&gBtnWins[0]), P(&gNonBtnWin), P(&gBtnWins[1]), P(&gBtnWins[2]),
                                  P(&gBtnWins[3])};
        SetChildrenList(kids, seed % 6);
        if (seed % 3 == 0) Set32(0x108, 40);
        int32_t out[4] = {};
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95c08e, Obj(), out) : uint32_t(Obj()->ComputeAutomaticSizeLimits(out));
        drawfx::Note("ret", r & 0xffu);
        for (int i = 0; i < 4; ++i) drawfx::Note("lim", uint32_t(out[i]));
    });
}

DIFF_TEST(cGZWinOptGrp_ComputeManualSizeLimits, 0x95c298)
{
    Compare(ctx, "ComputeManualSizeLimits", 40, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t kids[4] = {P(&gBtnWins[0]), P(&gNonBtnWin), P(&gBtnWins[1]), P(&gBtnWins[2])};
        SetChildrenList(kids, seed % 5);
        int32_t out[4] = {};
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95c298, Obj(), out) : uint32_t(Obj()->ComputeManualSizeLimits(out));
        drawfx::Note("ret", r & 0xffu);
        for (int i = 0; i < 4; ++i) drawfx::Note("lim", uint32_t(out[i]));
    });
}

DIFF_TEST(cGZWinOptGrp_LayoutChildren, 0x95c34c)
{
    Compare(ctx, "LayoutChildren", 80, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t kids[5] = {P(&gBtnWins[0]), P(&gNonBtnWin), P(&gBtnWins[1]), P(&gBtnWins[2]),
                                  P(&gBtnWins[3])};
        SetChildrenList(kids, seed % 6);
        const int32_t w = 200;
        const int32_t h = (seed % 3 == 0) ? 45 : 180;
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95c34c, Obj(), w, h) : uint32_t(Obj()->LayoutChildren(w, h));
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_ApplyButtonColors, 0x95c53b)
{
    Compare(ctx, "ApplyButtonColors", 20, [&](int side, uint32_t, std::mt19937 &) {
        if (side == 0) Orig(ctx, 0x95c53b, Obj());
        else Obj()->ApplyButtonColors();
    });
}

DIFF_TEST(cGZWinOptGrp_UpdateButtonColorFlags, 0x95c563)
{
    Compare(ctx, "UpdateButtonColorFlags", 40, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t fontRgb = (gFonts[1].ret[12] ^ 0x1133aa55u) | 0xff000000u;
        if (seed & 1) Set32(0x130, fontRgb);
        if (seed & 2) Set32(0x134, fontRgb);
        if (seed & 4) Set32(0x138, fontRgb);
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95c563, Obj()) : uint32_t(Obj()->UpdateButtonColorFlags());
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_UpdateLabelColorFlags, 0x95c5d7)
{
    Compare(ctx, "UpdateLabelColorFlags", 40, [&](int side, uint32_t seed, std::mt19937 &) {
        const uint32_t fontRgb = (gFonts[0].ret[12] ^ 0x1133aa55u) | 0xff000000u;
        if (seed & 1) Set32(0x128, fontRgb);
        if (seed & 2) Set32(0x12c, fontRgb);
        const uint32_t r =
            side == 0 ? Orig(ctx, 0x95c5d7, Obj()) : uint32_t(Obj()->UpdateLabelColorFlags());
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_ApplyLabelColors, 0x95c63d)
{
    Compare(ctx, "ApplyLabelColors", 60, [&](int side, uint32_t seed, std::mt19937 &) {
        if (seed % 2 == 0) gWin.value[7] |= cGZWin::kFlagEnabled;
        else gWin.value[7] &= ~cGZWin::kFlagEnabled;
        const uint32_t r = side == 0 ? Orig(ctx, 0x95c63d, Obj()) : uint32_t(Obj()->ApplyLabelColors());
        drawfx::Note("ret", r & 0xffu);
    });
}

DIFF_TEST(cGZWinOptGrp_ApplyButtonColorsCallback, 0x95bf81)
{
    using CbFn = bool(__cdecl *)(cIGZWin *, uint32_t, void *, void *);
    auto orig = ctx.Original<CbFn>(0x95bf81);

    Compare(
        ctx, "ApplyButtonColorsCallback", 40,
        [&](int side, uint32_t seed, std::mt19937 &) {
            uint32_t colors[9];
            for (int i = 0; i < 9; ++i) colors[i] = seed * 101u + uint32_t(i) * 7u;
            Fake parent, optFace;
            parent.Reset<fx_slots::cIGZWin>(50);
            optFace.Reset<kOptGrpFace>(51);
            parent.value[0] = (seed % 5 == 0) ? 0u : P(&optFace);
            parent.On(0, OptGrpParentQI);
            optFace.value[0] = ((seed & 1) ? cGZWinOptGrp::kFlagCustomButtonNormalColor : 0u) |
                               ((seed & 2) ? cGZWinOptGrp::kFlagCustomButtonHilitedColor : 0u) |
                               ((seed & 4) ? cGZWinOptGrp::kFlagCustomButtonDisabledColor : 0u);
            optFace.On(4, OptGrpFaceIsFlagSet);
            auto *pWin = reinterpret_cast<cIGZWin *>(&parent);
            const uint32_t r =
                side == 0 ? uint32_t(orig(pWin, cIGZWinBtn::kIID, &gBtnFaces[0], colors))
                          : uint32_t(cGZWinOptGrp::ApplyButtonColorsCallback(pWin, cIGZWinBtn::kIID, &gBtnFaces[0],
                                                                             colors));
            drawfx::Note("ret", r & 0xffu);
        },
        false);
}

DIFF_TEST(cGZWinOptGrp_SetChildFontCallback, 0x95c060)
{
    using CbFn = bool(__cdecl *)(cIGZWin *, uint32_t, void *, void *);
    auto orig = ctx.Original<CbFn>(0x95c060);

    Compare(
        ctx, "SetChildFontCallback", 16,
        [&](int side, uint32_t seed, std::mt19937 &) {
            gBtnFaces[0].Returns(19, seed % 2);
            void *font = (seed % 3 == 0) ? nullptr : static_cast<void *>(&gFonts[0]);
            const uint32_t r =
                side == 0 ? uint32_t(orig(nullptr, cIGZWinBtn::kIID, &gBtnFaces[0], font))
                          : uint32_t(cGZWinOptGrp::SetChildFontCallback(nullptr, cIGZWinBtn::kIID, &gBtnFaces[0], font));
            drawfx::Note("ret", r & 0xffu);
        },
        false);
}

DIFF_TEST(cGZWinOptGrp_SetChildEnabledCallback, 0x95c06e)
{
    using CbFn = bool(__cdecl *)(cIGZWin *, uint32_t, void *, void *);
    auto orig = ctx.Original<CbFn>(0x95c06e);

    Compare(
        ctx, "SetChildEnabledCallback", 16,
        [&](int side, uint32_t seed, std::mt19937 &) {
            uint32_t val = (seed % 2 == 0) ? 0x12340001u : 0x56780000u;
            const uint32_t r =
                side == 0 ? uint32_t(orig(nullptr, cIGZWinBtn::kIID, &gBtnFaces[0], &val))
                          : uint32_t(cGZWinOptGrp::SetChildEnabledCallback(nullptr, cIGZWinBtn::kIID, &gBtnFaces[0],
                                                                           &val));
            drawfx::Note("ret", r & 0xffu);
        },
        false);
}

} // namespace
