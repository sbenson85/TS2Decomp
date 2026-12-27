// nTSSG::cPoolWaterGeometryNode (lane 261127x, src/sg/cPoolWaterGeometryNode.cpp) against the original.
//
//   SG_PoolWaterNode_Writers  WriteGridHeights 0xcbcde0 and WriteLatticeHeights 0xcbd070 called direct on a node buffer
//                             holding a field of 0-5 x 0-5 heights (edge floats, NaNs, infinities, random bits): strides
//                             12-40 (odd ones too), the position and normal offsets anywhere in the vertex (overlapping
//                             sometimes), counts matching either writer's formula, one off, or random; the whole
//                             destination compared bit for bit.
//   SG_PoolWaterNode_Makers   MakeGrid 0xcbc4d0 and MakeLattice 0xcbc800 (sizes -2..6, edge cells, the field null a
//                             quarter of the time): every builder call, the node's words by kind with the vtables by role,
//                             the allocations, then the deleting destructor 0xcbb9f0 by Release, direct (every flag
//                             shape), through the node's slot 50 and the +0x14 face's slot 12 thunk: the deletes and refs.
//   SG_PoolWaterNode_Render   Render 0xcbda00 through its hook entry on a node with 1-3 elements: hardware bytes with
//                             junk upper bytes, both kinds and two others, vertex sizes matching the field or not, the
//                             dynamic array's capacity just short, exact, and over; the draw and the copied vertices.
//   SG_PoolWaterNode_Layers   MakePoolWaterLayers 0xcbc120 (morph counts -2..8, sizes -2..6, edge cells): every call to
//                             the node, mesh and bounding volume fakes, the names, *out and the refs.
//
// Fakes: tests/sg_merged_geometry_fakes.h (the graphics system the node connects to), tests/sg_render_world_fx.h (the
// render context), the framework (0x1ae18d stood in on both sides) handing out builders shaped as in
// tests/sg_utilities_mesh.cpp (own face at +0, a vbptr at +4 whose entry 1 is their cIGeometryBuilder fake).
#include "sg_merged_geometry_fakes.h"
#include "sg_geometry_node_device_fx.h"
#include "sg_render_world_fx.h"

#include "code_patch.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/cIGeometryRender.h"
#include "sg/cPoolWaterGeometryNode.h"
#include "sg_geometry_words.h"

#include <array>
#include <bit>
#include <cstdarg>
#include <cstdio>
#include <random>
#include <string>

