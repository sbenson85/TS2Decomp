#include "ts/cTSEnvironmentScoreManager.h"

#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "simantics/cEdithMTObject.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSString.h"
#include "world/WorldCatalog.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallSection.h"
#include "world/cWallVertex.h"
#include "world/cWorldDB.h"

#include <cmath>
#include <cstring>
#include <new>

namespace {

constexpr uint32_t kMsgTimeOfDayTick = 0x8a;
constexpr uint32_t kMsgRebuildAll = 0x8b;
constexpr uint32_t kMsgDeactivate = 0x8c;
constexpr uint32_t kMsgRefreshScores = 0x8d;
constexpr uint32_t kMsgObjectRoomChanged = 0x90;
constexpr uint32_t kMsgObjectBeautyChanged = 0x91;
constexpr uint32_t kMsgObjectNegativeChanged = 0x92;
constexpr uint32_t kMsgObjectShadowChanged = 0xcdbd0900;

constexpr uint32_t kCurveStringGroup = 0x7fd46cd0;
constexpr uint16_t kCurveStringTable = 700;
constexpr uint16_t kCurveStringEntry = 1;
constexpr int32_t kCurveCapacity = 32;

constexpr uint32_t kGlobalTimeOfDayState = 4;
constexpr int16_t kNightState = 2;
constexpr int32_t kWallGraphKind = 5;
constexpr uint32_t kFenceWallId = 0x12d;
constexpr int32_t kRoomGridSize = 256;
constexpr int32_t kOutdoorRoomLimit = 0x10000;
constexpr uint32_t kAttrScoreCategory = 0x3b;
constexpr int16_t kAttrCategory16 = 0x16;
constexpr int16_t kAttrCategory17 = 0x17;
constexpr int32_t kObjectKindPerson = 2;
constexpr int32_t kObjectKindPortal = 6;

// Object list node layout inside GscObjectTable::GetObjectList() (std::list<cTSObject*>).
struct ObjectListNode {
    ObjectListNode *mNext;
    ObjectListNode *mPrev;
    ifaces::cTSObject *mObject;
};

struct ObjectList {
    ObjectListNode *mHead;
    uint32_t mSize;
};

// Clamps a room's summed category scores to [-100, 100] and subtracts summed negative contributions in double precision.
float ComputeRoomNetScore(const cTSEnvironmentScoreManager::RoomScore &room)
{
    double posSum = static_cast<double>(room.mObject.mScore + room.mFloor.mScore + room.mWall.mScore);
    if (posSum < -100.0) posSum = -100.0;
    if (posSum > 100.0) posSum = 100.0;
    const float negSum = room.mObject.mNegativeSum + room.mFloor.mNegativeSum + room.mWall.mNegativeSum;
    return static_cast<float>(posSum - static_cast<double>(negSum));
}

// Triangle interpolation weight with support radius 2 centered at `index`.
float TentWeight(float coord, int32_t index)
{
    const float w = (coord - static_cast<float>(index)) * 0.5f + 1.0f;
    if (w > 0.0f) {
        if (w <= 1.0f) return w;
        if (w <= 2.0f) return 2.0f - w;
    }
    return 0.0f;
}

worldstructure::WallSegment MakeWallSegment(const float *p0, const float *p1)
{
    worldstructure::WallSegment seg;
    seg.from.x = p0[0];
    seg.from.y = p0[1];
    std::memcpy(&seg.from.level, &p0[2], sizeof(seg.from.level));
    seg.to.x = p1[0];
    seg.to.y = p1[1];
    std::memcpy(&seg.to.level, &p1[2], sizeof(seg.to.level));
    return seg;
}

void ApplyWallPatternContribution(cTSEnvironmentScoreManager &manager, cITSCatalog *catalog, const char *patternName,
                                  int32_t faceId, const float samplePos[3], const float segment[6])
{
    auto *const pattern = static_cast<cIPatternProduct *>(catalog->FindPattern(0, patternName, true));
    if (pattern == nullptr) return;
    cIProductMaterial *const material = pattern;
    const float scale = material->ScoreScale();
    const float base = material->ScoreBase();
    const int32_t cost = material->SortKey();
    const int32_t roomId = manager.GetRoomId(static_cast<int16_t>(faceId), samplePos);
    cTSEnvironmentScoreManager::RoomScore *const room = manager.FindOrCreateRoom(roomId);
    if (room == nullptr) return;
    room->mWall.mBeautySum += static_cast<float>(cost) * scale;
    room->mWall.mNegativeSum += base;
    room->mWall.mCount += 1.0f;
    if (!room->mHasWallBehindCheck) {
        room->mHasWallBehindCheck = true;
        room->mIsIndoor = (worldstructure::RoomBehindWall(segment, 0) == 0);
    }
}

} // namespace

