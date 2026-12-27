// Differential tests for the strip that names the neighbourhood over the options panel,
// cTSUIPanelOptionsNeighborhoodName, with its class factory (0x62e568) and the assignment of a pair of references
// (0x62e326, folded with unrelated classes' and so not hooked). The world it runs in: tests/ui_sim_chooser_fx.h; how the sides are run and what is compared:
// tests/ui_clothing_dialogs_fx.h. The chooser it opens (cTSWinProcNeighborhoodMainMenu) is a stand-in made by that class's
// constructor. The bodies folded with other classes' are run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - 0x62e171: the place (+0x10, +0x14), which the constructor leaves as the memory was (0x62e1b4 begins with the member
//    after it); ours starts at 0. OnGenMessage5 writes it before anything reads it; the scene sets it to 0.
//  - 0x62edea: a window with the strip and no button panel, which 0x62f00b asks for its button unchecked; ours leaves the
//    tooltip. Checked on ours alone.
//  - 0x62f0cc: the same when the strip is opened or closed (0x62f1f8).
//
// The class's private helpers, which nothing names by an RVA:
// testselect: src/ui/cTSUIPanelOptionsNeighborhoodName.size.cpp
#include "ui_sim_chooser_fx.h"

#include "gz/cIGZWinText.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/cTSUIPanelOptionsNeighborhoodName.h"

#include <new>

namespace clothing_test {
namespace {

using Panel = cTSUIPanelOptionsNeighborhoodName;
using PA = cTSUIPanelOptionsNeighborhoodNameAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSUIPanelOptionsNeighborhoodName+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSUIPanelOptionsNeighborhoodName+4", Panel::kOriginalWinProcVTable, &Panel::OwnWinProcVTable},
    {"cTSUIPanelOptionsNeighborhoodName+c", Panel::kOriginalMessageVTable, &Panel::OwnMessageVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kConstructor{0x62e171, 0, -1, &cTSUIPanelOptionsNeighborhoodName_Constructor};
const Entry kDeleting{0x62e359, 0, -1, Code(&PA::DeletingDestructor)};
const Entry kQueryInterface{0x62e61d, 0, 0, Code(&PA::QueryInterface)};
const Entry kLoadWindow{0x62e5d3, 0, 4, Code(&PA::LoadWindow)};
const Entry kSetUnidentified29{0x62ea44, 0, 5, Code(&PA::SetUnidentified29)};
const Entry kSetUnidentified28{0x62ea1f, 0, 6, Code(&PA::SetUnidentified28)};
const Entry kShow{0x62ec0f, 0, 7, Code(&PA::Show)};
const Entry kHide{0x62e5a0, 0, 8, Code(&PA::Hide)};
const Entry kOnButtonClick{0x62f0cc, 0, 10, Code(&PA::OnButtonClick)};
const Entry kOnGenMessage5{0x62edea, 4, 6, Code(&PA::OnGenMessage5)};
const Entry kOnGenMessage6{0x62f379, 4, 7, Code(&PA::OnGenMessage6)};
const Entry kOnCommand{0x62f355, 4, 13, Code(&PA::OnCommand)};
const Entry kDoMessage{0x62e42a, 12, 3, Code(&PA::DoMessage)};
const Entry kMeasureName{0x62e380, 0, -1, Code(&PA::MeasureName)};
const Entry kUpdateName{0x62e66f, 0, -1, Code(&PA::UpdateName)};
const Entry kMoveToPlace{0x62e9d1, 0, -1, Code(&PA::MoveToPlace)};
const Entry kShowChooser{0x62ea69, 0, -1, Code(&PA::ShowChooser)};

constexpr uint32_t kCellOptions = 0x10faf94; // appinit::GetOptionMask's
constexpr uint32_t kCellGameState = 0x10cc2a8;
constexpr uint32_t kStripButton = 0x46000005;

// ---- The chooser ----------------------------------------------------------------------------------------------------

int gChoosersMade, gChoosersLeft;
const Panel *gPanel; // the scene's

// What the constructor makes of the chooser's memory: only the face the panel uses.
class StandMenu final : public cITSWinProcNeighborhoodMainMenu {
public:
    static constexpr uint32_t kFaceOffset = 0x160;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override
    {
        const uint32_t left = --mRefs;
        if (left == 0) {
            Log("the chooser is destroyed");
            --gChoosersLeft;
            ::operator delete(reinterpret_cast<uint8_t *>(this) - kFaceOffset);
        }
        return left;
    }
    bool Init(cIGZScriptableControlSet **controls, uint32_t kind, uint32_t category) override
    {
        const InFake inFake;
        Log("chooser.Init(" + N(kind) + "," + N(category) + ") with " + N(gPanel->mMenus.size()) + " kept");
        gWorld->New<Thing>("chooserControls" + N(gChoosersMade)).HandOut(U(controls));
        return gChoosersMade % 2 == 0; // the answer isn't used
    }
    void Show(bool modal, bool openLearn) override { Log("chooser.Show(" + N(modal) + "," + N(openLearn) + ")"); }
    Win *GetWindow() override { return nullptr; }

private:
    uint32_t mRefs = 0;
};
void *__fastcall StandConstructMenu(void *memory)
{
    ++gChoosersMade;
    ++gChoosersLeft;
    new (static_cast<uint8_t *>(memory) + StandMenu::kFaceOffset) StandMenu;
    return memory;
}

struct PanelStands : TextStands {
    shape::StandIn menu{0x766450, const_cast<uint8_t *>(&cTSWinProcNeighborhoodMainMenu_Constructor), &StandConstructMenu};
};

// ---- The scene ------------------------------------------------------------------------------------------------------

// fakes: cIGZWinText
struct TextThing : Thing {
    WindowThing window;
    int naturalWidth = 100;
    TextThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        Get(&cIGZWinText::GetWindow, [this] { return U(window.get()); });
        Spy(&cIGZWinText::SetCaption, "SetCaption");
        Spy(&cIGZWinText::SizeToText, "SizeToText", [this](const uint32_t *) { return window.width = naturalWidth, 1u; });
    }
};

struct PanelScene : Scene<Panel> {
    ControlServices services{*this};
    // fakes: cITSNeighborhoodInfo, cITSNeighborhoodManager, cITSLotInfo
    Thing hood{"hood"}, mainHood{"mainHood"}, hoods{"hoods"}, lotInfo{"lotInfo"};
    WindowThing strip{"strip", 0x46be0001}, buttonPanel{"buttonPanel", 0x46be0000}, companion{"companion", 0x77},
        controlPanel{"controlPanel", 0x78}, frame{"frame", 1};
    ButtonThing stripButton{"stripButton", kStripButton}, goToMain{"goToMain", 5};
    TextThing *texts[3] = {};     // the name in the strip, in the three sizes
    TextThing *measured = nullptr; // and the window's own
    cRZString hoodName, mainName, prefix;
    bool canReset = true, transition = true, hasMain = true, hasHood = true;
    uint32_t lotType = 0, panelMode = 6;

    PanelScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kConstructor, kDeleting)
    {
        const InFake inFake;
        Expect(*this, side == 0 || (d->mLeft == 0 && d->mTop == 0), "our constructor clears the place");
        d->mLeft = d->mTop = 0;
        gPanel = d;
        names[Face(4)] = "self+4";
        names[Face(12)] = "self+c";
        hoodName.FromChar("Hood");
        mainName.FromChar("Main");
        prefix.FromChar("N001");
        for (Thing *t : {&hood, &mainHood, &hoods, &lotInfo, static_cast<Thing *>(&strip), static_cast<Thing *>(&buttonPanel),
                         static_cast<Thing *>(&companion), static_cast<Thing *>(&controlPanel), static_cast<Thing *>(&frame),
                         static_cast<Thing *>(&stripButton), static_cast<Thing *>(&stripButton.window),
                         static_cast<Thing *>(&goToMain), static_cast<Thing *>(&goToMain.window)})
            Know(*t);
        for (WindowThing *w : {&window, &strip, &buttonPanel}) services.Extend(*this, *w);
        services.visible[&strip] = false;
        strip.Do(SlotOf(&Win::SetVisible), 1, [this](const uint32_t *a) {
            Log("strip.SetVisible(" + Hex(a[0] & 0xff) + ")"); // a bool's word
            services.visible[&strip] = (a[0] & 0xff) != 0;
            return 0u;
        });
        strip.Get(&Win::Hide, [this] {
            Log("strip.Hide()");
            services.visible[&strip] = false;
            return 0u;
        });
        SetProducts(0x1006);

        window.Get(&Win::GetMainWindow, [this] { return hasMainWindow ? U(mainWindow.get()) : 0u; });
        window.parts[{strip.id, ::cIGZWin::kIid}] = &strip;
        window.parts[{buttonPanel.id, ::cIGZWin::kIid}] = &buttonPanel;
        measured = &NewText("measured", 3, window);
        measured->window.height = 17;
        measured->window.left = 131;
        SetStrip();
        SetNeighborhoods();
        messages.Do(SlotOf(&cIGZMessageServer2::MessagePost), 2, [](const uint32_t *a) {
            auto *message = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
            Log("messages.Post(" + Hex(message->GetType()) + "," + Hex(message->GetData1()) + "," +
                Tag(message->GetIGZUnknown()) + ") urgent " + N(a[1] & 0xff));
            return Answered<bool>(1);
        });
        gChoosersMade = gChoosersLeft = 0;
    }
    void SetStrip()
    {
        constexpr uint32_t kIds[] = {3, 0xb3, 0xa3};
        for (int i = 0; i < 3; ++i) {
            texts[i] = &NewText("text" + N(i), kIds[i], strip);
            texts[i]->naturalWidth = 260 - 70 * i;
            texts[i]->window.height = 26 - 7 * i;
        }
        frame.left = 6;
        strip.directParts[{1, ::cIGZWin::kIid}] = &frame;
        strip.directParts[{5, cIGZWinBtn::kIID}] = &goToMain;
        for (const uint32_t id : {2u, 4u, 6u, 8u}) NewWindow("choose" + N(id), id, strip);
        strip.Get(&Win::GetChildWindowFromID, [this](const uint32_t *a) {
            const auto it = strip.children.find(a[0]);
            return it == strip.children.end() ? 0u : U(it->second->get());
        });
        buttonPanel.directParts[{kStripButton, cIGZWinBtn::kIID}] = &stripButton;
        goToMain.Get(&cIGZWinBtn::GetTooltip, [](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar("to %s");
            return 1u;
        });
    }
    void SetNeighborhoods()
    {
        cells.Set(kCellGameState, gameState.get());
        gameState.Get(&cITSGameStateController::GetNeighborhoodInfo, [this] { return hasHood ? U(hood.get()) : 0u; });
        gameState.Get(&cITSGameStateController::CurrentLot, [this] { return U(lotInfo.get()); });
        gameState.Get(&cITSGameStateController::CanResetNeighborhood, [this] { return canReset; });
        gameState.Get(&cITSGameStateController::HasPendingSaveTransition, [this] { return transition; });
        lotInfo.Get(&cITSLotInfo::GetLotType, [this] { return lotType; });
        hood.Get(&cITSNeighborhoodInfo::GetName, [this] { return U(&hoodName); });
        hood.Get(&cITSNeighborhoodInfo::GetFilePrefix, [this] { return U(&prefix); });
        mainHood.Get(&cITSNeighborhoodInfo::GetName, [this] { return U(&mainName); });
        globals.Get(&cITSGlobals::GetNeighborhoodManager, [this] { return U(hoods.get()); });
        hoods.Spy(&cITSNeighborhoodManager::GetByName, "GetByName",
                  [this](const uint32_t *) { return hasMain ? U(mainHood.get()) : 0u; });
        toolbar.Get(&cITSMainToolbar::PanelMode, [this] { return panelMode; });
        toolbar.Get(&cITSMainToolbar::GetControlPanel, [this] { return U(controlPanel.get()); });
        toolbar.Get(&cITSMainToolbar::GetSceneGraphWindow, [this] { return U(oldParent.get()); });
    }
    void SetProducts(uint32_t options) { cells.Set(kCellOptions, reinterpret_cast<void *>(options)); }
    WindowThing &NewCell(WindowThing *) override { return window; } // what the script makes
    TextThing &NewText(const std::string &name, uint32_t id, WindowThing &parent)
    {
        TextThing &made = New<TextThing>(name, id);
        Know(made.window);
        parent.directParts[{id, cIGZWinText::kIID}] = &made;
        return made;
    }
    // As after OnGenMessage5, with a companion.
    void Come()
    {
        d->mWindow = window.As<Win>();
        d->mStrip = strip.As<Win>();
        d->mButtonPanel = buttonPanel.As<Win>();
        d->mCompanion = companion.As<Win>();
        d->mTop = 40;
    }
    void ShowChooser(bool openLearn, uint32_t kind, uint32_t category)
    {
        CallVoid("ShowChooser", kShowChooser, openLearn, kind, category);
    }
    // As the scene's own, but this class has its count at +0x08: the window procedure is its second base.
    void Dump(const char *when)
    {
        Log(std::string(when) + ": refs=" + N(int32_t(vtpair::WordAt(object, 8))) + " " + Fields());
        Log(std::string(when) + ": counts " + CountsText());
        Log(std::string(when) + ": cells " + CellsText());
    }
    void Finish()
    {
        Dump("end");
        names.erase(object);
        Call<void *>(destroy, 1u);
        ++blocks; // the object's own block, which the test allocated outside the counter
        object = nullptr;
        Log("destroyed: counts " + CountsText() + " blocks " + N(blocks) + "/" + N(ServiceBlocks()));
    }
    std::string Fields() override
    {
        std::string ids;
        for (const uint32_t id : d->mMessageIds) ids += Hex(id) + " ";
        std::map<uint64_t, std::string> sorted; // the order of a hash table is not looked at
        for (const auto &[key, menu] : d->mMenus)
            sorted[key] = (menu.mMenu ? "chooser " : "none ") + RefText(menu.mControls);
        std::string menus;
        for (const auto &[key, text] : sorted) menus += N(int64_t(key >> 32)) + "/" + N(uint32_t(key)) + ":" + text + " ";
        return "place " + N(d->mLeft) + "," + N(d->mTop) + " window " + RefText(d->mWindow) + " strip " + RefText(d->mStrip) +
               " panel " + RefText(d->mButtonPanel) + " companion " + RefText(d->mCompanion) + " flags " +
               N(d->mUnidentified28) + N(d->mUnidentified29) + N(d->mUnidentified2A) + " ids " + ids + "widths " +
               N(d->mMinNameWidth) + ".." + N(d->mMaxNameWidth) + " height " + N(d->mMinNameHeight) + " menus " + menus +
               "made " + N(gChoosersMade);
    }
};

void Run(difftest::Context &ctx, const std::string &what, const std::function<void(PanelScene &)> &body)
{
    Both<PanelScene>(ctx, what, body);
    if (gChoosersLeft != 0) ctx.Fail("%s: %d choosers left", what.c_str(), gChoosersLeft);
}

// ---- The tests ------------------------------------------------------------------------------------------------------

// With the destructor 0x62e27a and the deleting one 0x62e359, which the window procedure's table has.
DIFF_TEST(NhoodNamePanel_Lifetime, 0x62e171)
{
    PanelStands stands;
    Run(ctx, "constructed", [](PanelScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Panel::kOriginalVTable}, {4, Panel::kOriginalWinProcVTable}, {12, Panel::kOriginalMessageVTable}});
        s.Come();
        s.ShowChooser(false, 1, 0);
        s.ShowChooser(false, 2, 1);
    });
    DestroyedByEither<PanelScene, Panel>(ctx, 0x62e27a, &cTSUIPanelOptionsNeighborhoodName_Destructor, kDeleting,
                                         [](PanelScene &s) {
                                             s.Come();
                                             s.ShowChooser(false, 1, 0);
                                             s.ShowChooser(false, 4, 0x33);
                                         });
}

