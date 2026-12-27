// Differential tests for cGZWinLineInput (src/ui/cGZWinLineInput.*), through drawfx recording fakes (tests/drawfx.h).
// Every case builds the same randomized object and fake world twice, runs the original on side 0 and ours on side 1,
// and compares the call log, return values, out-parameters, refcounts, and post-call object bytes.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cIGZFont.h"
#include "rz/cRZString.h"
#include "ui/cGZWinLineInput.h"
#include "vt_pairs.h"
#include "win_messages.h"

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

constexpr std::array<Slot, 173> MakeLineInputWinSlots()
{
    std::array<Slot, 173> s{};
    for (size_t i = 0; i < 173; ++i) s[i] = fx_slots::cIGZWin.slots[i];
    return s;
}
constexpr std::array<Slot, 173> kLineInputWinSlots = MakeLineInputWinSlots();
constexpr Iface kLineInputWin{"cGZWinLineInput", 173, kLineInputWinSlots.data()};

constexpr Slot kLineInputFaceSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ia"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {0, Ret::Int, true, "GetWindow", ""},
    {1, Ret::Int, true, "SetFont", "i"},
    {2, Ret::Int, true, "SetColor", "ii"},
    {1, Ret::Int, true, "SetNormalColor", "i"},
    {2, Ret::Int, true, "GetColor", "ia"},
    {1, Ret::Int, true, "ResetColor", "i"},
    {1, Ret::Int, true, "SetFilled", "b"},
    {0, Ret::Int, true, "IsFilled", ""},
    {1, Ret::Int, true, "SetOutlineStyle", "i"},
    {1, Ret::Int, true, "GetOutlineStyle", "a"},
    {1, Ret::Int, true, "SetPrimaryBorderColor", "i"},
    {2, Ret::Int, true, "SetBorderColor", "ii"},
    {2, Ret::Int, true, "GetBorderColor", "ia"},
    {1, Ret::Int, true, "SetOutlined", "b"},
    {1, Ret::Int, true, "SetHighlightFillColor", "i"},
    {1, Ret::Int, true, "GetHighlightFillColor", "a"},
    {1, Ret::Int, true, "SetHighlightFillAlpha", "f"},
    {1, Ret::Int, true, "GetHighlightFillAlpha", "a"},
    {1, Ret::Int, true, "GetText", "a"},
    {1, Ret::Int, true, "SetTextFromChars", "a"},
    {1, Ret::Int, true, "SetText", "a"},
    {1, Ret::Int, true, "SetTextRef", "a"},
    {1, Ret::Int, true, "SetCaretPosition", "i"},
    {1, Ret::Int, true, "GetCaretPosition", "a"},
    {0, Ret::Int, true, "IsEditable", ""},
    {1, Ret::Int, true, "SetEditable", "i"},
    {1, Ret::Int, true, "SetCharLimit", "i"},
    {1, Ret::Int, true, "GetCharLimit", "a"},
    {2, Ret::Int, true, "SetSelection", "ii"},
    {2, Ret::Int, true, "GetSelection", "aa"},
    {4, Ret::Int, true, "SetGutterRect", "iiii"},
    {4, Ret::Int, true, "GetGutterRect", "aaaa"},
    {1, Ret::Int, true, "GetSizeLimits", "a"},
    {2, Ret::Int, true, "SetSound", "ii"},
    {1, Ret::Int, true, "PlaySound", "i"},
};
constexpr Iface kLineInputFace{"cIGZWinLineInput", 38, kLineInputFaceSlots};

constexpr std::array<Slot, 54> MakeFontSlots()
{
    std::array<Slot, 54> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[37] = {2, Ret::Int, true, "GetLineHeight", "ii"};
    s[42] = {4, Ret::Int, true, "FitChars", "aiia"};
    s[49] = {2, Ret::Int, true, "GetWidth", "ai"};
    s[52] = {9, Ret::Int, true, "DrawText", "aiisiiiaa"};
    return s;
}
constexpr std::array<Slot, 54> kFontSlots = MakeFontSlots();
constexpr Iface kFont{"cIGZFont", 54, kFontSlots.data()};

constexpr std::array<Slot, 33> MakeCtrlMgrSlots()
{
    std::array<Slot, 33> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[5] = {1, Ret::Int, true, "GetFont", "i"};
    s[32] = {1, Ret::Int, true, "GetColor", "i"};
    return s;
}
constexpr std::array<Slot, 33> kCtrlMgrSlots = MakeCtrlMgrSlots();
constexpr Iface kCtrlMgr{"cIGZWinCtrlMgr", 33, kCtrlMgrSlots.data()};

constexpr std::array<Slot, 10> MakeCursorMgrSlots()
{
    std::array<Slot, 10> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[9] = {1, Ret::Int, true, "GetCursor", "i"};
    return s;
}
constexpr std::array<Slot, 10> kCursorMgrSlots = MakeCursorMgrSlots();
constexpr Iface kCursorMgr{"cIGZCursorManager", 10, kCursorMgrSlots.data()};

constexpr std::array<Slot, 14> MakeSndSysSlots()
{
    std::array<Slot, 14> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[12] = {1, Ret::Int, true, "QueueEvent", "a"};
    s[13] = {7, Ret::Int, true, "CreateEvent", "iiaiiii"};
    return s;
}
constexpr std::array<Slot, 14> kSndSysSlots = MakeSndSysSlots();
constexpr Iface kSndSys{"cIGZSndSys", 14, kSndSysSlots.data()};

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

constexpr Slot kUnknownIfaceSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ia"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
};
constexpr Iface kUnknownIface{"cIGZUnknown", 3, kUnknownIfaceSlots};

constexpr std::array<Slot, 32> MakeBufferSlots()
{
    std::array<Slot, 32> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[30] = {3, Ret::Int, true, "ConvertRGBValueToNative", "bbb"};
    s[31] = {4, Ret::Int, true, "ConvertNativeValueToRGB", "uaaa"};
    return s;
}
constexpr std::array<Slot, 32> kBufferSlots = MakeBufferSlots();
constexpr Iface kBuffer{"cIGZBuffer", 32, kBufferSlots.data()};

constexpr size_t kBlock = 0x180;
constexpr uint32_t kBlockTag = 0x7e000000;
alignas(16) uint8_t gBlock[kBlock];

Fake gWin, gFace;
Fake gFonts[2], gDc, gWm, gParent, gOwner, gCtrlMgr, gCursorMgr, gCursor, gSndSys, gSndEvent, gCombo, gFramework;
Fake gTargetBuf, gGfxSys;

uint32_t gMapHead[6];
uint32_t gListHead0[3];
uint32_t gListHead1[3];
uint32_t gChildHead[3];
uint32_t gChildren[3];
int32_t gParentRect[4] = {0, 0, 400, 300};

uint32_t gCharWidthPx = 8;
uint32_t gFitCap = 100;
uint32_t gSndCreateResult = 1;
uint32_t gSndCreateOutPtr = 0;
uint32_t gParentComboQi = 0;
uint32_t gWmHasFocus = 0;

cGZWinLineInput *Obj() { return reinterpret_cast<cGZWinLineInput *>(gBlock); }
cIGZWinLineInput *Face() { return reinterpret_cast<cIGZWinLineInput *>(gBlock + 0xf8); }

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

uint32_t FontGetWidth(Fake &, const uint32_t *a)
{
    const char *s = reinterpret_cast<const char *>(uintptr_t(a[0]));
    const uint32_t n = a[1];
    uint32_t total = 0;
    uint32_t hash = 2166136261u;
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t ch = static_cast<uint8_t>(s[i]);
        total += gCharWidthPx + (ch & 3u);
        hash = (hash ^ ch) * 16777619u;
    }
    drawfx::Note("width_hash", hash);
    return total;
}

