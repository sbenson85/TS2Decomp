// nGZSceneGraph::cProcessDeformationsBuilder (lanes 261127u, 261127w, 261127z, scenegraph). See sg/cProcessDeformationsBuilder.h.
//
// The library code the original instantiates for this class (no entries, ours is the toolchain's): ProcessMorphDeltas'
// std::sort of the per-vertex entries 0xa8a7e0 (the 32-element insertion threshold) with its pieces 0xa89890 and
// 0xa89bb0; the std::sort of the 8-byte {bone, weight} pairs (by weight, descending) BoneWeights and 0xa8bed0 call,
// 0xa8a570, with its pieces 0xa89660, 0xa89330 and 0xa89b00 (lane 261127w); the vector helpers 0xa786b0 (resize with
// a fill) and 0xa7ac10 (resize) BoneWeights calls, shared with other builders; the vectors' growth, fill and destroy helpers 0xa890d0,
// 0xa88ce0, 0xa84a60, 0xa8adf0, 0xa8a190, 0xa8ae80, 0xa8b050, 0xa8b350, 0xa88ea0, 0xa8b2d0 (WriteBonePartition's
// vector of words filled with 0xffffffff) and 0xa8bb80 (cBonePartitioner's influence vector destroyed); the shared STL 0x3b1e30, 0x3b1f00, 0xa89c90, 0xa89fb0, 0x299980,
// 0x29a240, 0x29b310, 0xa89ea0, 0x74b948, 0xa90d90, 0x298a80 and 0x36e1e0; the CRT's memset 0x8281e0 and sqrt
// 0x82fc60.
#include "sg/cProcessDeformationsBuilder.h"

#include "game/game.h"
#include "game/original.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"   // gzany::kSint32VTable
#include "gz/cIGZPropertySet.h"  // GZServiceString, cIGZPropertySetString
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "sg/GeometrySelection.h"
#include "sg/SGUtilities.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cBonePartitioner.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <vector>

