// Differential tests for the dialog in which the player picks several objects (docs/subsystems/ui-game.md, "Object
// dialogs"):
//   - cTSWinProcMultiObjectSelectDialog (0x14c bytes, vtables 0xdefe68, +8 0xdefefc, +0xc 0xdeff10)
//   - cTSUIMultiObjectSelectEntryObject (0x3c bytes, 0xdeff84, +8 0xdeffa0), an object it offers
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table with
// the hook rows in it (tests/ui_object_dialogs_fx.h). The slots whose bodies the original folds with other classes'
// (0x6f6b44, 0x6f6feb, 0x6dae25, 0x6f6dd0, 0x6f6de0, 0x6f7410, 0x1f9910 and the short getters and setters) have no hook;
// the scenarios reach them through the tables like the rest. The functions that are no slots run through their hook rows.
// The list boxes tell the dialog when their selection changes and sort with the comparators they are given.
//
// Narrowings: where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - 0x6f6330 (the constructor) leaves mRowHeight, mListIndex, mMaxValue, mHasChosenList and mShowValues unset, ours
//     clears them; compared once something set them. Of the fields around them it stores mTooLargeColor at 0x6f63d8 and
//     mState at 0x6f6422.
//   - 0x6f6877 (GatherEntries) takes its own vector of entries for a list the script does not give (0x6f693b, 0x6f6978) and
//     so reads through a null or a stale pointer (0x6f6a32, 0x6f6a55). Without one of the lists it runs for no object, or
//     for one over a buffer of zeros, for which both sides say "not chosen" and 0.
//   - 0x6f6877 uses the objects of the list unchecked (0x6f69ab); all of them are there.
//   - 0x6f7cb8 (OnGenMessage5) uses the fill bar, the bar's window and the value text unchecked (0x6f7f36, 0x6f7f42,
//     0x6f7f7b), 0x6f6ffa (OnBeforeModal) the value text when there is a value title (0x6f70e3), and 0x6f79b7
//     (UpdatePreview) the value text and the fill bar when there are values (0x6f7c09, 0x6f7c32); they are there then.
//   - 0x6f6cc8 (GetName): the original's magic static is marked as made (its guard, tested at 0x6f6ce2), because the
//     harness has none of the game's thread-local storage; that both sides then hand out one empty string is compared, not
//     its address.
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all of the slots
//     and helpers (0x6f79b7 asks a list for its selected row twice, at 0x6f79e0 and 0x6f7a0f). Their answers show in what
//     the code does.
//   - Bodies stood in on both sides, which have tests of their own: what tests/ui_vacation_dialogs_fx.h stands in, the
//     image function 0x743877 and the COM 0x1ae18d.
#include "ui_object_dialogs_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace objdlg;
using SelectDialog = cTSWinProcMultiObjectSelectDialog;
using EntryObject = cTSUIMultiObjectSelectEntryObject;
using EntryFace = cITSUIMultiObjectSelectEntryObject;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcMultiObjectSelectDialog+0", SelectDialog::kOriginalVTable, &SelectDialog::OwnVTable},
    {"cTSWinProcMultiObjectSelectDialog+8", SelectDialog::kOriginalFaceVTable, &SelectDialog::OwnFaceVTable},
    {"cTSWinProcMultiObjectSelectDialog+12", SelectDialog::kOriginalObjectDialogVTable, &SelectDialog::OwnObjectDialogVTable},
    {"cTSUIMultiObjectSelectEntryObject+0", EntryObject::kOriginalVTable, &EntryObject::OwnVTable},
    {"cTSUIMultiObjectSelectEntryObject+8", EntryObject::kOriginalFaceVTable, &EntryObject::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFaceOffset = 8, kObjectDialogOffset = 0xc;

// ---- the world: the dialog's window ----------------------------------------------------------------------------------

// A list box that names this dialog's comparator.
struct ObjectList : PhoneList {
    ObjectList(const std::string &label, uint32_t id) : PhoneList(label, id)
    {
        On<62, 3>([this](const uint32_t *a) {
            const bool byName = a[2] == U(GameAddress<void>(0x6f6eb1)) ||
                                a[2] == U(reinterpret_cast<const void *>(&SelectDialog::CompareRows));
            Log(name + ".AddSortCriterion(" + N(a[0]) + "," + N(a[1] & 0xff) + (byName ? ",CompareRows)" : ",another)"));
            difftest::NotCounted quiet;
            criteria.push_back({a[0], a[2], (a[1] & 0xff) != 0});
            return 0u;
        });
    }
};

struct ValueText : TextControl {
    uint32_t color = 0x123456;
    bool haveColor = true;
    ValueText(const std::string &label, uint32_t id) : TextControl(label, id)
    {
        On<8, 2>([this](const uint32_t *a) { return Log(name + ".SetColorRGB(" + N(a[0]) + "," + X(a[1]) + ")"), 1u; });
        On<11, 2>([this](const uint32_t *a) {
            if (a[0] != 0) Log("colour " + N(a[0]));
            if (!haveColor) return kFailed;
            Put(a[1], reinterpret_cast<const void *>(color));
            return 1u;
        });
    }
};

struct SelectWorld : ObjectWorld {
    static constexpr int16_t kOwnerId = 300;

    Button add{"add", SelectDialog::kAddButton}, remove{"remove", SelectDialog::kRemoveButton};
    ObjectList available{"available", SelectDialog::kAvailableList}, chosen{"chosen", SelectDialog::kChosenList};
    TextControl availableTitle{"availableTitle", SelectDialog::kAvailableTitle},
        chosenTitle{"chosenTitle", SelectDialog::kChosenTitle}, valueTitle{"valueTitle", SelectDialog::kValueTitle},
        message{"message", SelectDialog::kMessage};
    ValueText valueText{"valueText", SelectDialog::kValueText};
    Win barWindow{"barWindow", SelectDialog::kValueBar}, frameWindow{"frameWindow", SelectDialog::kPictureFrame};
    Bitmap mask{"mask", SelectDialog::kPictureMask}, preview{"preview", SelectDialog::kPicture};
    Buffer maskImage{"maskImage", 64, 72};
    Obj bar{"bar"}, barProc{"barProc"};
    Obj *barProcObj = &barProc;
    LotObject *owner;

    explicit SelectWorld(difftest::Context &ctx) : ObjectWorld(ctx)
    {
        for (Control *control : std::initializer_list<Control *>{&add, &remove, &available, &chosen, &availableTitle, &chosenTitle,
                                                                 &valueTitle, &message, &valueText})
            Place(*control);
        Place(barWindow);
        Place(frameWindow);
        PlaceIn(frameWindow, mask);
        PlaceIn(frameWindow, preview);
        mask.image = &maskImage;
        available.dialog = chosen.dialog = &dialog;
        scripts[SelectDialog::kScript] = &dialog;
        properties["kNumericValueOutOfRange"] = "(20,21,22)";

        bar.faces[cITSWinProcStepFillBar::kIid] = &bar;
        bar.GetObj<3>(barProcObj);
        bar.On<7, 1>([](const uint32_t *a) { return Log("bar.SetRange(" + N(a[0]) + ")"), 0u; });
        bar.On<8, 3>([](const uint32_t *a) {
            return Log("bar.SetValue(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + ")"), 0u;
        });
        bar.On<9, 1>([](const uint32_t *a) { return Log("bar.SetUpperLimit(" + N(a[0]) + ")"), 0u; });
        bar.On<12, 1>([](const uint32_t *a) { return Log("bar.SetUnidentified91(" + N(a[0] & 0xff) + ")"), 0u; });
        bar.On<25, 1>([](const uint32_t *a) { return Log("bar.SetStepCount(" + N(a[0]) + ")"), 0u; });
        barProc.On<6, 2>([](const uint32_t *a) { return Log("bar attached to " + NameOf(a[0])), 1u; });
        classes[cITSWinProcStepFillBar::kClassId] = [this] { return &bar; };

        // The objects, and the owner of the lists with their ids, which of them are chosen, and their values.
        struct {
            int16_t id;
            uint32_t guid;
            const char *name;
        } const kObjects[] = {{11, 0x1100, "lamp"},  {12, 0x1200, "Chair"}, {13, 0x1300, "bed"},
                              {14, 0x1400, "stove"}, {15, 0x1500, "Desk"},  {-16, 0x1600, "aquarium"}};
        for (const auto &object : kObjects) AddObject(object.id, object.guid, object.name);
        owner = &AddObject(kOwnerId, 0x9900, "the owner");
        SetLists({11, 12, 13, 14, 15, -16}, {0, 1, 0, 0, 256, 0}, {5, -3, 7, 70, 6, 0});
        arguments = {kOwnerId, 4, 1, 1, 7};

        watched.insert(watched.end(), {&bar, &barProc, &maskImage});
        gLog.clear();
    }
    void SetLists(std::initializer_list<int16_t> ids, std::initializer_list<int16_t> chosenOnes,
                  std::initializer_list<int16_t> values)
    {
        owner->SetList(4, ids);
        owner->SetList(5, chosenOnes);
        owner->SetList(6, values);
        difftest::NotCounted quiet;
        for (auto &list : owner->lists) list.second.reserve(32); // the answer fits without a new block
    }
};

using Tweak = std::function<void(SelectWorld &)>;
using Scenario = std::function<void(Subject<SelectDialog> &, SelectWorld &)>;
const Tweak kPlain = [](SelectWorld &) {};

void CompareSelect(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                   const Scenario &scenario)
{
    Compare<SelectDialog, SelectWorld>(ctx, what, expected, tweak, scenario);
}

// ---- what a scenario does ---------------------------------------------------------------------------------------------

DialogPrimitiveParameters MakeParameters(uint8_t flags = 0)
{
    DialogPrimitiveParameters p;
    std::memset(&p, 0xee, sizeof p); // what the dialog does not read
    p.mFirstLabel = 1;
    p.mSecondLabel = 2;
    p.mTitle = 3;
    p.mMessage = 4;
    p.mFlags = flags;
    return p;
}

void LogDialog(SelectDialog &d)
{
    Log("state " + N(d.mState) + (d.mShowing ? ", showing" : "") + ", script " + X(d.mScriptInstance) + ", target " +
        NameOf(U(d.mTarget)) + ", owner " + NameOf(U(d.mListOwner)));
    std::string line = "colours";
    for (uint32_t color : d.mColors.mText) line += " " + X(color);
    Log(line + " " + X(d.mColors.mSelectedRow) + " " + X(d.mValueColor) + " " + X(d.mTooLargeColor));
    Log(Names({d.mWindow.Get(), d.mAcceptBtn.Get(), d.mCancelBtn.Get(), d.mFont.Get(), d.mScrollbarContainer.Get(),
               d.mScrollbarArrows.Get(), d.mScrollbarThumb.Get(), d.mAddBtn.Get(), d.mRemoveBtn.Get(), d.mAvailableList.Get(),
               d.mChosenList.Get(), d.mAvailableTitle.Get(), d.mChosenTitle.Get(), d.mValueTitle.Get(), d.mValueText.Get(),
               d.mMessage.Get(), d.mValueBar.Get()}));
    for (const cRZString &text : d.mTexts) Log("text '" + text.mString + "'");
}
void LogRequest(SelectDialog &d)
{
    Log("request: list " + N(d.mListIndex) + ", most " + N(d.mMaxValue) + ", chosen " + N(d.mHasChosenList) + ", values " +
        N(d.mShowValues));
}
void LogEntry(const std::string &what, EntryFace *e)
{
    if (!e) return Log(what + ": none");
    Log(what + ": " + X(e->GetGuid()) + " " + N(e->GetObjectId()) + " '" + e->GetName()->ToChar() + "' " + N(e->GetValue()) +
        (e->IsChosen() ? " chosen" : ""));
}
void LogEntries(SelectDialog &d)
{
    for (const SelectDialog::EntryRef &entry : d.mEntries) LogEntry("entry", entry.Get());
    for (const auto &entry : d.mEntriesByGuid) LogEntry("by guid " + X(entry.first), entry.second.Get());
}
void LogLists(SelectWorld &world)
{
    world.available.LogRows();
    world.chosen.LogRows();
}

void Bind(Subject<SelectDialog> &dialog, SelectWorld &world, uint8_t flags = 0)
{
    const DialogPrimitiveParameters p = MakeParameters(flags);
    dialog.CallFace<void>(kObjectDialogOffset, 5, &world.target);
    dialog.CallFace<void>(kObjectDialogOffset, 6, &world.frame, &p);
}
void Attach(Subject<SelectDialog> &dialog, SelectWorld &)
{
    gDialog = dialog.get();
    Log("loaded " + N(dialog.Call<bool>(30)));
}
// Bound to its objects, attached to its window and filled in.
void OpenFilled(Subject<SelectDialog> &dialog, SelectWorld &world)
{
    Bind(dialog, world);
    Attach(dialog, world);
    Log("before modal " + N(dialog.Call<bool>(28)));
}
void Detach(Subject<SelectDialog> &dialog, SelectWorld &world)
{
    WindowMessage message{};
    gLogReleases = true;
    Log("detached " + N(dialog.Call<bool>(7, &world.dialog, &message)));
    gLogReleases = false;
}
void Send(Subject<SelectDialog> &dialog, SelectWorld &world, uint32_t command, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, command, id);
    Log("command " + X(command) + " " + X(id) + ": " + N(dialog.Call<bool>(13, &world.dialog, &message)));
}
void Click(Subject<SelectDialog> &dialog, SelectWorld &world, uint32_t id)
{
    Send(dialog, world, SelectDialog::kCommandButtonClick, id);
}
// The player selects a row of a list.
void Pick(Subject<SelectDialog> &dialog, SelectWorld &world, ListBox &list, int32_t row)
{
    list.selected = row;
    Send(dialog, world, SelectDialog::kCommandListSelection, list.window.id);
}

