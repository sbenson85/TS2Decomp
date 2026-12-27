#pragma once
// The world of cTSUserToolNeighborhoodMoveIn's differential tests (lane 261226d): the neighbourhood with its lots and
// families, the view the tool works in, and its callout, its picture of the family and its dialogs, on top of
// tests/ui_nhood_dialogs_fx.h. tests/ui_sim_dialog_fx.h says how a case runs and what is compared.
//
// Used by tests/ui_user_tool_neighborhood_move_in.cpp and tests/ui_user_tool_neighborhood_move_in_mouse.cpp.
//
// The tool is made by each side's constructor. Its vtable is then a copy in which the parts of cTSNHoodUserToolBase that
// pick and outline lots (slots 23, 24 and 34 to 37; tests/ts_nhood_user_tool_base.cpp) are recording fakes, so a case
// says which lot is under the mouse. Everything else virtual is the side's own.
#include "ui_nhood_lot_fx.h"

#include "app/AppInit.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZCursor.h"
#include "hook/hooks.h" // MemberAddress
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSWeatherInfo.h"
#include "rz/cRZStopwatch.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cITSSGSystem.h"
#include "sg/cSceneManager.h"
#include "ts/NeighborQueries.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cITSWinProcNeighborhoodUCP.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUserToolNeighborhoodMoveIn.h"
#include "ui/cTSWinCalloutBox.h"
#include "ui/cTSWinPictureDialog.h"
#include "ui/cTSWinProcLotInfoDialog.h"
#include "ui/cTSWinProcModalProgressDialog.h"
#include "ui/cTSWinSceneGraph.h"

#include <map>
#include <string>
#include <vector>

namespace move_in_test {

using namespace nhoodfx;
using nhoodlot::FullWindow;
using nhoodlot::MessageText;
using Tool = cTSUserToolNeighborhoodMoveIn;
using ToolAdapters = cTSUserToolNeighborhoodMoveInAdapters;
using Choice = cITSWinProcMergeMoveInChoiceDialog;

constexpr uint32_t kCellUIServiceManager = 0x10cc2a0, kCellGameState = 0x10cc2a8, kCellWinMgr = 0x10cc2e4,
                   kCellSGSystem = 0x10cc458;
constexpr uint32_t kFamilyInHand = 7;
constexpr int32_t kLot = 21, kHome = 34, kOtherLot = 99;
constexpr uint32_t kBufferIid = 0x20732180;

// The slot of an interface's member.
template <class M> int SlotOf(M member)
{
    uint32_t offset = 0;
    if (!shape::VcallThunkOffset(shape::MemberCodeWord(member), &offset)) std::abort();
    return static_cast<int>(offset / 4);
}

inline const void *VTableOf(const void *object)
{
    const void *table;
    std::memcpy(&table, object, sizeof table);
    return table;
}

// ---- Lots and families ----------------------------------------------------------------------------------------------

// fakes: cITSLotInfo, cITSBaseLotInfo, cITSWeatherInfo
struct LotThing : Thing {
    Thing base, weather;
    uint32_t type = 0, season = 2, low = 100, high = 250;
    int32_t owner = 0; // the neighbour who owns it as a second home
    int8_t apartments = 0;
    bool isClosed = false, hasWeather = true;
    std::vector<int32_t> rented; // of a building, the apartments
    int32_t bounds[4] = {2, 3, 5, 9};
    cRZString name, baseName;

    explicit LotThing(const std::string &label) : Thing(label), base(label + ".base"), weather(label + ".weather")
    {
        name.FromChar((label + "'s file").c_str());
        baseName.FromChar((label + "'s own rather long name").c_str());
        Answer(SlotOf(&cITSLotInfo::GetBaseLotInfo), [this] { return U(base.get()); });
        Answer(SlotOf(&cITSLotInfo::GetLotType), [this] { return type; });
        Answer(SlotOf(&cITSLotInfo::GetUnidentified4C), [this] { return uint32_t(owner); });
        Answer(SlotOf(&cITSLotInfo::GetName), [this] { return U(&name); });
        Answer(SlotOf(&cITSLotInfo::GetBaseName), [this] { return U(&baseName); });
        Do(SlotOf(&cITSLotInfo::GetBounds), 1, [this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), bounds, sizeof bounds);
            return 0u;
        });
        Do(SlotOf(&cITSLotInfo::GetOrCreateExtraInfo), 2, [this](const uint32_t *a) {
            if ((a[1] & 0xff) != 0) Log(obj.label + ".GetOrCreateExtraInfo(create)");
            if (hasWeather) weather.HandOut(a[0]);
            return Al(hasWeather);
        });
        Answer(SlotOf(&cITSLotInfo::GetConnectionCount), [this] { return uint32_t(rented.size()); });
        Do(SlotOf(&cITSLotInfo::GetConnectionUnidentified0), 1, [this](const uint32_t *a) {
            if (a[0] >= rented.size()) Log(obj.label + ".GetConnectionUnidentified0(" + N(int32_t(a[0])) + ")");
            return a[0] < rented.size() ? uint32_t(rented[a[0]]) : 0u;
        });
        Answer(SlotOf(&cITSLotInfo::GetCappedBaseByte), [this] { return 0x7e57ab00u | uint8_t(apartments); });
        Answer(SlotOf(&cITSLotInfo::GetBaseRentLow), [this] { return low; });
        Answer(SlotOf(&cITSLotInfo::GetBaseRentHigh), [this] { return high; });
        base.Answer(SlotOf(&cITSBaseLotInfo::GetLotType), [this] { return type; });
        base.Do(SlotOf(&cITSBaseLotInfo::HasFlags), 1, [this](const uint32_t *a) { return Al(a[0] == 0x40 ? isClosed : a[0] != 0); });
        weather.Answer(SlotOf(&ifaces::cITSWeatherInfo::GetSeason), [this] { return season; });
    }
};