namespace nGZSceneGraph {

static_assert(sizeof(cProcessDeformationsBuilder) == 0x30, "cProcessDeformationsBuilder size (the factory allocates 0x30)");
static_assert(offsetof(cProcessDeformationsBuilder, mHasBoneWeights) == 0x14, "cProcessDeformationsBuilder bone flags");

namespace {

using Container = cIGeometryDataContainer;
using Vector3 = cGeometryVector<3>;

constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x4bb0d269; // the application's string-keyed settings
constexpr int32_t kDefaultMaxDeltas = 4;          // "geomMaxMorphTargetDeltasPerVertex", and the most it may be
constexpr uint32_t kMostDeltas = 4;
constexpr float kDefaultDeltaThreshold = 0.001f;  // "geomMorphTargetDeltaThreshold"
constexpr double kNormalWeight = 0.001;           // a normal delta's share of an entry's strength
constexpr uint32_t kSlotReserve = 32;

// A range's three iterators released (end, begin, cursor), as the original does inline.
template <typename T> void ReleaseRange(cGeometryRange<T> &r)
{
    if (r.mEnd) r.mEnd->Release();
    if (r.mBegin) r.mBegin->Release();
    if (r.mCurrent) r.mCurrent->Release();
}

// A range a container slot filled, released when it goes.
template <typename T> struct RangeHolder {
    cGeometryRange<T> r{};

    RangeHolder() = default;
    RangeHolder(const RangeHolder &) = delete;
    RangeHolder &operator=(const RangeHolder &) = delete;
    ~RangeHolder() { ReleaseRange(r); }
};
using IndexRangeHolder = RangeHolder<uint16_t>;

// One counted iterator pointer set to another: the new one counted before the old one is released, nothing done
// when they are the same.
template <typename T> void SetIterator(cIGeometryIterator<T> *&slot, cIGeometryIterator<T> *value)
{
    if (value == slot) return;
    if (value) value->AddRef();
    cIGeometryIterator<T> *const old = slot;
    slot = value;
    if (old) old->Release();
}

// `to` made a copy of `from`: its cursor a clone of `from`'s, its ends `from`'s own.
template <typename T> void AssignRange(cGeometryRange<T> &to, const cGeometryRange<T> &from)
{
    SetIterator(to.mCurrent, from.mCurrent->Clone());
    SetIterator(to.mBegin, from.mBegin);
    SetIterator(to.mEnd, from.mEnd);
}

// The cursor moved back to the range's beginning (a clone of it), unless it is there.
template <typename T> void Rewind(cGeometryRange<T> &r)
{
    if (!r.mCurrent->IsEqual(r.mBegin)) SetIterator(r.mCurrent, r.mBegin->Clone());
}

Vector3 Zero()
{
    Vector3 v; // cGeometryVector's constructor leaves the value as it was
    v.v[0] = 0.0f;
    v.v[1] = 0.0f;
    v.v[2] = 0.0f;
    return v;
}

// A vector's length as the original takes it: the squares summed in float, the root in double, back to float.
float Magnitude(const Vector3 &d)
{
    const float sum = d.v[0] * d.v[0] + d.v[1] * d.v[1] + d.v[2] * d.v[2];
    return static_cast<float>(std::sqrt(static_cast<double>(sum)));
}

// One delta slot of a linkage: per vertex, the morph target it holds and that target's position and normal deltas.
struct DeltaSlot {
    std::vector<uint16_t> target;
    std::vector<Vector3> positions;
    std::vector<Vector3> normals; // only when the linkage has normal deltas
};

// A linkage's work: how many slots each vertex fills, and the slots.
struct LinkageDeltas {
    std::vector<uint16_t> counts;
    std::vector<DeltaSlot> slots;
};

// One of a vertex's deltas while they are ranked.
struct RankedDelta {
    uint32_t target;
    float strength;
    Vector3 position;
    Vector3 normal; // left from an earlier vertex when the linkage has no normal deltas
};

// A copy of `count` vectors from `source` handed to a new element of `identity` (repetition `slot`, three floats)
// in linkage `linkage`.
void AddDeltaStream(Container *container, uint32_t linkage, uint32_t identity, uint32_t slot,
                    const std::vector<Vector3> &source, uint32_t count)
{
    std::vector<Vector3> copy(count);
    for (uint32_t v = 0; v < count; ++v) copy[v] = source[v];
    const uint32_t element = container->CountElements();
    container->AddElement(identity, slot, 2, 3);
    container->AddLinkageElement(linkage, static_cast<uint16_t>(element));
    container->SetElementData(element, count, copy.data(), static_cast<uint32_t>(copy.size() * sizeof(Vector3)),
                              nullptr, 0);
}

// ---- BoneWeights ----
constexpr float kDefaultInfluenceThreshold = 0.01f; // "geomBoneInfluenceThreshold"
constexpr uint32_t kMostInfluences = 4;             // "geomMaxBoneInfluencesPerVertex": its default and the most
constexpr int32_t kMostWeights = 3;                 // weights stored per vertex (a fourth is what the others leave)
constexpr float kLeastWeightSum = 1.19209295e-10f;  // a vertex's weights summing to no more are not normalized
static_assert(std::bit_cast<uint32_t>(kLeastWeightSum) == 0x2f03126fu, "the original's constant");
constexpr uint32_t kNoBone = 0xffffffffu;
constexpr uint32_t kLayerReserve = 32;

// The vertices' nth influences (a vertex's first influence in layer 0, its second in layer 1, ...): the bone (the
// transform, from the weight element's repetition) and its weight.
struct InfluenceLayer {
    std::vector<uint32_t> bone;
    std::vector<float> weight;
};

// One of a vertex's influences while they are ranked.
struct RankedInfluence {
    uint32_t bone;
    float weight;
};

// The container's input weight elements (kBoneWeights, block 0, set format 0, any repetition), the container released
// when it goes (the original frees the list and releases the container inline).
struct WeightElements : GeometrySelection {
    explicit WeightElements(Container *container)
        : GeometrySelection(container, cProcessDeformationsBuilder::kBoneWeights, 0, 0, kAny)
    {
    }
    WeightElements(const WeightElements &) = delete;
    WeightElements &operator=(const WeightElements &) = delete;
    ~WeightElements()
    {
        if (mContainer) mContainer->Release();
    }
    uint32_t Count() const { return static_cast<uint32_t>(mIndices.size()); }
};

// ---- SplitByBones ----
constexpr uint32_t kMostPartitionBones = 60; // bones in one piece of a group (cBonePartitioner's limit)
constexpr uint8_t kNoBoneByte = 0xff;        // a packed bones byte naming no bone
constexpr uint32_t kTrianglesType = 2;       // the primitive type of the groups WriteBonePartition makes

// The clone's packed elements of one identity (set format 3, repetition 0, block `blockFormat`), in element order: the
// kth is the kth weighted linkage's. The container is released when it goes (the original's 0x29b750: the list freed,
// the container released).
struct PackedElements : GeometrySelection {
    PackedElements(Container *container, uint32_t identity, uint32_t blockFormat)
        : GeometrySelection(container, identity, blockFormat, 3, 0)
    {
    }
    PackedElements(const PackedElements &) = delete;
    PackedElements &operator=(const PackedElements &) = delete;
    ~PackedElements()
    {
        mIndices = {};
        if (mContainer) mContainer->Release();
    }
};

// A weighted linkage's packed elements as SplitByBones reads them (0x34 bytes): its bones, and its weights in the one
// range of the three its width uses. 0xa8b6e0 makes each range empty (two iterators on a null pointer, of the type's
// stride); the original has no out-of-line destructor (vector<BoneLinkageRanges>'s release each range inline).
struct BoneLinkageRanges {
    cGeometryRange<uint32_t> mPackedBones;              // +0x00
    uint32_t mKind;                                     // +0x0c: the weights' width less one (block format 0-2)
    cGeometryRange<float> mWeights1;                    // +0x10: one weight per vertex
    cGeometryRange<cGeometryVector<2>> mWeights2;       // +0x1c: two
    cGeometryRange<cGeometryVector<3>> mWeights3;       // +0x28: three

