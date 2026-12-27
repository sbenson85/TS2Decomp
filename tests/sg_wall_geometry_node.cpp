// nTSSG::cWallGeometryNode (lanes 261211j, 261211m, 261211o: WL-W1a-c; src/sg/cWallGeometryNode.cpp) against the original. The world is the
// light snow node's (tests/sg_light_snow_fixture.h: the merged fixture's graphic system, device, director, listeners and
// formats; the vertex formats manager; the render context and its four dynamic arrays with real lock buffers), with the
// vertex declarations manager the floor node's test uses and a wall graph fake (cIWallGraph: slot 15 SectionCount, a
// per-seed count near kMaxWallSections; slot 10 FindVertex and 12 FindWall, below), and the main toolbar in its cell
// 0x10cc28c (slot 26 Level, 28 View, drawn per seed and by op 3).
//
//   SG_Wall_Construct  the factory 0x33d500 and the constructor 0x338000 on a raw buffer, the node given batches,
//                      pieces and a graph to free, then destroyed: the destructor 0x338420 direct, the deleting
//                      destructor through the +0x14 face (slot 12, the thunk 0x338a62) with any flags, or the last
//                      Release through any face. The deletes are noted by size. Each face of a node of ours must
//                      store the pair of the game's table at that face, at construction, and the base tables the
//                      destructor leaves are compared.
//   SG_Wall_Ops        a random script: the interface slots through the +0x1b4 face or their hook entries (Initialize
//                      0x33d598, SetWallGraph 0x33f6e0, SetDynamic 0x33f295, SetPieceParamB 0x33f6c0, SetPieceFlag
//                      0x33ee70, SetName 0x33f4bf, ClearChanged 0x33a573, HasVertexPieces 0x33d584, CanAddWalls
//                      0x33a542; the setters 6, 8, 9 through the face only: shared bodies, not hooked), Rebuild 0x339860,
//                      QueryInterface 0x33e720 through each face and direct, GetTypeInfo 0x33fb20, Write 0x33feb0, Read
//                      (the shared body 0x2ef8a0), IsSupported 0x33d3a0, Render 0x33f2c0 and Begin 0x33d430, and the
//                      helpers direct (CountBatches 0x33a5a0, CountSegmentBatch 0x33a620, CountVertexBatch 0x33a6a0,
//                      BuildElements 0x339750, FillSegmentBatch 0x33fa10, FillVertexBatch 0x33fa90, Draw 0x33d490).
//                      The piece slots 12-22 (WL-W1c) through the face or their hook entries (ops 0-2, op 3's 0-6:
//                      AddSide 0x338ac0, RemoveSide 0x33eaa0, MoveSide 0x33e420, AddTop 0x338e80, RemoveTop 0x33ec40,
//                      MoveTop 0x33e580, AddVertexPiece 0x33e7b0, UpdateVertexHeights 0x33f4f0, UpdateWallHeights
//                      0x33efe0, UpdateAllHeights through its vtordisp entry 0x33f17e, MarkSegmentsChanged 0x33e050)
//                      and their helpers direct (op 3's 7-12: PieceFlagged 0x33fe60, GroundHeightUnder 0x33fcc0,
//                      FileSide 0x338c30, FileTop 0x338ff0, UpdateSide 0x33f7d0, UpdateTop 0x33f8b0, UpdatePiece
//                      0x33f720, UpdateVertexPiece 0x33f990, UpdateVertexHeight 0x33eea0).
//   SG_Wall_Piece      the piece's constructor 0x338260, destructor 0x338630 and Release 0x33ea70.
//
// Stand-ins, which both sides call (the builders have their own test, tests/sg_wall_piece_builders.cpp): the piece
// builders cWallSegmentPiece::Build 0x339d90 (AddSide, AddTop) and cWallVertexPiece::Build 0x339e80 (AddVertexPiece)
// note the piece as handed over and their arguments, then set the piece's flag as the builders store it and fill it
// (FillPiece: seeded vertices, a record beside each, whole triangles of the piece's own vertices); the ground height
// worldheights::GroundHeightAt 0x7e4680 notes the point and answers a drawn height. The graph's FindVertex answers none
// or a vertex with a ring of one to three edges (their walls, ends mostly at the node's filed neighbours); FindWall none
// or a wall starting at either end of the segment, now and then off by one ulp, by 1e-3 or by a level.
//
// The batch builders (lane 261211m, WL-W1b) run for real on both sides, inside Rebuild and direct (op 13, each side its
// own): BuildShape 0x339240 (the geometry library's triangle sets, factory 0x196560, the original's on both sides, from
// the director for class 0xfcfe5320; their vertices, indices and tree nodes noted), AddElement 0x33a710 and the element
// builder 0x33d0c0, BuildBounds 0x33a2d0 with VertexBounds 0x33cb60 and the batch bounds 0x33cca0 / 0x33cd90,
// MakeDeviceBuffers 0x339a30 (the fixture's static arrays, Create failing for an eighth of the seeds each: the char *
// throws and the catch's cGeometryNode::Reset) with the fills 0x33de50 / 0x33dfb0 / 0x33dd70 / 0x33ded0 and
// ValidateIndices 0x33fbb0, and the batch copies 0x33ce80 / 0x33cfa0 (Render's dynamic path, and direct).
//
// Narrowings (as the game's callers keep them):
// - segments and vertices on a 3 x 3 grid of unit edges, two levels, so every batch's pieces fit the dynamic arrays'
//   0x2000-byte locks: the copies write from the lock's start, a running offset sized by the pieces (0x33ce80's memcpy
//   at 0x33cee7 to the lock plus the vertices so far, its indices stored at 0x33cf22; 0x33cfa0 likewise); the game's
//   arrays are far larger;
// - side, top and vertex-batch names disjoint: AddElement 0x33a710 inserts each element's subset unchecked
//   (`_Insert_node` at 0x33a7ec, no find before it), so a name shared by two batches leaves two subsets of one name
//   (the wall manager's names never meet);
// - the words the original's constructor leaves uninitialised (heap contents; ours zeroes them) are set to one common
//   value after construction on both sides: Render's first index +0x1ac and the vertex batch's totals +0x140 / +0x144
//   (CountBatches 0x33a5a0 sets the totals before anything reads them);
// - the element builder 0x33d0c0 (reached through AddElement, called at 0x33a819) copies its element from a stack local
//   whose box words +0x1c .. +0x33 it never sets (its stores 0x33d138 .. 0x33d165 cover +0x00 .. +0x1b, the format
//   among them: `lea edi,[ebx+0x160]` 0x33d12f, `mov eax,[edi]` 0x33d13e, stored 0x33d140; the format is null-checked
//   at 0x33d239 before its AddRef at 0x33d241, so an uninitialised node is drawn too); the 0x7c-byte element is copied
//   in at 0x33d1d5, and the bounds pass 0x33a2d0, which Rebuild runs next, sets every element's box. Direct,
//   BuildElements is followed by each side's bounds pass as in Rebuild, and an element AddElement or AppendElement adds
//   on its own has its box words set to one common value on both sides (BoxSettle);
// - pieces as the slot builders make them: a record beside each vertex (BuildShape reads the record array +0x10 at
//   0x3393c8 and 0x33958c, indexed by the vertex) and whole triangles of the piece's own vertices (its triangle loop
//   reads three indices a step; the fills and copies add the piece's base to each index);
// - the node's vertices within the static vertex lock (0x4000 bytes; a case that would pass it fails): MakeDeviceBuffers
//   fills from each element's base (0x33de50), the game's arrays sized by Create;
// - Rebuild not dirty only on a node the game leaves so: elements for every batch, and on a static node with batches its
//   device arrays made. A failed Create ends in cGeometryNode::Reset (0x339d37), which empties the elements and keeps
//   the batches; a non-dirty Rebuild then writes the boxes past the emptied elements (0x33a2d0) and, static, locks the
//   missing arrays (`call [eax+0x3c]` 0x339b7d, no check when not dirty) on both sides. The test marks such a node
//   dirty first (the game's next add does), before op 8's Rebuild and before Read (cGeometryNode's, which rebuilds as
//   it stands: the game reads into a fresh node, dirty from its constructor). Stale objects in the array members are
//   left before a dirty Rebuild only;
// - MakeDeviceBuffers and ValidateIndices direct only after BuildElements and the bounds pass, on a static node with
//   batches (Rebuild's rule at its call; ValidateIndices reads the first element, `mov eax,[ebp+0x78]` 0x33fbe8), not
//   dirty only with the arrays made;
// - BuildElements direct only after CountBatches and with the element, subset and record lists emptied, as Rebuild
//   calls it (it appends from element 0);
// - a static node's draw is Begin only (0x33d43a `jne` to the dynamic path; the static path calls cGeometryNode::Begin
//   0xa423c0; its Render hands the call to cGeometryNode::Render, verified on its own, which needs device formats this
//   fixture has none of), and IsSupported on a static node without resources only with the low byte clear or with
//   its device check already failed (+0x128 set: cGeometryNode answers false before its device-format walk): 0x33d3a3
//   `cmp byte ptr [ebx+0x168],0` tests the dynamic byte through the +0x40 face, and the static path calls
//   cGeometryNode::IsSupported 0xa41ee0 at 0x33d3b0;
// - Render's stale tail (an index past the side and top batches but before the last element, which 0x33f2c0 answers
//   with ~0 at 0x33f4b5) is built as the game reaches it: a side batch emptied and dropped after the last build, its
//   names with it, the elements still the last build's (slot 13 0x33eaa0 drops a side batch it has emptied: the test
//   at 0x33ebc9, the erase 0x33ff20 called at 0x33ebe8); the test checks it is hit;
// - the dynamic arrays' GetCapacity unlogged: Render 0x33f2c0 asks both arrays (0x33f31f, 0x33f326) and drops the
//   answers, a member read on the game's arrays; ours does not ask (UnloggedCapacity);
// - the constructor is called with the most-derived flag 1 only (the factory 0x33d500, its only caller, passes 1:
//   `push 1` at 0x33d534);
// - a destroyed node's +0x0 table may be one base above the original's (LeftTable, as cFenceGeometryNode's test): after
//   ~cGeometryNode 0xa3e320 stores its tables (0xa3e340 .. 0xa3e35e), its base 0xa3e120 stores 0xe6978c at 0xa3e127 and
//   jumps to 0xa3e110, whose store of 0xe696bc at +0 is a dead store our compiler leaves out.
// - a segment removed (slots 13 / 16) only from a batch that holds it, or (sides only) under a name with no batch:
//   0x33eaa0 finds the batch (checked, 0x33eb60) and then erases the segment's node unchecked (the `_Extract` at
//   0x33eb6a); 0x33ec40 checks neither (it searches the found node's pieces at 0x33ecf4 even when the name is missing,
//   and extracts at 0x33ed0a); the wall manager removes only what it filed;
// - a piece moved (slots 14 / 17) only from a batch that holds it: 0x33e420 reads the found node's piece unchecked
//   (0x33e46c; 0x33e580 at 0x33e4e8);
// - the height updates (slots 19, 20) only with a graph: 0x33f4f0 calls FindVertex (`call [eax+0x28]` 0x33f51f) and
//   0x33efe0 FindWall (`call [eax+0x30]` 0x33f059) on the graph unchecked; the test sets one first;
// - the main toolbar always in its cell: PieceFlagged 0x33fe60 calls through GetCachedSingletonB's answer (0x33fe6d,
//   `call [edx+0x68]` 0x33fe78) without a null check; the lot's toolbar exists before any wall is built;
// - the pieces' records with shape index ~0 as the builders (stood in; 0x33d660) leave them until BuildShape numbers the
//   side records: UpdateVertexHeight 0x33eea0 moves the shape's vertex only for a numbered record.
// Bool arguments on the hook path sometimes carry junk above the low byte, as the game's callers leave them.
#include "sg_light_snow_fixture.h"

#include "code_patch.h"
#include "compgeom/TriangleSet.h"
#include "sg/cTerrainGeometryData.h"
#include "sg/cWallGeometryNode.h"
#include "vt_pairs.h"
#include "world/WorldHeights.h"

#include <cmath>
#include <string>

