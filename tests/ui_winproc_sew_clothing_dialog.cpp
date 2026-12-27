// Differential tests for cTSWinProcSewClothingDialog (lane 261224zl; src/ui/cTSWinProcSewClothingDialog.h), the sewing
// machine's catalog of clothes: every slot of its own on its three faces, its helpers, and its factory. The world, how the
// sides are run and what is compared: tests/ui_clothing_dialogs_fx.h; the sewing machine and what both sewing dialogs'
// tests share: tests/ui_sewing_dialogs_fx.h. The grid is a fake except where the window's arrival makes it
// (SewClothing_WindowComesAndGoes, SewClothing_Show); its own tests are in tests/ui_winproc_sew_clothing_grid.cpp.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared. The original calls them, or reads a
//    property, for example in Dress 0x70fe98: 0x70ffd2, 0x70ffdb, 0x70ffe4, 0x70ffed; PickDefaultKey 0x710407: 0x71045c,
//    0x710464, 0x710471; AgeOrGenderChanged 0x7109c4: 0x710a44, 0x710a4c, 0x710a59; SelectionChanged 0x710c29: 0x710c7d;
//    StoreChoice 0x71106d: 0x7110ac; Bind 0x71118d: 0x7111f2, 0x7111fa, 0x711221; Show 0x711766: 0x7117bb, 0x7117d8;
//    UpdateControls 0x711a0a: 0x711a61, 0x711a69, 0x711a76, and 0x711d8a, whose list it only throws away (ours does not
//    ask for it); OnGenMessage5 0x711da2: 0x711f2b. The other functions call none themselves.
//  - mPart (+0x4c), mSpecies, mAges and mGenders (+0x98 to +0xa0) are not compared before something sets them: the
//    original's constructor (0x70fa3a) never writes them: it goes from +0x48 at 0x70fa9c to +0x50 at 0x70fa9f and from
//    +0x94 at 0x70fae4 to +0xa4 at 0x70faea. DEVIATION(init) in the source.
//  - A sim whose hair list is there but empty: the original's Bind takes the list's length less one as 16 bits, so it
//    reads element 0xffff, about 1 MiB past the start (0x7114dd-0x7114e4); ours leaves the hair unset. cTSSimOutfitData
//    keeps no empty list for a part it is asked for.
//  - FindServoHair (0x710707) holds a reference on the skin catalog while it asks it (0x71072a, 0x710818); ours does not.
//    The cached getter keeps the catalog alive, and references are compared as net counts.
// Preconditions (the original reads through these unchecked):
//  - Bind: the class object service makes both outfits (0x7113c4-0x7113d2, 0x71148c-0x7114a0), and the sim has a sim
//    object (0x71141b-0x71143c).
//  - UpdateControls: the sim view, while there is a zoom to set (0x711c53-0x711c5e).
//  - PickDefaultKey: the outfit, while there is a grid (0x71042b-0x71045c).
//  - SelectionChanged and AgeOrGenderChanged: mPart is the tops, the bottoms or the whole body. With another part the
//    original leaves the lists of selected clothes alone (0x710c80-0x710cd0, 0x710aed-0x710b04); ours takes it for the
//    tops.
//  - Bool arguments are 0 or 1: SelectionChanged tests the low byte (0x710c36).
//
// testselect: src/ui/SewingDialogShared.size.cpp

#include "ui_sewing_dialogs_fx.h"

#include "cas/cTSSkinFilters.h"
#include "fuzz_helpers.h"
#include "ui/cTSWinProcSewClothingDialog.h"

