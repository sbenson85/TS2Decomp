// Differential tests for GetCachedFontSys (0x9c59ad) and ParseFontStyleDefinition (0xb824b0)
// (src/ui/cTSUIServiceManager.h/.size.cpp, lane 261221z).
#include "difftest.h"
#include "ts_services_fixture.h"

#include "gz/cIGZFont.h"
#include "gz/cIGZFontSys.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZString.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinAnimationRecorder.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace font_style_test {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

enum : unsigned {
    kFramework = 0,
    kFontSys,
    kWinCtrlMgr,
    kGraphicSys,
    kFont,
    kPreCachedFontSys,
};

constexpr uint32_t kCellFramework = 0x10c9378;
constexpr uint32_t kCellFontSysCache = 0x10f51c0;
constexpr uint32_t kCellWinCtrlB = 0x10f51b0;

constexpr uint32_t kFontSysServiceId = 0x20673960u;
constexpr uint32_t kFontSysIid = 0x673960u;
constexpr uint32_t kWinCtrlServiceId = 0xc2c2eb0fu;
constexpr uint32_t kWinCtrlIid = 0x22c2eb1fu;
constexpr uint32_t kGraphicSysServiceId = 0xc416025cu;
constexpr uint32_t kGraphicSysIid = 0x73283cu;

constexpr uint32_t kSentinelStyleId = 0xdeadbeefu;

struct World {
    bool hasFramework = true;
    bool hasFontSys = true;
    bool hasWinCtrlMgr = true;
    bool hasGraphicSys = true;
    bool preCacheFontSys = false;
    bool preCacheWinCtrlB = false;
    bool findFontReturnsFont = true;
    uint32_t nativeColorXor = 0x13570000u;
};
World gW;

uint32_t HashText(const char *s)
{
    uint32_t h = 0x811c9dc5u;
    if (!s) return 0;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p; ++p) h = (h ^ *p) * 0x01000193u;
    return h;
}

void LogString(const cIGZString *s)
{
    if (!s) {
        Ev(0x7e570000u);
        return;
    }
    const char *text = s->ToChar();
    Ev(0x7e570001u);
    Ev(HashText(text));
    Ev(static_cast<uint32_t>(std::strlen(text)));
    Ev(static_cast<const cRZString *>(s)->mRefCount);
}

uint32_t FloatBits(float f)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    return bits;
}

void WriteOutPtr(uint32_t addr, void *ptr)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(addr)), &ptr, sizeof(ptr));
}

uint32_t GetSystemService(Obj *, uint32_t *args)
{
    const uint32_t id = args[0];
    const uint32_t iid = args[1];
    Obj *answer = nullptr;
    if (id == kFontSysServiceId && iid == kFontSysIid) answer = gW.hasFontSys ? &F(kFontSys) : nullptr;
    else if (id == kWinCtrlServiceId && iid == kWinCtrlIid) answer = gW.hasWinCtrlMgr ? &F(kWinCtrlMgr) : nullptr;
    else if (id == kGraphicSysServiceId && iid == kGraphicSysIid) answer = gW.hasGraphicSys ? &F(kGraphicSys) : nullptr;
    if (!answer) return 0x100u;
    ++answer->refs;
    WriteOutPtr(args[2], answer);
    return 0x101u;
}

uint32_t __fastcall FindFontFn(Obj *, void *, const cIGZString *names, uint32_t group, uint32_t size, uint32_t style,
                               uint32_t sharedRaw)
{
    Ev(0xf0110001u);
    LogString(names);
    Ev(group);
    Ev(size);
    Ev(style);
    Ev(sharedRaw & 0xffu);
    if (!gW.findFontReturnsFont) return 0u;
    ++F(kFont).refs;
    return P(&F(kFont));
}

