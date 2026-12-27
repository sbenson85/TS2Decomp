#pragma once
#include "cas/cTSCASLockedObjectData.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <map>

class cITSPersistDBSegment;

namespace nTSCASCore {

// The order of the manager's keys.
struct LockedObjectKeyLess {
    bool operator()(const LockedObjectKey &a, const LockedObjectKey &b) const; // 0xcfe660 (ret 4, on the first key)
};

// nTSCASCore::cTSCASLockedObjectManager (0xc bytes, vftable 0xeba980): the locked object data already loaded or worked out,
// by what they were worked out for (0xd01440). Null for one that could not be.
class cTSCASLockedObjectManager {
public:
    static constexpr uint32_t kVTable = 0xeba980;
    using Map = std::map<LockedObjectKey, cRZAutoRefCount<cTSCASLockedObjectData>, LockedObjectKeyLess>; // operator new's nodes

    cTSCASLockedObjectManager() {}          // 0xcfdf50
    virtual ~cTSCASLockedObjectManager() {} // 0xcfe450; slot 0, the deleting destructor 0xcfe720
    cTSCASLockedObjectManager(const cTSCASLockedObjectManager &) = delete;
    cTSCASLockedObjectManager &operator=(const cTSCASLockedObjectManager &) = delete;

    void Clear() { mObjects.clear(); } // 0xcfebc0
    void RegisterNoFactory();          // 0xd005c0: the persist resource manager's slot 20 with no factory for the type

    // 0xcfeee0 (ret 0x10): a new object for the meshes `worn` on `part`, counted for the caller, its points where the data
    // has them. False, and `out` as it was, for a key without a part.
    bool CreateLockedObject(const PartMeshEntry &part, const LockedObjectKey &key, const MeshOverlayVector &worn,
                            cTSCASLockedObject **out);
    // 0xd01440 (ret 0xc): the data for the key: known already, saved in some package, or worked out now and saved in the
    // accessory cache. Null when there is nothing worn to work it out from. The manager keeps the reference.
    cTSCASLockedObjectData *FindOrBuildData(const PartMeshEntry &part, const LockedObjectKey &key, const MeshOverlayVector &worn);
    // 0xcfec80 (ret 4; the original's `this` is not used): the package the data is saved in, made when missing, counted for
    // the caller. `out` stays as it was when it can't be opened.
    static void OpenAccessoryCache(cITSPersistDBSegment **out);

    Map mObjects; // +0x4
};
static_assert(sizeof(cTSCASLockedObjectManager) == 0xc && offsetof(cTSCASLockedObjectManager, mObjects) == 4 &&
                  sizeof(std::_Tree_node<cTSCASLockedObjectManager::Map::value_type, void *>) == 0x58, // erase 0xcfd760
              "cTSCASLockedObjectManager layout");

} // namespace nTSCASCore
