// Differential tests of nGZSceneGraph::cOptimizedGeometryBuilder as a whole class (lane 261127k, scenegraph SG-OPTGEOM;
// src/sg/cOptimizedGeometryBuilder.h), on our cGeometryBuilder base (src/sg/cGeometryBuilder.h). The fixture follows
// tests/sg_geometry_builders.cpp (the tape, the world, the builder's faces) and tests/sg_geometry_node.cpp (the formats
// manager and vertex format fakes); this class's file is its own (lanes add files, they do not edit another lane's).
//
// Each side's builder comes from its own factory: the game's 0xa93ee0 and ours Create. The containers it builds are ours
// on both sides (cGeometryDataContainer, verified), filled with synthetic geometry through its face. The vertex formats
// are fakes the formats manager fake (cell 0x10caa24) makes from the elements it is given.
//
//   sg_optimized_geometry_builder_slots     random calls through the builder's three faces: cIGeometryBuilder's
//                                           behaviour slots (Connect / Disconnect, Notify / Ask, OnEvent, OnQuery, the
//                                           event attribute, SetListener), QueryInterface over the iids through either
//                                           face, the persist face's type info, Write and Read (tapes it or a compactor
//                                           wrote, versions changed, short tapes), GetName, SetMode / GetMode (16-bit
//                                           edges: the mode is persisted as a signed 16-bit value); words every 8 calls.
//                                           Bodies reached: the constructor 0xa93db0, the destructors 0xa93e50 /
//                                           0xa93ea0 (the last Release), GetName 0xa93ec0, QueryInterface 0xa959e0
//                                           (and its vtordisp thunk 0xa959d0), Read 0xa95a30, GetTypeInfo 0xa95aa0,
//                                           Write 0xa95b80.
//   sg_optimized_geometry_builder_disjoint  0xa93f70 called directly over element vectors whose spans touch, overlap by
//                                           one, wrap past 2^31 or have no vertices.
//   sg_optimized_geometry_builder_optimize  0xa93fe0 called directly over a raw element (each list kind, modes -1..3, no
//                                           indices, one or two streams), the optimisers 0xc62a60 / 0xc62a80 stood in
//                                           on both sides (logging, reversing triangles, answering a vertex table of
//                                           any length up to the element's vertex count, true or false).
//   sg_optimized_geometry_builder_build     Build (0xa941c0 behind 0xa941b5, with 0xa93f70, 0xa93fe0, the element vector
//                                           helpers 0xa3d110 / 0xa3db00 / 0xa3e200 (the records vector's destructor
//                                           0xa93e40 runs only on unwind, never here) and each side's own optimisers
//                                           0xc62a60 / 0xc62a80 (the game's against ours) on a graphic system fake
//                                           (seeded face and vertex tables, repeats, failures) over synthetic containers: 1-3
//                                           linkages (alias lists or none), each led by a position element (block 2,
//                                           or another block so its format is dropped), known and unknown elements of
//                                           every block, second-stream identities; groups of every primitive type,
//                                           empty or not, sharing linkages (overlapping spans) or not, word 0x10 of -1
//                                           or not; each mode; built once or twice, a null container, an empty one;
//                                           every linkage, group and element dumped (headers and data words) and the
//                                           formats' references at the end.
//   sg_optimized_geometry_builder_vertex_cache  0xc62a80 / 0xc62a60 (and 0xc62b10 behind them) called directly on the
//                                           graphic system fake: triangle counts at the 3 / 4 / 50000 / 50001 edges,
//                                           spans at the 50000 / 50001 edges, the lowest index above 0 (only where
//                                           no inverse is read), vertex tables of any starting size, both D3DX calls
//                                           failing; the answer, the outs, the indices, the table and the service's
//                                           references compared.
//
// Left out, with the original's reasons (each is an unchecked index, a read past a range or a division by zero on both
// sides): groups of a linkage that is not there (the records vector is indexed by every group's linkage), alias lists
// shorter than the referenced size or with values past the element's count, elements with fewer values than the
// referenced size, group indices at or past it, a linkage whose first known element is a block-5+ element (the vertex
// type is then read before it is set: ORIGINAL-BUG in src), a vertex table from 0xc62a80 longer than the element's
// vertex count (the gather writes past its buffer).
#include "code_patch.h"
#include "difftest.h"
#include "sg_geometry_builder_fixture.h"
#include "sgfx.h"

#include "gz/cVertexFormat.h"
#include "hook/hooks.h"
#include "rz/cRZString.h"
#include "sg/cCompactorBuilder.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cOptimizedGeometryBuilder.h"
#include "sg/VertexCacheOptimize.h"
#include "word_ptr.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace nGZSceneGraph;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

using namespace sgbfx; // the tape, the world, the containers, the builders' faces (tests/sg_geometry_builder_fixture.h)

// ---- the builders ----
cIGeometryBuilder *OptimizedBase(void *own)
{
    return static_cast<cIGeometryBuilder *>(static_cast<cIOptimizedGeometryBuilder *>(own));
}
cIGeometryBuilder *CompactorBase(void *own)
{
    return static_cast<cIGeometryBuilder *>(static_cast<cICompactorBuilder *>(own));
}
const Kind kOptimized{"optimized", 0xa93ee0, &cOptimizedGeometryBuilder::Create, 0x2c, 0x1c,
                      cIOptimizedGeometryBuilder::kIid, 0, &OptimizedBase};
