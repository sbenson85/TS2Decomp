// Differential tests for cGZWinGenTitleBar (src/ui/cGZWinGenTitleBar.h, src/ui/cGZWinGenTitleBar.size.cpp).
//
// Tests all three sides (Original, Ours, Hooked) across every slot, helper, and lifecycle entrypoint:
//   LifecycleAndQI: 0x937be9 (ctor), 0x937cd3 (dtor), 0x937d2e (deleting dtor), 0x938d2f (QueryInterface) +
//     0x938d68 / 0x938d5d thunks, 0x93893c (Activate), 0x939582 (Teardown), 0x9399f2 (CreateButton),
//     0x9391c9 (SetFont), 0x9386d5 (GetDisplayCaption), 0x93873a (GetMargins), 0x6279f7 (GetFontInterface),
//     0x9387ba (IsTitleFlagSet).
//   LayoutCaptionDraw: 0x938fc0 (SetArea), 0x9390a5 (SetCaption), 0x938609 (Draw), 0x937f0d (FitToArea),
//     0x93875a (GetMinSize), 0x93910d (SetButtonFlags), 0x93962a (UpdateDisplayCaption), 0x93a1e9 (LayoutButtons).
#include "difftest.h"
#include "code_patch.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZCursor.h"
#include "hooked_table.h"
#include "rz/cRZString.h"
#include "ui/cGZWinGenTitleBar.h"
#include "vt_pairs.h"

#include <array>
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
constexpr uint32_t kBlockTag = 0x7c000000;
constexpr uint32_t kSentinel = 0xcdcdcdcd;
constexpr size_t kWindowSlots = 173;
constexpr size_t kFlatRectSlots = 20;
constexpr size_t kTitleBarSlots = 6;

alignas(16) uint8_t gBlock[sizeof(cGZWinGenTitleBar)];
cGZWinGenTitleBar *gObject = nullptr;
std::mt19937 gAnswers;

constexpr Slot kCountedSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "uu"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
};
constexpr Iface kCounted{"Counted", 3, kCountedSlots};

constexpr Slot kFrameworkSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "uu"},    // 0
    {0, Ret::Int, true, "AddRef", ""},              // 1
    {0, Ret::Int, true, "Release", ""},             // 2
    {1, Ret::Int, false, "", ""},                   // 3
    {1, Ret::Int, false, "", ""},                   // 4
    {3, Ret::Int, true, "GetSystemService", "uua"}, // 5
};
constexpr Iface kFrameworkIface{"cIGZFrameWork", 6, kFrameworkSlots};

constexpr Slot kCtrlMgrSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "uu"},      // 0
    {0, Ret::Int, true, "AddRef", ""},                // 1
    {0, Ret::Int, true, "Release", ""},               // 2
    {0, Ret::Int, false, "", ""},                     // 3
    {0, Ret::Int, false, "", ""},                     // 4
    {1, Ret::Int, true, "GetFont", "u"},              // 5
    {2, Ret::Int, false, "", ""},                    // 6
    {1, Ret::Int, true, "GetImage", "u"},             // 7
    {2, Ret::Int, false, "", ""},                    // 8
    {5, Ret::Int, false, "", ""},                     // 9
    {6, Ret::Int, true, "CreateButton", "uuaaau"},    // 10
    {5, Ret::Int, false, "", ""},                     // 11
    {5, Ret::Int, false, "", ""},                     // 12
    {2, Ret::Int, false, "", ""},                     // 13
    {3, Ret::Int, false, "", ""},                     // 14
    {3, Ret::Int, false, "", ""},                     // 15
    {5, Ret::Int, false, "", ""},                     // 16
    {5, Ret::Int, false, "", ""},                     // 17
    {6, Ret::Int, false, "", ""},                     // 18
    {2, Ret::Int, false, "", ""},                     // 19
    {5, Ret::Int, false, "", ""},                     // 20
    {5, Ret::Int, false, "", ""},                     // 21
    {5, Ret::Int, false, "", ""},                     // 22
    {5, Ret::Int, false, "", ""},                     // 23
    {1, Ret::Int, false, "", ""},                     // 24
    {1, Ret::Int, false, "", ""},                     // 25
    {3, Ret::Int, false, "", ""},                     // 26
    {1, Ret::Int, false, "", ""},                    // 27
    {0, Ret::Int, false, "", ""},                     // 28
    {1, Ret::Int, false, "", ""},                     // 29
    {2, Ret::Int, false, "", ""},                    // 30
    {4, Ret::Int, false, "", ""},                    // 31
    {1, Ret::Int, false, "", ""},                     // 32
    {4, Ret::Int, false, "", ""},                    // 33
    {2, Ret::Int, false, "", ""},                    // 34
    {1, Ret::Int, true, "GetUnidentified8C", "u"},    // 35
};
constexpr Iface kCtrlMgrIface{"cIGZWinCtrlMgr", 36, kCtrlMgrSlots};

