#pragma once
// The scene of the tests of cTSWinProcLotInfoDialog (lane 261225zl; tests/ui_winproc_lot_info_dialog*.cpp): a neighbourhood
// of lots and families that remember what the dialog changes, the ten pages of its script with their controls, and
// stand-ins for the functions of other classes that it calls. tests/ui_sim_dialog_fx.h says how a case runs.
//
// The cone (cTSWinZoomConePyramid) is a real window: the game's on the original's side, ours on ours. The windows about the
// families (cTSWinProcFamilyDetails) and the question about packaging (cTSWinProcPackageChoiceDialog) have their own tests;
// their constructors, stood in on both sides, make small objects that log what they are told.
//
// Narrowings, for all of these tests: getters are not logged, so neither their number nor their order is compared; what the
// game leaves as its memory was (mShowsPrompt, 0x7b293a, and the stopwatch's unused word, 0x1c9030) is set to the same on
// both sides before a case.

#include "ui_nhood_lot_fx.h"

#include "gz/cGZAny.h"
#include "gz/cIGZWinText.h"
#include "hook/hooks.h" // MemberAddress
#include "rz/cRZMessage2Standard.h"
#include "gz/cGZPropertySet.h" // GZServiceString
#include "ts/NeighborQueries.h"
#include "ts/cTSBusinessInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSSimulator.h"
#include "ui/ElideText.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIWinHandler.h"
#include "ui/cTSWinProcFamilyDetails.h"
#include "ui/cTSWinProcLotDescription.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cTSWinProcLotInfoDialog.h"
#include "ui/cTSWinProcPackageChoiceDialog.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"
#include "ui/cTSWinProcTutorialProgressDialog.h"
#include "ui/cTSWinSceneGraph.h"
#include "ui/cTSWinZoomConePyramid.h"

#include <algorithm>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace lotinfo {

using namespace nhoodlot;
using Dialog = cTSWinProcLotInfoDialog;
using A = cTSWinProcLotInfoDialogAdapters;

inline const Entry kDeletingDestructor{0x7b2ba8, 0, 5, Code(&A::DeletingDestructor)};
inline const Entry kOnGenMessage5{0x7b87e1, 0, 6, Code(&A::OnGenMessage5)};
inline const Entry kOnGenMessage6{0x7b8c66, 0, 7, Code(&A::OnGenMessage6)};
inline const Entry kOnCommandId{0x7b6728, 0, 26, Code(&A::OnCommandId)};
inline const Entry kShow{0x7b7b27, 0xc, 4, Code(&A::Show)};
inline const Entry kClose{0x7b6484, 0xc, 5, Code(&A::Close)};
inline const Entry kRefresh{0x7b6f59, 0xc, 6, Code(&A::Refresh)};

constexpr uint32_t kCellPersist = 0x10faf6c, kCellSceneSystem = 0x10cc458, kCellControlManager = 0x10f51b0,
                   kCellServiceManager = 0x10cc2a0;
constexpr uint32_t kLot = 5, kFirstApartmentLot = 21, kAwayLot = 40;
constexpr uint32_t kAway = 0x77; // a lot of another neighbourhood

inline std::string F(float value) { return Hex(FloatWord(value)); }

// ---- fakes: cIGZWinText, cIGZWinTextEdit, cIGZWinBtn, cIGZWinBitmap, cIGZWinGen --------------------------------------

struct Control : Thing {
    FullWindow window;
    Control(const std::string &name, uint32_t id, int windowSlot) : Thing(name), window(name + ".win", id)
    {
        Answer(windowSlot, [this] { return U(window.get()); });
    }
};
struct TextControl : Control {
    TextControl(const std::string &name, uint32_t id) : Control(name, id, 3)
    {
        Say(4, "SetCaption", "s");
        Say(8, "SetColorRGB", "xx");
        Say(10, "SetTextColor", "x");
        Do(20, 1, [id](const uint32_t *a) {
            *reinterpret_cast<uint32_t *>(a[0]) = 0xf0000000 + id;
            return Al(true);
        });
    }
};
struct EditControl : Control {
    std::string text;
    EditControl(const std::string &name, uint32_t id) : Control(name, id, 5), text("prompt of " + name)
    {
        Say(28, "ScrollToTop");
        // Counted: the copy is the dialog's.
        On(47, 1, [this](void *, const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar(text.c_str());
            return 1u;
        });
        Answer(48, [this] { return U(text.c_str()); });
        Say(50, "SetText", "sb");
        Say(82, "SetFlagBits", "x");
    }
};
struct ButtonControl : Control {
    ButtonControl(const std::string &name, uint32_t id) : Control(name, id, 3)
    {
        Say(6, "SetOn");
        Say(7, "SetOff");
        Say(22, "SetColorRGB", "xx");
        Say(49, "SetCaption", "s");
    }
};
struct BitmapControl : Control {
    BitmapControl(const std::string &name, uint32_t id) : Control(name, id, 3) { Say(4, "SetImage", "p"); }
};
struct GenControl : Control {
    GenControl(const std::string &name, uint32_t id) : Control(name, id, 3) { Say(7, "SetWinProc", "p"); }
};

// ---- fakes: cITSLotInfo and its cITSBaseLotInfo, cITSFamily -----------------------------------------------------------

struct LotThing : Thing {
    Thing base; // fakes: cITSBaseLotInfo
    int32_t number, building = 0, owner = 0;
    uint32_t type = nhood_ui::kHomeLot;
    int32_t bounds[4] = {12, 30, 16, 35};
    int32_t homes = 0; // how many apartments there are
    std::vector<int32_t> tenants;
    bool hasFlag = false;
    cRZString fileName, shortName, fullName, description;

