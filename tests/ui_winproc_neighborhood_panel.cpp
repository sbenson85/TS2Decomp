// Differential tests for cTSWinProcNeighborhoodUCP (lane 261225zy; src/ui/cTSWinProcNeighborhoodUCP.h), for the settings'
// sets of neighbourhoods it keeps (visited_neighborhoods) and for the procedure of its dialogs (cTSGenericDialogWinProc).
// tests/ui_winproc_neighborhood_panel_fx.h says what is compared.
//
// Narrowings:
// 0x749c2f leaves the number the add dialog fills unset (0x749d4c passes its address, nothing stores to it before); ours
// starts it at 0. The fake dialog always writes it, as the dialog's 0x7bb0a3 does.
// 0x74a7f9 asks the sets of the older settings for a neighbourhood (0x74acd3) and then takes it out (0x74acf2); ours does
// both at once. Compared: what every set holds afterwards, and what is offered.
// Preconditions, which a running game keeps: the globals, the state controller and its neighbourhood, the message server,
// the settings, and a parent of the panel's window exist (used unchecked at 0x74ba28, 0x74a829 and 0x74c0fc among others).

#include "impfx.h"
#include "ui_winproc_neighborhood_panel_fx.h"

#include "app/AppInit.h"
#include "cas/cTSCASSystem.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cRZCursor.h"
#include "sg/cITSSGSystem.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSProductInfo.h"
#include "ts/nTSSGNHoodOccupantManager.h"
#include "ui/cTSGenericDialogWinProc.h"
#include "ui/cTSToolTipManager.h"
#include "ui/cTSWinProcNeighborhoodCreateNeighborhood.h"
#include "ui/cTSWinProcNeighborhoodUCP.h"
#include "ui/cTSWinProcNeighborhoodUCPSubPanelFamilies.h"
#include "ui/cTSWinProcPopup.h"

