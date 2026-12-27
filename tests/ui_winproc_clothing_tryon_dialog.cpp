// Differential tests for cTSWinProcClothingTryOnDialog (lane 261226z; src/ui/cTSWinProcClothingTryOnDialog.h), the dialog
// where a sim picks what it wears of one category: every slot of its own on its three faces, and its factory. The world, how
// the sides are run and what is compared: tests/ui_clothing_dialogs_fx.h; what it shares with the sewing dialogs' tests:
// tests/ui_sewing_dialogs_fx.h; the testing options: tests/ui_winproc_clothing_tryon_grid_fx.h. The class has no adapters:
// "directly" is the body in our vtable. The grid is a fake except where the window's arrival makes it
// (ClothingTryOn_WindowComesAndGoes, ClothingTryOn_Show); its own tests are in tests/ui_winproc_clothing_tryon_grid.cpp.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared. The original calls them for example in
//    OnGenMessage5 0x6d5656: 0x6d5879; SelectionChanged 0x6d4632: 0x6d46e6; Bind 0x6d4e51: 0x6d4f2c; UpdateControls
//    0x6d545c: 0x6d5630.
//  - 0x6d3a89 (the constructor): mPart (+0x24) is not compared before something sets it: the original leaves it unset
//    (0x6d3adc stores +0x20 and 0x6d3ae3 +0x28, nothing between). DEVIATION(init) in the source.
// Preconditions (the original reads through these unchecked):
//  - 0x6d5656 (OnGenMessage5): the outfit, when the window has the grid's host (0x6d5823-0x6d583f), and the property
//    manager, with the testing cheats on (0x6d5784-0x6d578f).
//  - 0x6d545c (UpdateControls): the outfit (0x6d5630-0x6d563f). 0x6d4632 (SelectionChanged): the outfit, while there is a
//    grid (0x6d46e6-0x6d46f5).
//  - 0x6d4e51 (Bind): the sim's object and its file (0x6d4f2c-0x6d4f55).
//  - 0x6d4632 (SelectionChanged): mPart is the tops, the bottoms or the whole body, as Bind and the buttons leave it. With
//    another part the original puts nothing on (0x6d4726-0x6d4740); ours would take it for the tops.
//  - Bool arguments are 0 or 1: 0x6d4632 (SelectionChanged) tests the low byte (0x6d463f).

#include "ui_winproc_clothing_tryon_grid_fx.h"

#include "fuzz_helpers.h"
#include "ui/cTSWinProcClothingTryOnDialog.h"

namespace clothing_test {
namespace {

using Dialog = cTSWinProcClothingTryOnDialog;
using namespace nTSCASCore;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcClothingTryOnDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcClothingTryOnDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcClothingTryOnDialog+c", Dialog::kOriginalObjectDialogVTable, &Dialog::OwnObjectDialogVTable},
};
REGISTER_VT_PAIRS(kVtPairs);
constexpr std::pair<uint32_t, uint32_t> kFaces[] = {{0, Dialog::kOriginalVTable},
                                                    {8, Dialog::kOriginalFaceVTable},
                                                    {0xc, Dialog::kOriginalObjectDialogVTable}};

Entry Primary(uint32_t rva, int slot) { return InTable(rva, 0, slot, Dialog::OwnVTable()); }
Entry OnFace(uint32_t rva, int slot) { return InTable(rva, 8, slot, Dialog::OwnFaceVTable()); }
Entry OnObjectDialog(uint32_t rva, int slot) { return InTable(rva, 0xc, slot, Dialog::OwnObjectDialogVTable()); }

const Entry kConstructor{0x6d3a89, 0, -1, &cTSWinProcClothingTryOnDialog_Constructor};
const Entry kDeletingDestructor = Primary(0x6d3dc7, 5);
const Entry kQueryInterface = Primary(0x6d4270, 0);
const Entry kOnGenMessage5 = Primary(0x6d5656, 6);
const Entry kOnGenMessage6 = Primary(0x6d5bae, 7);
const Entry kOnButtonClick = Primary(0x6d58de, 25);
const Entry kLoadWindows = Primary(0x6d4147, 27);
const Entry kAcceptChanges = Primary(0x6d4235, 28);
const Entry kCancelChanges = Primary(0x6d4211, 29);
const Entry kEnableAccept = Primary(0x6d3f8e, 30);
const Entry kUpdateControls = Primary(0x6d545c, 31);
const Entry kLayoutGrid = Primary(0x6d5379, 32);
const Entry kIsOwned = OnFace(0x6d412f, 5);
const Entry kSelectionChanged = OnFace(0x6d4632, 6);
const Entry kSetTarget = OnObjectDialog(0x6d4e43, 5);
const Entry kBind = OnObjectDialog(0x6d4e51, 6);
const Entry kShow = OnObjectDialog(0x6d523e, 8);
const Entry kAccept = OnObjectDialog(0x6d3e27, 9);
const Entry kMarkClosed = OnObjectDialog(0x6d4e3b, 10);
const Entry kGetName = OnObjectDialog(0x6d40d5, 11);

// The grid. Its clothes are skins of the world's. fakes: cITSWinProcClothingTryOnGrid
struct GridThing : Thing {
    std::vector<uint32_t> clothes, selected; // instances