    LotThing(const std::string &name, int32_t lotNumber) : Thing(name), base(name + ".base"), number(lotNumber)
    {
        fileName.FromChar(("path of " + name + ", a long one").c_str());
        shortName.FromChar(("short name of " + name).c_str());
        fullName.FromChar(("full name of " + name).c_str());
        Answer(4, [this] { return U(base.get()); });
        Answer(8, [this] { return U(&fileName); });
        Do(12, 1, [this](const uint32_t *a) {
            std::copy_n(bounds, 4, reinterpret_cast<int32_t *>(a[0]));
            return 1u;
        });
        Answer(18, [this] { return U32(number); });
        Answer(19, [this] { return U(static_cast<cIGZString *>(&shortName)); });
        Answer(20, [this] { return U(static_cast<cIGZString *>(&fullName)); });
        Answer(32, [this] { return type; });
        Answer(33, [this] { return U32(owner); });
        Answer(36, [this] { return U32(building); });
        Do(40, 1, [this](const uint32_t *a) {
            Log(obj.label + ".RemoveConnectionByFirst(" + Hex(a[0]) + ")");
            std::erase(tenants, int32_t(a[0]));
            return Al(true);
        });
        Answer(42, [this] { return U32(int32_t(tenants.size())); });
        Do(43, 1, [this](const uint32_t *a) { return a[0] < tenants.size() ? U32(tenants[a[0]]) : 0u; });
        Answer(47, [this] { return 0x4400u | (uint32_t(homes) & 0xff); });
        Answer(49, [] { return 1900u; });
        Answer(51, [] { return 1100u; });
        base.Answer(8, [this] { return type; });
        base.Do(20, 1, [this](const uint32_t *a) {
            description.FromChar(Text(a[0]));
            Log(obj.label + ".SetDescription('" + Text(a[0]) + "')");
            return 1u;
        });
        base.Answer(21, [this] { return U(static_cast<cIGZString *>(&description)); });
        base.Do(24, 1, [this](const uint32_t *a) { return Al(hasFlag && a[0] == 0x40); });
    }
    static uint32_t U32(int32_t value) { return static_cast<uint32_t>(value); }
};

struct FamilyThing : Thing {
    uint32_t id, homeLot, businessLot;
    cRZString name, story;
    FamilyThing(const std::string &label, uint32_t familyId, uint32_t home) : Thing(label), id(familyId), homeLot(home), businessLot(home)
    {
        name.FromChar(("name of " + label + ", not a short one").c_str());
        Answer(37, [this] { return U(&name); });
        Answer(39, [this] { return U(&story); });
        Do(40, 1, [this](const uint32_t *a) {
            story.FromChar(Text(a[0]));
            Log(obj.label + ".SetDescription('" + Text(a[0]) + "')");
            return 1u;
        });
        Answer(41, [this] { return id; });
        Answer(42, [this] { return homeLot; });
        Answer(44, [this] { return businessLot; });
        Do(45, 1, [this](const uint32_t *a) {
            businessLot = a[0];
            Log(obj.label + ".SetBusinessLot(" + Hex(a[0]) + ")");
            return 1u;
        });
        Answer(60, [this] { return id * 1000; });
    }
};

// ---- what the stood-in constructors make -----------------------------------------------------------------------------

struct MadeDetails : cITSWinProcFamilyDetails {
    void *mBlock;
    int mIndex;
    uint32_t mCount = 0;
    MadeDetails(void *block, int index) : mBlock(block), mIndex(index) {}
    std::string Name() const { return "details" + N(mIndex); }
    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (riid != 0x22e85d8e) return false; // cIGZWinProc
        AddRef();
        *ppv = this;
        return true;
    }
    uint32_t AddRef() override { return ++mCount; }
    uint32_t Release() override
    {
        if (--mCount != 0) return mCount;
        Log(Name() + " let go for good");
        {
            difftest::NotCounted notCounted;
            gScene->names.erase(this);
        }
        ::operator delete(mBlock);
        return 0;
    }
    void SetFamily(cITSFamily *family) override { Log(Name() + ".SetFamily(" + Tag(family) + ")"); }
    void SetSelectedMember(uint32_t index) override { Log(Name() + ".SetSelectedMember(" + Hex(index) + ")"); }
    ifaces::cIGZWin *GetWindow() override;
};
struct MadePackageDialog : cITSWinProcPackageChoiceDialog {
    void *mBlock;
    uint32_t mCount = 0;
    explicit MadePackageDialog(void *block) : mBlock(block) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mCount; }
    uint32_t Release() override
    {
        if (--mCount != 0) return mCount;
        Log("package dialog let go for good");
        ::operator delete(mBlock);
        return 0;
    }
    bool LoadDialog() override { return true; }
    uint32_t ShowModal() override;
    void Cancel() override { Log("package dialog.Cancel()"); }
    ifaces::cIGZWin *GetWindow() override;
};
static_assert(sizeof(MadeDetails) + 8 <= cTSWinProcFamilyDetails::kSize);
static_assert(sizeof(MadePackageDialog) + 8 <= cTSWinProcPackageChoiceDialog::kSize);

// What the cases of a test must bring about at least once: words of the original's log, looked for as each case ends.
class Wanted {
public:
    Wanted(difftest::Context &context, std::initializer_list<const char *> words) : ctx(context)
    {
        for (const char *const word : words) seen[word] = 0;
        current = this;
    }
    ~Wanted()
    {
        current = nullptr;
        for (const auto &[word, count] : seen) fuzz::RequireOccurred(ctx, word.c_str(), count);
    }
    static void Look()
    {
        if (current == nullptr) return;
        for (auto &[word, count] : current->seen)
            for (const std::string &line : gLog) count += line.find(word) != std::string::npos;
    }

private:
    difftest::Context &ctx;
    std::map<std::string, uint64_t> seen;
    static inline Wanted *current = nullptr;
};

// ---- the scene -------------------------------------------------------------------------------------------------------

