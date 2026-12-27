#pragma once
// cTSAudioAmbienceSystem: the ambience service (class 0x6c1a7e40, interface 0x6c1a7e3d, service id 0x0c1e612a). RVAs are
// 1.18.0.187; the original's module is built for size.
//
// The system keeps a scene of what can be heard around the player (mScene: a grid of partitions holding nodes for water,
// roads, rooms, trees, objects...), loaded when a lot or a neighbourhood is. Its layers are the ambient sounds. In a pass,
// spread over ticks by a time budget, every layer visits every partition in earshot; at the pass's end the layers play
// what they gathered, and the next pass starts from where the listener then is. The layers' conditions and volumes come
// from primitives (season, weather, time of day...), made on demand and shared by all layers.
//
// The source is in two files: this class's services and passes in cTSAudioAmbienceSystem.size.cpp, the loading of the scene
// and the layers in cTSAudioAmbienceSystemScene.size.cpp.
//
// Standalone shape (docs/standalone-shape.md): the factory 0x22460b (the audio director registers it for class 0x6c1a7e40)
// is hooked to Create; the constructor 0x2229db is called only by it, and the vtables are referenced only by the
// constructor and the destructor, so every system carries ours and the slots need no adapters.
#include "audio/cITSAudioAmbienceLayer.h"
#include "audio/cITSAudioAmbiencePrimitive.h"
#include "audio/cTSAudioAmbienceProperties.h" // NameHash
#include "audio/cTSAudioAmbienceSceneCache.h"
#include "audio/cTSAudioSoundManager.h" // AudioCurve
#include "compgeom/CompGeom.h"
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ts/cCheatCommand.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>
#include <vector>

class cIGZMessage2Standard;
namespace ifaces {
class cTSObject;
}
namespace nTSWorld {
struct WorldTile;
}

// The property sets' names, which static initialisers hash.
TS2_OWNED_STATIC(audioambience::NameHash, 10cc540); // "AmbienceSceneNodeConstants"
TS2_OWNED_STATIC(audioambience::NameHash, 10cc548); // "PrimitiveClassIds"
TS2_OWNED_STATIC(audioambience::NameHash, 10cc550); // "AmbienceSystem"

// The partitions in earshot, as the scene cache hands them out.
using AudioAmbiencePartitionList = std::list<cITSAudioAmbienceScenePartition *>;

// cITSAudioAmbienceSystem (iid 0x6c1a7e3d): slots 3-9. Slots 3 and 4 are also cIGZSystemService's Init / Shutdown (the +8
// face's slots 8 / 9 are the thunks 0x224cdb / 0x2256a5).
class cITSAudioAmbienceSystem : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6c1a7e3d;

    virtual bool Init() = 0;                                              // 3 (0x224bd4)
    virtual bool Shutdown() = 0;                                          // 4 (0x2254bf)
    virtual AudioAmbiencePartitionList *GetActivePartitions() = 0;        // 5 (0x224777)
    virtual AudioAmbienceState *GetState() = 0;                           // 6 (0x225280)
    virtual uint32_t GetPrimitiveId(const cRZString *name) = 0;           // 7 (0x2248ac)
    virtual bool GetPrimitive(uint32_t id, uint32_t iid, void **out) = 0; // 8 (0x22477f)
    virtual float GetRoomScale(uint32_t room) = 0;                        // 9 (0x2249a2)
};