namespace nhood_panel_test {

using namespace nhoodpanel;
using Panel = cTSWinProcNeighborhoodUCP;
using A = cTSWinProcNeighborhoodUCPAdapters;
using Dialog = nTSUI::cTSGenericDialogWinProc;
using D = cTSGenericDialogWinProcAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodUCP+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcNeighborhoodUCP+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcNeighborhoodUCP+c", Panel::kOriginalMsgTargetVTable, &Panel::OwnMsgTargetVTable},
    {"cTSGenericDialogWinProc", Dialog::kOriginalVTable, &Dialog::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x74b272, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x749c10, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x74b9f8, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x74c0b2, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnGenMessage3{0x74c1e6, 0, 8, Code(&A::OnGenMessage3)};
const Entry kOnCommand{0x74c071, 0, 13, Code(&A::OnCommand)};
const Entry kOnButtonClick{0x74bbf2, 0, 25, Code(&A::OnButtonClick)};
const Entry kOnButtonHeld{0x74beb7, 0, 27, Code(&A::OnButtonHeld)};
const Entry kSetMode{0x74b2bf, 8, 4, Code(&A::SetMode)};
const Entry kShow{0x74b8a6, 8, 5, Code(&A::Show)};
const Entry kHide{0x74a545, 8, 6, Code(&A::Hide)};
const Entry kDoMessage{0x74a029, 0xc, 3, Code(&A::DoMessage)};
const Entry kLoadPage{0x749ea0, 0, -1, MemberAddress<&Panel::LoadPage>()};
const Entry kTellDecorating{0x74b545, 0, -1, MemberAddress<&Panel::TellDecorating>()};
const Entry kOnNeighborhoodEntered{0x74a7f9, 0, -1, MemberAddress<&Panel::OnNeighborhoodEntered>()};
const Entry kOfferNeighborhood{0x749c2f, 0, -1, MemberAddress<&Panel::OfferNeighborhood>()};
const Entry kAskToAdd{0x74b003, 0, -1, MemberAddress<&Panel::AskToAdd>()};
const Entry kAnnounceInstalledPack{0x74b601, 0, -1, MemberAddress<&Panel::AnnounceInstalledPack>()};
const Entry kRemindOfUnusedPacks{0x74a555, 0, -1, MemberAddress<&Panel::RemindOfUnusedPacks>()};

constexpr uint32_t kCellScene = 0x10cc458, kCellCAS = 0x10cc8ec, kCellPersist = 0x10faf6c;
constexpr uint32_t kCellRotateSound = 0x10de55c, kCellZoomInSound = 0x10de560, kCellZoomOutSound = 0x10de564;

const char *TextOf(uint32_t serviceString) { return reinterpret_cast<const GZServiceString *>(serviceString)->c_str(); }

struct UCPScene : PanelScene {
    Panel *p = nullptr;
    FullWindow panelWindow{"panelWindow", 0x4be6ed7d}, view{"view", 1};
    // One of each per page: the procedure the class factory gives, and the page's face of it.
    enum Which { kFamilies, kLots, kOptions, kDecorations, kPages };
    Thing procedures[kPages]{Thing("familiesProc"), Thing("lotsProc"), Thing("optionsProc"), Thing("decorationsProc")};
    Thing pages[kPages]{Thing("families"), Thing("lots"), Thing("options"), Thing("decorations")};
    FullWindow pageWindows[kPages]{{"familiesWindow", 1}, {"lotsWindow", 2}, {"optionsWindow", 3}, {"decorationsWindow", 4}};
    Thing familiesFace{"familiesFace"}; // fakes: cITSWinProcNeighborhoodUCPSubPanelFamilies
    OnOffButton unidentified{"unidentified", Panel::kCustomContentButton};
    // fakes: cIGZPropertyManagerString, cIGZPropertySetString, cIGZSndSys, cITSSGSystem, cINHoodOccupantManager, cITSCASSystem,
    // cITSFamilyManager, cITSFamily, cITSWinProcLotInfoDialog, cITSPersistSystem, cIGZPersistResourceManager,
    // cIGZPersistDBSegment, cIGZPersistResource, cITSWinProcNeighborhoodCreateNeighborhood
    Thing settingsManager{"settingsManager"}, settings{"settings"}, sound{"sound"}, scene{"scene"}, occupants{"occupants"},
        cas{"cas"}, familyManager{"familyManager"}, family{"family"}, lotDialog{"lotDialog"}, persist{"persist"},
        resourceManager{"resourceManager"}, mainInfo{"mainInfo"}, resources[2]{Thing("resource"), Thing("mainResource")},
        segments[2]{Thing("segment"), Thing("mainSegment")}, createDialog{"createDialog"},
        specifications[3]{Thing("specification0"), Thing("specification1"), Thing("specification2")};
    FullWindow question{"question", 0xcecc0c38}, layoutWindow{"layoutWindow", 0x50885654};

    uint32_t failsToMake = 0; // a class the factory does not know
    bool hasPageWindows = true, takesOptions = true;
    uint32_t editedFamily = 0x1234, homeLot = 0;
    bool hasFamilyManager = true, hasFamily = true, hasLotDialog = true, hasCreateDialog = true, hasMain = true,
         familiesHasFace = true;
    uint32_t options = 0, highestOption = 17, runningProduct = 17, dialogAnswer = 10, specificationCount = 0;
    bool firstSpecificationIsNull = false;
    const char *packagePaths[2] = {"C:\\Neighborhoods\\N001\\N001_Neighborhood.package",
                                   "C:\\Neighborhoods\\N001\\N001_Main.package"};
    bool hasSegments = true;
    cRZString mainName;
    std::map<std::string, uint32_t> numbers;
    std::map<std::string, gz::AnyStringSet> sets;
    std::map<std::string, std::string> layout; // the properties of the layout script's window
    cRZString questionText;

    UCPScene(difftest::Context &context, int whichSide, bool directRoute) : PanelScene(context, whichSide, directRoute)
    {
        for (Thing *thing : {static_cast<Thing *>(&panelWindow), static_cast<Thing *>(&view), &familiesFace,
                             static_cast<Thing *>(&unidentified), static_cast<Thing *>(&unidentified.window), &settingsManager,
                             &settings, &sound, &scene, &occupants, &cas, &familyManager, &family, &lotDialog, &persist,
                             &resourceManager, &mainInfo, &resources[0], &resources[1], &segments[0], &segments[1],
                             &createDialog, &specifications[0], &specifications[1], &specifications[2],
                             static_cast<Thing *>(&question), static_cast<Thing *>(&layoutWindow)})
            Know(*thing);
        SetUpWindows();
        SetUpPages();
        SetUpServices();
        SetUpDialogs();
    }
    void SetUpWindows()
    {
        panelWindow.parent = &view;
        panelWindow.shown.isShown = true;
        panelWindow.parts[{Panel::kCustomContentButton, cIGZWinBtn::kIID}] = &unidentified;
        panelWindow.Answer(Slot(&ifaces::cIGZWin::GetWinMgr), [this] { return U(winMgr.get()); });
        view.area = {0, 0, 1024, 769};
        window.area = {10, 20, 311, 220};
        window.Say(Slot(&ifaces::cIGZWin::MoveNextTo), "MoveNextTo", "pb");
        cursors.Say(Slot(&cIGZCursorManager::SetCurrentCursorById), "SetCurrentCursorById", "x");
        cursors.Say(Slot(&cIGZCursorManager::ShowCursor), "ShowCursor");
        cursors.Say(Slot(&cIGZCursorManager::HideCursor), "HideCursor");
    }
    void SetUpPages()
    {
        constexpr uint32_t kClasses[kPages] = {0x8c8d4566, 0x0c8ffd4a, 0x57d98e37, 0xad51adc0};
        com.Do(Slot(static_cast<uint32_t (cIGZCOM::*)(uint32_t, uint32_t, void **)>(&cIGZCOM::GetClassObject)), 3,
               [this, kClasses](const uint32_t *a) {
                   Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
                   for (int i = 0; i < kPages; ++i) {
                       if (kClasses[i] != a[0] || failsToMake == a[0]) continue;
                       procedures[i].HandOut(a[2]);
                       return Al(true);
                   }
                   return Al(false);
               });
        for (int i = 0; i < kPages; ++i) {
            Know(procedures[i]);
            Know(pages[i]);
            Know(pageWindows[i]);
            const bool isOptions = i == kOptions;
            procedures[i].faces[isOptions ? cITSWinProcUCPSubPanel::kIID : cITSWinProcNeighborhoodSubPanel::kIid] = &pages[i];
            const auto itsWindow = [this, i] { return hasPageWindows ? U(pageWindows[i].get()) : 0u; };
            if (isOptions) {
                pages[i].Say(Slot(&cITSWinProcUCPSubPanel::SetShown), "SetShown", "b");
                pages[i].Answer(Slot(&cITSWinProcUCPSubPanel::GetSecond), itsWindow);
                pages[i].Do(Slot(&cITSWinProcUCPSubPanel::UnidentifiedPanel11), 1, [this](const uint32_t *a) {
                    Log("options takes " + Hex(a[0]));
                    return Al(takesOptions);
                });
                pages[i].Say(Slot(&cITSWinProcUCPSubPanel::UnidentifiedPanel12), "Panel12", "x");
            } else {
                pages[i].Say(Slot(&cITSWinProcNeighborhoodSubPanel::SetWindow), "SetWindow", "p");
                pages[i].Say(Slot(&cITSWinProcNeighborhoodSubPanel::SetShown), "SetShown", "b");
                pages[i].Answer(Slot(&cITSWinProcNeighborhoodSubPanel::GetWindow), itsWindow);
            }
        }
        pages[kFamilies].Do(0, 2, [this](const uint32_t *a) {
            if (a[0] != cITSWinProcNeighborhoodUCPSubPanelFamilies::kIid || !familiesHasFace) return Al(false);
            familiesFace.HandOut(a[1]);
            return Al(true);
        });
        familiesFace.Say(Slot(&cITSWinProcNeighborhoodUCPSubPanelFamilies::SetFamilyToSelect), "SetFamilyToSelect", "x");
    }
    void SetUpServices()
    {
        services[{0x0ac1887e, cIGZPropertyManagerString::kIid}] = &settingsManager;
        settingsManager.Do(Slot(&cIGZPropertyManagerString::AddNotification), 4, [](const uint32_t *a) {
            Log("watch " + Tag(a[0]) + " " + Hex(a[1]) + " " + TextOf(a[2]) + (a[3] == 0 ? "" : " with a default"));
            return Al(true);
        });
        settingsManager.Do(Slot(&cIGZPropertyManagerString::RemoveNotification), 3, [](const uint32_t *a) {
            Log("stop watching " + Tag(a[0]) + " " + Hex(a[1]) + " " + TextOf(a[2]));
            return Al(true);
        });
        services[{0x0ac1887e, 0x4bb0d269}] = &settings;
        settings.On(Slot(&cIGZPropertySetString::SetProperty), 2, [this](void *, const uint32_t *a) {
            difftest::NotCounted notCounted;
            numbers[TextOf(a[0])] = reinterpret_cast<const gz::AnyUint32 *>(a[1])->mValue;
            return Al(true);
        });
        settings.Do(Slot(&cIGZPropertySetString::GetProperty), 1, [this](const uint32_t *a) {
            const auto it = sets.find(TextOf(a[0]));
            return it == sets.end() ? 0u : U(&it->second);
        });
        settings.Do(Slot(&cIGZPropertySetString::GetPropertyValue), 2, [this](const uint32_t *a) {
            const auto it = numbers.find(TextOf(a[0]));
            if (it == numbers.end()) return Al(false);
            reinterpret_cast<gz::AnyUint32 *>(a[1])->mValue = it->second;
            return Al(true);
        });

        cells.Set(uiworld::kCellSoundSys, sound.get());
        cells.Set(kCellRotateSound, reinterpret_cast<void *>(0x11111111u));
        cells.Set(kCellZoomInSound, reinterpret_cast<void *>(0x22222222u));
        cells.Set(kCellZoomOutSound, reinterpret_cast<void *>(0x33333333u));
        sound.Say(Slot(&cIGZSndSys::PostEvent), "PostEvent", "xxxxx");
        cells.Set(kCellScene, scene.get());
        scene.Answer(Slot(&nTSSG::cITSSGSystem::GetNHoodOccupants), [this] { return U(occupants.get()); });
        occupants.Say(Slot(&nTSSG::cINHoodOccupantManager::SetMergeFlora), "SetMergeFlora", "b");

        cells.Set(kCellCAS, cas.get());
        cas.Answer(Slot(&nTSCASCore::cITSCASSystem::GetEditedSimId), [this] { return editedFamily; });
        cas.Do(Slot(&nTSCASCore::cITSCASSystem::SetEditedSimId), 1, [this](const uint32_t *a) {
            editedFamily = a[0];
            Log("SetEditedSimId " + Hex(a[0]));
            return 1u;
        });
        globals.Answer(Slot(&cITSGlobals::GetFamilyManager), [this] { return hasFamilyManager ? U(familyManager.get()) : 0u; });
        familyManager.Do(Slot(&cITSFamilyManager::GetFamily), 1, [this](const uint32_t *a) {
            Log("GetFamily " + Hex(a[0]));
            return hasFamily ? U(family.get()) : 0u;
        });
        family.Answer(Slot(&cITSFamily::GetHomeLot), [this] { return homeLot; });

        cells.Set(kCellPersist, persist.get());
        services[{0x056b906e, 0x9af5e924}] = &persist;
        persist.Answer(Slot(&cITSPersistSystem::GetResourceManager), [this] { return U(resourceManager.get()); });
        mainName.FromChar("The main one");
        DescribeNeighborhood(mainInfo, mainName, prefix, kind);
        for (int i = 0; i < 2; ++i) {
            (i == 0 ? info : mainInfo).Answer(Slot(&cITSNeighborhoodInfo::AsPersistResource), [this, i] {
                return U(resources[i].get());
            });
            resources[i].Do(Slot(&cIGZPersistResource::GetKey), 1, [i](const uint32_t *a) {
                std::memset(reinterpret_cast<void *>(a[0]), 0x40 + i, sizeof(cGZPersistResourceKey));
                return a[0];
            });
            segments[i].On(Slot(&cIGZPersistDBSegment::GetPath), 1, [this, i](void *, const uint32_t *a) {
                reinterpret_cast<cIGZString *>(a[0])->FromChar(packagePaths[i]);
                return 1u;
            });
        }
        resourceManager.Do(Slot(&cIGZPersistResourceManager::FindSegmentWithKey), 2, [this](const uint32_t *a) {
            const uint8_t *const key = reinterpret_cast<const uint8_t *>(a[0]);
            for (size_t i = 1; i < sizeof(cGZPersistResourceKey); ++i)
                if (key[i] != key[0]) Log("a mixed key");
            if (!hasSegments) return Al(false);
            segments[key[0] - 0x40].HandOut(a[1]);
            return Al(true);
        });
        manager.Do(Slot(&cITSNeighborhoodManager::GetByName), 1, [this](const uint32_t *a) {
            Log(std::string("GetByName ") + reinterpret_cast<const char *>(a[0]));
            return hasMain ? U(mainInfo.get()) : 0u;
        });
    }
    void SetUpDialogs()
    {
        dialogs.Answer(Slot(&cITSUIDialogManager::GetLotInfoDialog), [this] { return hasLotDialog ? U(lotDialog.get()) : 0u; });
        lotDialog.Say(Slot(&cITSWinProcLotInfoDialog::Close), "Close");
        lotDialog.Say(Slot(&cITSWinProcLotInfoDialog::Refresh), "Refresh");
        toolbar.Say(Slot(&cITSMainToolbar::SetNeighborhoodPanel), "SetNeighborhoodPanel", "p");
        toolbar.Do(Slot(&cITSMainToolbar::RunPaused), 3, [this](const uint32_t *a) {
            Log("RunPaused(" + Tag(a[0]) + "," + N(int32_t(a[1] & 0xff)) + "," + Hex(a[2]) + ")");
            return dialogAnswer;
        });
        controls.Do(7, 1, [this](const uint32_t *a) { return a[0] == layoutWindow.id ? U(layoutWindow.get()) : 0u; });
        questionText.FromChar("Shall %s have more? %s, a long question.");
        question.caption.FromChar(questionText.ToChar());
        window.children[question.id] = &question;

        dialogs.Answer(Slot(&cITSUIDialogManager::GetCreateNeighborhoodDialog),
                       [this] { return hasCreateDialog ? U(createDialog.get()) : 0u; });
        for (Thing &specification : specifications) Know(specification);
        createDialog.On(Slot(&cITSWinProcNeighborhoodCreateNeighborhood::Run), 4, [this](void *, const uint32_t *a) {
            auto &list = *reinterpret_cast<nhood_ui::SpecificationList *>(a[2]);
            Log("Run(" + N(int32_t(a[0])) + "," + N(int32_t(a[1])) + ") empty " + N(list.empty()));
            for (uint32_t i = 0; i < specificationCount; ++i)
                list.emplace_back(i == 0 && firstSpecificationIsNull ? nullptr
                                                                     : specifications[i].As<cITSNewNeighborhoodSpecification>());
            *reinterpret_cast<uint32_t *>(a[3]) = specificationCount;
            return Al(true);
        });
        // 0xc3a58f keeps the item with the reference it is passed.
        controller.Do(Slot(&cITSGameStateController::AddUnidentifiedItem), 1, [](const uint32_t *a) {
            Log("AddUnidentifiedItem " + Tag(a[0]));
            return 1u;
        });
    }

    void TakeObject() { p = static_cast<Panel *>(static_cast<cRZWinProc4 *>(object)); }
    void Make()
    {
        Build(Panel::kSize, 0x749a7c, cTSWinProcNeighborhoodUCP_Constructor, "panel", {8, 0xc});
        TakeObject();
    }
    // With its window, the button and the pages, as slot 6 leaves it.
    void MakeWithPages(uint32_t mode = 0)
    {
        Make();
        panelWindow.HandOut(U(&p->mWindow));
        unidentified.HandOut(U(&p->mCustomContentButton));
        pages[kFamilies].HandOut(U(&p->mFamiliesPage));
        pages[kLots].HandOut(U(&p->mLotsPage));
        pages[kOptions].HandOut(U(&p->mOptionsPage));
        pages[kDecorations].HandOut(U(&p->mDecorationsPage));
        p->mMode = mode;
    }
    void PutSet(const std::string &name, std::initializer_list<const char *> texts)
    {
        difftest::AllocationCounter counter;
        for (const char *text : texts) sets[name].mSet.insert(GZString(text));
        if (texts.size() == 0) sets[name];
        blocks += long(counter.Blocks());
    }
    void DumpSettings()
    {
        for (const auto &[name, number] : numbers) Log("setting " + name + " = " + Hex(number));
        for (const auto &[name, set] : sets) {
            std::string line = "setting " + name + ":";
            for (const auto &text : set.mSet) line += std::string(" ") + text.c_str();
            Log(line);
        }
        difftest::AllocationCounter counter;
        sets.clear();
        blocks += long(counter.Blocks());
    }
    void DumpClassTables()
    {
        DumpTables({{0, Panel::kOriginalVTable}, {8, Panel::kOriginalFaceVTable}, {0xc, Panel::kOriginalMsgTargetVTable}});
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window " + Tag(p->mWindow.Get()) + " mode " + N(int32_t(p->mMode)) + " button " +
            Tag(p->mCustomContentButton.Get()) + " pages " + Tag(p->mFamiliesPage.Get()) + " " +
                Tag(p->mLotsPage.Get()) + " " +
            Tag(p->mOptionsPage.Get()) + " " + Tag(p->mDecorationsPage.Get()));
        std::string ids = at + "messages";
        for (const uint32_t id : p->mMessageIds) ids += " " + Hex(id);
        Log(ids);
    }
};
UCPScene &TheScene() { return static_cast<UCPScene &>(*gScene); }

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

bool __cdecl StandSnap(ifaces::cIGZWin *window, ifaces::cIGZWin *root, uint32_t anchor)
{
    Log("SnapWindowToAnchor(" + Tag(window) + "," + Tag(root) + "," + Hex(anchor) + ")");
    return true;
}
void __cdecl StandFitText(cIGZWin *container, cIGZWin *text) { Log("FitText(" + Tag(container) + "," + Tag(text) + ")"); }
uint32_t __cdecl StandHasOptions(uint32_t bits)
{
    // Only the low byte is the answer; the rest is left over.
    return 0x5700u | static_cast<uint32_t>((TheScene().options & bits) == bits);
}
uint32_t __cdecl StandHighestOption() { return TheScene().highestOption; }
uint32_t __cdecl StandRunningProduct() { return TheScene().runningProduct; }
bool __fastcall StandLoadLayout(cTSUIPropertyTable *self, void *, cIGZWin *window)
{
    Log("LoadLayout(" + Tag(window) + ")");
    for (const auto &[name, value] : TheScene().layout) self->mProperties[name.c_str()].FromChar(value.c_str());
    return true;
}

// An import of the image that goes to Windows for the test's length: a file name asks for the current directory, which does
// not matter to a full path.
struct RealImport {
    void **at;
    void *saved;
    explicit RealImport(const char *name) : at(GameAddress<void *>(impfx::FindImport(name))), saved(*at)
    {
        *at = reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("kernel32.dll"), name));
    }
    ~RealImport() { *at = saved; }
    RealImport(const RealImport &) = delete;
    RealImport &operator=(const RealImport &) = delete;
};

