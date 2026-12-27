// Differential tests for a part's mesh and the caches behind it (src/cas/cTSCASBodyPartSystemMesh.cpp, lane 261222h).
//
// Every function runs for real on both sides, callees included: the original's run calls the image's own (the shape map,
// the geometry cache, the part materials, the mesh table), ours calls ours. What both talk to is one world built twice from
// one seed (cas_part_mesh_world.h): the shape, its levels, its subset bindings, the catalog, the persist system's resource
// manager and the material manager are counting fakes, and the geometry is a real cGeometryDataContainer, walked through its
// real iterators. The allocator service is a stand-in that logs every block (cas_logged_allocator.h), so the containers'
// nodes and buffers are compared by size and order, and the containers are always destroyed for real: by the image's erase
// functions on either side's (what the system's destructor still runs), or by our destructors on the image's.
//
// Compared: every field but the bytes neither the original nor ours means anything by: the vertices' and faces' padding
// (the original stores what its stack held), and a vertex's texture coordinates until a group with some has been read (an
// uninitialised local of 0xce4590; DEVIATION(init) in the source). The first bone list
// asked for a translation or a rotation has one, for the same reason (0xcebca0); a later one without keeps the last.
#include "cas_part_mesh_world.h"

#include <memory>
#include <optional>

using namespace partmesh;

// ---- The shapes ---------------------------------------------------------------------------------------------------------

