#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/MessageIdSet.h"
#include "rz/RZUnknownBase.h"
#include "rz/cRZString.h"
#include "sg/cCameraEffectsSupport.h" // cITSVisualEffectFull
#include "simantics/cTSBehaviorTree.h" // RefPtrVector
#include "ts/cTSNHoodOccupantManager.h" // cITSNHoodOccupantManager, cTSNHoodRoadTile, cTSNHoodRoadTileVector
#include "ts/cTSNHoodTerrain.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nTSSG::cNHoodAutomata (lane 261216b): manages neighbourhood road automata visual effects.
// Listens for road occupant changes (0x4c095286) and the "carsOnRight" property (0xec3f4948), loads the 32 per-tile
// road track splines from the [AutomataTracks] INI section (16 right-hand drive + 16 reversed left-hand drive),
// traces road groups from cITSNHoodOccupantManager into 3D world-space splines sampled against cITSNHoodTerrain, and
// drives one cITSVisualEffectFull per road group through cITSEffectsManager.
//
// RVAs 1.18.0.187, all /O2. 0x7c bytes. CLSID 0x6c9d07cd (nTSSG::cDllCOMDirector, COMDirectorData.cpp).
// Faces: rz::cRZUnknown (+0, vtable 0xdb3a28, 6 slots), nTSSG::cINHoodAutomata (+8, 0xdb3a44, 8 slots, iid 0x4c9d07be),
// cIGZMessageTarget2 (+0xc, 0xdb3a68, 4 slots, iid 0x452294aa).

namespace nTSSG {

// A 2D tile-local waypoint in [0, 10] x [0, 10] world units (elements of the 32-entry global track table 0x10d9114).
struct AutomataPoint2 {
    float x;
    float y;
};
static_assert(sizeof(AutomataPoint2) == 8);

// A 3D world-space spline waypoint (x, y, terrain height z) sent to cITSVisualEffectFull::EventAlias(0xe, ...).
struct AutomataPoint3 {
    float x;
    float y;
    float z;
};
static_assert(sizeof(AutomataPoint3) == 12);

using AutomataTrack = std::vector<AutomataPoint2>;
using AutomataTrackTable = std::vector<AutomataTrack>;
static_assert(sizeof(AutomataTrackTable) == 12);

// Counted COM pointer member (4 bytes): null on construction, Release() on destruction.
template <class T> struct AutomataRef {
    T *mObject = nullptr;

    AutomataRef() = default;
    AutomataRef(const AutomataRef &other) : mObject(other.mObject)
    {
        if (mObject) mObject->AddRef();
    }
    AutomataRef &operator=(const AutomataRef &other)
    {
        Assign(other.mObject);
        return *this;
    }
    ~AutomataRef()
    {
        if (mObject) mObject->Release();
    }

    T *Get() const { return mObject; }
    T *operator->() const { return mObject; }
    explicit operator bool() const { return mObject != nullptr; }

    // Clears the pointer before releasing so re-entrant Release sees null (matches original `mov [x], 0; call Release`).
    void Reset()
    {
        if (T *old = mObject) {
            mObject = nullptr;
            old->Release();
        }
    }

    // AddRef new, store, then Release old (matches original `0x2b49e4` / `0x2b4a0e`).
    void Assign(T *next)
    {
        T *old = mObject;
        if (next != old) {
            if (next) next->AddRef();
            mObject = next;
            if (old) old->Release();
        }
    }
};
static_assert(sizeof(AutomataRef<cITSNHoodTerrain>) == 4);
static_assert(sizeof(AutomataRef<cITSNHoodOccupantManager>) == 4);
static_assert(sizeof(AutomataRef<cITSVisualEffectFull>) == 4);

// The +8 interface (game vtable 0xdb3a44, 8 slots; pure base 0xdb3a04).
class cINHoodAutomata : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c9d07be;