struct UCPStands : PanelStands {
    RealImport currentDirectory{"GetCurrentDirectoryW"}, driveType{"GetDriveTypeW"}, fullPath{"GetFullPathNameW"};
    shape::StandIn snap{0x741b8f, &SnapWindowToAnchor, &StandSnap};
    shape::StandIn fitText{0x741a0c, &FitTextAndShiftSiblings, &StandFitText};
    shape::StandIn hasOptions{0xb39490, &appinit::HasOptionBits, &StandHasOptions};
    shape::StandIn highestOption{0xb39470, &appinit::HighestOptionBit, &StandHighestOption};
    shape::StandIn runningProduct{0xb39350, &cTSProductInfo::RunningProduct, &StandRunningProduct};
    shape::StandIn layout{0x744e65, &cTSUIPropertyTable::LoadFromWindow, &StandLoadLayout};
};

// Ways the panel's surroundings can be short of something.
struct Lack {
    const char *what;
    void (*prepare)(UCPScene &);
};
const auto kNothing = [](UCPScene &) {};

// ---- Life -----------------------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodUCP_Lifetime, 0x749a7c)
{
    UCPStands stands;
    Both<UCPScene>(ctx, "constructed", [&](UCPScene &s) {
        s.Make();
        s.Dump("new");
        s.DumpClassTables();
        for (const int face : {8, 0xc}) s.CountThrough(face);
    });
    DestroyedEitherWay<UCPScene>(ctx, 0x749b5f, cTSWinProcNeighborhoodUCP_Destructor, kDeletingDestructor,
                                 [](UCPScene &s) { s.MakeWithPages(); });
}

