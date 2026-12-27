// Differential tests for cTSWinProcNeighborhoodImportNameAndDescr (lane 261223zk;
// src/ui/cTSWinProcNeighborhoodImportNameAndDescr.h), the dialog the import dialog asks for a name with.
// tests/ui_sim_dialog_fx.h says how a case runs; tests/ui_winproc_nhood_preview_learn_import_fx.h has the fakes and the
// stand-ins.
//
// The log: calls of getters without an effect are not compared, neither their number nor their order; AddRef and Release
// count as net numbers (in order in the lifetime test).
//
// Narrowings:
//  - Run (0x7d2d7c) and Center (0x7d25b8): the original asks for the main window three times (0x7d2dc4, 0x7d2dd0, 0x7d2de0;
//    0x7d25e6, 0x7d25f4, 0x7d2601), ours once.
//  - CommitName (0x7d317d): the original takes a reference to the window manager that it does not use (0x7d31a1), ours none.
// Preconditions (the original reads through these unchecked, at the address given):
//  - DoWinProcMessage (0x7d1b9c): a window manager when the dialog first gets the focus (0x7d1dac) and when Enter leaves a
//    text (0x7d1c91), a name when Tab is pressed (0x7d1d24).
//  - FilterMessage (0x7d1899): a window manager when a text is clicked (0x7d18eb, 0x7d1a04).
//  - Center (0x7d25b8): a window manager (0x7d25e4).

#include "ui_winproc_nhood_preview_learn_import_fx.h"

#include "ui/cTSWinProcNeighborhoodImportNameAndDescr.h"

namespace nhood_name_test {

using namespace nhooddlg;
using Dialog = cTSWinProcNeighborhoodImportNameAndDescr;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodImportNameAndDescr+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcNeighborhoodImportNameAndDescr+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcNeighborhoodImportNameAndDescr+c", Dialog::kOriginalFilterVTable, &Dialog::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kDoWinProcMessage{0x7d1b9c, 0, 3, Slot(&Dialog::DoWinProcMessage)};
const Entry kDeletingDestructor{0x7d1877, 0, 5, Code(&DeleteOurs<Dialog>)};
const Entry kOnGenMessage5{0x7d391a, 0, 6, Slot(&Dialog::OnGenMessage5)};
const Entry kOnGenMessage6{0x7d4056, 0, 7, Slot(&Dialog::OnGenMessage6)};
const Entry kOnCommand{0x5d6cc9, 0, 13, Slot(&Dialog::OnCommand)}; // folded: in our table only
const Entry kOnButtonClick{0x7d3a78, 0, 25, Slot(&Dialog::OnButtonClick)};
const Entry kInit{0x7d2197, 8, 3, Slot(&Dialog::Init)};
const Entry kRun{0x7d2d7c, 8, 4, Slot(&Dialog::Run)};
const Entry kGetName{0x7d1f7a, 8, 5, Slot(&Dialog::GetName)};
const Entry kGetDescription{0x7d1f4f, 8, 6, Slot(&Dialog::GetDescription)};
const Entry kGetTerrainType{0x7d1f8e, 8, 7, Slot(&Dialog::GetTerrainType)};
const Entry kCenter{0x7d25b8, 8, 9, Slot(&Dialog::Center)};
const Entry kFilterMessage{0x7d1899, 0xc, 3, Slot(&Dialog::FilterMessage)};
const Entry kCommitDescription{0x7d3156, 0, -1, Body(&Dialog::CommitDescription)};
const Entry kCommitName{0x7d317d, 0, -1, Body(&Dialog::CommitName)};
const Entry kValidateName{0x7d3484, 0, -1, Body(&Dialog::ValidateName)};
const Entry kChooseTerrainType{0x7d2376, 0, -1, Body(&Dialog::ChooseTerrainType)};

constexpr uint32_t kBeforeChild = 0x1a, kEditKey = 0x9b1552d5, kTextChanged = 0x9b1552d8, kEditFocusLost = 0x9b1552d9;
const char *const kLongText = "a text that is longer than the string's own room";
const std::string kNamePrompt = TableTextOf(0x86, 0x21, 0x7f3a262a, cTSString::kStringTableType);
const std::string kDescriptionPrompt = TableTextOf(0x86, 0x34, 0x7f3a262a, cTSString::kStringTableType);

struct NameScene : HoodScene {
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)

