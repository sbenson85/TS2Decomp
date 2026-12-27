// Differential tests for nTSCASCore::cTSCASLockedObjectManager (src/cas/cTSCASLockedObjectManager.cpp) and the locked objects it
// hands out (cTSCASLockedObject, src/cas/cTSCASLockedObject.cpp): its entry point CreateLockedObject 0xcfeee0, the
// lookup 0xd01440 with its map and packages, the accessory cache 0xcfec80, the keys' order 0xcfe660 with that of ids 0xce07f0,
// the key's copy 0xcfdde0, and the object's life (0xcfdbc0, 0xcfe170, 0xcfe6d0). ScopedRange::Assign 0xcdffa0 is here too.
// The world is cas_locked_object_world.h's: what is worn is really worked out, by the image's code or ours.
//
// Narrowings:
// - 0xcfdbc0: mEnabled (+0x8) and mHasMaterials (+0x14) are not compared: the original's stores (0xcfdbe4-0xcfdc27) skip both,
//   ours zeroes them (// DEVIATION(init): in the header); the one caller, 0xcfeee0, sets them (0xcfef77 on).
// - 0xcdffa0: the source always has a cursor: 0xcdffaf calls it unchecked.
#include "cas_locked_object_world.h"

#include "cas/cTSCASBodyPartSystemRanges.h"
#include "cas/cTSSkinBase.h" // GetZeroResourceKey
#include "cas_tree_view.h"

#include <functional>
#include <new>

namespace {

using namespace casdata;
using namespace nTSCASCore;
using lockedfx::EnterLocked;
using lockedfx::LockedWorld;
using lockedfx::Services;

const void *OurObjectTable()
{
    static const uint32_t kFaces[] = {0};
    return shape::Ours<cTSCASLockedObject>(kFaces).face[0];
}
const vtpair::Entry kObjectPairs[] = {{"nTSCASCore::cTSCASLockedObject", cTSCASLockedObject::kVTable, &OurObjectTable}};
REGISTER_VT_PAIRS(kObjectPairs);

// Every field but those the constructor leaves unset when `isFresh`.
void LogObject(const cTSCASLockedObject *object, int side, const LockedWorld *world, bool isFresh = false)
{
    LogVTable(object, 0, side, cTSCASLockedObject::kVTable);
    Ev(object->mRefCount);
    if (!isFresh) {
        Ev(object->mEnabled);
        Ev(object->mHasMaterials);
    }
    Ev(bool(object->mShape));
    Ev(uint32_t(object->mCoatColor));
    LogPoints(object->mPositions);
    LogPoints(object->mNormals);
    Ev(world ? world->NumberOf(object->mData.Get()) : object->mData.Get() != nullptr);
}

// The map in order, with its tree's shape.
void LogManager(const cTSCASLockedObjectManager &manager, const LockedWorld &world)
{
    using Node = TreeView::Node;
    const TreeView &tree = TreeView::Of(manager.mObjects);
    Ev(tree.mSize);
    const std::function<void(const Node *, uint32_t)> walk = [&](const Node *node, uint32_t depth) {
        if (node->mIsNil) return;
        walk(node->mLeft, depth + 1);
        Ev(depth << 1 | node->mColor);
        walk(node->mRight, depth + 1);
    };
    walk(tree.mHead->mParent, 0);
    for (const auto &[key, data] : manager.mObjects) {
        LogWornBy(key);
        Ev(world.NumberOf(data.Get()));
        if (data) Ev(data->mRefCount);
    }
}

// Keys that share fields with each other, so that the map often has one that is, or is ordered like, the one asked for.
LockedObjectKey FewKeys(std::mt19937 &rng)
{
    static constexpr uint32_t kSpecies[] = {1, 2, 8};
    LockedObjectKey key;
    key.mAge = 1u << rng() % 2;
    key.mSpecies = kSpecies[rng() % 3];
    key.mLevelOfDetail = rng() % 2;
    key.mPart = {1, uint32_t(rng() % 2), 0, 0};
    if (rng() % 3 == 0) key.mHairTone.instance = rng() % 3;
    return key;
}

LockedObjectKey KeyWithSmallFields(std::mt19937 &rng)
{
    LockedObjectKey key;
    static constexpr uint32_t kValues[] = {0, 1, 2, 0x7fffffff, 0x80000000, 0xffffffff};
    uint32_t words[sizeof(key) / 4];
    const uint32_t shared = rng();
    for (size_t i = 0; i < std::size(words); ++i) words[i] = rng() % 12 == 0 ? kValues[rng() % std::size(kValues)] : shared % 2;
    std::memcpy(static_cast<void *>(&key), words, sizeof(key));
    return key;
}

} // namespace

