#pragma once
// lotfx::node: the lot's "+4" geometry nodes against the original (lane 261206z, WL-1; docs/subsystems/world-lot.md
// section 6). Each is an interface at +0 and a cBaseGeometryNode at +4 (cMergedGeometryNode's 0 .. 0x133 moved by 4: the
// node vtable +4, the persist face +0xc, +0x18, the render face +0x44, the vbptr +0x34), its own members from +0x138, a
// vtordisp at +0x14c and the virtual base cISGResource at +0x150 (0x154 bytes). The terrain cutout node
// (tests/world_terrain_cutout.cpp) first; the rug (WL-B1) has the same layout and AddSource shape, so it adds a Kind.
// The curved pool node (WL-B2) has two more maps (0x164 bytes) and two part builders, which its Kind gives.
//
// Built on mgfx (tests/sg_merged_geometry_fakes.h: the graphic system, the settings, the director, the vertex formats
// 700-702, the container, the listeners, the registry and the pool). Added here:
//   Kind         what differs per node class: the factory, our Create, the class names its vtable words are noted by,
//                the scene node lookup and part builder the stand-ins replace, the sources and the class's own fakes
//                (the rug's are in tests/world_rug_node.cpp). The tests both classes run are in lotfx_node_tests.h.
//   Scope        mgfx's, plus the stand-ins over the image's FindSceneNode (cdecl: the mask shape by name) and BuildPart
//                (thiscall on the +0 face, ret 0xc): one patch each serves both sides (ours reaches them through
//                OriginalFunction).
//   Build(seed)  mgfx's, plus the scene shape 840 (slot 54: three cursors 841-843, the begin and end sometimes none),
//                the material manager 844 in GetCachedQueriedObject's cell 0x10f8fcc (slot 33: a material name by
//                index), the vertex formats manager 845 in its cell 0x10caa24 (slot 5 hands out mgfx's formats,
//                counted), the sources (kSourceTag | i << 8) and Connect / Disconnect noting this layout's roles.
//   Recorder     the allocations from a factory or constructor on: each block's size and the node's vtable words by
//                role at that moment (mgfx::RoleRecorder for the +4 layout).
//   NoteWords / NoteContents<Node> / NoteRefs   the node's words by kind, its parts and names, every fake's count.
//
// The cursor's Get answers a different binding on each call (its name text, its material index, two words), so which
// read feeds a part's subset name and which its material shows in the names. The material and subset texts include the
// separator "_sub[", the empty text and names longer than a small string's buffer.
#include "free_recorder.h"
#include "sg_merged_geometry_fakes.h"

#include "sg/LotPartGeometry.h"
#include "sg/cCurvedPoolGeometryNode.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "sg/cSubsetBindingIterator.h"
#include "sg/cTerrainCutoutObjectGeometryNode.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