uint32_t FontFitChars(Fake &, const uint32_t *a)
{
    const char *s = reinterpret_cast<const char *>(uintptr_t(a[0]));
    const uint32_t len = a[1];
    const uint32_t maxW = a[2];
    uint32_t hash = 2166136261u;
    for (uint32_t i = 0; i < len; ++i) hash = (hash ^ static_cast<uint8_t>(s[i])) * 16777619u;
    drawfx::Note("fit_hash", hash);
    const uint32_t byWidth = gCharWidthPx ? (maxW / gCharWidthPx) : 0u;
    uint32_t n = len < byWidth ? len : byWidth;
    if (n > gFitCap) n = gFitCap;
    return n;
}

uint32_t FontDrawText(Fake &, const uint32_t *a)
{
    // Log the actual drawn substring bytes (pointer is normalized, content matters!).
    const char *s = reinterpret_cast<const char *>(uintptr_t(a[3]));
    const uint32_t len = a[4];
    uint32_t hash = 2166136261u;
    for (uint32_t i = 0; i < len; ++i) hash = (hash ^ static_cast<uint8_t>(s[i])) * 16777619u;
    drawfx::Note("drawtext_hash", hash);
    drawfx::Note("drawtext_len", len);
    return 1;
}

uint32_t ColorFromRgbCb(Fake &, const uint32_t *a) { return a[0] ^ 0x55aa3311u; }
uint32_t ColorToRgbCb(Fake &, const uint32_t *a) { return (a[0] ^ 0x1133aa55u) | 0xff000000u; }

uint32_t CtrlGetFont(Fake &f, const uint32_t *a) { return a[0] == cGZWinLineInput::kDefaultFontId ? f.value[0] : 0u; }
uint32_t CtrlGetColor(Fake &f, const uint32_t *a) { return a[0] ^ f.value[1]; }
uint32_t CursorMgrGetCursor(Fake &f, const uint32_t *a) { return a[0] == 3 ? f.value[0] : 0u; }

uint32_t ParentQueryInterface(Fake &, const uint32_t *a)
{
    if (a[0] == 0x412ce496u && gParentComboQi) {
        const uint32_t p = P(&gCombo);
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &p, 4);
        return 1;
    }
    return 0;
}

uint32_t SndCreateEvent(Fake &, const uint32_t *a)
{
    if (gSndCreateOutPtr != 0) std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &gSndCreateOutPtr, 4);
    return gSndCreateResult;
}

uint32_t FrameworkGetService(Fake &f, const uint32_t *a)
{
    if (a[0] == 0xc2c2eb0fu && a[1] == 0x22c2eb1fu && f.value[0]) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &f.value[0], 4);
        return 1;
    }
    return 0;
}

uint32_t ConvertRgbToNativeCb(Fake &, const uint32_t *a)
{
    if ((a[0] & 0xffu) == 0xadu && (a[1] & 0xffu) == 0xbeu && (a[2] & 0xffu) == 0xefu)
        return cGZWinLineInput::kUnsetColor;
    return 0xff000000u | ((a[0] & 0xffu) << 16) | ((a[1] & 0xffu) << 8) | (a[2] & 0xffu);
}

uint32_t ConvertNativeToRgbCb(Fake &, const uint32_t *a)
{
    const uint8_t r = static_cast<uint8_t>((a[0] >> 16) ^ 0x11u);
    const uint8_t g = static_cast<uint8_t>((a[0] >> 8) ^ 0x22u);
    const uint8_t b = static_cast<uint8_t>(a[0] ^ 0x33u);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &r, 1);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &g, 1);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[3])), &b, 1);
    return 1;
}

// The owner (the focus fallback) hears every message of the line, and the line's own state is looked at while it does: what a
// handler that reads the text back would see, and SetText's guard against its own notification.
uint32_t OwnerHears(Fake &owner, const uint32_t *a)
{
    const cGZWinLineInput &line = *Obj();
    drawfx::Note("line as it is told", {line.mText.Strlen(), line.mCaretPos, line.mSelAnchor, line.mSelCaret, line.mSuppressChangeNotify});
    return winmsg::Hear<>(owner, a);
}

uint32_t WmGetFocus(Fake &, const uint32_t *) { return gWmHasFocus ? P(gBlock) : 0u; }

// Stand-in for game operator new/delete so Create/deleting-dtor tests allocate cleanly and track frees.
void *gLastAllocated = nullptr;
size_t gLastFreedSize = 0;

void *__cdecl TestGameNew(size_t size)
{
    void *p = ::operator new(size);
    std::memset(p, 0xa5, size);
    gLastAllocated = p;
    return p;
}

void __cdecl TestGameDelete(void *p, size_t size)
{
    gLastFreedSize = size;
    ::operator delete(p);
}

void InitEmptyContainers()
{
    std::memset(gMapHead, 0, sizeof(gMapHead));
    gMapHead[0] = P(gMapHead);
    gMapHead[1] = P(gMapHead);
    gMapHead[2] = P(gMapHead);
    gMapHead[3] = 0x00000101u;
    gListHead0[0] = P(gListHead0);
    gListHead0[1] = P(gListHead0);
    gListHead0[2] = 0;
    gListHead1[0] = P(gListHead1);
    gListHead1[1] = P(gListHead1);
    gListHead1[2] = 0;
    gChildHead[0] = P(gChildHead);
    gChildHead[1] = P(gChildHead);
    gChildHead[2] = 0;
    gChildren[0] = P(gChildHead);
    gChildren[1] = 0;
    gChildren[2] = 1;
}

