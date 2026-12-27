#pragma once
// The world of the windows that the last factories of the COM directors make (tests/gz_win_text_ticker.cpp,
// tests/gz_win_director_classes.cpp): fakes, all logging, of what a window has around it, and the services it asks for.
// fakes: cIGZWin, cIGZWinMgr, cIGZKeyboard, cIGZWinCtrlMgr, cIGZCursorManager, cIGZFrameWork, cIGZMessageServer, cIGZFontSys, cIGZFont, cIGZGraphicSystem, cIGZDrawContext, cIGZString
#include "gz_win_file_browser_fx.h"

#include "gz/cGZWin.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZString.h"

#include <algorithm>
#include <memory>

namespace directorfx {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::kTestTable;
using drawfx::Note;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Slot;
using filebrowserfx::At;
using filebrowserfx::Bool;
using filebrowserfx::BufferFake;
using filebrowserfx::Named;
using filebrowserfx::Of;
using filebrowserfx::Table;

template <const Iface &I, size_t M> constexpr std::array<Slot, I.count> With(const Named (&named)[M])
{
    std::array<Slot, I.count> slots{};
    std::copy_n(I.slots, I.count, slots.begin());
    for (const Named &n : named) slots[n.slot] = n.is;
    return slots;
}

inline constexpr auto kSeeThroughBufferSlots = With<filebrowserfx::kBuffer>({{26, Of(1, "GetTransparentColor", "a")}});
inline constexpr Iface kSeeThroughBuffer{"cIGZBuffer", 40, kSeeThroughBufferSlots.data(), false, kTestTable};
inline constexpr auto kParentSlots = With<fx_slots::cIGZWin>({{3, Of(1, "DoMessage", "W4")}});
inline constexpr Iface kParent{"cIGZWin", fx_slots::cIGZWin.count, kParentSlots.data(), false, kTestTable};
inline constexpr auto kFrameworkSlots = Table<6>({{5, Of(3, "GetSystemService", "uua")}});
inline constexpr Iface kFramework{"cIGZFrameWork", 6, kFrameworkSlots.data(), false, kTestTable};
inline constexpr auto kServerSlots = Table<7>({
    {3, Of(1, "MessageSend", "W4")},
    {4, Of(2, "MessagePost", "W4b")},
    {5, Of(2, "AddNotification", "au")},
    {6, Of(2, "RemoveNotification", "au")},
});
inline constexpr Iface kServer{"cIGZMessageServer", 7, kServerSlots.data(), false, kTestTable};
inline constexpr auto kFontSysSlots = Table<12>({{11, Of(5, "FindFont", "Suuub")}});
inline constexpr Iface kFontSys{"cIGZFontSys", 12, kFontSysSlots.data(), false, kTestTable};
inline constexpr auto kControlsSlots = Table<33>({{32, Of(1, "GetColor", "u")}});
inline constexpr Iface kControls{"cIGZWinCtrlMgr", 33, kControlsSlots.data(), false, kTestTable};
inline constexpr auto kCursorsSlots = Table<10>({{9, Of(1, "GetCursor", "u")}});
inline constexpr Iface kCursors{"cIGZCursorManager", 10, kCursorsSlots.data(), false, kTestTable};
inline constexpr auto kCountedSlots = Table<3>({{1, Of(0, "AddRef", "")}});
inline constexpr Iface kCounted{"cIGZUnknown", 3, kCountedSlots.data(), false, kTestTable};

constexpr uint32_t kWinMgrCell = 0x10f51ac, kControlsCell = 0x10f51b0, kGraphicsCell = 0x10f51a4, kFrameworkCell = 0x10c9378,
                   kServerCell = 0x10f5198, kRealtimeDisplayCell = 0x10f51a0;
constexpr uint32_t kMessageServerId = 0x64063387, kFontSysId = 0x20673960;
constexpr uint32_t kTransparent = 0xff00ff;

// Every cell set by World is put back when the test ends.
struct Services {
    Services()
    {
        for (const uint32_t cell : {kWinMgrCell, kControlsCell, kGraphicsCell, kFrameworkCell, kServerCell, kRealtimeDisplayCell})
            cells.Set(cell, 0u);
    }
    drawfx::Cells cells;
};

// A text as the game's interfaces hand it over.
struct Text {
    Fake fake;
    char characters[40];

