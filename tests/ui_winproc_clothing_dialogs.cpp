// Differential tests for cTSWinProcClothingDialog (lane 261222zzi; src/ui/cTSWinProcClothingDialog.h): every slot of its
// own on its five faces, its helper, and the two free functions the clothing dialogs share. The world, how the sides are
// run and what is compared: tests/ui_clothing_dialogs_fx.h.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared. The original reads properties 9 and 1
//    to 4 of a plan's token and uses them for nothing (StorePlan 0x6ce3e1-0x6ce3e3, 0x6ce45f-0x6ce481), asks for the
//    game state controller twice (0x6ce26d, 0x6ce278), finds the parts tried on once to compare and once to wear
//    (AcceptChanges 0x6cde36-0x6cde41, 0x6cdee3-0x6cdef1), and asks for the model before it adds the keys (Dress
//    0x6cd806-0x6cd81a). The original calls them, or reads a property, for example in Dress 0x6cd797: 0x6cd81a;
//    CreateCell 0x6cda49: 0x6cdb00, 0x6cdb16, 0x6cdb29; LoadWindows 0x6cdc8d: 0x6cdceb, 0x6cdcf6; AcceptChanges
//    0x6cdd9e: 0x6cde2a, 0x6cde41, 0x6cdef1; UpdateLayout 0x6ce08b: 0x6ce0ca, 0x6ce19a, 0x6ce1a7; StorePlan 0x6ce216:
//    0x6ce26d, 0x6ce278, 0x6ce3e3; Bind 0x6ce6d4: 0x6ce739, 0x6ce743; PopulateCell 0x6cf0c8: 0x6cf0e6; Show 0x6cf1c4:
//    0x6cf217, 0x6cf24e; OnGenMessage5 0x6cf346: 0x6cf3aa; SetUserDataOfTree 0x744802: 0x744810, 0x74481b. The other
//    functions call none themselves.
//  - mPart (+0x184), mThumbnailScripts (+0x1e8 to +0x1f0) and the grid's cell size (+0x2c, +0x30) are not compared
//    before something sets them: the original's constructors never write them (0x6cd575 goes from +0x180 at 0x6cd5ff to
//    +0x188 at 0x6cd605 and from +0x1e4 at 0x6cd666 to +0x1f4 at 0x6cd66c; the grid's writes +0x28 at 0x7464a0 and
//    +0x34 at 0x74664c, nothing between). DEVIATION(init) in the source.
// Preconditions (the original reads through these unchecked):
//  - AcceptChanges: the person (0x6cdf60-0x6cdf68).
//  - OnGenMessage5: the outfit, when the window has a sim view and there is a person (0x6cf451-0x6cf45b).
//  - Dress: a view that has a model to dress. The original ignores the answer of QueryOutfitInterface
//    (0x6cd806-0x6cd81a) and passes on what it left; ours stops there.
//  - StorePlan: the neighborhood and the lot, when there is a game state controller (0x6ce278-0x6ce297).
//  - Bind: the person's sim object (0x6ce920-0x6ce927).
//  - UpdateLayout, and Show and OnGridCommand through it: at least one row for the part shown. It is stored at 0x6ce12d
//    and the grid's layout (called at 0x6ce1cf-0x6ce1d1) divides by it at 0x747305. That layout also reads through the
//    main toolbar (0x746d1a-0x746d25).
// Kept from the original and marked in the source (ORIGINAL-BUG): bottoms are shown with the tops' thumbnail script and
// whole-body outfits with the bottoms' (CreateCell 0x6cda62-0x6cda72).

#include "ui_clothing_dialogs_fx.h"

#include "ui/cTSWinProcClothingDialog.h"
#include "ui/cTSWinProcClothingThumbnail.h"