// ---- The keys ------------------------------------------------------------------------------------------------------------

DIFF_TEST(CASLockedObjectManager_KeyOrder, 0xcfe660)
{
    const auto isLess = ctx.Original<bool(__thiscall *)(const LockedObjectKey *, const LockedObjectKey *)>(0xcfe660);
    std::mt19937 rng(0xcfe660);
    int less = 0, both = 0;
    const int kPairs = 100000;
    for (int i = 0; i < kPairs; ++i) {
        const LockedObjectKey a = KeyWithSmallFields(rng);
        LockedObjectKey b = a;
        // One or two words apart, or any other key.
        if (rng() % 4 == 0) b = KeyWithSmallFields(rng);
        for (uint32_t n = rng() % 3; n > 0; --n) reinterpret_cast<uint32_t *>(&b)[rng() % (sizeof(b) / 4)] = rng() % 3 ? rng() % 3 : rng();
        ++ctx.cases;
        const bool original = isLess(&a, &b), ours = LockedObjectKeyLess()(a, b);
        less += original;
        both += original && isLess(&b, &a);
        if (original != ours) return ctx.Fail("pair %d: %d, ours %d", i, original, ours);
    }
    if (less < kPairs / 5 || less > kPairs * 4 / 5 || both < kPairs / 50) ctx.Fail("%d less, %d both ways", less, both);
}

DIFF_TEST(CASLockedObjectManager_GuidOrder, 0xce07f0)
{
    const auto isLess = ctx.Original<bool(__thiscall *)(const CasGuid *, const CasGuid *)>(0xce07f0);
    std::mt19937 rng(0xce07f0);
    int less = 0;
    for (int i = 0; i < 40000; ++i) {
        CasGuid a, b;
        for (uint32_t &word : a.mWords) word = rng();
        b = a;
        if (rng() % 8) reinterpret_cast<uint8_t *>(&b)[rng() % sizeof(b)] = uint8_t(rng());
        if (rng() % 2) reinterpret_cast<uint8_t *>(&b)[rng() % sizeof(b)] = uint8_t(rng());
        ++ctx.cases;
        const bool original = isLess(&a, &b);
        less += original;
        if (original != (a < b)) return ctx.Fail("pair %d: %d", i, original);
    }
    if (less < 10000 || less > 30000) ctx.Fail("%d less", less);
}

DIFF_TEST(CASLockedObjectManager_KeyCopy, 0xcfdde0)
{
    const auto copy = ctx.Original<void *(__thiscall *)(void *, const LockedObjectKey *)>(0xcfdde0);
    std::mt19937 rng(0xcfdde0);
    for (int i = 0; i < 100; ++i) {
        LockedObjectKey source;
        FillKey(source, rng);
        alignas(LockedObjectKey) uint8_t blocks[2][sizeof(LockedObjectKey)];
        std::memset(blocks, 0xcd, sizeof(blocks));
        ++ctx.cases;
        if (copy(blocks[0], &source) != blocks[0]) ctx.Fail("the pointer handed back");
        ::new (blocks[1]) LockedObjectKey(source);
        if (std::memcmp(blocks[0], blocks[1], sizeof(blocks[0])) != 0) ctx.Fail("copy %d", i);
    }
}

// ---- The object ----------------------------------------------------------------------------------------------------------

