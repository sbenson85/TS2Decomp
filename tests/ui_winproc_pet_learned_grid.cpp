// Differential tests for the grid of what a pet has learned, its thumbnails and its popup
// (src/ui/cTSWinProcLearnedBehaviorsGrid.h, lane 261226o). The world, how the sides are run and what is compared:
// tests/ui_clothing_dialogs_fx.h, tests/ui_pet_grids_fx.h. What cTSWinProcPopup itself does (its tests:
// tests/ui_winproc_enthusiasm_popup.cpp and others) and what cTSWinProcGrid does with a window that comes are stood in for on
// both sides.
//
// Narrowings (what the original does that is not compared; the last addresses are the instructions):
//  - Getters, calls without an effect, are not compared: neither their number nor their order.
//  - 0x77f6f0 (cTSWinProcLearnedBehaviorsGrid's constructor): what cTSWinProcGrid's constructor leaves unwritten starts at
//    zero on both sides (ZeroUnwritten in tests/ui_pet_grids_fx.h; it writes +0x28 at 0x7464a0, then +0x34).
//  - 0x77fdea (ShowPopup): the original calls slot 59 of the header's text interface, which has 29, 0x77fe5a (DEVIATION in
//    the source). The fake header has the window's slot there, and the same area as its window.
// Preconditions (what the original reads through unchecked):
//  - 0x77f9f3 (GetSelectedBehavior): a selection is among the behaviours, 0x77fa19.
//  - 0x7d54a6 (cTSWinProcLearnedBehaviorPopup::SetBehavior): a popup with a behaviour's controls has its window, 0x7d569b.
//
// Bool arguments are 0 or 1, as the callers pass them.

#include "ui_pet_grids_fx.h"

#include "ui/cTSWinProcLearnedBehaviorsGrid.h"
#include "ui/cTSWinProcSimGrid.h" // the vtable with cTSWinProcGrid's slot 6

