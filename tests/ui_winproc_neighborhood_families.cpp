// Differential tests for cTSWinProcNeighborhoodUCPSubPanelFamilies (lane 261225zy;
// src/ui/cTSWinProcNeighborhoodUCPSubPanelFamilies.h) and for the pages' base destructor 0x5d70d9.
// tests/ui_winproc_neighborhood_panel_fx.h says what is compared. The family catalog has its own tests: its constructor,
// stood in on both sides, makes an object that logs what it is told.
//
// Preconditions: 0x5d8788 and 0x5d8f1c use the message server unchecked (0x5d87b1), 0x5d825a the globals, the state
// controller and its neighbourhood (0x5d826a to 0x5d827b), 0x5d8ad3 the dialogs (0x5d8b27): a running game has them.

#include "ui_winproc_neighborhood_panel_fx.h"

#include "ts/cTSUserToolEvictFamily.h"
#include "ui/cTSWinProcNeighborhoodUCPSubPanelFamilies.h"
#include "ui/cTSWinProcSendSimsToCollege.h"

namespace nhood_families_test {

using namespace nhoodpanel;
using Page = cTSWinProcNeighborhoodUCPSubPanelFamilies;
using A = cTSWinProcNeighborhoodUCPSubPanelFamiliesAdapters;
using Catalog = cTSWinProcFamilyCatalog;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodUCPSubPanelFamilies+0", Page::kOriginalVTable, &Page::OwnVTable},
    {"cTSWinProcNeighborhoodUCPSubPanelFamilies+8", Page::kOriginalPanelVTable, &Page::OwnPanelVTable},
    {"cTSWinProcNeighborhoodUCPSubPanelFamilies+10", Page::kOriginalFaceVTable, &Page::OwnFaceVTable},
    {"cTSWinProcNeighborhoodUCPSubPanelFamilies+14", Page::kOriginalMsgTargetVTable, &Page::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x5d7bf1, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x5d71d1, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x5d8788, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x5d8f1c, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x5d8dff, 0, 13, Code(&A::OnCommand)};
const Entry kOnButtonClick{0x5d8ad3, 0, 25, Code(&A::OnButtonClick)};
const Entry kRefresh{0x5d7e05, 8, 3, Code(&A::Refresh)};
const Entry kSetShown{0x5d825a, 8, 6, Code(&A::SetShown)};
const Entry kSetFamilyToSelect{0x5d8163, 0x10, 3, Code(&A::SetFamilyToSelect)};
const Entry kDoMessage{0x5d74d6, 0x14, 3, Code(&A::DoMessage)};

struct FamiliesScene : PanelScene {
    Page *page = nullptr;
    HostThing gridHost{"gridHost"};
    // fakes: cITSWinProcNeighborhoodSubPanel, cITSWinProcSendSimsToCollege
    Thing panelOfGrid{"panelOfGrid"}, sendDialog{"sendDialog"};
    FullWindow grid{"grid", Page::kGridWindow};
    bool gridHasWindow = true;

