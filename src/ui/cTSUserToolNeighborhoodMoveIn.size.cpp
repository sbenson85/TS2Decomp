// The neighbourhood's default tool: looking at lots, entering them and moving families in
// (src/ui/cTSUserToolNeighborhoodMoveIn.h). Built /O1 as the game's.
#include "ui/cTSUserToolNeighborhoodMoveIn.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWin.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSWeatherInfo.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StaticGetters2.h"
#include "rz/cIGZVariant.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cITSSGSystem.h"
#include "sg/cSceneManager.h"
#include "ts/NeighborQueries.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSGameStateController.h" // the game's modes
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#undef PostMessage // of <windows.h>, which the terrain takes in: nhood_ui has a function of that name
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSUserToolPlaceLotBase.h"
#include "ui/BoolSettings.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cITSWinProcNeighborhoodUCP.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIWinHandler.h" // ShowUICursor
#include "ui/cTSWinCalloutBox.h"
#include "ui/cTSWinPictureDialog.h"      // ui_text::LongestWordWidth
#include "ui/cTSWinProcLotDescription.h" // the kinds of lots
#include "ui/cTSWinProcLotInfoDialog.h"
#include "ui/cTSWinProcModalProgressDialog.h"
#include "ui/cTSWinSceneGraph.h"

#pragma comment(linker, "/alternatename:_cTSUserToolNeighborhoodMoveIn_Constructor=??0cTSUserToolNeighborhoodMoveIn@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUserToolNeighborhoodMoveIn_Destructor=??1cTSUserToolNeighborhoodMoveIn@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUserToolNeighborhoodMoveIn_vftable=??_7cTSUserToolNeighborhoodMoveIn@@6B@")

using namespace nhood_ui; // the kinds of neighbourhoods and lots, the table texts

namespace {

// ---- The game's messages ----

// nTSSG::cLotImposterDisplay hears it; Shutdown (0x6898af) posts it, the evict tool too
constexpr uint32_t kMessageToolChanged = 0x6ce2f90b;
constexpr uint32_t kMessageCancel = 0x8ca297e2;
constexpr uint32_t kMessageLotTransition = 0xba; // data1: whether a lot is being played
constexpr uint32_t kMessageLotDrag = 0xdf;       // data1: whether a lot is being dragged
constexpr uint32_t kMessageFamiliesChanged = 0xa7;
constexpr uint32_t kMessageApartmentsChanged = 0xe3;

// The steps of kMergeMessage (data1). The others do nothing but let the progress box be drawn.
enum MergeStep : uint32_t {
    kShowProgress = 0,
    kMovePeople = 2,
    kTakeUpResident = 3,
    kRedrawPicture = 4,
    kFinish = 5,
};
constexpr uint32_t kMergeProgressScript = 0xce920ee0;

// ---- The mouse ----

enum MouseEvent : uint32_t {
    kMouseMoved = 3,
    kButtonDown = 4,
    kButtonUp = 5,
    kMouseLeft = 6,
    // cTSUserToolHandler::kPointerRefresh: 0x687a3b takes it for a move, but the family's picture stays
    kPointerRefresh = 10,
};
constexpr uint32_t kDoubleClickTime = 250;
constexpr int32_t kStopwatchMilliseconds = 4;

constexpr uint32_t kCursorNormal = 1;
constexpr uint32_t kCursorMoveIn = 0x2d;
constexpr uint32_t kCursorGoThere = 0x35;

// cITSWinProcNeighborhoodUCP's families and lots modes. In them empty lots are of interest (0x688c78).
constexpr uint32_t kFamiliesMode = 1, kLotsMode = 2;

// ---- Pictures ----

constexpr uint32_t kNoPicture = 0;
constexpr uint32_t kPictureCommunity = 0xa9601493;
constexpr uint32_t kPictureMoveIn = 0xa9601494;
constexpr uint32_t kPictureRefused = 0xa9601497;
constexpr uint32_t kPictureGreekHouse = 0xccc30320;
constexpr uint32_t kCalloutBackground = 0x14416193;
constexpr uint32_t kSeasonIcons = 0xdafe8500; // and the season's number
constexpr uint32_t kFreeApartmentIcon = 0xdafe8504;
constexpr uint32_t kFamilyPictureSize = 0x56;

constexpr int32_t kCalloutBorder = 0x10;
constexpr uint32_t kCalloutTitleFont = 0x4a809916;
constexpr uint32_t kCalloutTextFont = 0x4a809917;
constexpr uint32_t kOneIcon = 0, kRowOfIcons = 1; // cITSWinMultiIconCalloutBox::SetLayoutMode
constexpr int32_t kIconSpacing = 11;
constexpr int32_t kPathMargin = 20;
constexpr float kCalloutDepth = 2.0f; // how far under the ground the callout points

// ---- Texts ----

constexpr uint16_t kMoveInTexts = 0x82, kVisitTexts = 0x87, kUniversityTexts = 0xc9, kBusinessTexts = 0xd2,
                   kVacationTexts = 0xdd, kApartmentTexts = 0xdf, kLodgingTexts = 0x258;
constexpr uint32_t kTravelTextGroup = 0x7fa7dc7c;
constexpr uint32_t kYesNoButtons = 3;

constexpr uint32_t kLotsFolderOption = 0x6ced477c;
constexpr const char *kShowPathSetting = "ShowLotPackageFilename";

constexpr uint32_t kSeasonsOption = 7;          // appinit::IsOptionSet
constexpr uint32_t kSeasonSlot = 0;             // cITSNeighborhoodInfo::GetSlotValue
constexpr uint32_t kPeopleAndPets = 3;          // cITSFamily::CountMembers
// of a base lot that is one apartment of a building; nobody can go there (0x6881f1, 0x6883af)
constexpr uint32_t kApartmentFlag = 0x40;

// ---- What the tool asks of others ----

// A new object of a registered class.
bool MakeObject(uint32_t classId, uint32_t iid, void **out)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, out)) != 0; // a bool's answer
}

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cITSUIThumbnailService *Thumbnails()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUIThumbnailService *>(services->GetService3()) : nullptr;
}

cITSBaseLotInfo *BaseOf(cITSLotInfo *lot) { return static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo()); }