namespace clothing_test {
namespace {

using Dialog = cTSWinProcClothingDialog;
using A = cTSWinProcClothingDialogAdapters;
using GridCell = cTSWinProcGrid::GridCell;
using namespace nTSCASCore;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcClothingDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcClothingDialog+8", Dialog::kOriginalGridVTable, &Dialog::OwnGridVTable},
    {"cTSWinProcClothingDialog+c", Dialog::kOriginalMsgTargetVTable, &Dialog::OwnMsgTargetVTable},
    {"cTSWinProcClothingDialog+160", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcClothingDialog+164", Dialog::kOriginalObjectDialogVTable, &Dialog::OwnObjectDialogVTable},
};
REGISTER_VT_PAIRS(kVtPairs);
constexpr std::pair<uint32_t, uint32_t> kFaces[] = {{0, Dialog::kOriginalVTable},
                                                    {8, Dialog::kOriginalGridVTable},
                                                    {0xc, Dialog::kOriginalMsgTargetVTable},
                                                    {0x160, Dialog::kOriginalFaceVTable},
                                                    {0x164, Dialog::kOriginalObjectDialogVTable}};

const Entry kConstructor{0x6cd575, 0, -1, &cTSWinProcClothingDialog_Constructor};
const Entry kDeletingDestructor{0x6cd758, 0, 5, Code(&A::DeletingDestructor)};
const Entry kQueryInterface{0x6ce013, 0, 0, Code(&A::QueryInterface)};
const Entry kOnGenMessage5{0x6cf346, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x6cf8c1, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x6cf831, 0, 13, Code(&A::OnCommand)};
const Entry kGetItemCount{0x6cdc49, 0, 25, Code(&A::GetItemCount)};
const Entry kPopulateCell{0x6cf0c8, 0, 27, Code(&A::PopulateCell)};
const Entry kCreateCell{0x6cda49, 0, 28, Code(&A::CreateCell)};
const Entry kOnGridCommand{0x6cf759, 0, 39, Code(&A::OnGridCommand)};
const Entry kUpdateLayout{0x6ce08b, 8, 3, Code(&A::UpdateLayout)};
const Entry kDress{0x6cd797, 0, 47, Code(&A::Dress)};
const Entry kLoadWindows{0x6cdc8d, 0, 48, Code(&A::LoadWindows)};
const Entry kAcceptChanges{0x6cdd9e, 0, 49, Code(&A::AcceptChanges)};
const Entry kCancelChanges{0x6cdd5a, 0, 50, Code(&A::CancelChanges)};
const Entry kStorePlan{0x6ce216, 0, -1, Code(&A::StorePlan)};
const Entry kSetTarget{0x6ce6c0, 0x164, 5, Code(&A::SetTarget)};
const Entry kBind{0x6ce6d4, 0x164, 6, Code(&A::Bind)};
const Entry kShow{0x6cf1c4, 0x164, 8, Code(&A::Show)};
const Entry kAccept{0x6cd77a, 0x164, 9, Code(&A::Accept)};
const Entry kMarkClosed{0x6ce20b, 0x164, 10, Code(&A::MarkClosed)};
const Entry kGetName{0x6cdbef, 0x164, 11, Code(&A::GetName)};

constexpr uint32_t kSimViewWindow = 0x2cc7315a, kClosetTitle = 0xecc000aa, kPlanTitle = 0xecc000ab, kThumbArea = 0x1006;
constexpr uint32_t kUniform = 0x1085f757; // the token's guid

struct ClosetScene : Scene<Dialog> {
    // What the primitive hands Bind: the dialog's kind at +9, the first local at +0xf.
    uint8_t operand[16] = {};

    ClosetScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kConstructor, kDeletingDestructor)
    {
        names[Face(0x164)] = "self+164";
        // Left as the memory was by the original's constructor.
        d->mPart = kPartTop;
        for (uint32_t &script : d->mThumbnailScripts) script = 0;
        d->mCellWidth = d->mCellHeight = 0;
        gNumbers = {{"kClothingBinTopsThumbnail", 0x71}, {"kClothingBinBottomsThumbnail", 0x72},
                    {"kClothingBinBodyThumbnail", 0x73}, {"kClothingBinNumTopRows", 1},
                    {"kClothingBinNumTopColumns", 2},    {"kClothingBinNumBodyRows", 2},
                    {"kClothingBinNumBodyColumns", 1},   {"kClothingBinNumBottomRows", 1},
                    {"kClothingBinNumBottomColumns", 3}};
        gFloats = {{"kUpAxisRotationSpeed", 0.75f}, {"kFOV", 35.0f}, {"kCameraTranslationFactor", 1.5f},
                   {"kZAxisRotation", 0.5f}};
    }

    std::string Fields() override
    {
        std::string text = "outfit=" + RefText(d->mOutfit) + " person=" + RefText(d->mPerson) + " view=" +
                           RefText(d->mSimView) + " window=" + RefText(d->mDialogWindow) + "/" + RefText(d->mWindow) +
                           " busy=" + N(d->mBusy) + " category=" + Hex(d->mCategory) + "/" + N(d->mCategoryIndex) +
                           " part=" + Hex(d->mPart) + " flags=" + N(d->mOutfitFlag) + N(d->mIsPlan) + " prices=" +
                           N(d->mFirstPrice) + "," + N(d->mSecondPrice) + " state=" + Hex(d->mState) + " target=" +
                           Tag(d->mTarget) + " bound=" + Tag(d->mBoundObject) + " properties=" +
                           N(int32_t(d->mProperties.mProperties.size())) + "\n  grid flags=" + Hex(d->mFlags) + " page=" +
                           N(d->mCurrentPage) + " rows=" + N(d->mRows[0]) + " cells=" + N(d->mMaxCells[0]) + "/" +
                           N(d->mCells.size()) + "/" + N(d->mVisibleCellCount) + " margins=" + N(d->mThumbMarginX[0]) + "," +
                           N(d->mThumbMarginY[0]) + " size=" + N(d->mCellWidth) + "," + N(d->mCellHeight);
        for (int kind = 0; kind < 3; ++kind)
            text += "\n  kind " + N(kind) + " selected=" + N(int32_t(d->mSelected[kind])) + " script=" +
                    Hex(d->mThumbnailScripts[kind]) + " " + KeysText(&d->mClothes[kind]);
        return text;
    }
    std::string AtModal() override { return "busy=" + N(d->mBusy) + " state=" + Hex(d->mState); }

