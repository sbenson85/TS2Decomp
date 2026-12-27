// nTSSG::cTerrainSnowGeometryNode (lane 261211v, WL-4Sa; src/sg/cTerrainSnowGeometryNode.cpp) against the original.
// Uses tests/sg_light_snow_fixture.h (world DB, vertex formats manager, static arrays, render context and its four
// dynamic arrays, listeners, persist reader/writer) plus the vertex declarations manager fake for IsSupported.
//
//   SG_TerrainSnow_Construct  the factory 0x320810 and constructor 0x31c5a0 on a raw buffer, populated with mGround,
//                             mSubsetMap, mPinnedVertices, mPendingIndices, mFormat, mDeclaration, and built elements,
//                             then destroyed via destructor 0x31c830 direct, deleting destructor 0x31c990 (through +0
//                             and +0x14 slot 12 thunk 0x31c987) with every flag shape, or last Release through any
//                             face; also TerrainSnowGroup::~TerrainSnowGroup 0x31c760 direct on empty, small, and >4 KB
//                             groups. Checks all 6 vtables on construct and all 6 base tables left on destroy, plus
//                             delete sizes and fake refcounts.
//   SG_TerrainSnow_Ops        a randomized script covering every slot through both the real C++ faces and the hook
//                             adapters: QueryInterface 0x321b60 (all 6 faces + direct, kIid / base IIDs / unknown /
//                             null out), GetTypeInfo 0x321e70, Write 0x322d10, Read (folded override of 0x2ef8a0),
//                             IsSupported (folded override of 0x320720, mSoftware true and false), Initialize 0x3216d0,
//                             UnidentifiedSlot4, UnidentifiedSlot5, Clear 0x31fac0, Generate 0x321f3c (stood in until
//                             WL-4Sb), GetVertices 0x321627 (non-null and null out), Rebuild 0x31f0f0 (software and
//                             hardware paths, empty and non-empty mSubsetMap), BuildElements 0x31e9a0 (empty and
//                             non-empty mGround.mIndices, odd/even triangle counts), MakeDeviceBuffers 0x31f260
//                             (device null / not ready / ResetDeviceState fail / Create fail / ValidateIndices fail /
//                             happy path), Render 0x321c90 (index 0 and 1, hardware 0 and nonzero with junk upper
//                             bits), and Begin 0x3207b0 (software and hardware paths).
//
// Narrowings (with exact instruction RVAs):
// - mIndexBase (+0x170) is left uninitialised by the original constructor 0x31c5a0 (last member store is +0x16c at
//   0x31c722); ours zeroes it. Settle() sets mIndexBase to one common value on both sides after construction.
// - Constructor 0x31c5a0 is tested with mostDerived == 1 only: factory 0x320810 is its only caller (`push 1` at
//   0x320844).
// - Destroyed node's +0x0 table may be one base above the original's (LeftTable): after ~cGeometryNode 0xa3e320 stores
//   its tables, its base 0xa3e120 stores 0xe6978c at 0xa3e127 and jumps to 0xa3e110, whose store of 0xe696bc at +0 is
//   a dead store our compiler omits.
// - IsSupported with mSoftware == false calls cGeometryNode::IsSupported (0xa41ee0 at 0x320730); tested with the low
//   byte clear or +0x128 set so cGeometryNode returns without walking device formats absent from this fixture.
// - Render with mSoftware == false calls cGeometryNode::Render (0xa435d0 at 0x321cb3, verified on its own), which
//   requires device formats absent from this fixture; Render is tested on the software path (index 0 and 1, hardware 0
//   and nonzero). Begin is tested on both software and hardware paths.
// - Generate (0x321f3c, WL-4Sb) is stood in on both sides so SG_TerrainSnow_Ops verifies the virtual dispatch and
//   OriginalFunction forwarder without executing the 20 KB unreplaced snow-mesh builder.
// - Ground vertex/index counts stay within the fixture's 0x2000-byte dynamic locks and 0x4000-byte static locks.
#include "sg_light_snow_fixture.h"

#include "sg/cTerrainSnowGeometryNode.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

extern "C" const void *const ts2_cTerrainSnowGeometryNode_snow_vftable[];

