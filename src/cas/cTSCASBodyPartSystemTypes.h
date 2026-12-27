#pragma once
#include "cas/cITSCASBodyPartSystem.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/DNAOwnedString.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <new>
#include <set>
#include <string>
#include <vector>

namespace nGZSceneGraph {
class cIShape;
}

namespace nTSCASCore {

// One record of the modifier stack (constructors 0xcddc80 and 0xcddd40, copy 0xcddbc0).
struct BodyPartEntry {
    int32_t mKind = 0;         // +0x00  1 = morph by name, 2/7 = named weights, 3 = part by id, 5/6/8 = other (see slot 15)
    int16_t mShortA = 0;       // +0x04  (kind 3: the part category)
    int16_t mShortB = 0;       // +0x06  (kind 3: the part's layer)
    int32_t mValue = 0;        // +0x08
    float mWeight = 0.0f;      // +0x0c
    BodyPartItemVector mItems; // +0x10  (kind 5)
    float mExtra = 0.0f;       // +0x1c
    cRZString mName;           // +0x20

    BodyPartEntry() = default;
    BodyPartEntry(const char *name, int32_t kind, float weight, float extra = 0.0f)
        : mKind(kind), mWeight(weight), mExtra(extra), mName(name)
    {
    }
    BodyPartEntry(const BodyPartEntry &) = default;
    BodyPartEntry &operator=(const BodyPartEntry &other); // a cRZString is not assigned: its text is