    GridThing() : Thing("grid")
    {
        using G = cITSWinProcClothingTryOnGrid;
        Get(&G::GetKeys, [this](const uint32_t *a) {
            auto *out = reinterpret_cast<KeyVector *>(a[0]);
            out->clear();
            for (const uint32_t instance : clothes) {
                const SkinThing &skin = *gWorld->skins.at(instance);
                if ((skin.parts & a[1]) != 0 && (skin.ages & a[2]) != 0 && (skin.genders & a[3]) != 0)
                    out->push_back(skin.key);
            }
            return 0u;
        });
        Get(&G::GetSelected, [this](const uint32_t *a) {
            for (const uint32_t instance : selected) reinterpret_cast<KeyVector *>(a[0])->push_back(SkinKeyOf(instance));
            return 0u;
        });
        Spy(&G::SelectKeys, "SelectKeys");
        Spy(&G::SetPart, "SetPart");
        Spy(&G::SetThumbnailScript, "SetThumbnailScript");
        Spy(&G::SetLayout, "SetLayout");
        Spy(&G::Refresh, "Refresh");
    }
};

struct TryOnScene : SewingScene<Dialog> {
    TestingOptions testing{*this};
    GridThing grid;
    WindowThing gridWindow{"gridWindow", Dialog::kGridWindow};
    Thing gridHost{"gridHost"};

    TryOnScene(difftest::Context &context, int whichSide, bool directRoute)
        : SewingScene(context, whichSide, directRoute, kConstructor, kDeletingDestructor)
    {
        const InFake inFake;
        for (Thing *t : {static_cast<Thing *>(&grid), static_cast<Thing *>(&gridWindow), &gridHost}) Know(*t);
        d->mPart = kPartTop; // left as the memory was by the original's constructor
        HostWindow(gridHost, gridWindow);
        int number = 1;
        for (const char *key : {"kClothingBinTopsThumbnail", "kClothingBinBodyThumbnail", "kClothingBinBottomsThumbnail",
                                "kClothingBinNumTopRows", "kClothingBinNumTopColumns", "kClothingBinNumBodyRows",
                                "kClothingBinNumBodyColumns", "kClothingBinNumBottomRows", "kClothingBinNumBottomColumns"})
            gNumbers[key] = number++;
        for (const auto &[instance, parts] : {std::pair{0x11, kPartTop}, {0x12, kPartTop}, {0x21, kPartBottom},
                                              {0x22, kPartBottom}, {0x23, kPartBottom}, {0x31, kPartBody},
                                              {0x32, kPartBody}})
            NewSkin(uint32_t(instance), parts);
        skins[0x23]->genders = 1; // not the sim's
    }