    PushButton accept{"accept", Dialog::kAcceptButton};
    EditThing name{"name", Dialog::kName}, story{"story", Dialog::kDescription};
    HoodThing old{"old", 1}, older{"older", 1};

    NameScene(difftest::Context &context, int whichSide, bool directRoute) : HoodScene(context, whichSide, directRoute)
    {
        scripts[Dialog::kScript] = &dialogScript;
        Know(old);
        Know(older);
        saved = {&old, &older};
        Place(Window(), accept, cIGZWinBtn::kIID);
        Place(Window(), name, cIGZWinTextEdit::kIID);
        Place(Window(), story, cIGZWinTextEdit::kIID);
        name.text = "a new name";
        story.text = kLongText;
        Build(Dialog::kSize, 0x7d1598, CodeRef(&ConstructOurs<Dialog>), "dialog", {8, 0xc});
        d = static_cast<Dialog *>(object);
    }
    std::string Running() override { return "running " + N(d->mRunning) + " select " + N(d->mSelectName); }
    void DumpFields(const std::string &at) override
    {
        Log(at + "fields" +
            Fields({d->mWindow.Get(), d->mNameEdit.Get(), d->mDescriptionEdit.Get(), d->mAcceptButton.Get()}) + " '" +
            d->mName.ToChar() + "' '" + d->mDescription.ToChar() + "' '" + d->mTerrainType.ToChar() + "' " + Running());
    }
    void TakeWindow() { d->mWindow = Window().As<ifaces::cIGZWin>(); }
    void TakeAll()
    {
        TakeWindow();
        d->mNameEdit = name.As<cIGZWinTextEdit>();
        d->mDescriptionEdit = story.As<cIGZWinTextEdit>();
        d->mAcceptButton = accept.As<cIGZWinBtn>();
        difftest::AllocationCounter counter;
        d->mName.FromChar("the name before");
        d->mDescription.FromChar("the story before");
        d->mTerrainType.FromChar("Dirt");
        blocks += long(counter.Blocks());
    }
};

using Prepare = std::function<void(NameScene &)>;
void AsItIs(NameScene &) {}

DIFF_TEST(NhoodName_Lifetime, 0x7d1598) // and 0x7d17aa, 0x7d1877
{
    HoodStands stands;
    Both<NameScene>(ctx, "constructed", [&](NameScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0xc), side, Dialog::kOriginalFilterVTable)));
    });
    DestroyedEitherWay<NameScene>(ctx, 0x7d17aa, CodeRef(&DestroyOurs<Dialog>), kDeletingDestructor,
                                  [](NameScene &s) { s.TakeAll(); });
}

DIFF_TEST(NhoodName_Interfaces, 0x7d1877) { SameInterfaces<NameScene>(ctx, {0, 8, 0xc}, Dialog::kIID); }

DIFF_TEST(NhoodName_Init, 0x7d2197)
{
    SameInit<NameScene>(ctx, [](NameScene &s, void **out) { return s.Call<bool>(kInit, out); });
}

DIFF_TEST(NhoodName_FillWindow, 0x7d391a) // and 0x7d4056
{
    HoodStands stands;
    const auto fill = [&](const std::string &what, const Prepare &prepare, bool withWindow = true) {
        Both<NameScene>(ctx, what, [&](NameScene &s) {
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("OnGenMessage5", kOnGenMessage5, withWindow ? s.Window().get() : nullptr, &message);
            s.Dump("filled");
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.Window().get(), &message);
        });
    };
    fill("everything", AsItIs);
    fill("again", [](NameScene &s) { s.TakeAll(); });
    fill("no name", [](NameScene &s) { s.Remove(s.Window(), s.name); });
    fill("no story", [](NameScene &s) { s.Remove(s.Window(), s.story); });
    fill("no button", [](NameScene &s) { s.Remove(s.Window(), s.accept); });
    fill("no window", [](NameScene &s) { s.TakeAll(); }, false);
}