    const char *Name() const { return mName.mString.c_str(); }
};
static_assert(sizeof(BodyPartEntry) == 0x40 && offsetof(BodyPartEntry, mWeight) == 0x0c &&
                  offsetof(BodyPartEntry, mItems) == 0x10 && offsetof(BodyPartEntry, mName) == 0x20,
              "BodyPartEntry layout");
// 0xce01a0 (the destructor, 0xcdf820, is the members' own)
inline BodyPartEntry &BodyPartEntry::operator=(const BodyPartEntry &other)
{
    mKind = other.mKind;
    mShortA = other.mShortA;
    mShortB = other.mShortB;
    mValue = other.mValue;
    mWeight = other.mWeight;
    mItems = other.mItems;
    mExtra = other.mExtra;
    mName.mString = other.mName.mString;
    return *this;
}

// The modifier stack and the redo stack: the newest record is last.
using BodyPartEntryVector = std::vector<BodyPartEntry, CasAlloc<BodyPartEntry>>;
static_assert(sizeof(BodyPartEntryVector) == 0xc, "BodyPartEntryVector layout");

// What slot 12 saves under an id and slot 13 restores (0x78-byte nodes, system +0x44).
struct BodyPartSnapshot {
    uint32_t mAgeMask = 0;        // +0x00  AgeIndexBit (0x267350) of the age
    uint8_t mBlocks[3][16] = {};  // +0x04
    BodyPartEntryVector mStack;   // +0x34
    uint8_t mKeys[2][16] = {};    // +0x40
    uint32_t mCoatFlags = 0;      // +0x60
};
static_assert(sizeof(BodyPartSnapshot) == 0x64, "BodyPartSnapshot layout");
struct SnapshotMap : std::map<int32_t, BodyPartSnapshot, std::less<int32_t>, CasAlloc<std::pair<const int32_t, BodyPartSnapshot>>> {};
static_assert(sizeof(SnapshotMap) == 8 && sizeof(std::_Tree_node<SnapshotMap::value_type, void *>) == 0x78, "SnapshotMap layout");

// ---- Strings and containers the system keeps (element types as the original's container code builds them) ----------

// A cRZString held by value in the system's surface containers. The node code builds it inline: a copy of the text, the
// game's cRZString vtable, refcount 0 (not the source's). kVirtualDestroy: how the container's erase destroys it. The
// surface map's erase (0xcdc380, element destructor 0x257860) frees the text inline; the name sets' erase (0xcdc500)
// calls the element's own vtable slot 33 (the deleting destructor) with flags 0.
template <bool kVirtualDestroy> struct BasicCasName {
    union {
        cRZString mText;
    };
    BasicCasName();                                  // empty text
    BasicCasName(const char *text, size_t length);   // the text's first `length` bytes
    BasicCasName(const BasicCasName &other);         // a copy of the text (std::string's _Construct 0x14135c), refcount 0
    ~BasicCasName();
    BasicCasName &operator=(const BasicCasName &) = delete;
};
template <bool V> BasicCasName<V>::BasicCasName()
{
    ::new (&mText) cRZString();
}
template <bool V> BasicCasName<V>::BasicCasName(const char *text, size_t length)
{
    ::new (&mText) cRZString(text, length);
}
template <bool V> BasicCasName<V>::BasicCasName(const BasicCasName &other)
{
    ::new (&mText) cRZString(other.mText);
}
template <bool V> BasicCasName<V>::~BasicCasName()
{
    if constexpr (V) {
        As<ifaces::DNAOwnedString>(&mText)->DeletingDestructor(0); // the element's own deleting destructor, flags 0
    } else {
        mText.mString.~basic_string();
    }
}
using SurfaceName = BasicCasName<false>;
using SurfaceSetName = BasicCasName<true>;
static_assert(sizeof(SurfaceName) == 0x20, "SurfaceName: a cRZString");

// std::less over the texts (std::operator< on std::string, 0x144a19).
struct CasNameLess {
    template <bool A, bool B> bool operator()(const BasicCasName<A> &a, const BasicCasName<B> &b) const
    {
        return a.mText.mString < b.mText.mString;
    }
    // Names are found by a plain text too, without a copy of it.
    using is_transparent = void;
    template <bool A> bool operator()(const BasicCasName<A> &a, const std::string &b) const { return a.mText.mString < b; }
    template <bool B> bool operator()(const std::string &a, const BasicCasName<B> &b) const { return a < b.mText.mString; }
};

using SurfaceMap = std::map<SurfaceName, SurfaceName, CasNameLess, CasAlloc<std::pair<const SurfaceName, SurfaceName>>>; // 0x50-byte nodes (0xcfcf50)
using SurfaceSet = std::set<SurfaceSetName, CasNameLess, CasAlloc<SurfaceSetName>>; // 0x30-byte nodes (0xcfce10)
using SurfaceSetVector = std::vector<SurfaceSet, CasAlloc<SurfaceSet>>;
static_assert(sizeof(IdVector) == 0xc && sizeof(SurfaceMap) == 8 && sizeof(SurfaceSet) == 8, "container sizes");

// One 0x60-byte record of the vector at +0x24 (four std::strings; its element destructor is 0xcdf3d0).
struct SurfaceRecord {
    std::string mText[4];
};
static_assert(sizeof(SurfaceRecord) == 0x60, "SurfaceRecord layout");

// The system's name maps (nTSCASCore::cNameMap, an empty base; deleting destructor 0xce0920) ...
class cNameMap {
public:
    static constexpr uint32_t kVTable = 0xeba0d4;
    virtual ~cNameMap() {} // 0xcdf930
};
static_assert(sizeof(cNameMap) == 4, "cNameMap: only its table");

// The order of strings by their text (std::operator< on std::string, 0x144a19).
struct CasTextLess {
    bool operator()(const cRZString &a, const cRZString &b) const { return a.mString < b.mString; }
};

// ... and the one of floats (system +0x40; deleting destructor 0xce08d0). Nothing known here fills or reads it.
// Its order shows nowhere, as nothing fills it: the constructor and the destructor do not ask for it.
class cFloatNameMap : public cNameMap {
public:
    static constexpr uint32_t kVTable = 0xeba0dc;
    using Floats = std::vector<float, CasAlloc<float>>;
    using Map = std::map<std::string, Floats, std::less<std::string>, CasAlloc<std::pair<const std::string, Floats>>>;
    Map mFloats; // +0x4  0x34-byte nodes, erase 0xcdc020
};
static_assert(sizeof(cFloatNameMap) == 0xc && sizeof(std::_Tree_node<cFloatNameMap::Map::value_type, void *>) == 0x34,
              "cFloatNameMap layout");

// ---- The parts' meshes ------------------------------------------------------------------------------------------------

// One 0x68-byte vertex of a part's mesh: a corner of a face, its position and normal as the loader (0xce4590) read them.
// The position slot 48 resets from the base position at +0x20.
struct PartMeshVertex {
    float mPosition[3]; // +0x00
    uint8_t mUnused0C[0x10 - 0xc]; // padding: the fourth word of a 16-byte vector
    float mOrigin[3];   // +0x10  what the point deltas of slots 76-78 (and 80) are measured from: the loaded position
    uint8_t mUnused1C[0x20 - 0x1c]; // padding, as +0x0c
    float mBase[3];     // +0x20  zero when loaded; ApplyModifier makes it the new position
    uint8_t mUnused2C[0x30 - 0x2c]; // padding, as +0x0c
    float mNormal[3];   // +0x30  written back with the position by slot 31
    uint8_t mUnused3C[0x40 - 0x3c]; // padding, as +0x0c
    float mUv[2];       // +0x40  exported beside each delta (slot 76) and matched by slot 78
    uint8_t mPositionElement;  // +0x48  the container's position element (the low byte of its index)
    uint16_t mPositionIndex;   // +0x4a  the position's number in that element, and in slot 84's export
    uint8_t mNormalElement;    // +0x4c  the same for the normal
    uint16_t mNormalIndex;     // +0x4e
    uint32_t mNormalComputed;  // +0x50  0 when loaded; RecomputeNormals: 1 when it set mNormal from the face's
    uint32_t mVertexId;        // +0x54  element 0x114113c3, "vertexid" (0 without one): what corresponding vertices share
    uint32_t mSeamVertexId;    // +0x58  element 0x114113cd, "seamvertexid" (0 without one); no reader found
    float mLoadedNormal[3];    // +0x5c  the normal as loaded
};
static_assert(sizeof(PartMeshVertex) == 0x68, "PartMeshVertex layout");
static_assert(offsetof(PartMeshVertex, mOrigin) == 0x10 && offsetof(PartMeshVertex, mUv) == 0x40, "PartMeshVertex layout");
static_assert(offsetof(PartMeshVertex, mPositionIndex) == 0x4a && offsetof(PartMeshVertex, mNormalElement) == 0x4c &&
                  offsetof(PartMeshVertex, mSeamVertexId) == 0x58 && offsetof(PartMeshVertex, mNormalIndex) == 0x4e &&
                  offsetof(PartMeshVertex, mVertexId) == 0x54 && offsetof(PartMeshVertex, mLoadedNormal) == 0x5c,
              "PartMeshVertex layout");
using PartMeshGroup = std::vector<PartMeshVertex, CasAlloc<PartMeshVertex>>;

// A 0x20-byte triangle of a part's mesh: its plane, once RecomputeNormals has computed it, and its corners, indices into the
// vertex group of the same number.
struct PartMeshFace {
    float mNormal[3];     // +0x00  of unit length; zero for a face without area
    float mPlaneDistance; // +0x0c  the normal times a corner
    // +0x10, unused: zero when loaded (0xce4590), never read.
    uint32_t mUnused10; // +0x10
    uint16_t mCorners[3]; // +0x14
    uint16_t mUnused1A; // +0x1a  unused: zero when loaded, never read
    uint8_t mMainAxis;    // +0x1c  the normal's longest axis (0-2), 0xff for a face without area
};
static_assert(sizeof(PartMeshFace) == 0x20 && offsetof(PartMeshFace, mCorners) == 0x14 &&
                  offsetof(PartMeshFace, mMainAxis) == 0x1c,
              "PartMeshFace layout");
using PartMeshFaceGroup = std::vector<PartMeshFace, CasAlloc<PartMeshFace>>;

// Where a part moves one of its bones to: a "bone_adjust" data list of its shape's level.
struct BoneAdjust {
    cRZString mBoneName;        // +0x00
    float mTranslation[3] = {}; // +0x20
    float mRotation[4] = {};    // +0x2c

