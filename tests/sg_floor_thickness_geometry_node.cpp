// nTSSG::cFloorThicknessGeometryNode and cFloorTilePiece (lane 261208u, src/sg/cFloorThicknessGeometryNode.cpp) against
// the original. The world is the light snow node's (tests/sg_light_snow_fixture.h: graphic system, device, director,
// listeners, the world DB, the vertex formats manager, the two static arrays; WithGroundHeight 0x7dddc0 stood in on both
// sides), with this node's own vertex format answers (GetTotalElementCount, FindElementAny, GetElementOffset).
//
//   SG_FloorThick_Construct  the factory 0x2f3b70 (constructor 0x2f2750 inside), the constructor on a raw buffer with
//                            the destructor 0x2f2dc0 or the deleting destructor 0x2f2f80, over filled members.
//   SG_FloorThick_Faces      QueryInterface 0x2f4280 through all six faces and direct, GetTypeInfo 0x2f4ed0, Write
//                            0x2f5280, Read (the shared body 0x2ef8a0 on the original side), AddRef / Release, SetLevel.
//   SG_FloorThick_Piece      the piece's constructor 0x2f29a0 and deleting destructor 0x2f2fb0, Perpendicular 0x2f4230,
//                            OrderEdge 0x2f41a0, ClassId 0x2f3be0.
//   SG_FloorThick_Ops        a random script of Initialize 0x2f3c00, AddTiles 0x2f4680, RemoveTiles 0x2f4330, Clear
//                            0x2f3420, Update 0x2f4f70, Rebuild 0x2f3080, SetLevel, and the helpers direct: BuildSubsets
//                            0x2f3000, BuildArrays 0x2f3200, Regenerate 0x2f3480, BuildSubsetGeometry 0x2f3540,
//                            AddSubset 0x2f35c0, AddElement 0x2f3880, AppendPiece 0x2f3e50, CopyIndices 0x2f3ff0,
//                            CopyVertices 0x2f4020, RemovePiece 0x2f43d0, AddPiece 0x2f4780, ToggleEdges 0x2f4fa0,
//                            ValidateIndices 0x2f5170.
//
// Narrowings (as the game's callers keep them): a lot of 1-3 x 1-3 tiles (the fixture's static locks hold every strip of
// it); Initialize before any other operation (the build needs the vertex format); BuildArrays direct only with elements
// built (it ends by checking indices against the first element) and with counts that fit the locks; ValidateIndices
// likewise, also over elements and indices made to disagree; edge points finite (OrderEdge and the edge set order on
// ordinary floats); a piece is built for quadrants 0-5. RemovePiece only meets tiles whose subset holds them (the node's
// own invariant). The format's element offsets are per-seed word-aligned values keeping each field inside the 0x20-byte
// vertex. The face slots are hooked at the bodies the game's vtordisp thunks jump to, so no entry takes an unadjusted
// face. Create's allocation failure (the original tests for null) is not reachable with our throwing new.
// The constructor's mostDerived flag is always 1 (the factory is the original's only caller, so 0 is unreachable).
// WithGroundHeight 0x7dddc0 is stood in on both sides, so ground heights are the stand-in's. Vertex and index counts
// fit the fixture's static locks on every path that builds the arrays.
#include "sg_light_snow_fixture.h"

#include <algorithm>

#include "sg/cFloorThicknessGeometryNode.h"
#include "sg/cGeometryDataContainerClass.h"
#include "vt_pairs.h"

