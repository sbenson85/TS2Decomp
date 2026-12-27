// Differential tests for the neighbourhood chooser (docs/subsystems/ui-game.md, "Neighbourhood chooser"):
//   - cTSWinProcNeighborhoodMainMenu (0x268 bytes, vtables 0xdf9358, +8 0xdf9414, +0xc 0xdf9428, +0x160 0xdf943c,
//     +0x164 0xdf9458) and the order of its grid, 0x7668ae
//
// Each scenario runs on an object the original built and on ours, in the world of tests/ui_winproc_neighborhood_fx.h. The
// cells are the original's on the original's side and ours on ours; tests/ui_winproc_neighborhood_thumbnail.cpp tests them.
//
// Narrowings: where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: 0x7668ae copies the
//     first one's file prefix once more than it needs (0x7668d0), 0x767c5c asks for the controller's mode twice (0x768159,
//     0x76816b), 0x768a31 asks for the main window before each use (0x768b28, 0x768b45).
//   - 0x766450 leaves mKind and mCategory unset (0x766545 stores +0x21c and 0x76654b +0x228, nothing between), and
//     +0x1d8 to +0x1e7 (0x766514 builds what is before, 0x76651f what is after): the first two are compared once Init set
//     them.
//   - 0x766a92 makes its generator with the seed -1 and seeds it from the time-stamp counter at 0x766af1, ours gives the
//     constructor that seed: the counter is the same on both sides, and the pictures chosen are compared.
//   - 0x7cf1ac, 0x7d0560 and 0x7d14be, other classes' constructors, and the grid's 0x747151, 0x746d79, 0x748af4, 0x74892f,
//     0x748c31 and 0x748b8a, which have tests of their own, are stood in on both sides.
#include "ui_winproc_neighborhood_fx.h"
#include "vt_pairs.h"

#include "gz/cGZScriptableControlSet.h"
#include "ts/cTSGameStateController.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/cGZWinGen.h"
#include "ui/cGZWinMsgBox.h"

#include <cstdint>
#include <functional>
#include <string>
#include <tuple>
#include <vector>