constexpr Slot kGfxSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "uu"},       // 0
    {0, Ret::Int, true, "AddRef", ""},                 // 1
    {0, Ret::Int, true, "Release", ""},                // 2
    {1, Ret::Int, true, "CreateBuffer", "a"},          // 3
    {2, Ret::Int, false, "", ""},                      // 4
    {0, Ret::Int, false, "", ""},                      // 5
    {1, Ret::Int, false, "", ""},                     // 6
    {0, Ret::Int, false, "", ""},                      // 7
    {0, Ret::Int, true, "ActiveDrawBuffer", ""},       // 8
    {1, Ret::Int, true, "GetScreenColorType", "a"},    // 9
};
constexpr Iface kGfxIface{"cIGZGraphicSystem", 10, kGfxSlots};

constexpr Slot kBufferSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "uu"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {4, Ret::Int, true, "Init", "uuuu"},         // 3
    {0, Ret::Int, false, "", ""},                // 4
    {0, Ret::Int, false, "", ""},                // 5
    {1, Ret::Int, true, "Lock", "u"},            // 6
    {1, Ret::Int, true, "Unlock", "u"},          // 7
    {0, Ret::Int, false, "", ""},                // 8
    {0, Ret::Int, true, "GetWidth", ""},         // 9
    {0, Ret::Int, true, "GetHeight", ""},        // 10
    {1, Ret::Int, false, "", ""},                // 11
    {0, Ret::Int, false, "", ""},                // 12
    {0, Ret::Int, false, "", ""},                // 13
    {1, Ret::Int, false, "", ""},                // 14
    {1, Ret::Int, false, "", ""},                // 15
    {0, Ret::Int, false, "", ""},                // 16
    {0, Ret::Int, false, "", ""},                // 17
    {2, Ret::Int, true, "Fill", "ua"},           // 18
};
constexpr Iface kBufferIface{"cIGZBuffer", 19, kBufferSlots};

constexpr Slot kFontSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "uu"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {0, Ret::Int, false, "", ""},                // 3
    {0, Ret::Int, false, "", ""},                // 4
    {1, Ret::Int, false, "", ""},               // 5
    {1, Ret::Int, false, "", ""},                // 6
    {0, Ret::Int, false, "", ""},                // 7
    {2, Ret::Int, false, "", ""},               // 8
    {0, Ret::Int, false, "", ""},                // 9
    {0, Ret::Int, false, "", ""},                // 10
    {1, Ret::Int, false, "", ""},                // 11
    {0, Ret::Int, false, "", ""},                // 12
    {0, Ret::Int, false, "", ""},                // 13
    {2, Ret::Int, false, "", ""},               // 14
    {0, Ret::Int, false, "", ""},                // 15
    {1, Ret::Int, false, "", ""},               // 16
    {0, Ret::Int, false, "", ""},                // 17
    {1, Ret::Int, false, "", ""},               // 18
    {0, Ret::Int, false, "", ""},                // 19
    {1, Ret::Int, false, "", ""},               // 20
    {1, Ret::Int, false, "", ""},               // 21
    {1, Ret::Int, false, "", ""},               // 22
    {1, Ret::Int, false, "", ""},                // 23
    {1, Ret::Int, false, "", ""},                // 24
    {1, Ret::Int, false, "", ""},                // 25
    {1, Ret::Int, false, "", ""},                // 26
    {2, Ret::Int, false, "", ""},                // 27
    {2, Ret::Int, false, "", ""},                // 28
    {2, Ret::Int, false, "", ""},               // 29
    {2, Ret::Int, false, "", ""},               // 30
    {2, Ret::Int, false, "", ""},               // 31
    {2, Ret::Int, false, "", ""},               // 32
    {2, Ret::Int, false, "", ""},               // 33
    {2, Ret::Int, false, "", ""},               // 34
    {0, Ret::Int, false, "", ""},                // 35
    {2, Ret::Int, false, "", ""},                // 36
    {2, Ret::Int, true, "GetLineHeight", "uu"},  // 37
    {0, Ret::Int, false, "", ""},                // 38
    {0, Ret::Int, false, "", ""},                // 39
    {2, Ret::Int, false, "", ""},                // 40
    {5, Ret::Int, false, "", ""},                // 41
    {4, Ret::Int, true, "FitChars", "auua"},     // 42
    {5, Ret::Int, false, "", ""},                // 43
    {3, Ret::Int, false, "", ""},                // 44
    {3, Ret::Int, false, "", ""},                // 45
    {6, Ret::Int, false, "", ""},                // 46
    {5, Ret::Int, false, "", ""},               // 47
    {3, Ret::Int, false, "", ""},               // 48
    {2, Ret::Int, true, "GetWidth", "au"},       // 49
    {3, Ret::Int, false, "", ""},                // 50
    {4, Ret::Int, false, "", ""},                // 51
    {9, Ret::Int, true, "DrawText", "aiiauuuaa"}, // 52
};
constexpr Iface kFontIface{"cIGZFont", 53, kFontSlots};