DIFF_TEST(NhoodName_Messages, 0x7d1b9c)
{
    HoodStands stands;
    const auto send = [&](const std::string &what, uint32_t id, uint32_t param1, uint32_t param2,
                          const Prepare &prepare = AsItIs) {
        Both<NameScene>(ctx, what, [&](NameScene &s) {
            s.TakeAll();
            prepare(s);
            WindowMessage message = Message(id, param1, param2);
            s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.Window().get(), &message);
        });
    };
    // The focus.
    for (const bool select : {false, true}) {
        const auto set = [select](NameScene &s) { s.d->mSelectName = select; };
        send("focus " + N(select), WindowMessage::kFocusGained, 0, 0, set);
        send("focus without a name " + N(select), WindowMessage::kFocusGained, 0, 0, [&](NameScene &s) {
            set(s);
            s.d->mNameEdit = nullptr;
        });
    }
    // The texts' messages.
    for (const uint32_t key : {0xdu, 0xcu, 0x1bu, 0u}) send("key " + Hex(key) + " in a text", kEditKey, 4, key);
    for (const uint32_t id : {kTextChanged, kEditFocusLost}) {
        for (const int which : {0, 1, 2}) {
            for (const int missing : {0, 1, 2, 3, 4}) {
                Both<NameScene>(ctx, Hex(id) + " of " + N(which) + " without " + N(missing), [&](NameScene &s) {
                    s.TakeAll();
                    if (missing == 1) s.name.text.clear();
                    if (missing == 2) s.story.text.clear();
                    if (missing == 3) s.d->mAcceptButton = nullptr;
                    if (missing == 4) s.d->mNameEdit = nullptr, s.d->mDescriptionEdit = nullptr;
                    WindowMessage message = Message(id, which == 0 ? U(s.name.get()) : which == 1 ? U(s.story.get()) : 0u);
                    s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.Window().get(), &message);
                });
            }
        }
    }
    send("a command", WindowMessage::kCommand, nhood_preview::kCommandButtonClick, Dialog::kCancelButton);
    send("a key", WindowMessage::kKeyChar, 0x1b, 0);
}

DIFF_TEST(NhoodName_KeysBefore, 0x7d1b9c)
{
    HoodStands stands;
    const auto press = [&](const std::string &what, uint32_t key, const Prepare &prepare, bool inName = true,
                           uint32_t id = WindowMessage::kKeyDown) {
        Both<NameScene>(ctx, what + " " + Hex(key), [&](NameScene &s) {
            s.TakeAll();
            prepare(s);
            WindowMessage child = Message(id, key);
            WindowMessage message = Message(kBeforeChild, U((inName ? s.name : s.story).window.get()), 0, U(&child));
            s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.Window().get(), &message);
        });
    };
    for (const uint32_t key : {0x1bu, 0xdu, 0x9u, 0x8u, 0xau, 0u}) {
        press("in the name", key, AsItIs);
        press("in the story", key, AsItIs, false);
        press("a character", key, AsItIs, true, WindowMessage::kKeyChar);
    }
    press("a disabled button", 0xd, [](NameScene &s) { s.accept.window.flags = 1; });
    press("no such button", 0xd, [](NameScene &s) { s.Remove(s.Window(), s.accept); });
    press("a bad name", 0x9, [](NameScene &s) { s.nameIsValid = false; });
    press("no story", 0x9, [](NameScene &s) { s.d->mDescriptionEdit = nullptr; });
    press("no window manager", 0x9, [](NameScene &s) { s.NoWindowManager(); });
}

