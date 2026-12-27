#include "ts/cTSGlobals.h"

#include "app/AppServices2.h" // as2::TestingCheatsEnabled, as2::SetTestingCheatsEnabled
#include "game/vtable.h"      // As<>
#include "rz/StaticGetters.h" // GZCOM

#include <new>
#include "ifaces/cIGZCOM.h"
#include "ifaces/cITSConfigurationChangeManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSUIBridge.h"

namespace {

// Releases what a field holds, clears it, then asks the framework (the director's framework object, fetched first, as the
// original does) to fill it through its slot 3 with the id pair and the field's address.
void Fetch(cTSGlobalsRef &field, uint32_t first, uint32_t second)
{
    cIGZCOM *framework = GZCOM();
    if (void *old = field.mObject) {
        field.mObject = nullptr;
        static_cast<cIGZUnknown *>(old)->Release();
    }
    framework->GetClassObject(first, second, &field.mObject);
}

} // namespace

cTSGlobalsRef::~cTSGlobalsRef()
{
    if (mObject) static_cast<cIGZUnknown *>(mObject)->Release();
}

cTSGlobals::cTSGlobals() : rz::cRZSystemService(kServiceId, kPriority), mTextDebugging(false) {}

cTSGlobals::~cTSGlobals()
{
    // The original calls its Shutdown directly; the fields' destructors then Release what is left, from +0x94 down.
    cTSGlobals::Shutdown();
}

bool cTSGlobals::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kInterfaceId) return rz::cRZSystemService::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSGlobals *>(this);
    AddRef();
    return true;
}

uint32_t cTSGlobals::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSGlobals::Release() { return rz::cRZSystemService::Release(); }

bool cTSGlobals::Init()
{
    Fetch(mUIBridge, 0x1ab66100, 0x1ab66099);
    if (mUIBridge.mObject) As<ifaces::cITSUIBridge>(mUIBridge.mObject)->Init();

    Fetch(mCatalog, 0xaa565060, 0xdadba5f9);
    Fetch(mGeneticsManager, 0xac4761c4, 0xac4761be);

    Fetch(mConfigurationChangeManager, 0x2d1a2550, 0xed1a2513);
    if (mConfigurationChangeManager.mObject) {
        auto *changeManager = As<ifaces::cITSConfigurationChangeManager>(mConfigurationChangeManager.mObject);
        changeManager->Init();
        // Read again after the call.
        mConfigurationManager.Assign(changeManager->GetConfigurationManager());
    }

    Fetch(mGameStateController, 0x0bea1c24, 0xabea1c19);
    if (mGameStateController.mObject) As<ifaces::cITSGameStateController>(mGameStateController.mObject)->Init();
    return true;
}

bool cTSGlobals::Shutdown()
{
    mSimulator.Assign(nullptr);
    mWantFearService.Assign(nullptr);
    mMemorySimulator.Assign(nullptr);
    mLot.Assign(nullptr);
    mNeighborhood.Assign(nullptr);
    mNeighborhoodGroupData.Assign(nullptr);
    mRouteManager.Assign(nullptr);
    mAttractionManager.Assign(nullptr);
    mEnvironmentScoreManager.Assign(nullptr);
    mWeatherInfo.Assign(nullptr);
    if (void *controller = mGameStateController.mObject) {
        As<ifaces::cITSGameStateController>(controller)->Shutdown();
        mGameStateController.Assign(nullptr);
    }
    if (mConfigurationChangeManager.mObject) {
        mConfigurationManager.Assign(nullptr);
        As<ifaces::cITSConfigurationChangeManager>(mConfigurationChangeManager.mObject)->Shutdown();
        mConfigurationChangeManager.Assign(nullptr);
    }
    mLotCatalog.Assign(nullptr);
    mCatalog.Assign(nullptr);
    if (void *object = mUIBridge.mObject) {
        As<ifaces::cITSUIBridge>(object)->Shutdown();
        mUIBridge.Assign(nullptr);
    }
    mGeneticsManager.Assign(nullptr);
    mGlobalInventory.Assign(nullptr);
    return true;
}

bool cTSGlobals::TestingCheatsEnabled()
{
    return static_cast<uint8_t>(as2::TestingCheatsEnabled(this, nullptr)) != 0;
}

void cTSGlobals::SetTestingCheatsEnabled(uint32_t value)
{
    as2::SetTestingCheatsEnabled(this, nullptr, value);
}

// ---- adapters --------------------------------------------------------------------------------------------------------

cTSGlobals *__fastcall cTSGlobalsAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSGlobals;
}

void *__fastcall cTSGlobalsAdapters::SetNeighborhood(cITSGlobals *self, void *, void *object)
{
    [[msvc::forceinline_calls]] return static_cast<cTSGlobals *>(self)->cTSGlobals::SetNeighborhood(object);
}
