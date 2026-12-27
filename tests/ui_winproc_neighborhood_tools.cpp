// Differential tests for cTSWinProcNeighborhoodUCPSubPanelTools (lane 261225zy;
// src/ui/cTSWinProcNeighborhoodUCPSubPanelTools.h). tests/ui_winproc_neighborhood_panel_fx.h says what is compared. The lot
// catalog has its own tests: its constructor, stood in on both sides, makes an object that logs what it is told.
//
// Narrowing:
// 0x5d9201 leaves +0x18 (which part is shown) and +0x1c (which lots the catalog lists) unset: the window's arrival sets them
// (0x5db7f4, 0x5db7f8). Ours sets them, so they are compared only once the page has a window.
// Preconditions: 0x5da82e asks the state controller for its neighbourhood unchecked (0x5da898), 0x5d9f91 the toolbar for its
// tool handler (0x5da096): a running game has them.

#include "ui_winproc_neighborhood_panel_fx.h"

#include "ts/cTSUserToolBulldozeLot.h"
#include "ts/cTSUserToolMoveLot.h"
#include "ts/cTSUserToolMoveLotToCatalog.h"
#include "ts/cTSUserToolPlaceNewLot.h"
#include "ui/cTSUserToolHandler.h"
#include "ui/cTSWinProcNeighborhoodUCPSubPanelTools.h"

#include <set>

namespace nhood_tools_test {

using namespace nhoodpanel;
using Page = cTSWinProcNeighborhoodUCPSubPanelTools;
using A = cTSWinProcNeighborhoodUCPSubPanelToolsAdapters;
using Lots = cITSWinProcLotCatalog;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodUCPSubPanelTools+0", Page::kOriginalVTable, &Page::OwnVTable},
    {"cTSWinProcNeighborhoodUCPSubPanelTools+8", Page::kOriginalPanelVTable, &Page::OwnPanelVTable},
    {"cTSWinProcNeighborhoodUCPSubPanelTools+10", Page::kOriginalFaceVTable, &Page::OwnFaceVTable},
    {"cTSWinProcNeighborhoodUCPSubPanelTools+14", Page::kOriginalMsgTargetVTable, &Page::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x5da60d, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x5d94e5, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x5db5cc, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x5dbd68, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x5dbc8c, 0, 13, Code(&A::OnCommand)};
const Entry kOnButtonClick{0x5dba7e, 0, 25, Code(&A::OnButtonClick)};
const Entry kRefresh{0x5da82e, 8, 3, Code(&A::Refresh)};
const Entry kDoMessage{0x5d9f91, 0x14, 3, Code(&A::DoMessage)};
const Entry kShowPart{0x5dad95, 0, -1, MemberAddress<&Page::ShowPart>()};
const Entry kShowList{0x5dab25, 0, -1, MemberAddress<&Page::ShowList>()};
const Entry kFitWidth{0x5da9cf, 0, -1, MemberAddress<&Page::FitWidth>()};
const Entry kSelectTool{0x5daaac, 0, -1, MemberAddress<&Page::SelectTool>()};

struct ToolsScene : PanelScene {
    Page *page = nullptr;
    int madeCatalogs = 0;
    std::set<uint32_t> lists{Lots::kOccupiedLots, Lots::kEmptyLots, Lots::kPermanentLots}; // those with lots
    HostThing hosts[2]{HostThing("lotsHost"), HostThing("permanentHost")};
    FullWindow parts[3]{{"lotsPart", Page::kLotsWindow}, {"newLotsPart", Page::kNewLotsWindow},
                        {"permanentPart", Page::kPermanentLotsWindow}};
    FullWindow grids[2]{{"lotsGrid", Page::kGridWindow}, {"permanentGrid", Page::kGridWindow}};
    FullWindow outer{"outer", 1};
    bool gridsHaveWindows = true, hasTool = true;
    Thing toolHandler{"toolHandler"}, tool{"tool"}; // fakes: cITSUserToolHandler, cITSUserTool
    uint32_t toolClass = cTSUserToolPlaceNewLot::kClassId;