namespace {

using namespace lsfx;
using namespace nGZSceneGraph;
using nGZCompGeom::BoundBox;
using nGZCompGeom::Vec3;
using nTSSG::cFloorThicknessGeometryNode;
using nTSSG::cFloorThicknessSubset;
using nTSSG::cFloorTilePiece;
using nTSSG::FloorEdge;
using nTSSG::FloorThicknessVertex;
using nTSSG::FloorTileMask;
using nTSSG::FloorTriangle;
using Self = cFloorThicknessGeometryNode;
using F = nTSSG::cFloorThicknessGeometryNodeAdapters;
using Iface = nTSSG::cIFloorThicknessGeometryNode;
using TileQ = worlditer::TileCoordQuadrant;

constexpr uint32_t kThickFactory = 0x2f3b70;
constexpr uint32_t kThickSize = Self::kSize;
constexpr uint32_t kThickFace = 0x154;
const char *const kNames[] = {"floor_wood", "floor_tile", "Carpet", "carpet", "a_rather_long_floor_pattern_name"};
constexpr unsigned kNameCount = 5;

// ---- the vertex format ----
constexpr std::array<Slot, 18> MakeThickFormatSlots()
{
    auto s = mgfx::MakeFormatSlots();
    s[9] = {3, Ret::Int, true, "FindElementAny", "aub"};
    s[13] = {2, Ret::Int, true, "GetElementOffset", "ub"};
    return s;
}
constexpr auto kThickFormatSlots = MakeThickFormatSlots();
constexpr drawfx::Iface kThickFormat{"VertexFormat", 18, kThickFormatSlots.data(), false, drawfx::kTestTable};

uint32_t gOffsetSalt = 0;
uint32_t FindAny(Fake &, const uint32_t *a)
{
    auto *e = reinterpret_cast<uint8_t *>(uintptr_t(a[0]));
    std::memset(e, 0x5a, 16);
    std::memcpy(e, &a[1], 4);
    e[13] = uint8_t(Hash(23, {gOffsetSalt, a[1]}) % 16);
    return a[0];
}
uint32_t ElementOffset(Fake &, const uint32_t *a) { return Hash(22, {gOffsetSalt, a[0], a[1] & 0xff}) % 6 * 4; }

// ---- the build ----
void ThickBuild(uint32_t seed, drawfx::Cells &cells)
{
    lsfx::Build(seed, cells);
    std::mt19937 rng(seed * 747796405u + 11);
    s.width = 1 + rng() % 3;
    s.height = 1 + rng() % 3;
    gOffsetSalt = rng();
    for (unsigned i = 0; i < mgfx::kFormats; ++i) {
        Fake &f = mgfx::w.formats[i];
        const uint32_t kept[4] = {f.value[0], f.value[1], f.value[2], f.value[3]};
        f.Reset<kThickFormat>(700 + i);
        std::copy(kept, kept + 4, f.value);
        f.On(2, &mgfx::HeldRelease);
        f.On(4, &mgfx::FormatStreamCount);
        f.On(6, &mgfx::FormatElementCount);
        f.On(7, &mgfx::FormatElement);
        f.On(9, &FindAny);
        f.On(11, &mgfx::FormatStreamSize);
        f.On(13, &ElementOffset);
    }
    // The static arrays' Create fails for an eighth of the seeds each (BuildArrays' two throws).
    for (Fake &f : s.statics) f.value[0] = rng() % 8 != 0;
    sgfx::gReader.fake.Settle<23, 1>("u");
    sgfx::gReader.fake.Settle<24, 2>("ua");
    sgfx::gReader.fake.On(24, &sgfx::detail::ReaderRef);
    for (const char *t : kNames) sgfx::gPool.Handle(t);
}

// ---- the node ----
inline Self *ThickOf(void *base) { return static_cast<Self *>(NodeOf(base)); }
Iface *ThickFace(uint8_t *base) { return reinterpret_cast<Iface *>(base + kThickFace); }
cIGZPersistSerializableReferent *Persist(uint8_t *base)
{
    return reinterpret_cast<cIGZPersistSerializableReferent *>(base + 8);
}
cISGResource *Resource(uint8_t *base) { return static_cast<cISGResource *>(NodeOf(base)); }
constexpr uint32_t kFaces[] = {0x00, 0x08, 0x14, 0x40, kThickFace, 0x15c};
cIGZUnknown *FaceOf(uint8_t *base, unsigned via) { return reinterpret_cast<cIGZUnknown *>(base + kFaces[via % 6]); }

uint32_t ThickRole(uint32_t word)
{
    if (!word) return 0;
    const uint32_t *col = reinterpret_cast<const uint32_t *const *>(uintptr_t(word))[-1];
    const char *name = reinterpret_cast<const char *>(uintptr_t(col[3])) + 8;
    static const char *const kRoles[] = {"cFloorThicknessGeometryNode@nTSSG@@", "cGeometryNode@nGZSceneGraph@@",
                                         "cIFloorThicknessGeometryNode@nTSSG@@", "cISGResource@nGZSceneGraph@@"};
    for (uint32_t i = 0; i < 4; ++i)
        if (std::strlen(name) > 4 && std::strcmp(name + 4, kRoles[i]) == 0) return ((i + 1) << 16) | col[1];
    return 0xffff0000u | col[1];
}

// Each word's kind: the cGeometryNode part as the snow node's, then this class's members.
constexpr char kThickKinds[] = "xuxauxuu"      // +0x00 .. +0x1c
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
                               "u"             // +0x12c level
                               "a"             // +0x130 format
                               "vu"            // +0x134 subsets
                               "vu"            // +0x13c tiles
                               "vu"            // +0x144 edges
                               "b"             // +0x14c changed
                               "uxux";         // +0x150 vtordisp, face, vtordisp, face
static_assert(sizeof(kThickKinds) - 1 == kThickSize / 4, "a kind per word");

void ThickWords(const char *label, const uint8_t *node)
{
    std::vector<uint32_t> words;
    const uint32_t *word = reinterpret_cast<const uint32_t *>(node);
    for (unsigned k = 0; k < kThickSize / 4; ++k) {
        switch (kThickKinds[k]) {
        case 'u': words.push_back(word[k]); break;
        case 'a': words.push_back(Ptr(word[k])); break;
        case 'h': words.push_back(word[k] & 0xffff); break;
        case 'b': words.push_back(word[k] & 0xff); break;
        case 'v': words.push_back(word[k] != 0); break;
        default: break;
        }
    }
    const int32_t *vbtable = *reinterpret_cast<const int32_t *const *>(node + 0x30);
    words.insert(words.end(), {uint32_t(vbtable[0]), uint32_t(vbtable[1]), uint32_t(vbtable[2])});
    for (uint32_t off : kFaces) words.push_back(ThickRole(*reinterpret_cast<const uint32_t *>(node + off)));
    mgfx::EmitChunks(label, words);
}

void PieceWords(std::vector<uint32_t> &words, const cFloorTilePiece *piece)
{
    mgfx::Bits(words, piece->mVertices, sizeof piece->mVertices);
    mgfx::Bits(words, piece->mIndices, sizeof piece->mIndices);
}

void SubsetWords(std::vector<uint32_t> &words, const cFloorThicknessSubset &g)
{
    words.insert(words.end(), {uint32_t(g.mVertices.size()), uint32_t(g.mIndices.size()), uint32_t(g.mPieces.size())});
    mgfx::Bits(words, g.mVertices.data(), uint32_t(g.mVertices.size() * sizeof(FloorThicknessVertex)));
    for (uint16_t i : g.mIndices) words.push_back(i);
    for (const auto &p : g.mPieces) {
        words.insert(words.end(), {uint32_t(p.first.x), uint32_t(p.first.y), uint32_t(p.first.quadrant),
                                   reinterpret_cast<const uint32_t *>(p.second.mPtr)[1]});
        PieceWords(words, p.second.mPtr);
    }
}

// The members through the layout.
void ThickContents(const char *label, uint8_t *node)
{
    Self *const n = ThickOf(node);
    std::vector<uint32_t> words;
    for (const auto &entry : n->mSubsetMap) {
        sgfx::NoteText("subset", entry.first.c_str());
        SubsetWords(words, entry.second);
    }
    words.push_back(0xeeee);
    for (const auto &t : n->mTiles) {
        words.insert(words.end(), {uint32_t(t.first.x), uint32_t(t.first.y), uint32_t(t.first.quadrant)});
        sgfx::NoteText("tile", t.second.c_str());
    }
    words.push_back(0xeeee);
    for (const FloorEdge &e : n->mEdges) mgfx::Bits(words, &e, sizeof e);
    words.push_back(0xeeee);
    for (const auto &e : n->mElements) {
        for (unsigned k = 0; k < 13; ++k) words.push_back(k == 3 ? Ptr(ElementWords(e)[3]) : ElementWords(e)[k]);
        words.insert(words.end(), {e.mPrepared, e.mGroup, uint32_t(e.mIndices.size()), e.mPrimitiveType, e.mFirstIndex});
        words.insert(words.end(), {e.mBaseVertex, e.mStateBlockBaseVertex, e.mStride0, e.mStride1});
        for (const auto &r : e.mRefs) words.push_back(Ptr(r.mPtr));
        NoteCellText("element name", e.mName.mCell.mValue);
    }
    words.push_back(0xeeee);
    for (const auto &entry : n->mSubsets) {
        NoteCellText("subset cell", entry.first.mCell.mValue);
        words.push_back(entry.second);
    }
    words.push_back(0xeeee);
    for (const auto &r : n->mRecords) words.insert(words.end(), {Ptr(r.mRef.mPtr), r.mVertexCount, r.mBaseVertex, r.mStream1Start});
    words.push_back(0xeeee);
    for (const auto &r : n->mBoundingBoxes) mgfx::Bits(words, &r, sizeof r);
    words.push_back(uint32_t(n->mBounds.size()));
    words.insert(words.end(), InfoWords(n->mRenderInfo), InfoWords(n->mRenderInfo) + 11);
    mgfx::EmitChunks(label, words);
}

// The static locks as far as the creates asked.
void ThickLocks(const char *label)
{
    std::vector<uint32_t> words;
    const uint32_t vertexBytes = std::min<uint32_t>(s.statics[0].value[2], lsfx::kVertexLockBytes);
    const uint32_t indexBytes = std::min<uint32_t>(s.statics[1].value[2], lsfx::kIndexLockEntries * 2);
    mgfx::Bits(words, s.vertexLock, vertexBytes & ~3u);
    words.push_back(0xeeee);
    mgfx::Bits(words, s.indexLock, indexBytes & ~3u);
    if (indexBytes & 2) words.push_back(s.indexLock[indexBytes / 2 - 1]);
    mgfx::EmitChunks(label, words);
}

using ThickFactory = Iface *(__cdecl *)();
uint8_t *ThickMake(difftest::Context &ctx, bool original)
{
    Iface *face = original ? ctx.Original<ThickFactory>(kThickFactory)() : Self::Create();
    uint8_t *const base = reinterpret_cast<uint8_t *>(face) - kThickFace;
    drawfx::AddRange(base, kThickSize, sgfx::kNodeTag);
    gNode = base;
    drawfx::Note("count", {CountOf(base), face->AddRef()});
    return base;
}
void ThickDrop(uint8_t *base)
{
    difftest::FreeRecorder freed;
    const uint32_t r = FaceOf(base, 4)->Release();
    gNode = nullptr;
    freed.Stop();
    size_t sizes[256];
    const size_t n = freed.SortedSizes(sizes, 256);
    drawfx::Call c;
    c.note = "freed";
    c.words.push_back(r);
    for (size_t i = 0; i < n; ++i) c.words.push_back(uint32_t(sizes[i]));
    drawfx::gLog.push_back(std::move(c));
    NoteRefs("fake refs");
    sgfx::gPool.NoteCounts();
    sgfx::gResources.NoteRefs();
}

// A tile mask in the lot: (x, y), any level (not read), 1-4 quadrant bits, junk in the pad bytes.
FloorTileMask RandomMask(std::mt19937 &rng)
{
    FloorTileMask m{};
    m.x = int32_t(rng() % uint32_t(s.width));
    m.y = int32_t(rng() % uint32_t(s.height));
    m.level = int32_t(rng() % 4);
    m.mask = uint8_t(rng() % 3 == 0 ? 0xf : 1u << (rng() % 4));
    if (rng() % 4 == 0) m.mask |= uint8_t(1u << (rng() % 4));
    if (rng() % 8 == 0) m.mask = uint8_t(rng());
    m.pad[0] = uint8_t(rng());
    return m;
}
FloorTriangle RandomTriangle(std::mt19937 &rng)
{
    return {int32_t(rng() % uint32_t(s.width)), int32_t(rng() % uint32_t(s.height)), int32_t(rng() % 4)};
}

void AddSome(uint8_t *base, std::mt19937 &rng, unsigned count)
{
    for (unsigned k = 0; k < count; ++k) {
        const FloorTileMask m = RandomMask(rng);
        ThickFace(base)->AddTiles(&m, kNames[rng() % kNameCount]);
    }
}

} // namespace

