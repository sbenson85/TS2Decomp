// Differential test of the option group's child-button callback (lane 261218zb): src/gz/cGZLegacyScriptWriter.h
// WriteOptionItem (0x86ea36). The script writer runs 0 times in game; this is its evidence.
//
// LegacyScriptWriter_OptionItem: each seed calls the original, then ours, with a recording fake of the button's face
// (cIGZWinBtn: the window, the image rectangle and the caption) and a winfx window for its GetWindow (an area, and the
// property 0xdaa3b860 or another id holding a pair: 8 or 16 bytes, a number, absent). The caption is a text of the
// pool (empty, short, past the small string buffer, with the characters the script escapes); the ids, areas and image
// rectangles are small, any, and the extremes; the item is sometimes null (nothing is written, the result is true).
// The formatting helpers run for real on both sides. Compared: the result, the script text (prefilled or empty), the
// property's count afterwards and the fakes' log.
#include "code_patch.h"
#include "difftest.h"
#include "legacy_win_faces.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "winfx.h"

#include "game/game.h"
#include "gz/cGZLegacyControl.h"
#include "gz/cGZLegacyScriptWriter.h"
#include "ifaces/cIGZWin.h"
#include "rz/cIGZVariant.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"

#include <array>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace legacy_option_item_test {

using svcfx::Blob;
using drawfx::Ret;
using drawfx::Slot;

constexpr uint32_t kImagePairProperty = 0xdaa3b860;

// cIGZWinBtn's slots the callback reads: 3 GetWindow, 16 GetImageRect(&rect), 50 GetButtonCaption.
constexpr std::array<Slot, 51> MakeButtonSlots()
{
    std::array<Slot, 51> slots{};
    for (Slot &s : slots) s = {0, Ret::Int, true, "", ""};
    slots[0].words = 2;
    slots[3].name = "GetWindow";
    slots[16] = {1, Ret::Int, true, "GetImageRect", "a"};
    slots[50].name = "GetButtonCaption";
    return slots;
}
constexpr std::array<Slot, 51> kButtonSlots = MakeButtonSlots();
constexpr drawfx::Iface kButtonFace{"cIGZWinBtn", 51, kButtonSlots.data()};

std::mt19937 gRng;
uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

void PushText(Blob &b, const std::string &s)
{
    b.push_back(uint32_t(s.size()));
    for (char c : s) b.push_back(uint8_t(c));
}

winfx::World gWorld;
drawfx::Fake gButton;
cRZString gCaption;
cIGZVariant *gStored;
uint32_t gStoreId;
int32_t gImageRect[4];

uint32_t GetStoredProperty(drawfx::Fake &, const uint32_t *a)
{
    if (a[0] != gStoreId || !gStored) return 0;
    gStored->AddRef();
    void *const stored = gStored;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &stored, sizeof stored);
    return 1;
}
uint32_t GetImageRect(drawfx::Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gImageRect, sizeof gImageRect);
    return 1;
}
uint32_t GetCaption(drawfx::Fake &, const uint32_t *) { return uint32_t(uintptr_t(static_cast<cIGZString *>(&gCaption))); }

// The image pair property: 8 or 16 bytes untyped, or a number.
cRZVariant *PairValue()
{
    if (!Draw(5)) return new cRZVariant(uint32_t(gRng()));
    std::vector<uint8_t> bytes(Draw(2) ? 8 : 16);
    for (uint8_t &b : bytes) b = uint8_t(gRng());
    if (!Draw(3)) bytes[0] = bytes[1] = bytes[2] = bytes[3] = 0; // a zero group: the item is written without an image
    if (!Draw(3)) bytes[4] = bytes[5] = bytes[6] = bytes[7] = 0;
    auto *v = new cRZVariant;
    v->SetVoidArray(bytes.data(), uint32_t(bytes.size()));
    return v;
}

int32_t DrawInt() { return Draw(3) ? int32_t(Draw(2000)) - 100 : int32_t(gRng()); }

const char *DrawCaption()
{
    static const char *const kTexts[] = {"", "Ok", "A caption longer than the small string buffer holds",
                                         "R&D <a> 'b' \"c\"", "x\ty"};
    return kTexts[Draw(5)];
}

using VisitorFn = bool(__cdecl *)(void *window, uint32_t id, void *item, void *script);

DIFF_TEST(LegacyScriptWriter_OptionItem, 0x86ea36)
{
    svcfx::Globals globals;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    for (uint32_t seed = 1; seed <= 6000; ++seed) {
        drawfx::Log logs[2];
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            drawfx::ResetAll();
            gRng.seed(seed);
            gWorld.Build(seed, 3);
            winfx::Win &window = gWorld[1];
            window.f.On(126, &GetStoredProperty);
            if (!Draw(4))
                for (int32_t &a : window.area) a = DrawInt();
            gButton.Reset<kButtonFace>(600);
            gButton.Returns(3, &window.f);
            gButton.On(16, &GetImageRect);
            gButton.On(50, &GetCaption);
            for (int32_t &r : gImageRect) r = DrawInt();
            gCaption.mString.assign(DrawCaption());
            gStoreId = Draw(6) ? kImagePairProperty : gRng();
            gStored = Draw(6) ? PairValue() : nullptr;
            const uint32_t id = Draw(3) ? Draw(40) : uint32_t(gRng());
            void *const item = Draw(8) ? static_cast<void *>(&gButton) : nullptr;
            LegacyText out;
            out.mText.FromChar(Draw(2) ? "" : "<LEGACY clsid=GZWin ");
            if (gStored) gStored->AddRef();

            bool answer;
            if (side)
                answer = WriteOptionItem(reinterpret_cast<ifaces::cIGZWin *>(&gWorld[0].f), id, item, &out.mText);
            else
                answer = ctx.Original<VisitorFn>(0x86ea36)(&gWorld[0].f, id, item, &out.mText);
            results[side].push_back(answer ? 1u : 0u);
            PushText(results[side], out.mText.mString);
            if (gStored) {
                results[side].push_back(gStored->AddRef());
                gStored->Release();
                gStored->Release();
                gStored = nullptr;
            }
            logs[side] = drawfx::gLog;
        }
        if (!svcfx::Same(ctx, results[0], results[1], "LegacyScriptWriter_OptionItem", seed)) break;
        if (!drawfx::Same(ctx, logs[0], logs[1], "LegacyScriptWriter_OptionItem log", seed)) break;
    }
}

} // namespace legacy_option_item_test
