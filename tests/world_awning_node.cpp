// nTSSG::cAwningGeometryNode with its part and piece against the original (lane 261207c, world-lot WL-B1c): the node's
// life and its rebuild chain. Built on mgfx and lotfx::node's fakes; the node is 0x160 bytes with its virtual base at
// +0x15c, so the roles, words, contents and allocation record are its own.
//
// The maps are filled by the test as filing (0x330850, tested below) leaves them: a part per name, its
// pieces by tile, the names and the sources by tile.
//
// Narrowed: a dirty part always has a piece (a precondition: the game would read the map's head node as one), and the
// vertex element's index byte padding is zeroed (lotfx::nodetests::PlainElement). A clean
// part is as UpdatePart left it: totals matching its pieces and a format set.

#include "difftest.h"
#include "lotfx_node_tests.h"

#include "sg/cAwningGeometryNode.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace {
namespace awning {

using namespace nGZSceneGraph;
namespace nodefx = lotfx::node;
namespace tests = lotfx::nodetests;
using drawfx::Ptr;
using Node = nTSSG::cAwningGeometryNode;
using Part = Node::cAwningGeomPart;
using Piece = Node::cAwningPiece;
using A = nTSSG::cAwningGeometryNodeAdapters;

constexpr uint32_t kSize = Node::kSize;
constexpr uint32_t kFaces[] = {0x00, 0x04, 0x0c, 0x18, 0x44, 0x15c};
constexpr const char *kPartNames[] = {"awning_a", "AWNING_B", "awning_c_name_long_enough_to_leave_a_small_string_buffer"};

inline void *__cdecl CreateOurs() { return Node::Create(); }
const nodefx::Kind kAwning{{"cAwningGeometryNode@nTSSG@@", "cBaseGeometryNode@nTSSG@@", "cGeometryNode@nGZSceneGraph@@",
                            "cIAwningGeometryNode@nTSSG@@", "cISGResource@nGZSceneGraph@@"},
                           {"cAwningGeomPart@cAwningGeometryNode@nTSSG@@", "cRZUnknown@@"},
                           0x331fd0,
                           &CreateOurs,
                           0,
                           0,
                           nullptr,
                           nullptr,
                           &nodefx::RawSource,
                           nullptr,
                           nullptr};

// AddGroup's bounds: which part's box.
inline uint32_t PartOfBox(const void *box)
{
    uint32_t i = 0;
    for (const auto &entry : reinterpret_cast<const Node *>(nodefx::gWorld.base)->mParts) {
        if (&entry.second.mBox == box) return i;
        ++i;
    }
    return 0xdddd;
}

struct Scope {
    mgfx::Scope base;
    Scope()
    {
        nodefx::gKind = &kAwning;
        mgfx::gGroupIndex = &PartOfBox;
    }
    ~Scope()
    {
        mgfx::gGroupIndex = nullptr;
        mgfx::w.manager.Drop();
        nodefx::Attach(nullptr);
    }
};

// ---- the node's vtable words, allocations and state ----
inline void Roles(const uint8_t *node, uint32_t *out)
{
    for (unsigned k = 0; k < 6; ++k)
        out[k] = nodefx::Role(*reinterpret_cast<const uint32_t *>(node + kFaces[k]), kAwning.names, 5);
}

// Connect / Disconnect: the target by its offset from the node, and the node's roles then.
inline uint32_t Connect(drawfx::Fake &self, const uint32_t *a)
{
    self.value[0] = a[1];
    if (const uint8_t *const node = nodefx::gWorld.base) {
        difftest::NotCounted bookkeeping;
        drawfx::Note("connection at", a[1] - drawfx::P(node));
        uint32_t roles[6];
        Roles(node, roles);
        mgfx::EmitChunks("roles at connection", std::vector<uint32_t>(roles, roles + 6));
    }
    return 0;
}

inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    nodefx::Build(seed, cells);
    mgfx::w.graphics.On(8, &Connect);
    mgfx::w.graphics.On(9, &Connect);
}