    BoneLinkageRanges(); // 0xa8b6e0
    BoneLinkageRanges(const BoneLinkageRanges &) = delete;
    BoneLinkageRanges &operator=(const BoneLinkageRanges &) = delete;
    ~BoneLinkageRanges()
    {
        ReleaseRange(mWeights3);
        ReleaseRange(mWeights2);
        ReleaseRange(mWeights1);
        ReleaseRange(mPackedBones);
    }
};
static_assert(sizeof(BoneLinkageRanges) == 0x34, "BoneLinkageRanges size (SplitByBones' records are 0x34 apart)");
static_assert(offsetof(BoneLinkageRanges, mKind) == 0x0c && offsetof(BoneLinkageRanges, mWeights1) == 0x10 &&
                  offsetof(BoneLinkageRanges, mWeights2) == 0x1c && offsetof(BoneLinkageRanges, mWeights3) == 0x28,
              "BoneLinkageRanges layout");

// A range of nothing: both ends on a null pointer, the end made first.
template <typename T> void MakeEmptyRange(cGeometryRange<T> &r)
{
    cIGeometryIterator<T> *const end = new cGeometryMemPtrIterator<T>(nullptr, sizeof(T));
    cIGeometryIterator<T> *const begin = new cGeometryMemPtrIterator<T>(nullptr, sizeof(T));
    FillGeometryRange(&r, end, begin);
}

BoneLinkageRanges::BoneLinkageRanges()
{
    MakeEmptyRange(mPackedBones);
    mKind = 2;
    MakeEmptyRange(mWeights1);
    MakeEmptyRange(mWeights2);
    MakeEmptyRange(mWeights3);
}

} // namespace

// 0xa8f280: new 0x30, the constructor, the cIGeometryBuilder face.
cIGZUnknown *__cdecl cProcessDeformationsBuilder::Create()
{
    cProcessDeformationsBuilder *const builder = new cProcessDeformationsBuilder;
    cIGeometryBuilder *const face = static_cast<cIProcessDeformationsBuilder *>(builder);
    return face;
}

// 0xa8b600: cGeometryBuilder's part, then no bone flags.
cProcessDeformationsBuilder::cProcessDeformationsBuilder() = default;

// 0xa8bce0: the bone flags freed, then cGeometryBuilder's part (0xa44bd0).
cProcessDeformationsBuilder::~cProcessDeformationsBuilder() = default;

// 0xa8fbd0 (the persist face): a null out answers false; kIid gives the cIProcessDeformationsBuilder face, counted; the
// rest is cGeometryBuilder's (0xa45310).
bool cProcessDeformationsBuilder::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cIProcessDeformationsBuilder::kIid) return cGeometryBuilder::QueryInterface(iid, out);
    *out = static_cast<cIProcessDeformationsBuilder *>(this);
    static_cast<cIGeometryBuilder *>(this)->AddRef();
    return true;
}

// The folded 0x3b7bd0: its record (slot 26), cGeometryBuilder's Read, the record's name released. The bone flags are
// not persisted.
void cProcessDeformationsBuilder::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryBuilder::Read(reader);
    if (info.mName) info.mName->Release();
}

// 0xa90b00 (hidden out): {"cProcessDeformationsBuilder" (a new counted cRZString), the class id, version 1}.
cPersistTypeInfo cProcessDeformationsBuilder::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = NewTypeName("cProcessDeformationsBuilder");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// 0xa90c00 (ret 4): its record (0xa90b00 directly) through slot 28, its name released, then cGeometryBuilder's Write.
void cProcessDeformationsBuilder::Write(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cProcessDeformationsBuilder::GetTypeInfo();
    writer->WriteTypeInfo(&info);
    if (info.mName) info.mName->Release();
    cGeometryBuilder::Write(writer);
}

// 0xa8f480 (the cIGeometryBuilder face, ret 4). A container with transforms is cloned and its linkages' element lists
// saved before its linkages and groups are cleared; the bone weights are packed into the clone (BoneWeights) and the
// geometry split by bone set back into the container (SplitByBones). Then the morph deltas, the raw inputs removed, and
// the container's CheckDataIntegrity.
void cProcessDeformationsBuilder::Build(cIGeometryDataContainer *container)
{
    if (container->CountTransforms()) {
        Container *clone = nullptr;
        container->Clone(cIGeometryDataContainer::kIid, reinterpret_cast<void **>(&clone));
        std::vector<std::vector<uint16_t>> elementLists;
        for (uint32_t i = 0; i < container->CountLinkages(); ++i) {
            elementLists.emplace_back();
            IndexRangeHolder range;
            container->GetLinkageElements(&range.r, i);
            nTSSG::AppendIndexRange(&range.r, &elementLists.back());
        }
        container->ClearLinkages();
        container->ClearGroups();
        BoneWeights(clone);
        SplitByBones(clone, &elementLists, container);
        elementLists = {};
        if (clone) clone->Release();
    }
    ProcessMorphDeltas(container);
    container->RemoveElements(kBoneWeights, 0, 0);
    container->RemoveElements(kMorphPositions, 2, 0);
    container->RemoveElements(kMorphNormals, 2, 0);
    container->CheckDataIntegrity();
}

// 0xa8f250 (behind the vtordisp thunk 0xa8f23b).
const char *cProcessDeformationsBuilder::GetName() { return "ProcessDeformationsBuilder"; }