void FillReferences(SelectDialog &d, World &world)
{
    Fill(world, d.mWindow, "itsWindow");
    Fill(world, d.mAcceptBtn, "itsAccept");
    Fill(world, d.mCancelBtn, "itsCancel");
    Fill(world, d.mFont, "itsFont");
    Fill(world, d.mScrollbarContainer, "itsContainer");
    Fill(world, d.mScrollbarArrows, "itsArrows");
    Fill(world, d.mScrollbarThumb, "itsThumb");
    Fill(world, d.mAddBtn, "itsAdd");
    Fill(world, d.mRemoveBtn, "itsRemove");
    Fill(world, d.mAvailableList, "itsAvailable");
    Fill(world, d.mChosenList, "itsChosen");
    Fill(world, d.mAvailableTitle, "itsAvailableTitle");
    Fill(world, d.mChosenTitle, "itsChosenTitle");
    Fill(world, d.mValueTitle, "itsValueTitle");
    Fill(world, d.mValueText, "itsValueText");
    Fill(world, d.mMessage, "itsMessage");
    Fill(world, d.mValueBar, "itsBar");
    SelectDialog::EntryRef entry;
    for (const char *name : {"entryA", "entryB"}) {
        Fill(world, entry, name);
        d.mEntries.push_back(entry);
    }
    Fill(world, entry, "entryC");
    d.mEntriesByGuid.emplace(1u, entry);
    for (cRZString &text : d.mTexts) text.mString = "a text too long for the string's own buffer";
}
void LogNewSelectDialog(const SelectDialog &dialog)
{
    LogDialog(const_cast<SelectDialog &>(dialog));
    Log("entries " + N(static_cast<int32_t>(dialog.mEntries.size() + dialog.mEntriesByGuid.size() +
                                            dialog.mProperties.mProperties.size())));
}