namespace {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using mgfx::w;
using Node = nTSSG::cTerrainSnowGeometryNode;
using Face = nTSSG::cITerrainSnowGeometryNode;
using A = nTSSG::cTerrainSnowGeometryNodeAdapters;
using Group = nTSSG::TerrainSnowGroup;
using Vertex = nTSSG::TerrainSnowVertex;

constexpr uint32_t kFactory = 0x320810;
constexpr uint32_t kFaceOffset = 0x178;
constexpr uint32_t kFaces[] = {0x00, 0x08, 0x14, 0x40, kFaceOffset, 0x180};
constexpr uint32_t kGameTables[] = {0xdb830c, 0xdb83dc, 0xdb83fc, 0xdb8434, 0xdb845c, 0xdb8484};
constexpr uint32_t kDeclMgrCell = 0x10caa34;

uint8_t *gBase = nullptr;
uint32_t gGenerateCalls = 0;

uint32_t At(const void *self) { return gBase ? P(self) - P(gBase) : P(self); }
Node *NodeAt(uint8_t *base) { return static_cast<Node *>(lsfx::NodeOf(base)); }
Face *FaceAt(uint8_t *base) { return reinterpret_cast<Face *>(base + kFaceOffset); }
cIGZUnknown *FaceOf(uint8_t *base, unsigned k) { return reinterpret_cast<cIGZUnknown *>(base + kFaces[k % 6]); }
cIGZPersistSerializableReferent *Persist(uint8_t *base)
{
    return reinterpret_cast<cIGZPersistSerializableReferent *>(base + 8);
}
nGZSceneGraph::cISGResource *Vbase(uint8_t *base) { return static_cast<nGZSceneGraph::cISGResource *>(lsfx::NodeOf(base)); }
nGZSceneGraph::cIGeometryRender *RenderFace(uint8_t *base)
{
    return reinterpret_cast<nGZSceneGraph::cIGeometryRender *>(base + 0x40);
}

// Vertex declarations manager fake for IsSupported (devfx::kDeclarationsManagerCell, slot 3 GetDeclaration).
Fake gDeclMgr;
bool gNoDeclaration = false;
uint32_t GiveDeclaration(Fake &, const uint32_t *a)
{
    if (gNoDeclaration) return 0;
    ++lsfx::s.declaration.refs;
    void *const out = reinterpret_cast<void *>(uintptr_t(a[2]));
    *static_cast<void **>(out) = &lsfx::s.declaration;
    return 1;
}

// Stand-in for Generate (0x321f3c, tested in full by SG_TerrainSnow_Generate): records the face offset on both sides.
void __fastcall StandGenerate(void *face, void *)
{
    ++gGenerateCalls;
    drawfx::Note("generate", At(A::Adjusted(face)));
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    lsfx::Build(seed, cells);
    std::mt19937 rng(seed * 747796405u + 11);
    gDeclMgr.Reset<devfx::kManager>(830);
    gDeclMgr.On(3, &GiveDeclaration);
    gNoDeclaration = (rng() % 4 == 0);
    lsfx::s.declaration.On(6, &devfx::IsCreated);
    lsfx::s.declaration.value[1] = (rng() % 3 != 0) ? 1u : 0u; // IsCreated
    cells.Set(devfx::kDeclarationsManagerCell, &gDeclMgr);
    gBase = nullptr;
}

struct Scope {
    lsfx::Scope base;
    shape::CodePatch generateStand{0x321f3cu, reinterpret_cast<const void *>(&StandGenerate)};
    shape::CodePatch generateStandOurs{const_cast<void *>(ts2_cTerrainSnowGeometryNode_snow_vftable[7]),
                                       reinterpret_cast<const void *>(&StandGenerate)};
};

void CheckTables(difftest::Context &ctx, uint8_t *base, bool original)
{
    for (unsigned k = 0; k < 6; ++k)
        if (!vtpair::IsTableOf(*reinterpret_cast<const uint32_t *>(base + kFaces[k]),
                               original ? vtpair::Side::Original : vtpair::Side::Ours, kGameTables[k]))
            ctx.Fail("%s side: face at +0x%x does not store table 0x%x", original ? "original" : "our", kFaces[k],
                     kGameTables[k]);
}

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

void Settle(uint8_t *base) { NodeAt(base)->mIndexBase = 0x1b1b1b1b; }

using Factory = Face *(__cdecl *)();
uint8_t *Make(difftest::Context &ctx, bool original)
{
    Face *const face = original ? ctx.Original<Factory>(kFactory)() : Node::Create();
    uint8_t *const base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
    drawfx::AddRange(base, Node::kSize, sgfx::kNodeTag);
    gBase = base;
    lsfx::gNode = base;
    Settle(base);
    drawfx::Note("addref", face->AddRef());
    return base;
}

float Coord(std::mt19937 &rng) { return float(int(rng() % 65) - 32) / 8.0f; }

Vertex MakeVertex(std::mt19937 &rng)
{
    Vertex v{};
    for (float &f : v.pos) f = Coord(rng);
    for (float &f : v.normal) f = Coord(rng);
    v.uv0[0] = Coord(rng);
    v.uv0[1] = Coord(rng);
    v.uv1[0] = Coord(rng);
    v.uv1[1] = Coord(rng);
    return v;
}

void FillGroup(Group &g, std::mt19937 &rng, unsigned verts, unsigned tris)
{
    g.mVertices.clear();
    g.mIndices.clear();
    for (unsigned i = 0; i < verts; ++i) g.mVertices.push_back(MakeVertex(rng));
    if (verts > 0) {
        for (unsigned i = 0; i < tris * 3; ++i) g.mIndices.push_back(uint16_t(rng() % verts));
    }
    g.mUnidentified18 = (rng() % 2 != 0);
}

void FillNode(uint8_t *base, std::mt19937 &rng)
{
    Node *const n = NodeAt(base);
    const unsigned groundVerts = 1 + rng() % 12;
    const unsigned groundTris = rng() % 8;
    FillGroup(n->mGround, rng, groundVerts, groundTris);
    for (unsigned k = rng() % 3; k > 0; --k) {
        std::string key = std::string("sub_") + char('a' + (rng() % 4));
        FillGroup(n->mSubsetMap[key], rng, 1 + rng() % 6, 1 + rng() % 4);
    }
    for (unsigned k = rng() % 4; k > 0; --k) n->mPinnedVertices.insert(rng() % 32);
    for (unsigned k = rng() % 6; k > 0; --k) n->mPendingIndices.push_back(uint16_t(rng() % 16));
    if (rng() % 2) {
        Fake &f = w.formats[rng() % mgfx::kFormats];
        ++f.refs;
        n->mFormat.mPtr = reinterpret_cast<nGZGraphic4::cIVertexFormat *>(&f);
    }
    if (rng() % 2) {
        ++lsfx::s.declaration.refs;
        n->mDeclaration.mPtr = reinterpret_cast<nGZGraphic4::cIVertexDeclarationDX *>(&lsfx::s.declaration);
    }
    if (rng() % 2 && !n->mGround.mIndices.empty()) n->cTerrainSnowGeometryNode::BuildElements();
}

void NoteGroup(const char *label, const Group &g)
{
    std::vector<uint32_t> words{uint32_t(g.mVertices.size()), uint32_t(g.mIndices.size()),
                                uint32_t(g.mUnidentified18)};
    for (const Vertex &v : g.mVertices) mgfx::Bits(words, &v, sizeof v);
    for (uint16_t idx : g.mIndices) words.push_back(idx);
    mgfx::EmitChunks(label, words);
}

void NoteState(const char *label, uint8_t *base)
{
    difftest::NotCounted bookkeeping;
    const Node *const n = NodeAt(base);
    std::vector<uint32_t> words{drawfx::Ptr(n->mFormat.mPtr), drawfx::Ptr(n->mDeclaration.mPtr), uint32_t(n->mSoftware),
                                uint32_t(n->mSubsetMap.size()), uint32_t(n->mPinnedVertices.size()),
                                uint32_t(n->mPendingIndices.size()), n->mIndexBase};
    words.push_back(0xeeee);
    for (const auto &e : n->mElements) {
        for (unsigned k = 0; k < 13; ++k)
            words.push_back(k == 3 ? drawfx::Ptr(ElementWords(e)[3]) : ElementWords(e)[k]);
        words.insert(words.end(), {e.mPrepared, e.mGroup, uint32_t(e.mIndices.size()), e.mPrimitiveType, e.mFirstIndex});
        words.insert(words.end(), {e.mBaseVertex, e.mStateBlockBaseVertex, e.mStride0, e.mStride1});
        for (const auto &r : e.mRefs) words.push_back(drawfx::Ptr(r.mPtr));
        lsfx::NoteCellText("element name", e.mName.mCell.mValue);
    }
    words.push_back(0xeeee);
    for (const auto &entry : n->mSubsets) {
        lsfx::NoteCellText("subset", entry.first.mCell.mValue);
        words.push_back(entry.second);
    }
    words.push_back(0xeeee);
    for (const auto &r : n->mRecords)
        words.insert(words.end(), {drawfx::Ptr(r.mRef.mPtr), r.mVertexCount, r.mBaseVertex, r.mStream1Start});
    words.insert(words.end(), {uint32_t(n->mIndexArray.mPtr != nullptr), uint32_t(n->mVertexArray.mPtr != nullptr),
                               uint32_t(n->mSecondStreamArray.mPtr != nullptr), uint32_t(n->mResourcesReady)});
    words.insert(words.end(), InfoWords(n->mRenderInfo), InfoWords(n->mRenderInfo) + 11);
    words.insert(words.end(), {n->mBoundsInfo, uint32_t(n->mBoundsRecords == n->mBoundingBoxes.data()),
                               uint32_t(n->mBoundingBoxes.size()), n->mBoundsCount,
                               uint32_t(n->mBoundsData == n->mBounds.data()), uint32_t(n->mBounds.size())});
    for (const auto &r : n->mBoundingBoxes) mgfx::Bits(words, &r, sizeof r);
    mgfx::EmitChunks(label, words);
    NoteGroup("ground", n->mGround);
    for (const auto &entry : n->mSubsetMap) {
        sgfx::NoteText("subset key", entry.first.c_str());
        NoteGroup("subset group", entry.second);
    }
}

void NoteLocks(bool staticPath, bool dynamicPath)
{
    if (staticPath) {
        const uint32_t vb = (std::min<uint32_t>)(lsfx::s.statics[0].value[2], lsfx::kVertexLockBytes);
        const uint32_t ib = (std::min<uint32_t>)(lsfx::s.statics[1].value[2], lsfx::kIndexLockEntries * 2);
        std::vector<uint32_t> vw;
        mgfx::Bits(vw, lsfx::s.vertexLock, vb & ~3u);
        mgfx::EmitChunks("static vb", vw);
        std::vector<uint32_t> iw;
        mgfx::Bits(iw, lsfx::s.indexLock, ib & ~3u);
        if (ib & 2) iw.push_back(lsfx::s.indexLock[ib / 2 - 1]);
        mgfx::EmitChunks("static ib", iw);
    }
    if (dynamicPath) {
        for (unsigned k = 0; k < 4; ++k) {
            std::vector<uint32_t> dw;
            mgfx::Bits(dw, lsfx::s.dynamicLock[k], 512);
            mgfx::EmitChunks("dyn lock", dw);
        }
    }
}

} // namespace

