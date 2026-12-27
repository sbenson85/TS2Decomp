#pragma once
#include "gz/cIGZUnknown.h"
#include "ts/cITSGlobals.h"
#include "rz/RZFrameworkHelpers.h" // RZUnknownSlot
#include "rz/RZSystemServiceBase.h"

#include <cstddef>
#include <cstdint>

// cTSGlobals (RVAs 1.18.0.187; docs/startup-map.md 4.5): the application service that holds the game's global interface
// pointers (the current neighbourhood, the managers, the catalog, the object tables...) behind getters and setters.
// Service id 0x7a3e667d, priority 0xfff0bdc0. Lane KE took it to the standalone shape (docs/standalone-shape.md, stage A).

// A held interface pointer: null when built, assigned through RZUnknownSlot::Assign, Released (slot 2) when destroyed if
// set (the original's destructor releases the fields from the last one down without clearing them).
struct cTSGlobalsRef : RZUnknownSlot {
    cTSGlobalsRef() { mObject = nullptr; }
    ~cTSGlobalsRef();
    cTSGlobalsRef(const cTSGlobalsRef &) = delete;
    cTSGlobalsRef &operator=(const cTSGlobalsRef &) = delete;
};
static_assert(sizeof(cTSGlobalsRef) == 4, "cTSGlobalsRef: one pointer");

// The class (0x98 bytes): RTTI bases cITSGlobals at +0, cRZSystemService at +4 (cIGZSystemService +4, cRZUnknownMT +8).
// Game vtables 0xe9944c (59 slots), 0xe9953c (13: Init slot 8, Shutdown slot 9), 0xe99574 (6: slot 3 the deleting
// destructor, thunk 0xc2c811 into 0xc2c819).
//
// Creation: the constructor 0xc2c4cf is called only by cTSAppFW::AddApplicationServicesHere (ours, builds through the
// adapter). The game's vtables are referenced only by the constructor and the destructor 0xc2c58b (called only by the
// deleting destructor 0xc2c819, reached only through the game's +8 vtable).
class cTSGlobals : public cITSGlobals, public rz::cRZSystemService {
public:
    static constexpr uint32_t kVTable = 0xe9944c;               // the game's, for tests
    static constexpr uint32_t kSystemServiceVTable = 0xe9953c;
    static constexpr uint32_t kUnknownVTable = 0xe99574;
    static constexpr uint32_t kSize = 0x98;
    static constexpr uint32_t kServiceId = 0x7a3e667d;
    static constexpr int32_t kPriority = static_cast<int32_t>(0xfff0bdc0);
    static constexpr uint32_t kInterfaceId = cITSGlobals::kIid;

    // 0xc2c4cf: the service part (id, priority), every pointer null, the byte at +0x90 cleared.
    cTSGlobals();
    // 0xc2c58b (deleting 0xc2c819, +8 thunk 0xc2c811): Shutdown (called directly), then the fields' Releases from +0x94
    // down, then the service part.
    ~cTSGlobals() override;
    cTSGlobals(const cTSGlobals &) = delete;
    cTSGlobals &operator=(const cTSGlobals &) = delete;

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0xc2c948 (+4 thunk 0xc2c96a, +8 0xc2c972)
    uint32_t AddRef() override;                              // folded 0x145240 (the service part's)
    uint32_t Release() override;                             // folded 0x1a85b0

    // cIGZSystemService (`this` is the +4 face, as the original's)
    // 0xc2c83b: fetches five interfaces from the framework (0x1ae18d's object, slot 3 with an id pair and the field) after
    // Releasing what the field held: +0x44 (then its slot 3), +0x40, +0x7c, +0x58 (then its slots 15 and 17, the second's
    // result assigned to +0x54), +0x5c (then its slot 3). Returns true.
    bool Init() override;
    // 0xc2cac9: assigns null to every field that holds an object (in the original's order), calling slot 4 of +0x5c's
    // object, slot 16 of +0x58's and slot 4 of +0x44's first. Returns true.
    bool Shutdown() override;