void LogNewEntry(const EntryObject &entry) { LogEntry("new", &const_cast<EntryObject &>(entry)); }
void FillEntry(EntryObject &entry, World &) { entry.mName.mString = "a name too long for the string's own buffer"; }

} // namespace

// ---- cTSUIMultiObjectSelectEntryObject -------------------------------------------------------------------------------

DIFF_TEST(TSUIMultiObjectSelectEntryObject, 0x6f62b3) // and 0x6f645a, 0x6f66a0, 0x6f7350, 0x6f6846
{
    ObjectStands stands;
    CheckInterfaces<EntryObject>(ctx, "Entry", {EntryFace::kIid});
    CheckDeletingSlot<EntryObject>(ctx, "Entry", 3, FillEntry);
    CheckLifetime<EntryObject>(ctx, "Entry", FillEntry, LogNewEntry);
    Compare<EntryObject, ObjectWorld>(ctx, "entry fields", "Desk", [](ObjectWorld &) {}, [](Subject<EntryObject> &entry, ObjectWorld &) {
        const auto log = [&] {
            Log(X(entry.CallFace<uint32_t>(8, 3)) + " " + N(entry.CallFace<int32_t>(8, 4)) + " " +
                entry.CallFace<const cIGZString *>(8, 5)->ToChar() + " " + N(entry.CallFace<int32_t>(8, 6)) + " " +
                N(entry.CallFace<bool>(8, 7)));
        };
        const cRZString name("Desk");
        entry.CallFace<void>(8, 8, 0x12345678u);
        entry.CallFace<void>(8, 9, -70000);
        Log("name at +" + N(entry.CallFace<uint32_t>(8, 10, &name) - U(entry.get())));
        entry.CallFace<void>(8, 11, -123456);
        for (bool chosen : {true, false}) {
            entry.CallFace<void>(8, 12, Junk(chosen));
            log();
        }
    });
    Compare<EntryObject, ObjectWorld>(ctx, "entry order", "order", [](ObjectWorld &) {}, [&](Subject<EntryObject> &entry, ObjectWorld &) {
        Subject<EntryObject> other(ctx, entry.route);
        const auto face = [](Subject<EntryObject> &of) { return reinterpret_cast<void *>(U(of.get()) + 8); };
        Log("order without another " + N(entry.CallFace<int8_t>(8, 13, static_cast<void *>(nullptr))));
        const char *const names[] = {"", "a", "A", "b", "Bed", "bed", "beds", "\xe9t\xe9", "\xc9T\xc9", "z_", "zA"};
        for (const char *a : names)
            for (const char *b : names) {
                entry->mName.mString = a;
                other->mName.mString = b;
                Log("order " + N(entry.CallFace<int8_t>(8, 13, face(other))));
            }
    });
}

// ---- cTSWinProcMultiObjectSelectDialog -------------------------------------------------------------------------------