const Kind kCompactor{"compactor", 0xa83930, &cCompactorBuilder::Create, 0x2c, 0x1c, cICompactorBuilder::kIid,
                      0x1000, &CompactorBase};

cIOptimizedGeometryBuilder *Optimized(const Builder &b) { return static_cast<cIOptimizedGeometryBuilder *>(b.own); }

// The class's own field after the generic words: the mode (the compactor's two bytes and padding).
void ModeWord(const Builder &b, std::vector<uint32_t> &words) { words.push_back(b.Word(0x14)); }
void NoteAllWords(const Builder &b) { sgbfx::NoteWords(b, &ModeWord); }

// ---- the vertex formats (as tests/sg_geometry_node.cpp's) ----
constexpr Slot kUnsettled{0, Ret::Int, false, "", ""};
template <unsigned N> constexpr std::array<Slot, N> FaceSlots()
{
    std::array<Slot, N> s{};
    for (Slot &x : s) x = kUnsettled;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    return s;
}
constexpr std::array<Slot, 18> MakeFormatSlots()
{
    auto s = FaceSlots<18>();
    s[4] = {0, Ret::Int, true, "GetStreamCount", ""};
    s[9] = {3, Ret::Int, true, "FindElementAny", "aub"};
    s[11] = {1, Ret::Int, true, "GetStreamSize", "u"};
    s[13] = {2, Ret::Int, true, "GetElementOffset", "uu"};
    s[15] = {2, Ret::Int, true, "GetOffsetAny", "ub"};
    return s;
}
constexpr auto kFormatSlots = MakeFormatSlots();
constexpr drawfx::Iface kFormat{"VertexFormat", 18, kFormatSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 6> MakeFormatsManagerSlots()
{
    auto s = FaceSlots<6>();
    s[3] = {0, Ret::Int, true, "BeginFormat", ""};
    s[4] = {4, Ret::Int, true, "AddElement", "uuub"};
    s[5] = {1, Ret::Int, true, "EndFormat", "a"};
    return s;
}
constexpr auto kFormatsManagerSlots = MakeFormatsManagerSlots();
constexpr drawfx::Iface kFormatsManager{"VertexFormatsManager", 6, kFormatsManagerSlots.data(), false,
                                        drawfx::kTestTable};

constexpr unsigned kFormats = 12;
struct FormatData {
    std::vector<nGZGraphic4::cVertexElement> streams[2];
};
struct FormatWorld {
    Fake manager;
    Fake formats[kFormats];
    FormatData data[kFormats];
    unsigned next = 0;
    std::vector<nGZGraphic4::cVertexElement> pending;
};
FormatWorld fw;

uint32_t TypeBytes(uint32_t type)
{
    static const uint32_t sizes[] = {4, 8, 12, 16, 4, 4};
    return type < 6 ? sizes[type] : 0;
}
FormatData &DataOf(Fake &self) { return fw.data[&self - fw.formats]; }
uint32_t FormatStreamCount(Fake &self, const uint32_t *)
{
    FormatData &d = DataOf(self);
    return d.streams[1].empty() ? (d.streams[0].empty() ? 0 : 1) : 2;
}
uint32_t FormatFind(Fake &self, const uint32_t *a)
{
    FormatData &d = DataOf(self);
    auto *out = reinterpret_cast<nGZGraphic4::cVertexElement *>(uintptr_t(a[0]));
    for (const auto &stream : d.streams)
        for (const auto &e : stream)
            if (e.usage == a[1] && e.index == uint8_t(a[2])) {
                *out = e;
                return a[0];
            }
    std::memset(out, 0, sizeof *out);
    out->usage = a[1];
    out->index = uint8_t(a[2]);
    out->type = 6;
    out->stream = uint8_t(FormatStreamCount(self, nullptr));
    return a[0];
}
uint32_t FormatStreamSize(Fake &self, const uint32_t *a)
{
    uint32_t total = 0;
    if (a[0] < 2)
        for (const auto &e : DataOf(self).streams[a[0]]) total += TypeBytes(e.type);
    return total;
}
uint32_t FormatElementOffset(Fake &self, const uint32_t *a)
{
    uint32_t total = 0;
    if (a[0] < 2) {
        const auto &stream = DataOf(self).streams[a[0]];
        for (uint32_t i = 0; i < a[1] && i < stream.size(); ++i) total += TypeBytes(stream[i].type);
    }
    return total;
}
uint32_t FormatOffsetAny(Fake &self, const uint32_t *a)
{
    for (const auto &stream : DataOf(self).streams) {
        uint32_t total = 0;
        for (const auto &e : stream) {
            if (e.usage == a[0] && e.index == uint8_t(a[1])) return total;
            total += TypeBytes(e.type);
        }
    }
    return 0;
}
uint32_t ManagerBegin(Fake &, const uint32_t *)
{
    difftest::NotCounted quiet;
    fw.pending.clear();
    return 0;
}
uint32_t ManagerAdd(Fake &, const uint32_t *a)
{
    nGZGraphic4::cVertexElement e{};
    e.usage = a[2];
    e.index = uint8_t(a[3]);
    e.type = a[1];
    e.stream = uint8_t(a[0]);
    difftest::NotCounted quiet;
    fw.pending.push_back(e);
    return 0;
}
uint32_t ManagerEnd(Fake &, const uint32_t *a)
{
    const unsigned i = fw.next++ % kFormats;
    FormatData &d = fw.data[i];
    difftest::NotCounted quiet;
    d.streams[0].clear();
    d.streams[1].clear();
    for (auto e : fw.pending) {
        auto &stream = d.streams[e.stream & 1];
        e.position = uint8_t(stream.size());
        stream.push_back(e);
    }
    ++fw.formats[i].refs;
    *reinterpret_cast<void **>(uintptr_t(a[0])) = &fw.formats[i];
    return 0;
}

// ---- the graphic system the optimisers ask the framework for (service 0x85522803, cIGraphicSystemDX 0xc55289ba) ----
// OptimizeFaces (32) and OptimizeVertices (33) log the index list they are given and answer a face table (a permutation,
// or any faces with repeats) and a vertex table (a permutation: the inverse of one with holes would leave words the
// original does not set), or fail.
constexpr uint32_t kGraphicService = 0x85522803, kGraphicIid = 0xc55289ba;
constexpr std::array<Slot, 34> MakeGraphicSlots()
{
    auto s = FaceSlots<34>();
    // The table's first word, not its address: a large one is an aligned block whose offset in its heap block is each
    // side's allocator's.
    s[32] = {5, Ret::Int, true, "OptimizeFaces", "auuuW1"};
    s[33] = {5, Ret::Int, true, "OptimizeVertices", "auuuW1"};
    return s;
}
constexpr auto kGraphicSlots = MakeGraphicSlots();
constexpr drawfx::Iface kGraphic{"GraphicSystemDX", 34, kGraphicSlots.data(), false, drawfx::kTestTable};

struct Graphics {
    Fake fake;
    std::mt19937 rng;
    unsigned facesMode = 0;    // 0 a permutation, 1 any faces (repeats), 2 fail
    unsigned verticesMode = 0; // 0 a permutation, 1 fail
    unsigned asked = 0;
};
Graphics gGraphics;

// Words of a list: each word when short, else its length and an FNV-1a hash.
void NoteList(const char *note, const uint16_t *p, uint32_t n)
{
    difftest::NotCounted quiet;
    drawfx::Call c;
    c.note = note;
    if (n <= 240) {
        for (uint32_t i = 0; i < n; ++i) c.words.push_back(p[i]);
    } else {
        uint32_t h = 2166136261u;
        for (uint32_t i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
        c.words = {n, h};
    }
    drawfx::gLog.push_back(std::move(c));
}
void NoteTable(const char *note, const int32_t *p, uint32_t n)
{
    difftest::NotCounted quiet;
    drawfx::Call c;
    c.note = note;
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < n; ++i) {
        if (n <= 120) c.words.push_back(uint32_t(p[i]));
        h = (h ^ uint32_t(p[i])) * 16777619u;
    }
    c.words.push_back(n);
    c.words.push_back(h);
    drawfx::gLog.push_back(std::move(c));
}

void Permute(uint32_t *table, uint32_t n)
{
    for (uint32_t i = 0; i < n; ++i) table[i] = i;
    for (uint32_t i = n; i > 1; --i) std::swap(table[i - 1], table[gGraphics.rng() % i]);
}
uint32_t GraphicFaces(Fake &, const uint32_t *a)
{
    const uint32_t faces = a[1];
    NoteList("faces given", reinterpret_cast<const uint16_t *>(uintptr_t(a[0])), faces * 3);
    if (gGraphics.facesMode == 2) return 0x8876086cu; // D3DERR_INVALIDCALL
    auto *table = reinterpret_cast<uint32_t *>(uintptr_t(a[4]));
    if (gGraphics.facesMode == 0) Permute(table, faces);
    else
        for (uint32_t i = 0; i < faces; ++i) table[i] = gGraphics.rng() % faces;
    return 0;
}
uint32_t GraphicVertices(Fake &, const uint32_t *a)
{
    NoteList("vertices given", reinterpret_cast<const uint16_t *>(uintptr_t(a[0])), a[1] * 3);
    if (gGraphics.verticesMode == 1) return 0x8876086cu;
    Permute(reinterpret_cast<uint32_t *>(uintptr_t(a[4])), a[2]);
    return 0;
}
// The framework's GetSystemService (5): the graphic system, counted; anything else as sgfx's.
uint32_t GraphicService(Fake &self, const uint32_t *a)
{
    if (a[0] != kGraphicService || a[1] != kGraphicIid) return sgfx::detail::GetSystemService(self, a);
    ++gGraphics.asked;
    ++gGraphics.fake.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &gGraphics.fake;
    return 1;
}
void ResetGraphics(uint32_t seed)
{
    gGraphics.fake.Reset<kGraphic>(480);
    gGraphics.fake.On(32, &GraphicFaces);
    gGraphics.fake.On(33, &GraphicVertices);
    gGraphics.rng.seed(seed);
    gGraphics.facesMode = seed % 5 == 0 ? 2 : seed % 3 == 1 ? 1 : 0;
    gGraphics.verticesMode = seed % 7 == 3 ? 1 : 0;
    gGraphics.asked = 0;
    sgfx::gResources.framework.On(5, &GraphicService);
}

void BuildWorld(uint32_t seed, drawfx::Cells &cells)
{
    BuildBuilderWorld(seed, cells);
    ResetGraphics(seed);
    fw.manager.Reset<kFormatsManager>(690);
    fw.manager.On(3, &ManagerBegin);
    fw.manager.On(4, &ManagerAdd);
    fw.manager.On(5, &ManagerEnd);
    for (unsigned i = 0; i < kFormats; ++i) {
        fw.formats[i].Reset<kFormat>(700 + i);
        fw.formats[i].On(4, &FormatStreamCount);
        fw.formats[i].On(9, &FormatFind);
        fw.formats[i].On(11, &FormatStreamSize);
        fw.formats[i].On(13, &FormatElementOffset);
        fw.formats[i].On(15, &FormatOffsetAny);
        fw.data[i].streams[0].clear();
        fw.data[i].streams[1].clear();
    }
    fw.next = 0;
    fw.pending.clear();
    cells.Set(0x10caa24, &fw.manager);
}

// The file's own references after the shared world's.
void NoteWorld()
{
    for (const Fake &f : fw.formats) drawfx::Note("format refs", {f.id, uint32_t(f.refs)});
    drawfx::Note("formats made", fw.next);
    drawfx::Note("graphics", {gGraphics.asked, uint32_t(gGraphics.fake.refs)});
}

// A tape the builder writes, read back by `into` (the type-info versions changed, the mode word changed, a short tape).
void WriteRead(const Builder &from, const Builder &into, std::mt19937 &rng)
{
    ClearTape();
    from.persist->Write(Writer());
    drawfx::Note("tape", uint32_t(gTape.size()));
    {
        difftest::NotCounted quiet;
        const uint32_t versions[] = {0, 1, 2, 3, 0xffffffffu};
        if (rng() % 3 == 0 && !gTape.empty()) gTape[0].words[1] = versions[rng() % 5];
        if (rng() % 4 == 0 && gTape.size() > 1) gTape[1].words[1] = versions[rng() % 5];
        const uint32_t modes[] = {0x7fff, 0x8000, 0xffff, 0, 1, 0x12345};
        if (rng() % 3 == 0 && !gTape.empty() && !gTape.back().words.empty()) gTape.back().words[0] = modes[rng() % 6];
        if (rng() % 6 == 0) gTape.resize(gTape.size() > 0 ? rng() % gTape.size() : 0); // a short tape
    }
    into.persist->Read(Reader());
    drawfx::Note("read to", uint32_t(gReader.next));
}

const uint32_t kIids[] = {0,          1,          cGeometryBuilder::kIidSerializable,       cGeometryBuilder::kIidBehavior,
                          0xfb859324, 0xbbb79c90, cIOptimizedGeometryBuilder::kIid,         cICompactorBuilder::kIid,
                          0x4d87df09, 0x12345678};
constexpr unsigned kIidCount = sizeof(kIids) / sizeof(kIids[0]);

const int32_t kModes[] = {-1, 0, 1, 2, 3, 0x7fff, 0x8000, 0x18001, int32_t(0x80000000u), 0xffff};

void Operate(const Builder &b, const Builder &other, unsigned op, std::mt19937 &rng)
{
    switch (op) {
    case 0: { // QueryInterface through either face, a null out in some
        const uint32_t iid = kIids[rng() % kIidCount];
        void *out = nullptr;
        void **const where = rng() % 8 ? &out : nullptr;
        const bool r = rng() % 2 ? b.base->QueryInterface(iid, where) : b.persist->QueryInterface(iid, where);
        drawfx::Note("query", {iid, uint8_t(r), drawfx::Norm(P(out))});
        if (!out || iid == 0xfb859324) break;
        if (iid == cIOptimizedGeometryBuilder::kIid)
            drawfx::Note("query release",
                         static_cast<cIGeometryBuilder *>(static_cast<cIOptimizedGeometryBuilder *>(out))->Release());
        else if (iid == cICompactorBuilder::kIid)
            drawfx::Note("query release",
                         static_cast<cIGeometryBuilder *>(static_cast<cICompactorBuilder *>(out))->Release());
        else
            drawfx::Note("query release", static_cast<cIGZUnknown *>(out)->Release());
        break;
    }
    case 1:
        drawfx::Note("addref", b.persist->AddRef());
        drawfx::Note("release", b.base->Release());
        break;
    case 2: {
        cPersistTypeInfo info = b.persist->GetTypeInfo();
        sgfx::NoteTypeInfo("type info", &info);
        if (info.mName) info.mName->Release();
        break;
    }
    case 3:
        ClearTape();
        b.persist->Write(Writer());
        break;
    case 4: WriteRead(rng() % 2 ? other : b, b, rng); break;
    case 5: sgfx::NoteText("name", b.base->GetName()); break;
    case 6: {
        const unsigned k = rng() % 3;
        nGZEvent::cIAbstractBehaviorType *const listener =
            k < 2 ? reinterpret_cast<nGZEvent::cIAbstractBehaviorType *>(&w.extra[k]) : nullptr;
        drawfx::Note("set listener", drawfx::Norm(P(b.base->SetListener(listener))));
        break;
    }
    case 7: {
        cIGZUnknown *const listener = reinterpret_cast<cIGZUnknown *>(&w.listener[rng() % 2]);
        if (rng() % 2)
            b.base->Connect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        else
            b.base->Disconnect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        break;
    }
    case 8:
        if (rng() % 2)
            b.base->NotifyListeners(kEvents[rng() % 4], rng(), nullptr);
        else
            drawfx::Note("asked", uint8_t(b.base->AskListeners(kEvents[rng() % 4], rng(), nullptr)));
        break;
    case 9:
        b.base->OnEvent(rng() % 2 ? kConnectionChanged : 0x1234, rng(), nullptr, AsPtr(rng()));
        drawfx::Note("active", {b.base->IsActive(), b.base->GetEventCount()});
        break;
    case 10: drawfx::Note("on query", uint8_t(b.base->OnQuery(kEvents[rng() % 4], rng(), nullptr))); break;
    case 11: {
        const nGZEvent::cEventAttribute a = b.base->GetEventAttribute(kEvents[rng() % 4]);
        drawfx::Note("event attribute", {a.mId, drawfx::Norm(P(a.mName)), a.mCount, a.mTypeId, a.mKind, a.mDataSize});
        nGZEvent::cAttributeIDRange ids = b.base->GetEventIds();
        unsigned steps = 0;
        while (steps < 20 && !ids.mCurrent->IsEqual(ids.mEnd)) {
            drawfx::Note("event id", ids.mCurrent->Get());
            ids.mCurrent->Next();
            ++steps;
        }
        drawfx::Note("event ids", {steps, ids.mCurrent->Release(), ids.mBegin->Release(), ids.mEnd->Release()});
        break;
    }
    case 12:
    case 13: Optimized(b)->SetMode(kModes[rng() % 10]); break;
    default: drawfx::Note("mode", uint32_t(Optimized(b)->GetMode())); break; // 14, 15
    }
}

void RunSlots(difftest::Context &ctx)
{
    sgfx::RegistryScope registry(kBuilderRegistry);
    MissingRecordScope missing;
    sgfx::CheckSides(ctx, "optimized slots", 64, BuildWorld, [&](bool original, std::mt19937 &rng) {
        SideScope side(ctx, original);
        const Builder b = Make(kOptimized);
        const Builder other = Make(rng() % 2 ? kOptimized : kCompactor);
        if (other.kind == &kOptimized && rng() % 2) Optimized(other)->SetMode(kModes[rng() % 10]);
        NoteAllWords(b);
        for (int k = 0; k < 48; ++k) {
            const unsigned op = rng() % 16;
            drawfx::Note("op", op);
            char step[32];
            std::snprintf(step, sizeof(step), "step %d, op %u", k, op);
            sgfx::MarkStep(ctx, step);
            Operate(b, other, op, rng);
            if (k % 8 == 7) NoteAllWords(b);
        }
        NoteAllWords(b);
        ClearTape();
        b.persist->Write(Writer());
        b.base->SetListener(nullptr);
        Drop(other);
        Drop(b);
        side.End(&NoteWorld);
    });
    w.manager.Drop();
}

// ---- ElementsDisjoint (0xa93f70) ----
using DisjointFn = bool(__stdcall *)(const std::vector<cGeometryNodeElement> *);

// A vector's three words over a raw element array (the function reads only the words it compares).
struct VectorRep {
    uint8_t *first, *last, *end;
};
constexpr uint32_t kElementSize = sizeof(cGeometryNodeElement);
static_assert(kElementSize == 0x7c, "cGeometryNodeElement is 0x7c bytes");
constexpr uint32_t kCount = 0x00, kFirst = 0x6c, kStride0 = 0x74;

void SetSpan(uint8_t *e, uint32_t count, uint32_t first, uint32_t stride)
{
    std::memcpy(e + kCount, &count, 4);
    std::memcpy(e + kFirst, &first, 4);
    std::memcpy(e + kStride0, &stride, 4);
}

uint32_t SpanWord(std::mt19937 &rng, uint32_t below)
{
    switch (rng() % 10) {
    case 0: return 0;
    case 1: return 0x40000000u + rng() % 4;
    case 2: return 0x80000000u - rng() % 3;
    case 3: return 0xffffffffu - rng() % 3;
    default: return rng() % below;
    }
}

void RunDisjoint(difftest::Context &ctx)
{
    sgfx::CheckSides(ctx, "elements disjoint", 32, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const DisjointFn fn = original ? ctx.Original<DisjointFn>(0xa93f70) : &cOptimizedGeometryBuilder::ElementsDisjoint;
        std::vector<uint8_t> raw(8 * kElementSize);
        for (int k = 0; k < 96; ++k) {
            std::fill(raw.begin(), raw.end(), uint8_t(0xa5)); // words the function must not read
            const uint32_t n = rng() % 6;
            for (uint32_t i = 0; i < n; ++i) {
                uint8_t *e = raw.data() + i * kElementSize;
                SetSpan(e, rng() % 5 == 0 ? 0 : 1 + rng() % 6, rng() % 12, 4 * (1 + rng() % 4));
                if (rng() % 8 == 0) SetSpan(e, SpanWord(rng, 6), SpanWord(rng, 12), SpanWord(rng, 24));
            }
            if (n >= 2 && rng() % 2) { // planted edges: B starts at A's last byte, one past it, one before it
                uint8_t *a = raw.data() + (rng() % n) * kElementSize;
                uint8_t *b = raw.data() + (rng() % n) * kElementSize;
                if (a != b) {
                    const uint32_t stride = 4 * (1 + rng() % 3), count = 1 + rng() % 4, first = rng() % 6;
                    SetSpan(a, count, first, stride);
                    const uint32_t lastA = (first + count) * stride - 1;
                    const int32_t shift = int32_t(rng() % 3) - 1;
                    // B's start in bytes, as first * stride with stride 1
                    SetSpan(b, 1 + rng() % 4, lastA + shift, 1);
                    if (rng() % 2) { // or B before A, its last byte at A's start (+-1)
                        const uint32_t bCount = 1 + rng() % 3;
                        const uint32_t startA = first * stride;
                        SetSpan(b, bCount, startA + 1 + shift - bCount + 64, 1);
                        SetSpan(a, count, first + 64 / stride, stride);
                        if (64 % stride) SetSpan(a, count, first, stride), SetSpan(b, bCount, startA + 1 + shift - bCount + 0, 1);
                    }
                }
            }
            VectorRep rep{raw.data(), raw.data() + n * kElementSize, raw.data() + raw.size()};
            const bool r = fn(reinterpret_cast<const std::vector<cGeometryNodeElement> *>(&rep));
            drawfx::Note("disjoint", {n, uint8_t(r)});
        }
    });
}

