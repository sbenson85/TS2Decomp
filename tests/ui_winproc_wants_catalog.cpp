// Differential tests for cTSWinProcWantsCatalog and cTSWinProcWantsCatalogThumbnail (lane 261223zp; src/ui/), the aspiration
// dialog's list of wants. The world, how the sides are run and what is compared: tests/ui_clothing_dialogs_fx.h. The bodies
// folded with other classes' are run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared: SetWant 0x7c07ea asks the want for its
//    definition twice (0x7c0820, 0x7c0858).
//  - The grid's cell size (+0x2c, +0x30) is not compared before something sets it: cTSWinProcGrid's constructor never writes
//    it (+0x28 at 0x7464a0, +0x34 at 0x74664c, nothing between).
//  - SetWant tells the fear frame's visibility in a word whose upper bytes are the want's address (0x7c082c, 0x7c0844); only
//    the low byte is read (SetChildFlagNotify, cGZWin::SetFlag), and only it is compared.
// Preconditions (the original reads through these unchecked): the want's definition (0x7c0827); the UI service manager
// (0x7c08ff) and TSGlobals (0x7c0689).

#include "ui_widget_checks.h"

#include "gz/cIGZBuffer.h"
#include "rz/StaticGetters2.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcWantsCatalog.h"

namespace clothing_test {
namespace {

using Grid = cTSWinProcWantsCatalog;
using Thumbnail = cTSWinProcWantsCatalogThumbnail;
using GA = cTSWinProcWantsCatalogAdapters;
using TA = cTSWinProcWantsCatalogThumbnailAdapters;
using GridCell = cTSWinProcGrid::GridCell;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcWantsCatalog+0", Grid::kOriginalVTable, &Grid::OwnVTable},
    {"cTSWinProcWantsCatalog+8", Grid::kOriginalGridVTable, &Grid::OwnGridVTable},
    {"cTSWinProcWantsCatalog+c", Grid::kOriginalMsgTargetVTable, &Grid::OwnMsgTargetVTable},
    {"cTSWinProcWantsCatalog+160", Grid::kOriginalFaceVTable, &Grid::OwnFaceVTable},
    {"cTSWinProcWantsCatalogThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcWantsCatalogThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPrimary = 4, kSecondary = 5, kTooltipButton = 6;

// A want of the simulator's. fakes: cITSWantInstance, cITSWantDefinition
struct WantThing : Thing {
    Thing definition;
    uint32_t fear = 0, level = 1;
    Thing *target = nullptr;

    WantThing(const std::string &name, uint32_t instance) : Thing(name), definition(name + ".definition")
    {
        const auto icon = [instance](uint32_t which) {
            return [instance, which](const uint32_t *a) {
                const Key key{0x856ddbac, 0x499db772, instance, which};
                std::memcpy(reinterpret_cast<void *>(a[0]), &key, 16);
                return a[0];
            };
        };
        Get(&cITSWantInstance::GetDefinition, [this] { return U(definition.get()); });
        Get(&cITSWantInstance::GetTargetSelector, [this] { return target != nullptr ? U(target->get()) : 0u; });
        Do(SlotOf(&cITSWantInstance::GetPrimaryIcon), 1, icon(1));
        Do(SlotOf(&cITSWantInstance::GetSecondaryIcon), 1, icon(2));
        Do(SlotOf(&cITSWantInstance::FormatDescription), 4, [this](const uint32_t *a) {
            Log(obj.label + ".FormatDescription(" + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + "," + N(a[3] & 0xff) + ")");
            reinterpret_cast<cIGZString *>(a[0])->FromChar(("d" + obj.label).c_str()); // short: no allocation
            return 0u;
        });
        definition.Get(&cITSWantDefinition::IsFear, [this] { return fear; });
        definition.Get(&cITSWantDefinition::GetLevel, [this] { return level; });
    }
};

// The two services the thumbnails ask, and the wants. fakes: cITSUIServiceManager, cITSUIThumbnailService, cITSWantSimulator
template <class T> struct WantsScene : Scene<T> {
    using Base = Scene<T>;
    Thing services{"services"}, thumbnails{"thumbnails"}, simulatorOfWants{"wantSimulator"}, mask{"mask"}, drawn{"drawn"};
    Thing person{"personSelector"}, thing{"objectSelector"};
    bool hasThumbnails = true, hasWants = true, pictureDrawn = true, prebuilt = false;
    std::vector<WantThing *> wants;
    WantRefList category;

    WantsScene(difftest::Context &context, int whichSide, bool directRoute, const Entry &constructor, const Entry &destructor)
        : Base(context, whichSide, directRoute, constructor, destructor)
    {
        const InFake inFake;
        for (Thing *t : {&services, &thumbnails, &simulatorOfWants, &mask, &drawn, &person, &thing}) this->Know(*t);
        this->cells.Set(kCellUIServices, services.get());
        services.Get(&cITSUIServiceManager::GetService3, [this] { return hasThumbnails ? U(thumbnails.get()) : 0u; });
        this->globals.Get(&cITSGlobals::GetWantFearService,
                          [this] { return hasWants ? U(simulatorOfWants.get()) : 0u; });
        simulatorOfWants.Do(SlotOf(&cITSWantSimulator::GetCategoryWants), 1, [this](const uint32_t *a) {
            Log("GetCategoryWants(" + Hex(a[0]) + ")");
            return U(&category);
        });
        mask.Get(&cIGZBuffer::GetWidth, [] { return 33; });
        mask.Get(&cIGZBuffer::GetHeight, [] { return 22; });
        person.Get(&cITSObjectSelector::IsPortalType, [] { return 1; });
        thing.Get(&cITSObjectSelector::IsPortalType, [] { return 0; });
        using Service = cITSUIThumbnailService;
        thumbnails.SpyWide<10>(&Service::GetScaledSelectorThumbnail, "GetScaledSelectorThumbnail",
                               [this](const uint32_t *a) { return Draw(a[4]); });
        thumbnails.SpyWide<29>(&Service::GetScaledCatalogThumbnail, "GetScaledCatalogThumbnail", [this](const uint32_t *a) {
            *reinterpret_cast<uint8_t *>(a[0]) = prebuilt;
            return Draw(a[5]);
        });
        thumbnails.SpyWide<59>(&Service::GetResourceThumbnail, "GetResourceThumbnail", [this](const uint32_t *a) {
            Log("  of " + KeyText(reinterpret_cast<void *>(a[0])));
            return Draw(a[4]);
        });
        for (const uint32_t instance : {0x11u, 0x12u, 0x13u}) {
            WantThing &want = this->template New<WantThing>("want" + N(instance), instance);
            this->Know(want.definition);
            wants.push_back(&want);
            void *const pointer = want.get();
            category.PushBack(pointer);
        }
        wants[1]->fear = 1;
        wants[2]->level = 2;
    }
    ~WantsScene() override
    {
        const InFake inFake;
        category.Clear();
        category.ReleaseAndFree();
    }
    uint32_t Draw(uint32_t out)
    {
        if (pictureDrawn) drawn.HandOut(out);
        return uint32_t(pictureDrawn);
    }
    cITSWantInstance *Want(int index) { return wants[index]->template As<cITSWantInstance>(); }
};

bool __cdecl StandApplyMask(cIGZBuffer *mask, cIGZBuffer *target)
{
    Log("ApplyAlphaMask(" + Tag(mask) + "," + Tag(target) + ")");
    return true;
}
struct WantsStands : Stands {
    shape::StandIn applyMask{0x741d03, &ui_image::ApplyAlphaMask, &StandApplyMask};
};

// ---- cTSWinProcWantsCatalog ----------------------------------------------------------------------------------------

constexpr int kCatalogFace = 0x160;
const Entry kGridConstructor{0x7c0358, 0, -1, &cTSWinProcWantsCatalog_Constructor};
const Entry kGridDeletingDestructor{0x7c04c0, 0, 5, Code(&GA::DeletingDestructor)};
const Entry kGridQueryInterface{0x7c06b6, 0, 0, Code(&GA::QueryInterface)};
const Entry kGridOnGenMessage5{0x7c0b53, 0, 6, Code(&GA::OnGenMessage5)};
const Entry kGridOnGenMessage6{0x7c0c22, 0, 7, Code(&GA::OnGenMessage6)};
const Entry kGridPopulateCell{0x7c0756, 0, 27, Code(&GA::PopulateCell)};
const Entry kGridCreateCell{0x7c0501, 0, 28, Code(&GA::CreateCell)};
const Entry kGridHideCell{0x7c060f, 0, 35, Code(&GA::HideCell)};
const Entry kGridShowAspiration{0x7c0676, kCatalogFace, 4, Code(&GA::ShowAspiration)};

struct GridScene : WantsScene<Grid> {
    GridScene(difftest::Context &context, int whichSide, bool directRoute)
        : WantsScene(context, whichSide, directRoute, kGridConstructor, kGridDeletingDestructor)
    {
        const InFake inFake;
        d->mCellWidth = 40;
        d->mCellHeight = 31;
        NewWindow("thumbArea", 0x1006, window).width = 130;
    }
    WindowThing &NewCell(WindowThing *parent) override
    {
        WindowThing &cell = World::NewCell(parent);
        NewBitmap(cell.obj.label + ".primary", kPrimary, cell).image = &mask;
        NewBitmap(cell.obj.label + ".secondary", kSecondary, cell);
        NewButton(cell.obj.label + ".tooltip", kTooltipButton, cell);
        return cell;
    }
    std::string Fields() override
    {
        std::string text = "window=" + RefText(d->mWindow) + " flags=" + Hex(d->mFlags) + " page=" + N(d->mCurrentPage) +
                           " rows=" + N(d->mRows[0]) + "," + N(d->mRows[1]) + " cells=" + N(d->mMaxCells[0]) + "," +
                           N(d->mMaxCells[1]) + "/" + N(d->mCells.size()) + "/" + N(d->mVisibleCellCount) + " margins=" +
                           N(d->mThumbMarginX[0]) + "," + N(d->mThumbMarginX[1]) + "," + N(d->mThumbMarginY[0]) + "," +
                           N(d->mThumbMarginY[1]) + " wants=";
        for (uint32_t i = 0; i < d->mWants.Size(); ++i) text += Tag(d->mWants.At(i)) + " ";
        return text;
    }
    void ComeUp()
    {
        WindowMessage message = Message(0);
        Counted([&] { cc_test::CallSlot<bool>(object, 6, window.get(), &message); });
    }
    void TakeWants()
    {
        Counted([this] { d->mWants = category; });
    }
};

void RunGrid(difftest::Context &ctx, const std::string &what, const std::function<void(GridScene &)> &body)
{
    Both<GridScene>(ctx, what, body);
}

DIFF_TEST(WantsCatalog_Lifetime, 0x7c0358)
{
    WantsStands stands;
    RunGrid(ctx, "constructed", [](GridScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Grid::kOriginalVTable},
                      {8, Grid::kOriginalGridVTable},
                      {0xc, Grid::kOriginalMsgTargetVTable},
                      {0x160, Grid::kOriginalFaceVTable}});
    });
    DestroyedByEither<GridScene, Grid>(ctx, 0x7c03ed, &cTSWinProcWantsCatalog_Destructor, kGridDeletingDestructor,
                                       [](GridScene &s) {
                                           s.ComeUp();
                                           s.TakeWants();
                                       });
}