DIFF_TEST(SG_FloorThick_Construct, kThickFactory)
{
    Scope scope;
    using Construct = Self *(__fastcall *)(Self *, void *, uint32_t);
    using Destruct = void(__fastcall *)(Self *, void *);
    using Deleting = Self *(__fastcall *)(Self *, void *, uint32_t);
    static constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff};
    unsigned modes[3] = {};
    sgfx::CheckSides(ctx, "construct", 160, ThickBuild, [&](bool original, std::mt19937 &rng) {
        const unsigned mode = rng() % 3;
        drawfx::Note("mode", mode);
        if (!original) ++modes[mode];
        uint8_t *base = nullptr;
        if (mode == 0) {
            Iface *face = original ? ctx.Original<ThickFactory>(kThickFactory)() : Self::Create();
            base = reinterpret_cast<uint8_t *>(face) - kThickFace;
            face->AddRef(); // the factory's answer holds no count
        } else {
            base = static_cast<uint8_t *>(std::malloc(kThickSize));
            std::memset(base, 0, kThickSize);
            const Construct construct = original ? ctx.Original<Construct>(0x2f2750) : &F::Construct;
            Self *r = construct(reinterpret_cast<Self *>(base), nullptr, 1);
            drawfx::Note("constructed", P(r) - P(base));
        }
        drawfx::AddRange(base, kThickSize, sgfx::kNodeTag);
        gNode = base;
        ThickWords("built", base);
        ThickContents("built", base);
        if (rng() % 2) {
            ThickFace(base)->Initialize();
            ThickFace(base)->SetLevel(int32_t(rng() % 3));
            AddSome(base, rng, rng() % 6);
            if (rng() % 2) NodeOf(base)->Rebuild();
        }
        ThickContents("filled", base);

        drawfx::gLog.reserve(drawfx::gLog.size() + 256);
        shape::DeleteRecorder deletes;
        bool keep = true;
        if (mode == 1) {
            const Destruct destruct = original ? ctx.Original<Destruct>(0x2f2dc0) : &F::Destruct;
            deletes.Begin();
            destruct(reinterpret_cast<Self *>(base), nullptr);
            deletes.End();
        } else if (mode == 2) {
            const uint32_t flags = kFlags[rng() % 8];
            drawfx::Note("flags", flags);
            const Deleting deleting = original ? ctx.Original<Deleting>(0x2f2f80) : &F::DeletingDestruct;
            deletes.Begin();
            Self *r = deleting(reinterpret_cast<Self *>(base), nullptr, flags);
            deletes.End();
            drawfx::Note("deleted", P(r) - P(base));
            keep = !(flags & 1);
        } else {
            deletes.Begin();
            drawfx::Note("release", FaceOf(base, rng() % 6)->Release());
            deletes.End();
            keep = false;
        }
        gNode = nullptr;
        NoteDeletes(deletes, base);
        if (deletes.Overflowed()) ctx.Fail("mode %u: more than %d deletes", mode, shape::DeleteRecorder::kMax);
        if (deletes.Deleted(base) == keep) ctx.Fail("mode %u: the node %s", mode, keep ? "deleted" : "kept");
        if (keep) {
            for (uint32_t off : kFaces) drawfx::Note("role after", ThickRole(*reinterpret_cast<const uint32_t *>(base + off)));
            std::free(base);
        }
        deletes.Release();
        NoteRefs("fake refs");
        sgfx::gPool.NoteCounts();
        sgfx::gResources.NoteRefs();
    });
    mgfx::w.manager.Drop();
    if (modes[0] < 30 || modes[1] < 30 || modes[2] < 30) ctx.Fail("modes %u %u %u", modes[0], modes[1], modes[2]);
}