using namespace hoodfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodMainMenu+0", Menu::kOriginalVTable, &Menu::OwnVTable},
    {"cTSWinProcNeighborhoodMainMenu+8", Menu::kOriginalGridVTable, &Menu::OwnGridVTable},
    {"cTSWinProcNeighborhoodMainMenu+12", Menu::kOriginalMsgTargetVTable, &Menu::OwnMsgTargetVTable},
    {"cTSWinProcNeighborhoodMainMenu+352", Menu::kOriginalFaceVTable, &Menu::OwnFaceVTable},
    {"cTSWinProcNeighborhoodMainMenu+356", Menu::kOriginalMsgTarget2VTable, &Menu::OwnMsgTarget2VTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFace = 0x160, kTarget = 0x164;
constexpr uint32_t kScript = 0x778, kDefaultScript = 0x49001017;
constexpr uint32_t kModal = 0x1000;

int32_t I(size_t value) { return static_cast<int32_t>(value); }

// ---- the base grid -----------------------------------------------------------------------------------------------------

bool gGridHandles = false;

void __fastcall StandUpdateLayout(cITSWinProcGrid *face, void *)
{
    auto *const grid = reinterpret_cast<cTSWinProcGrid *>(U(face) - 8);
    Log("grid.UpdateLayout for " + N(I(CallSlot<uint32_t>(grid, 25))));
}
bool __fastcall StandAttached(cTSWinProcGrid *grid, void *, ifaces::cIGZWin *window, WindowMessage *)
{
    std::string line = "grid attached to " + NameOf(U(window)) + ", flags " + X(grid->mFlags) + ", layouts";
    for (int i = 0; i < 2; ++i)
        line += " " + N(I(grid->mRows[i])) + "/" + N(I(grid->mMaxCells[i])) + "/" + N(grid->mThumbMarginX[i]) + "/" +
                N(grid->mThumbMarginY[i]);
    Log(line);
    return gGridHandles;
}
bool __fastcall StandDetached(cTSWinProcGrid *grid, void *, ifaces::cIGZWin *window, WindowMessage *)
{
    Log("grid detached from " + NameOf(U(window)) + " with " + N(I(CallSlot<uint32_t>(grid, 25))));
    return gGridHandles;
}
bool GridAnswer(const char *what, ifaces::cIGZWin *window, const WindowMessage *message)
{
    Log(std::string("grid.") + what + "(" + NameOf(U(window)) + "," + X(message->id) + "," +
        X(static_cast<uint32_t>(message->param1)) + "," + X(static_cast<uint32_t>(message->param2)) + ")");
    return gGridHandles;
}
bool __fastcall StandCommand(cTSWinProcGrid *, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return GridAnswer("OnCommand", window, message);
}
bool __fastcall StandMessage(cTSWinProcGrid *, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return GridAnswer("DoWinProcMessage", window, message);
}
bool __fastcall StandGridCommand(cTSWinProcGrid *, void *, ifaces::cIGZWin *window, const WindowMessage *message)
{
    return GridAnswer("OnGridCommand", window, message);
}
template <class M> void *GridBody(M member, const void *table = cTSWinProcGrid::OwnVTable())
{
    return shape::VirtualMemberCode(member, static_cast<void *const *>(const_cast<void *>(table)));
}
struct MenuStands : HoodStands {
    shape::StandIn layoutOfGrid{0x747151, GridBody(&cTSWinProcGrid::UpdateLayout, cTSWinProcGrid::OwnGridVTable()),
                                &StandUpdateLayout};
    shape::StandIn attached{0x74892f, GridBody(&cTSWinProcGrid::OnGenMessage5), &StandAttached};
    shape::StandIn detached{0x748c31, GridBody(&cTSWinProcGrid::OnGenMessage6), &StandDetached};
    shape::StandIn command{0x748b8a, GridBody(&cTSWinProcGrid::OnCommand), &StandCommand};
    shape::StandIn message{0x746d79, GridBody(&cTSWinProcGrid::DoWinProcMessage), &StandMessage};
    shape::StandIn gridCommand{0x748af4, GridBody(&cTSWinProcGrid::OnGridCommand), &StandGridCommand};
};

// ---- the chooser's window ----------------------------------------------------------------------------------------------

struct CellPanel : Win {
    CellButton button{"cellButton", Thumbnail::kButton};
    Bitmap picture{"cellPicture", Thumbnail::kPicture}, frame{"cellFrame", Thumbnail::kFrame};
    TextEdit nameEdit{"cellName", Thumbnail::kName};
    explicit CellPanel(const std::string &label) : Win(label, 0x99) {}
};

struct MenuWorld : HoodWorld {
    Win host{"host", 0x55}, menu{"menu", 0x56};
    Bitmap shade{"shade", Menu::kShade}, upperLeft{"upperLeft", Menu::kUpperLeftPicture},
        lowerRight{"lowerRight", Menu::kLowerRightPicture}, background{"background", Menu::kBackground};
    Animation animation{"animation", Menu::kAnimation};
    TextControl caption{"caption", Menu::kCaption};
    Win frame{"frame", Menu::kFrame}, startPart{"startPart", Menu::kStartScreenPart}, gamePart{"gamePart", Menu::kInGamePart};
    CellButton close{"close", Menu::kCloseButton}, quit{"quit", Menu::kQuitButton};
    Obj createDialog{"createDialog"};
    Obj *createDialogObj = &createDialog;
    uint32_t kind = 1, category = 0;
    uint32_t madeByCreateDialog = 1;
    int cellsMade = 0;
    // What a scenario takes away once the window is there.
    bool globalsThere = true, cellsFail = false, winMgrFails = false, noToolbar = false, noServices = false, onlyOne = false;

    explicit MenuWorld(difftest::Context &ctx) : HoodWorld(ctx)
    {
        properties = {{"kUpperLeft", "0x11;0x12;0x13;"}, {"kLowerRight", "0x21;0x22;"}};
        layoutProperties = {{"ButtonThumbnailScript", "0x900"},
                            {"TipText_1_0", "134,65,0x7f3a262a"},
                            {"ThumbImage_1_0", "0x4321"},
                            {"TipText_4_2", "134,66,0x7f3a262a"},
                            {"ThumbImage_4_2", "0x4322"}};
        for (int itsKind = 1; itsKind <= 7; ++itsKind)
            for (int itsCategory : {0, 2}) layoutProperties["Script_" + N(itsKind) + "_" + N(itsCategory)] = "0x778";
        scripts[kScript] = &menu;
        scripts[kDefaultScript] = &menu;
        Add(host), Add(menu), Add(main);
        menu.parent = &host;
        menu.width = 800, menu.height = 600;
        menu.flags = 1; // visible, not modal
        frame.width = 850, frame.height = 640;
        close.window.flags = quit.window.flags = 2; // enabled
        Place(menu, shade), Place(menu, upperLeft), Place(menu, lowerRight), Place(menu, background);
        Place(menu, animation), Place(menu, caption), Place(menu, close), Place(menu, quit);
        for (Win *window : {&frame, &startPart, &gamePart}) {
            menu.children.push_back(window);
            Add(*window);
        }
        SetCaption(caption.window, "the places of %s");
        makePanel = [this] {
            difftest::NotCounted quiet;
            CellPanel &panel = Make<CellPanel>("cell" + N(cellsMade++));
            Add(panel);
            panel.parent = &menu;
            Place(panel, panel.button), Place(panel, panel.picture), Place(panel, panel.frame), Place(panel, panel.nameEdit);
            return static_cast<Win *>(&panel);
        };
        dialogs.GetObj<21>(createDialogObj);
        createDialog.On<3, 4>([this](const uint32_t *a) {
            auto &list = *reinterpret_cast<nhood_ui::SpecificationList *>(a[2]);
            Log("createDialog.Run(" + N(I(a[0])) + "," + N(I(a[1])) + "), " + N(I(list.size())) + " there");
            for (uint32_t i = 0; i < madeByCreateDialog; ++i) AddSpecification(list);
            *reinterpret_cast<uint32_t *>(a[3]) = madeByCreateDialog;
            return Bool(madeByCreateDialog != 0);
        });
        watched.push_back(&createDialog);
        AddHood(2, 1, "N002"), AddHood(3, 1, "n001"), AddHood(1, 1, "N003");
        current = hoods[0];
        for (uint16_t entry : {0x3f, 0x41, 0x42}) Text_(nhood_ui::kStringGroup, 0x86, entry, "text " + N(entry));
        Text_(nhood_ui::kStringGroup, 0x82, 0xb, "title"), Text_(nhood_ui::kStringGroup, 0x82, 0xc, "notice");
        Text_(nhood_ui::kStringGroup, 0x83, 0x19, "not the current one");
        Text_(nhood_ui::kStringGroup, 0x83, 0x21, "not the last one");
        Text_(nhood_ui::kStringGroup, 0xc9, 0x1c, "not the main one");
        listener = 0;
        gLog.clear();
    }
    void AddSpecification(nhood_ui::SpecificationList &list)
    {
        list.push_back(cRZAutoRefCount<cITSNewNeighborhoodSpecification>(
            Make<Specification>("given" + N(I(list.size()))).As<cITSNewNeighborhoodSpecification>()));
    }
    // What belongs to the main neighbourhoods.
    void AddOthers()
    {
        using Other = std::tuple<int, uint32_t, const char *, int>;
        for (const auto &[number, itsKind, prefix, itsCategory] :
             {Other{12, 2, "N002", 0}, Other{13, 3, "N002", 0}, Other{14, 4, "N002", 2}, Other{15, 4, "N002", 0},
              Other{16, 5, "N002", 0}, Other{17, 7, "N002", 0}, Other{18, 2, "N002", 0}, Other{19, 2, "N003", 0},
              Other{20, 2, "N009", 0}, Other{21, 6, "N002", 0}})
            AddHood(number, itsKind, prefix, itsCategory);
    }
    void Drop(Obj &control) { std::erase(menu.children, &control); }
    void TakeToolbar()
    {
        toolbarObj = nullptr;
        cells.Set(0x10cc28c, nullptr);
    }
};
using MenuVariants = std::vector<Variant<MenuWorld>>;
using MenuScenario = std::function<void(Subject<Menu> &, MenuWorld &)>;

void AsItIs(MenuWorld &) {}
void CompareMenu(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(MenuWorld &)> &tweak, const MenuScenario &scenario)
{
    CompareSides<Menu, MenuWorld>(ctx, what, expected, tweak, [&](Subject<Menu> &menu, MenuWorld &world) {
        gGridHandles = false;
        HoodWorld::listener = U(menu.get()) + kTarget;
        scenario(menu, world);
    });
}

void LogMenu(Menu *menu)
{
    Log(Names({menu->mPreviewControls.Get(), menu->mLearnControls.Get(), menu->mImportControls.Get(), menu->mShade.Get(),
               menu->mUpperLeft.Get(), menu->mLowerRight.Get(), menu->mMenuWindow.Get(), menu->mUnidentified260.Get()}) +
        ", dialogs " + N(static_cast<bool>(menu->mPreview)) + N(static_cast<bool>(menu->mLearn)) +
        N(static_cast<bool>(menu->mImport)));
    std::string line = "neighbourhoods";
    for (const auto &info : menu->mNeighborhoods) line += " " + HoodName(U(info.Get()));
    line += "; pictures";
    for (uint32_t id : menu->mUpperLeftImages) line += " " + X(id);
    line += " /";
    for (uint32_t id : menu->mLowerRightImages) line += " " + X(id);
    Log(line);
    Log("shown " + N(menu->mShown) + ", modal " + N(menu->mModal) + ", selected " + N(menu->mSelectedNumber) + " at " +
        N(I(menu->mSelectedIndex)) + ", size " + N(I(menu->mOriginalWidth)) + "," + N(I(menu->mOriginalHeight)) + ", go " +
        N(menu->mGoPending) + ", new " + N(I(menu->mNewCount)) + ", " + N(menu->mHasSpecifications) + " " +
        N(I(menu->mSpecifications.size())) + "/" + N(I(menu->mUnidentified248.size())) + ", clock " +
        N(menu->mSinceClick.IsRunning()) + "/" + N(I(static_cast<size_t>(menu->mSinceClick.mAccumulated))) + ", '" + menu->mCaptionFormat.mString + "'");
}
void LogSpecifications(Menu *menu)
{
    for (const auto &specification : menu->mSpecifications) {
        auto *const made = reinterpret_cast<Obj *>(specification.Get());
        Log("made " + NameOf(U(made)) + (made ? ", " + N(made->refs) + " references" : ""));
    }
}

// Builds the chooser's window as the game does.
void Open(Subject<Menu> &menu, MenuWorld &world)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    const bool opened = menu.CallFace<bool>(kFace, 3, static_cast<cIGZScriptableControlSet **>(controls.AsOut()), world.kind,
                                            world.category);
    Log("opened " + N(opened) + ", kind " + N(I(menu->mKind)) + "," + N(I(menu->mCategory)));
}
void OpenAndList(difftest::Context &ctx, Subject<Menu> &menu, MenuWorld &world)
{
    Open(menu, world);
    Member(ctx, menu, 0x76794d, &Menu::RefreshList);
    difftest::NotCounted quiet;
    gLog.clear();
}
void Send(Subject<Menu> &menu, MenuWorld &world, unsigned slot, WindowMessage message, bool window = true)
{
    const bool handled = menu.Call<bool>(slot, window ? &world.menu : nullptr, &message);
    Log("slot " + N(I(slot)) + ": " + N(handled));
}
void ClickCell(Subject<Menu> &menu, MenuWorld &world, uint32_t index)
{
    Send(menu, world, 13, Message(WindowMessage::kCommand, Thumbnail::kCommandCellClicked, index));
}
void Tick(Subject<Menu> &menu, MenuWorld &world) { Log("tick " + N(menu.Call<bool>(24, &world.menu))); }

