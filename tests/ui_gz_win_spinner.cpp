// Differential tests for cGZWinSpinner (src/ui/cGZWinSpinner.*), through drawfx recording fakes (tests/drawfx.h).
// Every case builds the same randomized object and fake world twice, runs the original on side 0 and ours on side 1,
// and compares the call log, return values, out-parameters, refcounts, and post-call object bytes.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cIGZFont.h"
#include "ui/cGZWinSpinner.h"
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

struct ScopedPerfCounter {
    cRZStopwatch::CounterFn saved;
    explicit ScopedPerfCounter(cRZStopwatch::CounterFn fn) : saved(cRZStopwatch::sPerformanceCounterOverride)
    {
        cRZStopwatch::sPerformanceCounterOverride = fn;
    }
    ~ScopedPerfCounter() { cRZStopwatch::sPerformanceCounterOverride = saved; }
};

uint64_t gFakePerfCounter = 1000000;
void FakePerfCounter(uint64_t *out)
{
    gFakePerfCounter += 50;
    *out = gFakePerfCounter;
}
int32_t __cdecl FakeReadPerfCounter(uint64_t *out)
{
    FakePerfCounter(out);
    return 1;
}

// cGZWinSpinner's +0 face: cIGZWin's 173 slots.
constexpr Iface kSpinnerWin{"cGZWinSpinner", 173, fx_slots::cIGZWin.slots};

// cIGZWinSpinner (+0xf8 face, 35 slots).
constexpr Slot kSpinnerFaceSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ia"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {0, Ret::Int, true, "GetWindow", ""},
    {1, Ret::Int, true, "SetDigits", "i"},
    {1, Ret::Int, true, "GetDigits", "a"},
    {2, Ret::Int, true, "SetFlag", "ib"},
    {1, Ret::Int, true, "IsFlagSet", "i"},
    {0, Ret::Int, true, "GetValue", ""},
    {1, Ret::Int, true, "SetValue", "i"},
    {2, Ret::Int, true, "SetRange", "ii"},
    {2, Ret::Int, true, "GetRange", "aa"},
    {1, Ret::Int, true, "SetStepSize", "i"},
    {1, Ret::Int, true, "GetStepSize", "a"},
    {2, Ret::Int, true, "SetImage", "ia"},
    {1, Ret::Int, true, "SetImageOnly", "i"},
    {1, Ret::Int, true, "GetImage", "a"},
    {1, Ret::Int, true, "SetImageRect", "a"},
    {1, Ret::Int, true, "GetImageRect", "a"},
    {1, Ret::Int, true, "SetFont", "i"},
    {1, Ret::Int, true, "SetFontId", "i"},
    {1, Ret::Int, true, "GetFontId", "a"},
    {2, Ret::Int, true, "SetColorRGB", "ii"},
    {2, Ret::Int, true, "SetColor", "ii"},
    {2, Ret::Int, true, "GetColorRGB", "ia"},
    {2, Ret::Int, true, "GetColor", "ia"},
    {1, Ret::Int, true, "ClearColor", "i"},
    {1, Ret::Int, true, "SetAlign", "i"},
    {1, Ret::Int, true, "GetAlign", "a"},
    {2, Ret::Int, true, "SetGutters", "ii"},
    {2, Ret::Int, true, "GetGutters", "aa"},
    {4, Ret::Int, true, "SetOutlineColors", "iiii"},
    {4, Ret::Int, true, "GetOutlineColors", "aaaa"},
    {2, Ret::Int, true, "SetOutlineColorRGB", "ia"},
    {2, Ret::Int, true, "GetOutlineColorRGB", "ia"},
};
constexpr Iface kSpinnerFace{"cIGZWinSpinner", 35, kSpinnerFaceSlots};

// cIGZLegacyImage: AddRef/Release + slot 11 GetImageRect.
constexpr Slot kImageSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    kUnknown,
    kUnknown,
    kUnknown,
    kUnknown,
    kUnknown,
    kUnknown,
    {0, Ret::Int, true, "GetWidth", ""},
    {0, Ret::Int, true, "GetHeight", ""},
    {1, Ret::Int, true, "GetImageRect", "a"},
};
constexpr Iface kImage{"cIGZLegacyImage", 12, kImageSlots};

// cIGZFont: AddRef/Release + slot 37 GetLineHeight + slot 53 DrawBox.
constexpr std::array<Slot, 54> MakeFontSlots()
{
    std::array<Slot, 54> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ii"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[37] = {2, Ret::Int, true, "GetLineHeight", "ii"};
    s[53] = {9, Ret::Int, true, "DrawBox", "iaaiiiiaa"};
    return s;
}
constexpr std::array<Slot, 54> kFontSlots = MakeFontSlots();
constexpr Iface kFont{"cIGZFont", 54, kFontSlots.data()};

// cIGZWinCtrlMgr: slot 5 GetFont, slot 7 GetImage.
constexpr std::array<Slot, 10> MakeCtrlMgrSlots()
{
    std::array<Slot, 10> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ii"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[5] = {1, Ret::Int, true, "GetFont", "i"};
    s[7] = {1, Ret::Int, true, "GetImage", "i"};
    return s;
}
constexpr std::array<Slot, 10> kCtrlMgrSlots = MakeCtrlMgrSlots();
constexpr Iface kCtrlMgr{"cIGZWinCtrlMgr", 10, kCtrlMgrSlots.data()};

// cIGZLanguageManager: slot 38 GetLanguageUtility.
constexpr std::array<Slot, 39> MakeLangMgrSlots()
{
    std::array<Slot, 39> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ii"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[38] = {1, Ret::Int, true, "GetLanguageUtility", "i"};
    return s;
}
constexpr std::array<Slot, 39> kLangMgrSlots = MakeLangMgrSlots();
constexpr Iface kLangMgr{"cIGZLanguageManager", 39, kLangMgrSlots.data()};

// cIGZLanguageUtility: slot 16 FormatMoney (i64, str*, sym*), slot 18 FormatInteger (i64, str*).
constexpr std::array<Slot, 19> MakeLangUtilSlots()
{
    std::array<Slot, 19> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ii"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[16] = {4, Ret::Int, true, "FormatMoney", "iiaa"};
    s[18] = {3, Ret::Int, true, "FormatInteger", "iia"};
    return s;
}
constexpr std::array<Slot, 19> kLangUtilSlots = MakeLangUtilSlots();
constexpr Iface kLangUtil{"cIGZLanguageUtility", 19, kLangUtilSlots.data()};

