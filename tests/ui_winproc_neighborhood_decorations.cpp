// Differential tests for cTSWinProcNeighborhoodUCPSubPanelCANHObjects (lane 261225zy;
// src/ui/cTSWinProcNeighborhoodUCPSubPanelCANHObjects.h). tests/ui_winproc_neighborhood_panel_fx.h says what is compared. The
// catalog has its own tests: its constructor, stood in on both sides, makes an object that logs what it is told.
//
// Narrowing:
// 0x5dbfeb leaves +0x1c (the undo manager) and +0x28 (the kind shown) unset: the window's arrival sets them (0x5dc97f,
// 0x5dca62). Ours sets them, so the tests start every page with no undo manager, and compare the kind only once the page has
// a window.
// Precondition: with a grid the window has the place the grid starts at: 0x5dc281 uses it unchecked (0x5dc3c1).

#include "ui_winproc_neighborhood_panel_fx.h"

#include "sg/cCameraEffectsSupport.h"
#include "ts/cITSProductCatalogObjects.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/cTSWinProcNeighborhoodUCPSubPanelCANHObjects.h"

namespace nhood_decorations_test {

using namespace nhoodpanel;
using Page = cTSWinProcNeighborhoodUCPSubPanelCANHObjects;
using A = cTSWinProcNeighborhoodUCPSubPanelCANHObjectsAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodUCPSubPanelCANHObjects+0", Page::kOriginalVTable, &Page::OwnVTable},
    {"cTSWinProcNeighborhoodUCPSubPanelCANHObjects+8", Page::kOriginalPanelVTable, &Page::OwnPanelVTable},
    {"cTSWinProcNeighborhoodUCPSubPanelCANHObjects+10", Page::kOriginalFaceVTable, &Page::OwnFaceVTable},
    {"cTSWinProcNeighborhoodUCPSubPanelCANHObjects+14", Page::kOriginalMsgTargetVTable, &Page::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x5dc3ec, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x5dc163, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x5dc8dc, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x5dcbc3, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x5dcb6e, 0, 13, Code(&A::OnCommand)};
const Entry kOnButtonClick{0x5dca8c, 0, 25, Code(&A::OnButtonClick)};
const Entry kRefresh{0x5dc449, 0, -1, Code(&A::Refresh)}; // of the object itself: its slot has a thunk, 0x5dc441
const Entry kSetShown{0x5dc795, 8, 6, Code(&A::SetShown)};
const Entry kDoMessage{0x5dc182, 0x14, 3, Code(&A::DoMessage)};
const Entry kLayOut{0x5dc281, 0, -1, MemberAddress<&Page::LayOut>()};
const Entry kFitWidth{0x5dc4a5, 0, -1, MemberAddress<&Page::FitWidth>()};
const Entry kPickProduct{0x5dc588, 0, -1, MemberAddress<&Page::PickProduct>()};
const Entry kSelectTool{0x5dc6c4, 0, -1, MemberAddress<&Page::SelectTool>()};
const Entry kShowKind{0x5dc73f, 0, -1, MemberAddress<&Page::ShowKind>()};
const Entry kCheckKindButton{0x5dc8a8, 0, -1, MemberAddress<&Page::CheckKindButton>()};
const Entry kOnProductSelected{0x5dcb48, 0, -1, MemberAddress<&Page::OnProductSelected>()};

// fakes: cITSProduct, cITSProductNeighborhoodObject. A product with virtual bases: the table at +4 leads to them, the first
// cIGZUnknown and the third the product's id (0x5dc641 and 0x5dc65c read these places).
struct ProductThing {
    struct Layout {
        void *mTable = nullptr;
        const int32_t *mBases;
    } layout;
    int32_t bases[4];
    Thing unknown{"product"}, identity{"product id"};
    bool isDecoration = true;