DIFF_TEST(SG_TerrainSnow_Construct, kFactory)
{
    Scope scope;
    using Construct = Node *(__fastcall *)(Node *, void *, uint32_t);
    using Destruct = void(__fastcall *)(Node *, void *);
    using Deleting = Node *(__fastcall *)(Node *, void *, uint32_t);
    using DestructGroupFn = void(__fastcall *)(Group *, void *);
    static constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff};
    unsigned modes[4] = {}, freedBlocks = 0, keptBlocks = 0, bigGroups = 0;
    sgfx::CheckSides(ctx, "construct", 192, Build, [&](bool original, std::mt19937 &rng) {
        const unsigned mode = rng() % 4;
        drawfx::Note("mode", mode);
        if (!original) ++modes[mode];
        if (mode == 3) {
            // Direct test of TerrainSnowGroup::~TerrainSnowGroup (0x31c760), including >4 KB mIndices.
            auto *const g = new Group;
            const unsigned verts = rng() % 5;
            const unsigned idxCount = (rng() % 3 == 0) ? 2500 : (rng() % 16);
            if (!original && idxCount >= 2500) ++bigGroups;
            for (unsigned i = 0; i < verts; ++i) g->mVertices.push_back(MakeVertex(rng));
            for (unsigned i = 0; i < idxCount; ++i) g->mIndices.push_back(uint16_t(i));
            const DestructGroupFn dtor = original ? ctx.Original<DestructGroupFn>(0x31c760) : &A::DestructGroup;
            drawfx::gLog.reserve(drawfx::gLog.size() + 64);
            shape::DeleteRecorder deletes;
            deletes.Begin();
            dtor(g, nullptr);
            deletes.End();
            lsfx::NoteDeletes(deletes, reinterpret_cast<uint8_t *>(g));
            deletes.Release();
            drawfx::Note("group cleared", {uint32_t(g->mVertices.size()), uint32_t(g->mIndices.size())});
            ::operator delete(g, sizeof(Group));
            return;
        }

        const Deleting deleting = original ? ctx.Original<Deleting>(0x31c990) : &A::DeletingDestruct;
        uint8_t *base = nullptr;
        if (mode == 0) {
            Face *const face = original ? ctx.Original<Factory>(kFactory)() : Node::Create();
            base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
            drawfx::Note("factory offset", P(face) - P(base));
        } else {
            base = static_cast<uint8_t *>(std::malloc(Node::kSize));
            std::memset(base, 0xcd, Node::kSize);
            const Construct construct = original ? ctx.Original<Construct>(0x31c5a0) : &A::Construct;
            Node *const r = construct(reinterpret_cast<Node *>(base), nullptr, 1);
            drawfx::Note("constructed", P(r) - P(base));
        }
        drawfx::AddRange(base, Node::kSize, sgfx::kNodeTag);
        gBase = base;
        lsfx::gNode = base;
        CheckTables(ctx, base, original);
        Settle(base);
        NoteState("built", base);
        if (rng() % 2)
            lsfx::NodeOf(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[0]));
        FillNode(base, rng);
        NoteState("filled", base);

        drawfx::gLog.reserve(drawfx::gLog.size() + 256);
        shape::DeleteRecorder deletes;
        bool keep = true;
        if (mode == 1) {
            const Destruct destruct = original ? ctx.Original<Destruct>(0x31c830) : &A::Destruct;
            deletes.Begin();
            destruct(reinterpret_cast<Node *>(base), nullptr);
            deletes.End();
        } else {
            uint32_t flags = kFlags[rng() % 8];
            if (mode == 2) flags &= ~1u;
            else if (rng() % 4) flags |= 1u;
            drawfx::Note("flags", flags);
            if (mode == 0 && (flags & 1) && rng() % 2) {
                // Destroy via Release through a random face.
                const unsigned faceIdx = rng() % 6;
                drawfx::Note("release face", faceIdx);
                FaceOf(base, faceIdx)->AddRef();
                deletes.Begin();
                drawfx::Note("release", FaceOf(base, faceIdx)->Release());
                deletes.End();
                keep = false;
            } else {
                deletes.Begin();
                Node *const r = deleting(reinterpret_cast<Node *>(base), nullptr, flags);
                deletes.End();
                drawfx::Note("deleted", P(r) - P(base));
                keep = !(flags & 1);
            }
        }
        lsfx::NoteDeletes(deletes, base);
        if (deletes.Overflowed()) ctx.Fail("mode %u: more than %d deletes", mode, shape::DeleteRecorder::kMax);
        if (deletes.Deleted(base) == keep) ctx.Fail("mode %u: node %s", mode, keep ? "deleted" : "kept");
        if (keep) {
            for (uint32_t off : kFaces) {
                const uint32_t word = *reinterpret_cast<const uint32_t *>(base + off);
                const uint32_t left = LeftTable(word, original);
                if (left == ~0u)
                    ctx.Fail("%s side: face +0x%x left at 0x%x, no registered table", original ? "original" : "our",
                             off, original ? word - uint32_t(uintptr_t(GameAddress(0))) : word);
                drawfx::Note("left table", left);
            }
            std::free(base);
            if (!original) ++keptBlocks;
        } else if (!original) {
            ++freedBlocks;
        }
        deletes.Release();
        lsfx::NoteRefs("fake refs");
        sgfx::gPool.NoteCounts();
        sgfx::gResources.NoteRefs();
    });
    w.manager.Drop();
    if (modes[0] < 25 || modes[1] < 25 || modes[2] < 25 || modes[3] < 25 || freedBlocks < 25 || keptBlocks < 25 ||
        bigGroups < 5)
        ctx.Fail("paths: modes %u %u %u %u, freed %u, kept %u, bigGroups %u", modes[0], modes[1], modes[2], modes[3],
                 freedBlocks, keptBlocks, bigGroups);
}