namespace {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using mgfx::FaceSlots;
using nGZSceneGraph::cGeometryNode;
using nTSSG::cPoolWaterGeometryNode;
using A = nTSSG::cPoolWaterGeometryNodeAdapters;
using Self = cPoolWaterGeometryNode;

constexpr uint32_t kSize = cPoolWaterGeometryNode::kSize;
constexpr uint32_t kNodeClass = 0x7ba3838c, kMeshClass = 0x9bffc10d, kBoundsClass = 0x1cfeceb8;
constexpr uint32_t kPositionUsage = 0x5b830781, kNormalUsage = 0x3b83078b;

// ---- shared helpers ----
// Edge floats: zeros, ones, infinities, NaN payloads, denormals, large; otherwise small steps, fractions or random bits.
float Pick(std::mt19937 &rng)
{
    static constexpr uint32_t kEdges[] = {
        0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0x40000000, 0x7f800000, 0xff800000,
        0x7fc12345, 0xffc00001, 0x7fa00042, 0x00000001, 0x80400000, 0x41f00000, 0x43695555, 0x7f7fffff,
    };
    switch (rng() % 4) {
    case 0: return std::bit_cast<float>(kEdges[rng() % std::size(kEdges)]);
    case 1: return float(int(rng() % 9) - 3) * 0.5f;
    case 2: return float(rng() % 100000) / 64.0f;
    default: return std::bit_cast<float>(rng());
    }
}
uint32_t PickWord(std::mt19937 &rng) { return std::bit_cast<uint32_t>(Pick(rng)); }
// Mesh sizes: 0, 1 and 2, negatives, a few larger.
int32_t PickCount(std::mt19937 &rng)
{
    static constexpr int32_t kCounts[] = {-2, -1, 0, 1, 2, 3, 4, 5};
    return rng() % 3 == 0 ? int32_t(rng() % 7) : kCounts[rng() % std::size(kCounts)];
}

// A height field of the test's (counted once by the test): 0-5 x 0-5 heights, a cell and its inverse picked.
cHeightField *MakeField(std::mt19937 &rng)
{
    auto *f = new cHeightField;
    f->AddRef();
    const int32_t w = int32_t(rng() % 6), h = int32_t(rng() % 6);
    f->mWidth = w;
    f->mHeight = h;
    f->mHeights.resize(size_t(w * h));
    for (float &x : f->mHeights) x = rng() % 4 ? float(int(rng() % 41) - 20) / 8.0f : Pick(rng);
    f->mCell = Pick(rng);
    f->mInverseCell = rng() % 3 ? float(1 + rng() % 8) : Pick(rng);
    return f;
}
int32_t GridCount(const cHeightField *f) { return f->mWidth * f->mHeight; }
int32_t LatticeCount(const cHeightField *f) { return (2 * f->mHeight - 1) * f->mWidth - f->mHeight + 1; }

// cIVertexFormat: 11 GetStreamSize (value[2]), 15 GetOffsetAny (value[0] the position's, [1] the normal's, [3] others).
constexpr std::array<Slot, 18> MakeFormatSlots()
{
    auto s = FaceSlots<18>();
    s[11] = {1, Ret::Int, true, "GetStreamSize", "u"};
    s[15] = {2, Ret::Int, true, "GetOffsetAny", "ub"};
    return s;
}
constexpr auto kFormatSlots = MakeFormatSlots();
constexpr drawfx::Iface kFormat{"VertexFormat", 18, kFormatSlots.data(), false, drawfx::kTestTable};
uint32_t FormatStride(Fake &self, const uint32_t *) { return self.value[2]; }
uint32_t FormatOffset(Fake &self, const uint32_t *a)
{
    return a[0] == kPositionUsage ? self.value[0] : a[0] == kNormalUsage ? self.value[1] : self.value[3];
}

// The node's static vertex array (cIVertexArray): 15 Lock (the source buffer), 16 Unlock, 18 GetSize (value[0]).
constexpr std::array<Slot, 22> MakeArraySlots()
{
    auto s = FaceSlots<22>();
    s[15] = {3, Ret::Int, true, "Lock", "uuu"};
    s[16] = {0, Ret::Int, true, "Unlock", ""};
    s[18] = {0, Ret::Int, true, "GetSize", ""};
    return s;
}
constexpr auto kArraySlots = MakeArraySlots();
constexpr drawfx::Iface kArray{"VertexArray", 22, kArraySlots.data(), false, drawfx::kTestTable};

constexpr unsigned kBufferBytes = 0x1000;
alignas(16) uint8_t gSrc[kBufferBytes];
alignas(16) uint8_t gDst[kBufferBytes];
uint32_t ArrayLock(Fake &, const uint32_t *) { return P(gSrc); }
uint32_t ArraySize(Fake &self, const uint32_t *) { return self.value[0]; }

void FillSource(std::mt19937 &rng)
{
    for (unsigned i = 0; i < kBufferBytes; i += 4) {
        const uint32_t word = rng() % 3 ? std::bit_cast<uint32_t>(float(int(rng() % 801) - 400) / 16.0f) : PickWord(rng);
        std::memcpy(gSrc + i, &word, 4);
    }
}

// A vertex size and the two offsets (each element three floats inside the vertex; they overlap sometimes).
void PickLayout(std::mt19937 &rng, Fake &format)
{
    const uint32_t stride = rng() % 3 ? 12 + 4 * (rng() % 8) : 12 + rng() % 29;
    format.value[2] = stride;
    format.value[0] = rng() % (stride - 11);
    format.value[1] = rng() % (stride - 11);
    format.value[3] = rng();
}

// A count for a writer: its own formula, the other's, one off, zero or random.
uint32_t PickVertexCount(std::mt19937 &rng, const cHeightField *f, bool lattice)
{
    const int32_t own = lattice ? LatticeCount(f) : GridCount(f), other = lattice ? GridCount(f) : LatticeCount(f);
    switch (rng() % 8) {
    case 0: return uint32_t(other);
    case 1: return uint32_t(own + 1);
    case 2: return uint32_t(own - 1);
    case 3: return rng() % 2 ? 0 : rng() % 64;
    default: return uint32_t(own);
    }
}

void NoteFieldRefs(const cHeightField *f) { drawfx::Note("field refs", f->mRefCount); }

// ---- the makers' world ----
constexpr Slot kFwSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ui"}, {0, Ret::Int, true, "AddRef", ""}, {0, Ret::Int, true, "Release", ""},
    {3, Ret::Int, true, "GetClassObject", "uua"},
};
constexpr drawfx::Iface kFw{"Framework", 4, kFwSlots};

template <unsigned N> using Slots = std::array<Slot, N>;
template <unsigned N> constexpr Slots<N> Unsettled()
{
    Slots<N> r{};
    for (unsigned i = 0; i < N; ++i) r[i] = {0, Ret::Int, false, "", ""};
    return r;
}