constexpr size_t kBlock = 0x198;
constexpr uint32_t kBlockTag = 0x7d000000;
alignas(16) uint8_t gBlock[kBlock];

Fake gWin, gFace;
Fake gImages[2], gFonts[2], gDc, gWm, gOwner, gCtrlMgr, gLangMgr, gLangUtil;
int32_t gImageRects[2][4];
int32_t gAreaRect[4];
uint32_t gCallCounter = 0;

// Empty std::map / std::list / ChildList heads for cGZWin's containers.
uint32_t gMapHead[6];
uint32_t gListHead0[3];
uint32_t gListHead1[3];
uint32_t gChildHead[3];
uint32_t gChildren[3];

cGZWinSpinner *Obj() { return reinterpret_cast<cGZWinSpinner *>(gBlock); }
cIGZWinSpinner *Face() { return reinterpret_cast<cIGZWinSpinner *>(gBlock + 0xf8); }
void Set32(uint32_t offset, uint32_t value) { std::memcpy(gBlock + offset, &value, 4); }
void Set16(uint32_t offset, uint16_t value) { std::memcpy(gBlock + offset, &value, 2); }
void Set64(uint32_t offset, uint64_t value) { std::memcpy(gBlock + offset, &value, 8); }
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

uint32_t IsFlagSet(Fake &f, const uint32_t *a) { return (f.value[0] & a[0]) != 0; }
uint32_t DcFillRect(Fake &f, const uint32_t *a)
{
    NoteRect("fill", a[0]);
    return f.ret[36];
}
uint32_t DcDrawStretched(Fake &f, const uint32_t *a)
{
    NoteRect("src", a[1]);
    NoteRect("dst", a[2]);
    return f.ret[39];
}
uint32_t FontDrawBox(Fake &f, const uint32_t *a)
{
    NoteRect("textRect", a[1]);
    if (a[2] && a[3] <= 64) {
        const auto *s = reinterpret_cast<const char *>(uintptr_t(a[2]));
        uint32_t h = 2166136261u;
        for (uint32_t i = 0; i < a[3]; ++i) h = (h ^ uint8_t(s[i])) * 16777619u;
        drawfx::Note("textHash", h);
    }
    drawfx::Note("textLen", a[3]);
    drawfx::Note("textAlign", a[4]);
    drawfx::Note("textColor", a[5]);
    drawfx::Note("textColor2", a[6]);
    return f.ret[53];
}
uint32_t ImageGetRect0(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gImageRects[0], 16);
    return 0;
}
uint32_t ImageGetRect1(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gImageRects[1], 16);
    return 0;
}
uint32_t GetAreaPtrCb(Fake &, const uint32_t *) { return P(gAreaRect); }
uint32_t VaryingWidth(Fake &f, const uint32_t *) { return f.ret[49] + (++gCallCounter) * 4u; }
uint32_t VaryingHeight(Fake &f, const uint32_t *) { return f.ret[50] + (++gCallCounter) * 4u; }
uint32_t VaryingBgColor(Fake &f, const uint32_t *) { return f.ret[142] ^ ((++gCallCounter) * 0x010101u); }
uint32_t ColorFromRgbCb(Fake &, const uint32_t *a) { return a[0] ^ 0x55aa3311u; }
uint32_t ColorToRgbCb(Fake &, const uint32_t *a) { return (a[0] ^ 0x1133aa55u) | 0xff000000u; }
uint32_t CtrlGetFont(Fake &f, const uint32_t *a)
{
    if (a[0] == cGZWinSpinner::kDefaultFontId) return f.value[1];
    return f.value[0];
}
uint32_t CtrlGetImage(Fake &f, const uint32_t *) { return f.value[2]; }
uint32_t LangFormatMoney(Fake &, const uint32_t *a)
{
    drawfx::Note("money.lo", a[0]);
    drawfx::Note("money.hi", a[1]);
    drawfx::Note("money.sym", a[3]);
    return 1;
}
uint32_t LangFormatInt(Fake &, const uint32_t *a)
{
    drawfx::Note("int.lo", a[0]);
    drawfx::Note("int.hi", a[1]);
    return 1;
}

int32_t Small(std::mt19937 &rng, int32_t lo, int32_t hi) { return lo + int32_t(rng() % uint32_t(hi - lo + 1)); }

void ResetCaptionSso(const char *text)
{
    // Build a valid cRZString at gBlock + 0x60 (no heap allocation for short strings, or real cRZString).
    auto *str = reinterpret_cast<cRZString *>(gBlock + 0x60);
    str->Construct();
    if (text && text[0]) str->FromChar(text);
}

void DestructCaption()
{
    auto *str = reinterpret_cast<cRZString *>(gBlock + 0x60);
    str->Destruct();
}

