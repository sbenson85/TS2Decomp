// Differential tests for nTSCASCore::cTSCASBodyPartSystem zero-open-callee normals/weights leaves (lane 261221ap):
//   0xb5fc80  PartKindBit
//   0xb5fd20  PartSubKindCode
//   0xb5fd30  PartIdCategoryMask
//   0xcec420  HasVertexIdElement
//   0xcf2fd0  cTSCASBodyPartSystem::GetOrCreateRegionMaskMap
//   0xce89b0  FillRegionMaskWeightsByUv
//   0xce8d90  FillRegionMaskWeightsByVertexId
#include "cas_body_part_system.h"
#include "code_patch.h"
#include "free_recorder.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryDataContainerClass.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <random>
#include <vector>

namespace bpt_normals_leaves {

using namespace bpt;
using nTSCASCore::PartMeshEntry;
using nTSCASCore::PartMeshVertex;
using nTSCASCore::RegionMaskEntry;
using nTSCASCore::RegionMaskMap;
using nTSCASCore::RegionMaskTable;
using nTSCASCore::cTSCASBodyPartSystem;

using Vt = std::array<const void *, 64>;

// Recording wrapper over the game's allocator service (0x10c95d4) so container node/buffer allocations
// (which bypass the CRT process heap when using the game's general allocator) are compared in exact size and order.
struct AllocEvent {
    uint8_t isFree = 0;
    uint32_t size = 0;
    bool operator==(const AllocEvent &o) const { return isFree == o.isFree && size == o.size; }
};

struct RecordingAllocator {
    void **cache;
    int *guard;
    void *savedCache;
    int savedGuard;
    const void *origVtable[8] = {};
    const void *fakeVtable[8] = {};
    struct ServiceObj {
        const void *vt;
    } serviceObj{};
    static inline std::vector<AllocEvent> events;
    static inline int64_t liveBlocks = 0;
    static inline std::map<void *, uint32_t> sizes;
    static inline RecordingAllocator *current = nullptr;

    static void *__fastcall FakeAlloc(void *, void *, uint32_t bytes)
    {
        difftest::NotCounted nc;
        void *p = std::malloc(bytes == 0 ? 1 : bytes);
        events.push_back({0, bytes});
        sizes[p] = bytes;
        ++liveBlocks;
        return p;
    }
    static void __fastcall FakeFree(void *, void *, void *mem)
    {
        difftest::NotCounted nc;
        uint32_t sz = 0;
        const auto it = sizes.find(mem);
        if (it != sizes.end()) {
            sz = it->second;
            sizes.erase(it);
        }
        events.push_back({1, sz});
        if (mem != nullptr) --liveBlocks;
        std::free(mem);
    }
    static void *__fastcall FakeRealloc(void *, void *, void *mem, uint32_t bytes)
    {
        difftest::NotCounted nc;
        void *p = std::realloc(mem, bytes == 0 ? 1 : bytes);
        if (mem != nullptr) sizes.erase(mem);
        sizes[p] = bytes;
        return p;
    }

    explicit RecordingAllocator(difftest::Context &ctx)
        : cache(ctx.image.At<void *>(0x10c95d4)), guard(ctx.image.At<int>(0x10c95d8))
    {
        current = this;
        savedCache = *cache;
        savedGuard = *guard;
        std::memcpy(origVtable, ctx.image.At<void>(0xda3cd4), sizeof(origVtable));
        std::memcpy(fakeVtable, origVtable, sizeof(fakeVtable));
        fakeVtable[3] = reinterpret_cast<const void *>(&FakeAlloc);
        fakeVtable[4] = reinterpret_cast<const void *>(&FakeFree);
        fakeVtable[5] = reinterpret_cast<const void *>(&FakeRealloc);
        serviceObj.vt = fakeVtable;
        *cache = &serviceObj;
        *guard = INT32_MIN;
        Reset();
    }
    RecordingAllocator(const RecordingAllocator &) = delete;
    ~RecordingAllocator()
    {
        events.clear();
        sizes.clear();
        current = nullptr;
        *cache = savedCache;
        *guard = savedGuard;
    }
    static void Reset()
    {
        difftest::NotCounted nc;
        events.clear();
        liveBlocks = 0;
    }
};

// Fake scene-graph objects (container, iterators, alias maps, data ranges).
struct FObj {
    const void *const *vt = nullptr;
    uint32_t id = 0;
    std::vector<uint16_t> indices;
    std::vector<std::array<float, 2>> uvs;
    std::vector<uint32_t> words;
    size_t pos = 0;
    uint32_t mapMul = 1, mapAdd = 0, mapSize = 1;
};

std::deque<FObj> gPool;
Vt gContainerVt, gIndexVt, gUvVt, gWordVt, gMapVt, gAuxVt;

FObj *NewObj(const Vt &vt)
{
    difftest::NotCounted nc;
    gPool.push_back(FObj{vt.data(), static_cast<uint32_t>(gPool.size() + 1)});
    return &gPool.back();
}

void FillTriple(FObj **out, FObj *it)
{
    out[0] = it;
    out[1] = NewObj(gAuxVt);
    out[2] = NewObj(gAuxVt);
}

struct GroupData {
    uint32_t indexCount = 0;
    uint32_t linkIndex = 0;
    int32_t posElem = -1;
    int32_t uvElem = -1;
    int32_t maskElem = -1;
    int32_t vidElem = -1;
    uint32_t posSetFmt = 0;
    uint32_t uvSetFmt = 1;
    uint32_t maskSetFmt = 2;
    std::vector<uint16_t> vertexRefs;
    std::vector<std::array<float, 2>> uvData;
    std::vector<uint32_t> maskData;
    std::vector<uint32_t> vidData;
    uint32_t posMul = 1, posAdd = 0;
    uint32_t uvMul = 1, uvAdd = 0;
    uint32_t maskMul = 1, maskAdd = 0;
};

struct LinkageData {
    int32_t vidElem = -1;
};

struct GeoCase {
    std::vector<LinkageData> linkages;
    std::vector<GroupData> groups;
    uint32_t linkageCountReads = 0;
    uint32_t groupCountReads = 0;
    bool varyLinkageCount = false;
    bool varyGroupCount = false;
} gGeo;

struct MeshGroupSpec {
    std::vector<PartMeshVertex> vertices;
};

uint32_t __fastcall ObjAddRef(FObj *self, void *)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x7001, self->id});
    return 2;
}
uint32_t __fastcall ObjRelease(FObj *self, void *)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x7002, self->id});
    return 1;
}