namespace {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using mgfx::w;
using Node = nTSSG::cWallGeometryNode;
using Face = nTSSG::cIWallGeometryNode;
using A = nTSSG::cWallGeometryNodeAdapters;
using Piece = Node::cWallPiece;
using nTSWorld::LayerVertex;
using worldstructure::WallSegment;

constexpr uint32_t kFactory = 0x33d500;
constexpr uint32_t kFaceOffset = 0x1b4;
constexpr uint32_t kFaces[] = {0x00, 0x08, 0x14, 0x40, kFaceOffset, 0x1bc};
constexpr uint32_t kGameTables[] = {0xdb9520, 0xdb95f0, 0xdb9610, 0xdb9648, 0xdb9670, 0xdb96dc};
const char *const kSideNames[] = {"wall_side_a", "wall_side_b", "Wall_Side"};
const char *const kTopNames[] = {"wall_top", "wall_top_b"};
const char *const kVertexNames[] = {"wall_caps", "wall_vertex"};

uint8_t *gBase = nullptr; // the node under test
uint32_t gStandSalt = 0;  // what the stands answer, set alike on each side before the call
uint32_t gStandCalls = 0;

uint32_t Mix(uint32_t a, uint32_t b) { return (a * 2654435761u) ^ (b * 40503u + (a >> 7)); }
uint32_t At(const void *self) { return gBase ? P(self) - P(gBase) : P(self); }
Node *NodeAt(uint8_t *base) { return static_cast<Node *>(lsfx::NodeOf(base)); }
Node *FromFace(void *face) { return A::FromFace(face, kFaceOffset); }
Face *FaceAt(uint8_t *base) { return reinterpret_cast<Face *>(base + kFaceOffset); }
cIGZUnknown *FaceOf(uint8_t *base, unsigned k) { return reinterpret_cast<cIGZUnknown *>(base + kFaces[k % 6]); }
cIGZPersistSerializableReferent *Persist(uint8_t *base)
{
    return reinterpret_cast<cIGZPersistSerializableReferent *>(base + 8);
}
nGZSceneGraph::cIGeometryRender *RenderFace(uint8_t *base)
{
    return reinterpret_cast<nGZSceneGraph::cIGeometryRender *>(base + 0x40);
}
void SegmentWords(std::vector<uint32_t> &words, const WallSegment &s) { mgfx::Bits(words, &s, sizeof s); }
void VertexWords(std::vector<uint32_t> &words, const LayerVertex &v) { mgfx::Bits(words, &v, sizeof v); }

// ---- the wall graph (nTSWorld::cIWallGraph; slot 10 FindVertex, 12 FindWall, 15 SectionCount) ----
constexpr std::array<Slot, 16> MakeGraphSlots()
{
    auto s = mgfx::FaceSlots<16>();
    s[10] = {1, Ret::Int, true, "FindVertex", "W3"};
    s[12] = {1, Ret::Int, true, "FindWall", "W6"};
    s[15] = {0, Ret::Int, true, "SectionCount", ""};
    return s;
}
constexpr auto kGraphSlots = MakeGraphSlots();
constexpr drawfx::Iface kGraph{"WallGraph", 16, kGraphSlots.data(), false, drawfx::kTestTable};
Fake gGraphs[2];
nTSWorld::cWallGraph *GraphOf(unsigned k) { return reinterpret_cast<nTSWorld::cWallGraph *>(&gGraphs[k % 2]); }

// The vertex declarations manager IsSupported asks for a dynamic node's declaration (as the floor node's test): the
// render world's declaration, or none for a quarter of the seeds.
Fake gDeclarations;
bool gNoDeclaration = false;
uint32_t GiveDeclaration(Fake &, const uint32_t *a)
{
    if (gNoDeclaration) return 0;
    ++lsfx::s.declaration.refs;
    void *out = reinterpret_cast<void *>(uintptr_t(a[2]));
    *static_cast<void **>(out) = &lsfx::s.declaration;
    return 1;
}

// ---- the inputs: unit edges on a 3 x 3 grid of points, two levels ----
WallSegment RandomSegment(std::mt19937 &rng)
{
    WallSegment s;
    const int32_t level = int32_t(rng() % 2);
    const float x = float(rng() % 2), y = float(rng() % 3);
    const bool across = rng() % 2;
    s.from = {across ? x : y, across ? y : x, level};
    s.to = {across ? x + 1.0f : y, across ? y : x + 1.0f, level};
    if (rng() % 2) std::swap(s.from, s.to);
    return s;
}
LayerVertex RandomVertex(std::mt19937 &rng)
{
    LayerVertex v;
    v.x = float(rng() % 3);
    v.y = float(rng() % 3);
    v.level = int32_t(rng() % 2);
    return v;
}
float Coordinate(std::mt19937 &rng) { return float(int(rng() % 65) - 32) / 8.0f; }

// The box words of an element added on its own (narrowing in the header: the element builder 0x33d0c0 leaves them as
// its stack had them), one common value on both sides.
void BoxSettle(nGZSceneGraph::cGeometryNodeElement &e)
{
    uint32_t *const words = ElementWords(e);
    for (unsigned i = 7; i < 13; ++i) words[i] = 0x5e5e0000u + i;
}

// ---- the triangle sets (the original factory 0x196560 on both sides, as the floor node's test) ----
constexpr uint32_t kTriangleSetClass = 0xfcfe5320;
difftest::Context *gCtx = nullptr;
std::vector<nGZCompGeom::cITriangleSetShape *> gMeshes;
uint32_t MeshIndex(const void *mesh)
{
    if (!mesh) return 0xfffffffeu;
    for (size_t i = 0; i < gMeshes.size(); ++i)
        if (gMeshes[i] == mesh) return uint32_t(i);
    return 0xffffu;
}
uint32_t Director(Fake &self, const uint32_t *a)
{
    if (a[0] != kTriangleSetClass) return lsfx::GetClassObject(self, a);
    cIGZUnknown *const u = gCtx->Original<cIGZUnknown *(__cdecl *)()>(0x196560)();
    void *const outWord = reinterpret_cast<void *>(uintptr_t(a[2])); // the caller's out pointer
    void **const out = static_cast<void **>(outWord);
    const bool ok = u->QueryInterface(a[1], out);
    auto *const mesh = static_cast<nGZCompGeom::cITriangleSetShape *>(*out);
    mesh->AddRef(); // the test's own, so a released mesh can still be read
    difftest::NotCounted quiet;
    gMeshes.push_back(mesh);
    return ok;
}
void ReleaseMeshes()
{
    for (nGZCompGeom::cITriangleSetShape *m : gMeshes) m->Release();
    difftest::NotCounted quiet;
    gMeshes.clear();
}
void MeshWords(std::vector<uint32_t> &words, nGZCompGeom::cITriangleSetShape *mesh)
{
    const uint32_t index = MeshIndex(mesh);
    words.push_back(index);
    if (index >= gMeshes.size()) return; // none, or a shape not in gMeshes (a fake the test holds there)
    const nGZCompGeom::cTriangleSetData *data = mesh->GetTriangleSet();
    words.push_back(uint32_t(data->mVertexEnd - data->mVertexBegin));
    words.push_back(uint32_t(data->mIndexEnd - data->mIndexBegin));
    for (const auto *v = data->mVertexBegin; v != data->mVertexEnd; ++v) mgfx::Bits(words, v, sizeof *v);
    for (const uint16_t *i = data->mIndexBegin; i != data->mIndexEnd; ++i) words.push_back(*i);
    // The tree holds the boxes built from the collision heights (BuildShape puts the drawn heights back afterwards).
    const nGZCompGeom::TriangleSet *set = nTSSG::cTerrainGeometryData::TriangleSetOf(mesh);
    words.push_back(uint32_t(set->mTree.mNodes.size()));
    for (const nGZCompGeom::AABBTreeNode &node : set->mTree.mNodes) mgfx::Bits(words, &node, sizeof node);
}

// ---- the pieces ----
uint32_t GraphId(const void *graph)
{
    for (unsigned k = 0; k < 2; ++k)
        if (graph == &gGraphs[k]) return k + 1;
    return graph ? 0xff : 0;
}

// The piece's class, by its table (the game's or our pair): cWallPiece, cWallSide, cWallTop or cWallVertexPiece.
constexpr uint32_t kPieceTable = 0xdb94d8, kSideTable = 0xdb94f8, kTopTable = 0xdb950c, kVertexPieceTable = 0xdb94e8;
uint32_t PieceTable(const Piece *p)
{
    uint32_t word;
    std::memcpy(&word, static_cast<const void *>(p), sizeof word);
    for (uint32_t rva : {kPieceTable, kSideTable, kTopTable, kVertexPieceTable})
        if (vtpair::IsTable(word, rva)) return rva;
    return ~0u;
}

void PieceWords(std::vector<uint32_t> &words, const Piece *p)
{
    const uint32_t table = PieceTable(p);
    words.insert(words.end(), {table, uint32_t(p->mVertices.size()), uint32_t(p->mIndices.size()),
                               uint32_t(p->mRecords.size()), p->mRefCount, GraphId(p->mGraph.mPtr), uint32_t(p->mId),
                               uint32_t(p->mFlag), uint32_t(p->mValue)});
    if (table == kSideTable || table == kTopTable) {
        const auto *const s = static_cast<const Node::cWallSegmentPiece *>(p);
        SegmentWords(words, s->mSegment);
        mgfx::Bits(words, &s->mLightMapV, 8);
    } else if (table == kVertexPieceTable) {
        VertexWords(words, static_cast<const Node::cWallVertexPiece *>(p)->mVertex);
    }
    if (!p->mVertices.empty()) mgfx::Bits(words, p->mVertices.data(), p->mVertices.size() * sizeof(nTSSG::WallVertex));
    if (!p->mRecords.empty()) mgfx::Bits(words, p->mRecords.data(), p->mRecords.size() * sizeof(nTSSG::WallPieceRecord));
    for (uint16_t i : p->mIndices) words.push_back(i);
}

// A piece's contents as the builders leave them: 0-3 vertices of drawn floats with a record each (where it stands on
// the grid, its flags mostly with the collision height, a drawn height, no shape index yet: 0x33d660 stores ~0 in both
// last words), 0-2 triangles of its own vertices.
void FillPiece(Piece *piece, std::mt19937 &rng)
{
    for (unsigned n = rng() % 4; n; --n) {
        nTSSG::WallVertex &v = piece->mVertices.emplace_back();
        for (float &f : v.pos) f = Coordinate(rng);
        for (float &f : v.normal) f = Coordinate(rng);
        for (float *uv : {v.uv0, v.uv1, v.uv2}) {
            uv[0] = Coordinate(rng);
            uv[1] = Coordinate(rng);
        }
    }
    const size_t vertices = piece->mVertices.size();
    if (vertices)
        for (unsigned n = 3 * (rng() % 3); n; --n) piece->mIndices.push_back(uint16_t(rng() % vertices));
    for (size_t n = vertices; n; --n) {
        nTSSG::WallPieceRecord &r = piece->mRecords.emplace_back();
        r.mPoint = {float(rng() % 3), float(rng() % 3), int32_t(rng() % 2)};
        const uint32_t flags = (rng() & 7) | (rng() & 0xff00);
        r.mFlags = rng() % 4 ? flags | nTSSG::WallPieceRecord::kCollisionHeight : flags;
        r.mHeight = Coordinate(rng);
        r.mShapeIndex = ~0u;
        r.mUnidentified18 = ~0u;
    }
}

// A plain built piece (SG_Wall_Piece): FillPiece's contents, sometimes the graph.
Node::PieceRef MakePiece(std::mt19937 &rng)
{
    auto *const piece = new Piece;
    FillPiece(piece, rng);
    if (rng() % 3 == 0) piece->mGraph = nGZSceneGraph::cGeometryNodeRef<nTSWorld::cWallGraph>(GraphOf(rng()));
    piece->mId = int32_t(rng() % 8) - 1;
    piece->mFlag = rng() % 3 ? uint8_t(rng() % 2) : uint8_t(rng());
    piece->mValue = int32_t(rng() % 5);
    return Node::PieceRef(piece);
}

// ---- the graph's vertices, edges and walls (nTSWorld::cIWallVertex, cIWallEdge, cIWallSection: plain thiscall) ----
template <unsigned N> constexpr std::array<Slot, N> UnsettledSlots()
{
    std::array<Slot, N> s{};
    for (Slot &x : s) x = {0, Ret::Int, false, "", ""};
    return s;
}
constexpr std::array<Slot, 10> MakeVertexSlots()
{
    auto s = UnsettledSlots<10>();
    s[5] = {0, Ret::Int, true, "Position", ""};
    s[7] = {0, Ret::Int, true, "FirstEdge", ""};
    return s;
}
constexpr std::array<Slot, 38> MakeEdgeSlots()
{
    auto s = UnsettledSlots<38>();
    s[13] = {0, Ret::Int, true, "OnextC", ""};
    s[28] = {0, Ret::Int, true, "Owner", ""};
    s[35] = {0, Ret::Int, true, "Vertex", ""};
    s[36] = {0, Ret::Int, true, "DestVertex", ""};
    return s;
}
constexpr std::array<Slot, 5> MakeSectionSlots()
{
    auto s = UnsettledSlots<5>();
    s[2] = {1, Ret::Int, true, "EdgeAtC", "u"};
    return s;
}
// The main toolbar (cITSMainToolbar, the cell GetCachedSingletonB reads): slot 26 Level, 28 View.
constexpr std::array<Slot, 36> MakeToolbarSlots()
{
    auto s = UnsettledSlots<36>();
    s[26] = {0, Ret::Int, true, "Level", ""};
    s[28] = {0, Ret::Int, true, "View", ""};
    return s;
}
constexpr auto kVertexSlots = MakeVertexSlots();
constexpr auto kEdgeSlots = MakeEdgeSlots();
constexpr auto kSectionSlots = MakeSectionSlots();
constexpr auto kToolbarSlots = MakeToolbarSlots();
constexpr drawfx::Iface kVertexIface{"WallVertex", 10, kVertexSlots.data(), false, drawfx::kTestTable};
constexpr drawfx::Iface kEdgeIface{"WallEdge", 38, kEdgeSlots.data(), false, drawfx::kTestTable};
constexpr drawfx::Iface kSectionIface{"WallSection", 5, kSectionSlots.data(), false, drawfx::kTestTable};
constexpr drawfx::Iface kToolbarIface{"MainToolbar", 36, kToolbarSlots.data(), false, drawfx::kTestTable};
constexpr uint32_t kToolbarCell = 0x10cc28c;

Fake gVertexAt, gEdges[3], gEnds[3], gSections[3], gOtherEdge; // FindVertex's answer
Fake gWall, gWallEdge, gWallStart;                              // FindWall's answer
Fake gToolbar;
// A section's slot 2 is EdgeAtC, not Release (the Fake's default for slot 2 counts references): answer the set edge.
uint32_t EdgeAtC(Fake &self, const uint32_t *) { return self.ret[2]; }

// A vertex fake's Position (slot 5): three words in value[0..2] (x and y as float bits, the level).
void Place(Fake &vertex, const LayerVertex &at)
{
    std::memcpy(&vertex.value[0], &at, sizeof at);
    vertex.Returns(5, &vertex.value[0]);
}
bool SamePoint(const LayerVertex &a, const LayerVertex &b) { return a.x == b.x && a.y == b.y && a.level == b.level; }

// FindVertex (slot 10): none a fifth of the time; otherwise a vertex with one to three edges in a ring (OnextC), each
// owned by a wall whose first edge it is or is not, ending mostly at a neighbour the node has a piece towards (the
// segments filed in the name maps), else one grid step away.
uint32_t FindVertex(Fake &, const uint32_t *a)
{
    std::mt19937 rng(Mix(gStandSalt, ++gStandCalls));
    if (rng() % 5 == 0) return 0;
    LayerVertex at;
    std::memcpy(&at, reinterpret_cast<const void *>(uintptr_t(a[0])), sizeof at);
    LayerVertex neighbour[8];
    unsigned nears = 0;
    if (gBase)
        for (const Node::SegmentNames *names : {&NodeAt(gBase)->mSideNames, &NodeAt(gBase)->mTopNames})
            for (const auto &entry : *names) {
                if (nears == 8) break;
                if (SamePoint(entry.first.from, at)) neighbour[nears++] = entry.first.to;
                else if (SamePoint(entry.first.to, at)) neighbour[nears++] = entry.first.from;
            }
    const unsigned n = 1 + rng() % 3;
    for (unsigned i = 0; i < n; ++i) {
        LayerVertex end = at;
        if (nears && rng() % 4) end = neighbour[rng() % nears];
        else if (rng() % 2) end.x += rng() % 2 ? 1.0f : -1.0f;
        else end.y += rng() % 2 ? 1.0f : -1.0f;
        Place(gEnds[i], end);
        gEdges[i].Returns(13, &gEdges[(i + 1) % n]);
        gEdges[i].Returns(28, &gSections[i]);
        gEdges[i].Returns(35, &gVertexAt);
        gEdges[i].Returns(36, &gEnds[i]);
        gSections[i].Returns(2, rng() % 2 ? &gEdges[i] : &gOtherEdge);
    }
    Place(gVertexAt, at);
    gVertexAt.Returns(7, &gEdges[0]);
    return P(&gVertexAt);
}

// FindWall (slot 12): none a quarter of the time; otherwise a wall whose first edge starts at either end of the
// segment, now and then moved a little (one ulp: still the same point to NearlyEqual), too far, or to another level.
uint32_t FindWall(Fake &, const uint32_t *a)
{
    std::mt19937 rng(Mix(gStandSalt, ++gStandCalls));
    if (rng() % 4 == 0) return 0;
    WallSegment segment;
    std::memcpy(&segment, reinterpret_cast<const void *>(uintptr_t(a[0])), sizeof segment);
    LayerVertex start = rng() % 2 ? segment.from : segment.to;
    switch (rng() % 8) {
    case 0: start.x = std::nextafter(start.x, 10.0f); break;
    case 1: start.y = std::nextafter(start.y, -10.0f); break;
    case 2: start.x += 1e-3f; break;
    case 3: start.level ^= 1; break;
    default: break;
    }
    Place(gWallStart, start);
    gWallEdge.Returns(35, &gWallStart);
    gWall.Returns(2, &gWallEdge);
    return P(&gWall);
}

// The ground height (worldheights::GroundHeightAt 0x7e4680, ours and the image's): the point noted, a drawn height from
// the point and the step's salt.
double __cdecl StandGround(const nTSWorld::WorldPoint *point)
{
    uint32_t words[3];
    std::memcpy(words, point, sizeof words);
    drawfx::Note("ground height at", {words[0], words[1], words[2]});
    return double(int(Mix(Mix(gStandSalt, words[0]), Mix(words[1], words[2])) % 97) - 48) / 16.0;
}

// The piece builders (cWallSegmentPiece::Build 0x339d90, cWallVertexPiece::Build 0x339e80, tested on their own),
// stood in on both sides: the piece as it is handed over and the arguments noted, then its flag set (as the builders
// store it) and contents drawn as FillPiece's. The +0x30 word is drawn too, wider than the game: only the piece
// constructor (-1) and MoveSide / MoveTop (-1 again, 0x33e51e) store it, so its reset is seen only on other values.
template <uint32_t Rva>
void __fastcall StandBuild(Piece *piece, void *, const WallSegment *ignoredWall, uint32_t flag, uint32_t flagged,
                           float paramA, float paramC, float paramB, int32_t paramD)
{
    std::vector<uint32_t> words{Rva, ignoredWall != nullptr, flag & 0xff, flagged & 0xff};
    if (ignoredWall) SegmentWords(words, *ignoredWall);
    mgfx::Bits(words, &paramA, 4);
    mgfx::Bits(words, &paramC, 4);
    mgfx::Bits(words, &paramB, 4);
    words.push_back(uint32_t(paramD));
    PieceWords(words, piece);
    mgfx::EmitChunks("build", words);
    std::mt19937 rng(Mix(gStandSalt, ++gStandCalls));
    piece->mFlag = uint8_t(flag);
    piece->mId = int32_t(rng() % 4) - 1;
    FillPiece(piece, rng);
}

void DrawToolbar(std::mt19937 &rng)
{
    gToolbar.Returns(26, uint32_t(int32_t(rng() % 4) - 1));
    gToolbar.Returns(28, rng() % 3 == 0 ? 1 + rng() % 2 : 0u);
}

struct Scope {
    lsfx::Scope base;
    shape::StandIn segmentBuild{0x339d90u, &Node::cWallSegmentPiece::Build, &StandBuild<0x339d90>};
    shape::StandIn vertexBuild{0x339e80u, &Node::cWallVertexPiece::Build, &StandBuild<0x339e80>};
    shape::StandIn ground{0x7e4680u, &worldheights::GroundHeightAt, &StandGround};
};

// The dynamic arrays' GetCapacity answered without a log entry (narrowing in the header): Render 0x33f2c0 asks both
// arrays (`call [eax+0x54]` at 0x33f31f and 0x33f326) and drops the answers; ours does not ask. The game's arrays
// answer a member (cDynamicVertexArrayDX::GetCapacity), so the dropped calls change nothing.
uint32_t __fastcall UnloggedCapacity(drawfx::Fake *self, void *) { return self->value[0]; }

void Build(uint32_t seed, drawfx::Cells &cells)
{
    lsfx::Build(seed, cells);
    for (drawfx::Fake &array : lsfx::s.dynamics) array.table[21] = reinterpret_cast<void *>(&UnloggedCapacity);
    std::mt19937 rng(seed * 747796405u + 11);
    for (unsigned k = 0; k < 2; ++k) {
        gGraphs[k].Reset<kGraph>(840 + k);
        gGraphs[k].Returns(15, rng() % 2 ? Node::kMaxWallSections - 4 + rng() % 8 : rng() % 0x900);
        gGraphs[k].On(10, &FindVertex);
        gGraphs[k].On(12, &FindWall);
    }
    gVertexAt.Reset<kVertexIface>(850);
    gOtherEdge.Reset<kEdgeIface>(851);
    for (unsigned i = 0; i < 3; ++i) {
        gEdges[i].Reset<kEdgeIface>(852 + i);
        gEnds[i].Reset<kVertexIface>(855 + i);
        gSections[i].Reset<kSectionIface>(858 + i);
        gSections[i].On(2, &EdgeAtC);
    }
    gWall.Reset<kSectionIface>(861);
    gWall.On(2, &EdgeAtC);
    gWallEdge.Reset<kEdgeIface>(862);
    gWallStart.Reset<kVertexIface>(863);
    // The toolbar is always there (the lot view makes it before any wall); its level and view drawn (PieceFlagged).
    gToolbar.Reset<kToolbarIface>(864);
    DrawToolbar(rng);
    cells.Set(kToolbarCell, &gToolbar);
    gDeclarations.Reset<devfx::kManager>(830);
    gDeclarations.On(3, &GiveDeclaration);
    gNoDeclaration = rng() % 4 == 0;
    lsfx::s.declaration.On(6, &devfx::IsCreated);
    lsfx::s.declaration.value[1] = rng() % 4 != 0;
    cells.Set(devfx::kDeclarationsManagerCell, &gDeclarations);
    // The static arrays' Create fails for an eighth of the seeds each (MakeDeviceBuffers' throws, caught).
    for (Fake &f : lsfx::s.statics) f.value[0] = rng() % 8 != 0;
    mgfx::w.director.On(3, &Director);
    {
        difftest::NotCounted quiet;
        gMeshes.clear();
    }
    for (const char *t : kSideNames) sgfx::gPool.Handle(t);
    for (const char *t : kTopNames) sgfx::gPool.Handle(t);
    for (const char *t : kVertexNames) sgfx::gPool.Handle(t);
    gBase = nullptr;
    gStandCalls = 0;
}

// ---- noting ----
template <class B> void BatchWords(std::vector<uint32_t> &words, const B &batch, bool counted)
{
    words.push_back(uint32_t(batch.mPieces.size()));
    if (counted) words.insert(words.end(), {batch.mVertexCount, batch.mIndexCount});
    for (const auto &[key, ref] : batch.mPieces) {
        mgfx::Bits(words, &key, sizeof key);
        PieceWords(words, ref.mPtr);
    }
}

void NoteState(const char *label, uint8_t *base)
{
    difftest::NotCounted bookkeeping;
    const Node *const n = NodeAt(base);
    std::vector<uint32_t> words{GraphId(n->mGraph.mPtr), uint32_t(n->mGraphTag)};
    mgfx::Bits(words, &n->mPieceParamA, 12);
    words.insert(words.end(), {uint32_t(n->mPieceParamD), uint32_t(n->mPieceFlag), uint32_t(n->mDirty),
                               uint32_t(n->mDynamic), Ptr(n->mDeclaration.mPtr), Ptr(n->mFormat.mPtr),
                               n->mIndexBase});
    MeshWords(words, n->mShape.mPtr);
    for (const Node::BatchMap *batches : {&n->mSides, &n->mTops}) {
        words.push_back(uint32_t(batches->size()));
        for (const auto &[name, batch] : *batches) {
            sgfx::NoteText("batch", name.c_str());
            // A batch's totals are set by CountBatches only (a new batch's are value-initialised by the stand's map).
            BatchWords(words, batch, true);
        }
    }
    BatchWords(words, n->mVertexBatch, true);
    for (const Node::SegmentNames *names : {&n->mSideNames, &n->mTopNames}) {
        words.push_back(uint32_t(names->size()));
        for (const auto &[segment, name] : *names) {
            SegmentWords(words, segment);
            sgfx::NoteText("segment batch", name.c_str());
        }
    }
    sgfx::NoteText("vertex batch name", n->mVertexBatchName.ToChar());
    words.push_back(0xeeee);
    for (const auto &e : n->mElements) {
        for (unsigned k = 0; k < 13; ++k) words.push_back(k == 3 ? Ptr(ElementWords(e)[3]) : ElementWords(e)[k]);
        words.insert(words.end(), {e.mPrepared, e.mGroup, uint32_t(e.mIndices.size()), e.mPrimitiveType, e.mFirstIndex});
        words.insert(words.end(), {e.mBaseVertex, e.mStateBlockBaseVertex, e.mStride0, e.mStride1});
        for (const auto &r : e.mRefs) words.push_back(Ptr(r.mPtr));
        lsfx::NoteCellText("element name", e.mName.mCell.mValue);
    }
    words.push_back(0xeeee);
    for (const auto &entry : n->mSubsets) {
        lsfx::NoteCellText("subset", entry.first.mCell.mValue);
        words.push_back(entry.second);
    }
    words.push_back(0xeeee);
    for (const auto &r : n->mRecords)
        words.insert(words.end(), {Ptr(r.mRef.mPtr), r.mVertexCount, r.mBaseVertex, r.mStream1Start});
    words.insert(words.end(), {uint32_t(n->mIndexArray.mPtr != nullptr), uint32_t(n->mVertexArray.mPtr != nullptr),
                               uint32_t(n->mSecondStreamArray.mPtr != nullptr), uint32_t(n->mResourcesReady)});
    words.insert(words.end(), InfoWords(n->mRenderInfo), InfoWords(n->mRenderInfo) + 11);
    // The bounds: the boxes BuildBounds keeps, the shape BuildShape lists, and the words beside them.
    words.insert(words.end(), {n->mBoundsInfo, uint32_t(n->mBoundsRecords == n->mBoundingBoxes.data()),
                               uint32_t(n->mBoundingBoxes.size()), n->mBoundsCount,
                               uint32_t(n->mBoundsData == n->mBounds.data()), uint32_t(n->mBounds.size())});
    for (const auto &r : n->mBoundingBoxes) mgfx::Bits(words, &r, sizeof r);
    for (const auto &r : n->mBounds) words.push_back(MeshIndex(r.mPtr));
    mgfx::EmitChunks(label, words);
}

// The static locks: the given bytes of each (by default as far as the creates asked), with the creates' sizes.
void NoteStaticLocks(const char *label, uint32_t vertexBytes = lsfx::s.statics[0].value[2],
                     uint32_t indexBytes = lsfx::s.statics[1].value[2])
{
    std::vector<uint32_t> words{lsfx::s.statics[0].value[2], lsfx::s.statics[1].value[2]};
    vertexBytes = (std::min<uint32_t>)(vertexBytes, lsfx::kVertexLockBytes);
    indexBytes = (std::min<uint32_t>)(indexBytes, lsfx::kIndexLockEntries * 2);
    mgfx::Bits(words, lsfx::s.vertexLock, vertexBytes & ~3u);
    words.push_back(0xeeee);
    mgfx::Bits(words, lsfx::s.indexLock, indexBytes & ~3u);
    if (indexBytes & 2) words.push_back(lsfx::s.indexLock[indexBytes / 2 - 1]);
    mgfx::EmitChunks(label, words);
}

// The vertices the node's batches hold (BuildElements' totals), checked against the static vertex lock (narrowing).
uint32_t NodeVertices(const Node *n)
{
    uint32_t total = 0;
    for (const Node::BatchMap *batches : {&n->mSides, &n->mTops})
        for (const auto &[name, batch] : *batches)
            for (const auto &[key, ref] : batch.mPieces) total += uint32_t(ref.mPtr->mVertices.size());
    for (const auto &[key, ref] : n->mVertexBatch.mPieces) total += uint32_t(ref.mPtr->mVertices.size());
    return total;
}
size_t BatchCount(const Node *n) { return n->mSides.size() + n->mTops.size() + !n->mVertexBatch.mPieces.empty(); }
// Not dirty, a node Rebuild can take as the game leaves it (narrowing in the header): elements for every batch, and on a
// static node with batches the device arrays made.
bool Rebuildable(const Node *n)
{
    const size_t batches = BatchCount(n);
    return n->mElements.size() >= batches &&
           (n->mDynamic || !batches || (n->mIndexArray.mPtr && n->mVertexArray.mPtr));
}
uint32_t NodeIndices(const Node *n)
{
    uint32_t total = 0;
    for (const Node::BatchMap *batches : {&n->mSides, &n->mTops})
        for (const auto &[name, batch] : *batches)
            for (const auto &[key, ref] : batch.mPieces) total += uint32_t(ref.mPtr->mIndices.size());
    for (const auto &[key, ref] : n->mVertexBatch.mPieces) total += uint32_t(ref.mPtr->mIndices.size());
    return total;
}

void NoteBox(const char *label, const nGZCompGeom::BoundBox &box)
{
    std::vector<uint32_t> words;
    mgfx::Bits(words, &box, sizeof box);
    mgfx::EmitChunks(label, words);
}

// ValidateIndices over elements and indices that disagree (as the floor node's test): an element's triangle count moved
// by one or its base vertex put anywhere, a few indices set so that, moved by the base of the element holding them, they
// land just under, at or past the vertex count. Put back afterwards on both sides.
template <class Rng, class Check> void MismatchedIndexCheck(Node *self, Rng &rng, Check check)
{
    const uint32_t count = (std::min<uint32_t>)(lsfx::s.statics[1].value[2] / 2, lsfx::kIndexLockEntries);
    const uint32_t vertexCount = lsfx::s.statics[0].value[2] / Node::kVertexStride;
    std::vector<std::pair<uint32_t, uint32_t>> kept;
    for (auto &e : self->mElements) {
        kept.emplace_back(e.mPrimitiveCount, e.mBaseVertex);
        if (rng() % 3 == 0) e.mPrimitiveCount = uint32_t((std::max)(0, int(e.mPrimitiveCount) + int(rng() % 3) - 1));
        if (rng() % 3 == 0) e.mBaseVertex = vertexCount ? rng() % vertexCount : 0;
    }
    const std::vector<uint16_t> lock(lsfx::s.indexLock, lsfx::s.indexLock + count);
    for (unsigned n = rng() % 4; count && n--;) {
        const uint32_t at = rng() % count;
        uint32_t base = 0, limit = 0; // the base of the element whose triangles hold index `at`, as ValidateIndices walks
        for (const auto &e : self->mElements) {
            base = e.mBaseVertex;
            if (at < (limit += e.mPrimitiveCount * 3)) break;
        }
        const uint32_t edge = vertexCount + rng() % 3; // just under, at or past the vertex count once moved by the base
        lsfx::s.indexLock[at] = uint16_t(edge ? edge - 1 - base : 0);
    }
    check();
    std::copy(lock.begin(), lock.end(), lsfx::s.indexLock);
    for (size_t i = 0; i < kept.size(); ++i) {
        self->mElements[i].mPrimitiveCount = kept[i].first;
        self->mElements[i].mBaseVertex = kept[i].second;
    }
}

void NoteRefs(const char *label)
{
    lsfx::NoteRefs(label);
    drawfx::Note("graph refs", {uint32_t(gGraphs[0].refs), uint32_t(gGraphs[1].refs), uint32_t(gDeclarations.refs)});
}

uint32_t TableRole(uint32_t word)
{
    if (!word) return 0;
    const void *table = reinterpret_cast<const void *>(uintptr_t(word));
    const uint32_t *col = static_cast<const uint32_t *const *>(table)[-1];
    return col[1]; // the face's offset as the complete object locator gives it
}

void CheckTables(difftest::Context &ctx, uint8_t *base, bool original)
{
    for (unsigned k = 0; k < 6; ++k)
        if (!vtpair::IsTableOf(*reinterpret_cast<const uint32_t *>(base + kFaces[k]),
                               original ? vtpair::Side::Original : vtpair::Side::Ours, kGameTables[k]))
            ctx.Fail("%s side: the face at +0x%x does not store table 0x%x", original ? "original" : "our", kFaces[k],
                     kGameTables[k]);
}

// The game table a destroyed node's face is left holding, as its RVA (the side's registered table of that class), or
// ~0 for a word that is no registered table. Narrowing (as cFenceGeometryNode's test, whose pairs these are): at +0x0
// the original's last store is cAbstractBehaviorTypeT's table (0xe696bc), one base below the graph node's; our base
// there has an empty destructor whose store the compiler leaves out. A store into an object whose lifetime has ended.
constexpr uint32_t kGraphTable = 0xe6978c, kBehaviorTypeTable = 0xe696bc;
uint32_t LeftTable(uint32_t word, bool original)
{
    if (original && word == uint32_t(uintptr_t(GameAddress(kBehaviorTypeTable)))) return kGraphTable;
    size_t n = 0;
    const vtpair::Pair *const pairs = vtpair::Pairs(n);
    for (size_t i = 0; i < n; ++i)
        if (word == (original ? pairs[i].game : pairs[i].ours)) return pairs[i].gameRva;
    return ~0u;
}

// The words the original's constructor leaves as the heap had them (ours zeroes them), set to one common value on both
// sides (narrowing in the header).
void Settle(uint8_t *base)
{
    Node *const n = NodeAt(base);
    n->mIndexBase = 0x1b1b1b1b;
    n->mVertexBatch.mVertexCount = 0x2c2c2c2c;
    n->mVertexBatch.mIndexCount = 0x3d3d3d3d;
}

using Factory = Face *(__cdecl *)();
// A node from either side's factory, counted once by the test, its range set, its first-index word set.
uint8_t *Make(difftest::Context &ctx, bool original)
{
    Face *const face = original ? ctx.Original<Factory>(kFactory)() : Node::Create();
    uint8_t *const base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
    drawfx::AddRange(base, Node::kSize, sgfx::kNodeTag);
    gBase = base;
    lsfx::gNode = base;
    Settle(base);
    drawfx::Note("addref", face->AddRef()); // the factory's answer holds no count
    return base;
}

// What a node holds for its destructor to free: batches of pieces, the name maps, a graph, a format, a declaration.
void Fill(uint8_t *base, std::mt19937 &rng)
{
    Node *const n = NodeAt(base);
    gStandSalt = rng();
    for (unsigned k = rng() % 8; k; --k) {
        const WallSegment segment = RandomSegment(rng);
        switch (rng() % 3) {
        case 0: {
            const int32_t arg2 = int32_t(rng() % 4);
            const char *const name = kSideNames[rng() % 3];
            FaceAt(base)->AddSide(&segment, arg2, name, nullptr);
            break;
        }
        case 1: {
            const int32_t arg2 = int32_t(rng() % 4);
            const char *const name = kTopNames[rng() % 2];
            FaceAt(base)->AddTop(&segment, arg2, name, nullptr);
            break;
        }
        default: {
            const LayerVertex v = RandomVertex(rng);
            FaceAt(base)->AddVertexPiece(&v, nullptr);
            break;
        }
        }
    }
    if (rng() % 2) {
        nTSWorld::cWallGraph *const graph = GraphOf(rng());
        FaceAt(base)->SetWallGraph(graph, int32_t(rng() % 5));
    }
    if (rng() % 2) FaceAt(base)->Initialize();
    if (rng() % 2) FaceAt(base)->SetName(kVertexNames[rng() % 2]);
    if (rng() % 3 == 0) lsfx::Hold(n->mShape, rng);
    if (rng() % 3 == 0) {
        ++lsfx::s.declaration.refs;
        n->mDeclaration.mPtr = reinterpret_cast<decltype(n->mDeclaration.mPtr)>(&lsfx::s.declaration);
    }
}

} // namespace

