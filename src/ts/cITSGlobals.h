#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cITSCatalog;
class cITSNHoodTerrain;
class cITSNeighborhood;
class cITSObjectTypeAttributeManager;
class cITSWantSimulator;
namespace ifaces {
// Objects with no interface class of their own yet, and the three managers whose interface classes (ts/cTSFamilyManager.h,
// ts/cTSNeighborManager.h, ts/cTSNeighborhoodManager.h) still hand their families, neighbours and hood infos out as
// void * where every caller uses them typed: their generated caller views (build/generated/ifaces).
class cITSGameStateController;
class cITSFamilyManager;
class cITSInventory;
class cITSNeighborManager;
class cITSNeighborhoodManager;
class GscObjectDefTable;
class GscObjectTable;
} // namespace ifaces

// cITSGlobals (interface id 0x7a3e566d; RVAs 1.18.0.187): the game's global interface pointers (the current
// neighbourhood, the managers, the catalog, the object tables...) behind getters and setters. Game vtable 0xe9944c, 59
// slots; the interface's own purecall vtable 0xe9935c is what the original constructor stores first. cTSGlobals
// (src/ts/cTSGlobals.h) is its only implementer, the application service TSGlobals() returns (rz/Singleton_20ddfb.h).
// The getters return the held pointer (folded `mov eax, [ecx + N]; ret` bodies), the setters assign it with
// RZUnknownSlot's Assign (0x142080: AddRef of the new one, Release of the old one) and return the field's address (`add
// ecx, N; jmp 0x142080`, ret 4). Names and return types come from db/methods facts where the object is known (lane
// 261204ak: the game's teardown 0xc3a866, Init's class ids and the traced callers); +0x34, +0x6c and +0x84 have no
// evidence yet and name the field.
class cITSGlobals : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x7a3e566d;

    virtual void *GetSimulator() = 0;                              // slot 3 (+0x20)
    virtual cITSWantSimulator *GetWantFearService() = 0;           // slot 4 (+0x24, cTSWantSimulator; tentative)
    virtual void *GetMemorySimulator() = 0;                        // slot 5 (+0x28)
    virtual cITSNeighborhood *GetNeighborhood() = 0;               // slot 6 (+0x30)
    virtual void *GetUnidentified34() = 0;                         // slot 7 (+0x34; cITSNeighborhoodGroupData)
    virtual ifaces::cITSNeighborhoodManager *GetNeighborhoodManager() = 0; // slot 8 (+0x38; tentative)
    virtual ifaces::cITSFamilyManager *GetFamilyManager() = 0;     // slot 9 (+0x60)
    virtual ifaces::cITSNeighborManager *GetNeighborManager() = 0; // slot 10 (+0x64)
    virtual cITSNHoodTerrain *GetNeighborhoodTerrain() = 0;        // slot 11 (+0x68)
    virtual void *GetOccupantManager() = 0;                        // slot 12 (+0x6c; cITSNHoodOccupantManager)
    virtual void *GetLot() = 0;                                    // slot 13 (+0x2c)
    virtual void *GetLotCatalog() = 0;                             // slot 14 (+0x3c)
    virtual void *GetUIBridge() = 0;                               // slot 15 (+0x44)
    virtual cITSCatalog *GetCatalog() = 0;                         // slot 16 (+0x40)
    virtual ifaces::cITSInventory *GetGlobalInventory() = 0;       // slot 17 (+0x8c)
    virtual void *GetRouteManager() = 0;                           // slot 18 (+0x48)
    virtual void *GetAttractionManager() = 0;                      // slot 19 (+0x4c)
    virtual void *GetEnvironmentScoreManager() = 0;                // slot 20 (+0x50)
    virtual void *GetConfigurationManager() = 0;                   // slot 21 (+0x54)
    virtual void *GetConfigurationChangeManager() = 0;             // slot 22 (+0x58)
    virtual ifaces::cITSGameStateController *GetGameStateController() = 0; // slot 23 (+0x5c)
    virtual ifaces::GscObjectDefTable *GetObjectDefTable() = 0;    // slot 24 (+0x70)
    virtual cITSObjectTypeAttributeManager *GetObjectTypeAttributes() = 0; // slot 25 (+0x74; lane 261201n)
    virtual ifaces::GscObjectTable *GetObjectTable() = 0;          // slot 26 (+0x78)
    virtual void *GetGeneticsManager() = 0;                        // slot 27 (+0x7c)
    virtual void *GetNeighborGeneticDataTable() = 0;               // slot 28 (+0x80)
    virtual void *GetUnidentified84() = 0;                         // slot 29 (+0x84; cITSFamilyRelationshipArray)
    virtual void *GetCameraEffectsSupport() = 0;                   // slot 30 (+0x88)
    virtual bool TestingCheatsEnabled() = 0;                       // slot 31 (0xc2cba3)
    virtual bool TextDebuggingEnabled() = 0;                       // slot 32 (the byte at +0x90, raw; cTextDebuggingCheat)
    virtual void *GetWeatherInfo() = 0;                            // slot 33 (+0x94)
    virtual void *SetSimulator(void *object) = 0;                // slot 34 (+0x20)
    virtual void *SetWantFearService(void *object) = 0;          // slot 35
    virtual void *SetMemorySimulator(void *object) = 0;          // slot 36 (+0x28)
    virtual void *SetNeighborhood(void *object) = 0;             // slot 37
    virtual void *SetUnidentified34(void *object) = 0;           // slot 38 (+0x34; cITSNeighborhoodGroupData)
    virtual void *SetNeighborhoodManager(void *object) = 0;      // slot 39
    virtual void *SetNeighborhoodTerrain(void *object) = 0;      // slot 40
    virtual void *SetUnidentified6C(void *object) = 0;           // slot 41 (+0x6c; cITSNHoodOccupantManager)
    virtual void *SetFamilyManager(void *object) = 0;            // slot 42
    virtual void *SetNeighborManager(void *object) = 0;          // slot 43
    virtual void *SetLotCatalog(void *object) = 0;               // slot 44 (+0x3c)
    virtual void *SetLot(void *object) = 0;                      // slot 45 (+0x2c)
    virtual void *SetGlobalInventory(void *object) = 0;          // slot 46
    virtual void *SetRouteManager(void *object) = 0;             // slot 47 (+0x48)
    virtual void *SetAttractionManager(void *object) = 0;        // slot 48 (+0x4c)
    virtual void *SetEnvironmentScoreManager(void *object) = 0;  // slot 49 (+0x50)
    virtual void *SetObjectDefTable(void *object) = 0;           // slot 50
    virtual void *SetObjectTypeAttributes(void *object) = 0;     // slot 51 (lane 261201n)
    virtual void *SetObjectTable(void *object) = 0;              // slot 52
    virtual void *SetNeighborGeneticDataTable(void *object) = 0; // slot 53 (+0x80)
    virtual void *SetUnidentified84(void *object) = 0;           // slot 54 (+0x84; cITSFamilyRelationshipArray)
    virtual void *SetCameraEffectsSupport(void *object) = 0;     // slot 55 (+0x88)
    virtual void SetTestingCheatsEnabled(uint32_t value) = 0;    // slot 56 (0xc2c9f6, the low byte is the flag)
    virtual void SetTextDebuggingEnabled(bool value) = 0;        // slot 57 (stores the byte as given)
    virtual void *SetWeatherInfo(void *object) = 0;              // slot 58 (+0x94)
};