// Gives the chooser the game's dialogs without their blocks, and takes them back.
void LendDialogs(Menu *menu, MenuWorld &world)
{
    menu->mPreview = world.preview.As<cITSWinProcNeighborhoodPreview>();
    menu->mLearn = world.learn.As<cITSWinProcNeighborhoodLearn>();
    menu->mImport = world.import.As<cITSWinProcNeighborhoodImport>();
}
void TakeDialogs(Menu *menu, MenuWorld &world)
{
    Put(U(&menu->mPreview), nullptr), Put(U(&menu->mLearn), nullptr), Put(U(&menu->mImport), nullptr);
    --world.preview.refs, --world.learn.refs, --world.import.refs;
}

} // namespace

DIFF_TEST(TSWinProcNeighborhoodMainMenu_Lifetime, 0x766450) // and 0x76662a, 0x766934, 0x76821a
{
    MenuStands stands;
    const std::function<void(Menu &, World &)> fill = [](Menu &menu, World &world) {
        Fill(world, menu.mPreview, "preview"), Fill(world, menu.mLearn, "learn"), Fill(world, menu.mImport, "import");
        Fill(world, menu.mPreviewControls, "previewControls"), Fill(world, menu.mLearnControls, "learnControls");
        Fill(world, menu.mImportControls, "importControls"), Fill(world, menu.mShade, "shade");
        Fill(world, menu.mUpperLeft, "upperLeft"), Fill(world, menu.mLowerRight, "lowerRight");
        Fill(world, menu.mMenuWindow, "window"), Fill(world, menu.mUnidentified260, "260");
        menu.mNeighborhoods.resize(2), menu.mUnidentified248.resize(1), menu.mSpecifications.resize(2);
        Fill(world, menu.mNeighborhoods[0], "info0"), Fill(world, menu.mNeighborhoods[1], "info1");
        Fill(world, menu.mUnidentified248[0], "248");
        Fill(world, menu.mSpecifications[0], "specification0"), Fill(world, menu.mSpecifications[1], "specification1");
        menu.mUpperLeftImages.assign(3, 4), menu.mLowerRightImages.assign(4, 5);
        menu.mCaptionFormat.mString = "a caption that is longer than the string's own room for text";
        CallSlot<void>(&menu.mProperties, 1, "key", "value");
    };
    CheckInterfaces<Menu>(ctx, "Menu", {cITSWinProcNeighborhoodMainMenu::kIID});
    CheckDeleting<Menu>(ctx, "Menu", fill);
    CheckLifetime<Menu>(ctx, "Menu", fill, [](const Menu &menu) {
        Log("nothing in it " + N(menu.mNeighborhoods.empty() && menu.mSpecifications.empty() && !menu.mMenuWindow));
        Log("selected " + N(menu.mSelectedNumber) + " at " + N(I(menu.mSelectedIndex)) + ", size " +
            N(I(menu.mOriginalWidth)) + "," + N(I(menu.mOriginalHeight)) + ", " + N(menu.mShown) + N(menu.mModal) +
            N(menu.mGoPending) + N(menu.mHasSpecifications) + " " + N(I(menu.mNewCount)) + " clock " +
            N(menu.mSinceClick.IsRunning()));
    });
}

