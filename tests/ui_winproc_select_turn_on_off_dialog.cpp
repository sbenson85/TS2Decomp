// Differential tests for cTSWinProcSelectTurnOnOffDialog and cTSWinProcTurnOnOffDialogThumbnail (lane 261223zp; src/ui/), the
// picker of a Sim's turn-ons and turn-off. The world, how the sides are run and what is compared:
// tests/ui_clothing_dialogs_fx.h. The bodies folded with other classes' are run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared: Run 0x75d931 asks for the main window three
//    times (0x75d991, 0x75d99c, 0x75d9ab), LoadWindow 0x75d5fe for the parent twice (0x75d646, 0x75d651).
//  - The grid's cell size (+0x2c, +0x30) is not compared before something sets it: cTSWinProcGrid's constructor never writes
//    it (+0x28 at 0x7464a0, +0x34 at 0x74664c, nothing between).
// Preconditions (the original reads through these unchecked): the list of the taken attractions, with an attraction manager
// (0x75daba); a cell's procedure is the dialog's own thumbnail (0x75d90c); a window with a parent for the thumbnail's click
// (0x75dbc5); TSGlobals (0x75da3b, 0x75d6de).

#include "ui_widget_checks.h"

#include "gz/cIGZBuffer.h"
#include "misc/UtilitiesE.h"
#include "ts/cTSAttractionManager.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcSelectTurnOnOffDialog.h"

namespace clothing_test {
namespace {

using Dialog = cTSWinProcSelectTurnOnOffDialog;
using Thumbnail = cTSWinProcTurnOnOffDialogThumbnail;
using DA = cTSWinProcSelectTurnOnOffDialogAdapters;
using TA = cTSWinProcTurnOnOffDialogThumbnailAdapters;
using GridCell = cTSWinProcGrid::GridCell;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSelectTurnOnOffDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcSelectTurnOnOffDialog+8", Dialog::kOriginalGridVTable, &Dialog::OwnGridVTable},
    {"cTSWinProcSelectTurnOnOffDialog+c", Dialog::kOriginalMsgTargetVTable, &Dialog::OwnMsgTargetVTable},
    {"cTSWinProcTurnOnOffDialogThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kButton = 1, kPicture = 2;
constexpr uint32_t kBufferClass = 0xc470d325;

// The attractions and what their pictures need. fakes: cITSAttractionManager, cIGZBuffer
template <class T> struct AttractionScene : Scene<T> {
    using Base = Scene<T>;
    Thing manager{"attractions"}, loaded{"loaded"}, scaled{"scaled"};
    bool hasManager = true, imageLoads = true, bufferInits = true;
    cTSAttraction attractions[6] = {};
    std::vector<uint32_t> available{0, 1, 2, 3, 5};

    AttractionScene(difftest::Context &context, int whichSide, bool directRoute, const Entry &constructor,
                    const Entry &destructor)
        : Base(context, whichSide, directRoute, constructor, destructor)
    {
        const InFake inFake;
        for (Thing *t : {&manager, &loaded, &scaled}) this->Know(*t);
        for (uint32_t i = 0; i < 6; ++i) {
            attractions[i].mIndex = i;
            attractions[i].mNameTable = 0xb1;
            attractions[i].mNameString = static_cast<uint16_t>(0xff00 + i);
            attractions[i].mNameGroup = 0x7f01;
            attractions[i].mIcon = 0xe0 + i;
        }
        this->globals.Get(&cITSGlobals::GetAttractionManager, [this] { return hasManager ? U(manager.get()) : 0u; });
        manager.Get(&cITSAttractionManager::GetAttraction,
                    [this](const uint32_t *a) { return a[0] < 6 ? U(&attractions[a[0]]) : 0u; });
        // The caller's vector: not a fake's body, so its blocks are counted.
        manager.On(SlotOf(&cITSAttractionManager::GetAvailableAttractions), 1, [this](void *, const uint32_t *a) {
            for (const uint32_t index : available)
                reinterpret_cast<cTSAttractionPtrVector *>(a[0])->push_back(&attractions[index]);
            return 0u;
        });
        loaded.Do(SlotOf(&cIGZBuffer::GetNativeColorType), 1, [](const uint32_t *a) {
            *reinterpret_cast<cGZColorType *>(a[0]) = cGZColorType(7, 32);
            return a[0];
        });
        scaled.Spy(&cIGZBuffer::Init, "Init", [this](const uint32_t *) { return uint32_t(bufferInits); });
        this->products[kBufferClass] = {&scaled};
    }
    // A thumbnail's button and picture, found anywhere under its window.
    void Furnish(WindowThing &cell)
    {
        BitmapThing &picture = this->NewBitmap(cell.obj.label + ".picture", kPicture, cell);
        picture.window.width = 17;
        picture.window.height = 18;
        cell.parts[{kPicture, cIGZWinBitmap::kIID}] = &picture;
        cell.parts[{kButton, cIGZWinBtn::kIID}] = &this->NewButton(cell.obj.label + ".pick", kButton, cell);
    }
    virtual bool ImageLoads(uint32_t out)
    {
        if (imageLoads) loaded.HandOut(out);
        return imageLoads;
    }
};

// Of either scene.
std::function<bool(uint32_t)> gLoadImage;
bool __cdecl StandLoadImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    Log("LoadUIImageResource(" + Hex(instance) + "," + Hex(iid) + "," + Hex(group) + ")");
    return gLoadImage(U(out));
}
bool __cdecl StandResample(cIGZBuffer *to, cIGZBuffer *from, uint8_t zero)
{
    Log("ResampleBuffer(" + Tag(to) + "," + Tag(from) + "," + N(zero) + ")");
    return true;
}
bool __cdecl StandPostWords(cIGZWin *window, uint32_t id, uint32_t a, uint32_t b, uint32_t c)
{
    Log("PostWindowMessageWords(" + Tag(window) + "," + Hex(id) + "," + Hex(a) + "," + Hex(b) + "," + Hex(c) + ")");
    return true;
}
struct AttractionStands : Stands {
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadImage};
    shape::StandIn resample{0x74437e, &ui_image::ResampleBuffer, &StandResample};
    shape::StandIn post{0xb6dfe0, &PostWindowMessageWords, &StandPostWords};
    ~AttractionStands() { gLoadImage = nullptr; }
};

// ---- cTSWinProcSelectTurnOnOffDialog -------------------------------------------------------------------------------

const Entry kDialogConstructor{0x75d3c7, 0, -1, &cTSWinProcSelectTurnOnOffDialog_Constructor};
const Entry kDialogDeletingDestructor{0x75d4af, 0, 5, Code(&DA::DeletingDestructor)};
const Entry kDialogOnCommand{0x75dbdf, 0, 13, Code(&DA::OnCommand)};
const Entry kDialogPopulateCell{0x75d8da, 0, 27, Code(&DA::PopulateCell)};
const Entry kDialogCreateCell{0x75d4f0, 0, 28, Code(&DA::CreateCell)};
const Entry kDialogOnGridCommand{0x75db77, 0, 39, Code(&DA::OnGridCommand)};
const Entry kDialogRun{0x75d931, 0, 46, Code(&DA::Run)};
const Entry kDialogLoadWindow{0x75d5fe, 0, 48, Code(&DA::LoadWindow)};

struct DialogScene : AttractionScene<Dialog> {
    std::function<uint32_t()> whileOpen;