DIFF_TEST(SG_FloorThick_Faces, 0x2f4280)
{
    Scope scope;
    using QiFn = bool(__fastcall *)(Self *, void *, uint32_t, void **);
    using InfoFn = cPersistTypeInfo *(__fastcall *)(void *, void *, cPersistTypeInfo *);
    using WriteFn = void(__fastcall *)(void *, void *, ifaces::cIGZPersistWriter *);
    unsigned ops[7] = {};
    sgfx::CheckSides(ctx, "faces", 120, ThickBuild, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = ThickMake(ctx, original);
        static constexpr uint32_t kGameTables[] = {0xdb70f0, 0xdb71c0, 0xdb71e0, 0xdb7218, 0xdb7240, 0xdb7268};
        for (unsigned k = 0; k < 6; ++k)
            if (!vtpair::IsTableOf(*reinterpret_cast<const uint32_t *>(base + kFaces[k]),
                                   original ? vtpair::Side::Original : vtpair::Side::Ours, kGameTables[k]))
                ctx.Fail("%s side: the face at +0x%x does not store table 0x%x", original ? "original" : "our", kFaces[k],
                         kGameTables[k]);
        NodeOf(base)->mKey.type = 0x1000 + rng() % 0x100;
        ++mgfx::w.container.refs;
        NodeOf(base)->mContainer.mPtr = reinterpret_cast<decltype(NodeOf(base)->mContainer.mPtr)>(&mgfx::w.container);
        if (rng() % 2) ThickFace(base)->Initialize();
        for (int step = 0; step < 12; ++step) {
            const unsigned op = rng() % 7, via = rng() % 6;
            if (!original) ++ops[op];
            drawfx::Note("op", {op, via});
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            switch (op) {
            case 0:
            case 1: { // QueryInterface through a face, or the hook entry
                static constexpr uint32_t kIids[] = {Iface::kIid,
                                                     cIGeometryNode::kIid,
                                                     cGeometryNode::kIidRender,
                                                     cGeometryNode::kIidUncounted,
                                                     cIObjectGraphNode::kIid,
                                                     cISGResource::kIid,
                                                     cGZPersistResource::kIid,
                                                     0x4c4c96a1,
                                                     0x4c4c969f,
                                                     sgfx::kIidTree,
                                                     1,
                                                     0x12345678};
                const uint32_t iid = kIids[rng() % 3 == 0 ? 0 : rng() % 12];
                const bool noOut = rng() % 8 == 0;
                void *out = nullptr;
                const uint32_t before = CountOf(base);
                bool r;
                if (op == 0) r = FaceOf(base, via)->QueryInterface(iid, noOut ? nullptr : &out);
                else r = (original ? ctx.Original<QiFn>(0x2f4280) : &F::QueryInterface)(ThickOf(base), nullptr, iid,
                                                                                        noOut ? nullptr : &out);
                drawfx::Note("qi", {iid, uint8_t(r), out ? uint32_t(static_cast<uint8_t *>(out) - base) : 0xffffffffu,
                                    CountOf(base) - before});
                if (out && CountOf(base) != before) drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                break;
            }
            case 2:
                drawfx::Note("addref", FaceOf(base, via)->AddRef());
                drawfx::Note("release", FaceOf(base, via + 1)->Release());
                break;
            case 3: {
                cPersistTypeInfo info;
                if (via % 2) {
                    const InfoFn fn = original ? ctx.Original<InfoFn>(0x2f4ed0) : &F::GetTypeInfo;
                    drawfx::Note("type out", uint8_t(fn(Persist(base), nullptr, &info) == &info));
                } else {
                    info = Resource(base)->GetTypeInfo();
                }
                sgfx::NoteTypeInfo("type", &info);
                if (info.mName) info.mName->Release();
                break;
            }
            case 4: {
                drawfx::gLog.reserve(drawfx::gLog.size() + 64);
                shape::DeleteRecorder deletes;
                mgfx::gWriteDeletes = &deletes;
                deletes.Begin();
                auto *writer = reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake);
                if (via % 3 == 0) Persist(base)->Write(writer);
                else if (via % 3 == 1) Resource(base)->Write(writer);
                else (original ? ctx.Original<WriteFn>(0x2f5280) : &F::Write)(Persist(base), nullptr, writer);
                deletes.End();
                mgfx::gWriteDeletes = nullptr;
                NoteDeletes(deletes, base);
                break;
            }
            case 5: { // Read: the node's type info, then cGeometryNode's record (versions 9-12: no parts)
                sgfx::Reader &r = sgfx::gReader;
                r.versionCount = r.versionAt = r.wordCount = r.wordAt = r.refCount = r.refAt = r.textCount = r.textAt = 0;
                mgfx::w.container.Settle<55, 0>();
                r.Version(rng() % 4);
                r.Version(9 + rng() % 4);
                r.Version(4); // the object-graph part
                r.Word(0);
                r.Text(rng() % 2 ? "alpha" : "");
                r.Version(rng() % 3); // the cSGResource part
                r.Text(rng() % 3 ? "floor_gmnd" : "");
                r.Word(rng() % 2);
                r.Ref(&mgfx::w.container); // the container (read from version 5 on)
                auto *reader = reinterpret_cast<ifaces::cIGZPersistReader *>(&r.fake);
                if (via % 2) Persist(base)->Read(reader);
                else Resource(base)->Read(reader);
                drawfx::Note("read", {r.wordAt, r.refAt, r.textAt, r.versionAt});
                r.NoteNames();
                break;
            }
            default:
                ThickFace(base)->SetLevel(int32_t(rng() % 5) - 1);
                break;
            }
            ThickWords("step", base);
        }
        ThickDrop(base);
    });
    mgfx::w.manager.Drop();
    for (unsigned k = 0; k < 7; ++k)
        if (ops[k] < 40) ctx.Fail("op %u hit %u times", k, ops[k]);
}

