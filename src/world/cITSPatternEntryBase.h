#pragma once
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySet.h"

#include <cstdint>

// What a pattern paints. The numbers are the original's; a property set stores the kind by name ("floor", "wall", ...).
enum PatternKind : uint32_t {
    kPatternKindUnset = 0,
    kPatternKindFloor = 1,
    kPatternKindWall = 2,
    kPatternKindRoof = 3,
    kPatternKindFence = 4,
    kPatternKindCanh = 5,
    kPatternKindTerrainPaint = 6,
};

// cITSPatternEntryBase (interface id 0xac8ce8f0): one entry of the pattern catalogue (wall and floor coverings, roofs,
// fences, terrain paints), a resource with the catalogue's facts about the pattern. 28 slots, all implemented by
// cTSPatternBase (vtable 0xeb4e10).
class cITSPatternEntryBase : public cIGZPersistResource {
public:
    static constexpr uint32_t kIid = 0xac8ce8f0;

    virtual cGZPersistResourceKey GetStringSetKey() = 0; // slot 12: the string set with the player-facing texts
    virtual PatternKind GetPatternKind() = 0;            // slot 13
    virtual const char *GetName() = 0;                   // slot 14
    virtual const char *GetDescription() = 0;            // slot 15
    virtual float GetNicenessMultiplier() = 0;           // slot 16
    virtual float GetCrapScore() = 0;                    // slot 17
    virtual uint32_t GetGuid() = 0;                      // slot 18
    virtual uint32_t GetVersion() = 0;                   // slot 19
    virtual uint32_t GetDeprecated() = 0;                // slot 20
    virtual uint32_t GetShowInCatalog() = 0;             // slot 21
    virtual uint32_t GetCost() = 0;                      // slot 22
    virtual void SaveToPropertySet(cIGZPropertySetString *set) = 0; // slot 23
    // Slot 24: `segment` is the database segment the set was read from (may be null); it resolves "this file" keys.
    virtual void LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment) = 0;
    virtual ~cITSPatternEntryBase() = default;                          // slot 25: the scalar deleting destructor
    virtual void CopyFrom(cITSPatternEntryBase *other) = 0;             // slot 26
    virtual bool SetStringSetKey(const cGZPersistResourceKey &key) = 0; // slot 27
};