cTSEnvironmentScoreManager::cTSEnvironmentScoreManager()
    : mParams{14.0f, 23.0f, 0.25f, 0.25f, 0.2f, 0.55f, 0.9f, 0.5f, 5.0f},
      mObjectCurve(nullptr),
      mRooms(),
      mActive(false),
      mIsNight(false),
      mMessageIds(),
      mRefCount(0)
{
    mMessageIds.insert(kMsgRebuildAll);
    mMessageIds.insert(kMsgDeactivate);
    mMessageIds.insert(kMsgRefreshScores);
    mMessageIds.insert(kMsgTimeOfDayTick);
    mMessageIds.insert(kMsgObjectRoomChanged);
    mMessageIds.insert(kMsgObjectBeautyChanged);
    mMessageIds.insert(kMsgObjectNegativeChanged);
    mMessageIds.insert(kMsgObjectShadowChanged);
    mMessageIds.AddNotifications(this, nullptr);
}

cTSEnvironmentScoreManager::~cTSEnvironmentScoreManager() = default;

cTSEnvironmentScoreManager *__cdecl cTSEnvironmentScoreManager::Create()
{
    return new cTSEnvironmentScoreManager();
}

bool cTSEnvironmentScoreManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIid && riid != kClassId && riid != 1u && riid != 0x452294aau) {
        return false;
    }
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSEnvironmentScoreManager::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSEnvironmentScoreManager::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cTSEnvironmentScoreManager::DoMessage(void *message)
{
    if (message == nullptr) return false;

    void *raw = nullptr;
    const bool ok = As<cIGZUnknown>(message)->QueryInterface(cIGZMessage2Standard::kIid, &raw);
    auto *const msg = static_cast<cIGZMessage2Standard *>(raw);
    bool handled = false;
    if (ok) {
        const uint32_t msgType = msg->GetType();
        switch (msgType) {
        case kMsgTimeOfDayTick:
            if (mActive) {
                (void)msg->GetData1();  // Dead in original 0x45a3b0; kept for virtual call-order parity.
                RefreshTimeOfDayAndScores();
            }
            break;
        case kMsgRebuildAll:
            RebuildAll();
            break;
        case kMsgDeactivate:
            mActive = false;
            break;
        case kMsgRefreshScores:
            if (mActive) {
                RefreshTimeOfDayAndScores();
            }
            break;
        case kMsgObjectRoomChanged:
            if (mActive) {
                const uint16_t objectId = static_cast<uint16_t>(msg->GetData1());
                const int32_t oldRoom = static_cast<int32_t>(msg->GetData2());
                const int32_t newRoom = static_cast<int32_t>(msg->GetData3());
                OnObjectRoomChanged(objectId, oldRoom, newRoom);
            }
            break;
        case kMsgObjectBeautyChanged:
            if (mActive) {
                const uint16_t objectId = static_cast<uint16_t>(msg->GetData1());
                const uint16_t oldVal = static_cast<uint16_t>(msg->GetData2());
                const uint16_t newVal = static_cast<uint16_t>(msg->GetData3());
                OnObjectBeautyChanged(objectId, oldVal, newVal);
            }
            break;
        case kMsgObjectNegativeChanged:
            if (mActive) {
                const uint16_t objectId = static_cast<uint16_t>(msg->GetData1());
                const uint16_t oldVal = static_cast<uint16_t>(msg->GetData2());
                const uint16_t newVal = static_cast<uint16_t>(msg->GetData3());
                OnObjectNegativeChanged(objectId, oldVal, newVal);
            }
            break;
        case kMsgObjectShadowChanged:
            if (mActive) {
                const int16_t objectId = static_cast<int16_t>(msg->GetData1());
                auto *const obj = static_cast<ifaces::cTSObject *>(TSGlobals()->GetObjectTable()->FindObject(objectId));
                if (obj != nullptr && !obj->HasPendingRouteWait() && IsEligibleObject(obj, true, false)) {
                    const int32_t roomId = static_cast<int32_t>(obj->GetOwnerData());
                    if (roomId != -1) {
                        const auto it = mRooms.find(roomId);
                        if (it != mRooms.end()) {
                            if (obj->GetCastsShadow() != 0) {
                                AddObjectToRoom(obj, it->second);
                            } else {
                                RemoveObjectFromRoom(obj, it->second);
                            }
                            RecomputeRoomScore(it->second);
                        }
                    }
                }
            }
            break;
        default:
            break;
        }
        handled = true;
    }
    if (msg != nullptr) {
        msg->Release();
    }
    return handled;
}