namespace clothing_test {
namespace {

using Dialog = cTSWinProcSewClothingDialog;
using A = cTSWinProcSewClothingDialogAdapters;
using namespace nTSCASCore;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSewClothingDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcSewClothingDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcSewClothingDialog+c", Dialog::kOriginalObjectDialogVTable, &Dialog::OwnObjectDialogVTable},
};
REGISTER_VT_PAIRS(kVtPairs);
constexpr std::pair<uint32_t, uint32_t> kFaces[] = {{0, Dialog::kOriginalVTable},
                                                    {8, Dialog::kOriginalFaceVTable},
                                                    {0xc, Dialog::kOriginalObjectDialogVTable}};

const Entry kConstructor{0x70fa3a, 0, -1, &cTSWinProcSewClothingDialog_Constructor};
const Entry kDeletingDestructor{0x70fe1e, 0, 5, Code(&A::DeletingDestructor)};
const Entry kQueryInterface{0x710b2d, 0, 0, Code(&A::QueryInterface)};
const Entry kOnGenMessage5{0x711da2, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x71265a, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnButtonClick{0x7122f3, 0, 25, Code(&A::OnButtonClick)};
const Entry kLoadWindows{0x7108a7, 0, 27, Code(&A::LoadWindows)};
const Entry kAcceptChanges{0x710998, 0, 28, Code(&A::AcceptChanges)};
const Entry kCancelChanges{0x710971, 0, 29, Code(&A::CancelChanges)};
const Entry kAgeOrGenderChanged{0x7109c4, 0, 30, Code(&A::AgeOrGenderChanged)};
const Entry kShowTab{0x7118e5, 0, 31, Code(&A::ShowTab)};
const Entry kPickDefaultKey{0x710407, 0, 33, Code(&A::PickDefaultKey)};
const Entry kDress{0x70fe98, 0, 34, Code(&A::Dress)};
const Entry kUpdateControls{0x711a0a, 0, 35, Code(&A::UpdateControls)};
const Entry kLayoutGrid{0x711917, 0, 36, Code(&A::LayoutGrid)};
const Entry kIsOwned{0x710885, 8, 6, Code(&A::IsOwned)};
const Entry kSelectionChanged{0x710c29, 8, 7, Code(&A::SelectionChanged)};
const Entry kSetTarget{0x711059, 0xc, 5, Code(&A::SetTarget)};
const Entry kBind{0x71118d, 0xc, 6, Code(&A::Bind)};
const Entry kShow{0x711766, 0xc, 8, Code(&A::Show)};
const Entry kAccept{0x70fe81, 0xc, 9, Code(&A::Accept)};
const Entry kMarkClosed{0x71104e, 0xc, 10, Code(&A::MarkClosed)};
const Entry kGetName{0x71082b, 0xc, 11, Code(&A::GetName)};
const Entry kStoreChoice{0x71106d, 0, -1, Code(&A::StoreChoice)};
const Entry kFindServoHair{0x710707, 0, -1, Code(&A::FindServoHair)};

constexpr uint32_t kSimViewWindow = 0x2cc7315a, kTotalWindow = 0xaccdf819;
constexpr uint32_t kSewingBinInstance = 0xf43b4e92;

// The grid. Its clothes are skins of the world's. fakes: cITSWinProcSewClothingGrid
struct GridThing : Thing {
    std::vector<uint32_t> clothes, selected; // instances

    GridThing() : Thing("grid")
    {
        using G = cITSWinProcSewClothingGrid;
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
        Spy(&G::LayoutCells, "LayoutCells");
    }
};

struct SewScene : SewingScene<Dialog> {
    GridThing grid;
    WindowThing gridWindow{"gridWindow", Dialog::kGridWindow};
    Thing gridHost{"gridHost"};
    std::vector<SkinThing *> binned; // what QueryFragments finds in the machine's own collection
    bool hairFound = true;

    SewScene(difftest::Context &context, int whichSide, bool directRoute)
        : SewingScene(context, whichSide, directRoute, kConstructor, kDeletingDestructor)
    {
        const InFake inFake;
        for (Thing *t : {static_cast<Thing *>(&grid), static_cast<Thing *>(&gridWindow), &gridHost}) Know(*t);
        // Left as the memory was by the original's constructor.
        d->mPart = kPartTop;
        d->mSpecies = d->mGenders = 1;
        d->mAges = 8;
        HostWindow(gridHost, gridWindow);
        int number = 1;
        for (const char *key : {"kClothingBinTopsThumbnail", "kClothingBinBodyThumbnail", "kClothingBinBottomsThumbnail",
                                "kClothingBinNumTopRows", "kClothingBinNumTopColumns", "kClothingBinNumBodyRows",
                                "kClothingBinNumBodyColumns", "kClothingBinNumBottomRows", "kClothingBinNumBottomColumns"})
            gNumbers[key] = number++;
        gFloats = {{"kUpAxisRotationSpeed", 0.75f},
                   {"kFOV", 35.0f},
                   {"kZAxisRotation", 0.5f},
                   {"kToddlerCameraTranslationFactor", 1.5f},
                   {"kChildCameraTranslationFactor", 2.5f},
                   {"kAdultCameraTranslationFactor", 3.5f}};
        // Two of each part; the second of a part is worn by default, 0x23 is a man's.
        for (const auto &[instance, parts] : {std::pair{0x11, kPartTop}, {0x12, kPartTop}, {0x21, kPartBottom},
                                              {0x22, kPartBottom}, {0x23, kPartBottom}, {0x31, kPartBody},
                                              {0x32, kPartBody}, {0x41, kPartHair}})
            NewSkin(uint32_t(instance), parts).flags = (instance & 0xf) == 2 ? 4u : 0u;
        skins[0x23]->genders = 2;
        NewSkin(kSewingBinInstance, 0).faces[cITSBinInfo::kInterfaceId] = &bin;
        cas.SpyWide<23>(&cITSCASSystem::QueryFragments, "QueryFragments", [this](const uint32_t *a) {
            auto *out = reinterpret_cast<CASItemVector *>(a[1]);
            for (SkinThing *skin : a[0] != 0 ? binned : offered) {
                CASItem item{};
                if (skin != nullptr) item.refs[CASItem::kRefBinSkin] = skin->skin.As<cIGZUnknown>();
                out->push_back(item);
            }
            return uint32_t(out->size());
        });
        catalog.Do(SlotOf(&cITSSkinCatalog::PickRandomType1), 2, [this](const uint32_t *a) {
            const auto &filter = *static_cast<const cTSSkinFilter *>(reinterpret_cast<cITSSkinFilter *>(a[1]));
            Log("catalog.PickRandomType1 " + Hex(filter.mCriteria) + " parts=" + Hex(filter.mParts) + " ages=" +
                Hex(filter.mAges) + " genders=" + Hex(filter.mGenders) + " excluded=" + Hex(filter.mExcludedFlags) +
                " category=" + Hex(filter.mCategory) + " tones=" + KeyText(&filter.mSkinTone) + "," +
                KeyText(&filter.mHairTone));
            const Key hair = SkinKeyOf(0x41);
            if (hairFound) std::memcpy(reinterpret_cast<void *>(a[0]), &hair, 16);
            return Answered<bool>(hairFound);
        });
    }

    // The grid the window's arrival made: its settings and clothes. A fake's name else.
    std::string GridText() const
    {
        if (d->mGrid.Get() == nullptr || names.count(d->mGrid.Get()) != 0) return RefText(d->mGrid);
        const auto &made = static_cast<const cTSWinProcSewClothingGrid &>(*d->mGrid.Get());
        return "made: part=" + Hex(made.mPart) + " script=" + Hex(made.mThumbnailScript) + " flags=" +
               N(made.mAllowDeselect) + N(made.mShowAll) + N(made.mMultiSelect) + N(made.mSelectWorn) + " owner=" +
               Tag(made.mOwner) + " layout=" + N(made.mRows[0]) + "," + N(made.mMaxCells[0]) + " window=" +
               RefText(made.mWindow) + " keys=" + KeysText(&made.mKeys) + " shown=" + KeysText(&made.mShown) +
               " selected=" + N(int32_t(made.mSelected.size()));
    }
    std::string Fields() override
    {
        return "view=" + RefText(d->mSimView) + " window=" + RefText(d->mWindow) + " outfits=" + RefText(d->mOutfit) + "," +
               RefText(d->mSimOutfit) + " format='" + d->mTotalFormat.ToChar() + "' busy=" + N(d->mBusy) + " category=" +
               Hex(d->mCategory) + " part=" + Hex(d->mPart) + " tab=" + Hex(d->mTab) + " flags=" + N(d->mHasSeparates) +
               N(d->mIsPlan) + N(d->mRebuildSim) + " sim=" + Hex(d->mSpecies) + "," + Hex(d->mAges) + "," +
               Hex(d->mGenders) + " funds=" + N(d->mFunds) + " stock=" + N(d->mStockLeft) + "/" + N(d->mStockMax) +
               " hair=" + KeyText(&d->mHair) + " price=" + N(d->mPrice) + " state=" + Hex(d->mState) + " target=" +
               Tag(d->mTarget) + " bound=" + Tag(d->mBoundObject) + " properties=" +
               N(int32_t(d->mProperties.mProperties.size())) + "\n  tops=" + KeysOf(d->mSelectedTops) + " bottoms=" +
               KeysOf(d->mSelectedBottoms) + " bodies=" + KeysOf(d->mSelectedBodies) + " owned=" + KeysOf(d->mOwned) +
               "\n  grid " + GridText();
    }
    std::string AtModal() override
    {
        return "busy=" + N(d->mBusy) + " state=" + Hex(d->mState) + " funds=" + N(d->mFunds);
    }

    void TakeOutfits()
    {
        d->mOutfit = outfit.As<cITSSimOutfitData>();
        d->mSimOutfit = simOutfit.As<cITSSimOutfitData>();
    }
    void TakeView() { d->mSimView = simView.As<cITSWinSimView>(); }
    void TakeGrid()
    {
        d->mGrid = grid.As<cITSWinProcSewClothingGrid>();
        grid.clothes = {0x11, 0x12, 0x21, 0x22, 0x31, 0x32};
    }
    void TakeAll()
    {
        TakeWindow();
        TakeOutfits();
        TakeView();
        TakeGrid();
        TakeTarget();
        d->mHair = SkinKeyOf(0x41);
    }
    void Select(Dialog::KeyList &list, uint32_t instance)
    {
        Counted([&] { list.push_back(SkinKeyOf(instance)); });
    }
    // The dialog's windows: the view, the buttons but an adult's (and two that are none), the total, the grid's host.
    void FillWindow()
    {
        window.directParts[{kSimViewWindow, cITSWinSimView::kIID}] = &simView;
        window.directParts[{Dialog::kGridWindow, cIGZWinProcHost::kIID}] = &gridHost;
        for (const uint32_t id : {Dialog::kButtonTops, Dialog::kButtonBottoms, Dialog::kButtonBodies, 0x200u, 0x201u,
                                  0x202u, 0x204u, 0x205u, 0x206u, 0x400u, 0x401u, 0x402u})
            NewWindow("button" + Hex(id), id, window);
        NewTotal();
    }
    void NewTotal()
    {
        const InFake inFake;
        NewWindow("total", kTotalWindow, window).caption.FromChar("all: %s");
    }
};

void Run(difftest::Context &ctx, const std::string &what, const std::function<void(SewScene &)> &body)
{
    Both<SewScene>(ctx, what, body);
}

// ---- Lifetime and the faces -----------------------------------------------------------------------------------------

DIFF_TEST(SewClothing_Lifetime, 0x70fa3a)
{
    SewingStands stands;
    Run(ctx, "constructed", [](SewScene &s) {
        s.Dump("new");
        s.LogTables(kFaces);
    });
    const auto fill = [](SewScene &s) {
        s.TakeAll();
        s.OwnIt(1);
        s.OwnIt(2);
        s.Select(s.d->mSelectedTops, 3);
        s.Select(s.d->mSelectedBottoms, 4);
        s.Select(s.d->mSelectedBodies, 5);
        s.Counted([&s] { s.d->mTotalFormat.FromChar("a total's text of more than fifteen"); });
    };
    DestroyedByEither<SewScene, Dialog>(ctx, 0x70fc79, &cTSWinProcSewClothingDialog_Destructor, kDeletingDestructor, fill);
    Run(ctx, "destroyed with properties", [&](SewScene &s) {
        fill(s);
        s.AddProperty();
    });
}

DIFF_TEST(SewClothing_Create, 0x7106c1)
{
    SewingStands stands;
    Run(ctx, "created",
        [](SewScene &s) { MadeByFactory(s, 0x7106c1, &CreateSewClothingDialog, Dialog::kOriginalFaceVTable); });
}

DIFF_TEST(SewClothing_QueryInterface, 0x710b2d)
{
    SewingStands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSObjectDialog::kIID, cITSWinProcSewClothingDialog::kIid,
                               cIGZWinProc::kIid, 0xdeadbeefu})
        Run(ctx, "iid " + Hex(iid), [&](SewScene &s) { AskEveryFace(s, kQueryInterface, iid); });
}