uint32_t __fastcall ConvertRGBToNativeFn(Obj *, void *, uint32_t rRaw, uint32_t gRaw, uint32_t bRaw)
{
    const uint32_t r = rRaw & 0xffu;
    const uint32_t g = gRaw & 0xffu;
    const uint32_t b = bRaw & 0xffu;
    Ev(0x9f340001u);
    Ev(r);
    Ev(g);
    Ev(b);
    return gW.nativeColorXor ^ ((r << 16) | (g << 8) | b);
}

uint32_t __fastcall FontSetColoursFn(Obj *, void *, uint32_t fg, uint32_t bg)
{
    Ev(0xf0140001u);
    Ev(fg);
    Ev(bg);
    return 0u;
}

uint32_t __fastcall FontSetQualityFn(Obj *, void *, uint32_t mode)
{
    Ev(0xf0160001u);
    Ev(mode);
    return 0u;
}

uint32_t __fastcall FontSetGammaFn(Obj *, void *, float gamma)
{
    Ev(0xf0180001u);
    Ev(FloatBits(gamma));
    return 0u;
}

uint32_t __fastcall FontSetContrastFn(Obj *, void *, float contrast)
{
    Ev(0xf0200001u);
    Ev(FloatBits(contrast));
    return 0u;
}

uint32_t __fastcall FontSetScaleFn(Obj *, void *, float sx, float sy)
{
    Ev(0xf0300001u);
    Ev(FloatBits(sx));
    Ev(FloatBits(sy));
    return 0u;
}

uint32_t __fastcall FontSetSpacingFn(Obj *, void *, int32_t x, int32_t y)
{
    Ev(0xf0340001u);
    Ev(static_cast<uint32_t>(x));
    Ev(static_cast<uint32_t>(y));
    return 0u;
}

void ResetWorld()
{
    svcfx::ResetAll();
    F(kFramework).Set(5, "ddp", 0u, &GetSystemService);
    F(kFontSys).table[11] = reinterpret_cast<void *>(&FindFontFn);
    F(kPreCachedFontSys).table[11] = reinterpret_cast<void *>(&FindFontFn);
    F(kGraphicSys).table[34] = reinterpret_cast<void *>(&ConvertRGBToNativeFn);
    F(kFont).table[14] = reinterpret_cast<void *>(&FontSetColoursFn);
    F(kFont).table[16] = reinterpret_cast<void *>(&FontSetQualityFn);
    F(kFont).table[18] = reinterpret_cast<void *>(&FontSetGammaFn);
    F(kFont).table[20] = reinterpret_cast<void *>(&FontSetContrastFn);
    F(kFont).table[30] = reinterpret_cast<void *>(&FontSetScaleFn);
    F(kFont).table[34] = reinterpret_cast<void *>(&FontSetSpacingFn);

    GlobalFrameworkFace() = gW.hasFramework ? &F(kFramework) : nullptr;
    cTSWinAnimationRecorder::CachedFontSys() =
        gW.preCacheFontSys ? reinterpret_cast<winrec_detail::cIGZFontSysRecorder *>(&F(kPreCachedFontSys)) : nullptr;
    CachedServiceObjectB() = gW.preCacheWinCtrlB ? &F(kWinCtrlMgr) : nullptr;
}

void Capture(Blob &b, uint32_t retPtr, uint32_t styleId)
{
    b.push_back(svcfx::Norm(retPtr));
    b.push_back(styleId);
    b.push_back(svcfx::Norm(P(cTSWinAnimationRecorder::CachedFontSys())));
    b.push_back(svcfx::Norm(P(CachedServiceObjectB())));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    svcfx::CaptureFakes(b);
}

void SaveCells(svcfx::Globals &g)
{
    g.SetWord(kCellFramework, 0);
    g.SetWord(kCellFontSysCache, 0);
    g.SetWord(kCellWinCtrlB, 0);
}

