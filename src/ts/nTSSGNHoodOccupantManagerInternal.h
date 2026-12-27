// Shared private declarations of nTSSG::cNHoodOccupantManager's implementation files (nTSSGNHoodOccupantManager*.cpp):
// the slot numbers, ids, small value types and helpers that more than one of them uses. Not part of the class's interface.
#pragma once

#include "ts/nTSSGNHoodOccupantManager.h"

#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cITSNHoodOccupant.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesE.h"
#include "rz/MiscHelpersB.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SgSystemService.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "simantics/ServiceRefVector.h"
#include "world/WorldService.h"
#include <bit>
#include <cmath>
#include <new>

namespace nTSSG::occupant_detail {

using Get0 = uint32_t(__thiscall *)(void *);

// The cached scene-graph system (owned static 0x10cc458, sg/SgSystemService.h), through the getter the original inlines.
inline void *InlinedStateService()
{
    return CachedServiceGetter<ts2_rva_10cc458, cNHoodOccupantManager::kSgSystemIdA, cNHoodOccupantManager::kSgSystemIdB>();
}

// The cached scene manager cell (owned static 0x10cc460).
inline void *&SceneManagerCell() { return ts2_rva_10cc460; }

// Shared ids and values of the scene-building and occupant-builder files (nTSSGNHoodOccupantManagerScene.cpp, ...Occupants.cpp).
// A node's children as slot 42 gives them: the first child and the end (a child's slot 38 steps to the next).
struct NodeChildren {
    void *mFirst;
    void *mUnknown;
    void *mEnd;
};


// A property name: a std::string built by the game's constructor (0x1773e0, ours: ServiceStringObject::ConstructFromText, src/std/StdInstances.h), its heap buffer (above 15
// characters) freed through FreeStringBuffer (0x152b80), as the original's inlined destructor does.
struct PropertyName {
    as2::RawString mText;
    explicit PropertyName(const char *text)
    {
        reinterpret_cast<ServiceStringObject *>(&mText)->ConstructFromText(text); // 0x1773e0
    }
    // The name as the property services take it.
    const GZServiceString *Key() const { return reinterpret_cast<const GZServiceString *>(&mText); }
    PropertyName(const PropertyName &) = delete;
    PropertyName &operator=(const PropertyName &) = delete;
    ~PropertyName()
    {
        if (mText.mCapacity > 15) appdebugger::FreeStringBuffer(&mText, mText.mPtr, mText.mCapacity);
    }
};

// A service from the framework object (game global 0x10c9378) through its slot 5, held for the scope and released through
// 0x1cbd79. Null when there is no framework object or it answers none (the callers then call through null, as the original).
struct HeldService {
    ScopedRef mRef{nullptr};
    HeldService(uint32_t classId, uint32_t iid)
    {
        if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(classId, iid, &mRef.mObject);
    }
    template <class Service> Service *Get() const { return static_cast<Service *>(mRef.mObject); }
    HeldService(const HeldService &) = delete;
    HeldService &operator=(const HeldService &) = delete;
    ~HeldService() noexcept(false) { mRef.ReleaseObject(); }
};

inline constexpr uint32_t kShapeNodeIid = 0xa516cd10;

using Query = uint32_t(__thiscall *)(void *, uint32_t, void *);
// The bit of the "ShapeColor" flag in the cached shape registry (defined in nTSSGNHoodOccupantManagerMessages.cpp).
uint32_t ShapeColorMask();

// The occupant's scene node (null when it has none) and its kind.
inline void *OccupantNode(cIGZUnknown *occupant)
{
    return As<ifaces::cITSNHoodOccupant>(occupant)->GetNode();
}
// A node answered by an occupant's GetNode or a shape reference, seen as the renderable face the flag and colour walks use
// (the original calls the walks on the pointer as it stands, without a query).
inline nGZSceneGraph::cIRenderableNode *AsRenderable(void *node)
{
    return static_cast<nGZSceneGraph::cIRenderableNode *>(node);
}
inline uint32_t OccupantType(cIGZUnknown *occupant)
{
    return As<ifaces::cITSNHoodOccupant>(occupant)->GetOccupantType();
}

// An occupant's placement object (its GetPlacement; the original calls slot 6 on the pointer as it stands, so the cast to
// this view is unchecked). A local view: the class is not in db/classes.jsonl yet, so its slots 3-5 (never called by the
// occupant manager, no RVA evidence) stay Unidentified*.
class cINHoodPlacement : public cIGZUnknown {
public:
        virtual void UnidentifiedPlacementSlot3() = 0;
    virtual void UnidentifiedPlacementSlot4() = 0;
    virtual void UnidentifiedPlacementSlot5() = 0;
    virtual void GetPosition(float *position) = 0; // 6: three floats
};

// A counted local: AddRef when made, Release when it goes (also when unwinding).
struct CountedLocal {
    void *mObject;
    explicit CountedLocal(cIGZUnknown *object) : mObject(object)
    {
        if (object) object->AddRef();
    }
    CountedLocal(const CountedLocal &) = delete;
    CountedLocal &operator=(const CountedLocal &) = delete;
    ~CountedLocal()
    {
        if (mObject) static_cast<cIGZUnknown *>(mObject)->Release();
    }
};

inline constexpr uint32_t kMergedLayerPriority = 999;     // 0xaeb070's second argument for the rebuilt layers
// The merged flora node (BuildFloraNode 0x2a5a40).
inline constexpr uint32_t kFloraChildClass = 0xfc6eb1f7;  // its four parts (framework slot 3 with 0x3c6eb1f0)
inline constexpr uint32_t kFloraChildIid = 0x3c6eb1f0;
inline constexpr float kQuarterTurnDegrees = 90.0f;       // image 0xdb35ac
inline constexpr float kDegreesToRadians = 0.017453292f;  // image 0xdb0998

inline constexpr uint32_t kFloraSettingB = 0x15;          // and, for one lot, (0x15, 1)

inline constexpr uint32_t kLayerBuilderIid = 0x5ba38381;  // the merge node's face kept at +0xa8


// An entry of a merge node's props list (0x34 bytes, filled by game code): two strings of the allocator service's kind and a
// word.
struct PropsEntry {
    as2::RawString mFirst;  // +0
    as2::RawString mSecond; // +0x18
    uint32_t mWord;         // +0x30
};
static_assert(sizeof(PropsEntry) == 0x34);
// The list as a vector; its destruction is the shared tidy 0x2a4ef0 (strings emptied and their buffers freed through
// 0x152b80, second first; the block freed through the allocator service's slot 4).
struct PropsList {
    PropsEntry *mFirst = nullptr;
    PropsEntry *mLast = nullptr;
    PropsEntry *mEnd = nullptr;
    PropsList() = default;
    PropsList(const PropsList &) = delete;
    PropsList &operator=(const PropsList &) = delete;
    ~PropsList()
    {
        if (!mFirst) return;
        for (PropsEntry *entry = mFirst; entry != mLast; ++entry) {
            for (as2::RawString *text : {&entry->mSecond, &entry->mFirst}) {
                if (text->mCapacity > 15) appdebugger::FreeStringBuffer(text, text->mPtr, text->mCapacity);
                text->mSize = 0;
                text->mCapacity = 15;
                text->mBuf[0] = 0;
            }
        }
        as2::FreeViaAllocatorService(mFirst, 0);
        mFirst = mLast = mEnd = nullptr;
    }
};

// A layer's merge node (a local view like cINHoodPlacement, pending a db/classes.jsonl entry; class 0x4ef8f0c0, kept at +0x98; its cIGeometryNode-shaped face 0x5ba38381 is kept at +0xa8). Names
// are ours; slot 4 is not called here.
class cINHoodLayerMerge : public cIGZUnknown {
public:
    virtual uint32_t AddOccupant(cIGZUnknown *occupant, uint32_t optionBit) = 0; // 3
    // Slot 4 is not called by the occupant manager.
    virtual void UnidentifiedMergeSlot4() = 0;
    virtual uint32_t Reset() = 0;                                                // 5
    virtual bool ListProps(void *occupant, PropsList *list) = 0;                 // 6: the occupant's props entries
};

inline constexpr uint32_t kGroupNodeClass = 0x65245517; // created through the framework's slot 3 with kShapeNodeIid


// Assigns a counted pointer as the original's inline sequence: nothing when equal, else AddRef the new one, store, Release
// the old one.
inline void AssignCounted(SGCountedRef &ref, cIGZUnknown *object)
{
    cIGZUnknown *old = ref.mObject;
    if (object == old) return;
    if (object) object->AddRef();
    ref.mObject = object;
    if (old) old->Release();
}

} // namespace nTSSG::occupant_detail