void cTSEnvironmentScoreManager::Init()
{
    LoadObjectScoreCurve();
}

void cTSEnvironmentScoreManager::Shutdown()
{
    // ORIGINAL-BUG: 0x45b840 calls operator delete(mObjectCurve, 4), leaking cTSPiecewiseFunction's vectors
    // and passing the wrong size to sized delete.
    delete mObjectCurve;
    mObjectCurve = nullptr;
    mMessageIds.RemoveNotifications(this, nullptr);
}

void cTSEnvironmentScoreManager::LoadObjectScoreCurve()
{
    if (mObjectCurve == nullptr) {
        mObjectCurve = new cTSPiecewiseFunction();
    }
    mObjectCurve->Clear();
    mObjectCurve->Reset(kCurveCapacity);
    cTSString curveText;
    curveText.Construct(kCurveStringTable, kCurveStringEntry, kCurveStringGroup, cTSString::kStringTableType);
    mObjectCurve->ParsePoints(curveText.mString.ToChar());
    curveText.Destruct();
}

void cTSEnvironmentScoreManager::SetParameter(int32_t index, float value)
{
    mParams[index] = value;
}

float cTSEnvironmentScoreManager::GetEnvironmentScore(ifaces::cITSPerson *person)
{
    if (person == nullptr) return 0.0f;

    const int32_t roomId = static_cast<int32_t>(person->GetSimObject()->GetOwnerData());
    if (roomId < 0) return 0.0f;

    float luminance = 0.0f;
    float baseScore = 0.0f;
    if (roomId < kOutdoorRoomLimit) {
        // Original 0x45a930 invokes GetSimObject() (slot 8) three times here (two for luminance argument evaluation
        // and once for the outdoor position lookup); keep the exact call count for fake-log parity.
        ifaces::cTSObject *const lumObj = person->GetSimObject();
        ifaces::cTSObject *const keyObj = person->GetSimObject();
        float posKey[3] = {};
        luminance = lumObj->GetModelLuminance(reinterpret_cast<uintptr_t>(keyObj->GetDefinitionKey(posKey)));

        float pos[3] = {};
        person->GetSimObject()->GetDefinitionKey(pos);
        const float tileSize = (1.0f > mParams[kParamOutdoorTileSize]) ? 1.0f : mParams[kParamOutdoorTileSize];
        auto *const worldDB = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
        const float minX = worldDB->GetMinXF();
        const float gx = (pos[0] - minX) / tileSize - 0.5f;
        const float minY = worldDB->GetMinYF();
        const float gy = (pos[1] - minY) / tileSize - 0.5f;
        // Clamp in floating point before casting to int32_t to avoid UB on out-of-range/NaN coordinates.
        // Bounds [-3, 259] preserve every index whose 5x5 tent kernel can touch [0, kRoomGridSize).
        auto clampGrid = [](double v) {
            if (!(v >= -3.0)) return -3.0;
            if (v > static_cast<double>(kRoomGridSize + 3)) return static_cast<double>(kRoomGridSize + 3);
            return v;
        };
        const int32_t ix = static_cast<int32_t>(clampGrid(std::floor(static_cast<double>(gx))));
        const int32_t iy = static_cast<int32_t>(clampGrid(std::floor(static_cast<double>(gy))));

        for (int32_t y = iy - 2; y <= iy + 2; ++y) {
            if (static_cast<uint32_t>(y) >= static_cast<uint32_t>(kRoomGridSize)) continue;
            for (int32_t x = ix - 2; x <= ix + 2; ++x) {
                if (static_cast<uint32_t>(x) >= static_cast<uint32_t>(kRoomGridSize)) continue;
                const float wx = TentWeight(gx, x);
                const float wy = TentWeight(gy, y);
                const float weight = wy * wx;  // 0x45ab55: mulss xmm1, xmm2
                if (weight == 0.0f) continue;
                const int32_t cellRoomId = (y << 8) + x;
                baseScore += GetRoomNetScore(cellRoomId) * weight;  // 0x45ac05: mulss xmm0, xmm1
            }
        }
    } else {
        // Original 0x45a930 invokes GetSimObject() (slot 8) twice for the luminance call; keep for log parity.
        ifaces::cTSObject *const lumObj = person->GetSimObject();
        ifaces::cTSObject *const keyObj = person->GetSimObject();
        float posKey[3] = {};
        luminance = lumObj->GetModelLuminance(reinterpret_cast<uintptr_t>(keyObj->GetDefinitionKey(posKey)));
        baseScore = GetRoomNetScore(roomId);
    }

    const float lightMin = mParams[kParamLightMin];
    const float lightMax = mParams[kParamLightMax];
    float lightFactor;
    if (lightMax == lightMin) {
        lightFactor = 0.5f;
    } else {
        lightFactor = (luminance - lightMin) / (lightMax - lightMin);
        if (lightFactor < 0.0f) lightFactor = 0.0f;
    }
    if (lightFactor > 1.0f) lightFactor = 1.0f;

    float total = (lightFactor - 1.0f) * mParams[kParamLightPenaltyWeight] * 100.0f + baseScore;
    if (total > 100.0f) total = 100.0f;
    if (total < -100.0f) total = -100.0f;
    return total;
}