constexpr Slot kBtnSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "uu"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {0, Ret::Int, true, "GetWindow", ""},        // 3
    {1, Ret::Int, true, "IsStyleSet", "u"},      // 4
    {2, Ret::Int, true, "SetStyle", "uu"},       // 5
};
constexpr Iface kBtnIface{"cIGZWinBtn", 6, kBtnSlots};

template <size_t N> constexpr std::array<Slot, N> CopySlots(const Iface &from)
{
    std::array<Slot, N> s{};
    for (size_t i = 0; i < N; ++i) s[i] = from.slots[i];
    return s;
}
constexpr auto MakeWinSlots()
{
    auto s = CopySlots<fx_slots::cIGZWin.count>(fx_slots::cIGZWin);
    s[12].args = "a"; // SetParent
    s[99].args = "a"; // SetUserData
    return s;
}
constexpr auto kWinSlots = MakeWinSlots();
constexpr Iface kWinIface{"cIGZWin", fx_slots::cIGZWin.count, kWinSlots.data()};

Fake gWm, gKeyboard, gFramework, gCtrlMgr, gGfx, gSheetBuf, gFallbackBuf, gDrawCtx, gTargetBuf, gParent;
Fake gFont[2], gBtn[4], gBtnWin[4];
int32_t gParentRect[4] = {0, 0, 200, 100};
cRZString gEllipsisStr;
int gCreatedBtnIdx = 0;

struct ActivateConfig {
    bool hasCtrlMgr = true;
    bool hasTitleFont = true;
    bool hasDefaultFont = true;
    bool hasSheet = true;
    bool createBufOk = true;
    bool bufInitOk = true;
    bool bufLockOk = true;
    int failCreateAt = -1; // -1 none, 0..2 fail CreateButton at that call
    int failInsertAt = -1; // -1 none, 0..2 fail SetParent/InsertChild at that call
    bool preExistingButtons = false;
};
ActivateConfig gActCfg;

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
void *TitleBarFace(void *obj) { return static_cast<uint8_t *>(obj) + 0x110; }
uint32_t &TableWord(void *obj, size_t offset) { return static_cast<uint32_t *>(obj)[offset / 4]; }

const hookedtable::HookedTable &HookedWindow()
{
    static const hookedtable::HookedTable table(cGZWinGenTitleBar::kVTable, kWindowSlots);
    return table;
}
const hookedtable::HookedTable &HookedFlatRect()
{
    static const hookedtable::HookedTable table(cGZWinGenTitleBar::kFlatRectVTable, kFlatRectSlots);
    return table;
}
const hookedtable::HookedTable &HookedTitleBar()
{
    static const hookedtable::HookedTable table(cGZWinGenTitleBar::kTitleBarVTable, kTitleBarSlots);
    return table;
}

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

void SetupButtonFake(int i, int32_t w, int32_t h, uint32_t flags, int32_t left)
{
    gBtn[i].Reset<kBtnIface>(50 + i);
    gBtnWin[i].Reset<kWinIface>(60 + i);
    gBtn[i].Returns(3, P(&gBtnWin[i]));
    gBtnWin[i].value[0] = uint32_t(w);
    gBtnWin[i].value[1] = uint32_t(h);
    gBtnWin[i].value[2] = flags | cGZWin::kFlagOwnBuffer;
    gBtnWin[i].value[3] = uint32_t(left);
    gBtnWin[i].Returns(4, 1u);
    gBtnWin[i].Returns(12, 1u);
    gBtnWin[i].On(49, [](Fake &self, const uint32_t *) -> uint32_t { return self.value[0]; });
    gBtnWin[i].On(50, [](Fake &self, const uint32_t *) -> uint32_t { return self.value[1]; });
    gBtnWin[i].On(51, [](Fake &self, const uint32_t *) -> uint32_t { return self.value[3]; });
    gBtnWin[i].On(66, [](Fake &self, const uint32_t *a) -> uint32_t {
        self.value[3] = a[0]; // MoveTo updates GetLeft()
        return 0u;
    });
    gBtnWin[i].On(82, [](Fake &self, const uint32_t *a) -> uint32_t { return (self.value[2] & a[0]) != 0; });
    gBtnWin[i].On(83, [](Fake &self, const uint32_t *a) -> uint32_t {
        if (a[1] & 0xffu)
            self.value[2] |= a[0];
        else
            self.value[2] &= ~a[0];
        return 1u;
    });
}