namespace lotfx::node {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;

constexpr uint32_t kSize = 0x154;
constexpr uint32_t kBaseOffset = 4;     // the cBaseGeometryNode (and so cGeometryNode) part
constexpr uint32_t kPersistOffset = 0xc;
constexpr uint32_t kVbptr = 0x34;
constexpr uint32_t kFaces[] = {0x00, 0x04, 0x0c, 0x18, 0x44, 0x150}; // the vtable words, in role order
constexpr unsigned kSources = 8;
constexpr uint32_t kSourceTag = 0x78000000;
constexpr uint32_t kMaterialCell = 0x10f8fcc; // GetCachedQueriedObject's
constexpr uint32_t kFormatsCell = 0x10caa24;  // GetVertexFormatsManagerCached's

// ---- what differs per class ----
struct Kind {
    const char *names[5];     // the node, cBaseGeometryNode, cGeometryNode, the +0 interface, cISGResource
    const char *partNames[2]; // the part and its base
    uint32_t factory;
    void *(__cdecl *create)(); // ours, as the +0 face
    uint32_t findSceneNode, buildPart;          // findSceneNode 0: the class has none
    const void *findStand, *buildStand;         // the stand-ins patched over them
    void *(*source)(unsigned);                  // source i (kSources of them)
    void (*build)(uint32_t, drawfx::Cells &);   // the class's own fakes (null: none)
    void (*noteRefs)(drawfx::Call &);           // and their reference counts
    uint32_t size = kSize;                      // the node's size (the virtual base its last word)
    uint32_t buildPart2 = 0;                    // a second builder and its stand-in
    const void *buildStand2 = nullptr;
    const char *maps = "vuvu";                  // the word kinds of the members before the format
    void *buildOurs = nullptr, *buildOurs2 = nullptr; // our builders, when ours: the stand-ins patched over them too
};
inline const Kind *gKind = nullptr;
inline uint32_t FaceOffset(unsigned k) { return k == 5 ? gKind->size - 4 : kFaces[k]; }

// ---- vtable words by role ----
// As mgfx::Role, against `names`: (index + 1) << 16 | the locator's offset; 0 unset; 0xffff << 16 another class.
inline uint32_t Role(uint32_t word, const char *const *names, unsigned count)
{
    if (!word) return 0;
    const uint32_t *col = reinterpret_cast<const uint32_t *const *>(uintptr_t(word))[-1];
    const char *name = reinterpret_cast<const char *>(uintptr_t(col[3])) + 8;
    for (uint32_t i = 0; i < count; ++i)
        if (std::strlen(name) > 4 && std::strcmp(name + 4, names[i]) == 0) return ((i + 1) << 16) | col[1];
    return 0xffff0000u | col[1];
}
inline void RolesOf(const uint8_t *node, uint32_t *out)
{
    for (unsigned k = 0; k < 6; ++k) out[k] = Role(*reinterpret_cast<const uint32_t *>(node + FaceOffset(k)), gKind->names, 5);
}
inline void NoteRoles(const char *label, const uint8_t *node)
{
    difftest::NotCounted bookkeeping; // the test's noting, never the code's allocations
    drawfx::Call c;
    c.note = label;
    c.words.reserve(8);
    uint32_t roles[6];
    RolesOf(node, roles);
    c.words.assign(roles, roles + 6);
    drawfx::gLog.push_back(std::move(c));
}

// The allocations from the factory or constructor on (both sides' operator new): each block's size and the node's
// vtable words by role then (the first block of the node's size is the node, zeroed; a raw-buffer test passes its buffer).
struct Recorder {
    static constexpr int kMax = 24;
    struct Block {
        uint32_t size;
        uint32_t roles[6];
    };
    static inline Block sBlocks[kMax];
    static inline int sCount = 0;
    static inline DWORD sThread = 0;
    static inline uint8_t *sNode = nullptr;
    static void *__cdecl Take(size_t size)
    {
        void *const block = std::malloc(size ? size : 1);
        if (GetCurrentThreadId() != sThread) return block;
        if (!sNode && size == gKind->size) {
            std::memset(block, 0, size);
            sNode = static_cast<uint8_t *>(block);
        }
        if (sCount < kMax) {
            sBlocks[sCount].size = uint32_t(size);
            if (sNode) RolesOf(sNode, sBlocks[sCount].roles);
            else std::memset(sBlocks[sCount].roles, 0, sizeof sBlocks[sCount].roles);
        }
        ++sCount;
        return block;
    }
    shape::CodePatch image{0x824632u, reinterpret_cast<const void *>(&Take)};
    shape::CodePatch ours{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                          reinterpret_cast<const void *>(&Take)};
    explicit Recorder(uint8_t *node = nullptr)
    {
        {
            difftest::NotCounted bookkeeping;
            if (!drawfx::gLog.guesses.capacity()) drawfx::gLog.guesses.reserve(drawfx::kGuessReserve);
            drawfx::gLog.reserve(drawfx::gLog.size() + 256);
        }
        sCount = 0;
        sNode = node;
        sThread = GetCurrentThreadId();
    }
    ~Recorder() { sThread = 0; }
    Recorder(const Recorder &) = delete;
    Recorder &operator=(const Recorder &) = delete;
    static void Note(const char *label)
    {
        difftest::NotCounted bookkeeping;
        drawfx::Call c;
        c.note = label;
        c.words.push_back(uint32_t(sCount));
        for (int i = 0; i < sCount && i < kMax; ++i) {
            c.words.push_back(sBlocks[i].size);
            c.words.insert(c.words.end(), sBlocks[i].roles, sBlocks[i].roles + 6);
        }
        drawfx::gLog.push_back(std::move(c));
    }
};

// ---- the world ----
struct World {
    Fake shape;                       // 840: value[0] the seed's draw, [1] the calls
    Fake cursors[3];                  // 841-843: value[0] the seed's draw, [1] the Gets
    Fake materials;                   // 844
    Fake formats;                     // 845: value[0] the next format
    uint8_t sources[kSources][16] = {};
    uint32_t seed = 0, builds = 0;
    uint8_t *base = nullptr; // the node under test (its +0)
};
inline World gWorld;

// The node under test: Connect notes against it, mgfx's holder fakes read its cGeometryNode part.
inline void Attach(uint8_t *base)
{
    gWorld.base = base;
    mgfx::w.node = base ? base + kBaseOffset : nullptr;
}

constexpr std::array<Slot, 55> MakeShapeSlots()
{
    auto s = mgfx::FaceSlots<55>();
    s[54] = {2, Ret::Int, true, "GetSubsetBindings", "aa"};
    return s;
}
constexpr auto kShapeSlots = MakeShapeSlots();
constexpr drawfx::Iface kShape{"Shape", 55, kShapeSlots.data(), false, drawfx::kTestTable};
constexpr std::array<Slot, 7> MakeCursorSlots()
{
    auto s = mgfx::FaceSlots<7>();
    s[5] = {1, Ret::Int, true, "Get", "a"};
    return s;
}
constexpr auto kCursorSlots = MakeCursorSlots();
constexpr drawfx::Iface kCursor{"BindingCursor", 7, kCursorSlots.data(), false, drawfx::kTestTable};
constexpr std::array<Slot, 34> MakeMaterialSlots()
{
    auto s = mgfx::FaceSlots<34>();
    s[33] = {2, Ret::Int, true, "GetInfo", "au"};
    return s;
}
constexpr auto kMaterialSlots = MakeMaterialSlots();
constexpr drawfx::Iface kMaterials{"MaterialManager", 34, kMaterialSlots.data(), false, drawfx::kTestTable};
constexpr std::array<Slot, 10> MakeFormatsSlots()
{
    auto s = mgfx::FaceSlots<10>();
    s[3] = {0, Ret::Int, true, "BeginFormat", ""};
    s[4] = {4, Ret::Int, true, "AddElement", "uuub"};
    s[5] = {1, Ret::Int, true, "EndFormat", "a"};
    return s;
}
constexpr auto kFormatsSlots = MakeFormatsSlots();
constexpr drawfx::Iface kFormats{"VertexFormatsManager", 10, kFormatsSlots.data(), false, drawfx::kTestTable};

inline constexpr const char *kSubsetTexts[] = {"pile", "", "sub_sub[nested",
                                               "a_subset_name_long_enough_to_leave_a_small_string_buffer", "s"};
inline constexpr const char *kMaterialTexts[] = {"dirt", "dirt_sub[x", "",
                                                 "a_material_name_long_enough_to_leave_a_small_string_buffer", "mud"};

inline void *Source(unsigned i) { return gKind->source(i % kSources); }
inline uint32_t SourceIndex(const void *source)
{
    for (unsigned i = 0; i < kSources; ++i)
        if (Source(i) == source) return i;
    return 0xeeee;
}
inline void *RawSource(unsigned i) { return gWorld.sources[i]; }

// Shape slot 54 (out, subset): the first cursor always (AddSource reads it unchecked), the begin and end some calls.
inline uint32_t ShapeBindings(Fake &self, const uint32_t *a)
{
    const uint32_t k = self.value[0] + self.value[1]++;
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    out[0] = P(&gWorld.cursors[0]);
    out[1] = k % 3 ? P(&gWorld.cursors[1]) : 0;
    out[2] = k % 4 ? P(&gWorld.cursors[2]) : 0;
    return a[0];
}
// Get(out): a binding that differs per call: the subset text, the material index, two words.
inline uint32_t CursorGet(Fake &self, const uint32_t *a)
{
    const uint32_t k = self.value[0] + self.value[1]++ * 3;
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    out[0] = P(kSubsetTexts[k % 5]);
    out[1] = (k * 7 + 2) % 11;
    out[2] = 0x3300 + k;
    out[3] = 0x4400 + k;
    return a[0];
}
// GetInfo(out, index): the 0x14-byte info, its first word the material's name text (never none here).
inline uint32_t MaterialInfo(Fake &, const uint32_t *a)
{
    const uint32_t info[5] = {P(kMaterialTexts[a[1] % 5]), 0x2201, 0x2202, 0x2203, a[1]};
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), info, sizeof info);
    return a[0];
}
// EndFormat(&out): one of mgfx's formats, counted.
inline uint32_t FormatsEnd(Fake &self, const uint32_t *a)
{
    Fake &f = mgfx::w.formats[self.value[0]++ % mgfx::kFormats];
    ++f.refs;
    *reinterpret_cast<void **>(uintptr_t(a[0])) = &f;
    return 0;
}
// Connect / Disconnect: the target by its offset from the node, and the node's roles then.
inline uint32_t Connect(Fake &self, const uint32_t *a)
{
    self.value[0] = a[1];
    const uint8_t *const node = gWorld.base ? gWorld.base : Recorder::sNode;
    if (node) {
        drawfx::Note("connection at", a[1] - P(node));
        NoteRoles("roles at connection", node);
    }
    return 0;
}