int32_t cTSEnvironmentScoreManager::GetRoomId(int16_t rawRoom, const float *position)
{
    if (rawRoom == -1) return -1;
    if (rawRoom != 0) return static_cast<int32_t>(rawRoom) + kOutdoorRoomLimit;

    const float tileSize = (1.0f > mParams[kParamOutdoorTileSize]) ? 1.0f : mParams[kParamOutdoorTileSize];
    auto *const worldDB = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    const float minX = worldDB->GetMinXF();
    const float maxCell = static_cast<float>(kRoomGridSize - 1);
    const float rawGx = (position[0] - minX) / tileSize;
    const float minY = worldDB->GetMinYF();
    const float rawGy = (position[1] - minY) / tileSize;
    // Clamp in float before casting to int32_t to avoid float-to-int UB on extreme/NaN positions.
    auto clampCell = [maxCell](float v) {
        if (!(v >= 0.0f)) return 0.0f;
        if (v >= static_cast<float>(kRoomGridSize)) return maxCell;
        return v;
    };
    int32_t gx = static_cast<int32_t>(clampCell(rawGx));
    int32_t gy = static_cast<int32_t>(clampCell(rawGy));
    if (gx >= kRoomGridSize) gx = kRoomGridSize - 1;
    if (gy >= kRoomGridSize) gy = kRoomGridSize - 1;
    return (gy << 8) + gx;
}

cTSEnvironmentScoreManager::RoomScore *cTSEnvironmentScoreManager::FindOrCreateRoom(int32_t roomId)
{
    auto it = mRooms.find(roomId);
    if (it == mRooms.end()) {
        it = mRooms.emplace(roomId, RoomScore{}).first;
        if (static_cast<uint32_t>(roomId) < static_cast<uint32_t>(kOutdoorRoomLimit)) {
            it->second.mIsIndoor = true;
            it->second.mHasWallBehindCheck = true;
        }
    }
    return &it->second;
}

float cTSEnvironmentScoreManager::GetRoomNetScore(int32_t roomId) const
{
    if (roomId < 0) return 0.0f;
    const auto it = mRooms.find(roomId);
    if (it == mRooms.end()) return 0.0f;
    return ComputeRoomNetScore(it->second);
}

void cTSEnvironmentScoreManager::AddObjectToRoom(ifaces::cTSObject *obj, RoomScore &room)
{
    const float beauty = static_cast<float>(static_cast<int16_t>(obj->SnapshotDataWord7())) / 100.0f;
    const float negative = static_cast<float>(static_cast<int16_t>(obj->SnapshotDataWord56()));
    const int32_t multiplier = obj->GetDefinitionField12();
    const float clampedBeauty = (beauty < 0.0f) ? 0.0f : beauty;
    const float clampedNegative = (negative < 0.0f) ? 0.0f : negative;
    room.mObject.mBeautySum += clampedBeauty * static_cast<float>(multiplier);
    room.mObject.mNegativeSum += clampedNegative;
    room.mObject.mCount += 1.0f;
    if (static_cast<int16_t>(obj->GetAttribute(kAttrScoreCategory)) == kAttrCategory16) {
        ++room.mCountAttr16;
    }
    if (static_cast<int16_t>(obj->GetAttribute(kAttrScoreCategory)) == kAttrCategory17) {
        ++room.mCountAttr17;
    }
}