const cIGZString *BaseNameOf(cITSLotInfo *lot) { return static_cast<const cIGZString *>(lot->GetBaseName()); }

// An apartment building's connections are the apartments that are rented.
bool HasTenants(cITSLotInfo *lot) { return lot->GetLotType() == kApartmentBuilding && lot->GetConnectionCount() > 0; }

bool HasFreeApartments(cITSLotInfo *building)
{
    return building->GetConnectionCount() < static_cast<int8_t>(building->GetCappedBaseByte());
}

// Not on vacation or the like.
bool IsAtHome(cITSFamily *family) { return family->GetBusinessLot() == family->GetHomeLot(); }

ifaces::cIGZWin *WindowOf(cITSWinCalloutBox *callout) { return As<ifaces::cIGZWin>(callout->AsIGZWin()); }
ifaces::cIGZWin *WindowOf(cIGZWinBitmap *picture) { return static_cast<ifaces::cIGZWin *>(picture->GetWindow()); }

// What the tool's own windows are children of, as the view is.
ifaces::cIGZWin *ParentOf(cITSWinSceneGraph *view) { return As<ifaces::cIGZWin>(view->AsIGZWin()->GetParent()); }

// A box with an OK button.
void Tell(const cIGZString &text, uint32_t pictureId)
{
    cRZAutoRefCount<cIGZBuffer> picture;
    if (pictureId != kNoPicture) LoadPicture(pictureId, picture);
    const cRZString noTitle;
    Toolbar()->ShowDialog(&text, &noTitle, 0, 0, picture.Get());
}

void Tell(uint16_t table, uint16_t entry, uint32_t pictureId, uint32_t group = kStringGroup)
{
    Tell(TableText(table, entry, group).mString, pictureId);
}

cRZAutoRefCount<cRZMessage2Standard> FamilyMessage(uint32_t type, uint32_t family)
{
    auto message = NewMessage(type);
    message->SetData1(0);
    message->SetData2(family);
    return message;
}

// The question, with places for the family's name and, if somebody lives there, for theirs.
cRZString QuestionFormat(uint32_t lotType, bool isOccupied, bool isUniversity)
{
    if (lotType == kApartmentBuilding) return TableText(kApartmentTexts, 5).mString;
    if (isOccupied) return TableText(kUniversityTexts, 0x13).mString;
    return isUniversity ? TableText(kUniversityTexts, 0xa).mString : TableText(kMoveInTexts, 6).mString;
}

// The rents of the building's apartments, from the lowest to the highest.
void AppendRents(cRZString &text, cITSLotInfo *building)
{
    text.Append(*UIMakeMoneyString(static_cast<int32_t>(building->GetBaseRentLow())));
    text.Append(" - ");
    text.Append(*UIMakeMoneyString(static_cast<int32_t>(building->GetBaseRentHigh())));
}

// The season it is on the lot; the neighbourhood's while the lot has none of its own.
uint32_t SeasonOf(cITSLotInfo *lot)
{
    cRZAutoRefCount<ifaces::cITSWeatherInfo> weather;
    if (lot->GetOrCreateExtraInfo(weather.AsPPVoid(), false)) return weather->GetSeason();
    int32_t season = 1;
    GetNeighborhoodInfoSlotValue(kSeasonSlot, &season);
    return static_cast<uint32_t>(season);
}

// ---- Why a family cannot move into a lot (cITSFamilyManager::CanMoveFamilyIntoLot) ----

enum Refusal : int32_t {
    kNoRefusal = 0,
    kRefusedCommunityLot = 3,
    kRefusedGreekHouse = 4,
    kRefusedTooMany = 5,         // together with who lives there
    kRefusedTooManyExpected = 6, // the same, when those to be born are counted
    kRefusedPrice = 7,
    kRefusedResidentAway = 8,
    kRefusedOnlyPets = 9,
    kRefusedHotel = 10,
    kRefusedFullBuilding = 13,
};

struct RefusalText {
    int32_t mRefusal;
    uint16_t mTable, mEntry;
    uint32_t mPicture;
};
constexpr RefusalText kRefusalTexts[] = {
    {kRefusedCommunityLot, kMoveInTexts, 4, kPictureCommunity},
    {kRefusedGreekHouse, kUniversityTexts, 0x15, kPictureGreekHouse},
    {kRefusedTooMany, kUniversityTexts, 0x14, kPictureRefused},
    {kRefusedTooManyExpected, kUniversityTexts, 0x1d, kPictureRefused},
    {kRefusedPrice, kMoveInTexts, 3, kPictureMoveIn},
    {kRefusedResidentAway, kBusinessTexts, 0x17, kPictureRefused},
    {kRefusedOnlyPets, kUniversityTexts, 0x23, kNoPicture},
    {kRefusedHotel, kVacationTexts, 0x22, kNoPicture},
    {kRefusedFullBuilding, kApartmentTexts, 0xd, kPictureRefused},
};
constexpr RefusalText kUniversityRefusalTexts[] = {
    {kRefusedCommunityLot, kUniversityTexts, 9, kPictureCommunity},
    {kRefusedPrice, kUniversityTexts, 8, kPictureMoveIn},
};
constexpr RefusalText kOtherRefusalText = {0, kMoveInTexts, 0, kNoPicture};

const RefusalText &TextOf(int32_t refusal, bool isUniversity)
{
    if (isUniversity) {
        for (const RefusalText &text : kUniversityRefusalTexts) {
            if (text.mRefusal == refusal) return text;
        }
    }
    for (const RefusalText &text : kRefusalTexts) {
        if (text.mRefusal == refusal) return text;
    }
    return kOtherRefusalText;
}

// What cITSFamilyManager::CheckLotMembers says of a family and an apartment building.
enum BuildingAnswer : int32_t {
    kRentOrJoin = 0,
    kOnlyPets = 9,
    kJoinOnly = 11, // every apartment is rented
    kRentOnly = 12, // no household has room for them
};

} // namespace

// ---- Life ---------------------------------------------------------------------------------------------------------