// 0xa8dd90. The container's name pairs are the morph targets (n of them). Per linkage holding a position or normal
// delta element of some target (kMorphPositions / kMorphNormals, repetition = the target, block 2) and no delta
// target element yet: each vertex's deltas are counted into slots (a vertex's first target into slot 0, its second
// into slot 1, ...), ranked by strength (the position delta's length, plus a thousandth of the normal delta's), those
// weaker than the threshold and those past the most allowed dropped, and the rest written out as one stream per slot.
void __stdcall cProcessDeformationsBuilder::ProcessMorphDeltas(cIGeometryDataContainer *container)
{
    const uint32_t targetCount = container->CountNamePairs();
    if (!targetCount) return;

    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject);
    cIGZPropertySetString *const properties = static_cast<cIGZPropertySetString *>(settings.mObject);
    gz::AnySint32 maxDeltas(kDefaultMaxDeltas);
    {
        const GZServiceString key("geomMaxMorphTargetDeltasPerVertex");
        // ORIGINAL-BUG: the settings are read without a null check (the property manager is always registered).
        properties->GetPropertyValue(&key, &maxDeltas);
    }
    gz::AnyFloat32 threshold(kDefaultDeltaThreshold);
    {
        const GZServiceString key("geomMorphTargetDeltaThreshold");
        properties->GetPropertyValue(&key, static_cast<cIGZAny *>(&threshold));
    }
    uint32_t most = static_cast<uint32_t>(maxDeltas.mValue); // unsigned: a negative setting is the most allowed
    if (most > kMostDeltas) most = kMostDeltas;

    const uint32_t linkageCount = container->CountLinkages();
    std::vector<LinkageDeltas> linkages(linkageCount);
    for (uint32_t l = 0; l < linkageCount; ++l) {
        bool hasTargets = false, hasPositions = false, hasNormals = false;
        for (uint32_t t = 0; t < targetCount; ++t) {
            if (static_cast<int32_t>(FindLinkedElementPosition(container, l, kDeltaTargets, t, 4)) >= 0)
                hasTargets = true;
            if (static_cast<int32_t>(FindLinkedElementPosition(container, l, kMorphPositions, t, 2)) >= 0)
                hasPositions = true;
            if (static_cast<int32_t>(FindLinkedElementPosition(container, l, kMorphNormals, t, 2)) >= 0)
                hasNormals = true;
        }
        if (hasTargets || (!hasPositions && !hasNormals)) continue;

        cGeometryLinkageHeader header;
        const uint32_t vertexCount = container->GetLinkageHeader(&header, l)->mReferencedSize;
        std::vector<uint16_t> &counts = linkages[l].counts;
        std::vector<DeltaSlot> &slots = linkages[l].slots;
        counts.assign(vertexCount, 0);
        slots.clear();
        slots.reserve(kSlotReserve);

        // Each target's deltas into the next free slot of each vertex it moves.
        for (uint32_t t = 0; t < targetCount; ++t) {
            const int32_t positionAt = static_cast<int32_t>(FindLinkedElementPosition(container, l, kMorphPositions, t, 2));
            const int32_t normalAt = static_cast<int32_t>(FindLinkedElementPosition(container, l, kMorphNormals, t, 2));
            std::vector<uint16_t> positionVertices, normalVertices;
            std::vector<Vector3> positionDeltas, normalDeltas;
            if (positionAt >= 0) ReadLinkedVectors3(container, l, positionAt, &positionVertices, &positionDeltas);
            if (normalAt >= 0) ReadLinkedVectors3(container, l, normalAt, &normalVertices, &normalDeltas);

            // ORIGINAL-BUG: a vertex number at or past the linkage's referenced size is not checked.
            std::vector<bool> moved(counts.size());
            for (const uint16_t v : positionVertices) moved[v] = true;
            for (const uint16_t v : normalVertices) moved[v] = true;
            for (uint32_t v = 0; v < moved.size(); ++v) {
                if (!moved[v]) continue;
                const uint32_t slot = ++counts[v];
                if (slots.size() < slot) {
                    slots.resize(slot);
                    DeltaSlot &added = slots.back();
                    added.target.resize(vertexCount, 0);
                    added.positions.resize(vertexCount, Zero());
                    if (hasNormals) added.normals.resize(vertexCount, Zero());
                }
                slots[slot - 1].target[v] = static_cast<uint16_t>(t);
            }
            for (size_t i = 0; i < positionVertices.size(); ++i) {
                const uint16_t v = positionVertices[i];
                slots[counts[v] - 1].positions[v] = positionDeltas[i];
            }
            for (size_t i = 0; i < normalVertices.size(); ++i) {
                const uint16_t v = normalVertices[i];
                slots[counts[v] - 1].normals[v] = normalDeltas[i];
            }
        }

        // Each vertex's deltas ranked, the weak and the extra dropped, the rest packed into its first slots.
        std::vector<RankedDelta> ranked;
        int32_t slotsUsed = 0;
        for (uint32_t v = 0; v < vertexCount; ++v) {
            ranked.resize(counts[v]);
            for (uint32_t s = 0; s < counts[v]; ++s) {
                RankedDelta &entry = ranked[s];
                entry.target = slots[s].target[v];
                entry.position = slots[s].positions[v];
                if (hasNormals) {
                    const float positionLength = Magnitude(entry.position);
                    entry.normal = slots[s].normals[v];
                    const float normalLength = Magnitude(entry.normal);
                    entry.strength = static_cast<float>(static_cast<double>(normalLength) * kNormalWeight +
                                                        static_cast<double>(positionLength));
                } else {
                    entry.strength = Magnitude(entry.position);
                }
            }
            std::sort(ranked.begin(), ranked.end(),
                      [](const RankedDelta &a, const RankedDelta &b) { return a.strength > b.strength; });
            // A NaN strength is kept: the compare is false.
            while (!ranked.empty() && threshold.mValue > ranked.back().strength) ranked.pop_back();
            while (ranked.size() > most) ranked.pop_back();

            const uint32_t kept = static_cast<uint32_t>(ranked.size());
            for (uint32_t s = 0; s < kept; ++s) {
                slots[s].target[v] = static_cast<uint16_t>(ranked[s].target);
                slots[s].positions[v] = ranked[s].position;
                if (hasNormals) slots[s].normals[v] = ranked[s].normal;
            }
            for (uint32_t s = kept; s < counts[v]; ++s) {
                slots[s].target[v] = 0;
                slots[s].positions[v] = Zero();
                if (hasNormals) slots[s].normals[v] = Zero();
            }
            counts[v] = static_cast<uint16_t>(kept);
            if (static_cast<int32_t>(kept) > slotsUsed) slotsUsed = static_cast<int32_t>(kept); // signed, as the original
        }
        slots.resize(static_cast<uint32_t>(slotsUsed));
        if (slots.empty()) continue;

        // The streams: positions per slot, normals per slot, then the slots' targets, a byte a slot in each vertex's word.
        const uint32_t slotCount = static_cast<uint32_t>(slots.size());
        const uint32_t streamLength = static_cast<uint32_t>(slots[0].positions.size());
        for (uint32_t s = 0; s < slotCount; ++s)
            AddDeltaStream(container, l, kDeltaPositions, s, slots[s].positions, streamLength);
        if (hasNormals) {
            for (uint32_t s = 0; s < slotCount; ++s)
                AddDeltaStream(container, l, kDeltaNormals, s, slots[s].normals, streamLength);
        }
        std::vector<uint32_t> targets(streamLength, 0);
        for (uint32_t v = 0; v < streamLength; ++v) {
            uint8_t *const bytes = reinterpret_cast<uint8_t *>(&targets[v]);
            for (uint32_t s = 0; s < slots.size(); ++s) bytes[s] = static_cast<uint8_t>(slots[s].target[v]);
        }
        const uint32_t element = container->CountElements();
        container->AddElement(kDeltaTargets, 0, 4, 3);
        container->AddLinkageElement(l, static_cast<uint16_t>(element));
        container->SetElementData(element, streamLength, targets.data(),
                                  static_cast<uint32_t>(targets.size() * sizeof(uint32_t)), nullptr, 0);
    }
    settings.ReleaseObject();
}