void cTSEnvironmentScoreManager::RemoveObjectFromRoom(ifaces::cTSObject *obj, RoomScore &room)
{
    const float beauty = static_cast<float>(static_cast<int16_t>(obj->SnapshotDataWord7())) / 100.0f;
    const float negative = static_cast<float>(static_cast<int16_t>(obj->SnapshotDataWord56()));
    const int32_t multiplier = obj->GetDefinitionField12();
    const float clampedBeauty = (beauty < 0.0f) ? 0.0f : beauty;
    const float clampedNegative = (negative < 0.0f) ? 0.0f : negative;
    room.mObject.mBeautySum -= clampedBeauty * static_cast<float>(multiplier);
    room.mObject.mNegativeSum -= clampedNegative;
    room.mObject.mCount -= 1.0f;
    if (static_cast<int16_t>(obj->GetAttribute(kAttrScoreCategory)) == kAttrCategory16) {
        --room.mCountAttr16;
    }
    if (static_cast<int16_t>(obj->GetAttribute(kAttrScoreCategory)) == kAttrCategory17) {
        --room.mCountAttr17;
    }
}

void cTSEnvironmentScoreManager::RecomputeRoomScore(RoomScore &room)
{
    // Note: 0x45b870 scales the room's object beauty target by sqrt(room floor tile count), i.e. mFloor.mCount (+0x38).
    const float floorCount = room.mFloor.mCount;
    float objectScore = 0.0f;
    if (floorCount > 0.0f) {
        const float target = (mObjectCurve != nullptr)
            ? mObjectCurve->Evaluate(static_cast<float>(std::sqrt(static_cast<double>(floorCount))))
            : 0.0f;
        float ratio = (target > 0.0f) ? (room.mObject.mBeautySum / target) : 0.0f;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        const float objectWeight = (1.0f - mParams[kParamFloorWeight]) - mParams[kParamWallWeight];
        double scaled = static_cast<double>(ratio * objectWeight * 100.0f);
        if (scaled < 0.0) scaled = 0.0;
        objectScore = static_cast<float>(scaled);
    }
    room.mObject.mScore = objectScore;

    float floorScore = 0.0f;
    if (floorCount > 0.0f) {
        float ratio = (room.mFloor.mBeautySum / floorCount) / mParams[kParamFloorScoreTarget];
        if (ratio > 1.0f) ratio = 1.0f;
        double scaled = static_cast<double>(ratio * mParams[kParamFloorWeight] * 100.0f);
        if (scaled < 0.0) scaled = 0.0;
        floorScore = static_cast<float>(scaled);
    }
    room.mFloor.mScore = floorScore;

    float wallScore = 0.0f;
    if (room.mWall.mCount > 0.0f) {
        float ratio = (room.mWall.mBeautySum / room.mWall.mCount) / mParams[kParamWallScoreTarget];
        if (ratio > 1.0f) ratio = 1.0f;
        double scaled = static_cast<double>(ratio * mParams[kParamWallWeight] * 100.0f);
        if (scaled < 0.0) scaled = 0.0;
        wallScore = static_cast<float>(scaled);
    }
    room.mWall.mScore = wallScore;
}

void cTSEnvironmentScoreManager::RecomputeAllRoomScores()
{
    for (auto &entry : mRooms) {
        RecomputeRoomScore(entry.second);
    }
}

void cTSEnvironmentScoreManager::RefreshTimeOfDayAndScores()
{
    auto *const sim = As<ifaces::cTSSimulator>(GetCachedSimulator());
    mIsNight = (sim->GetGlobal(kGlobalTimeOfDayState) == kNightState);
    RecomputeAllRoomScores();
}