// The layers' geometry node: cIGZUnknown's three, then slot 32 AddPart (a builder's cIGeometryBuilder face).
constexpr Slots<33> NodeSlots()
{
    auto r = Unsettled<33>();
    r[0] = {2, Ret::Int, true, "QueryInterface", "ui"};
    r[1] = {0, Ret::Int, true, "AddRef", ""};
    r[2] = {0, Ret::Int, true, "Release", ""};
    r[32] = {1, Ret::Int, true, "AddPart", "a"};
    return r;
}
constexpr auto kNodeSlots = NodeSlots();
constexpr drawfx::Iface kNode{"GeometryNode", 33, kNodeSlots.data()};

// cIIndexedMeshBuilder's own face (sg/cIndexedMeshBuilder.h): the slots the three makers call.
constexpr Slots<46> MeshSlots()
{
    auto r = Unsettled<46>();
    r[0] = {1, Ret::Int, true, "Reset", "b"};
    r[1] = {0, Ret::Int, true, "Finish", ""};
    r[3] = {2, Ret::Int, true, "AddPositions", "uF12"};
    r[5] = {3, Ret::Int, true, "AddTexCoords", "uF8u"};
    r[9] = {1, Ret::Int, true, "AddPosition", "F3"};
    r[10] = {1, Ret::Int, true, "AddNormal", "F3"};
    r[11] = {2, Ret::Int, true, "AddTexCoord", "F2u"};
    r[27] = {1, Ret::Int, true, "SetGroupName", "s"};
    r[28] = {0, Ret::Int, true, "MarkUnknown", ""};
    r[29] = {0, Ret::Int, true, "CommitGroup", ""};
    r[34] = {4, Ret::Int, true, "AddIndices", "buW4u"}; // the layers' strips (4); the lattice's fans read 3 (below)
    r[39] = {2, Ret::Int, true, "AddIndex", "bu"};
    return r;
}
constexpr auto kMeshSlots = MeshSlots();
constexpr drawfx::Iface kMeshFace{"IndexedMeshBuilder", 46, kMeshSlots.data()};
constexpr Slots<46> FanMeshSlots()
{
    auto r = MeshSlots();
    r[34] = {4, Ret::Int, true, "AddIndices", "buW3u"};
    return r;
}
constexpr auto kFanMeshSlots = FanMeshSlots();
constexpr drawfx::Iface kFanMeshFace{"IndexedMeshBuilder", 46, kFanMeshSlots.data()};

// cIBoundingVolumeBuilder's own face: 0 AddName, 1 SetNamedOnly.
constexpr Slots<3> BoundsSlots()
{
    auto r = Unsettled<3>();
    r[0] = {1, Ret::Int, true, "AddName", "s"};
    r[1] = {1, Ret::Int, true, "SetNamedOnly", "b"};
    return r;
}
constexpr auto kBoundsSlots = BoundsSlots();
constexpr drawfx::Iface kBoundsFace{"BoundingVolumeBuilder", 3, kBoundsSlots.data()};

// cIGeometryBuilder (the builders' virtual base): cIGZUnknown's three, 15 SetListener (presence only: the node's face
// is each side's own heap block; the offset is noted by the handler).
constexpr std::array<Slot, 18> MakeBuilderBaseSlots()
{
    auto s = FaceSlots<18>();
    s[15] = {1, Ret::Int, true, "SetListener", "W0"};
    return s;
}
constexpr auto kBuilderBaseSlots = MakeBuilderBaseSlots();
constexpr drawfx::Iface kBuilderBase{"GeometryBuilder", 18, kBuilderBaseSlots.data(), false, drawfx::kTestTable};

struct Builder {
    void *vt;
    const int32_t *vbptr;
    int32_t vbtable[2];
};

struct MakerWorld {
    Fake framework, node, meshFace, boundsFace, meshBase, boundsBase;
    Builder mesh, bounds;
} gw;

uint32_t Quiet(Fake &, const uint32_t *) { return 0; }
void *StandFramework() { return &gw.framework; }

uint32_t Create(Fake &, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    Fake *counted = nullptr;
    void *made = nullptr;
    switch (a[0]) {
    case kNodeClass: counted = &gw.node, made = &gw.node; break;
    case kMeshClass: counted = &gw.meshBase, made = &gw.mesh; break;
    case kBoundsClass: counted = &gw.boundsBase, made = &gw.bounds; break;
    }
    if (!made) return 0;
    ++counted->refs;
    *out = made;
    return 1;
}

void MakeBuilder(Builder &b, Fake &face, Fake &base, uint32_t tag)
{
    face.Embed(&b);
    face.On(1, &Quiet);
    face.On(2, &Quiet);
    b.vbptr = b.vbtable;
    b.vbtable[0] = -4;
    b.vbtable[1] = int32_t(P(&base) - P(&b.vbptr));
    drawfx::AddRange(&b, sizeof b, tag);
}

