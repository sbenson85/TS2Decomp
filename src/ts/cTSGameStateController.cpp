#include "ts/cTSGameStateController.h"
#include "ts/cTSGameStateControllerParts.h"

#include "app/AppServices2.h" // as2::AcquireTestingService
#include "game/owned.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZCOM.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSPersistContext.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/cTSUIServiceManager.h" // AcquireViewService

#include "ifaces/cITSFamilyManager.h"

#include <bit>
#include <iterator>
#include <new>

using namespace gsc;

namespace {

// The messages DoMessage answers, but for the two that come through Init's property notification and event reflector.
constexpr uint32_t kMessageIds[] = {
    kMsgGoToChooser,
    kMsgRequestLot,
    kMsgRequestLotFromScript,
    kMsgLotEntered,
    kMsgPrepareMoveInCinematic,
    kMsgMoveInCinematic,
    kMsgGoToNeighborhood,
    kMsgQuitRequest,
    kMsgPutLotIntoCatalog,
    kMsgUserInterfaceReady,
    kMsgSaveLotDone,
    kMsgNewNeighborhood,
    kMsgRestoreTutorial,
    kMsgNeighborhoodSaveDone,
    kMsgLotShown,
    kMsgStartedForLot,
    kMsgNeighborhoodReloadedForLot,
    kMsgLotShownOrNotify,
    kMsgLotShownOrReload,
    kMsgLotLeftForLot,
    kMsgLotLeftForSameLot,
    kMsgSavedForLot,
    kMsgPlayFirstLot,
    kMsgPlayLot,
    kMsgPlayedLotLoaded,
    kMsgPlayNextLot,
    kMsgClearLot,
    kMsgLotCleared,
    kMsgLotClearedAndSaved,
    kMsgLoadNeighborhoodForLot,
    kMsgNeighborhoodUnloadedForLot,
    kMsgNeighborhoodLoadedForLot,
    kMsgStartedForChooser,
    kMsgStartedForNeighborhood,
    kMsgLoadFirstNeighborhood,
    kMsgFirstNeighborhoodLoaded,
    kMsgNeighborhoodLoadedOrChooser,
    kMsgLotLoaded,
    kMsgLotLeft,
    kMsgLotLeftForChooser,
    kMsgSavedForChooserFromLot,
    kMsgSavedForChooser,
    kMsgLotLeftForNeighborhood,
    kMsgLotLeftForOtherNeighborhood,
    kMsgNeighborhoodLoaded,
    kMsgPreviousNeighborhoodLoaded,
    kMsgSavedForNeighborhood,
    kMsgLotLeftToQuit,
    kMsgSavedToQuit,
    kMsgMakeNeighborhood,
    kMsgNewNeighborhoodSaved,
    kMsgInstallNextTemplate,
    kMsgTemplatesInstalled,
    kMsgImportStep,
    kMsgNeighborhoodMade,
    kMsgLotLeftForTemplate,
    kMsgLotTransitionBegins,
    kMsgLotTransitionEnds,
    kMsgCountPendingSave,
    kMsgCountResetAllowed,
    kMsgRemovingNeighborhood,
    kMsgQuitWithoutFlags,
    kMsgLotLeftForLotElsewhere,
};
static_assert(std::size(kMessageIds) == 63);

// What the import context's slot 23 gets from slot 35 (0xc3757a; its declaration has a word for the vector).
class cITSNeighborhoodIdSource : public padslots::PadAfter<cIGZUnknown, 20> {
public:
    virtual void CopyNeighborhoodIds(uint32_t out) = 0; // slot 23
};

// Makes one of the controller's helpers and starts it, unless it is there already.
template <class Controller> void StartController(cRZAutoRefCount<Controller> &controller)
{
    if (controller) return;
    controller = new Controller;
    controller->Init();
}

} // namespace

cTSGameStateController::cTSGameStateController()
{
    for (const uint32_t id : kMessageIds) mMessageIds.insert(id);
}

cTSGameStateController *__cdecl cTSGameStateController::Create() { return new cTSGameStateController; }