DIFF_TEST(TSWinProcNeighborhoodMainMenu_Open, 0x7677b4) // and 0x769278, 0x769b01
{
    MenuStands stands;
    MenuVariants variants = {
        {"main ones", AsItIs},
        {"universities", [](MenuWorld &w) { w.kind = 2; }},
        {"templates", [](MenuWorld &w) { w.kind = 4, w.category = 2; }},
        {"no layout", [](MenuWorld &w) { w.layoutLoads = false; }},
        {"no script of its own", [](MenuWorld &w) { w.kind = 9; }},
        {"no default script", [](MenuWorld &w) { w.scripts.erase(kDefaultScript); }},
        {"no scripts", [](MenuWorld &w) { w.scriptsReport = false; }},
        {"no parent", [](MenuWorld &w) { w.menu.parent = nullptr; }},
        {"not attached", [](MenuWorld &w) { w.attachWorks = false; }},
        {"no caption", [](MenuWorld &w) { w.kind = 2, w.Drop(w.caption); }},
        {"no properties", [](MenuWorld &w) { w.haveProperties = false; }},
        {"no upper left ids", [](MenuWorld &w) { w.properties.erase("kUpperLeft"); }},
        {"no lower right ids", [](MenuWorld &w) { w.properties.erase("kLowerRight"); }},
        {"odd ids", [](MenuWorld &w) { w.properties = {{"kUpperLeft", "0x11;17;zz;0x12"}, {"kLowerRight", "1;;0x22;"}}; }},
        {"empty ids", [](MenuWorld &w) { w.properties = {{"kUpperLeft", ""}, {"kLowerRight", ";"}}; }},
        {"no message server", [](MenuWorld &w) { w.cells.Set(0x10f519c, nullptr); }},
        {"no shade", [](MenuWorld &w) { w.Drop(w.shade); }},
        {"no upper left", [](MenuWorld &w) { w.Drop(w.upperLeft); }},
        {"no lower right", [](MenuWorld &w) { w.Drop(w.lowerRight); }},
        {"no background", [](MenuWorld &w) { w.Drop(w.background); }},
        {"no animation", [](MenuWorld &w) { w.Drop(w.animation); }},
    };
    for (const auto &variant : variants) {
        for (bool gridAnswers : {false, true}) {
            CompareMenu(ctx, "open: " + variant.name + N(gridAnswers), "opened", variant.tweak,
                        [&](Subject<Menu> &menu, MenuWorld &world) {
                            gGridHandles = gridAnswers;
                            menu->mUpperLeftImages.assign(2, 1), menu->mLowerRightImages.assign(2, 1);
                            for (int i = 0; i < 2; ++i) {
                                menu->mRows[i] = menu->mMaxCells[i] = 9;
                                menu->mThumbMarginX[i] = menu->mThumbMarginY[i] = 9;
                            }
                            Open(menu, world);
                            LogMenu(menu.get());
                            Log("window " + NameOf(U(menu.CallFace<void *>(kFace, 5))));
                            if (!menu->mMenuWindow) return;
                            menu->mSinceClick.Restart();
                            menu->mNeighborhoods.resize(3);
                            Fill(world, menu->mPreviewControls, "previewControls");
                            Fill(world, menu->mLearnControls, "learnControls");
                            Fill(world, menu->mImportControls, "importControls");
                            Log("detached " + N(menu.Call<bool>(7, &world.menu, nullptr)));
                            LogMenu(menu.get());
                        });
        }
    }
    CompareMenu(ctx, "open: nowhere to put the controls", "opened 0", AsItIs, [](Subject<Menu> &menu, MenuWorld &) {
        Log("opened " + N(menu.CallFace<bool>(kFace, 3, static_cast<void *>(nullptr), 3u, 4u)) + " " + N(I(menu->mKind)) +
            "," + N(I(menu->mCategory)));
    });
}

DIFF_TEST(TSWinProcNeighborhoodMainMenu_List, 0x76794d) // and 0x767175
{
    MenuStands stands;
    const MenuVariants variants = {
        {"as it is", AsItIs},
        {"empty", [](MenuWorld &w) { w.hoods.clear(), w.current = nullptr; }},
        {"no globals", [](MenuWorld &w) { w.globalsThere = false; }},
        {"no manager", [](MenuWorld &w) { w.managerObj = nullptr; }},
        {"no controller", [](MenuWorld &w) { w.controllerObj = nullptr; }},
        {"none current", [](MenuWorld &w) { w.current = nullptr; }},
        {"another current", [](MenuWorld &w) { w.current = w.hoods[2]; }},
        {"lists unknown", [](MenuWorld &w) { w.listsKnown = false; }},
        {"many", [](MenuWorld &w) { // more than std::sort's short cut takes
             for (int i = 0; i < 45; ++i) w.AddHood(200 + i, 1, "M" + N(100 + i * 37 % 45));
         }},
    };
    for (const auto &variant : variants) {
        for (uint32_t kind = 1; kind <= 7; ++kind) {
            for (uint32_t category : {0u, 2u}) {
                CompareMenu(
                    ctx, "list: " + variant.name + ", kind " + N(I(kind)) + "," + N(I(category)), "grid.UpdateLayout",
                    [&](MenuWorld &w) {
                        w.AddOthers();
                        variant.tweak(w);
                        w.kind = kind, w.category = category;
                        if (!w.globalsThere) w.cells.Set(0x10cc288, nullptr);
                    },
                    [&](Subject<Menu> &menu, MenuWorld &world) {
                        menu->mKind = world.kind, menu->mCategory = world.category;
                        menu->mSelectedNumber = 5;
                        for (int times = 0; times < 2; ++times) Member(ctx, menu, 0x76794d, &Menu::RefreshList);
                        LogMenu(menu.get());
                        Log("items " + N(I(menu.Call<uint32_t>(25))));
                    });
            }
        }
    }
}