DIFF_TEST(SG_TerrainSnow_Ops, 0x31f0f0)
{
    Scope scope;
    unsigned ops[14] = {};
    unsigned swRenderHits = 0, hwRebuildHits = 0, devBufFailHits = 0, devBufOkHits = 0, isSupHwHits = 0;
    sgfx::CheckSides(ctx, "ops", 192, Build, [&](bool original, std::mt19937 &rng) {
        gGenerateCalls = 0;
        uint8_t *const base = Make(ctx, original);
        CheckTables(ctx, base, original);
        Node *const n = NodeAt(base);
        n->mKey.type = 0x1000 + rng() % 0x100;
        ++w.container.refs;
        n->mContainer.mPtr = reinterpret_cast<decltype(n->mContainer.mPtr)>(&w.container);
        if (rng() % 2) n->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[0]));

        for (int step = 0; step < 24; ++step) {
            const unsigned op = rng() % 14;
            if (!original) ++ops[op];
            const bool viaAdapter = (rng() % 2 != 0);
            drawfx::Note("op", {op, uint32_t(viaAdapter)});
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d op %u", step, op);
            sgfx::MarkStep(ctx, mark);

            switch (op) {
            case 0: { // QueryInterface (0x321b60)
                static constexpr uint32_t kIids[] = {
                    Face::kIid,
                    nGZSceneGraph::cIGeometryNode::kIid,
                    nGZSceneGraph::cGeometryNode::kIidRender,
                    nGZSceneGraph::cGeometryNode::kIidUncounted,
                    nGZSceneGraph::cIObjectGraphNode::kIid,
                    nGZSceneGraph::cISGResource::kIid,
                    cGZPersistResource::kIid,
                    0xdeadbeefu,
                };
                const uint32_t iid = kIids[rng() % 8];
                const bool nullOut = (rng() % 6 == 0);
                void *out = reinterpret_cast<void *>(0x55555555u);
                bool ok = false;
                if (viaAdapter) {
                    using Fn = bool(__fastcall *)(Node *, void *, uint32_t, void **);
                    const Fn fn = original ? ctx.Original<Fn>(0x321b60) : &A::QueryInterface;
                    ok = fn(n, nullptr, iid, nullOut ? nullptr : &out);
                } else {
                    ok = FaceOf(base, rng())->QueryInterface(iid, nullOut ? nullptr : &out);
                }
                const uint32_t outWord =
                    nullOut ? 0u : (out == reinterpret_cast<void *>(0x55555555u) ? 0x55555555u : At(out));
                drawfx::Note("qi", {iid, uint32_t(ok), outWord});
                if (ok && !nullOut && out && iid != nGZSceneGraph::cGeometryNode::kIidUncounted)
                    static_cast<cIGZUnknown *>(out)->Release();
                break;
            }
            case 1: { // GetTypeInfo (0x321e70), Write (0x322d10), Read (0x2ef8a0)
                const unsigned sub = rng() % 3;
                if (sub == 0) {
                    cPersistTypeInfo info{};
                    if (viaAdapter) {
                        using Fn = cPersistTypeInfo *(__fastcall *)(void *, void *, cPersistTypeInfo *);
                        const Fn fn = original ? ctx.Original<Fn>(0x321e70) : &A::GetTypeInfo;
                        fn(Persist(base), nullptr, &info);
                    } else if (rng() % 2) {
                        info = Persist(base)->GetTypeInfo();
                    } else {
                        info = Vbase(base)->GetTypeInfo();
                    }
                    sgfx::NoteTypeInfo("type", &info);
                    if (info.mName) info.mName->Release();
                } else if (sub == 1) {
                    auto *const writer = reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake);
                    if (viaAdapter) {
                        using Fn = void(__fastcall *)(void *, void *, ifaces::cIGZPersistWriter *);
                        const Fn fn = original ? ctx.Original<Fn>(0x322d10) : &A::Write;
                        fn(Persist(base), nullptr, writer);
                    } else if (rng() % 2) {
                        Persist(base)->Write(writer);
                    } else {
                        Vbase(base)->Write(writer);
                    }
                } else {
                    sgfx::gReader.Reset();
                    sgfx::gReader.Version(1).Version(7).Version(4).Version(1);
                    auto *const reader = reinterpret_cast<ifaces::cIGZPersistReader *>(&sgfx::gReader.fake);
                    if (rng() % 2)
                        Persist(base)->Read(reader);
                    else
                        Vbase(base)->Read(reader);
                }
                break;
            }
            case 2: { // IsSupported (folded 0x320720)
                const bool sw = (rng() % 4 != 0);
                n->mSoftware = sw;
                uint32_t what = rng();
                if (!sw) {
                    if (!original) ++isSupHwHits;
                    if (rng() % 2) what &= ~0xffu;
                    else n->mDeviceReady = 1;
                } else {
                    if (rng() % 3 == 0) n->mDeclaration.Reset();
                    lsfx::s.declaration.value[1] = (rng() % 2 != 0) ? 1u : 0u;
                    gNoDeclaration = (rng() % 4 == 0);
                }
                const bool ok = RenderFace(base)->IsSupported(what);
                drawfx::Note("isSupported", {uint32_t(sw), uint32_t(ok)});
                n->mSoftware = true;
                n->mDeviceReady = 0;
                break;
            }
            case 3: { // Initialize (0x3216d0)
                if (rng() % 3 == 0) n->mFormat.Reset();
                if (viaAdapter) {
                    using Fn = void(__fastcall *)(void *, void *);
                    const Fn fn = original ? ctx.Original<Fn>(0x3216d0) : &A::Initialize;
                    fn(FaceAt(base), nullptr);
                } else {
                    FaceAt(base)->Initialize();
                }
                break;
            }
            case 4: { // UnidentifiedSlot4 & UnidentifiedSlot5 (nops)
                FaceAt(base)->UnidentifiedSlot4();
                FaceAt(base)->UnidentifiedSlot5(rng());
                break;
            }
            case 5: { // Clear (0x31fac0)
                if (viaAdapter) {
                    using Fn = void(__fastcall *)(void *, void *);
                    const Fn fn = original ? ctx.Original<Fn>(0x31fac0) : &A::Clear;
                    fn(FaceAt(base), nullptr);
                } else {
                    FaceAt(base)->Clear();
                }
                break;
            }
            case 6: { // Generate (0x321f3c stand-in)
                FaceAt(base)->Generate();
                break;
            }
            case 7: { // GetVertices (0x321627)
                const bool nullOut = (rng() % 4 == 0);
                const Vertex *verts = reinterpret_cast<const Vertex *>(0x12345678u);
                int32_t col = -1, row = -1;
                if (viaAdapter) {
                    using Fn = void(__fastcall *)(void *, void *, const Vertex **, int32_t *, int32_t *);
                    const Fn fn = original ? ctx.Original<Fn>(0x321627) : &A::GetVertices;
                    fn(FaceAt(base), nullptr, nullOut ? nullptr : &verts, &col, &row);
                } else {
                    FaceAt(base)->GetVertices(nullOut ? nullptr : &verts, &col, &row);
                }
                const uint32_t ptrTag = nullOut ? 0u : (verts == n->mGround.mVertices.data() ? 1u : 2u);
                drawfx::Note("getVertices", {ptrTag, uint32_t(col), uint32_t(row)});
                break;
            }
            case 8: { // Populate mGround and mSubsetMap
                const unsigned verts = 1 + rng() % 16;
                const unsigned tris = rng() % 12;
                FillGroup(n->mGround, rng, verts, tris);
                if (rng() % 2) {
                    n->mSubsetMap.clear();
                    for (unsigned k = rng() % 3; k > 0; --k) {
                        std::string key = std::string("sub_") + char('a' + k);
                        FillGroup(n->mSubsetMap[key], rng, 1 + rng() % 6, 1 + rng() % 4);
                    }
                }
                break;
            }
            case 9: { // BuildElements (0x31e9a0) direct
                n->mSubsets.clear();
                n->mElements.clear();
                n->mRecords.clear();
                if (viaAdapter) {
                    using Fn = void(__fastcall *)(Node *, void *);
                    const Fn fn = original ? ctx.Original<Fn>(0x31e9a0) : &A::BuildElements;
                    fn(n, nullptr);
                } else {
                    n->cTerrainSnowGeometryNode::BuildElements();
                }
                break;
            }
            case 10: { // Rebuild (0x31f0f0) software or hardware
                const bool sw = (rng() % 3 != 0);
                n->mSoftware = sw;
                if (!sw) {
                    if (!original) ++hwRebuildHits;
                    // Seed mSubsetMap with matching vertex/index counts for clean hardware build or failure paths.
                    if (n->mGround.mVertices.empty()) FillGroup(n->mGround, rng, 6, 4);
                    n->mSubsetMap.clear();
                    if (rng() % 4 != 0) n->mSubsetMap["sub_0"] = n->mGround;
                    lsfx::s.statics[0].value[0] = (rng() % 5 != 0) ? 1u : 0u;
                    lsfx::s.statics[1].value[0] = (rng() % 5 != 0) ? 1u : 0u;
                    w.device.value[0] = (rng() % 5 != 0) ? 1u : 0u; // IsDeviceReady
                    w.resetAnswer = (rng() % 5 != 0) ? 1u : 0u;
                }
                if (viaAdapter) {
                    using Fn = void(__fastcall *)(Node *, void *);
                    const Fn fn = original ? ctx.Original<Fn>(0x31f0f0) : &A::Rebuild;
                    fn(n, nullptr);
                } else {
                    lsfx::NodeOf(base)->Rebuild();
                }
                if (!sw) NoteLocks(true, false);
                n->mSoftware = true;
                lsfx::s.statics[0].value[0] = 1u;
                lsfx::s.statics[1].value[0] = 1u;
                w.device.value[0] = 1u;
                w.resetAnswer = 1u;
                break;
            }
            case 11: { // MakeDeviceBuffers (0x31f260) direct — exercises every throw/catch and happy path
                if (n->mGround.mVertices.empty() || n->mGround.mIndices.empty()) FillGroup(n->mGround, rng, 6, 4);
                n->mSoftware = false;
                n->mSubsets.clear();
                n->mElements.clear();
                n->mRecords.clear();
                n->cTerrainSnowGeometryNode::BuildElements();
                n->mSubsetMap.clear();
                n->mSubsetMap["sub_0"] = n->mGround;
                const unsigned variant = rng() % 7;
                w.device.value[0] = (variant == 0) ? 0u : 1u;
                w.resetAnswer = (variant == 1) ? 0u : 1u;
                lsfx::s.statics[0].value[0] = (variant == 2) ? 0u : 1u;
                lsfx::s.statics[1].value[0] = (variant == 3) ? 0u : 1u;
                if (variant == 4) {
                    // Out-of-range index to trigger ValidateIndices throw.
                    n->mSubsetMap["sub_0"].mIndices[0] = uint16_t(n->mGround.mVertices.size() + 5);
                } else if (variant == 5) {
                    // Extra indices past element primitive counts to trigger ValidateIndices geom-part throw.
                    n->mSubsetMap["sub_extra"] = n->mGround;
                }
                std::memset(lsfx::s.vertexLock, 0xaa, 256);
                std::memset(lsfx::s.indexLock, 0xbb, 256);
                if (viaAdapter) {
                    using Fn = void(__fastcall *)(Node *, void *);
                    const Fn fn = original ? ctx.Original<Fn>(0x31f260) : &A::MakeDeviceBuffers;
                    fn(n, nullptr);
                } else {
                    n->cTerrainSnowGeometryNode::MakeDeviceBuffers();
                }
                if (!original) {
                    if (variant == 6) ++devBufOkHits;
                    else ++devBufFailHits;
                }
                NoteLocks(true, false);
                n->mSoftware = true;
                w.device.value[0] = 1u;
                w.resetAnswer = 1u;
                lsfx::s.statics[0].value[0] = 1u;
                lsfx::s.statics[1].value[0] = 1u;
                break;
            }
            case 12: { // Render (0x321c90) software path
                if (n->mElements.size() < 2) {
                    if (n->mGround.mIndices.empty()) FillGroup(n->mGround, rng, 6, 5);
                    n->mSoftware = true;
                    n->mSubsets.clear();
                    n->mElements.clear();
                    n->mRecords.clear();
                    n->cTerrainSnowGeometryNode::BuildElements();
                }
                n->mSoftware = true;
                const uint32_t idx = rng() % 2;
                const uint32_t hwRaw = (rng() % 2) ? ((rng() & 0xffffff00u) | (1u + (rng() % 255)))
                                                   : (rng() & 0xffffff00u);
                const uint32_t flag = rng();
                std::memset(lsfx::s.dynamicLock, 0xcc, sizeof lsfx::s.dynamicLock);
                uint32_t ret = 0;
                if (viaAdapter) {
                    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, nGZSceneGraph::cGeometryRenderContext *,
                                                      uint32_t, uint32_t);
                    const Fn fn = original ? ctx.Original<Fn>(0x321c90) : &A::Render;
                    ret = fn(RenderFace(base), nullptr, idx, lsfx::Context(), hwRaw, flag);
                } else {
                    ret = RenderFace(base)->Render(idx, lsfx::Context(), uint8_t(hwRaw & 0xff), flag);
                }
                if (!original) ++swRenderHits;
                drawfx::Note("render ret", {idx, hwRaw & 0xff, ret, n->mIndexBase});
                NoteLocks(false, true);
                break;
            }
            case 13: { // Begin (0x3207b0) software and hardware paths
                if (n->mElements.size() < 2) {
                    if (n->mGround.mIndices.empty()) FillGroup(n->mGround, rng, 4, 3);
                    n->mSubsets.clear();
                    n->mElements.clear();
                    n->mRecords.clear();
                    n->cTerrainSnowGeometryNode::BuildElements();
                }
                const bool sw = (rng() % 3 != 0);
                n->mSoftware = sw;
                const uint32_t idx = rng() % 2;
                const uint32_t first = rng() % 100;
                if (viaAdapter) {
                    using Fn = void(__fastcall *)(void *, void *, uint32_t, nGZSceneGraph::cGeometryRenderContext *,
                                                  uint32_t);
                    const Fn fn = original ? ctx.Original<Fn>(0x3207b0) : &A::Begin;
                    fn(RenderFace(base), nullptr, idx, lsfx::Context(), first);
                } else {
                    RenderFace(base)->Begin(idx, lsfx::Context(), first);
                }
                n->mSoftware = true;
                break;
            }
            }
            NoteState("after", base);
        }
        drawfx::Note("generate calls", gGenerateCalls);
        FaceAt(base)->Release();
        lsfx::NoteRefs("end refs");
        sgfx::gPool.NoteCounts();
        sgfx::gResources.NoteRefs();
    });
    w.manager.Drop();
    for (unsigned i = 0; i < 14; ++i)
        if (ops[i] < 100) ctx.Fail("op %u hit only %u times", i, ops[i]);
    if (swRenderHits < 100 || hwRebuildHits < 40 || devBufFailHits < 100 || devBufOkHits < 20 || isSupHwHits < 20)
        ctx.Fail("hits: swRender=%u hwRebuild=%u devBufFail=%u devBufOk=%u isSupHw=%u", swRenderHits, hwRebuildHits,
                 devBufFailHits, devBufOkHits, isSupHwHits);
}