DIFF_TEST(NhoodNamePanel_Create, 0x62e568)
{
    PanelStands stands;
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        World world(ctx, side, false);
        difftest::AllocationCounter counter;
        struct {
            int side;
            void *object;
        } s{side, side == 0 ? ctx.Original<void *(__cdecl *)()>(0x62e568)() : static_cast<void *>(Panel::Create())};
        LogTables(s, {{0, Panel::kOriginalVTable}, {4, Panel::kOriginalWinProcVTable}, {12, Panel::kOriginalMessageVTable}});
        Log("refs " + N(vtpair::WordAt(s.object, 8)) + " blocks " + N(long(counter.Blocks())));
        for (const int slot : {1, 1, 2, 2}) Log("count " + N(cc_test::CallSlot<uint32_t>(s.object, slot)));
        Log("blocks " + N(long(counter.Blocks())) + "/" + N(ServiceBlocks()));
        if (gLog.back() != "blocks 0/0") ctx.Fail("side %d leaks: %s", side, gLog.back().c_str());
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, "factory", logs[0], logs[1]);
}

DIFF_TEST(NhoodNamePanel_QueryInterface, 0x62e61d)
{
    PanelStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSUIPanelOptionsNeighborhoodName::kIid, 0x452294aau, 0xdeadbeefu})
        Run(ctx, "iid " + Hex(iid), [iid](PanelScene &s) { AskInterface(s, kQueryInterface, iid, {4, 12}); });
}

