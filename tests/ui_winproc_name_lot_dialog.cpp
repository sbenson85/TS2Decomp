// Differential tests for cTSWinProcNameLotDialog (lane 261225zz; src/ui/cTSWinProcNameLotDialog.h), the dialog that renames a
// lot, and for the three functions about a lot's name beside it. tests/ui_sim_dialog_fx.h says how a case runs.
//
// Getters without an effect are not compared, neither how often nor in which order they are asked.
//
// Narrowings:
// - 0x7b1833 leaves the byte at +0x11 as its memory was, and 0x7b1d2c clears it before the edit can tell the dialog
//   anything: it is set to the same on both sides before a case.
//
// Preconditions:
// - 0x7b1eb3 is given a window: 0x7b1eeb reads through it unchecked.
// - 0x7b1c7d finds the message server: 0x7b1d03 reads through it unchecked.
// - 0x7b217d finds the message server when it closes the dialog: 0x7b2213 and 0x7b22bf read through it unchecked.

#include "ui_winproc_lot_info_dialog_fx.h"

#include "game/game.h"
#include "rz/RZTextConvert.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcNameLotDialog.h"

namespace name_lot_dialog_test {

using lotinfo::ButtonControl;
using lotinfo::EditControl;
using lotinfo::OneIn;
using lotinfo::Wanted;
using namespace nhoodlot;
using Dialog = cTSWinProcNameLotDialog;
using A = cTSWinProcNameLotDialogAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNameLotDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcNameLotDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x7b1c30, 0, 0, Code(&A::QueryInterface)};
const Entry kDoWinProcMessage{0x7b1925, 0, 3, Code(&A::DoWinProcMessage)};
const Entry kDeletingDestructor{0x7b1906, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x7b1eb3, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x7b2451, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x5d6cc9, 0, 13, nullptr}; // folded with other classes': through the vtable only
const Entry kOnButtonClick{0x7b217d, 0, 25, Code(&A::OnButtonClick)};
const Entry kCreate{0x7b1b1e, 8, 3, Code(&A::Create)};
const Entry kSetLotName{0x7b1c75, 8, 4, nullptr}; // folded
const Entry kShowModal{0x7b1c7d, 8, 5, Code(&A::ShowModal)};
const Entry kGetLotName{0x7b1c1e, 8, 6, Code(&A::GetLotName)};

struct NameScene : LotScene {
    Dialog *d = nullptr;
    // fakes: cITSUIServiceManager, cITSUICommandManager, cITSUICommandTargetWindow, cITSUICommandTarget, cITSLotInfo
    Thing uiServices{"uiServices"}, commandManager{"commandManager"}, commands{"commands"}, target{"target"}, otherLot{"otherLot"};
    EditControl edit{"edit", Dialog::kNameEdit};
    ButtonControl ok{"ok", Dialog::kOkButton};
    bool hasCommands = true, takesWindow = true, hasTarget = true, hasCommandManager = true, okEnabled = true;
    uint32_t maxGlyphs = 25;
    std::string takenName = "Taken";