DIFF_TEST(TSWinProcMultiObjectSelectDialog_Lifetime, 0x6f6330) // and 0x6f6481, 0x6f66bf, 0x6f7395, 0x6f6b70
{
    ObjectStands stands;
    CheckInterfaces<SelectDialog>(ctx, "MultiSelect", {cITSObjectDialog::kIID, cITSWinProcMultiObjectSelectDialog::kIID});
    CheckDeletingSlot<SelectDialog>(ctx, "MultiSelect", 5, FillReferences);
    CheckLifetime<SelectDialog>(ctx, "MultiSelect", FillReferences, LogNewSelectDialog);
    CheckFactory<SelectDialog, cITSWinProcMultiObjectSelectDialog>(ctx, 0x6f6b70, kFaceOffset, LogNewSelectDialog);
}

DIFF_TEST(TSWinProcMultiObjectSelectDialog_AttachAndDetach, 0x6f7cb8) // and 0x6f8446, 0x6f6de7, 0x6f6bb6
{
    ObjectStands stands;
    std::vector<Variant<SelectWorld>> variants = {
        {"as it is", kPlain},
        {"no properties", [](SelectWorld &w) { w.haveProperties = false; w.Remove(w.available); w.Remove(w.chosen); }},
        {"no list font", [](SelectWorld &w) { w.missingFonts[0x5005] = true; }},
        {"no font manager", [](SelectWorld &w) { w.controlsService = nullptr; }},
        {"no images", [](SelectWorld &w) { w.missingImages = {0x101, 0x102, 0x103}; }},
        {"no colour in the value text", [](SelectWorld &w) { w.valueText.haveColor = false; }},
        {"no script", [](SelectWorld &w) { w.scriptsLoad = false; }},
        {"no window in the script", [](SelectWorld &w) { w.scripts.clear(); }},
        {"narrow lists", [](SelectWorld &w) { w.available.window.width = 20; w.chosen.window.width = 34; }},
    };
    const std::pair<const char *, std::function<const Obj &(SelectWorld &)>> children[] = {
        {"accept", [](SelectWorld &w) -> const Obj & { return w.accept; }},
        {"cancel", [](SelectWorld &w) -> const Obj & { return w.cancel; }},
        {"add", [](SelectWorld &w) -> const Obj & { return w.add; }},
        {"remove", [](SelectWorld &w) -> const Obj & { return w.remove; }},
        {"available", [](SelectWorld &w) -> const Obj & { return w.available; }},
        {"chosen", [](SelectWorld &w) -> const Obj & { return w.chosen; }},
        {"available title", [](SelectWorld &w) -> const Obj & { return w.availableTitle; }},
        {"chosen title", [](SelectWorld &w) -> const Obj & { return w.chosenTitle; }},
        {"value title", [](SelectWorld &w) -> const Obj & { return w.valueTitle; }},
        {"message", [](SelectWorld &w) -> const Obj & { return w.message; }},
    };
    for (const auto &child : children)
        variants.push_back({std::string("without ") + child.first, [child](SelectWorld &w) { w.Remove(child.second(w)); }});
    for (const char *property : {"kListBoxScrollbarThumb", "kListBoxScrollbarArrows", "kListBoxScrollbarContainer",
                                 "kListBoxTextColorNormal", "kListBoxTextColorSelected", "kListBoxTextColorHighlited",
                                 "kListBoxTextColorDisabled", "kListBoxSelectedRowColor", "kNumericValueOutOfRange", "kListBoxFont"})
        variants.push_back({std::string("no ") + property, [property](SelectWorld &w) { w.properties.erase(property); }});

    for (const auto &variant : variants)
        CompareSelect(ctx, "attach: " + variant.name, "loaded", variant.tweak, [](Subject<SelectDialog> &dialog, SelectWorld &world) {
            Attach(dialog, world);
            LogDialog(*dialog.get());
            Attach(dialog, world); // again: the window is there
            for (bool enabled : {true, false}) dialog.Call<void>(31, Junk(enabled));
            if (dialog->mWindow) OpenFilled(dialog, world);
            Detach(dialog, world);
            LogDialog(*dialog.get());
            LogEntries(*dialog.get());
            dialog.Call<void>(31, 1u); // no button any more
        });
    CompareSelect(ctx, "attach: null window", "attached 0", kPlain, [](Subject<SelectDialog> &dialog, SelectWorld &world) {
        Attach(dialog, world);
        WindowMessage message{};
        Log("attached " + N(dialog.Call<bool>(6, static_cast<void *>(nullptr), &message)));
        LogDialog(*dialog.get());
    });
    CompareSelect(ctx, "attach: another window", "attached 1", kPlain, [](Subject<SelectDialog> &dialog, SelectWorld &world) {
        for (int i = 0; i < 2; ++i) {
            WindowMessage message{};
            gDialog = dialog.get();
            Log("attached " + N(dialog.Call<bool>(6, &world.dialog, &message)));
        }
        LogDialog(*dialog.get());
    });
    CompareSelect(ctx, "a list", "list 1", kPlain, [](Subject<SelectDialog> &dialog, SelectWorld &world) {
        cRZAutoRefCount<cITSWinListBox> list;
        Attach(dialog, world);
        for (uint32_t id : {0x5000u, 0x5001u}) {
            const bool found = dialog.Call<bool>(32, id, cITSWinListBox::kIid, list.AsPPVoid());
            Log("list " + N(found) + " " + NameOf(U(list.Get())));
        }
    });
}