namespace clothing_test {
namespace {

using Grid = cTSWinProcLearnedBehaviorsGrid;
using Thumbnail = cTSWinProcLearnedBehaviorThumbnail;
using Popup = cTSWinProcLearnedBehaviorPopup;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcLearnedBehaviorThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcLearnedBehaviorPopup+0", Popup::kOriginalVTable, &Popup::OwnVTable},
    {"cTSWinProcLearnedBehaviorPopup+8", Popup::kOriginalFaceVTable, &Popup::OwnFaceVTable},
    {"cTSWinProcLearnedBehaviorsGrid+0", Grid::kOriginalVTable, &Grid::OwnVTable},
    {"cTSWinProcLearnedBehaviorsGrid+8", Grid::kOriginalGridVTable, &Grid::OwnGridVTable},
    {"cTSWinProcLearnedBehaviorsGrid+c", Grid::kOriginalMsgTargetVTable, &Grid::OwnMsgTargetVTable},
    {"cTSWinProcLearnedBehaviorsGrid+160", Grid::kOriginalSimCtrlVTable, &Grid::OwnSimCtrlVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- The thumbnail ---------------------------------------------------------------------------------------------------

using TA = cTSWinProcLearnedBehaviorThumbnailAdapters;
const Entry kThumbConstructor{0x7d4f63, 0, -1, &cTSWinProcLearnedBehaviorThumbnail_Constructor},
    kThumbQuery{0x7d5055, 0, 0, Code(&TA::QueryInterface)}, kThumbComes{0x7d5318, 0, 6, Code(&TA::OnGenMessage5)},
    kThumbGoes{0x7d5468, 0, 7, Code(&TA::OnGenMessage6)}, kThumbId{0x7d5046, 0, 25, Code(&TA::GetItemId)},
    kThumbSet{0x7d52d1, 0, -1, Code(&TA::SetBehavior)}, kThumbRefresh{0x7d507f, 0, -1, Code(&TA::Refresh)},
    kThumbProgress{0x7d52f2, 0, -1, Code(&TA::ShowProgress)}, kThumbDelete{0x7d5027, 0, 5, Code(&TA::DeletingDestructor)};

template <bool Describes, bool ByGrid = false> struct ThumbScene : ThumbnailScene<Thumbnail> {
    FillBarThing *bar;
    BehaviorThing *sit, *heel;
    ThumbScene(difftest::Context &context, int whichSide, bool directRoute)
        : ThumbnailScene(context, whichSide, directRoute, kThumbDelete)
    {
        const InFake inFake;
        bar = &New<FillBarThing>("bar");
        products[cITSWinProcFillBar::kClassId] = {bar};
        sit = &pets.NewBehavior("sit", 0x51);
        heel = &pets.NewBehavior("heel", 0x52);
        heel->score = -300;
        if (ByGrid)
            MakeByGrid({0x77f96b, 0, -1, Code(&cTSWinProcLearnedBehaviorsGridAdapters::CreateThumbnail)});
        else
            Make(kThumbConstructor, uint32_t(Describes));
    }
    std::string Fields() override
    {
        return CellText(*d) + " progress " + RefText(d->mProgress) + " mask " + RefText(d->mMask) + " describes " +
               N(d->mDescribes) + " behavior " + RefText(d->mBehavior) + " label " + RefText(d->mLabel);
    }
    void Id() { Log("id " + Hex(Call<uint32_t>(kThumbId))); }
};

template <bool Describes> void RunThumbnail(difftest::Context &ctx)
{
    using S = ThumbScene<Describes>;
    const std::string kind = "describes " + N(Describes) + " ";
    Both<S>(ctx, kind + "constructed", [](S &s) {
        LogTables(s, {{0, Thumbnail::kOriginalVTable}});
        for (const uint32_t iid : {1u, Thumbnail::kIID, cTSWinProcGridThumbnail::kIID, 0xdeadbeefu})
            AskInterface(s, kThumbQuery, iid, {}, iid != 1);
        s.Id();
        s.CallVoid("ShowProgress", kThumbProgress);
        s.CallVoid("before a window", kThumbSet, s.sit->get(), 1u);
        s.Id();
        WindowMessage message = Message(0);
        s.CallBool("no window", kThumbComes, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 9; ++variant) {
        Both<S>(ctx, kind + "variant " + N(variant), [variant](S &s) {
            if (variant == 1) s.without = {1};
            if (variant == 2) s.without = {2};
            if (variant == 3) s.without = {4};
            if (variant == 4) s.without = {0xaa};
            if (variant == 5) s.products.erase(cITSWinProcFillBar::kClassId);
            if (variant == 6) s.pets.draws = s.pets.drawsOwnPictures = false;
            if (variant == 7) s.pets.hasThumbnails = false;
            if (variant == 8) s.sit->text.clear();
            s.Attach(kThumbComes);
            s.Dump("came");
            s.CallVoid("nothing", kThumbRefresh);
            s.CallVoid("SetBehavior", kThumbSet, s.sit->get(), 0u);
            s.CallVoid("ShowProgress", kThumbProgress);
            s.CallVoid("Refresh", kThumbRefresh);
            s.Id();
            if (variant == 0) {
                Expect(s, Logged("bar.SetValue("), "the progress shows");
                Expect(s, Logged("ApplyAlphaMask("), "the picture is cut");
                Expect(s, Logged(Describes ? "SetTooltip(\"<sit+|sit does+>\")" : "SetTooltip(\"sit+\")"), "the label has the texts");
            }
            s.CallVoid("SetBehavior", kThumbSet, s.heel->get(), 1u);
            s.Dump("shown");
            s.CallVoid("SetBehavior, none", kThumbSet, static_cast<void *>(nullptr), 1u);
            s.CallVoid("SetBehavior", kThumbSet, s.heel->get(), 1u);
            s.Detach(kThumbGoes);
            s.Dump("gone");
            s.Attach(kThumbComes);
        });
    }
    DestroyedByEither<S, Thumbnail>(ctx, 0x7d4fa4, &cTSWinProcLearnedBehaviorThumbnail_Destructor, kThumbDelete, [](S &s) {
        s.Attach(kThumbComes);
        s.CallVoid("SetBehavior", kThumbSet, s.sit->get(), 1u);
    });
}

// The two texts show in the tooltip.
cTSString *__fastcall StandFormat(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t type)
{
    Log("text " + Hex(table & 0xffff) + "," + Hex(entry & 0xffff) + "," + Hex(group) + "," + Hex(type));
    self->ConstructEmpty();
    self->mString.FromChar("<%s|%s>"); // short: no allocation
    return self;
}

DIFF_TEST(PetLearnedGrid_Thumbnail, 0x7d507f)
{
    PetStands stands;
    const shape::StandIn format{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandFormat};
    Both<ThumbScene<false, true>>(ctx, "made by a grid", [](ThumbScene<false, true> &s) {
        s.Dump("made");
        s.Attach(kThumbComes);
        s.CallVoid("SetBehavior", kThumbSet, s.sit->get(), 1u);
        s.Dump("shown");
    });
    RunThumbnail<true>(ctx);
    RunThumbnail<false>(ctx);
}

// ---- What cTSWinProcPopup and cTSWinProcGrid do ---------------------------------------------------------------------------------------

struct PopupState {
    WindowThing *window = nullptr; // the one LoadWindow loads, if it does
    bool loads = true, comes = true;
};
PopupState gPopup;

Popup *OfFace(cITSWinProcPopup *face) { return static_cast<Popup *>(static_cast<cTSWinProcPopup *>(face)); }
void Take(cTSWinProcPopup *popup, void *window)
{
    static_cast<cIGZUnknown *>(window)->AddRef();
    if (popup->mWindow.mObject != nullptr) static_cast<cIGZUnknown *>(popup->mWindow.mObject)->Release();
    popup->mWindow.mObject = window;
}
bool __fastcall StandLoadWindow(cITSWinProcPopup *face)
{
    Log("popup.LoadWindow, script " + Hex(OfFace(face)->GetScriptInstance()));
    if (gPopup.loads) Take(OfFace(face), gPopup.window->get());
    return gPopup.loads;
}
void __fastcall StandHide(cITSWinProcPopup *) { Log("popup.Hide"); }
void __fastcall StandShow(cITSWinProcPopup *) { Log("popup.Show"); }
void __fastcall StandAnchor(cITSWinProcPopup *, void *, int32_t x, int32_t y, uint32_t width)
{
    Log("popup.SetAnchorPosition(" + N(x) + "," + N(y) + "," + N(width) + ")");
}
void __fastcall StandAvoid(cITSWinProcPopup *, void *, const int32_t *rect)
{
    Log("popup.SetAvoidRect(" + N(rect[0]) + "," + N(rect[1]) + "," + N(rect[2]) + "," + N(rect[3]) + ")");
}
bool __fastcall StandPopupComes(cTSWinProcPopup *popup, void *, Win *window, WindowMessage *)
{
    Log("popup.comes(" + Tag(window) + ")");
    if (gPopup.comes) Take(popup, window);
    return gPopup.comes;
}
bool __fastcall StandPopupGoes(cTSWinProcPopup *, void *, Win *window, WindowMessage *)
{
    Log("popup.goes(" + Tag(window) + ")");
    return gPopup.comes;
}

// cTSWinProcGrid's (its test: tests/ui_win_proc_grid_popup.cpp), which reads the same properties in its own way.
bool __fastcall StandGridComes(cTSWinProcGrid *grid, void *, Win *window, WindowMessage *)
{
    Log("grid.comes(" + Tag(window) + ")");
    grid->mWindow = window;
    return window != nullptr;
}

struct PopupStands : PetStands {
    template <class M> static const void *OnFace(M member)
    {
        return shape::VirtualMemberCode(member, static_cast<void *const *>(cTSWinProcPopup::OwnFaceVTable()));
    }
    template <class M> static const void *OnPopup(M member)
    {
        return shape::VirtualMemberCode(member, static_cast<void *const *>(cTSWinProcPopup::OwnVTable()));
    }
    shape::StandIn load{0x748f02, OnFace(&cITSWinProcPopup::LoadWindow), &StandLoadWindow};
    shape::StandIn hide{0x748fa8, OnFace(&cITSWinProcPopup::Hide), &StandHide};
    shape::StandIn show{0x7495da, OnFace(&cITSWinProcPopup::Show), &StandShow};
    shape::StandIn anchor{0x74955a, OnFace(&cITSWinProcPopup::SetAnchorPosition), &StandAnchor};
    shape::StandIn avoid{0x7495a7, OnFace(&cITSWinProcPopup::SetAvoidRect), &StandAvoid};
    shape::StandIn gridComes{0x74892f,
                             shape::VirtualMemberCode(&cRZWinProc4::OnGenMessage5,
                                                      static_cast<void *const *>(cTSWinProcSimGrid::OwnVTable())),
                             &StandGridComes};
    shape::StandIn comes{0x7496dc, OnPopup(&cRZWinProc4::OnGenMessage5), &StandPopupComes};
    shape::StandIn goes{0x749879, OnPopup(&cRZWinProc4::OnGenMessage6), &StandPopupGoes};
};

// The popup's window: a name, a description and a picture.
WindowThing &NewPopupWindow(World &world, Pets &pets, const std::set<uint32_t> &without)
{
    WindowThing &window = world.New<WindowThing>("popup", 0x7100u);
    window.height = 100;
    window.parent = &world.mainWindow; // which destroys it
    if (without.count(Popup::kName) == 0) world.NewWindow("popup.name", Popup::kName, window);
    if (without.count(Popup::kPicture) == 0)
        pets.NewPicture("popup.picture", Popup::kPicture, window).image = &pets.NewImage("popup.mask", 44, 33);
    if (without.count(Popup::kDescription) == 0) {
        TextThing &text = world.New<TextThing>("popup.text", uint32_t(Popup::kDescription));
        world.Know(text.window);
        text.window.top = 40;
        text.window.height = 45; // 15 below it
        window.parts[{Popup::kDescription, cIGZWinText::kIID}] = &text;
    }
    return window;
}

// ---- The popup -------------------------------------------------------------------------------------------------------

using PA = cTSWinProcLearnedBehaviorPopupAdapters;
const Entry kPopupComes{0x7d5796, 0, 6, Code(&PA::OnGenMessage5)}, kPopupGoes{0x7d58ab, 0, 7, Code(&PA::OnGenMessage6)},
    kPopupSet{0x7d54a6, 0, -1, Code(&PA::SetBehavior)}, kPopupDelete{0x77f927, 0, 5, Code(&PA::DeletingDestructor)};

struct PopupScene : PetScene<Popup> {
    WindowThing *shown = nullptr;
    BehaviorThing *sit;
    PopupScene(difftest::Context &context, int whichSide, bool directRoute)
        : PetScene(context, whichSide, directRoute, kPopupDelete)
    {
        gPopup = PopupState{};
        const InFake inFake;
        sit = &pets.NewBehavior("sit", 0x51);
        Make({0x77f6a4, 0, -1, &cTSWinProcLearnedBehaviorPopup_Constructor});
    }
    std::string Fields() override
    {
        return "window " + Tag(d->mWindow.mObject) + " mask " + RefText(d->mMask) + " picture " + RefText(d->mPicture) +
               " name " + RefText(d->mName) + " description " + RefText(d->mDescription) + " script " +
               Hex(cc_test::CallSlot<uint32_t>(object, 25));
    }
    void Comes()
    {
        if (shown == nullptr) {
            const InFake inFake;
            shown = &NewPopupWindow(*this, pets, without);
        }
        WindowMessage message = Message(0);
        CallBool("comes", kPopupComes, shown->get(), &message);
    }
};

DIFF_TEST(PetLearnedGrid_Popup, 0x7d54a6)
{
    PopupStands stands;
    Both<PopupScene>(ctx, "constructed", [](PopupScene &s) {
        LogTables(s, {{0, Popup::kOriginalVTable}, {8, Popup::kOriginalFaceVTable}});
        s.CallVoid("before a window", kPopupSet, s.sit->get());
        gPopup.comes = false;
        s.Comes();
    });
    for (int variant = 0; variant < 9; ++variant) {
        Both<PopupScene>(ctx, "variant " + N(variant), [variant](PopupScene &s) {
            if (variant == 1) s.without = {Popup::kName};
            if (variant == 2) s.without = {Popup::kDescription};
            if (variant == 3) s.without = {Popup::kPicture};
            if (variant == 4) s.pets.draws = s.pets.drawsOwnPictures = false;
            s.Comes();
            s.Dump("came");
            if (variant == 5) s.shown->height = 95;                                       // 10 below the text
            if (variant == 6 || variant == 7) s.shown->height = variant == 6 ? 101 : 100; // the text gets to 100
            if (variant == 8) s.shown->height = 400;                                      // the text stays inside
            s.CallVoid("nothing", kPopupSet, static_cast<void *>(nullptr));
            s.CallVoid("SetBehavior", kPopupSet, s.sit->get());
            if (variant == 0) {
                Expect(s, Logged("popup.name.SetCaption(sit)"), "the name shows");
                Expect(s, Logged("popup.picture.SetImage("), "the picture shows");
            }
            if (variant == 5) Expect(s, Logged("popup.SetHeight(0x6e)"), "the popup grows by the text, with the margin");
            s.CallVoid("SetBehavior, again", kPopupSet, s.sit->get());
            WindowMessage message = Message(0);
            s.CallBool("goes", kPopupGoes, s.shown->get(), &message);
            s.Dump("gone");
            s.Comes();
        });
    }
    DestroyedByEither<PopupScene, Popup>(ctx, 0x77f7b8, &cTSWinProcLearnedBehaviorPopup_Destructor, kPopupDelete,
                                         [](PopupScene &s) { s.Comes(); });
}

// ---- The grid --------------------------------------------------------------------------------------------------------

using GA = cTSWinProcLearnedBehaviorsGridAdapters;
const Entry kGridQuery{0x77fb04, 0, 0, Code(&GA::QueryInterface)}, kGridComes{0x77fe99, 0, 6, Code(&GA::OnGenMessage5)},
    kGridGoes{0x77ff81, 0, 7, Code(&GA::OnGenMessage6)}, kGridPopulate{0x77fd6b, 0, 27, Code(&GA::PopulateCell)},
    kGridIndex{0x77f99f, 0, 31, Code(&GA::GetItemIndex)}, kGridSelected{0x77ffc1, 0, 40, Code(&GA::OnItemSelected)},
    kGridLayout{0x77fb42, 8, 3, Code(&GA::UpdateLayout)}, kGridRefresh{0x77fc98, 0x160, 3, Code(&GA::RefreshSim)},
    kGridCollect{0x77fca3, 0, -1, Code(&GA::CollectBehaviors)},
    kGridBehavior{0x77f9f3, 0, -1, Code(&GA::GetSelectedBehavior)}, kGridLoadPopup{0x77fa83, 0, -1, Code(&GA::LoadPopup)},
    kGridShowPopup{0x77fdea, 0, -1, Code(&GA::ShowPopup)}, kGridDelete{0x77f949, 0, 5, Code(&GA::DeletingDestructor)};

struct LearnedGridScene : GridScene<Grid> {
    WindowThing *nothing;
    TextThing *header;
    NeighborThing *pet;
    LearnedGridScene(difftest::Context &context, int whichSide, bool directRoute)
        : GridScene(context, whichSide, directRoute, kGridDelete)
    {
        gPopup = PopupState{};
        gTexts.clear();
        const InFake inFake;
        gPopup.window = &NewPopupWindow(*this, pets, {});
        FillBarThing &bar = New<FillBarThing>("bar");
        products[cITSWinProcFillBar::kClassId] = {&bar};
        nothing = &NewWindow("nothing", Grid::kNothingText, window);
        nothing->caption.FromChar("<%s>");
        header = &New<TextThing>("header", uint32_t(Grid::kHeader));
        Know(header->window);
        header->window.left = 71;
        header->window.top = 13;
        header->window.width = 57;
        header->Do(SlotOf(&Win::GetScreenAreaPtr), 0, [this](const uint32_t *) { // see the narrowings
            static int32_t area[4];
            const WindowThing &place = header->window;
            const int32_t now[] = {place.left, place.top, place.left + place.width, place.top + place.height};
            std::memcpy(area, now, sizeof area);
            return U(area);
        });
        window.parts[{Grid::kHeader, cIGZWinText::kIID}] = header;
        pet = &pets.New(7, "Rex");
        for (const char *name : {"sit", "heel", "beg"})
            pet->learned.behaviors.push_back(&pets.NewBehavior(name, uint32_t(name[0])));
        person.faces[cITSPerson::kIid] = &person;
        pets.HavePersonLearn();
        pets.ofPerson.behaviors = {pet->learned.behaviors[2]};
        simObject.Get(&cITSObject::GetObjectInfo, [this] { return U(pet->definition.get()); });
        Make({0x77f6f0, 0, -1, &cTSWinProcLearnedBehaviorsGrid_Constructor});
        MadeGrid();
    }
    ~LearnedGridScene() { gTexts.clear(); }
    std::string Fields() override
    {
        std::string text = GridText(*d) + " sim " + Tag(d->mSim.mObject) + " nothing " + RefText(d->mNothingText) + " format " +
                           d->mNothingFormat.ToChar() + " header " + RefText(d->mHeader) + " popup " +
                           N(static_cast<bool>(d->mPopup)) + " kinds " + Hex(d->mKinds) + " behaviors";
        for (uint32_t i = 0; i < d->mBehaviors.Size(); ++i) text += " " + Tag(d->mBehaviors[i]);
        return text;
    }
    void SetSim(void *sim, bool refresh)
    {
        Log("SetSim " + Tag(sim));
        Counted([&] { cc_test::CallSlot<void>(Face(0x160), 1, sim, uint32_t(refresh)); });
    }
    void Comes()
    {
        TakeWindow();
        d->mWindow = nullptr;
        WindowMessage message = Message(0);
        CallBool("comes", kGridComes, window.get(), &message);
    }
    void AskSelected() { Log("selected " + Tag(Call<void *>(kGridBehavior))); }
};

DIFF_TEST(PetLearnedGrid_Grid, 0x77fb42)
{
    PopupStands stands;
    Both<LearnedGridScene>(ctx, "constructed", [](LearnedGridScene &s) {
        LogTables(s, {{0, Grid::kOriginalVTable},
                      {8, Grid::kOriginalGridVTable},
                      {0xc, Grid::kOriginalMsgTargetVTable},
                      {0x160, Grid::kOriginalSimCtrlVTable}});
        for (const uint32_t iid : {1u, Grid::kIID, cITSWinProcGrid::kIID, 0xdeadbeefu})
            AskInterface(s, kGridQuery, iid, {8, 0xc}, iid != 1);
        s.AskSelected();
        s.CallVoid("CollectBehaviors", kGridCollect);
        s.CallVoid("ShowPopup", kGridShowPopup, s.window.get());
        s.CallVoid("UpdateLayout", kGridLayout);
        WindowMessage message = Message(0);
        s.CallBool("no window", kGridComes, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 6; ++variant) {
        Both<LearnedGridScene>(ctx, "variant " + N(variant), [variant](LearnedGridScene &s) {
            if (variant == 1) s.window.parts.erase({Grid::kNothingText, ::cIGZWin::kIid});
            if (variant == 2) s.window.parts.erase({Grid::kHeader, cIGZWinText::kIID});
            {
                const InFake inFake;
                if (variant == 3) gTexts["kLearnedBehaviorsTypeMask"] = "0x5";
                if (variant == 4) gTexts["kOther"] = "1";
            }
            if (variant == 5) gPopup.loads = false;
            s.Comes();
            s.Dump("came");
            if (variant == 3) Expect(s, s.d->mKinds != 0xffffffff, "the script says which kinds");
            s.CallVoid("nobody", kGridLayout);
            s.SetSim(s.pet->get(), false);
            s.CallVoid("CollectBehaviors", kGridCollect);
            s.Dump("collected");
            s.CallVoid("Refresh", kGridRefresh);
            if (variant == 0) Expect(s, s.d->mBehaviors.Size() == 3, "there are three");
            for (const uint32_t id : {uint32_t('s'), uint32_t('b'), 1u}) Log("index " + Hex(s.Call<uint32_t>(kGridIndex, id)));
            s.Populate(kGridPopulate, {0, 2, 3});
            // The popup, without a selection and with one.
            s.AskSelected();
            s.CallBool("LoadPopup", kGridLoadPopup);
            s.CallBool("LoadPopup, again", kGridLoadPopup);
            s.CallVoid("ShowPopup", kGridShowPopup, s.window.get());
            s.Select('h');
            s.AskSelected();
            s.CallVoid("ShowPopup", kGridShowPopup, s.nothing->get());
            if (variant == 0) Expect(s, Logged("popup.SetAnchorPosition(71,13,57)"), "it points at the header");
            s.nothing->left = 200;
            s.CallVoid("ShowPopup, by the grid", kGridShowPopup, static_cast<void *>(nullptr));
            s.Dump("popped up");
            WindowMessage message = Message(0, 0x51, 1);
            s.CallBool("OnItemSelected", kGridSelected, s.nothing->get(), &message);
            // Someone else, and nobody.
            s.SetSim(s.person.get(), true);
            s.Dump("a person");
            s.SetSim(nullptr, true);
            s.Dump("nobody");
            s.SetSim(s.pet->get(), true);
            if (variant == 0) Expect(s, s.d->mBehaviors.Size() == 3, "there are three when the window goes");
            s.CallBool("goes", kGridGoes, s.window.get(), &message);
            if (variant == 0) Expect(s, Logged(".DestroyWindow("), "the popup's window goes too");
            s.Dump("gone");
        });
    }
    DestroyedByEither<LearnedGridScene, Grid>(ctx, 0x77f841, &cTSWinProcLearnedBehaviorsGrid_Destructor, kGridDelete,
                                              [](LearnedGridScene &s) {
                                                  s.Comes();
                                                  s.SetSim(s.pet->get(), true);
                                                  s.CallBool("LoadPopup", kGridLoadPopup);
                                              });
}

} // namespace
} // namespace clothing_test
