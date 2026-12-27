// A cTSObject's placement search and reset/removal-notification slots (Slice 13a, lane 261220x):
//   slot 186 PlanRoute (0x541890)
//   slot 204 TryStartQueuedAction (0x52e0f0)
// and their helpers:
//   FillWordRange (0x52c3d0)
//   ReallocateWordArrayExact (0x47b8f0)
//
// Field map and conventions: src/ts/cTSObject.h. Calls on objects go through typed interfaces, matching the original's
// virtual dispatch order, allocator boundaries (CRT operator new[]/delete[] for mOwnerTable1/2 and outer vector
// buffers; GZServiceAllocator for TSObjectWordArray element buffers), and refcount balance.
#include "ts/cTSObject.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cEdithObject.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZRandom.h"
#include "simantics/PrimMid.h"
#include "simantics/PrimSpatialHelpers.h"
#include "simantics/SimGeometry.h"
#include "ts/cITSSlot.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSStringSet.h"
#include "ui/cTSMainToolbar.h"
#include "world/ObjectPlacement.h"
#include "world/WorldCatalog.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWallGraph.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

namespace {

constexpr int32_t kRoomKind = 2;
constexpr int32_t kWallGraphKind = 5;
constexpr uint32_t kPlacementFlagsAttr = 0x2a;
constexpr uint32_t kAttr17 = 0x17;
constexpr uint32_t kOwnerTable2CountAttr = 0x4f;
constexpr uint32_t kAttrIopl1TargetId = 0x5a;
constexpr uint32_t kAttrIopl2TargetId = 0x5f;
constexpr uint32_t kAttr2aBit8Mask = 0x100u;

constexpr uint32_t kFlagInReset = 0x40000u;
constexpr uint32_t kFlagDeleting = 0x10000u;
constexpr uint32_t kFlagPendingDelete = 0x20000u;
constexpr uint32_t kFlagSlotInvalid = 0x40u;
constexpr uint32_t kStateBit6Mask = 1u << 6;

constexpr uint32_t kDefFieldOwnerTable1Count = 0x3a;
constexpr uint32_t kDefFieldObjectArrayCount = 0x3b;
constexpr int32_t kMinOwnerTable1Count = 8;
constexpr size_t kMinObjectArrayCapacity = 16;

constexpr uint32_t kStringSetResourceType = 0x53545223u; // 'STR#'
constexpr uint32_t kStringSetInstance = 0x100u;
constexpr uint32_t kCompanionDefinitionGuid = 0xec987278u;

constexpr uint32_t kAllQuadrantsMask = 0xfu;
constexpr float kFixedToFloat = 1.0f / 65536.0f;
constexpr float kFloatToFixed = 65536.0f;

// RAII reference holder for ifaces::cTSObject (AddRef slot 1 / Release slot 2).
class HeldTSObject {
public:
    HeldTSObject() = default;
    ~HeldTSObject()
    {
        if (mObject) mObject->Release();
    }
    HeldTSObject(const HeldTSObject &) = delete;
    HeldTSObject &operator=(const HeldTSObject &) = delete;

    void AttachAddRef(ifaces::cTSObject *obj)
    {
        mObject = obj;
        if (mObject) mObject->AddRef();
    }