DIFF_TEST(TSWinProcMultiObjectSelectDialog_Bind, 0x6f7422) // and 0x6f73fc, 0x6f73f1, 0x6f6cc8
{
    ObjectStands stands;
    const auto bind = [&](const std::string &what, const std::string &expected, uint8_t flags, const Tweak &tweak) {
        CompareSelect(ctx, "bind: " + what, expected, tweak, [&](Subject<SelectDialog> &dialog, SelectWorld &world) {
            for (cRZString &text : dialog->mTexts) text.mString = "an old text";
            dialog->mState = 9;
            Bind(dialog, world, flags);
            LogDialog(*dialog.get());
            LogRequest(*dialog.get());
            Log("target " + NameOf(U(dialog.CallFace<void *>(kObjectDialogOffset, 12))) + ", state " +
                N(dialog.CallFace<int32_t>(kObjectDialogOffset, 7)));
        });
    };
    for (uint32_t flags = 0; flags < 256; flags += flags < 4 ? 1 : 0x15) bind("flags " + X(flags), "request: list 4", static_cast<uint8_t>(flags), kPlain);
    bind("the globals' texts", "of 0x7fd46cd0", 0x40, kPlain);
    bind("other arguments", "request: list 65535", 0, [](SelectWorld &w) { w.arguments = {11, -1, -2, 256, -3}; });
    bind("no lists", "chosen 0, values 0", 0, [](SelectWorld &w) { w.arguments = {99, 0, 0, 0, 0}; });
    bind("no definitions", "text ''", 0, [](SelectWorld &w) { w.definitionsObj = nullptr; });
    bind("no definition", "text ''", 0, [](SelectWorld &w) { w.records.clear(); });
    bind("no source file", "text ''", 0, [](SelectWorld &w) { w.ownerSelector.sourceObj = nullptr; });
    bind("no object file", "text ''", 1, [](SelectWorld &w) { w.ownerSelector.fileObj = nullptr; });
    bind("no texts", "no text", 0, [](SelectWorld &w) { w.strings.clear(); });
    bind("no object table", "owner null", 0, [](SelectWorld &w) { w.objectsObj = nullptr; });
    bind("no globals", "state 0", 0, [](SelectWorld &w) { w.cells.Set(0x10cc288, nullptr); w.framework.On<5, 3>([](const uint32_t *a) { return Put(a[2], nullptr), 0u; }); });
    CompareSelect(ctx, "bind: nothing to bind to", "state 0", kPlain, [](Subject<SelectDialog> &dialog, SelectWorld &world) {
        const DialogPrimitiveParameters p = MakeParameters();
        for (int with = 0; with < 2; ++with) {
            dialog->mState = 9;
            dialog.CallFace<void>(kObjectDialogOffset, 5, with ? static_cast<void *>(&world.target) : nullptr);
            Log("state " + N(dialog->mState));
            dialog->mState = 9;
            dialog.CallFace<void>(kObjectDialogOffset, 6, with ? nullptr : static_cast<void *>(&world.frame), &p);
            LogDialog(*dialog.get());
        }
        for (unsigned slot : {3u, 4u}) dialog.CallFace<void>(kObjectDialogOffset, slot, 0x1234u);
        dialog.CallFace<void>(kObjectDialogOffset, 10);
        LogDialog(*dialog.get());
        Log("face at +" + N(dialog.CallFace<uint32_t>(kFaceOffset, 3) - U(dialog.get())));
    });
    CompareSelect(ctx, "name", "name ''", [](SelectWorld &w) { w.cells.Set(0x10ddbc4, 0x80000000u); },
                  [](Subject<SelectDialog> &dialog, SelectWorld &) {
                      difftest::NotCounted quiet; // ours makes its static in the first call
                      auto *const name = dialog.CallFace<cRZString *>(kObjectDialogOffset, 11);
                      Log(std::string("name '") + name->mString.c_str() + "', again " +
                          N(dialog.CallFace<cRZString *>(kObjectDialogOffset, 11) == name));
                  });
}

DIFF_TEST(TSWinProcMultiObjectSelectDialog_Entries, 0x6f6877) // and 0x6f6d22, 0x6f7c8d
{
    ObjectStands stands;
    const auto gather = [&](const std::string &what, const std::string &expected, const Tweak &tweak, bool zeros = false) {
        CompareSelect(ctx, "gather: " + what, expected, tweak, [&](Subject<SelectDialog> &dialog, SelectWorld &world) {
            Bind(dialog, world);
            if (zeros) {
                dialog->mEntries.reserve(4);
                std::memset(static_cast<void *>(dialog->mEntries.data()), 0, 4 * sizeof(void *));
            }
            dialog.Call<void>(33);
            LogEntries(*dialog.get());
            for (uint32_t guid : {0x1100u, 0x1600u, 0x1101u, 0u, 0xffffffffu})
                LogEntry("found", dialog.Call<EntryFace *>(35, guid));
            dialog.Call<void>(34);
            for (const SelectDialog::EntryRef &entry : dialog->mEntries) LogEntry("sorted", entry.Get());
            if (!zeros) dialog.Call<void>(33); // the old ones go
            Log("gathered " + N(static_cast<int32_t>(dialog->mEntries.size())));
        });
    };
    gather("all lists", "0x1200 12 'Chair' -3 chosen", kPlain);
    gather("an object twice", "gathered 2", [](SelectWorld &w) { w.SetLists({11, 12, 11}, {0, 0, 1}, {1, 2, 3}); });
    gather("longer lists", "gathered 1", [](SelectWorld &w) { w.SetLists({12}, {1, 0}, {4, 5, 6}); });
    gather("too few chosen", "gathered 0", [](SelectWorld &w) { w.SetLists({11, 12}, {0}, {1, 2}); });
    gather("too few values", "gathered 0", [](SelectWorld &w) { w.SetLists({11, 12}, {0, 1}, {1}); });
    gather("no ids", "gathered 0", [](SelectWorld &w) { w.SetLists({}, {}, {}); });
    for (int32_t missing : {4, 5, 6})
        gather("without list " + N(missing), "gathered 0", [missing](SelectWorld &w) {
            difftest::NotCounted quiet;
            w.owner->lists.erase(missing);
        });
    for (int which = 0; which < 3; ++which) {
        const auto fewer = [which](SelectWorld &w, std::initializer_list<int16_t> ids) {
            w.SetLists(ids, {1, 1}, {8, 9});
            w.owner->SetList(1, {6, 5}); // where the values are looked for without a list of the chosen
            w.arguments[2] = which == 1;
            w.arguments[3] = which == 2;
        };
        gather("no object, lists " + N(which), "gathered 0", [=](SelectWorld &w) { fewer(w, {}); });
        gather("one object, lists " + N(which), "gathered 1", [=](SelectWorld &w) { fewer(w, {12}); }, true);
    }
    gather("no owner", "gathered 0", [](SelectWorld &w) { w.arguments[0] = 99; });
    CompareSelect(ctx, "gather: later without the tables", "gathered", kPlain, [](Subject<SelectDialog> &dialog, SelectWorld &world) {
        Bind(dialog, world);
        for (int what = 0; what < 2; ++what) {
            dialog.Call<void>(33);
            Log("gathered " + N(static_cast<int32_t>(dialog->mEntries.size())));
            if (what == 0) world.objectsObj = nullptr;
            if (what == 1) world.cells.Set(0x10cc288, nullptr), world.framework.On<5, 3>([](const uint32_t *a) { return Put(a[2], nullptr), 0u; });
            dialog.Call<void>(33);
            Log("gathered " + N(static_cast<int32_t>(dialog->mEntries.size() + dialog->mEntriesByGuid.size())));
            world.objectsObj = &world.objects;
        }
    });
    // Sorting past a null entry leaves the order of the others to std::sort, which the two sides instantiate alike.
    CompareSelect(ctx, "sort: a null entry", "sorted", kPlain, [](Subject<SelectDialog> &dialog, SelectWorld &world) {
        Bind(dialog, world);
        dialog.Call<void>(33);
        dialog->mEntries[2] = nullptr;
        dialog.Call<void>(34);
        for (const SelectDialog::EntryRef &entry : dialog->mEntries) LogEntry("sorted", entry.Get());
    });
    std::mt19937 random(0x6f7c8d);
    for (int round = 0; round < 40; ++round) {
        const uint32_t seed = random();
        CompareSelect(ctx, "sort: random " + N(round), "sorted", [seed](SelectWorld &w) {
            std::mt19937 local(seed);
            difftest::NotCounted quiet;
            const uint32_t count = 1 + local() % 45; // past 32, where std::sort changes its way
            ObjectIds ids, flags, values;
            for (uint32_t i = 0; i < count; ++i) {
                const auto id = static_cast<int16_t>(400 + i);
                std::string name(1 + local() % 3, ' ');
                for (char &c : name) c = "aAbBcC"[local() % 6];
                w.AddObject(id, 0x20000 + local() % 200, name);
                ids.push_back(id);
                flags.push_back(static_cast<int16_t>(local() % 2));
                values.push_back(static_cast<int16_t>(local()));
            }
            w.owner->lists[4] = ids, w.owner->lists[5] = flags, w.owner->lists[6] = values;
        }, [](Subject<SelectDialog> &dialog, SelectWorld &world) {
            Bind(dialog, world);
            dialog.Call<void>(33);
            LogEntries(*dialog.get());
            dialog.Call<void>(34);
            for (const SelectDialog::EntryRef &entry : dialog->mEntries) LogEntry("sorted", entry.Get());
        });
    }
}