void BuildBuilders(bool fans)
{
    gw.framework.Reset<kFw>(60);
    gw.framework.On(3, &Create);
    gw.node.Reset<kNode>(61);
    if (fans) gw.meshFace.Reset<kFanMeshFace>(62);
    else gw.meshFace.Reset<kMeshFace>(62);
    gw.boundsFace.Reset<kBoundsFace>(63);
    gw.meshBase.Reset<kBuilderBase>(64);
    gw.boundsBase.Reset<kBuilderBase>(65);
    MakeBuilder(gw.mesh, gw.meshFace, gw.meshBase, 0x7c100000);
    MakeBuilder(gw.bounds, gw.boundsFace, gw.boundsBase, 0x7c200000);
}

void NoteBuilderRefs()
{
    for (const Fake *f : {&gw.node, &gw.meshFace, &gw.boundsFace, &gw.meshBase, &gw.boundsBase})
        drawfx::Note("refs", {f->id, uint32_t(f->refs)});
}

// ---- the node by role (tests/sg_light_snow_fixture.h's, for this class) ----
uint32_t Role(uint32_t word)
{
    if (!word) return 0;
    const uint32_t *col = reinterpret_cast<const uint32_t *const *>(uintptr_t(word))[-1];
    const char *name = reinterpret_cast<const char *>(uintptr_t(col[3])) + 8;
    // The original's RTTI names the class in the global namespace (db/classes.jsonl); ours is nTSSG's: one role.
    static const char *const kNames[] = {"cPoolWaterGeometryNode@nTSSG@@", "cGeometryNode@nGZSceneGraph@@",
                                         "cISGResource@nGZSceneGraph@@", "cPoolWaterGeometryNode@@"};
    for (uint32_t i = 0; i < 4; ++i)
        if (std::strlen(name) > 4 && std::strcmp(name + 4, kNames[i]) == 0) return ((i % 3 + 1) << 16) | col[1];
    return 0xffff0000u | col[1];
}
constexpr uint32_t kVtableWords[] = {0x00, 0x08, 0x14, 0x40, 0x138};
constexpr unsigned kRoles = 5;
void RolesOf(const uint8_t *node, uint32_t *out)
{
    for (unsigned k = 0; k < kRoles; ++k) out[k] = Role(*reinterpret_cast<const uint32_t *>(node + kVtableWords[k]));
}
void NoteRoles(const char *label, const uint8_t *node)
{
    drawfx::Call c;
    c.note = label;
    uint32_t roles[kRoles];
    RolesOf(node, roles);
    c.words.assign(roles, roles + kRoles);
    drawfx::gLog.push_back(std::move(c));
}