    BoneAdjust() = default;
    BoneAdjust(const BoneAdjust &) = default;
    BoneAdjust &operator=(const BoneAdjust &other); // a cRZString is not assigned: its text is
};
static_assert(sizeof(BoneAdjust) == 0x3c && offsetof(BoneAdjust, mTranslation) == 0x20 &&
                  offsetof(BoneAdjust, mRotation) == 0x2c,
              "BoneAdjust layout");
inline BoneAdjust &BoneAdjust::operator=(const BoneAdjust &other)
{
    mBoneName.mString = other.mBoneName.mString;
    std::memcpy(mTranslation, other.mTranslation, sizeof(mTranslation));
    std::memcpy(mRotation, other.mRotation, sizeof(mRotation));
    return *this;
}
using BoneAdjustVector = std::vector<BoneAdjust, CasAlloc<BoneAdjust>>;

// 12-byte points.
struct PartPoint {
    float mXyz[3];
};
using PartPointVector = std::vector<PartPoint, CasAlloc<PartPoint>>;

// One seam point of a locked object as the seam pass reads (0xcff1c0) and writes (0xd04380) it.
struct LockedSeamPoint {
    uint32_t mSeamVertexId; // +0x00  the link's id: what the points that meet share
    uint32_t mPoint;        // +0x04  into mPositions
    PartPoint mPosition;    // +0x08
    PartPoint mNormal;      // +0x14
};
static_assert(sizeof(LockedSeamPoint) == 0x20, "LockedSeamPoint size");
using LockedSeamPointVector = std::vector<LockedSeamPoint, CasAlloc<LockedSeamPoint>>;

class cTSCASLockedObjectData;
class cTSCASLockedObjectManager;
struct LockedObjectKey;
struct PartMeshEntry;

// nTSCASCore::cTSCASLockedObject (0x34 bytes): a mesh worn on the part, as it follows the part's shape. Made by
// cTSCASLockedObjectManager::CreateLockedObject.
class cTSCASLockedObject : public cRZUnknown {
public:
    static constexpr uint32_t kVTable = 0xeba964;