    // The grid the window's arrival made: its settings and clothes. A fake's name else.
    std::string GridText() const
    {
        if (d->mGrid.Get() == nullptr || names.count(d->mGrid.Get()) != 0) return RefText(d->mGrid);
        const auto &made = static_cast<const cTSWinProcClothingTryOnGrid &>(*d->mGrid.Get());
        return "made: part=" + Hex(made.mPart) + " script=" + Hex(made.mThumbnailScript) + " flags=" +
               N(made.mAllowDeselect) + N(made.mShowAll) + N(made.mMultiSelect) + N(made.mSelectWorn) + " owner=" +
               Tag(made.mOwner) + " layout=" + N(made.mRows[0]) + "," + N(made.mMaxCells[0]) + " window=" +
               RefText(made.mWindow) + " keys=" + KeysText(&made.mKeys) + " shown=" + KeysText(&made.mShown) +
               " selected=" + N(int32_t(made.mSelected.size()));
    }
    std::string Worn() const
    {
        std::string text;
        for (const auto &[where, keys] : outfit.keys) text += Hex(where.first) + "/" + Hex(where.second) + KeysText(&keys);
        return text;
    }
    std::string Fields() override
    {
        return "window=" + RefText(d->mWindow) + " outfit=" + RefText(d->mOutfit) + " busy=" + N(d->mBusy) + " category=" +
               Hex(d->mCategory) + " part=" + Hex(d->mPart) + " separates=" + N(d->mHasSeparates) + " state=" +
               Hex(d->mState) + " target=" + Tag(d->mTarget) + " bound=" + Tag(d->mBoundObject) + " properties=" +
               N(int32_t(d->mProperties.mProperties.size())) + "\n  tops=" + KeysOf(d->mSelectedTops) + " bottoms=" +
               KeysOf(d->mSelectedBottoms) + " bodies=" + KeysOf(d->mSelectedBodies) + " owned=" + KeysOf(d->mOwned) +
               "\n  worn " + Worn() + "\n  grid " + GridText();
    }
    std::string AtModal() override { return "busy=" + N(d->mBusy) + " state=" + Hex(d->mState) + " " + GridText(); }

    void TakeOutfit() { d->mOutfit = outfit.As<cITSSimOutfitData>(); }
    void TakeGrid()
    {
        d->mGrid = grid.As<cITSWinProcClothingTryOnGrid>();
        grid.clothes = {0x11, 0x12, 0x21, 0x22, 0x31, 0x32};
    }
    void TakeAll()
    {
        TakeWindow();
        TakeOutfit();
        TakeGrid();
        TakeTarget();
    }
    void Select(Dialog::KeyList &list, uint32_t instance)
    {
        Counted([&] { list.push_back(SkinKeyOf(instance)); });
    }
    void FillWindow()
    {
        window.directParts[{Dialog::kGridWindow, cIGZWinProcHost::kIID}] = &gridHost;
        for (const uint32_t id : {Dialog::kButtonTops, Dialog::kButtonBottoms, Dialog::kButtonBodies, 0xecc70003u})
            NewWindow("button" + Hex(id), id, window);
    }
};

void Run(difftest::Context &ctx, const std::string &what, const std::function<void(TryOnScene &)> &body)
{
    Both<TryOnScene>(ctx, what, body);
}

// ---- Lifetime and the faces -----------------------------------------------------------------------------------------

DIFF_TEST(ClothingTryOn_Lifetime, 0x6d3a89)
{
    Stands stands;
    Run(ctx, "constructed", [](TryOnScene &s) {
        s.Dump("new");
        s.LogTables(kFaces);
    });
    const auto fill = [](TryOnScene &s) {
        s.TakeAll();
        s.OwnIt(1);
        s.OwnIt(2);
        s.Select(s.d->mSelectedTops, 3);
        s.Select(s.d->mSelectedBottoms, 4);
        s.Select(s.d->mSelectedBodies, 5);
    };
    DestroyedByEither<TryOnScene, Dialog>(ctx, 0x6d3c60, &cTSWinProcClothingTryOnDialog_Destructor, kDeletingDestructor,
                                          fill);
    Run(ctx, "destroyed with properties", [&](TryOnScene &s) {
        fill(s);
        s.AddProperty();
    });
}

DIFF_TEST(ClothingTryOn_Create, 0x6d3fab)
{
    Stands stands;
    Run(ctx, "created", [](TryOnScene &s) { MadeByFactory(s, 0x6d3fab, &Dialog::Create, Dialog::kOriginalFaceVTable); });
}

DIFF_TEST(ClothingTryOn_QueryInterface, 0x6d4270) // and the other faces' thunks 0x6d42bc and 0x6d42c4
{
    Stands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSObjectDialog::kIID, cITSWinProcClothingTryOnDialog::kIid,
                               cIGZWinProc::kIid, 0xdeadbeefu})
        Run(ctx, "iid " + Hex(iid), [&](TryOnScene &s) { AskEveryFace(s, kQueryInterface, iid); });
}

DIFF_TEST(ClothingTryOn_ObjectDialogFace, 0x6d4e43)
{
    Stands stands;
    Run(ctx, "states", [](TryOnScene &s) { WalkStates(s, {kSetTarget, kMarkClosed, kAccept, kCancelChanges}); });
}

DIFF_TEST(ClothingTryOn_Face, 0x6d412f)
{
    Stands stands;
    Run(ctx, "face", [](TryOnScene &s) {
        s.TakeOutfit();
        s.d->mCategory = kCategoryFormal;
        AskOwned(s, kIsOwned);
        Log("outfit " + Tag(cc_test::CallSlot<void *>(s.Face(8), 3)) + " category " +
            Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 4)) + " dialog " + Tag(cc_test::CallSlot<void *>(s.Face(8), 7)));
    });
}