DIFF_TEST(NhoodNamePanel_LoadWindow, 0x62e5d3)
{
    PanelStands stands;
    enum { kWhole, kNoToolbar, kNoLotView, kNoScript, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](PanelScene &s) {
            if (variant == kNoToolbar) s.cells.Set(kCellToolbar, nullptr);
            if (variant == kNoLotView) s.toolbar.Get(&cITSMainToolbar::GetSceneGraphWindow, [] { return 0u; });
            s.cellLoads = variant != kNoScript;
            s.CallBool("LoadWindow", kLoadWindow);
            Expect(s, (s.d->mWindow.Get() != nullptr) == (variant == kWhole), "the window comes");
        });
    }
}

DIFF_TEST(NhoodNamePanel_Window, 0x62edea)
{
    PanelStands stands;
    enum {
        kWhole, kNoWindow, kNoStrip, kNoButton, kNoGoToMain, kNoMain, kNoHoodName, kNoText, kNoMainWindow, kNoProduct,
        kVacation, kInPlace, kLeftOfPlace, kNoChoosers, kVariants
    };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](PanelScene &s) {
            switch (variant) {
            case kNoStrip: s.window.parts.erase({s.strip.id, ::cIGZWin::kIid}); break;
            case kNoButton: s.buttonPanel.directParts.clear(); break;
            case kNoGoToMain: s.strip.directParts.erase({5, cIGZWinBtn::kIID}); break;
            case kNoMain: s.hasMain = false; break;
            case kNoHoodName: s.hoodName.FromChar(""); break;
            case kNoText: s.window.directParts.clear(); break;
            case kNoMainWindow: s.hasMainWindow = false; break;
            case kNoProduct: s.SetProducts(0x1000); break;
            case kVacation: s.SetProducts(0x1400); break;
            case kInPlace: s.window.left = 0, s.window.top = 40; break;
            case kLeftOfPlace: s.window.left = -1, s.window.top = 40; break;
            case kNoChoosers: s.strip.children.clear(); break;
            }
            s.d->mLeft = 9;
            WindowMessage message = Message(0);
            s.CallBool("OnGenMessage5", kOnGenMessage5, variant == kNoWindow ? nullptr : s.window.get(), &message);
            s.Dump("up");
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        });
    }
    // Ours alone: no button panel (see the narrowings).
    gLog.clear();
    {
        PanelScene s(ctx, 1, true);
        s.window.parts.erase({s.buttonPanel.id, ::cIGZWin::kIid});
        WindowMessage message = Message(0);
        s.CallBool("OnGenMessage5", kOnGenMessage5, s.window.get(), &message);
        Expect(s, Logged("OnGenMessage5 = true"), "the window comes without the panel");
        s.Finish();
    }
    gLog.clear();
}