void InstallFakes(std::mt19937 &rng, bool ownVtables)
{
    drawfx::gLog.clear();
    drawfx::gRanges.clear();
    drawfx::AddRange(gBlock, kBlock, kBlockTag);
    InitEmptyContainers();

    gWin.Reset<kLineInputWin>(1);
    gFace.Reset<kLineInputFace>(2);
    gFonts[0].Reset<kFont>(10);
    gFonts[1].Reset<kFont>(11);
    gDc.Reset<fx_slots::cIGZDrawContext>(12);
    gWm.Reset<fx_slots::cIGZWinMgr>(13);
    gParent.Reset<fx_slots::cIGZWin>(14);
    gOwner.Reset<fx_slots::cIGZWin>(15);
    gCtrlMgr.Reset<kCtrlMgr>(16);
    gCursorMgr.Reset<kCursorMgr>(17);
    gCursor.Reset<kUnknownIface>(18);
    gSndSys.Reset<kSndSys>(19);
    gSndEvent.Reset<kUnknownIface>(20);
    gCombo.Reset<kUnknownIface>(21);
    gFramework.Reset<kFramework>(22);
    gTargetBuf.Reset<kBuffer>(23);
    gGfxSys.Reset<fx_slots::cIGZGraphicSystem>(24);

    gTargetBuf.On(30, ConvertRgbToNativeCb);
    gTargetBuf.On(31, ConvertNativeToRgbCb);
    gGfxSys.On(34, ConvertRgbToNativeCb);
    gGfxSys.On(36, ConvertNativeToRgbCb);
    *GameAddress<void *>(0x10f51a4) = &gGfxSys;

    gDc.On(36, DcFillRect);
    for (Fake &f : gFonts) {
        f.Returns(37, 12u + (rng() % 20u));
        f.On(42, FontFitChars);
        f.On(49, FontGetWidth);
        f.On(52, FontDrawText);
    }
    gCtrlMgr.value[0] = P(&gFonts[0]);
    gCtrlMgr.value[1] = 0x12345678u;
    gCtrlMgr.On(5, CtrlGetFont);
    gCtrlMgr.On(32, CtrlGetColor);
    gCursorMgr.value[0] = P(&gCursor);
    gCursorMgr.On(9, CursorMgrGetCursor);
    gParent.On(0, ParentQueryInterface);
    gParent.Returns(11, 0u);
    gParent.Returns(56, P(gParentRect));
    gParent.Returns(59, P(gParentRect));
    gParent.Returns(112, P(gParentRect));
    gSndSys.On(13, SndCreateEvent);
    gSndSys.Returns(12, 1);
    gFramework.value[0] = P(&gWm);
    gFramework.On(5, FrameworkGetService);
    gWm.Returns(33, P(&gCursorMgr));
    gWm.On(37, WmGetFocus);
    winmsg::Know(gWm, {gBlock, &gParent, &gOwner});
    winmsg::Listen<>(gOwner);
    gOwner.On(3, OwnerHears);
    *GameAddress<void *>(0x10f51ac) = &gWm;

    // Seed object memory with deterministic bytes and construct a valid cGZWinLineInput shell.
    std::memset(gBlock, 0, sizeof(gBlock));
    ::new (gBlock + 0x60) cRZString();
    ::new (gBlock + 0x110) cRZString();
    cGZWinLineInput *const o = Obj();
    const void *const v0 = ownVtables ? cGZWinLineInput::OwnVTable() : GameAddress<void>(cGZWinLineInput::kVTable);
    const void *const v1 =
        ownVtables ? cGZWinLineInput::OwnLineInputVTable() : GameAddress<void>(cGZWinLineInput::kLineInputVTable);
    std::memcpy(gBlock, &v0, 4);
    std::memcpy(gBlock + 0xf8, &v1, 4);
    o->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gWm);
    o->mChildren = reinterpret_cast<cGZWin::ChildList *>(gChildren);
    o->mParent = reinterpret_cast<ifaces::cIGZWin *>(&gParent);
    o->mUserData = P(&gOwner);
    o->mID = 0x4242u;
    o->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&gTargetBuf);
    o->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDc);
    o->mLocalArea[0] = 0;
    o->mLocalArea[1] = 0;
    o->mLocalArea[2] = 120;
    o->mLocalArea[3] = 28;
    o->mArea[0] = 0;
    o->mArea[1] = 0;
    o->mArea[2] = 120;
    o->mArea[3] = 28;
    o->mFlags = 0x8903u;
    o->mBackgroundColor = 0x00112233u;
    // Wire empty STL heads at +0x98 (map), +0xa0 (list), +0xa8 (list) for cGZWin base methods.
    uint32_t mh = P(gMapHead), lh0 = P(gListHead0), lh1 = P(gListHead1);
    std::memcpy(gBlock + 0x98, &mh, 4);
    std::memcpy(gBlock + 0xa0, &lh0, 4);
    std::memcpy(gBlock + 0xa8, &lh1, 4);

    o->mEncoding = 0;
    o->mCaretPos = 0;
    o->mSelAnchor = 0;
    o->mSelCaret = 0;
    o->mScrollOffset = 0;
    o->mSuppressChangeNotify = false;
    o->mFont = reinterpret_cast<cIGZFont *>(&gFonts[0]);
    o->mLineHeight = 16;
    o->mTextColors[0] = 0x00102030u;
    o->mTextColors[1] = 0x00405060u;
    o->mTextColors[2] = 0x00708090u;
    o->mOutlineStyle = 1;
    o->mBorderColors[0] = 0x00aabbccu;
    o->mBorderColors[1] = 0x00ddeeffu;
    o->mBorderColors[2] = 0x00112233u;
    o->mBorderColors[3] = 0x00445566u;
    o->mHighlightFillColor = 0x00ff0088u;
    o->mHighlightFillAlpha = 1.0f;
    o->mFilled = true;
    o->mEditable = true;
    o->mCharLimit = 0xffffffffu;
    o->mGutterLeft = 2;
    o->mGutterTop = 0;
    o->mGutterRight = 2;
    o->mGutterBottom = 0;
    o->mSoundIds[0] = 0;
    o->mSoundIds[1] = 0;
    o->mSoundIds[2] = 0;
}

void SetLineText(cGZWinLineInput *o, const char *s)
{
    o->mText.FromChar(s);
    if (o->mText.mString.capacity() > 15)
        drawfx::AddRange(o->mText.ToChar(), o->mText.mString.capacity() + 1, 0x7e800000u);
}

void DestroyShellStrings()
{
    reinterpret_cast<cRZString *>(gBlock + 0x110)->~cRZString();
    reinterpret_cast<cRZString *>(gBlock + 0x60)->~cRZString();
}

struct Snapshot {
    uint32_t ret = 0;
    std::vector<uint32_t> extra;
    std::string text;
    std::vector<uint8_t> fields;
    drawfx::Log log;
};

// Capture all observable cGZWinLineInput fields (skipping vtable pointers, padding bytes, and cRZString's internal
// SSO/heap buffer pointer — text content is captured by value).
Snapshot Capture(uint32_t ret, const std::vector<uint32_t> &extra = {}, bool includeSoundIds = true)
{
    Snapshot s;
    s.ret = ret;
    s.extra = extra;
    const cGZWinLineInput *const o = Obj();
    s.text.assign(o->mText.ToChar(), o->mText.Strlen());

    auto push = [&](const void *p, size_t n) {
        const auto *b = static_cast<const uint8_t *>(p);
        s.fields.insert(s.fields.end(), b, b + n);
    };
    auto pushPtr = [&](const void *p) {
        const uint32_t norm = drawfx::Norm(P(p));
        push(&norm, 4);
    };
    push(&o->mRefCount, 4);
    push(&o->mFlags, 4);
    push(&o->mBackgroundColor, 4);
    push(o->mArea, sizeof(o->mArea));
    push(o->mLocalArea, sizeof(o->mLocalArea));
    push(&o->mNeedsRedraw, 1);
    pushPtr(o->mCursor);
    push(&o->mEncoding, 4);
    push(&o->mCaretPos, 4);
    push(&o->mSelAnchor, 4);
    push(&o->mSelCaret, 4);
    push(&o->mScrollOffset, 4);
    push(&o->mSuppressChangeNotify, 1);
    pushPtr(o->mFont);
    push(&o->mLineHeight, 4);
    push(o->mTextColors, sizeof(o->mTextColors));
    push(&o->mOutlineStyle, 4);
    push(o->mBorderColors, sizeof(o->mBorderColors));
    push(&o->mHighlightFillColor, 4);
    push(&o->mHighlightFillAlpha, 4);
    push(&o->mFilled, 1);
    push(&o->mEditable, 1);
    push(&o->mCharLimit, 4);
    push(&o->mGutterLeft, 1);
    push(&o->mGutterTop, 1);
    push(&o->mGutterRight, 1);
    push(&o->mGutterBottom, 1);
    if (includeSoundIds) push(o->mSoundIds, sizeof(o->mSoundIds));

    s.log = drawfx::gLog;
    return s;
}

bool SameSnap(difftest::Context &ctx, const char *label, int seed, const Snapshot &a, const Snapshot &b)
{
    if (a.ret != b.ret) {
        ctx.Fail("%s seed %d: ret 0x%x vs 0x%x", label, seed, a.ret, b.ret);
        return false;
    }
    if (a.extra != b.extra) {
        ctx.Fail("%s seed %d: extra mismatch (size %u vs %u)", label, seed, unsigned(a.extra.size()),
                 unsigned(b.extra.size()));
        return false;
    }
    if (a.text != b.text) {
        ctx.Fail("%s seed %d: text '%s' vs '%s'", label, seed, a.text.c_str(), b.text.c_str());
        return false;
    }
    if (a.fields != b.fields) {
        for (size_t i = 0; i < a.fields.size() && i < b.fields.size(); ++i) {
            if (a.fields[i] != b.fields[i]) {
                ctx.Fail("%s seed %d: field byte %u differs (0x%02x vs 0x%02x)", label, seed, unsigned(i), a.fields[i],
                         b.fields[i]);
                return false;
            }
        }
        ctx.Fail("%s seed %d: fields size %u vs %u", label, seed, unsigned(a.fields.size()), unsigned(b.fields.size()));
        return false;
    }
    if (a.log != b.log) {
        size_t first = 0;
        while (first < a.log.size() && first < b.log.size() && a.log[first] == b.log[first]) ++first;
        ctx.Fail("%s seed %d: log mismatch (len %u vs %u, first diff at %u: %s vs %s)", label, seed,
                 unsigned(a.log.size()), unsigned(b.log.size()), unsigned(first),
                 first < a.log.size() ? drawfx::Describe(a.log[first]).c_str() : "<end>",
                 first < b.log.size() ? drawfx::Describe(b.log[first]).c_str() : "<end>");
        return false;
    }
    return true;
}