// Our six compiler tables, paired with the game's (the five base tables left after destruction are already registered
// by tests/sg_fence_geometry_node.cpp).
extern "C" const uint8_t ts2_cTerrainSnowGeometryNode_vftable;
extern "C" const uint8_t ts2_cTerrainSnowGeometryNode_persist_vftable;
extern "C" const uint8_t ts2_cTerrainSnowGeometryNode_resource_vftable;
extern "C" const uint8_t ts2_cTerrainSnowGeometryNode_render_vftable;
extern "C" const uint8_t ts2_cTerrainSnowGeometryNode_sgresource_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTerrainSnowGeometryNode_vftable=??_7cTerrainSnowGeometryNode@nTSSG@@6B?$cAbstractBehaviorTypeST@VcIGeometryNode@nGZSceneGraph@@UcGeometryNodeBehaviorTraits@2@@nGZEvent@@@")
#pragma comment(linker, "/alternatename:_ts2_cTerrainSnowGeometryNode_persist_vftable=??_7cTerrainSnowGeometryNode@nTSSG@@6BcIGZPersistSerializableReferent@@@")
#pragma comment(linker, "/alternatename:_ts2_cTerrainSnowGeometryNode_resource_vftable=??_7cTerrainSnowGeometryNode@nTSSG@@6BcGZPersistResource@@@")
#pragma comment(linker, "/alternatename:_ts2_cTerrainSnowGeometryNode_render_vftable=??_7cTerrainSnowGeometryNode@nTSSG@@6BcGeometryNode@nGZSceneGraph@@@")
#pragma comment(linker, "/alternatename:_ts2_cTerrainSnowGeometryNode_snow_vftable=??_7cTerrainSnowGeometryNode@nTSSG@@6BcITerrainSnowGeometryNode@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTerrainSnowGeometryNode_sgresource_vftable=??_7cTerrainSnowGeometryNode@nTSSG@@6BcISGResource@nGZSceneGraph@@@")
extern "C" const void *const ts2_cTerrainSnowGeometryNode_snow_vftable[];

namespace {
const vtpair::Entry kTerrainSnowPairs[] = {
    {"cTerrainSnowGeometryNode", 0xdb830c, [] { return static_cast<const void *>(&ts2_cTerrainSnowGeometryNode_vftable); }},
    {"cTerrainSnowGeometryNode_persist", 0xdb83dc, [] { return static_cast<const void *>(&ts2_cTerrainSnowGeometryNode_persist_vftable); }},
    {"cTerrainSnowGeometryNode_resource", 0xdb83fc, [] { return static_cast<const void *>(&ts2_cTerrainSnowGeometryNode_resource_vftable); }},
    {"cTerrainSnowGeometryNode_render", 0xdb8434, [] { return static_cast<const void *>(&ts2_cTerrainSnowGeometryNode_render_vftable); }},
    {"cTerrainSnowGeometryNode_snow", 0xdb845c, [] { return static_cast<const void *>(&ts2_cTerrainSnowGeometryNode_snow_vftable); }},
    {"cTerrainSnowGeometryNode_sgresource", 0xdb8484, [] { return static_cast<const void *>(&ts2_cTerrainSnowGeometryNode_sgresource_vftable); }},
};
REGISTER_VT_PAIRS(kTerrainSnowPairs);
} // namespace