// ---- OptimizeElement (0xa93fe0), the optimisers stood in ----
using OptimizeFn = void(__stdcall *)(int32_t, cGeometryNodeElement *, uint16_t *, int32_t, uint8_t *, uint8_t *);

uint16_t *gIndexBase;
uint32_t gVertexCount;
bool gAnswer;
std::vector<int32_t> gTable;

uint32_t IndexOffset(const uint16_t *p) { return p ? uint32_t(p - gIndexBase) : 0xffffffffu; }

void __cdecl StandTriangles(int32_t triangles, uint16_t *indices)
{
    drawfx::Note("optimise triangles", {uint32_t(triangles), IndexOffset(indices)});
    for (int32_t t = 0; t < triangles / 2; ++t) // the triangles reversed in place
        for (int32_t k = 0; k < 3; ++k) std::swap(indices[3 * t + k], indices[3 * (triangles - 1 - t) + k]);
}

bool __cdecl StandVertices(int32_t triangles, uint16_t *indices, std::vector<int32_t> *table, int32_t *outTriangles,
                           uint32_t *outVertices)
{
    drawfx::Note("optimise vertices", {uint32_t(triangles), IndexOffset(indices), table ? uint32_t(table->size()) : 0xffffffffu});
    if (triangles > 0) std::swap(indices[0], indices[3 * triangles - 1]);
    if (table) table->assign(gTable.begin(), gTable.end());
    *outTriangles = triangles;
    *outVertices = gVertexCount;
    return gAnswer;
}