// The allocations while a maker runs (outside the harness's bookkeeping): sizes, and the node's roles at each.
struct RoleRecorder {
    static constexpr int kMax = 24;
    struct Block {
        uint32_t size;
        uint32_t roles[kRoles];
    };
    static inline Block sBlocks[kMax];
    static inline int sCount = 0;
    static inline DWORD sThread = 0;
    static inline uint8_t *sNode = nullptr;
    static void *__cdecl Take(size_t size)
    {
        void *const block = std::malloc(size ? size : 1);
        if (GetCurrentThreadId() != sThread || difftest::InsideNotCounted()) return block;
        if (!sNode && size == kSize) {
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
    RoleRecorder()
    {
        {
            difftest::NotCounted bookkeeping;
            if (!drawfx::gLog.guesses.capacity()) drawfx::gLog.guesses.reserve(drawfx::kGuessReserve);
            drawfx::gLog.reserve(drawfx::gLog.size() + 4096);
        }
        sCount = 0;
        sNode = nullptr;
        sThread = GetCurrentThreadId();
    }
    ~RoleRecorder() { sThread = 0; }
    static void Note(const char *label)
    {
        difftest::NotCounted bookkeeping;
        drawfx::Call c;
        c.note = label;
        c.words.push_back(uint32_t(sCount));
        for (int i = 0; i < sCount && i < kMax; ++i) {
            c.words.push_back(sBlocks[i].size);
            c.words.insert(c.words.end(), sBlocks[i].roles, sBlocks[i].roles + kRoles);
        }
        drawfx::gLog.push_back(std::move(c));
    }
};

uint8_t *gNode = nullptr; // the node under test once made (the recorder's while a maker runs)
uint32_t Connect(Fake &self, const uint32_t *a)
{
    self.value[0] = a[1];
    const uint8_t *const node = gNode ? gNode : RoleRecorder::sNode;
    if (node) {
        drawfx::Note("connection at", a[1] - P(node));
        NoteRoles("roles at connection", node);
    }
    return 0;
}
// SetListener: where in the node the listener points (or 0x7fffffff when not in it), and the node's stage.
uint32_t SetListener(Fake &, const uint32_t *a)
{
    const uint8_t *const node = gNode ? gNode : RoleRecorder::sNode;
    const uint32_t at = a[0] && node && a[0] - P(node) < kSize ? a[0] - P(node) : a[0] ? 0x7fffffff : 0xffffffff;
    drawfx::Note("listener at", at);
    if (node) NoteRoles("roles at listener", node);
    return a[0];
}

// Each word's kind: tests/sg_light_snow_fixture.h's cGeometryNode part, then the field ('F': whether it is the test's),
// the kind, the vtordisp and the virtual base's vtable (by role).
constexpr char kWordKinds[] = "xuxauxuu"      // +0x00 .. +0x1c
                              "uuuu"          // +0x20 the part's key
                              "xuah"          // +0x30 vbptr, name, segment, flags
                              "xau"           // +0x40 render face, subsets head, size
                              "uuuvvuuuuuu"   // +0x4c render info
                              "vvvvvv"        // +0x78 elements, +0x84 records
                              "uvua"          // +0x90 .. +0x9c
                              "vvvvvv"        // +0xa0 records24, +0xac bounds
                              "aaaa"          // +0xb8 .. +0xc4
                              "vvvvvv"        // +0xc8 listeners, +0xd4 parts
                              "a"             // +0xe0 container
                              "uuuu"          // +0xe4 key
                              "vvvvvvvvvvvv"  // +0xf4 .. +0x118 vectors
                              "uh"            // +0x124 flags, ready bytes
                              "Fuux";         // +0x12c field, kind, vtordisp, virtual base
static_assert(sizeof(kWordKinds) - 1 == kSize / 4, "a kind per word");

void NoteWords(const char *label, const uint8_t *node, const cHeightField *field)
{
    std::vector<uint32_t> words;
    const uint32_t *word = reinterpret_cast<const uint32_t *>(node);
    for (unsigned k = 0; k < kSize / 4; ++k) {
        switch (kWordKinds[k]) {
        case 'u': words.push_back(word[k]); break;
        case 'a': words.push_back(Ptr(word[k])); break;
        case 'h': words.push_back(word[k] & 0xffff); break;
        case 'v': words.push_back(word[k] != 0); break;
        case 'F': words.push_back(word[k] == P(field) ? 1 : word[k] ? 2 : 0); break;
        default: break;
        }
    }
    const int32_t *vbtable = *reinterpret_cast<const int32_t *const *>(node + 0x30);
    words.insert(words.end(), {uint32_t(vbtable[0]), uint32_t(vbtable[1])});
    uint32_t roles[kRoles];
    RolesOf(node, roles);
    words.insert(words.end(), roles, roles + kRoles);
    mgfx::EmitChunks(label, words);
}

void NoteMgfxRefs(const char *label)
{
    drawfx::Call r;
    r.note = label;
    for (const Fake *f : {&mgfx::w.graphics, &mgfx::w.device, &mgfx::w.director, &mgfx::w.container, &mgfx::w.resource})
        r.words.push_back(uint32_t(f->refs));
    for (const Fake &f : mgfx::w.objects) r.words.push_back(uint32_t(f.refs));
    drawfx::gLog.push_back(std::move(r));
}

void BuildMakers(uint32_t seed, drawfx::Cells &cells, bool fans)
{
    mgfx::Build(seed, cells);
    mgfx::w.graphics.On(8, &Connect);
    mgfx::w.graphics.On(9, &Connect);
    BuildBuilders(fans);
    gw.meshBase.On(15, &SetListener);
    gw.boundsBase.On(15, &SetListener);
    gNode = nullptr;
    RoleRecorder::sNode = nullptr;
}

// ---- the render world ----
struct RenderFakes : rwfx::RenderWorld {
    Fake format, array, declarationB;
} gr;

// cRZString::Sprintf (ours, verified): the format and the text, logged; the string gets the text.
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[512];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof text, fmt, args);
    va_end(args);
    {
        difftest::NotCounted bookkeeping;
        drawfx::Call c;
        c.note = "sprintf";
        c.text = std::string(fmt) + '\x1f' + text + '\x1f';
        drawfx::gLog.push_back(std::move(c));
    }
    self->mString = text;
    return self;
}

} // namespace

