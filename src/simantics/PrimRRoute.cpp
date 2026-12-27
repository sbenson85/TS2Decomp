#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/ObjectRegistry.h"
#include "ifaces/PersonServices.h"
#include "ifaces/cEdithMTObjectFace.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIObject.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZRandom.h"
#include "simantics/PrimR.h"
#include "simantics/PrimRCommon.h"
#include "ts/cTSRoute.h"
#include "world/ObjectPlacement.h"

#include <cstring>

using namespace primr;

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x10
// ---------------------------------------------------------------------------------------------------------

namespace {

#pragma pack(push, 1)
struct Prim10Params {
    const void *mHeader;
    uint8_t mKind;
    uint8_t mDestLocalIndex;
    uint8_t mFlags;
    uint8_t mAllowedDirBlockMask;
    uint8_t mWalkerScope;
    uint16_t mWalkerId;
    uint8_t mDestScope;
    uint16_t mDestId;
    int16_t mSlotOrIndex;
};
#pragma pack(pop)
static_assert(offsetof(Prim10Params, mSlotOrIndex) == 0x0e, "Prim10Params layout");

// The routing request the walker is asked to plan (0x57c890 builds it, 0x24 bytes): where to, which way to face and
// a few flags.
struct RouteRequest {
    uint8_t mActive = 0;                 // +0x00
    uint8_t mPadAfterActive[3]{};
    int32_t mX = 0;                      // +0x04 (16.16 position)
    int32_t mY = 0;                      // +0x08
    int32_t mLevel = 0;                  // +0x0c
    int32_t mDirection = -1;             // +0x10 (-1: any)
    uint8_t mAllowFallback = 1;          // +0x14 cleared on retry when PlanRoute fails
    // The rest of the switches are TSObjectRouteRequest's (ts/cTSObject.h), read by cTSObject::PlanRoute (0x541890).
    uint8_t mAvoidOccupied = 1;          // +0x15
    uint8_t mAvoidWalls = 0;             // +0x16
    uint8_t mRespectByteTiles = 0;       // +0x17
    uint8_t mClearAttr2aBit8 = 0;        // +0x18
    uint8_t mUseMargin = 0;              // +0x19
    int16_t mApproachRotation = -1;      // +0x1a
    uint16_t mDestObjectId = 0;          // +0x1c (the constructor clears the dword)
    uint16_t mDestFacingNotch = 0;       // +0x1e
    uint8_t mAllowedDirectionsMask = 0xff; // +0x20
    uint8_t mPadAfterMask[3]{};
};
static_assert(sizeof(RouteRequest) == 0x24, "RouteRequest layout");
static_assert(offsetof(RouteRequest, mDestObjectId) == 0x1c, "RouteRequest layout");

struct RoutingSlotVec {
    void *const *begin;
    void *const *end;
};

constexpr uint32_t kIdRouteStart = 0xaf6129c0;
constexpr uint32_t kIdRouteDone = 0xaf6129b0;
constexpr float kFixedToFloat = 1.52587890625e-05f; // 0xdc87b8 (2^-16)

// A virtual-base reference (the `57c290` holder), released through the virtual base.
struct HeldVirtualBase {
    RZAutoRef mRef{nullptr};
    HeldVirtualBase() = default;
    HeldVirtualBase(const HeldVirtualBase &) = delete;
    ~HeldVirtualBase() noexcept { mRef.ReleaseVirtualBase(); }
};

// Posts a framework message (cRZMessage2Standard, 0x2c bytes) with `id` and `walker` as its value.
void PostMessageTo(ifaces::cTSObject *walker, uint32_t id)
{
    auto *message = new cRZMessage2Standard; // RZMemory; null when the allocation failed
    if (!message) return;
    Held holder;
    holder.mRef.mObject = message;
    message->AddRef(); // AddRef (the 0x57c2f0 holder constructor)
    auto *msg = static_cast<cIGZMessage2Standard *>(holder.Get());
    msg->SetType(id);
    msg->SetVoid1(walker);
    void *server = GetCachedMessageServer();
    As<ifaces::cIGZMessageServer2>(server)->MessageSend(holder.Get());
}

// The walker's route check (ObjectPlacement::Validate 0x7e8c60: the position, then the facing).
inline bool RouteAllowed(ifaces::cTSObject *walker, const float *position, int32_t facing)
{
    return ObjectPlacement::Validate(walker, position, &facing, 0.0f, 0.0f, 0, 0);
}

// The commit sequence after an accepted route.
void CommitRoute(ifaces::cTSObject *walker, float *position, int32_t facing)
{
    walker->BeginPlacementChange();
    walker->SetPosition(position, 0u, 1u);
    walker->SetFacing(&facing, 1u);
    walker->EndPlacementChange();
}

} // namespace