DIFF_TEST(ClothingTryOn_EnableAccept, 0x6d3f8e)
{
    Stands stands;
    Run(ctx, "accept", [](TryOnScene &s) {
        for (const uint32_t enabled : {0u, 1u}) s.CallVoid("without a window", kEnableAccept, enabled);
        s.TakeWindow();
        for (const uint32_t enabled : {0u, 1u}) s.CallVoid("with one", kEnableAccept, enabled);
    });
}

DIFF_TEST(ClothingTryOn_GetName, 0x6d40d5)
{
    Stands stands;
    const NameStatic name(ctx, 0x10dd834, 0x10dd854);
    Run(ctx, "name", [](TryOnScene &s) { AskName(s, kGetName); });
}

// ---- The window -----------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingTryOn_WindowComesAndGoes, 0x6d5656)
{
    Stands stands;
    WindowMessage message = Message(0);
    Run(ctx, "no window", [&](TryOnScene &s) {
        s.CallBool("comes", kOnGenMessage5, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 11; ++variant) {
        Run(ctx, "variant " + N(variant), [&](TryOnScene &s) {
            s.TakeOutfit();
            s.d->mCategory = kCategoryFormal;
            s.d->mPart = variant == 1 ? kPartBody : kPartBottom;
            for (const uint32_t instance : {0x11u, 0x21u, 0x31u, 0x11u}) s.offered.push_back(s.skins.at(instance));
            s.offered.insert(s.offered.begin() + 1, nullptr);
            if (variant != 2) s.FillWindow();
            if (variant == 3) s.offered.clear();
            if (variant == 4) s.TakeGrid(); // of the last time
            if (variant == 5) s.outfit.species = 4;
            if (variant == 6) s.testing.cheats = true;
            if (variant == 7) s.testing.cheats = s.testing.hasOption = true;
            if (variant == 8) s.testing.cheats = s.testing.hasOption = s.testing.value = true;
            if (variant == 9) s.testing.hasOption = s.testing.value = true;
            if (variant == 10) s.window.children.erase(Dialog::kButtonBottoms);
            s.OwnIt(1);
            s.AddProperty();
            s.CallBool("comes", kOnGenMessage5, s.window.get(), &message);
            s.Dump("came");
            s.CallBool("goes", kOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(ClothingTryOn_LoadWindows, 0x6d4147)
{
    Stands stands;
    for (int variant = 0; variant < 7; ++variant) {
        Run(ctx, "variant " + N(variant), [&](TryOnScene &s) {
            if (variant == 1) s.TakeWindow();
            if (variant == 2) s.scriptLoads = false;
            if (variant == 3) s.scriptHasSet = false;
            if (variant == 4) s.scriptHasWindow = false;
            if (variant == 5) s.window.faces.erase(cIGZWinProcHost::kIID);
            if (variant == 6) s.hostAnswer = false;
            if (variant != 0) s.window.parent = &s.oldParent;
            s.CallBool("LoadWindows", kLoadWindows);
        });
    }
}

DIFF_TEST(ClothingTryOn_Show, 0x6d523e)
{
    Stands stands;
    for (int variant = 0; variant < 9; ++variant) {
        Run(ctx, "variant " + N(variant), [&](TryOnScene &s) {
            s.TakeTarget();
            s.TakeOutfit();
            s.FillWindow();
            s.outfit.Put(kPartTop, kCategoryTryOn, {0x12});
            for (const auto &[instance, skin] : s.skins) s.offered.push_back(skin);
            if (variant == 1) s.scriptLoads = false;
            if (variant == 2) s.d->mBusy = true;
            if (variant == 3) s.cells.Set(kCellWinMgr, 0u);
            if (variant == 4) s.hasMainWindow = false;
            if (variant == 5) s.d->mPart = kPartBody;
            if (variant == 6) s.d->mPart = kPartBottom;
            if (variant == 7) s.d->mHasSeparates = true;
            if (variant == 8) { // the grid needs one
                s.cells.Set(kCellToolbar, 0u);
                s.window.directParts.erase({Dialog::kGridWindow, cIGZWinProcHost::kIID});
            }
            s.CallBool("Show", kShow);
        });
    }
}

// ---- Commands -------------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingTryOn_OnButtonClick, 0x6d58de)
{
    Stands stands;
    for (const uint32_t button : {Dialog::kButtonAccept, Dialog::kButtonCancel, Dialog::kButtonTops, Dialog::kButtonBottoms,
                                  Dialog::kButtonBodies, 0xecc70003u, 0xecc6ffffu, 0u}) {
        for (const bool hasWindow : {true, false}) {
            Run(ctx, "button " + Hex(button) + N(hasWindow), [&](TryOnScene &s) {
                s.TakeAll();
                WindowMessage message = Message(0, kCommandButton, button);
                s.CallBool("OnButtonClick", kOnButtonClick, hasWindow ? s.window.get() : nullptr, &message);
                // And through the window procedure's slot (0x62d007), which is folded with other classes'.
                void *window = hasWindow ? s.window.get() : nullptr;
                Log("OnCommand " + N(cc_test::CallSlot<bool>(s.object, 13, window, &message)));
            });
        }
    }
    Run(ctx, "another command", [](TryOnScene &s) {
        s.TakeAll();
        WindowMessage message = Message(0, 0x1234, Dialog::kButtonCancel);
        Log("OnCommand " + N(cc_test::CallSlot<bool>(s.object, 13, s.window.get(), &message)));
    });
}

DIFF_TEST(ClothingTryOn_LayoutGrid, 0x6d5379)
{
    Stands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartHair}) {
        for (const bool hasGrid : {true, false}) {
            Run(ctx, "layout " + Hex(part) + N(hasGrid), [&](TryOnScene &s) {
                s.TakeAll();
                if (!hasGrid) s.d->mGrid = nullptr;
                s.d->mPart = part;
                s.CallVoid("LayoutGrid", kLayoutGrid);
            });
        }
    }
}

DIFF_TEST(ClothingTryOn_UpdateControls, 0x6d545c)
{
    Stands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartHair}) {
        for (int variant = 0; variant < 10; ++variant) {
            Run(ctx, "part " + Hex(part) + " variant " + N(variant), [&](TryOnScene &s) {
                s.TakeAll();
                s.d->mPart = part;
                s.d->mHasSeparates = true;
                if (variant == 1) s.d->mWindow = nullptr;
                if (variant == 2) s.d->mGrid = nullptr;
                if (variant == 3) s.grid.clothes = {0x11, 0x31}; // no bottoms
                if (variant == 4) s.grid.clothes = {0x22, 0x31}; // no tops
                if (variant == 5) s.grid.clothes = {0x23};       // another gender's
                if (variant == 6) s.d->mHasSeparates = false;
                if (variant == 7) s.outfit.Put(part, kCategoryTryOn, {0x11});
                if (variant == 8) s.grid.clothes = {0x31}, s.outfit.Put(kPartBody, kCategoryTryOn, {0x31});
                if (variant == 9) s.outfit.Put(part, kCategoryFormal, {0x11}), s.grid.clothes = {0x11, 0x21};
                s.CallVoid("UpdateControls", kUpdateControls);
            });
        }
    }
}

// ---- Trying on ------------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingTryOn_SelectionChanged, 0x6d4632)
{
    Stands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody}) {
        for (const bool forget : {false, true}) {
            for (int variant = 0; variant < 7; ++variant) {
                Run(ctx, "part " + Hex(part) + N(forget) + N(variant), [&](TryOnScene &s) {
                    s.TakeAll();
                    s.d->mPart = part;
                    if (variant < 4) {
                        s.Select(s.d->mSelectedTops, 0x11);
                        s.Select(s.d->mSelectedBottoms, 0x21);
                        s.Select(s.d->mSelectedBottoms, 0x22);
                        s.Select(s.d->mSelectedBodies, 0x31);
                    }
                    for (const uint32_t each : {kPartTop, kPartBottom, kPartBody, kPartHair})
                        s.outfit.Put(each, kCategoryTryOn, {0x32}), s.outfit.Put(each, kCategoryFormal, {0x32});
                    s.grid.selected = {0x12, 0x32};
                    if (variant == 1) s.d->mGrid = nullptr;
                    if (variant == 2) s.grid.selected.clear();
                    if (variant >= 4) s.grid.selected.clear();
                    if (variant == 5) s.grid.clothes.clear(); // nothing to fall back on
                    if (variant == 6) s.grid.clothes = {0x23, 0x22, 0x32, 0x12};
                    s.CallVoid("SelectionChanged", kSelectionChanged, uint32_t(forget));
                });
            }
        }
    }
}

// A visit: buttons and choices in the grid in any order. mPart stays one of the three, as the buttons leave it.
DIFF_TEST(ClothingTryOn_RandomVisit, 0x6d4632)
{
    Stands stands;
    const std::vector<uint32_t> buttons{Dialog::kButtonAccept, Dialog::kButtonTops, Dialog::kButtonBottoms,
                                        Dialog::kButtonBodies};
    std::map<uint32_t, int> changes; // of the selection, by the part shown
    int fallbacks = 0;               // with nothing selected of what there is
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Run(ctx, "seed " + N(int32_t(seed)), [&](TryOnScene &s) {
            std::mt19937 rng(seed);
            s.TakeAll();
            s.d->mHasSeparates = rng() % 2 != 0;
            const std::vector<uint32_t> all = s.grid.clothes;
            for (int step = 0; step < 10; ++step) {
                std::vector<uint32_t> &some = rng() % 2 != 0 ? s.grid.selected : s.grid.clothes;
                some.clear();
                for (const uint32_t instance : all)
                    if (rng() % 2 != 0) some.push_back(instance);
                if (rng() % 3 != 0) {
                    ++changes[s.d->mPart];
                    if (s.grid.selected.empty() && !s.grid.clothes.empty()) ++fallbacks;
                    s.CallVoid("SelectionChanged", kSelectionChanged, uint32_t(rng() % 2));
                } else {
                    WindowMessage message = Message(0, kCommandButton, buttons[rng() % buttons.size()]);
                    s.CallBool("OnButtonClick", kOnButtonClick, s.window.get(), &message);
                }
                Log("worn " + s.Worn());
            }
        });
    }
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody})
        fuzz::RequireOccurred(ctx, ("the selection changed of part " + Hex(part)).c_str(), uint64_t(changes[part]), 40);
    fuzz::RequireOccurred(ctx, "nothing selected", uint64_t(fallbacks), 8);
}