// The allocations from the factory or constructor on: each block's size and the node's roles then.
struct Recorder {
    static constexpr int kMax = 24;
    static inline uint32_t sBlocks[kMax][7];
    static inline int sCount = 0;
    static inline DWORD sThread = 0;
    static inline uint8_t *sNode = nullptr;
    static void *__cdecl Take(size_t size)
    {
        void *const block = std::malloc(size ? size : 1);
        if (GetCurrentThreadId() != sThread) return block;
        if (!sNode && size == kSize) {
            std::memset(block, 0, size);
            sNode = static_cast<uint8_t *>(block);
        }
        if (sCount < kMax) {
            sBlocks[sCount][0] = uint32_t(size);
            if (sNode) Roles(sNode, &sBlocks[sCount][1]);
            else std::memset(&sBlocks[sCount][1], 0, 6 * 4);
        }
        ++sCount;
        return block;
    }
    shape::CodePatch image{0x824632u, reinterpret_cast<const void *>(&Take)};
    shape::CodePatch ours{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                          reinterpret_cast<const void *>(&Take)};
    explicit Recorder(uint8_t *node)
    {
        sCount = 0;
        sNode = node;
        sThread = GetCurrentThreadId();
    }
    ~Recorder() { sThread = 0; }
    static void Note()
    {
        difftest::NotCounted bookkeeping;
        std::vector<uint32_t> words{uint32_t(sCount)};
        for (int i = 0; i < sCount && i < kMax; ++i) words.insert(words.end(), sBlocks[i], sBlocks[i] + 7);
        mgfx::EmitChunks("allocations", words);
    }
};

// Each word by kind (mgfx::NoteWords' letters): the +0 vtable, the cBaseGeometryNode part as mgfx's, the word, the
// three maps (head set, size), the reference, the vtordisp and the virtual base's vtable.
inline void NoteWords(const char *label, const uint8_t *node)
{
    difftest::NotCounted bookkeeping;
    static const std::string kinds = "x" + std::string(mgfx::kWordKinds, 0x134 / 4) + "u" "vuvuvu" "a" "ux";
    std::vector<uint32_t> words;
    const uint32_t *word = reinterpret_cast<const uint32_t *>(node);
    for (unsigned k = 0; k < kSize / 4; ++k) {
        switch (kinds[k]) {
        case 'u': words.push_back(word[k]); break;
        case 'a': words.push_back(Ptr(word[k])); break;
        case 'h': words.push_back(word[k] & 0xffff); break;
        case 'v': words.push_back(word[k] != 0); break;
        default: break;
        }
    }
    const int32_t *vbtable = *reinterpret_cast<const int32_t *const *>(node + 0x34);
    words.insert(words.end(), {uint32_t(vbtable[0]), uint32_t(vbtable[1])});
    uint32_t roles[6];
    Roles(node, roles);
    words.insert(words.end(), roles, roles + 6);
    mgfx::EmitChunks(label, words);
}

inline void Tile(std::vector<uint32_t> &words, const nTSSG::AwningCell &t)
{
    words.insert(words.end(), {uint32_t(t.x), uint32_t(t.y), uint32_t(t.level)});
}

// Set while filing: a part the game makes there has unset totals.
inline bool gDirtyTotalsUnset = false;

inline void PartWords(std::vector<uint32_t> &words, const Part &part)
{
    const bool unset = gDirtyTotalsUnset && part.mDirty;
    words.push_back(nodefx::Role(*reinterpret_cast<const uint32_t *>(&part), kAwning.partNames, 2));
    words.push_back(*(reinterpret_cast<const uint32_t *>(&part) + 1));
    mgfx::Bits(words, &part.mBox, sizeof part.mBox);
    words.push_back(Ptr(part.mFormat.mPtr));
    words.insert(words.end(), {unset ? 0u : part.mVertexCount, unset ? 0u : part.mIndexCount, uint32_t(part.mDirty), uint32_t(part.mPieces.size())});
    for (const auto &entry : part.mPieces) {
        Tile(words, entry.first);
        words.push_back(*(reinterpret_cast<const uint32_t *>(entry.second.mPtr) + 1)); // its count
        Tile(words, entry.second.mPtr->mTile);
    }
}

