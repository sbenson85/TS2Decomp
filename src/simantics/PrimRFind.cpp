#include "simantics/SimGeometry.h"
#include "simantics/PrimR.h"
#include "game/vtable.h"
#include "ifaces/cTSObject.h"

#include "simantics/AutonomyHelpers.h"
#include "simantics/PrimRCommon.h"
#include "simantics/PrimRFindDeleteHelpers.h"

#include "rz/GameAllocator.h"
#include "rz/StaticGetters.h"

#include "world/WorldService.h"
#include "world/cPartitionManager.h"
#include "world/cWallGraph.h"
#include "world/cWorldDB.h"

#include <cstring>
#include <limits>
#include <functional>
#include <unordered_set>
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cIEdithObjectFunction.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/GscObjectTable.h"

using namespace primr;

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x0e
// ---------------------------------------------------------------------------------------------------------

namespace {

// The set of object numbers the person may use: the toolchain's std::unordered_set of 32-bit numbers (the original's
// 0x57c3d0 builds it, 0x55db30 finds in it, 0x38eef0 and 0x1fcdb0 free its two blocks; those are library code,
// db/library-matches.jsonl, an instantiation with the identical layout). The own interface's slot 150 (still the
// original's code: cTSPerson 0x516fd0) fills it through the pointer we pass, with the game's insert (0x420bd0: 0xc-byte
// nodes, so a set, not a map) and rehash (0x42d860), which allocate and free through the allocator service (0x10c95d4
// slots 3 and 4). So its allocator is the game's: with std::allocator the game's rehash freed our operator-new bucket
// vector through the general allocator and crashed (lane WE, smoke b49f2793).
using VisitedNumbers = std::unordered_set<int32_t, std::hash<int32_t>, std::equal_to<int32_t>, GameAllocator<int32_t>>;
static_assert(sizeof(VisitedNumbers) == 0x20, "the original's set is 0x20 bytes");

struct VisitedSet {
    VisitedNumbers mSet;
    bool Contains(int32_t key) const { return mSet.find(key) != mSet.end(); }
};

// The room (partition) a candidate's tile centre lies in: 0 when the centre is outside every room.
int16_t RoomAtTileOf(ifaces::cTSObject *tileHolder)
{
    uint8_t tileBytes[4];
    tileHolder->GetTileBytes(tileBytes);
    int32_t tile[3];
    float centre[3];
    simgeom::TileFromBytes(tile, tileBytes);
    simgeom::TileCentre(centre, tile);
    nTSWorld::cIWorldDB *const world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    return world->GetPartitions()->GetRoomAtPosition(centre, 0, true);
}

} // namespace

