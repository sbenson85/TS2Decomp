#pragma once
// The world of the part-mesh tests (tests/cas_body_part_system_part_mesh.cpp): what the functions of
// src/cas/cTSCASBodyPartSystemMesh.cpp reach, built twice from one seed (World, System), run on (Run), and written out for
// comparison (Dump, Same and the Add functions). The test file's header says what is real, what is a fake and what is left
// out of the comparison.
#include "cas_tree_view.h"
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemMesh.h"
#include "cas/cTSCASBodyPartSystemRanges.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"
#include "cas_logged_allocator.h"
#include "code_patch.h"
#include "difftest.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cMaterialManager.h"
#include "sg/cSubsetBindingIterator.h"
#include "vt_pairs.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace partmesh {

using namespace nTSCASCore;
using castest::BlocksOf;
using castest::LoggedAllocator;
using nGZSceneGraph::cGeometryDataContainer;
using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::cIShape;
using Key = cGZPersistResourceKey;
using Rng = std::mt19937;

// ---- What is compared -------------------------------------------------------------------------------------------------

// Named lists of words, in order.
struct Dump {
    std::vector<std::pair<std::string, std::vector<uint32_t>>> parts;
    std::vector<uint32_t> &Part(std::string name)
    {
        return parts.emplace_back(std::move(name), std::vector<uint32_t>()).second;
    }
    void Words(std::string name, const void *data, size_t bytes)
    {
        const auto *const words = static_cast<const uint32_t *>(data);
        Part(std::move(name)).assign(words, words + bytes / 4);
    }
    void Text(std::string name, const cRZString &text)
    {
        std::vector<uint32_t> &words = Part(std::move(name));
        words = {uint32_t(text.mString.size()), uint32_t(text.mString.capacity()), uint32_t(text.mRefCount),
                 uint32_t(vtpair::IsTable(shape::Word(&text, 0), cRZString::kVTable))};
        words.insert(words.end(), text.mString.begin(), text.mString.end());
    }
};
inline bool Same(difftest::Context &ctx, const std::string &what, const Dump &a, const Dump &b)
{
    ++ctx.cases;
    for (size_t i = 0; i < a.parts.size() && i < b.parts.size(); ++i) {
        if (a.parts[i] == b.parts[i]) continue;
        const auto &[name, words] = a.parts[i];
        const auto &[ourName, ourWords] = b.parts[i];
        size_t k = 0;
        while (k < words.size() && k < ourWords.size() && words[k] == ourWords[k]) ++k;
        ctx.Fail("%s: %s (ours %s) differs at word %zu of %zu / %zu: %x, ours %x", what.c_str(), name.c_str(), ourName.c_str(),
                 k, words.size(), ourWords.size(), k < words.size() ? words[k] : 0, k < ourWords.size() ? ourWords[k] : 0);
        return false;
    }
    if (a.parts.size() != b.parts.size()) ctx.Fail("%s: %zu parts, ours %zu", what.c_str(), a.parts.size(), b.parts.size());
    return a.parts.size() == b.parts.size();
}

// A map's or set's tree: each node's colour and depth, in order.
template <class Container> void AddTree(Dump &dump, std::string name, const Container &container)
{
    using Node = TreeView::Node;
    const TreeView &tree = TreeView::Of(container);
    std::vector<uint32_t> &words = dump.Part(std::move(name));
    words = {tree.mSize, tree.mHead->mColor, tree.mHead->mIsNil};
    const auto walk = [&](auto &self, const Node *node, uint32_t depth) -> void {
        if (node->mIsNil) return;
        self(self, node->mLeft, depth + 1);
        words.push_back(depth << 1 | node->mColor);
        self(self, node->mRight, depth + 1);
    };
    walk(walk, tree.mHead->mParent, 0);
}

// ---- The fakes --------------------------------------------------------------------------------------------------------

// A counted object with a table of our functions; `id` stands for it in the logs.
struct Fake {
    const void *const *table = nullptr;
    int32_t refs = 0;
    uint32_t id = 0;
};
using Table = std::array<const void *, 90>;

struct World;
extern World *gWorld;              // the side that runs
extern std::vector<uint32_t> gLog; // what it called

inline void Log(std::initializer_list<uint32_t> words)
{
    const difftest::NotCounted quiet;
    gLog.insert(gLog.end(), words);
}
inline void LogKey(const Key &key) { Log({key.type, key.group, key.instance, key.resource}); }

// A table whose slots 1 and 2 count and whose others, but for `slots`, end the run.
Table MakeTable(std::initializer_list<std::pair<int, const void *>> slots);
template <class R, class... Args> const void *Slot(R(__fastcall *function)(Args...))
{
    return reinterpret_cast<const void *>(function);
}

struct Binding {
    std::string subset;
    uint32_t material;
};
struct BindingIterator : Fake {
    size_t at = 0;
};
struct NamedMaterial : Fake {
    const char *name = nullptr;
};
struct NeutralEntry : Fake {
    Key key = {};
};
struct BoneList : Fake {
    bool hasTag = true, hasTranslation = true, hasRotation = true;
    std::string tag;
    float translation[3], rotation[4];
};