void RunOptimize(difftest::Context &ctx)
{
    shape::StandIn triangles{0xc62a60, &OptimizeTriangleOrder, &StandTriangles};
    shape::StandIn vertices{0xc62a80, &OptimizeTriangleList, &StandVertices};
    sgfx::CheckSides(ctx, "optimize element", 48, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const OptimizeFn fn = original ? ctx.Original<OptimizeFn>(0xa93fe0) : &cOptimizedGeometryBuilder::OptimizeElement;
        difftest::AllocationCounter counter;
        alignas(8) uint8_t element[kElementSize];
        std::vector<uint16_t> indices(64);
        std::vector<uint8_t> stream0(2048), stream1(2048);
        for (int k = 0; k < 24; ++k) {
            std::memset(element, 0xa5, sizeof element);
            const uint32_t nv = 1 + rng() % 10, first = rng() % 5;
            const uint32_t strides0[] = {4, 12, 16, 20, 28};
            const uint32_t strides1[] = {0, 4, 8, 12};
            const uint32_t stride0 = strides0[rng() % 5], stride1 = strides1[rng() % 4];
            const uint32_t kinds[] = {3, 3, 3, 1, 0, 2};
            const uint32_t kind = kinds[rng() % 6];
            std::memcpy(element + 0x00, &nv, 4);
            std::memcpy(element + 0x4c, &kind, 4);
            std::memcpy(element + 0x6c, &first, 4);
            std::memcpy(element + 0x74, &stride0, 4);
            std::memcpy(element + 0x78, &stride1, 4);
            for (uint8_t &x : stream0) x = uint8_t(rng());
            for (uint8_t &x : stream1) x = uint8_t(rng());
            const int32_t count = rng() % 5 == 0 ? int32_t(rng() % 3) : int32_t(3 * (1 + rng() % 5) + (rng() % 4 == 0));
            for (uint16_t &x : indices) x = uint16_t(rng() % nv);
            gIndexBase = indices.data();
            gVertexCount = nv;
            gAnswer = rng() % 4 != 0;
            {
                difftest::NotCounted quiet;
                const uint32_t length = rng() % 4 == 0 ? rng() % (nv + 1) : nv;
                gTable.resize(length);
                for (uint32_t i = 0; i < length; ++i) gTable[i] = int32_t(rng() % 3 ? (i * 7 + 3) % nv : rng() % nv);
            }
            const int32_t modes[] = {-1, 0, 1, 2, 3, 2};
            const int32_t mode = modes[rng() % 6];
            uint16_t *const list = rng() % 8 == 0 ? nullptr : indices.data() + rng() % 4;
            uint8_t *const second = rng() % 3 == 0 ? nullptr : stream1.data();
            drawfx::Note("case", {uint32_t(mode), kind, nv, first, stride0, stride1, uint32_t(count),
                                  uint8_t(list != nullptr), uint8_t(second != nullptr), uint32_t(gTable.size()),
                                  uint8_t(gAnswer)});
            fn(mode, reinterpret_cast<cGeometryNodeElement *>(element), list, count, stream0.data(), second);
            drawfx::Call c;
            c.note = "after";
            for (uint16_t x : indices) c.words.push_back(x);
            const uint32_t span0 = (first + nv) * stride0 + 8, span1 = (first + nv) * stride1 + 8;
            for (uint32_t i = 0; i < span0; i += 4) c.words.push_back(*reinterpret_cast<const uint32_t *>(&stream0[i]));
            for (uint32_t i = 0; i < span1; i += 4) c.words.push_back(*reinterpret_cast<const uint32_t *>(&stream1[i]));
            for (uint32_t i = 0; i < kElementSize; i += 4) c.words.push_back(*reinterpret_cast<const uint32_t *>(element + i));
            drawfx::gLog.push_back(std::move(c));
        }
        drawfx::Note("blocks left", uint32_t(counter.Blocks()));
    });
}