    ifaces::cTSObject *Get() const { return mObject; }

private:
    ifaces::cTSObject *mObject = nullptr;
};

int8_t ClampTileCoord(int32_t fixedCoord, int32_t maxDim)
{
    int8_t coord = static_cast<int8_t>(fixedCoord >> 16);
    if (static_cast<int32_t>(coord) >= maxDim - 1) coord = static_cast<int8_t>(maxDim - 2);
    if (coord < 1) coord = 1;
    return coord;
}

// Advances one step around the square ring centred at (0, 0) (shared by diagonal spiral arms 1, 3, 5, 7).
void StepSquareRing(int32_t &dx, int32_t &dy)
{
    const int32_t negDy = -dy;
    if (dx <= negDy && dx < dy) {
        --dy;
    } else if (dx > dy) {
        if (dx < negDy) {
            ++dx;
        } else {
            ++dy;
        }
    } else if (dx > negDy) {
        --dx;
    } else if (dx >= dy && dx < negDy) {
        ++dx;
    }
}

// Advances (dx, dy) one tile along the spiral chosen by `approachDir` (0..7 or default).
void StepSpiral(int16_t approachDir, int32_t &dx, int32_t &dy)
{
    switch (approachDir) {
    case 0:
        if (dx <= dy && dx >= -dy) {
            --dx;
        } else if (dx <= -dy && dx < dy) {
            --dy;
        } else if (dx > dy) {
            if (dx < -dy) {
                ++dx;
            } else {
                ++dy;
            }
        } else if (dx >= dy && dx < -dy) {
            ++dx;
        }
        break;
    case 1:
        if (dy == 0 && dx == 0) {
            dy = 1;
            dx = -1;
        } else {
            StepSquareRing(dx, dy);
            if (dy >= 0 && dy == -dx) {
                ++dy;
                --dx;
            }
        }
        break;
    case 2:
        if (dx >= dy && dx >= -dy) {
            ++dy;
        } else if (dx <= -dy && dx < dy) {
            --dy;
        } else if (dx <= dy && dx > -dy) {
            --dx;
        } else if (dx >= dy && dx < -dy) {
            ++dx;
        }
        break;
    case 3:
        if (dy == 0 && dx == 0) {
            dy = 1;
            dx = 1;
        } else {
            StepSquareRing(dx, dy);
            if (dy >= 0 && dy == dx) {
                ++dy;
                ++dx;
            }
        }
        break;
    case 4:
        if (dx >= dy && dx <= -dy) {
            ++dx;
        } else if (dx <= -dy && dx < dy) {
            --dy;
        } else if (dx > dy) {
            if (dx >= -dy) ++dy;
        } else if (dx > -dy) {
            --dx;
        }
        break;
    case 5:
        if (dy == 0 && dx == 0) {
            dy = -1;
            dx = 1;
        } else {
            StepSquareRing(dx, dy);
            if (dy <= 0 && dy == -dx) {
                --dy;
                ++dx;
            }
        }
        break;
    case 6:
        if (dx > -dy) {
            if (dx > dy) {
                ++dy;
            } else {
                --dx;
            }
        } else if (dx > dy) {
            if (dx >= -dy) {
                ++dy;
            } else {
                ++dx;
            }
        } else {
            --dy;
        }
        break;
    case 7:
        if (dy == 0 && dx == 0) {
            dy = -1;
            dx = -1;
        } else {
            StepSquareRing(dx, dy);
            if (dy <= 0 && dy == dx) {
                --dy;
                --dx;
            }
        }
        break;
    default:
        if (dx > dy) {
            if (dx < -dy) {
                ++dx;
            } else {
                ++dy;
            }
        } else if (dx > -dy) {
            --dx;
        } else {
            --dy;
        }
        break;
    }
}

// Checks whether a valid placement at (dx == 0, dy == 0) disagrees with `approachDir`'s octant; if so, nudges the
// search base tile one step along `approachDir` (clamped to [1, maxDim - 2]) and returns true when the tile changed.
bool TryNudgeInitialTile(int32_t dx, int32_t dy, int16_t approachDir, const SimFixedPoint &originFixed,
                         int32_t originLevel, int32_t maxDim, const nTSWorld::WorldPoint &candPos, int8_t tileBytes[3],
                         int32_t baseTile[3])
{
    if (dx != 0 || dy != 0 || approachDir < 0) return false;

    SimFixedPoint candFixed;
    worldmath::FloatsToFixed16(&candFixed.mX, &candPos.x);
    if (originFixed.Octant(&candFixed) == static_cast<int32_t>(approachDir)) return false;

    primspatial::FixedOffset2D step{};
    step.FromDirection(static_cast<int32_t>(approachDir));
    const int32_t shiftedY =
        static_cast<int32_t>((static_cast<float>(originFixed.mY) * kFixedToFloat +
                              static_cast<float>(step.mY) * kFixedToFloat) *
                             kFloatToFixed);
    const int32_t shiftedX =
        static_cast<int32_t>((static_cast<float>(originFixed.mX) * kFixedToFloat +
                              static_cast<float>(step.mX) * kFixedToFloat) *
                             kFloatToFixed);

    const int8_t newY = ClampTileCoord(shiftedY, maxDim);
    const int8_t newX = ClampTileCoord(shiftedX, maxDim);
    const int8_t newLevel = static_cast<int8_t>(originLevel);
    if (tileBytes[0] == newY && tileBytes[1] == newX && tileBytes[2] == newLevel) return false;

    tileBytes[0] = newY;
    tileBytes[1] = newX;
    tileBytes[2] = newLevel;
    simgeom::TileFromBytes(baseTile, reinterpret_cast<const uint8_t *>(tileBytes));
    return true;
}

// 1-based object registry lookup: returns AddRef'd resolved object, or null when out of range / empty.
void ResolveRegistryObject(ObjectRegistry *registry, int16_t objectId, HeldTSObject &out)
{
    const int32_t id = static_cast<int32_t>(objectId);
    if (id <= 0) return;
    const size_t count = static_cast<size_t>(registry->mObjectsEnd - registry->mObjectsBegin);
    if (static_cast<uint32_t>(id) > count) return;
    auto *const entry = static_cast<ifaces::cTSObject *>(registry->mObjectsBegin[id - 1]);
    if (!entry) return;
    out.AttachAddRef(entry->GetResolvedObject());
}

} // namespace

