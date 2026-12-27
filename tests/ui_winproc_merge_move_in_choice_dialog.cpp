// Differential tests for cTSWinProcMergeMoveInChoiceDialog (lane 261225o; src/ui/cTSWinProcMergeMoveInChoiceDialog.h):
// every slot of its own on every face, the constructor and the destructors. The five bodies the game folds with
// cTSWinProcPackageChoiceDialog's (0x79b622, 0x79b7e0, 0x79b822, 0x79b360, 0x79b373) are not hooked and are compared
// through the vtables. tests/ui_sim_dialog_fx.h says how a case runs.
//
// Narrowings: getters are not logged, so neither their number nor their order is compared.
// Preconditions (the original reads through these unchecked, at the second address): both choices' buttons when one is
// pressed (0x79b6b2, 0x79b754 and 0x79b760), a window in slot 7 (0x79b7e0, 0x79b7f3).

#include "ui_nhood_dialogs_fx.h"

#include "ui/cTSWinProcMergeMoveInChoiceDialog.h"

#include <random>

namespace merge_dialog_test {

using namespace nhoodfx;
using Dialog = cTSWinProcMergeMoveInChoiceDialog;
using A = cTSWinProcMergeMoveInChoiceDialogAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcMergeMoveInChoiceDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcMergeMoveInChoiceDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcMergeMoveInChoiceDialog+c", Dialog::kOriginalFilterVTable, &Dialog::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x79b4a1, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x79b341, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnButtonClick{0x79b6b2, 0, 25, Code(&A::OnButtonClick)};
const Entry kLoadDialog{0x79b3f0, 8, 3, Code(&A::LoadDialog)};
const Entry kShowModal{0x79b4ee, 8, 4, Code(&A::ShowModal)};
// Folded, through the vtable only.
const Entry kOnGenMessage5{0x79b622, 0, 6, nullptr};
const Entry kOnGenMessage6{0x79b7e0, 0, 7, nullptr};
const Entry kOnCommand{0x5d6cc9, 0, 13, nullptr};
const Entry kOnKeyDown{0x79b822, 0, 15, nullptr};
const Entry kCancel{0x79b360, 8, 5, nullptr};
const Entry kFilterMessage{0x79b373, 0xc, 3, nullptr};

constexpr uint32_t kClick = Dialog::kCommandButtonClick;
constexpr uint32_t kEnabled = cGZWin::kFlagEnabled;

struct DialogScene : NhoodScene {
    Dialog *d = nullptr;
    CheckButtonThing moveIn{"moveIn", Dialog::kButtonMoveIn}, merge{"merge", Dialog::kButtonMerge},
        accept{"accept", Dialog::kButtonAccept};

    DialogScene(difftest::Context &context, int whichSide, bool directRoute) : NhoodScene(context, whichSide, directRoute)
    {
        for (CheckButtonThing *const button : {&moveIn, &merge, &accept}) {
            Know(*button);
            Know(button->window);
            window.parts[{button->window.id, cIGZWinBtn::kIID}] = button;
        }
    }
    void Make(bool load = false)
    {
        // The upper bytes of the flag's word mean nothing.
        BuildWith(Dialog::kSize, 0x79b239, cTSWinProcMergeMoveInChoiceDialog_Constructor, "dialog", {8, 0xc},
                  fuzz::DirtyBool(load));
        d = static_cast<Dialog *>(object);
    }
    void MakeLoaded()
    {
        Make();
        CallVirtual("load", kLoadDialog);
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    std::string Running() override { return "showing " + N(d->mShowing); }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window " + Tag(d->mWindow) + " showing " + N(d->mShowing) + " buttons " + Tag(d->mMoveInButton.Get()) +
            " " + Tag(d->mMergeButton.Get()) + " " + Tag(d->mAcceptButton.Get()) + " +24 " + Tag(d->mUnidentified24.Get()) +
            " controls " + Tag(d->mControls.Get()));
        Log(at + "checked " + N(moveIn.isChecked) + N(merge.isChecked) + " accept enabled " +
            N((accept.state.flags & kEnabled) != 0));
    }
};