    ToolsScene(difftest::Context &context, int whichSide, bool directRoute) : PanelScene(context, whichSide, directRoute)
    {
        for (FullWindow &part : parts) {
            Know(part);
            window.children[part.id] = &part;
            window.parts[{part.id, ::cIGZWin::kIid}] = &part;
        }
        parts[0].area = {40, 0, 140, 50};
        parts[1].area = {41, 0, 201, 50};
        parts[2].area = {42, 0, 92, 50};
        for (int i = 0; i < 2; ++i) {
            Know(hosts[i]);
            Know(grids[i]);
            grids[i].area = {7, 0, 107 + i * 60, 50};
            parts[i * 2].parts[{Page::kGridWindow, cIGZWinGen::kIID}] = &hosts[i];
        }
        Know(outer);
        window.parent = &outer;
        Know(toolHandler);
        Know(tool);
        toolbar.Answer(Slot(&cITSMainToolbar::GetToolHandler), [this] { return U(toolHandler.get()); });
        toolHandler.Answer(Slot(&cITSUserToolHandler::GetCurrentTool), [this] { return hasTool ? U(tool.get()) : 0u; });
        tool.Answer(15, [this] { return toolClass; });
    }
    void TakeObject() { page = static_cast<Page *>(static_cast<cRZWinProc4 *>(object)); }
    void Make()
    {
        Build(Page::kSize, 0x5d9201, cTSWinProcNeighborhoodUCPSubPanelTools_Constructor, "page", {8, 0x10, 0x14});
        TakeObject();
    }
    // As the panel leaves it: attached to its window and holding it.
    void MakeAttached(bool withWindow = true)
    {
        Make();
        WindowMessage message = Message(5);
        CallBool("attach", kOnGenMessage5, window.get(), &message);
        if (withWindow) window.HandOut(U(&page->mWindow));
    }
    void DumpClassTables()
    {
        DumpTables({{0, Page::kOriginalVTable}, {8, Page::kOriginalPanelVTable}, {0x10, Page::kOriginalFaceVTable},
                    {0x14, Page::kOriginalMsgTargetVTable}});
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window " + Tag(page->mWindow.Get()) + " shown " + Tag(page->mShownCatalog.Get()) + " catalogs " +
            Tag(page->mCatalog.Get()) + " " + Tag(page->mPermanentCatalog.Get()));
        if (madeCatalogs != 0) Log(at + "part " + N(int32_t(page->mPart)) + " list " + N(int32_t(page->mList)));
    }
};
ToolsScene &TheScene() { return static_cast<ToolsScene &>(*gScene); }

struct MadeLots : Made<cITSWinProcLotCatalog> {
    int which = TheScene().madeCatalogs++;
    using Made::Made;
    void ListLots(List list) override { Say("ListLots " + N(int32_t(list))); }
    bool HasLots(List list) override { return TheScene().lists.count(list) != 0; }
    void Show() override { Say("Show"); }
    void Hide() override { Say("Hide"); }
    bool IsShown() override { return true; }
    ifaces::cIGZWin *GetWindow() override
    {
        return TheScene().gridsHaveWindows ? TheScene().grids[which & 1].As<ifaces::cIGZWin>() : nullptr;
    }
};
void *__fastcall StandCatalog(void *memory)
{
    return MakeAt<MadeLots, 0x160, cTSWinProcLotCatalog::kSize>(memory,
                                                                TheScene().madeCatalogs == 0 ? "lots" : "permanentLots");
}

struct ToolsStands : PanelStands {
    shape::StandIn catalog{0x5d90ca, const_cast<uint8_t *>(&cTSWinProcLotCatalog_Constructor), &StandCatalog};
};

DIFF_TEST(NeighborhoodTools_Lifetime, 0x5d9201)
{
    ToolsStands stands;
    Both<ToolsScene>(ctx, "constructed", [&](ToolsScene &s) {
        s.Make();
        s.Dump("new");
        s.DumpClassTables();
        for (const int face : {8, 0x10, 0x14}) s.CountThrough(face);
    });
    DestroyedEitherWay<ToolsScene>(ctx, 0x5d940b, cTSWinProcNeighborhoodUCPSubPanelTools_Destructor, kDeletingDestructor,
                                   [](ToolsScene &s) { s.MakeAttached(); });
}

DIFF_TEST(NeighborhoodTools_Create, 0x5da101)
{
    ToolsStands stands;
    CreateCases<ToolsScene>(ctx, 0x5da101, &Page::Create, 0x10, "page", {8, 0x10, 0x14});
}

DIFF_TEST(NeighborhoodTools_QueryInterface, 0x5da60d)
{
    ToolsStands stands;
    QueryInterfaceCases<ToolsScene>(ctx, kQueryInterface, {0, 8, 0x10, 0x14},
                                    {1u, cIGZWinProc::kIid, cITSWinProcNeighborhoodSubPanel::kIid,
                                     cITSWinProcNeighborhoodUCPSubPanelTools::kIid, cIGZMessageTarget2::kMessageTarget2Iid,
                                     0xdeadbeefu});
}