DIFF_TEST(NhoodName_Buttons, 0x7d3a78) // and 0x5d6cc9 in our table
{
    HoodStands stands;
    const auto click = [&](const std::string &what, uint32_t button, const Prepare &prepare, bool withWindow = true) {
        Both<NameScene>(ctx, what, [&](NameScene &s) {
            s.TakeAll();
            prepare(s);
            WindowMessage message = Message(WindowMessage::kCommand, nhood_preview::kCommandButtonClick, button);
            void *const window = withWindow ? s.Window().get() : nullptr;
            s.CallBool("OnButtonClick", kOnButtonClick, window, &message);
            s.Dump("clicked");
            s.CallBool("OnCommand", kOnCommand, window, &message);
            message.param1 ^= 1;
            s.CallBool("another command", kOnCommand, window, &message);
            Log("the manager is at neighbourhood " + N(int32_t(s.next))); // the search goes on after a match
        });
    };
    for (const uint32_t button : {9u, 10u, 11u, 12u, 13u, 14u, 0xc1u, 0xc2u, 0xc3u, 0xc4u, 0u}) {
        click("button " + Hex(button), button, AsItIs);
        click("button " + Hex(button) + " without a window", button, AsItIs, false);
    }
    constexpr uint32_t kAccept = Dialog::kAcceptButton;
    click("no name given", kAccept, [](NameScene &s) { s.name.text.clear(); });
    click("no name edit", kAccept, [](NameScene &s) { s.d->mNameEdit = nullptr; });
    click("a bad name", kAccept, [](NameScene &s) { s.nameIsValid = false; });
    for (const char *taken : {"The old", "The older", "The old ", "the old"}) {
        click(std::string("called '") + taken + "'", kAccept, [&](NameScene &s) { s.name.text = taken; });
        click(std::string("called '") + taken + "' without a toolbar", kAccept, [&](NameScene &s) {
            s.name.text = taken;
            s.cells.Set(kCellToolbar, 0u);
        });
        click(std::string("called '") + taken + "' without a button", kAccept, [&](NameScene &s) {
            s.name.text = taken;
            s.d->mAcceptButton = nullptr;
        });
    }
    click("no neighbourhoods", kAccept, [](NameScene &s) { s.saved.clear(); });
    click("no neighbourhood manager", kAccept, [](NameScene &s) { s.hasHoodManager = false; });
}

DIFF_TEST(NhoodName_FilterMessage, 0x7d1899)
{
    HoodStands stands;
    for (const uint32_t id : {uint32_t(WindowMessage::kMouseDown), uint32_t(WindowMessage::kMouseDown) + 1, 0u}) {
        for (const int focus : {0, 1, 2}) {
            for (const int prompted : {0, 1, 2}) {
                for (const int missing : {0, 1, 2}) {
                    const std::string what = "message " + Hex(id) + " focus " + N(focus) + " prompts " + N(prompted) + " without " +
                                             N(missing);
                    Both<NameScene>(ctx, what, [&](NameScene &s) {
                        s.TakeAll();
                        s.focus = focus == 0 ? 0u : U((focus == 1 ? s.name : s.story).window.get());
                        if (prompted == 1) s.name.text = kNamePrompt, s.story.text = kDescriptionPrompt;
                        if (prompted == 2) s.name.text = kDescriptionPrompt, s.story.text = kNamePrompt;
                        if (missing == 1) s.d->mNameEdit = nullptr;
                        if (missing == 2) s.d->mDescriptionEdit = nullptr;
                        WindowMessage message = Message(id, 3, 4);
                        s.CallBool("FilterMessage", kFilterMessage, s.name.window.get(), &message);
                    });
                }
            }
        }
    }
}

DIFF_TEST(NhoodName_Commit, 0x7d3156) // and 0x7d317d
{
    HoodStands stands;
    for (const bool there : {true, false}) {
        for (const char *text : {"", "short", kLongText}) {
            Both<NameScene>(ctx, "commit '" + std::string(text) + "' " + N(there), [&](NameScene &s) {
                s.TakeAll();
                s.name.text = s.story.text = text;
                if (!there) s.d->mNameEdit = nullptr, s.d->mDescriptionEdit = nullptr;
                s.CallVoid("CommitDescription", kCommitDescription);
                s.Dump("half");
                s.CallVoid("CommitName", kCommitName);
            });
        }
    }
}

