// Differential test of nTSSG::cTerrainGeometryNode (lane 261207i, world-lot WL-4a; src/sg/cTerrainGeometryNode.h).
//
// Each side has its own data object (our cTerrainGeometryData, whose layout is the original's: the original node code
// reads it, and its collision rebuild runs on it) and its own node: the original's 0x16c bytes from operator new,
// zeroed, and its constructor 0x3b97f0; ours placed in a block of the same size. Random grids of 1-3 x 1-3 tiles with 0-3
// subsets of the node's kind (some empty, stale vertex and index lists in each), then a script of Rebuild (subsets changed
// or not, collision on or off, no device, device not ready, the reset failing, either buffer failing), the five helpers
// called directly, and the last release (the deleting destructor). The node's members, elements, records, subset lists,
// both buffer locks, the shape and every fake's count are dumped after each step.
//
// Fakes: tests/sg_merged_geometry_fakes.h (graphic system, device, director with the two static arrays, listeners, string
// pool, event registry, ResetDeviceState stood in), the vertex formats manager in 0x10caa24 (as gz/cVertexFormat's
// cIVertexFormatsManager: slot 5 hands out a format, counted), and the geometry library's triangle sets (factory
// 0x196560) from the director for class 0xfcfe5320.
//
// Narrowings: as the callers keep them, a subset's triangles change only together with the data's "subsets changed" flag
// (otherwise the original indexes its elements past the end); triangles are in range; the original's memory is zeroed
// first. The format byte the original passes AddElement is compared as a byte.
//
// RVAs reached: 0x3b97f0, 0x3b99c0, 0x3b9a90, 0x3ba340, 0x3babf0, 0x3b9dd0, 0x3baa40, 0x3b9ad0, 0x3ba520.
#include "sg_merged_geometry_fakes.h"

#include "compgeom/TriangleSet.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cTerrainGeometryNode.h"
#include "sg_geometry_words.h"

#include <cstdio>
#include <new>