bool RunOne(difftest::Context &ctx, const char *label, uint32_t seed, const std::string &def, const World &w)
{
    Blob res[2];
    long long allocBlocks[2] = {0, 0};
    long long allocBytes[2] = {0, 0};
    for (int side = 0; side < 2; ++side) {
        gW = w;
        ResetWorld();
        cRZString input;
        input.mString = def;
        uint32_t styleId = kSentinelStyleId;
        void *font = nullptr;
        {
            difftest::AllocationCounter ac;
            if (side == 0) {
                font = ctx.Original<void *(__cdecl *)(const cRZString *, uint32_t *)>(0xb824b0)(&input, &styleId);
            } else {
                font = ParseFontStyleDefinition(&input, &styleId);
            }
            allocBlocks[side] = ac.Blocks();
            allocBytes[side] = ac.Bytes();
        }
        Capture(res[side], P(font), styleId);
    }
    if (allocBlocks[0] != allocBlocks[1] || allocBytes[0] != allocBytes[1]) {
        ctx.Fail("%s seed %u: alloc mismatch (%lld/%lld vs %lld/%lld)", label, seed, allocBlocks[0], allocBytes[0],
                 allocBlocks[1], allocBytes[1]);
        return false;
    }
    return svcfx::Same(ctx, res[0], res[1], label, seed);
}

} // namespace font_style_test

DIFF_TEST(FontStyle_GetCachedFontSys, 0x9c59ad)
{
    using namespace font_style_test;
    svcfx::Globals globals;
    SaveCells(globals);

    struct Case {
        bool fw, fontSys, preCached;
    };
    const Case cases[] = {
        {false, false, false},
        {true, false, false},
        {true, true, false},
        {false, false, true},
        {true, true, true},
    };
    for (uint32_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        Blob res[2];
        for (int side = 0; side < 2; ++side) {
            gW = World{};
            gW.hasFramework = cases[i].fw;
            gW.hasFontSys = cases[i].fontSys;
            gW.preCacheFontSys = cases[i].preCached;
            ResetWorld();
            void *got = nullptr;
            if (side == 0) {
                got = ctx.Original<void *(__cdecl *)()>(0x9c59ad)();
            } else {
                got = GetCachedFontSysService();
            }
            Capture(res[side], P(got), 0u);
        }
        if (!svcfx::Same(ctx, res[0], res[1], "GetCachedFontSys", i)) return;
    }
}