uint32_t __fastcall CountLinkages(FObj *self, void *)
{
    difftest::NotCounted nc;
    const uint32_t n = static_cast<uint32_t>(gGeo.linkages.size());
    const uint32_t ret = (gGeo.varyLinkageCount && gGeo.linkageCountReads >= 2 && n > 1) ? (n - 1) : n;
    ++gGeo.linkageCountReads;
    gEvents.push_back({0x9039, self->id, ret});
    return ret;
}

uint32_t __fastcall CountGroups(FObj *self, void *)
{
    difftest::NotCounted nc;
    const uint32_t n = static_cast<uint32_t>(gGeo.groups.size());
    const uint32_t ret = (gGeo.varyGroupCount && gGeo.groupCountReads >= 2 && n > 1) ? (n - 1) : n;
    ++gGeo.groupCountReads;
    gEvents.push_back({0x9044, self->id, ret});
    return ret;
}

uint32_t *__fastcall GetGroupInfo(FObj *self, void *, uint32_t *out, uint32_t index)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x9045, self->id, index});
    for (int k = 0; k < 7; ++k) out[k] = 0xdd000000u + k;
    out[0] = index;
    out[2] = gGeo.groups[index].indexCount;
    out[3] = gGeo.groups[index].linkIndex;
    return out;
}

const GroupData *FindGroupByLink(uint32_t linkIndex)
{
    for (const GroupData &g : gGeo.groups)
        if (g.linkIndex == linkIndex) return &g;
    return nullptr;
}

const GroupData *FindGroupByElem(int32_t elem, uint32_t *which)
{
    for (const GroupData &g : gGeo.groups) {
        if (g.uvElem == elem) {
            if (which) *which = 1;
            return &g;
        }
        if (g.maskElem == elem) {
            if (which) *which = 2;
            return &g;
        }
        if (g.vidElem == elem) {
            if (which) *which = 3;
            return &g;
        }
    }
    return nullptr;
}

FObj **__fastcall GetGroupVertexIndices(FObj *self, void *, FObj **out, uint32_t index)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x9046, self->id, index});
    FObj *it = NewObj(gIndexVt);
    it->indices = gGeo.groups[index].vertexRefs;
    FillTriple(out, it);
    return out;
}

FObj **__fastcall GetLinkageAliases(FObj *self, void *, FObj **out, uint32_t linkIndex, uint32_t setFormat)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x9042, self->id, linkIndex, setFormat});
    FObj *map = NewObj(gMapVt);
    if (const GroupData *g = FindGroupByLink(linkIndex)) {
        if (setFormat == g->posSetFmt) {
            map->mapMul = g->posMul;
            map->mapAdd = g->posAdd;
            map->mapSize = static_cast<uint32_t>(std::max<size_t>(1, g->vidData.size()));
        } else if (setFormat == g->uvSetFmt) {
            map->mapMul = g->uvMul;
            map->mapAdd = g->uvAdd;
            map->mapSize = static_cast<uint32_t>(std::max<size_t>(1, g->uvData.size()));
        } else {
            map->mapMul = g->maskMul;
            map->mapAdd = g->maskAdd;
            map->mapSize = static_cast<uint32_t>(std::max<size_t>(1, g->maskData.size()));
        }
    }
    FillTriple(out, map);
    return out;
}

FObj **__fastcall GetElementVectors2(FObj *self, void *, FObj **out, int32_t elem)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x9034, self->id, static_cast<uint32_t>(elem)});
    FObj *it = NewObj(gUvVt);
    if (const GroupData *g = FindGroupByElem(elem, nullptr)) it->uvs = g->uvData;
    FillTriple(out, it);
    return out;
}

FObj **__fastcall GetElementWords(FObj *self, void *, FObj **out, int32_t elem)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x9037, self->id, static_cast<uint32_t>(elem)});
    FObj *it = NewObj(gWordVt);
    uint32_t which = 0;
    if (const GroupData *g = FindGroupByElem(elem, &which)) {
        it->words = (which == 3) ? g->vidData : g->maskData;
    }
    FillTriple(out, it);
    return out;
}

uint8_t __fastcall IterIsEqual(FObj *self, void *, FObj *end)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x7004, self->id, end ? end->id : 0});
    return self->pos >= self->indices.size() ? 1 : 0;
}

uint16_t __fastcall IterGetIndex(FObj *self, void *)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x7005, self->id});
    return self->pos < self->indices.size() ? self->indices[self->pos] : 0xffff;
}

void __fastcall IterNext(FObj *self, void *)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x7006, self->id});
    ++self->pos;
}

uint16_t __fastcall MapAt(FObj *self, void *, uint32_t index)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x7009, self->id, index});
    return static_cast<uint16_t>((index * self->mapMul + self->mapAdd) % self->mapSize);
}

void __fastcall UvAt(FObj *self, void *, float *out, uint32_t index)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x7019, self->id, index});
    const auto uv = index < self->uvs.size() ? self->uvs[index] : std::array<float, 2>{0.0f, 0.0f};
    std::memcpy(out, uv.data(), 8);
}

uint32_t __fastcall WordAt(FObj *self, void *, uint32_t index)
{
    difftest::NotCounted nc;
    gEvents.push_back({0x7029, self->id, index});
    return index < self->words.size() ? self->words[index] : 0u;
}