    ProductThing()
    {
        const auto from = [this](Thing &base) { return static_cast<int32_t>(U(base.get()) - U(&layout.mBases)); };
        bases[0] = -4;
        bases[1] = bases[2] = from(unknown);
        bases[3] = from(identity);
        layout.mBases = bases;
        unknown.Do(0, 2, [this](const uint32_t *a) {
            if (a[0] != nTSCatalogProducts::cITSProductNeighborhoodObject::kIid || !isDecoration) return Al(false);
            ++unknown.net;
            Out(a[1], &layout);
            return Al(true);
        });
        identity.Answer(2, [] { return 0x99aabbccu; });
    }
    void *Get() { return &layout; }
};

struct DecorationsScene : PanelScene {
    Page *page = nullptr;
    int madeCatalogs = 0;
    bool gridHasWindow = true, gridIsShown = false, hasProducts = true, canUndo = true, canRedo = false;
    uint32_t panelMode = cITSMainToolbar::kNeighborhoodMode;
    HostThing gridHost{"gridHost"};
    Thing undoManager{"undoManager"}, camera{"camera"}; // fakes: cITSUserToolUndoManager, cICameraEffectsSupport
    bool hasCamera = true;
    OnOffButton undo{"undo", Page::kUndoButton}, redo{"redo", Page::kRedoButton};
    FullWindow filler{"filler", Page::kFiller}, endCap{"endCap", Page::kEndCap}, controlsPart{"controlsPart", Page::kControls},
        gridPlace{"gridPlace", Page::kGridPlace}, grid{"grid", Page::kGridWindow};
    ProductThing product;

    DecorationsScene(difftest::Context &context, int whichSide, bool directRoute)
        : PanelScene(context, whichSide, directRoute)
    {
        for (Thing *thing : {static_cast<Thing *>(&gridHost), &undoManager, &camera, static_cast<Thing *>(&undo),
                             static_cast<Thing *>(&redo), static_cast<Thing *>(&undo.window),
                             static_cast<Thing *>(&redo.window), static_cast<Thing *>(&filler), static_cast<Thing *>(&endCap),
                             static_cast<Thing *>(&controlsPart), static_cast<Thing *>(&gridPlace),
                             static_cast<Thing *>(&grid), &product.unknown, &product.identity})
            Know(*thing);
        names[product.Get()] = "product";
        window.directParts[{Page::kGridWindow, cIGZWinGen::kIID}] = &gridHost;
        window.directParts[{Page::kUndoButton, cIGZWinBtn::kIID}] = &undo;
        window.directParts[{Page::kRedoButton, cIGZWinBtn::kIID}] = &redo;
        for (FullWindow *part : {&filler, &endCap, &controlsPart}) window.parts[{part->id, ::cIGZWin::kIid}] = part;
        window.children[Page::kGridPlace] = &gridPlace;
        controlsPart.area = {0, 1, 120, 50};
        filler.area = {11, 2, 31, 52};
        endCap.area = {200, 3, 215, 53};
        gridPlace.area = {100, 4, 150, 54};
        grid.area = {5, 6, 305, 56};
        toolbar.Answer(Slot(&cITSMainToolbar::PanelMode), [this] { return panelMode; });
        toolbar.Answer(Slot(&cITSMainToolbar::GetUndoManager), [this] { return U(undoManager.get()); });
        undoManager.Answer(Slot(&cITSUserToolUndoManager::CanUndo), [this] { return Al(canUndo); });
        undoManager.Answer(Slot(&cITSUserToolUndoManager::CanRedo), [this] { return Al(canRedo); });
        undoManager.Say(Slot(&cITSUserToolUndoManager::Undo), "Undo");
        undoManager.Say(Slot(&cITSUserToolUndoManager::Redo), "Redo");
        globals.Answer(Slot(&cITSGlobals::GetCameraEffectsSupport), [this] { return hasCamera ? U(camera.get()) : 0u; });
        camera.Say(Slot(&nTSSG::cICameraEffectsSupport::SetSuppressDrift), "SetSuppressDrift", "b");
    }
    void TakeObject()
    {
        page = static_cast<Page *>(static_cast<cRZWinProc4 *>(object));
        page->mUndoManager = nullptr;
    }
    void Make()
    {
        Build(Page::kSize, 0x5dbfeb, cTSWinProcNeighborhoodUCPSubPanelCANHObjects_Constructor, "page", {8, 0x10, 0x14});
        TakeObject();
    }
    void MakeAttached()
    {
        Make();
        WindowMessage message = Message(5);
        CallBool("attach", kOnGenMessage5, window.get(), &message);
    }
    void DumpClassTables()
    {
        DumpTables({{0, Page::kOriginalVTable}, {8, Page::kOriginalPanelVTable}, {0x10, Page::kOriginalFaceVTable},
                    {0x14, Page::kOriginalMsgTargetVTable}});
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window " + Tag(page->mWindow.Get()) + " catalog " + Tag(page->mCatalog.Get()) + " undo " +
            Tag(page->mUndoManager) + " " + Tag(page->mUndoButton.Get()) + " " + Tag(page->mRedoButton.Get()) + " parts " +
            Tag(page->mFiller.Get()) + " " + Tag(page->mEndCap.Get()) + " " + Tag(page->mControls.Get()));
        std::string ids = at + "messages";
        for (const uint32_t id : page->mMessageIds) ids += " " + Hex(id);
        Log(ids);
        if (madeCatalogs != 0) Log(at + "kind " + Hex(uint32_t(page->mKind)));
    }
};
DecorationsScene &TheScene() { return static_cast<DecorationsScene &>(*gScene); }