// ---- the stand-ins (both sides) ----
// FindSceneNode (cdecl): the name, then the shape, counted (never none: AddSource calls through it unchecked).
inline void __cdecl StandFindSceneNode(const char *name, nGZSceneGraph::cIShape **out)
{
    difftest::NotCounted bookkeeping; // the test's noting, never the code's allocations
    sgfx::NoteText("find scene node", name);
    ++gWorld.shape.refs;
    *out = reinterpret_cast<nGZSceneGraph::cIShape *>(&gWorld.shape);
}
// BuildPart (thiscall on the +0 face, ret 0xc): the part filled from the seed and the build's number: 0-4 vertices
// (positions, normals, texture coordinates 0; flags 0 and 1), 0-6 indices, the box the positions' extent.
inline void __fastcall StandBuildPart(void *self, void *, void *source, nGZSceneGraph::cIShape *shape,
                                      nTSSG::cTerrainCutoutObjectGeomPart *part)
{
    drawfx::Note("build part", {Ptr(self), Ptr(source), Ptr(shape), part->VertexCount(), uint32_t(part->mIndices.size())});
    uint32_t h = gWorld.seed * 2654435761u + gWorld.builds++ * 40503u + SourceIndex(source);
    auto draw = [&h] {
        h = h * 1103515245u + 12345u;
        return h >> 8;
    };
    auto coordinate = [&draw] { return float(int(draw() % 2001) - 1000) / 8.0f; };
    nTSSG::LotGeometryVectors &b = part->mBuffers;
    const unsigned n = draw() % 5;
    for (unsigned i = 0; i < n; ++i) {
        auto &p = b.mPositions.emplace_back();
        for (float &v : p.v) v = coordinate();
        for (float &v : b.mNormals.emplace_back().v) v = coordinate();
        for (float &v : b.mTexCoords[0].emplace_back().v) v = coordinate();
        float *const low = &part->mBox.min.x;
        float *const high = &part->mBox.max.x;
        for (int k = 0; k < 3; ++k) {
            low[k] = (std::min)(low[k], p.v[k]);
            high[k] = (std::max)(high[k], p.v[k]);
        }
    }
    b.mFlags.set(0);
    b.mFlags.set(1);
    for (unsigned i = draw() % 7; i > 0; --i) part->mIndices.push_back(uint16_t(draw()));
}

