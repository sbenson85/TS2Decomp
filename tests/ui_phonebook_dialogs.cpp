// Differential tests for the phone's dialogs (docs/subsystems/ui-game.md, "Phone book dialogs"), here:
//   - cTSWinProcPhoneBookDialog     (0x124 bytes, vtables 0xe00bd0, +8 0xe00c6c, +0xc 0xe00c80), the base class
//   - cTSWinProcPhoneBookNeighbors  (0x138 bytes, 0xdee458, +8 0xdee4f4, +0xc 0xdee508, +0x124 0xdee540)
//   - cTSWinProcNeighborsPhoneBookGrid (0x17c bytes, 0xdee570, +8 0xdee62c, +0xc 0xdee640, +0x160 0xdee654) and its cell,
//     cTSWinProcNeighborsPhoneBookGridThumbnail (0x24 bytes, 0xdee690, +8 0xdee6f8)
//   - NeighborOfPersonData (0x549f80) and NeighborById (0x549fb0)
// tests/ui_phonebook_party_services.cpp has the party and the service dialogs.
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table with
// the hook rows in it (tests/ui_phonebook_dialogs_fx.h). The slots whose bodies the original folds with other classes'
// (0x5d6cc9, 0x6f6b44, 0x6f6feb, 0x707839, 0x6dae25, 0x7076a7, 0x70f928, 0x6df598, 0x6e10d0, 0x6e158e, 0x6e0088,
// 0x6e067c and the short getters) have no hook; the scenarios reach them through the tables like the rest.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all of the classes'
//     slots and helpers, 0x549f80 and 0x549fb0. Their answers show in what the code does.
//   - The constructors leave fields unset, ours clears them: +0x44 and +0x80 of the base (0x7c0d80), +0x12c of the
//     neighbours' dialog (0x6dfd24), +0x16c of the grid (0x6dfc7f) and +0x0c of its cell (0x6dfcda). The first is compared
//     in the derived classes, which set it, the others once something set them.
//   - 0x7076a7 (InitListBox, folded with the vacation dialog's) divides the list's height by the row height, which stays
//     unset when the window has no kListBoxRowHeight: that property is there in every scenario with a list.
//   - 0x6e068d (SetMode) and 0x6e019f (OnBeforeModal), which calls it, ask the dialog's window unchecked; not run without
//     a window.
//   - 0x6e1117 (the cell's OnGenMessage5) asks the cell's picture control unchecked; not run without one.
//   - 0x7c1173 (GatherEntries) asks a neighbour's person data unchecked; every neighbour has some.
//   - Bodies stood in on both sides: cTSWinProcGrid's 0x747151, 0x7479f0, 0x74892f, 0x748c31 and 0x748b8a, which have
//     tests of their own (the stand-ins call the grid's slots 25, 27, 28 and 35 as the bodies do), 0x74190e (ElideText,
//     tested in the other file) and what tests/ui_vacation_dialogs_fx.h stands in.
#include "ui_phonebook_dialogs_fx.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace phonedlg;
using Neighbors = cTSWinProcPhoneBookNeighbors;
using Grid = cTSWinProcNeighborsPhoneBookGrid;
using Thumbnail = cTSWinProcNeighborsPhoneBookGridThumbnail;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPhoneBookDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcPhoneBookDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcPhoneBookDialog+12", Dialog::kOriginalObjectDialogVTable, &Dialog::OwnObjectDialogVTable},
    {"cTSWinProcPhoneBookNeighbors+0", Neighbors::kOriginalVTable, &Neighbors::OwnVTable},
    {"cTSWinProcPhoneBookNeighbors+8", Neighbors::kOriginalFaceVTable, &Neighbors::OwnFaceVTable},
    {"cTSWinProcPhoneBookNeighbors+12", Neighbors::kOriginalObjectDialogVTable, &Neighbors::OwnObjectDialogVTable},
    {"cTSWinProcPhoneBookNeighbors+292", Neighbors::kOriginalNeighborsVTable, &Neighbors::OwnNeighborsVTable},
    {"cTSWinProcNeighborsPhoneBookGrid+0", Grid::kOriginalVTable, &Grid::OwnVTable},
    {"cTSWinProcNeighborsPhoneBookGrid+8", Grid::kOriginalGridVTable, &Grid::OwnGridVTable},
    {"cTSWinProcNeighborsPhoneBookGrid+12", Grid::kOriginalMsgTargetVTable, &Grid::OwnMsgTargetVTable},
    {"cTSWinProcNeighborsPhoneBookGrid+352", Grid::kOriginalFaceVTable, &Grid::OwnFaceVTable},
    {"cTSWinProcNeighborsPhoneBookGridThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcNeighborsPhoneBookGridThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

template <class Scenario>
void CompareDialog(difftest::Context &ctx, const std::string &what, const std::string &expected,
                   const std::function<void(PhoneWorld &)> &tweak, Scenario scenario)
{
    Compare<Dialog, PhoneWorld>(ctx, what, expected, tweak, scenario);
}

} // namespace

// ---- cTSWinProcPhoneBookDialog ---------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcPhoneBookDialog_Lifetime, 0x7c0d80) // and 0x7c0ecd, 0x7c1074, 0x7c1794
{
    PhoneStands stands;
    CheckInterfaces<Dialog>(ctx, "PhoneBookDialog", {cITSObjectDialog::kIID, cITSWinProcPhoneBookDialog::kIID});
    CheckDeleting<Dialog>(ctx, "PhoneBookDialog");
    CheckLifetime<Dialog>(ctx, "PhoneBookDialog", FillDialog, [](const Dialog &dialog) { LogNewDialog(dialog, false); });
}