// Everything one side's functions reach outside the system.
struct World {
    std::vector<Binding> bindings; // the shape's subsets
    Fake shape, levels[2], manager, persist, materialManager, catalog, node, framework, sceneGraph;
    bool hasShape = true, hasLevel[2] = {true, true}, hasContainer[2] = {true, true}, hasResource[2] = {true, true};
    bool hasNode = true;
    bool cached = true;                                    // the persist system and the material manager are in their cells
    bool catalogCached = true;                             // the skin catalog is in its cell
    bool translationRead = false, rotationRead = false;    // by this call: the first one is always there (0xcebca0)
    cIGeometryDataContainer *containers[2] = {}; // the levels' resources (the test's reference)
    std::vector<uint8_t> uvKnown[2];             // per group: it or one before it had texture coordinates
    int entriesFound = 1;                        // what the catalog finds
    NeutralEntry entries[2];
    std::vector<NamedMaterial> materials; // by index; one without a name is one the manager does not know
    std::deque<BindingIterator> iterators;
    std::vector<BoneList> bones;

    explicit World(uint32_t seed);
    World(const World &) = delete;
    ~World();
    void AddRefs(Dump &dump) const; // the references left on everything
    bool IteratorsReleased() const;
    // Whether the loader gets as far as reading the level's groups.
    bool Loads(uint32_t level) const
    {
        return entriesFound != 0 && hasShape && level < 2 && hasLevel[level] && hasContainer[level] && hasResource[level];
    }
};

// nGZSceneGraph::FindDataList's stand-in: the world's bone lists.
void *__cdecl FindBoneList(Fake *node, const char *name, BoneList *after);

// Makes a world the one the services lead to.
struct Enter {
    explicit Enter(World &world);
    Enter(const Enter &) = delete;
    ~Enter();

private:
    void Set(uint32_t rva, void *value);
    std::vector<std::pair<void **, void *>> mSaved;
};

// Runs `call` on a world: what it logged, what it allocated and what it left allocated go into the dump.
template <class Call> void Run(World &world, Dump &dump, Call &&call)
{
    const Enter enter(world);
    const long long blocks = BlocksOf(std::forward<Call>(call));
    dump.Part("calls") = gLog;
    std::vector<uint32_t> &nodes = dump.Part("service blocks");
    for (const int64_t entry : LoggedAllocator::log) nodes.push_back(uint32_t(entry));
    dump.Part("blocks") = {uint32_t(blocks)};
    world.AddRefs(dump);
}

// ---- Random parts -----------------------------------------------------------------------------------------------------

inline constexpr const char *kSubsets[] = {"face", "body", "tail",    "eyel",
                                           "eyer", "BODY", "bodyfur", "a subset with a name that does not fit in the string itself"};
inline constexpr const char *kBones[] = {"b_head", "b_jaw", "a bone whose name is longer than the short strings hold", "b_ear"};

inline uint32_t Pick(Rng &rng, std::initializer_list<uint32_t> values) { return values.begin()[rng() % values.size()]; }

// Something in every container of an entry; `links` are the objects it may link to.
void FillEntry(Rng &rng, PartMeshEntry &entry, std::vector<Fake> &links);

// ---- The dumps --------------------------------------------------------------------------------------------------------

void AddMaterials(Dump &dump, const SubsetMaterialVector &materials);
void AddShapes(Dump &dump, const PartShapeMap &shapes);
void AddPartMaterials(Dump &dump, const PartMaterialTable &table);
void AddBones(Dump &dump, const char *name, const BoneAdjustVector &bones);
// `uvKnown`: the groups whose texture coordinates the original did read (null: all).
void AddEntry(Dump &dump, const PartMeshEntry &entry, const std::vector<uint8_t> *uvKnown);

// ---- A system ---------------------------------------------------------------------------------------------------------

// The parts of a cTSCASBodyPartSystem the mesh functions use, over a block that is otherwise zero.
struct System {
    alignas(8) uint8_t bytes[sizeof(cTSCASBodyPartSystem)] = {};
    PartShapeMap shapes;
    PartMeshTable meshes;
    PartMaterialTable materials;
    cTSSkinBaseFilter filter;

    explicit System(uint32_t seed);
    System(const System &) = delete;
    ~System();
    cTSCASBodyPartSystem *Get() { return reinterpret_cast<cTSCASBodyPartSystem *>(bytes); }
    PartGeometryCache &Geometry() { return Get()->mGeometry; }

    void AddTo(Dump &dump); // the shapes, the materials and the geometry cache
    void Destroy(difftest::Context &ctx); // the same and the meshes, through the image's erases
};

// Run(), and which of the system's own words the call changes.
template <class Call> void RunOn(System &system, World &world, Dump &dump, Call &&call)
{
    uint8_t before[sizeof system.bytes];
    std::memcpy(before, system.bytes, sizeof before);
    Run(world, dump, std::forward<Call>(call));
    std::vector<uint32_t> &changed = dump.Part("the system's changed words");
    for (size_t at = 0; at < sizeof before; at += 4)
        if (std::memcmp(before + at, system.bytes + at, 4) != 0) changed.push_back(uint32_t(at));
}

// The image's erase from the root (0xcdb4a0, 0xcdb5e0, 0xcdb540, 0xd0a8e0), as the system's destructor calls it; then the
// tree is empty again, its head kept.
template <class Map> void ImageErase(difftest::Context &ctx, uint32_t rva, Map &map)
{
    TreeView::Of(map).EraseAll(ctx.Original<void(__thiscall *)(void *, void *, void *)>(rva));
}

} // namespace partmesh