DIFF_TEST(NhoodName_ValidateName, 0x7d3484)
{
    HoodStands stands;
    for (const bool valid : {true, false}) {
        for (const int missing : {0, 1, 2, 3}) {
            Both<NameScene>(ctx, "valid " + N(valid) + " without " + N(missing), [&](NameScene &s) {
                s.TakeAll();
                s.nameIsValid = valid;
                if (missing == 1) s.cells.Set(kCellToolbar, 0u);
                if (missing == 2) s.Remove(s.Window(), s.accept);
                if (missing == 3) s.accept.window.flags = 0;
                s.CallBool("ValidateName", kValidateName);
            });
        }
    }
}

DIFF_TEST(NhoodName_ChooseTerrainType, 0x7d2376)
{
    HoodStands stands;
    for (const char *file :
         {"Alpinloch.sc4", "Arbordale.sc4", "Abordale.sc4", "BrineyFjord.sc4", "CrystalSprings.sc4", "Driftwood.sc4",
          "IslaSegundo.sc4", "Pleasantview.sc4", "Veronaville.sc4", "Aridia.sc4", "OasisValley.sc4", "ViperCanyon.sc4",
          "Sedona.sc4", "Strangetown.sc4", "sEDONA.SC4", "driftWOOD.sc4", "arborDALE.sc4", "aborDALE.sc4", "Sedona", "",
          "Desert", "Mine.sc4"}) {
        Both<NameScene>(ctx, std::string("terrain '") + file + "'", [&](NameScene &s) {
            s.TakeAll();
            const cRZString name(file);
            s.CallBool("ChooseTerrainType", kChooseTerrainType, &name);
        });
    }
}

DIFF_TEST(NhoodName_Run, 0x7d2d7c)
{
    HoodStands stands;
    const auto run = [&](const std::string &what, const Prepare &prepare, const char *file = "Mine.sc4") {
        Both<NameScene>(ctx, what, [&](NameScene &s) {
            s.TakeAll();
            s.modalAnswer = 0x1234;
            prepare(s);
            const cRZString name(file);
            Log("Run = " + Hex(s.Call<uint32_t>(kRun, &name)));
        });
    };
    run("runs", AsItIs);
    run("a desert", AsItIs, "Sedona.sc4");
    run("a temperate one", AsItIs, "Driftwood.sc4");
    run("no name", [](NameScene &s) { s.d->mNameEdit = nullptr; });
    run("no story", [](NameScene &s) { s.d->mDescriptionEdit = nullptr; });
    run("no button", [](NameScene &s) { s.d->mAcceptButton = nullptr; });
    run("moved", [](NameScene &s) { s.Window().Size(200, 101); });
    run("inside itself", [](NameScene &s) {
        s.modal = [&s] {
            s.modal = [] {};
            const cRZString name("Sedona.sc4");
            Log("inside = " + Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 4, &name)));
            Log("then " + s.Running());
        };
    });
    run("no window", [](NameScene &s) { s.d->mWindow = nullptr; });
    run("no window manager", [](NameScene &s) { s.NoWindowManager(); });
    run("no main window", [](NameScene &s) { s.hasMainWindow = false; });
}

DIFF_TEST(NhoodName_Center, 0x7d25b8)
{
    SameCenter<NameScene>(ctx, kCenter, [](NameScene &s, bool running) { s.d->mRunning = running; }, false);
}

DIFF_TEST(NhoodName_Getters, 0x7d1f7a) // and 0x7d1f4f, 0x7d1f8e
{
    HoodStands stands;
    for (const bool filled : {false, true}) {
        Both<NameScene>(ctx, "getters " + N(filled), [&](NameScene &s) {
            if (filled) s.TakeAll();
            AskText(s, "GetName", kGetName);
            AskText(s, "GetDescription", kGetDescription);
            AskText(s, "GetTerrainType", kGetTerrainType);
            Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(8), 8)));
        });
    }
}

} // namespace nhood_name_test