DIFF_TEST(TSWinProcMultiObjectSelectDialog_BeforeModal, 0x6f6ffa)
{
    ObjectStands stands;
    const std::vector<Variant<SelectWorld>> variants = {
        {"as it is", kPlain},
        {"no values", [](SelectWorld &w) { w.arguments[3] = 0; w.SetLists({}, {}, {}); }},
        {"no texts", [](SelectWorld &w) { w.strings.clear(); }},
        {"nothing chosen", [](SelectWorld &w) { w.SetLists({11, 12}, {0, 0}, {1, 9}); }},
        {"all chosen", [](SelectWorld &w) { w.SetLists({11, 12}, {1, 1}, {1, 9}); }},
        {"no available list", [](SelectWorld &w) { w.Remove(w.available); }},
        {"no chosen list", [](SelectWorld &w) { w.Remove(w.chosen); }},
        {"no buttons", [](SelectWorld &w) { w.Remove(w.add); w.Remove(w.remove); }},
        {"no titles", [](SelectWorld &w) {
             w.Remove(w.availableTitle);
             w.Remove(w.chosenTitle);
             w.Remove(w.valueTitle);
             w.Remove(w.message);
         }},
    };
    for (const auto &variant : variants)
        CompareSelect(ctx, "before modal: " + variant.name, "before modal 1", variant.tweak,
                      [](Subject<SelectDialog> &dialog, SelectWorld &world) {
                          OpenFilled(dialog, world);
                          LogDialog(*dialog.get());
                          LogEntries(*dialog.get());
                          LogLists(world);
                          Log("after modal " + N(dialog.Call<bool>(29)));
                          LogDialog(*dialog.get());
                          Log("after modal " + N(dialog.Call<bool>(29)));
                      });
}