DIFF_TEST(TSWinProcPhoneBookDialog_AttachAndDetach, 0x7c1d96) // and 0x7c20a3
{
    PhoneStands stands;
    std::vector<Variant<PhoneWorld>> variants = {
        {"as it is", kAsItIs},
        {"no properties", [](PhoneWorld &w) { w.haveProperties = false; }},
        {"no list font", [](PhoneWorld &w) { w.missingFonts[0x5005] = true; }},
        {"no font manager", [](PhoneWorld &w) { w.controlsService = nullptr; }},
        {"no buttons", [](PhoneWorld &w) { w.dialog.children.clear(); }},
        {"no images", [](PhoneWorld &w) { w.missingImages = {0x101, 0x102, 0x103, 0x104, 0x105, 0x106, 0x107, 0x108}; }},
        {"no script", [](PhoneWorld &w) { w.scriptsLoad = false; }},
        {"no window in the script", [](PhoneWorld &w) { w.scripts.clear(); }},
        {"nobody there", [](PhoneWorld &w) { w.stackObject.SetIds({}); }},
    };
    for (const char *property : {"kListBoxScrollbarThumb", "kListBoxScrollbarArrows", "kListBoxScrollbarContainer",
                                 "kListBoxIconEnemy", "kListBoxIconFriend", "kListBoxIconLove", "kListBoxIconCrush",
                                 "kListBoxIconPetFriend", "kListBoxTextColorNormal", "kListBoxSelectedRowColor",
                                 "kListBoxFont", "kListBoxRowHeight"})
        variants.push_back({std::string("no ") + property, [property](PhoneWorld &w) { w.properties.erase(property); }});
    for (const auto &variant : variants) {
        CompareDialog(ctx, "attach: " + variant.name, "loaded", variant.tweak,
                      [](Subject<Dialog> &dialog, PhoneWorld &world) {
                          Open(dialog, world);
                          LogDialog(dialog.get());
                          Open(dialog, world); // again: the window is there
                          dialog.Call<void>(33);
                          dialog.Call<void>(31, Junk(true));
                          dialog.Call<void>(31, Junk(false));
                          LogDialog(dialog.get());
                          Close(dialog, world);
                          LogDialog(dialog.get());
                          dialog.Call<void>(31, 1u); // no button any more
                      });
    }
    CompareDialog(ctx, "attach: null window", "attached 0", kAsItIs, [](Subject<Dialog> &dialog, PhoneWorld &world) {
        AttachToNoWindow(dialog, world);
        Log("around modal " + N(dialog.Call<bool>(28)) + N(dialog.Call<bool>(29)));
    });
    CompareDialog(ctx, "a list", "list 1", [](PhoneWorld &w) { w.Place(w.Make<PhoneList>("list", 0x4000u)); },
                  [](Subject<Dialog> &dialog, PhoneWorld &world) {
                      cRZAutoRefCount<cITSWinListBox> list;
                      Open(dialog, world);
                      for (uint32_t id : {0x4000u, 0x4001u})
                          Log("list " + N(dialog.Call<bool>(32, id, cITSWinListBox::kIid, list.AsPPVoid())) + " " +
                              NameOf(U(list.Get())));
                  });
    CompareDialog(ctx, "messages", "escape 1", kAsItIs, [](Subject<Dialog> &dialog, PhoneWorld &world) {
        WindowMessage escape = Message(WindowMessage::kKeyDown, 0x1b);
        Log("unattached " + N(dialog.Call<bool>(3, &world.dialog, &escape)));
        Open(dialog, world);
        Log("escape " + N(dialog.Call<bool>(3, &world.dialog, &escape)));
        WindowMessage other = Message(WindowMessage::kKeyDown, 0x1c);
        Log("other key " + N(dialog.Call<bool>(3, &world.dialog, &other)));
        WindowMessage focus = Message(WindowMessage::kFocusGained);
        Log("focus " + N(dialog.Call<bool>(3, &world.dialog, &focus)));
        Log("state " + N(static_cast<int32_t>(dialog->mState)));
        Click(dialog, world, 0xaaaa);
        Click(dialog, world, 0x1234);
        Command(dialog, world, 5, 0xaaaa);
        ClickWithoutWindow(dialog, 0xaaaa);
        Log("around modal " + N(dialog.Call<bool>(28)) + N(dialog.Call<bool>(29)));
        Log("after modal " + N(dialog.Call<bool>(29)));
    });
}

DIFF_TEST(TSWinProcPhoneBookDialog_GatherEntries, 0x7c1173) // and 0x7c16ca
{
    PhoneStands stands;
    const Variant<PhoneWorld> variants[] = {
        {"as it is", kAsItIs},
        {"no globals", [](PhoneWorld &w) { w.cells.Set(0x10cc288, nullptr); }},
        {"no neighbours", [](PhoneWorld &w) { w.neighborsObj = nullptr; }},
        {"no families", [](PhoneWorld &w) { w.familiesObj = nullptr; }},
        {"no neighbourhood", [](PhoneWorld &w) { w.neighborhoodObj = nullptr; }},
        {"no lot", [](PhoneWorld &w) { w.lotObj = nullptr; }},
        {"no bridge", [](PhoneWorld &w) { w.bridgeObj = nullptr; }},
        {"the target is no person", [](PhoneWorld &w) { w.target.faces.clear(); }},
        {"nobody known", [](PhoneWorld &w) { w.known.clear(); }},
        {"known, but not as such", [](PhoneWorld &w) { w.known[0]->faces.clear(); }},
        {"known twice", [](PhoneWorld &w) { w.AddKnown(111).crush = true; }},
        {"no ids", [](PhoneWorld &w) { w.stackObject.ids.reset(); }},
        {"no neighbours of these ids", [](PhoneWorld &w) { w.neighborById.clear(); }},
        {"in two families", [](PhoneWorld &w) { w.homeless.members = {111, 114}; }},
    };
    for (const auto &variant : variants) {
        CompareDialog(ctx, "gather: " + variant.name, "ids", variant.tweak, [](Subject<Dialog> &dialog, PhoneWorld &world) {
            dialog->mTarget = world.target.As<ifaces::cTSObject>();
            dialog->mStackObject = world.stackObject.As<ifaces::cTSObject>();
            Dialog::EntryRef old;
            old = new cTSUIPhoneBookEntryNeighbor;
            dialog->mEntries.push_back(old);
            dialog->mEntriesById.emplace(5u, old);
            old = nullptr;
            for (int time = 0; time < 2; ++time) { // the second time: the same Sims
                dialog.Call<void>(33);
                LogDialog(dialog.get());
            }
            for (uint32_t id : {5u, 111u, 116u, 999u})
                LogEntry("found", dialog.Call<cITSUIPhoneBookEntryNeighbor *>(37, id));
        });
    }
    CompareDialog(ctx, "gather: no stack object", "ids", kAsItIs, [](Subject<Dialog> &dialog, PhoneWorld &world) {
        dialog->mTarget = world.target.As<ifaces::cTSObject>();
        dialog.Call<void>(33);
        LogDialog(dialog.get());
    });
    CompareDialog(ctx, "gather: no target", "entry: 111", kAsItIs, [](Subject<Dialog> &dialog, PhoneWorld &world) {
        dialog->mStackObject = world.stackObject.As<ifaces::cTSObject>();
        dialog.Call<void>(33);
        LogDialog(dialog.get());
    });
}