DIFF_TEST(MergeMoveIn_Lifetime, 0x79b239)
{
    Stands stands;
    for (const bool load : {false, true}) {
        Both<DialogScene>(ctx, "constructed, load " + N(load), [&](DialogScene &s) {
            s.Make(load);
            s.Dump("new");
            Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0),
                                               s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours,
                                               Dialog::kOriginalVTable)));
            Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(8), 6)));
        });
    }
    DestroyedEitherWay<DialogScene>(ctx, 0x79b2ab, cTSWinProcMergeMoveInChoiceDialog_Destructor, kDeletingDestructor,
                                    [](DialogScene &s) {
                                        s.Make();
                                        s.moveIn.HandOut(U(&s.d->mMoveInButton));
                                        s.merge.HandOut(U(&s.d->mMergeButton));
                                        s.accept.HandOut(U(&s.d->mAcceptButton));
                                        s.com.HandOut(U(&s.d->mUnidentified24));
                                        s.controls.HandOut(U(&s.d->mControls));
                                    });
}

DIFF_TEST(MergeMoveIn_QueryInterface, 0x79b4a1)
{
    Stands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSWinProcMergeMoveInChoiceDialog::kIID, 0xdeadbeefu}) {
        Both<DialogScene>(ctx, "iid " + Hex(iid), [&](DialogScene &s) {
            s.Make();
            void *out = &s;
            const bool found = s.Call<bool>(kQueryInterface, iid, &out);
            Log("found " + N(found) + (out == &s ? " untouched" : " " + Tag(out)));
            Log("no out " + N(s.Call<bool>(kQueryInterface, iid, static_cast<void **>(nullptr))));
        });
    }
}

DIFF_TEST(MergeMoveIn_LoadDialog, 0x79b3f0)
{
    Stands stands;
    const auto load = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.Make();
            prepare(s);
            s.CallBool("load", kLoadDialog);
            s.Dump("loaded");
        });
    };
    load("loaded", [](DialogScene &) {});
    load("out of a parent", [](DialogScene &s) { s.window.parent = &s.oldParent; });
    load("twice", [](DialogScene &s) { s.CallBool("load first", kLoadDialog); });
    load("the script does not load", [](DialogScene &s) { s.scriptLoads = false; });
    load("no control set", [](DialogScene &s) { s.scriptHasSet = false; });
    load("no window in the script", [](DialogScene &s) { s.scriptHasWindow = false; });
    load("no host", [](DialogScene &s) { s.window.faces.clear(); });
    load("refused by the host", [](DialogScene &s) { s.hostAnswer = false; });
    load("no buttons", [](DialogScene &s) { s.window.parts.clear(); });
}

// The folded slots 6 and 7: the buttons, held once each however often they are taken.
DIFF_TEST(MergeMoveIn_WindowMessages, 0x79b622)
{
    Stands stands;
    Both<DialogScene>(ctx, "taken twice and let go", [&](DialogScene &s) {
        s.Make();
        WindowMessage message = Message(5);
        s.CallVirtual("take", kOnGenMessage5, s.window.get(), &message);
        s.CallVirtual("take again", kOnGenMessage5, s.window.get(), &message);
        s.Dump("taken");
        Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(8), 6)));
        s.CallVirtual("let go", kOnGenMessage6, s.window.get(), &message);
    });
}

DIFF_TEST(MergeMoveIn_ShowModal, 0x79b4ee)
{
    Stands stands;
    const auto show = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        for (const uint32_t answer : {0u, 1u, 2u, 77u}) {
            Both<DialogScene>(ctx, what + ", answer " + N(int32_t(answer)), [&](DialogScene &s) {
                s.modalAnswer = answer;
                s.MakeLoaded();
                s.moveIn.isChecked = s.merge.isChecked = true;
                s.accept.state.flags = kEnabled;
                prepare(s);
                Log("show begins");
                Log("choice " + N(int32_t(s.Call<uint32_t>(kShowModal))));
                s.Dump("shown");
            });
        }
    };
    show("shown", [](DialogScene &) {});
    show("another size", [](DialogScene &s) { s.window.area = {0, 0, 901, 700}; });
    show("while it shows", [](DialogScene &s) {
        s.whileModal = [&s] {
            s.Dump("while it shows");
            s.CallVirtual("cancel", kCancel);
            Log("shown again " + N(int32_t(cc_test::CallSlot<uint32_t>(s.Face(8), 4))));
        };
    });
    show("already showing", [](DialogScene &s) { s.d->mShowing = true; });
    show("no window manager", [](DialogScene &s) { s.services.clear(); });
    show("no main window", [](DialogScene &s) { s.hasMainWindow = false; });
    show("no window", [](DialogScene &s) {
        s.d->mWindow = nullptr;
        s.d->mShowing = true;
    });
    show("no way to move in", [](DialogScene &s) { s.d->mMoveInButton = nullptr; });
    show("no way to merge", [](DialogScene &s) { s.d->mMergeButton = nullptr; });
    show("no accept button", [](DialogScene &s) { s.d->mAcceptButton = nullptr; });
}