DIFF_TEST(NhoodNamePanel_ShowHide, 0x62ec0f)
{
    PanelStands stands;
    for (int parts = 0; parts < 8; ++parts) {
        for (int able = 0; able < 4; ++able) {
            Run(ctx, "parts " + N(parts) + " able " + N(able), [=](PanelScene &s) {
                s.Come();
                if ((parts & 1) == 0) s.d->mWindow = nullptr;
                if ((parts & 2) == 0) s.d->mStrip = nullptr;
                if ((parts & 4) == 0) s.d->mButtonPanel = nullptr;
                s.canReset = (able & 1) != 0;
                s.lotType = (able & 2) != 0 ? 4 : 3;
                s.CallVoid("Show", kShow);
                s.CallVoid("Hide", kHide);
            });
        }
    }
}

DIFF_TEST(NhoodNamePanel_CanChangeNeighborhood, 0x62e52d)
{
    PanelStands stands;
    for (const bool canReset : {false, true}) {
        for (const uint32_t type : {0u, 3u, 4u, 5u}) {
            bool answers[2];
            std::vector<std::string> logs[2]; // the lot is asked for in any case
            for (const int side : {0, 1}) {
                PanelScene s(ctx, side, true);
                s.canReset = canReset;
                s.lotType = type;
                s.lotInfo.Get(&cITSLotInfo::GetLotType, [&s] { return Log("lot.GetLotType()"), s.lotType; });
                gLog.clear();
                answers[side] = side == 0 ? ctx.Original<bool(__cdecl *)()>(0x62e52d)() : Panel::CanChangeNeighborhood();
                logs[side] = gLog;
                s.Finish();
            }
            gLog.clear();
            SameLogs(ctx, "reset " + N(canReset) + " lot " + N(type), logs[0], logs[1]);
            if (answers[0] != answers[1] || answers[0] != (canReset && type != 4))
                ctx.Fail("reset %d lot %u: %d %d", canReset, type, answers[0], answers[1]);
        }
    }
}