DIFF_TEST(SewClothing_ObjectDialogFace, 0x711059)
{
    SewingStands stands;
    Run(ctx, "states", [](SewScene &s) { WalkStates(s, {kSetTarget, kMarkClosed, kAccept, kCancelChanges}); });
}

DIFF_TEST(SewClothing_Face, 0x710885)
{
    SewingStands stands;
    Run(ctx, "face", [](SewScene &s) {
        s.TakeOutfits();
        s.d->mCategory = kCategoryFormal;
        s.d->mPrice = 123;
        AskOwned(s, kIsOwned);
        Log("outfit " + Tag(cc_test::CallSlot<void *>(s.Face(8), 3)) + " category " +
            Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 4)) + " price " + N(cc_test::CallSlot<int32_t>(s.Face(8), 5)) +
            " dialog " + Tag(cc_test::CallSlot<void *>(s.Face(8), 8)));
        for (const uint32_t enabled : {0u, 1u}) cc_test::CallSlot<void>(s.object, 32, enabled); // EnableAccept
        s.TakeWindow();
        for (const uint32_t enabled : {0u, 1u}) cc_test::CallSlot<void>(s.object, 32, enabled);
    });
}

DIFF_TEST(SewClothing_GetName, 0x71082b)
{
    SewingStands stands;
    const NameStatic name(ctx, 0x10ddf58, 0x10ddf78);
    Run(ctx, "name", [](SewScene &s) { AskName(s, kGetName); });
}