    cTSCASLockedObject();                    // 0xcfdbc0
    ~cTSCASLockedObject() noexcept override; // 0xcfe170; slot 3, the deleting destructor 0xcfe6d0
    cTSCASLockedObject(const cTSCASLockedObject &) = delete;
    cTSCASLockedObject &operator=(const cTSCASLockedObject &) = delete;

    // DEVIATION(init): the constructor 0xcfdbc0 leaves mEnabled and mHasMaterials unset; CreateLockedObject sets both.
    uint8_t mEnabled = 0;                           // +0x08  worn now
    cRZAutoRefCount<nGZSceneGraph::cIShape> mShape; // +0x0c  the mesh in the scene; null while it is not worn
    int32_t mCoatColor = 0;                         // +0x10  the coat colour its materials are for
    uint8_t mHasMaterials = 0;                      // +0x14  whether they were bound
    PartPointVector mPositions;                    // +0x18  the data's points, moved with the part
    PartPointVector mNormals;                      // +0x24
    cRZAutoRefCount<cTSCASLockedObjectData> mData; // +0x30  null when none could be worked out

    uint32_t Category() const;      // 0xcfeba0: the OutfitCategory bits, 1 without data
    uint32_t Subtype() const;       // 0xd025f0: 5 without data
    const cGZPersistResourceKey &Family() const; // 0xcff0c0: the worn part's family, the zero key without data
    // 0xcff1c0 (ret 4): appends the linked points, each with its position and normal (0, 0, 1 where it has none).
    void AppendSeamPoints(LockedSeamPointVector *out) const;
    // 0xd04380 (ret 4): a seam point's position and normal written back; a point past the ends is ignored.
    void SetSeamPoint(const LockedSeamPoint &point);
    const LockedObjectKey &WornBy() const; // 0xcff060: a default key without data
    // 0xcff160 (ret 4): the name of the material the mesh came with for `subset`, or null.
    const char *MaterialOf(const char *subset) const;
    // 0xd022d0 (ret 8): the materials for a coat colour bound to the shape, which is loaded first when it is not there. Of a
    // mesh without that colour they are those of its lowest one. Nothing without a manager, which is not used otherwise.
    __declspec(noinline) void WearCoatColor(const cTSCASLockedObjectManager *manager, int32_t coatColor);
    // 0xd02610 (ret 0xc): `move` puts the points where the part's vertices now are, `refresh` writes them to the shape.
    __declspec(noinline) void FollowPart(const PartMeshEntry &part, bool move, bool refresh);

private:
    void MoveWithPart(const PartMeshEntry &part);
    void WriteToShape(uint32_t levelOfDetail);
};
static_assert(sizeof(cTSCASLockedObject) == 0x34 && offsetof(cTSCASLockedObject, mEnabled) == 8 &&
                  offsetof(cTSCASLockedObject, mShape) == 0xc && offsetof(cTSCASLockedObject, mPositions) == 0x18 &&
                  offsetof(cTSCASLockedObject, mCoatColor) == 0x10 && offsetof(cTSCASLockedObject, mData) == 0x30,
              "cTSCASLockedObject layout");
using PartLinkVector = std::vector<cRZAutoRefCount<cTSCASLockedObject>, CasAlloc<cRZAutoRefCount<cTSCASLockedObject>>>;

// A part's mesh (what 0xcf04b0 hands out): one level (part id) of the shape of a part (kind, key, id), as the modifiers
// change it. Vertex group, face group and name i are the shape's group i.
struct PartMeshEntry {
    std::vector<PartMeshGroup, CasAlloc<PartMeshGroup>> mGroups;             // +0x00
    std::vector<PartMeshFaceGroup, CasAlloc<PartMeshFaceGroup>> mFaceGroups; // +0x0c
    BoneAdjustVector mBones;     // +0x18  as the modifiers changed them
    BoneAdjustVector mBaseBones; // +0x24  as loaded
    // +0x30, unused: a map from a text to a dword (0x34-byte nodes, erase 0xcdc1f0), which the loader 0xce4590 empties
    // and nothing fills.
    std::map<cRZString, uint32_t, CasTextLess, CasAlloc<std::pair<const cRZString, uint32_t>>> mUnused30;
    // +0x38, unused: a vector of 4-byte elements, freed by the destructor 0xcdf640 and never filled.
    std::vector<uint32_t, CasAlloc<uint32_t>> mUnused38;
    std::vector<cRZString, CasAlloc<cRZString>> mGroupNames; // +0x44
    int32_t mStackIndex = -1;    // +0x50  the record count it was built for (-1 stale)
    uint8_t mEnabled = 0;        // +0x54
    uint32_t mKind = 0;          // +0x58  compared with +0x110
    uint32_t mKey = 1;           // +0x5c  compared with +0x114
    uint32_t mId = 0;            // +0x60
    uint32_t mPartId = 0;        // +0x64  the shape's level of detail
    PartLinkVector mLinks;       // +0x68