// The two switches; each is set through its own entry, and the other's state decides.
DIFF_TEST(NhoodNamePanel_SetUnidentified, 0x62ea44)
{
    PanelStands stands;
    for (int state = 0; state < 4; ++state) {
        for (const bool on : {false, true}) {
            for (const bool second : {false, true}) {
                Run(ctx, "state " + N(state) + " set " + N(second) + N(on), [=](PanelScene &s) {
                    s.Come();
                    s.d->mUnidentified28 = (state & 1) != 0;
                    s.d->mUnidentified29 = (state & 2) != 0;
                    s.CallVoid("set", second ? kSetUnidentified28 : kSetUnidentified29, on);
                    s.Dump("set");
                    s.CallVoid("again", second ? kSetUnidentified28 : kSetUnidentified29, on);
                });
            }
        }
    }
}

// GetWindow (0x148ba0) and SetCompanion (0x142080), and the window procedure's slot 8 (0x1477b0).
DIFF_TEST(NhoodNamePanel_FoldedSlots, 0x62e171)
{
    PanelStands stands;
    Run(ctx, "folded slots", [](PanelScene &s) {
        Log(Tag(cc_test::CallSlot<void *>(s.object, 3)));
        s.Come();
        Log(Tag(cc_test::CallSlot<void *>(s.object, 3)));
        cc_test::CallSlot<void>(s.object, 9, s.controlPanel.get());
        s.Dump("companion");
        cc_test::CallSlot<void>(s.object, 9, static_cast<void *>(nullptr));
        s.Dump("no companion");
        Log("slot 8 " + N(cc_test::CallSlot<bool>(s.Face(4), 8, s.window.get(), 3)));
    });
}

DIFF_TEST(NhoodNamePanel_ShowChooser, 0x62ea69)
{
    PanelStands stands;
    enum { kWhole, kNoWindow, kNoCompanion, kNoControlPanel, kOtherMode, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](PanelScene &s) {
            s.Come();
            if (variant == kNoWindow) s.d->mWindow = nullptr;
            if (variant == kNoCompanion) s.d->mCompanion = nullptr;
            if (variant == kNoControlPanel) s.toolbar.Get(&cITSMainToolbar::GetControlPanel, [] { return 0u; });
            if (variant == kOtherMode) s.panelMode = 5;
            // The second time a chooser is shown it isn't made again; the kind and the category both tell them apart.
            s.ShowChooser(false, 1, 0);
            s.ShowChooser(true, 1, 0);
            s.ShowChooser(false, 0, 1);
            s.ShowChooser(false, 1, 1);
            for (uint32_t category = 0; category < 12; ++category) s.ShowChooser(true, 4, category); // the table grows
            s.ShowChooser(false, 0, 1);
            Expect(s, gChoosersMade == (variant == kOtherMode ? 0 : 15), "a chooser for each");
        });
    }
}