DIFF_TEST(TSWinProcPhoneBookDialog_Sort, 0x7c1d52) // and 0x7c1d7d, 0x7c1d39
{
    PhoneStands stands;
    for (uint32_t seed = 0; seed < 12; ++seed) {
        const int count = seed < 4 ? static_cast<int>(seed) : static_cast<int>(seed) * 7;
        for (unsigned slot : {34u, 35u, 36u}) {
            CompareDialog(ctx, "sort " + N(static_cast<int32_t>(slot)) + " of " + N(count), "sorted", kAsItIs,
                          [&](Subject<Dialog> &dialog, PhoneWorld &) {
                              std::mt19937 random(seed);
                              for (int i = 0; i < count; ++i) {
                                  Dialog::EntryRef entry;
                                  entry = new cTSUIPhoneBookEntryNeighbor;
                                  entry->SetNeighborId(static_cast<uint32_t>(i));
                                  entry->SetHouseholdName(cRZString("n" + std::to_string(random() % 1000)));
                                  entry->SetRelationshipScore(static_cast<int32_t>(random() % 200) - 100);
                                  entry->SetSortValue(static_cast<int32_t>(random() % 50) - 25);
                                  entry->SetUnidentified8E(random() % 5 == 0);
                                  entry->SetUnidentified8F(random() % 5 == 0);
                                  dialog->mEntries.push_back(entry);
                              }
                              dialog.Call<void>(slot);
                              Log("sorted");
                              LogDialog(dialog.get());
                          });
        }
    }
    // An empty reference counts as equal to any.
    for (unsigned slot : {34u, 35u, 36u}) {
        CompareDialog(ctx, "sort with a gap", "no entry", kAsItIs, [slot](Subject<Dialog> &dialog, PhoneWorld &) {
            dialog->mEntries.resize(3);
            dialog->mEntries[0] = new cTSUIPhoneBookEntryNeighbor;
            dialog->mEntries[0]->SetNeighborId(1);
            dialog->mEntries[2] = new cTSUIPhoneBookEntryNeighbor;
            dialog->mEntries[2]->SetNeighborId(2);
            dialog->mEntries[2]->SetRelationshipScore(50);
            dialog.Call<void>(slot);
            LogDialog(dialog.get());
        });
    }
}

DIFF_TEST(TSWinProcPhoneBookDialog_AcceptAndCancel, 0x7c1728) // and 0x7c1701, 0x7c1096, 0x7c17f0, 0x7c1670
{
    PhoneStands stands;
    CompareDialog(ctx, "accept and cancel", "winMgr.SendInputEvent(0xf,dialog,1)", kAsItIs,
                  [](Subject<Dialog> &dialog, PhoneWorld &world) {
                      const auto state = [&dialog] {
                          Log("state " + N(static_cast<int32_t>(dialog.CallFace<uint32_t>(0xc, 7))));
                      };
                      Log("unattached " + N(dialog.Call<bool>(26)) + N(dialog.Call<bool>(27)));
                      state();
                      Open(dialog, world);
                      world.duringInput = state;
                      Click(dialog, world, 0xaaaa);
                      state();
                      Click(dialog, world, 0xbbbb);
                      state();
                      dialog.CallFace<void>(0xc, 9);
                      state();
                      dialog->mState = 1;
                      dialog.CallFace<void>(0xc, 10);
                      state();
                      cRZString *const name = dialog.CallFace<cRZString *>(0xc, 11);
                      Log("name '" + name->mString + "' " + N(name == dialog.CallFace<cRZString *>(0xc, 11)));
                      dialog.CallFace<void>(0xc, 3, 1u);
                      dialog.CallFace<void>(0xc, 4, 1u);
                      Log("object dialog at +" +
                          N(static_cast<int32_t>(U(dialog.CallFace<void *>(8, 3)) - U(dialog.get()))));
                  });
}

DIFF_TEST(TSWinProcPhoneBookDialog_Bind, 0x7c1824) // and 0x7c17fb
{
    PhoneStands stands;
    const auto texts = [](PhoneWorld &w) {
        for (uint32_t group : {kSourceGroup, kObjectFileGroup, kGlobalsGroup})
            for (uint16_t entry : {uint16_t(0), uint16_t(3), uint16_t(4), uint16_t(5), uint16_t(0x206)})
                w.Text_(group, 0x12d, entry, X(group) + ":" + N(entry));
    };
    // First 3, second 0x206, third 4, fourth 5; other bytes that would show if they were read.
    std::vector<uint8_t> parameters(0x20, 0x77);
    parameters[7] = 4, parameters[8] = 5, parameters[10] = 3, parameters[0x11] = 6, parameters[0x12] = 2;
    const auto bind = [&](Subject<Dialog> &dialog, uint8_t flags, void *object) {
        parameters[0xc] = flags;
        dialog->mState = 3;
        for (cRZString &text : dialog->mTexts) text.mString = "old";
        dialog.CallFace<void>(0xc, 6, object, static_cast<const void *>(parameters.data()));
        LogDialog(dialog.get());
    };
    const auto record = [](PhoneWorld &w) { return static_cast<World::Record *>(w.records[0x4000]); };
    const Variant<PhoneWorld> variants[] = {
        {"as it is", kAsItIs},
        {"no globals", [](PhoneWorld &w) { w.cells.Set(0x10cc288, nullptr); }},
        {"no objects", [](PhoneWorld &w) { w.objectsObj = nullptr; }},
        {"no definitions", [](PhoneWorld &w) { w.definitionsObj = nullptr; }},
        {"no definition", [](PhoneWorld &w) { w.records.clear(); }},
        {"no source", [record](PhoneWorld &w) { record(w)->sourceObj = nullptr; }},
        {"no object file", [record](PhoneWorld &w) { record(w)->objectFileObj = nullptr; }},
    };
    for (const auto &variant : variants) {
        CompareDialog(ctx, "bind: " + variant.name, "stack",
                      [&](PhoneWorld &w) {
                          texts(w);
                          variant.tweak(w);
                      },
                      [&](Subject<Dialog> &dialog, PhoneWorld &world) {
                          bind(dialog, 0, &world.frame); // no target yet
                          dialog->mState = 3;
                          dialog.CallFace<void>(0xc, 5, &world.target);
                          Log("target " + NameOf(dialog.CallFace<uint32_t>(0xc, 12)) + ", state " +
                              N(static_cast<int32_t>(dialog->mState)));
                          bind(dialog, 0, nullptr);
                          for (uint8_t flags : {0x00, 0x01, 0x40, 0x41, 0xbe}) bind(dialog, flags, &world.frame);
                      });
    }
}