namespace {

using namespace mgfx;
using nGZCompGeom::cITriangleSetShape;
using Data = nTSSG::cTerrainGeometryData;
using Node = nTSSG::cTerrainGeometryNode;

difftest::Context *gCtx;
bool gOriginal;
Data *gData;
Node *gNode;

constexpr uint32_t kTriangleSetClass = 0xfcfe5320;
const char *const kNames[] = {"grass", "sand", "rock"};

void Push(drawfx::Call &&c)
{
    difftest::NotCounted quiet;
    drawfx::gLog.push_back(std::move(c));
}
void Words(const char *label, const std::vector<uint32_t> &words) { EmitChunks(label, words); }

// ---- the triangle sets ----
std::vector<cITriangleSetShape *> gMeshes;

uint32_t MeshIndex(const void *mesh)
{
    if (!mesh) return 0xfffffffeu;
    for (size_t i = 0; i < gMeshes.size(); ++i)
        if (gMeshes[i] == mesh) return uint32_t(i);
    return 0xffffu;
}

uint32_t Director(Fake &self, const uint32_t *a)
{
    if (a[0] != kTriangleSetClass) return DirectorGetClassObject(self, a);
    cIGZUnknown *u = gCtx->Original<cIGZUnknown *(__cdecl *)()>(0x196560)();
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    const bool ok = u->QueryInterface(a[1], out);
    auto *mesh = static_cast<cITriangleSetShape *>(*out);
    mesh->AddRef(); // the test's own, so a released mesh can still be read
    difftest::NotCounted quiet;
    gMeshes.push_back(mesh);
    return ok;
}

void NoteMesh(cITriangleSetShape *mesh)
{
    std::vector<uint32_t> words{MeshIndex(mesh)};
    if (mesh) {
        const nGZCompGeom::cTriangleSetData *data = mesh->GetTriangleSet();
        words.push_back(uint32_t(data->mVertexEnd - data->mVertexBegin));
        words.push_back(uint32_t(data->mIndexEnd - data->mIndexBegin));
        for (const auto *v = data->mVertexBegin; v != data->mVertexEnd; ++v) Bits(words, v, sizeof *v);
        for (const uint16_t *i = data->mIndexBegin; i != data->mIndexEnd; ++i) words.push_back(*i);
        nGZCompGeom::BoundBox box;
        Bits(words, As<nGZCompGeom::cIBound>(mesh)->GetBoundBox(&box), sizeof box);
    }
    Words("mesh", words);
}

// ---- the device event connection and the vertex formats manager ----
uint32_t Connect(Fake &, const uint32_t *a)
{
    drawfx::Note("connection at", a[1] - P(w.node));
    return 0;
}

constexpr std::array<Slot, 6> MakeManagerSlots()
{
    auto s = FaceSlots<6>();
    s[3] = {0, Ret::Int, true, "BeginFormat", ""};
    s[4] = {4, Ret::Int, true, "AddElement", "uuub"};
    s[5] = {1, Ret::Int, true, "EndFormat", "a"};
    return s;
}
constexpr auto kManagerSlots = MakeManagerSlots();
constexpr drawfx::Iface kManager{"VertexFormatsManager", 6, kManagerSlots.data(), false, drawfx::kTestTable};
Fake gFormats;

uint32_t EndFormat(Fake &self, const uint32_t *a)
{
    Fake &f = w.formats[self.value[0] % kFormats];
    ++f.refs;
    auto **const out = reinterpret_cast<Fake **>(uintptr_t(a[0]));
    drawfx::Note("format out held", *out != nullptr);
    *out = &f;
    return 0;
}

// ---- the data ----
void FillData(std::mt19937 &rng, int32_t kind)
{
    gData = new Data;
    gData->AddRef();
    gData->mWidth = 1 + rng() % 3;
    gData->mHeight = 1 + rng() % 3;
    gData->mScale = 1.0f;
    gData->mStride = int32_t(2 * gData->mHeight + 2);
    gData->FillCornerTables();
    const size_t count = size_t(gData->mStride) * (gData->mWidth + 1);
    gData->mPositions.resize(count);
    gData->mNormals.resize(count);
    gData->mTexCoords.resize(count);
    for (size_t i = 0; i < count; ++i) {
        // -0 coordinates now and then: the node adds +0 to what it hands the shape and the boxes.
        auto draw = [&rng] { return rng() % 8 == 0 ? -0.0f : float(int(rng() % 801) - 400) / 16.0f; };
        gData->mPositions[i] = {draw(), draw(), draw()};
        gData->mNormals[i] = {draw(), draw(), draw()};
        gData->mTexCoords[i] = {draw(), draw()};
    }
    const unsigned subsets = rng() % 5 ? 1 + rng() % 3 : 0;
    for (unsigned s = 0; s < subsets; ++s) {
        auto *const subset = new Data::cSubset;
        subset->AddRef();
        subset->mName.value.mString.assign(kNames[(s + kind) % 3]);
        for (unsigned k = rng() % 3; k > 0; --k) subset->mVertices.push_back(rng() % 50);
        for (unsigned k = rng() % 3; k > 0; --k) subset->mIndices.push_back(uint16_t(rng() % 50));
        gData->mSubsets[kind].push_back(subset);
    }
    gData->mSubsetsChanged[kind] = 1;
    // The collision mesh Setup makes (the base kind's node shares it).
    cIGZUnknown *u = gCtx->Original<cIGZUnknown *(__cdecl *)()>(0x196560)();
    u->QueryInterface(kTriangleSetClass, reinterpret_cast<void **>(&gData->mShape));
    gData->mShape->AddRef(); // the test's own, as the director's
    {
        difftest::NotCounted quiet;
        gMeshes.push_back(gData->mShape);
    }
    gData->BuildCollision();
}

void DrawTriangles(std::mt19937 &rng)
{
    const unsigned all = gData->mWidth * gData->mHeight * 4;
    for (Data::cSubset *const subset : gData->mSubsets[gNode->mKind]) {
        subset->mTriangles.clear();
        const unsigned count = rng() % 4 == 0 ? 0 : 1 + rng() % all;
        for (unsigned k = 0; k < count; ++k) subset->mTriangles.push_back(rng() % all);
    }
    gData->mSubsetsChanged[gNode->mKind] = 1;
}

// ---- the dump ----
void Dump(const char *label)
{
    const nGZSceneGraph::cGeometryNode *g = gNode;
    std::vector<uint32_t> words{uint32_t(gNode->mKind), gNode->mVertexCount, gNode->mIndexCount,
                                Ptr(gNode->mFormat), MeshIndex(gNode->mShape), gNode->mData == gData,
                                uint32_t(gNode->mVertexMap.size())};
    words.insert(words.end(), InfoWords(g->mRenderInfo), InfoWords(g->mRenderInfo) + 3);
    words.insert(words.end(), InfoWords(g->mRenderInfo) + 5, InfoWords(g->mRenderInfo) + 11);
    words.insert(words.end(), {g->mBoundsInfo, g->mBoundsCount, g->mBoundsRecords != nullptr,
                               g->mBoundsData == nullptr ? 0u : g->mBoundsData == g->mBounds.data() ? 1u : 2u,
                               Ptr(g->mIndexArray.mPtr), Ptr(g->mVertexArray.mPtr), Ptr(g->mSecondStreamArray.mPtr), Ptr(g->mDeviceSecondStreamArray.mPtr)});
    Words(label, words);

    words.clear();
    for (const auto &entry : g->mSubsets)
        words.insert(words.end(), {uint32_t(sgfx::gPool.Index(entry.first.mCell.mValue)), entry.second});
    words.push_back(0xeeee);
    for (const auto &e : g->mElements) {
        words.insert(words.end(), ElementWords(e), ElementWords(e) + 3);
        words.push_back(Ptr(ElementWords(e)[3]));
        words.insert(words.end(), ElementWords(e) + 4, ElementWords(e) + 13);
        words.insert(words.end(), {e.mPrepared, uint32_t(sgfx::gPool.Index(e.mName.mCell.mValue)), e.mGroup,
                                   uint32_t(e.mIndices.size()), e.mPrimitiveType, e.mFirstIndex});
        for (const auto &ref : e.mRefs) words.push_back(Ptr(ref.mPtr));
        words.insert(words.end(), {e.mBaseVertex, e.mStateBlockBaseVertex, e.mStride0, e.mStride1});
    }
    words.push_back(0xeeee);
    for (const auto &r : g->mRecords) {
        words.push_back(Ptr(r.mRef.mPtr));
        words.insert(words.end(), {r.mVertexCount, r.mBaseVertex, r.mStream1Start});
    }
    words.push_back(0xeeee);
    for (const auto &r : g->mBoundingBoxes) Bits(words, &r, sizeof r);
    words.push_back(0xeeee);
    for (const auto &b : g->mBounds) words.push_back(MeshIndex(b.mPtr));
    Words("lists", words);

    words.clear();
    for (const Data::cSubset *s : gData->mSubsets[gNode->mKind]) {
        words.insert(words.end(), {0xeeee, uint32_t(s->mVertices.size()), uint32_t(s->mIndices.size())});
        words.insert(words.end(), s->mVertices.begin(), s->mVertices.end());
        words.insert(words.end(), s->mIndices.begin(), s->mIndices.end());
    }
    words.insert(words.end(), {gData->mRebuildCollision, gData->mSubsetsChanged[gNode->mKind],
                               MeshIndex(gData->mShape)});
    Words("data", words);
    NoteMesh(gNode->mShape);

    // The locks: everything up to the last word written.
    words.clear();
    Bits(words, w.vertexLock, sizeof w.vertexLock);
    while (!words.empty() && words.back() == 0xcdcdcdcdu) words.pop_back();
    Words("vertices", words);
    words.clear();
    Bits(words, w.indexLock, sizeof w.indexLock);
    while (!words.empty() && words.back() == 0xcdcdcdcdu) words.pop_back();
    Words("indices", words);

    words.assign({uint32_t(w.graphics.refs), uint32_t(w.device.refs), uint32_t(w.director.refs),
                  uint32_t(gFormats.refs)});
    for (const Fake &f : w.formats) words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.arrays) words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.objects) words.push_back(uint32_t(f.refs));
    Words("refs", words);
    sgfx::gPool.NoteCounts();
}