// ---- The window -----------------------------------------------------------------------------------------------------

DIFF_TEST(SewClothing_WindowComesAndGoes, 0x711da2)
{
    SewingStands stands;
    WindowMessage message = Message(0);
    Run(ctx, "no window", [&](SewScene &s) {
        s.CallBool("comes", kOnGenMessage5, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 12; ++variant) {
        Run(ctx, "variant " + N(variant), [&](SewScene &s) {
            s.TakeTarget();
            s.TakeOutfits();
            s.d->mCategory = kCategoryFormal;
            s.d->mPart = variant == 1 ? kPartBody : kPartBottom;
            for (const uint32_t instance : {0x11u, 0x21u, 0x31u, 0x11u}) s.offered.push_back(s.skins.at(instance));
            s.offered.insert(s.offered.begin() + 1, nullptr);
            s.binned = {s.skins.at(0x32), nullptr, s.skins.at(0x12), s.skins.at(0x21)};
            if (variant != 3) s.FillWindow();
            if (variant == 2) s.bin.typeMask = 0x81;
            if (variant == 4) s.d->mOutfit = nullptr;
            if (variant == 5) gFloats.clear();
            if (variant == 6) s.skins.at(kSewingBinInstance)->faces.clear();
            if (variant == 7) s.binned.clear();
            if (variant == 8) s.agesInStock = {4, 0x10};
            if (variant == 9) s.d->mSpecies = 2;
            if (variant == 10) s.offered.clear();
            if (variant == 11) s.TakeView(), s.TakeGrid(); // of the last time
            s.OwnIt(1);
            s.AddProperty();
            s.CallBool("comes", kOnGenMessage5, s.window.get(), &message);
            s.Dump("came");
            s.CallBool("goes", kOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(SewClothing_LoadWindows, 0x7108a7)
{
    SewingStands stands;
    for (int variant = 0; variant < 7; ++variant) {
        Run(ctx, "variant " + N(variant), [&](SewScene &s) {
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

DIFF_TEST(SewClothing_Show, 0x711766)
{
    SewingStands stands;
    for (int variant = 0; variant < 9; ++variant) {
        Run(ctx, "variant " + N(variant), [&](SewScene &s) {
            s.TakeTarget();
            s.TakeOutfits();
            s.FillWindow();
            for (const auto &[instance, skin] : s.skins)
                if (instance != kSewingBinInstance) s.offered.push_back(skin);
            if (variant == 1) s.scriptLoads = false;
            if (variant == 2) s.d->mBusy = true;
            if (variant == 3) s.cells.Set(kCellWinMgr, 0u);
            if (variant == 4) s.hasMainWindow = false;
            if (variant == 5) s.d->mPart = kPartBody;
            if (variant == 6) s.cells.Set(kCellGlobals, 0u);
            if (variant == 7) s.hasSimulator = false;
            if (variant == 8) { // the grid needs one
                s.cells.Set(kCellToolbar, 0u);
                s.window.directParts.erase({Dialog::kGridWindow, cIGZWinProcHost::kIID});
            }
            s.CallBool("Show", kShow);
        });
    }
}

// ---- Commands -------------------------------------------------------------------------------------------------------

DIFF_TEST(SewClothing_OnButtonClick, 0x7122f3)
{
    SewingStands stands;
    std::vector<uint32_t> buttons{Dialog::kButtonAccept, Dialog::kButtonCancel, Dialog::kButtonTops, Dialog::kButtonBottoms,
                                  Dialog::kButtonBodies, Dialog::kTabClothes,   0x8ccd0001,          0x1ff,
                                  0x206,                 0x3ff,                 0x400,               0x401,
                                  0x402,                 0xecc70003,            0xecc6ffff};
    for (uint32_t age = 0x200; age < 0x206; ++age) buttons.push_back(age);
    for (const uint32_t button : buttons) {
        for (const bool hasWindow : {true, false}) {
            Run(ctx, "button " + Hex(button) + N(hasWindow), [&](SewScene &s) {
                s.TakeAll();
                s.NewTotal();
                s.d->mTab = button == Dialog::kTabClothes ? 0x77u : uint32_t(Dialog::kTabClothes);
                WindowMessage message = Message(0, kCommandButton, button);
                s.CallBool("OnButtonClick", kOnButtonClick, hasWindow ? s.window.get() : nullptr, &message);
                // And through the window procedure's slot (0x62d007), which is folded with other classes'.
                void *window = hasWindow ? s.window.get() : nullptr;
                Log("OnCommand " + N(cc_test::CallSlot<bool>(s.object, 13, window, &message)));
            });
        }
    }
    Run(ctx, "another command", [](SewScene &s) {
        s.TakeAll();
        WindowMessage message = Message(0, 0x1234, Dialog::kButtonCancel);
        Log("OnCommand " + N(cc_test::CallSlot<bool>(s.object, 13, s.window.get(), &message)));
    });
}

// A visit: buttons and choices in the grid in any order. mPart stays one of the three, as the buttons leave it.
DIFF_TEST(SewClothing_RandomVisit, 0x7122f3)
{
    SewingStands stands;
    const std::vector<uint32_t> buttons{Dialog::kButtonAccept, Dialog::kButtonTops, Dialog::kButtonBottoms,
                                        Dialog::kButtonBodies, Dialog::kTabClothes, 0x400,
                                        0x401,                 0x200,               0x201,
                                        0x202,                 0x203,               0x204,
                                        0x205};
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Run(ctx, "seed " + N(int32_t(seed)), [&](SewScene &s) {
            std::mt19937 rng(seed);
            s.TakeAll();
            s.NewTotal();
            s.fittingHair = s.skins.at(0x41);
            s.d->mHasSeparates = rng() % 2 != 0;
            const std::vector<uint32_t> all = s.grid.clothes;
            for (int step = 0; step < 10; ++step) {
                s.d->mFunds = int32_t(rng() % 3) - 1;
                std::vector<uint32_t> &some = rng() % 2 != 0 ? s.grid.selected : s.grid.clothes;
                some.clear();
                for (const uint32_t instance : all)
                    if (rng() % 2 != 0) some.push_back(instance);
                if (rng() % 3 == 0) {
                    s.CallVoid("SelectionChanged", kSelectionChanged, uint32_t(rng() % 2));
                } else {
                    WindowMessage message = Message(0, kCommandButton, buttons[rng() % buttons.size()]);
                    s.CallBool("OnButtonClick", kOnButtonClick, s.window.get(), &message);
                }
            }
        });
    }
}

DIFF_TEST(SewClothing_Tabs, 0x7118e5)
{
    SewingStands stands;
    for (const uint32_t host : {Dialog::kGridWindow, 0x1234u}) {
        for (const int variant : {0, 1, 2}) {
            Run(ctx, "tab " + Hex(host) + N(variant), [&](SewScene &s) {
                s.TakeAll();
                if (variant == 1) s.d->mWindow = nullptr;
                if (variant == 2) s.d->mGrid = nullptr;
                s.CallBool("ShowTab", kShowTab, uint32_t(host));
            });
        }
    }
    for (const uint32_t tab : {Dialog::kTabClothes, 0x8ccd0001u}) {
        for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartHair}) {
            for (const bool hasGrid : {true, false}) {
                Run(ctx, "layout " + Hex(tab) + Hex(part) + N(hasGrid), [&](SewScene &s) {
                    s.TakeAll();
                    if (!hasGrid) s.d->mGrid = nullptr;
                    s.d->mTab = tab;
                    s.d->mPart = part;
                    s.CallVoid("LayoutGrid", kLayoutGrid);
                });
            }
        }
    }
}

// ---- The controls ---------------------------------------------------------------------------------------------------

// It enables the accept button through its own slot 32 (0x6d0869, folded with other classes').
DIFF_TEST(SewClothing_UpdateControls, 0x711a0a)
{
    SewingStands stands;
    for (int variant = 0; variant < 16; ++variant) {
        Run(ctx, "variant " + N(variant), [&](SewScene &s) {
            s.TakeAll();
            s.NewTotal();
            s.d->mFunds = 1;
            s.d->mHasSeparates = true;
            s.grid.selected = {0x11, 0x12};
            if (variant == 1) s.d->mWindow = nullptr;
            if (variant == 2) s.d->mGrid = nullptr;
            if (variant == 3) s.d->mOutfit = nullptr;
            if (variant == 4) s.d->mFunds = 0;
            if (variant == 5) s.d->mFunds = -5;
            if (variant == 6) s.grid.clothes = {0x11, 0x31};
            if (variant == 7) s.grid.clothes = {0x23}, s.d->mPart = kPartBottom; // another gender's
            if (variant == 8) s.d->mHasSeparates = false;
            if (variant == 9) s.grid.selected.clear();
            if (variant == 10) s.window.children.clear();
            if (variant == 11) gFloats.clear(), s.d->mSimView = nullptr;
            if (variant == 12) s.grid.clothes = {0x21, 0x31};
            if (variant == 13) s.d->mPart = kPartBody, s.d->mGenders = 2;
            if (variant == 14) s.d->mTab = 0x8ccd0001;
            if (variant == 15) s.d->mPart = kPartHair;
            s.CallVoid("UpdateControls", kUpdateControls);
            // The caption the window came with is kept.
            for (WindowThing *text : s.window.inside) {
                const InFake inFake;
                text->caption.FromChar("not this");
            }
            s.CallVoid("again", kUpdateControls);
        });
    }
    for (const uint32_t age : {1u, 2u, 4u, 8u, 0x10u, 0x20u, 0x40u, 0u}) {
        Run(ctx, "age " + Hex(age), [&](SewScene &s) {
            s.TakeAll();
            s.d->mAges = age;
            s.d->mGenders = 3;
            s.CallVoid("UpdateControls", kUpdateControls);
        });
    }
}

// ---- Trying on ------------------------------------------------------------------------------------------------------

DIFF_TEST(SewClothing_PickDefaultKey, 0x710407)
{
    SewingStands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartHair}) {
        for (const int variant : {0, 1, 2, 3, 4}) {
            Run(ctx, "part " + Hex(part) + N(variant), [&](SewScene &s) {
                s.TakeAll();
                if (variant == 1) s.d->mGrid = nullptr;
                if (variant == 2) {
                    for (const uint32_t instance : {0x12u, 0x22u, 0x32u}) s.skins.at(instance)->flags = 0xfffb;
                }
                if (variant == 3) s.skins.at(0x11)->faces.clear(), s.skins.at(0x21)->flags = 0xff; // unknown; the first
                if (variant == 4) s.outfit.ages = 0x80;
                Key picked{1, 2, 3, 4};
                Log("returns out " + N(s.Call<Key *>(kPickDefaultKey, &picked, uint32_t(part)) == &picked));
                Log("picked " + KeyText(&picked));
            });
        }
    }
}

DIFF_TEST(SewClothing_Dress, 0x70fe98)
{
    SewingStands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartHair}) {
        for (int variant = 0; variant < 12; ++variant) {
            Run(ctx, "part " + Hex(part) + " variant " + N(variant), [&](SewScene &s) {
                s.TakeAll();
                s.fittingHair = s.skins.at(0x41);
                s.d->mRebuildSim = false;
                if (variant == 1) s.d->mOutfit = nullptr;
                if (variant == 2) s.d->mSimView = nullptr;
                if (variant == 3) s.d->mRebuildSim = true;
                if (variant == 4) {
                    s.Select(s.d->mSelectedTops, 0x12);
                    s.Select(s.d->mSelectedTops, 0x11);
                    s.Select(s.d->mSelectedBodies, 0x32);
                }
                if (variant == 5) s.Select(s.d->mSelectedBottoms, 0x22);
                if (variant == 6) s.d->mGrid = nullptr, s.d->mRebuildSim = true;
                if (variant == 7) s.d->mHair = SkinKeyOf(0x99); // not in the resources
                if (variant == 8) s.fittingHair = nullptr;
                if (variant == 9) gFloats["kZAxisRotation"] = -2.0f;
                if (variant == 10) gFloats.erase("kZAxisRotation");
                if (variant == 11) s.d->mAges = 0x10, s.hasTreeNode = false; // an elder; no model in the view
                s.CallVoid("Dress", kDress, uint32_t(part));
            });
        }
    }
}

DIFF_TEST(SewClothing_SelectionChanged, 0x710c29)
{
    SewingStands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody}) {
        for (const bool forget : {false, true}) {
            for (const int variant : {0, 1, 2}) {
                Run(ctx, "part " + Hex(part) + N(forget) + N(variant), [&](SewScene &s) {
                    s.TakeAll();
                    s.d->mPart = part;
                    s.Select(s.d->mSelectedTops, 0x11);
                    s.Select(s.d->mSelectedBottoms, 0x21);
                    s.Select(s.d->mSelectedBottoms, 0x22);
                    s.Select(s.d->mSelectedBodies, 0x31);
                    s.grid.selected = {0x12, 0x32};
                    if (variant == 1) s.d->mGrid = nullptr;
                    if (variant == 2) s.grid.selected.clear();
                    s.CallVoid("SelectionChanged", kSelectionChanged, uint32_t(forget));
                });
            }
        }
    }
}

DIFF_TEST(SewClothing_AgeOrGenderChanged, 0x7109c4)
{
    SewingStands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody}) {
        for (const int variant : {0, 1, 2, 3, 4}) {
            Run(ctx, "part " + Hex(part) + N(variant), [&](SewScene &s) {
                s.TakeAll();
                s.d->mPart = part;
                s.d->mRebuildSim = false;
                s.d->mSpecies = 2;
                s.d->mAges = 0x40;
                s.d->mGenders = 2;
                s.Select(s.d->mSelectedTops, 0x11);
                if (variant == 1) s.grid.clothes = {0x31}; // neither tops nor bottoms
                if (variant == 2) s.d->mOutfit = nullptr;
                if (variant == 3) s.d->mGrid = nullptr;
                if (variant == 4) s.grid.clothes = {0x11, 0x31}; // no bottoms
                s.CallBool("AgeOrGenderChanged", kAgeOrGenderChanged);
            });
        }
    }
}

