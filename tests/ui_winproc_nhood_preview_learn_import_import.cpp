// Differential tests for cTSWinProcNeighborhoodImport (lane 261223zk; src/ui/cTSWinProcNeighborhoodImport.h).
// tests/ui_sim_dialog_fx.h says how a case runs; tests/ui_winproc_nhood_preview_learn_import_fx.h has the fakes and the
// stand-ins. The name and description dialog it makes is each side's own; where a case starts with one, it is a fake.
//
// The log: calls of getters without an effect are not compared, neither their number nor their order; AddRef and Release
// count as net numbers (in order in the lifetime test).
//
// Narrowings:
//  - Run (0x7d2b4a) and Center (0x7d24e3): the original asks for the main window three times (0x7d2b90, 0x7d2b9c, 0x7d2ba9;
//    0x7d2519, 0x7d2527, 0x7d2534), ours once.
//  - The constructor (0x7d14be): it leaves the height of a row (+0x64) as the block had it (it goes from +0x60, 0x7d1534, to
//    the property table at +0x68, 0x7d1537), ours clears it. The fixture clears it on the original's side.
// Preconditions (the original reads through these unchecked, at the address given):
//  - DoWinProcMessage (0x7d1b21): a list when Enter is pressed (0x7d1b51).
//  - OnGenMessage5 (0x7d35f1): a picture when the default image loads (0x7d3881).
//  - SetUpListBox (0x7d1de3): a list whose rows have a height (0x7d1e62).

#include "ui_winproc_nhood_preview_learn_import_fx.h"

#include "ui/cTSWinProcNeighborhoodImport.h"

namespace nhood_import_test {

using namespace nhooddlg;
using Dialog = cTSWinProcNeighborhoodImport;
using NameDialog = cTSWinProcNeighborhoodImportNameAndDescr;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodImport+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcNeighborhoodImport+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kDoWinProcMessage{0x7d1b21, 0, 3, Slot(&Dialog::DoWinProcMessage)};
const Entry kDeletingDestructor{0x7d1855, 0, 5, Code(&DeleteOurs<Dialog>)};
const Entry kOnGenMessage5{0x7d35f1, 0, 6, Slot(&Dialog::OnGenMessage5)};
const Entry kOnGenMessage6{0x7d3fac, 0, 7, Slot(&Dialog::OnGenMessage6)};
const Entry kOnCommand{0x7d3d92, 0, 13, Slot(&Dialog::OnCommand)};
const Entry kOnButtonClick{0x7d3a42, 0, 25, Slot(&Dialog::OnButtonClick)};
const Entry kSetUpListBox{0x7d1de3, 0, 26, Slot(&Dialog::SetUpListBox)};
const Entry kInit{0x7d1fdc, 8, 3, Slot(&Dialog::Init)};
const Entry kRun{0x7d2b4a, 8, 4, Slot(&Dialog::Run)};
const Entry kGetTerrainFile{0x7d1fb9, 8, 5, Slot(&Dialog::GetTerrainFile)};
const Entry kGetName{0x7d1f63, 8, 6, Slot(&Dialog::GetName)};
const Entry kGetDescription{0x7d1f38, 8, 7, Slot(&Dialog::GetDescription)};
const Entry kGetTerrainType{0x7d1fa2, 8, 9, Slot(&Dialog::GetTerrainType)};
const Entry kCenter{0x7d24e3, 8, 11, Slot(&Dialog::Center)};
const Entry kAskForName{0x7d3007, 0, -1, Body(&Dialog::AskForNameAndDescription)};
const Entry kFillList{0x7d31ce, 0, -1, Body(&Dialog::FillList)};
const Entry kLoadTerrainImage{0x7d2679, 0, -1, Body(&Dialog::LoadTerrainImage)};
const Entry kGetTerrainTypeOfFile{0x7d2259, 0, -1, Body(&Dialog::GetTerrainTypeOfFile)};

constexpr uint32_t kScript = 0x777;
const char *const kLongText = "a text that is longer than the string's own room";

// fakes: cITSWinProcNeighborhoodImportNameAndDescr
struct NameDialogThing : Thing {
    WindowThing window{"nameDialog.win", 0x77};
    uint32_t answer = 1;
    NameDialogThing() : Thing("nameDialog")
    {
        Do(4, 1, [this](const uint32_t *a) {
            Log(std::string("nameDialog.Run('") + Text(a[0]) + "')");
            return answer;
        });
        On(5, 1, [](void *, const uint32_t *a) { return Give(a[0], "the name given to it"); });
        On(6, 1, [](void *, const uint32_t *a) { return Give(a[0], "the description given to it"); });
        On(7, 1, [](void *, const uint32_t *a) { return Give(a[0], "Concrete"); });
        Answer(8, [this] { return U(window.get()); });
        Say(9, "Center");
    }
};

struct ImportScene : HoodScene {
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)