nGZSceneGraph::cGeometryElementHeader *__cdecl FakeFindLinkedElement(
    nGZSceneGraph::cGeometryElementHeader *out, nGZSceneGraph::cIGeometryDataContainer *container, uint32_t linkage,
    uint32_t identity, uint32_t repetition, uint32_t blockFormat)
{
    difftest::NotCounted nc;
    const auto *obj = reinterpret_cast<const FObj *>(container);
    gEvents.push_back({0xaeda40, obj->id, linkage, identity, repetition, blockFormat});
    out->mIndex = 0xffffffffu;
    out->mNumber = 0x10;
    out->mIdentity = identity;
    out->mRepetition = repetition;
    out->mBlockFormat = blockFormat;
    out->mSetFormat = 0;

    if (repetition != 0) return out;
    if (identity == 0x114113c3u && blockFormat == 4 && linkage < gGeo.linkages.size() && gGeo.linkages[linkage].vidElem != -1) {
        out->mIndex = static_cast<uint32_t>(gGeo.linkages[linkage].vidElem);
        out->mSetFormat = 0;
        return out;
    }
    if (const GroupData *g = FindGroupByLink(linkage)) {
        if (identity == 0x5b830781u && blockFormat == 2 && g->posElem != -1) {
            out->mIndex = static_cast<uint32_t>(g->posElem);
            out->mSetFormat = g->posSetFmt;
        } else if (identity == 0xbb8307abu && blockFormat == 1 && g->uvElem != -1) {
            out->mIndex = static_cast<uint32_t>(g->uvElem);
            out->mSetFormat = g->uvSetFmt;
        } else if (identity == 0xdb830795u && blockFormat == 4 && g->maskElem != -1) {
            out->mIndex = static_cast<uint32_t>(g->maskElem);
            out->mSetFormat = g->maskSetFmt;
        } else if (identity == 0x114113c3u && blockFormat == 4 && g->vidElem != -1) {
            out->mIndex = static_cast<uint32_t>(g->vidElem);
            out->mSetFormat = g->posSetFmt;
        }
    }
    return out;
}

void InitFakes()
{
    for (Vt *v : {&gContainerVt, &gIndexVt, &gUvVt, &gWordVt, &gMapVt, &gAuxVt}) {
        *v = {};
        (*v)[1] = reinterpret_cast<const void *>(&ObjAddRef);
        (*v)[2] = reinterpret_cast<const void *>(&ObjRelease);
    }
    gContainerVt[34] = reinterpret_cast<const void *>(&GetElementVectors2);
    gContainerVt[37] = reinterpret_cast<const void *>(&GetElementWords);
    gContainerVt[39] = reinterpret_cast<const void *>(&CountLinkages);
    gContainerVt[42] = reinterpret_cast<const void *>(&GetLinkageAliases);
    gContainerVt[44] = reinterpret_cast<const void *>(&CountGroups);
    gContainerVt[45] = reinterpret_cast<const void *>(&GetGroupInfo);
    gContainerVt[46] = reinterpret_cast<const void *>(&GetGroupVertexIndices);

    gIndexVt[4] = reinterpret_cast<const void *>(&IterIsEqual);
    gIndexVt[5] = reinterpret_cast<const void *>(&IterGetIndex);
    gIndexVt[6] = reinterpret_cast<const void *>(&IterNext);

    gMapVt[9] = reinterpret_cast<const void *>(&MapAt);
    gUvVt[9] = reinterpret_cast<const void *>(&UvAt);
    gWordVt[9] = reinterpret_cast<const void *>(&WordAt);
}

// Serializes the contents of a RegionMaskTable so both sides can be compared structurally without raw pointers.
std::vector<uint32_t> DumpRegionTable(const RegionMaskTable *table)
{
    std::vector<uint32_t> out;
    out.push_back(static_cast<uint32_t>(table->size()));
    for (const auto &outer : *table) {
        out.push_back(static_cast<uint32_t>(outer.first));
        out.push_back(static_cast<uint32_t>(outer.second.size()));
        for (const auto &inner : outer.second) {
            out.push_back(inner.first);
            out.push_back(static_cast<uint32_t>(inner.second.size()));
        }
    }
    return out;
}