// ---- The choice and Bind --------------------------------------------------------------------------------------------

DIFF_TEST(ClothingTryOn_AcceptChanges, 0x6d4235)
{
    Stands stands;
    for (const int variant : {0, 1, 2}) {
        Run(ctx, "variant " + N(variant), [&](TryOnScene &s) {
            s.TakeAll();
            if (variant == 1) s.d->mWindow = nullptr;
            if (variant == 2) s.d->mOutfit = nullptr;
            s.CallBool("AcceptChanges", kAcceptChanges);
        });
    }
}

DIFF_TEST(ClothingTryOn_Bind, 0x6d4e51)
{
    Stands stands;
    const auto dress = [](TryOnScene &s) {
        s.TakeTarget();
        uint32_t instance = 0x100;
        for (uint32_t part = 1; part <= 0x40; part <<= 1) {
            for (const uint32_t category : {kCategoryCasual1, kCategoryFormal, kCategoryTryOn}) {
                s.outfit.Put(part, category, {instance, instance + 1});
                instance += 2;
            }
        }
        for (const uint32_t owned : {0x31u, 0x11u, 0x31u}) s.Own(owned);
        s.Own(0x51, false);
    };
    for (int variant = 0; variant < 12; ++variant) {
        Run(ctx, "variant " + N(variant), [&](TryOnScene &s) {
            dress(s);
            s.machine[0] = 0;
            s.d->mState = 3;
            if (variant == 1) s.d->mTarget = nullptr;
            if (variant == 2) s.cells.Set(kCellGlobals, 0u);
            if (variant == 3) s.hasObjects = false;
            if (variant == 4) s.objectFound = false;
            if (variant == 5) s.hasFamilies = false;
            if (variant == 6) s.target.faces.clear();
            if (variant == 7) s.outfitLoads = false;
            if (variant == 8) s.outfit.keys.clear();
            if (variant == 9) s.hasFamily = false;
            if (variant == 10) s.TakeOutfit(); // of the last time
            if (variant == 11) s.OwnIt(0x77);
            s.BindTo(kBind);
        });
    }
    for (const int category : {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}) {
        Run(ctx, "category " + N(category), [&](TryOnScene &s) {
            dress(s);
            s.d->mHasSeparates = category == 3;
            s.machine[0] = static_cast<int16_t>(category);
            s.BindTo(kBind);
        });
    }
    Run(ctx, "no object", [](TryOnScene &s) {
        s.TakeTarget();
        s.CallVoid("Bind", kBind, 0u, U(s.operand));
    });
}

} // namespace
} // namespace clothing_test