DIFF_TEST(SG_FloorThick_Piece, 0x2f29a0)
{
    Scope scope;
    using PieceFn = cFloorTilePiece *(__fastcall *)(cFloorTilePiece *, void *, const FloorTriangle *, int32_t);
    using DeletingFn = cFloorTilePiece *(__fastcall *)(cFloorTilePiece *, void *, uint32_t);
    using PerpFn = Vec3 *(__cdecl *)(Vec3 *, const Vec3 *);
    using OrderFn = FloorEdge *(__cdecl *)(FloorEdge *, const FloorEdge *);
    using IdFn = uint32_t(__cdecl *)();
    unsigned swapped = 0, kept = 0;
    sgfx::CheckSides(ctx, "piece", 400, ThickBuild, [&](bool original, std::mt19937 &rng) {
        auto *const raw = static_cast<cFloorTilePiece *>(::operator new(cFloorTilePiece::kSize));
        std::memset(static_cast<void *>(raw), 0xcd, cFloorTilePiece::kSize);
        const FloorTriangle triangle{int32_t(rng() % 9) - 2, int32_t(rng() % 9) - 2, int32_t(rng() % 6)};
        const int32_t level = int32_t(rng() % 5) - 1;
        cFloorTilePiece *const r = (original ? ctx.Original<PieceFn>(0x2f29a0) : &F::PieceConstruct)(raw, nullptr, &triangle, level);
        const uint32_t *const header = reinterpret_cast<const uint32_t *>(raw);
        if (!vtpair::IsTableOf(header[0], original ? vtpair::Side::Original : vtpair::Side::Ours, 0xdb70d4))
            ctx.Fail("the piece does not store table 0xdb70d4");
        drawfx::Note("piece", {uint32_t(r == raw), header[1]});
        std::vector<uint32_t> words;
        PieceWords(words, raw);
        mgfx::EmitChunks("strips", words);

        static constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0xfffffffe, 0xffffffff};
        const uint32_t flags = kFlags[rng() % 6];
        drawfx::gLog.reserve(drawfx::gLog.size() + 64);
        shape::DeleteRecorder deletes;
        deletes.Begin();
        cFloorTilePiece *const d = (original ? ctx.Original<DeletingFn>(0x2f2fb0) : &F::PieceDeletingDestruct)(raw, nullptr, flags);
        deletes.End();
        drawfx::Note("deleting", {flags, uint32_t(d == raw), uint32_t(deletes.Deleted(raw))});
        deletes.Release();
        if (!(flags & 1)) ::operator delete(raw);

        for (int k = 0; k < 8; ++k) {
            auto number = [&] { return rng() % 5 == 0 ? (rng() % 2 ? 0.0f : -0.0f) : float(int(rng() % 17) - 8) / 4.0f; };
            const Vec3 in{number(), number(), number()};
            Vec3 out{9, 9, 9};
            Vec3 *const p = (original ? ctx.Original<PerpFn>(0x2f4230) : &cFloorTilePiece::Perpendicular)(&out, &in);
            words.clear();
            mgfx::Bits(words, &out, sizeof out);
            words.push_back(p == &out);
            mgfx::EmitChunks("perpendicular", words);

            FloorEdge ends, edge;
            auto point = [&] {
                return worlditer::PointCoord{float(rng() % 3) / 2.0f, float(rng() % 3) / 2.0f, int32_t(rng() % 3)};
            };
            ends.point[0] = point();
            ends.point[1] = point();
            if (rng() % 3 == 0) ends.point[1].level = ends.point[0].level;
            std::memset(&edge, 0x77, sizeof edge);
            FloorEdge *const e = (original ? ctx.Original<OrderFn>(0x2f41a0) : &Self::OrderEdge)(&edge, &ends);
            words.clear();
            mgfx::Bits(words, &edge, sizeof edge);
            words.push_back(e == &edge);
            mgfx::EmitChunks("ordered", words);
            if (!original) ++(std::memcmp(&edge, &ends, sizeof edge) ? swapped : kept);
        }
        drawfx::Note("class id", (original ? ctx.Original<IdFn>(0x2f3be0) : &Self::ClassId)());
    });
    mgfx::w.manager.Drop();
    if (swapped < 200 || kept < 200) ctx.Fail("edges swapped %u kept %u", swapped, kept);
}

