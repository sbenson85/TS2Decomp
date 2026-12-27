#include "cas_body_part_system_tables.h"

#include "cas/cTSCASBodyPartSystemMesh.h"

namespace bpt {

namespace {

using namespace nTSCASCore;

uint32_t __fastcall FakeAddRef(CountedFake *self, void *) { return static_cast<uint32_t>(++self->mCount); }
uint32_t __fastcall FakeRelease(CountedFake *self, void *) { return static_cast<uint32_t>(--self->mCount); }
const void *const kFakeVTable[] = {nullptr, reinterpret_cast<const void *>(&FakeAddRef), reinterpret_cast<const void *>(&FakeRelease)};

// ---- the pool ----

const char *const kTexts[] = {"alpha", "ALPHA", "beta", "", "a_rather_long_name_over_fifteen", "fifteen_chars_ab", "0123456789abcde"};
const char *PickText(std::mt19937 &rng) { return kTexts[rng() % std::size(kTexts)]; }
int Few(std::mt19937 &rng) { return static_cast<int>(rng() % 4); }
float PickFloat(std::mt19937 &rng) { return static_cast<float>(static_cast<int>(rng() % 2001) - 1000) / 64.0f; }
uint32_t PickLevel(std::mt19937 &rng) { return rng() % 3; }

// A part as the tables key it: kinds, keys and ids the lists below name too.
uint32_t PickPart(std::mt19937 &rng)
{
    const uint32_t id = rng() % 5, kind = 2 + rng() % 3, key = rng() % 2;
    return ((id << 7) | kind) << 1 | key;
}

void Fill(cRZString &text, std::mt19937 &rng) { text.mString = PickText(rng); }

void Fill(BoneAdjustVector &bones, std::mt19937 &rng)
{
    bones.resize(rng() % 3);
    for (BoneAdjust &bone : bones) {
        Fill(bone.mBoneName, rng);
        for (float &x : bone.mTranslation) x = PickFloat(rng);
        for (float &x : bone.mRotation) x = PickFloat(rng);
    }
}

void Fill(PartPointVector &points, std::mt19937 &rng)
{
    points.resize(rng() % 4);
    for (PartPoint &p : points) for (float &x : p.mXyz) x = PickFloat(rng);
}

void Fill(RegionMaskEntry &mask, std::mt19937 &rng)
{
    Fill(mask.mRegion, rng);
    mask.mPartId = rng();
    for (int n = Few(rng); n > 0; --n) mask.mWeights.push_back(PickFloat(rng));
}

// ---- the state ----

struct Digest {
    uint64_t h = 1469598103934665603ull;
    void Bytes(const void *p, size_t n)
    {
        const uint8_t *b = static_cast<const uint8_t *>(p);
        for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ull;
    }
    void Word(uint64_t x) { Bytes(&x, sizeof(x)); }
    void Text(const std::string &s)
    {
        Word(s.size());
        Bytes(s.data(), s.size());
    }