    PartMeshEntry() = default;                      // inlined in the original's node constructor (0xcd94d0)
    ~PartMeshEntry();                               // 0xcdf640
    PartMeshEntry(const PartMeshEntry &) = delete;
};
static_assert(sizeof(PartMeshEntry) == 0x74, "PartMeshEntry layout");
static_assert(offsetof(PartMeshEntry, mFaceGroups) == 0x0c && offsetof(PartMeshEntry, mBones) == 0x18 &&
                  offsetof(PartMeshEntry, mBaseBones) == 0x24 && offsetof(PartMeshEntry, mUnused30) == 0x30 &&
                  offsetof(PartMeshEntry, mUnused38) == 0x38 && offsetof(PartMeshEntry, mGroupNames) == 0x44,
              "PartMeshEntry layout");
static_assert(offsetof(PartMeshEntry, mStackIndex) == 0x50 && offsetof(PartMeshEntry, mKind) == 0x58 &&
                  offsetof(PartMeshEntry, mPartId) == 0x64 && offsetof(PartMeshEntry, mLinks) == 0x68,
              "PartMeshEntry layout");

// The meshes by level, and those by part (PartTableKey): system +0x2c.
using PartMeshLevelMap =
    std::map<uint32_t, PartMeshEntry, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, PartMeshEntry>>>;
using PartMeshTable =
    std::map<int32_t, PartMeshLevelMap, std::less<int32_t>, CasAlloc<std::pair<const int32_t, PartMeshLevelMap>>>;
static_assert(sizeof(std::_Tree_node<PartMeshLevelMap::value_type, void *>) == 0x88 &&  // head allocator 0xcfcc30
                  sizeof(std::_Tree_node<PartMeshTable::value_type, void *>) == 0x1c && // 0x3cff20, erase 0xcdb4a0
                  sizeof(std::_Tree_node<decltype(PartMeshEntry::mUnused30)::value_type, void *>) == 0x34,
              "part mesh node sizes");

using PartMeshPointers = std::vector<PartMeshEntry *, CasAlloc<PartMeshEntry *>>;

// The face-0 slot 14 cache (system +0x4c): the resource node trees by PartTableKey.
using ResourceMap =
    std::map<uint32_t, cRZAutoRefCount<cIGZUnknown>, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, cRZAutoRefCount<cIGZUnknown>>>>;
static_assert(sizeof(ResourceMap) == 8 && sizeof(std::_Tree_node<ResourceMap::value_type, void *>) == 0x18, "ResourceMap layout");

// ---- The archetypes (system +0x54; loaded by GetOrLoadArchetype) ----------------------------------------------------------------

// A named shape of a part's mesh, from the skin catalog's archetype entries: where every vertex is.
struct Archetype {
    cRZString mName;                 // +0x00
    uint32_t mKind = 0;              // +0x20
    uint32_t mKey = 1;               // +0x24
    uint32_t mId = 0;                // +0x28
    uint32_t mPartId = 0;            // +0x2c
    uint8_t mImported = 0;           // +0x30  its points are a Sim's own (slot 5), which no weight modifier goes with
    uint8_t mHasVertexIdElement = 0; // +0x31
    // How well the shape matched the mesh, as RegionMaskEntry's counts.
    uint32_t mTotalIndices = 0;      // +0x34
    uint32_t mNonZeroVertexIds = 0;  // +0x38
    uint32_t mMatchedVertexIds = 0;  // +0x3c
    PartPointVector mPoints;         // +0x40  a position and a normal by vertex, group after group; empty without a shape
    BoneAdjustVector mBones;         // +0x4c
};
static_assert(sizeof(Archetype) == 0x58 && offsetof(Archetype, mHasVertexIdElement) == 0x31 && offsetof(Archetype, mPoints) == 0x40 &&
                  offsetof(Archetype, mBones) == 0x4c,
              "Archetype layout");
// By level, by part (PartIdentity::TableKey) and by name; the system keeps a table for each age.
using ArchetypeLevelMap = std::map<uint32_t, Archetype, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, Archetype>>>;
using ArchetypePartMap =
    std::map<uint32_t, ArchetypeLevelMap, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, ArchetypeLevelMap>>>;
using ArchetypeTable = std::map<SurfaceName, ArchetypePartMap, CasNameLess, CasAlloc<std::pair<const SurfaceName, ArchetypePartMap>>>;
static_assert(sizeof(std::_Tree_node<ArchetypeLevelMap::value_type, void *>) == 0x6c &&    // 0xcfcb90, erase 0xcdba10
                  sizeof(std::_Tree_node<ArchetypePartMap::value_type, void *>) == 0x1c && // 0x3cff20, erase 0xcdb830
                  sizeof(std::_Tree_node<ArchetypeTable::value_type, void *>) == 0x38,     // 0xcfceb0, erase 0xcdc280
              "archetype node sizes");

// ---- The part materials (system +0x48) --------------------------------------------------------------------------------

// One subset that uses a part material (a value of PartMaterial::mUsers): the part (kind, key, id) whose subset it is,
// the subset's name, and the GUID of the linked object it belongs to (the zero key for the part itself).
struct PartMaterialUser {
    uint32_t mKind;     // +0x00
    uint32_t mKey;      // +0x04
    uint32_t mId;       // +0x08
    cRZString mSubset;  // +0x0c
    CasGuid mGuid;      // +0x2c
};
static_assert(sizeof(PartMaterialUser) == 0x3c, "PartMaterialUser layout");
// Users by part (the numbers signed), then subset, then the GUID's bytes.
struct PartMaterialUserLess {
    bool operator()(const PartMaterialUser &a, const PartMaterialUser &b) const; // 0xce0860
};
using PartMaterialUserSet = std::set<PartMaterialUser, PartMaterialUserLess, CasAlloc<PartMaterialUser>>;

// One material of a part (0x54 bytes; destructor 0xcdf550): its current name, the group and layer ClassifySubset gives the
// subsets that use it, those subsets, and the material the shape came with (BuildPartMaterial).
struct PartMaterial {
    cRZString mName;                     // +0x00  renamed after each rebuild
    uint32_t mRebuildable;               // +0x20  the subsets' group; slot 25 rebuilds only the non-zero ones
    int32_t mLayer;                      // +0x24  the subsets' layer, the material's key in its PartMaterialMap
    uint32_t mTableSize;                 // +0x28  the parts in the table when the material was last asked for as new
    PartMaterialUserSet mUsers;          // +0x2c
    cRZString mShapeMaterial;            // +0x34  the material the shape binds to the subset
    PartMaterial() : mRebuildable(0), mLayer(0), mTableSize(0) {} // built inline by 0xcef0d0
    PartMaterial(const PartMaterial &) = delete;
};
static_assert(sizeof(PartMaterial) == 0x54 && offsetof(PartMaterial, mUsers) == 0x2c, "PartMaterial layout");

// A part's materials by layer (0x68-byte nodes from 0xcfcff0) and the table of them by part key (PartTableKey; 0x1c-byte
// nodes, operator[] 0xce0330, erase 0xcdb540).
using PartMaterialMap = std::map<int32_t, PartMaterial, std::less<int32_t>, CasAlloc<std::pair<const int32_t, PartMaterial>>>;
struct PartMaterialTable : std::map<int32_t, PartMaterialMap, std::less<int32_t>, CasAlloc<std::pair<const int32_t, PartMaterialMap>>> {};
static_assert(sizeof(PartMaterialMap) == 8 && sizeof(PartMaterialTable) == 8, "part material containers");
static_assert(sizeof(std::_Tree_node<PartMaterialMap::value_type, void *>) == 0x68 &&
                  sizeof(std::_Tree_node<PartMaterialTable::value_type, void *>) == 0x1c &&
                  sizeof(std::_Tree_node<PartMaterialUser, void *>) == 0x4c,
              "part material node sizes");

// ---- The region masks (mRegionMasks: cTSCASBodyPartSystem::GetRegionMask) ------------------------------------

// Case-insensitive string ordering matching _stricmp (0xcf29b0's lookup on RegionMaskMap).
struct RegionNameNoCaseLess {
    bool operator()(const std::string &a, const std::string &b) const { return _stricmp(a.c_str(), b.c_str()) < 0; }
};

// How much each vertex of a part's mesh belongs to a named region ("normals", "tail", ...), read from the mask shape the skin
// catalog has for the region, and how that went.
struct RegionMaskEntry {
    cRZString mRegion;           // +0x00
    uint32_t mKind;              // +0x20  the part, as the table keys it (kind 7 as 3, the key only for id 0)
    uint32_t mKey;               // +0x24
    uint32_t mId;                // +0x28
    uint32_t mPartId;            // +0x2c
    uint8_t mHasVertexIdElement; // +0x30  the mask's geometry has vertex ids
    uint32_t mTotalIndices;      // +0x34  sum of group index counts with a position element (0xce8d90)
    uint32_t mNonZeroVertexIds;  // +0x38  group vertex refs whose mapped vertex id is nonzero (0xce8d90)
    uint32_t mMatchedVertexIds;  // +0x3c  those nonzero vertex ids present in the mesh (0xce8d90)
    uint8_t mLoadFailed;         // +0x40  a mask for the part had no shape, level or geometry (no reader found)
    uint8_t mInCatalog;          // +0x41  the catalog has a mask of this name for the kind and key
    uint8_t mCoversPart;         // +0x42  one of those is for the part's category
    std::vector<float, CasAlloc<float>> mWeights; // +0x44  by vertex, group after group; may be empty