    NameScene(difftest::Context &context, int whichSide, bool directRoute) : LotScene(context, whichSide, directRoute)
    {
        for (Thing *t : {&uiServices, &commandManager, &commands, &target, &otherLot, static_cast<Thing *>(&edit),
                         static_cast<Thing *>(&edit.window), static_cast<Thing *>(&ok), static_cast<Thing *>(&ok.window)})
            Know(*t);
        services[{cTSUIServiceManager::kServiceId, cITSUIServiceManager::kIid}] = &uiServices;
        uiServices.Answer(6, [this] { return hasCommandManager ? U(commandManager.get()) : 0u; });
        commandManager.Say(4, "RegisterTarget", "p");
        commandManager.Say(5, "UnregisterTarget", "p");
        com.Do(3, 3, [this](const uint32_t *a) {
            Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (!hasCommands) return Al(false);
            commands.HandOut(a[2]);
            return Al(true);
        });
        commands.Answer(3, [this] { return hasTarget ? U(target.get()) : 0u; });
        commands.Do(4, 2, [this](const uint32_t *a) {
            Log("commands.SetWindow(" + Tag(a[0]) + "," + N((a[1] & 0xff) != 0) + ")");
            return Al(takesWindow);
        });
        target.Say(8, "SetName", "s");
        // The descriptions are sentences of our own (DEVIATION(prose)): that there is one. The names are compared.
        target.Do(10, 1, [this](const uint32_t *a) {
            Log(std::string("target.SetDescription(") + (std::string(Text(a[0])).empty() ? "none" : "text") + ")");
            return Al(true);
        });
        target.Do(11, 5, [this](const uint32_t *a) {
            Log("target.CreateCommand(" + Hex(a[0]) + "," + Hex(a[1]) + "," + Tag(a[2]) + ",'" + Text(a[3]) + "'," +
                (std::string(Text(a[4])).empty() ? "none" : "text") + ")");
            return Al(true);
        });
        edit.Answer(34, [this] { return maxGlyphs; });
        edit.Say(35, "SetMaxGlyphs", "d");
        edit.Do(50, 2, [this](const uint32_t *a) { // with what the dialog says meanwhile
            edit.text = Text(a[0]);
            Log("edit.SetText('" + edit.text + "'," + N((a[1] & 0xff) != 0) + ") " + Running());
            return 1u;
        });
        ok.window.Answer(88, [this] { return Al(okEnabled); });
        toolbar.Say(82, "ShowDialog", "ssxxp");
        neighborhood.Do(56, 1, [this](const uint32_t *a) { return takenName == Text(a[0]) ? U(otherLot.get()) : 0u; });
        window.parts[{Dialog::kNameEdit, cIGZWinTextEdit::kIID}] = &edit;
        window.parts[{Dialog::kOkButton, cIGZWinBtn::kIID}] = &ok;
    }
    void Make()
    {
        Build(Dialog::kSize, 0x7b1833, cTSWinProcNameLotDialog_Constructor, "dialog", {8});
        d = static_cast<Dialog *>(static_cast<cRZWinProc4 *>(object));
        d->mNameRestored = false;
    }
    void SetName(const char *name)
    {
        const cRZString text(name);
        difftest::AllocationCounter counter;
        cc_test::CallSlot<void>(Face(8), kSetLotName.slot, static_cast<const cIGZString *>(&text));
        blocks += long(counter.Blocks());
    }
    void MakeLoaded(const char *name)
    {
        Make();
        WindowMessage created{};
        CallBool("comes", kOnGenMessage5, window.As<ifaces::cIGZWin>(), &created);
        SetName(name);
    }
    std::string Running() override { return "showing " + N(d->mShowing) + " restored " + N(d->mNameRestored); }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window " + Tag(d->mWindow) + " " + Running() + " name '" + d->mLotName.ToChar() + "' max " + N(int32_t(d->mMaxLength)) +
            " ok " + Tag(d->mOkBtn.Get()) + " edit " + Tag(d->mNameEdit.Get()) + " target " + Tag(d->mCommandTarget.Get()));
        if (side == 0) Wanted::Look();
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
};

// What the window may lack.
void MixWorld(NameScene &s, std::mt19937 &rng)
{
    if (OneIn(rng, 10)) s.window.parts.erase({Dialog::kNameEdit, cIGZWinTextEdit::kIID});
    if (OneIn(rng, 10)) s.window.parts.erase({Dialog::kOkButton, cIGZWinBtn::kIID});
    s.hasCommands = !OneIn(rng, 8);
    s.takesWindow = !OneIn(rng, 8);
    s.hasTarget = !OneIn(rng, 8);
    s.hasCommandManager = !OneIn(rng, 8);
    if (OneIn(rng, 8)) s.services.erase({cTSUIServiceManager::kServiceId, cITSUIServiceManager::kIid});
    s.maxGlyphs = rng() % 60;
    s.okEnabled = !OneIn(rng, 3);
}

const char *const kNames[] = {"",           "   ",       " House ",  "House",   "Taken",     "Taken",      "a[b",      "a]b",
                              "x;y",        "a/b",       "a\\b",     "what?",   "a:b",       "a*b",        "\"quoted\"", "<a>",
                              "a|b",        "Caf\xc3\xa9", "\xe6\x97\xa5\xe6\x9c\xac",        "1 Long Street, with a long name",
                              "\t",         "a\tb"};
const char *SomeName(std::mt19937 &rng) { return kNames[rng() % std::size(kNames)]; }

DIFF_TEST(NameLotDialog_Constructor, 0x7b1833)
{
    LotStands stands;
    Both<NameScene>(ctx, "made", [](NameScene &s) { s.Make(); });
}