void Build(uint32_t seed, bool initCaption = false, bool longCaption = false)
{
    std::mt19937 rng(seed * 7919u + 53);
    gCallCounter = 0;
    gFakePerfCounter = 1000000u + (seed % 100u) * 1000u;
    for (uint8_t &b : gBlock) b = uint8_t(rng());

    gWin.Reset<kSpinnerWin>(1);
    gFace.Reset<kSpinnerFace>(2);
    for (int i = 0; i < 2; ++i) {
        gImages[i].Reset<kImage>(10 + i);
        gFonts[i].Reset<kFont>(20 + i);
    }
    gDc.Reset<fx_slots::cIGZDrawContext>(13);
    gWm.Reset<fx_slots::cIGZWinMgr>(14);
    gOwner.Reset<fx_slots::cIGZWin>(15);
    gCtrlMgr.Reset<kCtrlMgr>(16);
    gLangMgr.Reset<kLangMgr>(17);
    gLangUtil.Reset<kLangUtil>(18);

    gWin.Embed(gBlock);
    gFace.Embed(gBlock + 0xf8);
    drawfx::AddRange(gBlock, kBlock, kBlockTag);

    const auto coin = [&] { return rng() % 2 == 0; };
    Set32(0x04, P(&gWm));
    gChildHead[0] = gChildHead[1] = P(gChildHead);
    gChildren[0] = P(gChildHead);
    gChildren[1] = 0;
    gChildren[2] = 1;
    Set32(0x54, P(gChildren));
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

    if (initCaption) {
        ResetCaptionSso(longCaption ? "0123456789abcdefghij" : "42");
    }

    // Local area and window area.
    const int32_t l = Small(rng, -40, 80), t = Small(rng, -40, 80);
    const int32_t w = Small(rng, 4, 240), h = Small(rng, 4, 240);
    Set32(0x34, uint32_t(l));
    Set32(0x38, uint32_t(t));
    Set32(0x3c, uint32_t(l + w));
    Set32(0x40, uint32_t(t + h));
    Set32(0xc8, uint32_t(l));
    Set32(0xcc, uint32_t(t));
    Set32(0xd0, uint32_t(l + w));
    Set32(0xd4, uint32_t(t + h));
    gAreaRect[0] = l;
    gAreaRect[1] = t;
    gAreaRect[2] = l + w;
    gAreaRect[3] = t + h;
    Set32(0xe8, rng());

    // Spinner fields.
    uint32_t flags = 0;
    if (coin()) flags |= cIGZWinSpinner::kFlagOutline;
    if (coin()) flags |= cIGZWinSpinner::kFlagFill;
    if (coin()) flags |= cIGZWinSpinner::kFlagAutoNumber;
    if (coin()) flags |= cIGZWinSpinner::kFlagAutoNumberComma;
    if (coin()) flags |= cIGZWinSpinner::kFlagAutoNumberCurrency;
    if (coin()) flags |= cIGZWinSpinner::kFlagUseImageRect;
    Set32(0xfc, flags);
    const uint32_t sideChoice = rng() % 4;
    Set32(0x100, sideChoice == 3 ? (rng() % 2 ? 3u : 99u) : sideChoice);
    // Stopwatch at +0x108: mode 4 (ms).
    Set32(0x108, 4);
    Set64(0x110, coin() ? (gFakePerfCounter - uint64_t(Small(rng, 0, 800))) : 0u);
    Set64(0x118, uint64_t(Small(rng, 0, 500)));
    const uint32_t delayChoices[] = {0u, 25u, 50u, 51u, 100u, 400u};
    Set32(0x120, delayChoices[rng() % 6]);
    Set32(0x124, rng() % 3);
    Set32(0x128, rng() % 3);
    const int32_t minVal = Small(rng, -100, 100);
    const int32_t maxVal = rng() % 5 == 0 ? minVal - Small(rng, 0, 10) : minVal + Small(rng, 0, 200);
    Set32(0x12c, uint32_t(minVal));
    Set32(0x130, uint32_t(maxVal));
    Set32(0x134, uint32_t(Small(rng, -120, 320)));
    Set32(0x138, uint32_t(Small(rng, -5, 10)));
    Set32(0x13c, coin() ? P(&gFonts[0]) : 0);
    Set32(0x140, coin() ? cGZWinSpinner::kDefaultFontId : rng());
    Set16(0x144, uint16_t(int16_t(Small(rng, -4, 32))));
    gBlock[0x146] = uint8_t(rng() % 4);
    for (int i = 0; i < 3; ++i) Set32(0x148 + 4u * i, coin() ? cGZWinSpinner::kUnsetColor : rng());
    Set32(0x154, coin() ? P(&gImages[0]) : 0);
    for (int i = 0; i < 4; ++i) {
        Set32(0x158 + 4u * i, uint32_t(Small(rng, -40, 160)));
        gImageRects[0][i] = Small(rng, -40, 160);
        gImageRects[1][i] = Small(rng, -40, 160);
    }
    Set16(0x168, uint16_t(Small(rng, 0, 64)));
    Set16(0x16a, uint16_t(Small(rng, 0, 64)));
    Set32(0x16c, uint32_t(Small(rng, 2, 48)));
    Set32(0x170, uint32_t(Small(rng, 2, 48)));
    gBlock[0x174] = uint8_t(Small(rng, 0, 16));
    gBlock[0x175] = uint8_t(Small(rng, 0, 16));
    for (int i = 0; i < 4; ++i) Set32(0x178 + 4u * i, rng());
    Set16(0x188, uint16_t(Small(rng, 10, 32)));
    Set16(0x18a, uint16_t(Small(rng, 2, 16)));
    Set32(0x18c, rng());

    // Fake answers.
    gWin.value[0] = rng();
    gWin.On(82, IsFlagSet);
    gWin.Returns(49, uint32_t(Small(rng, -10, 200)));
    gWin.Returns(50, uint32_t(Small(rng, -10, 200)));
    gWin.On(56, GetAreaPtrCb);
    gWin.Returns(78, rng());
    gWin.Returns(105, rng());
    gWin.Returns(134, rng() % 3 == 0 ? 0u : 1u);
    gWin.Returns(142, rng());
    gWin.On(143, ColorFromRgbCb);
    gWin.On(144, ColorToRgbCb);
    gWin.Returns(166, rng() % 2);
    gWin.On(49, VaryingWidth);
    gWin.On(50, VaryingHeight);
    gWin.On(142, VaryingBgColor);

    gFonts[0].Returns(37, uint32_t(Small(rng, 6, 36)));
    gFonts[1].Returns(37, uint32_t(Small(rng, 6, 36)));
    gFonts[0].On(53, FontDrawBox);
    gFonts[1].On(53, FontDrawBox);
    gImages[0].On(11, ImageGetRect0);
    gImages[1].On(11, ImageGetRect1);
    gDc.On(36, DcFillRect);
    gDc.On(39, DcDrawStretched);
    for (unsigned s : {29u, 30u, 31u}) gWm.Returns(s, rng() % 2 ? P(gBlock) : (rng() % 2 ? 0 : rng()));

    gCtrlMgr.value[0] = coin() ? P(&gFonts[1]) : 0;
    gCtrlMgr.value[1] = coin() ? P(&gFonts[0]) : 0;
    gCtrlMgr.value[2] = coin() ? P(&gImages[1]) : 0;
    gCtrlMgr.On(5, CtrlGetFont);
    gCtrlMgr.On(7, CtrlGetImage);

    gLangMgr.Returns(38, coin() ? P(&gLangUtil) : 0);
    gLangUtil.On(16, LangFormatMoney);
    gLangUtil.On(18, LangFormatInt);
}

template <class... Args>
uint32_t Orig(difftest::Context &ctx, uint32_t rva, void *self, Args... args)
{
    return ctx.Original<uint32_t(__thiscall *)(void *, Args...)>(rva)(self, args...);
}