// The two writers direct, on a node buffer whose only member read is the field.
DIFF_TEST(SG_PoolWaterNode_Writers, 0xcbcde0)
{
    using WriteFn = void(__fastcall *)(Self *, void *, const uint8_t *, uint8_t *, uint32_t, uint32_t,
                                       nGZGraphic4::cIVertexFormat *);
    static Fake format;
    alignas(8) static uint8_t node[kSize];
    unsigned written[2] = {}, skipped[2] = {};
    sgfx::CheckSides(ctx, "writers", 480, [](uint32_t, drawfx::Cells &) { format.Reset<kFormat>(700); },
                     [&](bool original, std::mt19937 &rng) {
                         cHeightField *const field = MakeField(rng);
                         std::memset(node, 0x5c, sizeof node);
                         reinterpret_cast<Self *>(node)->mField = field;
                         for (int step = 0; step < 2; ++step) {
                             const bool lattice = rng() % 2 != 0;
                             format.On(11, &FormatStride);
                             format.On(15, &FormatOffset);
                             PickLayout(rng, format);
                             const uint32_t stride = format.value[2];
                             const uint32_t count = PickVertexCount(rng, field, lattice);
                             FillSource(rng);
                             std::memset(gDst, 0xcd, sizeof gDst);
                             drawfx::Note("args", {uint32_t(lattice), uint32_t(field->mWidth), uint32_t(field->mHeight),
                                                   stride, format.value[0], format.value[1], count});
                             const WriteFn fn = lattice ? (original ? ctx.Original<WriteFn>(0xcbd070) : &A::WriteLatticeHeights)
                                                        : (original ? ctx.Original<WriteFn>(0xcbcde0) : &A::WriteGridHeights);
                             fn(reinterpret_cast<Self *>(node), nullptr, gSrc, gDst, stride, count,
                                reinterpret_cast<nGZGraphic4::cIVertexFormat *>(&format));
                             const bool matches = int32_t(count) == (lattice ? LatticeCount(field) : GridCount(field));
                             if (!original) ++(matches && count ? written : skipped)[lattice];
                             std::vector<uint32_t> words;
                             const size_t bytes = std::min<size_t>(kBufferBytes, (size_t(count % 0x400) + 2) * stride) & ~size_t(3);
                             mgfx::Bits(words, gDst, bytes);
                             mgfx::EmitChunks("written", words);
                         }
                         NoteFieldRefs(field);
                         field->Release();
                     });
    for (unsigned k = 0; k < 2; ++k)
        if (written[k] < 40 || skipped[k] < 40) ctx.Fail("writer %u: written %u, skipped %u", k, written[k], skipped[k]);
}

// The grid and lattice makers, then the node's end four ways.
DIFF_TEST(SG_PoolWaterNode_Makers, 0xcbc4d0)
{
    mgfx::Scope scope;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    using MakeFn = void(__cdecl *)(int32_t, int32_t, float, cHeightField *, cIGZUnknown **);
    using Deleting = Self *(__fastcall *)(Self *, void *, uint32_t);
    using SlotDelete = void *(__thiscall *)(void *, uint32_t);
    static constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff};
    unsigned makers[2] = {}, modes[4] = {}, freedBlocks = 0, keptBlocks = 0;
    for (int pass = 0; pass < 2; ++pass) {
        const bool lattice = pass == 1;
        sgfx::CheckSides(
            ctx, lattice ? "lattice" : "grid", 200,
            [lattice](uint32_t seed, drawfx::Cells &cells) { BuildMakers(seed, cells, lattice); },
            [&](bool original, std::mt19937 &rng) {
                cHeightField *const field = rng() % 4 ? MakeField(rng) : nullptr;
                const int32_t width = PickCount(rng), height = PickCount(rng);
                const float cell = Pick(rng);
                drawfx::Note("args", {uint32_t(width), uint32_t(height), std::bit_cast<uint32_t>(cell), uint32_t(field != nullptr)});
                const MakeFn make = lattice ? (original ? ctx.Original<MakeFn>(0xcbc800) : &Self::MakeLattice)
                                            : (original ? ctx.Original<MakeFn>(0xcbc4d0) : &Self::MakeGrid);
                if (!original) ++makers[lattice];
                cIGZUnknown *out = reinterpret_cast<cIGZUnknown *>(uintptr_t(0x5a5a5a5a));
                uint8_t *base;
                {
                    RoleRecorder recorder;
                    make(width, height, cell, field, &out);
                    base = RoleRecorder::sNode;
                }
                RoleRecorder::Note("allocations");
                if (!base) {
                    ctx.Fail("no node allocated");
                    return;
                }
                gNode = base;
                RoleRecorder::sNode = nullptr;
                drawfx::AddRange(base, kSize, sgfx::kNodeTag);
                drawfx::Note("out at", P(out) - P(base));
                NoteWords("made", base, field);
                NoteBuilderRefs();
                if (field) NoteFieldRefs(field);

                const unsigned mode = rng() % 4;
                drawfx::Note("mode", mode);
                if (!original) ++modes[mode];
                drawfx::gLog.reserve(drawfx::gLog.size() + 256); // no log growth inside the delete window
                shape::DeleteRecorder deletes;
                bool keep = false;
                if (mode == 0) {
                    deletes.Begin();
                    const uint32_t r = out->Release();
                    deletes.End();
                    drawfx::Note("released", r);
                } else {
                    uint32_t flags = kFlags[rng() % 8];
                    if (rng() % 4) flags |= 1u;
                    drawfx::Note("flags", flags);
                    void *r;
                    deletes.Begin();
                    if (mode == 1) {
                        const Deleting deleting = original ? ctx.Original<Deleting>(0xcbb9f0) : &A::DeletingDestruct;
                        r = deleting(reinterpret_cast<Self *>(base), nullptr, flags);
                    } else {
                        uint8_t *const face = base + (mode == 2 ? 0 : 0x14);
                        const SlotDelete fn = (*reinterpret_cast<SlotDelete *const *>(face))[mode == 2 ? 50 : 12];
                        r = fn(face, flags);
                    }
                    deletes.End();
                    drawfx::Note("deleted", P(r) - P(base));
                    keep = !(flags & 1);
                }
                gNode = nullptr;
                rwfx::NoteDeletes(deletes, base);
                if (deletes.Overflowed()) ctx.Fail("mode %u: more than %d deletes", mode, shape::DeleteRecorder::kMax);
                if (deletes.Deleted(base) == keep) ctx.Fail("mode %u: the node %s", mode, keep ? "deleted" : "kept");
                if (keep) {
                    NoteRoles("roles after", base);
                    std::free(base);
                    if (!original) ++keptBlocks;
                } else if (!original) {
                    ++freedBlocks;
                }
                deletes.Release();
                NoteBuilderRefs();
                NoteMgfxRefs("fake refs");
                if (field) {
                    NoteFieldRefs(field);
                    field->Release();
                }
            });
        mgfx::w.manager.Drop();
    }
    if (makers[0] < 100 || makers[1] < 100 || freedBlocks < 40 || keptBlocks < 20)
        ctx.Fail("paths: makers %u %u, freed %u, kept %u", makers[0], makers[1], freedBlocks, keptBlocks);
    for (unsigned k = 0; k < 4; ++k)
        if (modes[k] < 40) ctx.Fail("mode %u hit %u times", k, modes[k]);
}