// The buttons, by themselves and through OnCommand (0x62f355).
DIFF_TEST(NhoodNamePanel_OnButtonClick, 0x62f0cc)
{
    PanelStands stands;
    for (const uint32_t button : {0u, 1u, 2u, 3u, 4u, 6u, 7u, 8u, 9u, 0x10000000u, 0x10000002u, 0x1000beefu, 0x20000002u,
                                  0x46000004u, 0x46000006u, 0x7fffffffu}) {
        for (const uint32_t extra : {0u, 3u, 4u}) {
            Run(ctx, "button " + Hex(button) + " extra " + N(extra), [=](PanelScene &s) {
                s.Come();
                WindowMessage message = Message(3, kCommandButton, button, extra);
                s.CallBool("OnButtonClick", kOnButtonClick, s.window.get(), &message);
            });
        }
    }
    for (const uint32_t command : {kCommandButton, 0x287259f0u, 0u}) {
        for (const uint32_t button : {1u, 4u}) {
            Run(ctx, "command " + Hex(command) + " button " + N(button), [=](PanelScene &s) {
                s.Come();
                WindowMessage message = Message(3, command, button, 3);
                s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
            });
        }
    }
}

DIFF_TEST(NhoodNamePanel_GoToMain, 0x62f0cc)
{
    PanelStands stands;
    enum { kWhole, kNoTransition, kNoReset, kNoMain, kNoHood, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](PanelScene &s) {
            s.Come();
            s.transition = variant != kNoTransition;
            s.canReset = variant != kNoReset;
            s.hasMain = variant != kNoMain;
            s.hasHood = variant != kNoHood;
            WindowMessage message = Message(3, kCommandButton, 5);
            s.CallBool("OnButtonClick", kOnButtonClick, s.window.get(), &message);
            Expect(s, Logged("messages.Post") == (variant != kNoTransition && variant != kNoReset), "it goes");
        });
    }
}

DIFF_TEST(NhoodNamePanel_ToggleStrip, 0x62f0cc)
{
    PanelStands stands;
    enum { kWhole, kNoWindow, kNoStrip, kNoButton, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](PanelScene &s) {
            s.Come();
            if (variant == kNoWindow) s.d->mWindow = nullptr;
            if (variant == kNoStrip) s.d->mStrip = nullptr;
            if (variant == kNoButton) s.buttonPanel.directParts.clear();
            WindowMessage message = Message(3, kCommandButton, kStripButton);
            for (int i = 0; i < 3; ++i) s.CallBool("toggle", kOnButtonClick, s.window.get(), &message);
        });
    }
}

DIFF_TEST(NhoodNamePanel_MeasureName, 0x62e380)
{
    PanelStands stands;
    enum { kWhole, kNoWindow, kNoText, kNoMainWindow, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (const int left : {131, 760, 900}) {
            Run(ctx, "variant " + N(variant) + " left " + N(left), [=](PanelScene &s) {
                if (variant != kNoWindow) s.Come();
                if (variant == kNoText) s.window.directParts.clear();
                s.hasMainWindow = variant != kNoMainWindow;
                s.mainWindow.left = 30;
                s.measured->window.left = left;
                s.CallVoid("MeasureName", kMeasureName);
            });
        }
    }
}

// The name in each size that fits (260, 190 and 120 wide; the smallest is taken in any case), wide and tall enough, and its
// frame.
DIFF_TEST(NhoodNamePanel_UpdateName, 0x62e66f)
{
    PanelStands stands;
    for (int missing = 0; missing < 8; ++missing) {
        for (const int most : {300, 260, 259, 190, 189, 120, 119, 0, -5}) {
            Run(ctx, "missing " + N(missing) + " most " + N(most), [=](PanelScene &s) {
                s.Come();
                s.d->mMaxNameWidth = most;
                s.d->mMinNameHeight = most == 260 ? 26 : 19;
                s.d->mMinNameWidth = most == 119 ? 121 : 120;
                constexpr uint32_t kIds[] = {3, 0xb3, 0xa3};
                for (int i = 0; i < 3; ++i)
                    if ((missing >> i & 1) != 0) s.strip.directParts.erase({kIds[i], cIGZWinText::kIID});
                s.CallVoid("UpdateName", kUpdateName);
                const bool fits = missing == 0 || (missing & 4) == 0 || ((missing & 1) == 0 && most >= 260) ||
                                  ((missing & 2) == 0 && most >= 190);
                Expect(s, Logged("frame.SetWidth") == fits, "the frame follows a name that is shown");
            });
        }
    }
    enum { kNoStrip, kNoFrame, kNoGlobals, kNoGameState, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](PanelScene &s) {
            s.Come();
            if (variant == kNoStrip) s.d->mStrip = nullptr;
            if (variant == kNoFrame) s.strip.directParts.erase({1, ::cIGZWin::kIid});
            if (variant == kNoGlobals) s.cells.Set(kCellGlobals, nullptr);
            s.hasGameState = variant != kNoGameState;
            s.CallVoid("UpdateName", kUpdateName);
        });
    }
}