struct InfoScene : LotScene {
    Dialog *d = nullptr;
    // fakes: cITSFamilyManager, cITSNeighborManager, cITSNeighborhoodGroupData, cITSNHoodTerrain, cITSGameStateController,
    // cITSWinProcNeighborhoodUCP, cITSPersistSystem, cITSBusinessInfo, cITSUIServiceManager, cITSUIThumbnailService,
    // cITSUIDialogManager, cITSWinProcNameLotDialog, cIGZBuffer, cIGZWinCtrlMgr, cIGZPropertySetString, cITSNeighbor
    Thing families{"families"}, neighbors{"neighbors"}, groups{"groups"}, terrain{"terrain"}, controller{"controller"},
        panel{"panel"}, persist{"persist"}, business{"business"}, uiServices{"uiServices"}, thumbnails{"thumbnails"},
        dialogManager{"dialogManager"}, nameDialog{"nameDialog"}, picture{"picture"}, controlManager{"controlManager"},
        settings{"settings"}, neighbor{"neighbor"};
    // fakes: nTSSG::cITSSGSystem, nTSSG::cISceneManager, nGZSceneGraph::cIViewerRefNode, cITSArchiver, cITSArchiveDesc
    Thing sceneSystem{"sceneSystem"}, scenes{"scenes"}, viewer{"viewer"}, archiver{"archiver"}, archive{"archive"};
    Thing otherNeighborhood{"otherNeighborhood"}, otherInfo{"otherInfo"}; // fakes: cITSNeighborhood, cITSNeighborhoodInfo
    FullWindow detailsWindow{"detailsWindow", 0x700}, packageWindow{"packageWindow", 0x701};
    std::map<uint32_t, LotThing *> lots;        // of this neighbourhood
    std::map<uint32_t, FamilyThing *> homes;    // the family of a lot
    std::map<uint32_t, FullWindow *> pages;
    std::map<uint32_t, std::string> captions;   // what the script gave the controls with formats
    std::map<uint32_t, Control *> controlsById; // by the page's number and the control's, for those of several pages
    FamilyThing *ownerFamily = nullptr, *businessFamily = nullptr;
    LotThing *lotElsewhere = nullptr;
    BusinessSummary summary;
    uint32_t panelMode = 3, neighborhoodKind = 0, toolbarMode = 0, closedApartments = 0, packageAnswer = 0, dialogAnswer = 0;
    uint32_t archiveError = 0;
    int32_t related = 0;
    bool hasFamilies = true, hasNeighbors = true, hasPanel = true, hasFile = true, hasBusiness = true, hasThumbnails = true,
         hasPicture = true, isVacation = false, isModal = false, advanced = false, hasNameDialog = true, renames = true,
         accepts = true, hasNeighbor = true, hasDetailsWindow = true;
    float screen[3] = {300.7f, 200.2f, 0.5f};
    int32_t scaleX = 0, scaleY = 0; // what the window manager takes off a point of the screen
    int madeDetails = 0;
    cGZWin *insertedCone = nullptr;
    WindowState mainState;
    cRZString gameTitle;

    InfoScene(difftest::Context &context, int whichSide, bool directRoute) : LotScene(context, whichSide, directRoute)
    {
        for (Thing *t : {&families, &neighbors, &groups, &terrain, &controller, &panel, &persist, &business, &uiServices,
                         &thumbnails, &dialogManager, &nameDialog, &picture, &controlManager, &settings, &neighbor, &sceneSystem,
                         &scenes, &viewer, &archiver, &archive, &otherNeighborhood, &otherInfo,
                         static_cast<Thing *>(&detailsWindow), static_cast<Thing *>(&packageWindow)})
            Know(*t);
        gameTitle.FromChar("game title");
        cells.Set(kCellPersist, persist.get());
        cells.Set(kCellSceneSystem, sceneSystem.get());
        cells.Set(kCellControlManager, controlManager.get());
        cells.Set(kCellServiceManager, uiServices.get());
        services[{0x0ac1887e, 0x4bb0d269}] = &settings;
        SetUpWorld();
        SetUpWindows();
    }