// ValidateIndices over elements and indices that disagree: element triangle counts moved by one or first vertices put
// anywhere, a few indices set just under, at or past the vertex count. Put back afterwards on both sides.
template <class Check> void MismatchedIndexCheck(Self *self, std::mt19937 &rng, Check check)
{
    const uint32_t count = (std::min<uint32_t>)(s.statics[1].value[2] / 2, lsfx::kIndexLockEntries);
    const uint32_t vertexCount = s.statics[0].value[2] / Self::kVertexStride;
    std::vector<std::pair<uint32_t, uint32_t>> kept;
    std::vector<uint32_t> starts;
    uint32_t limit = 0;
    for (auto &e : self->mElements) {
        kept.emplace_back(e.mPrimitiveCount, e.mBaseVertex);
        if (rng() % 3 == 0) e.mPrimitiveCount = uint32_t((std::max)(0, int(e.mPrimitiveCount) + int(rng() % 3) - 1));
        if (rng() % 3 == 0) e.mBaseVertex = vertexCount ? rng() % vertexCount : 0;
        starts.push_back(limit);
        limit += e.mPrimitiveCount * 3;
    }
    const std::vector<uint16_t> lock(s.indexLock, s.indexLock + count);
    for (unsigned n = rng() % 4; count && n--;) {
        uint32_t i = rng() % count;
        if (rng() % 2) {
            const uint32_t start = starts[rng() % starts.size()];
            if (start < count) i = start;
        }
        uint32_t at = 0, base = 0;
        for (auto &e : self->mElements) {
            at += e.mPrimitiveCount * 3;
            base = e.mBaseVertex;
            if (i < at) break;
        }
        s.indexLock[i] = uint16_t(vertexCount - base + rng() % 3 - 1);
    }
    try {
        check();
        drawfx::Note("indices pass", 1);
    } catch (const char *e) {
        sgfx::NoteText("mismatch thrown", e);
    }
    std::copy(lock.begin(), lock.end(), s.indexLock);
    for (size_t k = 0; k < kept.size(); ++k) {
        self->mElements[k].mPrimitiveCount = kept[k].first;
        self->mElements[k].mBaseVertex = kept[k].second;
    }
}