struct MadeCatalog : Made<cITSWinProcCatalog> {
    using Made::Made;
    void Unexpected(const char *what) { Say(std::string("is asked for ") + what); }
    void ShowKind(CatalogKind kind) override { Say("ShowKind " + Hex(uint32_t(kind))); }
    void ShowFunctionSort(uint32_t, uint32_t) override { Unexpected("a sort"); }
    void ShowBuildSort(uint32_t, uint32_t) override { Unexpected("a build sort"); }
    void ShowRoomSort(uint32_t, uint32_t) override { Unexpected("a room"); }
    void ShowCommunitySort(uint32_t, uint32_t) override { Unexpected("a community sort"); }
    void ShowCollection(cIGZUnknown *) override { Unexpected("a collection"); }
    bool HasFunctionSort(uint32_t, uint32_t) override { return false; }
    bool HasRoomSort(uint32_t, uint32_t) override { return false; }
    bool HasCommunitySort(uint32_t, uint32_t) override { return false; }
    bool HasBuildSort(uint32_t, uint32_t) override { return false; }
    bool HasKind(CatalogKind) override { return false; }
    void Show() override
    {
        TheScene().gridIsShown = true;
        Say("Show");
    }
    void Hide() override
    {
        TheScene().gridIsShown = false;
        Say("Hide");
    }
    bool IsVisible() override { return TheScene().gridIsShown; }
    ifaces::cIGZWin *GetWindow() override
    {
        return TheScene().gridHasWindow ? TheScene().grid.As<ifaces::cIGZWin>() : nullptr;
    }
    cITSProduct *GetProductAt(uint32_t index) override
    {
        return TheScene().hasProducts && index == 0 ? static_cast<cITSProduct *>(TheScene().product.Get()) : nullptr;
    }
    uint32_t GetProductCount() override { return TheScene().hasProducts ? 1 : 0; }
    void Clear() override { Say("Clear"); }
    void SelectProduct(cITSProduct *chosen) override { Say("SelectProduct " + Tag(static_cast<const void *>(chosen))); }
    void SetIsForCommunityLot(bool) override { Unexpected("a community lot"); }
    void SetExpandable(bool) override { Unexpected("expanding"); }
};
void *__fastcall StandCatalog(void *memory)
{
    ++TheScene().madeCatalogs;
    return MakeAt<MadeCatalog, 0x160, cTSWinProcCatalog::kSize>(memory, "catalog");
}