    void SetUpWorld()
    {
        globals.Answer(7, [this] { return U(groups.get()); });
        globals.Answer(9, [this] { return hasFamilies ? U(families.get()) : 0u; });
        globals.Answer(10, [this] { return hasNeighbors ? U(neighbors.get()) : 0u; });
        globals.Answer(11, [this] { return U(terrain.get()); });
        globals.Answer(23, [this] { return U(controller.get()); });
        terrain.obj.table[10] = reinterpret_cast<void *>(&HeightAt);
        controller.Answer(5, [] { return 1u; });
        controller.Answer(6, [this] { return U(info.get()); });
        info.Answer(18, [this] { return neighborhoodKind; });
        info.Answer(31, [this] { return Al(isVacation); });

        neighborhood.Do(23, 5, [this](const uint32_t *a) {
            Log("GetLotValue(" + Hex(a[0]) + "," + N(a[4] & 0xff) + ")");
            Out(a[1], reinterpret_cast<const void *>(uintptr_t(50000 + a[0])));
            return Al(true);
        });
        neighborhood.Do(57, 1, [this](const uint32_t *a) {
            const auto it = lots.find(a[0]);
            return it == lots.end() ? 0u : U(it->second->get());
        });
        neighborhood.Do(63, 2, [this](const uint32_t *a) {
            Log("RenameLot(" + Tag(a[0]) + ",'" + Text(a[1]) + "')");
            return Al(renames);
        });
        neighborhood.Say(66, "DrawArches", "p");
        neighborhood.Say(67, "NoArches");
        groups.Do(15, 1, [this](const uint32_t *a) {
            Log("GetByKey(" + Hex(a[0]) + ")");
            return U(otherNeighborhood.get());
        });
        groups.Do(18, 1, [this](const uint32_t *a) {
            Log("QueryByKey(" + Hex(a[0]) + ")");
            return lotElsewhere == nullptr ? 0u : U(lotElsewhere->get());
        });
        otherNeighborhood.Answer(15, [this] { return U(otherInfo.get()); });

        families.Do(10, 1, [this](const uint32_t *a) {
            const auto it = homes.find(a[0]);
            return it == homes.end() ? 0u : U(it->second->get());
        });
        families.Do(11, 1, [](const uint32_t *) { return 0u; }); // Show of the game asks for Show's family, and forgets it
        families.Do(12, 1, [this](const uint32_t *a) {
            Log("FindFamilyByBusinessLot(" + Hex(a[0]) + ")");
            return businessFamily == nullptr ? 0u : U(businessFamily->get());
        });
        families.Do(23, 2, [this](const uint32_t *a) {
            // A question, which changes nothing; about another family the answer is the opposite.
            const bool isClosed = ((closedApartments >> ((a[1] - kFirstApartmentLot) & 31)) & 1) != 0;
            return isClosed == (a[0] == d->mFamilyId) ? 2u : 0u;
        });
        neighbors.Do(16, 2, [this](const uint32_t *a) {
            Log("GetNeighbor(" + Hex(a[0]) + "," + N(a[1] & 0xff) + ")");
            return hasNeighbor ? U(neighbor.get()) : 0u;
        });
        neighbors.On(27, 3, [this](void *, const uint32_t *a) {
            Log("CollectRelatedIds(" + Tag(a[0]) + "," + N(a[2] & 0xff) + ")");
            auto *const ids = reinterpret_cast<NeighborIdVector *>(a[1]);
            for (int32_t i = 0; i < related; ++i) ids->push_back(uint32_t(i));
            return uint32_t(related);
        });
        neighbor.On(40, 1, [](void *, const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar("a neighbour with a long name");
            return Al(true);
        });

        persist.Do(5, 5, [this](const uint32_t *a) {
            const auto *const key = reinterpret_cast<const uint32_t *>(a[0]);
            Log("GetResource(" + Hex(key[0]) + "," + Hex(key[1]) + "," + Hex(key[2]) + "," + Hex(key[3]) + "," + Hex(a[1]) + "," +
                Hex(a[3]) + "," + Hex(a[4]) + ")");
            if (hasBusiness) business.HandOut(a[2]);
            return Al(hasBusiness);
        });
        persist.Do(11, 1, [](const uint32_t *a) {
            Log(std::string("GetGroupIdForPath('") + Text(a[0]) + "')");
            return 0x7f000001u;
        });
        persist.Do(35, 2, [this](const uint32_t *a) {
            Log("ListKeysOfType(" + Hex(a[1]) + ")");
            return hasFile ? 2u : 0u;
        });
        business.Answer(17, [this] { return U(&summary); });
        for (const int slot : {23, 29}) {
            business.On(slot, 1, [slot](void *, const uint32_t *a) {
                reinterpret_cast<BusinessPersonIdVector *>(a[0])->assign(slot == 23 ? 12 : 5, int16_t(3));
                return 1u;
            });
        }

        toolbar.Answer(23, [this] { return toolbarMode; });
        toolbar.Answer(45, [this] { return U(&gameTitle); });
        toolbar.Do(82, 5, [this](const uint32_t *a) {
            Log(std::string("ShowDialog('") + Text(a[0]) + "','" + Text(a[1]) + "'," + Hex(a[2]) + "," + Hex(a[3]) + "," +
                Hex(a[4]) + ")");
            return dialogAnswer;
        });
        toolbar.Answer(88, [this] { return hasPanel ? U(panel.get()) : 0u; });
        panel.Answer(3, [this] { return panelMode; });
        panel.Say(4, "SetMode", "d");

        uiServices.Answer(4, [this] { return hasThumbnails ? U(thumbnails.get()) : 0u; });
        uiServices.Answer(5, [this] { return U(dialogManager.get()); });
        thumbnails.Do(6, 5, [this](const uint32_t *a) {
            Log("GetFittedFamilyThumbnail(" + Hex(a[0]) + "," + N(int32_t(a[1])) + "," + N(int32_t(a[2])) + "," + Hex(a[3]) + ")");
            if (hasPicture) picture.HandOut(a[4]);
            return Al(hasPicture);
        });
        dialogManager.Answer(12, [this] { return hasNameDialog ? U(nameDialog.get()) : 0u; });
        nameDialog.Say(4, "SetLotName", "s");
        nameDialog.Do(5, 0, [this](const uint32_t *) {
            Log("nameDialog.ShowModal()");
            return Al(accepts);
        });
        nameDialog.On(6, 1, [](void *, const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar("the new name of the lot");
            return 1u;
        });
        controlManager.Do(32, 1, [](const uint32_t *a) { return a[0] ^ 0xff000000; });
        settings.Do(3, 2, [this](const uint32_t *a) {
            advanced = reinterpret_cast<const gz::AnyBoolean *>(a[1])->mValue != 0;
            Log("SetProperty(" + SettingName(a[0]) + "," + N(reinterpret_cast<const gz::AnyBoolean *>(a[1])->mValue) + ")");
            return Al(true);
        });
        settings.Do(9, 2, [this](const uint32_t *a) {
            if (SettingName(a[0]) != "lotInfoAdvancedMode") Log("another setting: " + SettingName(a[0]));
            reinterpret_cast<gz::AnyBoolean *>(a[1])->mValue = advanced;
            return Al(true);
        });

        sceneSystem.Answer(33, [this] { return U(scenes.get()); });
        scenes.Answer(18, [this] { return U(viewer.get()); });
        viewer.PutPastTheEnd(142, reinterpret_cast<void *>(&WorldToScreen));

        // What the game asks its COM registry for. A message is a real one, on the dialog's account.
        com.On(3, 3, [this](void *, const uint32_t *a) {
            if (a[0] == 0x46df45e7) {
                auto *const message = new cRZMessage2Standard;
                message->AddRef();
                const bool found = message->QueryInterface(a[1], static_cast<void **>(reinterpret_cast<void *>(a[2])));
                message->Release();
                return Al(found);
            }
            Thing *const made = a[0] == 0x71a37d3c ? &archive : &archiver;
            Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            made->HandOut(a[2]);
            return Al(true);
        });
        archiver.Do(3, 2, [this](const uint32_t *a) {
            Log("Archive(" + Tag(a[0]) + "," + Tag(a[1]) + ")");
            return archiveError;
        });
        archive.On(3, 2, [](void *, const uint32_t *a) {
            Log("archive.GetString(" + Hex(a[0]) + ")");
            reinterpret_cast<cIGZString *>(a[1])->FromChar("C:\\a directory\\of packages\\a lot.Sims2Pack");
            return Al(true);
        });
    }
    static std::string SettingName(uint32_t key) { return reinterpret_cast<const ::GZServiceString *>(uintptr_t(key))->c_str(); }