DIFF_TEST(NeighborhoodUCP_QueryInterface, 0x74b272)
{
    UCPStands stands;
    QueryInterfaceCases<UCPScene>(ctx, kQueryInterface, {0, 8, 0xc},
                                  {1u, cIGZWinProc::kIid, cITSWinProcNeighborhoodUCP::kIid,
                                   cIGZMessageTarget2::kMessageTarget2Iid, 0xdeadbeefu});
}

DIFF_TEST(NeighborhoodUCP_Window, 0x74b9f8)
{
    UCPStands stands;
    const auto attach = [&](const std::string &what, bool hasWindow, std::function<void(UCPScene &)> prepare) {
        Both<UCPScene>(ctx, what, [&](UCPScene &s) {
            s.Make();
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("attach", kOnGenMessage5, hasWindow ? s.panelWindow.get() : nullptr, &message);
            s.Dump("attached");
            s.CallBool("detach", kOnGenMessage6, s.panelWindow.get(), &message);
            s.Dump("detached");
        });
    };
    attach("a window", true, kNothing);
    attach("no window", false, kNothing);
    attach("a vacation neighbourhood", true, [](UCPScene &s) { s.isVacation = true; });
    attach("no button", true, [](UCPScene &s) { s.panelWindow.parts.clear(); });
    attach("no toolbar", true, [](UCPScene &s) { s.cells.Set(kCellToolbar, nullptr); });
    attach("no settings", true, [](UCPScene &s) { s.services.erase({0x0ac1887e, cIGZPropertyManagerString::kIid}); });
    attach("with pages already", true, [](UCPScene &s) {
        s.pages[UCPScene::kFamilies].HandOut(U(&s.p->mFamiliesPage));
        s.pages[UCPScene::kLots].HandOut(U(&s.p->mLotsPage));
        s.pages[UCPScene::kOptions].HandOut(U(&s.p->mOptionsPage));
        s.pages[UCPScene::kDecorations].HandOut(U(&s.p->mDecorationsPage));
        s.unidentified.HandOut(U(&s.p->mCustomContentButton));
    });
}