DIFF_TEST(SG_Wall_Construct, kFactory)
{
    // Also reached: cWallGeometryNode 0x338000, ~cWallGeometryNode 0x338420, `scalar deleting destructor' 0x338a70,
    // cWallPiece::Release 0x33ea70 (through the pieces' own table on both sides).
    Scope scope;
    gCtx = &ctx;
    using Construct = Node *(__fastcall *)(Node *, void *, uint32_t);
    using Deleting = void *(__fastcall *)(void *, void *, uint32_t);
    static constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff};
    unsigned modes[4] = {};
    sgfx::CheckSides(ctx, "wall construct", 240, Build, [&](bool original, std::mt19937 &rng) {
        const unsigned mode = rng() % 4;
        drawfx::Note("mode", mode);
        if (!original) ++modes[mode];
        uint8_t *base = nullptr;
        if (mode == 0) {
            base = Make(ctx, original);
        } else {
            base = static_cast<uint8_t *>(std::malloc(Node::kSize));
            std::memset(base, 0, Node::kSize);
            gBase = base;
            lsfx::gNode = base;
            const Construct construct = original ? ctx.Original<Construct>(0x338000) : &A::Construct;
            drawfx::Note("constructed", P(construct(NodeAt(base), nullptr, 1)) - P(base));
            drawfx::AddRange(base, Node::kSize, sgfx::kNodeTag);
            Settle(base);
            FaceAt(base)->AddRef();
        }
        CheckTables(ctx, base, original);
        for (uint32_t off : kFaces) drawfx::Note("role", TableRole(*reinterpret_cast<const uint32_t *>(base + off)));
        NoteState("built", base);
        if (rng() % 2) NodeAt(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[0]));
        Fill(base, rng);
        NoteState("filled", base);
        NoteRefs("refs filled");

        drawfx::gLog.reserve(drawfx::gLog.size() + 256);
        shape::DeleteRecorder deletes;
        bool keep = false;
        if (mode == 1) {
            deletes.Begin();
            if (original) ctx.Original<void(__fastcall *)(void *, void *)>(0x338420)(base, nullptr);
            else NodeAt(base)->~Node();
            deletes.End();
            keep = true;
        } else if (mode == 2) {
            const uint32_t flags = kFlags[rng() % 8];
            drawfx::Note("flags", flags);
            deletes.Begin();
            void *r;
            if (rng() % 2) {
                const void *const vfptr = *static_cast<void *const *>(static_cast<void *>(base + 0x14));
                r = static_cast<const Deleting *>(vfptr)[12](base + 0x14, nullptr, flags);
            } else {
                r = original ? ctx.Original<Deleting>(0x338a70)(base, nullptr, flags)
                             : A::DeletingDestruct(NodeAt(base), nullptr, flags);
            }
            deletes.End();
            drawfx::Note("deleted", P(r) - P(base));
            keep = !(flags & 1);
        } else {
            FaceAt(base)->AddRef();
            drawfx::Note("release", FaceOf(base, rng() % 6)->Release());
            deletes.Begin();
            drawfx::Note("last release", FaceOf(base, rng() % 6)->Release());
            deletes.End();
        }
        gBase = nullptr;
        lsfx::gNode = nullptr;
        rwfx::NoteDeletes(deletes, base);
        if (deletes.Overflowed()) ctx.Fail("mode %u: more than %d deletes", mode, shape::DeleteRecorder::kMax);
        if (deletes.Deleted(base) == keep) ctx.Fail("mode %u: the node %s", mode, keep ? "deleted" : "kept");
        if (keep) {
            for (uint32_t off : kFaces) {
                const uint32_t word = *reinterpret_cast<const uint32_t *>(base + off);
                const uint32_t left = LeftTable(word, original);
                if (left == ~0u)
                    ctx.Fail("%s side: the face at +0x%x is left at 0x%x, no registered table",
                             original ? "original" : "our", off,
                             original ? word - uint32_t(uintptr_t(GameAddress(0))) : word);
                drawfx::Note("left table", left);
            }
            std::free(base);
        }
        deletes.Release();
        ReleaseMeshes();
        NoteRefs("refs after");
        sgfx::gPool.NoteCounts();
    });
    w.manager.Drop();
    if (modes[0] < 30 || modes[1] < 30 || modes[2] < 30 || modes[3] < 30)
        ctx.Fail("modes %u %u %u %u", modes[0], modes[1], modes[2], modes[3]);
}