    PushButton accept{"accept", Dialog::kAcceptButton};
    PictureThing frame{"frame", Dialog::kPicture};
    ListThing list{"list", Dialog::kList};
    LabelThing empty{"empty", Dialog::kEmptyText};
    FlagWindow caption{"caption", Dialog::kCaption};
    NameDialogThing nameDialog;
    // The real name dialog's window and texts.
    Script nameScript{*this, "nameWindow", 0x98};
    EditThing name{"name", NameDialog::kName}, story{"story", NameDialog::kDescription};
    PushButton nameAccept{"nameAccept", NameDialog::kAcceptButton};

    ImportScene(difftest::Context &context, int whichSide, bool directRoute) : HoodScene(context, whichSide, directRoute)
    {
        for (Thing *t : {static_cast<Thing *>(&caption), static_cast<Thing *>(&nameDialog),
                         static_cast<Thing *>(&nameDialog.window)})
            Know(*t);
        scripts[kScript] = &dialogScript;
        scripts[NameDialog::kScript] = &nameScript;
        index = {{"Script_1_2", "777"}};
        Place(Window(), accept, cIGZWinBtn::kIID);
        Place(Window(), frame, cIGZWinBitmap::kIID);
        Place(Window(), list, cITSWinListBox::kIid);
        Place(Window(), empty, cIGZWinText::kIID);
        Window().children[Dialog::kCaption] = &caption;
        caption.caption.FromChar("Terrains for %s, from the city game");
        Place(nameScript.window, name, cIGZWinTextEdit::kIID);
        Place(nameScript.window, story, cIGZWinTextEdit::kIID);
        Place(nameScript.window, nameAccept, cIGZWinBtn::kIID);
        files = {"Sedona.sc4", "readme.txt", "Driftwood.sc4", "Mine.SC4", "My own terrain with a long name.sc4", ".sc4", "sc4"};
        Build(Dialog::kSize, 0x7d14be, cTSWinProcNeighborhoodImport_Constructor, "dialog", {8});
        d = static_cast<Dialog *>(object);
        if (side == 0) d->mListStyle.mRowHeight = 0; // what the original's constructor leaves unset
    }
    std::string Running() override { return "running " + N(d->mRunning); }
    void DumpFields(const std::string &at) override
    {
        const auto *const dialog = d->mNameDialog.Get();
        const bool real = dialog != nullptr && Tag(dialog) == "<unknown>";
        Log(at + "fields" +
            Fields({d->mWindow.Get(), d->mAcceptButton.Get(), d->mUnidentified14.Get(), d->mList.Get(), d->mDefaultImage.Get(),
                    d->mThumbnail.Get(), d->mPicture.Get(), d->mNameDialogControls.Get()}) +
            " " + (real ? "its own name dialog" : Tag(dialog)) + " " + Running() + " kind " + N(int32_t(d->mKind)) +
            " properties " + N(int32_t(d->mProperties.mProperties.size())));
        Log(at + "style" + Fields(d->mListParts, d->mListStyle));
        for (const cRZString *text : {&d->mTerrainFile, &d->mTerrainName, &d->mName, &d->mDescription, &d->mTerrainType,
                                      &d->mCaptionFormat})
            Log(std::string("  '") + text->ToChar() + "'");
    }