DIFF_TEST(NeighborhoodUCP_LoadPage, 0x749ea0)
{
    UCPStands stands;
    const auto load = [&](const std::string &what, uint32_t classId, uint32_t iid, bool hasParent,
                          std::function<void(UCPScene &)> prepare) {
        Both<UCPScene>(ctx, what, [&](UCPScene &s) {
            s.MakeWithPages();
            prepare(s);
            void *page = nullptr;
            s.CallBool("load", kLoadPage, hasParent ? s.view.get() : nullptr, 0x49001003u, classId, iid, &page);
            Log("page " + Tag(page));
        });
    };
    constexpr uint32_t kLots = 0x0c8ffd4a, kOptions = 0x57d98e37;
    constexpr uint32_t kPageIid = cITSWinProcNeighborhoodSubPanel::kIid;
    load("a page", kLots, kPageIid, true, kNothing);
    load("the options", kOptions, cITSWinProcUCPSubPanel::kIID, true, kNothing);
    load("an interface it lacks", kLots, 0x1234, true, kNothing);
    load("no such class", 0x1234, kPageIid, true, kNothing);
    load("no parent", kLots, kPageIid, false, kNothing);
    load("no window", kLots, kPageIid, true, [](UCPScene &s) { s.p->mWindow = nullptr; });
    load("no script", kLots, kPageIid, true, [](UCPScene &s) { s.scriptLoads = false; });
    load("no script, no controls", kLots, kPageIid, true, [](UCPScene &s) { s.scriptLoads = s.scriptHasSet = false; });
    load("a script without a window", kLots, kPageIid, true, [](UCPScene &s) { s.scriptHasWindow = false; });
}

DIFF_TEST(NeighborhoodUCP_Resized, 0x74c1e6)
{
    UCPStands stands;
    const Lack kLacks[] = {
        {"all there", kNothing},
        {"no window", [](UCPScene &s) { s.p->mWindow = nullptr; }},
        {"no families", [](UCPScene &s) { s.p->mFamiliesPage = nullptr; }},
        {"no lots", [](UCPScene &s) { s.p->mLotsPage = nullptr; }},
        {"no options", [](UCPScene &s) { s.p->mOptionsPage = nullptr; }},
        {"no decorations", [](UCPScene &s) { s.p->mDecorationsPage = nullptr; }},
        {"no windows of the pages", [](UCPScene &s) { s.hasPageWindows = false; }},
        {"no services", [](UCPScene &s) { s.services.erase({0x0bd09b0b, cITSUIServiceManager::kIid}); }},
        {"no dialogs", [](UCPScene &s) { s.hasDialogs = false; }},
        {"no lot dialog", [](UCPScene &s) { s.hasLotDialog = false; }},
    };
    for (const Lack &lack : kLacks) {
        Both<UCPScene>(ctx, lack.what, [&](UCPScene &s) {
            s.MakeWithPages();
            lack.prepare(s);
            s.CallBool("resized", kOnGenMessage3, s.panelWindow.get(), 0u);
        });
    }
}

// ---- Modes and buttons ------------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodUCP_SetMode, 0x74b2bf)
{
    UCPStands stands;
    const Lack kLacks[] = {
        {"all there", kNothing},
        {"a vacation neighbourhood", [](UCPScene &s) { s.isVacation = true; }},
        {"locked", [](UCPScene &s) { s.isLocked = true; }},
        {"no toolbar", [](UCPScene &s) { s.cells.Set(kCellToolbar, nullptr); }},
        {"no pages", [](UCPScene &s) {
             s.p->mFamiliesPage = nullptr;
             s.p->mLotsPage = nullptr;
             s.p->mOptionsPage = nullptr;
             s.p->mDecorationsPage = nullptr;
         }},
    };
    for (const Lack &lack : kLacks) {
        for (const uint32_t from : {0u, 1u, 5u}) {
            for (const uint32_t to : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u}) {
                Both<UCPScene>(ctx, std::string(lack.what) + " " + N(int32_t(from)) + " to " + N(int32_t(to)), [&](UCPScene &s) {
                    s.MakeWithPages(from);
                    lack.prepare(s);
                    s.CallVoid("mode", kSetMode, to);
                    s.Dump("set");
                    Log("mode " + N(cc_test::CallSlot<int32_t>(s.Face(8), 3)));
                });
            }
        }
    }
    for (const uint32_t to : {0u, 1u, 2u, 5u, 6u}) {
        Both<UCPScene>(ctx, "no window, to " + N(int32_t(to)), [&](UCPScene &s) {
            s.Make();
            s.CallVoid("mode", kSetMode, to);
            s.Dump("set");
        });
    }
    for (const uint32_t decorating : {0u, 1u, Al(false), Al(true)}) {
        Both<UCPScene>(ctx, "decorating " + Hex(decorating), [&](UCPScene &s) {
            s.MakeWithPages();
            s.CallVoid("tell", kTellDecorating, decorating);
        });
    }
    for (const bool hasWindow : {false, true}) {
        Both<UCPScene>(ctx, "shown, window " + N(hasWindow), [&](UCPScene &s) {
            s.Make();
            if (hasWindow) s.panelWindow.HandOut(U(&s.p->mWindow));
            s.CallVoid("show", kShow);
            s.CallVoid("hide", kHide);
        });
    }
}

constexpr uint32_t kButtons[] = {0x2be6f563, 0x8e9db60f, 0x4be6f571, 0x2bf08bec, 0x2d51756d, 0xacd99323, 0x2bf08bed,
                                 0xcd094d26, 0xed094d4f, 0x0fb31a16, 0x2be6fb48, 0x2be6fb4e, 0x2be6fb52, 0x2be6fb57,
                                 0,          0xffffffff};

DIFF_TEST(NeighborhoodUCP_Click, 0x74bbf2)
{
    UCPStands stands;
    const auto click = [&](const std::string &what, uint32_t mode, uint32_t button, std::function<void(UCPScene &)> prepare) {
        Both<UCPScene>(ctx, what + " " + Hex(button) + " in mode " + N(int32_t(mode)), [&](UCPScene &s) {
            s.MakeWithPages(mode);
            prepare(s);
            WindowMessage message = Message(3, 0x287259f6, button);
            s.CallBool("command", kOnCommand, s.panelWindow.get(), &message);
            s.Dump("after");
            s.CallBool("click", kOnButtonClick, s.panelWindow.get(), &message);
            s.Dump("after the click");
        });
    };
    for (const uint32_t button : kButtons) {
        for (const uint32_t mode : {0u, 1u, 2u, 3u, 5u, 6u}) click("click", mode, button, kNothing);
        click("no services", 0, button, [](UCPScene &s) { s.services.erase({0x0bd09b0b, cITSUIServiceManager::kIid}); });
        click("no dialogs", 0, button, [](UCPScene &s) { s.hasDialogs = false; });
        click("no lot dialog", 0, button, [](UCPScene &s) { s.hasLotDialog = false; });
    }
}