DIFF_TEST(TSWinProcMultiObjectSelectDialog_Commands, 0x6f81e9) // and 0x6f8355, 0x6f6f1e, 0x6f6ef7
{
    ObjectStands stands;
    CompareSelect(ctx, "moving rows", "chosen.AddTextRow", kPlain, [](Subject<SelectDialog> &dialog, SelectWorld &world) {
        OpenFilled(dialog, world);
        for (int i = 0; i < 5; ++i) { // all of them, and one more
            Click(dialog, world, SelectDialog::kAddButton);
            LogLists(world);
        }
        Pick(dialog, world, world.chosen, 1);
        for (int i = 0; i < 7; ++i) {
            Click(dialog, world, SelectDialog::kRemoveButton);
            LogLists(world);
        }
        Pick(dialog, world, world.available, 2);
        Pick(dialog, world, world.available, -1);
        Pick(dialog, world, world.chosen, -1);
        Click(dialog, world, SelectDialog::kAddButton);
        Click(dialog, world, 0x1234);
        Send(dialog, world, SelectDialog::kCommandListSelection, 0x1234);
        Send(dialog, world, 5, SelectDialog::kAcceptButton);
        LogLists(world);
    });
    const std::vector<Variant<SelectWorld>> variants = {
        {"no available list", [](SelectWorld &w) { w.Remove(w.available); }},
        {"no chosen list", [](SelectWorld &w) { w.Remove(w.chosen); }},
        {"no buttons", [](SelectWorld &w) { w.Remove(w.add); w.Remove(w.remove); }},
        {"no keys", [](SelectWorld &w) { w.available.keysKnown = w.chosen.keysKnown = false; }},
        {"no owner", [](SelectWorld &w) { w.arguments[0] = 99; }},
        {"nothing", [](SelectWorld &w) { w.SetLists({}, {}, {}); }},
        {"one", [](SelectWorld &w) { w.SetLists({11}, {0}, {1}); }},
    };
    for (const auto &variant : variants)
        CompareSelect(ctx, "commands: " + variant.name, "command", variant.tweak,
                      [](Subject<SelectDialog> &dialog, SelectWorld &world) {
                          OpenFilled(dialog, world);
                          Click(dialog, world, SelectDialog::kAddButton);
                          LogLists(world);
                          Click(dialog, world, SelectDialog::kRemoveButton);
                          LogLists(world);
                          Pick(dialog, world, world.available, world.available.rows.empty() ? -1 : 0);
                          Pick(dialog, world, world.chosen, world.chosen.rows.empty() ? -1 : 0);
                          Click(dialog, world, SelectDialog::kRemoveButton);
                          LogLists(world);
                      });
    CompareSelect(ctx, "commands: a row without an entry", "remove.win.SetFlag", kPlain, [](Subject<SelectDialog> &dialog, SelectWorld &world) {
        OpenFilled(dialog, world);
        for (ListBox *list : {static_cast<ListBox *>(&world.available), static_cast<ListBox *>(&world.chosen)}) {
            list->rows[0].key = 0x4321;
            Pick(dialog, world, *list, 0);
            Click(dialog, world, list == &world.available ? SelectDialog::kAddButton : SelectDialog::kRemoveButton);
        }
        LogLists(world);
    });

    for (bool accept : {true, false})
        for (const auto &variant : std::vector<Variant<SelectWorld>>{
                 {"as it is", kPlain},
                 {"nothing chosen", [](SelectWorld &w) { w.SetLists({11, 12}, {0, 0}, {1, 9}); }},
                 {"no owner", [](SelectWorld &w) { w.arguments[0] = 99; }},
                 {"no chosen list", [](SelectWorld &w) { w.Remove(w.chosen); }},
                 {"no keys", [](SelectWorld &w) { w.chosen.keysKnown = false; }}})
            CompareSelect(ctx, std::string(accept ? "accept: " : "cancel: ") + variant.name, "state", variant.tweak,
                          [accept](Subject<SelectDialog> &dialog, SelectWorld &world) {
                              OpenFilled(dialog, world);
                              Click(dialog, world, accept ? SelectDialog::kAcceptButton : SelectDialog::kCancelButton);
                              LogDialog(*dialog.get());
                              Log(world.owner->ListText(4));
                              {
                                  difftest::NotCounted quiet;
                                  world.owner->lists.erase(4);
                              }
                              Click(dialog, world, accept ? SelectDialog::kAcceptButton : SelectDialog::kCancelButton);
                              dialog.CallFace<void>(kObjectDialogOffset, 9); // cancels as well
                              LogDialog(*dialog.get());
                          });
    CompareSelect(ctx, "commands: without a window", "accept 0", kPlain, [](Subject<SelectDialog> &dialog, SelectWorld &) {
        for (uint32_t id : {0xaaaau, 0xbbbbu, 0x1000u, 0x2000u}) {
            WindowMessage message = Message(WindowMessage::kCommand, SelectDialog::kCommandButtonClick, id);
            Log("click " + N(dialog.Call<bool>(25, static_cast<void *>(nullptr), &message)));
        }
        Log("accept " + N(dialog.Call<bool>(26)) + ", cancel " + N(dialog.Call<bool>(27)) + ", state " + N(dialog->mState));
        dialog.CallFace<void>(kObjectDialogOffset, 9);
        Log("state " + N(dialog->mState));
    });
    CompareSelect(ctx, "messages", "escape 1", kPlain, [](Subject<SelectDialog> &dialog, SelectWorld &world) {
        WindowMessage escape = Message(WindowMessage::kKeyDown, 0x1b);
        Log("unattached " + N(dialog.Call<bool>(3, &world.dialog, &escape)));
        OpenFilled(dialog, world);
        Log("escape " + N(dialog.Call<bool>(3, &world.dialog, &escape)));
        WindowMessage other = Message(WindowMessage::kKeyDown, 0x1c);
        Log("other key " + N(dialog.Call<bool>(3, &world.dialog, &other)));
        WindowMessage focus = Message(WindowMessage::kFocusGained);
        Log("focus " + N(dialog.Call<bool>(3, &world.dialog, &focus)) + ", state " + N(dialog->mState));
        WindowMessage command = Message(WindowMessage::kCommand, SelectDialog::kCommandButtonClick, SelectDialog::kCancelButton);
        Log("command " + N(dialog.Call<bool>(3, &world.dialog, &command)));
    });
}