DIFF_TEST(NhoodNamePanel_MoveToPlace, 0x62e9d1)
{
    PanelStands stands;
    for (const bool window : {false, true}) {
        for (const bool main : {false, true}) {
            for (int moved = 0; moved < 4; ++moved) {
                Run(ctx, "window " + N(window) + " main " + N(main) + " moved " + N(moved), [=](PanelScene &s) {
                    if (window) s.Come();
                    s.hasMainWindow = main;
                    s.d->mLeft = s.window.left + (moved & 1);
                    s.d->mTop = s.window.top - (moved >> 1);
                    s.CallVoid("MoveToPlace", kMoveToPlace);
                });
            }
        }
    }
}

DIFF_TEST(NhoodNamePanel_DoMessage, 0x62e42a)
{
    PanelStands stands;
    enum { kWhole, kNoStrip, kNoPanel, kCannotChange, kNotStandard, kNone, kVariants };
    for (const uint32_t type : {Panel::kMsgChooseNeighborhood, Panel::kMsgDisplayModeChanged, Panel::kMsgOptionsPageChanged,
                                0x742b6eb0u, 0u}) {
        for (int variant = 0; variant < kVariants; ++variant) {
            for (const uint32_t data : {0u, 1u, 2u, 0x101u}) {
                Run(ctx, "type " + Hex(type) + " variant " + N(variant) + " data " + Hex(data), [=](PanelScene &s) {
                    s.Come();
                    if (variant == kNoStrip) s.d->mStrip = nullptr;
                    if (variant == kNoPanel) s.d->mButtonPanel = nullptr;
                    s.canReset = variant != kCannotChange;
                    // fakes: cIGZMessage2Standard
                    auto &message = s.New<Thing>("message");
                    if (variant != kNotStandard) message.faces[cIGZMessage2Standard::kIid] = &message;
                    message.Get(&cIGZMessage2Standard::GetType, [type] { return type; });
                    message.Get(&cIGZMessage2Standard::GetData1, [data] { return data; });
                    s.CallBool("DoMessage", kDoMessage, variant == kNone ? nullptr : message.get());
                });
            }
        }
    }
}

// Two references assigned as one pair (folded with other pairs').
DIFF_TEST(NhoodNamePanel_AssignMenu, 0x62e326)
{
    PanelStands stands;
    for (int set = 0; set < 16; ++set) {
        for (const bool same : {false, true}) {
            std::vector<std::string> logs[2];
            for (const int side : {0, 1}) {
                gLog.clear();
                World world(ctx, side, false);
                void *pairs[2][2] = {};
                constexpr const char *kNames[] = {"old1", "old2", "new1", "new2"};
                for (int i = 0; i < 4; ++i) {
                    Thing &thing = world.New<Thing>(kNames[i]);
                    thing.Do(1, 0, [&thing](const uint32_t *) { return Log("add " + thing.obj.label), 2u; });
                    thing.Do(2, 0, [&thing](const uint32_t *) { return Log("release " + thing.obj.label), 1u; });
                    if ((set >> i & 1) != 0) pairs[i / 2][i % 2] = thing.get();
                }
                void *to = pairs[0], *from = same ? pairs[0] : pairs[1];
                void *result = side == 0 ? ctx.Original<void *(__thiscall *)(void *, const void *)>(0x62e326)(to, from)
                                         : &(*static_cast<Panel::Menu *>(to) = *static_cast<const Panel::Menu *>(from));
                Log("returns " + N(result == to) + " " + Tag(pairs[0][0]) + "," + Tag(pairs[0][1]) + " from " +
                    Tag(pairs[1][0]) + "," + Tag(pairs[1][1]));
                logs[side] = gLog;
            }
            gLog.clear();
            SameLogs(ctx, "pairs " + N(set) + " same " + N(same), logs[0], logs[1]);
        }
    }
}

} // namespace
} // namespace clothing_test