// DEVIATION(init): the game leaves the lot, the cursors, the click's place and the played family as the block had them;
// Init and SetMode set them before they are read.
cTSUserToolNeighborhoodMoveIn::cTSUserToolNeighborhoodMoveIn()
    : mIsInitialized(false),
      mFamilyId(0),
      mLotId(0),
      mMode(0),
      mCursorOverLot(0),
      mCursor(0),
      mClickPoint{},
      mIsUniversity(false),
      mHasSeasons(false),
      mPlayedFamily(nullptr)
{
    mSinceClick.Construct(kStopwatchMilliseconds);
    for (const uint32_t type : {uint32_t(kMessageLotDrag), kMessageLotTransition, kMergeMessage}) mMessageIds.insert(type);
}

cTSUserToolNeighborhoodMoveIn::~cTSUserToolNeighborhoodMoveIn() noexcept = default;

cTSUserToolNeighborhoodMoveIn *__cdecl cTSUserToolNeighborhoodMoveIn::Create() { return new cTSUserToolNeighborhoodMoveIn; }

uint32_t cTSUserToolNeighborhoodMoveIn::UnidentifiedSlot15() { return kClassId; }

bool cTSUserToolNeighborhoodMoveIn::Init(uint32_t familyArgument)
{
    if (mIsInitialized) return false;
    mIsInitialized = true;
    mMessageIds.AddNotifications(reinterpret_cast<cIGZMessageTarget2 *>(this), nullptr);

    cITSGlobals *const globals = TSGlobals();
    mLots = globals->GetNeighborhood();
    auto *const gameState = As<cITSGameStateController>(globals->GetGameStateController());
    if (auto *const hood = As<cITSNeighborhoodInfo>(gameState->GetNeighborhoodInfo())) {
        mIsUniversity = hood->GetKind() == kUniversity;
    }
    mHasSeasons = static_cast<uint8_t>(appinit::IsOptionSet(kSeasonsOption)) != 0;

    if (!cTSNHoodUserToolBase::Init(familyArgument)) return false;
    mLotId = 0;
    mFamilyId = 0;
    mFamilies = As<cITSFamilyManager>(globals->GetFamilyManager());
    mPlayedFamily = As<cITSFamily>(gameState->GetActiveFamily());

    auto *const argument = reinterpret_cast<cIGZVariant *>(familyArgument);
    const uint32_t family = argument ? static_cast<uint32_t>(*argument->AsSint32Ref()) : 0;
    SetMode(ModeFor(gameState->GetModeId() == cTSGameStateController::kModeNeighborhoodInLotTransition), family);

    MakeCallout();
    if (family != 0 && mMode == kMoveIn) MakeFamilyPicture(family);
    return true;
}

void cTSUserToolNeighborhoodMoveIn::MakeCallout()
{
    if (!MakeObject(cTSWinMultiIconCalloutBox::kClassId, cITSWinMultiIconCalloutBox::kIid, mCallout.AsPPVoid())) return;
    ifaces::cIGZWin *const window = WindowOf(mCallout.Get());
    window->Hide();
    cRZAutoRefCount<cIGZBuffer> background;
    LoadPicture(kCalloutBackground, background);
    if (background) mCallout->SetBackgroundImage(background.Get(), kCalloutBorder, kCalloutBorder);
    mCallout->SetTitleFontId(kCalloutTitleFont);
    mCallout->SetTextFontId(kCalloutTextFont);
    ParentOf(mSceneGraphWin)->InsertChild(window);
}

void cTSUserToolNeighborhoodMoveIn::MakeFamilyPicture(uint32_t family)
{
    cITSUIThumbnailService *const thumbnails = Thumbnails();
    if (!thumbnails) return;
    cRZAutoRefCount<cIGZBuffer> picture;
    if (!thumbnails->GetFittedFamilyThumbnail(family, kFamilyPictureSize, kFamilyPictureSize, cIGZBuffer::kIid,
                                              picture.AsPPVoid())) {
        return;
    }
    if (!MakeObject(cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, mFamilyPicture.AsPPVoid())) return;
    ifaces::cIGZWin *const window = WindowOf(mFamilyPicture.Get());
    window->SetSize(static_cast<int32_t>(picture->GetWidth()), static_cast<int32_t>(picture->GetHeight()));
    mFamilyPicture->SetImage(As<cIGZLegacyImage>(picture.Get()));
    window->SetFlag(cGZWin::kFlagBlended, 1);
    window->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
    ParentOf(mSceneGraphWin)->InsertChild(window);
    window->Hide();
}

bool cTSUserToolNeighborhoodMoveIn::Shutdown()
{
    if (!mIsInitialized) return true;
    const cRZAutoRefCount<cTSUserToolNeighborhoodMoveIn> self(this); // the message server may have the last reference
    mIsInitialized = false;
    cTSUserToolPlaceLotBase::PostNeighborhoodMessage(kMessageToolChanged, 0, 0, 0);
    mMessageIds.RemoveNotifications(reinterpret_cast<cIGZMessageTarget2 *>(this), nullptr);

    if (mLotInfo) mLotInfo->Close();
    mLotInfo = nullptr;
    if (mChoiceDialog) {
        mChoiceDialog->Cancel();
        ParentOf(mSceneGraphWin)->DestroyWindow(mChoiceDialog->GetWindow());
        mChoiceDialog = nullptr;
    }
    if (mFamilyPicture) {
        ParentOf(mSceneGraphWin)->DestroyWindow(WindowOf(mFamilyPicture.Get()));
        mFamilyPicture = nullptr;
    }
    ClearAllLotHighlights();
    if (mSceneGraphWin) {
        mSceneGraphWin->SetCursorAtPriority(0, 0);
        ifaces::cIGZWin *const parent = ParentOf(mSceneGraphWin);
        if (mCallout && parent) parent->RemoveChild(WindowOf(mCallout.Get()));
    }
    mCallout = nullptr;
    mSinceClick.Stop();
    return cTSNHoodUserToolBase::Shutdown();
}

bool cTSUserToolNeighborhoodMoveIn::SetActive(uint32_t active)
{
    if (static_cast<uint8_t>(active) == 0) HidePopups();
    return cTSNHoodUserToolBase::SetActive(active);
}

// ---- What the tool is for -----------------------------------------------------------------------------------------

uint32_t cTSUserToolNeighborhoodMoveIn::ModeFor(bool isPlayingLot)
{
    if (!isPlayingLot) return kMoveIn;
    const bool isVacationSpot = static_cast<cITSNeighborhoodInfo *>(mLots->GetOwner())->IsKind567();
    return isVacationSpot && mPlayedFamily && mPlayedFamily->GetVacationLot() == 0 ? kFindLodging : kVisit;
}