    void SetUpWindows()
    {
        window.parent = &mainWindow;
        for (WindowThing *const each : {static_cast<WindowThing *>(&window), static_cast<WindowThing *>(&mainWindow)}) {
            each->Answer(6, [this] { return U(winMgr.get()); });
            each->Say(21, "DestroyWindow", "p");
            each->Say(28, "BringToFront");
        }
        mainWindow.Answer(10, [this] { return U(mainWindow.get()); });
        winMgr.Do(18, 1, [](const uint32_t *) { return Al(true); }); // a window registers itself
        winMgr.Do(19, 1, [](const uint32_t *) { return Al(true); });
        winMgr.Do(20, 1, [](const uint32_t *) { return 1u; });
        winMgr.Answer(25, [] { return 0u; });
        winMgr.Answer(37, [] { return 0u; });
        winMgr.Answer(39, [] { return 0u; });
        winMgr.Answer(43, [this] { return Al(isModal); });
        winMgr.Do(49, 2, [this](const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) -= scaleX;
            *reinterpret_cast<int32_t *>(a[1]) -= scaleY;
            return 1u;
        });
        // As cGZWin::InsertChild and cGZWinMgrBase::DestroyWindow do for the cone: the parent has it, active, until it is
        // destroyed. Counted: what it lets go of is its own.
        mainWindow.On(19, 1, [this](void *, const uint32_t *a) {
            insertedCone = reinterpret_cast<cGZWin *>(a[0]);
            {
                difftest::NotCounted notCounted;
                names[insertedCone] = "cone";
            }
            Log("mainWindow.InsertChild(cone)");
            insertedCone->AddRef();
            insertedCone->mParent = mainWindow.As<ifaces::cIGZWin>();
            insertedCone->mFlags |= kActivated;
            return Al(true);
        });
        mainWindow.Say(36, "MoveChildNextTo", "ppb");
        AddWindowSlots(mainWindow, mainState);
        mainWindow.Answer(114, [] { return 0u; }); // the cone asks its parent for a buffer
        winMgr.On(21, 1, [this](void *, const uint32_t *a) {
            Log("winMgr.DestroyWindow(" + Tag(a[0]) + ")");
            DestroyInsertedCone(a[0]);
            return Al(true);
        });
        // The pages of the script, and their controls.
        for (const uint32_t page : {0xa000u, 0xb000u, 0xc000u, 0xd000u, 0xe000u, 0xf000u, 0xa0000u, 0xb0000u, 0xc0000u, 0xd0000u}) {
            FullWindow &made = New<FullWindow>("page" + Hex(page), page);
            const int32_t size = int32_t(page >> 12);
            made.area = {0, 0, 200 + size, 100 + size};
            window.children[page] = &made;
            pages[page] = &made;
        }
    }
    static constexpr uint32_t kActivated = 0x4000;
    void DestroyInsertedCone(uint32_t window)
    {
        if (insertedCone == nullptr || U(insertedCone) != window) return;
        cGZWin *const cone = insertedCone;
        insertedCone = nullptr;
        cone->mParent = nullptr;
        cone->Teardown();
        cone->Release();
    }

    // Gives the pages all their controls but for those in `missing`. `where` is where they are found: 1 among the page's own
    // children, 2 anywhere below.
    void FillPages(int where = 3, const std::set<uint32_t> &missing = {})
    {
        const auto put = [&](uint32_t page, uint32_t id, uint32_t iid, Thing &thing, WindowThing &itsWindow) {
            if (missing.count(id) != 0) return;
            if ((where & 1) != 0) pages[page]->directParts[{id, iid}] = &thing;
            if ((where & 2) != 0) pages[page]->parts[{id, iid}] = &thing;
            window.parts[{id, iid}] = &thing;
            itsWindow.parent = pages[page];
        };
        const auto control = [&]<class T>(uint32_t page, uint32_t id, uint32_t iid, const std::string &kind) {
            T &made = New<T>(kind + Hex(id) + " of " + Hex(page), id);
            Know(made.window);
            made.window.area = {3, 4, 3 + int32_t(id & 0x3f) + 20, 4 + 18};
            controlsById[id] = &made;
            put(page, id, iid, made, made.window);
        };
        const auto text = [&](uint32_t page, uint32_t id) { control.operator()<TextControl>(page, id, cIGZWinText::kIID, "text"); };
        const auto edit = [&](uint32_t page, uint32_t id) { control.operator()<EditControl>(page, id, cIGZWinTextEdit::kIID, "edit"); };
        const auto button = [&](uint32_t page, uint32_t id) { control.operator()<ButtonControl>(page, id, cIGZWinBtn::kIID, "button"); };
        const auto bitmap = [&](uint32_t page, uint32_t id) { control.operator()<BitmapControl>(page, id, cIGZWinBitmap::kIID, "bitmap"); };
        const auto gen = [&](uint32_t page, uint32_t id) { control.operator()<GenControl>(page, id, cIGZWinGen::kIID, "gen"); };
        const auto label = [&](uint32_t page, uint32_t id) {
            FullWindow &made = New<FullWindow>("window" + Hex(id) + " of " + Hex(page), id);
            made.area = {11, 12, 70 + int32_t(page >> 12), 80};
            if (missing.count(id) == 0) pages[page]->children[id] = &made;
            put(page, id, ::cIGZWin::kIid, made, made);
        };
        for (const uint32_t page : {0xa000u, 0xb000u, 0xc000u}) {
            label(page, page + 1);
            text(page, page + 6);
            text(page, page + 7);
            label(page, page + 8);
        }
        button(0xa000, 0xa004);
        bitmap(0xa000, 0xa005);
        edit(0xa000, 0xa009);
        edit(0xa000, 0xa00b);
        button(0xb000, 0xb004);
        bitmap(0xb000, 0xb005);
        button(0xc000, 0xc004);
        button(0xc000, 0xc005);
        edit(0xc000, 0xc009);
        gen(0xc000, 0xc100);
        for (const uint32_t page : {0xd000u, 0xc0000u}) {
            label(page, page + 1);
            label(page, page + 2);
            text(page, page + 3);
            label(page, page + 4);
            edit(page, page + 8);
        }
        label(0xc0000, 0xc0009);
        for (const uint32_t page : {0xe000u, 0xf000u, 0xb0000u, 0xa0000u}) label(page, 0xe001);
        for (const uint32_t page : {0xb0000u, 0xf000u, 0xe000u}) edit(page, 0xe004);
        text(0xe000, 0xe003);
        text(0xf000, 0xe003);
        text(0xb0000, 0xb0003);
        text(0xa0000, 0xa0003);
        edit(0xa0000, 0xa0004);
        label(0xd0000, 0xd0001);
        button(0xd0000, 0xd0004);
        text(0xd0000, 0xd0007);
        label(0xd0000, 0xd0008);
        for (uint32_t row = 0; row < 4; ++row) {
            gen(0xd0000, 0xd0100 + row * 0x100);
            button(0xd0000, 0xd0120 + row * 0x100);
            text(0xd0000, 0xd0121 + row * 0x100);
            button(0xd0000, 0xd0122 + row * 0x100);
        }
        gen(0xd0000, 0xd0500); // a row more than the dialog has: nothing touches it
        for (const auto &[id, format] : {std::pair{0xf009u, "owned by %s, who has it"}, {0xf00au, "rank %s"}, {0xf00bu, "%s pairs"},
                                         {0xf00cu, "%s records"}, {0xa0009u, "home of %s, on vacation"}})
            if (missing.count(id) == 0) captions[id] = format;
    }

    LotThing &AddLot(uint32_t number, uint32_t type, const std::string &name = "lot")
    {
        LotThing &lot = New<LotThing>(name + N(int32_t(number)), int32_t(number));
        Know(lot.base);
        lot.type = type;
        lots[number] = &lot;
        return lot;
    }
    FamilyThing &AddFamily(uint32_t id, uint32_t lot)
    {
        FamilyThing &family = New<FamilyThing>("family" + N(int32_t(id)), id, lot);
        homes[lot] = &family;
        return family;
    }
    // An apartment building with `tenants` families in apartments 21 and on, of `apartments`.
    LotThing &AddBuilding(int tenants, int apartments)
    {
        LotThing &building = AddLot(kLot, nhood_ui::kApartmentBuilding, "building");
        building.homes = apartments;
        for (int i = 0; i < tenants; ++i) {
            const uint32_t number = kFirstApartmentLot + uint32_t(i);
            building.tenants.push_back(int32_t(number));
            AddLot(number, nhood_ui::kApartment, "apartment").building = int32_t(kLot);
            AddFamily(uint32_t(i) + 1, number);
        }
        return building;
    }

    void Make(bool showsPrompt = false)
    {
        Build(Dialog::kSize, 0x7b288a, cTSWinProcLotInfoDialog_Constructor, "dialog", {0xc, 0x10, 0x14});
        d = static_cast<Dialog *>(static_cast<cRZWinProc4 *>(object));
        d->mShowsPrompt = showsPrompt;
        d->mSinceClick.mUnused = 0;
        d->AddRef(); // the test's: a cone lets go of the dialog when it is destroyed
    }
    // With its window, as when the script has been loaded.
    void MakeLoaded()
    {
        Make();
        WindowMessage created{};
        Call<bool>(kOnGenMessage5, window.As<ifaces::cIGZWin>(), &created);
        gLog.clear();
    }
    void ShowLot(uint32_t lot = kLot, uint32_t familyId = 0, uint32_t mode = 0)
    {
        Log("show begins");
        const uint32_t result = Call<uint32_t>(kShow, lot, familyId, mode);
        Log("show = " + Hex(mode == 1 || mode == 2 ? result : result & 0xff));
    }
    // What the dialog has when it shows a lot, without the calls that showing it takes.
    void Hold(LotThing *lot, FamilyThing *family = nullptr)
    {
        d->mLot = lot == nullptr ? nullptr : lot->As<cITSLotInfo>();
        d->mLotNumber = lot == nullptr ? 0 : uint32_t(lot->number);
        d->mFamilies[0] = family == nullptr ? nullptr : family->As<cITSFamily>();
        windowShown.isShown = true;
    }

    // The cone's parent lets go of it before the dialog does.
    void Finish(const Entry &deletingDestructor)
    {
        Dump("end");
        if (side == 0) Wanted::Look();
        {
            difftest::AllocationCounter counter;
            DestroyInsertedCone(U(insertedCone));
            blocks += long(counter.Blocks());
        }
        LotScene::Finish(deletingDestructor);
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    std::string Running() override { return Fields(); }
    std::string Fields() const
    {
        std::string line = "lot " + Tag(d->mLot.Get()) + " families";
        for (const auto &family : d->mFamilies) line += " " + Tag(family.Get());
        line += " selected " + N(d->mSelected) + " mode " + N(int32_t(d->mMode)) + " family " + Hex(d->mFamilyId) + " number " +
                Hex(d->mLotNumber) + " relations " + N(d->mShowsRelations) + " prompt " + N(d->mShowsPrompt) + " from building " +
                N(d->mFromBuilding) + " panel " + N(d->mPanelMode);
        return line;
    }
    void DumpFields(const std::string &at) override
    {
        Log(at + Fields());
        std::string line = "window " + Tag(d->GetWindow()) + " details";
        for (const auto &details : d->mDetails) line += " " + Tag(details.Get());
        line += d->mPackageDialog ? " package dialog" : "";
        line += " running " + N(d->mSinceClick.IsRunning()) + " stopwatch " + N(d->mSinceClick.mMode);
        Log(at + line);
        Log(at + "prompts '" + d->mStoryPrompt.ToChar() + "' '" + d->mDormitoryStoryPrompt.ToChar() + "' '" +
            d->mDescriptionPrompt.ToChar() + "' '" + d->mEmptyLotPrompt.ToChar() + "'");
        const std::map<uint32_t, cRZString> formats(d->mFormats.begin(), d->mFormats.end());
        for (const auto &[id, format] : formats) Log(at + "format " + Hex(id) + " '" + format.ToChar() + "'");
        if (d->mCone) {
            const auto *const cone = static_cast<const cTSWinZoomConePyramid *>(d->mCone.Get());
            Log(at + "cone " + F(cone->mApexX) + "," + F(cone->mApexY) + " to " + F(cone->mRectLeft) + "," + F(cone->mRectTop) + "," +
                F(cone->mRectRight) + "," + F(cone->mRectBottom) + " radius " + F(cone->mCornerRadius) + " color " +
                Hex(cone->mTag) + " flags " + Hex(cone->mFlags) + " hooks " + N(int32_t(cone->mMessageHooks.size())) + " parent " +
                Tag(cone->mParent) + " area " + N(cone->mArea[0]) + "," + N(cone->mArea[1]) + "," + N(cone->mArea[2]) + "," +
                N(cone->mArea[3]));
        }
        if (centerIsSet) Log(at + "center " + F(d->mLotCenter[0]) + "," + F(d->mLotCenter[1]) + "," + F(d->mLotCenter[2]));
    }
    bool centerIsSet = false; // the constructor does not

    static float __fastcall HeightAt(void *, void *, int32_t x, int32_t y)
    {
        Log("GetHeightAt(" + N(x) + "," + N(y) + ")");
        return float(x) * 1.25f + float(y);
    }
    static float *__fastcall WorldToScreen(void *, void *, float *out, const float *point, uint32_t index);
};
inline InfoScene &Now() { return static_cast<InfoScene &>(*gScene); }