    void TakeWindow() { d->mDialogWindow = window.As<Win>(); }
    void TakeOutfit() { d->mOutfit = outfit.As<cITSSimOutfitData>(); }
    void TakePerson() { d->mPerson = person.As<cITSPerson>(); }
    void TakeView() { d->mSimView = simView.As<cITSWinSimView>(); }
    void TakeTarget() { d->mTarget = target.As<cTSObject>(); }
    void TakeAll()
    {
        TakeWindow();
        TakeOutfit();
        TakePerson();
        TakeView();
        TakeTarget();
    }
    void Offer(Dialog::Kind kind, std::initializer_list<uint32_t> instances)
    {
        for (const uint32_t instance : instances) d->mClothes[kind].push_back(SkinKeyOf(instance));
    }
    void OfferSome()
    {
        Offer(Dialog::kTops, {0x11, 0x12, 0x13});
        Offer(Dialog::kBottoms, {0x21, 0x22});
        Offer(Dialog::kBodies, {0x31});
    }
    void AddProperty()
    {
        Counted([this] { d->mProperties.mProperties["a property with a long name"].FromChar("and a value longer than sixteen"); });
    }
    // The dialog's window: the sim view, the titles, the area of the thumbnails.
    void FillWindow()
    {
        window.directParts[{kSimViewWindow, cITSWinSimView::kIID}] = &simView;
        NewWindow("closetTitle", kClosetTitle, window);
        NewWindow("planTitle", kPlanTitle, window);
        NewWindow("thumbArea", kThumbArea, window);
    }
    // The grid as the window's arrival leaves it, without the rest.
    void TakeGridWindow()
    {
        d->mWindow = window.As<Win>();
        d->mThumbnailScripts[0] = 0x71;
        d->mThumbnailScripts[1] = 0x72;
        d->mThumbnailScripts[2] = 0x73;
    }
    void Bind(char kind, uint8_t firstLocal = 2)
    {
        operand[9] = static_cast<uint8_t>(kind);
        operand[0xf] = firstLocal;
        CallVoid("Bind", kBind, U(handle.get()), U(operand));
    }
};

void Run(difftest::Context &ctx, const std::string &what, const std::function<void(ClosetScene &)> &body)
{
    Both<ClosetScene>(ctx, what, body);
}

// ---- Lifetime and the faces -----------------------------------------------------------------------------------------

DIFF_TEST(ClothingDialog_Lifetime, 0x6cd575)
{
    Stands stands;
    Run(ctx, "constructed", [](ClosetScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        for (const auto &[offset, table] : kFaces)
            Log("table " + Hex(table) + " " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, offset), side, table)));
    });
    const auto fill = [](ClosetScene &s) {
        s.TakeAll();
        s.OfferSome();
        s.d->mWindow = s.window.As<Win>();
    };
    DestroyedByEither<ClosetScene, Dialog>(ctx, 0x6cd689, &cTSWinProcClothingDialog_Destructor, kDeletingDestructor, fill);
    Run(ctx, "destroyed with properties", [&](ClosetScene &s) {
        fill(s);
        s.AddProperty();
    });
}

DIFF_TEST(ClothingDialog_QueryInterface, 0x6ce013)
{
    Stands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSObjectDialog::kIID, cITSWinProcClothingDialog::kIid,
                               cITSWinProcGrid::kIID, 0xdeadbeefu}) {
        Run(ctx, "iid " + Hex(iid), [&](ClosetScene &s) {
            const auto where = [&s](const void *out) {
                return out == &s ? std::string("untouched") : Hex(U(out) - U(s.object));
            };
            void *out = &s;
            s.CallBool("QueryInterface", kQueryInterface, iid, &out);
            Log(where(out));
            s.CallBool("no out", kQueryInterface, iid, static_cast<void **>(nullptr));
            for (const int face : {8, 0xc, 0x160, 0x164}) {
                out = &s;
                const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                std::string counts;
                for (const int slot : {1, 1, 2}) counts += Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)) + " ";
                Log("face " + N(found) + where(out) + " counts " + counts);
            }
        });
    }
}