void cTSUserToolNeighborhoodMoveIn::SetMode(uint32_t mode, uint32_t family)
{
    if (mMode == mode && mFamilyId == family) return;
    mMode = mode;
    mFamilyId = family;

    cITSUIServiceManager *const services = GetUIServiceManager();
    if (auto *const dialogs = services ? static_cast<cITSUIDialogManager *>(services->GetService2()) : nullptr) {
        mLotInfo = dialogs->GetLotInfoDialog();
    }

    const bool isGoingOut = mode == kVisit || mode == kFindLodging;
    mCursor = isGoingOut ? kCursorGoThere : kCursorNormal;
    mCursorOverLot = isGoingOut ? kCursorGoThere : kCursorMoveIn;

    uint32_t outline = family != 0 ? 4 : 0;
    if (mode == kVisit) outline = 2;
    if (mode == kFindLodging) outline = 5;
    cTSUserToolPlaceLotBase::PostNeighborhoodMessage(kOutlineMessage, outline, mFamilyId, 0);
}

// ---- Messages -----------------------------------------------------------------------------------------------------

bool cTSUserToolNeighborhoodMoveIn::UnidentifiedSlot3(uint32_t messageArgument)
{
    auto *const message = reinterpret_cast<cIGZMessage2 *>(messageArgument);
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!message->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (message->GetType()) {
    case kMessageLotTransition:
        mLots = TSGlobals()->GetNeighborhood();
        SetMode(ModeFor(standard->GetData1() != 0), mFamilyId);
        return true;
    case kMessageLotDrag: HandleLotDragFlag(standard->GetData1() == 1); return true;
    case kMergeMessage: OnMergeStep(standard.Get()); return true;
    default: return cTSNHoodUserToolBase::UnidentifiedSlot3(messageArgument);
    }
}

uint32_t cTSUserToolNeighborhoodMoveIn::UnidentifiedSlot10(uint32_t messageArgument, uint32_t)
{
    if (reinterpret_cast<cIGZMessage2 *>(messageArgument)->GetType() != kMessageCancel) return 0;
    if (mChoiceDialog) mChoiceDialog->Cancel();
    if (mLotInfo) mLotInfo->Close();
    SetHoveredLot(0);
    if (mFamilyId != 0) {
        SetMode(mMode, 0);
        PostMessage(NewMessage(kMessageFamiliesChanged));
    }
    return 1;
}

void cTSUserToolNeighborhoodMoveIn::OnMergeStep(cIGZMessage2Standard *message)
{
    cITSFamily *const family = mFamilies->GetFamily(static_cast<int32_t>(message->GetData2()));
    cITSFamily *const resident = mFamilies->FindFamilyByLot(static_cast<int32_t>(message->GetData3()));
    if (!resident) return;

    const uint32_t step = message->GetData1();
    cTSWinProcModalProgressDialog *progress = nullptr;
    switch (step) {
    case kShowProgress:
        ShowUICursor(cRZCursorManager::kWait);
        progress = new cTSWinProcModalProgressDialog(kMergeProgressScript);
        break;
    case kMovePeople:
        if (family) MergeFamilies(family, resident);
        break;
    case kTakeUpResident: mFamilyId = resident->GetFamilyId(); break;
    case kRedrawPicture:
        if (cITSUIThumbnailService *const thumbnails = Thumbnails()) {
            thumbnails->RemoveFamilyThumbnail(resident->GetFamilyId());
            cRZAutoRefCount<cIGZBuffer> redrawn; // the service keeps it
            thumbnails->GetFamilyThumbnail(resident->GetFamilyId(), cIGZBuffer::kIid, redrawn.AsPPVoid());
        }
        break;
    case kFinish: FinishMerge(resident); return;
    default: break;
    }

    const auto next = NewMessage(kMergeMessage);
    next->SetData1(step + 1);
    next->SetData2(message->GetData2());
    next->SetData3(message->GetData3());
    PostMessage(next);
    // The next steps run while it is up. Its window owns it.
    if (progress && progress->UnidentifiedProgressDialog3()) progress->ShowModal();
}

void cTSUserToolNeighborhoodMoveIn::MergeFamilies(cITSFamily *family, cITSFamily *resident)
{
    auto *const neighbors = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager());
    while (static_cast<int32_t>(family->CountMembers(kPeopleAndPets)) > 0) {
        void *const neighbor = neighbors->FindNeighborByKey(*family->GetMemberIdSlot(0));
        // DEVIATION(ub-fix): the game (0x6871a7) asks for a member who is nobody's neighbour for ever.
        if (!neighbor) break;
        mFamilies->RemoveNeighborFromFamily(neighbor, family);
        mFamilies->AddNeighborToFamily(neighbor, resident, family);
    }
    resident->SetFunds(resident->GetFunds() + family->GetFunds());
    mFamilies->RemoveEmptyFamilies();
}

void cTSUserToolNeighborhoodMoveIn::FinishMerge(cITSFamily *resident)
{
    PostMessage(NewMessage(kMessageFamiliesChanged));
    PostMessage(NewMessage(cTSWinProcModalProgressDialog::kMessageRequestDone));
    cITSLotInfo *const home = FindLot(static_cast<int32_t>(resident->GetHomeLot()));
    if (!home || home->GetLotType() != kApartment) return;
    const auto changed = NewMessage(kMessageApartmentsChanged);
    changed->SetData1(1);
    PostMessage(changed);
}

// ---- The mouse ----------------------------------------------------------------------------------------------------

uint32_t cTSUserToolNeighborhoodMoveIn::OnMouseEventInternal(uint32_t, uint32_t eventType, const int32_t *pos)
{
    auto *const windows = As<ifaces::cIGZWinMgr>(GetCachedServiceObjectD());
    if (!static_cast<cIGZCursorManager *>(windows->GetCursorManager())->IsCursorVisible()) { // the camera is being moved
        HidePopups();
        return 1;
    }
    switch (eventType) {
    case kMouseMoved: MoveFamilyPicture(pos); [[fallthrough]];
    case kPointerRefresh: OnMouseMove(pos); return 1;
    case kButtonDown: OnClick(pos); return 1;
    case kButtonUp: return 1;
    case kMouseLeft: HidePopups(); return 1;
    default: return 0;
    }
}