    // slot 3, 0x2b49b0 (ret 0, EH): acquires terrain & occupant manager, reads "carsOnRight", loads tracks, builds
    // paths, watches "carsOnRight", registers message notifications, marks initialised. Always returns true.
    virtual bool Initialize() = 0;
    // slot 4, 0x2b54e0 (ret 0, EH): if initialised, removes message & property notifications, stops effects, releases
    // occupant manager & terrain, clears initialised. Always returns true.
    virtual bool Shutdown() = 0;
    // slot 5, 0x2b51d0 (ret 0): rebuilds paths when dirty, then starts effects when enabled and none are active.
    virtual void Update() = 0;
    // slot 6, 0x2b5490 (ret 4): updates drive-side flag; if changed, stops effects, clears paths, and rebuilds paths.
    virtual void SetCarsOnRight(bool carsOnRight) = 0;
    // slot 7, 0x2b5480 (ret 4, library tail-jump to std::basic_string<char>::assign 0x154bb0, no status row / not hooked):
    // assigns mEffectName.
    virtual void SetEffectName(const char *name) = 0; // 0x2b5480 eax-ignored: tail-calls std::string::assign; only caller cTSSGSystem::NhoodEntered ignores eax
};

} // namespace nTSSG

// Game globals owned by cNHoodAutomata's INI track loader (destroyed at exit by StaticInitHT slot 166, 0xd918a0).
TS2_OWNED_STATIC(bool, 10d9110);
TS2_OWNED_STATIC(nTSSG::AutomataTrackTable, 10d9114);

namespace nTSSG {

inline bool &AutomataTracksLoaded() { return ts2_rva_10d9110; }
inline AutomataTrackTable &AutomataTracks() { return ts2_rva_10d9114; }

class cNHoodAutomata : public rz::cRZUnknown, public cINHoodAutomata, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kVTable = 0xdb3a28;
    static constexpr uint32_t kAutomataVTable = 0xdb3a44;
    static constexpr uint32_t kMessageVTable = 0xdb3a68;
    static constexpr uint32_t kClassId = 0x6c9d07cd;
    static constexpr uint32_t kAutomataIid = cINHoodAutomata::kIid;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    static constexpr uint32_t kPropertyServiceId = 0x0ac1887e;
    static constexpr uint32_t kPropertySetIid = 0x4bb0d269;
    static constexpr uint32_t kPropertyNotifierIid = 0x6bb22f38;
    static constexpr uint32_t kRoadOccupantChangedMessage = 0x4c095286;
    static constexpr uint32_t kCarsOnRightMessage = 0xec3f4948;
    static constexpr uint32_t kRoadOccupantIid = 0xabd4c3f4;
    static constexpr uint32_t kTrackConfigOptionId = 0x4c9faa54;
    static constexpr uint32_t kMaxRoadGroups = 10;
    static constexpr uint32_t kPathEventKind = 0xe;
    static constexpr size_t kTrackCount = 32;

    cNHoodAutomata();           // 0x2b3c60
    ~cNHoodAutomata() override; // 0x2b42c0; deleting dtor slot 3 at 0x2b4400
    cNHoodAutomata(const cNHoodAutomata &) = delete;
    cNHoodAutomata &operator=(const cNHoodAutomata &) = delete;

    // 0x2b48b0 (cdecl): allocates and constructs cNHoodAutomata, returning the +8 cINHoodAutomata face (or null).
    static cINHoodAutomata *__cdecl Create();

    // cIGZUnknown (primary +0 and secondary faces +8 / +0xc via compiler adjustor thunks 0x2b527b / 0x2b5283).
    bool QueryInterface(uint32_t riid, void **out) override; // 0x2b5230
    uint32_t AddRef() override;                              // folded 0x146a50 (cRZUnknown)
    uint32_t Release() override;                             // folded 0x1f9aa0 (cRZUnknown)

    // cINHoodAutomata (+8 face).
    bool Initialize() override;                // 0x2b49b0
    bool Shutdown() override;                  // 0x2b54e0
    void Update() override;                    // 0x2b51d0
    void SetCarsOnRight(bool carsOnRight) override; // 0x2b5490
    void SetEffectName(const char *name) override; // 0x2b5480 (library tail-jump, not hooked) eax-ignored: tail-calls std::string::assign; only caller cTSSGSystem::NhoodEntered ignores eax

    // cIGZMessageTarget2 (+0xc face).
    bool DoMessage(void *message) override; // 0x2b4670

    // Private member helpers (exposed for differential tests).
    __declspec(noinline) void RebuildPaths(); // 0x2b44d0
    __declspec(noinline) void BuildRoadGroupPath(const cTSNHoodRoadTileVector &tiles,
                                                 std::vector<AutomataPoint3> &outPath); // 0x2b4420
    __declspec(noinline) void AppendTileTrack(std::vector<AutomataPoint3> &outPath, const cTSNHoodRoadTile &tile,
                                              int32_t dir, int32_t turn); // 0x2b4770
    __declspec(noinline) void StopEffects();                              // 0x2b5120
    __declspec(noinline) void StartEffects();                             // 0x2b55f0