DIFF_TEST(FontStyle_ParseKeywordsAndEdges, 0xb824b0)
{
    using namespace font_style_test;
    svcfx::Globals globals;
    SaveCells(globals);

    uint32_t seed = 0;
    // Null fontSys (early return before writing *outStyleId).
    {
        World w{};
        w.hasFramework = false;
        if (!RunOne(ctx, "null_fw", seed++, "Arial,12,bold,0x1234", w)) return;
        w.hasFramework = true;
        w.hasFontSys = false;
        if (!RunOne(ctx, "null_fontsys", seed++, "Arial,12,bold,0x1234", w)) return;
    }
    // FindFont returns null (styleId still written; ctrlMgr cache untouched).
    {
        World w{};
        w.findFontReturnsFont = false;
        if (!RunOne(ctx, "findfont_null", seed++, "Missing,16,italic|aa=bg|color=1,2,3,0xabcd", w)) return;
    }
    // ctrlB null (font returned; no font setters called).
    {
        World w{};
        w.hasWinCtrlMgr = false;
        if (!RunOne(ctx, "ctrlb_null", seed++, "Arial,14,bold|aa=color|color=10,20,30|gamma=1.5|xscale=2.0|charspacing=3,0x55", w))
            return;
    }
    // ctrlB pre-cached (framework not queried for ctrlMgr).
    {
        World w{};
        w.preCacheWinCtrlB = true;
        if (!RunOne(ctx, "ctrlb_precached", seed++, "Arial,14,shadow|aa=none,0x66", w)) return;
    }

    const char *const defs[] = {
        // Empty / short / missing parts
        "",
        "Arial",
        "Arial,12",
        "Arial,12,regular",
        "Arial,12,,0x1234",
        // Sizes & style ids
        "Arial,0x10,,0xabcd",
        "Arial,24,,100",
        "Arial,0,,0x0",
        "\"Sim Sans, Backup Sans\",18,bold,0x9999",
        "VeryLongFamilyNameExceedingSmallStringBuffer,15,italic,0x77",
        // Individual & combined style flags + mixed case keys
        "F,10,bold,0x1",
        "F,10,BOLD,0x2",
        "F,10,italic,0x3",
        "F,10,Italic,0x4",
        "F,10,under,0x5",
        "F,10,underline,0x6",
        "F,10,UNDERLINE,0x7",
        "F,10,strike,0x8",
        "F,10,strikethrough,0x9",
        "F,10,StrikeThrough,0xa",
        "F,10,shadow,0xb",
        "F,10,SHADOW,0xc",
        "F,10,bold|italic|under|strike|shadow,0xd",
        // Leading '=' must NOT split (eqPos > 0)
        "F,10,=bold,0xe",
        "F,10,=color=1,2,3,0xf",
        // aa values (value is case-sensitive!)
        "F,10,aa=none,0x10",
        "F,10,aa=color,0x11",
        "F,10,aa=bg,0x12",
        "F,10,aa=background,0x13",
        "F,10,AA=background,0x14",
        "F,10,aa=NONE,0x15",
        "F,10,aa=Color,0x16",
        "F,10,aa=BG,0x17",
        "F,10,aa=unknown,0x18",
        "F,10,aa=,0x19",
        "F,10,aa,0x1a",
        "F,10,aa=color|aa=bg,0x1b",
        "F,10,aa=bg|aa=bogus,0x1c",
        // color & bgcolor combinations and edge values
        "F,10,color=10,20,30,0x20",
        "F,10,COLOR=12,34,56,0x21",
        "F,10,bgcolor=40,50,60,0x22",
        "F,10,BgColor=70,80,90,0x23",
        "F,10,color=1,2,3|bgcolor=4,5,6,0x24",
        "F,10,bgcolor=4,5,6|color=1,2,3,0x25",
        "F,10,color=10,20,0x26",
        "F,10,color=10,0x27",
        "F,10,color=,20,30,0x28",
        "F,10,color=10,,30,0x29",
        "F,10,color=10,20,,0x2a",
        "F,10,color=,0x2b",
        "F,10,color,0x2c",
        "F,10,color=300,-1,257,0x2d",
        "F,10,color=1,2,3|color=7,8,9,0x2e",
        "F,10,color=1=2,3,4,0x2f",
        // gamma & sharpness
        "F,10,gamma=1.5,0x30",
        "F,10,GAMMA=2.25,0x31",
        "F,10,gamma=,0x32",
        "F,10,gamma=2.25|gamma=0,0x33",
        "F,10,gamma=2.25|gamma=,0x34",
        "F,10,sharpness=0.5,0x35",
        "F,10,sharpness=-0.25,0x36",
        "F,10,sharpness=,0x37",
        "F,10,sharpness=0.5|sharpness=0,0x38",
        "F,10,sharpness=0.5|sharpness=,0x39",
        // xscale & yscale
        "F,10,xscale=1.25,0x40",
        "F,10,yscale=0.75,0x41",
        "F,10,xscale=1.5|yscale=2.5,0x42",
        "F,10,xscale=1.0|yscale=1.0,0x43",
        "F,10,xscale=2.0|xscale=1.0,0x44",
        "F,10,xscale=2.0|xscale=,0x45",
        "F,10,yscale=2.0|yscale=,0x46",
        // charspacing & linespacing
        "F,10,charspacing=2,0x50",
        "F,10,linespacing=-3,0x51",
        "F,10,charspacing=4|linespacing=5,0x52",
        "F,10,charspacing=0|linespacing=0,0x53",
        "F,10,charspacing=4|charspacing=0,0x54",
        "F,10,charspacing=4|charspacing=,0x55",
        "F,10,linespacing=5|linespacing=,0x56",
        // private
        "F,10,private,0x60",
        "F,10,private=1,0x61",
        "F,10,private=0,0x62",
        "F,10,PRIVATE,0x63",
        "F,10,private|bold,0x64",
        "F,10,bold|private,0x65",
        // >12 options (capped at 12 by SplitText)
        "F,10,o1|o2|o3|o4|o5|o6|o7|o8|o9|o10|o11|bold|italic,0x70",
        // Long value (>15 bytes heap path) & unknown options
        "F,10,unknown=0123456789abcdef0123456789|longkeynameexceeding15bytes=val|aa=background,0x71",
        // Every option together
        "\"SimSans,Arial\",16,bold|italic|underline|strikethrough|shadow|aa=bg|color=12,34,56|bgcolor=78,90,12|gamma=1.2|sharpness=0.3|xscale=1.1|yscale=0.9,0xfeedface",
        "\"SimSans,Arial\",16,charspacing=2|linespacing=-1|private|color=255,0,128|gamma=0.8|sharpness=0.1|xscale=1.5|yscale=1.5,0xcafebabe",
    };

    const World defW{};
    for (const char *def : defs) {
        if (!RunOne(ctx, "edge", seed++, def, defW)) return;
    }
}