    DialogScene(difftest::Context &context, int whichSide, bool directRoute)
        : AttractionScene(context, whichSide, directRoute, kDialogConstructor, kDialogDeletingDestructor)
    {
        const InFake inFake;
        d->mCellWidth = 40;
        d->mCellHeight = 31;
        NewWindow("thumbArea", 0x1006, window).width = 130;
        window.parent = &oldParent;
        gLoadImage = [this](uint32_t out) { return ImageLoads(out); };
        // Not a fake's body: what the player does meanwhile runs the class.
        winMgr.On(SlotOf(&ifaces::cIGZWinMgr::DoModal), 1, [this](void *, const uint32_t *a) {
            Log("winMgr.DoModal(" + Tag(reinterpret_cast<void *>(a[0])) + ") " + Fields());
            return whileOpen ? whileOpen() : 1u;
        });
    }
    WindowThing &NewCell(WindowThing *parent) override
    {
        WindowThing &cell = World::NewCell(parent);
        Furnish(cell);
        return cell;
    }
    std::string Fields() override
    {
        std::string text = "selected=" + N(d->mSelected) + " window=" + RefText(d->mWindow) + " flags=" + Hex(d->mFlags) +
                           " page=" + N(d->mCurrentPage) + " cells=" + N(d->mCells.size()) + "/" +
                           N(d->mVisibleCellCount) + " margins=" + N(d->mThumbMarginX[0]) + "," + N(d->mThumbMarginX[1]) +
                           "," + N(d->mThumbMarginY[0]) + "," + N(d->mThumbMarginY[1]) + " attractions=";
        for (const cTSAttraction *attraction : d->mAttractions) text += N(attraction->mIndex) + " ";
        return text;
    }
    void Offer(std::initializer_list<uint32_t> indices)
    {
        Counted([&] {
            for (const uint32_t index : indices) d->mAttractions.push_back(&attractions[index]);
        });
    }
};

void RunDialog(difftest::Context &ctx, const std::string &what, const std::function<void(DialogScene &)> &body)
{
    Both<DialogScene>(ctx, what, body);
}

DIFF_TEST(SelectTurnOnOff_Lifetime, 0x75d3c7)
{
    AttractionStands stands;
    RunDialog(ctx, "constructed", [](DialogScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Dialog::kOriginalVTable}, {8, Dialog::kOriginalGridVTable}, {0xc, Dialog::kOriginalMsgTargetVTable}});
        for (const uint32_t iid : {1u, 0x22e85d8eu, cITSWinProcGrid::kIID, 0xdeadbeefu}) {
            void *out = nullptr;
            Log("interface " + N(cc_test::CallSlot<bool>(s.object, 0, iid, &out)) + Tag(out));
        }
    });
    DestroyedByEither<DialogScene, Dialog>(ctx, 0x75d43b, &cTSWinProcSelectTurnOnOffDialog_Destructor,
                                           kDialogDeletingDestructor, [](DialogScene &s) { s.Offer({1, 2, 3}); });
}

DIFF_TEST(SelectTurnOnOff_LoadWindow, 0x75d5fe)
{
    AttractionStands stands;
    for (const int variant : {0, 1, 2, 3, 4, 5, 6, 7}) {
        RunDialog(ctx, "variant " + N(variant), [&](DialogScene &s) {
            if (variant == 2) s.scriptLoads = false;
            if (variant == 3) s.scriptHasSet = false;
            if (variant == 4) s.scriptHasWindow = false;
            if (variant == 5) s.window.parent = nullptr;
            if (variant == 6) s.window.faces.erase(cIGZWinProcHost::kIID);
            if (variant == 7) s.hostAnswer = false;
            void *controls = nullptr;
            s.CallBool("LoadWindow", kDialogLoadWindow, variant == 1 ? nullptr : &controls);
            Log("controls " + Tag(controls));
            if (variant == 0) Expect(s, s.d->mWindow && Logged("oldParent.RemoveChild(window)"), "the window is taken");
        });
    }
}

DIFF_TEST(SelectTurnOnOff_Run, 0x75d931)
{
    AttractionStands stands;
    for (int variant = 0; variant < 16; ++variant) {
        RunDialog(ctx, "variant " + N(variant), [&](DialogScene &s) {
            int32_t current = 2;
            Dialog::Taken taken;
            {
                const InFake inFake;
                taken.assign({2, -1, 3});
            }
            s.whileOpen = [&s] { // the player picks the last one
                WindowMessage picked = Message(0, Thumbnail::kCommandAttractionPicked, 5);
                Log("picks " + N(cc_test::CallSlot<bool>(s.object, 13, s.window.get(), &picked)));
                return 1u;
            };
            if (variant == 1) s.whileOpen = [] { return 0u; };
            if (variant == 2) current = -1;
            if (variant == 3) current = 77; // none of the manager's
            if (variant == 4) current = 0; // nor is it taken
            if (variant == 5) s.hasManager = false;
            if (variant == 6) s.available.clear();
            if (variant == 7) s.available.clear(), current = -1;
            if (variant == 8) s.scriptLoads = false;
            if (variant == 9) s.hostAnswer = false;
            if (variant == 10) s.cells.Set(kCellSecondWinMgr, nullptr);
            if (variant == 11) s.hasMainWindow = false;
            if (variant == 12) s.mainWindow.width = 300, s.mainWindow.height = 151; // smaller than the dialog, by odd sizes
            if (variant == 13) s.whileOpen = nullptr, s.d->mSelected = 3;
            if (variant == 14) s.Offer({5, 5}), s.d->mFlags = 0xffffffff;
            if (variant == 15) { // closed by the player after a pick
                const auto pick = s.whileOpen;
                s.whileOpen = [pick] { return pick() - 1; };
            }
            s.CallBool("Run", kDialogRun, current, &taken);
            Log("selected " + N(cc_test::CallSlot<int32_t>(s.object, 47)));
            s.Dump("ran");
            if (variant == 0) {
                Expect(s, s.d->mAttractions.size() == 4 && s.d->mAttractions[0]->mIndex == 2, "the current one comes first");
                Expect(s, s.d->mCells.size() == 3, "as many cells as the window has room for");
                Expect(s, s.d->mSelected == 5, "the pick is remembered");
                Expect(s, Logged("window.MoveTo("), "the window is centred");
            }
            if (variant == 15) Expect(s, s.d->mSelected == -1, "a pick is forgotten when the dialog is cancelled");
            const InFake inFake;
            taken.clear();
        });
    }
}