// ---- the optimisers (0xc62a80 with 0xc62b10, and 0xc62a60) called directly ----
using ListFn = bool(__cdecl *)(int32_t, uint16_t *, std::vector<int32_t> *, int32_t *, uint32_t *);
using OrderFn = void(__cdecl *)(int32_t, uint16_t *);

void RunVertexCache(difftest::Context &ctx)
{
    sgfx::CheckSides(ctx, "vertex cache", 64, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const ListFn list = original ? ctx.Original<ListFn>(0xc62a80) : &OptimizeTriangleList;
        const OrderFn order = original ? ctx.Original<OrderFn>(0xc62a60) : &OptimizeTriangleOrder;
        difftest::AllocationCounter counter;
        std::vector<uint16_t> indices;
        std::vector<int32_t> table;
        {
            difftest::NotCounted quiet;
            indices.resize(3 * 50001 + 8);
            table.reserve(50001); // resized within its capacity: no block crosses between the image's heap and ours
            drawfx::AddRange(indices.data(), indices.size() * 2, 0x6a000000);
            drawfx::AddRange(table.data(), 50001 * 4, 0x6b000000);
        }
        for (int k = 0; k < 20; ++k) {
            // Triangles: the edges 3 / 4 and 50000 / 50001 planted, else small.
            const int32_t edges[] = {0, 1, 3, 4, 50000, 50001, -1};
            const int32_t triangles = rng() % 4 == 0 ? edges[rng() % 7] : int32_t(4 + rng() % 30);
            const bool withTable = rng() % 3 != 0;
            gGraphics.facesMode = rng() % 6 == 0 ? 2 : rng() % 3 == 0 ? 1 : 0;
            gGraphics.verticesMode = rng() % 6 == 0 ? 1 : 0;
            gGraphics.rng.seed(rng());
            // The span: small, or the edges 50000 / 50001. The lowest index above 0 only where no inverse is read (no
            // table, or a D3DX call failing): with a table the inverse is indexed by the unrebased indices (the one
            // caller passes lists rebased to 0).
            const uint32_t spans[] = {1, 2, 50000, 50001, 49999};
            const uint32_t span = rng() % 4 == 0 ? spans[rng() % 5] : 1 + rng() % 40;
            const bool inverse = withTable && gGraphics.facesMode != 2 && gGraphics.verticesMode != 1;
            const uint32_t lowest = !inverse && rng() % 2 ? rng() % 9000 : 0;
            const uint32_t n = triangles > 0 && triangles <= 50001 ? uint32_t(triangles) * 3 : 0;
            std::fill(indices.begin(), indices.end(), uint16_t(0x5a5a));
            for (uint32_t i = 0; i < n; ++i) indices[i] = uint16_t(lowest + rng() % span);
            if (n >= 2) { // both ends of the span present
                const uint32_t at = rng() % n;
                indices[at] = uint16_t(lowest);
                indices[(at + 1 + rng() % (n - 1)) % n] = uint16_t(lowest + span - 1);
            }
            {
                difftest::NotCounted quiet;
                table.resize(rng() % 40);
                for (int32_t &x : table) x = int32_t(0x7ab00000 + rng() % 256);
            }
            int32_t outTriangles = int32_t(0xa5a5a5a5);
            uint32_t outVertices = 0xa5a5a5a5;
            const bool byOrder = rng() % 4 == 0;
            uint32_t lo = 0xffff, hi = 0;
            for (uint32_t i = 0; i < n; ++i) lo = std::min<uint32_t>(lo, indices[i]), hi = std::max<uint32_t>(hi, indices[i]);
            drawfx::Note("case", {uint32_t(triangles), span, lowest, uint8_t(withTable), gGraphics.facesMode,
                                  gGraphics.verticesMode, uint8_t(byOrder), lo, hi});
            if (byOrder) {
                order(triangles, indices.data());
            } else {
                const bool r = list(triangles, indices.data(), withTable ? &table : nullptr, &outTriangles, &outVertices);
                drawfx::Note("answer", {uint8_t(r), uint32_t(outTriangles), outVertices});
            }
            NoteList("indices", indices.data(), n + 4);
            NoteTable("table", table.data(), uint32_t(table.size()));
        }
        {
            difftest::NotCounted quiet;
            std::vector<uint16_t>().swap(indices);
            std::vector<int32_t>().swap(table);
        }
        drawfx::Note("blocks left", uint32_t(counter.Blocks()));
    });
}