    // Static / file-local track-table helpers (exposed for differential tests).
    static __declspec(noinline) void __cdecl LoadTrackConfig(); // 0x2b4ce0
    static __declspec(noinline) void __cdecl ParseTrackKey(const cIGZString *key, const cIGZString *value,
                                                           void *context); // 0x2b5290
    static __declspec(noinline) void __cdecl BuildLeftHandTracks();        // 0x2b4ba0
    static __declspec(noinline) void __cdecl ResolveTileTurn(const cTSNHoodRoadTile *prev, const cTSNHoodRoadTile *curr,
                                                             const cTSNHoodRoadTile *next, int32_t *outDir,
                                                             int32_t *outTurn); // 0x2b4920

    // +0x00 cRZUnknown (8 B), +0x08 cINHoodAutomata (4 B), +0x0c cIGZMessageTarget2 (4 B).
    bool mInitialized = false;                                // +0x10
    bool mEnabled = true;                                     // +0x11
    bool mDirty = false;                                      // +0x12
    std::vector<std::vector<AutomataPoint3>> mRoadPaths;      // +0x14
    uint32_t mDriveOnLeft = 0;                                // +0x20 (0 = carsOnRight, 1 = drive on left)
    AutomataRef<cITSNHoodTerrain> mTerrain;                   // +0x24
    AutomataRef<cITSNHoodOccupantManager> mOccupantManager;   // +0x28
    MessageIdSet mMessageIds;                                 // +0x2c
    std::vector<AutomataRef<cITSVisualEffectFull>> mEffects;  // +0x34
    cRZString mEffectName;                                    // +0x40 ("nhoodRoadPath")
    // UNKNOWN: zero-initialised in ctor (0x2b3c60) and destroyed as a vector of counted pointers (0x14c060) in dtor
    // (0x2b42c0); no method of cNHoodAutomata reads or writes it.
    RefPtrVector mUnidentified60;                             // +0x60
    // UNKNOWN: zero-initialised in ctor (0x2b3c60) and freed as a vector of 4-byte elements in dtor (0x2b42c0); no
    // method of cNHoodAutomata reads or writes it.
    std::vector<uint32_t> mUnidentified6C;                    // +0x6c
    // UNKNOWN: 4 bytes between +0x78 and sizeof 0x7c (operator new(0x7c) in 0x2b48b0, delete 0x7c in 0x2b4400);
    // untouched by original ctor (0x2b3c60), dtor, and all methods of cNHoodAutomata; our constructor zero-initialises it.
    uint32_t mUnidentified78 = 0;                             // +0x78
};

static_assert(sizeof(cNHoodAutomata) == 0x7c, "cNHoodAutomata size");
static_assert(offsetof(cNHoodAutomata, mInitialized) == 0x10);
static_assert(offsetof(cNHoodAutomata, mEnabled) == 0x11);
static_assert(offsetof(cNHoodAutomata, mDirty) == 0x12);
static_assert(offsetof(cNHoodAutomata, mRoadPaths) == 0x14);
static_assert(offsetof(cNHoodAutomata, mDriveOnLeft) == 0x20);
static_assert(offsetof(cNHoodAutomata, mTerrain) == 0x24);
static_assert(offsetof(cNHoodAutomata, mOccupantManager) == 0x28);
static_assert(offsetof(cNHoodAutomata, mMessageIds) == 0x2c);
static_assert(offsetof(cNHoodAutomata, mEffects) == 0x34);
static_assert(offsetof(cNHoodAutomata, mEffectName) == 0x40);
static_assert(offsetof(cNHoodAutomata, mUnidentified60) == 0x60);
static_assert(offsetof(cNHoodAutomata, mUnidentified6C) == 0x6c);
static_assert(offsetof(cNHoodAutomata, mUnidentified78) == 0x78);

// Hook-table ABI adapter for the constructor (the switch together with Create 0x2b48b0).
struct cNHoodAutomataAdapters {
    static cNHoodAutomata *__fastcall Construct(void *memory, void *); // 0x2b3c60
};

} // namespace nTSSG
