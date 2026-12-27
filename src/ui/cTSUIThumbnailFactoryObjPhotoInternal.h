#pragma once
// What the thumbnail factories of cTSUIThumbnailFactoryObjPhoto.h share. Internal to their .cpp files.
#include "game/owned.h"
#include "rz/StaticGetters.h" // GZCOM
#include "gz/cRZAutoRefCount.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cITSSGSystem.h"
#include "sg/cObject.h"

#include <cstdint>

namespace thumbfactory {

constexpr uint32_t kTransformNodeClassId = 0x65246462;
constexpr uint32_t kShapeRefNodeClassId = 0x65245517;
constexpr uint32_t kSceneObjectClassId = 0xfa1c39f7; // the component of a lot object that is its scene object

constexpr int32_t kSkipFlag = 0xf; // FindNodeByName: do not look below nodes with this flag

inline nTSSG::cITSSGSystem *StateService()
{
    return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
}

template <class Iface> bool CreateObject(uint32_t classId, uint32_t iid, cRZAutoRefCount<Iface> &out)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, out.AsPPVoid())) != 0;
}

struct NoSlots {}; // what padslots::PadAfter counts from in a face that starts with slots nobody calls

// Holds the scene object an interface query filled in. A scene object is counted through its cIEdithObjectAggregate
// base: its node face has an AddRef and Release of its own, so cRZAutoRefCount cannot tell which is meant.
template <class SceneObject> class SceneObjectRef {
public:
    SceneObjectRef() = default;
    SceneObjectRef(const SceneObjectRef &) = delete;
    SceneObjectRef &operator=(const SceneObjectRef &) = delete;
    ~SceneObjectRef()
    {
        if (mObject) static_cast<cIEdithObjectAggregate *>(Get())->Release();
    }

    void **AsPPVoid() { return &mObject; } // once, while empty
    SceneObject *Get() const { return static_cast<SceneObject *>(mObject); }
    SceneObject *operator->() const { return Get(); }
    explicit operator bool() const { return mObject != nullptr; }

private:
    void *mObject = nullptr;
};

} // namespace thumbfactory