// Render through its hook entry on a node of ours (the original body reads the node's members and calls its own
// writers; the faces' dispatch is the makers' vtables, covered by slot accounting).
DIFF_TEST(SG_PoolWaterNode_Render, 0xcbda00)
{
    mgfx::Scope scope;
    using RenderFn = uint32_t(__fastcall *)(void *, void *, uint32_t, nGZSceneGraph::cGeometryRenderContext *, uint32_t,
                                            uint32_t);
    static constexpr uint32_t kHardware[] = {0, 1, 0x80, 0xff, 0x100, 0xffffff00, 0x12345601};
    static constexpr int32_t kKinds[] = {1, 2, 1, 2, 0, 3};
    unsigned drawn[2] = {}, missed = 0, other = 0;
    sgfx::CheckSides(
        ctx, "render", 480,
        [](uint32_t seed, drawfx::Cells &cells) {
            mgfx::Build(seed, cells);
            std::mt19937 rng(seed * 2654435761u + 29);
            gr.ResetFakes(rng, 808);
            gr.ResetBuffers(0x76000000, 0x75000000);
            gr.declarationB.Reset<devfx::kDeclaration>(815);
            gr.format.Reset<kFormat>(816);
            gr.format.On(11, &FormatStride);
            gr.format.On(15, &FormatOffset);
            gr.array.Reset<kArray>(817);
            gr.array.On(15, &ArrayLock);
            gr.array.On(18, &ArraySize);
            for (Fake *d : {&gr.declaration, &gr.declarationB}) {
                d->On(12, &devfx::DeclarationFormat);
                d->value[0] = P(&gr.format);
            }
        },
        [&](bool original, std::mt19937 &rng) {
            cHeightField *const field = MakeField(rng);
            const int32_t kind = kKinds[rng() % std::size(kKinds)];
            auto *const node = new cPoolWaterGeometryNode(field, kind);
            uint8_t *const base = reinterpret_cast<uint8_t *>(static_cast<cGeometryNode *>(node));
            drawfx::AddRange(base, kSize, sgfx::kNodeTag);
            node->mElements.reserve(3);
            const unsigned elements = 1 + rng() % 3;
            for (unsigned i = 0; i < elements; ++i) {
                node->mElements.emplace_back();
                nGZSceneGraph::cGeometryNodeElement &e = node->mElements.back();
                for (uint32_t &x : ElementWords(e)) x = rng() % 2 ? rng() % 64 : rng();
                e.mPrimitiveType = rng() % 8;
                e.mFirstIndex = rng() % 2 ? rng() % 64 : rng();
                for (uint32_t *x : {&e.mBaseVertex, &e.mStateBlockBaseVertex, &e.mStride0, &e.mStride1}) *x = rng();
                for (int k : {1, 3}) {
                    Fake &d = (k == 1) == (rng() % 4 != 0) ? gr.declaration : gr.declarationB;
                    ++d.refs;
                    e.mRefs[k].mPtr = reinterpret_cast<cIGZUnknown *>(&d);
                }
                if (rng() % 3) {
                    Fake &o = mgfx::w.objects[rng() % mgfx::kObjects];
                    ++o.refs;
                    e.mRefs[5].mPtr = reinterpret_cast<cIGZUnknown *>(&o);
                }
            }
            {
                Fake &o = mgfx::w.objects[rng() % mgfx::kObjects];
                ++o.refs;
                node->mIndexArray.mPtr = reinterpret_cast<cIGZUnknown *>(&o);
                ++gr.array.refs;
                node->mVertexArray.mPtr = reinterpret_cast<cIGZUnknown *>(&gr.array);
            }
            for (int step = 0; step < 3; ++step) {
                PickLayout(rng, gr.format);
                const uint32_t stride = gr.format.value[2];
                const bool lattice = kind == 2 || (kind != 1 && rng() % 2);
                uint32_t count = PickVertexCount(rng, field, lattice);
                if (count * stride > kBufferBytes - stride) count = rng() % (kBufferBytes / stride - 1);
                const uint32_t size = count * stride + (rng() % 4 == 0 ? rng() % stride : 0);
                gr.array.value[0] = size;
                static constexpr int32_t kSlack[] = {-1, 0, 0, 1, 0x100, -0x100};
                const int32_t slack = kSlack[rng() % std::size(kSlack)];
                for (Fake &d : gr.dynamics) {
                    d.value[0] = uint32_t(int32_t(count * stride) + slack);
                    d.value[1] = rng() % 64;
                }
                FillSource(rng);
                std::memset(gr.dynamicLock, 0xcd, sizeof gr.dynamicLock);
                const uint32_t index = rng() % elements;
                const uint32_t hardware = kHardware[rng() % std::size(kHardware)];
                const uint32_t flag = rng() % 2 ? rng() : 0;
                drawfx::Note("render", {index, hardware, flag, stride, gr.format.value[0], gr.format.value[1], size,
                                        uint32_t(slack)});
                char mark[32];
                std::snprintf(mark, sizeof mark, "step %d", step);
                sgfx::MarkStep(ctx, mark);
                const uint32_t first =
                    (original ? ctx.Original<RenderFn>(0xcbda00) : &A::Render)(base + 0x40, nullptr, index, gr.Context(),
                                                                                hardware, flag);
                drawfx::Note("first", first);
                const bool fits = int32_t(count * stride) + slack >= int32_t(count * stride);
                if (!original) {
                    if (!fits) ++missed;
                    else if (kind == 1 || kind == 2) ++drawn[kind - 1];
                    else ++other;
                }
                const unsigned k = (hardware & 0xff) ? 0 : 1;
                std::vector<uint32_t> words;
                mgfx::Bits(words, gr.dynamicLock[k], std::min<uint32_t>(kBufferBytes, size + 16) & ~3u);
                mgfx::EmitChunks("drawn", words);
            }
            {
                difftest::FreeRecorder freed;
                delete node;
                freed.Stop();
            }
            NoteMgfxRefs("fake refs");
            drawfx::Note("render refs", {uint32_t(gr.declaration.refs), uint32_t(gr.declarationB.refs),
                                         uint32_t(gr.array.refs), uint32_t(gr.format.refs)});
            NoteFieldRefs(field);
            field->Release();
        });
    mgfx::w.manager.Drop();
    if (drawn[0] < 40 || drawn[1] < 40 || missed < 40 || other < 20)
        ctx.Fail("drawn %u / %u, missed %u, other kinds %u", drawn[0], drawn[1], missed, other);
}