inline void NoteContents(const char *label, const uint8_t *base)
{
    difftest::NotCounted bookkeeping;
    const Node *const node = reinterpret_cast<const Node *>(base);
    std::vector<uint32_t> words{uint32_t(node->mParts.size())};
    for (const auto &entry : node->mParts) {
        sgfx::NoteText("part", entry.first.c_str());
        PartWords(words, entry.second);
    }
    words.push_back(uint32_t(node->mNames.size()));
    for (const auto &entry : node->mNames) {
        sgfx::NoteText("name", entry.second.c_str());
        Tile(words, entry.first);
    }
    words.push_back(uint32_t(node->mTileSources.size()));
    for (const auto &entry : node->mTileSources) {
        Tile(words, entry.first);
        words.insert(words.end(), {uint32_t(entry.second.mId), uint32_t(entry.second.mValue)});
    }
    mgfx::EmitChunks(label, words);
}

// ---- contents ----
inline float Coordinate(std::mt19937 &rng) { return float(int(rng() % 2001) - 1000) / 8.0f; }

inline Piece *MakePiece(std::mt19937 &rng)
{
    Piece *const piece = new Piece;
    for (unsigned n = rng() % 5; n > 0; --n) {
        for (float &v : piece->mBuffers.mPositions.emplace_back().v) v = Coordinate(rng);
        for (float &v : piece->mBuffers.mNormals.emplace_back().v) v = Coordinate(rng);
    }
    for (unsigned bit = 0; bit < 3; ++bit)
        if (rng() % 2) piece->mBuffers.mFlags.set(bit);
    for (unsigned n = rng() % 7; n > 0; --n) piece->mIndices.push_back(uint16_t(rng()));
    float *const box = &piece->mBox.min.x;
    for (int k = 0; k < 6; ++k) box[k] = Coordinate(rng);
    piece->mTile = {int(rng() % 4), int(rng() % 4), int(rng() % 2)};
    return piece;
}

inline void AddPieces(Part &part, unsigned count, std::mt19937 &rng)
{
    for (unsigned k = 0; k < count; ++k) {
        const nGZSceneGraph::cGeometryNodeRef<Piece> ref(MakePiece(rng));
        part.mPieces.emplace(ref.mPtr->mTile, ref);
    }
}

// Dirty parts (always with a piece) carry stale totals and format. A clean part has been updated: its totals are its
// pieces' and it has a format (the fill passes size the buffers from them and call through the format).
inline void FillPart(Part &part, std::mt19937 &rng)
{
    AddPieces(part, rng() % 4, rng);
    part.mDirty = !part.mPieces.empty() && rng() % 4 != 0;
    part.mVertexCount = rng() % 9;
    part.mIndexCount = rng() % 13;
    if (!part.mDirty) {
        part.mVertexCount = 0;
        part.mIndexCount = 0;
        for (const auto &entry : part.mPieces) {
            part.mVertexCount += uint32_t(entry.second.mPtr->mBuffers.mPositions.size());
            part.mIndexCount += uint32_t(entry.second.mPtr->mIndices.size());
        }
    }
    float *const box = &part.mBox.min.x;
    for (int k = 0; k < 6; ++k) box[k] = Coordinate(rng);
    if (!part.mDirty || rng() % 2) part.mFormat = nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat>(
        reinterpret_cast<nGZGraphic4::cIVertexFormat *>(&mgfx::w.formats[rng() % mgfx::kFormats]));
}

// 0-3 parts, their names and sources by tile, sometimes the counted reference.
inline unsigned Fill(uint8_t *base, std::mt19937 &rng)
{
    Node *const node = reinterpret_cast<Node *>(base);
    const unsigned parts = rng() % 4;
    for (unsigned i = 0; i < parts; ++i) {
        FillPart(node->mParts[kPartNames[i]], rng);
        const nTSSG::AwningCell tile{int(rng() % 4), int(rng() % 4), int(rng() % 2)};
        node->mNames.emplace(tile, kPartNames[i]);
        node->mTileSources.emplace(tile, nTSSG::AwningTileSource{int(rng() % 9), int(rng() % 9)});
    }
    if (!node->mUnidentified154.mPtr && rng() % 2)
        node->mUnidentified154 = nGZSceneGraph::cGeometryNodeRef<cIGZUnknown>(
            reinterpret_cast<cIGZUnknown *>(&mgfx::w.formats[0]));
    return parts;
}