DIFF_TEST(TSWinProcNeighborhoodMainMenu_ComesBefore, 0x7668ae)
{
    HoodStands stands;
    HoodWorld world(ctx);
    for (const char *prefix : {"N001", "n001", "N002", "", "N01", "zzzz", "N001_a", "_", "Z"}) world.AddHood(1, 1, prefix);
    std::vector<Hood *> all = world.hoods;
    all.push_back(nullptr);
    for (Hood *a : all) {
        for (Hood *b : all) {
            auto *const first = reinterpret_cast<cITSNeighborhoodInfo *>(a);
            auto *const second = reinterpret_cast<cITSNeighborhoodInfo *>(b);
            const bool original = ctx.Original<bool(__stdcall *)(void *, void *)>(0x7668ae)(first, second);
            Expect(ctx, original, Menu::ComesBefore(first, second), "comes before");
        }
    }
}

DIFF_TEST(TSWinProcNeighborhoodMainMenu_Cells, 0x7687e7) // and 0x766975, 0x76774d
{
    MenuStands stands;
    const MenuVariants variants = {
        {"as it is", AsItIs},
        {"templates", [](MenuWorld &w) { w.kind = 4, w.category = 2; }},
        {"no texts", [](MenuWorld &w) { w.kind = 3; }},
        {"no layout", [](MenuWorld &w) { w.layoutLoads = false; }},
        {"no window", [](MenuWorld &w) { w.makePanel = nullptr; }},
        {"no script", [](MenuWorld &w) { w.cellsFail = true; }},
    };
    for (const auto &variant : variants) {
        CompareMenu(ctx, "cells: " + variant.name, "cell made", variant.tweak, [&](Subject<Menu> &menu, MenuWorld &world) {
            OpenAndList(ctx, menu, world);
            menu->mSelectedNumber = 2;
            if (world.cellsFail) world.scriptsReport = false;
            Menu::GridCell cells[2];
            for (Menu::GridCell &cell : cells) {
                const bool made = menu.Call<bool>(28, &world.menu, &cell);
                Log("cell made " + N(made) + " " + NameOf(U(cell.mWindow.Get())) + N(static_cast<bool>(cell.mWinProc)));
            }
            for (uint32_t item = 0; item < menu->mNeighborhoods.size() + 1; ++item) {
                const Menu::GridCell &cell = cells[item & 1];
                const bool filled = menu.Call<bool>(27, &cell, item);
                Log("filled " + N(filled));
                if (filled) Log("with " + N(I(reinterpret_cast<Thumbnail *>(cell.mWinProc.Get())->mIndex)));
            }
            for (Menu::GridCell &cell : cells) menu.Call<void>(35, &cell);
            Menu::GridCell noThumbnail; // a procedure of another kind, and none
            noThumbnail.mWinProc = world.Make<Obj>("other").As<cIGZWinProc>();
            Log("filled " + N(menu.Call<bool>(27, &noThumbnail, 0u)));
            menu.Call<void>(35, &noThumbnail);
            noThumbnail.mWinProc = nullptr;
            Log("filled " + N(menu.Call<bool>(27, &noThumbnail, 0u)));
            menu.Call<void>(35, &noThumbnail);
        });
    }
}

DIFF_TEST(TSWinProcNeighborhoodMainMenu_Show, 0x768a31)
{
    MenuStands stands;
    using Controller = cTSGameStateController;
    const MenuVariants variants = {
        {"the first screen", [](MenuWorld &w) { w.mode = Controller::kModeNeighborhoodChooser; }},
        {"coming to it", [](MenuWorld &w) { w.mode = Controller::kModeEnteringChooser; }},
        {"on a lot", [](MenuWorld &w) { w.mode = Controller::kModeLot; }},
        {"in a neighbourhood", AsItIs},
        {"on a lot, universities", [](MenuWorld &w) { w.kind = 2, w.mode = Controller::kModeLot; }},
        {"downtowns, none there", [](MenuWorld &w) { w.kind = 3, w.current = w.hoods[2]; }},
        {"downtowns, no main one", [](MenuWorld &w) { w.kind = 3, w.current = &w.AddHood(40, 2, "N010"); }},
        {"downtowns, none current", [](MenuWorld &w) { w.kind = 3, w.current = nullptr; }},
        {"no caption's text", [](MenuWorld &w) { w.kind = 2, w.SetCaption(w.caption.window, ""); }},
        {"no controller", [](MenuWorld &w) { w.controllerObj = nullptr, w.cells.Set(0x10cc2a8, nullptr); }},
        {"no window manager", [](MenuWorld &w) { w.winMgrFails = true; }},
        {"no main window", [](MenuWorld &w) { w.mainWindow = nullptr; }},
        {"in the middle", [](MenuWorld &w) { w.menu.left = 112, w.menu.top = 83; }},
        {"in the middle but for x", [](MenuWorld &w) { w.menu.left = 111, w.menu.top = 83; }},
        {"wider than the screen", [](MenuWorld &w) { w.menu.width = 1100; }},
        {"no parent", [](MenuWorld &w) { w.menu.parent = nullptr; }},
        {"no frame", [](MenuWorld &w) { w.Drop(w.frame); }},
        {"no lists of pictures", [](MenuWorld &w) { w.properties.clear(); }},
    };
    for (const auto &variant : variants) {
        for (int way = 0; way < 4; ++way) {
            const bool modal = (way & 1) != 0, learn = (way & 2) != 0;
            CompareMenu(ctx, "show: " + variant.name + ", way " + N(way), "shown",
                        [&](MenuWorld &w) {
                            w.AddOthers();
                            variant.tweak(w);
                            w.modalResult = Menu::kClose;
                        },
                        [&](Subject<Menu> &menu, MenuWorld &world) {
                            Open(menu, world);
                            if (world.winMgrFails) world.winMgrService = nullptr;
                            menu->mHasSpecifications = true;
                            world.AddSpecification(menu->mSpecifications);
                            menu->mUnidentified248.resize(2);
                            menu.CallFace<void>(kFace, 4, Junk(modal), Junk(learn));
                            LogMenu(menu.get());
                            menu.CallFace<void>(kFace, 4, Junk(modal), Junk(learn)); // again: it may be there
                            LogMenu(menu.get());
                        });
        }
    }
    CompareMenu(ctx, "show: quit from the modal one", "post 0x", [](MenuWorld &w) { w.modalResult = Menu::kQuit; },
                [](Subject<Menu> &menu, MenuWorld &world) {
                    Open(menu, world);
                    menu.CallFace<void>(kFace, 4, Junk(true), Junk(false));
                });
    CompareMenu(ctx, "show: no window", "shown 0", AsItIs, [](Subject<Menu> &menu, MenuWorld &) {
        menu.CallFace<void>(kFace, 4, Junk(true), Junk(true));
        LogMenu(menu.get());
    });
}