// ---- The choice -----------------------------------------------------------------------------------------------------

DIFF_TEST(SewClothing_AcceptChanges, 0x710998)
{
    SewingStands stands;
    for (int variant = 0; variant < 6; ++variant) {
        Run(ctx, "variant " + N(variant), [&](SewScene &s) {
            s.TakeAll();
            s.grid.selected = {0x31};
            if (variant == 1) s.d->mWindow = nullptr;
            if (variant == 2) s.d->mGrid = nullptr;
            if (variant == 3) s.grid.selected = {0x99}; // no skin
            if (variant == 4) s.grid.selected = {0x99, 0x32, 0x11};
            if (variant == 5) s.grid.selected.clear();
            s.CallBool("StoreChoice", kStoreChoice);
            s.CallBool("AcceptChanges", kAcceptChanges);
        });
    }
}

// ---- Bind -----------------------------------------------------------------------------------------------------------

DIFF_TEST(SewClothing_FindServoHair, 0x710707)
{
    SewingStands stands;
    for (const uint32_t age : {2u, 8u, 0x10u, 0x40u}) {
        for (const bool found : {true, false}) {
            Run(ctx, "age " + Hex(age) + N(found), [&](SewScene &s) {
                s.hairFound = found;
                s.d->mAges = age;
                s.d->mGenders = 2;
                s.CallBool("FindServoHair", kFindServoHair);
            });
        }
    }
}