// A node from either factory, counted once by the test.
inline uint8_t *Make(difftest::Context &ctx, bool original)
{
    using Factory = void *(__cdecl *)();
    uint8_t *const base = static_cast<uint8_t *>(original ? ctx.Original<Factory>(0x331fd0)() : A::Create());
    drawfx::AddRange(base, kSize, sgfx::kNodeTag);
    nodefx::Attach(base);
    drawfx::Note("count", {nodefx::CountOf(base), nodefx::FaceAt(base, 0)->AddRef()});
    return base;
}

inline cIGZUnknown *Face(uint8_t *base, unsigned via) { return reinterpret_cast<cIGZUnknown *>(base + kFaces[via % 6]); }

using ConstructFn = Node *(__fastcall *)(Node *, void *, uint32_t);
using DestructFn = void(__fastcall *)(Node *, void *);
using DeletingFn = Node *(__fastcall *)(Node *, void *, uint32_t);

} // namespace awning
} // namespace

// The factory (mode 0) or the constructor on a test buffer, contents filed, then the destructor (mode 1) or the deleting
// destructor with flags; every delete, the fakes' counts and what the node's life leaves allocated.
DIFF_TEST(Awning_NodeConstruct, 0x32fc60)
{
    using namespace awning;
    Scope scope;
    unsigned modes[3] = {}, freed = 0, kept = 0, filled = 0;
    sgfx::CheckSides(ctx, "construct", 192, &Build, [&](bool original, std::mt19937 &rng) {
        const unsigned mode = rng() % 3;
        drawfx::Note("mode", mode);
        if (!original) ++modes[mode];
        uint8_t *base = nullptr;
        if (mode != 0) {
            base = static_cast<uint8_t *>(std::malloc(kSize));
            std::memset(base, 0, kSize);
        }
        drawfx::gLog.reserve(drawfx::gLog.size() + 1024);
        bool keep = true;
        {
            difftest::AllocationCounter counter;
            if (mode == 0) {
                Recorder recorder(nullptr);
                base = static_cast<uint8_t *>(original ? ctx.Original<void *(__cdecl *)()>(0x331fd0)() : A::Create());
            } else {
                const ConstructFn construct = original ? ctx.Original<ConstructFn>(0x32fc60) : &A::Construct;
                Node *r;
                {
                    Recorder recorder(base);
                    r = construct(reinterpret_cast<Node *>(base), nullptr, 1);
                }
                drawfx::Note("constructed", drawfx::P(r) - drawfx::P(base));
            }
            Recorder::Note();
            drawfx::AddRange(base, kSize, sgfx::kNodeTag);
            nodefx::Attach(base);
            drawfx::Note("count", nodefx::CountOf(base));
            NoteWords("built", base);
            NoteContents("built", base);
            if (Fill(base, rng) && !original) ++filled;
            NoteContents("filled", base);

            drawfx::gLog.reserve(drawfx::gLog.size() + 256);
            shape::DeleteRecorder deletes;
            if (mode == 1) {
                const DestructFn destruct = original ? ctx.Original<DestructFn>(0x330040) : &A::Destruct;
                deletes.Begin();
                destruct(reinterpret_cast<Node *>(base), nullptr);
                deletes.End();
            } else {
                uint32_t flags = tests::kFlags[rng() % 8];
                if (mode == 2) flags &= ~1u;
                else if (rng() % 4) flags |= 1u;
                drawfx::Note("flags", flags);
                const DeletingFn deleting = original ? ctx.Original<DeletingFn>(0x3302d0) : &A::DeletingDestruct;
                deletes.Begin();
                Node *const r = deleting(reinterpret_cast<Node *>(base), nullptr, flags);
                deletes.End();
                drawfx::Note("deleted", drawfx::P(r) - drawfx::P(base));
                keep = !(flags & 1);
            }
            nodefx::Attach(nullptr);
            tests::NoteDeletes(deletes, base);
            if (deletes.Overflowed()) ctx.Fail("mode %u: more than %d deletes", mode, shape::DeleteRecorder::kMax);
            if (deletes.Deleted(base) == keep) ctx.Fail("mode %u: the node %s", mode, keep ? "deleted" : "kept");
            deletes.Release();
            counter.Stop();
            const bool own = mode == 0 && keep;
            tests::NoteLeft(ctx, original, counter, "construct", own ? 1 : 0, own ? kSize : 0);
        }
        if (keep) {
            std::free(base);
            if (!original) ++kept;
        } else if (!original) {
            ++freed;
        }
        nodefx::NoteRefs("fake refs");
        sgfx::gPool.NoteCounts();
        sgfx::gResources.NoteRefs();
    });
    if (modes[0] < 40 || modes[1] < 40 || modes[2] < 40 || freed < 40 || kept < 40 || filled < 40)
        ctx.Fail("paths: modes %u %u %u, freed %u, kept %u, filled %u", modes[0], modes[1], modes[2], freed, kept, filled);
}