// Covers 0x7b188e
// Covers 0x7b1906
DIFF_TEST(NameLotDialog_Destructors, 0x7b188e)
{
    LotStands stands;
    DestroyedEitherWay<NameScene>(ctx, 0x7b188e, cTSWinProcNameLotDialog_Destructor, kDeletingDestructor,
                                  [](NameScene &s) { s.Make(); });
    DestroyedEitherWay<NameScene>(ctx, 0x7b188e, cTSWinProcNameLotDialog_Destructor, kDeletingDestructor, [](NameScene &s) {
        s.MakeLoaded("a name longer than a string holds in itself");
        gLog.clear();
    });
}

DIFF_TEST(NameLotDialog_QueryInterface, 0x7b1c30)
{
    LotStands stands;
    Both<NameScene>(ctx, "interfaces", [](NameScene &s) {
        s.Make();
        for (const uint32_t iid : {0xcd0e71acu, 0x22e85d8eu, 1u, 0u, 0xffffffffu, 0xcd0e71adu, 0xaca3a85eu}) {
            void *found = nullptr;
            s.CallBool("query", kQueryInterface, iid, &found);
            Log(Hex(iid) + ": " + Tag(found));
        }
        s.CallBool("nowhere", kQueryInterface, 0xcd0e71acu, static_cast<void **>(nullptr));
    });
}

DIFF_TEST(NameLotDialog_OnGenMessage5, 0x7b1eb3)
{
    LotStands stands;
    const Wanted wanted(ctx, {"target.CreateCommand(", "commands.SetWindow(window,0)", "edit.SetFlagBits(", "target null", "edit null"});
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Both<NameScene>(ctx, "window comes, seed " + N(int32_t(seed)), [seed](NameScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            s.MakeLoaded(SomeName(rng));
            s.Dump("came");
            WindowMessage created{};
            if (OneIn(rng, 4)) s.CallBool("comes again", kOnGenMessage5, s.window.As<ifaces::cIGZWin>(), &created);
        });
    }
}

DIFF_TEST(NameLotDialog_OnGenMessage6, 0x7b2451)
{
    LotStands stands;
    const Wanted wanted(ctx, {"commandManager.UnregisterTarget(target)", "gone: window null"});
    for (const uint32_t seed : fuzz::Seeds(40)) {
        Both<NameScene>(ctx, "window goes, seed " + N(int32_t(seed)), [seed](NameScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            s.MakeLoaded(SomeName(rng));
            WindowMessage gone{};
            gLogRefs = true;
            s.CallBool("goes", kOnGenMessage6, s.window.As<ifaces::cIGZWin>(), &gone);
            gLogRefs = false;
            s.Dump("gone");
        });
    }
}

// Keys and typing, one message after another. Covers the folded OnCommand (0x5d6cc9) too.
DIFF_TEST(NameLotDialog_Messages, 0x7b1925)
{
    using Edit = cGZWinTextEdit;
    LotStands stands;
    const Wanted wanted(ctx, {"ok.win.SetFlag(0x2,true)", "ok.win.SetFlag(0x2,false)", "EndModal(window,0x0)", "EndModal(window,0x1)",
                              "edit.SetText(", "toolbar.ShowDialog(", "post 0x2dfbac2b 1:0x0"});
    static const uint32_t kIds[] = {Edit::kNotifyTextChanged, Edit::kNotifyTextChanged, Edit::kNotifyTextChanged, Edit::kNotifyKey,
                                    Edit::kNotifyKey, WindowMessage::kKeyDown, WindowMessage::kKeyDown, Edit::kNotifyFocusGained,
                                    Edit::kNotifyFocusLost, Edit::kNotifyMouseDown, WindowMessage::kCommand, WindowMessage::kKeyUp,
                                    WindowMessage::kTick, 0x9b1552db};
    static const uint32_t kKeys[] = {9, 0xd, 0x1b, 0x41, 0};
    for (const uint32_t seed : fuzz::Seeds(300)) {
        Both<NameScene>(ctx, "messages, seed " + N(int32_t(seed)), [seed](NameScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            s.MakeLoaded(SomeName(rng));
            for (int i = 0; i < 4; ++i) {
                s.edit.text = SomeName(rng);
                WindowMessage message = Message(kIds[rng() % std::size(kIds)], kKeys[rng() % 5], kKeys[rng() % 5], rng());
                if (message.id == WindowMessage::kCommand) {
                    message.param1 = OneIn(rng, 4) ? 0x287259f7 : nhood_preview::kCommandButtonClick;
                    message.param2 = 0xa000 + int32_t(rng() % 3);
                }
                Log("message " + Hex(message.id) + " " + Hex(message.param1) + " " + Hex(message.param2) + " '" + s.edit.text + "'");
                s.CallBool("told", kDoWinProcMessage, s.window.As<ifaces::cIGZWin>(), &message);
                s.Dump("then");
            }
        });
    }
}