    FamiliesScene(difftest::Context &context, int whichSide, bool directRoute) : PanelScene(context, whichSide, directRoute)
    {
        for (Thing *thing : {static_cast<Thing *>(&gridHost), &panelOfGrid, &sendDialog, static_cast<Thing *>(&grid)})
            Know(*thing);
        window.directParts[{Page::kGridWindow, cIGZWinGen::kIID}] = &gridHost;
        panelOfGrid.Say(Slot(&cITSWinProcNeighborhoodSubPanel::Refresh), "Refresh");
        panelOfGrid.Answer(Slot(&cITSWinProcNeighborhoodSubPanel::GetWindow),
                           [this] { return gridHasWindow ? U(grid.get()) : 0u; });
        grid.area = {3, 4, 222, 90};
        sendDialog.Do(Slot(&cITSWinProcSendSimsToCollege::ShowModal), 0, [this](const uint32_t *) {
            Log("sendDialog.ShowModal refs=" + N(sendDialog.net));
            return 0u;
        });
        dialogs.Answer(Slot(&cITSUIDialogManager::CreateSendSimsToCollege), [this] { return U(sendDialog.get()); });
    }
    void TakeObject() { page = static_cast<Page *>(static_cast<cRZWinProc4 *>(object)); }
    void Make()
    {
        Build(Page::kSize, 0x5d6ec0, cTSWinProcNeighborhoodUCPSubPanelFamilies_Constructor, "page", {8, 0x10, 0x14});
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
        Log(at + "window " + Tag(page->mWindow.Get()) + " catalog " + Tag(page->mCatalog.Get()));
    }
};
FamiliesScene &TheScene() { return static_cast<FamiliesScene &>(*gScene); }

struct MadeCatalog : Made<cITSWinProcFamilyCatalog> {
    using Made::Made;
    cITSWinProcNeighborhoodSubPanel *AsSubPanel() override
    {
        return TheScene().panelOfGrid.As<cITSWinProcNeighborhoodSubPanel>();
    }
    void SetFamilyToSelect(uint32_t familyId) override { Say("SetFamilyToSelect " + Hex(familyId)); }
    void HideDescription() override { Say("HideDescription"); }
};
void *__fastcall StandCatalog(void *memory) { return MakeAt<MadeCatalog, 0x160, Catalog::kSize>(memory, "catalog"); }

struct FamiliesStands : PanelStands {
    shape::StandIn catalog{0x5d6d22, const_cast<uint8_t *>(&cTSWinProcFamilyCatalog_Constructor), &StandCatalog};
};

DIFF_TEST(NeighborhoodFamilies_Lifetime, 0x5d6ec0)
{
    FamiliesStands stands;
    Both<FamiliesScene>(ctx, "constructed", [&](FamiliesScene &s) {
        s.Make();
        s.Dump("new");
        s.DumpClassTables();
        for (const int face : {8, 0x10, 0x14}) s.CountThrough(face);
    });
    DestroyedEitherWay<FamiliesScene>(ctx, 0x5d711d, cTSWinProcNeighborhoodUCPSubPanelFamilies_Destructor,
                                      kDeletingDestructor, [](FamiliesScene &s) { s.MakeAttached(); });
}

DIFF_TEST(NeighborhoodFamilies_Create, 0x5d7751)
{
    FamiliesStands stands;
    CreateCases<FamiliesScene>(ctx, 0x5d7751, &Page::Create, 0x10, "page", {8, 0x10, 0x14});
}

DIFF_TEST(NeighborhoodFamilies_QueryInterface, 0x5d7bf1)
{
    FamiliesStands stands;
    QueryInterfaceCases<FamiliesScene>(ctx, kQueryInterface, {0, 8, 0x10, 0x14},
                                       {1u, cIGZWinProc::kIid, cITSWinProcNeighborhoodSubPanel::kIid,
                                        cITSWinProcNeighborhoodUCPSubPanelFamilies::kIid,
                                        cIGZMessageTarget2::kMessageTarget2Iid, 0xdeadbeefu});
}

// What the page's destructor leaves to its base: the window let go and the base's tables.
DIFF_TEST(NeighborhoodSubPanel_Destructor, 0x5d70d9)
{
    FamiliesStands stands;
    for (const bool hasWindow : {false, true}) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            FamiliesScene s(ctx, side, true);
            s.Make();
            if (hasWindow) s.window.HandOut(U(&s.page->mWindow));
            gLogRefs = true;
            const auto destroy = side == 0 ? ctx.Original<void(__thiscall *)(void *)>(0x5d70d9)
                                           : reinterpret_cast<void(__thiscall *)(void *)>(
                                                 const_cast<uint8_t *>(&cTSWinProcNeighborhoodSubPanel_Destructor));
            destroy(s.object);
            gLogRefs = false;
            Log("counts " + s.Counts());
            ::operator delete(s.object);
            s.object = nullptr;
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, "window " + N(hasWindow), logs[0], logs[1]);
    }
}

DIFF_TEST(NeighborhoodFamilies_Window, 0x5d8788)
{
    FamiliesStands stands;
    const auto attach = [&](const std::string &what, bool hasWindow, std::function<void(FamiliesScene &)> prepare) {
        Both<FamiliesScene>(ctx, what, [&](FamiliesScene &s) {
            s.Make();
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("attach", kOnGenMessage5, hasWindow ? s.window.get() : nullptr, &message);
            s.Dump("attached");
            s.CallBool("detach", kOnGenMessage6, s.window.get(), &message);
            s.Dump("detached");
        });
    };
    attach("a window", true, [](FamiliesScene &) {});
    attach("no window", false, [](FamiliesScene &) {});
    attach("no place for the grid", true, [](FamiliesScene &s) { s.window.directParts.clear(); });
}