// ---- Build (0xa941c0) over synthetic geometry ----
const char *const kNames[] = {"body", "BODY", "hair_lod0", "", "tops", "x"};
constexpr unsigned kNameCount = sizeof(kNames) / sizeof(kNames[0]);

// Known identities (IsKnownVertexElement), the second-stream ones among them, and unknown ones.
const uint32_t kKnown[] = {0x114113c3, 0x114113cd, 0x3b83078b, 0x3bd70105, 0x5cf2cfe1, 0xdcf2cfdc, 0x69d92b93,
                           0x89d92ba0, 0xbb8307ab, 0xdb830795, 0xcb6f3a6a, 0xcb7206a1, 0xeb720693, 0xfbd70111};
const uint32_t kUnknown[] = {0x12345678, 0x5c4afc5c, 0x5b830782};

void MakeGeometry(cIGeometryDataContainer *f, std::mt19937 &rng)
{
    const uint32_t links = rng() % 10 == 0 ? 0 : 1 + rng() % 3;
    std::vector<uint32_t> sizes;
    for (uint32_t l = 0; l < links; ++l) {
        f->AddLinkage();
        const uint32_t nv = 1 + rng() % 10;
        sizes.push_back(nv);
        f->SetLinkageReferencedSize(l, nv);
        // The position first: block 2, or (the format then dropped) 0, 1, 3 or 4.
        const uint32_t blocks[] = {2, 2, 2, 2, 2, 0, 1, 3, 4};
        AddElement(f, l, kPosition, 0, blocks[rng() % 9], nv, rng);
        const uint32_t more = rng() % 6;
        for (uint32_t k = 0; k < more; ++k) {
            const bool known = rng() % 4 != 0;
            const uint32_t identity = known ? kKnown[rng() % 14] : kUnknown[rng() % 3];
            const uint32_t block = rng() % 12 == 0 ? 5 : rng() % 5;
            AddElement(f, l, identity, rng() % 3 == 0 ? 1 + rng() % 2 : 0, block, nv, rng);
        }
        if (rng() % 5 == 0) AddElement(f, l, kPosition, 1, 2, nv, rng); // a second position, another repetition
        for (uint32_t which = 0; which < 3; ++which) {
            if (rng() % 3) continue;
            std::vector<uint16_t> list(nv);
            for (uint16_t &x : list) x = uint16_t(rng() % nv);
            f->SetLinkageAliases(l, which, list.data(), nv);
        }
    }
    if (!links) return;
    const uint32_t groups = rng() % 8 == 0 ? 0 : 1 + rng() % 6;
    for (uint32_t g = 0; g < groups; ++g) {
        const uint32_t prims[] = {2, 2, 2, 0, 0, 1, 3};
        const uint32_t prim = prims[rng() % 7];
        const uint32_t link = rng() % links;
        const int32_t word10 = rng() % 4 ? -1 : int32_t(rng() % 3);
        f->AddGroup(prim, kNames[rng() % kNameCount], link, word10);
        if (rng() % 7 == 0) continue; // no indices
        const uint32_t nv = sizes[link];
        const uint32_t count = rng() % 4 == 0 ? 1 + rng() % 14 : (prim == 0 ? 2 : 3) * (1 + rng() % 5);
        std::vector<uint16_t> list(count);
        // Indices in part of the range (so groups of a linkage overlap or not, and runs start past 0).
        const uint32_t low = rng() % nv, span = 1 + rng() % (nv - low);
        for (uint16_t &x : list) x = uint16_t(low + rng() % span);
        f->SetGroupVertexIndices(g, list.data(), count);
    }
}