DIFF_TEST(NeighborhoodUCP_Held, 0x74beb7)
{
    UCPStands stands;
    for (const uint32_t button : kButtons) {
        for (const uint32_t down : {0u, 1u, 0x100u}) {
            for (const int lacks : {0, 1, 2}) {
                Both<UCPScene>(ctx, "held " + Hex(button) + " " + Hex(down) + " lacks " + N(lacks), [&](UCPScene &s) {
                    s.MakeWithPages();
                    if (lacks == 1) s.cells.Set(uiworld::kCellSoundSys, nullptr);
                    if (lacks == 2) {
                        s.cells.Set(kCellMessageServer, nullptr);
                        s.services.erase({cGZMessageServer2::kServiceId, cIGZMessageServer2::kIid});
                    }
                    WindowMessage message = Message(3, 0x287259f8, button, down);
                    s.CallBool("command", kOnCommand, s.panelWindow.get(), &message);
                    s.CallBool("held", kOnButtonHeld, s.panelWindow.get(), &message);
                    message.param1 = 0x287259f7; // only toggled
                    s.CallBool("toggled", kOnCommand, s.panelWindow.get(), &message);
                    message.param1 = 0x1234;
                    s.CallBool("other", kOnCommand, s.panelWindow.get(), &message);
                });
            }
        }
    }
}

// ---- Messages ---------------------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodUCP_DoMessage, 0x74a029)
{
    UCPStands stands;
    const auto tell = [&](const std::string &what, uint32_t type, std::function<void(cRZMessage2Standard &)> fill,
                          std::function<void(UCPScene &)> prepare) {
        for (const bool isShown : {true, false}) {
            Both<UCPScene>(ctx, what + " " + Hex(type) + " shown " + N(isShown), [&](UCPScene &s) {
                s.MakeWithPages(2);
                s.panelWindow.shown.isShown = isShown;
                prepare(s);
                {
                    const auto message = nhood_ui::NewMessage(type);
                    fill(*message.Get());
                    s.CallBool("message", kDoMessage, static_cast<void *>(message.Get()));
                }
                s.DumpSettings();
                s.Dump("told");
            });
        }
    };
    const auto plain = [](cRZMessage2Standard &) {};
    const auto data1 = [](uint32_t data) { return [data](cRZMessage2Standard &m) { m.SetData1(data); }; };
    const auto data2 = [](uint32_t data) { return [data](cRZMessage2Standard &m) { m.SetData2(data); }; };

    constexpr uint32_t kEntered = 0xba;
    tell("no mode", kEntered, plain, kNothing);
    tell("only data 1", kEntered, data1(1), kNothing);
    for (const uint32_t mode : {0u, 1u, 2u, 3u, 5u, 6u}) tell("mode " + N(int32_t(mode)), kEntered, data2(mode), kNothing);
    const Lack kNoFamily[] = {
        {"a family with a home", [](UCPScene &s) { s.homeLot = 3; }},
        {"no family edited", [](UCPScene &s) { s.editedFamily = 0xffffffff; }},
        {"no page of families", [](UCPScene &s) { s.p->mFamiliesPage = nullptr; }},
        {"no family manager", [](UCPScene &s) { s.hasFamilyManager = false; }},
        {"no such family", [](UCPScene &s) { s.hasFamily = false; }},
        {"another page", [](UCPScene &s) { s.familiesHasFace = false; }},
    };
    for (const Lack &lack : kNoFamily) tell(lack.what, kEntered, data2(1), lack.prepare);

    tell("a flythrough starts", 0x4d35d7e9, plain, kNothing);
    tell("a flythrough starts without pages", 0x4d35d7e9, plain, [](UCPScene &s) {
        s.p->mFamiliesPage = nullptr;
        s.p->mLotsPage = nullptr;
        s.p->mOptionsPage = nullptr;
        s.p->mDecorationsPage = nullptr;
    });
    for (const uint32_t mode : {0u, 1u, 2u, 5u}) {
        tell("click and toggle " + N(int32_t(mode)), 0x2da4e90f, data1(mode), kNothing);
        tell("toggle " + N(int32_t(mode)), 0x6d1abe6f, data1(mode), kNothing);
    }
    tell("the recorder", 0x2df14dae, data1(7), kNothing);
    tell("the recorder, not for the options", 0x2df14dae, data1(7), [](UCPScene &s) { s.takesOptions = false; });
    tell("the album closed", 0x4cd707dd, plain, kNothing);
    tell("the album closed, no window", 0x4cd707dd, plain, [](UCPScene &s) { s.p->mWindow = nullptr; });
    for (const uint32_t whose : {0u, 1u, 2u}) tell("the camera " + N(int32_t(whose)), 0x6cc07514, data1(whose), kNothing);
    for (const uint32_t tool : {0x89628273u, 0x8c6582d2u, 0x1234u}) {
        const auto picked = [tool](cRZMessage2Standard &m) {
            m.SetData1(tool);
            m.SetData2(0x5678);
        };
        tell("tool " + Hex(tool), 0xac4dffc4, picked, kNothing);
        tell("tool " + Hex(tool) + ", no toolbar", 0xac4dffc4, picked, [](UCPScene &s) { s.cells.Set(kCellToolbar, nullptr); });
    }
    const auto value = [](cRZMessage2Standard &m) { m.SetVoid2(&m); };
    tell("a setting", 0xcd878663, plain, kNothing);
    tell("a setting's value", 0xcd878663, value, kNothing);
    tell("a setting's value, no button", 0xcd878663, value, [](UCPScene &s) { s.p->mCustomContentButton = nullptr; });
    for (const uint32_t type : {0u, 0xb9u, 0xbbu, 0x4d35d7eau, 0xffffffffu}) tell("other", type, plain, kNothing);
    tell("a neighbourhood entered", 0x2d2fa4e5, plain, [](UCPScene &s) { s.PutSet("visitedNeighborhoods", {}); });

    Both<UCPScene>(ctx, "nothing and not a message", [&](UCPScene &s) {
        s.MakeWithPages();
        s.CallBool("nothing", kDoMessage, static_cast<void *>(nullptr));
        s.CallBool("not a message", kDoMessage, s.scene.get());
    });
}

// ---- The offers -------------------------------------------------------------------------------------------------------

const Lack kDialogLacks[] = {
    {"all there", kNothing},
    {"another answer", [](UCPScene &s) { s.dialogAnswer = 11; }},
    {"no script", [](UCPScene &s) { s.scriptLoads = false; }},
    {"no script, no controls", [](UCPScene &s) { s.scriptLoads = s.scriptHasSet = false; }},
    {"no question", [](UCPScene &s) { s.window.children.clear(); }},
};

DIFF_TEST(NeighborhoodUCP_AskToAdd, 0x74b003)
{
    UCPStands stands;
    for (const Lack &lack : kDialogLacks) {
        Both<UCPScene>(ctx, lack.what, [&](UCPScene &s) {
            s.MakeWithPages();
            lack.prepare(s);
            s.CallBool("ask", kAskToAdd, 0x7777u);
        });
    }
    Both<UCPScene>(ctx, "no toolbar", [&](UCPScene &s) {
        s.MakeWithPages();
        s.cells.Set(kCellToolbar, nullptr);
        s.CallBool("ask", kAskToAdd, 0x7777u);
    });
}