DIFF_TEST(TSWinProcMultiObjectSelectDialog_Lists, 0x6f66f8) // and 0x6f679f, 0x6f6d44, 0x6f780c, 0x6f783a, 0x6f6eb1
{
    ObjectStands stands;
    using Add = bool __fastcall(SelectDialog *, void *, uint32_t);
    using GetIds = bool __fastcall(SelectDialog *, void *, ObjectIds *);
    using Sort = void __fastcall(SelectDialog *);
    using CompareRows = int8_t __cdecl(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    const std::vector<Variant<SelectWorld>> variants = {
        {"as it is", kPlain},
        {"no lists", [](SelectWorld &w) { w.Remove(w.available); w.Remove(w.chosen); }},
        {"no keys", [](SelectWorld &w) { w.available.keysKnown = w.chosen.keysKnown = false; }},
    };
    for (const auto &variant : variants)
        CompareSelect(ctx, "lists: " + variant.name, "added", variant.tweak, [&](Subject<SelectDialog> &dialog, SelectWorld &world) {
            SelectDialog *const self = dialog.get();
            const auto ids = [&] {
                ObjectIds list{7, 8, 9};
                const bool any = Body<GetIds>(ctx, dialog.route, 0x6f6d44)(self, nullptr, &list);
                std::string line = "ids " + N(any) + ":";
                for (int16_t id : list) line += " " + N(id);
                Log(line);
            };
            Body<Sort>(ctx, dialog.route, 0x6f780c)(self); // no window yet
            Body<Sort>(ctx, dialog.route, 0x6f783a)(self);
            ids();
            Bind(dialog, world);
            Attach(dialog, world);
            dialog.Call<void>(33);
            ids();
            for (uint32_t rva : {0x6f66f8u, 0x6f679fu})
                for (uint32_t guid : {0x1100u, 0x1600u, 0x1234u, 0x1500u})
                    Log("added " + N(Body<Add>(ctx, dialog.route, rva)(self, nullptr, guid)));
            LogLists(world);
            ids();
            Body<Sort>(ctx, dialog.route, 0x6f780c)(self);
            Body<Sort>(ctx, dialog.route, 0x6f783a)(self);
            world.available.Sort();
            world.chosen.Sort();
            LogLists(world);
            if (!world.chosen.rows.empty()) {
                world.chosen.rows[1].key = 0x4321; // no such entry
                ids();
            }
            // With the lists there but no window.
            cRZAutoRefCount<ifaces::cIGZWin> window;
            window = self->mWindow.Get();
            self->mWindow = nullptr;
            Body<Sort>(ctx, dialog.route, 0x6f780c)(self);
            Body<Sort>(ctx, dialog.route, 0x6f783a)(self);
        });
    CompareSelect(ctx, "comparing rows", "order", kPlain, [&](Subject<SelectDialog> &dialog, SelectWorld &world) {
        Bind(dialog, world);
        dialog.Call<void>(33);
        CompareRows *const compare = Body<CompareRows>(ctx, dialog.route, 0x6f6eb1);
        const uint32_t self = U(dialog.get());
        for (uint32_t a : {0u, 0x1100u, 0x1200u, 0x1300u, 0x1500u, 0x7777u})
            for (uint32_t b : {0u, 0x1100u, 0x1200u, 0x1300u, 0x1500u, 0x7777u})
                for (uint32_t ascending : {0u, 1u}) Log("order " + N(compare(self, self, a, b, ascending)));
        Log("without a dialog: order " + N(compare(0, self, 0x1100, 0x1200, 1)) + N(compare(self, 0, 0x1100, 0x1200, 1)));
    });
}

DIFF_TEST(TSWinProcMultiObjectSelectDialog_Preview, 0x6f79b7)
{
    ObjectStands stands;
    using Update = void __fastcall(SelectDialog *);
    const std::vector<Variant<SelectWorld>> variants = {
        {"as it is", kPlain},
        {"no frame", [](SelectWorld &w) { w.Remove(w.frameWindow); }},
        {"no mask", [](SelectWorld &w) { w.frameWindow.children = {&w.preview}; }},
        {"no mask image", [](SelectWorld &w) { w.mask.image = nullptr; }},
        {"no picture", [](SelectWorld &w) { w.frameWindow.children = {&w.mask}; }},
        {"no thumbnail", [](SelectWorld &w) { w.haveThumbnail = false; }},
        {"no picture service", [](SelectWorld &w) { w.havePictureService = false; }},
        {"no UI services", [](SelectWorld &w) {
             w.framework.On<5, 3>([&w](const uint32_t *a) {
                 Obj *const service = a[0] == 0xc2c2eb0f ? w.controlsService : a[0] == 0xa417445e ? w.winMgrService : nullptr;
                 if (service) ++service->refs;
                 return Put(a[2], service), service ? 1u : 0u;
             });
         }},
        {"no available list", [](SelectWorld &w) { w.Remove(w.available); }},
        {"no chosen list", [](SelectWorld &w) { w.Remove(w.chosen); }},
        {"no keys", [](SelectWorld &w) { w.available.keysKnown = w.chosen.keysKnown = false; }},
        {"no limit", [](SelectWorld &w) { w.arguments[4] = -1; }},
    };
    for (const auto &variant : variants)
        CompareSelect(ctx, "preview: " + variant.name, "updated", variant.tweak, [&](Subject<SelectDialog> &dialog, SelectWorld &world) {
            const auto update = [&] {
                Body<Update>(ctx, dialog.route, 0x6f79b7)(dialog.get());
                Log("updated");
            };
            update(); // no window
            OpenFilled(dialog, world);
            world.available.selected = world.chosen.selected = -1;
            update();
            for (ListBox *list : {static_cast<ListBox *>(&world.available), static_cast<ListBox *>(&world.chosen)}) {
                for (int32_t row = 0; row < static_cast<int32_t>(list->rows.size()); ++row) {
                    list->selected = row;
                    update();
                }
                list->selected = -1;
            }
            if (world.chosen.rows.empty() || world.available.rows.empty()) return;
            world.available.selected = 1, world.chosen.selected = 0; // the first list's counts
            update();
            world.available.rows[1].key = 0x4321; // no such entry
            update();
            world.available.selected = 0;
            dialog->mShowValues = false;
            update();
        });
}

DIFF_TEST(TSWinProcMultiObjectSelectDialog_Show, 0x6f7868) // and 0x6f66e1
{
    ObjectStands stands;
    const std::vector<Variant<SelectWorld>> variants = {
        {"as it is", kPlain},
        {"no script", [](SelectWorld &w) { w.scriptsLoad = false; }},
        {"no toolbar", [](SelectWorld &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"no window manager", [](SelectWorld &w) { w.winMgrService = nullptr; }},
        {"no main window", [](SelectWorld &w) { w.mainWindow = nullptr; }},
    };
    for (const auto &variant : variants)
        for (int answer = 0; answer < 4; ++answer)
            CompareSelect(ctx, "show: " + variant.name + ", answer " + N(answer), "shown", variant.tweak,
                          [answer](Subject<SelectDialog> &dialog, SelectWorld &world) {
                              gDialog = dialog.get();
                              Bind(dialog, world);
                              world.modal = [&, answer] {
                                  LogDialog(*dialog.get());
                                  if (answer == 3) return; // only shown: a second try would end the first one's state
                                  Log("shown again " + N(dialog.CallFace<bool>(kObjectDialogOffset, 8)));
                                  if (answer == 0) return;
                                  Click(dialog, world, SelectDialog::kAddButton);
                                  if (answer == 1) Click(dialog, world, SelectDialog::kAcceptButton);
                                  if (answer == 2) dialog.CallFace<void>(kObjectDialogOffset, 9);
                              };
                              Log("shown " + N(dialog.CallFace<bool>(kObjectDialogOffset, 8)));
                              LogDialog(*dialog.get());
                              Log(world.owner->ListText(4));
                              dialog.CallFace<void>(kObjectDialogOffset, 10);
                              Log("state " + N(dialog.CallFace<int32_t>(kObjectDialogOffset, 7)));
                          });
}