class cTSAudioAmbienceSystem : public cITSAudioAmbienceSystem,
                               public cIGZMessageTarget2,
                               public rz::cRZSystemService,
                               public cCheatCommand {
public:
    static constexpr uint32_t kSize = 0x138;
    static constexpr uint32_t kServiceId = 0x0c1e612a;
    static constexpr int32_t kPriority = -3000000;
    static constexpr uint32_t kIid = cITSAudioAmbienceSystem::kIid;

    using LayerList = std::list<cRZAutoRefCount<cITSAudioAmbienceLayer>>;

    cTSAudioAmbienceSystem();                    // 0x2229db
    ~cTSAudioAmbienceSystem() noexcept override; // 0x222c12; deleting 0x222d56 (+0xc thunk 0x222d4e, +0x24 thunk 0x222d46)
    cTSAudioAmbienceSystem(const cTSAudioAmbienceSystem &) = delete;
    cTSAudioAmbienceSystem &operator=(const cTSAudioAmbienceSystem &) = delete;

    static cTSAudioAmbienceSystem *__cdecl Create(); // 0x22460b

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x225284; thunks 0x2252c3 / 0x2252cb / 0x2252db / 0x2252d3
    uint32_t AddRef() override;                              // 0x2239ab; thunks 0x2239b3 / 0x2239bb / 0x2239cb / 0x2239c3
    uint32_t Release() override;                             // 0x2252e3; thunks 0x2252eb / 0x2252f3 / 0x225303 / 0x2252fb

    // ---- cITSAudioAmbienceSystem / cIGZSystemService ----
    bool Init() override;
    bool Shutdown() override;
    AudioAmbiencePartitionList *GetActivePartitions() override;
    AudioAmbienceState *GetState() override { return &mState; }
    // The class id the names' set gives a primitive's name (any case), else the name read as a number.
    uint32_t GetPrimitiveId(const cRZString *name) override;
    // The primitive of class `id`, made on first use; false when there is none or it lacks the interface.
    bool GetPrimitive(uint32_t id, uint32_t iid, void **out) override;
    // How large a room is, against the lot's largest; 1 outdoors (room 0) and for a room not known.
    float GetRoomScale(uint32_t room) override;
    bool OnTick(uint32_t counter) override; // +8 slot 10, 0x225212

    // ---- cIGZMessageTarget2 (+4) ----
    bool DoMessage(void *message) override; // 0x224554

    // ---- cCheatCommand (+0x24): a command that does nothing ----
    void Execute(nGZCommandParser::cIArguments *args) override; // folded 0x300a0
    const char *GetName() override;                             // 0x22520c
    const char *GetDescription() override;                      // 0x2244d6

    // ---- the passes ----
    void Update(uint32_t seconds);  // 0x2256ad: goes on with the pass for one time budget
    void SetActive(bool active);    // 0x225457: tells the layers when it changes
    void ResetCursors();            // 0x225425: the pass is at its end
    void Reload();                  // 0x225352: the scene emptied, and loaded again on a lot
    void ClearLayers();             // 0x2244dc
    void ShutdownPrimitives();      // 0x22530b
    void SetState(const nGZCompGeom::Vec3 *position, float minZ); // 0x2254a3
    void LoadCurve(cRZString *points); // 0x22544f: the radius curve

    // ---- loading: property sets and layers ----
    bool LoadNodeConstants();     // 0x22515a
    bool LoadPrimitiveClassIds(); // 0x2250a2: false when they are loaded already
    // 0x224ce3: the radius curves and the layers the "AmbienceSystem" set describes. True though none may have loaded;
    // false without the set.
    bool LoadLayers();

    // ---- loading: the scene ----
    bool SetupLotPartitions();          // 0x223cb4: around the lot's tiles; false without a world
    bool SetupNeighborhoodPartitions(); // 0x22418d: around the terrain above the water; false when there is none
    bool AddObjectNodes();              // 0x2232e1: a node for each of the lot's objects that has one. Always true
    bool AddTileNodes();                // 0x222d78: water, rooms and the road; counts the rooms' tiles. Always true
    bool AddNeighborhoodNodes();        // 0x22334d: land, water, trees and lots; false without a neighbourhood

    // 0x22318c: false for an object with no node: out of the world, or without ambience names that mean something.
    bool AddObjectNode(ifaces::cTSObject *object);
    // 0x224646: the names in the object's own string table, else in its semi-globals'; false when neither has any.
    bool GetObjectNodeNames(ifaces::cTSObject *object, cRZString *names);
    // 0x2239d3: adds up the type and flag bits of a list "type:flags, type, ...", skipping unknown names.
    bool ParseNodeNames(const cRZString *names, uint32_t *typeId, uint32_t *flags);

    // ---- the message handlers ----
    bool OnUnload(cIGZMessage2Standard *message);           // 0x224af6
    bool OnNeighborhoodLoaded(cIGZMessage2Standard *message); // 0x224aae
    bool OnLotLoaded(cIGZMessage2Standard *message);        // 0x224b1e
    bool OnModeEnter(cIGZMessage2Standard *message);        // 0x224a01: reloads for a first word of 2
    bool OnModeChange(cIGZMessage2Standard *message);       // 0x224b65: reloads for a first word of 0
    bool OnReload(cIGZMessage2Standard *message);           // 0x224bca
    bool OnListenerMoved(cIGZMessage2Standard *message);    // 0x224a68

    cIGZMessageTarget2 *MessageTarget() { return this; }
    cIGZSystemService *Service() { return this; }

    // +0x00 .. +0x2f: the faces, with cRZSystemService's and cCheatCommand's members
    bool mActive = false;                                             // 0x30
    MessageIdSet mMessageIds;                                         // 0x34
    cRZAutoRefCount<cITSAudioAmbienceSceneCache> mScene;              // 0x3c
    LayerList mLayers;                                                // 0x40
    AudioAmbienceState mState{};                                      // 0x48
    cRZAutoRefCount<cIGZPropertySetString> mTuning;                   // 0x60 "AmbienceSystem"
    cRZAutoRefCount<cIGZPropertySetString> mNodeConstants;            // 0x64 scene node type and flag bits, by name
    std::vector<cRZAutoRefCount<cITSAudioAmbiencePrimitive>> mPrimitives; // 0x68 those made so far
    cRZAutoRefCount<cIGZPropertySetString> mPrimitiveClassIds;        // 0x74 by name
    AudioCurve mRadiusCurve;                                          // 0x78 the earshot by zoom
    cRZString mNeighborhoodRadiusCurve;                               // 0x88 the curve's points in the neighbourhood
    cRZString mLotRadiusCurve;                                        // 0xa8 and on a lot
    cRZAutoRefCount<cITSAudioAmbienceGlobalPrimitive> mZoom;          // 0xc8
    alignas(8) cRZStopwatch mTickWatch;                               // 0xd0 (its counts are 64-bit) milliseconds since the last tick
    cRZStopwatch mBudgetWatch;                                        // 0xe8
    LayerList::iterator mLayerCursor;                                 // 0x100 the pass: the next layer to visit ...
    LayerList::iterator mLayerEnd;                                    // 0x104
    AudioAmbiencePartitionList::iterator mPartitionCursor;            // 0x108 ... this partition
    AudioAmbiencePartitionList::iterator mPartitionEnd;               // 0x10c
    float mLargestRoom = 1.0f;                                        // 0x110 in tiles
    std::unordered_map<uint32_t, uint32_t> mRoomTileCounts;           // 0x114 by room
};

