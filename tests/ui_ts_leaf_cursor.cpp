// Differential tests for cTSCursorDynamicW32 (src/ui/cTSCursorDynamicW32.*, standalone shape): the constructor 0x682cd4
// (the hooked entry), the slots reached through both faces (+0 cIGZCursor 0xde8a68, +4 cRZRefCount 0xde8aa4) and the
// destructor 0x682e39 behind the deleting slot 0x682f17.
//
// The original side is the original constructor on game memory, ours the hooked adapter's object; both are driven by
// the same script through their own vtables. Every Win32 call is an impfx fake (found by the SDK name in the image's
// import directory, so this also checks the names our import slots stand for); the GDI handles are constants, the
// DIB section's bits pointer a constant, and the device context's answers change per case. The dirty byte (+0x18) has
// no setter in the game (nothing draws on the bitmaps), so the script pokes it the same way on both sides.
#include "difftest.h"
#include "drawfx_core.h"
#include "free_recorder.h"
#include "gz/cRZCursor.h"
#include "impfx.h"
#include "ts_services_fixture.h"
#include "ui/cTSCursorDynamicW32.h"
#include "vt_pairs.h"

#undef LoadCursor

#include <cstdint>
#include <cstring>
#include <new>
#include <random>

// The two vtables of the class, by their mangled names: the constructor calls imports, so no probe object is built.
extern "C" const char ts2_cTSCursorDynamicW32_cursor_vftable[];
extern "C" const char ts2_cTSCursorDynamicW32_refcount_vftable[];
#pragma comment(linker, "/alternatename:_ts2_cTSCursorDynamicW32_cursor_vftable=??_7cTSCursorDynamicW32@@6BcIGZCursor@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSCursorDynamicW32_refcount_vftable=??_7cTSCursorDynamicW32@@6BcRZRefCount@@@")