void SetupWorld(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 31);
    gAnswers.seed(seed * 104729u + 13);
    for (uint8_t &b : gBlock) b = static_cast<uint8_t>(rng());
    gCreatedBtnIdx = 0;

    gWm.Reset<fx_slots::cIGZWinMgr>(8);
    gKeyboard.Reset<kCounted>(9);
    gFramework.Reset<kFrameworkIface>(10);
    gCtrlMgr.Reset<kCtrlMgrIface>(11);
    gGfx.Reset<kGfxIface>(12);
    gSheetBuf.Reset<kBufferIface>(13);
    gFallbackBuf.Reset<kBufferIface>(14);
    gDrawCtx.Reset<fx_slots::cIGZDrawContext>(15);
    gTargetBuf.Reset<kCounted>(16);
    gParent.Reset<kWinIface>(17);

    gWm.Returns(39, P(&gKeyboard));
    gWm.On(22, [](Fake &, const uint32_t *a) -> uint32_t { return a[0] != 0 ? 1u : 0u; });
    gWm.Returns(18, 1u);
    gWm.Returns(7, 1u);
    gWm.Returns(31, 1u);
    gWm.Returns(10, 1u);
    gWm.Returns(11, 1u);
    gWm.Returns(20, 1u);
    gWm.On(21, [](Fake &, const uint32_t *a) -> uint32_t {
        if (gObject && gObject->mChildren)
            gObject->mChildren->windows.remove(reinterpret_cast<ifaces::cIGZWin *>(uintptr_t(a[0])));
        return 1u;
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

    for (int i = 0; i < 2; ++i) {
        gFont[i].Reset<kFontIface>(20 + i);
        const uint32_t lineH = 10u + (rng() % 24u);
        gFont[i].Returns(37, lineH);
        const uint32_t charW = 5u + (rng() % 6u);
        gFont[i].value[0] = charW;
        gFont[i].On(42, [](Fake &self, const uint32_t *a) -> uint32_t {
            const uint32_t len = a[1];
            const uint32_t maxW = a[2];
            const uint32_t fit = maxW / self.value[0];
            return fit < len ? fit : len;
        });
        gFont[i].On(49, [](Fake &self, const uint32_t *a) -> uint32_t { return a[1] * self.value[0]; });
        gFont[i].On(52, [](Fake &, const uint32_t *a) -> uint32_t {
            const char *txt = reinterpret_cast<const char *>(uintptr_t(a[3]));
            const uint32_t len = a[4];
            std::string s(txt ? txt : "", len);
            NoteStr("drawText", s.c_str());
            return 1u;
        });
        gFont[i].AddFace(0x11223344u, gFont[1 - i]);
    }

    for (int i = 0; i < 4; ++i) {
        SetupButtonFake(i, int32_t(12 + rng() % 10), int32_t(10 + rng() % 16),
                        (rng() & 1u) ? cGZWin::kFlagVisible : 0u, int32_t(rng() % 80));
    }

    gEllipsisStr.FromChar(rng() % 2 ? ".." : "....");

    gFramework.On(5, [](Fake &, const uint32_t *a) -> uint32_t {
        if (a[0] == 0xc2c2eb0fu && gActCfg.hasCtrlMgr) {
            void *given = &gCtrlMgr;
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &given, sizeof(given));
            return 1u;
        }
        if (a[0] == 0xc416025cu) {
            void *given = &gGfx;
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &given, sizeof(given));
            return 1u;
        }
        return 0u;
    });

    gCtrlMgr.On(5, [](Fake &, const uint32_t *a) -> uint32_t {
        if (a[0] == cGZWinGenTitleBar::kTitleFontId) return gActCfg.hasTitleFont ? P(&gFont[0]) : 0u;
        if (a[0] == cGZWinCtrlMgr::kDefaultFont) return gActCfg.hasDefaultFont ? P(&gFont[1]) : 0u;
        return 0u;
    });
    gCtrlMgr.On(7, [](Fake &, const uint32_t *a) -> uint32_t {
        if (a[0] == cGZWinGenTitleBar::kButtonSheetId) return gActCfg.hasSheet ? P(&gSheetBuf) : 0u;
        return 0u;
    });
    gCtrlMgr.On(10, [](Fake &, const uint32_t *a) -> uint32_t {
        const auto *rect = reinterpret_cast<const int32_t *>(uintptr_t(a[4]));
        drawfx::Note("btnRect", {uint32_t(rect[0]), uint32_t(rect[1]), uint32_t(rect[2]), uint32_t(rect[3])});
        const int idx = gCreatedBtnIdx++;
        if (idx == gActCfg.failCreateAt) return 0u;
        if (idx == gActCfg.failInsertAt) gBtnWin[idx].Returns(4, 0u); // Activate() == false -> InsertChild fails
        return P(&gBtn[idx]);
    });
    gCtrlMgr.On(35, [](Fake &, const uint32_t *a) -> uint32_t {
        if (a[0] == cGZWinGenTitleBar::kEllipsisStringId && (gAnswers() & 1u)) return P(&gEllipsisStr);
        return 0u;
    });

    gGfx.On(3, [](Fake &, const uint32_t *a) -> uint32_t {
        void *given = gActCfg.createBufOk ? static_cast<void *>(&gFallbackBuf) : nullptr;
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &given, sizeof(given));
        return gActCfg.createBufOk ? 1u : 0u;
    });
    gGfx.On(9, [](Fake &, const uint32_t *a) -> uint32_t {
        auto *ct = reinterpret_cast<cGZColorType *>(uintptr_t(a[0]));
        ct->format = 8u;
        ct->bits = 32u;
        return a[0];
    });

    gSheetBuf.Returns(9, 48u);
    gSheetBuf.Returns(10, 64u);
    gFallbackBuf.Returns(9, 64u);
    gFallbackBuf.Returns(10, 64u);
    gFallbackBuf.On(3, [](Fake &, const uint32_t *) -> uint32_t { return gActCfg.bufInitOk ? 1u : 0u; });
    gFallbackBuf.On(6, [](Fake &, const uint32_t *) -> uint32_t { return gActCfg.bufLockOk ? 1u : 0u; });
    gFallbackBuf.Returns(7, 1u);
    gFallbackBuf.Returns(18, 1u);

    drawfx::AddRange(gBlock, sizeof(gBlock), kBlockTag);
    Services::gCells->Set(kMgrCell, P(&gWm));
    Services::gCells->Set(kCtrlMgrCell, 0u);
    Services::gCells->Set(kGfxCell, 0u);
    Services::gCells->Set(kFrameworkCell, P(&gFramework));
}