// The original's own log must hold the message the case is about; two sides that both say nothing are no evidence.
void ExpectHeard(difftest::Context &ctx, const char *label, int seed, const Snapshot &original,
                 const winmsg::Expected &message, unsigned times = 1)
{
    const unsigned heard = winmsg::Heard(original.log, gOwner.id, message);
    if (heard != times)
        ctx.Fail("%s seed %d: the original's owner heard message 0x%x (0x%x, 0x%x, 0x%x) %u times, not %u", label, seed,
                 message.id, message.param1, message.param2, message.param3, heard, times);
}

struct LineInputGlobals {
    ScopedImageBytes<4> gCtrl{0x10f51b0};
    ScopedImageBytes<4> gSnd{0x10f51b4};
    ScopedImageBytes<4> gWmCell{0x10f51ac};
    ScopedImageBytes<4> gGfx{0x10f51a4};
    ScopedImageBytes<4> gFw{0x10c9378};
    ScopedImageBytes<4> gCp{0xff23a4};
    LineInputGlobals()
    {
        *GameAddress<void *>(0x10f51b0) = nullptr;
        *GameAddress<void *>(0x10f51b4) = nullptr;
        *GameAddress<void *>(0x10f51ac) = nullptr;
        *GameAddress<void *>(0x10f51a4) = nullptr;
        *GameAddress<void *>(0x10c9378) = nullptr;
        *GameAddress<int32_t>(0xff23a4) = 1252;
    }
};

} // namespace

// 0x95d9dd (ctor), 0x95db2d (COM factory), 0x95dac5 (dtor), 0x95dafa (deleting dtor)
DIFF_TEST(LineInput_Lifecycle, 0x95d9dd)
{
    // Also covers: 0x95db2d (Create), 0x95dac5 (dtor), 0x95dafa (deleting dtor).
    LineInputGlobals globals;
    shape::CodePatch patchNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch patchDel(0x824624, shape::CodeOf(&TestGameDelete));
    using CtorFn = void *(__thiscall *)(void *, uint32_t);
    using DtorFn = void *(__thiscall *)(void *, uint32_t);
    using CreateFn = void *(__cdecl *)();
    const auto origCtor = ctx.Original<CtorFn>(0x95d9dd);
    const auto origDelDtor = ctx.Original<DtorFn>(0x95dafa);
    const auto origCreate = ctx.Original<CreateFn>(0x95db2d);

    for (int seed = 0; seed < 8; ++seed) {
        ++ctx.cases;
        const bool editable = (seed & 1) != 0;
        const bool useFactory = (seed & 2) != 0;
        const bool withHeapText = (seed & 4) != 0;
        Snapshot snap[2];

        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(100 + seed);
            InstallFakes(rng, side == 1);
            DestroyShellStrings();
            *GameAddress<void *>(0x10c9378) = &gFramework;
            *GameAddress<void *>(0x10f51b0) = &gCtrlMgr;

            if (useFactory) {
                *GameAddress<void *>(0x10f51ac) = nullptr;
                gLastAllocated = nullptr;
                gLastFreedSize = 0;
                void *face = side == 0 ? origCreate() : static_cast<void *>(cGZWinLineInput::Create());
                auto *obj = reinterpret_cast<cGZWinLineInput *>(static_cast<uint8_t *>(face) - 0xf8);
                uint32_t v0 = 0, v1 = 0;
                std::memcpy(&v0, obj, 4);
                std::memcpy(&v1, static_cast<uint8_t *>(face), 4);
                const uint32_t expectedV0 =
                    side == 0 ? P(GameAddress<void>(cGZWinLineInput::kVTable)) : P(cGZWinLineInput::OwnVTable());
                const uint32_t expectedV1 = side == 0 ? P(GameAddress<void>(cGZWinLineInput::kLineInputVTable))
                                                      : P(cGZWinLineInput::OwnLineInputVTable());
                std::vector<uint32_t> extra{uint32_t(v0 == expectedV0), uint32_t(v1 == expectedV1),
                                            uint32_t(obj->mEditable), obj->mOutlineStyle, obj->mCharLimit,
                                            obj->mHighlightFillColor, obj->mBackgroundColor};
                drawfx::AddRange(obj, sizeof(cGZWinLineInput), kBlockTag);
                obj->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gWm);
                if (side == 0) {
                    origDelDtor(obj, 1);
                    if (gLastFreedSize != cGZWinLineInput::kSize)
                        ctx.Fail("Lifecycle seed %d: orig delete size %u", seed, unsigned(gLastFreedSize));
                } else {
                    delete obj;
                }
                snap[side].ret = uint32_t(face != nullptr);
                snap[side].extra = std::move(extra);
                snap[side].log = drawfx::gLog;
            } else {
                std::memset(gBlock, 0x5a, sizeof(cGZWinLineInput));
                if (side == 0)
                    origCtor(gBlock, editable ? 1u : 0u);
                else
                    ::new (gBlock) cGZWinLineInput(editable);
                if (withHeapText) Obj()->mText.FromChar("this is a heap-allocated string longer than 15 chars");
                Obj()->mFont = withHeapText ? reinterpret_cast<cIGZFont *>(&gFonts[0]) : nullptr;
                // Snapshot before dtor (excluding uninitialized mSoundIds +0x170..+0x17b, which 0x95d9dd leaves untouched).
                snap[side] = Capture(1, {}, /*includeSoundIds=*/false);
                if (side == 0)
                    origDelDtor(gBlock, 0);
                else
                    Obj()->~cGZWinLineInput();
                snap[side].log = drawfx::gLog;
            }
        }
        if (!SameSnap(ctx, "Lifecycle", seed, snap[0], snap[1])) return;
    }
}

// 0x95e9e7 (QueryInterface) + thunk 0x95ea15
DIFF_TEST(LineInput_QueryInterface, 0x95e9e7)
{
    // Also covers: 0x95ea15 (+0xf8 adjustor thunk), 0x5b8509 (GetWindow folded).
    LineInputGlobals globals;
    const uint32_t kIids[] = {0x1u, 0x22ba0121u, 0xe98b2f57u, cIGZWinLineInput::kIID,
                              0x12345678u, 0u};
    using QiFn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const auto origQi0 = ctx.Original<QiFn>(0x95e9e7);
    const auto origQi1 = ctx.Original<QiFn>(0x95ea15);

    for (int seed = 0; seed < 12; ++seed) {
        ++ctx.cases;
        const uint32_t iid = kIids[seed % 6];
        const bool viaFace = seed >= 6;
        Snapshot snap[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(200 + seed);
            InstallFakes(rng, side == 1);
            void *out = reinterpret_cast<void *>(0xdead0000u);
            uint32_t r = 0;
            if (side == 0)
                r = (viaFace ? origQi1(Face(), iid, &out) : origQi0(Obj(), iid, &out)) & 0xffu;
            else
                r = viaFace ? Face()->QueryInterface(iid, &out) : Obj()->QueryInterface(iid, &out);
            const uint32_t winPtr = drawfx::Norm(P(side == 0 ? ctx.Original<void *(__thiscall *)(void *)>(0x5b8509)(Face())
                                                             : static_cast<void *>(Face()->GetWindow())));
            snap[side] = Capture(r, {drawfx::Norm(P(out)), winPtr});
            DestroyShellStrings();
        }
        if (!SameSnap(ctx, "QueryInterface", seed, snap[0], snap[1])) return;
    }
}