// Returns true if the object has no multi-tile tracker or is the tracker's lead main object.
bool cTSEnvironmentScoreManager::IsLeadMultiTileObject(ifaces::cTSObject *obj)
{
    void *raw = nullptr;
    const bool hasTracker = obj->QueryInterface(cEdithMTObject::kIidEdithMTObjectFace, &raw);
    auto *const tracker = static_cast<ifaces::ObjectTracker *>(raw);
    bool isLead = true;
    if (hasTracker) {
        ifaces::ObjectTrackerHost *const host = tracker->GetHost();
        isLead = (host->GetMainObject() == obj);
    }
    if (tracker != nullptr) {
        tracker->Release();
    }
    return isLead;
}

bool cTSEnvironmentScoreManager::IsEligibleObject(ifaces::cTSObject *obj, bool allowNoShadow, bool allowUnavailable)
{
    if (obj == nullptr) return false;
    if (!obj->IsAvailable() && !allowUnavailable) return false;
    if (obj->GetCastsShadow() == 0 && !allowNoShadow) return false;
    if (obj->ObjectKind() == kObjectKindPerson) return false;
    if (obj->ObjectKind() == kObjectKindPortal) return false;
    return IsLeadMultiTileObject(obj);
}

void cTSEnvironmentScoreManager::RebuildAll()
{
    mActive = true;
    mRooms.clear();
    auto *const sim = As<ifaces::cTSSimulator>(GetCachedSimulator());
    mIsNight = (sim->GetGlobal(kGlobalTimeOfDayState) == kNightState);
    RebuildWallScores();
    RebuildFloorScores();

    cITSGlobals *const globals = TSGlobals();
    if (globals != nullptr) {
        ifaces::GscObjectTable *const objTable = globals->GetObjectTable();
        if (objTable != nullptr) {
            auto *const list = static_cast<ObjectList *>(objTable->GetObjectList());
            for (ObjectListNode *node = list->mHead->mNext; node != list->mHead; node = node->mNext) {
                ifaces::cTSObject *const obj = node->mObject;
                if (obj == nullptr) continue;
                if (!obj->IsAvailable()) continue;
                if (!IsEligibleObject(obj, false, false)) continue;
                const int32_t roomId = static_cast<int32_t>(obj->GetOwnerData());
                RoomScore *const room = FindOrCreateRoom(roomId);
                if (room != nullptr) {
                    AddObjectToRoom(obj, *room);
                }
            }
        }
    }
    RecomputeAllRoomScores();
}

void cTSEnvironmentScoreManager::RebuildWallScores()
{
    auto *const worldDB = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    nTSWorld::cIPartitionManager *const partitions = worldDB->GetPartitions();
    nTSWorld::cIWallGraph *const wallGraph = partitions->GraphForKind(kWallGraphKind);
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    const int32_t sectionCount = static_cast<int32_t>(wallGraph->SectionCount());
    for (int32_t i = 0; i < sectionCount; ++i) {
        nTSWorld::cIWallSection *const section = wallGraph->SectionAt(static_cast<uint32_t>(i));
        nTSWorld::cIWallEdge *const edge = section->EdgeAt(0);
        const int32_t faceA = edge->RotC()->Vertex()->Id();
        const int32_t faceB = edge->InvRotC()->Vertex()->Id();
        const float *const p0 = edge->Vertex()->Position();
        const float *const p1 = edge->DestVertex()->Position();

        const float segment[6] = {p0[0], p0[1], p0[2], p1[0], p1[1], p1[2]};
        const float reversed[6] = {p1[0], p1[1], p1[2], p0[0], p0[1], p0[2]};

        const float midX = static_cast<float>(static_cast<double>(p1[0] + p0[0]) * 0.5);
        const float midY = static_cast<float>(static_cast<double>(p1[1] + p0[1]) * 0.5);
        const float dyOff = (p1[1] - p0[1]) * 0.05f;
        const float dxOff = (p1[0] - p0[0]) * 0.05f;

        const float side0[3] = {midX + dyOff, midY - dxOff, p0[2]};
        const float side1[3] = {midX - dyOff, midY + dxOff, p0[2]};

        const worldstructure::WallSegment wallSeg = MakeWallSegment(p0, p1);
        const worldstructure::WallSegment revSeg = MakeWallSegment(p1, p0);

        uint32_t wallId = partitions->GetWallId(&wallSeg);
        if (worldcatalog::DividesRoomKind2(&wallId) == 0) {
            wallId = kFenceWallId;
        }
        const bool isFence = (wallId == kFenceWallId);
        const nTSWorld::WorldName patternA =
            isFence ? partitions->GetFenceRecord(&wallSeg) : partitions->GetWallRecord(&wallSeg);
        const nTSWorld::WorldName patternB =
            isFence ? partitions->GetFenceRecord(&revSeg) : partitions->GetWallRecord(&revSeg);

        ApplyWallPatternContribution(*this, catalog, patternA.text, faceA, side0, segment);
        ApplyWallPatternContribution(*this, catalog, patternB.text, faceB, side1, reversed);
    }
}