DIFF_TEST(CASLockedObjectManager_ObjectLifetime, 0xcfdbc0)
{
    static const SlotRva kSlots[] = {{0, 0x1b945c}, {1, 0x148fb0}, {2, 0x1b94e9}, {3, 0xcfe6d0}, {4, 0x1b9538}, {5, 0x147a30}};
    CheckSlots(ctx, cTSCASLockedObject::kVTable, kSlots);

    static const partmesh::Table kTable = partmesh::MakeTable({});
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 64; ++seed) {
        Compare(ctx, "locked object", seed, [&](int side) {
            std::mt19937 rng(seed);
            void *const block = ::operator new(sizeof(cTSCASLockedObject));
            std::memset(block, 0xcd, sizeof(cTSCASLockedObject));
            auto *const object = static_cast<cTSCASLockedObject *>(block);
            if (side) ::new (block) cTSCASLockedObject;
            else Ev(ctx.Original<void *(__thiscall *)(void *)>(0xcfdbc0)(block) == block);
            if (side) Ev(1);
            LogObject(object, side, nullptr, true);

            partmesh::Fake mesh;
            mesh.table = kTable.data();
            mesh.refs = 5;
            cTSCASLockedObjectData *const data = Make(ctx, side);
            data->mRefCount = 1 + seed % 2;
            if (rng() % 4) object->mShape = reinterpret_cast<nGZSceneGraph::cIShape *>(&mesh);
            if (rng() % 4) object->mData = data;
            object->mPositions = RandomPoints(rng);
            object->mNormals = RandomPoints(rng);
            switch (seed / 2 % 4) {
            case 0: // the destructor alone
                if (side) object->cTSCASLockedObject::~cTSCASLockedObject();
                else ctx.Original<void(__thiscall *)(void *)>(0xcfe170)(block);
                LogVTable(block, 0, side, cRZUnknown::kVTable);
                ::operator delete(block);
                break;
            case 1:
                Ev(CallSlot<void *>(object, 3, 0u) == block);
                ::operator delete(block);
                break;
            case 2: CallSlot<void *>(object, 3, 1u); break;
            case 3:
                Ev(CallSlot<uint32_t>(object, 1));
                Ev(CallSlot<uint32_t>(object, 1));
                Ev(CallSlot<uint32_t>(object, 2));
                Ev(CallSlot<uint32_t>(object, 2));
                break;
            }
            Ev(uint32_t(mesh.refs));
            Ev(data->mRefCount);
            data->mRefCount = 1;
            CallSlot<uint32_t>(data, 2);
        });
    }
}

// ---- The manager ---------------------------------------------------------------------------------------------------------

DIFF_TEST(CASLockedObjectManager_FindOrBuildData, 0xd01440)
{
    using Find = cTSCASLockedObjectData *(__thiscall *)(void *, const PartMeshEntry *, const LockedObjectKey *, const MeshOverlayVector *);
    const auto original = ctx.Original<Find>(0xd01440);
    Heap heap(ctx);
    const Services services;
    int built = 0, loaded = 0, none = 0;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        Compare(ctx, "FindOrBuildData", seed, [&](int side) {
            LockedWorld world(ctx, side, seed);
            std::mt19937 rng(seed);
            PartMeshEntry part;
            lockedfx::FillPart(part, rng);
            cTSCASLockedObjectManager manager;
            const EnterLocked enter(world);
            for (uint32_t n = 1 + rng() % 8; n > 0; --n) {
                const LockedObjectKey key = FewKeys(rng);
                const MeshOverlayVector worn = world.Worn(rng);
                const size_t before = world.made.size();
                cTSCASLockedObjectData *const data =
                    side ? manager.FindOrBuildData(part, key, worn) : original(&manager, &part, &key, &worn);
                Ev(world.NumberOf(data));
                if (data) LogLocked(data, side);
                LogManager(manager, world);
                if (side) continue;
                none += data == nullptr;
                (data != nullptr && data->mKey.group == 0x11db5861 ? built : loaded) += world.made.size() > before;
            }
            world.LogAll();
        });
    }
    if (built < 500 || loaded < 500 || none < 100) ctx.Fail("%d worked out, %d loaded, %d null", built, loaded, none);
}

DIFF_TEST(CASLockedObjectManager_CreateLockedObject, 0xcfeee0)
{
    using CreateFn = bool(__thiscall *)(void *, const PartMeshEntry *, const LockedObjectKey *, const MeshOverlayVector *, cTSCASLockedObject **);
    const auto original = ctx.Original<CreateFn>(0xcfeee0);
    Heap heap(ctx);
    const Services services;
    int withPoints = 0;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        Compare(ctx, "CreateLockedObject", seed, [&](int side) {
            LockedWorld world(ctx, side, seed);
            std::mt19937 rng(seed);
            PartMeshEntry part;
            lockedfx::FillPart(part, rng);
            cTSCASLockedObjectManager manager;
            const EnterLocked enter(world);
            for (uint32_t n = 1 + rng() % 4; n > 0; --n) {
                LockedObjectKey key = FewKeys(rng);
                if (rng() % 6 == 0) key.mPart = {};
                else if (rng() % 6 == 0) key.mPart = {0, 0, 0, 1}; // not zero for its last word
                const MeshOverlayVector worn = world.Worn(rng);
                const bool wantsObject = rng() % 8 != 0;
                auto *const untouched = reinterpret_cast<cTSCASLockedObject *>(uintptr_t(0xbad0));
                cTSCASLockedObject *object = untouched;
                cTSCASLockedObject **const out = wantsObject ? &object : nullptr;
                Ev(side ? manager.CreateLockedObject(part, key, worn, out)
                        : original(&manager, &part, &key, &worn, out));
                Ev(object == untouched);
                LogManager(manager, world);
                if (object == untouched) continue;
                LogObject(object, side, &world);
                if (!side) withPoints += !object->mPositions.empty();
                Ev(CallSlot<uint32_t>(object, 2));
                LogManager(manager, world);
            }
            world.LogAll();
        });
    }
    if (withPoints < 400) ctx.Fail("only %d objects had points", withPoints);
}