// 0x95e843 (Activate), 0x95ee1d (Teardown), 0x95ea20 (SetArea), 0x95eb14 (SetFlag)
DIFF_TEST(LineInput_WinOverrides, 0x95e843)
{
    // Also covers: 0x95ee1d (Teardown), 0x95ea20 (SetArea), 0x95eb14 (SetFlag).
    LineInputGlobals globals;
    using ActFn = uint32_t(__thiscall *)(void *);
    using SetAreaFn = void(__thiscall *)(void *, int32_t, int32_t, int32_t, int32_t);
    using SetFlagFn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
    const auto origAct = ctx.Original<ActFn>(0x95e843);
    const auto origTd = ctx.Original<ActFn>(0x95ee1d);
    const auto origArea = ctx.Original<SetAreaFn>(0x95ea20);
    const auto origFlag = ctx.Original<SetFlagFn>(0x95eb14);

    for (int seed = 0; seed < 36; ++seed) {
        ++ctx.cases;
        Snapshot snap[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(300 + seed);
            InstallFakes(rng, side == 1);
            cGZWinLineInput *const o = Obj();
            *GameAddress<void *>(0x10f51b0) = (seed % 5 == 0) ? nullptr : static_cast<void *>(&gCtrlMgr);
            if (seed & 1) o->mFlags |= cGZWin::kFlagActivated;
            else o->mFlags &= ~cGZWin::kFlagActivated;
            if (seed & 2) o->mFont = nullptr;
            if (seed & 4) {
                o->mTextColors[1] = cGZWinLineInput::kUnsetColor;
                o->mTextColors[2] = cGZWinLineInput::kUnsetColor;
                o->mBackgroundColor = 0x00adbeefu; // ConvertRgbToNativeCb maps 0x00adbeef -> kUnsetColor (0xdeadbeef)
                o->mHighlightFillColor = cGZWinLineInput::kUnsetColor;
            }
            o->mEditable = (seed & 8) != 0;
            o->mScrollOffset = 7;

            uint32_t r = 0;
            if (seed < 16) {
                r = side == 0 ? (origAct(o) & 0xffu) : uint32_t(o->Activate());
            } else if (seed < 20) {
                r = side == 0 ? (origTd(o) & 0xffu) : uint32_t(o->Teardown());
            } else if (seed < 26) {
                o->mOutlineStyle = seed % 4;
                const int32_t l = int32_t(rng() % 50);
                const int32_t t = int32_t(rng() % 50);
                const int32_t w = (seed % 2 == 0) ? 2 : 100;
                const int32_t h = (seed % 3 == 0) ? 4 : 60;
                if (side == 0) origArea(o, l, t, l + w, t + h);
                else o->SetArea(l, t, l + w, t + h);
                r = 1;
            } else {
                const uint32_t mask = (seed >= 34) ? 0x10u : 2u;
                const uint32_t val = (seed % 3 == 0) ? 0x00000100u : (seed % 3 == 1 ? 0x00000001u : 0u);
                o->mEditable = ((seed / 3) % 2) != 0;
                r = side == 0 ? origFlag(o, mask, val) : o->SetFlag(mask, val);
            }
            snap[side] = Capture(r);
            DestroyShellStrings();
        }
        if (!SameSnap(ctx, "WinOverrides", seed, snap[0], snap[1])) return;
    }
}

// 0x95e1fb (Draw), 0x95ef0e (DrawTextSegment), 0x95efe4 (DrawOutline)
DIFF_TEST(LineInput_Draw, 0x95e1fb)
{
    // Also covers: 0x95ef0e (DrawTextSegment), 0x95efe4 (DrawOutline).
    LineInputGlobals globals;
    using DrawFn = uint32_t(__thiscall *)(void *);
    const auto origDraw = ctx.Original<DrawFn>(0x95e1fb);

    for (int seed = 0; seed < 80; ++seed) {
        ++ctx.cases;
        Snapshot snap[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(400 + seed);
            InstallFakes(rng, side == 1);
            cGZWinLineInput *const o = Obj();
            gCharWidthPx = 8;
            gFitCap = (seed % 11 == 0) ? 0u : (seed % 7 == 0 ? 4u : 100u);

            o->mFilled = (seed & 1) != 0;
            if (seed == 0) o->mFont = nullptr;
            o->mLineHeight = ((seed / 2) % 3 == 0) ? 24u : 14u;
            o->mOutlineStyle = seed % 4;
            if (seed % 5 == 0) o->mTextColors[0] = cGZWinLineInput::kUnsetColor;
            if (seed % 6 == 0) o->mTextColors[1] = cGZWinLineInput::kUnsetColor;
            if (seed % 7 == 0) o->mTextColors[2] = cGZWinLineInput::kUnsetColor;
            if (seed % 3 == 0) o->mFlags &= ~cGZWin::kFlagEnabled;
            o->mEditable = (seed % 4) != 1;

            if (seed % 9 == 0)
                SetLineText(o, "");
            else if (seed % 2 == 0)
                SetLineText(o, "Hello World");
            else
                SetLineText(o, "A much longer heap-allocated line input string for testing");

            const uint32_t len = o->mText.Strlen();
            gWmHasFocus = (seed % 3 != 0) ? 1u : 0u;
            o->mScrollOffset = (len > 4 && (seed % 5 == 1)) ? 3u : 0u;
            o->mCaretPos = len ? (seed % (len + 1)) : 0u;
            if (seed % 13 == 0 && o->mScrollOffset > 0) o->mCaretPos = o->mScrollOffset - 1;

            if ((seed % 2 == 0) && len >= 4) {
                if (seed % 4 == 0) {
                    o->mSelAnchor = 1;
                    o->mSelCaret = len - 1;
                } else {
                    o->mSelAnchor = len + 3; // exercises clamping to textLen / visibleEnd
                    o->mSelCaret = static_cast<uint32_t>(-2); // exercises clamping < 0
                }
            } else {
                o->mSelAnchor = o->mCaretPos;
                o->mSelCaret = o->mCaretPos;
            }

            if ((seed / 2) % 3 == 0) o->mHighlightFillAlpha = 0.0f;
            else if ((seed / 2) % 3 == 1) o->mHighlightFillAlpha = 0.5f;
            else o->mHighlightFillAlpha = 1.0f;

            const uint32_t r = side == 0 ? (origDraw(o) & 0xffu) : uint32_t(o->Draw());
            snap[side] = Capture(r);
            DestroyShellStrings();
        }
        if (!SameSnap(ctx, "Draw", seed, snap[0], snap[1])) return;
    }
}

// 0x95dc65 (OnKeyChar), 0x95e99c (InsertChar), 0x95f099 (NotifyTextChanged)
DIFF_TEST(LineInput_OnKeyChar, 0x95dc65)
{
    // Also covers: 0x95e99c (InsertChar), 0x95f099 (NotifyTextChanged), 0x95ee3d (EnsureCaretVisible).
    LineInputGlobals globals;
    using KeyCharFn = uint32_t(__thiscall *)(void *, uint32_t);
    using InsertFn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
    const auto origKeyChar = ctx.Original<KeyCharFn>(0x95dc65);
    const auto origInsert = ctx.Original<InsertFn>(0x95e99c);

    for (int seed = 0; seed < 36; ++seed) {
        ++ctx.cases;
        Snapshot snap[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(500 + seed);
            InstallFakes(rng, side == 1);
            cGZWinLineInput *const o = Obj();
            *GameAddress<void *>(0x10f51b4) = &gSndSys;
            gSndCreateOutPtr = P(&gSndEvent);
            o->mSoundIds[0] = 0x101u;
            o->mSoundIds[1] = 0x102u;
            o->mText.FromChar("abcdef");
            o->mCaretPos = 3;
            o->mSelAnchor = (seed % 3 == 0) ? 1u : 3u;
            o->mSelCaret = (seed % 3 == 0) ? 5u : 3u;
            if (seed % 5 == 0) {
                o->mSelAnchor = 5;
                o->mSelCaret = 1;
            }
            o->mEditable = (seed % 7) != 0;
            o->mCharLimit = (seed % 4 == 0) ? 6u : (seed % 4 == 1 ? 4u : 0xffffffffu);

            uint32_t r = 0;
            if (seed < 30) {
                const uint8_t ch = (seed % 6 == 0) ? (seed < 12 ? 0x0au : 0x1fu)
                                                   : (seed % 6 == 1 ? 0xc3u : (seed % 6 == 2 ? 0x20u : uint8_t('A' + (seed % 26))));
                r = side == 0 ? (origKeyChar(o, ch | 0xaa00u) & 0xffu) : uint32_t(o->OnKeyChar(ch));
            } else {
                // Direct InsertChar test at limit and below limit.
                o->mCharLimit = (seed % 2 == 0) ? 6u : 20u;
                r = side == 0 ? (origInsert(o, 'Z', 2) & 0xffu) : uint32_t(o->InsertChar('Z', 2));
            }
            snap[side] = Capture(r);
            DestroyShellStrings();
        }
        if (!SameSnap(ctx, "OnKeyChar", seed, snap[0], snap[1])) return;
    }
}