// Read through the persist face (the original's slot is the shared body 0x2ef8a0) or the virtual base: the class's type
// info, then cGeometryNode's stream of versions 9-12 (the older versions are SG_GeometryNode_Persist's).
DIFF_TEST(Awning_NodeRead, 0x2ef8a0)
{
    using namespace awning;
    Scope scope;
    unsigned versions[4] = {};
    sgfx::CheckSides(ctx, "read", 128, &Build, [&](bool original, std::mt19937 &rng) {
        drawfx::gLog.reserve(drawfx::gLog.size() + 4096);
        uint8_t *const base = Make(ctx, original);
        if (!original) scope.base.stands.Ours(base + 4);
        mgfx::w.container.Settle<55, 0>();
        sgfx::Reader &r = sgfx::gReader;
        r.Reset();
        r.fake.Settle<23, 1>("u");
        const uint32_t version = 9 + rng() % 4;
        if (!original) ++versions[version - 9];
        r.Version(1 + rng() % 3); // the awning node's own
        r.Version(version);
        r.Version(4); // the object-graph part
        r.Word(0);
        r.Text(rng() % 2 ? "alpha" : "");
        r.Version(rng() % 3); // the cSGResource part
        r.Text(rng() % 3 ? "awning_gmnd" : "");
        r.Word(rng() % 2);
        r.Ref(&mgfx::w.container);
        auto *const reader = reinterpret_cast<ifaces::cIGZPersistReader *>(&r.fake);
        if (rng() % 2) tests::Persist(base)->Read(reader);
        else tests::Vbase(base)->Read(reader);
        drawfx::Note("read", {r.wordAt, r.refAt, r.textAt, r.versionAt});
        r.NoteNames();
        drawfx::Note("flags", reinterpret_cast<cGeometryNode *>(base + 4)->mFlags);
    });
    for (unsigned v : versions)
        if (!v) ctx.Fail("coverage: a version never read");
}