    void Reset(uint32_t id, const char *text)
    {
        fake.Reset<fx_slots::cIGZString>(id);
        std::memset(characters, 0, sizeof(characters));
        std::strncpy(characters, text, sizeof(characters) - 1);
        drawfx::AddRange(characters, sizeof(characters), 0x0e000000 | id << 12);
        fake.Returns(6, characters);
        fake.Returns(7, uint32_t(std::strlen(characters)));
    }
    cIGZString *Face() { return reinterpret_cast<cIGZString *>(&fake); }
};

inline Fake gManager, gKeyboard, gParent, gFallback, gDraw, gControls, gCursors, gCursor, gGraphics, gFramework, gServer, gFontSys;
inline Fake gFonts[2];
inline BufferFake gTarget, gMade; // drawn into; made by the graphics system
inline Text gTexts[4];
inline int32_t gCharacterWidth; // of the fonts' GetWidth; GetCharAdvance has its own
inline uint32_t gScreenWidth;

inline void ResetFont(Fake &font, uint32_t id)
{
    font.Reset<fx_slots::cIGZFont>(id);
    font.On(37, [](Fake &self, const uint32_t *) { return 0x50000u * (self.id & 1) + 11 + self.id % 7; }); // more than 16 bits
    font.On(40, [](Fake &self, const uint32_t *a) { return 3 + self.id % 5 + *At<const uint8_t>(a[0]) % 4 * a[1]; });
    font.On(49, [](Fake &, const uint32_t *a) { return uint32_t(gCharacterWidth) * a[1]; });
    font.On(52, [](Fake &, const uint32_t *a) {
        if (a[8]) At<int32_t>(a[8])[0] += gCharacterWidth * int32_t(a[5]) + 3;
        return Bool(true);
    });
    font.Returns(12, 0x123456);
    font.Returns(56, Bool(true));
    font.Returns(57, Bool(true));
}

inline void ResetBuffer(BufferFake &buffer, uint32_t id, int32_t width, int32_t height)
{
    buffer.Reset(id, width, height);
    // the same handlers over the table that also has GetTransparentColor
    static Fake kept;
    kept = buffer.fake;
    buffer.fake.Reset<kSeeThroughBuffer>(id);
    buffer.fake.owner = &buffer;
    for (unsigned slot = 0; slot < 40; ++slot) {
        buffer.fake.ret[slot] = kept.ret[slot];
        buffer.fake.handler[slot] = kept.handler[slot];
        buffer.fake.programmed[slot] = kept.programmed[slot];
    }
    buffer.fake.On(26, [](Fake &, const uint32_t *a) {
        *At<uint32_t>(a[0]) = kTransparent;
        return Bool(true);
    });
    buffer.fake.Returns(20, Bool(true));
}

// All the fakes fresh and the services' cells pointing at them.
inline void World(Services &services, int32_t width = 60, int32_t height = 12)
{
    gCharacterWidth = 6;
    gScreenWidth = 1024;
    gManager.Reset<fx_slots::cIGZWinMgr>(100);
    gKeyboard.Reset<kCounted>(101);
    gParent.Reset<kParent>(102);
    gFallback.Reset<kParent>(103);
    gDraw.Reset<fx_slots::cIGZDrawContext>(104);
    gControls.Reset<kControls>(105);
    gCursors.Reset<kCursors>(106);
    gCursor.Reset<kCounted>(107);
    gGraphics.Reset<fx_slots::cIGZGraphicSystem>(108);
    gFramework.Reset<kFramework>(109);
    gServer.Reset<kServer>(110);
    gFontSys.Reset<kFontSys>(111);
    ResetFont(gFonts[0], 112);
    ResetFont(gFonts[1], 113);
    ResetBuffer(gTarget, 114, 800, 600);
    ResetBuffer(gMade, 115, width, height);
    gTexts[0].Reset(120, "Hi");
    gTexts[1].Reset(121, "a\xc3\xa9\xe2\x82\xac!"); // two- and three-byte characters
    gTexts[2].Reset(122, "Breaking news");
    gTexts[3].Reset(123, "");

    static int32_t parentArea[4];
    const int32_t place[4] = {10, 20, 810, 620};
    std::copy_n(place, 4, parentArea);
    gParent.Returns(56, parentArea);
    gParent.Returns(59, parentArea);

    gManager.Returns(3, &gParent);
    gManager.Returns(10, Bool(true));
    gManager.Returns(18, Bool(true));
    gManager.Returns(19, Bool(true));
    gManager.On(21, [](Fake &, const uint32_t *a) { // DestroyWindow: the parent lets go of it, as the real one has it
        auto *const window = At<cGZWin>(a[0]);
        return Bool(window->mParent && window->mParent->RemoveChild(As<ifaces::cIGZWin>(window)));
    });
    gManager.Returns(22, Bool(true));
    gManager.Returns(33, &gCursors);
    gManager.Returns(39, &gKeyboard);
    gControls.On(32, [](Fake &, const uint32_t *a) { return a[0] ^ 0x5a; });
    gCursors.On(9, [](Fake &, const uint32_t *) { return P(&gCursor); });
    gGraphics.On(3, [](Fake &, const uint32_t *a) {
        *At<void *>(a[0]) = &gMade.fake;
        return Bool(true);
    });
    gGraphics.On(11, [](Fake &, const uint32_t *a) {
        const uint32_t metrics[] = {gScreenWidth, 768, 32};
        std::memcpy(At<void>(a[0]), metrics, sizeof(metrics));
        return a[0];
    });
    gGraphics.On(34, [](Fake &, const uint32_t *a) { return (a[0] & 0xff) << 16 | (a[1] & 0xff) << 8 | (a[2] & 0xff) | 0x1000000; });
    gFramework.On(5, [](Fake &, const uint32_t *a) {
        *At<void *>(a[2]) = a[0] == kMessageServerId ? &gServer : a[0] == kFontSysId ? &gFontSys : nullptr;
        return Bool(*At<void *>(a[2]) != nullptr);
    });
    for (const unsigned slot : {3u, 4u, 5u, 6u}) gServer.Returns(slot, Bool(true));
    gFontSys.On(11, [](Fake &, const uint32_t *) { return P(&gFonts[0]); });

    services.cells.Set(kWinMgrCell, P(&gManager));
    services.cells.Set(kControlsCell, P(&gControls));
    services.cells.Set(kGraphicsCell, P(&gGraphics));
    services.cells.Set(kFrameworkCell, P(&gFramework));
    services.cells.Set(kServerCell, P(&gServer));
    services.cells.Set(kRealtimeDisplayCell, 0u);
}

template <class R, class... Args> R CallAt(void *face, unsigned slot, Args... args)
{
    return reinterpret_cast<R(__thiscall *)(void *, Args...)>((*static_cast<void ***>(face))[slot])(face, args...);
}

inline void NoteText(const char *label, const std::string &text)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call call{};
    call.note = label;
    call.text = text;
    drawfx::gLog.push_back(std::move(call));
}
inline void NoteArea(const char *label, const int32_t *area)
{
    Note(label, {uint32_t(area[0]), uint32_t(area[1]), uint32_t(area[2]), uint32_t(area[3])});
}
// The cGZWin part that these classes set.
inline void NoteWindow(const cGZWin &window)
{
    Note("window", {window.mRefCount, window.mID, window.mFlags, window.mUserData == P(&gFallback), Ptr(window.mParent),
                    Ptr(window.mCursor)});
    NoteArea("area", window.mArea);
    NoteArea("local area", window.mLocalArea);
    NoteText("caption", window.mCaption.mString);
}
inline void Around(cGZWin &window)
{
    window.mTargetBuffer = gTarget.Face();
    window.mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDraw);
    window.mUserData = P(&gFallback);
}

// One scenario on both sides: `run(ours)` in a fresh world.
template <class Run> bool Both(difftest::Context &ctx, const char *what, uint32_t seed, Run &&run)
{
    drawfx::Log logs[2];
    std::vector<std::string> errors;
    for (int side = 0; side < 2; ++side) {
        auto out = drawfx::Side([] {}, [&] { run(side == 1); });
        logs[side] = std::move(out.first);
        for (std::string &error : out.second) errors.push_back(std::move(error));
    }
    return drawfx::Same(ctx, logs[0], logs[1], what, seed, errors);
}

} // namespace directorfx