DIFF_TEST(ClothingDialog_ObjectDialogFace, 0x6ce6c0)
{
    Stands stands;
    Run(ctx, "states", [](ClosetScene &s) {
        const auto face = [&s] {
            Log("state " + Hex(cc_test::CallSlot<uint32_t>(s.Face(0x164), 7)) + " target " +
                Tag(reinterpret_cast<void *>(cc_test::CallSlot<uint32_t>(s.Face(0x164), 12))));
        };
        Log("object dialog " + Tag(cc_test::CallSlot<void *>(s.Face(0x160), 3)));
        cc_test::CallSlot<void>(s.Face(0x164), 3, 7u); // two nops
        cc_test::CallSlot<void>(s.Face(0x164), 4, 7u);
        GridCell cell;
        cc_test::CallSlot<void>(s.object, 30, &cell, 7u); // and SetCellIndex, one here
        Log("slot 46 " + N(cc_test::CallSlot<bool>(s.object, 46, 1u, 2u)));
        s.d->mState = 3;
        s.CallVoid("SetTarget", kSetTarget, U(s.target.get()));
        face();
        s.CallVoid("MarkClosed", kMarkClosed);
        face();
        s.d->mState = 3;
        s.CallVoid("Accept without a window", kAccept);
        face();
        s.TakeWindow();
        s.d->mState = 3;
        s.CallVoid("Accept", kAccept);
        face();
    });
}

DIFF_TEST(ClothingDialog_GetName, 0x6cdbef)
{
    Stands stands;
    // The function's static and its guard, put back afterwards (never destroyed: its text is the empty one inside it).
    uint8_t savedObject[0x20], savedGuard[4];
    std::memcpy(savedObject, ctx.image.At<uint8_t>(0x10dd784), sizeof savedObject);
    std::memcpy(savedGuard, ctx.image.At<uint8_t>(0x10dd7a4), sizeof savedGuard);
    Run(ctx, "name", [](ClosetScene &s) {
        cRZString *first = s.Call<cRZString *>(kGetName);
        cRZString *second = s.Call<cRZString *>(kGetName);
        Log("same " + N(first == second) + " text '" + first->ToChar() + "'");
    });
    std::memcpy(ctx.image.At<uint8_t>(0x10dd784), savedObject, sizeof savedObject);
    std::memcpy(ctx.image.At<uint8_t>(0x10dd7a4), savedGuard, sizeof savedGuard);
}

// ---- The window -----------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingDialog_WindowComesAndGoes, 0x6cf346)
{
    Stands stands;
    WindowMessage message = Message(0);
    Run(ctx, "no window", [&](ClosetScene &s) {
        s.CallBool("comes", kOnGenMessage5, static_cast<void *>(nullptr), &message);
    });
    Run(ctx, "an empty window", [&](ClosetScene &s) { s.CallBool("comes", kOnGenMessage5, s.window.get(), &message); });
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartHair}) {
        for (const int variant : {0, 1, 2, 3, 4, 5, 6}) {
            Run(ctx, "part " + Hex(part) + " variant " + N(variant), [&](ClosetScene &s) {
                s.TakeOutfit();
                s.d->mCategory = kCategoryFormal;
                s.d->mPart = part;
                s.FillWindow();
                if (variant != 1) s.TakePerson();
                if (variant != 2) s.OfferSome();
                if (variant == 3) s.d->mClothes[Dialog::kBottoms].clear();
                if (variant == 4) s.d->mClothes[Dialog::kTops].clear();
                if (variant == 5) {
                    s.d->mIsPlan = true;
                    gFloats.clear();
                }
                if (variant == 6) {
                    s.d->mIsPlan = true;
                    s.window.parts.erase({kClosetTitle, ::cIGZWin::kIid});
                    gFloats["kZAxisRotation"] = -2.0f;
                }
                s.AddProperty();
                s.CallBool("comes", kOnGenMessage5, s.window.get(), &message);
                s.Dump("came");
                s.CallBool("goes", kOnGenMessage6, s.window.get(), &message);
            });
        }
    }
    Run(ctx, "without the plan's title", [&](ClosetScene &s) {
        s.d->mIsPlan = true;
        s.FillWindow();
        s.window.parts.erase({kPlanTitle, ::cIGZWin::kIid});
        s.CallBool("comes", kOnGenMessage5, s.window.get(), &message);
    });
}