// 0xa8cbc0 (ret 4). The bone flags are cleared, then made one per linkage of `clone`. A linkage holding a weight element
// (kBoneWeights, block 0) of some transform's repetition gets its flag; its vertices' influences are gathered layer by
// layer from the container's weight elements, a vertex with none given the first weight element's bone at weight 1;
// each vertex's influences are ranked by weight, those past "geomMaxBoneInfluencesPerVertex" (at most 4) and those
// weaker than "geomBoneInfluenceThreshold" dropped and the rest normalized; then the linkage gets two new elements: the
// bones, a byte each in a word per vertex (kPackedBones, 0xff for none), and the first 1-3 weights per vertex
// (kPackedWeights, as many as the most influences any vertex had, up to 3).
void cProcessDeformationsBuilder::BoneWeights(cIGeometryDataContainer *clone)
{
    mHasBoneWeights.clear();
    const uint32_t transformCount = clone->CountTransforms();
    const uint32_t linkageCount = clone->CountLinkages();
    mHasBoneWeights.resize(linkageCount, false);
    for (uint32_t l = 0; l < linkageCount; ++l) {
        cGeometryLinkageHeader header;
        const uint32_t vertexCount = clone->GetLinkageHeader(&header, l)->mReferencedSize;
        bool weighted = false;
        for (uint32_t t = 0; t < transformCount && !weighted; ++t)
            weighted = static_cast<int32_t>(FindLinkedElementPosition(clone, l, kBoneWeights, t, 0)) >= 0;
        if (!weighted) continue;
        mHasBoneWeights[l] = true;

        // Each weight element's influences into the next free layer of each vertex it weights. The element read is the
        // linkage's of repetition i, the bone the container's ith weight element's repetition.
        std::vector<uint32_t> counts(vertexCount, 0);
        std::vector<InfluenceLayer> layers;
        layers.reserve(kLayerReserve);
        WeightElements elements(clone);
        for (uint32_t i = 0; i < elements.Count(); ++i) {
            const int32_t position = static_cast<int32_t>(FindLinkedElementPosition(clone, l, kBoneWeights, i, 0));
            std::vector<uint16_t> vertices;
            std::vector<float> weights;
            if (position >= 0) ReadLinkedFloats(clone, l, position, &vertices, &weights);
            cGeometryElementHeader element;
            elements.ElementHeader(&element, i);
            for (size_t k = 0; k < vertices.size(); ++k) {
                // ORIGINAL-BUG: a vertex number at or past the linkage's referenced size is not checked.
                const uint16_t v = vertices[k];
                const uint32_t layer = ++counts[v];
                if (layers.size() < layer) {
                    layers.resize(layer);
                    layers.back().bone.resize(vertexCount, kNoBone);
                    layers.back().weight.resize(vertexCount, 0.0f);
                }
                layers[layer - 1].bone[v] = element.mRepetition;
                layers[layer - 1].weight[v] = weights[k];
            }
        }
        if (layers.empty()) continue;

        cGeometryElementHeader first;
        const uint32_t defaultBone = elements.Count() ? elements.ElementHeader(&first, 0)->mRepetition : 0;
        for (uint32_t v = 0; v < vertexCount; ++v) {
            if (counts[v]) continue;
            layers[0].bone[v] = defaultBone;
            layers[0].weight[v] = 1.0f;
            ++counts[v];
        }

        ScopedRef settings{nullptr};
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject);
        cIGZPropertySetString *const properties = static_cast<cIGZPropertySetString *>(settings.mObject);
        gz::AnyFloat32 threshold(kDefaultInfluenceThreshold);
        {
            const GZServiceString key("geomBoneInfluenceThreshold");
            // ORIGINAL-BUG: the settings are read without a null check (the property manager is always registered).
            properties->GetPropertyValue(&key, static_cast<cIGZAny *>(&threshold));
        }
        gz::AnyUint32 most(kMostInfluences);
        {
            const GZServiceString key("geomMaxBoneInfluencesPerVertex");
            properties->GetPropertyValue(&key, &most);
        }
        if (most.mValue > kMostInfluences) most.mValue = kMostInfluences;

        int32_t stored = 0; // signed, as the original
        for (uint32_t v = 0; v < vertexCount; ++v)
            if (static_cast<int32_t>(counts[v]) > stored) stored = static_cast<int32_t>(counts[v]);
        if (stored > kMostWeights) stored = kMostWeights;
        const uint32_t width = static_cast<uint32_t>(stored);
        std::vector<float> packedWeights(static_cast<size_t>(vertexCount) * width, 0.0f);
        std::vector<uint32_t> packedBones(vertexCount, kNoBone);

        // Each vertex's influences ranked, the extra and the weak dropped, the rest normalized into its first layers.
        std::vector<RankedInfluence> ranked;
        for (uint32_t v = 0; v < vertexCount; ++v) {
            ranked.resize(counts[v]);
            for (uint32_t s = 0; s < counts[v]; ++s) ranked[s] = {layers[s].bone[v], layers[s].weight[v]};
            std::sort(ranked.begin(), ranked.end(),
                      [](const RankedInfluence &a, const RankedInfluence &b) { return a.weight > b.weight; });
            // A NaN weight at the end is kept unless there are too many: the compare is false.
            while (ranked.size() > most.mValue || (!ranked.empty() && threshold.mValue > ranked.back().weight))
                ranked.pop_back();
            const uint32_t kept = static_cast<uint32_t>(ranked.size());
            float sum = 0.0f;
            for (const RankedInfluence &r : ranked) sum += r.weight;

            // Weights summing to (nearly) nothing are all cleared; a NaN sum is normalized.
            uint32_t s = 0;
            if (!(kLeastWeightSum >= std::fabs(sum))) {
                for (; s < kept; ++s) {
                    layers[s].bone[v] = ranked[s].bone;
                    layers[s].weight[v] = ranked[s].weight / sum;
                }
            }
            for (; s < counts[v]; ++s) {
                layers[s].bone[v] = 0;
                layers[s].weight[v] = 0.0f;
            }

            const uint32_t weightsWritten = std::min(kept, width);
            for (uint32_t c = 0; c < weightsWritten; ++c) packedWeights[v * width + c] = layers[c].weight[v];
            uint8_t *const bytes = reinterpret_cast<uint8_t *>(&packedBones[v]);
            for (uint32_t c = 0; c < kept; ++c) bytes[c] = static_cast<uint8_t>(layers[c].bone[v]);
        }

        const uint32_t element = clone->CountElements();
        clone->AddElement(kPackedBones, 0, 4, 3);
        clone->SetElementData(element, vertexCount, packedBones.data(),
                              static_cast<uint32_t>(packedBones.size() * sizeof(uint32_t)), nullptr, 0);
        if (width) { // always, but for a linkage of no vertices that some vertex number overran
            clone->AddElement(kPackedWeights, 0, width - 1, 3); // block 0-2: 1-3 floats
            clone->SetElementData(element + 1, vertexCount, packedWeights.data(),
                                  static_cast<uint32_t>(packedWeights.size() * sizeof(float)), nullptr, 0);
        }
        clone->AddLinkageElement(l, static_cast<uint16_t>(element));
        clone->AddLinkageElement(l, static_cast<uint16_t>(element + 1));
        settings.ReleaseObject();
    }
}