DIFF_TEST(SG_Wall_Ops, 0x339860)
{
    // Also reached: QueryInterface 0x33e720, GetTypeInfo 0x33fb20, Write 0x33feb0, IsSupported 0x33d3a0, Begin 0x33d430,
    // Render 0x33f2c0, Initialize 0x33d598, SetWallGraph 0x33f6e0, SetDynamic 0x33f295, SetPieceParamB 0x33f6c0,
    // SetPieceFlag 0x33ee70, SetName 0x33f4bf, ClearChanged 0x33a573, HasVertexPieces 0x33d584, CanAddWalls 0x33a542,
    // CountBatches 0x33a5a0, CountSegmentBatch 0x33a620, CountVertexBatch 0x33a6a0, BuildElements 0x339750,
    // FillSegmentBatch 0x33fa10, FillVertexBatch 0x33fa90, Draw 0x33d490, AddSide 0x338ac0, RemoveSide 0x33eaa0,
    // MoveSide 0x33e420, AddTop 0x338e80, RemoveTop 0x33ec40, MoveTop 0x33e580, AddVertexPiece 0x33e7b0,
    // UpdateVertexHeights 0x33f4f0, UpdateWallHeights 0x33efe0, UpdateAllHeights 0x33f17e, MarkSegmentsChanged 0x33e050,
    // FileSide 0x338c30, FileTop 0x338ff0, PieceFlagged 0x33fe60, UpdateSide 0x33f7d0, UpdateTop 0x33f8b0, UpdatePiece
    // 0x33f720, UpdateVertexPiece 0x33f990, UpdateVertexHeight 0x33eea0, GroundHeightUnder 0x33fcc0.
    using VoidFn = void(__fastcall *)(void *, void *);
    using BoolFn = bool(__fastcall *)(void *, void *);
    using GraphFn = void(__fastcall *)(void *, void *, nTSWorld::cWallGraph *, int32_t);
    using WordFn = void(__fastcall *)(void *, void *, uint32_t);
    using FloatFn = void(__fastcall *)(void *, void *, float);
    using NameFn = void(__fastcall *)(void *, void *, const char *);
    using CanFn = bool(__fastcall *)(void *, void *, uint32_t);
    using QiFn = bool(__fastcall *)(Node *, void *, uint32_t, void **);
    using InfoFn = cPersistTypeInfo *(__fastcall *)(void *, void *, cPersistTypeInfo *);
    using WriteFn = void(__fastcall *)(void *, void *, ifaces::cIGZPersistWriter *);
    using SupportedFn = bool(__fastcall *)(void *, void *, uint32_t);
    using BeginFn = void(__fastcall *)(void *, void *, uint32_t, nGZSceneGraph::cGeometryRenderContext *, uint32_t);
    using RenderFn = uint32_t(__fastcall *)(void *, void *, uint32_t, nGZSceneGraph::cGeometryRenderContext *, uint32_t,
                                            uint32_t);
    using SelfFn = void(__fastcall *)(Node *, void *);
    using DirtyFn = void(__fastcall *)(Node *, void *, uint32_t);
    using AddFn = void(__fastcall *)(Node *, void *, const char *, uint32_t, uint32_t, uint32_t *, uint32_t *, uint32_t *);
    using AppendFn = void(__fastcall *)(Node *, void *, const char *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    using PieceBoundsFn = nGZCompGeom::BoundBox *(__fastcall *)(Node *, void *, nGZCompGeom::BoundBox *,
                                                                const std::vector<nTSSG::WallVertex> *);
    using SegmentBoundsFn = nGZCompGeom::BoundBox *(__fastcall *)(Node *, void *, nGZCompGeom::BoundBox *,
                                                                  const Node::SegmentBatch *);
    using VertexBoundsFn = nGZCompGeom::BoundBox *(__fastcall *)(Node *, void *, nGZCompGeom::BoundBox *,
                                                                 const Node::VertexBatch *);
    using SegmentVerticesFn = void(__fastcall *)(Node *, void *, uint8_t *, const Node::SegmentBatch *, uint32_t);
    using VertexVerticesFn = void(__fastcall *)(Node *, void *, uint8_t *, const Node::VertexBatch *, uint32_t);
    using SegmentIndicesFn = void(__fastcall *)(Node *, void *, const Node::SegmentBatch *, uint16_t *, uint32_t);
    using VertexIndicesFn = void(__fastcall *)(Node *, void *, const Node::VertexBatch *, uint16_t *, uint32_t);
    using SegmentCopyFn = void(__fastcall *)(Node *, void *, void *, void *, const Node::SegmentBatch *);
    using VertexCopyFn = void(__fastcall *)(Node *, void *, void *, void *, const Node::VertexBatch *);
    using SegmentCountFn = void(__fastcall *)(Node *, void *, Node::SegmentBatch *);
    using VertexCountFn = void(__fastcall *)(Node *, void *, Node::VertexBatch *);
    using SegmentFillFn = void(__fastcall *)(Node *, void *, const Node::SegmentBatch *, nGZGraphic4::cIDynamicVertexArray *,
                                             nGZGraphic4::cIDynamicVertexArray *, uint32_t *, uint32_t *);
    using VertexFillFn = void(__fastcall *)(Node *, void *, const Node::VertexBatch *, nGZGraphic4::cIDynamicVertexArray *,
                                            nGZGraphic4::cIDynamicVertexArray *, uint32_t *, uint32_t *);
    using DrawFn = void(__fastcall *)(Node *, void *, nGZSceneGraph::cGeometryRenderContext *,
                                      const nGZSceneGraph::cGeometryNodeElement *, uint32_t, uint32_t,
                                      nGZGraphic4::cIDynamicVertexArray *, nGZGraphic4::cIDynamicVertexArray *);
    using AddPieceFn = void(__fastcall *)(void *, void *, const WallSegment *, int32_t, const char *, const WallSegment *);
    using AddVertexFn = void(__fastcall *)(void *, void *, const LayerVertex *, const WallSegment *);
    using RemovePieceFn = void(__fastcall *)(void *, void *, const WallSegment *, const char *);
    using MovePieceFn = void(__fastcall *)(void *, void *, const WallSegment *, const char *, const char *);
    using VertexHeightsFn = void(__fastcall *)(void *, void *, const LayerVertex *, int32_t);
    using WallHeightsFn = void(__fastcall *)(void *, void *, const WallSegment *, int32_t);
    using AllHeightsFn = void(__fastcall *)(void *, void *, int32_t);
    using MarkFn = void(__fastcall *)(void *, void *, const std::vector<WallSegment> *);
    using BoolSelfFn = bool(__fastcall *)(Node *, void *);
    using GroundFn = double(__cdecl *)(const nTSWorld::WorldPoint *, int32_t);
    using FileFn = void(__fastcall *)(Node *, void *, const WallSegment *, Piece *, const char *);
    using UpdateFn = void(__fastcall *)(Node *, void *, const WallSegment *, int32_t, uint32_t);
    using UpdatePieceFn = void(__fastcall *)(Node *, void *, Node::cWallSegmentPiece *, int32_t, uint32_t, uint32_t);
    using UpdateVertexPieceFn = void(__fastcall *)(Node *, void *, Node::cWallVertexPiece *, int32_t);
    using VertexHeightFn = void(__fastcall *)(Node *, void *, nTSSG::WallVertex *, const nTSSG::WallPieceRecord *, int32_t,
                                              uint32_t, uint32_t, float, float);
    Scope scope;
    gCtx = &ctx;
    unsigned ops[16][2] = {}; // [op][a path inside it]
    unsigned staleTail = 0;   // dynamic Renders of an element past the batches but not the last
    unsigned helpers[14] = {}; // op 13's helpers run (not skipped)
    unsigned validated[2] = {}; // op 13's index checks: passed, thrown
    unsigned pieceOps[13] = {}; // op 3's slots and helpers run (not skipped)
    sgfx::CheckSides(ctx, "wall ops", 400, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = Make(ctx, original);
        Node *const node = NodeAt(base);
        Face *const face = FaceAt(base);
        void *const faceWord = face; // the hook entries' `this`
        auto hook = [&](uint32_t rva, auto ours) { return original ? ctx.Original<decltype(ours)>(rva) : ours; };
        node->mKey.type = 0x1000 + rng() % 0x100;
        ++w.container.refs; // Write writes the container's record
        node->mContainer.mPtr = reinterpret_cast<decltype(node->mContainer.mPtr)>(&w.container);
        if (rng() % 2) node->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[0]));
        const unsigned initialise = rng() % 3; // left uninitialised a third of the time: a null format is drawn too
        if (initialise == 0) face->Initialize();
        else if (initialise == 1) hook(0x33d598, VoidFn(&A::Initialize))(faceWord, nullptr);
        NoteState("made", base);
        for (int step = 0; step < 40; ++step) {
            const unsigned op = rng() % 16;
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            drawfx::Note("op", op);
            gStandSalt = rng();
            if (NodeVertices(node) * Node::kVertexStride > lsfx::kVertexLockBytes ||
                NodeIndices(node) > lsfx::kIndexLockEntries) {
                ctx.Fail("step %d: the node's %u vertices or %u indices pass the static locks (narrowing)", step,
                         NodeVertices(node), NodeIndices(node));
                break;
            }
            const bool viaHook = rng() % 2;
            const WallSegment segment = RandomSegment(rng);
            const WallSegment other = RandomSegment(rng);
            const LayerVertex vertex = RandomVertex(rng);
            const int32_t arg = int32_t(rng() % 6) - 1;
            const uint32_t junk = rng() % 3 == 0 ? rng() & 0xffffff00u : 0;
            unsigned path = 0;
            switch (op) {
            case 0: {
                path = !node->mSideNames.empty();
                const char *const name = kSideNames[rng() % 3];
                const WallSegment *const ignored = rng() % 2 ? &other : nullptr;
                if (viaHook) hook(0x338ac0, AddPieceFn(&A::AddSide))(faceWord, nullptr, &segment, arg, name, ignored);
                else face->AddSide(&segment, arg, name, ignored);
                break;
            }
            case 1: {
                path = !node->mTopNames.empty();
                const char *const name = kTopNames[rng() % 2];
                const WallSegment *const ignored = rng() % 2 ? &other : nullptr;
                if (viaHook) hook(0x338e80, AddPieceFn(&A::AddTop))(faceWord, nullptr, &segment, arg, name, ignored);
                else face->AddTop(&segment, arg, name, ignored);
                break;
            }
            case 2: {
                path = node->mVertexBatch.mPieces.empty();
                const WallSegment *const ignored = rng() % 2 ? &other : nullptr;
                if (viaHook) hook(0x33e7b0, AddVertexFn(&A::AddVertexPiece))(faceWord, nullptr, &vertex, ignored);
                else face->AddVertexPiece(&vertex, ignored);
                break;
            }
            case 3: { // the piece slots (0-6) and their helpers direct (7-12), each side its own
                const unsigned which = rng() % 13;
                path = which >= 7;
                drawfx::Note("piece op", which);
                const bool top = rng() % 2;
                const int32_t raised = int32_t(rng() % 3);
                Node::BatchMap &batches = top ? node->mTops : node->mSides;
                const char *const *const names = top ? kTopNames : kSideNames;
                const unsigned nameCount = top ? 2 : 3;
                // A segment the family files (its batch's name kept as a string: the batch may go), or none.
                std::string filedName;
                WallSegment filed = segment;
                Node::cWallSegmentPiece *filedPiece = nullptr;
                if (!batches.empty()) {
                    const auto batch = std::next(batches.begin(), rng() % batches.size());
                    auto &pieces = batch->second.mPieces;
                    if (!pieces.empty()) {
                        const auto held = std::next(pieces.begin(), rng() % pieces.size());
                        filedName = batch->first;
                        filed = held->first;
                        filedPiece = static_cast<Node::cWallSegmentPiece *>(held->second.mPtr);
                    }
                }
                drawfx::Note("filed", uint8_t(filedPiece != nullptr));
                auto withGraph = [&] { // the height updates ask the graph (narrowing in the header)
                    if (!node->mGraph.mPtr) face->SetWallGraph(GraphOf(rng()), int32_t(rng() % 3) - 1);
                };
                bool ran = true;
                switch (which) {
                case 0: { // Remove: a segment the named batch holds, or (sides only) a name with no batch
                    if (!(ran = filedPiece != nullptr || !top)) break;
                    const bool none = !filedPiece || (!top && rng() % 4 == 0);
                    const std::string name = none ? (top ? "wall_top_none" : "wall_side_none") : filedName;
                    const WallSegment &s = none ? segment : filed;
                    if (viaHook)
                        hook(top ? 0x33ec40 : 0x33eaa0, RemovePieceFn(top ? &A::RemoveTop : &A::RemoveSide))(
                            faceWord, nullptr, &s, name.c_str());
                    else if (top) face->RemoveTop(&s, name.c_str());
                    else face->RemoveSide(&s, name.c_str());
                    break;
                }
                case 1: { // Move: a filed piece from its batch to one of the family's names
                    if (!(ran = filedPiece != nullptr)) break;
                    const char *const to = names[rng() % nameCount];
                    if (viaHook)
                        hook(top ? 0x33e580 : 0x33e420, MovePieceFn(top ? &A::MoveTop : &A::MoveSide))(
                            faceWord, nullptr, &filed, filedName.c_str(), to);
                    else if (top) face->MoveTop(&filed, filedName.c_str(), to);
                    else face->MoveSide(&filed, filedName.c_str(), to);
                    break;
                }
                case 2: { // UpdateVertexHeights: mostly at a filed segment's end
                    withGraph();
                    const LayerVertex at = filedPiece && rng() % 4 ? (rng() % 2 ? filed.from : filed.to) : vertex;
                    if (viaHook) hook(0x33f4f0, VertexHeightsFn(&A::UpdateVertexHeights))(faceWord, nullptr, &at, raised);
                    else face->UpdateVertexHeights(&at, raised);
                    break;
                }
                case 3: { // UpdateWallHeights: a filed segment, either way round, or any
                    withGraph();
                    WallSegment s = filed;
                    if (rng() % 2) std::swap(s.from, s.to);
                    if (viaHook) hook(0x33efe0, WallHeightsFn(&A::UpdateWallHeights))(faceWord, nullptr, &s, raised);
                    else face->UpdateWallHeights(&s, raised);
                    break;
                }
                case 4:
                    if (viaHook) hook(0x33f17e, AllHeightsFn(&A::UpdateAllHeights))(faceWord, nullptr, raised);
                    else face->UpdateAllHeights(raised);
                    break;
                case 5: { // MarkSegmentsChanged: filed and other segments, over elements with drawn changed bytes
                    for (nGZSceneGraph::cGeometryNodeElement &e : node->mElements)
                        e.mPrepared = uint16_t((rng() % 2) << 8 | rng() % 4);
                    std::vector<WallSegment> segments;
                    for (unsigned n = rng() % 5; n; --n) {
                        WallSegment s = RandomSegment(rng);
                        if (!node->mSideNames.empty() && rng() % 2)
                            s = std::next(node->mSideNames.begin(), rng() % node->mSideNames.size())->first;
                        segments.push_back(s);
                    }
                    if (viaHook) hook(0x33e050, MarkFn(&A::MarkSegmentsChanged))(faceWord, nullptr, &segments);
                    else face->MarkSegmentsChanged(&segments);
                    break;
                }
                case 6: { // the add slots' flagged argument: the toolbar redrawn, the piece flag sometimes set
                    DrawToolbar(rng);
                    if (rng() % 3 == 0) face->SetPieceFlag(rng() % 2);
                    if (rng() % 3 == 0) face->SetWallGraph(node->mGraph.mPtr, int32_t(rng() % 4) - 1);
                    const char *const name = names[rng() % nameCount];
                    const WallSegment *const ignored = rng() % 2 ? &other : nullptr;
                    if (top) face->AddTop(&segment, arg, name, ignored);
                    else face->AddSide(&segment, arg, name, ignored);
                    break;
                }
                case 7:
                    DrawToolbar(rng);
                    if (rng() % 3 == 0) face->SetPieceFlag(rng() % 2);
                    drawfx::Note("flagged", uint8_t(hook(0x33fe60, BoolSelfFn(&A::PieceFlagged))(node, nullptr)));
                    break;
                case 8: { // GroundHeightUnder: the stand's answer through the cdecl helper
                    const nTSWorld::WorldPoint point{Coordinate(rng), Coordinate(rng), int32_t(rng() % 2)};
                    const double h = hook(0x33fcc0, GroundFn(&A::GroundHeightUnder))(&point, int32_t(rng() % 3));
                    uint32_t bits[2];
                    std::memcpy(bits, &h, sizeof bits);
                    drawfx::Note("ground", {bits[0], bits[1]});
                    break;
                }
                case 9: { // FileSide / FileTop: a new piece (as the add slots make it) under a family name
                    Node::cWallSegmentPiece *const piece =
                        top ? static_cast<Node::cWallSegmentPiece *>(new Node::cWallTop)
                            : static_cast<Node::cWallSegmentPiece *>(new Node::cWallSide);
                    const Node::PieceRef held(piece);
                    piece->mSegment = rng() % 2 ? filed : segment;
                    FillPiece(piece, rng);
                    hook(top ? 0x338ff0 : 0x338c30, FileFn(top ? &A::FileTop : &A::FileSide))(
                        node, nullptr, &piece->mSegment, piece, names[rng() % nameCount]);
                    break;
                }
                case 10: { // UpdateSide / UpdateTop: a filed segment or any, a mask of the record bits
                    const uint32_t mask = std::array<uint32_t, 4>{1, 2, 4, 7}[rng() % 4];
                    hook(top ? 0x33f8b0 : 0x33f7d0, UpdateFn(top ? &A::UpdateTop : &A::UpdateSide))(
                        node, nullptr, &filed, raised, mask);
                    break;
                }
                case 11: { // UpdatePiece on a filed piece, or UpdateVertexPiece on a vertex piece
                    if (rng() % 2) {
                        if (!(ran = filedPiece != nullptr)) break;
                        const uint32_t mask = std::array<uint32_t, 4>{1, 2, 4, 7}[rng() % 4];
                        hook(0x33f720, UpdatePieceFn(&A::UpdatePiece))(node, nullptr, filedPiece, raised, mask,
                                                                     uint32_t(top) | junk);
                    } else {
                        auto &pieces = node->mVertexBatch.mPieces;
                        if (!(ran = !pieces.empty())) break;
                        auto *const piece = static_cast<Node::cWallVertexPiece *>(
                            std::next(pieces.begin(), rng() % pieces.size())->second.mPtr);
                        hook(0x33f990, UpdateVertexPieceFn(&A::UpdateVertexPiece))(node, nullptr, piece, raised);
                    }
                    break;
                }
                default: { // UpdateVertexHeight on a filed piece's vertex and its record
                    if (!(ran = filedPiece && !filedPiece->mVertices.empty())) break;
                    const size_t i = rng() % filedPiece->mVertices.size();
                    const float unused1 = Coordinate(rng), unused2 = Coordinate(rng);
                    hook(0x33eea0, VertexHeightFn(&A::UpdateVertexHeight))(
                        node, nullptr, &filedPiece->mVertices[i], &filedPiece->mRecords[i], raised,
                        uint32_t(rng() % 2) | junk, uint32_t(rng() % 2) | junk, unused1, unused2);
                    break;
                }
                }
                if (!original && ran) ++pieceOps[which];
                break;
            }
            case 4: {
                nTSWorld::cWallGraph *const graph = rng() % 4 == 0 ? nullptr : GraphOf(rng());
                path = graph == node->mGraph.mPtr;
                const int32_t tag = int32_t(rng() % 5) - 1;
                if (viaHook) hook(0x33f6e0, GraphFn(&A::SetWallGraph))(faceWord, nullptr, graph, tag);
                else face->SetWallGraph(graph, tag);
                break;
            }
            case 5: { // SetDynamic: the path chosen and the node rebuilt
                const bool dynamic = rng() % 3 != 0;
                path = dynamic;
                if (viaHook) hook(0x33f295, WordFn(&A::SetDynamic))(faceWord, nullptr, uint32_t(dynamic) | junk);
                else face->SetDynamic(dynamic);
                if (!dynamic) NoteStaticLocks("static locks");
                break;
            }
            case 6: { // the setters
                const float value = Coordinate(rng);
                switch (path = rng() % 6) {
                case 0: face->SetPieceParamA(value); break;
                case 1:
                    if (viaHook) hook(0x33f6c0, FloatFn(&A::SetPieceParamB))(faceWord, nullptr, value);
                    else face->SetPieceParamB(value);
                    break;
                case 2: face->SetPieceParamC(value); break;
                case 3: face->SetPieceParamD(int32_t(rng() % 5) - 1); break;
                case 4: {
                    const bool flag = rng() % 2;
                    if (viaHook) hook(0x33ee70, WordFn(&A::SetPieceFlag))(faceWord, nullptr, uint32_t(flag) | junk);
                    else face->SetPieceFlag(flag);
                    break;
                }
                default: {
                    const char *const name = kVertexNames[rng() % 2];
                    if (viaHook) hook(0x33f4bf, NameFn(&A::SetName))(faceWord, nullptr, name);
                    else face->SetName(name);
                    break;
                }
                }
                path = path >= 3;
                break;
            }
            case 7: { // ClearChanged, HasVertexPieces, CanAddWalls
                switch (path = rng() % 3) {
                case 0:
                    for (auto &e : node->mElements) {
                        const uint32_t changed = rng() % 4;
                        e.mPrepared |= uint16_t(changed << 8 | rng() % 4);
                    }
                    if (viaHook) hook(0x33a573, VoidFn(&A::ClearChanged))(faceWord, nullptr);
                    else face->ClearChanged();
                    break;
                case 1:
                    drawfx::Note("has vertex pieces",
                                 uint8_t(viaHook ? hook(0x33d584, BoolFn(&A::HasVertexPieces))(faceWord, nullptr)
                                                 : face->HasVertexPieces()));
                    break;
                default: {
                    static constexpr uint32_t kCounts[] = {0, 1, 2, 4, 8, 0x834, 0x835, 0x7fffffff, 0xffffffff};
                    const uint32_t count = rng() % 2 ? kCounts[rng() % 9] : rng() % 8;
                    drawfx::Note("can add walls",
                                 {count, uint8_t(viaHook ? hook(0x33a542, CanFn(&A::CanAddWalls))(faceWord, nullptr, count)
                                                         : face->CanAddWalls(count))});
                    break;
                }
                }
                path = path != 0;
                break;
            }
            case 8: { // Rebuild
                const bool dirty = node->mDirty || rng() % 4 == 0 || !Rebuildable(node);
                if (dirty && rng() % 3 == 0) { // stale state from before: a dirty rebuild drops it
                    for (auto *ref : {&node->mIndexArray, &node->mVertexArray, &node->mSecondStreamArray}) {
                        if (ref->mPtr || rng() % 2) continue;
                        auto *const held = reinterpret_cast<cIGZUnknown *>(&w.objects[rng() % mgfx::kObjects]);
                        held->AddRef();
                        ref->mPtr = held;
                    }
                }
                node->mDirty = dirty;
                path = dirty;
                if (viaHook) hook(0x339860, SelfFn(&A::Rebuild))(node, nullptr);
                else node->Rebuild();
                if (!node->mDynamic) NoteStaticLocks("static locks");
                break;
            }
            case 9: { // QueryInterface through a face, or the hook entry
                static constexpr uint32_t kIids[] = {Face::kIid,
                                                     nGZSceneGraph::cIGeometryNode::kIid,
                                                     nGZSceneGraph::cGeometryNode::kIidRender,
                                                     nGZSceneGraph::cGeometryNode::kIidUncounted,
                                                     nGZSceneGraph::cISGResource::kIid,
                                                     cGZPersistResource::kIid,
                                                     sgfx::kIidTree,
                                                     1,
                                                     0x12345678};
                const uint32_t iid = kIids[rng() % 9];
                void *out = nullptr;
                const bool noOut = rng() % 8 == 0;
                const uint32_t before = lsfx::CountOf(base);
                const bool r = viaHook ? hook(0x33e720, QiFn(&A::QueryInterface))(node, nullptr, iid, noOut ? nullptr : &out)
                                       : FaceOf(base, rng() % 6)->QueryInterface(iid, noOut ? nullptr : &out);
                const uint32_t counted = lsfx::CountOf(base) - before;
                drawfx::Note("qi", {iid, uint8_t(r), out ? P(out) - P(base) : 0xffffffffu, counted});
                if (out && counted) drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                path = r;
                break;
            }
            case 10: { // GetTypeInfo, Write
                cPersistTypeInfo info;
                path = viaHook;
                if (viaHook) drawfx::Note("type out", uint8_t(hook(0x33fb20, InfoFn(&A::GetTypeInfo))(Persist(base), nullptr, &info) == &info));
                else info = Persist(base)->GetTypeInfo();
                sgfx::NoteTypeInfo("type", &info);
                if (info.mName) info.mName->Release();
                auto *const writer = reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake);
                if (rng() % 2) hook(0x33feb0, WriteFn(&A::Write))(Persist(base), nullptr, writer);
                else Persist(base)->Write(writer);
                break;
            }
            case 11:
                if (!Rebuildable(node)) node->mDirty = true; // Read ends in a Rebuild (narrowing in the header)
                sgfx::gReader.Reset();
                sgfx::gReader.Version(1).Version(7).Version(4).Version(1); // wall, node (no container), graph, resource
                Persist(base)->Read(reinterpret_cast<ifaces::cIGZPersistReader *>(&sgfx::gReader.fake));
                break;
            case 12: { // IsSupported, Render, Begin
                uint32_t what = rng() % 3 == 0 ? rng() : rng() % 4;
                if (!node->mDynamic && !node->mResourcesReady) {
                    // A node whose device check already failed answers false at once; otherwise only the low byte
                    // clear (the device-format walk, see the header).
                    if (rng() % 2) node->mDeviceReady = 1;
                    else what &= ~0xffu;
                }
                const bool r = viaHook ? hook(0x33d3a0, SupportedFn(&A::IsSupported))(base + 0x40, nullptr, what)
                                       : RenderFace(base)->IsSupported(what);
                drawfx::Note("supported", {what, uint8_t(r)});
                if (node->mElements.empty()) break;
                if (node->mDynamic && !node->mSides.empty() && rng() % 2 == 0) {
                    // A side batch emptied and dropped since the last build (as the side builders drop an emptied
                    // batch), its segments' names with it; the elements are still the last build's.
                    auto drop = node->mSides.begin();
                    std::advance(drop, rng() % node->mSides.size());
                    for (auto it = node->mSideNames.begin(); it != node->mSideNames.end();)
                        it = it->second == drop->first ? node->mSideNames.erase(it) : std::next(it);
                    node->mSides.erase(drop);
                }
                uint32_t index = rng() % uint32_t(node->mElements.size());
                // Elements left from the last build after side or top batches were emptied and dropped: the indices
                // past the batches but before the last element (Render's index + 1 == count test).
                const size_t batches = node->mSides.size() + node->mTops.size();
                if (batches + 1 < node->mElements.size() && rng() % 2)
                    index = uint32_t(batches + rng() % (node->mElements.size() - batches));
                if (!node->mDynamic) { // a static node's draw: cGeometryNode::Begin (verified on its own) only
                    const uint32_t from = rng() % 100;
                    if (viaHook) hook(0x33d430, BeginFn(&A::Begin))(base + 0x40, nullptr, index, lsfx::Context(), from);
                    else RenderFace(base)->Begin(index, lsfx::Context(), from);
                    break;
                }
                if (!original && index >= batches && index + 1 < node->mElements.size()) ++staleTail;
                for (Fake &d : lsfx::s.dynamics) d.value[1] = rng() % 64;
                const uint32_t hardware = rng() % 2, flag = rng() % 2 ? rng() : 0;
                const uint32_t first =
                    viaHook ? hook(0x33f2c0, RenderFn(&A::Render))(base + 0x40, nullptr, index, lsfx::Context(),
                                                                    hardware | (junk & 0xff00), flag)
                            : RenderFace(base)->Render(index, lsfx::Context(), uint8_t(hardware), flag);
                drawfx::Note("first", first);
                path = first != 0xffffffff;
                std::vector<uint32_t> words;
                for (const auto &lock : lsfx::s.dynamicLock) mgfx::Bits(words, lock, 0x800);
                mgfx::EmitChunks("drawn", words);
                const uint32_t from = rng() % 2 ? first : rng() % 100;
                if (rng() % 2) hook(0x33d430, BeginFn(&A::Begin))(base + 0x40, nullptr, index, lsfx::Context(), from);
                else RenderFace(base)->Begin(index, lsfx::Context(), from);
                break;
            }
            case 13: { // a helper direct (each side its own), in a state its caller leaves
                const unsigned which = rng() % 14;
                path = which >= 7;
                drawfx::Note("helper", which);
                // As Rebuild builds: counted (CountBatches is ours on both sides, as it is not under test here), the
                // built lists emptied, the elements and their boxes made.
                auto build = [&] {
                    node->CountBatches();
                    node->mSubsets.clear();
                    node->mElements.clear();
                    node->mRecords.clear();
                    hook(0x339750, SelfFn(&A::BuildElements))(node, nullptr);
                    hook(0x33a2d0, SelfFn(&A::BuildBounds))(node, nullptr);
                };
                // As Rebuild calls MakeDeviceBuffers: a static node with batches, its elements built; anew when the
                // node is dirty or has no arrays, otherwise now and then.
                auto deviceBuffers = [&] {
                    if (node->mDynamic) face->SetDynamic(false); // rebuilt, each side its own
                    if (!BatchCount(node)) return false;
                    build();
                    const bool anew = node->mDirty || !node->mIndexArray.mPtr || !node->mVertexArray.mPtr || rng() % 2;
                    drawfx::Note("anew", uint8_t(anew));
                    hook(0x339a30, DirtyFn(&A::MakeDeviceBuffers))(node, nullptr, uint32_t(anew) | junk);
                    NoteStaticLocks("device buffers");
                    return true;
                };
                bool ran = true;
                switch (which) {
                case 0: hook(0x33a5a0, SelfFn(&A::CountBatches))(node, nullptr); break;
                case 1:
                    if (!node->mSides.empty())
                        hook(0x33a620, SegmentCountFn(&A::CountSegmentBatch))(node, nullptr, &node->mSides.begin()->second);
                    if (!node->mTops.empty())
                        hook(0x33a620, SegmentCountFn(&A::CountSegmentBatch))(node, nullptr, &node->mTops.begin()->second);
                    break;
                case 2: hook(0x33a6a0, VertexCountFn(&A::CountVertexBatch))(node, nullptr, &node->mVertexBatch); break;
                case 3: build(); break;
                case 7: // BuildShape, after CountBatches as Rebuild calls it
                    node->CountBatches();
                    hook(0x339240, SelfFn(&A::BuildShape))(node, nullptr);
                    break;
                case 8: ran = deviceBuffers(); break;
                case 9: // ValidateIndices over arrays just made, the elements and indices made to disagree now and then
                    ran = deviceBuffers() && !node->mElements.empty() && node->mIndexArray.mPtr && node->mVertexArray.mPtr;
                    if (!ran) break;
                    MismatchedIndexCheck(node, rng, [&] {
                        try {
                            hook(0x33fbb0, SelfFn(&A::ValidateIndices))(node, nullptr);
                            drawfx::Note("indices", 0u);
                            if (!original) ++validated[0];
                        } catch (const char *e) {
                            sgfx::NoteText("mismatch thrown", e);
                            if (!original) ++validated[1];
                        }
                    });
                    break;
                case 10: { // the boxes: a piece's, a side or top batch's, the vertex batch's
                    nGZCompGeom::BoundBox box;
                    std::memset(&box, 0x77, sizeof box);
                    nGZCompGeom::BoundBox *r = nullptr;
                    const Node::BatchMap &batches = rng() % 2 ? node->mSides : node->mTops;
                    switch (rng() % 3) {
                    case 0: {
                        const Node::SegmentBatch *batch = batches.empty() ? nullptr : &batches.begin()->second;
                        if (!batch || batch->mPieces.empty()) {
                            const std::vector<nTSSG::WallVertex> none;
                            r = hook(0x33cb60, PieceBoundsFn(&A::VertexBounds))(node, nullptr, &box, &none);
                            break;
                        }
                        auto it = batch->mPieces.begin();
                        std::advance(it, rng() % batch->mPieces.size());
                        r = hook(0x33cb60, PieceBoundsFn(&A::VertexBounds))(node, nullptr, &box, &it->second.mPtr->mVertices);
                        break;
                    }
                    case 1: {
                        if (batches.empty()) {
                            const Node::SegmentBatch none;
                            r = hook(0x33cca0, SegmentBoundsFn(&A::SegmentBatchBounds))(node, nullptr, &box, &none);
                            break;
                        }
                        auto it = batches.begin();
                        std::advance(it, rng() % batches.size());
                        r = hook(0x33cca0, SegmentBoundsFn(&A::SegmentBatchBounds))(node, nullptr, &box, &it->second);
                        break;
                    }
                    default:
                        r = hook(0x33cd90, VertexBoundsFn(&A::VertexBatchBounds))(node, nullptr, &box, &node->mVertexBatch);
                        break;
                    }
                    drawfx::Note("box out", uint8_t(r == &box));
                    NoteBox("box", box);
                    break;
                }
                case 11: { // a batch's fills into the static locks, at its element's firsts
                    if (!BatchCount(node)) {
                        ran = false;
                        break;
                    }
                    build();
                    uint32_t i = uint32_t(rng() % BatchCount(node));
                    const size_t sides = node->mSides.size(), tops = node->mTops.size();
                    const bool vertices = rng() % 2;
                    if (i < sides + tops) {
                        const Node::BatchMap &batches = i < sides ? node->mSides : node->mTops;
                        auto it = batches.begin();
                        std::advance(it, i < sides ? i : i - sides);
                        if (vertices)
                            hook(0x33de50, SegmentVerticesFn(&A::FillSegmentVertices))(node, nullptr, lsfx::s.vertexLock,
                                                                                        &it->second, i);
                        else
                            hook(0x33dd70, SegmentIndicesFn(&A::FillSegmentIndices))(node, nullptr, &it->second,
                                                                                      lsfx::s.indexLock, i);
                    } else if (vertices) {
                        hook(0x33dfb0, VertexVerticesFn(&A::FillVertexVertices))(node, nullptr, lsfx::s.vertexLock,
                                                                                  &node->mVertexBatch, i);
                    } else {
                        hook(0x33ded0, VertexIndicesFn(&A::FillVertexIndices))(node, nullptr, &node->mVertexBatch,
                                                                                lsfx::s.indexLock, i);
                    }
                    NoteStaticLocks("filled static", NodeVertices(node) * Node::kVertexStride, NodeIndices(node) * 2);
                    break;
                }
                case 12: { // a batch copied into the dynamic locks
                    const bool vertexBatch = node->mSides.empty() && node->mTops.empty() ? true : rng() % 3 == 0;
                    if (vertexBatch) {
                        hook(0x33cfa0, VertexCopyFn(&A::CopyVertexBatch))(node, nullptr, lsfx::s.dynamicLock[2],
                                                                          lsfx::s.dynamicLock[3], &node->mVertexBatch);
                    } else {
                        const Node::BatchMap &batches = node->mTops.empty() || (!node->mSides.empty() && rng() % 2)
                                                            ? node->mSides
                                                            : node->mTops;
                        auto it = batches.begin();
                        std::advance(it, rng() % batches.size());
                        hook(0x33ce80, SegmentCopyFn(&A::CopySegmentBatch))(node, nullptr, lsfx::s.dynamicLock[0],
                                                                            lsfx::s.dynamicLock[1], &it->second);
                    }
                    std::vector<uint32_t> words;
                    for (const auto &lock : lsfx::s.dynamicLock) mgfx::Bits(words, lock, 0x800);
                    mgfx::EmitChunks("copied", words);
                    break;
                }
                case 13: { // an element added on its own (AddElement, or the element builder), then the build again
                    static const char *const kNames[] = {"wall_extra_a", "wall_extra_b"};
                    node->mSubsets.clear(); // a name met once (narrowing: names disjoint)
                    const uint32_t vertexCount = rng() % 64, indexCount = 3 * (rng() % 20);
                    if (rng() % 2) {
                        uint32_t element = rng() % 8, firstVertex = rng() % 0x100, firstIndex = rng() % 0x100;
                        hook(0x33a710, AddFn(&A::AddElement))(node, nullptr, kNames[rng() % 2], vertexCount, indexCount,
                                                              &element, &firstVertex, &firstIndex);
                        drawfx::Note("added", {element, firstVertex, firstIndex});
                    } else {
                        const uint32_t index = rng() % 8, firstVertex = rng() % 0x100, firstIndex = rng() % 0x100;
                        hook(0x33d0c0, AppendFn(&A::AppendElement))(node, nullptr, kNames[rng() % 2], index, firstVertex,
                                                                    firstIndex, vertexCount, indexCount);
                    }
                    BoxSettle(node->mElements.back());
                    NoteState("element added", base);
                    build(); // the elements put back as a build leaves them
                    break;
                }
                default: {
                    node->CountBatches();
                    nGZSceneGraph::cGeometryRenderContext *const c = lsfx::Context();
                    for (Fake &d : lsfx::s.dynamics) d.value[1] = rng() % 64;
                    uint32_t firstVertex = 0xdddd, firstIndex = 0xeeee;
                    if (which == 4 && !node->mSides.empty()) {
                        auto it = node->mSides.begin();
                        std::advance(it, rng() % node->mSides.size());
                        hook(0x33fa10, SegmentFillFn(&A::FillSegmentBatch))(node, nullptr, &it->second, c->mVertices,
                                                                           c->mIndices, &firstVertex, &firstIndex);
                    } else if (which == 5) {
                        hook(0x33fa90, VertexFillFn(&A::FillVertexBatch))(node, nullptr, &node->mVertexBatch,
                                                                         c->mVerticesB, c->mIndicesB, &firstVertex,
                                                                         &firstIndex);
                    } else if (!node->mElements.empty()) {
                        const auto &e = node->mElements[rng() % node->mElements.size()];
                        firstVertex = rng() % 64;
                        firstIndex = rng() % 64;
                        hook(0x33d490, DrawFn(&A::Draw))(node, nullptr, c, &e, firstVertex, firstIndex, c->mVertices,
                                                         c->mIndices);
                    }
                    drawfx::Note("firsts", {firstVertex, firstIndex});
                    std::vector<uint32_t> words;
                    for (const auto &lock : lsfx::s.dynamicLock) mgfx::Bits(words, lock, 0x800);
                    mgfx::EmitChunks("filled", words);
                    break;
                }
                }
                if (!original && ran) ++helpers[which];
                break;
            }
            case 14: // Initialize (the format made once)
                path = node->mFormat.mPtr != nullptr;
                if (viaHook) hook(0x33d598, VoidFn(&A::Initialize))(faceWord, nullptr);
                else face->Initialize();
                break;
            default: // several adds, so that the batches fill
                for (unsigned k = 0; k < 4; ++k) {
                    const WallSegment s = RandomSegment(rng);
                    if (rng() % 2) face->AddSide(&s, arg, kSideNames[rng() % 3], 0);
                    else face->AddTop(&s, arg, kTopNames[rng() % 2], 0);
                }
                break;
            }
            if (!original) ++ops[op][path ? 1 : 0];
            NoteState("after", base);
        }
        CheckTables(ctx, base, original);
        {
            difftest::FreeRecorder freed;
            const uint32_t left = FaceOf(base, rng() % 6)->Release();
            freed.Stop();
            size_t sizes[256];
            const size_t n = freed.SortedSizes(sizes, 256);
            drawfx::Note("last release", left);
            for (size_t i = 0; i < n; ++i) drawfx::Note("freed", uint32_t(sizes[i]));
        }
        gBase = nullptr;
        lsfx::gNode = nullptr;
        ReleaseMeshes();
        NoteRefs("refs after");
        drawfx::Note("container refs", uint32_t(w.container.refs));
        sgfx::gPool.NoteCounts();
    });
    w.manager.Drop();
    // the paths inside an op that must each be seen: [op][path] (0 the plain one, 1 the other)
    for (unsigned op : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 12u, 13u})
        for (unsigned path = 0; path < 2; ++path)
            if (ops[op][path] < 30) ctx.Fail("op %u path %u hit %u times", op, path, ops[op][path]);
    for (unsigned op : {11u, 14u, 15u})
        if (ops[op][0] + ops[op][1] < 200) ctx.Fail("op %u hit %u times", op, ops[op][0] + ops[op][1]);
    if (staleTail < 30) ctx.Fail("stale tail renders hit %u times", staleTail);
    for (unsigned k = 0; k < 14; ++k)
        if (helpers[k] < 20) ctx.Fail("helper %u ran %u times", k, helpers[k]);
    for (unsigned k = 0; k < 13; ++k)
        if (pieceOps[k] < 20) ctx.Fail("piece op %u ran %u times", k, pieceOps[k]);
    if (validated[0] < 10 || validated[1] < 10) ctx.Fail("index checks passed %u, thrown %u", validated[0], validated[1]);
}