void cTSUserToolNeighborhoodMoveIn::OnMouseMove(const int32_t *pos)
{
    int32_t lotId = 0;
    const bool isOverLot = PickLot(pos, &lotId);
    bool isOfInterest = true;
    if (isOverLot) {
        cITSFamily *const resident = mFamilies->FindFamilyByLot(lotId);
        isOfInterest = resident ? IsAtHome(resident) : mMode == kVisit || IsEmptyLotOfInterest(lotId);
    }
    mSceneGraphWin->SetCursorAtPriority(isOverLot && isOfInterest ? mCursorOverLot : mCursor, 0);
    if (lotId == mLotId) return;

    mSinceClick.Stop();
    if (isOfInterest) {
        SetHoveredLot(lotId);
    } else {
        if (mLotId != 0) RemoveLotHighlight(mLotId);
        mLotId = lotId;
    }
    if (cITSLotInfo *const lot = FindLot(mLotId)) DescribeLot(lot);
    PlaceCallout();
}

void cTSUserToolNeighborhoodMoveIn::OnClick(const int32_t *pos)
{
    int32_t lotId = 0;
    cRZString name;
    if (!PickLotWithName(pos, &lotId, &name)) {
        if (mLotInfo) mLotInfo->Close();
        if (mFamilyId != 0) ExplainNoLot();
        return;
    }
    const bool hasResident = mFamilies->FindFamilyByLot(lotId) != nullptr;
    if (!hasResident && mMode == kMoveIn && !IsEmptyLotOfInterest(lotId)) {
        cITSLotInfo *const lot = FindLot(lotId);
        if (!HasTenants(lot)) {
            if (static_cast<cITSNeighborhoodInfo *>(mLots->GetOwner())->IsKind567()) ExplainEmptyVacationLot(lot);
            else ExplainEmptyLot(lot);
            return;
        }
    }

    SetHoveredLot(lotId);
    const bool isAllowed = CanChooseLot(lotId, true);
    mLotId = lotId; // the mouse may have passed others while the player read why not
    if (!isAllowed) {
        mSinceClick.Stop();
        return;
    }
    if (mSinceClick.IsRunning()) {
        const bool isDoubleClick = mSinceClick.Elapsed() <= kDoubleClickTime;
        mSinceClick.Stop();
        if (isDoubleClick && !(hasResident && mFamilyId != 0) && CanEnterLot(lotId)) {
            EnterLot(name);
            return;
        }
    } else if (mFamilyId == 0 && mMode != kFindLodging) {
        mSinceClick.Restart(); // without a second click UnidentifiedSlot13 goes on
        mClickPoint[0] = pos[0];
        mClickPoint[1] = pos[1];
        return;
    }

    if (mFamilyId != 0) MoveIntoClickedLot();
    else if (mLotInfo) mLotInfo->Show(mLotId, 0, cITSWinProcLotInfoDialog::kBrowse);
    RemoveLotHighlight(mLotId);
}

void cTSUserToolNeighborhoodMoveIn::UnidentifiedSlot13()
{
    if (!mSinceClick.IsRunning() || mSinceClick.Elapsed() <= kDoubleClickTime) return;
    mSinceClick.Stop();
    if (mLotId != 0 && mLotInfo && mLotInfo->Show(mLotId, mFamilyId, cITSWinProcLotInfoDialog::kBrowse) != 0) {
        RemoveLotHighlight(mLotId);
    }
}

// Whether there is anything to do with a lot nobody lives on: with a family in hand, or in some of the panel's modes.
bool cTSUserToolNeighborhoodMoveIn::IsEmptyLotOfInterest(int32_t lotId)
{
    auto *const panel = static_cast<cITSWinProcNeighborhoodUCP *>(Toolbar()->GetNeighborhoodPanel());
    if (!panel) return true;
    const uint32_t panelMode = panel->GetMode();
    if (panelMode == kFamiliesMode || panelMode == kLotsMode) return true;
    if (mFamilyPicture && WindowOf(mFamilyPicture.Get())->IsVisible()) return true;
    cITSLotInfo *const lot = FindLot(lotId);
    return lot && BaseOf(lot)->HasFlags(kApartmentFlag);
}

bool cTSUserToolNeighborhoodMoveIn::CanEnterLot(int32_t lotId)
{
    cITSLotInfo *const lot = FindLot(lotId);
    if (!lot) return true;
    if (mMode == kVisit) return !BaseOf(lot)->HasFlags(kApartmentFlag);
    if (cITSFamily *const resident = mFamilies->FindFamilyByLot(lotId)) return IsAtHome(resident);
    if (lot->GetUnidentified4C() != 0) return false;
    // Without the control panel nobody looks for tenants, and their building is entered (0x6885f4).
    return !Toolbar()->GetNeighborhoodPanel() || !HasTenants(lot);
}

void cTSUserToolNeighborhoodMoveIn::EnterLot(const cRZString &name)
{
    constexpr uint32_t kNoFamily = 0xffffffff;
    const auto message = FamilyMessage(kMoveInMessage, mFamilyId != 0 ? mFamilyId : kNoFamily);
    message->SetString(new cRZString(name));
    PostMessage(message);
}

// ---- Which lots will do -------------------------------------------------------------------------------------------

cITSLotInfo *cTSUserToolNeighborhoodMoveIn::FindLot(int32_t lotId)
{
    return lotId != 0 ? static_cast<cITSLotInfo *>(mLots->GetLot(lotId)) : nullptr;
}

bool cTSUserToolNeighborhoodMoveIn::CanChooseLot(int32_t lotId, bool explain)
{
    switch (mMode) {
    case kMoveIn: {
        if (mFamilyId != 0) return CanMoveInto(lotId, explain);
        // ORIGINAL-BUG: this asks for the family in hand, 0 here, and not for who lives on the lot; there is no such
        // family, so any lot will do (0x688376).
        cITSFamily *const family = mFamilies->GetFamily(0);
        return !family || IsAtHome(family);
    }
    case kVisit: return CanVisit(lotId, explain);
    case kFindLodging: return CanLodgeAt(lotId, explain);
    default: return false;
    }
}

