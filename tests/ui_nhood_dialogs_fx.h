#pragma once
// What the tests of the neighbourhood's move-in and progress dialogs and of the naming dialog (lane 261225o) add to
// tests/ui_sim_dialog_fx.h, whose comment says how a case runs: more of a window, more of the window manager, and a build
// with a constructor's argument.

#include "ui_sim_dialog_fx.h"

#include "gz/cGZWin.h"
#include "misc/UtilitiesD.h"
#include "ts/cTSString.h"

#include <functional>
#include <string>

namespace nhoodfx {

using namespace simdlg;

inline std::string gTextFormat; // what the table texts begin with

// The slots of ifaces::cIGZWin that the shared window lacks: its rectangle, its flags and its message hooks.
struct WindowState {
    uint32_t flags = 0;
};
inline void AddWindowSlots(WindowThing &window, WindowState &state)
{
    window.Do(55, 1, [&window](const uint32_t *a) {
        std::memcpy(reinterpret_cast<void *>(a[0]), &window.area, sizeof window.area);
        return Al(true);
    });
    window.Do(82, 1, [&state](const uint32_t *a) { return Al((state.flags & a[0]) != 0); });
    window.Do(83, 2, [&window, &state](const uint32_t *a) {
        const bool on = (a[1] & 0xff) != 0;
        state.flags = on ? state.flags | a[0] : state.flags & ~a[0];
        return window.Said("SetFlag", Hex(a[0]) + "," + (on ? "true" : "false"));
    });
    window.Say(129, "AddMessageHook", "p");
    window.Say(130, "RemoveMessageHook", "p");
}

// A button that remembers whether it is checked, and whose window has flags.
struct CheckButtonThing : ButtonThing {
    bool isChecked = false;
    WindowState state;
    CheckButtonThing(const std::string &name, uint32_t id) : ButtonThing(name, id)
    {
        AddWindowSlots(window, state);
        Do(9, 1, [this](const uint32_t *a) {
            isChecked = (a[0] & 0xff) != 0;
            Log(obj.label + ".SetOnState(" + (isChecked ? "true" : "false") + ")");
            return 1u;
        });
        Answer(10, [this] { return Al(isChecked); });
    }
};

struct NhoodScene : Scene {
    Thing cursors{"cursors"}; // fakes: cIGZCursorManager
    WindowState windowState;
    std::function<void()> whileModal; // what happens while the dialog runs
    uint32_t modalAnswer = 1;

    NhoodScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        Know(cursors);
        AddWindowSlots(window, windowState);
        winMgr.Answer(33, [this] { return U(cursors.get()); });
        winMgr.On(42, 1, [this](void *, const uint32_t *a) {
            Log("winMgr.DoModal(" + Tag(a[0]) + ") " + Running());
            if (whileModal) whileModal();
            return modalAnswer;
        });
        winMgr.Say(38, "SetFocus", "p");
        cursors.Say(12, "PushAutoCursor", "x");
        cursors.Say(13, "PopAutoCursor");
        messages.Say(5, "AddNotification", "px");
        messages.Say(6, "RemoveNotification", "px");
    }

    // Calls the entry through the vtable with no allocation counter of its own: while another call runs, whose counter goes
    // on counting, and for the bodies the game folds with other classes' (no hook, so no function of ours to call).
    template <class... Args> void CallVirtual(const char *what, const Entry &entry, Args... args)
    {
        Log(std::string(what) + " begins");
        Log(std::string(what) + " = " + N(cc_test::CallSlot<bool>(Face(entry.face), entry.slot, args...)));
    }

    // Scene::Build for a constructor with an argument.
    void BuildWith(uint32_t size, uint32_t constructor, const uint8_t &ourConstructor, const char *name,
                   std::initializer_list<int> faces, uint32_t argument)
    {
        void *memory = ::operator new(size);
        std::memset(memory, 0xa7, size);
        using Fn = void *(__thiscall *)(void *, uint32_t);
        const Fn construct =
            side == 0 ? ctx.Original<Fn>(constructor) : reinterpret_cast<Fn>(const_cast<uint8_t *>(&ourConstructor));
        // The object's name must be known before: the constructor may load the dialog.
        object = memory;
        names[object] = name;
        for (const int face : faces) names[Face(face)] = std::string(name) + "+" + N(face);
        difftest::AllocationCounter counter;
        if (construct(memory, argument) != memory) Log("the constructor returns something else");
        blocks += long(counter.Blocks());
    }
};

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

// What is asked of a window's child by its id, and the game's table texts. Ours and tested elsewhere. Of a bool argument
// only the low byte is one: the original leaves the rest as it was (0x7b740f).
inline uint8_t __cdecl StandFindChildAndSetEnabled(void *window, uint32_t id, uint32_t enabled)
{
    difftest::NotCounted notCounted;
    Log("FindChildAndSetEnabled(" + Tag(window) + "," + Hex(id) + "," + Hex(enabled & 0xff) + ")");
    return 1;
}
inline uint8_t __cdecl StandSetWindowEnabled(ifaces::cIGZWin *window, uint32_t id, uint32_t enabled)
{
    difftest::NotCounted notCounted;
    Log("SetWindowEnabled(" + Tag(window) + "," + Hex(id) + "," + Hex(enabled & 0xff) + ")");
    return 1;
}
inline bool StandSetChildFlagNotify(ifaces::cIGZWin *window, uint32_t id, uint32_t value, uint32_t notify)
{
    difftest::NotCounted notCounted;
    Log("SetChildFlagNotify(" + Tag(window) + "," + Hex(id) + "," + Hex(value & 0xff) + "," + Hex(notify & 0xff) + ")");
    return true;
}
// A text that says where it is from, longer than a string holds in itself.
inline cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                            uint32_t type)
{
    self->ConstructEmpty();
    const std::string key = Hex(table & 0xffff) + "/" + Hex(entry & 0xffff) + "/" + Hex(group) + "/" + Hex(type);
    self->mString.FromChar((gTextFormat + key).c_str());
    return self;
}

struct NhoodStands : Stands {
    shape::StandIn childEnabled{0x9351fd, &FindChildAndSetEnabled, &StandFindChildAndSetEnabled};
    shape::StandIn windowEnabled{0x93526f, &SetWindowEnabled, &StandSetWindowEnabled};
    shape::StandIn childFlag{0x9352d8, &SetChildFlagNotify, &StandSetChildFlagNotify};
    shape::StandIn tableText{0x1d0e90,
                             static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(
                                 &cTSString::Construct),
                             &StandTableText};
    explicit NhoodStands(const char *textFormat = "text ") { gTextFormat = textFormat; }
};

} // namespace nhoodfx
