#pragma once
// cTSEnvironmentScoreManager (0x44 bytes, game vtable 0xdc8a04, 11 slots): tracks per-room wall, floor, and object
// environment score contributions and evaluates a Sim's environment motive score. Implements
// cITSEnvironmentScoreManager (iid 0xed8fddb3) : cIGZMessageTarget2 (iid 0x452294aa) : cIGZUnknown (iid 1).
// Class id 0xed8fddab, constructed by cTSSimCOMDirector (factory 0x45a650).
//
// Standalone shape (docs/standalone-shape.md): real C++ class deriving from cITSEnvironmentScoreManager with a
// compiler-emitted vtable. Hook-table RVAs forward through cTSEnvironmentScoreManagerAdapters (qualified non-virtual
// calls). Slot 4 (0x1a9f00) is a cross-family folded tail-jump to slot 6 and is never hooked.
#include "gz/cIGZMessageTarget2.h"
#include "rz/MessageIdSet.h"
#include "ts/cTSPiecewiseFunction.h"

#include <cstddef>
#include <cstdint>
#include <map>

namespace ifaces {
class cITSPerson;
class cTSObject;
} // namespace ifaces

class cITSEnvironmentScoreManager : public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kIid = 0xed8fddb3;

    virtual void Init() = 0;                                                         // slot 4  (folded 0x1a9f00 -> slot 6)
    virtual void Shutdown() = 0;                                                     // slot 5  (0x45b840)
    virtual void LoadObjectScoreCurve() = 0;                                         // slot 6  (0x45ad30)
    // 0x45b730 eax-ignored: original loads index into eax as scratch addressing register, not a return value.
    virtual void SetParameter(int32_t index, float value) = 0;                       // slot 7  (0x45b730)
    virtual float GetEnvironmentScore(ifaces::cITSPerson *person) = 0;               // slot 8  (0x45a930)
    virtual int32_t GetRoomId(int16_t rawRoom, const float *position) = 0;           // slot 9  (0x45a870)
    virtual ~cITSEnvironmentScoreManager() = default;                                // slot 10 (0x45a290)
};

class cTSEnvironmentScoreManager : public cITSEnvironmentScoreManager {
public:
    static constexpr uint32_t kVTable = 0xdc8a04;
    static constexpr uint32_t kClassId = 0xed8fddab;
    static constexpr uint32_t kIid = cITSEnvironmentScoreManager::kIid;
    static constexpr uint32_t kSize = 0x44;

    enum ParameterIndex : int32_t {
        kParamWallScoreTarget = 0,     // +0x04: 14.0f
        kParamFloorScoreTarget = 1,    // +0x08: 23.0f
        kParamFloorWeight = 2,         // +0x0c: 0.25f
        kParamWallWeight = 3,          // +0x10: 0.25f
        kParamLightPenaltyWeight = 4,  // +0x14: 0.2f
        kParamLightMin = 5,            // +0x18: 0.55f
        kParamLightMax = 6,            // +0x1c: 0.9f
        kParamUnidentified7 = 7,       // +0x20: 0.5f (UNKNOWN: stored/writable via SetParameter, never read here)
        kParamOutdoorTileSize = 8,     // +0x24: 5.0f
        kParamCount = 9,
    };

    // One scoring category (wall, floor, or object) inside a room entry.
    struct CategoryScore {
        float mBeautySum = 0.0f;    // +0x00
        float mNegativeSum = 0.0f;  // +0x04
        float mCount = 0.0f;        // +0x08
        float mScore = 0.0f;        // +0x0c
    };
    static_assert(sizeof(CategoryScore) == 0x10, "CategoryScore size");

    // Per-room accumulator (map node payload, 0x3c bytes; RB-tree node is 0x14 + 0x3c = 0x50 bytes).
    // mIsIndoor is misleadingly named in this layout: FindOrCreateRoom (0x45b6a0) sets mIsIndoor = true and
    // mHasWallBehindCheck = true for unsigned roomId < 0x10000 (outdoor grid cells), while RebuildWallScores
    // (0x45bcc0) sets mIsIndoor = (RoomBehindWall(segment, 0) == 0) on the first wall-behind check.
    struct RoomScore {
        bool mIsIndoor = false;            // +0x00 (node +0x14)
        bool mHasWallBehindCheck = false;  // +0x01 (node +0x15)
        int32_t mCountAttr16 = 0;          // +0x04 (node +0x18)
        int32_t mCountAttr17 = 0;          // +0x08 (node +0x1c)
        CategoryScore mWall;               // +0x0c (node +0x20)
        CategoryScore mFloor;              // +0x1c (node +0x30)
        CategoryScore mObject;             // +0x2c (node +0x40)
    };
    static_assert(sizeof(RoomScore) == 0x3c, "RoomScore size");
    static_assert(offsetof(RoomScore, mHasWallBehindCheck) == 0x01, "mHasWallBehindCheck");
    static_assert(offsetof(RoomScore, mCountAttr16) == 0x04, "mCountAttr16");
    static_assert(offsetof(RoomScore, mCountAttr17) == 0x08, "mCountAttr17");
    static_assert(offsetof(RoomScore, mWall) == 0x0c, "mWall");
    static_assert(offsetof(RoomScore, mFloor) == 0x1c, "mFloor");
    static_assert(offsetof(RoomScore, mObject) == 0x2c, "mObject");

    using RoomScoreMap = std::map<int32_t, RoomScore>;