bool cTSUserToolNeighborhoodMoveIn::CanMoveInto(int32_t lotId, bool explain)
{
    const int32_t refusal = mFamilies->CanMoveFamilyIntoLot(static_cast<int32_t>(mFamilyId), lotId);
    if (refusal == kNoRefusal) return true;
    if (!explain) return false;

    const RefusalText &why = TextOf(refusal, mIsUniversity);
    const TableText format(why.mTable, why.mEntry);
    cITSFamily *const family = mFamilies->GetFamily(static_cast<int32_t>(mFamilyId));
    cRZString text;
    switch (refusal) {
    case kRefusedTooMany:
    case kRefusedPrice: text.Sprintf(format.mString.ToChar(), family->GetName()->ToChar()); break;
    case kRefusedResidentAway: {
        cITSFamily *const resident = mFamilies->FindFamilyByLot(lotId);
        text.Sprintf(format.mString.ToChar(), resident ? resident->GetName()->ToChar() : "", family->GetName()->ToChar());
        break;
    }
    default: text = format.mString.ToChar(); break;
    }
    Tell(text, why.mPicture);
    return false;
}

bool cTSUserToolNeighborhoodMoveIn::CanVisit(int32_t lotId, bool explain)
{
    if (mMode != kVisit) return true;
    cITSLotInfo *const lot = FindLot(lotId);
    if (!lot) return false;
    if (BaseOf(lot)->GetLotType() != kCommunityLot) {
        if (explain) Tell(kVisitTexts, 1, kNoPicture, kTravelTextGroup);
        return false;
    }
    if (!BaseOf(lot)->HasFlags(kApartmentFlag)) return true;
    if (explain) Tell(kBusinessTexts, 5, kNoPicture);
    return false;
}

bool cTSUserToolNeighborhoodMoveIn::CanLodgeAt(int32_t lotId, bool explain)
{
    if (mMode != kFindLodging) return true;
    cITSLotInfo *const lot = FindLot(lotId);
    if (!lot) return false;

    const uint32_t type = BaseOf(lot)->GetLotType();
    cITSFamily *const owner = FamilyOfNeighbor(static_cast<uint32_t>(lot->GetUnidentified4C()));
    const uint32_t ownerId = owner ? owner->GetFamilyId() : 0;
    const bool isTheirVacationHome = type == kHomeLot && ownerId == mPlayedFamily->GetFamilyId();
    if (type != kHotel && !isTheirVacationHome) {
        if (explain) Tell(kLodgingTexts, 0x12, kNoPicture, kTravelTextGroup);
        return false;
    }
    if (!BaseOf(lot)->HasFlags(kApartmentFlag)) return true;
    if (explain) Tell(kLodgingTexts, type == kHotel ? 0x11 : 0x10, kNoPicture, kTravelTextGroup);
    return false;
}

void cTSUserToolNeighborhoodMoveIn::ExplainEmptyLot(cITSLotInfo *lot)
{
    const uint32_t type = BaseOf(lot)->GetLotType();
    if (type == kCommunityLot) Tell(kMoveInTexts, 0xf, kPictureCommunity);
    else if (type == kDormitory) Tell(kUniversityTexts, 0x20, kPictureMoveIn);
    else if (type == kHomeLot && lot->GetUnidentified4C() != 0) Tell(kVacationTexts, 0xb, kPictureMoveIn);
    else if (type == kHotel) Tell(kVacationTexts, 0x22, kPictureMoveIn);
    else if (mIsUniversity) Tell(kUniversityTexts, 0xd, kPictureMoveIn);
    else Tell(kMoveInTexts, 0xe, kPictureMoveIn);
}

void cTSUserToolNeighborhoodMoveIn::ExplainEmptyVacationLot(cITSLotInfo *lot)
{
    const uint32_t type = BaseOf(lot)->GetLotType();
    if (type == kCommunityLot) Tell(kVacationTexts, 0x1d, kPictureCommunity);
    else if (type == kHomeLot) Tell(kVacationTexts, lot->GetUnidentified4C() != 0 ? 0x1c : 0x1b, kPictureMoveIn);
    else if (type == kHotel) Tell(kVacationTexts, 0x1a, kPictureMoveIn);
    else if (mIsUniversity) Tell(kUniversityTexts, 0xd, kPictureMoveIn);
    else Tell(kMoveInTexts, 0xe, kPictureMoveIn);
}

void cTSUserToolNeighborhoodMoveIn::ExplainNoLot()
{
    if (!Toolbar()) return;
    if (mIsUniversity) Tell(kUniversityTexts, 0xc, kPictureMoveIn);
    else Tell(kMoveInTexts, 0xa, kPictureMoveIn);
}

// ---- Moving in ----------------------------------------------------------------------------------------------------

void cTSUserToolNeighborhoodMoveIn::MoveIntoClickedLot()
{
    cITSLotInfo *const lot = FindLot(mLotId);
    if (!lot || lot->GetLotType() != kApartmentBuilding) {
        ConfirmMoveIn();
        return;
    }
    switch (mFamilies->CheckLotMembers(static_cast<int32_t>(mFamilyId), mLotId)) {
    case kRentOrJoin: ChooseApartmentMoveIn(mLotId); break;
    case kOnlyPets: Tell(kUniversityTexts, 0x23, kNoPicture); break;
    case kJoinOnly: JoinHousehold(mLotId); break;
    case kRentOnly: ConfirmMoveIn(); break;
    default: break;
    }
}

void cTSUserToolNeighborhoodMoveIn::ChooseApartmentMoveIn(int32_t building)
{
    if (!mChoiceDialog) mChoiceDialog = new cTSWinProcMergeMoveInChoiceDialog(true);
    switch (mChoiceDialog->ShowModal()) {
    case cITSWinProcMergeMoveInChoiceDialog::kMoveIn:
        mLotId = building;
        ConfirmMoveIn();
        break;
    case cITSWinProcMergeMoveInChoiceDialog::kMerge: JoinHousehold(building); break;
    default: break;
    }
}

void cTSUserToolNeighborhoodMoveIn::JoinHousehold(int32_t building)
{
    if (!mLotInfo) return;
    const auto home = static_cast<int32_t>(mLotInfo->Show(building, mFamilyId, cITSWinProcLotInfoDialog::kPickToMoveIn));
    if (home <= 0) return; // the player gave up
    mLotId = home;
    ConfirmMoveIn();
}