DIFF_TEST(TSWinProcNeighborhoodMainMenu_Pictures, 0x766a92)
{
    MenuStands stands;
    const MenuVariants variants = {
        {"as it is", AsItIs},
        {"no upper left control", [](MenuWorld &w) { w.Drop(w.upperLeft); }},
        {"no images", [](MenuWorld &w) { w.missingImages = {0x11, 0x12, 0x13, 0x21, 0x22}; }},
        {"no upper left", [](MenuWorld &w) { w.properties.erase("kUpperLeft"); }},
        {"no lower right", [](MenuWorld &w) { w.properties.erase("kLowerRight"); }},
        {"many", [](MenuWorld &w) {
             std::string ids;
             for (int i = 1; i < 90; ++i) ids += X(static_cast<uint32_t>(i)) + ";";
             w.properties = {{"kUpperLeft", ids}, {"kLowerRight", ids}};
         }},
    };
    for (const auto &variant : variants) {
        for (int random : {0, 0x1999, 0x199a, 0x7fff}) {
            CompareMenu(ctx, "pictures: " + variant.name + ", " + N(random), "done",
                        [&](MenuWorld &w) {
                            variant.tweak(w);
                            w.random = random;
                        },
                        [&](Subject<Menu> &menu, MenuWorld &world) {
                            Open(menu, world);
                            Member(ctx, menu, 0x766a92, &Menu::ShowRandomPictures);
                            Log("done");
                        });
        }
    }
}

DIFF_TEST(TSWinProcNeighborhoodMainMenu_Messages, 0x766d6a) // and 0x7682c5, 0x7689af, 0x766bfc
{
    MenuStands stands;
    const MenuVariants variants = {
        {"as it is", AsItIs},
        {"no close button", [](MenuWorld &w) { w.Drop(w.close); }},
        {"close disabled", [](MenuWorld &w) { w.close.window.flags = 0; }},
        {"no frame", [](MenuWorld &w) { w.Drop(w.frame); }},
        {"in the middle", [](MenuWorld &w) {
             w.menu.left = 112, w.menu.top = 83;
             w.frame.left = -25, w.frame.top = -20;
         }},
        {"too high", [](MenuWorld &w) { w.menu.left = 112, w.menu.top = 80; }},
        {"too far left", [](MenuWorld &w) { w.menu.left = 110, w.menu.top = 83; }},
        {"no shade", [](MenuWorld &w) { w.Drop(w.shade); }},
    };
    for (const auto &variant : variants) {
        for (int with = 0; with < 4; ++with) {
            const bool modal = (with & 1) != 0, dialogs = (with & 2) != 0;
            CompareMenu(ctx, "messages: " + variant.name + N(with), "grid.DoWinProcMessage",
                        [&](MenuWorld &w) {
                            variant.tweak(w);
                            w.menu.flags |= kModal; // so that closing it shows
                        },
                        [&](Subject<Menu> &menu, MenuWorld &world) {
                            Open(menu, world);
                            gGridHandles = modal;
                            menu->mModal = modal;
                            if (dialogs) LendDialogs(menu.get(), world);
                            for (uint32_t key : {0x1bu, 0xdu})
                                Send(menu, world, 3, Message(WindowMessage::kKeyChar, key));
                            Send(menu, world, 3, Message(cGZWinGen::kPaintMessage));
                            Send(menu, world, 3, Message(cGZWinGen::kPaintMessage)); // moved already
                            Send(menu, world, 3, Message(WindowMessage::kKeyDown, 0x1b));
                            world.main.width = 1280;
                            Member(ctx, menu, 0x7682c5, &Menu::Recenter);
                            Member(ctx, menu, 0x7682c5, &Menu::Recenter);
                            for (bool on : {true, false}) Member(ctx, menu, 0x7689af, &Menu::Shade, on);
                            if (dialogs) TakeDialogs(menu.get(), world);
                        });
        }
    }
    CompareMenu(ctx, "recenter: no main window", "preview.Center", AsItIs, [&](Subject<Menu> &menu, MenuWorld &world) {
        Open(menu, world);
        world.mainWindow = nullptr;
        LendDialogs(menu.get(), world);
        Member(ctx, menu, 0x7682c5, &Menu::Recenter);
        TakeDialogs(menu.get(), world);
    });
    for (uint32_t type : {Menu::kMsgShowNotice, Menu::kMsgRecenter, Menu::kMsgOpenLearn, 0x1234u}) {
        for (int with = 0; with < 3; ++with) { // a standard message, the same without a toolbar, another kind of message
            CompareMenu(ctx, "message " + X(type) + N(with), "handled", AsItIs, [&](Subject<Menu> &menu, MenuWorld &world) {
                Open(menu, world);
                if (with == 1) world.TakeToolbar();
                Obj &message = world.Make<Obj>("message");
                {
                    difftest::NotCounted quiet;
                    if (with != 2) message.faces[cIGZMessage2Standard::kIid] = &message;
                    message.On<4, 0>([type](const uint32_t *) { return type; });
                }
                Log("handled " + N(menu.CallFace<bool>(kTarget, 3, &message)));
            });
        }
    }
}