uint32_t PrimRObject::Prim10(void *frame, const PrimParamView *param)
{
    const auto *p = reinterpret_cast<const Prim10Params *>(param);
    // The goal: a 16.16 position and a floor; the default is (1.0, 1.0) on floor 1.
    uint32_t goalX = 0x10000, goalY = 0x10000;
    int32_t goalLevel = 1;

    auto *table = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
    const uint8_t paramFlags = p->mFlags;
    void *walker; // the object that walks
    void *dest;   // the object walked to, or this
    if (!(paramFlags & 8)) {
        walker = table->FindObject(static_cast<int32_t>(static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId())));
        if (!walker) Raise(0x15);
        if (paramFlags & 1) {
            const uint32_t index = p->mDestLocalIndex;
            if (index >= As<ifaces::cTSTreeStackElem>(frame)->GetLocalCount()) Raise(0x33);
            const int16_t id = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetLocal(index));
            dest = table->FindObject(static_cast<int32_t>(id));
            if (!dest) Raise(0x17);
            const uint32_t *position = reinterpret_cast<const uint32_t *>(As<ifaces::cTSObject>(dest)->GetFixedPosition());
            goalX = position[0];
            goalY = position[1];
            goalLevel = As<ifaces::cTSObject>(dest)->GetCategory();
        } else {
            dest = this;
        }
    } else {
        const int16_t first = Read(p->mWalkerScope, p->mWalkerId, nullptr, nullptr);
        walker = table->FindObject(static_cast<int32_t>(first));
        if (!walker) Raise(0x17);
        const int16_t second = Read(p->mDestScope, p->mDestId, nullptr, nullptr);
        dest = table->FindObject(static_cast<int32_t>(second));
        if (!dest) Raise(0x17);
        const uint32_t *position = reinterpret_cast<const uint32_t *>(As<ifaces::cTSObject>(dest)->GetFixedPosition());
        goalX = position[0];
        goalY = position[1];
        goalLevel = As<ifaces::cTSObject>(dest)->GetCategory();
    }

    auto *walkerObj = As<ifaces::cTSObject>(walker);
    if (walkerObj->TestFlags(0x10000u)) return 0;
    if (walkerObj->TestFlags(0x20000u)) return 0;
    if (As<ifaces::cITSObjectDefinition>(walkerObj->GetAttributeTable())->GetField(9u) == 0x13) PostMessageTo(walkerObj, kIdRouteStart);

    {
        HeldVirtualBase tracer;
        if (walkerObj->QueryModelInterface(0xfa1c39f7u, 0x5d4f2bc3u, &tracer.mRef.mObject)) {
            // The object's virtual-base subobject (the second entry of its virtual-base table).
            uint8_t *object = static_cast<uint8_t *>(tracer.mRef.mObject);
            const uint8_t *vbTable = *reinterpret_cast<uint8_t *const *>(object + 4);
            const int32_t offset = *reinterpret_cast<const int32_t *>(vbTable + 8);
            void *sub = object + offset + 4;
            As<ifaces::cIObject>(sub)->OnEvent(1u, const_cast<char *>("OnTryElement"));
        }
    }

    const uint8_t kind = p->mKind;

    if (kind == 1) {
        const uint8_t wasAvailable = walkerObj->IsAvailable();
        const uint8_t forwards = walkerObj->ForwardsPrimitives();
        if (forwards) {
            Held trace;
            if (As<ifaces::cEdithMTObjectFace>(walker)->QueryInterface(0x5a6216f6u, &trace.mRef.mObject)) {
                auto *mt = As<ifaces::cEdithMTObjectFace>(trace.Get());
                if (mt->HasAdjacencyTree()) mt->LeaveGroupAndRefreshAdjacency();
            }
        }
        walkerObj->RemoveFromContainerSlot(1u, 0u);
        if (wasAvailable && !forwards) {
            Held own;
            if (walkerObj->QueryInterface(0x5a69d3d5u, &own.mRef.mObject)) {
                // 0x4284e0: tells the game when no Sim is left that could be played.
                As<ifaces::ObjectRegistry>(mObjectRegistry)->NotifyIfNoSelectablePersons(own.Get());
            }
        }
        return 1;
    }

    // The kinds that walk a path of the destination's (a list of waypoints with headings).
    if (kind == 5 || kind == 6 || kind == 7 || kind == 8) {
        int32_t number;
        if (kind == 8) {
            number = p->mSlotOrIndex;
            if (number < 0) Raise(0x1b);
            auto *holder = As<ifaces::ObjectModule>(As<ifaces::cTSObject>(dest)->GetObjectModule());
            const auto *slots = static_cast<const RoutingSlotVec *>(holder->GetRoutingSlots());
            const uint32_t count = static_cast<uint32_t>(slots->end - slots->begin);
            if (static_cast<uint32_t>(number) >= count) Raise(0x1b);
        } else {
            if (kind == 5 || kind == 6) {
                const int32_t slot = p->mSlotOrIndex;
                if (slot < 0) Raise(8);
                auto *elem = As<ifaces::cTSTreeStackElem>(frame);
                if (kind == 5) {
                    if (slot >= elem->GetArgCount()) Raise(8);
                    number = static_cast<int16_t>(elem->GetArg(slot));
                } else {
                    if (slot >= elem->GetLocalCount()) Raise(8);
                    number = static_cast<int16_t>(elem->GetLocal(slot));
                }
            } else {
                number = p->mSlotOrIndex;
            }
            if (number < 0 || number >= static_cast<int32_t>(As<ifaces::cTSObject>(dest)->GetRoutingSlotCount())) Raise(0x1b);
        }
        void *waypoints;
        if (kind == 8) {
            auto *holder = As<ifaces::ObjectModule>(As<ifaces::cTSObject>(dest)->GetObjectModule());
            const auto *slots = static_cast<const RoutingSlotVec *>(holder->GetRoutingSlots());
            waypoints = slots->begin[number];
        } else {
            waypoints = As<ifaces::cTSObject>(dest)->GetRoutingSlot(static_cast<uint32_t>(number));
        }
        if (!waypoints) return 0;

        Held steps;
        As<ifaces::cIGZCOM>(GZCOM())->GetClassObject(cTSRoute::kClassId, cITSRoute::kIid, &steps.mRef.mObject);
        auto *route = static_cast<cITSRoute *>(steps.Get());
        route->InitRoute(static_cast<cIGZUnknown *>(walker), static_cast<cIGZUnknown *>(dest),
                         static_cast<cIGZUnknown *>(dest), static_cast<cIGZUnknown *>(waypoints), 0u, 0u, 1u);
        route->BuildGoals();
        route->SortGoals();
        int32_t index = 0;
        if (route->GetGoalCount() > 0) {
            do {
                cTSRouteGoal *item = route->GetGoal(index);
                uint32_t heading = static_cast<uint16_t>(route->ComputeGoalHeading(item));
                // The waypoint's position in floats (0x7dcc50): two 16.16 values and the floor minus one.
                float position[3];
                position[0] = static_cast<float>(item->mPosition.mX) * kFixedToFloat;
                position[1] = static_cast<float>(item->mPosition.mY) * kFixedToFloat;
                const int32_t level = static_cast<int32_t>(item->mLevel) - 1;
                std::memcpy(&position[2], &level, sizeof(level));
                if (static_cast<uint16_t>(heading) == 0xffff) {
                    // No heading given: try the eight, starting from a random one.
                    void *generator = As<ifaces::PersonServices>(mOwner)->GetRandom();
                    const uint32_t drawn = static_cast<cRZRandom *>(generator)->RandomUint32Uniform(8);
                    const int32_t start = static_cast<int16_t>(static_cast<uint16_t>(drawn));
                    const int32_t destFacing = As<ifaces::cTSObject>(dest)->GetFacingNotch();
                    (void)walkerObj->GetFacingNotch(); // queried by original, result unused
                    const uint32_t allowedMask = static_cast<uint8_t>(~p->mAllowedDirBlockMask);
                    for (int16_t i = 0; i < 8; ++i) {
                        const int32_t offset = (static_cast<int32_t>(i) + start) % 8;
                        const int32_t dir = (offset + destFacing) % 8;
                        const int32_t maskBit = (8 - offset) % 8;
                        if (allowedMask & (1u << (maskBit & 31))) {
                            if (walkerObj->ForwardsPrimitives() || static_cast<int16_t>(walkerObj->GetAttribute(0x17u)) > 1) {
                                if (dir & 1) continue;
                            }
                            const int32_t facing = dir;
                            if (RouteAllowed(walkerObj, position, facing)) {
                                CommitRoute(walkerObj, position, facing);
                                return 1;
                            }
                        }
                    }
                } else {
                    const int32_t facing = (10 - static_cast<int16_t>(heading)) % 8;
                    bool skip = false;
                    if (walkerObj->ForwardsPrimitives() || static_cast<int16_t>(walkerObj->GetAttribute(0x17u)) > 1) {
                        if (facing & 1) skip = true;
                    }
                    if (!skip && RouteAllowed(walkerObj, position, facing)) {
                        CommitRoute(walkerObj, position, facing);
                        return 1;
                    }
                }
                ++index;
            } while (index < route->GetGoalCount());
        }
        return 0;
    }

    // The remaining kinds plan a single route to the goal. Kinds 3 and 4 face the destination's heading (kind 4
    // the opposite way) and fail at once if the route is refused; the others try again with the first flag cleared.
    RouteRequest request;
    request.mActive = 1;
    request.mX = static_cast<int32_t>(goalX);
    request.mY = static_cast<int32_t>(goalY);
    request.mLevel = goalLevel;
    request.mAvoidOccupied = ((paramFlags >> 1) & 1) ^ 1;
    request.mRespectByteTiles = (paramFlags >> 2) & 1;
    request.mClearAttr2aBit8 = (paramFlags >> 4) & 1;
    request.mUseMargin = (paramFlags >> 5) & 1;
    request.mAvoidWalls = paramFlags >> 7;
    request.mAllowedDirectionsMask = static_cast<uint8_t>(~p->mAllowedDirBlockMask);
    float outPosition[3] = {-1.0f, -1.0f, 0.0f};

    if (kind == 3 || kind == 4) {
        if (!dest) Raise(0x3d);
        int32_t facing = static_cast<int16_t>(As<ifaces::cTSObject>(dest)->GetAttribute(1u));
        if (kind == 4) facing = (facing + 2) % 8;
        request.mDirection = facing;
        request.mDestObjectId = static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(dest)->GetObjectId()));
        request.mDestFacingNotch = static_cast<uint16_t>(As<ifaces::cTSObject>(dest)->GetFacingNotch());
        request.mApproachRotation = -1;
        uint32_t flags = 0;
        if (!walkerObj->PlanRoute(&request, outPosition, &flags)) return 0;
        if (walkerObj->ForwardsPrimitives() || static_cast<int16_t>(walkerObj->GetAttribute(0x17u)) > 1) {
            if (flags & 1) return 0;
        }
        if (!RouteAllowed(walkerObj, outPosition, static_cast<int32_t>(flags))) return 0;
        CommitRoute(walkerObj, outPosition, static_cast<int32_t>(flags));
        return 1;
    }

    request.mDestObjectId = dest ? static_cast<uint16_t>(static_cast<int16_t>(As<ifaces::cTSObject>(dest)->GetObjectId())) : 0;
    request.mDestFacingNotch = dest ? static_cast<uint16_t>(As<ifaces::cTSObject>(dest)->GetFacingNotch()) : 0;
    if (paramFlags & 0x40) request.mApproachRotation = static_cast<int16_t>((static_cast<int16_t>(As<ifaces::cTSObject>(dest)->GetAttribute(1u)) % 8) + 8);
    else request.mApproachRotation = -1;

    uint32_t flags = 0;
    bool ok = walkerObj->PlanRoute(&request, outPosition, &flags);
    if (!ok) {
        if (kind == 2) return 0;
        request.mAllowFallback = 0;
        ok = walkerObj->PlanRoute(&request, outPosition, &flags);
        if (!ok) return 0;
    }
    if (walkerObj->ForwardsPrimitives() || static_cast<int16_t>(walkerObj->GetAttribute(0x17u)) > 1) {
        if (flags & 1) return 0;
    }
    if (!RouteAllowed(walkerObj, outPosition, static_cast<int32_t>(flags))) return 0;
    CommitRoute(walkerObj, outPosition, static_cast<int32_t>(flags));

    if (walkerObj->ObjectKind() == 2) {
        auto *tableAgain = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
        if (tableAgain->GetSelectedPerson() == nullptr) {
            Held own;
            if (walkerObj->QueryInterface(0x5a69d3d5u, &own.mRef.mObject)) tableAgain->SetSelectedPerson(own.Get());
        }
    }
    if (As<ifaces::cITSObjectDefinition>(walkerObj->GetAttributeTable())->GetField(9u) == 0x13) PostMessageTo(walkerObj, kIdRouteDone);
    return 1;
}
