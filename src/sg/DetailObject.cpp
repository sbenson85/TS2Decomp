// nGZSceneGraph::GetDetailObject (lane TI). See the header.
#include "sg/DetailObject.h"

#include "game/vtable.h"
#include "gz/cIGZFrameWork.h"
#include "ifaces/cISceneGraphSystemPrivate.h"
#include "rz/Singleton_20ddfb.h"

namespace nGZSceneGraph {

namespace {

constexpr uint32_t kServiceFirstId = 0xe5074b6b, kServiceSecondId = 0x25074b4d;

// The original's frame has one unwind action, ScopedRef::ReleaseObject on the holder, registered after the GetSystemService call.
struct ReleaseHolder {
    ScopedRef *holder;
    ~ReleaseHolder() { holder->ReleaseObject(); }
};

} // namespace

void *__cdecl GetDetailObject()
{
    void **const cache = &ts2_rva_10f9028;
    if (*cache == nullptr) {
        ScopedRef held{nullptr};
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(kServiceFirstId, kServiceSecondId, &held.mObject);
        ReleaseHolder release{&held};
        *cache = As<ifaces::cISceneGraphSystemPrivate>(held.mObject)->GetDisplayList();
    }
    return *cache;
}

} // namespace nGZSceneGraph