    void TakeWindow() { d->mWindow = Window().As<ifaces::cIGZWin>(); }
    void TakeNameDialog() { d->mNameDialog = nameDialog.As<cITSWinProcNeighborhoodImportNameAndDescr>(); }
    void TakeAll()
    {
        TakeWindow();
        d->mAcceptButton = accept.As<cIGZWinBtn>();
        d->mUnidentified14 = held.As<cIGZUnknown>();
        d->mList = list.As<cITSWinListBox>();
        d->mDefaultImage = scaled.As<cIGZLegacyImage>();
        d->mThumbnail = held.As<cIGZLegacyImage>();
        d->mPicture = frame.As<cIGZWinBitmap>();
        Fill(d->mListParts, d->mListStyle);
        difftest::AllocationCounter counter;
        d->mTerrainFile.FromChar("the terrain file before");
        d->mTerrainName.FromChar("Mine");
        d->mName.FromChar("the name before");
        d->mDescription.FromChar(kLongText);
        d->mTerrainType.FromChar("Dirt");
        d->mCaptionFormat.FromChar("Terrains for %s");
        blocks += long(counter.Blocks());
    }
};

using Prepare = std::function<void(ImportScene &)>;
void AsItIs(ImportScene &) {}

DIFF_TEST(NhoodImport_Lifetime, 0x7d14be) // and 0x7d160e, 0x7d1855
{
    HoodStands stands;
    Both<ImportScene>(ctx, "constructed", [&](ImportScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)));
        if (s.d->mListStyle.mRowHeight != 0) ctx.Fail("ours leaves the row height unset");
        s.AddProperties(s.d->mProperties);
    });
    DestroyedEitherWay<ImportScene>(ctx, 0x7d160e, CodeRef(&DestroyOurs<Dialog>), kDeletingDestructor, [](ImportScene &s) {
        s.TakeAll();
        s.TakeNameDialog();
        s.d->mNameDialogControls = s.nameScript.controls.As<cIGZScriptableControlSet>();
        s.AddProperties(s.d->mProperties);
    });
}

DIFF_TEST(NhoodImport_Interfaces, 0x7d1855) { SameInterfaces<ImportScene>(ctx, {0, 8}, Dialog::kIID); }

DIFF_TEST(NhoodImport_Init, 0x7d1fdc)
{
    SameInit<ImportScene>(ctx, [](ImportScene &s, void **out) { return s.Call<bool>(kInit, out, 1u, 2u); });
    HoodStands stands;
    const auto choose = [&](const std::string &what, uint32_t kind, uint32_t category, const Prepare &prepare = AsItIs) {
        Both<ImportScene>(ctx, what + " " + N(int32_t(kind)) + "_" + N(int32_t(category)), [&](ImportScene &s) {
            for (int itsKind = 0; itsKind < 10; ++itsKind)
                s.index["Script_" + N(itsKind) + "_2"] = "100" + N(itsKind);
            prepare(s);
            void *controls = nullptr;
            s.CallBool("Init", kInit, &controls, kind, category);
        });
    };
    for (uint32_t kind = 0; kind < 10; ++kind) {
        for (const uint32_t product : {9u, 10u, 11u})
            choose("product " + N(int32_t(product)), kind, 2, [&](ImportScene &s) { s.product = product; });
    }
    choose("no such category", 1, 3);
    choose("no index", 1, 2, [](ImportScene &s) { s.indexLoads = false; });
    choose("the default script", 1, 3, [](ImportScene &s) { s.scripts[Dialog::kDefaultScript] = &s.dialogScript; });
}