inline float *__fastcall InfoScene::WorldToScreen(void *, void *, float *out, const float *point, uint32_t index)
{
    Log("WorldToScreen(" + F(point[0]) + "," + F(point[1]) + "," + F(point[2]) + "," + Hex(index) + ")");
    std::copy_n(Now().screen, 3, out);
    return out;
}
inline ifaces::cIGZWin *MadeDetails::GetWindow()
{
    return Now().hasDetailsWindow ? Now().detailsWindow.As<ifaces::cIGZWin>() : nullptr;
}
inline ifaces::cIGZWin *MadePackageDialog::GetWindow() { return Now().packageWindow.As<ifaces::cIGZWin>(); }
inline uint32_t MadePackageDialog::ShowModal()
{
    Log("package dialog.ShowModal()");
    return Now().packageAnswer;
}

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline void *__fastcall StandDetails(void *memory)
{
    auto *const made = ::new (static_cast<char *>(memory) + 8) MadeDetails(memory, Now().madeDetails++);
    difftest::NotCounted notCounted;
    Now().names[made] = made->Name();
    return memory;
}
inline void *__fastcall StandPackageDialog(void *memory, void *, uint32_t load)
{
    ::new (static_cast<char *>(memory) + 8) MadePackageDialog(memory);
    Log("package dialog made(" + N(load & 0xff) + ")");
    return memory;
}
inline void __cdecl StandElide(cRZString *text, uint32_t font, int32_t width, int32_t height, bool wraps)
{
    Log(std::string("ElideText('") + text->ToChar() + "'," + Hex(font) + "," + N(width) + "x" + N(height) + "," + N(wraps) + ")");
    text->FromChar("elided");
}
// One string for all the answers, as the game's.
inline cRZString *__cdecl StandMoney(int32_t amount)
{
    difftest::NotCounted notCounted;
    static cRZString money;
    money.FromChar(("$" + N(amount)).c_str());
    return &money;
}
inline cRZString *__cdecl StandInteger(int32_t value)
{
    difftest::NotCounted notCounted;
    static cRZString text;
    text.FromChar(("n" + N(value)).c_str());
    return &text;
}
inline PersistKey __cdecl StandBusinessKey(ifaces::cITSLotInfo *lot)
{
    Log("MakeBusinessInfoKey(" + Tag(lot) + ")");
    return PersistKey{{0x11, 0x22, 0x33, 0x44}};
}
inline cITSFamily *__cdecl StandFamilyOfNeighbor(uint32_t neighborId)
{
    Log("FamilyOfNeighbor(" + Hex(neighborId) + ")");
    return Now().ownerFamily == nullptr ? nullptr : Now().ownerFamily->As<cITSFamily>();
}
inline bool __cdecl StandSetCaption(ifaces::cIGZWin *window, uint32_t id, const cIGZString *caption)
{
    Log("SetChildCaption(" + Tag(window) + "," + Hex(id) + ",'" + caption->ToChar() + "')");
    return true;
}
inline bool __cdecl StandGetCaption(ifaces::cIGZWin *window, uint32_t id, cIGZString *caption)
{
    Log("GetChildCaption(" + Tag(window) + "," + Hex(id) + ")");
    const auto it = Now().captions.find(id);
    if (it == Now().captions.end()) return false;
    caption->FromChar(it->second.c_str());
    return true;
}
inline void *__fastcall StandWaitBegins(void *self, void *)
{
    Log("wait cursor");
    return self;
}
inline void __fastcall StandWaitEnds(void *, void *) { Log("no wait cursor"); }