// fakes: cITSFamily
struct FamilyThing : Thing {
    cRZString name;
    uint32_t id, home = 0, business = 0, vacation = 0;
    int32_t funds = 0;
    std::vector<uint32_t> members;

    FamilyThing(const std::string &label, uint32_t familyId) : Thing(label), id(familyId)
    {
        name.FromChar(("the " + label + ", a rather long name").c_str());
        Answer(SlotOf(&cITSFamily::GetName), [this] { return U(&name); });
        Answer(SlotOf(&cITSFamily::GetFamilyId), [this] { return id; });
        Answer(SlotOf(&cITSFamily::GetHomeLot), [this] { return home; });
        Answer(SlotOf(&cITSFamily::GetBusinessLot), [this] { return business; });
        Answer(SlotOf(&cITSFamily::GetVacationLot), [this] { return vacation; });
        Answer(SlotOf(&cITSFamily::GetFunds), [this] { return uint32_t(funds); });
        Do(SlotOf(&cITSFamily::SetFunds), 1, [this](const uint32_t *a) {
            funds = int32_t(a[0]);
            Log(obj.label + ".SetFunds(" + N(funds) + ")");
            return 0u;
        });
        Do(SlotOf(&cITSFamily::CountMembers), 1, [this](const uint32_t *a) {
            if (a[0] != 3) Log(obj.label + ".CountMembers(" + Hex(a[0]) + ")");
            return uint32_t(members.size());
        });
        Do(SlotOf(&cITSFamily::GetMemberIdSlot), 1, [this](const uint32_t *a) {
            if (a[0] != 0) Log(obj.label + ".GetMemberIdSlot(" + N(int32_t(a[0])) + ")");
            return U(members.data() + a[0]);
        });
    }
};

struct ToolScene;
ToolScene &TheScene();

// ---- The scene ------------------------------------------------------------------------------------------------------

struct ToolScene : NhoodScene {
    Tool *t = nullptr;
    // The neighbourhood. fakes: cITSNeighborhood, cITSNeighborhoodInfo, cITSFamilyManager, cITSNeighborManager,
    // cITSGameStateController, cITSNHoodTerrain, cITSSGSystem, cISceneManager, cIViewerRefNode
    Thing lots{"lots"}, info{"info"}, families{"families"}, neighbors{"neighbors"}, neighbor{"neighbor"}, gameState{"gameState"},
        terrain{"terrain"}, sgSystem{"sgSystem"}, sgTerrain{"sgTerrain"}, sceneManager{"sceneManager"}, viewer{"viewer"};
    LotThing lot{"lot"}, otherLot{"otherLot"}, home{"home"};
    FamilyThing family{"Newcomers", kFamilyInHand}, resident{"Residents", 12}, played{"Players", 5};
    std::map<int32_t, LotThing *> lotsById{{kLot, &lot}, {kOtherLot, &otherLot}, {kHome, &home}};
    std::map<int32_t, FamilyThing *> residents;                         // by lot
    std::map<int32_t, FamilyThing *> familiesById{{kFamilyInHand, &family}};
    // The view and the tool's windows. fakes: cITSWinSceneGraph, cITSWinMultiIconCalloutBox, cIGZWinBitmap
    Thing view{"view"}, callout{"callout"}, familyPicture{"familyPicture"};
    FullWindow viewWindow{"viewWindow", 1}, viewParent{"viewParent", 2}, calloutWindow{"calloutWindow", 3},
        pictureWindow{"pictureWindow", 4}, choiceWindow{"choiceWindow", 5};
    cRZString calloutTitle{"no title"}, calloutText{"no text"};
    // The UI. fakes: cITSUIServiceManager, cITSUIDialogManager, cITSUIThumbnailService, cITSWinProcLotInfoDialog,
    // cITSWinProcMergeMoveInChoiceDialog, cITSWinProcModalProgressDialog, cITSWinProcNeighborhoodUCP, cIGZBuffer, cIGZCursor,
    // cIGZPropertySetString, cIGZVariant
    Thing uiServices{"uiServices"}, dialogs{"dialogs"}, thumbnails{"thumbnails"}, lotInfo{"lotInfo"}, oldLotInfo{"oldLotInfo"},
        choice{"choice"}, progress{"progress"}, panel{"panel"}, picture{"picture"}, waitCursor{"waitCursor"}, settings{"settings"},
        variant{"variant"};
    int32_t pictureBounds[4] = {0, 0, 64, 48};