// QueryInterface through every face and direct, the type info and Write through the persist face and direct, and the
// part's and piece's deleting destructors on test-built objects.
DIFF_TEST(Awning_NodeOps, 0x332270)
{
    using namespace awning;
    Scope scope;
    unsigned ops[7] = {}, deleted = 0, kept = 0;
    sgfx::CheckSides(ctx, "ops", 128, &Build, [&](bool original, std::mt19937 &rng) {
        drawfx::gLog.reserve(drawfx::gLog.size() + 4096);
        difftest::AllocationCounter counter;
        uint8_t *const base = Make(ctx, original);
        cGeometryNode *const geometry = reinterpret_cast<cGeometryNode *>(base + 4);
        geometry->mKey.type = 0x1000 + rng() % 0x100;
        ++mgfx::w.container.refs;
        geometry->mContainer.mPtr = reinterpret_cast<decltype(geometry->mContainer.mPtr)>(&mgfx::w.container);
        for (int step = 0; step < 20; ++step) {
            const unsigned op = rng() % 7;
            if (!original) ++ops[op];
            const unsigned via = rng() % 6;
            drawfx::Note("op", {op, via});
            switch (op) {
            case 0:
            case 1: { // QueryInterface through a face, or the hooked entry
                static constexpr uint32_t kIids[] = {nTSSG::cIAwningGeometryNode::kIid, cIGeometryNode::kIid,
                                                     cGeometryNode::kIidRender, cGeometryNode::kIidUncounted,
                                                     cISGResource::kIid, cGZPersistResource::kIid, 1, 0x12345678,
                                                     0x904d1b66, 0x904d1b68};
                const uint32_t iid = kIids[rng() % 2 ? rng() % 10 : 0];
                const bool noOut = rng() % 8 == 0;
                void *out = nullptr;
                const uint32_t before = nodefx::CountOf(base);
                bool r;
                if (op == 0) {
                    r = Face(base, via)->QueryInterface(iid, noOut ? nullptr : &out);
                } else {
                    using Fn = bool(__fastcall *)(Node *, void *, uint32_t, void **);
                    const Fn fn = original ? ctx.Original<Fn>(0x332270) : &A::QueryInterface;
                    r = fn(reinterpret_cast<Node *>(base), nullptr, iid, noOut ? nullptr : &out);
                }
                drawfx::Note("qi", {iid, uint8_t(r), Ptr(out), nodefx::CountOf(base) - before});
                if (out && nodefx::CountOf(base) != before)
                    drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                break;
            }
            case 2: // AddRef / Release through a face
                drawfx::Note("addref", Face(base, via)->AddRef());
                drawfx::Note("release", Face(base, via + 1)->Release());
                break;
            case 3: { // the type info
                cPersistTypeInfo info;
                if (via % 3 == 0) {
                    using Fn = cPersistTypeInfo *(__fastcall *)(void *, void *, cPersistTypeInfo *);
                    const Fn fn = original ? ctx.Original<Fn>(0x332eb0) : &A::GetTypeInfo;
                    drawfx::Note("type out", uint8_t(fn(nodefx::PersistFace(base), nullptr, &info) == &info));
                } else {
                    info = via % 3 == 1 ? tests::Vbase(base)->GetTypeInfo() : tests::Persist(base)->GetTypeInfo();
                }
                sgfx::NoteTypeInfo("type", &info);
                if (info.mName) info.mName->Release();
                break;
            }
            case 4: { // Write
                shape::DeleteRecorder deletes;
                mgfx::gWriteDeletes = &deletes;
                deletes.Begin();
                if (via % 3 == 0) {
                    using Fn = void(__fastcall *)(void *, void *, ifaces::cIGZPersistWriter *);
                    const Fn fn = original ? ctx.Original<Fn>(0x3330c0) : &A::Write;
                    fn(nodefx::PersistFace(base), nullptr, tests::Writer());
                } else if (via % 3 == 1) {
                    tests::Persist(base)->Write(tests::Writer());
                } else {
                    tests::Vbase(base)->Write(tests::Writer());
                }
                deletes.End();
                mgfx::gWriteDeletes = nullptr;
                tests::NoteDeletes(deletes, base);
                deletes.Release();
                break;
            }
            default: { // a part's or a piece's deleting destructor
                const uint32_t flags = tests::kFlags[rng() % 8];
                drawfx::Note("flags", flags);
                shape::DeleteRecorder deletes;
                void *block;
                const void *result;
                if (op == 5) {
                    Part *const part = new Part;
                    FillPart(*part, rng);
                    using Fn = Part *(__fastcall *)(Part *, void *, uint32_t);
                    const Fn fn = original ? ctx.Original<Fn>(0x330250) : &A::DeletingDestructPart;
                    block = part;
                    deletes.Begin();
                    result = fn(part, nullptr, flags);
                    deletes.End();
                } else {
                    Piece *const piece = MakePiece(rng);
                    using Fn = Piece *(__fastcall *)(Piece *, void *, uint32_t);
                    const Fn fn = original ? ctx.Original<Fn>(0x330300) : &A::DeletingDestructPiece;
                    block = piece;
                    deletes.Begin();
                    result = fn(piece, nullptr, flags);
                    deletes.End();
                }
                drawfx::Note("result", uint8_t(result == block));
                tests::NoteDeletes(deletes, static_cast<uint8_t *>(block));
                const bool gone = deletes.Deleted(block);
                if (gone != ((flags & 1) != 0)) ctx.Fail("flags %x: the block %s", flags, gone ? "deleted" : "kept");
                deletes.Release();
                if (!gone) ::operator delete(block);
                if (!original) ++(gone ? deleted : kept);
                nodefx::NoteRefs("refs");
                break;
            }
            }
        }
        NoteWords("after", base);
        nodefx::Drop(base);
        counter.Stop();
        tests::NoteLeft(ctx, original, counter, "ops", 0, 0);
    });
    for (unsigned k = 0; k < 7; ++k)
        if (ops[k] < 40) ctx.Fail("op %u hit %u times", k, ops[k]);
    if (deleted < 40 || kept < 40) ctx.Fail("paths: deleted %u, kept %u", deleted, kept);
}