DIFF_TEST(TSWinProcNeighborhoodMainMenu_Clicks, 0x7698b9) // and 0x769cd6, 0x769847
{
    MenuStands stands;
    // The time between two clicks and after them; the stopwatch counts milliseconds here.
    for (uint64_t between : {uint64_t{1}, uint64_t{250}, uint64_t{251}}) {
        CompareMenu(ctx, "clicks " + N(I(static_cast<size_t>(between))) + " apart", "clock 1", AsItIs,
                    [&](Subject<Menu> &menu, MenuWorld &world) {
                        OpenAndList(ctx, menu, world);
                        {
                            difftest::NotCounted quiet;
                            world.preview.during = [&menu] { Log("preview clock " + N(menu->mSinceClick.IsRunning())); };
                        }
                        ClickCell(menu, world, 1);
                        LogMenu(menu.get());
                        Tick(menu, world);
                        world.counter += between;
                        ClickCell(menu, world, 2);
                        LogMenu(menu.get());
                        Tick(menu, world);
                        LogMenu(menu.get());
                        ClickCell(menu, world, 99);
                        LogMenu(menu.get());
                        menu->mSelectedNumber = 5;
                        ClickCell(menu, world, menu->mNeighborhoods.size()); // one past the last
                        LogMenu(menu.get());
                        ClickCell(menu, world, 0);
                        world.counter += between;
                        Tick(menu, world);
                        LogMenu(menu.get());
                        Tick(menu, world);
                    });
    }
    CompareMenu(ctx, "go without a window", "go 1", AsItIs, [](Subject<Menu> &menu, MenuWorld &world) {
        menu->mGoPending = true;
        Tick(menu, world);
        LogMenu(menu.get());
    });
    // The cell that makes a new one.
    const MenuVariants variants = {
        {"yes", [](MenuWorld &w) { w.dialogAnswer = cGZWinMsgBox::kButtonYes; }},
        {"answer 2", [](MenuWorld &w) { w.dialogAnswer = 2; }},
        {"answer 4", [](MenuWorld &w) { w.dialogAnswer = 4; }},
        {"answer 0", [](MenuWorld &w) { w.dialogAnswer = 0; }},
        {"no picture", [](MenuWorld &w) { w.dialogAnswer = cGZWinMsgBox::kButtonYes, w.missingImages = {0xccc30045}; }},
        {"no toolbar", [](MenuWorld &w) { w.noToolbar = true; }},
        {"universities", [](MenuWorld &w) { w.kind = 2; }},
        {"three of them", [](MenuWorld &w) { w.kind = 5, w.category = 2, w.madeByCreateDialog = 3; }},
        {"cancelled", [](MenuWorld &w) { w.kind = 2, w.madeByCreateDialog = 0; }},
        {"no dialog", [](MenuWorld &w) { w.kind = 2, w.createDialogObj = nullptr; }},
    };
    for (const auto &variant : variants) {
        CompareMenu(ctx, "a new one: " + variant.name, "slot 13",
                    [&](MenuWorld &w) {
                        w.import.choice = cITSWinProcNeighborhoodImport::kCreate;
                        variant.tweak(w);
                    },
                    [&](Subject<Menu> &menu, MenuWorld &world) {
                        OpenAndList(ctx, menu, world);
                        if (world.noToolbar) world.TakeToolbar();
                        ClickCell(menu, world, menu->mNeighborhoods.size() - 1);
                        LogMenu(menu.get());
                        LogSpecifications(menu.get());
                    });
    }
    for (bool gridAnswers : {false, true}) { // and in a modal chooser
        const auto tweak = [&](MenuWorld &w) { w.menu.flags |= gridAnswers ? kModal : 0; };
        CompareMenu(ctx, "buttons" + N(gridAnswers), "grid.OnGridCommand", tweak, [&](Subject<Menu> &menu, MenuWorld &world) {
            OpenAndList(ctx, menu, world);
            gGridHandles = gridAnswers;
            {
                difftest::NotCounted quiet;
                world.learn.during = [&menu] { Log("clock " + N(menu->mSinceClick.IsRunning())); };
            }
            Send(menu, world, 13, Message(WindowMessage::kCommand, 0x287259f6, 0xa3)); // the grid's
            for (uint32_t id : {uint32_t{Menu::kLearnButton}, uint32_t{Menu::kCloseButton}, uint32_t{Menu::kQuitButton},
                                uint32_t{Menu::kOtherQuitButton}, 0xa1u, 0xa6u}) {
                for (bool window : {true, false}) {
                    menu->mSinceClick.Restart();
                    world.counter += 40;
                    Send(menu, world, 39, Message(WindowMessage::kCommand, 0x287259f6, id), window);
                    Log("clock " + N(menu->mSinceClick.IsRunning()) + "/" +
                        N(I(static_cast<size_t>(menu->mSinceClick.mAccumulated))));
                }
            }
        });
    }
}