float MakeFloatFromBits(uint32_t bits)
{
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

struct MeshInstance {
    std::vector<MeshGroupSpec> groups;
    std::vector<bpt::MeshGroupView> headers;
    bpt::MeshEntryView entry{};

    void Bind()
    {
        headers.clear();
        for (auto &g : groups) {
            PartMeshVertex *first = g.vertices.empty() ? nullptr : g.vertices.data();
            headers.push_back({first, first + g.vertices.size(), first + g.vertices.size()});
        }
        std::memset(&entry, 0, sizeof(entry));
        entry.mGroupsFirst = headers.empty() ? nullptr : headers.data();
        entry.mGroupsLast = headers.empty() ? nullptr : headers.data() + headers.size();
    }
    const PartMeshEntry *Entry() const { return reinterpret_cast<const PartMeshEntry *>(&entry); }
    size_t TotalVertices() const
    {
        size_t n = 0;
        for (const auto &g : groups) n += g.vertices.size();
        return n;
    }
};

struct RawVecTriple {
    float *first = nullptr;
    float *last = nullptr;
    float *end = nullptr;
};
static_assert(sizeof(RawVecTriple) == sizeof(std::vector<float, nTSCASCore::CasAlloc<float>>), "RawVecTriple size");

struct RawRegionEntry {
    alignas(8) uint8_t bytes[sizeof(RegionMaskEntry)];
    std::vector<float> weights;

    void Init(const uint8_t *initialBytes, const std::vector<float> &initialWeights)
    {
        std::memcpy(bytes, initialBytes, sizeof(bytes));
        weights = initialWeights;
        float *begin = weights.empty() ? nullptr : weights.data();
        float *end = begin + weights.size();
        const RawVecTriple triple{begin, end, end};
        std::memcpy(&Ptr()->mWeights, &triple, sizeof(triple));
    }
    std::vector<uint8_t> NonWeightBytes() const
    {
        return std::vector<uint8_t>(bytes, bytes + offsetof(RegionMaskEntry, mWeights));
    }
    RegionMaskEntry *Ptr() { return reinterpret_cast<RegionMaskEntry *>(bytes); }
};

void CheckWeightsEqual(difftest::Context &ctx, const char *label, const std::vector<float> &a,
                       const std::vector<float> &b)
{
    if (a.size() != b.size()) {
        ctx.Fail("%s: weight size original %zu, ours %zu", label, a.size(), b.size());
        return;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        uint32_t ua = 0, ub = 0;
        std::memcpy(&ua, &a[i], 4);
        std::memcpy(&ub, &b[i], 4);
        if (ua != ub) {
            ctx.Fail("%s: weight[%zu] original %08x (%g), ours %08x (%g)", label, i, ua, a[i], ub, b[i]);
            return;
        }
    }
}

void BuildRandomMesh(std::mt19937 &rng, MeshInstance &mesh, const std::vector<std::array<float, 2>> &uvPool,
                     const std::vector<uint32_t> &vidPool, bool allowNaN)
{
    mesh.groups.clear();
    const size_t groupCount = rng() % 4;
    for (size_t g = 0; g < groupCount; ++g) {
        MeshGroupSpec spec;
        const size_t vCount = rng() % 7;
        spec.vertices.resize(vCount);
        for (size_t v = 0; v < vCount; ++v) {
            for (auto &byte : reinterpret_cast<uint8_t (&)[sizeof(PartMeshVertex)]>(spec.vertices[v])) {
                byte = static_cast<uint8_t>(rng() & 0xff);
            }
            if (!uvPool.empty()) {
                const auto base = uvPool[rng() % uvPool.size()];
                const int mode = rng() % 8;
                float u = base[0];
                float w = base[1];
                if (mode == 1) u += 0.00005f;
                else if (mode == 2) u -= 0.00005f;
                else if (mode == 3) u += 0.0001f;  // boundary (should skip)
                else if (mode == 4) w += 0.00015f; // outside
                else if (mode == 5) u += 0.0002f;  // outside
                else if (mode == 6 && allowNaN) u = MakeFloatFromBits(0x7fc00001u);
                else if (mode == 7 && allowNaN) w = MakeFloatFromBits(0x7fc00002u);
                spec.vertices[v].mUv[0] = u;
                spec.vertices[v].mUv[1] = w;
            }
            spec.vertices[v].mVertexId = vidPool.empty() ? 0u : vidPool[rng() % vidPool.size()];
        }
        mesh.groups.push_back(std::move(spec));
    }
    mesh.Bind();
}

} // namespace bpt_normals_leaves

DIFF_TEST(cTSCASBodyPartSystem_NormalsEnumHelpers, 0xb5fc80)
{
    using namespace bpt_normals_leaves;
    auto origKindBit = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0xb5fc80);
    auto origSubKind = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0xb5fd20);
    auto origIdMask = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0xb5fd30);

    std::vector<uint32_t> values = {
        0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0x7f, 0x80, 0x7fffffff, 0x80000000, 0xfffffffe, 0xffffffff,
    };
    std::mt19937 rng(0xb5fc80);
    for (int i = 0; i < 200; ++i) values.push_back(rng());

    for (const uint32_t v : values) {
        ++ctx.cases;
        const uint32_t a1 = origKindBit(v), b1 = nTSCASCore::PartKindBit(v);
        if (a1 != b1) ctx.Fail("PartKindBit(%#x): orig %#x, ours %#x", v, a1, b1);

        const uint32_t a2 = origSubKind(v), b2 = nTSCASCore::PartSubKindCode(v);
        if (a2 != b2) ctx.Fail("PartSubKindCode(%#x): orig %#x, ours %#x", v, a2, b2);

        const uint32_t a3 = origIdMask(v), b3 = nTSCASCore::PartIdCategoryMask(v);
        if (a3 != b3) ctx.Fail("PartIdCategoryMask(%#x): orig %#x, ours %#x", v, a3, b3);
    }
}

DIFF_TEST(cTSCASBodyPartSystem_HasVertexIdElement, 0xcec420)
{
    using namespace bpt_normals_leaves;
    InitFakes();
    auto orig = ctx.Original<uint32_t(__cdecl *)(void *)>(0xcec420);
    shape::StandIn standIn(0xaeda40, &nGZSceneGraph::FindLinkedElement, &FakeFindLinkedElement);

    auto runCase = [&](const char *label, bool isNull, const std::vector<LinkageData> &links, bool vary) {
        gGeo = {};
        gGeo.linkages = links;
        gGeo.varyLinkageCount = vary;
        gPool.clear();
        FObj *c = isNull ? nullptr : NewObj(gContainerVt);

        gEvents.clear();
        gGeo.linkageCountReads = 0;
        const uint8_t ra = static_cast<uint8_t>(orig(c) & 0xffu);
        const std::vector<Event> ea = gEvents;

        gEvents.clear();
        gGeo.linkageCountReads = 0;
        const uint8_t rb = nTSCASCore::HasVertexIdElement(
                               reinterpret_cast<nGZSceneGraph::cIGeometryDataContainer *>(c))
                               ? 1
                               : 0;
        const std::vector<Event> eb = gEvents;

        ++ctx.cases;
        if (ra != rb) ctx.Fail("HasVertexIdElement(%s): orig %u, ours %u", label, ra, rb);
        if (ea != eb) ctx.Fail("HasVertexIdElement(%s): call log differs (%zu vs %zu)", label, ea.size(), eb.size());
    };

    runCase("null", true, {}, false);
    runCase("empty", false, {}, false);
    runCase("one_missing", false, {{-1}}, false);
    runCase("one_present", false, {{3}}, false);
    runCase("first_of_many", false, {{0}, {-1}, {-1}}, false);
    runCase("last_of_many", false, {{-1}, {-1}, {7}}, false);
    runCase("many_missing", false, {{-1}, {-1}, {-1}}, false);
    runCase("vary_count", false, {{-1}, {-1}, {5}}, true);

    std::mt19937 rng(0xcec420);
    for (int i = 0; i < 200; ++i) {
        std::vector<LinkageData> links(rng() % 6);
        for (auto &l : links) l.vidElem = (rng() % 4 == 0) ? static_cast<int32_t>(rng() % 10) : -1;
        runCase("rand", rng() % 16 == 0, links, rng() % 5 == 0);
    }
}