// ---- 0x52c3d0: FillWordRange ----

void __cdecl cTSObject::FillWordRange(int16_t *first, int16_t *last, const int32_t *value)
{
    if (*value == 0) {
        const uintptr_t bytes =
            (reinterpret_cast<uintptr_t>(last) - reinterpret_cast<uintptr_t>(first)) & ~uintptr_t{1};
        std::memset(first, 0, bytes);
        return;
    }
    for (; first != last; ++first) {
        *first = static_cast<int16_t>(*value);
    }
}

// ---- 0x47b8f0: ReallocateWordArrayExact ----

void __fastcall cTSObject::ReallocateWordArrayExact(TSObjectWordArray *array, void * /*edx*/,
                                                    const uint32_t *newCapacity)
{
    struct RawShortVec {
        int16_t *first;
        int16_t *last;
        int16_t *end;
    };
    static_assert(sizeof(RawShortVec) == sizeof(TSObjectWordArray), "TSObjectWordArray raw layout");

    auto *const raw = reinterpret_cast<RawShortVec *>(array);
    const ptrdiff_t size = raw->last - raw->first;
    GZServiceAllocatorBase alloc{};
    auto *const newBuf = static_cast<int16_t *>(GZServiceAllocatorBase::AllocateShorts(alloc, *newCapacity));

    int16_t *dst = newBuf;
    for (int16_t *src = raw->first; src != raw->last; ++src, ++dst) {
        *dst = *src;
    }

    const uint32_t cap = *newCapacity;
    if (raw->first != nullptr) {
        FreeThroughAllocatorService(raw->first, static_cast<uint32_t>(raw->end - raw->first));
    }
    raw->first = newBuf;
    raw->last = newBuf + size;
    raw->end = newBuf + cap;
}

// ---- slot 186 (0x541890): PlanRoute ----