void cTSEnvironmentScoreManager::RebuildFloorScores()
{
    nTSWorld::cIWorldDB *const worldDB = worldsvc::CachedWorldDB();
    nTSWorld::cIPartitionManager *const partitions = worldDB->GetPartitions();
    nTSWorld::cIWallGraph *const wallGraph = partitions->GraphForKind(kWallGraphKind);
    (void)TSGlobals()->GetCatalog();  // Dead in original 0x45ba50; kept for virtual call-order parity.
    const int32_t faceCount = static_cast<int32_t>(wallGraph->FaceCount());
    for (int32_t roomIndex = 0; roomIndex < faceCount; ++roomIndex) {
        const uint16_t roomKey = static_cast<uint16_t>(roomIndex);
        nTSWorld::QuadrantList tiles;
        partitions->GetTiles(static_cast<int16_t>(roomKey), &tiles, 2);
        for (const nTSWorld::TileQuadrant &quad : tiles) {
            // 0x45bb50..0x45bb6e copies all 16 bytes of TileQuadrant (including byte +0xc, quadrant)
            // into WorldTile before calling cIWorldDB slot 43 (GetFloorPatternName at 0x45bb78, result
            // discarded) and worldlot::GetTileFloorScore.
            const nTSWorld::WorldTile tile{quad.x, quad.y, quad.level, static_cast<int8_t>(quad.quadrant), {}};
            (void)worldDB->GetFloorPatternName(&tile);
            float center[3] = {};
            worldmath::QuadrantCentre(center, &quad);
            const int32_t roomId = GetRoomId(static_cast<int16_t>(roomKey), center);
            RoomScore *const room = FindOrCreateRoom(roomId);
            if (room == nullptr) continue;

            float scaled = 0.0f;
            float base = 0.0f;
            if (worldlot::GetTileFloorScore(&tile, &scaled, &base)) {
                room->mFloor.mBeautySum += scaled;
                room->mFloor.mNegativeSum += base;
            }
            room->mFloor.mCount += 1.0f;
        }
    }
}

void cTSEnvironmentScoreManager::OnObjectRoomChanged(uint16_t objectId, int32_t oldRoom, int32_t newRoom)
{
    auto *const obj = static_cast<ifaces::cTSObject *>(
        TSGlobals()->GetObjectTable()->FindObject(static_cast<int16_t>(objectId)));
    if (obj == nullptr) return;
    (void)obj->IsAvailable();  // Dead in original 0x45b1b0 (return ignored); kept for virtual call-order parity.
    if (obj->GetCastsShadow() == 0) return;
    if (obj->ObjectKind() == kObjectKindPerson) return;
    if (obj->ObjectKind() == kObjectKindPortal) return;
    if (!IsLeadMultiTileObject(obj)) return;

    if (oldRoom != -1) {
        const auto it = mRooms.find(oldRoom);
        if (it != mRooms.end()) {
            RemoveObjectFromRoom(obj, it->second);
            RecomputeRoomScore(it->second);
        }
    }
    if (newRoom != -1) {
        auto it = mRooms.find(newRoom);
        if (it == mRooms.end()) {
            it = mRooms.emplace(newRoom, RoomScore{}).first;
        }
        AddObjectToRoom(obj, it->second);
        RecomputeRoomScore(it->second);
    }
}