template <class Fn>
void Compare(difftest::Context &ctx, const char *what, uint32_t count, Fn &&run, bool compareBytes = true,
             bool initCaption = false)
{
    static uint8_t after[2][kBlock];
    for (uint32_t seed = 0; seed < count; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        const bool longCap = initCaption && (seed % 3 == 0);
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] { Build(seed, initCaption, longCap); },
                [&] {
                    std::mt19937 rng(seed * 2654435761u + 19);
                    run(side, rng);
                    for (int i = 0; i < 2; ++i) {
                        drawfx::Note("image.refs", uint32_t(gImages[i].refs));
                        drawfx::Note("font.refs", uint32_t(gFonts[i].refs));
                    }
                    if (initCaption) {
                        auto *str = reinterpret_cast<cRZString *>(gBlock + 0x60);
                        drawfx::Note("caption.len", str->Strlen());
                        uint32_t h = 2166136261u;
                        const char *p = str->Data();
                        for (uint32_t i = 0; i < str->Strlen(); ++i) h = (h ^ uint8_t(p[i])) * 16777619u;
                        drawfx::Note("caption.hash", h);
                        DestructCaption();
                    }
                    std::memcpy(after[side], gBlock, kBlock);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], what, seed, errors)) break;
        if (compareBytes && std::memcmp(after[0], after[1], kBlock) != 0) {
            for (uint32_t i = 0; i < kBlock; ++i) {
                if (initCaption && i >= 0x60 && i < 0x80) continue;
                if (after[0][i] != after[1][i]) {
                    ctx.Fail("%s seed %u: byte +%#x differs: orig %02x ours %02x", what, seed, i, after[0][i],
                             after[1][i]);
                    return;
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// Construction and destruction helpers.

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
    for (uint32_t seed = 0; seed < 200; ++seed) {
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
                        origCtor ? Orig(ctx, 0x95c6d1, Obj()) : P(new (Obj()) cGZWinSpinner());
                    drawfx::Note("result", drawfx::Norm(result));
                    std::memcpy(afterCtor[side], gBlock, kBlock);
                    Set32(0x13c, rng() % 2 ? P(&gFonts[0]) : 0);
                    Set32(0x154, rng() % 2 ? P(&gImages[0]) : 0);
                    Set32(0xe8, Get32(0xe8) | (rng() % 2 ? 0x4000u : 0));
                    Set32(0x04, P(&gWm));
                    if (origDtor) Orig(ctx, 0x95c7d3, Obj());
                    else Obj()->cGZWinSpinner::~cGZWinSpinner();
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
                // Skip +0x18c..+0x18f (mBevelColor) after construction: original ctor 0x95c6d1 leaves it uninitialized,
                // whereas ours zero-initializes it to avoid indeterminate-read UB (docs/verification.md).
                if (i >= 0x18c && i < 0x190 && ctor0 != ctor1) continue;
                if (!HeapWord(i) && a[0][i] != a[1][i] &&
                    !vtpair::Same(vtpair::WordAt(a[0], i & ~3u), vtpair::WordAt(a[1], i & ~3u))) {
                    ctx.Fail("%s seed %u: after the %s, object byte +%#x differs: orig %02x ours %02x", what, seed,
                             pass == 0 ? "constructor" : "destructor", i, a[0][i], a[1][i]);
                    failed = true;
                    break;
                }
            }
        }
        if (failed) break;
    }
}

void SetupStopwatchGlobals(ScopedImageBytes<4> &overheadLo, ScopedImageBytes<4> &overheadHi,
                           ScopedImageBytes<20> &scales)
{
    const uint32_t zero = 0;
    std::memcpy(overheadLo.dst, &zero, 4);
    std::memcpy(overheadHi.dst, &zero, 4);
    const float sc[5] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    std::memcpy(scales.dst, sc, 20);
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Lifecycle & COM factory

DIFF_TEST(cGZWinSpinner_Create, 0x95c851)
{
    GameHeap heap;
    for (uint32_t seed = 0; seed < 50; ++seed) {
        cIGZWinSpinner *faces[2] = {};
        uint8_t bytes[2][cGZWinSpinner::kSize] = {};
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    gWm.Reset<fx_slots::cIGZWinMgr>(14);
                    for (unsigned s : {29u, 30u, 31u}) gWm.Returns(s, 0u);
                },
                [&] {
                    faces[side] = side == 0 ? ctx.Original<cIGZWinSpinner *(__cdecl *)()>(0x95c851)()
                                            : cGZWinSpinner::Create();
                    if (!faces[side]) return;
                    auto *const base = reinterpret_cast<uint8_t *>(faces[side]) - 0xf8;
                    std::memcpy(bytes[side], base, cGZWinSpinner::kSize);
                    const uint32_t wm = P(&gWm);
                    std::memcpy(base + 0x04, &wm, 4);
                    auto *const sp = reinterpret_cast<cGZWinSpinner *>(base);
                    if (side == 0) Orig(ctx, 0x95c81c, sp, 1u);
                    else delete sp;
                });
            if (!faces[side]) {
                ctx.Fail("Create seed %u side %d returned null", seed, side);
                return;
            }
        }
        // Verify vtables at +0 and +0xf8, and every spinner field initialized by cGZWinSpinner::cGZWinSpinner().
        if (!vtpair::Same(vtpair::WordAt(bytes[0], 0), vtpair::WordAt(bytes[1], 0))) {
            ctx.Fail("Create seed %u: +0 vtable mismatch", seed);
            return;
        }
        if (!vtpair::Same(vtpair::WordAt(bytes[0], 0xf8), vtpair::WordAt(bytes[1], 0xf8))) {
            ctx.Fail("Create seed %u: +0xf8 vtable mismatch", seed);
            return;
        }
        for (uint32_t i = 0xfc; i < 0x18c; ++i) {
            if ((i >= 0x104 && i < 0x108) || (i >= 0x10c && i < 0x110) || i == 0x147 || (i >= 0x176 && i < 0x178))
                continue;
            if (bytes[0][i] != bytes[1][i]) {
                ctx.Fail("Create seed %u: byte +%#x differs: orig %02x ours %02x", seed, i, bytes[0][i], bytes[1][i]);
                return;
            }
        }
        ++ctx.cases;
    }
}