DIFF_TEST(SewClothing_BindSim, 0x71118d)
{
    SewingStands stands;
    for (int variant = 0; variant < 14; ++variant) {
        Run(ctx, "variant " + N(variant), [&](SewScene &s) {
            s.products[clothing::kOutfitTypeId] = {&s.outfit, &s.simOutfit};
            s.TakeTarget();
            s.d->mState = 3;
            s.d->mStockLeft = 5;
            s.d->mStockMax = 6;
            s.d->mHasSeparates = true;
            gIsServo = variant == 11;
            s.simOutfit.Put(kPartHair, kCategoryCasual1, {0x42, 0x41});
            for (const uint32_t instance : {0x31u, 0x11u, 0x31u}) s.Own(instance);
            s.Own(0x51, false);
            s.bodyKind = 3;
            s.ageFlag = 0x40;
            s.genderFlag = 2;
            if (variant == 1) s.d->mTarget = nullptr;
            if (variant == 2) s.cells.Set(kCellGlobals, 0u);
            if (variant == 3) s.hasObjects = false;
            if (variant == 4) s.objectFound = false;
            if (variant == 5) s.hasFamilies = false;
            if (variant == 6) s.target.faces.clear();
            if (variant == 7) s.hasModel = false;
            if (variant == 8) s.simOutfit.keys.clear();
            if (variant == 9) s.hasFamily = false;
            if (variant == 10) s.machine[2] = -3;
            if (variant == 12) s.TakeOutfits(); // of the last time
            if (variant == 13) s.d->mCategory = kCategoryFormal, s.machine[0] = -1;
            s.BindTo(kBind);
        });
    }
    for (int16_t category = 0; category < 19; ++category) {
        Run(ctx, "category " + N(category), [&](SewScene &s) {
            s.products[clothing::kOutfitTypeId] = {&s.outfit, &s.simOutfit};
            s.TakeTarget();
            s.machine[0] = category;
            s.BindTo(kBind);
        });
    }
    Run(ctx, "no object", [](SewScene &s) {
        s.TakeTarget();
        s.CallVoid("Bind", kBind, 0u, U(s.operand));
    });
}

// Nothing in the dialog sets mIsPlan; it is the shop's code for a business's rack.
DIFF_TEST(SewClothing_BindPlan, 0x71118d)
{
    SewingStands stands;
    for (int variant = 0; variant < 11; ++variant) {
        Run(ctx, "variant " + N(variant), [&](SewScene &s) {
            s.products[clothing::kOutfitTypeId] = {&s.outfit, &s.simOutfit};
            s.TakeTarget();
            s.d->mIsPlan = true;
            s.d->mStockLeft = 5;
            s.d->mStockMax = 6;
            // After two locals of the tree's: the category, the prices' units, the room left and in all, the ten thousands.
            s.locals = {90, 91, 3, 1234, 10567, 21, 22, 2, 3, 92};
            if (variant >= 1 && variant <= 7) s.locals.resize(1 + variant);
            if (variant == 8) s.locals[2] = 6;
            if (variant == 9) s.locals[3] = -1234, s.locals[7] = -1;
            if (variant == 10) s.locals[2] = 14, s.locals[3] = 12345;
            s.BindTo(kBind);
        });
    }
}

} // namespace
} // namespace clothing_test
