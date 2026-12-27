#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "simantics/PrimS.h"
#include "simantics/PrimSCommon.h"
#include "simantics/PrimSpatialHelpers.h"
#include "simantics/SimGeometry.h"
#include "world/ObjectPlacement.h"    // 0x7e8c10
#include "world/WorldObjectQueries.h" // 0x7e3690
#include "world/WorldSupportChange.h"
#include "world/cWorldDB.h"
#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIPartitionManager.h"
#include "ifaces/cITSCASSystem.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSTreeStackElem.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSObjectDefSource.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"

#include <cstddef>
#include <cstdint>

using namespace primS;

// Opcode 0x2a, CreateObject (0x585a60).

namespace {

constexpr uint32_t kUiInterface = 0x5a69d3d5;
constexpr uint32_t kBindInterface = 0x99c7f5a;
constexpr uint32_t kCasSystemService = 0x4cf22ab5u;
constexpr uint32_t kCasSystemIid = 0x2cf22a9bu;
constexpr uint32_t kMsgCreatedObject = 0xaf6129b0u;

#pragma pack(push, 1)
struct CreateObjectParam {
    const void *mHeader; // +0x00
    uint32_t mGuid;      // +0x04
    uint8_t mPosKind;    // +0x08
    uint8_t mFlags;      // +0x09
    uint8_t mArgA;       // +0x0a
    uint8_t mReserved0B[2]; // +0x0b..+0x0c
    uint8_t mSlot;       // +0x0d
    uint8_t mExtraFlags; // +0x0e
};
#pragma pack(pop)
static_assert(offsetof(CreateObjectParam, mGuid) == 0x04, "CreateObjectParam layout");
static_assert(offsetof(CreateObjectParam, mPosKind) == 0x08, "CreateObjectParam layout");
static_assert(offsetof(CreateObjectParam, mFlags) == 0x09, "CreateObjectParam layout");
static_assert(offsetof(CreateObjectParam, mArgA) == 0x0a, "CreateObjectParam layout");
static_assert(offsetof(CreateObjectParam, mSlot) == 0x0d, "CreateObjectParam layout");
static_assert(offsetof(CreateObjectParam, mExtraFlags) == 0x0e, "CreateObjectParam layout");

// View of cTSObject up to mDefSource (+0x1c0).
struct CreateObjectSelf {
    uint8_t mPrefix[0x1c0];
    ifaces::cTSObjectDefSource *mDefSource; // +0x1c0
};
static_assert(offsetof(CreateObjectSelf, mDefSource) == 0x1c0, "CreateObjectSelf layout");

// A position: 16.16 fixed-point x and y, as the secondary subobject's slot 33 returns it.
struct Position {
    int32_t mX;
    int32_t mY;
};

// The three signed tile coordinates the placement service takes (0x7dcb60's result).
struct TilePosition {
    int32_t mX, mY, mZ;
};

} // namespace