    bool hasValue = true, valueCounts = true, hasServices = true, hasDialogs = true, hasLotInfo = true, hasPicture = true,
         movesMeanwhile = false, hasPanel = true, hasThumbnails = true, thumbnailLoads = true, makesCallout = true,
         makesPicture = true, hasHoodInfo = true, isVacationSpot = false, hasSeasonsOption = true, hasPlayed = true,
         cursorVisible = true, hasSettings = true, hasTerrain = true, progressAnswer = true;
    uint32_t choiceAnswer = Choice::kMoveIn, dialogAnswer = cGZWinMsgBox::kButtonYes, panelMode = 0, hoodKind = 1, mode = 0,
             lotInfoAnswer = kHome, showsPath = 0;
    int32_t price = 12345, refusal = 0, membersAnswer = 0, hoodSeason = 3, familyArgument = 0;
    FamilyThing *owner = nullptr; // whose neighbour owns a lot
    int32_t lotUnderMouse = kLot;
    uint32_t cursor = 0x99;  // the view's, as it is in the end
    bool watchRuns = false;  // tests/ stand-ins of the stopwatch
    uint32_t watchTime = 100;
    std::vector<void *> table; // the copy of the vtable, after the word before it

    ToolScene(difftest::Context &context, int whichSide, bool directRoute) : NhoodScene(context, whichSide, directRoute)
    {
        {
            difftest::NotCounted notCounted;
            for (Thing *thing :
                 {&lots, &info, &families, &neighbors, &neighbor, &gameState, &terrain, &sgSystem, &sgTerrain, &sceneManager, &viewer,
                  static_cast<Thing *>(&lot), static_cast<Thing *>(&otherLot), static_cast<Thing *>(&home), &lot.base, &lot.weather,
                  &otherLot.base, &otherLot.weather, &home.base, &home.weather, static_cast<Thing *>(&family),
                  static_cast<Thing *>(&resident), static_cast<Thing *>(&played), &view, &callout, &familyPicture,
                  static_cast<Thing *>(&viewWindow), static_cast<Thing *>(&viewParent), static_cast<Thing *>(&calloutWindow),
                  static_cast<Thing *>(&pictureWindow), static_cast<Thing *>(&choiceWindow), &uiServices, &dialogs, &thumbnails,
                  &lotInfo, &oldLotInfo, &choice, &progress, &panel, &picture, &waitCursor, &settings, &variant})
                Know(*thing);
            SetNeighborhood();
            SetView();
            SetUI();
            cells.Set(kCellUIServiceManager, uiServices.get());
            cells.Set(kCellGameState, gameState.get());
            cells.Set(kCellWinMgr, winMgr.get());
            cells.Set(uiworld::kCellWinMgrCache, winMgr.get());
            cells.Set(kCellSGSystem, sgSystem.get());
            services[{cGZMessageServer2::kServiceId, cIGZMessageServer2::kIid}] = &messages;
        }
        Build(Tool::kSize, 0x686849, cTSUserToolNeighborhoodMoveIn_Constructor, "tool", {});
        t = static_cast<Tool *>(object);
        t->mRefCount = 1; // the test's
        difftest::NotCounted notCounted;
        ClearUnset();
        TakeTable();
    }
    void SetNeighborhood();
    void SetView();
    void SetUI();
    void TakeTable();
    void LoseWindowManager()
    {
        cells.Set(uiworld::kCellWinMgrCache, nullptr);
        services.erase({0xa417445e, 0x5a4});
    }