// Ops: 0 AddTiles, 1 RemoveTiles, 2 SetLevel, 3 Clear, 4 Update, 5 Rebuild, 6 Initialize, 7 a helper direct.
DIFF_TEST(SG_FloorThick_Ops, 0x2f4680)
{
    Scope scope;
    using FaceFn = void(__fastcall *)(void *, void *);
    using AddFn = void(__fastcall *)(void *, void *, const FloorTileMask *, const char *);
    using RemoveFn = void(__fastcall *)(void *, void *, const FloorTileMask *);
    using NodeFn = void(__fastcall *)(Self *, void *);
    using SubsetsFn = void(__fastcall *)(Self *, void *, int32_t *, int32_t *);
    using ArraysFn = void(__fastcall *)(Self *, void *, int32_t, int32_t);
    using GeometryFn = void(__fastcall *)(Self *, void *, cFloorThicknessSubset *);
    using AddSubsetFn = void(__fastcall *)(Self *, void *, const char *, const cFloorThicknessSubset *, uint32_t *,
                                           int32_t *, int32_t *);
    using ElementFn = void(__fastcall *)(Self *, void *, const char *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                         const BoundBox *);
    using AppendFn = void(__fastcall *)(Self *, void *, cFloorThicknessSubset *, const TileQ *, const cFloorTilePiece *);
    using IndicesFn = void(__fastcall *)(Self *, void *, uint8_t **, const std::vector<uint16_t> *);
    using VerticesFn = void(__fastcall *)(Self *, void *, uint8_t **, const std::vector<FloorThicknessVertex> *);
    using TriangleFn = void(__fastcall *)(Self *, void *, const FloorTriangle *);
    using PieceFn = void(__fastcall *)(Self *, void *, const FloorTriangle *, const char *);
    unsigned ops[8][2] = {}, helpers[13] = {}, drawn = 0, mismatched = 0;
    sgfx::CheckSides(ctx, "ops", 600, ThickBuild, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = ThickMake(ctx, original);
        Self *const self = ThickOf(base);
        void *const face = ThickFace(base);
        if (rng() % 2) NodeOf(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&mgfx::w.listeners[0]));
        ThickFace(base)->Initialize();
        ThickFace(base)->SetLevel(int32_t(rng() % 3));
        AddSome(base, rng, rng() % 8);
        ThickContents("set up", base);
        for (int step = 0; step < 14; ++step) {
            const unsigned op = rng() % 10 < 8 ? rng() % 8 : 7;
            const bool hook = rng() % 2 != 0;
            if (!original) ++ops[op][hook];
            drawfx::Note("op", {op, hook});
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            switch (op) {
            case 0: {
                const FloorTileMask m = RandomMask(rng);
                const char *name = kNames[rng() % kNameCount];
                if (hook) (original ? ctx.Original<AddFn>(0x2f4680) : &F::AddTiles)(face, nullptr, &m, name);
                else ThickFace(base)->AddTiles(&m, name);
                break;
            }
            case 1: {
                const FloorTileMask m = RandomMask(rng);
                if (hook) (original ? ctx.Original<RemoveFn>(0x2f4330) : &F::RemoveTiles)(face, nullptr, &m);
                else ThickFace(base)->RemoveTiles(&m);
                break;
            }
            case 2:
                ThickFace(base)->SetLevel(int32_t(rng() % 3));
                break;
            case 3:
                if (rng() % 2) break; // less often: it empties the node
                if (hook) (original ? ctx.Original<FaceFn>(0x2f3420) : &F::Clear)(face, nullptr);
                else ThickFace(base)->Clear();
                break;
            case 4:
                if (hook) (original ? ctx.Original<FaceFn>(0x2f4f70) : &F::Update)(face, nullptr);
                else ThickFace(base)->Update();
                ThickLocks("locks");
                break;
            case 5:
                if (hook) (original ? ctx.Original<NodeFn>(0x2f3080) : &F::Rebuild)(self, nullptr);
                else NodeOf(base)->Rebuild();
                ThickLocks("locks");
                if (!self->mElements.empty() && self->mIndexArray.mPtr && self->mVertexArray.mPtr) {
                    if (!original) ++drawn;
                    if (rng() % 2) {
                        if (!original) ++mismatched;
                        MismatchedIndexCheck(self, rng, [&] {
                            (original ? ctx.Original<NodeFn>(0x2f5170) : &F::ValidateIndices)(self, nullptr);
                        });
                    }
                }
                break;
            case 6:
                if (rng() % 2) { // the format made again
                    self->mFormat.Reset();
                    s.salt += 1;
                }
                if (hook) (original ? ctx.Original<FaceFn>(0x2f3c00) : &F::Initialize)(face, nullptr);
                else ThickFace(base)->Initialize();
                break;
            default: {
                const unsigned which = rng() % 13;
                drawfx::Note("helper", which);
                if (!original) ++helpers[which];
                switch (which) {
                case 0: {
                    int32_t vertices = int32_t(rng() % 5), indices = int32_t(rng() % 7);
                    (original ? ctx.Original<SubsetsFn>(0x2f3000) : &F::BuildSubsets)(self, nullptr, &vertices, &indices);
                    drawfx::Note("totals", {uint32_t(vertices), uint32_t(indices)});
                    break;
                }
                case 1: {
                    if (self->mElements.empty()) break;
                    int32_t vertices = 0, indices = 0;
                    for (const auto &g : self->mSubsetMap) {
                        vertices += int32_t(g.second.mVertices.size());
                        indices += int32_t(g.second.mIndices.size());
                    }
                    // As Rebuild counts them, or a few more (stray indices) or fewer vertices (indices past the end).
                    if (rng() % 3 == 0) indices += int32_t(rng() % 7);
                    if (rng() % 4 == 0) vertices = (std::max)(0, vertices - int32_t(rng() % 5));
                    // A node IsSupported marked failed (+0x128): ResetDeviceState refuses, the first throw.
                    const uint8_t failed = self->mDeviceReady;
                    if (rng() % 4 == 0) self->mDeviceReady = 1;
                    (original ? ctx.Original<ArraysFn>(0x2f3200) : &F::BuildArrays)(self, nullptr, vertices, indices);
                    self->mDeviceReady = failed;
                    ThickLocks("locks");
                    break;
                }
                case 2:
                    (original ? ctx.Original<NodeFn>(0x2f3480) : &F::Regenerate)(self, nullptr);
                    break;
                case 3:
                    for (auto &g : self->mSubsetMap)
                        if (rng() % 2)
                            (original ? ctx.Original<GeometryFn>(0x2f3540) : &F::BuildSubsetGeometry)(self, nullptr, &g.second);
                    break;
                case 4: {
                    cFloorThicknessSubset subset;
                    const unsigned count = rng() % 4;
                    for (unsigned k = 0; k < count; ++k) {
                        FloorThicknessVertex v{};
                        for (float &c : v.pos) c = float(int(rng() % 65) - 32) / 4.0f;
                        if (rng() % 10 == 0) v.pos[rng() % 3] = std::bit_cast<float>(0x7fc00000u); // an unextended axis
                        subset.mVertices.push_back(v);
                    }
                    if (rng() % 4) subset.mIndices.resize(rng() % 7);
                    uint32_t element = rng() % 4;
                    int32_t vertices = int32_t(rng() % 50), indices = int32_t(rng() % 50);
                    (original ? ctx.Original<AddSubsetFn>(0x2f35c0) : &F::AddSubset)(
                        self, nullptr, kNames[rng() % kNameCount], &subset, &element, &vertices, &indices);
                    drawfx::Note("totals", {element, uint32_t(vertices), uint32_t(indices)});
                    break;
                }
                case 5: {
                    const BoundBox box{{1, 2, float(rng() % 9)}, {4, 5, 6}};
                    const uint32_t element = rng() % 8, vertexBase = rng() % 100, indexBase = rng() % 100,
                                   vertexCount = rng() % 100, indexCount = rng() % 100;
                    (original ? ctx.Original<ElementFn>(0x2f3880) : &F::AddElement)(
                        self, nullptr, kNames[rng() % kNameCount], element, vertexBase, indexBase, vertexCount, indexCount, &box);
                    break;
                }
                case 6: {
                    if (self->mSubsetMap.empty()) break;
                    cFloorThicknessSubset &from = self->mSubsetMap.begin()->second;
                    const FloorTriangle t = RandomTriangle(rng);
                    const TileQ tile{t.x, t.y, self->mLevel, uint8_t(1u << t.quadrant)};
                    cFloorThicknessSubset into;
                    into.mVertices.resize(rng() % 3 == 0 ? 0x10000 + rng() % 3 : rng() % 5);
                    const size_t had = into.mVertices.size();
                    (original ? ctx.Original<AppendFn>(0x2f3e50) : &F::AppendPiece)(self, nullptr, &into, &tile,
                                                                                    from.mPieces.begin()->second.mPtr);
                    std::vector<uint32_t> words{uint32_t(into.mVertices.size()), uint32_t(into.mIndices.size())};
                    mgfx::Bits(words, into.mVertices.data() + had,
                               uint32_t((into.mVertices.size() - had) * sizeof(FloorThicknessVertex)));
                    words.insert(words.end(), into.mIndices.begin(), into.mIndices.end());
                    mgfx::EmitChunks("appended", words);
                    break;
                }
                case 7:
                case 8: {
                    alignas(4) uint8_t out[0x100];
                    std::memset(out, 0x33, sizeof out);
                    uint8_t *cursor = out;
                    if (which == 7) {
                        std::vector<uint16_t> indices(rng() % 9);
                        for (uint16_t &i : indices) i = uint16_t(rng());
                        (original ? ctx.Original<IndicesFn>(0x2f3ff0) : &F::CopyIndices)(self, nullptr, &cursor, &indices);
                    } else {
                        std::vector<FloorThicknessVertex> vertices(rng() % 5);
                        for (auto &v : vertices)
                            for (float *c = v.pos; c != v.uv + 2; ++c) *c = float(rng() % 1000);
                        (original ? ctx.Original<VerticesFn>(0x2f4020) : &F::CopyVertices)(self, nullptr, &cursor, &vertices);
                    }
                    std::vector<uint32_t> words;
                    mgfx::Bits(words, out, sizeof out);
                    words.push_back(uint32_t(cursor - out));
                    mgfx::EmitChunks("copied", words);
                    break;
                }
                case 9: {
                    const FloorTriangle t = RandomTriangle(rng);
                    (original ? ctx.Original<TriangleFn>(0x2f43d0) : &F::RemovePiece)(self, nullptr, &t);
                    break;
                }
                case 10: {
                    const FloorTriangle t = RandomTriangle(rng);
                    (original ? ctx.Original<PieceFn>(0x2f4780) : &F::AddPiece)(self, nullptr, &t, kNames[rng() % kNameCount]);
                    break;
                }
                case 11: {
                    const FloorTriangle t = RandomTriangle(rng);
                    (original ? ctx.Original<TriangleFn>(0x2f4fa0) : &F::ToggleEdges)(self, nullptr, &t);
                    break;
                }
                default:
                    if (self->mElements.empty() || !self->mIndexArray.mPtr || !self->mVertexArray.mPtr) break;
                    if (!original) ++mismatched;
                    MismatchedIndexCheck(self, rng, [&] {
                        (original ? ctx.Original<NodeFn>(0x2f5170) : &F::ValidateIndices)(self, nullptr);
                    });
                    break;
                }
                break;
            }
            }
            ThickWords("step", base);
            ThickContents("step", base);
        }
        NoteRefs("refs");
        ThickDrop(base);
    });
    mgfx::w.manager.Drop();
    for (unsigned k = 0; k < 8; ++k)
        if (ops[k][0] < 30 || ops[k][1] < 30) ctx.Fail("op %u hit %u / %u times", k, ops[k][0], ops[k][1]);
    for (unsigned k = 0; k < 13; ++k)
        if (helpers[k] < 40) ctx.Fail("helper %u hit %u times", k, helpers[k]);
    if (drawn < 200) ctx.Fail("built %u", drawn);
    if (mismatched < 100) ctx.Fail("mismatched index checks %u", mismatched);
}