inline void *__cdecl CreateCutout() { return nTSSG::cTerrainCutoutObjectGeometryNode::Create(); }
inline const Kind kCutout{{"cTerrainCutoutObjectGeometryNode@nTSSG@@", "cBaseGeometryNode@nTSSG@@",
                           "cGeometryNode@nGZSceneGraph@@", "cITerrainCutoutObjectGeometryNode@nTSSG@@",
                           "cISGResource@nGZSceneGraph@@"},
                          {"cTerrainCutoutObjectGeomPart@cTerrainCutoutObjectGeometryNode@nTSSG@@", "cRZUnknown@@"},
                          0x32dfa0,
                          &CreateCutout,
                          0x3298b0,
                          0x32da50,
                          reinterpret_cast<const void *>(&StandFindSceneNode),
                          reinterpret_cast<const void *>(&StandBuildPart),
                          &RawSource,
                          nullptr,
                          nullptr,
                          kSize,
                          0,
                          nullptr,
                          "vuvu",
                          shape::CodeOf(&nTSSG::cTerrainCutoutObjectGeometryNode::BuildPart)};

struct Scope {
    mgfx::Scope base;
    std::optional<shape::CodePatch> find, findOurs, build, build2, buildOurs, buildOurs2;
    // `builders` true leaves the part builders running on both sides (their own direct tests); otherwise the image's
    // and ours are stood in for alike, so the node's tests see only the node.
    explicit Scope(const Kind &kind, bool builders = false)
    {
        if (kind.findSceneNode) { // the image's and ours (our nodes call it directly)
            find.emplace(kind.findSceneNode, kind.findStand);
            findOurs.emplace(reinterpret_cast<void *>(&nTSSG::lotparts::FindSceneNode), kind.findStand);
        }
        if (!builders) {
            build.emplace(kind.buildPart, kind.buildStand);
            if (kind.buildPart2) build2.emplace(kind.buildPart2, kind.buildStand2);
            if (kind.buildOurs) buildOurs.emplace(kind.buildOurs, kind.buildStand);
            if (kind.buildOurs2) buildOurs2.emplace(kind.buildOurs2, kind.buildStand2);
        }
        gKind = &kind;
    }
    ~Scope()
    {
        mgfx::w.manager.Drop();
        Attach(nullptr);
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

// The COM director as mgfx's, but only the presence of the out pointer noted: the original hands GetClassObject the
// node's own array member, ours a typed local stored there on return.
constexpr std::array<drawfx::Slot, 4> MakeDirectorSlots()
{
    auto s = mgfx::kDirectorSlots;
    s[3] = {3, drawfx::Ret::Int, true, "GetClassObject", "uuW0"};
    return s;
}
constexpr auto kDirectorSlots = MakeDirectorSlots();
constexpr drawfx::Iface kDirector{"COMDirector", 4, kDirectorSlots.data(), false, drawfx::kTestTable};

inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    mgfx::Build(seed, cells);
    mgfx::w.director.Reset<kDirector>(603);
    mgfx::w.director.On(3, &mgfx::DirectorGetClassObject);
    mgfx::w.graphics.On(8, &Connect);
    mgfx::w.graphics.On(9, &Connect);
    gWorld.shape.Reset<kShape>(840);
    gWorld.shape.On(54, &ShapeBindings);
    gWorld.shape.value[0] = seed;
    for (unsigned i = 0; i < 3; ++i) {
        Fake &c = gWorld.cursors[i];
        c.Reset<kCursor>(841 + i);
        c.On(5, &CursorGet);
        c.value[0] = seed * 5 + i;
    }
    gWorld.materials.Reset<kMaterials>(844);
    gWorld.materials.On(33, &MaterialInfo);
    gWorld.formats.Reset<kFormats>(845);
    gWorld.formats.On(5, &FormatsEnd);
    gWorld.formats.value[0] = seed;
    cells.Set(kMaterialCell, &gWorld.materials);
    cells.Set(kFormatsCell, &gWorld.formats);
    for (unsigned i = 0; i < kSources; ++i) drawfx::AddRange(gWorld.sources[i], sizeof gWorld.sources[i], kSourceTag | (i << 8));
    gWorld.seed = seed;
    gWorld.builds = 0;
    if (gKind->build) gKind->build(seed, cells);
    Attach(nullptr);
    Recorder::sNode = nullptr;
}

// ---- nodes ----
inline uint32_t CountOf(const uint8_t *base) { return reinterpret_cast<const uint32_t *>(base + kBaseOffset)[1]; }
inline cIGZUnknown *FaceAt(uint8_t *base, unsigned via) { return reinterpret_cast<cIGZUnknown *>(base + FaceOffset(via % 6)); }
inline void *PersistFace(uint8_t *base) { return base + kPersistOffset; }

// A node from either side's factory, counted once by the test, its range set and watched by the fakes.
inline uint8_t *Make(difftest::Context &ctx, bool original)
{
    using Factory = void *(__cdecl *)();
    void *const face = original ? ctx.Original<Factory>(gKind->factory)() : gKind->create();
    uint8_t *const base = static_cast<uint8_t *>(face);
    drawfx::AddRange(base, gKind->size, sgfx::kNodeTag);
    Attach(base);
    drawfx::Note("count", {CountOf(base), FaceAt(base, 0)->AddRef()});
    return base;
}

// The node's last reference dropped through its +0 face: the blocks freed, what the fakes and the pool hold.
inline void NoteRefs(const char *label);
inline void Drop(uint8_t *base)
{
    drawfx::gLog.reserve(drawfx::gLog.size() + 64);
    difftest::FreeRecorder freed;
    const uint32_t r = FaceAt(base, 0)->Release();
    Attach(nullptr);
    freed.Stop();
    difftest::NotCounted bookkeeping;
    size_t sizes[256];
    const size_t n = freed.SortedSizes(sizes, 256);
    drawfx::Call c;
    c.note = "freed";
    c.words.push_back(r);
    c.words.push_back(uint32_t(n));
    for (size_t i = 0; i < n; ++i) c.words.push_back(uint32_t(sizes[i]));
    drawfx::gLog.push_back(std::move(c));
    NoteRefs("fake refs");
    sgfx::gPool.NoteCounts();
    sgfx::gResources.NoteRefs();
}

// Each word's kind (mgfx::NoteWords' letters): the +0 vtable, the cBaseGeometryNode part as mgfx's, the maps (head
// set, size), the format, the vtordisp and the virtual base's vtable.
inline std::string WordKinds()
{
    static_assert(sizeof(mgfx::kWordKinds) - 1 >= 0x134 / 4, "the base part's kinds");
    return "x" + std::string(mgfx::kWordKinds, 0x134 / 4) + gKind->maps + "a" "ux";
}
inline void NoteWords(const char *label, const uint8_t *node)
{
    difftest::NotCounted bookkeeping; // the test's noting, never the code's allocations
    const std::string kinds = WordKinds();
    std::vector<uint32_t> words;
    const uint32_t *word = reinterpret_cast<const uint32_t *>(node);
    for (unsigned k = 0; k < gKind->size / 4; ++k) {
        switch (kinds[k]) {
        case 'u': words.push_back(word[k]); break;
        case 'a': words.push_back(Ptr(word[k])); break;
        case 'h': words.push_back(word[k] & 0xffff); break;
        case 'v': words.push_back(word[k] != 0); break;
        default: break;
        }
    }
    const int32_t *vbtable = *reinterpret_cast<const int32_t *const *>(node + kVbptr);
    words.insert(words.end(), {uint32_t(vbtable[0]), uint32_t(vbtable[1])});
    uint32_t roles[6];
    RolesOf(node, roles);
    words.insert(words.end(), roles, roles + 6);
    mgfx::EmitChunks(label, words);
}

// A part: its vtable by role, count, vertices (bits), flags, indices, box (bits), format.
template <class Part> void PartWords(std::vector<uint32_t> &words, const Part &part)
{
    words.push_back(Role(*reinterpret_cast<const uint32_t *>(&part), gKind->partNames, 2));
    words.push_back(*(reinterpret_cast<const uint32_t *>(&part) + 1));
    const nTSSG::LotGeometryVectors &b = part.mBuffers;
    words.push_back(uint32_t(b.mPositions.size()));
    mgfx::Bits(words, b.mPositions.data(), b.mPositions.size() * sizeof b.mPositions[0]);
    words.push_back(uint32_t(b.mNormals.size()));
    mgfx::Bits(words, b.mNormals.data(), b.mNormals.size() * sizeof b.mNormals[0]);
    for (const auto &t : b.mTexCoords) {
        words.push_back(uint32_t(t.size()));
        mgfx::Bits(words, t.data(), t.size() * sizeof t[0]);
    }
    for (const auto &c : b.mColours) words.push_back(uint32_t(c.size()));
    words.push_back(uint32_t(b.mFlags.to_ulong()));
    words.push_back(uint32_t(part.mIndices.size()));
    for (uint16_t i : part.mIndices) words.push_back(i);
    mgfx::Bits(words, &part.mBox, sizeof part.mBox);
    words.push_back(Ptr(part.mFormat.mPtr));
}

// A source as the key of the node's name map: the object, or the pool id it carries.
template <class Node> auto Key(void *source)
{
    using K = typename decltype(Node::mNames)::key_type;
    if constexpr (std::is_pointer_v<K>) return source;
    else return K(reinterpret_cast<intptr_t>(source));
}
template <class K> uint32_t KeyWord(K key)
{
    if constexpr (std::is_pointer_v<K>) return Ptr(key);
    else return uint32_t(key);
}

// The node's parts by name, its names by source and (the curved pool's) its wall segment maps.
template <class Node> void NoteContents(const char *label, uint8_t *base)
{
    difftest::NotCounted bookkeeping; // the test's noting, never the code's allocations
    const Node *node = reinterpret_cast<const Node *>(base);
    std::vector<uint32_t> words;
    words.push_back(uint32_t(node->mParts.size()));
    for (const auto &entry : node->mParts) {
        sgfx::NoteText("part", entry.first.c_str());
        PartWords(words, entry.second);
    }
    words.push_back(0xeeee);
    words.push_back(uint32_t(node->mNames.size()));
    for (const auto &entry : node->mNames) {
        sgfx::NoteText("name", entry.second.c_str());
        words.push_back(KeyWord(entry.first));
    }
    if constexpr (requires { node->mSegmentNames; }) {
        words.push_back(uint32_t(node->mSegmentNames.size()));
        for (const auto &entry : node->mSegmentNames) {
            mgfx::Bits(words, &entry.first, sizeof entry.first);
            sgfx::NoteText("segment name", entry.second.c_str());
        }
        words.push_back(uint32_t(node->mNameSegments.size()));
        for (const auto &entry : node->mNameSegments) {
            sgfx::NoteText("named segment", entry.first.c_str());
            mgfx::Bits(words, &entry.second, sizeof entry.second);
        }
    }
    words.push_back(Ptr(node->mFormat.mPtr));
    mgfx::EmitChunks(label, words);
}

inline void NoteRefs(const char *label)
{
    difftest::NotCounted bookkeeping; // the test's noting, never the code's allocations
    mgfx::NoteRefs(label);
    drawfx::Call r;
    r.note = label;
    for (const Fake *f : {&gWorld.shape, &gWorld.cursors[0], &gWorld.cursors[1], &gWorld.cursors[2],
                          &gWorld.materials, &gWorld.formats})
        r.words.push_back(uint32_t(f->refs));
    if (gKind->noteRefs) gKind->noteRefs(r);
    drawfx::gLog.push_back(std::move(r));
}

} // namespace lotfx::node