void NoteTitleBarState(const cGZWinGenTitleBar *obj)
{
    drawfx::Note("tbState", {obj->mTitleFlags, drawfx::Ptr(obj->mFont), obj->mTextColor,
                             obj->mDisplayCaption ? 1u : 0u, static_cast<uint32_t>(obj->mCaptionX),
                             static_cast<uint32_t>(obj->mCaptionY), static_cast<uint32_t>(obj->mCaptionRight),
                             drawfx::Ptr(obj->mCloseButton), drawfx::Ptr(obj->mMinMaxButton),
                             drawfx::Ptr(obj->mGoBackButton)});
    if (obj->mDisplayCaption) NoteStr("dispCap", obj->mDisplayCaption->ToChar());
    drawfx::Note("tbArea", {static_cast<uint32_t>(obj->mArea[0]), static_cast<uint32_t>(obj->mArea[1]),
                            static_cast<uint32_t>(obj->mArea[2]), static_cast<uint32_t>(obj->mArea[3]), obj->mFlags,
                            obj->mRefCount});
}

void *ConstructInBlock(difftest::Context &ctx, void *memory, Who who)
{
    if (who == Who::Ours) return ::new (memory) cGZWinGenTitleBar();
    return ctx.Original<void *(__thiscall *)(void *)>(0x937be9)(memory);
}

void InstallTables(void *memory, Who who)
{
    if (who == Who::Hooked) {
        TableWord(memory, 0) = HookedWindow().Word();
        TableWord(memory, 0xf8) = HookedFlatRect().Word();
        TableWord(memory, 0x110) = HookedTitleBar().Word();
    }
}

void DestroyInBlock(cGZWinGenTitleBar *obj)
{
    if (obj->mChildren) obj->mChildren->windows.clear();
    Call<void *>(obj, 170, 0u);
}

} // namespace