DIFF_TEST(TSWinProcPhoneBookDialog_Show, 0x7c1bea)
{
    PhoneStands stands;
    const Variant<PhoneWorld> variants[] = {
        {"as it is", kAsItIs},
        {"no toolbar", [](PhoneWorld &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"no main window", [](PhoneWorld &w) { w.mainWindow = nullptr; }},
        {"no window manager", [](PhoneWorld &w) { w.winMgrService = nullptr; }},
        {"no script", [](PhoneWorld &w) { w.scriptsLoad = false; }},
        {"odd sizes", [](PhoneWorld &w) { w.dialog.width = 1100, w.dialog.height = 772; }},
    };
    for (const auto &variant : variants) {
        CompareDialog(ctx, "show: " + variant.name, "shown", variant.tweak, [](Subject<Dialog> &dialog, PhoneWorld &world) {
            dialog->mScriptInstance = PhoneWorld::kBaseScript;
            world.modal = [&dialog, &world] {
                Log("modal, state " + N(static_cast<int32_t>(dialog->mState)) + N(dialog->mShowing));
                Click(dialog, world, 0xbbbb);
            };
            Log("shown " + N(dialog.CallFace<bool>(0xc, 8)));
            LogDialog(dialog.get());
        });
    }
    CompareDialog(ctx, "show: already", "shown 0", kAsItIs, [](Subject<Dialog> &dialog, PhoneWorld &world) {
        Open(dialog, world);
        dialog->mShowing = true;
        Log("shown " + N(dialog.CallFace<bool>(0xc, 8)) + N(dialog->mShowing));
    });
}

// ---- cTSWinProcPhoneBookNeighbors ------------------------------------------------------------------------------------

namespace {

struct NeighborsWorld : PhoneWorld {
    Button byName{"byName", 0x1000}, byRelationship{"byRelationship", 0x2000}, bySortValue{"bySortValue", 0xb000},
        gridButton{"gridButton", 0x3000}, listButton{"listButton", 0x4000};
    PhonePortrait portrait{0x5000};
    FontText nameText{"nameText", 0x6000}, lotText{"lotText", 0x7000};
    Win listFrame{"listFrame", 0x8000}, gridHost{"gridHost", 0x9000}, title{"title", 0xa000};
    PhoneList list{"list", 0x8001};
    std::vector<Win *> panels; // of the grid's cells

    explicit NeighborsWorld(difftest::Context &ctx) : PhoneWorld(ctx)
    {
        scripts[Neighbors::kDialogScript] = &dialog;
        for (Control *control : std::initializer_list<Control *>{&byName, &byRelationship, &bySortValue, &gridButton,
                                                                 &listButton, &nameText, &lotText})
            Place(*control);
        for (Win *window : {&listFrame, &gridHost, &title}) Place(*window);
        portrait.AddTo(*this);
        PlaceIn(listFrame, list);
        list.dialog = &dialog;
        SetUserData(gridHost, &dialog);
        makePanel = [this] { return MakePanel(); };
    }
    static void SetUserData(Win &window, Win *owner)
    {
        window.On<100, 0>([owner](const uint32_t *) { return U(owner); });
    }
    Win *MakePanel()
    {
        difftest::NotCounted quiet;
        const std::string name = "cell" + N(static_cast<int32_t>(panels.size()));
        Win &panel = Make<Win>(name, 0x99u);
        AddWindow(panel);
        SetUserData(panel, &gridHost);
        Bitmap &picture = Make<Bitmap>(name + ".picture", 1u);
        picture.image = &portrait.maskImage;
        picture.window.width = 40, picture.window.height = 41;
        PlaceIn(panel, picture);
        PlaceIn(panel, Make<Button>(name + ".button", 2u));
        for (uint32_t icon = 3; icon <= 6; ++icon)
            panel.children.push_back(&Make<Win>(name + ".icon" + N(static_cast<int32_t>(icon)), icon));
        panels.push_back(&panel);
        return &panel;
    }
};

const std::function<void(NeighborsWorld &)> kNeighborsAsTheyAre = [](NeighborsWorld &) {};

void LogNeighbors(Neighbors *dialog, NeighborsWorld &world)
{
    Log("mode " + N(static_cast<int32_t>(dialog->mMode)) + ", selected " + N(static_cast<int32_t>(dialog->mSelectedId)) +
        ", list " + NameOf(U(dialog->mList.Get())) + ", grid " + N(static_cast<bool>(dialog->mGrid)));
    LogDialog(dialog);
    world.list.LogRows();
}

template <class Scenario>
void CompareNeighbors(difftest::Context &ctx, const std::string &what, const std::string &expected,
                      const std::function<void(NeighborsWorld &)> &tweak, Scenario scenario)
{
    Compare<Neighbors, NeighborsWorld>(ctx, what, expected, tweak, scenario);
}

// The worlds that both the list and the grid are run in.
const Variant<NeighborsWorld> kNeighborsVariants[] = {
    {"as it is", kNeighborsAsTheyAre},
    {"no properties but the row height", [](NeighborsWorld &w) { w.KeepOnlyRowHeight(); }},
    {"no love icon", [](NeighborsWorld &w) { w.missingImages = {0x106}, w.known[2]->crush = true; }},
    {"no friend icon", [](NeighborsWorld &w) { w.missingImages = {0x105}, w.known[0]->enemy = true; }},
    {"no icons", [](NeighborsWorld &w) { w.missingImages = {0x104, 0x105, 0x106, 0x107, 0x108}; }},
    {"nobody", [](NeighborsWorld &w) { w.stackObject.SetIds({}); }},
    {"only pets", [](NeighborsWorld &w) { w.stackObject.SetIds({-16, 17}); }},
    {"a pet before a Sim", [](NeighborsWorld &w) { w.stackObject.SetIds({17, 11}); }},
    {"Sims the manager does not know", [](NeighborsWorld &w) { w.neighborByPersonData.clear(); }},
    {"no list", [](NeighborsWorld &w) { w.listFrame.children.clear(); }},
    {"no grid", [](NeighborsWorld &w) { w.Remove(w.gridHost); }},
    {"no texts of the Sim", [](NeighborsWorld &w) { w.Remove(w.nameText), w.Remove(w.lotText), w.Remove(w.title); }},
    {"text controls without a font", [](NeighborsWorld &w) { w.nameText.fontId = w.lotText.fontId = 0; }},
    {"texts in plain windows", [](NeighborsWorld &w) {
         w.nameText.window.faces.erase(kIidText);
         w.lotText.window.faces.erase(kIidText);
     }},
    {"no portrait frame", [](NeighborsWorld &w) { w.Remove(w.portrait.frame); }},
    {"no portrait mask", [](NeighborsWorld &w) { w.portrait.frame.children = {&w.portrait.picture}; }},
    {"no portrait mask image", [](NeighborsWorld &w) { w.portrait.mask.image = nullptr; }},
    {"no portrait picture", [](NeighborsWorld &w) { w.portrait.frame.children = {&w.portrait.mask}; }},
    {"no portraits", [](NeighborsWorld &w) { w.portraitWidth = 0; }},
    {"no accept button", [](NeighborsWorld &w) { w.Remove(w.accept); }},
    {"no sort buttons", [](NeighborsWorld &w) { w.Remove(w.byName), w.Remove(w.byRelationship), w.Remove(w.bySortValue); }},
    {"windows with flags", [](NeighborsWorld &w) { w.bySortValue.window.flags = 2, w.listFrame.flags = 1; }},
    {"no cells", [](NeighborsWorld &w) { w.makePanel = nullptr; }},
};

} // namespace

DIFF_TEST(TSWinProcPhoneBookNeighbors_Lifetime, 0x6dfd24) // and 0x6dfe61, 0x6dff0f, 0x6e003f, 0x6e02fa
{
    PhoneStands stands;
    CheckInterfaces<Neighbors>(ctx, "PhoneBookNeighbors",
                               {cITSObjectDialog::kIID, cITSWinProcPhoneBookDialog::kIID, cITSWinProcPhoneBookNeighbors::kIID});
    CheckCreate(ctx, 0x6e003f, &Neighbors::Create, 0x124, sizeof(Neighbors));
    CheckDeleting<Neighbors>(ctx, "PhoneBookNeighbors");
    CheckLifetime<Neighbors>(
        ctx, "PhoneBookNeighbors",
        [](Neighbors &dialog, World &world) {
            FillDialog(dialog, world);
            Fill(world, dialog.mList, "list");
            Fill(world, dialog.mGrid, "grid");
        },
        [](const Neighbors &dialog) {
            LogNewDialog(dialog, true);
            Log("mode " + N(static_cast<int32_t>(dialog.mMode)) + ", " + Names({dialog.mList.Get(), dialog.mGrid.Get()}));
        });
}

DIFF_TEST(TSWinProcPhoneBookNeighbors_Modes, 0x6e013a) // and 0x6e10b0, 0x6e10c0
{
    const auto isListMode = ctx.Original<bool(__stdcall *)(uint32_t)>(0x6e013a);
    const auto toListMode = ctx.Original<uint32_t(__stdcall *)(uint32_t)>(0x6e10b0);
    const auto toGridMode = ctx.Original<uint32_t(__stdcall *)(uint32_t)>(0x6e10c0);
    for (uint32_t mode : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
        Expect(ctx, isListMode(mode), Neighbors::IsListMode(mode), "IsListMode " + X(mode));
        Expect(ctx, toListMode(mode), Neighbors::ToListMode(mode), "ToListMode " + X(mode));
        Expect(ctx, toGridMode(mode), Neighbors::ToGridMode(mode), "ToGridMode " + X(mode));
    }
}

DIFF_TEST(TSWinProcPhoneBookNeighbors_AttachAndSetModes, 0x6e068d) // and 0x6e11a8, 0x6e15e9, 0x6e019f, 0x6e1313
{
    PhoneStands stands;
    for (const auto &variant : kNeighborsVariants) {
        CompareNeighbors(ctx, "modes: " + variant.name, "before modal 1", variant.tweak,
                         [](Subject<Neighbors> &dialog, NeighborsWorld &world) {
                             OpenBeforeModal(dialog, world);
                             LogNeighbors(dialog.get(), world);
                             // Each order in the list, then in the grid, and each way between the two.
                             for (uint32_t show : {0x4000u, 0x3000u}) {
                                 Click(dialog, world, show);
                                 for (uint32_t order : {0x2000u, 0xb000u, 0x1000u}) {
                                     Click(dialog, world, order);
                                     Click(dialog, world, show);
                                     LogNeighbors(dialog.get(), world);
                                 }
                             }
                             Close(dialog, world);
                             LogNeighbors(dialog.get(), world);
                             Log("nothing picked " + N(dialog.Call<bool>(26)));
                         });
    }
    CompareNeighbors(ctx, "modes: every one", "mode 6", kNeighborsAsTheyAre,
                     [&ctx](Subject<Neighbors> &dialog, NeighborsWorld &world) {
                         OpenBeforeModal(dialog, world);
                         for (uint32_t mode : {1u, 2u, 3u, 4u, 5u, 6u, 0u, 7u}) {
                             world.list.top = mode;
                             dialog->mSelectedId = mode % 2 ? 114 : 5;
                             Member(ctx, dialog, 0x6e068d, &Neighbors::SetMode, mode);
                             LogNeighbors(dialog.get(), world);
                         }
                         dialog->mEntries.insert(dialog->mEntries.begin() + 1, Dialog::EntryRef());
                         for (uint32_t mode : {1u, 4u}) Member(ctx, dialog, 0x6e068d, &Neighbors::SetMode, mode);
                     });
    // 0x7c1bea fills the dialog (slot 28) before the modal loop runs.
    CompareNeighbors(ctx, "modes: shown", "modal, state", kNeighborsAsTheyAre,
                     [](Subject<Neighbors> &dialog, NeighborsWorld &world) {
                         dialog->mStackObject = world.stackObject.As<ifaces::cTSObject>();
                         world.modal = [&dialog, &world] {
                             Log("modal, state " + N(static_cast<int32_t>(dialog->mState)));
                             LogNeighbors(dialog.get(), world);
                             Click(dialog, world, 0xaaaa);
                         };
                         Log("shown " + N(dialog.CallFace<bool>(0xc, 8)));
                         LogNeighbors(dialog.get(), world);
                     });
    CompareNeighbors(ctx, "attach: null window", "attached 0", kNeighborsAsTheyAre, AttachToNoWindow<Neighbors>);
    CompareNeighbors(ctx, "attach: the grid's window takes no procedure", "before modal 1",
                     [](NeighborsWorld &w) { w.gridHost.faces.erase(kIidWinGen); }, OpenBeforeModal<Neighbors>);
    CompareNeighbors(ctx, "attach: the script's texts", "title.SetCaption(ask %s)", kNeighborsAsTheyAre,
                     [](Subject<Neighbors> &dialog, NeighborsWorld &world) {
                         dialog->mTexts[0].mString = "this is %s";
                         dialog->mTexts[1].mString = "ask %s";
                         OpenBeforeModal(dialog, world);
                     });
}

DIFF_TEST(TSWinProcPhoneBookNeighbors_SelectEntry, 0x6e0afa) // and 0x6e14f2, 0x6e00b6
{
    PhoneStands stands;
    for (const auto &variant : kNeighborsVariants) {
        CompareNeighbors(ctx, "select: " + variant.name, "picked", variant.tweak,
                         [&ctx](Subject<Neighbors> &dialog, NeighborsWorld &world) {
                             const auto picked = [&] {
                                 const uint32_t neighbor = Member(ctx, dialog, 0x6e00b6, &Neighbors::GetSelectedNeighborId);
                                 Log("picked " + N(static_cast<int32_t>(dialog->mSelectedId)) + ", neighbour " +
                                     N(static_cast<int32_t>(neighbor)));
                             };
                             picked();
                             OpenBeforeModal(dialog, world);
                             for (uint32_t id : {114u, 116u, 999u, 0u, 115u, 111u}) {
                                 Member(ctx, dialog, 0x6e0afa, &Neighbors::SelectEntry, id);
                                 picked();
                             }
                             dialog->mTexts[0].mString = "this is %s";
                             dialog->mTexts[1].mString = "ask %s";
                             Member(ctx, dialog, 0x6e0afa, &Neighbors::SelectEntry, 112u);

                             // In the list.
                             Click(dialog, world, 0x4000);
                             for (int32_t row = -1; row < static_cast<int32_t>(world.list.rows.size()); ++row) {
                                 Select(dialog, world, world.list, row);
                                 picked();
                             }
                             world.list.keysKnown = false;
                             Select(dialog, world, world.list, 0);
                             picked();
                             Command(dialog, world, Dialog::kCommandListSelection, 0x8002);
                             Command(dialog, world, 5, 0x8001);

                             // In the grid: a click on a cell's button.
                             Click(dialog, world, 0x3000);
                             for (Win *panel : world.panels) {
                                 WindowMessage click = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, 2);
                                 Log("cell clicked " + N(CallSlot<bool>(panel->proc, 13, panel, &click)));
                                 picked();
                             }
                             Command(dialog, world, Grid::kCommandSelectionChanged, 0);
                             Close(dialog, world);
                             Command(dialog, world, Grid::kCommandSelectionChanged, 0);
                             Command(dialog, world, Dialog::kCommandListSelection, 0x8001);
                             Member(ctx, dialog, 0x6e0afa, &Neighbors::SelectEntry, 7u);
                             picked();
                         });
    }
}