DIFF_TEST(NhoodImport_FillWindow, 0x7d35f1) // and 0x7d3fac
{
    HoodStands stands;
    const auto fill = [&](const std::string &what, const Prepare &prepare, bool withWindow = true) {
        Both<ImportScene>(ctx, what, [&](ImportScene &s) {
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("OnGenMessage5", kOnGenMessage5, withWindow ? s.Window().get() : nullptr, &message);
            s.Dump("filled");
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.Window().get(), &message);
        });
    };
    fill("everything", AsItIs);
    fill("again", [](ImportScene &s) {
        s.TakeAll();
        s.TakeNameDialog();
        s.d->mNameDialogControls = s.nameScript.controls.As<cIGZScriptableControlSet>();
    });
    fill("no properties", [](ImportScene &s) { s.hasStyle = false; });
    fill("only the font property", [](ImportScene &s) { s.style = {{"kListBoxFont", "f1"}}; });
    fill("no such font", [](ImportScene &s) { s.fontFound = false; });
    fill("no images", [](ImportScene &s) { s.imagesLoad = false; });
    fill("no default image", [](ImportScene &s) { s.defaultImageLoads = false; });
    fill("no list", [](ImportScene &s) { s.Remove(s.Window(), s.list); });
    fill("no caption", [](ImportScene &s) { s.Window().children.erase(Dialog::kCaption); });
    fill("no controls", [](ImportScene &s) {
        s.Window().parts.clear();
        s.defaultImageLoads = false;
    });
    fill("no window", [](ImportScene &s) { s.TakeAll(); }, false);
}

DIFF_TEST(NhoodImport_SetUpListBox, 0x7d1de3)
{
    HoodStands stands;
    const auto setUp = [&](const std::string &what, const Prepare &prepare, uint32_t id = Dialog::kList,
                           uint32_t iid = cITSWinListBox::kIid) {
        Both<ImportScene>(ctx, what, [&](ImportScene &s) {
            s.TakeAll();
            prepare(s);
            void *out = nullptr;
            s.CallBool("SetUpListBox", kSetUpListBox, id, iid, &out);
            Log("out " + Tag(out));
        });
    };
    setUp("the list", AsItIs);
    setUp("no arrows", [](ImportScene &s) { s.d->mListParts.mScrollbarArrows = nullptr; });
    setUp("no container", [](ImportScene &s) { s.d->mListParts.mScrollbarContainer = nullptr; });
    setUp("no thumb", [](ImportScene &s) { s.d->mListParts.mScrollbarThumb = nullptr; });
    setUp("another id", AsItIs, 0x4001);
    setUp("another interface", AsItIs, Dialog::kList, 0x1111);
    setUp("no window", [](ImportScene &s) { s.d->mWindow = nullptr; });
}

DIFF_TEST(NhoodImport_Keys, 0x7d1b21)
{
    HoodStands stands;
    for (const uint32_t key : {0x1bu, 0xdu, 0x1cu, 0xcu, 0u}) {
        for (const uint32_t id : {uint32_t(WindowMessage::kKeyChar), uint32_t(WindowMessage::kKeyDown)}) {
            for (const int32_t selected : {-1, 0, 1}) {
                Both<ImportScene>(ctx, "key " + Hex(key) + " of " + Hex(id) + " selected " + N(selected), [&](ImportScene &s) {
                    s.TakeAll();
                    s.TakeNameDialog();
                    s.list.rows = {"Sedona.sc4", "Mine.sc4"};
                    s.list.selected = selected;
                    WindowMessage message = Message(id, key, 5, 6);
                    s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.Window().get(), &message);
                });
            }
        }
    }
}

DIFF_TEST(NhoodImport_Buttons, 0x7d3a42)
{
    HoodStands stands;
    for (const uint32_t button : {0xc1u, 0xc2u, 0xc3u, 0xc4u}) {
        for (const bool withWindow : {true, false}) {
            Both<ImportScene>(ctx, "button " + Hex(button) + (withWindow ? "" : " no window"), [&](ImportScene &s) {
                s.TakeAll();
                s.TakeNameDialog();
                WindowMessage message = Message(WindowMessage::kCommand, nhood_preview::kCommandButtonClick, button);
                void *const window = withWindow ? s.Window().get() : nullptr;
                s.CallBool("OnButtonClick", kOnButtonClick, window, &message);
                s.CallBool("OnCommand", kOnCommand, window, &message);
                message.param1 ^= 1;
                s.CallBool("another command", kOnCommand, window, &message);
            });
        }
    }
}