DIFF_TEST(cTSCASBodyPartSystem_GetOrCreateRegionMaskMap, 0xcf2fd0)
{
    using namespace bpt_normals_leaves;
    RecordingAllocator alloc(ctx);
    auto orig = ctx.Original<RegionMaskMap *(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t)>(0xcf2fd0);

    struct Query {
        uint32_t kind, key, id, partId;
    };

    auto runSeq = [&](const char *label, const std::vector<Query> &queries) {
        uint8_t objA[0x168]{};
        uint8_t objB[0x168]{};
        RegionMaskTable treeA, treeB;
        RegionMaskTable *pA = &treeA;
        RegionMaskTable *pB = &treeB;
        std::memcpy(objA + offsetof(cTSCASBodyPartSystem, mRegionMasks), &pA, 4);
        std::memcpy(objB + offsetof(cTSCASBodyPartSystem, mRegionMasks), &pB, 4);

        auto *sysB = reinterpret_cast<cTSCASBodyPartSystem *>(objB);
        for (size_t i = 0; i < queries.size(); ++i) {
            const Query &q = queries[i];

            RecordingAllocator::Reset();
            long long heapBlocksA = 0;
            size_t heapAllocsA = 0;
            RegionMaskMap *rA = nullptr;
            {
                difftest::AllocationCounter ac;
                rA = orig(objA, q.kind, q.key, q.id, q.partId);
                ac.Stop();
                heapBlocksA = ac.Blocks();
                heapAllocsA = ac.Allocations();
            }
            const auto allocA = RecordingAllocator::events;
            const auto liveA = RecordingAllocator::liveBlocks;
            const auto dumpA = DumpRegionTable(pA);

            RecordingAllocator::Reset();
            long long heapBlocksB = 0;
            size_t heapAllocsB = 0;
            RegionMaskMap *rB = nullptr;
            {
                difftest::AllocationCounter ac;
                rB = sysB->GetOrCreateRegionMaskMap(q.kind, q.key, q.id, q.partId);
                ac.Stop();
                heapBlocksB = ac.Blocks();
                heapAllocsB = ac.Allocations();
            }
            const auto allocB = RecordingAllocator::events;
            const auto liveB = RecordingAllocator::liveBlocks;
            const auto dumpB = DumpRegionTable(pB);

            ++ctx.cases;
            if ((rA == nullptr) != (rB == nullptr)) {
                ctx.Fail("GetOrCreateRegionMaskMap(%s[%zu]): null mismatch", label, i);
            }
            if (rA != nullptr && rB != nullptr && rA->size() != rB->size()) {
                ctx.Fail("GetOrCreateRegionMaskMap(%s[%zu]): returned map size %zu vs %zu", label, i, rA->size(), rB->size());
            }
            if (dumpA != dumpB) ctx.Fail("GetOrCreateRegionMaskMap(%s[%zu]): tree dump differs", label, i);
            if (allocA != allocB || liveA != liveB) {
                ctx.Fail("GetOrCreateRegionMaskMap(%s[%zu]): allocator service events differ (%zu/%lld vs %zu/%lld)",
                         label, i, allocA.size(), static_cast<long long>(liveA), allocB.size(),
                         static_cast<long long>(liveB));
            }
            if (heapBlocksA != heapBlocksB || heapAllocsA != heapAllocsB) {
                ctx.Fail("GetOrCreateRegionMaskMap(%s[%zu]): CRT heap blocks/allocs differ (%lld/%zu vs %lld/%zu)",
                         label, i, heapBlocksA, heapAllocsA, heapBlocksB, heapAllocsB);
            }
        }
        // Confirm returned pointers actually belong to the tree and survive repeated lookup.
        for (const Query &q : queries) {
            RegionMaskMap *first = sysB->GetOrCreateRegionMaskMap(q.kind, q.key, q.id, q.partId);
            RegionMaskMap *second = sysB->GetOrCreateRegionMaskMap(q.kind, q.key, q.id, q.partId);
            if (first != second) ctx.Fail("GetOrCreateRegionMaskMap(%s): lookup not stable", label);
        }
    };

    // Edge cases covering kind 7->3 alias, 0x7f mask on kind (0x87 != 7), id==0 vs nonzero (including 0x100!),
    // key & 1 masking, outer hit + inner miss, outer hit + inner hit, signed vs unsigned partId ordering.
    runSeq("edge", {
                       {3, 0, 0, 10},
                       {7, 0, 0, 10},         // aliases kind 3
                       {3, 2, 0, 10},         // key&1 == 0 -> hit
                       {3, 1, 0, 10},         // key&1 == 1 -> outer miss
                       {3, 3, 0, 10},         // key&1 == 1 -> hit
                       {3, 1, 0, 20},         // outer hit, inner miss
                       {0x83, 0, 0, 10},      // kind&0x7f == 3 -> hit
                       {0x87, 0, 0, 10},      // 0x87 != 7 before mask -> kind&0x7f == 7 -> outer miss
                       {3, 1, 1, 0},          // id != 0 -> key masked to 0
                       {3, 0, 1, 0},          // same outer key as above -> hit
                       {3, 1, 0x100, 5},      // id != 0 (0x100), id&0xff == 0 -> effective key MUST be 0!
                       {3, 0, 0, 5},          // same outer key as above -> hit
                       {3, 1, 0, 0xffffffff}, // unsigned max partId
                       {3, 1, 0, 0x80000000}, // high-bit partId
                       {0xff, 0xffffffff, 0xff, 1},
                       {0x7f, 0xffffffff, 0x1ff, 2},
                   });

    std::mt19937 rng(0xcf2fd0);
    for (int trial = 0; trial < 40; ++trial) {
        std::vector<Query> qs;
        const size_t n = 1 + rng() % 20;
        for (size_t k = 0; k < n; ++k) {
            qs.push_back({
                (rng() % 5 == 0) ? rng() : (rng() % 10),
                rng(),
                (rng() % 3 == 0) ? 0u : ((rng() % 4 == 0) ? 0x100u : (rng() % 6)),
                (rng() % 5 == 0) ? (0x80000000u | rng()) : (rng() % 8),
            });
        }
        runSeq("rand", qs);
    }
}

