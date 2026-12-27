#pragma once
// The world of the object dialogs that are a window procedure of their own (tests/ui_winproc_bug_collection.cpp,
// ..._go_on_honeymoon_dialog.cpp, ..._give_gift.cpp, ..._witch_spellbook.cpp): what tests/ui_business_fx.h has (windows,
// Sims, a COM that makes classes), the dialog's own window, the target object's arguments and the bar with limits.
//
// All four have their cITSObjectDialog face at +0x0c and tell their state apart by it. None has hook rows for its slots, so
// a scenario runs on an object the original built and on ours.
#include "ui_business_fx.h"
#include "vt_pairs.h"

#include "ui/StandaloneDialogParts.h"
#include "ui/cTSWinProcGradientFillBar.h"

namespace alonefx {

using namespace vacdlg;

constexpr uint32_t kObjectFace = 0xc; // cITSObjectDialog
constexpr int32_t kEscape = 0x1b;
constexpr uint32_t kDialogTexts = 0x7fa7dc7c; // the group of the dialogs' own texts

// The bar that shows its value by its colour: what is asked of it.
struct GradientBar : FillBar {
    explicit GradientBar(const std::string &label) : FillBar(label)
    {
        faces[cTSWinProcGradientFillBar::kIid] = this;
        procedure.On<6, 2>([this](const uint32_t *a) { return Log(name + " attached to " + NameOf(a[0])), true; });
        Note<9, 1>("SetUpperLimit");
        Note<10, 1>("SetLowerLimit");
    }
};

// A list box whose columns are aligned.
struct AlignedListBox : KeyedListBox {
    AlignedListBox(const std::string &label, uint32_t id) : KeyedListBox(label, id)
    {
        On<18, 2>([this](const uint32_t *a) { return Note("SetColumnAlignment", a, 2); });
    }
};

// The list boxes' properties, in the dialogs' property child.
inline const std::map<std::string, std::string> kListProperties = {
    {"kListBoxScrollbarThumb", "0x101"},         {"kListBoxScrollbarArrows", "0x102"},
    {"kListBoxScrollbarContainer", "0x103"},     {"kListBoxTextColorNormal", "(1,2,3)"},
    {"kListBoxTextColorSelected", "(4,5,6)"},    {"kListBoxTextColorHighlited", "(7,8,9)"},
    {"kListBoxTextColorDisabled", "(10,11,12)"}, {"kListBoxSelectedRowColor", "(13,14,15)"},
    {"kListBoxFont", "0x5005"},                  {"kListBoxRowHeight", "20"}};

struct DialogWorld : BusinessWorld {
    Win host{"host", 2}, dialog{"dialog", 1};
    std::map<uint32_t, uint16_t> arguments; // the target's
    bool hasBarClass = true;

    explicit DialogWorld(difftest::Context &ctx) : BusinessWorld(ctx)
    {
        dialog.parent = &host;
        WatchWindow(host);
        WatchWindow(dialog);
        target.On<19, 1>([this](const uint32_t *a) { return 0x7e570000u | vacdlg::Find(arguments, a[0]); });
        classes[cITSWinProcFillBar::kClassId] = [this] {
            return hasBarClass ? static_cast<Obj *>(&Make<GradientBar>("count bar " + N(barCount++))) : &Make<Obj>("no bar");
        };
    }
    void Place(Win &window, Win &parent)
    {
        parent.children.push_back(&window);
        WatchWindow(window);
    }
    void Place(Control &control, Win &parent)
    {
        parent.children.push_back(&control);
        WatchControl(control);
    }
    static void Remove(Win &parent, const Obj &child)
    {
        auto &children = parent.children;
        children.erase(std::remove(children.begin(), children.end(), &child), children.end());
    }
};

template <class T, class Place, class Scenario>
void CompareDialog(difftest::Context &ctx, const std::string &what, const std::string &expected,
                   const std::function<void(Place &)> &tweak, Scenario scenario)
{
    CompareBoth<T, Place>(ctx, what, expected, tweak, scenario);
}
template <class Place> const std::function<void(Place &)> kAsItIs = [](Place &) {};

// The interfaces a new object answers for, its references, and its end with the last one.
template <class Face>
void CheckNew(difftest::Context &ctx, const std::string &what, uint32_t rva, Face *(__cdecl *ours)(), uint32_t faceOffset,
              bool takesNull, std::initializer_list<uint32_t> iids)
{
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        DialogWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        Face *const face = side == 0 ? ctx.Original<Face *(__cdecl *)()>(rva)() : ours();
        void *const object = reinterpret_cast<uint8_t *>(face) - faceOffset;
        Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 1))));
        for (uint32_t iid : iids) {
            void *out = reinterpret_cast<void *>(0x5a5a5a5a);
            const bool known = CallSlot<bool>(object, 0, iid, &out);
            Log(X(iid) + ": " + (known ? "at +" + N(static_cast<int32_t>(U(out) - U(object))) : "no, " + X(U(out))));
            if (takesNull) Log("without out: " + N(CallSlot<bool>(object, 0, iid, static_cast<void **>(nullptr))));
            if (known) Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 2))));
        }
        {
            difftest::FreeRecorder frees;
            CallSlot<uint32_t>(face, 2); // the last reference
            frees.Stop();
            Log(frees.Freed(object) ? "gone" : "still there");
        }
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("%s side %d: blocks left", what.c_str(), side);
        logs[side] = gLog;
    }
    SameLogs(ctx, what, logs[0], logs[1]);
}