void cTSEnvironmentScoreManager::OnObjectBeautyChanged(uint16_t objectId, uint16_t oldVal, uint16_t newVal)
{
    auto *const obj = static_cast<ifaces::cTSObject *>(
        TSGlobals()->GetObjectTable()->FindObject(static_cast<int16_t>(objectId)));
    if (obj == nullptr) return;
    if (!obj->IsAvailable()) return;
    if (obj->GetCastsShadow() == 0) return;
    if (obj->ObjectKind() == kObjectKindPerson) return;
    if (obj->ObjectKind() == kObjectKindPortal) return;
    if (!IsLeadMultiTileObject(obj)) return;

    const int32_t roomId = static_cast<int32_t>(obj->GetOwnerData());
    if (roomId == -1) return;
    const auto it = mRooms.find(roomId);
    if (it == mRooms.end()) return;

    const int32_t multiplier = obj->GetDefinitionField12();
    const int16_t clampedOld = (static_cast<int16_t>(oldVal) >= 0) ? static_cast<int16_t>(oldVal) : 0;
    const int16_t clampedNew = (static_cast<int16_t>(newVal) >= 0) ? static_cast<int16_t>(newVal) : 0;
    it->second.mObject.mBeautySum +=
        (static_cast<float>(clampedNew - clampedOld) / 100.0f) * static_cast<float>(multiplier);
    RecomputeRoomScore(it->second);
}

void cTSEnvironmentScoreManager::OnObjectNegativeChanged(uint16_t objectId, uint16_t oldVal, uint16_t newVal)
{
    auto *const obj = static_cast<ifaces::cTSObject *>(
        TSGlobals()->GetObjectTable()->FindObject(static_cast<int16_t>(objectId)));
    if (obj == nullptr) return;
    if (!obj->IsAvailable()) return;
    if (obj->GetCastsShadow() == 0) return;
    if (obj->ObjectKind() == kObjectKindPerson) return;
    if (obj->ObjectKind() == kObjectKindPortal) return;
    if (!IsLeadMultiTileObject(obj)) return;

    const int32_t roomId = static_cast<int32_t>(obj->GetOwnerData());
    if (roomId == -1) return;
    const auto it = mRooms.find(roomId);
    if (it == mRooms.end()) return;

    const int16_t clampedOld = (static_cast<int16_t>(oldVal) >= 0) ? static_cast<int16_t>(oldVal) : 0;
    const int16_t clampedNew = (static_cast<int16_t>(newVal) >= 0) ? static_cast<int16_t>(newVal) : 0;
    it->second.mObject.mNegativeSum += static_cast<float>(clampedNew - clampedOld);
    RecomputeRoomScore(it->second);
}

cTSEnvironmentScoreManager *__fastcall cTSEnvironmentScoreManagerAdapters::DeletingDestructor(Self *self, void *,
                                                                                              uint32_t flags)
{
    self->cTSEnvironmentScoreManager::~cTSEnvironmentScoreManager();
    if (flags & 1u) {
        ::operator delete(self, sizeof(cTSEnvironmentScoreManager));
    }
    return self;
}

bool __fastcall cTSEnvironmentScoreManagerAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->cTSEnvironmentScoreManager::QueryInterface(riid, out);
}

uint32_t __fastcall cTSEnvironmentScoreManagerAdapters::AddRef(Self *self, void *)
{
    return self->cTSEnvironmentScoreManager::AddRef();
}

uint32_t __fastcall cTSEnvironmentScoreManagerAdapters::Release(Self *self, void *)
{
    return self->cTSEnvironmentScoreManager::Release();
}

bool __fastcall cTSEnvironmentScoreManagerAdapters::DoMessage(Self *self, void *, void *message)
{
    return self->cTSEnvironmentScoreManager::DoMessage(message);
}

void __fastcall cTSEnvironmentScoreManagerAdapters::Shutdown(Self *self, void *)
{
    self->cTSEnvironmentScoreManager::Shutdown();
}

void __fastcall cTSEnvironmentScoreManagerAdapters::LoadObjectScoreCurve(Self *self, void *)
{
    self->cTSEnvironmentScoreManager::LoadObjectScoreCurve();
}

void __fastcall cTSEnvironmentScoreManagerAdapters::SetParameter(Self *self, void *, int32_t index, float value)
{
    self->cTSEnvironmentScoreManager::SetParameter(index, value);
}

float __fastcall cTSEnvironmentScoreManagerAdapters::GetEnvironmentScore(Self *self, void *,
                                                                         ifaces::cITSPerson *person)
{
    return self->cTSEnvironmentScoreManager::GetEnvironmentScore(person);
}

int32_t __fastcall cTSEnvironmentScoreManagerAdapters::GetRoomId(Self *self, void *, int32_t rawRoom,
                                                                 const float *position)
{
    return self->cTSEnvironmentScoreManager::GetRoomId(static_cast<int16_t>(rawRoom), position);
}