DIFF_TEST(cGZWinSpinner_Construct, 0x95c6d1) { Lifetime(ctx, "Construct", true, false, true, true); }
DIFF_TEST(cGZWinSpinner_Destruct, 0x95c7d3) { Lifetime(ctx, "Destruct", false, false, true, false); }

DIFF_TEST(cGZWinSpinner_DeletingDestructor, 0x95c81c)
{
    GameHeap heap;
    using DelDtor = cGZWinSpinner *(__thiscall *)(cGZWinSpinner *, uint32_t);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] { Build(seed); },
                [&] {
                    std::mt19937 rng(seed + 99);
                    const uint32_t flags = (rng() & ~1u) | (seed % 2);
                    cGZWinSpinner *spinner = Obj();
                    if (flags & 1) {
                        spinner = static_cast<cGZWinSpinner *>(::operator new(cGZWinSpinner::kSize));
                        std::memcpy(static_cast<void *>(spinner), gBlock, cGZWinSpinner::kSize);
                        drawfx::AddRange(spinner, cGZWinSpinner::kSize, kBlockTag);
                    }
                    new (spinner) cGZWinSpinner();
                    const uint32_t wm = P(&gWm);
                    std::memcpy(reinterpret_cast<uint8_t *>(spinner) + 0x04, &wm, 4);
                    uint32_t result = 0;
                    if (side == 0) {
                        result = Orig(ctx, 0x95c81c, spinner, flags);
                    } else {
                        uintptr_t vtable = 0;
                        std::memcpy(&vtable, spinner, sizeof(vtable));
                        DelDtor fn = nullptr;
                        std::memcpy(&fn, reinterpret_cast<const uint8_t *>(vtable) + 170 * sizeof(void *), sizeof(fn));
                        result = P(fn(spinner, flags));
                    }
                    drawfx::Note("result is this", result == P(spinner));
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "DeletingDestructor", seed, errors)) break;
    }
}

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown and cGZWin overrides

DIFF_TEST(cGZWinSpinner_QueryInterface, 0x95d021)
{
    constexpr uint32_t kIids[] = {cIGZWinSpinner::kIID, 0x00000001u, 0x22ba0121u, 0xe98b2f57u, 0x12345678u, 0u};
    Compare(ctx, "QueryInterface", 300, [&](int side, std::mt19937 &rng) {
        const uint32_t iid = rng() % 6 < 5 ? kIids[rng() % 5] : rng();
        void *out = reinterpret_cast<void *>(0xdeadbeefu);
        const bool ok = side == 0 ? (Orig(ctx, 0x95d021, Obj(), iid, &out) & 0xff) != 0
                                  : Obj()->cGZWinSpinner::QueryInterface(iid, &out);
        drawfx::Note("ok", ok);
        drawfx::Note("out", drawfx::Norm(P(out)));
    });
}

// Covers both 0x95cf42 and its Ghidra-split tail block 0x95cf5e.
DIFF_TEST(cGZWinSpinner_Activate, 0x95cf42)
{
    ScopedImageBytes<4> ctrlCache(0x10f51b0);
    ScopedImageBytes<4> langCache(0x10f51c8);
    ScopedImageBytes<4> fwGlobal(0x10c9378);
    const uint32_t zero = 0;
    std::memcpy(fwGlobal.dst, &zero, 4);
    std::memcpy(langCache.dst, &zero, 4);
    Compare(
        ctx, "Activate", 400,
        [&](int side, std::mt19937 &rng) {
            const uint32_t ctrlPtr = (rng() % 3 == 0) ? 0u : P(&gCtrlMgr);
            std::memcpy(ctrlCache.dst, &ctrlPtr, 4);
            // Force some width/height < 1 cases.
            if (rng() % 3 == 0) gWin.Returns(49, uint32_t(Small(rng, -5, 0)));
            if (rng() % 3 == 0) gWin.Returns(50, uint32_t(Small(rng, -5, 0)));
            const bool ok =
                side == 0 ? (Orig(ctx, 0x95cf42, Obj()) & 0xff) != 0 : Obj()->cGZWinSpinner::Activate();
            drawfx::Note("ok", ok);
        },
        true, true);
}