    void Of(uint32_t x) { Word(x); }
    void Of(int32_t x) { Word(static_cast<uint32_t>(x)); }
    void Of(float x) { Bytes(&x, sizeof(x)); }
    void Of(const std::string &s) { Text(s); }
    void Of(const cRZString &s) { Text(s.mString); }
    template <bool V> void Of(const BasicCasName<V> &s) { Text(s.mText.mString); }
    void Of(const CountedFake *fake) { Word(fake ? fake->mId : 0xffffffffu); }
    template <typename T> void Of(const cRZAutoRefCount<T> &ref) { Of(reinterpret_cast<const CountedFake *>(ref.Get())); }
    void Of(const cGZPersistResourceKey &key) { Bytes(&key, sizeof(key)); }
    void Of(const LockedObjectKey &key) { Bytes(&key, sizeof(key)); }
    void Of(const PartPoint &p) { Bytes(&p, sizeof(p)); }
    void Of(const BoneAdjust &bone)
    {
        Of(bone.mBoneName);
        Bytes(bone.mTranslation, sizeof(bone.mTranslation) + sizeof(bone.mRotation));
    }
    void Of(const BodyPartEntryVector &stack)
    {
        const std::vector<uint8_t> bytes = Snapshot(&stack);
        Bytes(bytes.data(), bytes.size());
    }
    void Of(const BodyPartSnapshot &s)
    {
        Of(s.mAgeMask);
        Bytes(s.mBlocks, sizeof(s.mBlocks));
        Of(s.mStack);
        Bytes(s.mKeys, sizeof(s.mKeys));
        Of(s.mCoatFlags);
    }
    void Of(const SurfaceRecord &r)
    {
        for (const std::string &s : r.mText) Of(s);
    }
    void Of(const SubsetMaterial &m) { Of(m.mSubset), Of(m.mMaterial); }
    void Of(const PartShape &s) { Of(s.mMaterials), Of(s.mShape); }
    void Of(const PartMeshVertex &v) { Bytes(v.mPosition, sizeof(v.mPosition)); }
    void Of(const PartMeshEntry &m)
    {
        Of(m.mGroups), Of(m.mBones), Of(m.mGroupNames), Of(m.mLinks);
        Of(m.mStackIndex);
    }
    void Of(const RegionMaskEntry &m) { Of(m.mRegion), Of(m.mPartId), Of(m.mWeights); }
    void Of(const PartMaterialUser &u) { Of(u.mKind), Of(u.mSubset); }
    void Of(const PartMaterial &m) { Of(m.mName), Of(m.mUsers), Of(m.mShapeMaterial); }
    void Of(const Archetype &a) { Of(a.mName), Of(a.mPoints), Of(a.mBones); }
    void Of(const PartModifier &m)
    {
        Of(m.mName);
        for (uint32_t side = 0; side < PartModifier::kSides; ++side) Of(m.mOffsets[side]), Of(m.mBones[side]);
    }
    template <typename A, typename B> void Of(const std::pair<A, B> &p) { Of(p.first), Of(p.second); }
    template <typename T, typename A> void Of(const std::vector<T, A> &v) { Range(v); }
    template <typename T, typename L, typename A> void Of(const std::set<T, L, A> &v) { Range(v); }
    template <typename K, typename T, typename L, typename A> void Of(const std::map<K, T, L, A> &v) { Range(v); }
    template <typename C> void Range(const C &c)
    {
        Word(c.size());
        for (const auto &x : c) Of(x);
    }
};

// The locked objects' map in an order of its own: the class's (LockedObjectKeyLess) is the image's still, and emptying the map
// does not ask for it.
struct BytesLess {
    bool operator()(const LockedObjectKey &a, const LockedObjectKey &b) const { return std::memcmp(&a, &b, sizeof(a)) < 0; }
};
using AnyOrderMap = std::map<LockedObjectKey, cRZAutoRefCount<cTSCASLockedObjectData>, BytesLess>;
static_assert(sizeof(AnyOrderMap) == sizeof(cTSCASLockedObjectManager::Map));

// The members the fixture takes over: the iface's bytes [first, last).
struct Span {
    size_t mFirst, mLast;
};
constexpr Span kSpans[] = {
    {0x04, 0x18}, {0x20, 0x60}, {0x60, 0x84}, {0x98, 0xb8}, {0x130, 0x140},
};
constexpr size_t kFaceBytes = 0x140;

} // namespace

CountedFake *Fakes::New()
{
    mObjects.push_back(std::make_unique<CountedFake>());
    mObjects.back()->mVTable = kFakeVTable;
    mObjects.back()->mId = static_cast<uint32_t>(mObjects.size());
    return mObjects.back().get();
}

// A fake object where a counted reference of any type is kept; null now and then.
template <typename T> static void Hold(cRZAutoRefCount<T> &ref, std::mt19937 &rng, Fakes &fakes)
{
    if (ref.Get() != nullptr || rng() % 5 == 0) return;
    CountedFake *const fake = fakes.New();
    fake->mCount = 1;
    *ref.AsPPVoid() = fake;
}

void Fill(OffsetLimitTable &limits, std::mt19937 &rng)
{
    for (int n = Few(rng); n > 0; --n) {
        limits[PickText(rng)][PickText(rng)][static_cast<int32_t>(PickPart(rng))] = {PickFloat(rng), PickFloat(rng)};
    }
}

void Fill(ResourceMap &resources, std::mt19937 &rng, Fakes &fakes)
{
    for (int n = Few(rng); n > 0; --n) Hold(resources[PickPart(rng)], rng, fakes);
}

void Fill(cTSCASLockedObjectManager &objects, std::mt19937 &rng, Fakes &fakes)
{
    for (int n = Few(rng); n > 0; --n) {
        LockedObjectKey key{};
        key.mAge = rng() % 5;
        Hold(reinterpret_cast<AnyOrderMap &>(objects.mObjects)[key], rng, fakes);
    }
}

void FillContainers(Iface &s, std::mt19937 &rng, Fakes &fakes)
{
    const auto hold = [&](auto &ref) { Hold(ref, rng, fakes); };

    Fill(*s.mOffsetLimits, rng);
    s.mRecords->resize(rng() % 3);
    for (SurfaceRecord &r : *s.mRecords) for (std::string &text : r.mText) text = PickText(rng);
    for (int n = Few(rng); n > 0; --n) {
        hold((*s.mShapes)[static_cast<int32_t>(PickPart(rng))].mShape);
    }
    for (int n = Few(rng) * 2; n > 0; --n) {
        PartMeshEntry &mesh = (*s.mMeshes)[static_cast<int32_t>(PickPart(rng))][PickLevel(rng)];
        if (!mesh.mGroups.empty()) continue;
        mesh.mGroups.resize(1 + rng() % 2);
        for (PartMeshGroup &group : mesh.mGroups) {
            group.resize(rng() % 3);
            for (PartMeshVertex &v : group) for (float &x : v.mPosition) x = PickFloat(rng);
        }
        Fill(mesh.mBones, rng);
        mesh.mGroupNames.resize(mesh.mGroups.size());
        for (cRZString &name : mesh.mGroupNames) Fill(name, rng);
        mesh.mLinks.resize(rng() % 3);
        for (auto &link : mesh.mLinks) hold(link);
        mesh.mStackIndex = static_cast<int32_t>(rng() % 9) - 1;
    }
    for (int n = Few(rng); n > 0; --n) Fill((*s.mRegionMasks)[static_cast<int32_t>(PickPart(rng))][PickLevel(rng)][PickText(rng)], rng);
    for (int n = Few(rng); n > 0; --n) Fill((*s.mActiveRegions)[PickPart(rng)][PickLevel(rng)], rng);
    for (int n = Few(rng); n > 0; --n) s.mFloatNameMap->mFloats[PickText(rng)].assign(rng() % 3, PickFloat(rng));
    for (int n = Few(rng); n > 0; --n) {
        BodyPartSnapshot &snapshot = (*s.mSnapshots)[static_cast<int32_t>(rng() % 6) - 2];
        snapshot.mAgeMask = rng();
        for (auto &block : snapshot.mBlocks) for (uint8_t &b : block) b = static_cast<uint8_t>(rng());
        for (auto &key : snapshot.mKeys) for (uint8_t &b : key) b = static_cast<uint8_t>(rng());
        snapshot.mCoatFlags = rng();
        std::unique_ptr<BodyPartEntryVector> stack(BuildStack(RandomSpecs(rng, 4), static_cast<int>(rng() % 3)));
        snapshot.mStack = *stack;
    }
    for (int n = Few(rng); n > 0; --n) {
        PartMaterial &material = (*s.mMaterials)[static_cast<int32_t>(PickPart(rng))][static_cast<int32_t>(PickLevel(rng))];
        Fill(material.mName, rng);
        for (int k = Few(rng); k > 0; --k) material.mUsers.insert({rng() % 4, 0, 0, cRZString(PickText(rng)), CasGuid{}});
    }

    Fill(s.mResources, rng, fakes);
    for (ArchetypeTable &table : s.mArchetypes) {
        for (int n = Few(rng) * 2; n > 0; --n) {
            const std::string name = PickText(rng);
            Archetype &a = table[SurfaceName(name.data(), name.size())][PickPart(rng)][PickLevel(rng)];
            Fill(a.mName, rng);
            Fill(a.mPoints, rng);
            Fill(a.mBones, rng);
        }
    }
    for (int n = Few(rng) * 2; n > 0; --n) {
        const std::string name = PickText(rng);
        PartModifier &m = s.mModifiers[SurfaceName(name.data(), name.size())][PickPart(rng)][PickLevel(rng)];
        Fill(m.mName, rng);
        for (uint32_t side = 0; side < PartModifier::kSides; ++side) {
            Fill(m.mOffsets[side], rng);
            Fill(m.mBones[side], rng);
        }
    }

    // The lists: some of the pool's kinds, keys and ids.
    auto *const lists = reinterpret_cast<IdVector *>(&s.mListA);
    for (uint32_t kind = 2; kind < 5; ++kind) if (rng() % 3 != 0) lists[0].push_back(kind);
    for (uint32_t key = 0; key < 2; ++key) if (rng() % 3 != 0) lists[1].push_back(key);
    for (uint32_t id = 0; id < 5; ++id) if (rng() % 2 != 0) lists[2].push_back(id);
    Fill(s.mRegion, rng);

    Fill(s.mLockedObjects, rng, fakes);
    if (rng() % 4 != 0) {
        s.mGeometry.mContainers = new PartGeometryCache::Map;
        for (int n = Few(rng); n > 0; --n) {
            hold((*s.mGeometry.mContainers)[cGZPersistResourceKey{rng() % 3, rng() % 2, rng() % 2, rng() % 2}]);
        }
    }
}

Tables::Tables(World &w, const Scenario &sc, uint32_t seed)
    : mFace(w.S()), mSaved(sc.bytes + kIfaceOffset, sc.bytes + kIfaceOffset + kFaceBytes)
{
    Iface &s = *mFace;
    s.mOffsetLimits = new OffsetLimitTable;
    s.mRecords = new std::vector<SurfaceRecord, CasAlloc<SurfaceRecord>>;
    s.mShapes = new PartShapeMap;
    s.mMeshes = new PartMeshTable;
    s.mRegionMasks = new RegionMaskTable;
    s.mActiveRegions = new ActiveRegionTable;
    s.mFloatNameMap = new cFloatNameMap;
    s.mSnapshots = new SnapshotMap;
    s.mMaterials = new PartMaterialTable;
    new (&s.mResources) ResourceMap;
    for (ArchetypeTable &table : s.mArchetypes) new (&table) ArchetypeTable;
    new (&s.mModifiers) PartModifierTable;
    for (int i = 0; i < 3; ++i) new (&reinterpret_cast<IdVector *>(&s.mListA)[i]) IdVector;
    new (&s.mRegion) cRZString;
    new (&s.mLockedObjects) cTSCASLockedObjectManager;
    new (&s.mGeometry) PartGeometryCache;
    std::mt19937 rng(seed);
    FillContainers(s, rng, mFakes);
}

uint64_t Tables::State() const
{
    const Iface &s = *mFace;
    Digest d;
    d.Of(*s.mOffsetLimits);
    d.Range(*s.mRecords);
    d.Of(*s.mShapes);
    d.Of(*s.mMeshes);
    d.Of(*s.mRegionMasks);
    d.Of(*s.mActiveRegions);
    d.Of(s.mFloatNameMap->mFloats);
    d.Range(*s.mSnapshots);
    d.Range(*s.mMaterials);
    d.Of(s.mResources);
    for (const ArchetypeTable &table : s.mArchetypes) d.Of(table);
    d.Of(s.mModifiers);
    for (int i = 0; i < 3; ++i) d.Of(reinterpret_cast<const IdVector *>(&s.mListA)[i]);
    d.Of(s.mRegion);
    d.Of(s.mLockedObjects.mObjects);
    d.Word(s.mGeometry.mContainers != nullptr);
    if (s.mGeometry.mContainers != nullptr) d.Of(*s.mGeometry.mContainers);
    for (const auto &fake : mFakes.mObjects) d.Of(fake->mCount);
    return d.h;
}

Tables::~Tables()
{
    Iface &s = *mFace;
    delete s.mOffsetLimits;
    delete s.mRecords;
    delete s.mShapes;
    delete s.mMeshes;
    delete s.mRegionMasks;
    delete s.mActiveRegions;
    delete s.mFloatNameMap;
    delete s.mSnapshots;
    delete s.mMaterials;
    std::destroy_at(&s.mResources);
    std::destroy(std::begin(s.mArchetypes), std::end(s.mArchetypes));
    std::destroy_at(&s.mModifiers);
    std::destroy_n(reinterpret_cast<IdVector *>(&s.mListA), 3);
    std::destroy_at(&s.mRegion);
    std::destroy_at(&s.mLockedObjects);
    std::destroy_at(&s.mGeometry);
    for (const Span &span : kSpans) {
        std::memcpy(reinterpret_cast<uint8_t *>(&s) + span.mFirst, mSaved.data() + span.mFirst, span.mLast - span.mFirst);
    }
}

namespace {
void *__cdecl ImageNew(size_t size) { return ::operator new(size); }
void __cdecl ImageSizedDelete(void *p, size_t size) { ::operator delete(p, size); }
} // namespace

ImageHeap::ImageHeap(difftest::Context &ctx)
    : mNew(ctx, 0x824632, reinterpret_cast<const void *>(&ImageNew)), mDelete(ctx, 0x824624, reinterpret_cast<const void *>(&ImageSizedDelete))
{
}

} // namespace bpt