// The interfaces an object answers for that has a reference already.
template <class T> void Ask(Subject<T> &subject, std::initializer_list<uint32_t> iids)
{
    for (uint32_t iid : iids) {
        void *out = reinterpret_cast<void *>(0x5a5a5a5a);
        const bool known = subject.template Call<bool>(0, iid, &out);
        Log(X(iid) + ": " + (known ? "at +" + N(static_cast<int32_t>(U(out) - U(subject.get()))) : "no, " + X(U(out))));
        Log("without out: " + N(subject.template Call<bool>(0, iid, static_cast<void **>(nullptr))));
        if (known) Log("references " + N(static_cast<int32_t>(subject.template Call<uint32_t>(2))));
    }
}

// ---- what every one of the dialogs does ------------------------------------------------------------------------------

template <class T> std::string StateOf(Subject<T> &dialog)
{
    return "state " + N(static_cast<int32_t>(dialog.template CallFace<uint32_t>(kObjectFace, 7))) +
           (dialog->mShowing ? ", showing" : "") + ", window " + NameOf(U(dialog->mWindow.Get()));
}

template <class T> bool Command(Subject<T> &dialog, Win *window, uint32_t command, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, command, id);
    const bool handled = dialog.template Call<bool>(13, window, &message);
    Log("command " + X(command) + " " + X(id) + ": " + N(handled) + ", " + StateOf(dialog));
    return handled;
}
template <class T> bool Click(Subject<T> &dialog, Win &window, uint32_t id)
{
    return Command(dialog, &window, kCommandButtonClick, id);
}

template <class T> void Attach(Subject<T> &dialog, Win *window)
{
    Log("attached " + N(dialog.template Call<bool>(6, window, nullptr)));
    Log(StateOf(dialog));
}
// Lets go of the window, telling what is released in which order.
template <class T> void Detach(Subject<T> &dialog, Win &window)
{
    gLogReleases = true;
    const bool taken = dialog.template Call<bool>(7, &window, nullptr);
    gLogReleases = false;
    Log("detached " + N(taken) + ", " + StateOf(dialog));
}

// The keys, whatever the dialog's answer to them is.
template <class T> void PressKeys(Subject<T> &dialog, Win &window)
{
    const struct {
        uint32_t id;
        int32_t key;
    } messages[] = {{WindowMessage::kKeyDown, kEscape},      {WindowMessage::kKeyDown, kEscape + 1},
                    {WindowMessage::kFocusGained, 0},        {WindowMessage::kFocusGained, kEscape},
                    {WindowMessage::kCommand, kEscape},      {0x7777, kEscape}};
    for (const auto &each : messages) {
        WindowMessage message = Message(each.id, static_cast<uint32_t>(each.key));
        const bool handled = dialog.template Call<bool>(3, &window, &message);
        Log("message " + X(each.id) + " " + N(each.key) + ": " + N(handled) + ", " + StateOf(dialog));
        dialog->mState = 0x33;
    }
}

// The slots of cITSObjectDialog that need no window, and Accept with and without one.
template <class T> void UseObjectFace(Subject<T> &dialog, World &world, Win &window)
{
    const auto show = [&](const char *what) {
        Log(std::string(what) + ": " + StateOf(dialog) + ", target " +
            NameOf(dialog.template CallFace<uint32_t>(kObjectFace, 12)));
    };
    dialog->mState = 0x33;
    dialog.template CallFace<void>(kObjectFace, 5, &world.target);
    show("target set");
    dialog.template CallFace<void>(kObjectFace, 3, 7u);
    dialog.template CallFace<void>(kObjectFace, 4, 7u);
    dialog.template CallFace<void>(kObjectFace, 10);
    show("closed");
    dialog->mState = 0x33;
    dialog.template CallFace<void>(kObjectFace, 9);
    show("accepted without a window");
    Attach(dialog, &window);
    dialog->mState = 0x33;
    dialog.template CallFace<void>(kObjectFace, 9);
    show("accepted");
    dialog.template CallFace<void>(kObjectFace, 5, nullptr);
    show("target taken away");
    auto *const name = reinterpret_cast<cIGZString *>(dialog.template CallFace<uint32_t>(kObjectFace, 11));
    Log("name '" + std::string(name->ToChar()) + "'" +
        (U(name) == dialog.template CallFace<uint32_t>(kObjectFace, 11) ? "" : ", another each time"));
}

// Shows the dialog; `during` runs while its window is modal.
template <class T> void Show(Subject<T> &dialog, World &world, const std::function<void()> &during = [] {})
{
    {
        difftest::NotCounted quiet;
        world.modal = [&dialog, during] {
            Log("modal: " + StateOf(dialog));
            during();
        };
    }
    Log("shown " + N(dialog.template CallFace<bool>(kObjectFace, 8)));
    Log(StateOf(dialog));
}

} // namespace alonefx