DIFF_TEST(cTSCASBodyPartSystem_FillRegionMaskWeightsByUv, 0xce89b0)
{
    using namespace bpt_normals_leaves;
    InitFakes();
    RecordingAllocator alloc(ctx);
    auto orig = ctx.Original<uint32_t(__stdcall *)(void *, const void *, void *)>(0xce89b0);
    shape::StandIn standIn(0xaeda40, &nGZSceneGraph::FindLinkedElement, &FakeFindLinkedElement);

    auto runUvCase = [&](const char *label, bool nullContainer, const GeoCase &geo, const MeshInstance &meshSpec,
                         const uint8_t *initBytes, const std::vector<float> &initWeights) {
        MeshInstance mA = meshSpec;
        MeshInstance mB = meshSpec;
        mA.Bind();
        mB.Bind();
        RawRegionEntry eA, eB;
        eA.Init(initBytes, initWeights);
        eB.Init(initBytes, initWeights);

        gGeo = geo;
        gGeo.groupCountReads = 0;
        gPool.clear();
        FObj *cA = nullContainer ? nullptr : NewObj(gContainerVt);
        gEvents.clear();
        RecordingAllocator::Reset();
        long long heapBlocksA = 0;
        uint8_t rA = 0;
        {
            difftest::AllocationCounter ac;
            rA = static_cast<uint8_t>(orig(eA.Ptr(), mA.Entry(), cA) & 0xffu);
            ac.Stop();
            heapBlocksA = ac.Blocks();
        }
        const auto evA = gEvents;
        const auto allocA = RecordingAllocator::events;

        gGeo = geo;
        gGeo.groupCountReads = 0;
        gPool.clear();
        FObj *cB = nullContainer ? nullptr : NewObj(gContainerVt);
        gEvents.clear();
        RecordingAllocator::Reset();
        long long heapBlocksB = 0;
        uint8_t rB = 0;
        {
            difftest::AllocationCounter ac;
            rB = nTSCASCore::FillRegionMaskWeightsByUv(
                     eB.Ptr(), mB.Entry(), reinterpret_cast<nGZSceneGraph::cIGeometryDataContainer *>(cB))
                     ? 1
                     : 0;
            ac.Stop();
            heapBlocksB = ac.Blocks();
        }
        const auto evB = gEvents;
        const auto allocB = RecordingAllocator::events;

        ++ctx.cases;
        if (rA != rB) ctx.Fail("FillByUv(%s): result orig %u, ours %u", label, rA, rB);
        if (evA != evB) ctx.Fail("FillByUv(%s): event log differs (%zu vs %zu)", label, evA.size(), evB.size());
        if (allocA != allocB || heapBlocksA != heapBlocksB) {
            ctx.Fail("FillByUv(%s): alloc differs (%zu/%lld vs %zu/%lld)", label, allocA.size(), heapBlocksA,
                     allocB.size(), heapBlocksB);
        }
        if (eA.NonWeightBytes() != eB.NonWeightBytes()) ctx.Fail("FillByUv(%s): entry bytes differ", label);
        CheckWeightsEqual(ctx, label, eA.weights, eB.weights);
    };

    uint8_t zeroEntry[0x50];
    std::memset(zeroEntry, 0x5a, sizeof(zeroEntry));

    // Null container, empty groups, missing elements, alpha 0 vs 1, UV exact / 0.00005 / 0.0001 boundary / NaN.
    runUvCase("null", true, {}, {}, zeroEntry, {});
    runUvCase("empty_groups", false, {}, {}, zeroEntry, {});

    {
        GeoCase geo;
        GroupData g;
        g.indexCount = 0;
        g.linkIndex = 0;
        g.uvElem = 1;
        g.maskElem = 2;
        geo.groups.push_back(g);
        runUvCase("zero_index_count", false, geo, {}, zeroEntry, {});
    }
    {
        GeoCase geo;
        GroupData g;
        g.indexCount = 3;
        g.linkIndex = 0;
        g.uvElem = -1;
        g.maskElem = 2;
        geo.groups.push_back(g);
        GroupData g2;
        g2.indexCount = 3;
        g2.linkIndex = 1;
        g2.uvElem = 1;
        g2.maskElem = -1;
        geo.groups.push_back(g2);
        runUvCase("missing_elements", false, geo, {}, zeroEntry, {});
    }
    {
        GeoCase geo;
        GroupData g;
        g.indexCount = 5;
        g.linkIndex = 10;
        g.uvElem = 1;
        g.maskElem = 2;
        g.uvSetFmt = 1;
        g.maskSetFmt = 2;
        g.vertexRefs = {0, 1, 2, 3, 4};
        g.uvData = {{0.25f, 0.5f}, {0.75f, 0.1f}, {0.0f, 0.0f}, {0.5f, 0.5f}, {0.1f, 0.9f}};
        g.maskData = {0x00ffffffu, 0x01000000u, 0x80123456u, 0xfe000000u, 0xff000000u};
        geo.groups.push_back(g);
        MeshInstance m;
        MeshGroupSpec gs;
        gs.vertices.resize(6);
        gs.vertices[0].mUv[0] = 0.25f;
        gs.vertices[0].mUv[1] = 0.5f; // alpha 0 -> must NOT write
        gs.vertices[1].mUv[0] = 0.75f + 0.00005f;
        gs.vertices[1].mUv[1] = 0.1f - 0.00005f; // matches (alpha 1)
        gs.vertices[2].mUv[0] = 0.0f + 0.0001f;
        gs.vertices[2].mUv[1] = 0.0f; // boundary (skips)
        gs.vertices[3].mUv[0] = 0.5f;
        gs.vertices[3].mUv[1] = 0.5f; // alpha 254 -> matches
        gs.vertices[4].mUv[0] = 0.1f;
        gs.vertices[4].mUv[1] = 0.9f + 0.00015f; // V misses
        gs.vertices[5].mUv[0] = MakeFloatFromBits(0x7fc00000u);
        gs.vertices[5].mUv[1] = 0.9f; // NaN -> skips
        m.groups.push_back(gs);
        m.Bind();
        runUvCase("boundaries", false, geo, m, zeroEntry, {-1.0f, -2.0f, -3.0f, -4.0f, -5.0f, -6.0f});
    }

    std::mt19937 rng(0xce89b0);
    const std::vector<std::array<float, 2>> uvPool = {{0.0f, 0.0f}, {0.25f, 0.5f}, {0.5f, 0.75f}, {1.0f, 1.0f},
                                                      {-0.5f, 0.25f}};
    for (int trial = 0; trial < 200; ++trial) {
        GeoCase geo;
        geo.varyGroupCount = (rng() % 6 == 0);
        const size_t gc = rng() % 4;
        for (size_t gi = 0; gi < gc; ++gi) {
            GroupData g;
            g.indexCount = (rng() % 5 == 0) ? 0u : (1u + rng() % 5);
            g.linkIndex = static_cast<uint32_t>(gi * 3 + 1);
            g.uvElem = (rng() % 5 == 0) ? -1 : static_cast<int32_t>(gi * 10 + 1);
            g.maskElem = (rng() % 5 == 0) ? -1 : static_cast<int32_t>(gi * 10 + 2);
            g.uvSetFmt = 1;
            g.maskSetFmt = 2;
            const size_t refCount = rng() % 6;
            for (size_t r = 0; r < refCount; ++r) g.vertexRefs.push_back(static_cast<uint16_t>(rng() % 8));
            const size_t dataLen = 1 + rng() % 5;
            for (size_t d = 0; d < dataLen; ++d) {
                g.uvData.push_back(uvPool[rng() % uvPool.size()]);
                const uint32_t alpha = (rng() % 4 == 0) ? 0u : ((rng() % 4 == 0) ? 1u : (rng() & 0xffu));
                g.maskData.push_back((alpha << 24) | (rng() & 0xffffffu));
            }
            g.uvMul = 1 + rng() % 3;
            g.uvAdd = rng() % 3;
            g.maskMul = 1 + rng() % 3;
            g.maskAdd = rng() % 3;
            geo.groups.push_back(std::move(g));
        }
        MeshInstance m;
        BuildRandomMesh(rng, m, uvPool, {}, true);
        uint8_t initBytes[0x50];
        for (auto &b : initBytes) b = static_cast<uint8_t>(rng() & 0xff);
        std::vector<float> initWeights(m.TotalVertices());
        for (auto &w : initWeights) w = static_cast<float>(static_cast<int>(rng() % 20) - 10) * 0.25f;
        runUvCase("rand", rng() % 25 == 0, geo, m, initBytes, initWeights);
    }
}