uint32_t PrimRObject::Prim0E(void *frame, const PrimParamView *param)
{
    // The primitive's "kind" (param word +4) picks the object function to search for and a data cell to rate with.
    int32_t cell;     // -1: none
    int32_t function; // the function number of the objects searched for
    switch (static_cast<int16_t>(Word(param, 4))) {
    case 0: cell = 0x1f; function = 0x12; break;
    case 1: cell = 0x20; function = 0x13; break;
    case 2: cell = 0x21; function = 0x14; break;
    case 3: cell = 0x24; function = 0x15; break;
    case 6: cell = 0x25; function = 0x18; break;
    case 7: cell = 0x26; function = 0x19; break;
    case 8: cell = 0x1a; function = 0x1a; break;
    case 10: cell = 0x3d; function = 0xe; break;
    case 11: cell = 0x27; function = 0x1c; break;
    case 12: cell = 0x40; function = 0x10; break;
    case 13: cell = 0x41; function = 0x11; break;
    case 14: cell = 0xf; function = 0x1d; break;
    case 15: cell = -1; function = 0x1f; break;
    case 23: cell = -1; function = 0x2a; break;
    case 25: cell = -1; function = 0x2c; break;
    case 27: cell = -1; function = 0x35; break;
    default: return 0;
    }

    const int16_t personId = As<ifaces::cTSObject>(this)->GetArgument(0u);
    As<ifaces::cTSObject>(this)->GetArgument(1u); // (the answer is not used)
    void *operandObject = this;
    uint32_t number = 0xffffffffu;
    void *table = reinterpret_cast<void *>(As<ifaces::cITSGlobals>(mContext)->GetObjectTable());
    const uint8_t f6 = Byte(param, 6);
    if (f6 & 8) {
        const int16_t id = Read(Byte(param, 7), Word(param, 8), nullptr, nullptr);
        operandObject = As<ifaces::GscObjectTable>(table)->FindObject(static_cast<int32_t>(id));
        if (!operandObject) Raise(0x17);
    }
    if ((f6 & 4) || (f6 & 0x20)) {
        void *source = (f6 & 8) ? operandObject : this;
        number = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(source)->GetOwnerId()));
    }

    nTSWorld::cIWallGraph *positionService = nullptr;
    float position[3] = {-1.0f, -1.0f, 0.0f};
    if (f6 & 0x10) {
        nTSWorld::cIWorldDB *const service = worldsvc::GetWorldDB();
        positionService = service->GetPartitions()->GraphForKind(5);
        if (positionService) {
            if (!operandObject) Raise(0x17);
            uint8_t scratch[12];
            const float *p = static_cast<const float *>(As<ifaces::cTSObject>(operandObject)->GetDefinitionKey(scratch));
            std::memcpy(position, p, sizeof(position));
        }
    }

    float best = -std::numeric_limits<float>::max();
    const ObjectList *const list = static_cast<const ObjectList *>(
        As<ifaces::GscObjectTable>(mObjectRegistry)->GetObjectsOfFunction(static_cast<uint32_t>(function)));
    ObjectListIterator bestIt = list->end();

    VisitedSet visited;
    bool haveInterface = false;
    Held ownInterface;
    if (As<ifaces::cTSObject>(this)->QueryInterface(0x5a69d3d5u, &ownInterface.mRef.mObject)) {
        if (function != 0x35) {
            const int16_t mine = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetOwnerId());
            haveInterface = As<ifaces::cITSPerson>(ownInterface.Get())->FillAllowedOwnerIds(&visited.mSet, static_cast<int32_t>(mine)) != 0;
        }
        As<ifaces::cITSPerson>(ownInterface.Get())->SetSearching(0u);
    }

    // Bit 0 of the fourth operand word: only objects in the stack object's list qualify.
    const bool inStackList = (param->mOperands[3] & 1) != 0;
    const ShortVector *stackList = nullptr;
    if (inStackList) {
        const int16_t owner = As<ifaces::cTSObject>(this)->GetArgument(0u);
        void *object = As<ifaces::GscObjectTable>(table)->FindObject(static_cast<int32_t>(owner));
        if (!object) Raise(8);
        const uint16_t second = static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetArgument(1u));
        stackList = static_cast<const ShortVector *>(As<ifaces::cTSObject>(object)->GetCinematicTarget(static_cast<int32_t>(second)));
        if (!stackList) Raise(0x6c);
    }

    const float one = 1.0f;
    for (ObjectListIterator it = list->begin(); it != list->end(); ++it) {
        HeldElement candidate(it.Element());
        void *object = candidate.Get();
        // A candidate that fails a check is skipped (the lambda returns); one that passes all of them is rated.
        const auto consider = [&] {
            if (!object) return;
            if (As<ifaces::cTSObject>(object)->TestFlags(0x10000u)) return;
            if (As<ifaces::cTSObject>(object)->TestFlags(0x20000u)) return;
            if (As<ifaces::cTSObject>(object)->GetAttribute(0x38u) & 5) return;
            const uint32_t flags6b = As<ifaces::cTSObject>(object)->GetAttribute(0x6bu);
            if ((flags6b & 0xffff) != 0) {
                if (function != 0x1f) return;
                if ((flags6b & 0xff00) != 0x200) return;
            }
            if (haveInterface) {
                const int32_t id = static_cast<int16_t>(As<ifaces::cTSObject>(object)->GetOwnerId());
                if (!visited.Contains(id)) return;
            }
            if (function == 0x2a || function == 0x2c) {
                if (static_cast<int8_t>(f6) >= 0) {
                    if (static_cast<int16_t>(As<ifaces::cTSObject>(object)->GetAttribute(0x19u)) > 0) return;
                }
            } else {
                if (As<ifaces::cTSObject>(object)->IsAttribute8Bit5Set()) return;
                if (As<ifaces::cTSObject>(object)->IsBusy(static_cast<uint32_t>(static_cast<uint8_t>(~f6) >> 7))) return;
                if (As<ifaces::cTSObject>(object)->IsAttribute8Bit9Set()) return;
            }

            ifaces::cIEdithObjectFunctionTable *const type = As<ifaces::cTSObject>(object)->GetFunctionTable();
            ifaces::cIEdithObjectFunction *const entry = type->GetFunction(static_cast<uint32_t>(function));
            if (!entry) return;
            if (entry->GetTreeId() == 0 && entry->GetFalseTreeId() == 0) return;

            if (cell == -1) {
                As<ifaces::cTSObject>(this)->SetAttribute(0x42u, 0x32u);
            } else {
                const uint16_t value = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(object)->GetAttribute(static_cast<uint32_t>(cell))));
                As<ifaces::cTSObject>(this)->SetAttribute(0x42u, static_cast<uint32_t>(value));
                if (static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetAttribute(0x42u)) == 0) return;
            }

            if (entry->GetFalseTreeId() != 0) {
                // The secondary subobject's slot 15 checks the two objects can meet (eight arguments).
                const uint32_t operandNumber = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(operandObject)->GetObjectId()));
                const uint32_t entryNumber = static_cast<uint16_t>(entry->GetFalseTreeId());
                const uint32_t objectNumber = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(object)->GetObjectId()));
                ifaces::TreeOwner *const objectLink = As<ifaces::cTSObject>(object)->GetTreeOwner();
                // The secondary subobject (this + 4) is the object's tree simulator.
                void *sub = &mSecondary;
                if (!As<ifaces::cTSTreeSim>(sub)->CallTree(objectLink, objectNumber, entryNumber, operandNumber, 4u, nullptr, 0u, 0u)) return;
                if (function == 0x2a || function == 0x35) {
                    // ORIGINAL-BUG: the own-interface query's answer is not checked here either.
                    if (As<ifaces::cITSPerson>(ownInterface.Get())->IsPet()) {
                        const uint16_t value = As<ifaces::cTSObject>(object)->GetAttribute(0x70u);
                        As<ifaces::cTSObject>(this)->SetAttribute(0x42u, static_cast<uint32_t>(value));
                    }
                }
                if (static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetAttribute(0x42u)) == 0) return;
            }

            // Whether the candidate is acceptable by the primitive's selection flags.
            bool accepted;
            if (f6 & 1) {
                accepted = static_cast<uint16_t>(RoomAtTileOf(As<ifaces::cTSObject>(object))) == 0;
            } else if (f6 & 2) {
                accepted = static_cast<uint16_t>(RoomAtTileOf(As<ifaces::cTSObject>(object))) != 0;
            } else if (f6 & 4) {
                accepted = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(object)->GetOwnerId())) == static_cast<uint16_t>(number);
            } else if (f6 & 0x20) {
                accepted = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(object)->GetOwnerId())) != static_cast<uint16_t>(number);
            } else if (f6 & 0x40) {
                accepted = static_cast<int16_t>(As<ifaces::cTSObject>(object)->GetOwnerId()) == personId;
            } else if (inStackList) {
                const int32_t id = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(object)->GetOwnerId()));
                accepted = stackList->Contains(static_cast<int16_t>(id));
            } else {
                accepted = true;
            }
            if (!accepted) return;

            // The score: the rating cell, discounted by distance and weighted by the person's opinion.
            const int32_t rating = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetAttribute(0x42u));
            void *measurer = (f6 & 8) ? operandObject : this;
            const float distance = As<ifaces::cTSObject>(measurer)->GetDistanceScale(As<ifaces::cTSObject>(object), autonomy_tuning::DefaultDistance());
            float scale = distance / ts2_rva_1014400;
            scale = scale + one;
            float score = one / scale;
            score = score * static_cast<float>(rating);
            if (ownInterface.Get()) {
                ifaces::cITSPerson *const person = As<ifaces::cITSPerson>(ownInterface.Get());
                const float first = person->GetObjectBonus(As<ifaces::cTSObject>(object));
                const float second = person->GetInteractionFactor(As<ifaces::cTSObject>(object), nullptr);
                float combined = (first + one) * score;
                score = second * combined;
            }
            if (!(score > best)) return;
            if ((f6 & 0x10) && positionService) {
                uint8_t scratch[12];
                const float *other = static_cast<const float *>(As<ifaces::cTSObject>(object)->GetDefinitionKey(scratch));
                if (positionService->AnyWallCrosses(position, other, nullptr, nullptr, nullptr)) return;
            }
            best = score;
            bestIt = it;
        };
        consider();
    }

    if (bestIt != list->end()) {
        if (bestIt.Element()) {
            void *chosen = bestIt.Element();
            const uint16_t number47 = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(chosen)->GetObjectId()));
            As<ifaces::cTSTreeStackElem>(frame)->SetStackObjectId(static_cast<uint32_t>(number47));
            return 1;
        }
    }
    return 0;
}