DIFF_TEST(FontStyle_Randomized, 0xb824b0)
{
    using namespace font_style_test;
    svcfx::Globals globals;
    SaveCells(globals);

    static const char *const kFamilies[] = {"Arial", "SimSans", "\"Sim Sans, Fallback\"", "LongFontFamilyNameOver15"};
    static const char *const kSizes[] = {"0", "8", "12", "0x10", "0x1c", "24", ""};
    static const char *const kOptions[] = {
        "bold",          "BOLD",          "italic",          "under",        "underline",     "strike",
        "strikethrough", "shadow",        "aa=none",         "aa=color",     "aa=bg",         "aa=background",
        "aa=NONE",       "aa=foo",        "color=10,20,30",  "color=255,1",  "bgcolor=5,6,7", "gamma=1.4",
        "gamma=0",       "sharpness=0.2", "xscale=1.25",     "yscale=0.8",   "xscale=1.0",    "charspacing=2",
        "linespacing=3", "private",       "private=0",       "=bold",        "bogus=xyz",     "gamma=",
        "color=",        "private|bold",
    };
    static const char *const kIds[] = {"0x1001", "0xabcd", "0x0", "0xdeadbeef", "42", ""};

    std::mt19937 rng(0x26122120u);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::string def = kFamilies[rng() % (sizeof(kFamilies) / sizeof(kFamilies[0]))];
        def.push_back(',');
        def += kSizes[rng() % (sizeof(kSizes) / sizeof(kSizes[0]))];
        def.push_back(',');
        const uint32_t nOpts = rng() % 14;
        for (uint32_t i = 0; i < nOpts; ++i) {
            if (i != 0) def.push_back('|');
            def += kOptions[rng() % (sizeof(kOptions) / sizeof(kOptions[0]))];
        }
        def.push_back(',');
        def += kIds[rng() % (sizeof(kIds) / sizeof(kIds[0]))];

        World w{};
        w.hasFontSys = (rng() % 20) != 0;
        w.preCacheFontSys = (rng() % 3) == 0;
        w.findFontReturnsFont = (rng() % 5) != 0;
        w.hasWinCtrlMgr = (rng() % 6) != 0;
        w.preCacheWinCtrlB = (rng() % 2) == 0;
        w.nativeColorXor = rng() & 0xff000000u;

        if (!RunOne(ctx, "rand", seed, def, w)) return;
    }
}