DIFF_TEST(cGZWinGenTitleBar_LifecycleAndQI, 0x937be9)
{
    Services services;
    GameHeap heap;

    // Cover every Activate path (sheet present/missing, fallback buffer init/lock fail, button creation/insert fail,
    // pre-existing button release, no ctrlMgr, fallback font) plus Teardown, QI across all 3 faces, GetDisplayCaption,
    // GetMargins, GetFontInterface (0x6279f7), SetFont, IsTitleFlagSet, and deleting destructor flags 0..3.
    static constexpr ActivateConfig kConfigs[] = {
        {true, true, true, true, true, true, true, -1, -1, false},   // happy path with sheet
        {true, false, true, true, true, true, true, -1, -1, true},   // fallback font + pre-existing buttons
        {true, false, false, false, true, true, true, -1, -1, false},// no font + fallback buffer succeeds
        // ORIGINAL-BUG: 0x9389db calls rawBuffer->Release() without checking null if CreateBuffer returns null, so
        // createBufOk=false is omitted from kConfigs (narrowed to valid non-null CreateBuffer results).
        {true, true, true, false, true, false, true, -1, -1, false}, // fallback Init fails
        {true, true, true, false, true, true, false, -1, -1, false}, // fallback Lock fails
        {false, true, true, true, true, true, true, -1, -1, false},  // no ctrlMgr
        {true, true, true, true, true, true, true, 0, -1, false},    // close CreateButton returns null
        {true, true, true, true, true, true, true, 1, -1, false},    // go-back CreateButton returns null
        {true, true, true, true, true, true, true, 2, -1, false},    // min-max CreateButton returns null
        {true, true, true, true, true, true, true, -1, 0, false},    // close InsertChild fails
        {true, true, true, true, true, true, true, -1, 1, false},    // go-back InsertChild fails
        {true, true, true, true, true, true, true, -1, 2, false},    // min-max InsertChild fails
    };

    for (uint32_t seed = 0; seed < std::size(kConfigs) * 4; ++seed) {
        gActCfg = kConfigs[seed % std::size(kConfigs)];
        drawfx::Log logs[3];
        std::vector<std::string> errors;
        for (int side = 0; side < 3; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(seed); }, [&] {
                const Who who = Who(side);
                const vtpair::Side vtSide = (who == Who::Ours) ? vtpair::Side::Ours : vtpair::Side::Original;
                gObject = static_cast<cGZWinGenTitleBar *>(ConstructInBlock(ctx, gBlock, who));
                drawfx::Note("vtables",
                             {vtpair::IsTableOf(TableWord(gBlock, 0), vtSide, cGZWinGenTitleBar::kVTable),
                              vtpair::IsTableOf(TableWord(gBlock, 0xf8), vtSide, cGZWinGenTitleBar::kFlatRectVTable),
                              vtpair::IsTableOf(TableWord(gBlock, 0x110), vtSide, cGZWinGenTitleBar::kTitleBarVTable)});
                InstallTables(gBlock, who);
                gObject->mParent = reinterpret_cast<ifaces::cIGZWin *>(&gParent);
                gObject->mTitleFlags = (seed * 0x101u) & 0x1707u;

                // QueryInterface across all 3 faces (+0, +0xf8, +0x110).
                const uint32_t iids[] = {cIGZWinGenTitleBar::kIID, cIGZWinFlatRect::kIID, 0xa1070001u, 0xdeadbeefu};
                void *const faces[3] = {gObject, FlatRectFace(gObject), TitleBarFace(gObject)};
                for (uint32_t iid : iids) {
                    for (int f = 0; f < 3; ++f) {
                        void *raw = reinterpret_cast<void *>(uintptr_t(kSentinel));
                        const bool ok = Call<bool>(faces[f], 0, iid, &raw);
                        drawfx::Note("qi", {uint32_t(f), iid, ok,
                                            P(raw) == kSentinel ? kSentinel : drawfx::Ptr(raw), gObject->mRefCount});
                    }
                }

                // GetMargins (+0x110 slot 4) and GetDisplayCaption (+0x110 slot 3) before Teardown.
                int32_t ml = 0, mt = 0, mr = 0, mb = 0;
                drawfx::Note("margins", {Call<bool>(faces[2], 4, &ml, &mt, &mr, &mb), uint32_t(ml), uint32_t(mt),
                                         uint32_t(mr), uint32_t(mb)});
                void *capRaw = reinterpret_cast<void *>(uintptr_t(kSentinel));
                const bool hasCap = Call<bool>(faces[2], 3, &capRaw);
                drawfx::Note("dispCapPre", {hasCap, P(capRaw) == kSentinel ? kSentinel : 1u});
                if (hasCap && capRaw) static_cast<cIGZString *>(capRaw)->Release();

                // GetFontInterface (+0x110 slot 5, folded 0x6279f7) with null font, then with font.
                void *fontRaw = reinterpret_cast<void *>(uintptr_t(kSentinel));
                drawfx::Note("fontIfaceNull", {Call<bool>(faces[2], 5, 0x11223344u, &fontRaw),
                                               P(fontRaw) == kSentinel ? kSentinel : drawfx::Ptr(fontRaw)});

                // Teardown when not yet activated (should be no-op).
                drawfx::Note("teardownEarly", Call<bool>(gObject, 5));

                // Pre-existing buttons if configured.
                if (gActCfg.preExistingButtons) {
                    gObject->mCloseButton = reinterpret_cast<cIGZWinBtn *>(&gBtn[3]);
                    gObject->mGoBackButton = reinterpret_cast<cIGZWinBtn *>(&gBtn[3]);
                    gObject->mMinMaxButton = reinterpret_cast<cIGZWinBtn *>(&gBtn[3]);
                }

                // Activate (0x93893c); if it succeeded, verify second Activate is an already-activated no-op.
                const bool act1 = Call<bool>(gObject, 4);
                const bool act2 = act1 ? Call<bool>(gObject, 4) : false;
                drawfx::Note("activate", {act1, act2});
                NoteTitleBarState(gObject);

                // GetFontInterface after Activate (when font is set) + SetFont idempotence.
                if (gObject->mFont) {
                    fontRaw = reinterpret_cast<void *>(uintptr_t(kSentinel));
                    drawfx::Note("fontIfaceSet", {Call<bool>(faces[2], 5, 0x11223344u, &fontRaw),
                                                  P(fontRaw) == kSentinel ? kSentinel : drawfx::Ptr(fontRaw)});
                }
                const bool sameFont = (who == Who::Ours)
                                          ? gObject->SetFont(gObject->mFont)
                                          : ctx.Original<bool(__thiscall *)(void *, void *)>(0x9391c9)(
                                                gObject, gObject->mFont);
                drawfx::Note("setSameFont", sameFont);

                // Teardown (0x939582), then GetDisplayCaption when mDisplayCaption is null.
                drawfx::Note("teardown", Call<bool>(gObject, 5));
                capRaw = reinterpret_cast<void *>(uintptr_t(kSentinel));
                drawfx::Note("dispCapPost", {Call<bool>(faces[2], 3, &capRaw),
                                             P(capRaw) == kSentinel ? kSentinel : 1u});
                NoteTitleBarState(gObject);

                DestroyInBlock(gObject);
                gObject = nullptr;
            });
            logs[side] = std::move(out.first);
            for (auto &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinGenTitleBar_LifecycleAndQI", seed, errors)) return;
        if (!drawfx::Same(ctx, logs[0], logs[2], "cGZWinGenTitleBar_LifecycleAndQI (hooked)", seed, errors)) return;
    }

    // Deleting destructor (0x937d2e) heap-free check for flags 0..3.
    for (uint32_t flags = 0; flags < 4; ++flags) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(flags + 100u); }, [&] {
                const bool ours = side == 1;
                void *mem = ::operator new(sizeof(cGZWinGenTitleBar));
                std::memset(mem, 0x5a, sizeof(cGZWinGenTitleBar));
                auto *obj = static_cast<cGZWinGenTitleBar *>(ConstructInBlock(ctx, mem, ours ? Who::Ours : Who::Original));
                drawfx::AddRange(obj, sizeof(cGZWinGenTitleBar), kBlockTag + 0x2000u);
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
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinGenTitleBar_DeletingDestructor", flags, errors)) return;
    }
}