    RegionMaskEntry() = default;
    RegionMaskEntry(const RegionMaskEntry &) = default;
    RegionMaskEntry &operator=(const RegionMaskEntry &other); // a cRZString is not assigned: its text is
};
inline RegionMaskEntry &RegionMaskEntry::operator=(const RegionMaskEntry &other)
{
    mRegion.mString = other.mRegion.mString;
    mKind = other.mKind;
    mKey = other.mKey;
    mId = other.mId;
    mPartId = other.mPartId;
    mHasVertexIdElement = other.mHasVertexIdElement;
    mTotalIndices = other.mTotalIndices;
    mNonZeroVertexIds = other.mNonZeroVertexIds;
    mMatchedVertexIds = other.mMatchedVertexIds;
    mLoadFailed = other.mLoadFailed;
    mInCatalog = other.mInCatalog;
    mCoversPart = other.mCoversPart;
    mWeights = other.mWeights;
    return *this;
}
static_assert(sizeof(RegionMaskEntry) == 0x50, "RegionMaskEntry layout");
static_assert(offsetof(RegionMaskEntry, mKind) == 0x20 && offsetof(RegionMaskEntry, mPartId) == 0x2c &&
                  offsetof(RegionMaskEntry, mLoadFailed) == 0x40 && offsetof(RegionMaskEntry, mCoversPart) == 0x42,
              "RegionMaskEntry layout");
static_assert(offsetof(RegionMaskEntry, mHasVertexIdElement) == 0x30, "RegionMaskEntry layout");
static_assert(offsetof(RegionMaskEntry, mTotalIndices) == 0x34, "RegionMaskEntry layout");
static_assert(offsetof(RegionMaskEntry, mNonZeroVertexIds) == 0x38, "RegionMaskEntry layout");
static_assert(offsetof(RegionMaskEntry, mMatchedVertexIds) == 0x3c, "RegionMaskEntry layout");
static_assert(offsetof(RegionMaskEntry, mWeights) == 0x44, "RegionMaskEntry layout");

using RegionMaskMap = std::map<std::string, RegionMaskEntry, RegionNameNoCaseLess,
                               CasAlloc<std::pair<const std::string, RegionMaskEntry>>>; // 0x78-byte nodes (0xcfcaf0)
using PartRegionMaskMap = std::map<uint32_t, RegionMaskMap, std::less<uint32_t>,
                                   CasAlloc<std::pair<const uint32_t, RegionMaskMap>>>; // 0x1c-byte nodes (0x3cff20)
using RegionMaskTable = std::map<int32_t, PartRegionMaskMap, std::less<int32_t>,
                                 CasAlloc<std::pair<const int32_t, PartRegionMaskMap>>>; // 0x1c-byte nodes (0x3cff20)
static_assert(sizeof(RegionMaskMap) == 8 && sizeof(PartRegionMaskMap) == 8 && sizeof(RegionMaskTable) == 8,
              "region mask containers");
static_assert(sizeof(std::_Tree_node<RegionMaskMap::value_type, void *>) == 0x78, "RegionMaskMap node size");
static_assert(sizeof(std::_Tree_node<PartRegionMaskMap::value_type, void *>) == 0x1c, "PartRegionMaskMap node size");
static_assert(sizeof(std::_Tree_node<RegionMaskTable::value_type, void *>) == 0x1c, "RegionMaskTable node size");

// The masks of the region group a mesh was last built with, by level and by part (system +0x3c; made by GetActiveRegion).
using ActiveRegionLevelMap =
    std::map<uint32_t, RegionMaskEntry, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, RegionMaskEntry>>>;
using ActiveRegionTable =
    std::map<uint32_t, ActiveRegionLevelMap, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, ActiveRegionLevelMap>>>;
static_assert(sizeof(std::_Tree_node<ActiveRegionLevelMap::value_type, void *>) == 0x64 && // erase 0xcdbb90
                  sizeof(std::_Tree_node<ActiveRegionTable::value_type, void *>) == 0x1c,  // erase 0xcdb970
              "active region node sizes");

// How far apart the centres of two regions of a part may be: region, region, part (PartIdentity::TableKey), {low, high}
// (system +0x20). Read from the FACE resource; slot 63 keeps new shapes within them.
using OffsetLimitPartMap =
    std::map<int32_t, std::vector<float, CasAlloc<float>>, std::less<int32_t>,
             CasAlloc<std::pair<const int32_t, std::vector<float, CasAlloc<float>>>>>;
using OffsetLimitRegionMap =
    std::map<std::string, OffsetLimitPartMap, RegionNameNoCaseLess, CasAlloc<std::pair<const std::string, OffsetLimitPartMap>>>;
using OffsetLimitTable =
    std::map<std::string, OffsetLimitRegionMap, RegionNameNoCaseLess, CasAlloc<std::pair<const std::string, OffsetLimitRegionMap>>>;
static_assert(sizeof(std::_Tree_node<OffsetLimitPartMap::value_type, void *>) == 0x20 &&       // erase 0xcdb660
                  sizeof(std::_Tree_node<OffsetLimitRegionMap::value_type, void *>) == 0x30 && // 0xcfce10, erase 0xcdbe90
                  sizeof(std::_Tree_node<OffsetLimitTable::value_type, void *>) == 0x30,       // erase 0xcdbf10
              "offset limit node sizes");

// ---- The part modifiers (mModifiers: cTSCASBodyPartSystem::ApplyModifier) --------------------------------------------------

// A named modifier of a part ("a wider nose"), read from the catalog's entries of its family for the part and level by
// cTSCASBodyPartSystem::GetOrLoadPartModifier:
// how far each vertex and bone moves for a weight of 1. A modifier made in both directions has two shapes, one per side.
struct PartModifier {
    static constexpr uint32_t kSides = 2;