DIFF_TEST(SelectTurnOnOff_Commands, 0x75dbdf)
{
    AttractionStands stands;
    const auto command = [&ctx](const std::string &what, uint32_t param1, uint32_t param2, bool grid, bool hasWindow = true) {
        RunDialog(ctx, what, [&](DialogScene &s) {
            s.d->mWindow = s.window.As<Win>();
            s.Offer({0, 1, 2});
            s.d->mCurrentPage = 1;
            WindowMessage message = Message(0, param1, param2);
            void *const window = hasWindow ? s.oldParent.get() : nullptr;
            if (grid) {
                s.CallBool("OnGridCommand", kDialogOnGridCommand, window, &message);
            } else {
                s.CallBool("OnCommand", kDialogOnCommand, window, &message);
            }
            s.Dump("commanded");
        });
    };
    command("picked", Thumbnail::kCommandAttractionPicked, 2, false);
    command("picked none", Thumbnail::kCommandAttractionPicked, 0xffffffff, false);
    command("another", 0x1234, 2, false);
    command("button, accept", kCommandButton, Dialog::kAcceptButton, false);
    command("button, cancel", kCommandButton, Dialog::kCancelButton, false);
    for (const uint32_t button : {Dialog::kAcceptButton, Dialog::kCancelButton, 0x1005u}) {
        command("grid " + Hex(button), kCommandButton, button, true);
        command("grid, no window " + Hex(button), kCommandButton, button, true, false);
    }
}

DIFF_TEST(SelectTurnOnOff_Cells, 0x75d8da)
{
    AttractionStands stands;
    for (const int variant : {0, 1, 2}) {
        RunDialog(ctx, "variant " + N(variant), [&](DialogScene &s) {
            s.cellLoads = variant != 1;
            s.Offer({4, 1, 3});
            s.d->mSelected = 1;
            GridCell cell;
            s.CallBool("an empty cell", kDialogPopulateCell, &cell, 0u);
            s.CallBool("CreateCell", kDialogCreateCell, variant == 2 ? nullptr : s.window.get(), &cell);
            Log("cell " + RefText(cell.mWindow) + " " + N(cell.mWinProc.Get() != nullptr));
            Expect(s, (cell.mWinProc.Get() != nullptr) == (variant != 1), "there is a thumbnail");
            for (const uint32_t index : {0u, 1u, 2u, 3u, 0x80000000u})
                s.CallBool("PopulateCell", kDialogPopulateCell, &cell, index);
            if (variant != 1) Expect(s, Logged(".pick.SetOn()") && Logged(".pick.SetOff()"), "the selected one is shown");
            cc_test::CallSlot<void>(s.object, 30, &cell, 7u); // SetCellIndex
            s.Counted([&cell] { cell = GridCell{}; });
        });
    }
}

// ---- cTSWinProcTurnOnOffDialogThumbnail ----------------------------------------------------------------------------

const Entry kThumbnailConstructor{0x75d408, 0, -1, &cTSWinProcTurnOnOffDialogThumbnail_Constructor};
const Entry kThumbnailDeletingDestructor{0x75d4d1, 0, 5, Code(&TA::DeletingDestructor)};
const Entry kThumbnailOnGenMessage5{0x75db4d, 0, 6, Code(&TA::OnGenMessage5)};
const Entry kThumbnailOnGenMessage6{0x75dc3b, 0, 7, Code(&TA::OnGenMessage6)};
const Entry kThumbnailOnButtonClick{0x75dbb1, 0, 25, Code(&TA::OnButtonClick)};
const Entry kThumbnailSetAttraction{0x75d6bd, 0, 27, Code(&TA::SetAttraction)};
const Entry kThumbnailSetSelected{0x75d8c0, 0, 29, Code(&TA::SetSelected)};