void RunBuild(difftest::Context &ctx)
{
    sgfx::RegistryScope registry(kBuilderRegistry);
    sgfx::CheckSides(ctx, "optimized build", 160, BuildWorld, [&](bool original, std::mt19937 &rng) {
        SideScope side(ctx, original);
        cIGeometryDataContainer *f = NewBox();
        MakeGeometry(f, rng);
        Dump(f);
        const Builder b = Make(kOptimized);
        const int32_t modes[] = {2, 2, 1, 0, -1, 3, 2};
        if (rng() % 3 == 0) Optimized(b)->SetMode(modes[rng() % 7]);
        NoteAllWords(b);
        const unsigned builds = 1 + (rng() % 4 == 0);
        for (unsigned k = 0; k < builds; ++k) {
            sgfx::MarkStep(ctx, k ? "second build" : "build");
            b.base->Build(f);
            Dump(f);
        }
        if (rng() % 6 == 0) {
            sgfx::MarkStep(ctx, "null build");
            b.base->Build(nullptr);
        }
        if (rng() % 6 == 0) { // a container without groups, or with nothing at all
            cIGeometryDataContainer *empty = NewBox();
            if (rng() % 2) {
                empty->AddLinkage();
                empty->SetLinkageReferencedSize(0, 3);
            }
            sgfx::MarkStep(ctx, "empty build");
            b.base->Build(empty);
            Dump(empty);
        }
        NoteAllWords(b);
        Drop(b);
        side.End(&NoteWorld);
    });
    w.manager.Drop();
}

} // namespace

DIFF_TEST(sg_optimized_geometry_builder_slots, 0xa93ee0) { RunSlots(ctx); }

DIFF_TEST(sg_optimized_geometry_builder_disjoint, 0xa93f70) { RunDisjoint(ctx); }

DIFF_TEST(sg_optimized_geometry_builder_optimize, 0xa93fe0) { RunOptimize(ctx); }

DIFF_TEST(sg_optimized_geometry_builder_build, 0xa941c0) { RunBuild(ctx); }

DIFF_TEST(sg_optimized_geometry_builder_vertex_cache, 0xc62a80) { RunVertexCache(ctx); }