struct DecorationsStands : PanelStands {
    shape::StandIn catalog{0x74f829, const_cast<uint8_t *>(&cTSWinProcCatalog_Constructor), &StandCatalog};
};

DIFF_TEST(NeighborhoodDecorations_Lifetime, 0x5dbfeb)
{
    DecorationsStands stands;
    Both<DecorationsScene>(ctx, "constructed", [&](DecorationsScene &s) {
        s.Make();
        s.Dump("new");
        s.DumpClassTables();
        for (const int face : {8, 0x10, 0x14}) s.CountThrough(face);
    });
    DestroyedEitherWay<DecorationsScene>(ctx, 0x5dc0ab, cTSWinProcNeighborhoodUCPSubPanelCANHObjects_Destructor,
                                         kDeletingDestructor, [](DecorationsScene &s) { s.MakeAttached(); });
}

DIFF_TEST(NeighborhoodDecorations_Create, 0x5dc23e)
{
    DecorationsStands stands;
    CreateCases<DecorationsScene>(ctx, 0x5dc23e, &Page::Create, 0x10, "page", {8, 0x10, 0x14});
}

DIFF_TEST(NeighborhoodDecorations_QueryInterface, 0x5dc3ec)
{
    DecorationsStands stands;
    QueryInterfaceCases<DecorationsScene>(ctx, kQueryInterface, {0, 8, 0x10, 0x14},
                                          {1u, cIGZWinProc::kIid, cITSWinProcNeighborhoodSubPanel::kIid,
                                           cITSWinProcNeighborhoodUCPSubPanelCANHObjects::kIid,
                                           cIGZMessageTarget2::kMessageTarget2Iid, 0xdeadbeefu});
}

// Ways a page can be short of something.
struct Lack {
    const char *what;
    void (*prepare)(DecorationsScene &);
};
const Lack kLacks[] = {
    {"all there", [](DecorationsScene &) {}},
    {"no toolbar", [](DecorationsScene &s) { s.cells.Set(kCellToolbar, nullptr); }},
    {"no buttons", [](DecorationsScene &s) {
         s.window.directParts.erase({Page::kUndoButton, cIGZWinBtn::kIID});
         s.window.directParts.erase({Page::kRedoButton, cIGZWinBtn::kIID});
     }},
    {"no filler", [](DecorationsScene &s) { s.window.parts.erase({Page::kFiller, ::cIGZWin::kIid}); }},
    {"no end cap", [](DecorationsScene &s) { s.window.parts.erase({Page::kEndCap, ::cIGZWin::kIid}); }},
    {"no controls", [](DecorationsScene &s) { s.window.parts.erase({Page::kControls, ::cIGZWin::kIid}); }},
    {"no place for the filler", [](DecorationsScene &s) { s.gridPlace.area.right = 120; }},
    {"a little place for the filler", [](DecorationsScene &s) { s.gridPlace.area.right = 121; }},
    {"no window of the grid's", [](DecorationsScene &s) { s.gridHasWindow = false; }},
    {"no place for the grid", [](DecorationsScene &s) {
         s.gridHasWindow = false;
         s.window.children.clear();
     }},
    {"another panel", [](DecorationsScene &s) { s.panelMode = cITSMainToolbar::kLiveMode; }},
    {"no products", [](DecorationsScene &s) { s.hasProducts = false; }},
    {"no camera", [](DecorationsScene &s) { s.hasCamera = false; }},
    {"nothing to undo, much to redo", [](DecorationsScene &s) {
         s.canUndo = false;
         s.canRedo = true;
     }},
};