uint32_t PrimSObject::Prim2A(void *frame, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const CreateObjectParam *>(param);
    auto *self = As<ifaces::cTSObject>(this);
    auto *globals = As<ifaces::cITSGlobals>(mContext);
    auto *registry = globals->GetNeighborManager();
    auto *table = globals->GetObjectTable();
    auto *stackFrame = As<ifaces::cTSTreeStackElem>(frame);
    const uint8_t flags = p->mFlags;
    auto *secondary = As<ifaces::cTSTreeSim>(&mSecondary);

    // ---- the object definition ------------------------------------------------------------------------------------
    void *definition;
    if (flags & 4) {
        const int16_t id = static_cast<int16_t>(stackFrame->GetStackObjectId());
        ifaces::cITSNeighbor *found = registry->GetNeighbor(static_cast<int32_t>(id), 0);
        if (!found) return 0;
        definition = found->GetPersonData();
        void *cache = CachedServiceGetter<ts2_rva_10cc8ec, kCasSystemService, kCasSystemIid>();
        if (cache) {
            const uint32_t value = found->GetPersonDataId();
            As<ifaces::cITSCASSystem>(cache)->HasPendingOutfitUpdate(value, 1);
        }
    } else if (flags & 0x40) {
        auto *list = globals->GetObjectDefTable();
        auto *holder = reinterpret_cast<const CreateObjectSelf *>(this)->mDefSource;
        const uint32_t key = holder->GetDefinitionKey();
        void *entry = list->FindRecord(key);
        definition = As<ifaces::TokenObjectInfo>(entry)->GetLinkedInfo();
    } else if (static_cast<int8_t>(flags) < 0) {
        auto *list = globals->GetObjectDefTable();
        const int32_t high = self->GetArgument(1);
        const uint32_t low = static_cast<uint16_t>(self->GetArgument(0));
        definition = list->FindRecord(low | (static_cast<uint32_t>(high) << 16));
    } else {
        auto *list = globals->GetObjectDefTable();
        definition = list->FindRecord(p->mGuid);
    }
    if (!definition) return 0;

    auto *selector = As<ifaces::cITSObjectSelector>(definition);
    if (selector->GetDefinition() != nullptr) {
        if (selector->GetDefinition()->GetField(9) == 0x10) Raise(0x90);
        if (selector->GetDefinition()->GetField(9) == 0x11) return 0;
    }

    // ---- where it goes --------------------------------------------------------------------------------------------
    int32_t z = self->GetCategory();
    Position pos = {0, 0};
    ifaces::cTSObject *source = nullptr;
    uint32_t dword = 0;
    bool place = true;
    uint32_t extra = 0xffffffffu;
    int32_t direction = -1;

    auto toPosition = [&](const Position *pt) {
        pos.mX = pt->mX;
        pos.mY = pt->mY;
    };
    auto frameObject = [&]() -> ifaces::cTSObject * {
        const int16_t id = static_cast<int16_t>(stackFrame->GetStackObjectId());
        return static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int32_t>(id)));
    };

    switch (static_cast<int8_t>(p->mPosKind)) {
    case 0: {
        const Position *pt = static_cast<const Position *>(self->GetFixedPosition());
        toPosition(pt);
        const int16_t facing = static_cast<int16_t>(self->GetAttribute(1));
        primspatial::FixedOffset2D offset;
        const primspatial::FixedOffset2D *o = offset.FromDirection(static_cast<int32_t>(facing));
        pos.mY += o->mY;
        pos.mX += o->mX;
        break;
    }
    case 1: {
        const Position *pt = static_cast<const Position *>(self->GetFixedPosition());
        source = self;
        toPosition(pt);
        break;
    }
    case 2: {
        const Position *pt = static_cast<const Position *>(self->GetFixedPosition());
        source = self;
        dword = 0;
        toPosition(pt);
        break;
    }
    case 3: {
        ifaces::cTSObject *target = frameObject();
        if (!target) return 0;
        z = target->GetCategory();
        const Position *pt = static_cast<const Position *>(target->GetFixedPosition());
        toPosition(pt);
        const int16_t facing = static_cast<int16_t>(target->GetAttribute(1));
        primspatial::FixedOffset2D offset;
        const primspatial::FixedOffset2D *o = offset.FromDirection(static_cast<int32_t>(facing));
        pos.mY += o->mY;
        pos.mX += o->mX;
        extra = target->GetOwnerId();
        break;
    }
    case 4:
    case 10: {
        ifaces::cTSObject *target;
        if (static_cast<int8_t>(p->mPosKind) == 4) {
            target = frameObject();
        } else {
            const int16_t id = self->GetArgument(0);
            target = static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int32_t>(id)));
        }
        source = target;
        if (!target) return 0;
        z = target->GetCategory();
        target->CopyFixedPosition(&pos);
        dword = p->mSlot;
        extra = target->GetOwnerId();
        break;
    }
    case 5: {
        const Position *pt = static_cast<const Position *>(self->GetFixedPosition());
        toPosition(pt);
        break;
    }
    case 6:
        z = 1;
        pos.mY = static_cast<int32_t>(0xffff0000u);
        pos.mX = static_cast<int32_t>(0xffff0000u);
        place = false;
        break;
    case 7: {
        if (!stackFrame->GetArgCount()) Raise(8);
        const int16_t id = static_cast<int16_t>(stackFrame->GetArg(0));
        auto *target = static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int32_t>(id)));
        if (!target) return 0;
        z = target->GetCategory();
        target->CopyFixedPosition(&pos);
        break;
    }
    case 8: {
        const int8_t index = static_cast<int8_t>(p->mArgA);
        if (index < 0) Raise(8);
        const uint32_t count = stackFrame->GetLocalCount();
        if (index >= static_cast<int32_t>(count)) Raise(8);
        const int16_t id = static_cast<int16_t>(stackFrame->GetLocal(static_cast<int32_t>(index)));
        auto *target = static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int32_t>(id)));
        if (!target) return 0;
        z = target->GetCategory();
        target->CopyFixedPosition(&pos);
        break;
    }
    case 9: {
        const int8_t slot = static_cast<int8_t>(p->mArgA);
        const int16_t read = static_cast<int16_t>(
            secondary->ReadOperand(0x19u, static_cast<uint32_t>(static_cast<uint16_t>(static_cast<int16_t>(slot))),
                                   nullptr, nullptr, nullptr, 0u, 0u));
        int32_t first = 0, second = -1;
        const int32_t facing = static_cast<int16_t>(self->GetAttribute(1));
        const int32_t octant = (facing + read) % 8;
        primspatial::SpatialChecks::RotateOctantPair(octant, &first, &second);
        const Position *pt = static_cast<const Position *>(self->GetFixedPosition());
        pos.mY = pt->mY + static_cast<int32_t>(static_cast<uint32_t>(first) << 16);
        pos.mX = pt->mX + static_cast<int32_t>(static_cast<uint32_t>(second) << 16);
        direction = (static_cast<int16_t>(self->GetAttribute(1)) + 4 + read) % 8;
        break;
    }
    default:
        break;
    }

    // ---- is the spot free -----------------------------------------------------------------------------------------
    uint8_t tile[3];
    tile[0] = static_cast<uint8_t>(pos.mY >> 16);
    tile[1] = static_cast<uint8_t>(pos.mX >> 16);
    tile[2] = static_cast<uint8_t>(z);
    TilePosition tilePos;
    simgeom::TileFromBytes(reinterpret_cast<int32_t *>(&tilePos), tile);
    auto *service = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    uint32_t leftover = 0; // the dword slot the flag below is later merged into (the loop's count, else stack garbage)

    if (flags & 1) {
        const int32_t count = service->CountObjects(reinterpret_cast<const nTSWorld::WorldTile *>(&tilePos));
        leftover = static_cast<uint32_t>(count);
        for (int32_t i = 0; i < count; ++i) {
            // 0x7e3690 (ours since lane 261126e): the world DB reads the tile's three coordinates only.
            auto *other = static_cast<ifaces::cTSObject *>(
                worldobjects::TileObject(i, reinterpret_cast<const nTSWorld::WorldTile *>(&tilePos), 1));
            if (other != nullptr && static_cast<void *>(other->GetObjectInfo()) == definition) return 0;
        }
    }
    if (flags & 8) {
        if (service->CountObjects(reinterpret_cast<const nTSWorld::WorldTile *>(&tilePos)) > 0) return 0;
    }

    nTSWorld::WorldPoint floatPos; // 0x7dcc50's result
    if (place) {
        if (!service->IsInside(reinterpret_cast<const nTSWorld::WorldTile *>(&tilePos))) return 0;
        simgeom::PositionToFloats(reinterpret_cast<float *>(&floatPos), reinterpret_cast<const int32_t *>(&pos), z);
        if (static_cast<uint16_t>(extra) != 0xffff) {
            auto *verifier = As<ifaces::cIPartitionManager>(service->GetPartitions());
            const uint16_t seen = static_cast<uint16_t>(verifier->GetRoomAtPosition(&floatPos, 2, 1));
            if (seen != static_cast<uint16_t>(extra)) return 0;
        }
    } else {
        simgeom::PositionToFloats(reinterpret_cast<float *>(&floatPos), reinterpret_cast<const int32_t *>(&pos), z);
    }

    if (direction != -1) {
        if (primspatial::SpatialChecks::GetTileWallMask(tile, direction) & 1) return 0;
    }

    // ---- make it --------------------------------------------------------------------------------------------------
    auto *maker = As<ifaces::GscObjectTable>(self->GetObjectModule());
    leftover = (leftover & ~0xffu) | (p->mExtraFlags & 1u);
    const uint16_t newId = static_cast<uint16_t>(maker->CreateObject(definition, leftover, 0, 0));
    if (newId == 0) return 0;
    auto *object = static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int32_t>(static_cast<int16_t>(newId))));

    if (flags & 0x20) {
        ifaces::cTSObject *reference = frameObject();
        if (reference) {
            const uint16_t wanted = reference->GetAttribute(1);
            if (object->GetAttribute(1) != wanted) {
                int32_t facing = simgeom::FacingToNotchOffset(static_cast<int32_t>(static_cast<int16_t>(wanted)));
                object->SetFacing(&facing, 1);
            }
        }
    }

    if (place) {
        if (object->ForwardsPrimitives()) {
            // A holder is cleared and released here in the original; it was empty.
        }
        simgeom::PositionToFloats(reinterpret_cast<float *>(&floatPos), reinterpret_cast<const int32_t *>(&pos), z);
        bool placed;
        if (source != nullptr) {
            placed = primspatial::SpatialChecks::CanSnapIntoSlot(object, source, dword, nullptr);
        } else {
            placed = ObjectPlacement::ValidatePosition(object, reinterpret_cast<const float *>(&floatPos), 0.0f, 0.0f, 0, 0);
        }
        if (!placed) {
            auto *remover = As<ifaces::GscObjectTable>(self->GetObjectModule());
            remover->DeleteObject(static_cast<uint32_t>(newId));
            return 0;
        }
        if (source != nullptr) object->PutInContainerSlot(source, static_cast<int32_t>(dword), 1);
        else object->SetPosition(reinterpret_cast<float *>(&floatPos), 0, 1);
        if (object->IsKind5Object()) {
            nTSWorld::PostObjectSupportChange(object, &floatPos, true);
        }
        if (object->ObjectKind() == 0x13) {
            // A message announcing the new object goes to the cached dispatcher.
            cRZMessage2Standard *message = new cRZMessage2Standard;
            Held held;
            held.AddRefAndHold(message);
            message->SetType(kMsgCreatedObject);
            message->SetVoid1(object);
            auto *dispatcher = As<ifaces::cIGZMessageServer2>(GetCachedMessageServer());
            dispatcher->MessageSend(held.mRef.mObject);
        }
    }

    // ---- bind it ----------------------------------------------------------------------------------------------------
    Held bound;
    object->QueryInterface(kBindInterface, &bound.mRef.mObject);
    if (flags & 4) {
        Held ignored;
        object->QueryInterface(kUiInterface, &ignored.mRef.mObject);
    }
    if (flags & 2) {
        if (flags & 0x10) Raise(0x36);
        auto *sub = As<ifaces::cTSTreeSim>(static_cast<uint8_t *>(bound.mRef.mObject) + 4);
        if (static_cast<int16_t>(sub->GetFrameCount()) > 0) {
            auto *target = As<ifaces::cITSTreeStackElem>(sub->GetFrameAt(0));
            if (target) {
                const uint16_t who = self->GetObjectId();
                target->SetArg(0, static_cast<uint32_t>(who));
                const uint16_t from = stackFrame->GetStackObjectId();
                As<ifaces::cTSTreeStackElem>(target)->SetStackObjectId(static_cast<uint32_t>(from));
            }
        }
    } else if (flags & 0x10) {
        auto *sub = As<ifaces::cTSTreeSim>(static_cast<uint8_t *>(bound.mRef.mObject) + 4);
        if (static_cast<int16_t>(sub->GetFrameCount()) > 0) {
            auto *target = As<ifaces::cITSTreeStackElem>(sub->GetFrameAt(0));
            if (target) {
                const uint16_t who = static_cast<uint16_t>(self->GetArgument(0));
                target->SetArg(0, static_cast<uint32_t>(who));
            }
        }
    }
    if (p->mExtraFlags & 2) {
        const int16_t slot = self->GetArgument(5);
        auto *linked = static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int32_t>(slot)));
        if (!linked) Raise(0xa);
        As<ifaces::cTSObject>(bound.mRef.mObject)->CopyMaterialOverridesFrom(linked);
    }
    stackFrame->SetStackObjectId(static_cast<uint32_t>(newId));
    return 1;
}