DIFF_TEST(TSWinProcPhoneBookNeighbors_Accept, 0x6e0148)
{
    PhoneStands stands;
    CompareNeighbors(ctx, "accept", "picked ids: 12", kNeighborsAsTheyAre,
                     [&ctx](Subject<Neighbors> &dialog, NeighborsWorld &world) {
                         Log("unattached " + N(dialog.Call<bool>(26)));
                         OpenBeforeModal(dialog, world);
                         for (uint32_t id : {112u, 116u, 5u}) {
                             Member(ctx, dialog, 0x6e0afa, &Neighbors::SelectEntry, id);
                             Click(dialog, world, 0xaaaa);
                             Log("picked " + world.stackObject.IdsText() + ", state " +
                                 N(static_cast<int32_t>(dialog->mState)));
                         }
                         Click(dialog, world, 0xbbbb);
                         Click(dialog, world, 0x1234);
                         Command(dialog, world, 5, 0x1000);
                         ClickWithoutWindow(dialog, 0x1000);
                         ClickWithoutWindow(dialog, 0xaaaa);
                         world.DropIds();
                         Log("without a list " + N(dialog.Call<bool>(26)));
                         dialog->mStackObject = nullptr;
                         Log("without an object " + N(dialog.Call<bool>(26)));
                         Log("phone book dialog at +" +
                             N(static_cast<int32_t>(U(dialog.CallFace<void *>(0x124, 3)) - U(dialog.get()))));
                     });
}