    // cITSGlobals: the getters (folded bodies, ours through our vtable)
    void *GetSimulator() override { return mSimulator.mObject; }
    cITSWantSimulator *GetWantFearService() override { return static_cast<cITSWantSimulator *>(mWantFearService.mObject); }
    void *GetMemorySimulator() override { return mMemorySimulator.mObject; }
    cITSNeighborhood *GetNeighborhood() override { return static_cast<cITSNeighborhood *>(mNeighborhood.mObject); }
    void *GetUnidentified34() override { return mNeighborhoodGroupData.mObject; }
    ifaces::cITSNeighborhoodManager *GetNeighborhoodManager() override { return static_cast<ifaces::cITSNeighborhoodManager *>(mNeighborhoodManager.mObject); }
    ifaces::cITSFamilyManager *GetFamilyManager() override { return static_cast<ifaces::cITSFamilyManager *>(mFamilyManager.mObject); }
    ifaces::cITSNeighborManager *GetNeighborManager() override { return static_cast<ifaces::cITSNeighborManager *>(mNeighborManager.mObject); }
    cITSNHoodTerrain *GetNeighborhoodTerrain() override { return static_cast<cITSNHoodTerrain *>(mNeighborhoodTerrain.mObject); }
    void *GetOccupantManager() override { return mUnidentified6C.mObject; }
    void *GetLot() override { return mLot.mObject; }
    void *GetLotCatalog() override { return mLotCatalog.mObject; }
    void *GetUIBridge() override { return mUIBridge.mObject; }
    cITSCatalog *GetCatalog() override { return static_cast<cITSCatalog *>(mCatalog.mObject); }
    ifaces::cITSInventory *GetGlobalInventory() override { return static_cast<ifaces::cITSInventory *>(mGlobalInventory.mObject); }
    void *GetRouteManager() override { return mRouteManager.mObject; }
    void *GetAttractionManager() override { return mAttractionManager.mObject; }
    void *GetEnvironmentScoreManager() override { return mEnvironmentScoreManager.mObject; }
    void *GetConfigurationManager() override { return mConfigurationManager.mObject; }
    void *GetConfigurationChangeManager() override { return mConfigurationChangeManager.mObject; }
    ifaces::cITSGameStateController *GetGameStateController() override { return static_cast<ifaces::cITSGameStateController *>(mGameStateController.mObject); }
    ifaces::GscObjectDefTable *GetObjectDefTable() override { return static_cast<ifaces::GscObjectDefTable *>(mObjectDefTable.mObject); }
    cITSObjectTypeAttributeManager *GetObjectTypeAttributes() override { return static_cast<cITSObjectTypeAttributeManager *>(mObjectTypeAttributes.mObject); }
    ifaces::GscObjectTable *GetObjectTable() override { return static_cast<ifaces::GscObjectTable *>(mObjectTable.mObject); }
    void *GetGeneticsManager() override { return mGeneticsManager.mObject; }
    void *GetNeighborGeneticDataTable() override { return mNeighborGeneticDataTable.mObject; }
    void *GetUnidentified84() override { return mFamilyRelationships.mObject; }
    void *GetCameraEffectsSupport() override { return mCameraEffectsSupport.mObject; }
    bool TestingCheatsEnabled() override; // forwards to as2::TestingCheatsEnabled (0xc2cba3, group AppServices2)
    bool TextDebuggingEnabled() override { return mTextDebugging; }
    void *GetWeatherInfo() override { return mWeatherInfo.mObject; }

    // cITSGlobals: the setters (0xc2c9ee and the other cTSGlobals::vfNN bodies, plus the folded ones)
    void *SetSimulator(void *object) override { return mSimulator.Assign(object); }
    void *SetWantFearService(void *object) override { return mWantFearService.Assign(object); }
    void *SetMemorySimulator(void *object) override { return mMemorySimulator.Assign(object); }
    void *SetNeighborhood(void *object) override { return mNeighborhood.Assign(object); }
    void *SetUnidentified34(void *object) override { return mNeighborhoodGroupData.Assign(object); }
    void *SetNeighborhoodManager(void *object) override { return mNeighborhoodManager.Assign(object); }
    void *SetNeighborhoodTerrain(void *object) override { return mNeighborhoodTerrain.Assign(object); }
    void *SetUnidentified6C(void *object) override { return mUnidentified6C.Assign(object); }
    void *SetFamilyManager(void *object) override { return mFamilyManager.Assign(object); }
    void *SetNeighborManager(void *object) override { return mNeighborManager.Assign(object); }
    void *SetLotCatalog(void *object) override { return mLotCatalog.Assign(object); }
    void *SetLot(void *object) override { return mLot.Assign(object); }
    void *SetGlobalInventory(void *object) override { return mGlobalInventory.Assign(object); }
    void *SetRouteManager(void *object) override { return mRouteManager.Assign(object); }
    void *SetAttractionManager(void *object) override { return mAttractionManager.Assign(object); }
    void *SetEnvironmentScoreManager(void *object) override { return mEnvironmentScoreManager.Assign(object); }
    void *SetObjectDefTable(void *object) override { return mObjectDefTable.Assign(object); }
    void *SetObjectTypeAttributes(void *object) override { return mObjectTypeAttributes.Assign(object); }
    void *SetObjectTable(void *object) override { return mObjectTable.Assign(object); }
    void *SetNeighborGeneticDataTable(void *object) override { return mNeighborGeneticDataTable.Assign(object); }
    void *SetUnidentified84(void *object) override { return mFamilyRelationships.Assign(object); }
    void *SetCameraEffectsSupport(void *object) override { return mCameraEffectsSupport.Assign(object); }
    void SetTestingCheatsEnabled(uint32_t value) override; // forwards to as2::SetTestingCheatsEnabled (0xc2c9f6)
    void SetTextDebuggingEnabled(bool value) override { mTextDebugging = value; }
    void *SetWeatherInfo(void *object) override { return mWeatherInfo.Assign(object); }