// Our compiler tables, paired with the game's (SG_FloorThick_Faces and _Piece check a node and a piece of ours store them).
extern "C" const uint8_t ts2_cFloorThickness_vftable;
extern "C" const uint8_t ts2_cFloorThickness_persist_vftable;
extern "C" const uint8_t ts2_cFloorThickness_resource_vftable;
extern "C" const uint8_t ts2_cFloorThickness_render_vftable;
extern "C" const uint8_t ts2_cFloorThickness_face_vftable;
extern "C" const uint8_t ts2_cFloorThickness_sgresource_vftable;
extern "C" const uint8_t ts2_cFloorTilePiece_vftable;
#pragma comment(linker, "/alternatename:_ts2_cFloorThickness_vftable=??_7cFloorThicknessGeometryNode@nTSSG@@6B?$cAbstractBehaviorTypeST@VcIGeometryNode@nGZSceneGraph@@UcGeometryNodeBehaviorTraits@2@@nGZEvent@@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorThickness_persist_vftable=??_7cFloorThicknessGeometryNode@nTSSG@@6BcIGZPersistSerializableReferent@@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorThickness_resource_vftable=??_7cFloorThicknessGeometryNode@nTSSG@@6BcGZPersistResource@@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorThickness_render_vftable=??_7cFloorThicknessGeometryNode@nTSSG@@6BcGeometryNode@nGZSceneGraph@@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorThickness_face_vftable=??_7cFloorThicknessGeometryNode@nTSSG@@6BcIFloorThicknessGeometryNode@1@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorThickness_sgresource_vftable=??_7cFloorThicknessGeometryNode@nTSSG@@6BcISGResource@nGZSceneGraph@@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorTilePiece_vftable=??_7cFloorTilePiece@nTSSG@@6B@")
namespace {
const vtpair::Entry kThickPairs[] = {
    {"cFloorThicknessGeometryNode", 0xdb70f0, [] { return static_cast<const void *>(&ts2_cFloorThickness_vftable); }},
    {"cFloorThicknessGeometryNode_persist", 0xdb71c0, [] { return static_cast<const void *>(&ts2_cFloorThickness_persist_vftable); }},
    {"cFloorThicknessGeometryNode_resource", 0xdb71e0, [] { return static_cast<const void *>(&ts2_cFloorThickness_resource_vftable); }},
    {"cFloorThicknessGeometryNode_render", 0xdb7218, [] { return static_cast<const void *>(&ts2_cFloorThickness_render_vftable); }},
    {"cFloorThicknessGeometryNode_face", 0xdb7240, [] { return static_cast<const void *>(&ts2_cFloorThickness_face_vftable); }},
    {"cFloorThicknessGeometryNode_sgresource", 0xdb7268, [] { return static_cast<const void *>(&ts2_cFloorThickness_sgresource_vftable); }},
    {"cFloorTilePiece", 0xdb70d4, [] { return static_cast<const void *>(&ts2_cFloorTilePiece_vftable); }},
};
REGISTER_VT_PAIRS(kThickPairs);
} // namespace