void cTSUserToolNeighborhoodMoveIn::ConfirmMoveIn()
{
    if (mFamilyId == 0) return;
    cITSFamily *const family = mFamilies->GetFamily(static_cast<int32_t>(mFamilyId));
    if (!family) return;
    cITSLotInfo *const lot = FindLot(mLotId);
    if (!lot) return;
    int32_t price = 0;
    uint8_t unusedFlags[2] = {};
    if (!mLots->GetLotValue(mLotId, &price, &unusedFlags[0], &unusedFlags[1], true)) return;

    cITSFamily *const resident = mFamilies->FindFamilyByLot(mLotId);
    cRZAutoRefCount<cIGZBuffer> picture;
    LoadPicture(kPictureMoveIn, picture);

    const uint32_t lotType = lot->GetLotType();
    const cRZString format = QuestionFormat(lotType, resident != nullptr, mIsUniversity);
    cRZString question;
    if (resident) question.Sprintf(format.ToChar(), family->GetName()->ToChar(), resident->GetName()->ToChar());
    else question.Sprintf(format.ToChar(), family->GetName()->ToChar());
    question.Append("\n");
    if (!resident && lotType != kDormitory && lotType != kApartmentBuilding) {
        question.Append(TableText(kMoveInTexts, 7).mString);
        question.Append(*UIMakeMoneyString(price));
    }

    // The lot under the mouse may change mLotId while the player makes up their mind.
    const int32_t lotId = mLotId;
    const cRZString noTitle;
    const uint32_t answer = Toolbar()->ShowDialog(&question, &noTitle, kYesNoButtons, 0, picture.Get());
    mLotId = lotId;

    switch (answer) {
    case cGZWinMsgBox::kButtonNo:
        break;
    case cGZWinMsgBox::kButtonYes:
        if (resident) {
            const auto message = FamilyMessage(kMergeMessage, mFamilyId);
            message->SetData3(static_cast<uint32_t>(lotId));
            PostMessage(message);
        } else {
            const auto message = FamilyMessage(kMoveInMessage, mFamilyId);
            message->SetString(new cRZString(*BaseNameOf(lot)));
            PostMessage(message);
        }
        break;
    default:
        SetMode(mMode, 0);
        break;
    }
}

// ---- What the player sees -----------------------------------------------------------------------------------------

void cTSUserToolNeighborhoodMoveIn::SetHoveredLot(int32_t lotId)
{
    if (mLotId != 0) RemoveLotHighlight(mLotId);
    mLotId = lotId;
    if (lotId == 0) return;
    cRZString style;
    if (GetHighlightStyle(lotId, &style)) AddLotHighlight(lotId, &style);
}

bool cTSUserToolNeighborhoodMoveIn::GetHighlightStyle(int32_t lotId, cRZString *outStyle)
{
    *outStyle = "";
    if (!CanChooseLot(lotId, false)) {
        *outStyle = "NotOKLotHighlight";
        return true;
    }
    cITSLotInfo *const lot = FindLot(lotId);
    if (!lot) return false;
    switch (BaseOf(lot)->GetLotType()) {
    case kCommunityLot: *outStyle = "CommunityLotHighlight"; break;
    case kDormitory: *outStyle = "DormLotHighlight"; break;
    default: *outStyle = "ResidentialLotHighlight"; break;
    }
    return true;
}

void cTSUserToolNeighborhoodMoveIn::DescribeLot(cITSLotInfo *lot)
{
    auto *const hood = As<cITSNeighborhoodInfo>(As<cITSGameStateController>(GetGameStateController())->GetNeighborhoodInfo());
    const uint32_t type = lot->GetLotType();
    cITSFamily *resident = nullptr;
    if (type != kApartmentBuilding) resident = mFamilies->FindFamilyByLot(mLotId);
    else if (HasTenants(lot)) resident = mFamilies->FindFamilyByLot(lot->GetConnectionUnidentified0(0));

    const cRZString nothing;
    mCallout->SetText(&nothing);
    const bool isVacationHome = type == kHomeLot && lot->GetUnidentified4C() != 0 && hood->IsKind567();
    if (type == kCommunityLot || type == kDormitory || type == kGreekHouse || type == kHotel || isVacationHome) {
        mCallout->SetTitle(BaseNameOf(lot));
    } else if (!resident) {
        DescribeEmptyLot(lot, hood->GetKind() == kUniversity);
    } else if (type == kApartmentBuilding) {
        DescribeTenants(lot);
    } else {
        mCallout->SetTitle(resident->GetName());
    }

    bool showsPath = false;
    ReadBoolSetting(kShowPathSetting, &showsPath);
    if (showsPath) AppendPackagePath(lot);
    ShowSeasons(lot);
}

// That it is empty, and what it costs.
void cTSUserToolNeighborhoodMoveIn::DescribeEmptyLot(cITSLotInfo *lot, bool isUniversity)
{
    const bool isBuilding = lot->GetLotType() == kApartmentBuilding;
    const TableText title = isUniversity || isBuilding ? TableText(kUniversityTexts, 0x1a) : TableText(kMoveInTexts, 1);
    mCallout->SetTitle(&title.mString);
    if (isBuilding) {
        if (!HasFreeApartments(lot)) return;
        cRZString rents;
        AppendRents(rents, lot);
        mCallout->SetText(&rents);
        return;
    }
    int32_t price = 0;
    uint8_t unused = 0, hasPrice = 0;
    if (mLots->GetLotValue(mLotId, &price, &unused, &hasPrice, true) && hasPrice) mCallout->SetText(UIMakeMoneyString(price));
}

// Who rents the building's apartments, and what a free one costs.
void cTSUserToolNeighborhoodMoveIn::DescribeTenants(cITSLotInfo *building)
{
    cRZString names;
    for (int32_t i = 0; i < building->GetConnectionCount(); ++i) {
        cITSFamily *const tenant = mFamilies->FindFamilyByLot(building->GetConnectionUnidentified0(i));
        if (!tenant) continue;
        if (i > 0) names.Append("\n\n");
        names.Append(*tenant->GetName());
    }
    mCallout->SetTitle(&names);
    if (!HasFreeApartments(building)) return;
    cRZString rents("\n");
    AppendRents(rents, building);
    mCallout->SetText(&rents);
}