static_assert(sizeof(cTSAudioAmbienceSystem) == cTSAudioAmbienceSystem::kSize, "cTSAudioAmbienceSystem size");
static_assert(offsetof(cTSAudioAmbienceSystem, mParser) == 0x28, "mParser");
static_assert(offsetof(cTSAudioAmbienceSystem, mActive) == 0x30, "mActive");
static_assert(offsetof(cTSAudioAmbienceSystem, mMessageIds) == 0x34, "mMessageIds");
static_assert(offsetof(cTSAudioAmbienceSystem, mScene) == 0x3c, "mScene");
static_assert(offsetof(cTSAudioAmbienceSystem, mLayers) == 0x40, "mLayers");
static_assert(offsetof(cTSAudioAmbienceSystem, mState) == 0x48, "mState");
static_assert(offsetof(cTSAudioAmbienceSystem, mTuning) == 0x60, "mTuning");
static_assert(offsetof(cTSAudioAmbienceSystem, mPrimitives) == 0x68, "mPrimitives");
static_assert(offsetof(cTSAudioAmbienceSystem, mPrimitiveClassIds) == 0x74, "mPrimitiveClassIds");
static_assert(offsetof(cTSAudioAmbienceSystem, mRadiusCurve) == 0x78, "mRadiusCurve");
static_assert(offsetof(cTSAudioAmbienceSystem, mNeighborhoodRadiusCurve) == 0x88, "mNeighborhoodRadiusCurve");
static_assert(offsetof(cTSAudioAmbienceSystem, mLotRadiusCurve) == 0xa8, "mLotRadiusCurve");
static_assert(offsetof(cTSAudioAmbienceSystem, mZoom) == 0xc8, "mZoom");
static_assert(offsetof(cTSAudioAmbienceSystem, mTickWatch) == 0xd0, "mTickWatch");
static_assert(offsetof(cTSAudioAmbienceSystem, mBudgetWatch) == 0xe8, "mBudgetWatch");
static_assert(offsetof(cTSAudioAmbienceSystem, mLayerCursor) == 0x100, "mLayerCursor");
static_assert(offsetof(cTSAudioAmbienceSystem, mPartitionEnd) == 0x10c, "mPartitionEnd");
static_assert(offsetof(cTSAudioAmbienceSystem, mLargestRoom) == 0x110, "mLargestRoom");
static_assert(offsetof(cTSAudioAmbienceSystem, mRoomTileCounts) == 0x114, "mRoomTileCounts");