DIFF_TEST(CASLockedObjectManager_OpenAccessoryCache, 0xcfec80)
{
    const auto original = ctx.Original<void(__thiscall *)(void *, cITSPersistDBSegment **)>(0xcfec80);
    Heap heap(ctx);
    const Services services;
    for (uint32_t seed = 0; seed < 100; ++seed) {
        Compare(ctx, "OpenAccessoryCache", seed, [&](int side) {
            LockedWorld world(ctx, side, seed);
            const EnterLocked enter(world);
            auto *const untouched = reinterpret_cast<cITSPersistDBSegment *>(uintptr_t(0xbad0));
            cITSPersistDBSegment *cache = untouched;
            cITSPersistDBSegment **const out = seed % 5 == 0 ? nullptr : &cache;
            if (side) cTSCASLockedObjectManager::OpenAccessoryCache(out);
            else original(nullptr, out);
            Ev(cache == untouched ? 0 : 1 + (static_cast<void *>(cache) == &world.cache));
            world.LogAll();
        });
    }
}

// ---- A range's assignment --------------------------------------------------------------------------------------------------

namespace {

struct Iterator : partmesh::Fake {
    Iterator *copy = nullptr;
};
Iterator *__fastcall CloneOf(Iterator *self, void *)
{
    partmesh::Log({3, self->id});
    return self->copy;
}

} // namespace

DIFF_TEST(CASLockedObjectManager_RangeAssign, 0xcdffa0)
{
    using Range = ScopedRange<uint32_t>;
    const auto assign = ctx.Original<void *(__thiscall *)(Range *, const Range *)>(0xcdffa0);
    static const partmesh::Table kTable = partmesh::MakeTable({{3, partmesh::Slot(CloneOf)}});
    std::mt19937 rng(0xcdffa0);
    for (int i = 0; i < 4000; ++i) {
        const uint32_t seed = rng();
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 own(seed);
            Iterator iterators[4];
            for (Iterator &it : iterators) {
                it.table = kTable.data();
                it.id = uint32_t(&it - iterators);
                it.refs = 10;
                it.copy = own() % 8 == 0 ? nullptr : &iterators[own() % 4];
            }
            using Pointer = nGZSceneGraph::cIGeometryIterator<uint32_t> *;
            const auto pick = [&](bool canBeNull) {
                return canBeNull && own() % 5 == 0 ? nullptr : reinterpret_cast<Pointer>(&iterators[own() % 4]);
            };
            Range ranges[2];
            for (Range &range : ranges) {
                range.mRange.mCurrent = pick(false);
                range.mRange.mBegin = pick(true);
                range.mRange.mEnd = pick(true);
            }
            if (own() % 4 == 0) ranges[0].mRange.mCurrent = nullptr;
            const Range &source = ranges[1];
            Range &target = ranges[own() % 8 == 0 ? 1 : 0]; // sometimes itself
            partmesh::gLog.clear();
            if (side) target.Assign(source);
            else assign(&target, &source);
            logs[side] = partmesh::gLog;
            for (Range &range : ranges) {
                for (Pointer *const slot : {&range.mRange.mCurrent, &range.mRange.mBegin, &range.mRange.mEnd}) {
                    logs[side].push_back(*slot ? reinterpret_cast<const Iterator *>(*slot)->id : ~0u);
                    *slot = nullptr; // not released by the ranges
                }
            }
            for (const Iterator &it : iterators) logs[side].push_back(uint32_t(it.refs));
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) return ctx.Fail("assignment %d (seed %u)", i, seed);
    }
}
