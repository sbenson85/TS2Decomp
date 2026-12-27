#pragma once
#include "cas/cTSCASBodyPartSystemMesh.h" // SubsetMaterialVector
#include "cas/cTSCASBodyPartSystemTypes.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSerializable.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

// Create-a-Sim's locked objects (/O2, RVAs 1.18.0.187): meshes worn on a part, mostly the face (glasses, beards), that
// follow it as its shape is edited. cTSCASLockedObjectData::Build works out once, for one mesh on one kind of Sim, which
// vertices of the part each point of the mesh hangs on; the object is that result, saved as a resource so it is not worked
// out again (cTSCASLockedObjectManager).
namespace nTSCASCore {

class cITSMeshOverlayEntry;

// The meshes worn as one object: the same thing in each of its coat colours, so the shape is the first one's.
using MeshOverlayVector = std::vector<cITSMeshOverlayEntry *, CasAlloc<cITSMeshOverlayEntry *>>;

// The Sim and the mesh a locked object was worked out for. The resource's instance id is a
// hash of these 0x44 bytes (cTSCASLockedObjectManager::FindOrBuildData). The copy constructor is 0xcfdde0.
struct LockedObjectKey {
    uint32_t mAge = 8;                 // +0x00  OutfitAge: an adult
    uint32_t mGender = 2;              // +0x04
    uint32_t mSpecies = 1;             // +0x08  OutfitSpecies: a human
    uint32_t mParts = 2;               // +0x0c  OutfitPart: the face
    uint32_t mLevelOfDetail = 0;       // +0x10  the level of the face's shape
    cGZPersistResourceKey mSkinTone{}; // +0x14
    cGZPersistResourceKey mHairTone{}; // +0x24
    cGZPersistResourceKey mPart{};     // +0x34  the family of the part that is worn

    LockedObjectKey(); // 0xcfded0
    LockedObjectKey(uint32_t age, uint32_t gender, uint32_t species, uint32_t parts, uint32_t levelOfDetail,
                    const cGZPersistResourceKey &skinTone, const cGZPersistResourceKey &hairTone,
                    const cGZPersistResourceKey &part); // 0xcfde80 (ret 0x20)

    bool operator==(const LockedObjectKey &other) const; // 0xcfe480

    bool Write(ifaces::cIGZOStream *stream) const; // 0xd04900: all 17 words in order; true
    bool Read(ifaces::cIGZIStream *stream);        // 0xd020f0: the same; true
};
static_assert(sizeof(LockedObjectKey) == 0x44 && offsetof(LockedObjectKey, mPart) == 0x34, "LockedObjectKey layout");

// What a point of the mesh hangs on (bits).
enum LockedAnchorKind : uint32_t {
    kAnchorNearVertex = 0, // one of the few vertices of the part nearest to the point
    kAnchorOnVertex = 1,   // the vertex the point lies on, its only anchor
    kAnchorNearPoint = 2,  // one of the few anchored points of the mesh nearest to one that does not follow the part
    kAnchorTakesNormal = 4,
    kAnchorOnVertexNormal = kAnchorOnVertex | kAnchorTakesNormal, // the point's normal is the vertex's as well
};

struct LockedPointAnchor {
    uint16_t mPoint;  // +0x0  into mPoints
    uint32_t mKind;   // +0x4  LockedAnchorKind
    uint8_t mGroup;   // +0x8  the part's vertex group; 0 for kAnchorNearPoint
    uint16_t mVertex; // +0xa  the vertex in that group; for kAnchorNearPoint the other point, into mPoints
};
static_assert(sizeof(LockedPointAnchor) == 0xc && offsetof(LockedPointAnchor, mKind) == 4 &&
                  offsetof(LockedPointAnchor, mVertex) == 0xa,
              "LockedPointAnchor layout");

// A point of the mesh on one of its seams, from the mesh's seam vertex ids: cTSCASLockedObject's seam points come from them.
struct LockedPointLink {
    uint32_t mPoint;        // +0x0  into mPoints
    uint32_t mSeamVertexId; // +0x4  what the points that meet share
};
static_assert(sizeof(LockedPointLink) == 8, "LockedPointLink size");

// The material a subset of the mesh gets.
struct LockedMaterial {
    cRZString mSubset;                 // +0x00
    cGZPersistResourceKey mMaterial{}; // +0x20
};
static_assert(sizeof(LockedMaterial) == 0x30, "LockedMaterial size");

// The points of a shape's masked vertices, by element and place in it: no point twice.
using MaskPointMap = std::map<uint32_t, PartPoint, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, PartPoint>>>;
// A flag for each point.
using PointFlags = std::vector<bool, CasAlloc<bool>>;

// 0xb5b730: whether a locked object may hang on this subset of the mesh of `parts` (OutfitPart): not on the teeth, the
// tongue or an eye of an animal's face.
bool __cdecl IsAnchorSubset(uint32_t species, uint32_t parts, const cIGZString *subset);

// nTSCASCore::cTSCASLockedObjectData (0xd8 bytes): record type and interface id 0x11db585b. Serialized as version 3.
//
// Standalone shape (docs/standalone-shape.md). Every one is built by Create, whose address cTSCASCOMDirector registers;
// its hook gives each our vtables.
class cTSCASLockedObjectData : public cIGZPersistResource, public cIGZSerializable {
public:
    static constexpr uint32_t kVTable = 0xeba988;             // +0
    static constexpr uint32_t kSerializableVTable = 0xeba9c0; // +4
    static constexpr uint32_t kClassId = 0x11db585b;
    static constexpr uint32_t kCurrentVersion = 3;