    // What the constructors, the base's too, leave as the block had it (ours clear it), so that the sides start the same.
    void ClearUnset()
    {
        t->mMaxTileX = t->mMaxTileY = 0;
        t->mLotId = 0;
        t->mCursorOverLot = t->mCursor = 0;
        t->mClickPoint[0] = t->mClickPoint[1] = 0;
        t->mPlayedFamily = nullptr;
    }
    // A tool at work, with a family in hand over kLot.
    void TakeUp(uint32_t familyId = kFamilyInHand)
    {
        t->mSceneGraphWin = view.As<cITSWinSceneGraph>();
        ++view.net; // the base counts by hand
        t->mIsInitialized = true;
        t->mInitialized = true;
        t->mFamilyId = familyId;
        t->mLotId = kLot;
        t->mMode = Tool::kMoveIn;
        t->mCursorOverLot = 0x2d;
        t->mCursor = 1;
        t->mFamilies = families.As<cITSFamilyManager>();
        t->mLots = lots.As<cITSNeighborhood>();
        t->mCallout = callout.As<cITSWinMultiIconCalloutBox>();
        t->mFamilyPicture = familyPicture.As<cIGZWinBitmap>();
        t->mLotInfo = lotInfo.As<cITSWinProcLotInfoDialog>();
        t->mPlayedFamily = played.As<cITSFamily>();
    }

    static const Entry &DeletingEntry();
    std::string FieldsText() const
    {
        std::string line = "refs " + N(int32_t(t->mRefCount)) + " initialized " + N(t->mIsInitialized) + " family " +
                           N(int32_t(t->mFamilyId)) + " mode " + N(int32_t(t->mMode)) + " university " + N(t->mIsUniversity) +
                           " seasons " + N(t->mHasSeasons) + " watch " + Hex(vtpair::WordAt(object, 0x90)) + (watchRuns ? " runs" : "") +
                           " lot info " + Tag(t->mLotInfo.Get()) + " lots " + Tag(t->mLots.Get()) + " families " +
                           Tag(t->mFamilies.Get()) + " callout " + Tag(t->mCallout.Get()) + " picture " + Tag(t->mFamilyPicture.Get()) +
                           " choice " + Tag(t->mChoiceDialog.Get()) + " heard";
        for (const uint32_t type : t->mMessageIds) line += " " + Hex(type);
        return line;
    }
    void DumpFields(const std::string &at) override
    {
        Log(at + FieldsText());
        Log(at + "lot " + N(t->mLotId) + " cursors " + Hex(t->mCursorOverLot) + " " + Hex(t->mCursor) + " click " +
            N(t->mClickPoint[0]) + "," + N(t->mClickPoint[1]) + " played " + Tag(t->mPlayedFamily));
        // The base's.
        Log(at + "base: view " + Tag(t->mSceneGraphWin) + " initialized " + N(t->mInitialized) + " " + Tag(t->mNeighborhood) + " " +
            Tag(t->mSGNHoodTerrain) + " " + Tag(t->mTerrain) + " size " + N(int32_t(t->mMaxTileX)) + "," + N(int32_t(t->mMaxTileY)) +
            " drag " + N(t->mLotDragStarted));
        // What the player sees.
        Log(at + "cursor " + Hex(cursor) + " callout '" + calloutTitle.ToChar() + "' '" + calloutText.ToChar() + "' " +
            (calloutWindow.shown.isShown ? "shown" : "hidden") + " picture " + (pictureWindow.shown.isShown ? "shown" : "hidden") + " at " +
            N(pictureWindow.area.left) + "," + N(pictureWindow.area.top) + "," + N(pictureWindow.Width()) + "," + N(pictureWindow.Height()));
    }
    void Dump(const char *when)
    {
        const std::string at = std::string(when) + ": ";
        DumpFields(at);
        Log(at + "counts " + Counts());
    }
    void Finish(const Entry &deletingDestructor)
    {
        Dump("end");
        names.erase(object);
        Call<void *>(deletingDestructor, 1u);
        ++blocks; // the object's own block, which the test allocated outside the counter
        object = nullptr;
        Log("destroyed: counts " + Counts() + "blocks " + N(int32_t(blocks)));
    }
    // The entry's answer is a flag in the low byte of a word.
    template <class... Args> void CallWord(const char *what, const Entry &entry, Args... args)
    {
        Log(std::string(what) + " begins");
        const uint32_t result = Call<uint32_t>(entry, args...);
        Log(std::string(what) + " = " + Hex(result & 0xff));
    }
};

struct ToolStands : NhoodStands {
    struct Patches;
    std::unique_ptr<Patches> patches;
    explicit ToolStands(difftest::Context &ctx);
    ~ToolStands();
};

// The table texts have a place for each name they are given.
inline void SetTexts(int names)
{
    gTextFormat = names == 0 ? "text " : names == 1 ? "%s moves in " : "%s joins %s ";
}

inline bool Logged(const std::string &text)
{
    for (const std::string &line : gLog)
        if (line.find(text) != std::string::npos) return true;
    return false;
}
inline void Check(difftest::Context &ctx, const char *what, bool condition)
{
    ++ctx.cases;
    if (!condition) ctx.Fail("not so: %s", what);
}
// What a case is about has to have happened, on the original's side too.
inline void Expect(Scene &s, bool condition, const char *what)
{
    if (!condition) s.ctx.Fail("%s: not so: %s", s.side == 0 ? "original" : "ours", what);
}

} // namespace move_in_test