// For makers of lots: the file the lot is in, on a line of its own, which is not to be broken.
void cTSUserToolNeighborhoodMoveIn::AppendPackagePath(cITSLotInfo *lot)
{
    cRZString path;
    appinit::GetAppOptionText(kLotsFolderOption, &path, 1, 0, -1);
    path.Append(*lot->GetName());
    path.Append(".package");
    cRZString text(*mCallout->GetText());
    if (!text.IsEmpty()) text.Append("\n");
    text.Append(path);
    mCallout->SetText(&text);
    const uint32_t width = ui_text::LongestWordWidth(&text, mCallout->GetTextFontId());
    mCallout->SetMaxTextWidth(static_cast<int32_t>(width) + kPathMargin);
}

// The season of the lot; of an apartment building, of each rented apartment, and a sign when there are free ones.
void cTSUserToolNeighborhoodMoveIn::ShowSeasons(cITSLotInfo *lot)
{
    mCallout->SetIconImage(nullptr);
    const uint32_t type = lot->GetLotType();
    if (!mHasSeasons || type == kCommunityLot) return;
    if (type != kApartmentBuilding) {
        mCallout->SetLayoutMode(kOneIcon);
        AddIcon(kSeasonIcons + SeasonOf(lot));
        return;
    }
    mCallout->SetLayoutMode(kRowOfIcons);
    mCallout->SetIconSpacing(kIconSpacing);
    for (int32_t i = 0; i < lot->GetConnectionCount(); ++i) {
        if (cITSLotInfo *const apartment = FindLot(lot->GetConnectionUnidentified0(i))) {
            AddIcon(kSeasonIcons + SeasonOf(apartment));
        }
    }
    if (lot->GetConnectionCount() == 0) AddIcon(kSeasonIcons + SeasonOf(lot));
    else if (HasFreeApartments(lot)) AddIcon(kFreeApartmentIcon);
}

void cTSUserToolNeighborhoodMoveIn::AddIcon(uint32_t iconId)
{
    cRZAutoRefCount<cIGZBuffer> icon;
    LoadPicture(iconId, icon);
    mCallout->SetIconImage(icon.Get());
}

void cTSUserToolNeighborhoodMoveIn::PlaceCallout()
{
    if (!mCallout) return;
    ifaces::cIGZWin *const window = WindowOf(mCallout.Get());
    cITSLotInfo *const lot = FindLot(mLotId);
    if (!lot) {
        if (window->IsVisible()) window->Hide();
        return;
    }

    constexpr float kTileSize = 10.0f;
    int32_t bounds[4]; // left, top, right, bottom, in tiles
    lot->GetBounds(bounds);
    const auto [left, top, right, bottom] = bounds;
    const float center[3] = {
        static_cast<float>(right - left) * kTileSize * 0.5f + static_cast<float>(left) * kTileSize,
        static_cast<float>(bottom - top) * kTileSize * 0.5f + static_cast<float>(top) * kTileSize,
        TSGlobals()->GetNeighborhoodTerrain()->GetHeightAt(left, top) - kCalloutDepth,
    };
    float onScreen[3];
    auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    static_cast<nTSSG::cISceneManager *>(system->GetSceneManager())->GetViewer()->WorldToScreen(onScreen, center, 0);

    int32_t x = static_cast<int32_t>(onScreen[0]), y = static_cast<int32_t>(onScreen[1]);
    const WindowManagerRef windows;
    if (windows) windows->ScaleDown(&x, &y);
    const cGZPoint anchor{x, y};
    mCallout->SetAnchorPoint(&anchor);
    if (!window->IsVisible()) window->SetVisible(1);
}

// Above the mouse.
void cTSUserToolNeighborhoodMoveIn::MoveFamilyPicture(const int32_t *pos)
{
    if (!mFamilyPicture) return;
    ifaces::cIGZWin *const window = WindowOf(mFamilyPicture.Get());
    if (!window->IsVisible()) window->SetVisible(1);
    int32_t x = pos[0], y = pos[1] - window->GetHeight();
    const WindowManagerRef windows;
    if (windows) windows->ScaleDown(&x, &y);
    window->MoveTo(x, y);
}

void cTSUserToolNeighborhoodMoveIn::HidePopups()
{
    if (mCallout && WindowOf(mCallout.Get())->IsVisible()) {
        mLotId = 0; // so that it comes back when the mouse moves, over the same lot too
        WindowOf(mCallout.Get())->Hide();
    }
    if (mFamilyPicture) WindowOf(mFamilyPicture.Get())->Hide();
}

void cTSUserToolNeighborhoodMoveIn::HideTooltip()
{
    if (mCallout) WindowOf(mCallout.Get())->Hide();
    cTSNHoodUserToolBase::HideTooltip();
}

// ---- The virtual functions' RVAs ----------------------------------------------------------------------------------

using Adapters = cTSUserToolNeighborhoodMoveInAdapters;

bool __fastcall Adapters::DoMessage(Self *self, void *, uint32_t message) { return self->Self::UnidentifiedSlot3(message); }
bool __fastcall Adapters::Init(Self *self, void *, uint32_t family) { return self->Self::Init(family); }
bool __fastcall Adapters::Shutdown(Self *self) { return self->Self::Shutdown(); }
bool __fastcall Adapters::SetActive(Self *self, void *, uint32_t active) { return self->Self::SetActive(active); }
uint32_t __fastcall Adapters::UnidentifiedSlot10(Self *self, void *, uint32_t message, uint32_t unused)
{
    return self->Self::UnidentifiedSlot10(message, unused);
}
void __fastcall Adapters::UnidentifiedSlot13(Self *self) { self->Self::UnidentifiedSlot13(); }
uint32_t __fastcall Adapters::UnidentifiedSlot15(Self *self) { return self->Self::UnidentifiedSlot15(); }
cTSUserToolNeighborhoodMoveIn *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
uint32_t __fastcall Adapters::OnMouseEventInternal(Self *self, void *, uint32_t flags, uint32_t eventType, const int32_t *pos)
{
    return self->Self::OnMouseEventInternal(flags, eventType, pos);
}
void __fastcall Adapters::HideTooltip(Self *self) { self->Self::HideTooltip(); }