DIFF_TEST(NameLotDialog_OnButtonClick, 0x7b217d)
{
    LotStands stands;
    const Wanted wanted(ctx, {"toolbar.ShowDialog('text 0x82/0x8/0x7f3a262a/0x2026960b','text 0x82/0x9/0x7f3a262a/0x2026960b',0x0,0x0,null)",
                              "EndModal(window,0x1)", "post 0x2dfbac2b 1:0x0"});
    for (const uint32_t seed : fuzz::Seeds(120)) {
        Both<NameScene>(ctx, "clicked, seed " + N(int32_t(seed)), [seed](NameScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            s.hasNeighborhood = !OneIn(rng, 5);
            if (OneIn(rng, 5)) s.cells.Set(kCellToolbar, nullptr);
            const char *const name = SomeName(rng);
            s.MakeLoaded(OneIn(rng, 4) ? "Taken" : name);
            s.edit.text = OneIn(rng, 3) ? "Taken" : SomeName(rng);
            for (const uint32_t button : {Dialog::kOkButton, Dialog::kCancelButton, 0xa002u, 0u}) {
                WindowMessage message = nhood_preview::ButtonClick(button);
                s.CallBool("clicked", kOnButtonClick, s.window.As<ifaces::cIGZWin>(), &message);
                s.CallBool("no window", kOnButtonClick, static_cast<ifaces::cIGZWin *>(nullptr), &message);
                s.CallSlotBool("command", kOnCommand, s.window.As<ifaces::cIGZWin>(), &message);
                message.param1 = 7;
                s.CallSlotBool("another command", kOnCommand, s.window.As<ifaces::cIGZWin>(), &message);
            }
        });
    }
}

// As the game's LoadUIScript, whose window tells the dialog that it is there when the host takes the dialog.
DIFF_TEST(NameLotDialog_Create, 0x7b1b1e)
{
    LotStands stands;
    for (int kind = 0; kind < 7; ++kind) {
        Both<NameScene>(ctx, "loaded " + N(kind), [kind](NameScene &s) {
            s.scriptLoads = kind != 1;
            s.scriptHasSet = kind != 2;
            s.scriptHasWindow = kind != 3;
            if (kind == 4) s.window.faces.clear();
            s.hostAnswer = kind != 5;
            if (kind != 6) s.window.parent = &s.oldParent;
            s.Make();
            cIGZScriptableControlSet *controls = nullptr;
            s.CallBool("create", kCreate, &controls);
            Log("controls " + Tag(controls));
            s.CallBool("nowhere", kCreate, static_cast<cIGZScriptableControlSet **>(nullptr));
        });
    }
}

DIFF_TEST(NameLotDialog_ShowModal, 0x7b1c7d)
{
    LotStands stands;
    const Wanted wanted(ctx, {"DoModal(window) showing 1", "commandManager.RegisterTarget(target)", "commandManager.UnregisterTarget(target)",
                              "edit.ScrollToTop()", "shows = true", "again while it runs = 0", "shows = false"});
    for (const uint32_t seed : fuzz::Seeds(120)) {
        Both<NameScene>(ctx, "shown, seed " + N(int32_t(seed)), [seed](NameScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            s.hasMainWindow = !OneIn(rng, 8);
            s.mainWindow.area = {0, 0, int32_t(rng() % 500 + 200), int32_t(rng() % 500 + 200)};
            s.window.Size(int32_t(rng() % 400), int32_t(rng() % 400));
            s.modalAnswer = OneIn(rng, 2) ? 0 : 1 + rng() % 3;
            if (OneIn(rng, 8)) s.services.erase({0xa417445e, 0x5a4});
            if (OneIn(rng, 10)) s.Make();
            else s.MakeLoaded(SomeName(rng));
            if (OneIn(rng, 4)) s.d->mNameRestored = true;
            const bool twice = OneIn(rng, 4);
            s.whileModal = [&s, twice] {
                WindowMessage focus = Message(cGZWinTextEdit::kNotifyFocusGained);
                s.CallVirtual("focus", kDoWinProcMessage, s.window.As<ifaces::cIGZWin>(), &focus);
                if (twice) s.CallVirtual("again while it runs", kShowModal);
                Log(s.Running());
            };
            s.CallBool("shows", kShowModal);
            s.CallBool("shows", kShowModal);
            Log(s.Running());
        });
    }
}