// 0x95dd27 (OnKeyDown), 0x95db56 (EraseChars), 0x95f0bd (NotifyEnterPressed), 0x95ee3d (EnsureCaretVisible)
DIFF_TEST(LineInput_OnKeyDown, 0x95dd27)
{
    // Also covers: 0x95db56 (EraseChars), 0x95f0bd (NotifyEnterPressed), 0x95ee3d (EnsureCaretVisible).
    // Uses ASCII (encoding 0) and UTF-16 (encoding 16) for Backspace/Left because the original at 0x95ddfa/0x95e01b
    // passes mText.ToChar() instead of + mCaretPos to RZText::PrevCharLength (fixed in our implementation).
    LineInputGlobals globals;
    using KeyDownFn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
    using EraseFn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
    const auto origKeyDown = ctx.Original<KeyDownFn>(0x95dd27);
    const auto origErase = ctx.Original<EraseFn>(0x95db56);

    const uint32_t kKeys[] = {0x08, 0x09, 0x0d, 0x1b, 0x23, 0x24, 0x25, 0x27, 0x2e, 0x41};
    for (int seed = 0; seed < 120; ++seed) {
        ++ctx.cases;
        Snapshot snap[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(600 + seed);
            InstallFakes(rng, side == 1);
            cGZWinLineInput *const o = Obj();
            o->mEncoding = (seed % 5 == 0) ? 16 : 0;
            o->mEditable = (seed % 4) != 0;

            if (seed < 110) {
                const uint32_t key = kKeys[seed % 10];
                const uint32_t mods = (seed / 10) % 2;
                if (seed % 11 == 0) SetLineText(o, "");
                else SetLineText(o, "0123456789abcdef");
                const uint32_t len = o->mText.Strlen();

                if (seed % 6 == 0) o->mCaretPos = 0;
                else if (seed % 6 == 1) o->mCaretPos = len;
                else o->mCaretPos = len ? (1 + (seed % len)) : 0u;

                if (seed % 3 == 0 && len >= 4) {
                    o->mSelAnchor = (seed % 2 == 0) ? 2u : 6u;
                    o->mSelCaret = (seed % 2 == 0) ? 6u : 2u;
                } else {
                    o->mSelAnchor = o->mCaretPos;
                    o->mSelCaret = o->mCaretPos;
                }
                if (key == 0x08 && o->mCaretPos > 1 && seed % 2 == 0) o->mScrollOffset = o->mCaretPos - 1;
                if (seed % 7 == 0) o->mLocalArea[2] = 30; // narrow box to exercise EnsureCaretVisible scrolling loop

                const uint32_t r = side == 0 ? (origKeyDown(o, key, mods) & 0xffu) : uint32_t(o->OnKeyDown(key, mods));
                snap[side] = Capture(r);
            } else {
                // Direct EraseChars boundary cases: pos==0, pos>len, count==0, valid erase.
                o->mText.FromChar("abcdef");
                const uint32_t pos = (seed == 110) ? 0u : (seed == 111 ? 7u : 2u);
                const uint32_t cnt = (seed == 112) ? 0u : 2u;
                const uint32_t r = side == 0 ? (origErase(o, pos, cnt) & 0xffu) : uint32_t(o->EraseChars(pos, cnt));
                snap[side] = Capture(r);
            }
            DestroyShellStrings();
        }
        if (!SameSnap(ctx, "OnKeyDown", seed, snap[0], snap[1])) return;
    }
}

// 0x95e1e1 (OnFocusGained), 0x95e0bf (OnFocusLost), 0x95e0cc (OnMouseDown), 0x95e1b7 (OnMouseUp),
// 0x95e182 (OnMouseMove), 0x95db92 (HitTestCharIndex)
DIFF_TEST(LineInput_FocusAndMouse, 0x95e0cc)
{
    // Also covers: 0x95e1e1, 0x95e0bf, 0x95e1b7, 0x95e182, 0x95db92 (HitTestCharIndex).
    LineInputGlobals globals;
    using FocusFn = uint32_t(__thiscall *)(void *, void *);
    using MouseFn = uint32_t(__thiscall *)(void *, int32_t, int32_t, uint32_t);
    const auto origFocusIn = ctx.Original<FocusFn>(0x95e1e1);
    const auto origFocusOut = ctx.Original<FocusFn>(0x95e0bf);
    const auto origDown = ctx.Original<MouseFn>(0x95e0cc);
    const auto origUp = ctx.Original<MouseFn>(0x95e1b7);
    const auto origMove = ctx.Original<MouseFn>(0x95e182);

    for (int seed = 0; seed < 48; ++seed) {
        ++ctx.cases;
        Snapshot snap[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(700 + seed);
            InstallFakes(rng, side == 1);
            cGZWinLineInput *const o = Obj();
            o->mText.FromChar("HelloWorld");
            o->mScrollOffset = (seed % 4 == 0) ? 2u : 0u;
            o->mEditable = (seed % 3) != 0;
            gParentComboQi = (seed & 1);
            gWm.Returns(29, (seed & 2) ? P(gBlock) : 0u); // GetCapture (slot 29) for HasCapture
            gWm.Returns(30, (seed & 4) ? 1u : 0u);        // SetCapture (slot 30)
            gWm.Returns(31, 1u);                          // ReleaseCapture (slot 31)

            uint32_t r = 0;
            const int32_t x = (seed % 5 == 0) ? -4 : (seed % 5 == 4 ? 500 : int32_t((seed % 10) * 6 + 3));
            const uint32_t keys = (seed & 8) ? 1u : 0u;

            if (seed < 4) {
                r = side == 0 ? (origFocusIn(o, &gOwner) & 0xffu)
                              : uint32_t(o->OnFocusGained(reinterpret_cast<ifaces::cIGZWin *>(&gOwner)));
            } else if (seed < 8) {
                r = side == 0 ? (origFocusOut(o, &gOwner) & 0xffu)
                              : uint32_t(o->OnFocusLost(reinterpret_cast<ifaces::cIGZWin *>(&gOwner)));
            } else if (seed < 28) {
                r = side == 0 ? (origDown(o, x, 10, keys) & 0xffu) : uint32_t(o->OnMouseDown(x, 10, keys));
            } else if (seed < 38) {
                r = side == 0 ? (origUp(o, x, 10, keys) & 0xffu) : uint32_t(o->OnMouseUp(x, 10, keys));
            } else {
                o->mSelCaret = (seed == 38) ? 0u : 5u;
                r = side == 0 ? (origMove(o, x, 10, keys) & 0xffu) : uint32_t(o->OnMouseMove(x, 10, keys));
            }
            snap[side] = Capture(r);
            DestroyShellStrings();
        }
        if (!SameSnap(ctx, "FocusAndMouse", seed, snap[0], snap[1])) return;
    }
}