DIFF_TEST(SG_Wall_Piece, 0x338260)
{
    // Also reached: ~cWallPiece 0x338630, cWallPiece::Release 0x33ea70 (through the piece's table, slot 2).
    // A piece made by either side's constructor in a block of its size, filled as the builders fill it, then ended:
    // the destructor direct (the block freed by the test), or Releases through the table until one ends it.
    using Construct = Piece *(__fastcall *)(Piece *, void *);
    using Destruct = void(__fastcall *)(Piece *, void *);
    unsigned modes[2] = {};
    sgfx::CheckSides(ctx, "wall piece", 200, Build, [&](bool original, std::mt19937 &rng) {
        void *const block = ::operator new(Piece::kSize);
        std::memset(block, 0xcd, Piece::kSize);
        Piece *const piece = static_cast<Piece *>(block);
        const Construct construct = original ? ctx.Original<Construct>(0x338260) : &A::ConstructPiece;
        drawfx::Note("constructed", P(construct(piece, nullptr)) - P(block));
        if (!vtpair::IsTableOf(*static_cast<const uint32_t *>(block), original ? vtpair::Side::Original : vtpair::Side::Ours,
                               0xdb94d8))
            ctx.Fail("%s side: the piece does not store table 0xdb94d8", original ? "original" : "our");
        std::vector<uint32_t> words;
        PieceWords(words, piece);
        mgfx::EmitChunks("made", words);
        Node::PieceRef filled = MakePiece(rng); // the contents moved over as a builder would set them
        std::swap(piece->mVertices, filled.mPtr->mVertices);
        std::swap(piece->mRecords, filled.mPtr->mRecords);
        std::swap(piece->mIndices, filled.mPtr->mIndices);
        std::swap(piece->mGraph.mPtr, filled.mPtr->mGraph.mPtr);
        filled.Reset();
        NoteRefs("filled");
        const unsigned mode = rng() % 2;
        if (!original) ++modes[mode];
        difftest::FreeRecorder freed;
        if (mode == 0) {
            if (original) ctx.Original<Destruct>(0x338630)(piece, nullptr);
            else A::DestructPiece(piece, nullptr);
            freed.Stop();
            ::operator delete(block);
        } else {
            const unsigned counts = 1 + rng() % 3;
            for (unsigned k = 0; k < counts; ++k) piece->AddRef();
            for (unsigned k = 0; k < counts; ++k) drawfx::Note("release", piece->Release());
            freed.Stop();
        }
        size_t sizes[64];
        const size_t n = freed.SortedSizes(sizes, 64);
        for (size_t i = 0; i < n; ++i) drawfx::Note("freed", uint32_t(sizes[i]));
        NoteRefs("ended");
    });
    if (modes[0] < 40 || modes[1] < 40) ctx.Fail("modes %u %u", modes[0], modes[1]);
}