DIFF_TEST(NeighborhoodUCP_RemindOfUnusedPacks, 0x74a555)
{
    UCPStands stands;
    for (const Lack &lack : kDialogLacks) {
        for (const uint32_t options : {0u, 2u, 4u, 8u, 0x10u, 0x400u, 0x800u, 0x40eu, 0xffffffffu}) {
            for (const uint32_t used : {0u, 2u, 4u, 8u, 0x400u, 0x40eu}) {
                Both<UCPScene>(ctx, std::string(lack.what) + " packs " + Hex(options) + " used " + Hex(used), [&](UCPScene &s) {
                    s.MakeWithPages();
                    lack.prepare(s);
                    s.options = options;
                    for (int32_t pack = 0; pack < 32; ++pack)
                        if (used >> pack & 1) s.neighborhoodCounts[{0, pack}] = pack;
                    s.CallVoid("remind", kRemindOfUnusedPacks);
                });
            }
        }
    }
    Both<UCPScene>(ctx, "no toolbar", [&](UCPScene &s) {
        s.MakeWithPages();
        s.options = 2;
        s.cells.Set(kCellToolbar, nullptr);
        s.CallVoid("remind", kRemindOfUnusedPacks);
    });
}

// The layout script's properties for the packs.
void PutLayout(UCPScene &s)
{
    for (const int pack : {1, 2, 3, 10}) {
        s.layout["Script_" + N(pack)] = "0x4900100" + N(pack % 10);
        s.layout["Type_" + N(pack)] = N(pack % 10 + 1);
        s.layout["InstalledScript_" + N(pack)] = "0x4900200" + N(pack % 10);
    }
}

DIFF_TEST(NeighborhoodUCP_AnnounceInstalledPack, 0x74b601)
{
    UCPStands stands;
    for (const Lack &lack : kDialogLacks) {
        for (const uint32_t pack : {1u, 2u, 3u, 7u}) {
            for (const uint32_t kind : {1u, 2u}) {
                Both<UCPScene>(ctx, std::string(lack.what) + " pack " + N(int32_t(pack)) + " kind " + N(int32_t(kind)),
                               [&](UCPScene &s) {
                                   s.MakeWithPages();
                                   PutLayout(s);
                                   s.kind = kind;
                                   s.options = 4;
                                   lack.prepare(s);
                                   s.CallVoid("announce", kAnnounceInstalledPack, pack);
                                   s.DumpSettings();
                               });
            }
        }
    }
    Both<UCPScene>(ctx, "no toolbar", [&](UCPScene &s) {
        s.MakeWithPages();
        PutLayout(s);
        s.cells.Set(kCellToolbar, nullptr);
        s.CallVoid("announce", kAnnounceInstalledPack, 3u);
    });
}

DIFF_TEST(NeighborhoodUCP_OfferNeighborhood, 0x749c2f)
{
    UCPStands stands;
    for (const Lack &lack : kDialogLacks) {
        for (const uint32_t pack : {1u, 3u, 7u}) {
            for (const uint32_t count : {0u, 1u, 3u}) {
                Both<UCPScene>(ctx, std::string(lack.what) + " pack " + N(int32_t(pack)) + " count " + N(int32_t(count)),
                               [&](UCPScene &s) {
                                   s.MakeWithPages();
                                   PutLayout(s);
                                   s.options = 2;
                                   s.specificationCount = count;
                                   lack.prepare(s);
                                   s.CallBool("offer", kOfferNeighborhood, pack);
                               });
            }
        }
    }
    Both<UCPScene>(ctx, "no first specification", [&](UCPScene &s) {
        s.MakeWithPages();
        PutLayout(s);
        s.specificationCount = 2;
        s.firstSpecificationIsNull = true;
        s.CallBool("offer", kOfferNeighborhood, 1u);
    });
    Both<UCPScene>(ctx, "no dialog to add with", [&](UCPScene &s) {
        s.MakeWithPages();
        PutLayout(s);
        s.options = 2;
        s.hasCreateDialog = false;
        s.CallBool("offer", kOfferNeighborhood, 1u);
    });
}

DIFF_TEST(NeighborhoodUCP_OnNeighborhoodEntered, 0x74a7f9)
{
    UCPStands stands;
    const char *const kVisited = "visitedNeighborhoods";
    const auto enter = [&](const std::string &what, std::function<void(UCPScene &)> prepare) {
        Both<UCPScene>(ctx, what, [&](UCPScene &s) {
            s.MakeWithPages(1);
            PutLayout(s);
            s.PutSet(kVisited, {"Another"});
            s.PutSet("visitedNeighborhoodsNoCollege", {});
            s.PutSet("visitedNeighborhoodsNoDowntown", {});
            for (int pack = 1; pack <= 17; ++pack) s.PutSet("visitedNeighborhoodsNoNeighborhoodForEP" + N(pack), {});
            prepare(s);
            s.CallBool("enter", kOnNeighborhoodEntered);
            s.DumpSettings();
            s.Dump("entered");
        });
    };
    constexpr const char *kPackage = "N001_Neighborhood", *kMainPackage = "N001_Main";
    const auto visited = [=](UCPScene &s) { s.PutSet(kVisited, {kPackage}); };
    enter("new", kNothing);
    enter("visited", visited);
    enter("visited, by the prefix", [=](UCPScene &s) { s.PutSet(kVisited, {"N001"}); });
    enter("visited, by both", [=](UCPScene &s) { s.PutSet(kVisited, {"N001", kPackage}); });
    enter("only the main one visited", [=](UCPScene &s) { s.PutSet(kVisited, {kMainPackage}); });
    for (const uint32_t kind : {1u, 2u, 3u}) {
        enter("kind " + N(int32_t(kind)), [=](UCPScene &s) {
            visited(s);
            s.kind = kind;
        });
        enter("no main one, kind " + N(int32_t(kind)), [=](UCPScene &s) {
            visited(s);
            s.kind = kind;
            s.hasMain = false;
        });
    }
    enter("no main one, new", [](UCPScene &s) { s.hasMain = false; });
    enter("no packages", [=](UCPScene &s) {
        visited(s);
        s.hasSegments = false;
    });
    enter("no paths", [=](UCPScene &s) {
        visited(s);
        s.packagePaths[0] = s.packagePaths[1] = "";
    });
    enter("locked", [](UCPScene &s) { s.isLocked = true; });
    enter("locked, visited", [=](UCPScene &s) {
        visited(s);
        s.isLocked = true;
        s.options = 2;
    });
    enter("no window, visited", [=](UCPScene &s) {
        visited(s);
        s.p->mWindow = nullptr;
    });
    enter("no window, new", [](UCPScene &s) { s.p->mWindow = nullptr; });
    enter("no parent, new", [](UCPScene &s) { s.panelWindow.parent = nullptr; });
    enter("no settings yet", [](UCPScene &s) {
        difftest::AllocationCounter counter;
        s.sets.clear();
        s.blocks += long(counter.Blocks());
    });

    // The packs installed, those with a neighbourhood already, and what was offered before.
    for (const uint32_t options : {2u, 4u, 8u, 0x400u, 0x40eu, 0x20000u, 0xffffffffu}) {
        for (const uint32_t count : {0u, 2u}) {
            const std::string what = "packs " + Hex(options) + " adds " + N(int32_t(count));
            const auto offered = [=](UCPScene &s) {
                visited(s);
                s.options = options;
                s.specificationCount = count;
            };
            enter(what, offered);
            enter(what + ", new", [=](UCPScene &s) {
                offered(s);
                s.PutSet(kVisited, {});
                difftest::AllocationCounter counter;
                s.sets[kVisited].mSet.clear();
                s.blocks += long(counter.Blocks());
            });
            enter(what + ", a university", [=](UCPScene &s) {
                offered(s);
                s.neighborhoodCounts[{nhood_ui::kUniversity, -1}] = 1;
            });
            enter(what + ", a downtown", [=](UCPScene &s) {
                offered(s);
                s.neighborhoodCounts[{nhood_ui::kDowntown, -1}] = 1;
            });
            enter(what + ", a main one", [=](UCPScene &s) {
                offered(s);
                s.neighborhoodCounts[{nhood_ui::kMainNeighborhood, -1}] = 1;
            });
            for (const int pack : {3, 10, 17}) {
                enter(what + ", one of pack " + N(pack), [=](UCPScene &s) {
                    offered(s);
                    s.neighborhoodCounts[{nhood_ui::kTemplate, pack}] = 1;
                });
            }
            for (const int pack : {1, 2, 3, 10, 17}) {
                enter(what + ", offered pack " + N(pack), [=](UCPScene &s) {
                    offered(s);
                    s.PutSet("visitedNeighborhoodsNoNeighborhoodForEP" + N(pack), {kMainPackage});
                });
            }
            enter(what + ", of the older settings", [=](UCPScene &s) {
                offered(s);
                s.PutSet("visitedNeighborhoodsNoCollege", {kMainPackage, "Another"});
                s.PutSet("visitedNeighborhoodsNoDowntown", {kMainPackage});
            });
            enter(what + ", an older college", [=](UCPScene &s) {
                offered(s);
                s.PutSet("visitedNeighborhoodsNoCollege", {kMainPackage});
            });
            enter(what + ", an older game", [=](UCPScene &s) {
                offered(s);
                s.highestOption = 3;
                s.runningProduct = 2;
            });
            for (const uint32_t installed : {1u, 3u, 10u}) {
                enter(what + ", just installed " + N(int32_t(installed)), [=](UCPScene &s) {
                    offered(s);
                    s.numbers["neighborhoodEPJustInstalled"] = installed;
                });
            }
        }
    }
}