DIFF_TEST(cGZWinGenTitleBar_LayoutCaptionDraw, 0x93a1e9)
{
    Services services;
    GameHeap heap;

    for (uint32_t seed = 0; seed < 300; ++seed) {
        gActCfg = ActivateConfig{};
        drawfx::Log logs[3];
        std::vector<std::string> errors;
        for (int side = 0; side < 3; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(seed); }, [&] {
                const Who who = Who(side);
                std::mt19937 rng(seed * 65537u + 17);
                gObject = static_cast<cGZWinGenTitleBar *>(ConstructInBlock(ctx, gBlock, who));
                InstallTables(gBlock, who);

                gObject->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDrawCtx);
                gObject->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&gTargetBuf);
                gObject->mLocalArea[0] = int32_t(rng() % 20);
                gObject->mLocalArea[1] = int32_t(rng() % 20);
                gObject->mLocalArea[2] = gObject->mLocalArea[0] + int32_t(40 + rng() % 160);
                gObject->mLocalArea[3] = gObject->mLocalArea[1] + int32_t(14 + rng() % 30);
                gObject->mArea[0] = 0;
                gObject->mArea[1] = 0;
                gObject->mArea[2] = int32_t(40 + rng() % 180);
                gObject->mArea[3] = int32_t(10 + rng() % 30);
                gObject->mTextColor = 0xff000000u | (rng() & 0xffffffu);

                // Optionally attach font and buttons directly to cover all combinations.
                if (rng() % 4 != 0) gObject->mFont = reinterpret_cast<cIGZFont *>(&gFont[rng() % 2]);
                if (rng() % 3 != 0) gObject->mCloseButton = reinterpret_cast<cIGZWinBtn *>(&gBtn[0]);
                if (rng() % 3 != 0) gObject->mMinMaxButton = reinterpret_cast<cIGZWinBtn *>(&gBtn[1]);
                if (rng() % 3 != 0) gObject->mGoBackButton = reinterpret_cast<cIGZWinBtn *>(&gBtn[2]);
                gObject->mFitMode = cIGZWinFlatRect::kFitLeftRight;

                void *flatFace = FlatRectFace(gObject);

                for (int step = 0; step < 10; ++step) {
                    switch (rng() % 8) {
                    case 0: { // GetMinSize (0x93875a)
                        int32_t minW = -1, minH = -1;
                        const bool ok = (who == Who::Ours)
                                            ? gObject->GetMinSize(&minW, &minH)
                                            : ctx.Original<bool(__thiscall *)(void *, int32_t *, int32_t *)>(0x93875a)(
                                                  gObject, &minW, &minH);
                        drawfx::Note("minSize", {ok, uint32_t(minW), uint32_t(minH)});
                        break;
                    }
                    case 1: { // FitToArea (+0xf8 slot 17, 0x937f0d)
                        cGZRect area{int32_t(rng() % 20), int32_t(rng() % 20), int32_t(60 + rng() % 180),
                                     int32_t(30 + rng() % 40)};
                        drawfx::Note("fitToArea", Call<bool>(flatFace, 17, &area));
                        break;
                    }
                    case 2: { // SetArea (+0 slot 64, 0x938fc0): sometimes unchanged size, sometimes resized
                        const int32_t l = int32_t(rng() % 30);
                        const int32_t t = int32_t(rng() % 30);
                        int32_t w = gObject->mArea[2] - gObject->mArea[0];
                        int32_t h = gObject->mArea[3] - gObject->mArea[1];
                        const uint32_t mode = rng() % 4;
                        if (mode == 1) w = int32_t(rng() % 180);
                        if (mode == 2) h = int32_t(4 + rng() % 40);
                        if (mode == 3) {
                            w = int32_t(rng() % 180);
                            h = int32_t(4 + rng() % 40);
                        }
                        Call<void>(gObject, 64, l, t, l + w, t + h);
                        break;
                    }
                    case 3: { // SetButtonFlags (0x93910d)
                        static constexpr uint32_t kFlags[] = {
                            cGZWinGenTitleBar::kButtonCloseVisible,  cGZWinGenTitleBar::kButtonMinMaxVisible,
                            cGZWinGenTitleBar::kButtonGoBackVisible, cGZWinGenTitleBar::kButtonCloseDisabled,
                            cGZWinGenTitleBar::kButtonMinMaxDisabled, cGZWinGenTitleBar::kButtonGoBackDisabled,
                            cGZWinGenTitleBar::kFlagCustomTextColor, 0x80u};
                        const uint32_t f = kFlags[rng() % std::size(kFlags)];
                        const bool on = (rng() & 1u) != 0;
                        const bool ok = (who == Who::Ours)
                                            ? gObject->SetButtonFlags(f, on)
                                            : ctx.Original<bool(__thiscall *)(void *, uint32_t, bool)>(0x93910d)(
                                                  gObject, f, on);
                        drawfx::Note("setBtnFlags", {f, on, ok});
                        break;
                    }
                    case 4: { // SetCaption (+0 slot 90, 0x9390a5) -> UpdateDisplayCaption (0x93962a)
                        static constexpr const char *kCaptions[] = {
                            "",
                            "X",
                            "Hi",
                            "Title   ",
                            "A somewhat longer window title   \t ",
                            "Very long heap-allocated window caption string that exceeds SSO capacity   ",
                        };
                        gActCfg.hasCtrlMgr = (rng() % 3) != 0;
                        if (rng() % 5 == 0 && gObject->mFont) {
                            // Hit the exact boundary availWidth == ellipsisWidth ("..." = 3 chars).
                            const int32_t charW = static_cast<int32_t>(
                                gObject->mFont == reinterpret_cast<cIGZFont *>(&gFont[0]) ? gFont[0].value[0]
                                                                                          : gFont[1].value[0]);
                            gObject->mCaptionX = 4;
                            gObject->mCaptionRight = 4 + 3 * charW;
                            gActCfg.hasCtrlMgr = false;
                        }
                        cRZString cap(kCaptions[rng() % std::size(kCaptions)]);
                        const bool ok = Call<bool>(gObject, 90, static_cast<const cIGZString *>(&cap));
                        drawfx::Note("setCaption", ok);
                        break;
                    }
                    case 5: { // Draw (+0 slot 101, 0x938609)
                        gObject->mFlatRectStyle = static_cast<uint8_t>(rng() & 0x4fu);
                        drawfx::Note("draw", Call<bool>(gObject, 101));
                        break;
                    }
                    case 6: { // Toggle font (null vs font0 vs font1) via SetFont (0x9391c9)
                        const uint32_t pick = rng() % 3;
                        cIGZFont *f = pick == 0 ? nullptr : reinterpret_cast<cIGZFont *>(&gFont[pick - 1]);
                        const bool ok = (who == Who::Ours)
                                            ? gObject->SetFont(f)
                                            : ctx.Original<bool(__thiscall *)(void *, void *)>(0x9391c9)(gObject, f);
                        drawfx::Note("setFont", {pick, ok});
                        break;
                    }
                    case 7: { // Direct LayoutButtons (0x93a1e9) with varied captionX/right
                        gObject->mCaptionX = int32_t(rng() % 60);
                        const bool ok = (who == Who::Ours)
                                            ? gObject->LayoutButtons()
                                            : ctx.Original<bool(__thiscall *)(void *)>(0x93a1e9)(gObject);
                        drawfx::Note("layout", ok);
                        break;
                    }
                    }
                    NoteTitleBarState(gObject);
                }

                // Clear non-owned fake pointers before destructor runs.
                gObject->mFont = nullptr;
                gObject->mCloseButton = nullptr;
                gObject->mMinMaxButton = nullptr;
                gObject->mGoBackButton = nullptr;
                DestroyInBlock(gObject);
                gObject = nullptr;
            });
            logs[side] = std::move(out.first);
            for (auto &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "cGZWinGenTitleBar_LayoutCaptionDraw", seed, errors)) return;
        if (!drawfx::Same(ctx, logs[0], logs[2], "cGZWinGenTitleBar_LayoutCaptionDraw (hooked)", seed, errors)) return;
    }
}