struct ThumbnailScene : AttractionScene<Thumbnail> {
    ThumbnailScene(difftest::Context &context, int whichSide, bool directRoute)
        : AttractionScene(context, whichSide, directRoute, kThumbnailConstructor, kThumbnailDeletingDestructor)
    {
        const InFake inFake;
        Furnish(window);
        window.parent = &oldParent;
        gLoadImage = [this](uint32_t out) { return ImageLoads(out); };
    }
    std::string Fields() override { return "window=" + RefText(d->mWindow) + " attraction=" + N(d->mAttraction); }
};

void RunThumbnail(difftest::Context &ctx, const std::string &what, const std::function<void(ThumbnailScene &)> &body)
{
    Both<ThumbnailScene>(ctx, what, body);
}

DIFF_TEST(TurnOnOffDialogThumbnail_Lifetime, 0x75d408)
{
    AttractionStands stands;
    RunThumbnail(ctx, "constructed", [](ThumbnailScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Thumbnail::kOriginalVTable}});
    });
    DestroyedByEither<ThumbnailScene, Thumbnail>(ctx, 0x75d465, &cTSWinProcTurnOnOffDialogThumbnail_Destructor,
                                                 kThumbnailDeletingDestructor,
                                                 [](ThumbnailScene &s) { s.d->mWindow = s.window.As<Win>(); });
}

// OnCommand 0x62d007 and the getters by their slots.
DIFF_TEST(TurnOnOffDialogThumbnail_Window, 0x75db4d)
{
    AttractionStands stands;
    for (const bool hasWindow : {true, false}) {
        RunThumbnail(ctx, "window " + N(hasWindow), [&](ThumbnailScene &s) {
            WindowMessage message = Message(0);
            s.CallBool("comes", kThumbnailOnGenMessage5, hasWindow ? s.window.get() : nullptr, &message);
            Log("window " + Tag(cc_test::CallSlot<void *>(s.object, 26)));
            s.Dump("came");
            for (const uint32_t on : {0u, 1u}) s.CallVoid("SetSelected", kThumbnailSetSelected, on);
            s.CallVoid("SetAttraction", kThumbnailSetAttraction, 3);
            Log("attraction " + N(cc_test::CallSlot<int32_t>(s.object, 28)));
            if (hasWindow) {
                for (const uint32_t command : {kCommandButton, 0x1234u}) {
                    for (const uint32_t id : {kButton, kPicture}) {
                        WindowMessage click = Message(0, command, id);
                        Log("OnCommand " + N(cc_test::CallSlot<bool>(s.object, 13, s.window.get(), &click)));
                        s.CallBool("OnButtonClick", kThumbnailOnButtonClick, s.window.get(), &click);
                    }
                }
                Expect(s, Logged("PostWindowMessageWords(oldParent,0x3,0x8fa83d99,0x3,0x0)"), "the parent hears of a click");
            }
            s.CallBool("goes", kThumbnailOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(TurnOnOffDialogThumbnail_SetAttraction, 0x75d6bd)
{
    AttractionStands stands;
    for (int variant = 0; variant < 9; ++variant) {
        RunThumbnail(ctx, "variant " + N(variant), [&](ThumbnailScene &s) {
            s.d->mWindow = s.window.As<Win>();
            if (variant == 1) s.d->mWindow = nullptr;
            if (variant == 2) s.hasManager = false;
            if (variant == 4) s.imageLoads = false;
            if (variant == 5) s.window.parts.erase({kPicture, cIGZWinBitmap::kIID});
            if (variant == 6) s.window.parts.erase({kButton, cIGZWinBtn::kIID});
            if (variant == 7) s.products.clear();
            if (variant == 8) s.bufferInits = false;
            s.CallVoid("SetAttraction", kThumbnailSetAttraction, variant == 3 ? 77 : 4);
            if (variant == 0) {
                Expect(s, Logged("scaled.Init(0x11,0x12,0x7,0x20)") && Logged("ResampleBuffer(scaled,loaded,0)"),
                       "the picture is made to fit");
                Expect(s, Logged("window.picture.SetImage(scaled)") && Logged("window.pick.SetTooltip("), "it is shown");
            }
        });
    }
}

} // namespace
} // namespace clothing_test