    cTSCASLockedObjectData();          // 0xcfdc40
    virtual ~cTSCASLockedObjectData(); // 0xcfe260; slot 12, the deleting destructor 0xcfe6f0
    cTSCASLockedObjectData(const cTSCASLockedObjectData &) = delete;
    cTSCASLockedObjectData &operator=(const cTSCASLockedObjectData &) = delete;

    static cTSCASLockedObjectData *__cdecl Create(); // 0xcff0d0

    // cIGZUnknown (the +4 face reaches these through the thunks 0xd017b0, 0xcfe74e and 0xd0226d)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xd01760
    uint32_t AddRef() override;                              // slot 1, 0xcfe740
    uint32_t Release() override;                             // slot 2, 0xd02250

    // cIGZPersistResource: the resource's own key
    cGZPersistResourceKey GetKey() override;                // slot 3, 0xcff140
    bool SetKey(const cGZPersistResourceKey &key) override; // slot 4, 0xd022a0
    uint32_t GetType() override;                            // slot 5, folded 0x7108a0
    uint32_t GetGroup() override;                           // slot 6, folded 0x9317b0
    uint32_t GetInstance() override;                        // slot 7, folded 0x142860
    bool SetType(uint32_t type) override;                   // slot 8, 0xd022c0
    bool SetGroup(uint32_t group) override;                 // slot 9, 0xd02280
    bool SetInstance(uint32_t instance) override;           // slot 10, 0xd02290
    uint32_t GetRefCount() override;                        // slot 11, folded 0x475440

    // cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override; // +4 slot 3, 0xd04410
    // Replaces everything but the resource's key, its reference count and mFamily, which is not stored. Without the count
    // of a version 1 stream, mLinks stays as it was. False for version 0, with nothing changed.
    bool Read(ifaces::cIGZIStream *stream) override;  // +4 slot 4, 0xd017c0
    uint32_t GetGZCLSID() override;                   // +4 slot 5, 0xcff130

    // 0xcfebf0: no points, anchors, links or coat colours. The shape's own materials stay.
    void Clear();
    // 0xcff2e0 (ret 8): what the worn meshes are, and how the first one's points hang on the vertices of `part`, the mesh it
    // is worn on. What can't be loaded leaves the rest empty.
    void Build(const PartMeshEntry &part, const MeshOverlayVector &worn);

    // Build's steps.
    // 0xcfe760 (ret 8): the points of the shape `key` (at mWornBy's level) that its mask marks. No key and no such shape
    // mark none; false for a shape without geometry.
    bool CollectMaskPoints(const cGZPersistResourceKey &key, MaskPointMap *out) const;
    // 0xd005e0: the shape's points with their ids and links; for each whether it follows the part (all do without a mask,
    // else those of the mask), and into `normals`, unless null, its normal, or nothing when some group has none. False for a
    // shape without geometry. The original hands out four working containers more, which Build does not look at.
    bool CollectPoints(nGZSceneGraph::cIShape *shape, const MaskPointMap &mask, PointFlags *follows, PartPointVector *normals);

    // What Build takes from the mesh overlay entry that is worn.
    cGZPersistResourceKey mFamily{};    // +0x08
    // DEVIATION(init): the constructor 0xcfdc40 leaves the next two unset.
    uint32_t mCategory = 0;             // +0x18  OutfitCategory bits
    uint32_t mSubtype = 0;              // +0x1c
    LockedObjectKey mWornBy;            // +0x20
    cGZPersistResourceKey mShapeKey{};  // +0x64
    SubsetMaterialVector mMaterials;    // +0x74  the shape's subsets and the materials it names for them
    // The mesh as it was when the anchors were worked out: a position and a normal for each point.
    PartPointVector mPoints;            // +0x80
    PartPointVector mNormals;           // +0x8c  empty when no point needs its normal turned
    IdVector mPointIds;                 // +0x98  where each point is in the shape's vertex data
    std::vector<LockedPointAnchor, CasAlloc<LockedPointAnchor>> mAnchors; // +0xa4
    std::vector<LockedPointLink, CasAlloc<LockedPointLink>> mLinks;       // +0xb0  since version 2
    std::map<int32_t, std::vector<LockedMaterial>> mMaterialsByCoatColor; // +0xbc  (nodes from operator new)
    uint32_t mRefCount = 0;             // +0xc4
    cGZPersistResourceKey mKey{};       // +0xc8

private:
    void CollectMaterials(const MeshOverlayVector &worn);
    void AnchorToVertices(uint16_t point, const PartMeshEntry &part, const std::vector<bool> &groups, const PartPointVector &normals);
    void AnchorToPoints(uint16_t point, const PointFlags &anchored);
};
static_assert(sizeof(cTSCASLockedObjectData) == 0xd8, "cTSCASLockedObjectData size");
static_assert(offsetof(cTSCASLockedObjectData, mCategory) == 0x18 && offsetof(cTSCASLockedObjectData, mWornBy) == 0x20 &&
                  offsetof(cTSCASLockedObjectData, mShapeKey) == 0x64 && offsetof(cTSCASLockedObjectData, mPoints) == 0x80 &&
                  offsetof(cTSCASLockedObjectData, mAnchors) == 0xa4 &&
                  offsetof(cTSCASLockedObjectData, mMaterialsByCoatColor) == 0xbc &&
                  offsetof(cTSCASLockedObjectData, mRefCount) == 0xc4 && offsetof(cTSCASLockedObjectData, mKey) == 0xc8,
              "cTSCASLockedObjectData layout");

} // namespace nTSCASCore