template <class Fn, class... Args> void Call(uint32_t rva, Fn ours, Args... args)
{
    if (gOriginal)
        gCtx->Original<void(__thiscall *)(void *, Args...)>(rva)(gNode, args...);
    else
        (gNode->*ours)(args...);
}

void SetDevice(std::mt19937 &rng)
{
    const unsigned pick = rng() % 12;
    w.graphics.value[1] = pick == 0 ? uint32_t(-1) : 0;
    w.device.value[0] = pick != 1;
    w.resetAnswer = pick != 2;
    w.arrays[0].value[0] = pick != 3;
    w.arrays[1].value[0] = pick != 4;
}

// References for Rebuild to drop, and a prepared element's device objects.
void Hold(std::mt19937 &rng)
{
    auto one = [&rng](auto &ref) {
        if (ref.mPtr || rng() % 3) return;
        Fake &f = w.objects[rng() % kObjects];
        ++f.refs;
        ref.mPtr = reinterpret_cast<decltype(ref.mPtr)>(&f);
    };
    one(gNode->mIndexArray);
    one(gNode->mVertexArray);
    one(gNode->mSecondStreamArray);
    for (auto &e : gNode->mElements) {
        e.mPrepared = uint16_t(rng() % 2);
        for (unsigned r = 2; r < 6; ++r) one(e.mRefs[r]);
    }
}