// ---- the grid --------------------------------------------------------------------------------------------------------

namespace {

Dialog::EntryRef MakeEntry(uint32_t id, const std::string &name, unsigned flags = 0)
{
    Dialog::EntryRef entry;
    entry = new cTSUIPhoneBookEntryNeighbor;
    entry->SetNeighborId(id);
    entry->SetHouseholdName(cRZString(name));
    entry->SetUnidentified8C((flags & 1) != 0);
    entry->SetUnidentified8D((flags & 2) != 0);
    entry->SetUnidentified8E((flags & 4) != 0);
    entry->SetUnidentified8F((flags & 8) != 0);
    return entry;
}

void LogGrid(Subject<Grid> &grid)
{
    std::string line = "size " + N(static_cast<int32_t>(grid->mRowCount)) + "x" + N(static_cast<int32_t>(grid->mColumnCount)) +
                       ", selected " + N(static_cast<int32_t>(grid->mSelectedIndex)) + ", " +
                       N(static_cast<int32_t>(grid.Call<uint32_t>(25))) + " entries";
    for (const auto &entry : grid->mEntries) line += " " + (entry ? N(static_cast<int32_t>(entry->GetNeighborId())) : "none");
    Log(line);
    LogEntry("selected", grid.CallFace<cITSUIPhoneBookEntryNeighbor *>(0x160, 5));
}

void SetEntries(Subject<Grid> &grid, const Grid::EntryList &entries, uint32_t selected)
{
    Log("entries, with " + N(static_cast<int32_t>(selected)) + " selected");
    grid.CallFace<void>(0x160, 3, &entries, selected);
    LogGrid(grid);
}

void ClickCell(Subject<Grid> &grid, NeighborsWorld &world, uint32_t index)
{
    WindowMessage click = Message(WindowMessage::kCommand, Grid::kCommandCellClicked, index);
    Log("cell clicked " + N(grid.Call<bool>(13, &world.gridHost, &click)));
    LogGrid(grid);
}

// Cells that are not the grid's own: without a procedure, and with one that is no thumbnail.
void UseOddCells(Subject<Grid> &grid, NeighborsWorld &world)
{
    Grid::GridCell cell;
    Log("populated " + N(grid.Call<bool>(27, &cell, 0u)));
    grid.Call<void>(35, &cell);
    cell.mWinProc = world.other.As<cIGZWinProc>();
    cell.mWindow = world.host.As<ifaces::cIGZWin>();
    Log("populated " + N(grid.Call<bool>(27, &cell, 0u)));
    grid.Call<void>(35, &cell);
    if (grid->mCells.empty()) return;
    std::swap(cell, grid->mCells[0]);
    ClickCell(grid, world, 1);
    std::swap(cell, grid->mCells[0]);
    for (uint32_t index : {0u, 1u, 8u, 9u}) Log("populated " + N(grid.Call<bool>(27, &grid->mCells[0], index)));
    grid.Call<void>(35, &grid->mCells[0]);
}

} // namespace