DIFF_TEST(ClothingDialog_LoadWindows, 0x6cdc8d)
{
    Stands stands;
    for (const int variant : {0, 1, 2, 3, 4, 5, 6}) {
        Run(ctx, "variant " + N(variant), [&](ClosetScene &s) {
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

DIFF_TEST(ClothingDialog_Show, 0x6cf1c4)
{
    Stands stands;
    for (const int variant : {0, 1, 2, 3, 4, 5}) {
        Run(ctx, "variant " + N(variant), [&](ClosetScene &s) {
            s.TakeOutfit();
            s.TakePerson();
            s.OfferSome();
            s.FillWindow();
            if (variant == 1) s.scriptLoads = false;
            if (variant == 2) s.d->mBusy = true;
            if (variant == 3) s.cells.Set(kCellWinMgr, 0u), s.TakeWindow();
            if (variant == 4) s.hasMainWindow = false;
            if (variant == 5) s.d->mPart = kPartBody;
            s.CallBool("Show", kShow);
        });
    }
}

// ---- Commands -------------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingDialog_OnCommand, 0x6cf831)
{
    Stands stands;
    const uint32_t kThumbnail = cTSWinProcClothingThumbnail::kCommandThumbnailClick;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartHair}) {
        for (const uint32_t state : {0u, 1u, 2u}) {
            Run(ctx, "thumbnail " + Hex(part) + N(state), [&](ClosetScene &s) {
                s.TakeAll();
                s.OfferSome();
                s.FillWindow();
                s.TakeGridWindow();
                s.d->mPart = part;
                s.CallVoid("UpdateLayout", kUpdateLayout);
                WindowMessage message = Message(0, kThumbnail, part == kPartBody ? 0 : 1, state);
                s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
            });
        }
    }
    for (const uint32_t button : {Dialog::kButtonCancel, Dialog::kButtonBodies, 0x1234u}) {
        Run(ctx, "button " + Hex(button), [&](ClosetScene &s) {
            s.TakeAll();
            WindowMessage message = Message(0, kCommandButton, button);
            s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
        });
    }
    Run(ctx, "another command", [&](ClosetScene &s) {
        WindowMessage message = Message(0, 0x1234, Dialog::kButtonCancel);
        s.TakeWindow();
        s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
    });
}

DIFF_TEST(ClothingDialog_OnGridCommand, 0x6cf759)
{
    Stands stands;
    for (const uint32_t button : {Dialog::kButtonAccept, Dialog::kButtonCancel, Dialog::kButtonTops, Dialog::kButtonBottoms,
                                  Dialog::kButtonBodies, 0x1005u, 0x1234u}) {
        for (const uint32_t part : {kPartTop, kPartBottom, kPartBody}) {
            for (const bool hasWindow : {true, false}) {
                Run(ctx, "button " + Hex(button) + " part " + Hex(part) + N(hasWindow), [&](ClosetScene &s) {
                    s.TakeAll();
                    s.OfferSome();
                    s.FillWindow();
                    s.TakeGridWindow();
                    s.d->mPart = part;
                    s.d->mCurrentPage = 1;
                    s.CallVoid("UpdateLayout", kUpdateLayout);
                    WindowMessage message = Message(0, kCommandButton, button);
                    s.CallBool("OnGridCommand", kOnGridCommand, hasWindow ? s.window.get() : nullptr, &message);
                });
            }
        }
    }
}

// ---- The grid -------------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingDialog_Cells, 0x6cda49)
{
    Stands stands;
    for (const uint32_t part : {uint32_t(kPartTop), uint32_t(kPartBottom), uint32_t(kPartBody), uint32_t(kPartHair), 0u}) {
        Run(ctx, "part " + Hex(part), [&](ClosetScene &s) {
            s.OfferSome();
            s.TakeGridWindow();
            s.d->mPart = part;
            Log("count " + N(s.Call<uint32_t>(kGetItemCount)));
            GridCell cell;
            s.CallBool("PopulateCell, an empty cell", kPopulateCell, &cell, 0u);
            s.CallBool("CreateCell", kCreateCell, s.window.get(), &cell);
            Log("cell " + RefText(cell.mWindow) + " " + N(cell.mWinProc.Get() != nullptr));
            s.d->mSelected[0] = 1;
            for (const uint32_t index : {0u, 1u, 2u, 3u}) {
                s.CallBool("PopulateCell", kPopulateCell, &cell, index);
                cRZAutoRefCount<cITSWinProcClothingThumbnail> thumbnail;
                if (!cell.mWinProc->QueryInterface(cITSWinProcClothingThumbnail::kIid, thumbnail.AsPPVoid())) continue;
                Log("thumbnail " + N(thumbnail->GetIndex()) + " " + KeyText(thumbnail->GetKey()) + " " +
                    N(thumbnail->IsSelected()));
            }
            s.Counted([&cell] { cell = GridCell{}; });
        });
    }
    Run(ctx, "a cell of another kind", [](ClosetScene &s) {
        s.OfferSome();
        GridCell cell;
        cell.mWinProc = s.host.As<cIGZWinProc>();
        s.CallBool("PopulateCell", kPopulateCell, &cell, 0u);
    });
    for (const int variant : {0, 1}) {
        Run(ctx, "no script " + N(variant), [&](ClosetScene &s) {
            if (variant == 0) s.cellLoads = false;
            if (variant == 0) s.TakeGridWindow();
            GridCell cell;
            s.CallBool("CreateCell", kCreateCell, s.window.get(), &cell);
            Log("cell " + RefText(cell.mWindow) + " " + N(cell.mWinProc.Get() != nullptr));
        });
    }
}

DIFF_TEST(ClothingDialog_UpdateLayout, 0x6ce08b)
{
    Stands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartFace}) {
        for (const int variant : {0, 1, 2}) {
            Run(ctx, "part " + Hex(part) + " variant " + N(variant), [&](ClosetScene &s) {
                s.TakeAll();
                s.OfferSome();
                s.d->mPart = part;
                if (variant != 1) s.FillWindow();
                s.TakeGridWindow();
                s.CallVoid("UpdateLayout", kUpdateLayout);
                if (variant == 2) return;
                s.CallVoid("again", kUpdateLayout);
            });
        }
    }
}