DIFF_TEST(NeighborhoodFamilies_Show, 0x5d825a)
{
    FamiliesStands stands;
    using nhood_ui::kUniversity;
    const auto show = [&](const std::string &what, bool attached, std::function<void(FamiliesScene &)> prepare) {
        for (const uint32_t shown : {0u, 1u, Al(false), Al(true)}) {
            Both<FamiliesScene>(ctx, what + " " + Hex(shown), [&](FamiliesScene &s) {
                if (attached) s.MakeAttached();
                else s.Make();
                prepare(s);
                s.CallVoid("show", kSetShown, shown);
                s.CallVoid("refresh", kRefresh);
                s.CallVoid("select", kSetFamilyToSelect, 0x1234u);
            });
        }
    };
    show("detached", false, [](FamiliesScene &s) { s.window.HandOut(U(&s.page->mWindow)); });
    show("no window", true, [](FamiliesScene &s) {
        s.page->mWindow = nullptr;
    });
    for (const uint32_t kind : {1u, 2u, 3u, 5u}) {
        for (const int32_t universities : {0, 1, 3}) {
            show("kind " + N(int32_t(kind)) + " universities " + N(universities), true, [=](FamiliesScene &s) {
                s.kind = kind;
                s.neighborhoodCounts[{kUniversity, -1}] = universities;
                s.neighborhoodCounts[{kUniversity, 0}] = 1 - universities;
                s.neighborhoodCounts[{1, -1}] = 1 - universities;
            });
        }
        show("no manager, kind " + N(int32_t(kind)), true, [=](FamiliesScene &s) {
            s.kind = kind;
            s.hasManager = false;
        });
    }
}

DIFF_TEST(NeighborhoodFamilies_Commands, 0x5d8dff)
{
    FamiliesStands stands;
    const auto command = [&](const std::string &what, WindowMessage message, bool attached,
                             std::function<void(FamiliesScene &)> prepare) {
        for (const uint32_t kind : {1u, 2u}) {
            Both<FamiliesScene>(ctx, what + ", kind " + N(int32_t(kind)), [&](FamiliesScene &s) {
                if (attached) s.MakeAttached();
                else s.Make();
                s.kind = kind;
                prepare(s);
                s.CallBool("command", kOnCommand, s.window.get(), &message);
                if (message.param1 == nhood_panel::kCommandButtonClick)
                    s.CallBool("click", kOnButtonClick, s.window.get(), &message);
                s.Dump("after");
            });
        }
    };
    const auto nothing = [](FamiliesScene &) {};
    for (const uint32_t button : {0xau, 0x0e97e343u, 0x6d13dda1u, 0x4ea5f9e3u, 0x8ea600a9u, 0xbu, 0u}) {
        for (const uint32_t on : {0u, 1u, 0x100u}) {
            const WindowMessage click = Message(3, 0x287259f6, button, on);
            command("button " + Hex(button) + " " + Hex(on), click, true, nothing);
            command("button " + Hex(button) + " " + Hex(on) + " without a grid", click, false, nothing);
            command("button " + Hex(button) + " " + Hex(on) + " without a toolbar", click, true,
                    [](FamiliesScene &s) { s.cells.Set(kCellToolbar, nullptr); });
        }
    }
    const WindowMessage resized = Message(3, Catalog::kSizeChanged);
    command("another size", resized, true, nothing);
    command("another size, no grid", resized, false, [](FamiliesScene &s) { s.window.HandOut(U(&s.page->mWindow)); });
    command("another size, no window of the grid's", resized, true, [](FamiliesScene &s) { s.gridHasWindow = false; });
    command("another size, no window", resized, true, [](FamiliesScene &s) {
        s.page->mWindow = nullptr;
    });
    for (const uint32_t other : {0x287259f7u, 0x287259f8u, 0u})
        command("other " + Hex(other), Message(3, other, 0xa), true, nothing);
}

DIFF_TEST(NeighborhoodFamilies_DoMessage, 0x5d74d6)
{
    FamiliesStands stands;
    for (const uint32_t type : {0xa6u, 0xac4dffc4u, 0xac8fc235u, 0xec1aac03u, 0xa7u, 0u}) {
        for (const uint32_t data : {cTSUserToolEvictFamily::kClassId, 0x89628273u, 0u}) {
            Both<FamiliesScene>(ctx, "message " + Hex(type) + " " + Hex(data), [&](FamiliesScene &s) {
                s.MakeAttached();
                {
                    const auto message = nhood_ui::NewMessage(type);
                    message->SetData1(data);
                    s.CallBool("message", kDoMessage, static_cast<void *>(message.Get()));
                }
                s.Dump("told");
            });
        }
    }
    Both<FamiliesScene>(ctx, "nothing and not a message", [&](FamiliesScene &s) {
        s.MakeAttached();
        s.CallBool("nothing", kDoMessage, static_cast<void *>(nullptr));
        s.CallBool("not a message", kDoMessage, s.sendDialog.get());
    });
}

} // namespace nhood_families_test