// Covers, through the rebuild: PassParts (0x3317c0), MakeDeviceBuffers (0x331ab0), FillVertices (0x332120) and
// FillIndices (0x332050).
// Rebuild (through the +4 face and the hooked entry) over parts or none, every early exit of the device buffers,
// listeners; then the parts made dirty again with another piece and updated through UpdateParts or UpdatePart direct.
DIFF_TEST(Awning_NodeRebuild, 0x331920)
{
    using namespace awning;
    Scope scope;
    unsigned paths[8] = {}, filled = 0, empty = 0, direct = 0, single = 0, all = 0;
    sgfx::CheckSides(ctx, "rebuild", 400, &Build, [&](bool original, std::mt19937 &rng) {
        drawfx::gLog.reserve(drawfx::gLog.size() + 8192);
        uint8_t *const base = Make(ctx, original);
        if (!original) scope.base.stands.Ours(base + 4);
        Node *const node = reinterpret_cast<Node *>(base);
        cGeometryNode *const geometry = reinterpret_cast<cGeometryNode *>(base + 4);
        if (rng() % 2) geometry->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&mgfx::w.listeners[0]));
        const bool had = Fill(base, rng) != 0;
        if (!original) ++(had ? filled : empty);
        for (int round = 0; round < 2; ++round) {
            const unsigned path = rng() % 8;
            if (!original) ++paths[path];
            drawfx::Note("path", path);
            mgfx::w.graphics.value[1] = path == 0 ? 0xffffffffu : rng() % 3;
            mgfx::w.device.value[0] = path == 1 ? 0u : 1u;
            mgfx::w.resetAnswer = path == 2 ? 0x100u : 1u;
            mgfx::w.arrays[0].value[0] = path == 3 ? 0u : 1u;
            mgfx::w.arrays[1].value[0] = path == 4 ? 0u : 1u;
            mgfx::w.arrays[0].value[1] = mgfx::w.arrays[1].value[1] = 0;
            for (auto &v : mgfx::w.boundsFloats)
                v = std::bit_cast<std::remove_reference_t<decltype(v)>>(Coordinate(rng));
            mgfx::w.boundsElsewhere = rng() % 4 == 0;
            mgfx::w.addGroupAnswer = rng();
            mgfx::w.copyAnswer = rng();
            for (auto &f : mgfx::w.formats) { // a stream (or none), its elements, its stride
                f.value[0] = rng() % 4 != 0;
                f.value[1] = rng() % 4;
                f.value[2] = 4 * (1 + rng() % 4);
                f.value[3] = rng();
                f.On(7, &tests::PlainElement);
            }
            node->mSubsets.emplace(std::piecewise_construct, std::tuple<>(), std::tuple<uint32_t>(7u));
            if (rng() % 4 == 0) { // records already there are kept, not remade
                node->mBoundingBoxes.resize(2);
                node->mBoundsRecords = node->mBoundingBoxes.data();
                node->mBoundsInfo = 2;
            }
            sgfx::MarkStep(ctx, "rebuild");
            if (rng() % 2) {
                using Fn = void(__fastcall *)(cGeometryNode *, void *);
                const Fn fn = original ? ctx.Original<Fn>(0x331920) : &A::Rebuild;
                fn(geometry, nullptr);
                if (!original) ++direct;
            } else {
                geometry->Rebuild();
            }
            sgfx::MarkStep(ctx, "rebuilt");
            {
                difftest::NotCounted bookkeeping;
                std::vector<uint32_t> words;
                mgfx::Bits(words, mgfx::w.indexLock, 160 * 2);
                mgfx::Bits(words, mgfx::w.vertexLock, 0x800);
                words.insert(words.end(), {uint32_t(node->mSubsets.size()), uint32_t(node->mElements.size()),
                                           uint32_t(node->mRecords.size()), uint32_t(node->mBoundingBoxes.size())});
                for (const auto &r : node->mBoundingBoxes) mgfx::Bits(words, &r, sizeof r);
                mgfx::EmitChunks("locks", words);
            }
            NoteWords("rebuilt", base);
            NoteContents("rebuilt", base);
            nodefx::NoteRefs("rebuilt refs");

            for (auto &entry : node->mParts)
                if (rng() % 2) {
                    AddPieces(entry.second, 1, rng);
                    entry.second.mDirty = true;
                }
            if (rng() % 2 && !node->mParts.empty()) {
                using Fn = void(__fastcall *)(Node *, void *, Part *);
                const Fn fn = original ? ctx.Original<Fn>(0x331d10) : &A::UpdatePart;
                Part &part = node->mParts.rbegin()->second;
                fn(node, nullptr, &part);
                if (!original) ++single;
            } else {
                using Fn = void(__fastcall *)(Node *, void *);
                const Fn fn = original ? ctx.Original<Fn>(0x331cd0) : &A::UpdateParts;
                fn(node, nullptr);
                if (!original) ++all;
            }
            NoteContents("updated", base);
        }
        nodefx::Drop(base);
    });
    for (unsigned k = 0; k < 8; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
    if (filled < 40 || empty < 40 || direct < 40 || single < 40 || all < 40)
        ctx.Fail("paths: filled %u, empty %u, direct %u, single %u, all %u", filled, empty, direct, single, all);
}