DIFF_TEST(cGZWinSpinner_Teardown, 0x95d4c8)
{
    Compare(ctx, "Teardown", 200, [&](int side, std::mt19937 &) {
        const bool ok = side == 0 ? (Orig(ctx, 0x95d4c8, Obj()) & 0xff) != 0 : Obj()->cGZWinSpinner::Teardown();
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSpinner_SetArea, 0x95d059)
{
    Compare(ctx, "SetArea", 500, [&](int side, std::mt19937 &rng) {
        int32_t l = Small(rng, -40, 80), t = Small(rng, -40, 80);
        int32_t r = l + Small(rng, -10, 120), b = t + Small(rng, -10, 120);
        if (rng() % 4 == 0) {
            // Exact match with gAreaRect so operator== returns true.
            l = gAreaRect[0];
            t = gAreaRect[1];
            r = gAreaRect[2];
            b = gAreaRect[3];
        }
        if (side == 0) Orig(ctx, 0x95d059, Obj(), l, t, r, b);
        else Obj()->cGZWinSpinner::SetArea(l, t, r, b);
    });
}

DIFF_TEST(cGZWinSpinner_Draw, 0x95ca14)
{
    ScopedImageBytes<4> ohLo(cRZStopwatch::kOverheadRva);
    ScopedImageBytes<4> ohHi(cRZStopwatch::kOverheadRva + 4);
    ScopedImageBytes<20> scales(cRZStopwatch::kScalesRva);
    SetupStopwatchGlobals(ohLo, ohHi, scales);
    ScopedPerfCounter perf(&FakePerfCounter);
    shape::CodePatch readPerfPatch(0x1c95c4, shape::CodeOf(&FakeReadPerfCounter));

    Compare(
        ctx, "Draw", 500,
        [&](int side, std::mt19937 &) {
            const bool ok = side == 0 ? (Orig(ctx, 0x95ca14, Obj()) & 0xff) != 0 : Obj()->cGZWinSpinner::Draw();
            drawfx::Note("ok", ok);
        },
        true, true);
}

DIFF_TEST(cGZWinSpinner_DrawDefault, 0x95d5ea)
{
    Compare(ctx, "DrawDefault", 300, [&](int side, std::mt19937 &rng) {
        const int32_t offsetX = Small(rng, -40, 160);
        if (side == 0) Orig(ctx, 0x95d5ea, Obj(), offsetX);
        else Obj()->DrawDefault(offsetX);
    });
}

DIFF_TEST(cGZWinSpinner_DrawImage, 0x95d69a)
{
    Compare(ctx, "DrawImage", 400, [&](int side, std::mt19937 &rng) {
        const int32_t offsetX = Small(rng, -40, 160);
        if (side == 0) Orig(ctx, 0x95d69a, Obj(), offsetX);
        else Obj()->DrawImage(offsetX);
    });
}

// ---------------------------------------------------------------------------------------------------------
// Input & hit testing

DIFF_TEST(cGZWinSpinner_Input, 0x95c892)
{
    ScopedPerfCounter perf(&FakePerfCounter);
    shape::CodePatch readPerfPatch(0x1c95c4, shape::CodeOf(&FakeReadPerfCounter));

    constexpr uint32_t kKeys[] = {0x23u, 0x24u, 0x26u, 0x28u, 0x0du, 0x1bu, 0x41u};
    Compare(ctx, "OnKeyDown", 300, [&](int side, std::mt19937 &rng) {
        const uint32_t key = kKeys[rng() % 7];
        const uint32_t mod = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x95c892, Obj(), key, mod) & 0xff) != 0
                                  : Obj()->cGZWinSpinner::OnKeyDown(key, mod);
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "OnKeyUp", 200, [&](int side, std::mt19937 &rng) {
        const uint32_t key = rng();
        const uint32_t mod = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x93755f, Obj(), key, mod) & 0xff) != 0
                                  : Obj()->cGZWinSpinner::OnKeyUp(key, mod);
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "HitTest", 400, [&](int side, std::mt19937 &rng) {
        int32_t x = Small(rng, -10, 220);
        int32_t y = Small(rng, -10, 220);
        if (rng() % 3 == 0) {
            // Pin x to the exact button boundary (GetWidth() - mButtonWidth for DigitsLeft, mButtonWidth for DigitsRight).
            // VaryingWidth returns gWin.ret[49] + 4 on the first GetWidth() call after GetHeight() (+4).
            const int32_t w = int32_t(gWin.ret[49] + 8u);
            const int32_t bw = int32_t(Get32(0x16c));
            x = (Get32(0x100) == cGZWinSpinner::kDigitsLeft) ? (w - bw) : bw;
            y = int32_t(gWin.ret[50] + 4u) / 2;
        }
        int32_t outBtn = -99;
        const bool ok = side == 0 ? (Orig(ctx, 0x95d56b, Obj(), &outBtn, x, y) & 0xff) != 0
                                  : Obj()->HitTest(&outBtn, x, y);
        drawfx::Note("ok", ok);
        drawfx::Note("btn", uint32_t(outBtn));
    });

    Compare(ctx, "OnMouseDown", 300, [&](int side, std::mt19937 &rng) {
        const int32_t x = Small(rng, -10, 220);
        const int32_t y = Small(rng, -10, 220);
        const uint32_t keys = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x95c90f, Obj(), x, y, keys) & 0xff) != 0
                                  : Obj()->cGZWinSpinner::OnMouseDown(x, y, keys);
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "OnMouseUp", 200, [&](int side, std::mt19937 &rng) {
        const int32_t x = Small(rng, -10, 220);
        const int32_t y = Small(rng, -10, 220);
        const uint32_t keys = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x95c9e2, Obj(), x, y, keys) & 0xff) != 0
                                  : Obj()->cGZWinSpinner::OnMouseUp(x, y, keys);
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "OnMouseMove", 300, [&](int side, std::mt19937 &rng) {
        const int32_t x = Small(rng, -10, 220);
        const int32_t y = Small(rng, -10, 220);
        const uint32_t keys = rng();
        const bool ok = side == 0 ? (Orig(ctx, 0x95c989, Obj(), x, y, keys) & 0xff) != 0
                                  : Obj()->cGZWinSpinner::OnMouseMove(x, y, keys);
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "OnCaptureChanged", 200, [&](int side, std::mt19937 &rng) {
        auto *const oldCap = reinterpret_cast<ifaces::cIGZWin *>(uintptr_t(rng()));
        auto *const newCap =
            rng() % 2 ? As<ifaces::cIGZWin>(static_cast<cIGZWin *>(Obj()))
                      : reinterpret_cast<ifaces::cIGZWin *>(uintptr_t(P(&gOwner)));
        const bool ok = side == 0 ? (Orig(ctx, 0x95c878, Obj(), oldCap, newCap) & 0xff) != 0
                                  : Obj()->cGZWinSpinner::OnCaptureChanged(oldCap, newCap);
        drawfx::Note("ok", ok);
    });
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinSpinner face methods (slots 3..34) & internal helpers