DIFF_TEST(MergeMoveIn_Cancel, 0x79b360)
{
    Stands stands;
    for (const bool loaded : {false, true}) {
        Both<DialogScene>(ctx, "loaded " + N(loaded), [&](DialogScene &s) {
            if (loaded) s.MakeLoaded();
            else s.Make();
            cc_test::CallSlot<void>(s.Face(8), 5);
        });
    }
}

// Every button with every state of the two choices, through the command (slot 13) and straight; and the keys that press
// the accept button, as the window gets them (slot 15) and as the filter sees them.
DIFF_TEST(MergeMoveIn_Buttons, 0x79b6b2)
{
    Stands stands;
    const auto press = [&](const std::string &what, int checked, int missing, const std::function<void(DialogScene &)> &act) {
        Both<DialogScene>(ctx, what + ", checked " + N(checked) + " missing " + N(missing), [&](DialogScene &s) {
            s.MakeLoaded();
            s.moveIn.isChecked = (checked & 1) != 0;
            s.merge.isChecked = (checked & 2) != 0;
            s.accept.state.flags = (checked & 4) != 0 ? kEnabled : ~kEnabled;
            if (missing == 1) s.d->mMoveInButton = nullptr;
            if (missing == 2) s.d->mMergeButton = nullptr;
            if (missing == 3) s.d->mAcceptButton = nullptr;
            act(s);
        });
    };
    for (int checked = 0; checked < 8; ++checked) {
        for (int missing = 0; missing < 4; ++missing) {
            for (const uint32_t button : {0u, 1u, 2u, 3u, 0x9fffu, 0xa000u, 0xa001u, 0xa002u}) {
                if ((button == 1 || button == 2) && (missing == 1 || missing == 2)) continue; // the precondition above
                press("button " + Hex(button), checked, missing, [&](DialogScene &s) {
                    WindowMessage click = Message(WindowMessage::kCommand, kClick, button);
                    s.CallBool("click", kOnButtonClick, s.window.get(), &click);
                    s.CallBool("click without a window", kOnButtonClick, static_cast<void *>(nullptr), &click);
                });
            }
            for (const uint32_t key : {0x0du, 0x1bu, 0x20u}) {
                press("key " + Hex(key), checked, missing, [&](DialogScene &s) {
                    WindowMessage other = Message(WindowMessage::kKeyDown, 0x20, 0, key);
                    s.CallVirtual("key down", kOnKeyDown, s.window.get(), &other);
                    for (const uint32_t id : {uint32_t(WindowMessage::kKeyDown), 6u}) {
                        WindowMessage filtered = Message(id, key);
                        s.CallVirtual("filter", kFilterMessage, s.window.get(), &filtered);
                    }
                });
            }
        }
        for (const uint32_t command : {kClick, kClick + 1}) {
            press("command " + Hex(command), checked, 0, [&](DialogScene &s) {
                WindowMessage message = Message(WindowMessage::kCommand, command, Dialog::kButtonMerge);
                s.CallVirtual("command", kOnCommand, s.window.get(), &message);
            });
        }
    }
}

// Random sequences of presses and keys on one dialog.
DIFF_TEST(MergeMoveIn_Sequences, 0x79b6b2)
{
    Stands stands;
    uint32_t accepted = 0;
    for (const uint32_t seed : fuzz::Seeds(40)) {
        Both<DialogScene>(ctx, "seed " + N(int32_t(seed)), [&](DialogScene &s) {
            std::mt19937 rng(seed);
            s.MakeLoaded();
            for (int i = 0; i < 12; ++i) {
                const uint32_t buttons[] = {1, 2, 0xa000, 0xa001};
                const uint32_t button = buttons[rng() % 4];
                if (button == 1) s.moveIn.isChecked = true; // the button checks itself
                if (button == 2) s.merge.isChecked = true;
                if (rng() % 5 == 0) {
                    WindowMessage enter = Message(WindowMessage::kKeyDown, 0x0d, 0, 0x0d);
                    s.CallVirtual("filter", kFilterMessage, s.window.get(), &enter);
                } else {
                    WindowMessage click = Message(WindowMessage::kCommand, kClick, button);
                    s.CallVirtual("command", kOnCommand, s.window.get(), &click);
                }
            }
            for (const std::string &line : gLog) accepted += line == "EndModal(window,0x1)" || line == "EndModal(window,0x2)";
        });
    }
    fuzz::RequireOccurred(ctx, "a choice was accepted", accepted);
}

} // namespace merge_dialog_test