// Lists of up to 7 bindings, their materials known or not, appended to one vector up to six times; without a shape nothing is
// appended or asked for. Our destructor frees the image's vector and ours.
DIFF_TEST(CASPartMesh_AppendSubsetMaterials, 0xb5e330)
{
    const auto original = ctx.Original<void(__cdecl *)(cIShape *, SubsetMaterialVector *)>(0xb5e330);
    LoggedAllocator allocator(ctx);
    Rng rng(0xb5e330);
    size_t longest = 0;
    for (int run = 0; run < 200; ++run) {
        std::optional<SubsetMaterialVector> lists[2] = {SubsetMaterialVector(), SubsetMaterialVector()};
        for (int step = 0; step < 6; ++step) {
            const uint32_t seed = rng();
            const bool none = rng() % 8 == 0;
            Dump dumps[2];
            for (int side = 0; side < 2; ++side) {
                World world(seed);
                cIShape *const shape = none ? nullptr : reinterpret_cast<cIShape *>(&world.shape);
                Run(world, dumps[side],
                    [&] { side == 0 ? original(shape, &*lists[0]) : AppendSubsetMaterials(shape, &*lists[1]); });
                AddMaterials(dumps[side], *lists[side]);
                if (!world.IteratorsReleased()) ctx.Fail("run %d side %d: an iterator is still counted", run, side);
            }
            if (!Same(ctx, "AppendSubsetMaterials", dumps[0], dumps[1])) return;
        }
        longest = (std::max)(longest, lists[0]->size());
        std::vector<int64_t> frees[2];
        long long blocks[2];
        for (int side = 0; side < 2; ++side) {
            LoggedAllocator::log.clear();
            blocks[side] = BlocksOf([&] { lists[side].reset(); });
            frees[side] = LoggedAllocator::log;
        }
        if (frees[0] != frees[1] || blocks[0] != blocks[1]) ctx.Fail("run %d: the vectors' frees differ", run);
    }
    if (longest < 15) ctx.Fail("the longest list had %zu", longest);
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// A shape loaded into an empty PartShape and again into the same one: the old shape is let go before the manager is asked,
// and stays gone when there is none.
DIFF_TEST(CASPartMesh_PartShapeLoad, 0xcf3520)
{
    const auto original = ctx.Original<void(__thiscall *)(PartShape *, const Key *)>(0xcf3520);
    LoggedAllocator allocator(ctx);
    Rng rng(0xcf3520);
    int loaded = 0, missing = 0;
    for (int run = 0; run < 500; ++run) {
        const uint32_t seed = rng();
        const bool secondFound = rng() % 2;
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            World world(seed);
            PartShape shape;
            for (int step = 0; step < 2; ++step) {
                if (step == 1) world.hasShape = secondFound;
                const Key key = {seed, uint32_t(step), 3, 4};
                Run(world, dumps[side], [&] { side == 0 ? original(&shape, &key) : shape.Load(key); });
                dumps[side].Part("shape") = {uint32_t(shape.mShape.Get() == reinterpret_cast<cIShape *>(&world.shape))};
                AddMaterials(dumps[side], shape.mMaterials);
                ++(shape.mShape.Get() ? loaded : missing);
            }
        }
        if (!Same(ctx, "PartShape::Load", dumps[0], dumps[1])) return;
    }
    if (loaded < 100 || missing < 100) ctx.Fail("%d loaded, %d not", loaded, missing);
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// Names in either case, unknown ones and null, over lists with several of one name and with either text missing.
DIFF_TEST(CASPartMesh_PartShapeMaterialOf, 0xcf1bd0)
{
    const auto original = ctx.Original<const char *(__thiscall *)(const PartShape *, const char *)>(0xcf1bd0);
    LoggedAllocator allocator(ctx);
    Rng rng(0xcf1bd0);
    int found = 0, noMaterial = 0;
    for (int run = 0; run < 500; ++run) {
        PartShape shape;
        for (uint32_t n = rng() % 6; n != 0; --n) {
            SubsetMaterial bound;
            if (rng() % 5) bound.mSubset = new cRZString(kSubsets[rng() % std::size(kSubsets)]);
            if (rng() % 4) bound.mMaterial = new cRZString(kSubsets[rng() % std::size(kSubsets)]);
            noMaterial += bound.mSubset.Get() && !bound.mMaterial.Get();
            shape.mMaterials.push_back(bound);
        }
        const char *const none = nullptr;
        for (const char *name : {"face", "FACE", "body", "Body", "tail", "bodyfur", "bodyfu", "", "none", kSubsets[7], none}) {
            const char *const a = original(&shape, name), *const b = shape.MaterialOf(name);
            ++ctx.cases;
            if (a != b) ctx.Fail("MaterialOf(\"%s\"): %s, ours %s", name ? name : "(null)", a ? a : "null", b ? b : "null");
            found += a != nullptr;
        }
    }
    if (found < 100 || noMaterial < 100) ctx.Fail("%d found, %d without a material", found, noMaterial);
}

// Runs of requests on one map: part numbers that fold together (kind 7 as 3, the id's and kind's high bits, the key's low bit,
// the key ignored for an id), the catalog finding none, one or two, and the shape missing (then the next request searches
// again). Both maps go through the image's erase.
DIFF_TEST(CASPartMesh_GetPartShape, 0xcf1670)
{
    const auto original = ctx.Original<PartShape *(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(0xcf1670);
    LoggedAllocator allocator(ctx);
    Rng rng(0xcf1670);
    int searched = 0, known = 0;
    for (int run = 0; run < 150; ++run) {
        const uint32_t seed = rng(), systemSeed = rng();
        World worlds[2] = {World(seed), World(seed)};
        System systems[2] = {System(systemSeed), System(systemSeed)};
        for (int step = 0; step < 12; ++step) {
            const uint32_t kind = Pick(rng, {0, 1, 2, 3, 4, 5, 7, 0x83}), key = rng() % 4;
            const uint32_t id = Pick(rng, {0, 0, 1, 2, 3, 4, 0x101, 0x80});
            const bool hasShape = rng() % 4 != 0;
            const int found = rng() % 3;
            Dump dumps[2];
            for (int side = 0; side < 2; ++side) {
                worlds[side].hasShape = hasShape;
                worlds[side].entriesFound = found;
                cTSCASBodyPartSystem *const system = systems[side].Get();
                PartShapeMap &shapes = systems[side].shapes;
                PartShape *shape = nullptr;
                Run(worlds[side], dumps[side],
                    [&] { shape = side == 0 ? original(system, kind, key, id) : system->GetPartShape(kind, key, id); });
                if (side == 0) ++(gLog.empty() ? known : searched);
                const auto at = std::find_if(shapes.begin(), shapes.end(), [&](auto &entry) { return &entry.second == shape; });
                dumps[side].Part("result") = {at == shapes.end() ? 0xdeadu : uint32_t(at->first)};
                dumps[side].Text("the filter's name", systems[side].filter.mName);
                AddShapes(dumps[side], shapes);
            }
            if (!Same(ctx, "GetPartShape", dumps[0], dumps[1])) return;
        }
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) Run(worlds[side], dumps[side], [&] { systems[side].Destroy(ctx); });
        if (!Same(ctx, "the shapes erased", dumps[0], dumps[1])) return;
        if (worlds[1].shape.refs != 0) ctx.Fail("run %d: %d references left on the shape", run, worlds[1].shape.refs);
    }
    if (searched < 100 || known < 100) ctx.Fail("%d searches, %d known", searched, known);
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// ---- The geometry -------------------------------------------------------------------------------------------------------

namespace {

// The cache's own test has resources by key, one more fake for each load and each clone.
std::deque<Fake> gMade;
bool __fastcall ContainerClone(Fake *self, void *, uint32_t iid, void **out);
Fake *NewContainer(uint32_t id)
{
    static const Table table = MakeTable({{56, Slot(ContainerClone)}});
    const difftest::NotCounted quiet;
    return &gMade.emplace_back(Fake{table.data(), 1, id});
}
bool __fastcall ContainerClone(Fake *self, void *, uint32_t iid, void **out)
{
    Log({0x56, self->id, iid, uint32_t(*out != nullptr)});
    if (self->id % 5 == 0) return false;
    *out = NewContainer(self->id + 1000);
    return true;
}
uint8_t __fastcall KeyedResource(Fake *, void *, const Key &key, uint32_t iid, void **out, uint32_t flags, uint32_t arg)
{
    Log({0x05, iid, uint32_t(*out != nullptr), flags, arg});
    LogKey(key);
    const uint32_t id = key.type * 27 + key.group * 9 + key.instance * 3 + key.resource + 1;
    if (id % 4 == 0) return 0;
    *out = NewContainer(id);
    return 1;
}
uint32_t IdOf(const cIGeometryDataContainer *container)
{
    return container ? reinterpret_cast<const Fake *>(container)->id : 0;
}

} // namespace

// Every key of four words 0-2 in a random order, some asked for again: resources that are not there, that do not clone (asked
// for again each time) and that do (once). The cache starts without its map. The image erases both.
DIFF_TEST(CASPartMesh_PartGeometryCache, 0xd0aa50)
{
    const auto original = ctx.Original<cIGeometryDataContainer *(__thiscall *)(PartGeometryCache *, const Key *)>(0xd0aa50);
    LoggedAllocator allocator(ctx);
    const Table managerTable = MakeTable({{5, Slot(KeyedResource)}});
    Rng rng(0xd0aa50);
    for (int run = 0; run < 25; ++run) {
        std::vector<Key> keys;
        for (uint32_t n = 0; n < 81; ++n) keys.push_back({n / 27, n / 9 % 3, n / 3 % 3, n % 3});
        for (int n = 0; n < 60; ++n) keys.push_back(keys[rng() % 81]);
        std::shuffle(keys.begin(), keys.end(), rng);
        std::vector<Dump> dumps[2];
        for (int side = 0; side < 2; ++side) {
            World world(1);
            world.manager.table = managerTable.data();
            gMade.clear();
            PartGeometryCache cache;
            for (const Key &key : keys) {
                Dump &dump = dumps[side].emplace_back();
                cIGeometryDataContainer *result = nullptr;
                Run(world, dump, [&] { result = side == 0 ? original(&cache, &key) : cache.Get(key); });
                dump.Part("result") = {IdOf(result)};
                AddTree(dump, "cache", *cache.mContainers);
                for (const auto &[held, container] : *cache.mContainers) {
                    dump.Words("key", &held, sizeof(held));
                    dump.Part("container") = {IdOf(container.Get())};
                }
                std::vector<uint32_t> &refs = dump.Part("counts");
                for (const Fake &made : gMade) refs.push_back(uint32_t(made.refs));
            }
            Dump &dump = dumps[side].emplace_back();
            Run(world, dump, [&] {
                ImageErase(ctx, 0xd0a8e0, *cache.mContainers);
                cache.Clear();
            });
            for (const Fake &made : gMade)
                if (made.refs != 0) ctx.Fail("run %d side %d: container %u has %d references left", run, side, made.id, made.refs);
        }
        for (size_t i = 0; i < dumps[0].size(); ++i)
            if (!Same(ctx, "PartGeometryCache::Get", dumps[0][i], dumps[1][i])) return;
    }
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// ---- The meshes ---------------------------------------------------------------------------------------------------------

// The order of a material's users: part numbers of either sign, subsets, and GUIDs that differ in a byte or two.
DIFF_TEST(CASPartMesh_PartMaterialUserOrder, 0xce0860)
{
    const auto original = ctx.Original<bool(__thiscall *)(const PartMaterialUserLess *, const PartMaterialUser *, const PartMaterialUser *)>(0xce0860);
    const PartMaterialUserLess order;
    Rng rng(0xce0860);
    int less = 0, downToGuids = 0;
    for (int i = 0; i < 20000; ++i) {
        PartMaterialUser users[2];
        for (PartMaterialUser &user : users) {
            user.mKind = Pick(rng, {0, 1, 0x80000000, 0xffffffff});
            user.mKey = Pick(rng, {0, 1, 0x7fffffff, 0xffffffff});
            user.mId = Pick(rng, {0, 1, 0x80000000, 0xffffffff});
            user.mSubset.mString = kSubsets[rng() % 3 ? 0 : rng() % std::size(kSubsets)];
            std::memset(&user.mGuid, 0x40, sizeof(user.mGuid));
            reinterpret_cast<uint8_t *>(&user.mGuid)[rng() % sizeof(user.mGuid)] = uint8_t(Pick(rng, {0x3f, 0x40, 0x41, 0xc0}));
        }
        const uint32_t same = rng() % 4; // of the kind, the key and the id
        if (same > 0) users[1].mKind = users[0].mKind;
        if (same > 1) users[1].mKey = users[0].mKey;
        if (same > 2) users[1].mId = users[0].mId;
        const bool a = original(&order, &users[0], &users[1]), b = order(users[0], users[1]);
        ++ctx.cases;
        less += a;
        downToGuids += same == 3 && users[0].mSubset.mString == users[1].mSubset.mString;
        if (a != b) ctx.Fail("case %d: %d, ours %d", i, a, b);
    }
    if (less < 1000 || downToGuids < 500) ctx.Fail("%d less, %d down to the GUIDs", less, downToGuids);
}

// An entry as the image's node constructor (0xcd94d0, the library's _Tree_temp_node with the entry's constructor inlined)
// builds it, against ours: every byte (the service hands out blocks of one filler) but the head of the map at +0x30, whose
// own state is compared. Then both filled alike and destroyed, the image's by ours or ours by the image's: 0xcdf640 runs on
// one side and our destructor on the other, taking turns.
DIFF_TEST(CASPartMesh_PartMeshEntryLife, 0xcdf640)
{
    using MakeNode = void *(__thiscall *)(void *, void *, void *, const void *, const uint32_t *const *, const void *);
    const auto makeNode = ctx.Original<MakeNode>(0xcd94d0);
    const auto destroy = ctx.Original<void(__thiscall *)(PartMeshEntry *)>(0xcdf640);
    using Node = std::_Tree_node<PartMeshLevelMap::value_type, void *>;
    constexpr size_t kEntryAt = 0x14; // in the node
    LoggedAllocator allocator(ctx);
    const Table linkTable = MakeTable({});
    Rng rng(0xcdf640);
    size_t frees = 0;
    for (int run = 0; run < 1000; ++run) {
        const uint32_t seed = rng(), level = rng();
        const uint32_t *const levelAt = &level;
        const uint8_t tag = 0;
        struct {
            void *allocator, *node;
        } holder = {};
        makeNode(&holder, nullptr, &holder, &tag, &levelAt, &tag);
        auto *const block = static_cast<uint8_t *>(LoggedAllocator::Alloc(nullptr, nullptr, sizeof(Node)));
        PartMeshEntry *const entries[2] = {
            reinterpret_cast<PartMeshEntry *>(static_cast<uint8_t *>(holder.node) + kEntryAt),
            new (block + kEntryAt) PartMeshEntry,
        };
        Dump made[2], gone[2];
        for (int side = 0; side < 2; ++side) {
            uint32_t words[sizeof(PartMeshEntry) / 4];
            std::memcpy(words, entries[side], sizeof(words));
            words[0x30 / 4] = 0;
            made[side].Words("a new entry", words, sizeof(words));
            AddTree(made[side], "its map", entries[side]->mUnused30);
        }
        if (!Same(ctx, "PartMeshEntry()", made[0], made[1])) return;
        for (int side = 0; side < 2; ++side) {
            std::vector<Fake> links(3, Fake{linkTable.data()});
            Rng fill(seed);
            FillEntry(fill, *entries[side], links);
            AddEntry(gone[side], *entries[side], nullptr);
            const bool byImage = side == run % 2;
            LoggedAllocator::log.clear();
            const long long blocks = BlocksOf([&] { byImage ? destroy(entries[side]) : entries[side]->~PartMeshEntry(); });
            std::vector<uint32_t> &log = gone[side].Part("service blocks");
            for (const int64_t each : LoggedAllocator::log) log.push_back(uint32_t(each));
            frees += log.size();
            gone[side].Part("blocks") = {uint32_t(blocks)};
            for (const Fake &link : links) gone[side].Part("a link's count") = {uint32_t(link.refs)};
        }
        if (!Same(ctx, "~PartMeshEntry", gone[0], gone[1])) return;
        LoggedAllocator::Free(nullptr, nullptr, holder.node);
        LoggedAllocator::Free(nullptr, nullptr, block);
    }
    if (frees < 5000) ctx.Fail("only %zu service blocks freed", frees);
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// Up to five lists, with and without a tag, of bones that are or are not surfaces of the id, into a vector that holds other
// bones already. Our destructor frees the image's vector.
DIFF_TEST(CASPartMesh_CollectBoneAdjusts, 0xcebca0)
{
    const auto original = ctx.Original<bool(__thiscall *)(void *, uint32_t, void *, BoneAdjustVector *)>(0xcebca0);
    LoggedAllocator allocator(ctx);
    const shape::StandIn lists(0xaeb5b0, &nGZSceneGraph::FindDataList, &FindBoneList);
    Rng rng(0xcebca0);
    size_t kept = 0;
    for (int run = 0; run < 1500; ++run) {
        const uint32_t seed = rng(), systemSeed = rng(), id = rng() % 5, before = rng() % 3;
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            World world(seed);
            System system(systemSeed);
            BoneAdjustVector bones(before);
            for (BoneAdjust &bone : bones) bone.mBoneName.mString = kBones[2];
            auto *const node = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&world.node);
            bool result = false;
            Run(world, dumps[side], [&] {
                result = side == 0 ? original(system.Get(), id, node, &bones) : system.Get()->CollectBoneAdjusts(id, node, &bones);
            });
            dumps[side].Part("result") = {result};
            AddBones(dumps[side], "bones", bones);
            kept += bones.size();
        }
        if (!Same(ctx, "CollectBoneAdjusts", dumps[0], dumps[1])) return;
    }
    if (kept < 1000) ctx.Fail("only %zu bones kept", kept);
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// An entry loaded over what it held, twice (the second time everything is in the caches): each thing the loader looks for
// missing now and then, both levels, ids with and without surfaces. The entry, the shapes, the materials with their users and
// the geometry cache; then the image's erases. In half the loads the persist system and the material manager are not cached
// yet: both are asked for, in the original's order, whether or not they are used.
DIFF_TEST(CASPartMesh_LoadPartMesh, 0xce4590)
{
    const auto original = ctx.Original<void(__thiscall *)(void *, PartMeshEntry *)>(0xce4590);
    LoggedAllocator allocator(ctx);
    const shape::StandIn lists(0xaeb5b0, &nGZSceneGraph::FindDataList, &FindBoneList);
    Rng rng(0xce4590);
    size_t vertices = 0, bones = 0, users = 0, withoutUv = 0;
    for (int run = 0; run < 1500; ++run) {
        const uint32_t seed = rng(), systemSeed = rng(), entrySeed = rng();
        const uint32_t kind = Pick(rng, {0, 1, 3, 4}), id = rng() % 5, key = id == 0 ? rng() % 2 : 0, level = rng() % 3 == 0;
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) {
            World world(seed);
            System system(systemSeed);
            const bool loads = world.Loads(level);
            std::optional<PartMeshEntry> entry(std::in_place);
            std::vector<Fake> links;
            Rng fill(entrySeed);
            FillEntry(fill, *entry, links);
            entry->mKind = kind;
            entry->mKey = key;
            entry->mId = id;
            entry->mPartId = level;
            for (int step = 0; step < 2; ++step) {
                world.cached = (seed >> step) % 2;
                Run(world, dumps[side], [&] { side == 0 ? original(system.Get(), &*entry) : system.Get()->LoadPartMesh(&*entry); });
                AddEntry(dumps[side], *entry, loads ? &world.uvKnown[level] : nullptr);
                system.AddTo(dumps[side]);
                for (size_t g = 0; side == 1 && loads && g < entry->mGroups.size(); ++g) {
                    if (world.uvKnown[level][g]) continue;
                    for (const PartMeshVertex &vertex : entry->mGroups[g]) { // ours are zero (DEVIATION(init))
                        ++withoutUv;
                        if (vertex.mUv[0] != 0 || vertex.mUv[1] != 0) ctx.Fail("run %d group %zu: texture coordinates", run, g);
                    }
                }
            }
            if (loads) {
                for (const PartMeshGroup &group : entry->mGroups) vertices += group.size();
                bones += entry->mBones.size();
            }
            for (const auto &[part, materials] : system.materials)
                for (const auto &[layer, material] : materials) users += material.mUsers.size();
            Run(world, dumps[side], [&] {
                entry.reset();
                system.Destroy(ctx);
            });
            if (!world.IteratorsReleased()) ctx.Fail("run %d side %d: a binding iterator is still counted", run, side);
            if (world.shape.refs != 0 || world.node.refs != 0) ctx.Fail("run %d side %d: a reference is left", run, side);
        }
        if (!Same(ctx, "LoadPartMesh", dumps[0], dumps[1])) return;
    }
    if (vertices < 10000 || bones < 200 || users < 2000) ctx.Fail("%zu vertices, %zu bones, %zu users", vertices, bones, users);
    if (withoutUv < 1000) ctx.Fail("only %zu vertices without texture coordinates", withoutUv);
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// Runs of requests on one system: parts that fold together, two levels and one that is not there, most asked for again (then
// nothing is loaded). The tables in full after each; the image's erases destroy both sides' at the end.
DIFF_TEST(CASPartMesh_GetOrLoadPartMesh, 0xcf04b0)
{
    using Get = PartMeshEntry *(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t);
    const auto original = ctx.Original<Get>(0xcf04b0);
    LoggedAllocator allocator(ctx);
    const shape::StandIn lists(0xaeb5b0, &nGZSceneGraph::FindDataList, &FindBoneList);
    Rng rng(0xcf04b0);
    int made = 0, known = 0;
    for (int run = 0; run < 150; ++run) {
        const uint32_t seed = rng(), systemSeed = rng();
        World worlds[2] = {World(seed), World(seed)};
        System systems[2] = {System(systemSeed), System(systemSeed)};
        for (int step = 0; step < 16; ++step) {
            const uint32_t kind = Pick(rng, {0, 3, 7}), key = rng() % 3, id = Pick(rng, {0, 0, 1, 4});
            const uint32_t level = Pick(rng, {0, 0, 1, 0x80000000});
            Dump dumps[2];
            for (int side = 0; side < 2; ++side) {
                World &world = worlds[side];
                Dump &dump = dumps[side];
                cTSCASBodyPartSystem *const system = systems[side].Get();
                PartMeshEntry *result = nullptr;
                Run(world, dump, [&] {
                    result = side == 0 ? original(system, kind, key, id, level) : system->GetOrLoadPartMesh(kind, key, id, level);
                });
                if (side == 0) ++(LoggedAllocator::log.empty() ? known : made);
                uint32_t place = 0, found = 0xdead;
                AddTree(dump, "mesh table", systems[side].meshes);
                for (auto &[part, levels] : systems[side].meshes) {
                    dump.Part("part") = {uint32_t(part)};
                    AddTree(dump, "levels", levels);
                    for (auto &[number, entry] : levels) {
                        dump.Part("level") = {number};
                        AddEntry(dump, entry, world.Loads(number) ? &world.uvKnown[number] : nullptr);
                        if (&entry == result) found = place;
                        ++place;
                    }
                }
                dump.Part("result") = {found};
                systems[side].AddTo(dump);
            }
            if (!Same(ctx, "GetOrLoadPartMesh", dumps[0], dumps[1])) return;
        }
        Dump dumps[2];
        for (int side = 0; side < 2; ++side) Run(worlds[side], dumps[side], [&] { systems[side].Destroy(ctx); });
        if (!Same(ctx, "the meshes erased", dumps[0], dumps[1])) return;
    }
    if (made < 300 || known < 300) ctx.Fail("%d made, %d known", made, known);
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}