// All cIGZWinLineInput face slots 4..37 (including folded 0x3736c0, 0x1f0e60, 0x95acd6, 0x95e9e3, 0x95ea90)
DIFF_TEST(LineInput_FaceSlots, 0x95eb79)
{
    // Also covers: 0x95ebcc, 0x95ebbc, 0x95e704, 0x95db1c, 0x95eafa, 0x3736c0, 0x1f0e60, 0x95e804, 0x95ecab, 0x95ecb9,
    // 0x95e7d6, 0x95ec96, 0x95ec6a, 0x95e75f, 0x95ec2d, 0x95e751, 0x95e82c, 0x95ed6d, 0x95edb0, 0x95ed68, 0x95ea9c,
    // 0x95acd6, 0x95e9e3, 0x95eab5, 0x95ea90, 0x95e6f6, 0x95ecfb, 0x95e812, 0x95ebfe, 0x95e728, 0x95e77d, 0x95ed4e,
    // 0x95e68b.
    LineInputGlobals globals;

    for (int seed = 0; seed < 110; ++seed) {
        ++ctx.cases;
        Snapshot snap[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(800 + seed);
            InstallFakes(rng, side == 1);
            cGZWinLineInput *const o = Obj();
            cIGZWinLineInput *const f = Face();
            // Dispatch through the object's own +0xf8 vtable on both sides!
            // On side 0 the vtable is the original 0xe58670; on side 1 it is ours.
            *GameAddress<void *>(0x10f51b4) = (seed % 5 == 0) ? nullptr : static_cast<void *>(&gSndSys);
            gSndCreateResult = (seed % 4 == 0) ? 0u : 1u;
            gSndCreateOutPtr = (seed % 4 == 1) ? 0u : P(&gSndEvent);
            gSndSys.ret[12] = (seed % 2);
            o->mText.FromChar("HelloWorld");
            o->mSoundIds[0] = (seed % 3 == 0) ? 0u : 0x5566u;
            o->mSoundIds[1] = 0x7788u;

            uint32_t r = 0;
            std::vector<uint32_t> extra;
            const int op = seed % 34;

            switch (op) {
            case 0: // SetFont (0x95eb79)
                if (seed / 34 == 0) o->mFont = nullptr;
                r = f->SetFont((seed % 2 == 0) ? reinterpret_cast<cIGZFont *>(&gFonts[1]) : nullptr);
                break;
            case 1: // SetColor (0x95ebcc)
                r = f->SetColor(seed / 34 == 0 ? 1u : (seed / 34 == 1 ? 3u : 0u),
                                seed / 34 == 0 ? o->mTextColors[1] : 0x11223344u);
                break;
            case 2: // SetNormalColor (0x95ebbc)
                r = f->SetNormalColor(0x00fedcbau);
                break;
            case 3: { // GetColor (0x95e704)
                uint32_t c = 0xccccccccu;
                if (seed / 34 == 1) o->mTextColors[1] = cGZWinLineInput::kUnsetColor;
                r = f->GetColor(seed / 34 == 2 ? 3u : 1u, &c);
                extra.push_back(c);
                break;
            }
            case 4: // ResetColor (0x95db1c)
                r = f->ResetColor(seed / 34 == 0 ? 1u : 4u);
                break;
            case 5: // SetFilled (0x95eafa) & IsFilled (0x3736c0)
                r = f->SetFilled((seed / 34) == 0);
                extra.push_back(f->IsFilled());
                break;
            case 6: { // SetOutlineStyle (0x1f0e60) & GetOutlineStyle (0x95e804)
                uint32_t st = 99;
                r = f->SetOutlineStyle(seed % 4);
                extra.push_back(f->GetOutlineStyle(&st));
                extra.push_back(st);
                break;
            }
            case 7: // SetPrimaryBorderColor (0x95ecab)
                r = f->SetPrimaryBorderColor(0x00123456u);
                break;
            case 8: // SetBorderColor (0x95ecb9)
                r = f->SetBorderColor(seed / 34 == 2 ? 4u : (seed / 34 == 1 ? 3u : 2u),
                                      seed / 34 == 0 ? 0x00112233u : 0x00abcdefu);
                break;
            case 9: { // GetBorderColor (0x95e7d6)
                uint32_t c = 0xccccccccu;
                r = f->GetBorderColor(seed / 34 == 2 ? 4u : 1u, &c);
                extra.push_back(c);
                break;
            }
            case 10: // SetOutlined (0x95ec96)
                r = f->SetOutlined((seed / 34) == 0);
                break;
            case 11: // SetHighlightFillColor (0x95ec6a)
                r = f->SetHighlightFillColor(0x00336699u);
                break;
            case 12: { // GetHighlightFillColor (0x95e75f)
                uint32_t c = 0;
                r = f->GetHighlightFillColor(&c);
                extra.push_back(c);
                break;
            }
            case 13: // SetHighlightFillAlpha (0x95ec2d)
                r = f->SetHighlightFillAlpha(seed / 34 == 0 ? -0.5f : (seed / 34 == 1 ? 0.4f : 2.5f));
                break;
            case 14: { // GetHighlightFillAlpha (0x95e751)
                float a = -1.0f;
                r = f->GetHighlightFillAlpha(&a);
                extra.push_back(std::bit_cast<uint32_t>(a));
                break;
            }
            case 15: { // GetText (0x95e82c)
                cRZString out;
                r = f->GetText(&out);
                extra.push_back(out.Strlen());
                for (uint32_t i = 0; i < out.Strlen(); ++i) extra.push_back(static_cast<uint8_t>(out.ToChar()[i]));
                break;
            }
            case 16: // SetTextFromChars (0x95ed6d)
                r = f->SetTextFromChars(seed / 34 == 0 ? "short" : "a very long heap string for line input testing");
                break;
            case 17: { // SetText (0x95edb0)
                o->mCharLimit = (seed / 34 == 1) ? 5u : 0xffffffffu;
                o->mSuppressChangeNotify = (seed / 34 == 2);
                cRZString in("TruncateMePlease");
                r = f->SetText(seed / 34 == 0 ? nullptr : &in);
                break;
            }
            case 18: { // SetTextRef (0x95ed68)
                cRZString in("RefText");
                r = f->SetTextRef(in);
                break;
            }
            case 19: { // SetCaretPosition (0x95ea9c) & GetCaretPosition (0x95acd6)
                int32_t pos = -1;
                r = f->SetCaretPosition(seed / 34 == 0 ? 4u : 99u);
                extra.push_back(f->GetCaretPosition(&pos));
                extra.push_back(static_cast<uint32_t>(pos));
                break;
            }
            case 20: // IsEditable (0x95e9e3) & SetEditable (0x95eab5)
                r = f->SetEditable(seed / 34 == 0 ? 0x00000100u : 0x00000001u);
                extra.push_back(f->IsEditable());
                break;
            case 21: { // SetCharLimit (0x95ea90) & GetCharLimit (0x95e6f6)
                int32_t lim = 0;
                r = f->SetCharLimit(42u + uint32_t(seed));
                extra.push_back(f->GetCharLimit(&lim));
                extra.push_back(static_cast<uint32_t>(lim));
                break;
            }
            case 22: // SetSelection (0x95ecfb)
                if (seed / 34 == 2) o->mText.FromChar("");
                r = f->SetSelection(seed / 34 == 0 ? 2 : 50, seed / 34 == 0 ? 4 : 20);
                break;
            case 23: { // GetSelection (0x95e812)
                o->mSelAnchor = 3;
                o->mSelCaret = 8;
                int32_t st = 0, ln = 0;
                r = f->GetSelection(&st, &ln);
                extra.push_back(static_cast<uint32_t>(st));
                extra.push_back(static_cast<uint32_t>(ln));
                break;
            }
            case 24: { // SetGutterRect (0x95ebfe) & GetGutterRect (0x95e728)
                r = f->SetGutterRect(3, -2, 5, 7);
                int8_t a = 0, b = 0, c = 0, d = 0;
                extra.push_back(f->GetGutterRect(&a, &b, &c, &d));
                extra.push_back(static_cast<uint8_t>(a));
                extra.push_back(static_cast<uint8_t>(b));
                extra.push_back(static_cast<uint8_t>(c));
                extra.push_back(static_cast<uint8_t>(d));
                break;
            }
            case 25: { // GetSizeLimits (0x95e77d)
                o->mOutlineStyle = seed / 34 == 0 ? 0u : (seed / 34 == 1 ? 1u : (seed / 34 == 2 ? 2u : 3u));
                int32_t lim[4]{};
                r = f->GetSizeLimits(lim);
                for (int i = 0; i < 4; ++i) extra.push_back(static_cast<uint32_t>(lim[i]));
                break;
            }
            case 26: { // GetSizeLimits style 3 and unknown style
                o->mOutlineStyle = (seed / 34 == 0) ? 3u : 99u;
                int32_t lim[4]{};
                r = f->GetSizeLimits(lim);
                for (int i = 0; i < 4; ++i) extra.push_back(static_cast<uint32_t>(lim[i]));
                break;
            }
            case 27: // SetSound (0x95ed4e)
                r = f->SetSound(seed / 34 == 2 ? 3 : 1, 0xabcdef01u);
                break;
            case 28: // PlaySound (0x95e68b)
                r = f->PlaySound(0);
                break;
            case 29: // PlaySound with sndSys non-null, CreateEvent succeeds, event non-null
                *GameAddress<void *>(0x10f51b4) = &gSndSys;
                gSndCreateResult = 1;
                gSndCreateOutPtr = P(&gSndEvent);
                o->mSoundIds[1] = 0x9999u;
                r = f->PlaySound(1);
                break;
            case 30: // PlaySound with CreateEvent failing but event still written (tests Release path)
                *GameAddress<void *>(0x10f51b4) = &gSndSys;
                gSndCreateResult = 0;
                gSndCreateOutPtr = P(&gSndEvent);
                o->mSoundIds[1] = 0x8888u;
                r = f->PlaySound(1);
                break;
            case 31: // PlaySound with CreateEvent succeeding and event null
                *GameAddress<void *>(0x10f51b4) = &gSndSys;
                gSndCreateResult = 1;
                gSndCreateOutPtr = 0;
                o->mSoundIds[1] = 0x7777u;
                r = f->PlaySound(1);
                break;
            case 32: // SetBorderColor unchanged value (no Invalidate)
                o->mBorderColors[0] = ColorToRgbCb(gWin, &o->mBorderColors[0]);
                // Set same RGB by passing value whose ColorToRGB matches stored.
                r = f->SetBorderColor(0, (o->mBorderColors[0] ^ 0x1133aa55u));
                break;
            case 33: // SetColor negative/valid boundary
                r = f->SetColor(2, 0x00112233u);
                break;
            }
            snap[side] = Capture(r, extra);
            DestroyShellStrings();
        }
        if (!SameSnap(ctx, "FaceSlots", seed, snap[0], snap[1])) return;
    }
}