DIFF_TEST(WantsCatalog_QueryInterface, 0x7c06b6)
{
    WantsStands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSWinProcWantsCatalog::kIid, cITSWinProcGrid::kIID, 0xdeadbeefu})
        RunGrid(ctx, "iid " + Hex(iid),
                [&](GridScene &s) { AskInterface(s, kGridQueryInterface, iid, {8, 0xc, kCatalogFace}); });
}

DIFF_TEST(WantsCatalog_WindowComesAndGoes, 0x7c0b53)
{
    WantsStands stands;
    for (const bool hasWindow : {true, false}) {
        RunGrid(ctx, "window " + N(hasWindow), [&](GridScene &s) {
            WindowMessage message = Message(0);
            void *const window = hasWindow ? s.window.get() : nullptr;
            s.CallBool("comes", kGridOnGenMessage5, window, &message);
            Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(kCatalogFace), 3)));
            s.TakeWants();
            s.Dump("came");
            // GetItemCount (0x669e54) and the face's GetWindow (0x5da154) are folded bodies.
            Log("items " + N(cc_test::CallSlot<uint32_t>(s.object, 25)));
            s.CallBool("goes", kGridOnGenMessage6, window, &message);
            Log("items " + N(cc_test::CallSlot<uint32_t>(s.object, 25)));
        });
    }
}