namespace {

const void *CursorVTable() { return ts2_cTSCursorDynamicW32_cursor_vftable; }
const void *RefCountVTable() { return ts2_cTSCursorDynamicW32_refcount_vftable; }

const vtpair::Entry kVtPairs[] = {
    {"cTSCursorDynamicW32", cTSCursorDynamicW32::kCursorVTable, &CursorVTable},
    {"cTSCursorDynamicW32+4", cTSCursorDynamicW32::kRefCountVTable, &RefCountVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kTag = 0x7e100000;
constexpr uint32_t kDc = 0xc3d00010;
constexpr uint32_t kMaskBitmap = 0xc2b00008;
constexpr uint32_t kColourBitmap = 0xc2b0000c;
constexpr uint32_t kIcon0 = 0xc1c00004;
constexpr uint32_t kBitsPointer = 0xc8000020;

using GameNew = void *(__cdecl *)(size_t);
using Ctor = void *(__fastcall *)(void *);

struct Config {
    uint32_t dc;      // GetDC's answer
    uint32_t mask;    // CreateDIBSection's
    uint32_t colour;  // CreateCompatibleBitmap's
    uint32_t icon;    // CreateIconIndirect's (the next one: it counts up)
};
Config gCfg;
uint32_t gIcons; // icons made so far on this side

template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

uint32_t OnGetDC(drawfx::Fake &, const uint32_t *) { return gCfg.dc; }
uint32_t OnCreateDIBSection(drawfx::Fake &, const uint32_t *args)
{
    if (args[3]) *At<uint32_t>(args[3]) = kBitsPointer;
    return gCfg.mask;
}
uint32_t OnCreateCompatibleBitmap(drawfx::Fake &, const uint32_t *) { return gCfg.colour; }
uint32_t OnCreateIcon(drawfx::Fake &, const uint32_t *) { return gCfg.icon ? gCfg.icon + 4 * gIcons++ : 0; }

void AddImports(impfx::Imports &imp)
{
    IMPFX_ADD(imp, GetDC, "u").On(OnGetDC);
    IMPFX_ADD(imp, ReleaseDC, "uu").Returns(1);
    // BITMAPINFO: the header's twelve words, then the two colours the mask uses.
    IMPFX_ADD(imp, CreateDIBSection, "uW12uW0uu").On(OnCreateDIBSection);
    IMPFX_ADD(imp, CreateCompatibleBitmap, "uuu").On(OnCreateCompatibleBitmap);
    IMPFX_ADD(imp, DeleteObject, "u").Returns(1);
    IMPFX_ADD(imp, CreateIconIndirect, "W5").On(OnCreateIcon);
    IMPFX_ADD(imp, DestroyCursor, "u").Returns(1);
    IMPFX_ADD(imp, SetCursor, "u").Returns(0);
}

void NoteCursor(const char *label, cTSCursorDynamicW32 *cursor)
{
    const auto *raw = reinterpret_cast<const uint8_t *>(cursor);
    auto word = [&](unsigned at) { return *reinterpret_cast<const uint32_t *>(raw + at); };
    drawfx::Note(label, {word(8), word(0xc), word(0x10), word(0x14), raw[0x18], word(0x1c)});
}

void *GameMemory(difftest::Context &ctx, size_t size) { return ctx.Original<GameNew>(0x824632)(size); }

} // namespace

DIFF_TEST(TSCursorDynamicW32, 0x682cd4)
{
    svcfx::AllocatorScope allocator;
    impfx::Imports imp(ctx);
    AddImports(imp);
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        auto side = [&](bool ours) {
            std::mt19937 rng(seed);
            gCfg = {};
            gCfg.dc = rng() % 5 ? kDc : 0;
            gCfg.mask = rng() % 5 ? kMaskBitmap : 0;
            gCfg.colour = rng() % 5 ? kColourBitmap : 0;
            gCfg.icon = rng() % 4 ? kIcon0 : 0;
            return drawfx::Side([&] { imp.BeginSide(); gIcons = 0; }, [&] {
                void *const memory = ours ? ::operator new(0x20) : GameMemory(ctx, 0x20);
                std::memset(memory, 0, 0x20);
                auto *cursor = reinterpret_cast<cTSCursorDynamicW32 *>(
                    ours ? static_cast<void *>(cTSCursorDynamicW32Adapters::Construct(memory))
                         : ctx.Original<Ctor>(0x682cd4)(memory));
                drawfx::AddRange(cursor, 0x20, kTag);
                NoteCursor("built", cursor);
                auto *const refCount = static_cast<cRZRefCount *>(cursor);
                drawfx::Note("hold", cursor->AddRef());
                const int steps = int(rng() % 12);
                for (int step = 0; step < steps; ++step) {
                    switch (rng() % 9) {
                    case 0:
                        reinterpret_cast<uint8_t *>(cursor)[0x18] = uint8_t(rng() % 3);
                        break;
                    case 1:
                    case 2: cursor->SetCursor(rng() % 4 != 0); break;
                    case 3: {
                        int32_t x = 0x55, y = 0x66;
                        cursor->GetCursorHotSpot(&x, &y);
                        drawfx::Note("hot spot", {uint32_t(x), uint32_t(y)});
                        break;
                    }
                    case 4: {
                        const uint32_t iids[] = {1, cIGZCursor::kIid, 0x834c471e, 0, 0xdeadbeef};
                        void *out = At<void>(0xc7000000);
                        const bool yes = cursor->QueryInterface(iids[rng() % 5], &out);
                        drawfx::Note("qi", {yes ? 1u : 0u, drawfx::Norm(drawfx::P(out))});
                        if (yes) cursor->Release();
                        break;
                    }
                    case 5: {
                        cursor->SetCursorHotSpot(int32_t(rng()), int32_t(rng()));
                        cursor->ShowCursor(rng() % 2 != 0);
                        cursor->SetCursorHandle(At<void>(0xc6000018));
                        cursor->SetCursorBuffer(nullptr);
                        drawfx::Note("buffer", drawfx::P(cursor->GetCursorBuffer()));
                        break;
                    }
                    case 6: drawfx::Note("uses system", cursor->UsesSystemCursor() ? 1u : 0u); break;
                    case 7: drawfx::Note("slots 3 4", {cursor->Slot3() ? 1u : 0u, cursor->Slot4() ? 1u : 0u}); break;
                    default: {
                        cIGZString *const none = nullptr;
                        (void)none;
                        drawfx::Note("add ref", cursor->AddRef());
                        drawfx::Note("release", cursor->Release());
                        break;
                    }
                    }
                    NoteCursor("cursor", cursor);
                }
                (void)refCount;
                drawfx::Note("add ref", cursor->AddRef());
                drawfx::Note("release", cursor->Release());
                difftest::FreeRecorder rec;
                drawfx::Note("last", cursor->Release());
                rec.Stop();
                size_t sizes[8];
                const size_t n = rec.SortedSizes(sizes, 8);
                drawfx::Note("frees", uint32_t(n));
                for (size_t i = 0; i < n; ++i) drawfx::Note("freed", uint32_t(sizes[i]));
            });
        };
        auto a = side(false);
        auto b = side(true);
        if (!drawfx::Same(ctx, a.first, b.first, "cursor", seed, a.second.empty() ? b.second : a.second)) return;
    }
}