// 0xa8fdb0 (ret 0xc). Per weighted linkage, the clone's next packed bones and packed weights elements are read (the kth
// weighted linkage takes the kth of each; the weights' width is the linkage's own packed weights element's block). Then
// per group of the clone (counted again after each): a group on an unweighted linkage is copied into `out` with its
// linkage, the linkage copied the first time only; a weighted group's linkage vertices (every vertex number up to the
// referenced size) give the partitioner their influences, its triangles are added, and each piece it cuts is written.
void cProcessDeformationsBuilder::SplitByBones(cIGeometryDataContainer *clone,
                                               std::vector<std::vector<uint16_t>> *lists, cIGeometryDataContainer *out)
{
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject);
    cIGZPropertySetString *const properties = static_cast<cIGZPropertySetString *>(settings.mObject);
    gz::AnyFloat32 threshold(kDefaultInfluenceThreshold);
    {
        const GZServiceString key("geomBoneInfluenceThreshold");
        // ORIGINAL-BUG: the settings are read without a null check (the property manager is always registered).
        properties->GetPropertyValue(&key, static_cast<cIGZAny *>(&threshold));
    }

    const uint32_t linkageCount = clone->CountLinkages();
    if (linkageCount && clone->CountTransforms()) {
        PackedElements packedBones(clone, kPackedBones, 4);
        PackedElements packedWeights(clone, kPackedWeights, GeometrySelection::kAny);
        std::vector<BoneLinkageRanges> records(linkageCount);
        uint32_t k = 0; // the weighted linkages so far
        for (uint32_t l = 0; l < linkageCount; ++l) {
            if (!mHasBoneWeights[l]) continue;
            cGeometryLinkageHeader header;
            clone->GetLinkageHeader(&header, l); // read, never used
            BoneLinkageRanges &record = records[l];
            cGeometryElementHeader element;
            {
                RangeHolder<uint32_t> words;
                clone->GetElementWords(&words.r, packedBones.ElementHeader(&element, k)->mIndex);
                AssignRange(record.mPackedBones, words.r);
            }
            if (static_cast<int32_t>(FindLinkedElementPosition(clone, l, kPackedWeights, 0, 0)) >= 0) {
                record.mKind = 0;
                RangeHolder<float> weights;
                clone->GetElementFloats(&weights.r, packedWeights.ElementHeader(&element, k)->mIndex);
                AssignRange(record.mWeights1, weights.r);
            } else if (static_cast<int32_t>(FindLinkedElementPosition(clone, l, kPackedWeights, 0, 1)) >= 0) {
                record.mKind = 1;
                RangeHolder<cGeometryVector<2>> weights;
                clone->GetElementVectors2(&weights.r, packedWeights.ElementHeader(&element, k)->mIndex);
                AssignRange(record.mWeights2, weights.r);
            } else {
                record.mKind = 2;
                RangeHolder<cGeometryVector<3>> weights;
                clone->GetElementVectors3(&weights.r, packedWeights.ElementHeader(&element, k)->mIndex);
                AssignRange(record.mWeights3, weights.r);
            }
            ++k;
        }

        std::map<uint16_t, uint16_t> copies; // an unweighted linkage -> its copy in `out`
        for (uint32_t g = 0; g < clone->CountGroups(); ++g) {
            cBonePartitioner partitioner(kMostPartitionBones);
            cGeometryGroupInfo info;
            clone->GetGroupInfo(&info, g);
            const uint32_t link = info.mLinkIndex;
            cGeometryLinkageHeader header;
            clone->GetLinkageHeader(&header, link); // read, never used
            if (!mHasBoneWeights[link]) {
                const auto found = copies.find(static_cast<uint16_t>(link));
                if (found == copies.end()) {
                    const uint32_t copy = out->CountLinkages();
                    out->AddLinkage();
                    clone->CopyLinkageTo(link, out, copy);
                    clone->CopyGroupTo(info.mIndex, out, copy);
                    copies[static_cast<uint16_t>(link)] = static_cast<uint16_t>(copy);
                } else {
                    clone->CopyGroupTo(info.mIndex, out, found->second);
                }
                continue;
            }

            // The influences: per vertex, its packed bones in order (0xff skipped), each weight kept when it reaches the
            // threshold; the last stored weight's bone instead gets what the kept ones leave, when that reaches the
            // threshold, unless the vertex has a bone past the stored weights: then the last stored weight is kept and
            // the bone after it gets what is left.
            BoneLinkageRanges &record = records[link];
            const uint32_t width = record.mKind == 0 ? 1 : (record.mKind != 1) + 2;
            RangeHolder<uint16_t> vertices;
            clone->GetLinkageAliases(&vertices.r, link, 3); // no such list: every vertex number up to the referenced size
            Rewind(vertices.r);
            while (!vertices.r.mCurrent->IsEqual(vertices.r.mEnd)) {
                const uint16_t vertex = vertices.r.mCurrent->Get();
                float rest = 1.0f;
                const uint32_t word = record.mPackedBones.mCurrent->At(vertex);
                uint8_t bones[4];
                std::memcpy(bones, &word, sizeof(bones));
                uint32_t boneCount = 0;
                for (const uint8_t bone : bones)
                    if (bone != kNoBoneByte) ++boneCount;
                float weight = 0.0f;
                for (uint32_t i = 0; i < width; ++i) {
                    if (bones[i] == kNoBoneByte) continue;
                    if (width == 1)
                        weight = record.mWeights1.mCurrent->At(vertex);
                    else if (width == 2)
                        weight = record.mWeights2.mCurrent->At(vertex).v[i];
                    else
                        weight = record.mWeights3.mCurrent->At(vertex).v[i];
                    if (i < width - 1) {
                        if (threshold.mValue <= weight) {
                            rest -= weight;
                            partitioner.AddInfluence(vertex, bones[i], weight);
                        }
                    } else if (threshold.mValue <= rest) {
                        uint16_t bone = bones[i];
                        if (width < boneCount) {
                            partitioner.AddInfluence(vertex, bone, weight);
                            rest -= weight;
                            bone = bones[i + 1];
                        }
                        partitioner.AddInfluence(vertex, bone, rest);
                    }
                }
                vertices.r.mCurrent->Next();
            }

            // The triangles, three indices at a time.
            RangeHolder<uint16_t> indices;
            clone->GetGroupVertexIndices(&indices.r, info.mIndex);
            Rewind(indices.r);
            while (!indices.r.mCurrent->IsEqual(indices.r.mEnd)) {
                const uint16_t c = indices.r.mCurrent->At(2);
                const uint16_t b = indices.r.mCurrent->At(1);
                const uint16_t a = indices.r.mCurrent->At(0);
                cBonePartitioner::Triangle triangle;
                triangle.mVertices.push_back(a);
                triangle.mVertices.push_back(b);
                triangle.mVertices.push_back(c);
                partitioner.AddTriangle(triangle);
                // ORIGINAL-BUG: an index count that is not a multiple of three steps past the end, which is never met.
                indices.r.mCurrent->Advance(3);
            }
            partitioner.Partition();
            for (uint32_t p = 0; p < partitioner.PartitionCount(); ++p)
                WriteBonePartition(&partitioner, &(*lists)[link], p, g, clone, out);
        }
    }
    settings.ReleaseObject();
}