DIFF_TEST(SG_PoolWaterNode_Layers, 0xcbc120)
{
    using Fn = void(__cdecl *)(int32_t, int32_t, float, int32_t, cIGZUnknown **);
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    shape::StandIn sprintfStand(0x1ad6f7u, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    unsigned layered = 0;
    sgfx::CheckSides(ctx, "layers", 320, [](uint32_t, drawfx::Cells &) { BuildBuilders(false); },
                     [&](bool original, std::mt19937 &rng) {
                         static constexpr int32_t kMorphs[] = {-2, -1, 0, 1, 2, 3, 5, 8};
                         const int32_t morphs = kMorphs[rng() % std::size(kMorphs)];
                         const int32_t width = PickCount(rng), height = PickCount(rng);
                         const float cell = Pick(rng);
                         drawfx::Note("args", {uint32_t(width), uint32_t(height), std::bit_cast<uint32_t>(cell),
                                               uint32_t(morphs)});
                         if (!original && morphs > 0) ++layered;
                         void *made = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
                         (original ? ctx.Original<Fn>(0xcbc120) : &nTSSG::MakePoolWaterLayers)(
                             width, height, cell, morphs, reinterpret_cast<cIGZUnknown **>(&made));
                         drawfx::Note("out", drawfx::Norm(P(made)));
                         NoteBuilderRefs();
                     });
    if (layered < 100) ctx.Fail("layered %u", layered);
}