DIFF_TEST(TSWinProcNeighborhoodMainMenu_Dialogs, 0x769055) // and 0x7691a7, 0x768dd0, 0x76773b
{
    MenuStands stands;
    // Its argument is not used.
    const auto runPreview = [&](Subject<Menu> &menu) { Member(ctx, menu, 0x769055, &Menu::RunPreview, 0x99u); };
    enum Change { kKept, kAnother, kNone, kWindowGone };
    for (uint32_t choice = 0; choice < 4; ++choice) {
        for (Change change : {kKept, kAnother, kNone, kWindowGone}) {
            CompareMenu(ctx, "preview: choice " + N(I(choice)) + ", change " + N(change), "preview.Run",
                        [&](MenuWorld &w) {
                            w.preview.choice = choice;
                            w.previewKeeps = change == kKept || change == kWindowGone;
                            w.previewAnswers = change == kAnother ? w.hoods[2] : nullptr;
                        },
                        [&](Subject<Menu> &menu, MenuWorld &world) {
                            OpenAndList(ctx, menu, world);
                            menu->mSelectedIndex = 1;
                            menu->mSelectedNumber = 3;
                            menu->mSinceClick.Restart();
                            if (change == kWindowGone) world.preview.during = [&menu] { menu->mMenuWindow = nullptr; };
                            runPreview(menu);
                            LogMenu(menu.get());
                            if (change != kKept) return;
                            world.preview.choice = 3; // again: with the same dialog
                            runPreview(menu);
                            menu.Call<bool>(7, &world.menu, nullptr); // and it goes
                            LogMenu(menu.get());
                        });
        }
    }
    for (uint32_t choice = 0; choice < 3; ++choice) {
        for (bool haveTutorials : {true, false}) {
            CompareMenu(ctx, "learn: choice " + N(I(choice)) + N(haveTutorials), "learn.Run",
                        [&](MenuWorld &w) {
                            w.learn.choice = choice;
                            if (!haveTutorials) w.tutorialsObj = nullptr;
                        },
                        [&](Subject<Menu> &menu, MenuWorld &world) {
                            Open(menu, world);
                            const auto logTutorial = [&] {
                                Log("tutorial " + NameOf(U(Member(ctx, menu, 0x76773b, &Menu::GetSelectedTutorial))));
                            };
                            logTutorial();
                            for (int times = 0; times < 2; ++times) Member(ctx, menu, 0x7691a7, &Menu::RunLearn);
                            logTutorial();
                            LogMenu(menu.get());
                            menu.Call<bool>(7, &world.menu, nullptr);
                            LogMenu(menu.get());
                        });
        }
    }
    const MenuVariants imports = {
        {"as it is", AsItIs},
        {"no terrain", [](MenuWorld &w) { w.terrainFile.clear(); }},
        {"no terrain, no class", [](MenuWorld &w) { w.terrainFile.clear(), w.haveSpecificationClass = false; }},
    };
    for (const auto &variant : imports) {
        for (uint32_t choice = 0; choice < 3; ++choice) {
            CompareMenu(ctx, "import: " + variant.name + ", choice " + N(I(choice)), "import.Run",
                        [&](MenuWorld &w) {
                            variant.tweak(w);
                            w.import.choice = choice;
                        },
                        [&](Subject<Menu> &menu, MenuWorld &world) {
                            Open(menu, world);
                            for (int times = 0; times < 2; ++times) Member(ctx, menu, 0x768dd0, &Menu::RunImport);
                            LogMenu(menu.get());
                            LogSpecifications(menu.get());
                            menu.Call<bool>(7, &world.menu, nullptr);
                            LogMenu(menu.get());
                        });
        }
    }
    CompareMenu(ctx, "import: a null specification first", "import.Run", [](MenuWorld &w) { w.import.choice = 1; },
                [&](Subject<Menu> &menu, MenuWorld &world) {
                    Open(menu, world);
                    menu->mSpecifications.resize(1);
                    Member(ctx, menu, 0x768dd0, &Menu::RunImport);
                    LogMenu(menu.get());
                });
}

DIFF_TEST(TSWinProcNeighborhoodMainMenu_Actions, 0x767c5c) // and 0x7676e1, 0x76770d
{
    MenuStands stands;
    using Controller = cTSGameStateController;
    const MenuVariants variants = {
        {"as it is", AsItIs},
        {"modal", [](MenuWorld &w) { w.menu.flags |= kModal; }},
        {"the current one", [](MenuWorld &w) { w.current = w.hoods[1]; }},
        {"the current one, on a lot", [](MenuWorld &w) { w.current = w.hoods[1], w.mode = Controller::kModeLot; }},
        {"on a lot", [](MenuWorld &w) { w.mode = Controller::kModeLot; }},
        {"what belongs to it is current", [](MenuWorld &w) { w.current = &w.AddHood(30, 2, "n001"); }},
        {"none current", [](MenuWorld &w) { w.current = nullptr; }},
        {"no controller", [](MenuWorld &w) { w.controllerObj = nullptr; }},
        {"no toolbar", [](MenuWorld &w) { w.noToolbar = true, w.current = w.hoods[1]; }},
        {"only that one", [](MenuWorld &w) { w.current = nullptr, w.onlyOne = true; }},
        {"no UI services", [](MenuWorld &w) { w.noServices = true; }},
        {"no tutorials", [](MenuWorld &w) { w.tutorialsObj = nullptr; }},
    };
    for (const auto &variant : variants) {
        for (uint32_t action = 0; action < 7; ++action) {
            for (int32_t selected : {3, 77}) {
                CompareMenu(ctx, "action: " + variant.name + ", " + N(I(action)) + " on " + N(selected), "done", variant.tweak,
                            [&](Subject<Menu> &menu, MenuWorld &world) {
                                OpenAndList(ctx, menu, world);
                                if (world.noToolbar) world.TakeToolbar();
                                if (world.noServices) world.haveServices = false;
                                if (world.onlyOne) menu->mNeighborhoods.resize(1);
                                menu->mSelectedNumber = selected;
                                LendDialogs(menu.get(), world);
                                Member(ctx, menu, 0x767c5c, &Menu::DoAction, action);
                                Log("done");
                                LogMenu(menu.get());
                                TakeDialogs(menu.get(), world);
                            });
            }
        }
    }
    // What to make new ones from.
    for (int with = 0; with < 4; ++with) {
        CompareMenu(ctx, "create " + N(with), "done", AsItIs, [&](Subject<Menu> &menu, MenuWorld &world) {
            Open(menu, world);
            for (int i = 0; i < 3; ++i) world.AddSpecification(menu->mSpecifications);
            if (with == 1) menu->mSpecifications[0] = nullptr;
            if (with == 2) menu->mSpecifications[1] = nullptr;
            menu->mHasSpecifications = with != 3;
            for (uint32_t i = 0; i < 3; ++i) {
                cITSNewNeighborhoodSpecification *specification = nullptr;
                const bool found = Member(ctx, menu, 0x76770d, &Menu::GetSpecification, &specification, i);
                Log("specification " + N(found) + " " + NameOf(U(specification)));
                if (specification) specification->Release();
            }
            for (uint32_t count : {0u, 1u, 3u}) {
                menu->mNewCount = count;
                Member(ctx, menu, 0x767c5c, &Menu::DoAction, uint32_t{Menu::kCreate});
            }
            Log("done");
            LogSpecifications(menu.get());
        });
    }
    CompareMenu(ctx, "the selected one", "hood3", AsItIs, [&](Subject<Menu> &menu, MenuWorld &) {
        for (int32_t number : {3, 77}) {
            for (uint32_t iid : {cTSNeighborhoodInfo::kInterfaceId, 0x999u}) {
                menu->mSelectedNumber = number;
                void *out = nullptr;
                const bool found = Member(ctx, menu, 0x7676e1, &Menu::GetSelectedNeighborhood, iid, &out);
                Log("selected " + N(found) + " " + NameOf(U(out)));
                if (out) CallSlot<uint32_t>(out, 2);
            }
        }
    });
}