DIFF_TEST(NhoodImport_SelectRow, 0x7d3d92)
{
    HoodStands stands;
    const auto select = [&](const std::string &what, int32_t row, const Prepare &prepare, uint32_t list = Dialog::kList) {
        Both<ImportScene>(ctx, what + ", row " + N(row), [&](ImportScene &s) {
            s.TakeAll();
            s.list.rows = {"Sedona.sc4", "My own terrain with a long name.sc4", ".sc4", "Driftwood.sc4"};
            s.list.selected = row;
            prepare(s);
            WindowMessage message = Message(WindowMessage::kCommand, nhood_preview::kCommandRowSelected, list);
            s.CallBool("OnCommand", kOnCommand, s.Window().get(), &message);
        });
    };
    for (const int32_t row : {-1, 0, 1, 2, 3, 4}) {
        select("selected", row, AsItIs);
        select("no button", row, [](ImportScene &s) { s.d->mAcceptButton = nullptr; });
        select("no picture control", row, [](ImportScene &s) { s.d->mPicture = nullptr; });
        select("no picture of it", row, [](ImportScene &s) { s.resourceFound = false; });
        select("no picture at all", row, [](ImportScene &s) {
            s.resourceFound = false;
            s.d->mDefaultImage = nullptr;
        });
        select("no folder", row, [](ImportScene &s) { s.options.clear(); });
        select("no window manager", row, [](ImportScene &s) { s.NoWindowManager(); });
        select("no list", row, [](ImportScene &s) { s.d->mList = nullptr; });
        select("another list", row, AsItIs, 0x4001);
    }
}

DIFF_TEST(NhoodImport_AskForName, 0x7d3007)
{
    HoodStands stands;
    const auto ask = [&](const std::string &what, const Prepare &prepare) {
        Both<ImportScene>(ctx, what, [&](ImportScene &s) {
            s.TakeAll();
            s.list.rows = {"Sedona.sc4", "Mine.sc4"};
            s.list.selected = 1;
            prepare(s);
            s.CallVoid("AskForNameAndDescription", kAskForName);
        });
    };
    ask("accepted", [](ImportScene &s) { s.TakeNameDialog(); });
    for (const uint32_t answer : {0u, 2u}) {
        ask("answered " + N(int32_t(answer)), [&](ImportScene &s) {
            s.TakeNameDialog();
            s.nameDialog.answer = answer;
        });
    }
    ask("no list", [](ImportScene &s) {
        s.TakeNameDialog();
        s.d->mList = nullptr;
    });
    ask("no row", [](ImportScene &s) {
        s.TakeNameDialog();
        s.list.selected = -1;
    });
    ask("no picture", [](ImportScene &s) {
        s.TakeNameDialog();
        s.resourceFound = false;
    });
    // The dialog of its own, played by the player.
    const auto play = [](ImportScene &s, std::function<void()> then) {
        s.modal = [&s, then = std::move(then)] {
            s.name.text = "a name";
            s.story.text = "a story";
            WindowMessage message = Message(WindowMessage::kCommand, nhood_preview::kCommandButtonClick, 13);
            const auto nameDialog = reinterpret_cast<uint8_t *>(U(s.d->mNameDialog.Get()) - 8);
            Log("clicked " + N(cc_test::CallSlot<bool>(nameDialog, 13, s.nameScript.window.get(), &message)));
            message.param2 = NameDialog::kAcceptButton;
            Log("accepted " + N(cc_test::CallSlot<bool>(nameDialog, 13, s.nameScript.window.get(), &message)));
            then();
        };
    };
    ask("its own dialog", [&](ImportScene &s) { play(s, [] {}); });
    ask("its own dialog, cancelled", [&](ImportScene &s) {
        play(s, [] {});
        s.modalAnswer = 0;
    });
    ask("its own dialog does not load", [&](ImportScene &s) { s.scripts.erase(NameDialog::kScript); });
    ask("its own dialog does not load, other controls", [&](ImportScene &s) {
        s.scripts.erase(NameDialog::kScript);
        s.d->mNameDialogControls = s.nameScript.controls.As<cIGZScriptableControlSet>();
    });
    Both<ImportScene>(ctx, "its own dialog twice, then closed", [&](ImportScene &s) {
        s.TakeAll();
        s.list.rows = {"Sedona.sc4", "Mine.sc4"};
        s.list.selected = 0;
        play(s, [] {});
        s.CallVoid("AskForNameAndDescription", kAskForName);
        s.CallVoid("again", kAskForName);
        WindowMessage message = Message(6);
        s.CallBool("OnGenMessage6", kOnGenMessage6, s.Window().get(), &message);
    });
}