DIFF_TEST(cTSCASBodyPartSystem_FillRegionMaskWeightsByVertexId, 0xce8d90)
{
    using namespace bpt_normals_leaves;
    InitFakes();
    RecordingAllocator alloc(ctx);
    auto orig = ctx.Original<uint32_t(__stdcall *)(void *, const void *, void *)>(0xce8d90);
    shape::StandIn standIn(0xaeda40, &nGZSceneGraph::FindLinkedElement, &FakeFindLinkedElement);

    auto runVidCase = [&](const char *label, bool nullContainer, const GeoCase &geo, const MeshInstance &meshSpec,
                          const uint8_t *initBytes, const std::vector<float> &initWeights) {
        MeshInstance mA = meshSpec;
        MeshInstance mB = meshSpec;
        mA.Bind();
        mB.Bind();
        RawRegionEntry eA, eB;
        eA.Init(initBytes, initWeights);
        eB.Init(initBytes, initWeights);

        gGeo = geo;
        gGeo.groupCountReads = 0;
        gPool.clear();
        gEvents.clear();
        RecordingAllocator::Reset();
        FObj *cA = nullContainer ? nullptr : NewObj(gContainerVt);
        long long heapBlocksA = 0;
        size_t heapAllocsA = 0;
        uint8_t rA = 0;
        {
            difftest::AllocationCounter ac;
            rA = static_cast<uint8_t>(orig(eA.Ptr(), mA.Entry(), cA) & 0xffu);
            ac.Stop();
            heapBlocksA = ac.Blocks();
            heapAllocsA = ac.Allocations();
        }
        const auto evA = gEvents;
        const auto allocA = RecordingAllocator::events;
        const auto liveA = RecordingAllocator::liveBlocks;

        gGeo = geo;
        gGeo.groupCountReads = 0;
        gPool.clear();
        gEvents.clear();
        RecordingAllocator::Reset();
        FObj *cB = nullContainer ? nullptr : NewObj(gContainerVt);
        long long heapBlocksB = 0;
        size_t heapAllocsB = 0;
        uint8_t rB = 0;
        {
            difftest::AllocationCounter ac;
            rB = nTSCASCore::FillRegionMaskWeightsByVertexId(
                     eB.Ptr(), mB.Entry(), reinterpret_cast<nGZSceneGraph::cIGeometryDataContainer *>(cB))
                     ? 1
                     : 0;
            ac.Stop();
            heapBlocksB = ac.Blocks();
            heapAllocsB = ac.Allocations();
        }
        const auto evB = gEvents;
        const auto allocB = RecordingAllocator::events;
        const auto liveB = RecordingAllocator::liveBlocks;

        ++ctx.cases;
        if (rA != rB) ctx.Fail("FillByVid(%s): result orig %u, ours %u", label, rA, rB);
        if (evA != evB) ctx.Fail("FillByVid(%s): event log differs (%zu vs %zu)", label, evA.size(), evB.size());
        if (allocA != allocB || liveA != liveB) {
            ctx.Fail("FillByVid(%s): allocator service events differ (%zu/%lld vs %zu/%lld)", label, allocA.size(),
                     static_cast<long long>(liveA), allocB.size(), static_cast<long long>(liveB));
        }
        if (heapBlocksA != heapBlocksB || heapAllocsA != heapAllocsB) {
            ctx.Fail("FillByVid(%s): CRT heap blocks/allocs differ (%lld/%zu vs %lld/%zu)", label, heapBlocksA,
                     heapAllocsA, heapBlocksB, heapAllocsB);
        }
        if (eA.NonWeightBytes() != eB.NonWeightBytes()) {
            ctx.Fail("FillByVid(%s): entry bytes differ", label);
        }
        CheckWeightsEqual(ctx, label, eA.weights, eB.weights);
    };

    uint8_t initEntry[0x50];
    std::memset(initEntry, 0xaa, sizeof(initEntry));

    runVidCase("null", true, {}, {}, initEntry, {});
    runVidCase("empty_groups", false, {}, {}, initEntry, {});

    {
        // Tests totalIndices counting: missing pos -> NOT added; present pos + missing vid/mask -> IS added.
        GeoCase geo;
        GroupData g0;
        g0.indexCount = 5;
        g0.linkIndex = 0;
        g0.posElem = -1;
        g0.maskElem = 1;
        g0.vidElem = 2;
        geo.groups.push_back(g0);
        GroupData g1;
        g1.indexCount = 7;
        g1.linkIndex = 1;
        g1.posElem = 3;
        g1.maskElem = -1;
        g1.vidElem = 4;
        geo.groups.push_back(g1);
        GroupData g2;
        g2.indexCount = 11;
        g2.linkIndex = 2;
        g2.posElem = 5;
        g2.maskElem = 6;
        g2.vidElem = -1;
        geo.groups.push_back(g2);
        runVidCase("element_gating_totals", false, geo, {}, initEntry, {});
    }
    {
        // Tests duplicate vertex ids (vector growth), vid 0 skipped, unmatched nonzero vid still reads mask, alpha 0 skipped.
        GeoCase geo;
        GroupData g;
        g.indexCount = 6;
        g.linkIndex = 4;
        g.posElem = 1;
        g.maskElem = 2;
        g.vidElem = 3;
        g.posSetFmt = 0;
        g.maskSetFmt = 2;
        g.vertexRefs = {0, 1, 2, 3};
        g.vidData = {0, 100, 999, 100};
        g.maskData = {0xff000000u, 0x00ffffffu, 0x80000000u, 0x01000000u};
        geo.groups.push_back(g);

        MeshInstance m;
        MeshGroupSpec gs0, gs1;
        gs0.vertices.resize(3);
        gs0.vertices[0].mVertexId = 0;
        gs0.vertices[1].mVertexId = 100;
        gs0.vertices[2].mVertexId = 100;
        gs1.vertices.resize(2);
        gs1.vertices[0].mVertexId = 200;
        gs1.vertices[1].mVertexId = 100;
        m.groups.push_back(gs0);
        m.groups.push_back(gs1);
        m.Bind();
        runVidCase("dup_vids_and_alpha", false, geo, m, initEntry, {-1.0f, -2.0f, -3.0f, -4.0f, -5.0f});
    }

    std::mt19937 rng(0xce8d90);
    const std::vector<uint32_t> vidPool = {0, 1, 2, 3, 4, 5, 10, 42, 0xffffffffu};
    for (int trial = 0; trial < 200; ++trial) {
        GeoCase geo;
        geo.varyGroupCount = (rng() % 6 == 0);
        const size_t gc = rng() % 4;
        for (size_t gi = 0; gi < gc; ++gi) {
            GroupData g;
            g.indexCount = (rng() % 5 == 0) ? 0u : (1u + rng() % 8);
            g.linkIndex = static_cast<uint32_t>(gi * 2 + 1);
            g.posElem = (rng() % 5 == 0) ? -1 : static_cast<int32_t>(gi * 10 + 1);
            g.maskElem = (rng() % 5 == 0) ? -1 : static_cast<int32_t>(gi * 10 + 2);
            g.vidElem = (rng() % 5 == 0) ? -1 : static_cast<int32_t>(gi * 10 + 3);
            g.posSetFmt = 0;
            g.maskSetFmt = 2;
            const size_t refCount = rng() % 6;
            for (size_t r = 0; r < refCount; ++r) g.vertexRefs.push_back(static_cast<uint16_t>(rng() % 8));
            const size_t dataLen = 1 + rng() % 6;
            for (size_t d = 0; d < dataLen; ++d) {
                g.vidData.push_back(vidPool[rng() % vidPool.size()]);
                const uint32_t alpha = (rng() % 4 == 0) ? 0u : ((rng() % 4 == 0) ? 1u : (rng() & 0xffu));
                g.maskData.push_back((alpha << 24) | (rng() & 0xffffffu));
            }
            g.posMul = 1 + rng() % 3;
            g.posAdd = rng() % 3;
            g.maskMul = 1 + rng() % 3;
            g.maskAdd = rng() % 3;
            geo.groups.push_back(std::move(g));
        }
        MeshInstance m;
        BuildRandomMesh(rng, m, {}, vidPool, false);
        uint8_t initBytes[0x50];
        for (auto &b : initBytes) b = static_cast<uint8_t>(rng() & 0xff);
        std::vector<float> initWeights(m.TotalVertices());
        for (auto &w : initWeights) w = static_cast<float>(static_cast<int>(rng() % 20) - 10) * 0.25f;
        runVidCase("rand", rng() % 25 == 0, geo, m, initBytes, initWeights);
    }
}