// Covers 0x7b1c75
DIFF_TEST(NameLotDialog_LotNames, 0x7b1c1e)
{
    LotStands stands;
    for (const char *const name : kNames) {
        Both<NameScene>(ctx, std::string("names ") + name, [name](NameScene &s) {
            s.Make();
            cRZString got("before, with room enough for each of the names"); // so the call allocates nothing
            s.CallVoid("gets without an edit", kGetLotName, static_cast<cIGZString *>(&got));
            Log(std::string("got '") + got.ToChar() + "'");
            WindowMessage created{};
            s.Call<bool>(kOnGenMessage5, s.window.As<ifaces::cIGZWin>(), &created);
            s.edit.text = name;
            s.CallVoid("gets", kGetLotName, static_cast<cIGZString *>(&got));
            Log(std::string("got '") + got.ToChar() + "'");
            s.SetName(name);
            s.SetName("another");
            s.Dump("set");
            s.SetName(name);
        });
    }
}

// ---- lot_name -------------------------------------------------------------------------------------------------------

// The system code page global is preset: the original would call the GetACP import.
struct SystemCodePage {
    int32_t *global = GameAddress<int32_t>(0xff23a4);
    int32_t saved = *global;
    ~SystemCodePage() { *global = saved; }
};

DIFF_TEST(LotName_CountCharacters, 0x1b06e5)
{
    using Fn = uint32_t(__cdecl *)(const char *, uint32_t, int32_t);
    const auto original = ctx.Original<Fn>(0x1b06e5);
    SystemCodePage page;
    static const int32_t kEncodings[] = {0, 8, 8, 16, -1, -2, 932, 936, 949, 950, 1252, 437, 12345, 3, -3};
    static const int32_t kSystemPages[] = {1252, 932, 936, 949, 950, 1251};
    std::mt19937 rng(17);
    uint64_t shorter = 0;
    for (int i = 0; i < 20000; ++i) {
        // One byte more than the length: a lead byte at the end takes the byte after it (0x1b0761), and nothing reads it.
        char text[17];
        for (char &c : text) c = static_cast<char>(OneIn(rng, 2) ? rng() % 0x80 : 0x80 + rng() % 0x80);
        const uint32_t length = rng() % 17;
        const int32_t encoding = kEncodings[rng() % std::size(kEncodings)];
        *page.global = kSystemPages[rng() % std::size(kSystemPages)];
        ++ctx.cases;
        const uint32_t a = original(text, length, encoding), b = lot_name::CountCharacters(text, length, encoding);
        shorter += a < length;
        if (a != b) ctx.Fail("%u bytes in %d (system %d): %u / %u", length, encoding, *page.global, a, b);
    }
    fuzz::RequireOccurred(ctx, "fewer characters than bytes", shorter, 1000);
}

// Covers 0x7b1be0
DIFF_TEST(LotName_Characters, 0x1c22dd)
{
    using FileFn = uint32_t(__cdecl *)(uint32_t, uint32_t);
    using LotFn = uint32_t(__cdecl *)(uint32_t);
    const auto fileCharacter = ctx.Original<FileFn>(0x1c22dd);
    const auto lotCharacter = ctx.Original<LotFn>(0x7b1be0);
    uint32_t refused = 0;
    for (uint32_t c = 0; c < 0x20000; ++c) {
        ctx.cases += 2;
        const bool file = (fileCharacter(c, c & 1) & 0xff) != 0, lot = (lotCharacter(c) & 0xff) != 0;
        refused += !lot;
        if (file != lot_name::IsFileNameCharacter(c, 0)) ctx.Fail("a file's name, character %x: %u", c, file);
        if (lot != lot_name::IsLotNameCharacter(c)) ctx.Fail("a lot's name, character %x: %u", c, lot);
    }
    fuzz::RequireOccurred(ctx, "characters refused", refused, 12);
}

} // namespace name_lot_dialog_test