// The virtual base cISGResource's face: its slots reach the node's bodies through the compiler's vtordisp thunks
// (QueryInterface 0x3bacaf, AddRef 0x3b9ab3, Release 0x3bacd9, Read 0x3bacbd, GetTypeInfo 0x3bad73, Write 0x3bad81,
// GetRecord18 0x3baca4, GetRecord19 0x3bac99).
void ResourceFace(std::mt19937 &rng)
{
    nGZSceneGraph::cISGResource *const face = static_cast<nGZSceneGraph::cGeometryNode *>(gNode);
    switch (rng() % 5) {
    case 0: {
        void *out = nullptr;
        const uint32_t iid = rng() % 2 ? nGZSceneGraph::cISGResource::kIid : 0x12345678;
        const bool r = face->QueryInterface(iid, &out);
        drawfx::Note("resource query", {uint32_t(r), uint32_t(out == static_cast<void *>(face))});
        if (out) drawfx::Note("resource release", {face->Release()});
        break;
    }
    case 1:
        drawfx::Note("resource addref", {face->AddRef()});
        drawfx::Note("resource release", {face->Release()});
        break;
    case 2: {
        cPersistTypeInfo info = face->GetTypeInfo();
        sgfx::NoteTypeInfo("type info", &info);
        if (info.mName) info.mName->Release();
        const void *const records[2] = {face->GetRecord18(), face->GetRecord19()};
        sgfx::NoteText("record 18", static_cast<const char *>(records[0]));
        sgfx::NoteText("record 19", static_cast<const char *>(records[1]));
        break;
    }
    case 3: // a keyed node with its container, written
    {
        auto *const container = new nGZSceneGraph::cGeometryDataContainer;
        drawfx::AddRange(container, nGZSceneGraph::cGeometryDataContainer::kSize, 0x66000000);
        const auto key = gNode->mKey;
        gNode->mKey.type = 1;
        gNode->mContainer.mPtr = container;
        gNode->mContainer.mPtr->AddRef();
        face->Write(reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
        gNode->mContainer.Reset();
        gNode->mKey = key;
        break;
    }
    case 4: // version 4: no builders, no container, a rebuild
        sgfx::gReader.versionCount = sgfx::gReader.versionAt = 0;
        sgfx::gReader.Version(4);
        gData->mSubsetsChanged[gNode->mKind] = 1;
        SetDevice(rng);
        face->Read(reinterpret_cast<ifaces::cIGZPersistReader *>(&sgfx::gReader.fake));
        break;
    }
}

void Step(std::mt19937 &rng)
{
    const unsigned op = rng() % 12;
    drawfx::Note("op", op);
    switch (op) {
    case 10:
    case 11: ResourceFace(rng); break;
    default:
        if (rng() % 2) DrawTriangles(rng);
        else gData->mSubsetsChanged[gNode->mKind] = 0;
        gData->mCollisionEnabled = rng() % 2;
        if (rng() % 3 == 0) gData->mRebuildCollision = 1;
        SetDevice(rng);
        Hold(rng);
        Call(0x3ba340, &Node::Rebuild);
        break;
    case 5:
        if (auto &s = gData->mSubsets[gNode->mKind]; !s.empty()) {
            DrawTriangles(rng);
            gNode->mSubsets.clear();
            gNode->mElements.clear();
            gNode->mRecords.clear();
            Call(0x3baa40, &Node::BuildVertices, s[rng() % s.size()]);
        }
        // The elements again, so that they match the subsets.
        if (gData->mSubsets[gNode->mKind].empty()) InfoWords(gNode->mRenderInfo)[0] = rng() % 7; // no subsets: the count is left
        Call(0x3b9dd0, &Node::BuildElements);
        break;
    case 6:
        if (rng() % 3 == 0) {
            // No vertices, or no subsets: the shape and the bounds dropped.
            const uint32_t count = gNode->mVertexCount;
            gNode->mVertexCount = 0;
            Call(0x3b9ad0, &Node::BuildShape);
            gNode->mVertexCount = count;
        } else {
            Call(0x3b9ad0, &Node::BuildShape);
        }
        break;
    case 7:
        SetDevice(rng);
        Call(0x3ba520, &Node::MakeDeviceBuffers);
        break;
    case 8:
        Call(0x3babf0, &Node::EnsureVertexFormat);
        break;
    case 9: {
        // A subset emptied with the flag set: its lists are cleared.
        auto &s = gData->mSubsets[gNode->mKind];
        if (!s.empty()) s[rng() % s.size()]->mTriangles.clear();
        gData->mSubsetsChanged[gNode->mKind] = 1;
        SetDevice(rng);
        Call(0x3ba340, &Node::Rebuild);
        break;
    }
    }
}

void Run(difftest::Context &ctx)
{
    gCtx = &ctx;
    Scope scope;
    sgfx::CheckSides(
        ctx, "terrain geometry node", 300,
        [](uint32_t seed, drawfx::Cells &cells) {
            Build(seed, cells);
            sgfx::gReader.Reset();
            sgfx::gWriter.Reset();
            w.director.On(3, &Director);
            w.graphics.On(8, &Connect);
            w.graphics.On(9, &Connect);
            gFormats.Reset<kManager>(730);
            gFormats.On(5, &EndFormat);
            gFormats.value[0] = seed;
            cells.Set(0x10caa24, &gFormats);
        },
        [&ctx](bool original, std::mt19937 &rng) {
            gOriginal = original;
            const int32_t kind = int32_t(rng() % 2);
            FillData(rng, kind);

            void *const block = ::operator new(Node::kSize);
            std::memset(block, 0, Node::kSize);
            gNode = static_cast<Node *>(block);
            drawfx::AddRange(block, Node::kSize, sgfx::kNodeTag);
            w.node = static_cast<uint8_t *>(block);
            if (original)
                ctx.Original<void *(__thiscall *)(void *, int32_t, Data *, uint32_t)>(0x3b97f0)(block, kind, gData, 1);
            else
                new (block) Node(kind, gData);
            w.node = reinterpret_cast<uint8_t *>(static_cast<nGZSceneGraph::cGeometryNode *>(gNode));
            DrawTriangles(rng);
            cIGZUnknown *const face = static_cast<cIGZUnknown *>(reinterpret_cast<cIGZUnknown *>(block));
            drawfx::Note("count", {face->AddRef()});
            if (rng() % 2) gNode->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[0]));
            if (rng() % 3 == 0) gNode->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[1]));
            Dump("made");

            const int steps = 1 + int(rng() % 8);
            for (int k = 0; k < steps; ++k) {
                char text[32];
                std::snprintf(text, sizeof text, "step %d", k);
                sgfx::MarkStep(ctx, text);
                Step(rng);
                Dump("after");
            }

            sgfx::MarkStep(ctx, "release");
            drawfx::Note("data refs", {gData->AddRef()});
            gData->Release();
            {
                difftest::FreeRecorder freed;
                // Or deleted through the face at +0x14, whose slot 12 is the destructor's adjustor 0x3b9a7c.
                uint32_t left = 0;
                if (rng() % 4 == 0) {
                    void *const resource = static_cast<uint8_t *>(block) + 0x14;
                    using DeletingFn = void *(__thiscall *)(void *, uint32_t);
                    reinterpret_cast<DeletingFn>((*static_cast<void ***>(resource))[12])(resource, 1);
                } else {
                    left = face->Release();
                }
                freed.Stop();
                w.node = nullptr;
                size_t sizes[64];
                const size_t n = freed.SortedSizes(sizes, 64);
                std::vector<uint32_t> words{left};
                for (size_t i = 0; i < n; ++i) words.push_back(uint32_t(sizes[i]));
                Words("freed", words);
            }
            drawfx::Note("data left", {gData->Release()});
            std::vector<uint32_t> refs;
            for (const Fake &f : w.formats) refs.push_back(uint32_t(f.refs));
            for (const Fake &f : w.arrays) refs.push_back(uint32_t(f.refs));
            for (const Fake &f : w.objects) refs.push_back(uint32_t(f.refs));
            Words("refs at the end", refs);
            for (cITriangleSetShape *m : gMeshes) drawfx::Note("triangle set released", m->Release());
            sgfx::gPool.NoteCounts();
            difftest::NotCounted quiet;
            gMeshes.clear();
            gMeshes.shrink_to_fit();
        });
    w.manager.Drop();
}

} // namespace

DIFF_TEST(world_terrain_geometry_node, 0x3ba340) { Run(ctx); }
