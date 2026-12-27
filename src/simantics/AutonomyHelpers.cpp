#include "simantics/AutonomyHelpers.h"

#include "game/vtable.h"
#include "app/AppInit.h"
#include "ifaces/BconTable.h"
#include "ifaces/KnownObjectSet.h"
#include "ifaces/SelectionLevels.h"
#include "ifaces/SimServiceA.h"
#include "ifaces/SimServiceD.h"
#include "ifaces/InteractionTableEntry.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cTSBehaviorTree.h"
#include "ifaces/cTSInteraction.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/BconTable.h"
#include "simantics/PrimPersonCommon.h"
#include "world/WorldService.h"

#include <map>

// The factor table: 4 x 4 floats (row = first level, column = second level), and the byte that says it has been filled. The
// cached service D is the world service's cell (world/WorldService.h).
TS2_OWNED_STATIC(float, 10dac68)[4 * 4];
TS2_OWNED_STATIC(uint8_t, 10dac5a);
// Whether the action string has been shown.
TS2_OWNED_STATIC(uint8_t, 10da96c);

namespace {

// Game option bit tested before anything else (0xb39490, __cdecl: the option mask has all the given bits).
constexpr uint32_t kOptionDisableScoreFactor = 0x80;

constexpr int kTableSide = 4;
constexpr uint32_t kFactorBconInstance = 0x141;
constexpr int32_t kFactorBconFirstEntry = 0x41;
constexpr int kFactorBconEntriesPerRow = 3;
constexpr int kFactorBconLastEntry = 0x4a;
constexpr float kBconPercentDivisor = 100.0f;
constexpr uint32_t kTreeFlagNoPreparation = 1; // header flag bit 0: the flags need no preparation for an owner
constexpr uint32_t kServiceDIdFirst = 0x4a037ee3;
constexpr uint32_t kServiceDIdSecond = 0x49ff7d6f;

// The cached service D, acquired like the other cached services (0x20ddfb): from the service object, stored without keeping
// the reference the acquiring local holds.
ifaces::SimServiceD *GetCachedServiceD()
{
    void **const cached = &ts2_rva_10cc45c;
    if (*cached == nullptr) {
        ScopedRef ref{nullptr};
        if (cIGZFrameWork *const service = RZFramework()) {
            using Acquire = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, void **);
            service->GetSystemService(kServiceDIdFirst, kServiceDIdSecond, &ref.mObject);
        }
        *cached = ref.mObject;
        ref.ReleaseObject();
    }
    return As<ifaces::SimServiceD>(*cached);
}

// Fills the factor table: all ones, then rows 1..3 / columns 1..3 from the BCON table (entry / 100) when it exists.
void InitialiseFactorTable()
{
    float *const table = ts2_rva_10dac68;
    for (int i = 0; i < kTableSide * kTableSide; ++i) table[i] = 1.0f;
    ts2_rva_10dac5a = 1;

    PHeld constants;
    constants.mArmed = true;
    if (GetBconTable(kFactorBconInstance, kBconTableInterfaceId, &constants.mObject) != 0) {
        int32_t entry = kFactorBconFirstEntry;
        float *row = table + kTableSide + 1;
        do {
            for (int column = 0; column < kFactorBconEntriesPerRow; ++column) {
                const int16_t value = As<ifaces::BconTable>(constants.mObject)->GetValue(static_cast<uint32_t>(entry));
                ++entry;
                row[column] = static_cast<float>(value) / kBconPercentDivisor;
            }
            row += kTableSide;
        } while (entry < kFactorBconLastEntry);
    }
    constants.ReleaseNow();
}

} // namespace

void __cdecl SetActionStringShown(uint32_t shown)
{
    ts2_rva_10da96c = static_cast<uint8_t>(shown);
}

uint8_t __cdecl WasActionStringShown()
{
    return ts2_rva_10da96c;
}

bool __stdcall InteractionTreeHasFlags(ifaces::cTSInteraction *interaction, uint32_t mask)
{
    ifaces::InteractionTableEntry *const entry = interaction->GetTableEntry();
    ifaces::TreeOwner *const owner = interaction->GetStackObject()->GetTreeOwner();
    const uint16_t treeId = entry->GetCheckTreeId();
    ifaces::cTSBehaviorTree *const tree = owner->GetTree(treeId);
    if (!tree) return false;

    uint8_t flags = tree->GetFlags();
    if ((flags & kTreeFlagNoPreparation) == 0) {
        // The key: the id sign-extended to 64 bits; for ids outside 0x100..0xfff the tree's identity joins the upper word.
        const int32_t signedId = static_cast<int16_t>(treeId);
        const uint32_t signBits = static_cast<uint32_t>(signedId >> 31);
        uint32_t upper = signBits;
        const uint32_t identity = owner->GetTreeIdentity(treeId);
        if (static_cast<uint16_t>(treeId - 0x100) > 0xeff) upper |= identity;
        const uint64_t key = (static_cast<uint64_t>(upper) << 32) | static_cast<uint32_t>(signedId);

        TreeFlagCache &known = ts2_rva_10dac2c;
        auto found = known.find(key);
        if (found != known.end()) {
            flags = found->second;
        } else {
            tree->Prepare(owner);
            flags = tree->GetFlags();
            found = known.find(key);
            if (found == known.end()) found = known.emplace(key, uint8_t(0)).first;
            found->second = flags;
        }
    }
    return (static_cast<uint8_t>(mask) & flags) != 0;
}

float GetStackObjectScoreFactor(ifaces::cTSObject *stackObject)
{
    if (static_cast<uint8_t>(appinit::HasOptionBits(kOptionDisableScoreFactor)) != 0) return 1.0f;

    if (ts2_rva_10dac5a == 0) InitialiseFactorTable();

    ifaces::KnownObjectSet *const known = GetCachedServiceD()->GetKnownObjects();
    uint8_t definitionKey[12];
    if (known->Contains(stackObject->GetDefinitionKey(definitionKey)) != 0) {
        if (ifaces::SelectionLevels *const selection = As<ifaces::SimServiceA>(TSGlobals())->GetSelection()) {
            const int32_t first = selection->GetFirstLevel();
            const int32_t second = selection->GetSecondLevel();
            // (The levels index the table unchecked.)
            return ts2_rva_10dac68[second + first * kTableSide];
        }
    }
    return 1.0f;
}