// 0xa8bed0 (ret 0x18). The piece's vertices (numbered in the partitioner's order) become a new linkage of `out` holding
// the group's linkage's saved element list; each vertex's aliases are copied from the clone's lists; its influences,
// ranked by weight, give its local bones (a byte each) and its first 1-3 weights (the clone linkage's width); the
// local bones' numbers are written for the group, and its triangles' local vertex numbers.
void cProcessDeformationsBuilder::WriteBonePartition(cBonePartitioner *partitioner,
                                                     const std::vector<uint16_t> *elementList, uint32_t partition,
                                                     uint32_t group, cIGeometryDataContainer *clone,
                                                     cIGeometryDataContainer *out)
{
    cGeometryGroupInfo info;
    clone->GetGroupInfo(&info, group);
    cGeometryLinkageHeader header;
    clone->GetLinkageHeader(&header, info.mLinkIndex);
    uint32_t width;
    if (static_cast<int32_t>(FindLinkedElementPosition(clone, info.mLinkIndex, kPackedWeights, 0, 0)) >= 0)
        width = 1;
    else
        width = static_cast<int32_t>(FindLinkedElementPosition(clone, info.mLinkIndex, kPackedWeights, 0, 1)) >= 0 ? 2 : 3;

    const uint32_t vertexCount = partitioner->VertexCount(partition);
    const uint32_t linkage = out->CountLinkages();
    out->AddLinkage();
    out->SetLinkageReferencedSize(linkage, vertexCount);
    for (const uint16_t element : *elementList) out->AddLinkageElement(linkage, element);

    std::vector<float> weights1;
    std::vector<cGeometryVector<2>> weights2;
    std::vector<Vector3> weights3;
    if (width == 1) {
        weights1.resize(vertexCount, 0.0f);
    } else if (width == 2) {
        cGeometryVector<2> zero;
        zero.v[0] = zero.v[1] = 0.0f;
        weights2.resize(vertexCount, zero);
    } else {
        weights3.resize(vertexCount, Zero());
    }
    std::vector<uint32_t> packedBones(vertexCount, kNoBone);
    std::vector<uint16_t> aliases0(vertexCount, 0), aliases1(vertexCount, 0), aliases2(vertexCount, 0);
    IndexRangeHolder from0, from1, from2;
    clone->GetLinkageAliases(&from0.r, header.mIndex, 0);
    clone->GetLinkageAliases(&from1.r, header.mIndex, 1);
    clone->GetLinkageAliases(&from2.r, header.mIndex, 2);
    std::vector<uint16_t> bones(partitioner->BoneCount(partition), 0);

    for (uint32_t v = 0; v < vertexCount; ++v) {
        const uint16_t vertex = partitioner->PartitionVertex(partition, static_cast<uint16_t>(v));
        const uint16_t alias0 = from0.r.mCurrent->At(vertex);
        const uint16_t alias1 = from1.r.mCurrent->At(vertex);
        const uint16_t alias2 = from2.r.mCurrent->At(vertex);
        aliases0[v] = alias0;
        aliases1[v] = alias1;
        aliases2[v] = alias2;

        const std::map<uint16_t, float> &influences = *partitioner->VertexInfluences(partition, static_cast<uint16_t>(v));
        std::vector<RankedInfluence> ranked(influences.size());
        size_t n = 0;
        for (const auto &influence : influences) ranked[n++] = {influence.first, influence.second};
        std::sort(ranked.begin(), ranked.end(),
                  [](const RankedInfluence &a, const RankedInfluence &b) { return a.weight > b.weight; });
        uint8_t *const packed = reinterpret_cast<uint8_t *>(&packedBones[v]);
        for (uint32_t i = 0; i < ranked.size(); ++i) {
            const uint16_t local = partitioner->LocalBone(partition, static_cast<uint16_t>(ranked[i].bone));
            bones[local] = static_cast<uint16_t>(ranked[i].bone);
            if (i < width) {
                if (width == 1)
                    weights1[v] = ranked[i].weight;
                else if (width == 2)
                    weights2[v].v[i] = ranked[i].weight;
                else
                    weights3[v].v[i] = ranked[i].weight;
            }
            // ORIGINAL-BUG: no check of the influence count against the word's four bytes; SplitByBones gives a vertex
            // at most four influences, so it is never passed.
            packed[i] = static_cast<uint8_t>(local);
        }
    }

    if (clone->LinkageHas(header.mIndex, 0))
        out->SetLinkageAliases(linkage, 0, aliases0.data(), static_cast<uint32_t>(aliases0.size()));
    if (clone->LinkageHas(header.mIndex, 1))
        out->SetLinkageAliases(linkage, 1, aliases1.data(), static_cast<uint32_t>(aliases1.size()));
    if (clone->LinkageHas(header.mIndex, 2))
        out->SetLinkageAliases(linkage, 2, aliases2.data(), static_cast<uint32_t>(aliases2.size()));

    const uint32_t element = out->CountElements();
    out->AddElement(kPackedBones, 0, 4, 3);
    out->SetElementData(element, static_cast<uint32_t>(packedBones.size()), packedBones.data(),
                        static_cast<uint32_t>(packedBones.size() * sizeof(uint32_t)), nullptr, 0);
    if (width == 1) {
        out->AddElement(kPackedWeights, 0, 0, 3);
        out->SetElementData(element + 1, static_cast<uint32_t>(weights1.size()), weights1.data(),
                            static_cast<uint32_t>(weights1.size() * sizeof(float)), nullptr, 0);
    } else if (width == 2) {
        out->AddElement(kPackedWeights, 0, 1, 3);
        out->SetElementData(element + 1, static_cast<uint32_t>(weights2.size()), weights2.data(),
                            static_cast<uint32_t>(weights2.size() * sizeof(cGeometryVector<2>)), nullptr, 0);
    } else {
        out->AddElement(kPackedWeights, 0, 2, 3);
        out->SetElementData(element + 1, static_cast<uint32_t>(weights3.size()), weights3.data(),
                            static_cast<uint32_t>(weights3.size() * sizeof(Vector3)), nullptr, 0);
    }
    out->AddLinkageElement(linkage, static_cast<uint16_t>(element));
    out->AddLinkageElement(linkage, static_cast<uint16_t>(element + 1));

    const uint32_t newGroup = out->CountGroups();
    out->AddGroup(kTrianglesType, info.mName, linkage, info.mDrawOrder);
    std::vector<uint16_t> indices;
    for (const cBonePartitioner::Triangle &triangle : partitioner->GetPartition(partition)->mTriangles) {
        indices.push_back(triangle.mVertices[0]);
        indices.push_back(triangle.mVertices[1]);
        indices.push_back(triangle.mVertices[2]);
    }
    out->SetGroupVertexIndicesAndBones(newGroup, indices.data(), static_cast<uint32_t>(indices.size()), bones.data(),
                                       static_cast<uint32_t>(bones.size()));
}

} // namespace nGZSceneGraph