bool cTSObject::PlanRoute(const RouteRequest *request, nTSWorld::WorldPoint *outPosition, int32_t *outFacing)
{
    auto *const self = As<ifaces::cTSObject>(this);
    const int32_t searchDir = request->mDirection;

    auto *const world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    int32_t maxDim = static_cast<int32_t>(world->GetWidthF());
    if (static_cast<float>(maxDim) < world->GetHeightF()) {
        maxDim = static_cast<int32_t>(world->GetHeightF());
    }

    int32_t chosenFacing = static_cast<int32_t>(self->GetFacingNotch());
    const int32_t maxMisses = maxDim << 3;

    SimFixedPoint originFixed{0, 0};
    int32_t originLevel = 1;
    if (request->mHasOrigin != 0) {
        originFixed.mX = request->mX;
        originFixed.mY = request->mY;
        originLevel = request->mLevel;
    }

    float originFloat[3];
    simgeom::PositionToFloats(originFloat, &originFixed.mX, originLevel);

    nTSWorld::cIWallGraph *wallGraph = nullptr;
    if (request->mAvoidWalls != 0) {
        wallGraph = world->GetPartitions()->GraphForKind(kWallGraphKind);
    }

    int8_t tileBytes[3] = {
        ClampTileCoord(originFixed.mY, maxDim),
        ClampTileCoord(originFixed.mX, maxDim),
        static_cast<int8_t>(originLevel),
    };

    int32_t baseTile[3];
    simgeom::TileFromBytes(baseTile, reinterpret_cast<const uint8_t *>(tileBytes));
    float startTileFloat[3];
    worldmath::TileBytesToFloats(startTileFloat, tileBytes);

    const uint16_t startRoom =
        static_cast<uint16_t>(world->GetPartitions()->GetRoomAtPosition(startTileFloat, kRoomKind, true));

    bool liftAboveDeck = false;
    if (std::bit_cast<int32_t>(startTileFloat[2]) < 0) {
        self->GetAttribute(kPlacementFlagsAttr); // asked by original before checking mSameRoom
        if (request->mSameRoom == 0) {
            worldmath::TileQuadrant quad{};
            worldmath::PositionToTileQuadrant(&quad, startTileFloat);
            const nTSWorld::WorldTile quadTile{quad.x, quad.y, quad.level, static_cast<int8_t>(quad.quadrant), {}};
            const uint32_t deck = world->GetDeckFoundation(&quadTile);
            if (worldcatalog::IsDeckFoundation(&deck)) liftAboveDeck = true;
        }
    }

    const uint16_t savedAttr2a = self->GetAttribute(kPlacementFlagsAttr);
    if (request->mClearAttr2aBit8 != 0) {
        self->SetAttribute(kPlacementFlagsAttr, savedAttr2a & ~kAttr2aBit8Mask);
    }

    int16_t approachDir = request->mApproachRotation;
    if (approachDir >= 0) {
        approachDir = static_cast<int16_t>(approachDir % 8);
    }

    const float margin = request->mUseMargin != 0 ? 1.0f : 0.0f;

    int32_t dx = 0;
    int32_t dy = 0;
    int32_t missCount = 0;
    int32_t lineStep = 0;
    bool found = false;

    while (missCount < maxMisses) {
        nTSWorld::WorldTile tile{baseTile[0] + dx, baseTile[1] + dy, baseTile[2], 0, {}};
        bool byteTileOk = true;
        bool advance = true;

        if (!world->IsInside(&tile)) {
            ++missCount;
        } else {
            missCount = 0;
            if (liftAboveDeck && !world->HasAnyFloorOrGround(&tile, kAllQuadrantsMask, true)) {
                ++tile.level;
            }

            auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
            nTSWorld::WorldPoint candPos{
                static_cast<float>(tile.x) + 0.5f,
                static_cast<float>(tile.y) + 0.5f,
                tile.level,
            };

            const worlditer::TileCoord coord{tile.x, tile.y, tile.level};
            bool tileBlocked = world->GetPartitions()->WallOnDiagonal(&coord);

            if (!tileBlocked && request->mAvoidOccupied != 0) {
                const int32_t objCount = world->CountObjects(&tile);
                for (int32_t i = 0; i < objCount; ++i) {
                    auto *const occupant = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(i, &tile, 1));
                    if (occupant != nullptr && occupant != self && !occupant->UnidentifiedSlot144()) {
                        tileBlocked = true;
                        break;
                    }
                }
            }

            if (!tileBlocked && request->mAvoidWalls != 0 && wallGraph != nullptr) {
                if (wallGraph->AnyWallCrosses(originFloat, &candPos.x, nullptr, nullptr, nullptr)) {
                    tileBlocked = true;
                }
            }

            if (!tileBlocked && request->mSameRoom != 0) {
                const int16_t candRoom = world->GetPartitions()->GetRoomAtPosition(&candPos.x, kRoomKind, true);
                // Original compares sign-extended int16_t candRoom against zero-extended uint16_t startRoom (0x541d18).
                if (static_cast<int32_t>(candRoom) != static_cast<int32_t>(startRoom)) {
                    tileBlocked = true;
                }
            }

            if (!tileBlocked && request->mRespectByteTiles != 0 && !toolbar->AreTilesUnlocked() &&
                world->GetByteTile(&tile)) {
                tileBlocked = true;
            }

            if (!tileBlocked) {
                if (outFacing != nullptr && request->mAllowedDirectionsMask != 0) {
                    cRZRandom *const rng = static_cast<cITSSimSystem *>(mServiceC.Get())->GetRandom();
                    const int32_t startDir = static_cast<int16_t>(rng->RandomUint32Uniform(8));
                    bool nudged = false;

                    for (int16_t k = 0; k < 8; ++k) {
                        const int32_t relDir = (static_cast<int32_t>(k) + startDir) % 8;
                        const int32_t candFacing = (static_cast<int32_t>(request->mDestFacingNotch) + relDir) % 8;

                        const bool restrictDiagonal =
                            self->ForwardsPrimitives() != 0 ||
                            static_cast<int16_t>(self->GetAttribute(kAttr17)) >= 2;
                        if (restrictDiagonal && (candFacing & 1) != 0) continue;

                        const uint16_t notchBit = static_cast<uint16_t>(worldmath::FacingPtrToNotch(&relDir));
                        if ((request->mAllowedDirectionsMask & static_cast<uint8_t>(1u << (notchBit & 0x1fu))) == 0) {
                            continue;
                        }

                        if (self->ForwardsPrimitives() != 0 && request->mRespectByteTiles != 0 &&
                            !toolbar->AreTilesUnlocked() &&
                            ObjectPlacement::ObjectOnByteTile(self, &candPos.x, &candFacing, nullptr)) {
                            byteTileOk = false;
                            continue;
                        }

                        if (byteTileOk &&
                            ObjectPlacement::Validate(self, &candPos.x, &candFacing, 0.0f, margin, 0, nullptr)) {
                            if (TryNudgeInitialTile(dx, dy, approachDir, originFixed, originLevel, maxDim, candPos,
                                                    tileBytes, baseTile)) {
                                nudged = true;
                                break;
                            }
                            chosenFacing = candFacing;
                            found = true;
                            break;
                        }
                    }

                    if (nudged) {
                        advance = false;
                    } else if (found && byteTileOk) {
                        *outPosition = candPos;
                        if (outFacing) *outFacing = chosenFacing;
                        return true;
                    }
                } else {
                    bool byteBlocked = false;
                    if (self->ForwardsPrimitives() != 0 && request->mRespectByteTiles != 0 && !toolbar->AreTilesUnlocked()) {
                        const int32_t curFacing = static_cast<int32_t>(self->GetFacingNotch());
                        if (ObjectPlacement::ObjectOnByteTile(self, &candPos.x, &curFacing, nullptr)) {
                            byteBlocked = true;
                        }
                    }

                    if (!byteBlocked &&
                        ObjectPlacement::ValidatePosition(self, &candPos.x, 0.0f, margin, 0, nullptr)) {
                        if (TryNudgeInitialTile(dx, dy, approachDir, originFixed, originLevel, maxDim, candPos,
                                                tileBytes, baseTile)) {
                            advance = false;
                        } else {
                            if (outFacing != nullptr) {
                                *outFacing = static_cast<int32_t>(self->GetFacingNotch());
                            }
                            *outPosition = candPos;
                            return true;
                        }
                    }
                }
            }
        }

        if (!advance) continue;

        if (searchDir == -1) {
            StepSpiral(approachDir, dx, dy);
        } else if (lineStep <= 0) {
            lineStep = 2;
            primspatial::FixedOffset2D off{};
            off.FromDirection(searchDir);
            dx = off.mX >> 16;
            dy = off.mY >> 16;
        } else {
            const bool odd = (lineStep & 1) != 0;
            ++lineStep;
            primspatial::FixedOffset2D off{};
            off.FromDirection(odd ? searchDir : (searchDir + 4));
            const int32_t dist = lineStep / 2;
            dx = (off.mX >> 16) * dist;
            dy = (off.mY >> 16) * dist;
        }
    }

    self->SetAttribute(kPlacementFlagsAttr, savedAttr2a);
    return false;
}