    cRZString mName;             // +0x00
    uint32_t mShapeKind;         // +0x20  the part whose mesh the shape was made from ...
    uint32_t mKind;              // +0x24  ... and the part it is for
    uint32_t mShapeKey;          // +0x28
    uint32_t mKey;               // +0x2c
    uint32_t mId;                // +0x30
    uint32_t mPartId;            // +0x34
    uint8_t mTwoSided;           // +0x38  side 1 has a shape of its own; else side 0 serves both directions
    float mPositiveScale;        // +0x3c  the first catalog entry's; 1 without any, always 0 for a baby
    float mNegativeScale;        // +0x40
    uint8_t mHasVertexIdElement[kSides]; // +0x44  the side's geometry has vertex ids
    // How well the side's geometry matched the mesh, as RegionMaskEntry's counts (0xce6ba0).
    struct MatchCounts {
        uint32_t mTotalIndices;
        uint32_t mNonZeroVertexIds;
        uint32_t mMatchedVertexIds;
    } mCounts[kSides];           // +0x48
    PartPointVector mOffsets[kSides]; // +0x60  by vertex, group after group; empty: no such side
    BoneAdjustVector mBones[kSides];  // +0x78

    float ScaledWeight(float weight) const; // 0xcf31d0 (ret 4): times the scale for its sign
};
static_assert(sizeof(PartModifier) == 0x90, "PartModifier layout");
static_assert(offsetof(PartModifier, mShapeKind) == 0x20 && offsetof(PartModifier, mPartId) == 0x34 &&
                  offsetof(PartModifier, mTwoSided) == 0x38 && offsetof(PartModifier, mPositiveScale) == 0x3c &&
                  offsetof(PartModifier, mHasVertexIdElement) == 0x44 && offsetof(PartModifier, mCounts) == 0x48 &&
                  offsetof(PartModifier, mOffsets) == 0x60 && offsetof(PartModifier, mBones) == 0x78,
              "PartModifier layout");

// The modifiers by level, by part (PartTableKey's packing) and by name: system +0x74.
using PartModifierLevelMap =
    std::map<uint32_t, PartModifier, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, PartModifier>>>;
using PartModifierPartMap =
    std::map<uint32_t, PartModifierLevelMap, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, PartModifierLevelMap>>>;
using PartModifierTable = std::map<SurfaceName, PartModifierPartMap, CasNameLess,
                                   CasAlloc<std::pair<const SurfaceName, PartModifierPartMap>>>;
static_assert(sizeof(std::_Tree_node<PartModifierLevelMap::value_type, void *>) == 0xa4 &&   // 0xcfccd0
                  sizeof(std::_Tree_node<PartModifierPartMap::value_type, void *>) == 0x1c && // 0x3cff20
                  sizeof(std::_Tree_node<PartModifierTable::value_type, void *>) == 0x38,     // 0xcfceb0, erase 0xcdc300
              "part modifier node sizes");

} // namespace nTSCASCore