DIFF_TEST(TSWinProcNeighborsPhoneBookGrid_Lifetime, 0x6dfc7f) // and 0x6dfd90, 0x6dfece, 0x6e025a
{
    PhoneStands stands;
    CheckInterfaces<Grid>(ctx, "PhoneBookGrid", {cITSWinProcNeighborsPhoneBookGrid::kIID, cITSWinProcGrid::kIID});
    CheckDeleting<Grid>(ctx, "PhoneBookGrid");
    CheckLifetime<Grid>(
        ctx, "PhoneBookGrid",
        [](Grid &grid, World &world) {
            Fill(world, grid.mWindow, "window");
            Dialog::EntryRef entry;
            for (const char *name : {"entryA", "entryB"}) {
                Fill(world, entry, name);
                grid.mEntries.push_back(entry);
            }
        },
        [](const Grid &grid) {
            Log("size " + N(static_cast<int32_t>(grid.mRowCount)) + "x" + N(static_cast<int32_t>(grid.mColumnCount)) + ", " +
                N(static_cast<int32_t>(grid.mEntries.size())) + " entries, window " + N(static_cast<bool>(grid.mWindow)));
            LogGridSetup(grid);
        });
}

// And 0x6e0098, 0x6e13bb, 0x6e1002, 0x6dff31, 0x6e00d2, and the folded 0x6e10d0, 0x6e158e, 0x6e0088 and 0x6e067c.
DIFF_TEST(TSWinProcNeighborsPhoneBookGrid_Entries, 0x6e0558)
{
    PhoneStands stands;
    const Variant<NeighborsWorld> variants[] = {
        {"as it is", kNeighborsAsTheyAre},
        {"no owner", [](NeighborsWorld &w) { NeighborsWorld::SetUserData(w.gridHost, nullptr); }},
        {"room for no cells", [](NeighborsWorld &) { gGridStage.cellCount = 0; }},
        {"no script for the cells", [](NeighborsWorld &w) { w.scriptsLoad = false; }},
        {"a script without a window", [](NeighborsWorld &w) { w.makePanel = nullptr; }},
        {"a script that failed halfway", [](NeighborsWorld &w) { w.scriptsReport = false; }},
        {"the base handles commands", [](NeighborsWorld &) { gGridStage.baseHandles = true; }},
    };
    for (const auto &variant : variants) {
        Compare<Grid, NeighborsWorld>(ctx, "grid: " + variant.name, "grid.UpdateLayout", variant.tweak,
                                      [](Subject<Grid> &grid, NeighborsWorld &world) {
            WindowMessage message{};
            grid.CallFace<void>(0x160, 4, 3u, 5u);
            Log("attached " + N(grid.Call<bool>(6, &world.gridHost, &message)));
            SetEntries(grid, {}, 3);
            Grid::EntryList entries;
            for (uint32_t id = 1; id <= 8; ++id) entries.push_back(MakeEntry(id, "Sim" + N(static_cast<int32_t>(id)), id));
            for (uint32_t selected : {1u, 5u, 8u, 99u}) SetEntries(grid, entries, selected);
            entries.insert(entries.begin() + 2, Dialog::EntryRef());
            entries.push_back(entries[0]); // the last one with the id is selected
            for (uint32_t selected : {1u, 4u, 8u}) SetEntries(grid, entries, selected);

            for (uint32_t index : {0u, 7u, 8u, 9u, 0xffffffffu}) ClickCell(grid, world, index);
            WindowMessage other = Message(WindowMessage::kCommand, 5, 1);
            Log("other command " + N(grid.Call<bool>(13, &world.gridHost, &other)));
            UseOddCells(grid, world);
            gLogReleases = true;
            Log("detached " + N(grid.Call<bool>(7, &world.gridHost, &message)));
            gLogReleases = false;
            gGridStage.cellCount = 0;
            SetEntries(grid, entries, 2); // no window to tell
        });
    }
}