DIFF_TEST(NhoodImport_FillList, 0x7d31ce)
{
    HoodStands stands;
    const auto fill = [&](const std::string &what, const Prepare &prepare) {
        for (const uint32_t flags : {2u, 3u}) {
            Both<ImportScene>(ctx, what + ", text " + N(int32_t(flags)), [&](ImportScene &s) {
                s.TakeAll();
                s.empty.window.flags = flags;
                prepare(s);
                s.CallVoid("FillList", kFillList);
            });
        }
    };
    fill("the terrains", AsItIs);
    fill("no terrains", [](ImportScene &s) { s.files.clear(); });
    fill("no terrains and no text", [](ImportScene &s) {
        s.files.clear();
        s.Remove(s.Window(), s.empty);
    });
    fill("no terrains, the text further down", [](ImportScene &s) {
        s.files.clear();
        s.Window().directParts.clear();
    });
    fill("other files", [](ImportScene &s) { s.files = {"a.png", "b.sc4.bak"}; });
    fill("no folder yet", [](ImportScene &s) { s.folderExists = false; });
    fill("no folder known", [](ImportScene &s) { s.options.clear(); });
    fill("no list", [](ImportScene &s) { s.d->mList = nullptr; });
}

DIFF_TEST(NhoodImport_LoadTerrainImage, 0x7d2679)
{
    HoodStands stands;
    const auto load = [&](const std::string &what, const char *name, const Prepare &prepare = AsItIs) {
        for (const bool typeFromName : {false, true}) {
            Both<ImportScene>(ctx, what + " '" + name + "' " + N(typeFromName), [&](ImportScene &s) {
                s.TakeAll();
                prepare(s);
                const cRZString given(name);
                void *image = nullptr;
                s.CallBool("LoadTerrainImage", kLoadTerrainImage, given.AsInterface(), &image, typeFromName);
                Log("image " + Tag(image));
            });
        }
    };
    for (const char *name : {"Sedona", "Driftwood", "Arbordale", "Abordale", "Mine", "", "sedona", "a terrain with a long name"})
        load("terrain", name);
    for (const char *type : {"Desert", "Temperate", "Dirt", "Concrete", "desert", "", "Sand"})
        load(std::string("type ") + type, "Mine", [&](ImportScene &s) {
            difftest::AllocationCounter counter;
            s.d->mTerrainType.FromChar(type);
            s.blocks += long(counter.Blocks());
        });
    load("no resource manager", "Mine",
         [](ImportScene &s) { s.services.erase({kPersistResourceManagerService, kPersistResourceManagerIid}); });
    load("no folder known", "Mine", [](ImportScene &s) { s.options.clear(); });
    load("no folder class", "Mine", [](ImportScene &s) { s.folderClassThere = false; });
    load("no extensions", "Mine", [](ImportScene &s) { s.hasExtensions = false; });
    load("no start", "Mine", [](ImportScene &s) { s.folderInits = false; });
    load("a bad path", "Mine", [](ImportScene &s) { s.folderTakesPath = false; });
    load("not added", "Mine", [](ImportScene &s) { s.segmentAdded = false; });
    load("no key", "Mine", [](ImportScene &s) { s.keyFound = false; });
    load("no resource", "Mine", [](ImportScene &s) { s.resourceFound = false; });
    load("no buffer", "Mine", [](ImportScene &s) { s.hasBuffer = false; });
    load("no image face", "Mine", [](ImportScene &s) { s.terrainPicture.faces.clear(); });
}