// A text that says where it is from, with places for what the dialog puts into it.
inline void ChooseTextFormat(uint32_t table, uint32_t entry)
{
    difftest::NotCounted notCounted;
    switch ((table & 0xffff) << 16 | (entry & 0xffff)) {
    case 0xdf0001:
    case 0x86003a:
    case 0xd20008: gTextFormat = "text %s and %s, "; break;
    case 0xdf0002: gTextFormat = "text %d, "; break;
    case 0xd20007:
    case 0xd2001d: gTextFormat = "text %s, "; break;
    default: gTextFormat = "text "; break;
    }
}

inline cTSString *__fastcall StandText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t type)
{
    ChooseTextFormat(table, entry);
    return StandTableText(self, nullptr, table, entry, group, type);
}

struct InfoStands : LotStands {
    shape::StandIn formats{0x1d0e90,
                           static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                           &StandText};
    shape::StandIn childEnabled{0x9351fd, &FindChildAndSetEnabled, &StandFindChildAndSetEnabled};
    shape::StandIn details{0x7b2816, const_cast<uint8_t *>(&cTSWinProcFamilyDetails_Constructor), &StandDetails};
    shape::StandIn package{0x7d87cb, const_cast<uint8_t *>(&cTSWinProcPackageChoiceDialog_Constructor), &StandPackageDialog};
    shape::StandIn elide{0x74190e, &ui_text::ElideText, &StandElide};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
    shape::StandIn integer{0x743d7e, &FormatIntegerLocalized, &StandInteger};
    shape::StandIn businessKey{0x54c9e0, &MakeBusinessInfoKey, &StandBusinessKey};
    shape::StandIn familyOf{0x54a5e0, &FamilyOfNeighbor, &StandFamilyOfNeighbor};
    shape::StandIn setCaption{0x935247, &ui_text::SetChildCaption, &StandSetCaption};
    shape::StandIn getCaption{0x935140, &nhood_preview::GetChildCaption, &StandGetCaption};
    shape::CodePatch waitImage{0x741842u, Code(&StandWaitBegins)}, noWaitImage{0x7418a8u, Code(&StandWaitEnds)};
    shape::CodePatch waitOurs{const_cast<uint8_t *>(&cTSUIWaitCursor_Constructor), Code(&StandWaitBegins)},
        noWaitOurs{const_cast<uint8_t *>(&cTSUIWaitCursor_Destructor), Code(&StandWaitEnds)};
};