// ---- slot 204 (0x52e0f0): TryStartQueuedAction ----

void cTSObject::TryStartQueuedAction(ifaces::cTSObject *removedObject, uint32_t resetFlag)
{
    auto *const self = As<ifaces::cTSObject>(this);
    bool clearBusyFlag = false;
    HeldTSObject heldRemoved;

    if (removedObject == nullptr || removedObject == self) {
        if (self->TestFlags(kFlagInReset) != 0) return;
        if (static_cast<int16_t>(mCallDepth) > 0) {
            mResetPending = 1;
            return;
        }
        self->SetFlags(kFlagInReset, 1);
        clearBusyFlag = true;
        if (removedObject != nullptr) heldRemoved.AttachAddRef(removedObject);
    } else {
        heldRemoved.AttachAddRef(removedObject);
    }

    if (As<ifaces::cEdithObject>(static_cast<cEdithObject *>(this))->ObjectRemoved(removedObject) != 0) {
        if (clearBusyFlag) self->SetFlags(kFlagInReset, 0);
        return;
    }

    if (removedObject == nullptr && (mStateFlags & kStateBit6Mask) == 0) {
        int32_t wantCount1 = mDefinition->GetField(kDefFieldOwnerTable1Count);
        if (wantCount1 < kMinOwnerTable1Count) wantCount1 = kMinOwnerTable1Count;
        // Deliberate simplification over 0x52e202's staging copy: one CRT new[]/delete[] pair yields identical final state.
        if (wantCount1 != static_cast<int32_t>(mOwnerTable1Count)) {
            const int32_t oldCount = mOwnerTable1Count;
            auto *const newTable = new uint16_t[static_cast<size_t>(wantCount1)];
            const int32_t copyCount = std::min(oldCount, wantCount1);
            for (int32_t i = 0; i < copyCount; ++i) newTable[i] = mOwnerTable1[i];
            delete[] mOwnerTable1;
            mOwnerTable1 = newTable;
            mOwnerTable1Count = static_cast<int16_t>(wantCount1);
        }

        int16_t wantCount2 = 0;
        if (self->GetObjectInfo() != nullptr &&
            As<cITSObjectSelector>(self->GetObjectInfo())->GetFileRef() != nullptr) {
            auto *const selector = As<cITSObjectSelector>(self->GetObjectInfo());
            const uint32_t group = selector->GetFileRef()->GetGroup();
            const uint32_t key[4] = {kStringSetResourceType, group, kStringSetInstance, 0};
            auto *const persist =
                static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
            cRZAutoRefCount<cITSStringSet> stringSet;
            if (static_cast<uint8_t>(
                    persist->GetResource(key, cITSStringSet::kIid, stringSet.AsPPVoid(), 0, 0)) != 0) {
                wantCount2 = static_cast<int16_t>(stringSet->GetStringCount(0));
            }
        }
        if (wantCount2 != mOwnerTable2Count) {
            const int32_t oldCount = mOwnerTable2Count;
            const int32_t newCount = wantCount2;
            auto *const newTable = new uint16_t[static_cast<size_t>(newCount)];
            const int32_t copyCount = std::min(oldCount, newCount);
            for (int32_t i = 0; i < copyCount; ++i) newTable[i] = mOwnerTable2[i];
            mOwnerTable2Count = wantCount2;
            self->SetAttribute(kOwnerTable2CountAttr, static_cast<uint16_t>(wantCount2));
            delete[] mOwnerTable2;
            mOwnerTable2 = newTable;
        }

        mObjectArrays.resize(static_cast<size_t>(mDefinition->GetField(kDefFieldObjectArrayCount)));
        const uint32_t minCap = static_cast<uint32_t>(kMinObjectArrayCapacity);
        for (TSObjectWordArray &array : mObjectArrays) {
            if (array.capacity() < kMinObjectArrayCapacity) ReallocateWordArrayExact(&array, nullptr, &minCap);
        }

        mObjectArrayCursors.resize(static_cast<size_t>(mDefinition->GetField(kDefFieldObjectArrayCount)));
        const int32_t minusOne = -1;
        FillWordRange(mObjectArrayCursors.data(), mObjectArrayCursors.data() + mObjectArrayCursors.size(), &minusOne);

        if (self->TestFlags(kFlagDeleting) == 0) {
            const int32_t slotCount = static_cast<int32_t>(self->GetSlotCount());
            for (int32_t i = slotCount - 1; i >= 0; --i) {
                auto *const slot = static_cast<cITSObjectSlot *>(self->GetSlot(i));
                if (slot != nullptr && slot->GetOccupantId() != 0) {
                    HeldTSObject occupant;
                    ResolveRegistryObject(mObjectRegistry, slot->GetOccupantId(), occupant);
                    if (occupant.Get() == nullptr || occupant.Get()->TestFlags(kFlagSlotInvalid) != 0) {
                        slot->SetOccupantId(0);
                    }
                }
            }

            if (mData[2] != 0) {
                HeldTSObject container;
                ResolveRegistryObject(mObjectRegistry, static_cast<int16_t>(mData[2]), container);
                if (container.Get() == nullptr || container.Get()->TestFlags(kFlagSlotInvalid) != 0) {
                    mData[2] = 0;
                }
            }
        }

        if (mCompanionObjectId != 0) {
            HeldTSObject companion;
            ResolveRegistryObject(mObjectRegistry, static_cast<int16_t>(mCompanionObjectId), companion);
            bool validCompanion = false;
            if (companion.Get() != nullptr && companion.Get()->TestFlags(kFlagDeleting) == 0 &&
                companion.Get()->TestFlags(kFlagPendingDelete) == 0 && companion.Get()->GetObjectInfo() != nullptr) {
                auto *const compSelector = As<cITSObjectSelector>(companion.Get()->GetObjectInfo());
                if (static_cast<uint32_t>(compSelector->GetGUID()) == kCompanionDefinitionGuid) {
                    validCompanion = true;
                }
            }
            if (!validCompanion) mCompanionObjectId = 0;
        }
    } else if (removedObject != nullptr) {
        if (mCompanionObjectId != 0 && removedObject->GetObjectId() == mCompanionObjectId) {
            mCompanionObjectId = 0;
        }

        bool clearedPortalLink = false;
        if (self->GetAttribute(kAttrIopl1TargetId) == removedObject->GetObjectId()) {
            self->SetAttribute(kAttrIopl1TargetId, 0);
            clearedPortalLink = true;
        }
        if (self->GetAttribute(kAttrIopl2TargetId) == removedObject->GetObjectId()) {
            self->SetAttribute(kAttrIopl2TargetId, 0);
            clearedPortalLink = true;
        }

        if (clearedPortalLink && self->HasCleanupTree()) {
            mPlacementUpdated = 1;
            if (!self->HasPendingRouteWait() && mInitialized != 0) {
                RemoveRouteObstacles();
                self->AddRouteObstacles();
            }
        }
    }

    mData[0x19] = 0;
    mData[0x3e] = 0;

    if (!self->HandleObjectReset(removedObject) && removedObject == nullptr) {
        if (self->GetEntryTreeId(3) != 0) {
            self->NotifyObjectEvent(3, 0, 0, 0, 0);
            mData[8] &= static_cast<uint16_t>(~0x20u);
            mData[0x3e] = 0;
            const uint16_t mainTree = self->GetEntryTreeId(1);
            ifaces::TreeOwner *const treeOwner = self->GetTreeOwner();
            cTSTreeSim::StartTree(treeOwner, mainTree, mObjectId);
        } else {
            int32_t cellPos[2] = {0, 0};
            int32_t cellLevel = 0;
            ifaces::cTSObject *container = nullptr;
            int16_t slotIndex = 0;
            uint8_t isPlaced = 0;
            self->GetCellPosition(cellPos, &cellLevel, &container, &slotIndex, &isPlaced);

            if ((mStateFlags & kStateBit6Mask) != 0) {
                cTSObject::RemoveFromContainerSlot(true, false);
            } else {
                self->RemoveFromContainerSlot(1, 0);
            }

            if (mCompanionObjectId != 0) {
                self->RemoveCompanionObject();
            }

            if ((mStateFlags & kStateBit6Mask) == 0) {
                self->ResetObjectData(1, 1, 0, resetFlag);
                if (isPlaced != 0) {
                    const uint16_t savedFacingWord = mData[1];
                    self->BeginPlacementChange();
                    if (container != nullptr) {
                        self->PutInContainerSlot(container, static_cast<int32_t>(slotIndex), 1);
                    } else {
                        float worldPos[3];
                        simgeom::PositionToFloats(worldPos, cellPos, cellLevel);
                        self->SetPosition(worldPos, std::bit_cast<uint32_t>(mStandingHeight), 1);
                    }
                    int32_t notch = simgeom::FacingToNotchOffset(savedFacingWord);
                    self->SetFacing(&notch, 1);
                    self->EndPlacementChange();
                } else if (container != nullptr) {
                    auto *const slot = static_cast<cITSObjectSlot *>(container->GetSlot(static_cast<int32_t>(slotIndex)));
                    if (slot != nullptr) {
                        slot->SetOccupantId(static_cast<int16_t>(mObjectId));
                        mData[2] = container->GetObjectId();
                        mData[3] = static_cast<uint16_t>(slotIndex);
                    }
                }
            }
        }

        As<ifaces::GscObjectTable>(mObjectRegistry)->NotifyObjectReset(static_cast<int16_t>(mObjectId), -1);
    }

    if (clearBusyFlag) self->SetFlags(kFlagInReset, 0);
}