DIFF_TEST(WantsCatalog_CreateCell, 0x7c0501)
{
    WantsStands stands;
    for (const int variant : {0, 1, 2}) {
        RunGrid(ctx, "variant " + N(variant), [&](GridScene &s) {
            s.cellLoads = variant != 1;
            GridCell cell;
            s.CallBool("CreateCell", kGridCreateCell, variant == 2 ? nullptr : s.window.get(), &cell);
            Log("cell " + RefText(cell.mWindow) + " " + N(cell.mWinProc.Get() != nullptr));
            Expect(s, (cell.mWinProc.Get() != nullptr) == (variant != 1), "there is a thumbnail");
            if (cell.mWinProc) Log("refs " + N(int32_t(vtpair::WordAt(cell.mWinProc.Get(), 4))));
            s.Counted([&cell] { cell = GridCell{}; });
        });
    }
}

DIFF_TEST(WantsCatalog_PopulateCell, 0x7c0756)
{
    WantsStands stands;
    RunGrid(ctx, "wants", [](GridScene &s) {
        s.TakeWants();
        GridCell cell;
        s.CallBool("an empty cell", kGridPopulateCell, &cell, 0u);
        s.CallVoid("HideCell, an empty cell", kGridHideCell, &cell);
        s.CallBool("CreateCell", kGridCreateCell, s.window.get(), &cell);
        for (const uint32_t index : {0u, 1u, 2u, 3u, 0x80000000u}) s.CallBool("PopulateCell", kGridPopulateCell, &cell, index);
        Expect(s, Logged("dwant19"), "the last want is described");
        s.CallVoid("HideCell", kGridHideCell, &cell);
        s.Counted([&cell] { cell = GridCell{}; });
    });
    RunGrid(ctx, "a cell of another kind", [](GridScene &s) {
        s.TakeWants();
        GridCell cell;
        cell.mWinProc = s.host.As<cIGZWinProc>();
        cell.mWindow = s.window.As<Win>();
        s.CallBool("PopulateCell", kGridPopulateCell, &cell, 0u);
        s.CallVoid("HideCell", kGridHideCell, &cell);
        cell.mWindow = nullptr;
        s.CallVoid("HideCell, no window", kGridHideCell, &cell);
    });
}