// ---- random cases ----------------------------------------------------------------------------------------------------

inline bool OneIn(std::mt19937 &rng, uint32_t n) { return rng() % n == 0; }

// The controls that a page does without; none in half of the cases.
inline std::set<uint32_t> SomeMissing(std::mt19937 &rng)
{
    std::set<uint32_t> missing;
    if (rng() % 2 == 0) return missing;
    for (const uint32_t id :
         {0xa001u,  0xa004u,  0xa005u,  0xa006u,  0xa007u,  0xa008u,  0xa009u,  0xa00bu,  0xb001u,  0xb004u,  0xb005u,  0xb006u,
          0xb007u,  0xb008u,  0xc001u,  0xc004u,  0xc005u,  0xc006u,  0xc007u,  0xc008u,  0xc009u,  0xc100u,  0xd001u,  0xd002u,
          0xd003u,  0xd004u,  0xd008u,  0xe001u,  0xe003u,  0xe004u,  0xf009u,  0xf00au,  0xf00bu,  0xf00cu,  0xb0003u, 0xa0003u,
          0xa0004u, 0xa0009u, 0xc0001u, 0xc0002u, 0xc0003u, 0xc0004u, 0xc0008u, 0xc0009u, 0xd0001u, 0xd0004u, 0xd0007u, 0xd0008u,
          0xd0100u, 0xd0120u, 0xd0121u, 0xd0122u, 0xd0200u, 0xd0220u, 0xd0221u, 0xd0222u, 0xd0300u, 0xd0320u, 0xd0321u, 0xd0322u}) {
        if (OneIn(rng, 8)) missing.insert(id);
    }
    return missing;
}
inline void FillSome(InfoScene &s, std::mt19937 &rng)
{
    const int where = std::array{3, 3, 3, 1, 2}[rng() % 5];
    s.FillPages(where, SomeMissing(rng));
}
// The answers of the world about the dialog.
inline void MixWorld(InfoScene &s, std::mt19937 &rng)
{
    s.hasFile = !OneIn(rng, 3);
    s.related = int32_t(rng() % 3);
    s.hasThumbnails = !OneIn(rng, 6);
    s.hasPicture = !OneIn(rng, 5);
    s.hasBusiness = !OneIn(rng, 4);
    s.hasNeighbor = !OneIn(rng, 4);
    s.neighborhoodKind = rng() % 4;
    s.isVacation = OneIn(rng, 3);
    s.toolbarMode = std::array{0u, 1u, 2u, 3u, 4u, 9u, 9u}[rng() % 7]; // 9: picking a trip
    s.panelMode = rng() % 6;
    s.hasPanel = !OneIn(rng, 6);
    s.isModal = OneIn(rng, 4);
    s.advanced = OneIn(rng, 3);
    s.closedApartments = rng() % 16;
    s.hasDetailsWindow = !OneIn(rng, 4);
    s.summary.mRank = int32_t(rng() % 11);
    s.modalAnswer = rng();
}
inline void MixLot(LotThing &lot, std::mt19937 &rng)
{
    lot.owner = OneIn(rng, 2) ? 0 : int32_t(rng() % 90 + 1);
    lot.hasFlag = OneIn(rng, 4);
    lot.building = int32_t(rng() % 50);
    for (int32_t &bound : lot.bounds) bound = int32_t(rng() % 128);
    if (OneIn(rng, 2)) lot.description.FromChar("what is said of the lot, at some length");
}
inline void MixFamily(FamilyThing &family, std::mt19937 &rng)
{
    if (OneIn(rng, 3)) family.businessLot = kAwayLot;
    if (OneIn(rng, 2)) family.story.FromChar("the story of the family, at some length");
}

} // namespace lotinfo