// ---- The outfit -----------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingDialog_Dress, 0x6cd797)
{
    Stands stands;
    for (const uint32_t part : {kPartTop, kPartBottom, kPartBody}) {
        for (const int variant : {0, 1, 2, 3, 4, 5}) {
            Run(ctx, "part " + Hex(part) + " variant " + N(variant), [&](ClosetScene &s) {
                s.TakeAll();
                s.OfferSome();
                s.outfit.Put(kPartTop, kCategoryTryOn, {0x71});
                s.d->mSelected[Dialog::kTops] = 2;
                s.d->mSelected[Dialog::kBottoms] = 1;
                if (variant == 1) s.d->mOutfit = nullptr;
                if (variant == 2) s.d->mPerson = nullptr;
                if (variant == 3) s.d->mSimView = nullptr;
                if (variant == 4) {
                    s.d->mSelected[Dialog::kTops] = 3; // past the last
                    s.d->mSelected[Dialog::kBodies] = 1;
                    gFloats["kZAxisRotation"] = 3.0f;
                }
                if (variant == 5) gFloats.erase("kZAxisRotation");
                s.CallVoid("Dress", kDress, uint32_t(part));
            });
        }
    }
    Run(ctx, "another part", [](ClosetScene &s) {
        s.TakeAll();
        s.OfferSome();
        s.CallVoid("Dress", kDress, uint32_t(kPartHair));
    });
}

DIFF_TEST(ClothingDialog_AcceptChanges, 0x6cdd9e)
{
    Stands stands;
    for (const int variant : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}) {
        Run(ctx, "variant " + N(variant), [&](ClosetScene &s) {
            s.TakeAll();
            s.d->mCategory = kCategoryFormal;
            s.d->mOutfitFlag = (variant & 1) != 0;
            // The same clothes worn and tried on, in another order; then one change each.
            s.outfit.Put(kPartTop, kCategoryFormal, {1, 2});
            s.outfit.Put(kPartTop, kCategoryTryOn, {2, 1, 9});
            s.outfit.Put(kPartAccessory, kCategoryFormal, {5});
            s.outfit.Put(kPartAccessory, kCategoryTryOn, {5});
            Key &accessory = s.outfit.keys[{kPartAccessory, kCategoryFormal}][0];
            if (variant == 1) s.d->mDialogWindow = nullptr;
            if (variant == 2) s.d->mOutfit = nullptr;
            if (variant == 3) s.outfit.Put(kPartBottom, kCategoryFormal, {3}); // not tried on
            if (variant == 4) s.outfit.Put(kPartHair, kCategoryTryOn, {3});    // not worn
            if (variant == 5) s.outfit.Put(kPartTop, kCategoryFormal, {4});    // one of several is another
            if (variant == 6) {
                s.d->mIsPlan = true;
                s.products[cTSInventoryToken::kClassId] = {&s.New<TokenThing>("newToken")};
            }
            if (variant == 7) accessory.resource ^= 1;
            if (variant == 8) accessory.type ^= 1;
            if (variant == 9) accessory.group ^= 1;
            if (variant == 10) accessory.instance ^= 0x100;
            s.CallBool("AcceptChanges", kAcceptChanges);
        });
    }
}

DIFF_TEST(ClothingDialog_CancelChanges, 0x6cdd5a)
{
    Stands stands;
    for (const int variant : {0, 1, 2, 3}) {
        Run(ctx, "variant " + N(variant), [&](ClosetScene &s) {
            s.TakeAll();
            s.d->mOutfitFlag = variant != 3;
            if (variant == 1) s.d->mDialogWindow = nullptr;
            if (variant == 2) s.d->mOutfit = nullptr;
            s.CallBool("CancelChanges", kCancelChanges);
        });
    }
}