DIFF_TEST(WantsCatalog_ShowAspiration, 0x7c0676)
{
    WantsStands stands;
    for (const int variant : {0, 1, 2}) {
        RunGrid(ctx, "variant " + N(variant), [&](GridScene &s) {
            s.ComeUp();
            if (variant == 1) s.hasWants = false;
            if (variant == 2) s.d->mWindow = nullptr;
            s.TakeWants();
            s.CallVoid("ShowAspiration", kGridShowAspiration, 0x20u);
            s.Dump("shown");
            if (variant == 0) {
                Expect(s, s.d->mWants.Size() == 3 && s.d->mCells.size() == 10, "there are ten cells for three wants");
                Expect(s, Logged("dwant17") && Logged("dwant19"), "the wants are described");
            }
            { // another aspiration, with one want
                const InFake inFake;
                s.category.Clear();
                void *const pointer = s.Want(1);
                s.category.PushBack(pointer);
            }
            s.CallVoid("ShowAspiration", kGridShowAspiration, 4u);
            s.Dump("shown again");
        });
    }
}

// ---- cTSWinProcWantsCatalogThumbnail -------------------------------------------------------------------------------

constexpr int kThumbnailFace = 8;
const Entry kThumbnailConstructor{0x7c03a6, 0, -1, &cTSWinProcWantsCatalogThumbnail_Constructor};
const Entry kThumbnailDeletingDestructor{0x7c04e2, 0, 5, Code(&TA::DeletingDestructor)};
const Entry kThumbnailQueryInterface{0x7c0711, 0, 0, Code(&TA::QueryInterface)};
const Entry kThumbnailOnGenMessage5{0x7c0b8d, 0, 6, Code(&TA::OnGenMessage5)};
const Entry kThumbnailOnGenMessage6{0x7c0c43, 0, 7, Code(&TA::OnGenMessage6)};
const Entry kThumbnailSetWant{0x7c07ea, kThumbnailFace, 4, Code(&TA::SetWant)};

struct ThumbnailScene : WantsScene<Thumbnail> {
    BitmapThing *primary, *secondary;
    ButtonThing *button;

    ThumbnailScene(difftest::Context &context, int whichSide, bool directRoute)
        : WantsScene(context, whichSide, directRoute, kThumbnailConstructor, kThumbnailDeletingDestructor)
    {
        const InFake inFake;
        primary = &NewBitmap("primary", kPrimary, window);
        secondary = &NewBitmap("secondary", kSecondary, window);
        button = &NewButton("button", kTooltipButton, window);
        primary->image = &mask;
        secondary->window.width = 17;
        secondary->window.height = 18;
    }
    std::string Fields() override
    {
        return "window=" + RefText(d->mWindow) + " mask=" + RefText(d->mMask) + " picture=" + RefText(d->mPicture) +
               " button=" + RefText(d->mButton);
    }
    void TakeAll()
    {
        d->mWindow = window.As<Win>();
        d->mMask = mask.As<cIGZBuffer>();
        d->mPicture = primary->As<cIGZWinBitmap>();
        d->mButton = button->As<cIGZWinBtn>();
    }
};