DIFF_TEST(NeighborhoodDecorations_Window, 0x5dc8dc)
{
    DecorationsStands stands;
    for (const Lack &lack : kLacks) {
        for (const bool hasWindow : {true, false}) {
            Both<DecorationsScene>(ctx, std::string(lack.what) + (hasWindow ? "" : ", no window"), [&](DecorationsScene &s) {
                s.Make();
                lack.prepare(s);
                WindowMessage message = Message(5);
                s.CallBool("attach", kOnGenMessage5, hasWindow ? s.window.get() : nullptr, &message);
                s.Dump("attached");
                s.CallBool("detach", kOnGenMessage6, s.window.get(), &message);
                s.Dump("detached");
            });
        }
    }
}

DIFF_TEST(NeighborhoodDecorations_Show, 0x5dc73f)
{
    DecorationsStands stands;
    for (const Lack &lack : kLacks) {
        for (const uint32_t kind : {0xffffffffu, 0x42u, 0x46u, 0u}) {
            Both<DecorationsScene>(ctx, std::string(lack.what) + " kind " + Hex(kind), [&](DecorationsScene &s) {
                s.Make();
                lack.prepare(s);
                WindowMessage message = Message(5);
                s.CallBool("attach", kOnGenMessage5, s.window.get(), &message);
                s.CallVoid("kind", kShowKind, kind);
                s.Dump("kind");
                for (const uint32_t shown : {Al(true), Al(false), 1u, 0u}) s.CallVoid("show", kSetShown, shown);
                s.CallVoid("lay out", kLayOut);
                s.gridIsShown = true;
                s.filler.shown.isShown = !s.filler.shown.isShown;
                s.CallVoid("fit", kFitWidth);
                s.CallVoid("refresh", kRefresh);
                cc_test::CallSlot<void>(s.Face(8), 3); // through its thunk
                s.CallVoid("none", kShowKind, 0xffffffffu);
            });
        }
    }
    Both<DecorationsScene>(ctx, "without a window or a catalog", [&](DecorationsScene &s) {
        s.Make();
        s.CallVoid("show", kSetShown, 1u);
        s.CallVoid("fit", kFitWidth);
        s.CallVoid("refresh", kRefresh);
        s.CallVoid("kind", kShowKind, 0x43u);
        s.window.HandOut(U(&s.page->mWindow));
        s.CallVoid("lay out", kLayOut);
        s.CallVoid("fit", kFitWidth);
    });
}

DIFF_TEST(NeighborhoodDecorations_Tools, 0x5dc588)
{
    DecorationsStands stands;
    for (const uint32_t mode : {8u, 0u, 2u, 7u}) {
        for (const uint32_t tool : {0x3fu, 0x40u, 0u, 0x41u}) {
            Both<DecorationsScene>(ctx, "tool " + Hex(tool) + " mode " + N(int32_t(mode)), [&](DecorationsScene &s) {
                s.MakeAttached();
                s.panelMode = mode;
                s.CallVoid("tool", kSelectTool, tool);
            });
        }
    }
    for (const uint32_t kind : {0x41u, 0x42u, 0x43u, 0x44u, 0x45u, 0x46u, 0x47u, 0xffffffffu, 0u}) {
        for (const Lack &lack : {Lack{"all there", [](DecorationsScene &) {}},
                                 Lack{"no toolbar", [](DecorationsScene &s) { s.cells.Set(kCellToolbar, nullptr); }},
                                 Lack{"not a decoration", [](DecorationsScene &s) { s.product.isDecoration = false; }}}) {
            Both<DecorationsScene>(ctx, "product of kind " + Hex(kind) + ", " + lack.what, [&](DecorationsScene &s) {
                s.MakeAttached();
                s.page->mKind = static_cast<CatalogKind>(kind);
                lack.prepare(s);
                s.CallVoid("product", kPickProduct, s.product.Get());
                s.CallVoid("no product", kPickProduct, static_cast<void *>(nullptr));
            });
        }
    }
    for (const uint32_t button : {0xa100u, 0xa200u, 0xa300u, 0xa400u, 0xa500u, 0xa600u}) {
        Both<DecorationsScene>(ctx, "button " + Hex(button), [&](DecorationsScene &s) {
            s.MakeAttached();
            s.CallVoid("button", kCheckKindButton, button);
        });
    }
}