DIFF_TEST(cGZWinSpinner_FaceAccessors, 0x95d3f4)
{
    ScopedImageBytes<4> ctrlCache(0x10f51b0);
    ScopedImageBytes<4> langCache(0x10f51c8);
    ScopedImageBytes<4> fwGlobal(0x10c9378);
    const uint32_t zero = 0;
    std::memcpy(fwGlobal.dst, &zero, 4);

    Compare(ctx, "GetWindow", 100, [&](int side, std::mt19937 &) {
        const uint32_t w = side == 0 ? Orig(ctx, 0x5b8509, Face()) : P(Obj()->cGZWinSpinner::GetWindow());
        drawfx::Note("win", drawfx::Norm(w));
    });

    Compare(ctx, "SetDigits", 250, [&](int side, std::mt19937 &rng) {
        const uint32_t d = rng() % 5;
        const bool ok = side == 0 ? (Orig(ctx, 0x95d3f4, Face(), d) & 0xff) != 0 : Obj()->cGZWinSpinner::SetDigits(d);
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "GetDigits", 100, [&](int side, std::mt19937 &) {
        uint32_t out = 0xdeadbeefu;
        const bool ok =
            side == 0 ? (Orig(ctx, 0x95acd6, Face(), &out) & 0xff) != 0 : Obj()->cGZWinSpinner::GetDigits(&out);
        drawfx::Note("ok", ok);
        drawfx::Note("out", out);
    });

    constexpr uint32_t kFlagMasks[] = {cIGZWinSpinner::kFlagOutline,
                                       cIGZWinSpinner::kFlagFill,
                                       cIGZWinSpinner::kFlagAutoNumber,
                                       cIGZWinSpinner::kFlagAutoNumberComma,
                                       cIGZWinSpinner::kFlagAutoNumberCurrency,
                                       cIGZWinSpinner::kFlagUseImageRect,
                                       0x0004u};
    Compare(
        ctx, "SetFlag", 400,
        [&](int side, std::mt19937 &rng) {
            const uint32_t langPtr = (rng() % 2) ? P(&gLangMgr) : 0u;
            std::memcpy(langCache.dst, &langPtr, 4);
            const uint32_t mask = kFlagMasks[rng() % 7];
            const bool on = (rng() % 2) != 0;
            const bool ok = side == 0 ? (Orig(ctx, 0x95d94f, Obj(), mask, uint32_t(on ? 1 : 0)) & 0xff) != 0
                                      : Obj()->cGZWinSpinner::SetFlag(mask, on);
            drawfx::Note("ok", ok);
        },
        true, true);

    Compare(ctx, "IsFlagSet", 150, [&](int side, std::mt19937 &rng) {
        const uint32_t mask = kFlagMasks[rng() % 7];
        const bool ok =
            side == 0 ? (Orig(ctx, 0x936a5c, Obj(), mask) & 0xff) != 0 : Obj()->cGZWinSpinner::IsFlagSet(mask);
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "GetValue", 100, [&](int side, std::mt19937 &) {
        const int32_t v = side == 0 ? int32_t(Orig(ctx, 0x1674b0, Face())) : Obj()->cGZWinSpinner::GetValue();
        drawfx::Note("val", uint32_t(v));
    });

    Compare(
        ctx, "SetValue", 300,
        [&](int side, std::mt19937 &rng) {
            const uint32_t langPtr = (rng() % 2) ? P(&gLangMgr) : 0u;
            std::memcpy(langCache.dst, &langPtr, 4);
            const int32_t val = (rng() % 4 == 0) ? int32_t(Get32(0x134)) : Small(rng, -150, 350);
            const bool ok =
                side == 0 ? (Orig(ctx, 0x95d46e, Face(), val) & 0xff) != 0 : Obj()->cGZWinSpinner::SetValue(val);
            drawfx::Note("ok", ok);
        },
        true, true);

    Compare(ctx, "RangeAndStep", 150, [&](int side, std::mt19937 &rng) {
        const int32_t lo = Small(rng, -200, 200), hi = Small(rng, -200, 200), st = Small(rng, -10, 20);
        int32_t oLo = 0, oHi = 0, oSt = 0;
        const bool ok1 =
            side == 0 ? (Orig(ctx, 0x95d347, Face(), lo, hi) & 0xff) != 0 : Obj()->cGZWinSpinner::SetRange(lo, hi);
        const bool ok2 = side == 0 ? (Orig(ctx, 0x95ce64, Face(), &oLo, &oHi) & 0xff) != 0
                                   : Obj()->cGZWinSpinner::GetRange(&oLo, &oHi);
        const bool ok3 =
            side == 0 ? (Orig(ctx, 0x435250, Face(), st) & 0xff) != 0 : Obj()->cGZWinSpinner::SetStepSize(st);
        const bool ok4 =
            side == 0 ? (Orig(ctx, 0x95cefa, Face(), &oSt) & 0xff) != 0 : Obj()->cGZWinSpinner::GetStepSize(&oSt);
        drawfx::Note("oks", (uint32_t(ok1) << 3) | (uint32_t(ok2) << 2) | (uint32_t(ok3) << 1) | uint32_t(ok4));
        drawfx::Note("lo", uint32_t(oLo));
        drawfx::Note("hi", uint32_t(oHi));
        drawfx::Note("st", uint32_t(oSt));
    });

    Compare(ctx, "ImageSlots", 300, [&](int side, std::mt19937 &rng) {
        const uint32_t op = rng() % 5;
        auto *const img =
            (rng() % 3 == 0) ? nullptr : reinterpret_cast<cIGZLegacyImage *>(&gImages[rng() % 2]);
        int32_t rect[4] = {Small(rng, -20, 40), Small(rng, -20, 40), Small(rng, 40, 160), Small(rng, 40, 160)};
        bool ok = false;
        if (op == 0) {
            const int32_t *rptr = (rng() % 2) ? rect : nullptr;
            ok = side == 0 ? (Orig(ctx, 0x95d2e6, Face(), img, rptr) & 0xff) != 0
                           : Obj()->cGZWinSpinner::SetImage(img, rptr);
        } else if (op == 1) {
            ok = side == 0 ? (Orig(ctx, 0x95d1a0, Face(), img) & 0xff) != 0
                           : Obj()->cGZWinSpinner::SetImageOnly(img);
        } else if (op == 2) {
            cIGZLegacyImage *outImg = nullptr;
            ok = side == 0 ? (Orig(ctx, 0x94f5e9, Face(), &outImg) & 0xff) != 0
                           : Obj()->cGZWinSpinner::GetImage(&outImg);
            drawfx::Note("outImg", drawfx::Norm(P(outImg)));
        } else if (op == 3) {
            ok = side == 0 ? (Orig(ctx, 0x95d1cb, Face(), rect) & 0xff) != 0
                           : Obj()->cGZWinSpinner::SetImageRect(rect);
        } else {
            int32_t outRect[4] = {};
            ok = side == 0 ? (Orig(ctx, 0x95cdde, Face(), outRect) & 0xff) != 0
                           : Obj()->cGZWinSpinner::GetImageRect(outRect);
            for (int i = 0; i < 4; ++i) drawfx::Note("outRect", uint32_t(outRect[i]));
        }
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "FontSlots", 300, [&](int side, std::mt19937 &rng) {
        const uint32_t ctrlPtr = P(&gCtrlMgr);
        std::memcpy(ctrlCache.dst, &ctrlPtr, 4);
        const uint32_t op = rng() % 3;
        bool ok = false;
        if (op == 0) {
            const uint32_t fWord = (rng() % 3 == 0) ? 0u : P(&gFonts[rng() % 2]);
            ok = side == 0 ? (Orig(ctx, 0x95d1f3, Face(), fWord) & 0xff) != 0
                           : Obj()->cGZWinSpinner::SetFont(reinterpret_cast<cIGZFont *>(static_cast<uintptr_t>(fWord)));
        } else if (op == 1) {
            const uint32_t fid = (rng() % 2) ? cGZWinSpinner::kDefaultFontId : rng();
            ok = side == 0 ? (Orig(ctx, 0x95d28e, Face(), fid) & 0xff) != 0
                           : Obj()->cGZWinSpinner::SetFontId(fid);
        } else {
            uint32_t fid = 0;
            ok = side == 0 ? (Orig(ctx, 0x95ce3f, Face(), &fid) & 0xff) != 0
                           : Obj()->cGZWinSpinner::GetFontId(&fid);
            drawfx::Note("fid", fid);
        }
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "ColorSlots", 300, [&](int side, std::mt19937 &rng) {
        const uint32_t op = rng() % 5;
        const uint32_t idx = rng() % 3;
        const uint32_t col = (rng() % 4 == 0) ? Get32(0x148 + 4u * idx) : rng();
        uint32_t out = 0x12345678u;
        bool ok = false;
        if (op == 0) {
            ok = side == 0 ? (Orig(ctx, 0x95d269, Face(), idx, col) & 0xff) != 0
                           : Obj()->cGZWinSpinner::SetColorRGB(idx, col);
        } else if (op == 1) {
            ok = side == 0 ? (Orig(ctx, 0x95d232, Face(), idx, col) & 0xff) != 0
                           : Obj()->cGZWinSpinner::SetColor(idx, col);
        } else if (op == 2) {
            ok = side == 0 ? (Orig(ctx, 0x95ce20, Face(), idx, &out) & 0xff) != 0
                           : Obj()->cGZWinSpinner::GetColorRGB(idx, &out);
            drawfx::Note("out", out);
        } else if (op == 3) {
            ok = side == 0 ? (Orig(ctx, 0x95cdf2, Face(), idx, &out) & 0xff) != 0
                           : Obj()->cGZWinSpinner::GetColor(idx, &out);
            drawfx::Note("out", out);
        } else {
            ok = side == 0 ? (Orig(ctx, 0x95c83e, Face(), idx) & 0xff) != 0
                           : Obj()->cGZWinSpinner::ClearColor(idx);
        }
        drawfx::Note("ok", ok);
    });

    Compare(ctx, "AlignGutterOutline", 300, [&](int side, std::mt19937 &rng) {
        const uint32_t op = rng() % 8;
        bool ok = false;
        if (op == 0) {
            const uint32_t a = rng() % 4;
            ok = side == 0 ? (Orig(ctx, 0x95d434, Face(), a) & 0xff) != 0 : Obj()->cGZWinSpinner::SetAlign(a);
        } else if (op == 1) {
            uint32_t a = 0xdeadbeefu;
            ok = side == 0 ? (Orig(ctx, 0x95cf08, Face(), &a) & 0xff) != 0 : Obj()->cGZWinSpinner::GetAlign(&a);
            drawfx::Note("align", a);
        } else if (op == 2) {
            const int32_t gx = Small(rng, 0, 20), gy = Small(rng, 0, 20);
            ok = side == 0 ? (Orig(ctx, 0x95d2c8, Face(), gx, gy) & 0xff) != 0
                           : Obj()->cGZWinSpinner::SetGutters(gx, gy);
        } else if (op == 3) {
            uint8_t gx = 0, gy = 0;
            ok = side == 0 ? (Orig(ctx, 0x95ce4d, Face(), &gx, &gy) & 0xff) != 0
                           : Obj()->cGZWinSpinner::GetGutters(&gx, &gy);
            drawfx::Note("gutters", (uint32_t(gx) << 8) | gy);
        } else if (op == 4) {
            const uint32_t c0 = rng(), c1 = rng(), c2 = rng(), c3 = rng();
            ok = side == 0 ? (Orig(ctx, 0x95d37e, Face(), c0, c1, c2, c3) & 0xff) != 0
                           : Obj()->cGZWinSpinner::SetOutlineColors(c0, c1, c2, c3);
        } else if (op == 5) {
            uint32_t c0 = 0, c1 = 0, c2 = 0, c3 = 0;
            ok = side == 0 ? (Orig(ctx, 0x95ce91, Face(), &c0, &c1, &c2, &c3) & 0xff) != 0
                           : Obj()->cGZWinSpinner::GetOutlineColors(&c0, &c1, &c2, &c3);
            drawfx::Note("c0", c0);
            drawfx::Note("c1", c1);
            drawfx::Note("c2", c2);
            drawfx::Note("c3", c3);
        } else if (op == 6) {
            const uint32_t s = rng() % 4;
            const uint32_t c = rng();
            ok = side == 0 ? (Orig(ctx, 0x95d35a, Face(), s, &c) & 0xff) != 0
                           : Obj()->cGZWinSpinner::SetOutlineColorRGB(s, &c);
        } else {
            const uint32_t s = rng() % 4;
            uint32_t c = 0;
            ok = side == 0 ? (Orig(ctx, 0x95ce7b, Face(), s, &c) & 0xff) != 0
                           : Obj()->cGZWinSpinner::GetOutlineColorRGB(s, &c);
            drawfx::Note("c", c);
        }
        drawfx::Note("ok", ok);
    });
}

DIFF_TEST(cGZWinSpinner_Helpers, 0x95d4f5)
{
    ScopedImageBytes<4> langCache(0x10f51c8);
    ScopedImageBytes<4> fwGlobal(0x10c9378);
    const uint32_t zero = 0;
    std::memcpy(fwGlobal.dst, &zero, 4);

    Compare(ctx, "UpdateImageMetrics", 200, [&](int side, std::mt19937 &) {
        if (side == 0) Orig(ctx, 0x95d4f5, Obj());
        else Obj()->UpdateImageMetrics();
    });

    Compare(ctx, "UpdateArea", 150, [&](int side, std::mt19937 &) {
        if (side == 0) Orig(ctx, 0x95d869, Obj());
        else Obj()->UpdateArea();
    });

    Compare(
        ctx, "FormatCaption", 300,
        [&](int side, std::mt19937 &rng) {
            const uint32_t langPtr = (rng() % 3 == 0) ? 0u : P(&gLangMgr);
            std::memcpy(langCache.dst, &langPtr, 4);
            const bool ok =
                side == 0 ? (Orig(ctx, 0x95d8a0, Obj()) & 0xff) != 0 : Obj()->FormatCaption();
            drawfx::Note("ok", ok);
        },
        true, true);
}