// ---- A business's uniform -------------------------------------------------------------------------------------------

DIFF_TEST(ClothingDialog_StorePlan, 0x6ce216)
{
    Stands stands;
    // A uniform of the owner's: the owner, kind, category, its index and the prices at 0, 5, 9, 10, 11 and 12, then keys.
    const std::vector<int16_t> uniform{0x123, 0, 0, 0, 0, 2, 0, 0, 0, 0x200, 3, 123, 98, 1, 2, 3, 4, 5, 6, 7, 8};
    for (int variant = 0; variant < 19; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ClosetScene &s) {
            s.TakeAll();
            s.d->mIsPlan = true;
            s.d->mCategory = kCategoryAthletic;
            s.d->mCategoryIndex = 3;
            s.d->mFirstPrice = 123;
            s.d->mSecondPrice = 98;
            s.outfit.Put(kPartTop, kCategoryTryOn, {0x81112, 2});
            s.outfit.Put(kPartBottom, kCategoryTryOn, {3});
            s.outfit.Put(kPartBottom, kCategoryAthletic, {4});
            s.products[cTSInventoryToken::kClassId] = {&s.New<TokenThing>("newToken")};
            s.tokens = {nullptr, s.NewToken("otherToken", 0x1234, uniform).get()};
            std::vector<int16_t> properties = uniform;
            if (variant == 1) s.d->mTarget = nullptr;
            if (variant == 2) s.d->mIsPlan = false;
            if (variant == 3) s.cells.Set(kCellGlobals, 0u);
            if (variant == 4) s.hasGameState = false;
            if (variant == 5) s.hasInventory = false;
            if (variant == 6) s.target.faces.clear();
            if (variant == 7) s.simRow = 0;
            if (variant == 8) s.d->mFirstPrice = 45678, s.d->mSecondPrice = -5;
            if (variant == 9) s.outfit.keys.clear();
            if (variant == 10) properties[0] = 0x124;
            if (variant == 11) properties[5] = 1;
            if (variant == 12) properties[10] = 4;
            if (variant == 13) properties[11] = 122;
            if (variant == 14) properties[12] = 99;
            if (variant == 15) properties.resize(12);
            if (variant == 16) properties.resize(13);
            if (variant == 17) properties.resize(13 + 8 * 5); // more pieces than now
            if (variant >= 10) {
                s.tokens.push_back(s.NewToken("token", kUniform, properties).get());
                s.tokens.push_back(s.NewToken("lastToken", kUniform, uniform).get());
            }
            s.CallVoid("StorePlan", kStorePlan);
        });
    }
}

// ---- Bind -----------------------------------------------------------------------------------------------------------

DIFF_TEST(ClothingDialog_BindCloset, 0x6ce6d4)
{
    Stands stands;
    for (int variant = 0; variant < 20; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ClosetScene &s) {
            s.TakeTarget();
            s.d->mState = 3;
            s.arguments[0] = 4; // formal
            SkinThing &top = s.NewSkin(0x11, kPartTop);
            SkinThing &secondTop = s.NewSkin(0x12, kPartTop | kPartBottom);
            SkinThing &bottom = s.NewSkin(0x21, kPartBottom);
            SkinThing &body = s.NewSkin(0x31, kPartBody);
            s.NewSkin(0x41, kPartHair);
            for (const uint32_t instance : {0x11u, 0x12u, 0x21u, 0x31u, 0x41u, 0x99u}) s.Own(instance); // 0x99: no skin
            s.Own(0x51, false);
            for (const uint32_t category : {kCategoryFormal, kCategoryCasual1}) {
                s.outfit.Put(kPartTop, category, {0x12, 0x11});
                s.outfit.Put(kPartBottom, category, {0x21});
                s.outfit.Put(kPartHair, category, {0x41});
            }
            s.outfit.Put(kPartFace, kCategoryTryOn, {0x61});
            if (variant == 1) s.d->mTarget = nullptr;
            if (variant == 2) s.cells.Set(kCellGlobals, 0u);
            if (variant == 3) s.hasObjects = false;
            if (variant == 4) s.objectFound = false;
            if (variant == 5) s.boundObject.faces.clear();
            if (variant == 6) s.arguments[0] = 6; // no outfit to change
            if (variant == 7) s.arguments[0] = -1;
            if (variant == 8) s.outfitLoads = false;
            if (variant == 9) s.hasInfo = false;
            if (variant == 10) s.hasFamilies = false;
            if (variant == 11) s.hasFamily = false;
            if (variant == 12) s.outfit.available = false;
            if (variant == 13) s.outfit.keys.clear();
            if (variant == 14) s.outfit.Put(kPartBody, kCategoryFormal, {0x31});
            if (variant == 15) s.outfit.keys[{kPartTop, kCategoryFormal}].clear();
            if (variant == 16) s.outfit.flag19 = false;
            if (variant == 17) { // of another age, gender, species, category than the sim's
                top.ages = 0x10;
                secondTop.genders = 1;
                bottom.species = 2;
                body.categories = kCategoryAthletic;
            }
            if (variant == 18) {
                top.categories = kCategoryFormal | kCategoryAthletic;
                secondTop.skinTone = s.outfit.skinTone;
                bottom.skinTone = Key{5, 6, 7, 9};
                body.hairTone = Key{9, 10, 11, 13};
            }
            if (variant == 19) {
                s.objectFound = false;
                s.hasBridgePerson = false;
            }
            s.Bind('0');
        });
    }
    Run(ctx, "tones", [](ClosetScene &s) {
        s.TakeTarget();
        s.NewSkin(0x11, kPartTop).hairTone = s.outfit.hairTone;
        s.NewSkin(0x21, kPartBottom).skinTone = Key{0, 0, 0, 1};
        s.Own(0x11);
        s.Own(0x21);
        s.Bind('.');
    });
    Run(ctx, "no object", [](ClosetScene &s) {
        s.TakeTarget();
        s.operand[9] = '1';
        s.CallVoid("Bind", kBind, 0u, U(s.operand));
    });
}

