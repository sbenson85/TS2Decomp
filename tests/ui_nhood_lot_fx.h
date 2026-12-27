#pragma once
// What the tests of the neighbourhood view's lot catalog, lot info dialog, name and season dialog (lane 261225zl) add to
// tests/ui_nhood_dialogs_fx.h, whose comment and tests/ui_sim_dialog_fx.h's say how a case runs: windows that remember
// whether they are shown, buttons that remember whether they are on, the current neighbourhood behind the game's
// globals, and stand-ins with answers a case can choose.

#include "ui_nhood_dialogs_fx.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"

#include <functional>
#include <string>

namespace nhoodlot {

using namespace nhoodfx;

// Slots 84 to 86 of a window that remembers whether it is shown.
struct ShownState {
    bool isShown = false;
};
inline void AddShownSlots(WindowThing &window, ShownState &state)
{
    window.Do(84, 1, [&window, &state](const uint32_t *a) {
        state.isShown = (a[0] & 0xff) != 0;
        return window.Said("SetVisible", state.isShown ? "true" : "false");
    });
    window.Do(85, 0, [&window, &state](const uint32_t *) {
        state.isShown = false;
        return window.Said("Hide", "");
    });
    window.Answer(86, [&state] { return Al(state.isShown); });
}

// Slot 59, its area on the screen (here the same as in its parent), and slot 60.
inline void AddScreenSlots(WindowThing &window)
{
    window.Answer(59, [&window] { return U(&window.area); });
    window.Do(60, 1, [&window](const uint32_t *a) {
        window.Size(int32_t(a[0]), window.Height());
        return window.Said("SetWidth", N(int32_t(a[0])));
    });
}

// A window with everything AddWindowSlots and AddShownSlots know, that is placed with slot 70.
struct FullWindow : WindowThing {
    WindowState state;
    ShownState shown;
    FullWindow(const std::string &name, uint32_t windowId) : WindowThing(name, windowId)
    {
        AddWindowSlots(*this, state);
        AddShownSlots(*this, shown);
        AddScreenSlots(*this);
    }
};

// fakes: cIGZWinBtn, that remembers whether it is on
struct OnOffButton : Thing {
    FullWindow window;
    bool isOn = false;
    OnOffButton(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        Answer(3, [this] { return U(window.get()); });
        Answer(8, [this] { return Al(isOn); });
        for (const bool on : {true, false}) {
            Do(on ? 6 : 7, 0, [this, on](const uint32_t *) {
                isOn = on;
                Log(obj.label + (on ? ".SetOn()" : ".SetOff()"));
                return 1u;
            });
        }
    }
};

// What a message says.
inline std::string MessageText(uint32_t address)
{
    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(address);
    if (message == nullptr) return "null";
    std::string line = Hex(message->GetType());
    if (message->HasData1()) line += " 1:" + Hex(message->GetData1());
    if (message->HasData2()) line += " 2:" + Hex(message->GetData2());
    if (message->HasData3()) line += " 3:" + Hex(message->GetData3());
    if (message->HasData4()) line += " 4:" + Hex(message->GetData4());
    cRZAutoRefCount<cIGZString> text;
    if (message->HasString() && message->GetString(cRZString::kGZIID_cIGZString, text.AsPPVoid())) line += std::string(" '") + text->ToChar() + "'";
    if (message->HasIGZUnknown()) line += " object " + Tag(message->GetIGZUnknown());
    return line;
}

constexpr uint32_t kCellStateController = 0x10cc2a8; // GetGameStateController's cache

struct LotScene : NhoodScene {
    Thing neighborhood{"neighborhood"}, info{"info"}; // fakes: cITSNeighborhood, cITSNeighborhoodInfo
    ShownState windowShown;
    bool hasNeighborhood = true, hasInfo = true;
    bool childAnswer = true; // what enabling a child answers

    LotScene(difftest::Context &context, int whichSide, bool directRoute) : NhoodScene(context, whichSide, directRoute)
    {
        Know(neighborhood);
        Know(info);
        AddShownSlots(window, windowShown);
        AddScreenSlots(window);
        window.Answer(10, [this] { return U(mainWindow.get()); });
        AddScreenSlots(mainWindow);
        services[{cGZMessageServer2::kServiceId, cIGZMessageServer2::kIid}] = &messages;
        cells.Set(uiworld::kCellWinMgrCache, nullptr); // asked for anew in each case
        cells.Set(kCellStateController, nullptr);
        for (const int slot : {3, 4}) {
            messages.Do(slot, slot == 3 ? 1 : 2, [slot](const uint32_t *a) {
                Log((slot == 3 ? "send " : (a[1] & 0xff) != 0 ? "post at once " : "post ") + MessageText(a[0]));
                return Al(true);
            });
        }
        window.Say(70, "PlaceRelativeTo", "pxdd");
        globals.Answer(6, [this] { return hasNeighborhood ? U(neighborhood.get()) : 0u; });
        neighborhood.Answer(15, [this] { return hasInfo ? U(info.get()) : 0u; });
    }
    // Calls the entry through the vtable, for a body the game folds with other classes' (no hook, so no function of ours).
    template <class... Args> void CallSlotBool(const char *what, const Entry &entry, Args... args)
    {
        Log(std::string(what) + " begins");
        difftest::AllocationCounter counter;
        const bool result = cc_test::CallSlot<bool>(Face(entry.face), entry.slot, args...);
        blocks += long(counter.Blocks());
        Log(std::string(what) + " = " + N(result));
    }
};
inline LotScene &TheLotScene() { return static_cast<LotScene &>(*gScene); }

inline uint8_t __cdecl StandSetChildEnabled(ifaces::cIGZWin *window, uint32_t id, uint32_t enabled)
{
    difftest::NotCounted notCounted;
    Log("SetWindowEnabled(" + Tag(window) + "," + Hex(id) + "," + Hex(enabled & 0xff) + ")");
    return TheLotScene().childAnswer ? 1 : 0;
}

struct LotStands : Stands {
    shape::StandIn windowEnabled{0x93526f, &SetWindowEnabled, &StandSetChildEnabled};
    shape::StandIn childFlag{0x9352d8, &SetChildFlagNotify, &StandSetChildFlagNotify};
    shape::StandIn tableText{0x1d0e90,
                             static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(
                                 &cTSString::Construct),
                             &StandTableText};
    explicit LotStands(const char *textFormat = "text ") { gTextFormat = textFormat; }
};

} // namespace nhoodlot