DIFF_TEST(NeighborhoodDecorations_Commands, 0x5dca8c)
{
    DecorationsStands stands;
    const auto command = [&](const std::string &what, uint32_t id, uint32_t param2,
                             std::function<void(DecorationsScene &)> prepare) {
        Both<DecorationsScene>(ctx, what + " " + Hex(param2), [&](DecorationsScene &s) {
            s.MakeAttached();
            prepare(s);
            WindowMessage message = Message(3, id, param2 == 1 ? U(s.product.Get()) : param2);
            s.CallBool("command", kOnCommand, s.window.get(), &message);
            s.Dump("after");
            if (id == 0x287259f6u) s.CallBool("click", kOnButtonClick, s.window.get(), &message);
            if (id == uint32_t(cTSWinProcCatalog::kCommandProductSelected))
                s.CallBool("selected", kOnProductSelected, s.window.get(), &message);
        });
    };
    const auto nothing = [](DecorationsScene &) {};
    for (const uint32_t button : {0xa1u, 0xa2u, 0xa3u, 0xa4u, 0xa5u, 0xa6u, 0xa000u, 0xa100u, 0xa200u, 0xa300u, 0xa400u,
                                  0xa500u, 0xa600u, 0u}) {
        command("click", 0x287259f6, button, nothing);
        command("click, much to redo", 0x287259f6, button, [](DecorationsScene &s) {
            s.canUndo = false;
            s.canRedo = true;
        });
        command("click, no undo manager", 0x287259f6, button, [](DecorationsScene &s) { s.page->mUndoManager = nullptr; });
    }
    for (const uint32_t product : {0u, 1u}) {
        command("product", cTSWinProcCatalog::kCommandProductSelected, product,
                [](DecorationsScene &s) { s.page->mKind = CatalogKind::NeighborhoodStone; });
        command("product, no catalog", cTSWinProcCatalog::kCommandProductSelected, product, [](DecorationsScene &s) {
            s.page->mKind = CatalogKind::NeighborhoodStone;
            s.Counted([&s] { s.page->mCatalog = nullptr; });
        });
    }
    for (const uint32_t id : {uint32_t(cTSWinProcCatalog::kCommandSizeChanged), 0x287259f7u, 0x287259f8u,
                              uint32_t(cTSWinProcCatalog::kCommandCollectionChanged), 0u})
        command("command " + Hex(id), id, 0xa4, nothing);
}

DIFF_TEST(NeighborhoodDecorations_DoMessage, 0x5dc182)
{
    DecorationsStands stands;
    for (const uint32_t type : {Page::kMsgUndoChanged, Page::kMsgPlacingToolKey, Page::kMsgEyedropperKey,
                                nhood_panel::kMsgPickTool, 0u, 0x97u, 0xffffffffu}) {
        for (const bool isShown : {false, true}) {
            Both<DecorationsScene>(ctx, "message " + Hex(type) + " shown " + N(isShown), [&](DecorationsScene &s) {
                s.MakeAttached();
                s.windowShown.isShown = isShown;
                {
                    const auto message = nhood_ui::NewMessage(type);
                    s.CallBool("message", kDoMessage, static_cast<void *>(message.Get()));
                }
                s.Dump("told");
            });
        }
    }
    Both<DecorationsScene>(ctx, "nothing and not a message", [&](DecorationsScene &s) {
        s.MakeAttached();
        s.CallBool("nothing", kDoMessage, static_cast<void *>(nullptr));
        s.CallBool("not a message", kDoMessage, s.camera.get());
    });
}

} // namespace nhood_decorations_test