DIFF_TEST(NeighborhoodTools_Window, 0x5db5cc)
{
    ToolsStands stands;
    const auto attach = [&](const std::string &what, bool hasWindow, std::function<void(ToolsScene &)> prepare) {
        Both<ToolsScene>(ctx, what, [&](ToolsScene &s) {
            s.Make();
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("attach", kOnGenMessage5, hasWindow ? s.window.get() : nullptr, &message);
            s.Dump("attached");
            s.CallBool("detach", kOnGenMessage6, s.window.get(), &message);
            s.Dump("detached");
        });
    };
    attach("a window", true, [](ToolsScene &) {});
    attach("no window", false, [](ToolsScene &) {});
    attach("a page that showed something else", true, [](ToolsScene &s) {
        s.page->mPart = Page::kPermanentLots;
        s.page->mList = Lots::kEmptyLots;
    });
    attach("no message server", true, [](ToolsScene &s) {
        s.cells.Set(kCellMessageServer, nullptr);
        s.services.erase({cGZMessageServer2::kServiceId, cIGZMessageServer2::kIid});
    });
    for (const uint32_t id : {Page::kLotsWindow, Page::kPermanentLotsWindow}) {
        attach("without the part " + Hex(id), true, [id](ToolsScene &s) { s.window.parts.erase({id, ::cIGZWin::kIid}); });
        attach("no place for a grid in the part " + Hex(id), true,
               [id](ToolsScene &s) { static_cast<WindowThing *>(s.window.children[id])->parts.clear(); });
    }
}

// Every set of lists with lots, in a neighbourhood with families and in a vacation one, from every part and list.
DIFF_TEST(NeighborhoodTools_Refresh, 0x5da82e)
{
    ToolsStands stands;
    const auto refresh = [&](const std::string &what, uint32_t part, uint32_t list,
                             std::function<void(ToolsScene &)> prepare) {
        Both<ToolsScene>(ctx, what + ", part " + N(int32_t(part)) + " list " + N(int32_t(list)), [&](ToolsScene &s) {
            s.MakeAttached();
            s.page->mPart = static_cast<Page::Part>(part);
            s.page->mList = static_cast<Page::List>(list);
            prepare(s);
            s.CallVoid("refresh", kRefresh);
            s.Dump("refreshed");
        });
    };
    for (const bool isVacation : {false, true}) {
        for (uint32_t set = 0; set < 8; ++set) {
            for (uint32_t part = 0; part < 4; ++part) {
                for (uint32_t list = 0; list < 4; ++list) {
                    refresh("lists " + N(int32_t(set)) + " vacation " + N(isVacation), part, list, [=](ToolsScene &s) {
                        s.isVacation = isVacation;
                        s.lists.clear();
                        for (uint32_t i = 0; i < 3; ++i)
                            if (set >> i & 1) s.lists.insert(i + 1);
                    });
                }
            }
        }
    }
    refresh("no window", 0, 1, [](ToolsScene &s) { s.page->mWindow = nullptr; });
    refresh("no catalogs", 0, 1, [](ToolsScene &s) {
        s.Counted([&s] {
            s.page->mShownCatalog = nullptr;
            s.page->mCatalog = nullptr;
        });
    });
}

DIFF_TEST(NeighborhoodTools_Parts, 0x5dad95)
{
    ToolsStands stands;
    const auto each = [&](const std::string &what, std::function<void(ToolsScene &)> prepare) {
        for (uint32_t part = 0; part < 4; ++part) {
            for (uint32_t list = 0; list < 4; ++list) {
                Both<ToolsScene>(ctx, what + ", part " + N(int32_t(part)) + " list " + N(int32_t(list)), [&](ToolsScene &s) {
                    s.MakeAttached();
                    prepare(s);
                    s.CallVoid("list", kShowList, list);
                    s.Dump("list");
                    s.CallVoid("part", kShowPart, part);
                    s.Dump("part");
                    s.CallVoid("fit", kFitWidth);
                });
            }
        }
    };
    each("all there", [](ToolsScene &) {});
    each("no window", [](ToolsScene &s) { s.page->mWindow = nullptr; });
    each("no toolbar", [](ToolsScene &s) { s.cells.Set(kCellToolbar, nullptr); });
    each("no catalogs", [](ToolsScene &s) {
        s.Counted([&s] {
            s.page->mCatalog = nullptr;
            s.page->mPermanentCatalog = nullptr;
        });
    });
    each("no windows of the grids", [](ToolsScene &s) { s.gridsHaveWindows = false; });
    each("no parts", [](ToolsScene &s) { s.window.children.clear(); });
}