// Our six compiler tables, paired with the game's (both tests check each face of a node of ours stores its pair).
extern "C" const uint8_t ts2_cWallGeometryNode_vftable;
extern "C" const uint8_t ts2_cWallGeometryNode_persist_vftable;
extern "C" const uint8_t ts2_cWallGeometryNode_resource_vftable;
extern "C" const uint8_t ts2_cWallGeometryNode_render_vftable;
extern "C" const uint8_t ts2_cWallGeometryNode_wall_vftable;
extern "C" const uint8_t ts2_cWallGeometryNode_sgresource_vftable;
extern "C" const uint8_t ts2_cWallPiece_vftable;
extern "C" const uint8_t ts2_cWallSide_vftable;
extern "C" const uint8_t ts2_cWallTop_vftable;
extern "C" const uint8_t ts2_cWallVertexPiece_vftable;
#pragma comment(linker, "/alternatename:_ts2_cWallPiece_vftable=??_7cWallPiece@cWallGeometryNode@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cWallSide_vftable=??_7cWallSide@cWallGeometryNode@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cWallTop_vftable=??_7cWallTop@cWallGeometryNode@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cWallVertexPiece_vftable=??_7cWallVertexPiece@cWallGeometryNode@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cWallGeometryNode_vftable=??_7cWallGeometryNode@nTSSG@@6B?$cAbstractBehaviorTypeST@VcIGeometryNode@nGZSceneGraph@@UcGeometryNodeBehaviorTraits@2@@nGZEvent@@@")
#pragma comment(linker, "/alternatename:_ts2_cWallGeometryNode_persist_vftable=??_7cWallGeometryNode@nTSSG@@6BcIGZPersistSerializableReferent@@@")
#pragma comment(linker, "/alternatename:_ts2_cWallGeometryNode_resource_vftable=??_7cWallGeometryNode@nTSSG@@6BcGZPersistResource@@@")
#pragma comment(linker, "/alternatename:_ts2_cWallGeometryNode_render_vftable=??_7cWallGeometryNode@nTSSG@@6BcGeometryNode@nGZSceneGraph@@@")
#pragma comment(linker, "/alternatename:_ts2_cWallGeometryNode_wall_vftable=??_7cWallGeometryNode@nTSSG@@6BcIWallGeometryNode@1@@")
#pragma comment(linker, "/alternatename:_ts2_cWallGeometryNode_sgresource_vftable=??_7cWallGeometryNode@nTSSG@@6BcISGResource@nGZSceneGraph@@@")
namespace {
const vtpair::Entry kWallPairs[] = {
    {"cWallGeometryNode::cWallPiece", 0xdb94d8, [] { return static_cast<const void *>(&ts2_cWallPiece_vftable); }},
    {"cWallGeometryNode::cWallSide", 0xdb94f8, [] { return static_cast<const void *>(&ts2_cWallSide_vftable); }},
    {"cWallGeometryNode::cWallTop", 0xdb950c, [] { return static_cast<const void *>(&ts2_cWallTop_vftable); }},
    {"cWallGeometryNode::cWallVertexPiece", 0xdb94e8, [] { return static_cast<const void *>(&ts2_cWallVertexPiece_vftable); }},
    {"cWallGeometryNode", 0xdb9520, [] { return static_cast<const void *>(&ts2_cWallGeometryNode_vftable); }},
    {"cWallGeometryNode_persist", 0xdb95f0, [] { return static_cast<const void *>(&ts2_cWallGeometryNode_persist_vftable); }},
    {"cWallGeometryNode_resource", 0xdb9610, [] { return static_cast<const void *>(&ts2_cWallGeometryNode_resource_vftable); }},
    {"cWallGeometryNode_render", 0xdb9648, [] { return static_cast<const void *>(&ts2_cWallGeometryNode_render_vftable); }},
    {"cWallGeometryNode_wall", 0xdb9670, [] { return static_cast<const void *>(&ts2_cWallGeometryNode_wall_vftable); }},
    {"cWallGeometryNode_sgresource", 0xdb96dc, [] { return static_cast<const void *>(&ts2_cWallGeometryNode_sgresource_vftable); }},
};
REGISTER_VT_PAIRS(kWallPairs);
} // namespace