// ---- The settings' sets ---------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodUCP_VisitedSets, 0x74a731)
{
    UCPStands stands;
    const auto run = [&](const std::string &what, uint32_t rva, const void *ours, const char *setting, const char *name,
                         uint32_t add) {
        Both<UCPScene>(ctx, what, [&](UCPScene &s) {
            s.Make();
            s.PutSet("one", {"a", "b", "a name longer than sixteen"});
            s.PutSet("empty", {});
            using Fn = bool(__cdecl *)(const char *, const char *, uint32_t);
            const Fn call = s.side == 0 ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(const_cast<void *>(ours));
            bool result = false;
            s.Counted([&] { result = call(setting, name, add); });
            Log("answers " + N(result));
            s.DumpSettings();
        });
    };
    for (const char *setting : {"one", "empty", "none"}) {
        for (const char *name : {"a", "c", "a name longer than sixteen", "another name longer than sixteen", ""}) {
            const std::string what = std::string(setting) + " " + name;
            for (const uint32_t add : {0u, 1u, Al(false), Al(true)})
                run(what + " change " + Hex(add), 0x74a731, Code(&visited_neighborhoods::Change), setting, name, add);
            run(what + " has", 0x74b8b8, Code(&visited_neighborhoods::Has), setting, name, 0);
        }
    }
}

// ---- The dialogs' procedure -------------------------------------------------------------------------------------------

struct DialogScene : PanelScene {
    Dialog *dialog = nullptr;
    static const Entry &DeletingEntry()
    {
        static const Entry kRelease{0x743f73, 0, 2, Code(&D::Release)};
        return kRelease;
    }
    // It has no destructor among its slots: its last release deletes it.
    void Finish(const Entry &release)
    {
        Dump("end");
        while (dialog->mRefCount > 1) Call<uint32_t>(release);
        names.erase(object);
        Log("left " + N(int32_t(Call<uint32_t>(release))));
        ++blocks;
        Log("destroyed: counts " + Counts() + "blocks " + N(int32_t(blocks)));
    }
    DialogScene(difftest::Context &context, int whichSide, bool directRoute) : PanelScene(context, whichSide, directRoute)
    {
        cells.Set(uiworld::kCellWinMgrCache, winMgr.get());
        winMgr.Say(Slot(&cIGZWinMgr::SendInputEvent), "SendInputEvent", "xpx");
    }
    void Make()
    {
        const auto create = side == 0 ? ctx.Original<Dialog *(__cdecl *)()>(0x742995) : &Dialog::Create;
        Adopt(Created(create), "dialog", {});
        dialog = static_cast<Dialog *>(object);
    }
    void DumpFields(const std::string &at) override { Log(at + "count " + N(int32_t(dialog->mRefCount))); }
};

DIFF_TEST(GenericDialogWinProc, 0x742995)
{
    PanelStands stands;
    const Entry kDoWinProcMessage{0x742bea, 0, 3, Code(&D::DoWinProcMessage)};
    const Entry kRelease = DialogScene::DeletingEntry();
    Both<DialogScene>(ctx, "life", [&](DialogScene &s) {
        s.Make();
        s.DumpTables({{0, Dialog::kOriginalVTable}});
        for (int i = 0; i < 3; ++i) Log("counts " + N(cc_test::CallSlot<int32_t>(s.object, 1)));
        for (int i = 0; i < 2; ++i) Log("left " + N(int32_t(s.Call<uint32_t>(kRelease))));
        Log("handles " + N(cc_test::CallSlot<bool>(s.object, 4, nullptr, 0u, 0u, 0u, 0u)));
    });
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, 0xdeadbeefu}) {
        Both<DialogScene>(ctx, "iid " + Hex(iid), [&](DialogScene &s) {
            s.Make();
            void *out = &s;
            const bool found = cc_test::CallSlot<bool>(s.object, 0, iid, &out);
            Log("found " + N(found) + (out == &s ? " untouched" : " " + Tag(out)));
        });
    }
    for (const uint32_t id : {3u, 2u, 5u}) {
        for (const uint32_t command : {0x287259f6u, 0x287259f7u}) {
            Both<DialogScene>(ctx, "message " + N(int32_t(id)) + " " + Hex(command), [&](DialogScene &s) {
                s.Make();
                WindowMessage message = Message(id, command, 0x4321, 7);
                s.CallBool("message", kDoWinProcMessage, s.window.get(), &message);
            });
        }
    }
}

} // namespace nhood_panel_test