DIFF_TEST(TSWinProcNeighborsPhoneBookGridThumbnail_Lifetime, 0x6dfcda) // and 0x6dfdc4, 0x6dfef0, 0x6e02b5
{
    PhoneStands stands;
    CheckInterfaces<Thumbnail>(ctx, "PhoneBookThumbnail", {cITSWinProcNeighborsPhoneBookGridThumbnail::kIID});
    const auto fill = [](Thumbnail &cell, World &world) {
        Fill(world, cell.mWindow, "window");
        Fill(world, cell.mPicture, "picture");
        Fill(world, cell.mMask, "mask");
        Fill(world, cell.mButton, "button");
        Fill(world, cell.mEntry, "entry");
    };
    CheckDeleting<Thumbnail>(ctx, "PhoneBookThumbnail", fill);
    CheckLifetime<Thumbnail>(
        ctx, "PhoneBookThumbnail", fill,
        [](const Thumbnail &cell) {
            Log(Names({cell.mWindow.Get(), cell.mPicture.Get(), cell.mMask.Get(), cell.mButton.Get(), cell.mEntry.Get()}));
        });
}

DIFF_TEST(TSWinProcNeighborsPhoneBookGridThumbnail_Entry, 0x6e0355) // and 0x6e1117, 0x6e15af, 0x6e149f, 0x6e0ae5
{
    PhoneStands stands;
    const auto panelOf = [](NeighborsWorld &w) -> Win & { return w.panels.empty() ? *w.MakePanel() : *w.panels[0]; };
    const Variant<NeighborsWorld> variants[] = {
        {"as it is", kNeighborsAsTheyAre},
        {"no owner", [&](NeighborsWorld &w) { NeighborsWorld::SetUserData(panelOf(w), nullptr); }},
        {"no portraits", [](NeighborsWorld &w) { w.portraitWidth = 0; }},
        {"no picture service", [](NeighborsWorld &w) { w.havePictureService = false; }},
        {"no mask", [&](NeighborsWorld &w) { static_cast<Bitmap *>(panelOf(w).children[0])->image = nullptr; }},
        {"no button", [&](NeighborsWorld &w) { panelOf(w).children.erase(panelOf(w).children.begin() + 1); }},
        {"no icons", [&](NeighborsWorld &w) { panelOf(w).children.resize(2); }},
        {"icons shown", [&](NeighborsWorld &w) {
             for (size_t i = 2; i < 6; ++i) panelOf(w).children[i]->win->flags = 1;
         }},
    };
    for (const auto &variant : variants) {
        Compare<Thumbnail, NeighborsWorld>(ctx, "cell: " + variant.name, "attached 1", variant.tweak,
                                           [&](Subject<Thumbnail> &cell, NeighborsWorld &world) {
            const auto state = [&cell] {
                Log("index " + N(static_cast<int32_t>(cell.CallFace<uint32_t>(8, 5))) + ", window " +
                    NameOf(cell.CallFace<uint32_t>(8, 6)) + ", " +
                    Names({cell->mPicture.Get(), cell->mMask.Get(), cell->mButton.Get()}));
                LogEntry("shown", cell->mEntry.Get());
            };
            const auto command = [&cell](void *window, uint32_t id, uint32_t button) {
                WindowMessage message = Message(WindowMessage::kCommand, id, button);
                Log("command " + X(id) + " " + N(static_cast<int32_t>(button)) + ": " + N(cell.Call<bool>(13, window, &message)));
            };
            Dialog::EntryRef entry = MakeEntry(111, "Cy Dee");
            AttachToNoWindow(cell, world);
            cell.CallFace<void>(8, 3, entry.Get(), 4u); // no window yet
            cell.CallFace<void>(8, 4, Junk(true));
            command(nullptr, Thumbnail::kCommandButtonClick, 2);
            state();

            Win &panel = panelOf(world);
            WindowMessage message{};
            Log("attached " + N(cell.Call<bool>(6, &panel, &message)));
            state();
            for (unsigned flags = 0; flags < 16; ++flags) {
                entry = MakeEntry(100 + flags, "Sim " + N(static_cast<int32_t>(flags)), flags);
                cell.CallFace<void>(8, 3, entry.Get(), flags + 7u);
                state();
                cell.CallFace<void>(8, 4, Junk((flags & 1) != 0));
            }
            command(&panel, Thumbnail::kCommandButtonClick, 2);
            command(&panel, Thumbnail::kCommandButtonClick, 3);
            command(&panel, 5, 2);
            cell.CallFace<void>(8, 3, static_cast<void *>(nullptr), 0u);
            state();
            cell.CallFace<void>(8, 3, entry.Get(), 1u);
            // Without its picture, and with a button but no window: what an entry and a selection still do.
            const auto picture = cell->mPicture;
            cell->mPicture = nullptr;
            cell.CallFace<void>(8, 3, entry.Get(), 2u);
            cell->mPicture = picture;
            const auto window = cell->mWindow;
            cell->mWindow = nullptr;
            cell.CallFace<void>(8, 4, 1u);
            cell->mWindow = window;
            Fill(world, cell->mEntry, "lastEntry");
            gLogReleases = true;
            Log("detached " + N(cell.Call<bool>(7, &panel, &message)));
            gLogReleases = false;
            state();
        });
    }
}

// ---- the lookup the dialogs share ------------------------------------------------------------------------------------

DIFF_TEST(NeighborLookup, 0x549f80) // and 0x549fb0
{
    PhoneStands stands;
    const auto byPersonData = ctx.Original<cITSNeighbor *(__cdecl *)(uint32_t)>(0x549f80);
    const auto byId = ctx.Original<cITSNeighbor *(__cdecl *)(int32_t)>(0x549fb0);
    for (int missing = 0; missing < 3; ++missing) {
        PhoneWorld world(ctx);
        if (missing == 1) world.neighborsObj = nullptr;
        if (missing == 2) world.cells.Set(0x10cc288, nullptr);
        uint32_t found = 0;
        for (uint32_t id : {0u, 111u, 114u, 116u, 0x10000u | 111u, 0xffffffffu}) {
            cITSNeighbor *const neighbor = byPersonData(id);
            found += neighbor != nullptr;
            Expect(ctx, U(neighbor), U(NeighborOfPersonData(id)), "the neighbour with person data " + X(id));
        }
        for (int32_t id : {0, 11, 14, -16, 0x1000b, -1}) {
            cITSNeighbor *const neighbor = byId(id);
            found += neighbor != nullptr;
            Expect(ctx, U(neighbor), U(NeighborById(id)), "neighbour " + N(id));
        }
        Expect(ctx, missing ? 0 : 6, found, "neighbours found");
    }
}