// FileTile and RemoveTile over a few tiles and names (in either case), the piece sometimes held by the test too, a source
// sometimes standing on the tile. Narrowed: only states filing makes (RemoveTile assumes every filed name has its part,
// and the part a piece on the tile). A dirty part's totals are not compared: the game leaves a new part's
// unset, and Update writes them before anything reads them.
DIFF_TEST(Awning_NodeFiling, 0x330850)
{
    using namespace awning;
    Scope scope;
    unsigned filed = 0, removed = 0, emptied = 0, shared = 0;
    sgfx::CheckSides(ctx, "filing", 200, &Build, [&](bool original, std::mt19937 &rng) {
        drawfx::gLog.reserve(drawfx::gLog.size() + 8192);
        difftest::AllocationCounter counter;
        uint8_t *const base = Make(ctx, original);
        Node *const node = reinterpret_cast<Node *>(base);
        gDirtyTotalsUnset = true;
        for (int step = 0; step < 14; ++step) {
            const nTSSG::AwningCell tile{int(rng() % 2), int(rng() % 2), int(rng() % 2)};
            if (rng() % 3) {
                const char *const names[] = {"awning_a", "AWNING_A", "Awning_B", kPartNames[2]};
                const char *const name = names[rng() % 4];
                if (rng() % 2)
                    node->mTileSources.emplace(tile, nTSSG::AwningTileSource{int(rng() % 9), int(rng() % 9)});
                const nGZSceneGraph::cGeometryNodeRef<Piece> piece(MakePiece(rng));
                using Fn = void(__fastcall *)(Node *, void *, const nTSSG::AwningCell *, Piece *, const char *);
                const Fn fn = original ? ctx.Original<Fn>(0x330850) : &A::FileTile;
                sgfx::MarkStep(ctx, "file");
                fn(node, nullptr, &tile, piece.mPtr, name);
                if (!original) ++filed;
                NoteContents("filed", base);
            } else {
                const size_t before = node->mParts.size(), names = node->mNames.count(tile);
                using Fn = void(__fastcall *)(Node *, void *, const nTSSG::AwningCell *);
                const Fn fn = original ? ctx.Original<Fn>(0x3322f0) : &A::RemoveTile;
                sgfx::MarkStep(ctx, "remove");
                fn(node, nullptr, &tile);
                if (!original && names) {
                    ++removed;
                    if (names > 1) ++shared;
                    if (node->mParts.size() < before) ++emptied;
                }
                NoteContents("removed", base);
            }
            // Now and then every part is marked clean, so that a later call's dirty mark shows.
            if (rng() % 4 == 0)
                for (auto &entry : node->mParts) {
                    entry.second.mDirty = false;
                    entry.second.mVertexCount = entry.second.mIndexCount = 0; // any value, so a clean part's compare
                }
        }
        gDirtyTotalsUnset = false;
        nodefx::Drop(base);
        counter.Stop();
        tests::NoteLeft(ctx, original, counter, "filing", 0, 0);
    });
    if (filed < 100 || removed < 100 || emptied < 40 || shared < 40)
        ctx.Fail("paths: filed %u, removed %u, emptied %u, shared %u", filed, removed, emptied, shared);
}