// Every message the line sends its owner, as the owner gets it: 0x95f099 (NotifyTextChanged), 0x95f0bd (NotifyEnterPressed),
// the keys it passes on (0x95dd27) and a combo's read-only line passing on the press (0x95e0cc).
DIFF_TEST(LineInput_OwnerMessages, 0x95f099)
{
    // Also covers: 0x95f0bd, and the sends in 0x95dd27, 0x95e0cc, 0x95e99c, 0x95db56, 0x95edb0.
    LineInputGlobals globals;
    using HelperFn = void(__thiscall *)(void *);
    using KeyDownFn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
    using MouseFn = uint32_t(__thiscall *)(void *, int32_t, int32_t, uint32_t);
    using InsertFn = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
    const auto origTextChanged = ctx.Original<HelperFn>(0x95f099);
    const auto origEnterPressed = ctx.Original<HelperFn>(0x95f0bd);
    const auto origKeyDown = ctx.Original<KeyDownFn>(0x95dd27);
    const auto origMouseDown = ctx.Original<MouseFn>(0x95e0cc);
    const auto origInsert = ctx.Original<InsertFn>(0x95e99c);
    const auto origErase = ctx.Original<InsertFn>(0x95db56);

    enum Action { kTextChanged, kEnterPressed, kReturnKey, kTabKey, kEscapeKey, kPress, kInsert, kErase, kSetText, kSetTextAgain, kActions };
    constexpr uint32_t kTabCode = 0x09, kReturnCode = 0x0d, kEscapeCode = 0x1b;

    for (int seed = 0; seed < kActions * 8; ++seed) {
        ++ctx.cases;
        const int action = seed % kActions;
        const bool registered = (seed / kActions) % 4 != 3;
        const bool answer = (seed / kActions) % 2 == 0;
        const uint32_t id = 0x51000u + uint32_t(seed) * 0x111u;
        const uint32_t modifiers = uint32_t(seed) * 5u % 8u;
        const int32_t x = 7 + seed, y = 90 - seed;
        Snapshot snap[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(900 + seed);
            InstallFakes(rng, side == 1);
            cGZWinLineInput *const o = Obj();
            o->mID = id;
            o->mText.FromChar("abcdef");
            o->mCaretPos = 2;
            o->mSelAnchor = 2;
            o->mSelCaret = 2;
            o->mEditable = action != kPress;
            gParentComboQi = action == kPress;
            gOwner.Returns(3, uint32_t(answer));
            if (!registered) winmsg::Know(gWm, {gBlock, &gParent});

            uint32_t r = 1;
            switch (action) {
            case kTextChanged: side == 0 ? origTextChanged(o) : o->NotifyTextChanged(); break;
            case kEnterPressed: side == 0 ? origEnterPressed(o) : o->NotifyEnterPressed(); break;
            case kReturnKey:
            case kTabKey:
            case kEscapeKey: {
                const uint32_t key = action == kReturnKey ? kReturnCode : action == kTabKey ? kTabCode : kEscapeCode;
                r = side == 0 ? (origKeyDown(o, key, modifiers) & 0xffu) : uint32_t(o->OnKeyDown(key, modifiers));
                break;
            }
            case kPress: r = side == 0 ? (origMouseDown(o, x, y, modifiers) & 0xffu) : uint32_t(o->OnMouseDown(x, y, modifiers)); break;
            case kInsert: r = side == 0 ? (origInsert(o, 'Z', 2) & 0xffu) : uint32_t(o->InsertChar('Z', 2)); break;
            case kErase: r = side == 0 ? (origErase(o, 2, 3) & 0xffu) : uint32_t(o->EraseChars(2, 3)); break;
            case kSetText:
            case kSetTextAgain: { // the second from within the first one's notification: told of once
                cRZString text("new text");
                o->mSuppressChangeNotify = action == kSetTextAgain;
                r = Face()->SetText(&text);
                break;
            }
            }
            snap[side] = Capture(r);
            DestroyShellStrings();
        }
        const uint32_t delivered = registered;
        switch (action) {
        case kTextChanged:
        case kInsert:
        case kErase:
        case kSetText:
        case kSetTextAgain:
            ExpectHeard(ctx, "OwnerMessages", seed, snap[0],
                        {WindowMessage::kCommand, cGZWinLineInput::kNotifyTextChanged, id, 0}, action == kSetTextAgain ? 0 : delivered);
            break;
        case kEnterPressed:
        case kReturnKey:
            ExpectHeard(ctx, "OwnerMessages", seed, snap[0],
                        {WindowMessage::kCommand, cGZWinLineInput::kNotifyEnterPressed, id, 0}, delivered);
            break;
        case kTabKey:
        case kEscapeKey:
            ExpectHeard(ctx, "OwnerMessages", seed, snap[0],
                        {WindowMessage::kKeyDown, action == kTabKey ? kTabCode : kEscapeCode, modifiers, 0}, delivered);
            break;
        case kPress:
            ExpectHeard(ctx, "OwnerMessages", seed, snap[0],
                        {WindowMessage::kMouseDown, uint32_t(x), uint32_t(y), modifiers}, delivered);
            break;
        }
        // What the owner answers is what the key or the press comes to; an owner that is gone handles nothing.
        if ((action == kTabKey || action == kEscapeKey || action == kPress) && snap[0].ret != uint32_t(registered && answer))
            ctx.Fail("OwnerMessages seed %d: the original returned %u", seed, snap[0].ret);
        if (!SameSnap(ctx, "OwnerMessages", seed, snap[0], snap[1])) return;
    }
}