void RunThumbnail(difftest::Context &ctx, const std::string &what, const std::function<void(ThumbnailScene &)> &body)
{
    Both<ThumbnailScene>(ctx, what, body);
}

DIFF_TEST(WantsThumbnail_Lifetime, 0x7c03a6)
{
    WantsStands stands;
    RunThumbnail(ctx, "constructed", [](ThumbnailScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Thumbnail::kOriginalVTable}, {8, Thumbnail::kOriginalFaceVTable}});
    });
    DestroyedByEither<ThumbnailScene, Thumbnail>(ctx, 0x7c0421, &cTSWinProcWantsCatalogThumbnail_Destructor,
                                                 kThumbnailDeletingDestructor, [](ThumbnailScene &s) { s.TakeAll(); });
}

DIFF_TEST(WantsThumbnail_QueryInterface, 0x7c0711)
{
    WantsStands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSWinProcWantsCatalogThumbnail::kIid, 0xdeadbeefu})
        RunThumbnail(ctx, "iid " + Hex(iid),
                     [&](ThumbnailScene &s) { AskInterface(s, kThumbnailQueryInterface, iid, {kThumbnailFace}); });
}

DIFF_TEST(WantsThumbnail_WindowComesAndGoes, 0x7c0b8d)
{
    WantsStands stands;
    for (const int variant : {0, 1, 2, 3, 4}) {
        for (const bool taken : {false, true}) {
            RunThumbnail(ctx, "variant " + N(variant) + " again " + N(taken), [&](ThumbnailScene &s) {
                if (taken) s.TakeAll();
                if (variant == 2) s.window.directParts.erase({kPrimary, cIGZWinBitmap::kIID});
                if (variant == 3) s.window.directParts.erase({kTooltipButton, cIGZWinBtn::kIID});
                if (variant == 4) s.primary->image = nullptr;
                WindowMessage message = Message(0);
                s.CallBool("comes", kThumbnailOnGenMessage5, variant == 1 ? nullptr : s.window.get(), &message);
                s.Dump("came");
                Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(kThumbnailFace), 3)));
                if (variant == 0) Expect(s, s.d->mMask && s.d->mButton, "the windows are found");
                s.CallBool("goes", kThumbnailOnGenMessage6, s.window.get(), &message);
            });
        }
    }
}

DIFF_TEST(WantsThumbnail_SetWant, 0x7c07ea)
{
    WantsStands stands;
    for (int variant = 0; variant < 14; ++variant) {
        RunThumbnail(ctx, "variant " + N(variant), [&](ThumbnailScene &s) {
            s.TakeAll();
            int want = 0;
            if (variant == 1) s.d->mWindow = nullptr;
            if (variant == 2) want = 1; // a fear
            if (variant == 3) want = 2; // of the highest level
            if (variant == 4) s.d->mButton = nullptr;
            if (variant == 5) s.d->mPicture = nullptr;
            if (variant == 6) s.d->mMask = nullptr;
            if (variant == 7) s.wants[0]->target = &s.person;
            if (variant == 8) s.wants[0]->target = &s.thing;
            if (variant == 9) s.wants[0]->target = &s.thing, s.prebuilt = true;
            if (variant == 10) s.hasThumbnails = false;
            if (variant == 11) s.pictureDrawn = false;
            if (variant == 12) s.window.directParts.erase({kSecondary, cIGZWinBitmap::kIID});
            s.CallVoid("SetWant", kThumbnailSetWant, variant == 13 ? nullptr : s.Want(want));
            if (variant == 0) {
                Expect(s, Logged("GetResourceThumbnail(") && Logged("primary.SetImage(drawn)"), "the want's icon is shown");
                Expect(s, Logged("secondary.SetImage(drawn)"), "and its second one");
                Expect(s, Logged("button.SetTooltip(\"dwant17\")"), "it is described");
            }
            if (variant == 7) Expect(s, Logged("GetScaledSelectorThumbnail(personSelector,0x21,0x16"), "a Sim is drawn");
            if (variant == 8) Expect(s, Logged("GetScaledCatalogThumbnail("), "an object is drawn");
        });
    }
}

} // namespace
} // namespace clothing_test