DIFF_TEST(NeighborhoodTools_Commands, 0x5dba7e)
{
    ToolsStands stands;
    const auto command = [&](const std::string &what, WindowMessage message, std::function<void(ToolsScene &)> prepare) {
        Both<ToolsScene>(ctx, what, [&](ToolsScene &s) {
            s.MakeAttached();
            prepare(s);
            s.CallBool("command", kOnCommand, s.window.get(), &message);
            s.Dump("after");
            if (message.param1 != nhood_panel::kCommandButtonClick) return;
            s.CallBool("click", kOnButtonClick, s.window.get(), &message);
            s.Dump("after the click");
        });
    };
    std::vector<uint32_t> buttons;
    for (uint32_t high = 0xa000; high <= 0xf200; high += 0x100) buttons.push_back(high);
    for (uint32_t size = 0xd001; size <= 0xd016; ++size) buttons.push_back(size);
    buttons.push_back(0);
    buttons.push_back(0xffffffff);
    for (const uint32_t button : buttons) {
        const WindowMessage click = Message(3, 0x287259f6, button);
        command("button " + Hex(button), click, [](ToolsScene &) {});
        command("button " + Hex(button) + " without a toolbar", click,
                [](ToolsScene &s) { s.cells.Set(kCellToolbar, nullptr); });
    }
    for (const uint32_t other : {cTSWinProcLotCatalog::kSizeChanged, 0x287259f7u, 0x287259f8u, 0u})
        command("command " + Hex(other), Message(3, other, 0xa000), [](ToolsScene &) {});
    Both<ToolsScene>(ctx, "a tool without a window", [&](ToolsScene &s) {
        s.Make();
        s.CallVoid("tool", kSelectTool, 0x1234u, static_cast<void *>(nullptr));
    });
}

DIFF_TEST(NeighborhoodTools_DoMessage, 0x5d9f91)
{
    ToolsStands stands;
    const auto tell = [&](const std::string &what, uint32_t type, uint32_t data, std::function<void(ToolsScene &)> prepare) {
        Both<ToolsScene>(ctx, what + " " + Hex(type) + " " + Hex(data), [&](ToolsScene &s) {
            s.MakeAttached();
            s.windowShown.isShown = s.outer.shown.isShown = true;
            prepare(s);
            {
                const auto message = nhood_ui::NewMessage(type);
                message->SetData1(data);
                s.CallBool("message", kDoMessage, static_cast<void *>(message.Get()));
            }
            s.Dump("told");
        });
    };
    const auto nothing = [](ToolsScene &) {};
    tell("shown", Page::kMsgLotCatalogChanged, 0, nothing);
    tell("hidden", Page::kMsgLotCatalogChanged, 0, [](ToolsScene &s) { s.windowShown.isShown = false; });
    tell("in a hidden window", Page::kMsgLotCatalogChanged, 0, [](ToolsScene &s) { s.outer.shown.isShown = false; });
    for (const uint32_t tool : {cTSUserToolMoveLot::kClassId, cTSUserToolBulldozeLot::kClassId,
                                cTSUserToolMoveLotToCatalog::kClassId, 0u})
        tell("tool", nhood_panel::kMsgPickTool, tool, nothing);
    tell("the same tool", Page::kMsgNewLotToolDone, 0, nothing);
    tell("another tool", Page::kMsgNewLotToolDone, 0, [](ToolsScene &s) { s.toolClass = 1; });
    tell("no tool", Page::kMsgNewLotToolDone, 0, [](ToolsScene &s) { s.hasTool = false; });
    tell("no toolbar", Page::kMsgNewLotToolDone, 0, [](ToolsScene &s) { s.cells.Set(kCellToolbar, nullptr); });
    for (const uint32_t type : {0u, 0xa6u, 0xffffffffu}) tell("other", type, 0, nothing);
    Both<ToolsScene>(ctx, "nothing and not a message", [&](ToolsScene &s) {
        s.MakeAttached();
        s.CallBool("nothing", kDoMessage, static_cast<void *>(nullptr));
        s.CallBool("not a message", kDoMessage, s.toolHandler.get());
    });
}

} // namespace nhood_tools_test