    cTSGlobalsRef mSimulator;            // +0x20 (cTSSimulator: the game's teardown 0xc3a866 calls its slot 7 first)
    cTSGlobalsRef mWantFearService;      // +0x24
    cTSGlobalsRef mMemorySimulator;      // +0x28 (cTSMemorySimulator, by the teardown's slot 4 call)
    cTSGlobalsRef mLot;                  // +0x2c (cTSLot, by the teardown's slot 7 call)
    cTSGlobalsRef mNeighborhood;         // +0x30
    cTSGlobalsRef mNeighborhoodGroupData; // +0x34 cITSNeighborhoodGroupData: the lots of every neighbourhood by number (its slot 18 as
                                         // used by BusinessLotQueries.cpp and cTSArchiver.cpp)
    cTSGlobalsRef mNeighborhoodManager;  // +0x38
    cTSGlobalsRef mLotCatalog;           // +0x3c (cTSLotCatalog, by the teardown's slot 4 call)
    cTSGlobalsRef mCatalog;              // +0x40 (Init: ids 0xaa565060, 0xdadba5f9)
    cTSGlobalsRef mUIBridge;             // +0x44 (Init: ids 0x1ab66100, 0x1ab66099; the class factory 0x61757c builds a cTSUIBridge)
    cTSGlobalsRef mRouteManager;         // +0x48 (cTSRouteManager, by the teardown's slot 4 call)
    cTSGlobalsRef mAttractionManager;    // +0x4c (cTSAttractionManager, by the teardown's slot 4 call)
    cTSGlobalsRef mEnvironmentScoreManager; // +0x50 (cTSEnvironmentScoreManager, by the teardown's slot 5 call)
    cTSGlobalsRef mConfigurationManager; // +0x54 (Init: slot 17 of +0x58's object; callers reach cTSConfigurationManager)
    cTSGlobalsRef mConfigurationChangeManager; // +0x58 (Init: ids 0x2d1a2550, 0xed1a2513: cITSConfigurationChangeManager)
    cTSGlobalsRef mGameStateController;  // +0x5c (Init: ids 0x0bea1c24, 0xabea1c19)
    cTSGlobalsRef mFamilyManager;        // +0x60
    cTSGlobalsRef mNeighborManager;      // +0x64
    cTSGlobalsRef mNeighborhoodTerrain;  // +0x68
    cTSGlobalsRef mUnidentified6C;       // +0x6c cITSNHoodOccupantManager (its slot 12 is GetOccupantManager)
    cTSGlobalsRef mObjectDefTable;       // +0x70
    cTSGlobalsRef mObjectTypeAttributes;  // +0x74
    cTSGlobalsRef mObjectTable;          // +0x78
    cTSGlobalsRef mGeneticsManager;      // +0x7c (Init: ids 0xac4761c4, 0xac4761be: nTSGenetics::cITSGeneticsManager)
    cTSGlobalsRef mNeighborGeneticDataTable; // +0x80 (cTSGeneticsManager calls its CreateData 0x4f0ea0 and Remove 0x4f16c0)
    cTSGlobalsRef mFamilyRelationships;  // +0x84 cITSFamilyRelationshipArray: cTSNeighborManager and cTSCASSystem tell its
                                         // slot 4 (RemoveRelationship) a removed neighbour's id
    cTSGlobalsRef mCameraEffectsSupport; // +0x88 (nTSSG::cCameraEffectsSupport, by the teardown's slot 16 Shutdown call)
    cTSGlobalsRef mGlobalInventory;      // +0x8c
    bool mTextDebugging;                 // +0x90 (set by cTextDebuggingCheat 0x771865 from its argument; read back raw by slot 32)
    cTSGlobalsRef mWeatherInfo;          // +0x94 (cITSWeatherInfo, by its callers' slots)
};
static_assert(sizeof(cTSGlobals) == cTSGlobals::kSize, "cTSGlobals size");
static_assert(offsetof(cTSGlobals, mServiceId) == 0x10, "cTSGlobals layout: the service part at +4");
static_assert(offsetof(cTSGlobals, mSimulator) == 0x20, "cTSGlobals layout");
static_assert(offsetof(cTSGlobals, mGameStateController) == 0x5c, "cTSGlobals layout");
static_assert(offsetof(cTSGlobals, mGlobalInventory) == 0x8c, "cTSGlobals layout");
static_assert(offsetof(cTSGlobals, mTextDebugging) == 0x90, "cTSGlobals layout");
static_assert(offsetof(cTSGlobals, mWeatherInfo) == 0x94, "cTSGlobals layout");

// The hooks' entry points (docs/standalone-shape.md, step 6). The other slots, destructors and thunks have no adapter: only
// the game's vtables reach their RVAs (in effect through callers).
struct cTSGlobalsAdapters {
    static cTSGlobals *__fastcall Construct(void *memory, void *edx); // 0xc2c4cf
    // 0x760d95 (slot 37): also called directly by cTSAlbumLoader::vf3 0x7609fd on its own object (the same assignment of
    // the field at +0x30), so it keeps its hook.
    static void *__fastcall SetNeighborhood(cITSGlobals *self, void *edx, void *object);
};