DIFF_TEST(NhoodImport_TerrainTypeOfFile, 0x7d2259)
{
    HoodStands stands;
    for (const char *file :
         {"Alpinloch.sc4", "Arbordale.sc4", "Abordale.sc4", "BrineyFjord.sc4", "CrystalSprings.sc4", "Driftwood.sc4",
          "IslaSegundo.sc4", "Pleasantview.sc4", "Veronaville.sc4", "Aridia.sc4", "OasisValley.sc4", "ViperCanyon.sc4",
          "Sedona.sc4", "Strangetown.sc4", "sEDONA.SC4", "driftWOOD.sc4", "arborDALE.sc4", "aborDALE.sc4", "Sedona", "",
          "Desert", "Mine.sc4"}) {
        Both<ImportScene>(ctx, std::string("terrain '") + file + "'", [&](ImportScene &s) {
            const cRZString name(file);
            cRZString type("before");
            s.CallBool("GetTerrainTypeOfFile", kGetTerrainTypeOfFile, name.AsInterface(), type.AsInterface());
            Log(std::string("type '") + type.ToChar() + "'");
        });
    }
}

DIFF_TEST(NhoodImport_Run, 0x7d2b4a)
{
    HoodStands stands;
    const auto run = [&](const std::string &what, uint32_t kind, const Prepare &prepare) {
        Both<ImportScene>(ctx, what + " of kind " + N(int32_t(kind)), [&](ImportScene &s) {
            s.TakeAll();
            s.d->mKind = kind;
            s.modalAnswer = 0x1234;
            prepare(s);
            Log("Run = " + Hex(s.Call<uint32_t>(kRun)));
        });
    };
    for (const uint32_t kind : {0u, 1u, 4u, 5u, 6u, 7u, 8u}) run("runs", kind, AsItIs);
    run("no caption format", 5, [](ImportScene &s) {
        difftest::AllocationCounter counter;
        s.d->mCaptionFormat.FromChar("");
        s.blocks += long(counter.Blocks());
    });
    run("no caption", 6, [](ImportScene &s) { s.Window().children.erase(Dialog::kCaption); });
    run("no picture", 1, [](ImportScene &s) { s.d->mPicture = nullptr; });
    run("no list", 1, [](ImportScene &s) { s.d->mList = nullptr; });
    run("moved", 1, [](ImportScene &s) { s.Window().Size(200, 101); });
    run("inside itself", 1, [](ImportScene &s) {
        s.modal = [&s] {
            s.modal = [] {};
            Log("inside = " + Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 4)));
            Log("then " + s.Running());
        };
    });
    run("no window", 1, [](ImportScene &s) { s.d->mWindow = nullptr; });
    run("no window manager", 1, [](ImportScene &s) { s.NoWindowManager(); });
    run("no main window", 1, [](ImportScene &s) { s.hasMainWindow = false; });
}

DIFF_TEST(NhoodImport_Center, 0x7d24e3)
{
    SameCenter<ImportScene>(ctx, kCenter, [](ImportScene &s, bool running) { s.d->mRunning = running; });
    SameCenter<ImportScene>(ctx, kCenter, [](ImportScene &s, bool running) {
        s.TakeNameDialog();
        s.d->mRunning = running;
    });
}

DIFF_TEST(NhoodImport_Getters, 0x7d1f63) // and 0x7d1fb9, 0x7d1f38, 0x7d1fa2
{
    HoodStands stands;
    for (const bool filled : {false, true}) {
        Both<ImportScene>(ctx, "getters " + N(filled), [&](ImportScene &s) {
            if (filled) s.TakeAll();
            AskText(s, "GetName", kGetName);
            AskText(s, "GetDescription", kGetDescription);
            AskText(s, "GetTerrainType", kGetTerrainType);
            AskText(s, "GetTerrainFile", kGetTerrainFile);
            cRZString path;
            Log("there is a file " + N(cc_test::CallSlot<bool>(s.Face(8), 5, path.AsInterface())));
            Log("thumbnail " + Tag(cc_test::CallSlot<void *>(s.Face(8), 8)) + " window " +
                Tag(cc_test::CallSlot<void *>(s.Face(8), 10)));
        });
    }
}

} // namespace nhood_import_test