    cTSEnvironmentScoreManager();
    cTSEnvironmentScoreManager(const cTSEnvironmentScoreManager &) = delete;
    cTSEnvironmentScoreManager &operator=(const cTSEnvironmentScoreManager &) = delete;
    // Matches 0x45a290: does NOT call Shutdown(). Callers must call Shutdown() before the final Release()
    // so mObjectCurve is freed and message notifications are removed.
    ~cTSEnvironmentScoreManager() override;  // slot 10 (0x45a290)

    // 0x45a650: class factory registered by cTSSimCOMDirector.
    static cTSEnvironmentScoreManager *__cdecl Create();

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override;  // slot 0 (0x45b560)
    uint32_t AddRef() override;                               // slot 1 (0x45a3a0)
    uint32_t Release() override;                              // slot 2 (0x45b5a0)

    // cIGZMessageTarget2
    bool DoMessage(void *message) override;  // slot 3 (0x45a3b0)

    // cITSEnvironmentScoreManager
    void Init() override;                                                  // slot 4 (folded 0x1a9f00 -> slot 6)
    void Shutdown() override;                                              // slot 5 (0x45b840)
    void LoadObjectScoreCurve() override;                                  // slot 6 (0x45ad30)
    // 0x45b730 eax-ignored: original loads index into eax as scratch addressing register, not a return value.
    // Precondition: 0 <= index && index < kParamCount (neither original nor ours bounds-checks index).
    void SetParameter(int32_t index, float value) override;                // slot 7 (0x45b730)
    float GetEnvironmentScore(ifaces::cITSPerson *person) override;        // slot 8 (0x45a930)
    int32_t GetRoomId(int16_t rawRoom, const float *position) override;    // slot 9 (0x45a870)

    // Internal helpers (also exposed for direct differential tests and hook adapters where applicable).
    // Standalone helper matching 0x45b6a0 (original takes an out-iterator parameter and pops 8 bytes; ours returns RoomScore *).
    RoomScore *FindOrCreateRoom(int32_t roomId);
    float GetRoomNetScore(int32_t roomId) const;                                    // 0x45a7d0
    void AddObjectToRoom(ifaces::cTSObject *obj, RoomScore &room);                  // 0x45a2d0
    void RemoveObjectFromRoom(ifaces::cTSObject *obj, RoomScore &room);             // 0x45b5c0
    void RecomputeRoomScore(RoomScore &room);                                       // 0x45b870
    void RecomputeAllRoomScores();                                                  // 0x45b9e0
    void RefreshTimeOfDayAndScores();                                               // 0x45b530
    bool IsEligibleObject(ifaces::cTSObject *obj, bool allowNoShadow, bool allowUnavailable);  // 0x45b750
    static bool IsLeadMultiTileObject(ifaces::cTSObject *obj);
    void RebuildAll();                                                              // 0x45ae20
    void RebuildWallScores();                                                       // 0x45bcc0
    void RebuildFloorScores();                                                      // 0x45ba50
    void OnObjectRoomChanged(uint16_t objectId, int32_t oldRoom, int32_t newRoom);  // 0x45b1b0
    void OnObjectBeautyChanged(uint16_t objectId, uint16_t oldVal, uint16_t newVal);    // 0x45b360
    void OnObjectNegativeChanged(uint16_t objectId, uint16_t oldVal, uint16_t newVal);  // 0x45b010

    float mParams[kParamCount];          // +0x04
    cTSPiecewiseFunction *mObjectCurve;  // +0x28
    RoomScoreMap mRooms;                 // +0x2c
    bool mActive;                        // +0x34
    bool mIsNight;                       // +0x35
    MessageIdSet mMessageIds;            // +0x38
    uint32_t mRefCount;                  // +0x40
};

static_assert(sizeof(cTSEnvironmentScoreManager) == cTSEnvironmentScoreManager::kSize,
              "cTSEnvironmentScoreManager size");
static_assert(offsetof(cTSEnvironmentScoreManager, mParams) == 0x04, "mParams");
static_assert(offsetof(cTSEnvironmentScoreManager, mObjectCurve) == 0x28, "mObjectCurve");
static_assert(offsetof(cTSEnvironmentScoreManager, mRooms) == 0x2c, "mRooms");
static_assert(offsetof(cTSEnvironmentScoreManager, mActive) == 0x34, "mActive");
static_assert(offsetof(cTSEnvironmentScoreManager, mIsNight) == 0x35, "mIsNight");
static_assert(offsetof(cTSEnvironmentScoreManager, mMessageIds) == 0x38, "mMessageIds");
static_assert(offsetof(cTSEnvironmentScoreManager, mRefCount) == 0x40, "mRefCount");

// Qualified non-virtual forwarders for the hook table (never hook a virtual method pointer directly).
struct cTSEnvironmentScoreManagerAdapters {
    using Self = cTSEnvironmentScoreManager;

    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall AddRef(Self *self, void *);
    static uint32_t __fastcall Release(Self *self, void *);
    static bool __fastcall DoMessage(Self *self, void *, void *message);
    static void __fastcall Shutdown(Self *self, void *);
    static void __fastcall LoadObjectScoreCurve(Self *self, void *);
    // 0x45b730 eax-ignored: original loads index into eax as scratch addressing register, not a return value.
    static void __fastcall SetParameter(Self *self, void *, int32_t index, float value);
    static float __fastcall GetEnvironmentScore(Self *self, void *, ifaces::cITSPerson *person);
    static int32_t __fastcall GetRoomId(Self *self, void *, int32_t rawRoom, const float *position);
};