bool cTSGameStateController::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == 1) {
        *out = this;
    } else if (riid == cITSGameStateController::kIid) {
        *out = this;
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSGameStateController::AddRef() { return ++mRefCount; }

uint32_t cTSGameStateController::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

bool cTSGameStateController::Init()
{
    constexpr uint32_t kEventReflectorClsid = 0xad6c43e8;
    constexpr uint32_t kPersistContextClsid = 0x105231d4, kPersistContextIid = 0x105231cf;

    mMessageIds.AddNotifications(this, nullptr);

    // Until something is loaded, the current lot and neighbourhood are records without a number.
    GZCOM()->GetClassObject(kLotInfoClass, kLotInfoIid, mDefaultLotInfo.AsPPVoid());
    mDefaultLotInfo->SetLotNumber(-1);
    mCurrentLot = mDefaultLotInfo;
    mDestinationLotInfo = mDefaultLotInfo;
    mRequestedApartment = -1;
    GZCOM()->GetClassObject(kNeighborhoodInfoClass, kNeighborhoodInfoIid, mDefaultNeighborhoodInfo.AsPPVoid());
    mDefaultNeighborhoodInfo->SetNumber(-1);
    mDefaultNeighborhoodInfo->SetKind(0);
    mNeighborhoodInfo = mDefaultNeighborhoodInfo;
    mPreviousNeighborhoodInfo = mDefaultNeighborhoodInfo;
    mDestinationNeighborhoodInfo = mDefaultNeighborhoodInfo;

    mMakingLotTemplate = false;
    ScopedRef properties;
    as2::AcquireTestingService(properties);
    {
        const GZServiceString name("creatingLotTemplate");
        gz::AnyBoolean value(false);
        static_cast<cIGZPropertyManagerString *>(properties.mObject)
            ->AddNotification(this, kMsgMakingLotTemplate, &name, &value);
    }

    StartController(mStartupController);
    StartController(mLoadLotController);
    StartController(mSaveLotController);
    StartController(mLoadNeighborhoodController);
    StartController(mSaveNeighborhoodController);

    if (!mEventReflector) {
        GZCOM()->GetClassObject(kEventReflectorClsid, nGZEvent::cIGZEventReflector::kIid, mEventReflector.AsPPVoid());
        mEventReflector->ReflectRegistered();
        mEventReflector->SetTarget(this);
        ScopedRef view;
        AcquireViewService(&view);
        if (view.mObject) mEventReflector->Reflect(static_cast<nGZEvent::cIAbstractBehavior *>(view.mObject), kQuitCommandId);
        view.ReleaseObject();
    }

    {
        cRZAutoRefCount<cITSPersistContext> neighborhoodContext;
        GZCOM()->GetClassObject(kPersistContextClsid, kPersistContextIid, neighborhoodContext.AsPPVoid());
        SetPersistContext(kNeighborhoodPersistContextId, neighborhoodContext.Get());
        cRZAutoRefCount<cITSPersistContext> businessContext;
        GZCOM()->GetClassObject(kPersistContextClsid, kPersistContextIid, businessContext.AsPPVoid());
        SetPersistContext(kBusinessPersistContextId, businessContext.Get());
    }
    properties.ReleaseObject();
    return true;
}

bool cTSGameStateController::Shutdown()
{
    if (mEventReflector) {
        mEventReflector->Reset();
        mEventReflector = nullptr;
    }
    if (mSaveNeighborhoodController) {
        mSaveNeighborhoodController->Shutdown();
        mSaveNeighborhoodController = nullptr;
    }
    if (mLoadNeighborhoodController) {
        mLoadNeighborhoodController->Shutdown();
        mLoadNeighborhoodController = nullptr;
    }
    if (mSaveLotController) {
        mSaveLotController->Shutdown();
        mSaveLotController = nullptr;
    }
    if (mLoadLotController) {
        mLoadLotController->Shutdown();
        mLoadLotController = nullptr;
    }
    if (mStartupController) {
        mStartupController->Shutdown();
        mStartupController = nullptr;
    }
    mDefaultLotInfo = nullptr;
    mCurrentLot = nullptr;
    mDestinationLotInfo = nullptr;
    mNeighborhoodInfo = nullptr;
    mPreviousNeighborhoodInfo = nullptr;
    mDestinationNeighborhoodInfo = nullptr;
    mDefaultNeighborhoodInfo = nullptr;
    mImportContext = nullptr;
    mImportPackages.Clear();
    mNewCharacterGuids.clear();
    mMessageIds.RemoveNotifications(this, nullptr);
    return true;
}

uint32_t cTSGameStateController::GetCurrentLotGroupId()
{
    cITSLotInfo *const lot = mCurrentLot.Get();
    cITSPersistSystem *const persist = PersistSystem();
    return persist->GetGroupIdForPath(lot->GetName());
}

int32_t cTSGameStateController::GetCurrentLotNumber() { return mCurrentLot->GetLotNumber(); }

ifaces::cITSFamily *cTSGameStateController::GetActiveFamily()
{
    if (!CurrentLot()) return nullptr;
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return nullptr;
    ifaces::cITSFamilyManager *const families = globals->GetFamilyManager();
    if (!families) return nullptr;
    if (mLotTransition.mActive) return families->GetFamilyByLot(mLotTransition.mLotNumber);
    return families->GetFamilyByLot(CurrentLot()->GetLotNumber());
}

ifaces::cITSFamily *cTSGameStateController::GetCurrentFamily() { return GetActiveFamily(); }

bool cTSGameStateController::HasBaseLot() { return CurrentLot() && CurrentLot()->GetBaseLotInfo(); }

uint32_t cTSGameStateController::CurrentLotType()
{
    return static_cast<cITSBaseLotInfo *>(CurrentLot()->GetBaseLotInfo())->GetLotType();
}

bool cTSGameStateController::IsCommunityLot() { return HasBaseLot() && CurrentLotType() == kCommunityLotType; }

bool cTSGameStateController::IsCasLot()
{
    if (!CurrentLot()) return false;
    const auto *const name = static_cast<const cIGZString *>(CurrentLot()->GetBaseName());
    return name->IsEqual("CAS!", uint32_t(-1), false) || name->IsEqual("YACAS!", uint32_t(-1), false);
}

bool cTSGameStateController::IsHiddenLot()
{
    if (!HasBaseLot()) return false;
    // 0xc393b0 asks for the type before each comparison; the getters only read, so once is enough.
    const uint32_t lotType = CurrentLotType();
    return lotType == 6 || lotType == 7 || lotType == 0xa;
}

bool cTSGameStateController::IsHotelLot() { return HasBaseLot() && CurrentLotType() == kHotelLotType; }

bool cTSGameStateController::HasPendingSaveTransition() { return mPendingSaveTransitionCount > 0; }

bool cTSGameStateController::CanResetNeighborhood()
{
    const bool casLot = IsCasLot();
    const bool communityLot = IsCommunityLot();
    const bool hiddenLot = IsHiddenLot();
    const bool tutorial = GetNeighborhoodInfo() && GetNeighborhoodInfo()->MatchesName("Tutorial");
    return mResetNeighborhoodAllowCount > 0 && !tutorial && !casLot && !hiddenLot &&
           !(communityLot && mLotTransition.mActive && !mLotTransition.mUnidentified01);
}

void cTSGameStateController::GetLotTransitionInfo(LotTransitionInfo *out) { *out = mLotTransition; }

void cTSGameStateController::SetLotTransitionInfo(const LotTransitionInfo *info) { mLotTransition = *info; }

void cTSGameStateController::ReadActiveFamilyName()
{
    // The name is read and dropped; nothing uses it.
    cRZString name("*undefined*");
    if (ifaces::cITSFamily *const family = GetActiveFamily())
        static_cast<cIGZString &>(name) = *As<cITSFamily>(family)->GetName();
}

void cTSGameStateController::AddUnidentifiedItem(cRZAutoRefCount<cIGZUnknown> item)
{
    {
        const cRZAutoRefCount<cIGZUnknown> linked(static_cast<cIUnidentifiedItem31 *>(item.Get())->GetLinkedObject());
        mLinkedObjects.PushBack(linked.Get());
    }
    mItems.PushBack(item.Get());
}

void cTSGameStateController::SetNeighborhoodInfo(cITSNeighborhoodInfo *info)
{
    mPreviousNeighborhoodInfo = mNeighborhoodInfo;
    if (info) mNeighborhoodInfo = info;
    else mNeighborhoodInfo = mDefaultNeighborhoodInfo;
    mDestinationNeighborhoodInfo = mNeighborhoodInfo;
}

void cTSGameStateController::SetPersistContext(uint32_t id, cITSPersistContext *context)
{
    PersistSystem()->SetKeyedObject(id, context);
}

cITSPersistContext *cTSGameStateController::GetPersistContext(uint32_t id)
{
    // The persist system's keyed objects are stored as words.
    return std::bit_cast<cITSPersistContext *>(PersistSystem()->GetKeyedObject(id));
}

void cTSGameStateController::SendToUnidentifiedListener(uint32_t value)
{
    if (mImportContext) As<cITSNeighborhoodIdSource>(mImportContext.Get())->CopyNeighborhoodIds(value);
}

// The members release what they hold, in reverse order of declaration.
cTSGameStateController::~cTSGameStateController() noexcept {}

cTSGameStateController *__fastcall cTSGameStateControllerAdapters::Construct(void *memory, void *)
{
    return new (memory) cTSGameStateController;
}