DIFF_TEST(ClothingDialog_BindPlan, 0x6ce6d4)
{
    Stands stands;
    for (int variant = 0; variant < 12; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ClosetScene &s) {
            s.TakeTarget();
            s.d->mFirstPrice = 77;
            s.d->mSecondPrice = 78;
            const std::pair<uint32_t, uint32_t> skins[] = {{0x11, kPartTop},  {0x12, kPartTop},  {0x21, kPartBottom},
                                                           {0x31, kPartBody}, {0x32, kPartBody}, {0x41, kPartHair}};
            for (const auto &[instance, parts] : skins) s.offered.push_back(&s.NewSkin(instance, parts));
            s.offered.insert(s.offered.begin() + 2, nullptr);
            for (const uint32_t category : {kCategoryAthletic, kCategoryCasual1}) {
                s.outfit.Put(kPartTop, category, {0x12});
                s.outfit.Put(kPartBody, category, {0x31, 0x32});
            }
            // After two locals of the tree's: the category, the prices' units, their ten thousands.
            s.locals = {90, 91, 3, 1234, 10567, 2, 3, 92};
            if (variant >= 1 && variant <= 6) s.locals.resize(1 + variant);
            if (variant == 7) s.locals[2] = 6;
            if (variant == 8) s.locals[3] = -1234, s.locals[5] = -1;
            if (variant == 9) s.objectFound = false;
            if (variant == 10) s.offered.clear();
            if (variant == 11) s.outfit.keys.clear();
            s.Bind('1');
        });
    }
}

// ---- Shared free functions ------------------------------------------------------------------------------------------

DIFF_TEST(ClothingDialog_OutfitCategoryOfIndex, 0x23f55f)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0x23f55f);
    for (uint32_t index = 0; index < 20; ++index) {
        for (const uint32_t value : {index, index - 20, index | 0x100}) {
            ++ctx.cases;
            if (original(value) != OutfitCategoryOfIndex(value)) ctx.Fail("index 0x%x", value);
        }
    }
}

DIFF_TEST(ClothingDialog_SetUserDataOfTree, 0x744802)
{
    Stands stands;
    using Fn = void(__cdecl *)(Win *, Win *);
    using VisitorFn = bool(__cdecl *)(Win *, uint32_t, Win *, void *);
    Run(ctx, "a tree of windows", [](ClosetScene &s) {
        WindowThing &child = s.NewWindow("child", 1, s.window);
        s.NewWindow("grandchild", 2, child);
        s.NewWindow("secondChild", 3, s.window);
        const Fn set = s.side == 0 ? s.ctx.Original<Fn>(0x744802) : &SetUserDataOfTree;
        const VisitorFn visit = s.side == 0 ? s.ctx.Original<VisitorFn>(0x7447d3) : &SetUserDataOfTreeVisitor;
        set(s.window.As<Win>(), s.mainWindow.As<Win>());
        s.window.parent = &s.oldParent;
        set(s.window.As<Win>(), nullptr);
        Log("visitor " + N(visit(s.window.As<Win>(), 1, child.As<Win>(), s.mainWindow.get())));
    });
}

} // namespace
} // namespace clothing_test
