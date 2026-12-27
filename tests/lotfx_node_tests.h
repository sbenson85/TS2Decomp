#pragma once
// The differential tests the lot's "+4" geometry nodes share (the fixture: lotfx_node.h), run per class through a traits
// type T: Node, NodeFace, Part, A (the hook adapters), Kind() (the fixture's), the RVAs kFactory .. kEnsure, kCopy (0: no
// part copy entry) and kAddResult (whether AddSource's result is the original's to compare).
//
// Construct: per seed, a node from the factory 0x32dfa0 (mode 0) or the constructor 0x32d040 on
// a test buffer (modes 1, 2), its allocations and vtable words by role; sources added through its +0 face (new, repeated,
// null), then the destructor 0x32d1d0 (mode 1) or the deleting destructor 0x32d2e0 with flags (the block deleted or
// kept). Every delete, the fakes' counts and, through an AllocationCounter over the node's whole life, what it leaves
// allocated (ours: nothing, or the kept block).
//
// Ops: per seed, a node from either factory, then random operations: QueryInterface through
// every face, AddRef / Release, AddSource and ListSubsetNames through the +0 face (names also filed directly, with and
// without the separator; the list given with entries already in it), the type info and Write through the persist face and
// the virtual base, and the hooked entry points called direct (QueryInterface, AddSource, ListSubsetNames, GetTypeInfo,
// Write, EnsureVertexFormat with and without a format, the part copy 0x32cec0 into a test buffer). After each, the node's
// parts and names; at the end its words and the final Release, the whole life under an AllocationCounter.
//
// Rebuild: described at RebuildTest. Narrowing (docs/verification.md): the usage index byte's padding is zeroed
// (PlainElement). The RVAs named above are the terrain cutout's; T gives each class's own.

#include "code_patch.h"
#include "lotfx_node.h"
#include "sg_merged_geometry_fakes.h"

#include <bit>
#include <cstdio>
#include <random>

namespace lotfx::nodetests {

using namespace nGZSceneGraph;
namespace nodefx = lotfx::node;
using drawfx::Ptr;
using nTSSG::GeometrySubsetNames;
constexpr unsigned kSourcesListed = 8; // the added (0-5) and the filed (4-7)

template <class T> struct Types {
    using Node = typename T::Node;
    using Part = typename T::Part;
    using Factory = void *(__cdecl *)();
    using Construct = Node *(__fastcall *)(Node *, void *, uint32_t);
    using Destruct = void(__fastcall *)(Node *, void *);
    using Deleting = Node *(__fastcall *)(Node *, void *, uint32_t);
    using QiFn = bool(__fastcall *)(Node *, void *, uint32_t, void **);
    using AddFn = bool(__fastcall *)(Node *, void *, void *);
    using ListFn = bool(__fastcall *)(Node *, void *, void *, GeometrySubsetNames *);
    using InfoFn = cPersistTypeInfo *(__fastcall *)(void *, void *, cPersistTypeInfo *);
    using WriteFn = void(__fastcall *)(void *, void *, ifaces::cIGZPersistWriter *);
    using EnsureFn = void(__fastcall *)(Node *, void *);
    using CopyFn = Part *(__fastcall *)(Part *, void *, const Part *);
};

constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff};

template <class T> typename T::NodeFace *Face(uint8_t *base) { return reinterpret_cast<typename T::NodeFace *>(base); }
template <class T> typename T::Node *NodeAt(uint8_t *base) { return reinterpret_cast<typename T::Node *>(base); }
inline cIGZPersistSerializableReferent *Persist(uint8_t *base)
{
    return reinterpret_cast<cIGZPersistSerializableReferent *>(nodefx::PersistFace(base));
}
inline cISGResource *Vbase(uint8_t *base) { return static_cast<cISGResource *>(reinterpret_cast<cGeometryNode *>(base + 4)); }
inline ifaces::cIGZPersistWriter *Writer() { return reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake); }

inline void Build(uint32_t seed, drawfx::Cells &cells) { nodefx::Build(seed, cells); }

inline void NoteDeletes(const shape::DeleteRecorder &deletes, const uint8_t *base)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = "deletes";
    c.words.push_back(uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) {
        c.words.push_back(deletes.At(i).size);
        c.words.push_back(deletes.At(i).block == base);
    }
    drawfx::gLog.push_back(std::move(c));
}

// What a counter saw: net blocks and bytes (ours must leave exactly `blocks` blocks of `bytes`).
inline void NoteLeft(difftest::Context &ctx, bool original, const difftest::AllocationCounter &counter, const char *what,
              long long blocks, long long bytes)
{
    drawfx::Note("left", {uint32_t(counter.Blocks()), uint32_t(counter.Bytes())});
    if (!original && (counter.Blocks() != blocks || counter.Bytes() != bytes))
        ctx.Fail("%s: %lld blocks, %lld bytes left (expected %lld, %lld)", what, counter.Blocks(), counter.Bytes(), blocks,
                 bytes);
}

// 0-4 sources through the +0 face: new ones, repeats, none.
template <class T> unsigned AddSources(uint8_t *base, std::mt19937 &rng)
{
    unsigned added = 0;
    for (unsigned k = rng() % 5; k > 0; --k) {
        const unsigned pick = rng() % 7;
        void *const source = pick == 6 ? nullptr : nodefx::Source(pick % 4);
        const size_t before = NodeAt<T>(base)->mNames.size();
        const bool r = Face<T>(base)->AddSource(source) != false;
        // T::kAddResult: only the low byte's truth is the result (the cutout's original leaves the last release's count
        // in it); the rug's leaves the register unset, so its result is not compared.
        drawfx::Note("add source", {nodefx::SourceIndex(source), T::kAddResult && r ? 1u : 0u});
        added += T::kAddResult ? r : NodeAt<T>(base)->mNames.size() != before;
    }
    return added;
}

inline void NoteNames(const char *label, bool r, const GeometrySubsetNames &names)
{
    difftest::NotCounted bookkeeping;
    drawfx::Note(label, {uint8_t(r), uint32_t(names.size())});
    for (const auto &e : names) {
        sgfx::NoteText("subset name", e.mName.c_str());
        sgfx::NoteText("subset material", e.mMaterial.c_str());
        drawfx::Note("subset value", e.mValue);
    }
}

// A name filed for `source` directly (no part): with the separator, without it, only it, a long one.
template <class T> void FileName(uint8_t *base, std::mt19937 &rng)
{
    static constexpr const char *kTexts[] = {"plain", "mat_sub[x]_0x1", "_sub[", "_sub[_sub[",
                                             "a_long_name_without_the_separator_past_a_small_string_buffer"};
    const char *const text = kTexts[rng() % 5];
    void *const source = nodefx::Source(4 + rng() % 3); // source 7 left with none
    NodeAt<T>(base)->mNames.emplace(nodefx::Key<typename T::Node>(source), text);
    drawfx::Note("filed", nodefx::SourceIndex(source));
}

template <class T> void ConstructTest(difftest::Context &ctx)
{
    using Ty = Types<T>;
    using Node = typename T::Node;
    using NodeFace = typename T::NodeFace;
    using Part = typename T::Part;
    using A = typename T::A;
    nodefx::Scope scope(T::Kind());
    unsigned modes[3] = {}, freedBlocks = 0, keptBlocks = 0, filled = 0;
    sgfx::CheckSides(ctx, "construct", 192, &Build, [&](bool original, std::mt19937 &rng) {
        const unsigned mode = rng() % 3;
        drawfx::Note("mode", mode);
        if (!original) ++modes[mode];
        uint8_t *base = nullptr;
        if (mode != 0) {
            base = static_cast<uint8_t *>(std::malloc(T::Kind().size));
            std::memset(base, 0, T::Kind().size);
        }
        drawfx::gLog.reserve(drawfx::gLog.size() + 512);
        bool keep = true;
        {
            difftest::AllocationCounter counter;
            if (mode == 0) {
                {
                    nodefx::Recorder recorder;
                    base = static_cast<uint8_t *>(original ? ctx.Original<typename Ty::Factory>(T::kFactory)() : A::Create());
                }
                drawfx::Note("count", nodefx::CountOf(base));
            } else {
                const typename Ty::Construct construct = original ? ctx.Original<typename Ty::Construct>(T::kCtor) : &A::Construct;
                Node *r;
                {
                    nodefx::Recorder recorder(base);
                    r = construct(NodeAt<T>(base), nullptr, 1);
                }
                drawfx::Note("constructed", drawfx::P(r) - drawfx::P(base));
            }
            nodefx::Recorder::Note("allocations");
            drawfx::AddRange(base, T::Kind().size, sgfx::kNodeTag);
            nodefx::Attach(base);
            nodefx::NoteWords("built", base);
            nodefx::NoteContents<Node>("built", base);
            const unsigned added = AddSources<T>(base, rng);
            if (!original && added) ++filled;
            nodefx::NoteContents<Node>("filled", base);

            drawfx::gLog.reserve(drawfx::gLog.size() + 256); // no log growth inside the delete window
            shape::DeleteRecorder deletes;
            if (mode == 1) {
                const typename Ty::Destruct destruct = original ? ctx.Original<typename Ty::Destruct>(T::kDtor) : &A::Destruct;
                deletes.Begin();
                destruct(NodeAt<T>(base), nullptr);
                deletes.End();
            } else {
                uint32_t flags = kFlags[rng() % 8];
                if (mode == 2) flags &= ~1u;
                else if (rng() % 4) flags |= 1u; // mode 0: mostly the delete (mode 2 keeps the block)
                drawfx::Note("flags", flags);
                const typename Ty::Deleting deleting = original ? ctx.Original<typename Ty::Deleting>(T::kDeleting) : &A::DeletingDestruct;
                deletes.Begin();
                Node *const r = deleting(NodeAt<T>(base), nullptr, flags);
                deletes.End();
                drawfx::Note("deleted", drawfx::P(r) - drawfx::P(base));
                keep = !(flags & 1);
            }
            nodefx::Attach(nullptr);
            NoteDeletes(deletes, base);
            if (deletes.Overflowed()) ctx.Fail("mode %u: more than %d deletes", mode, shape::DeleteRecorder::kMax);
            if (deletes.Deleted(base) == keep) ctx.Fail("mode %u: the node %s", mode, keep ? "deleted" : "kept");
            deletes.Release();
            counter.Stop();
            const bool ownBlock = mode == 0 && keep; // the factory's block, still to free
            NoteLeft(ctx, original, counter, "construct", ownBlock ? 1 : 0, ownBlock ? T::Kind().size : 0);
        }
        if (keep) {
            nodefx::NoteRoles("roles after", base);
            std::free(base);
            if (!original) ++keptBlocks;
        } else if (!original) {
            ++freedBlocks;
        }
        nodefx::NoteRefs("fake refs");
        sgfx::gPool.NoteCounts();
        sgfx::gResources.NoteRefs();
    });
    if (modes[0] < 40 || modes[1] < 40 || modes[2] < 40 || freedBlocks < 40 || keptBlocks < 40 || filled < 40)
        ctx.Fail("paths: modes %u %u %u, freed %u, kept %u, filled %u", modes[0], modes[1], modes[2], freedBlocks,
                 keptBlocks, filled);
}

template <class T> void OpsTest(difftest::Context &ctx)
{
    using Ty = Types<T>;
    using Node = typename T::Node;
    using NodeFace = typename T::NodeFace;
    using Part = typename T::Part;
    using A = typename T::A;
    nodefx::Scope scope(T::Kind());
    unsigned ops[8] = {}, hooks[7] = {}, copied = 0, made = 0, listedFull = 0;
    sgfx::CheckSides(ctx, "ops", 128, &Build, [&](bool original, std::mt19937 &rng) {
        drawfx::gLog.reserve(drawfx::gLog.size() + 2048);
        difftest::AllocationCounter counter;
        uint8_t *const base = nodefx::Make(ctx, original);
        // Write's cGeometryNode part: a key and a held container (nothing to load).
        cGeometryNode *const geometry = reinterpret_cast<cGeometryNode *>(base + 4);
        geometry->mKey.type = 0x1000 + rng() % 0x100;
        ++mgfx::w.container.refs;
        geometry->mContainer.mPtr = reinterpret_cast<decltype(geometry->mContainer.mPtr)>(&mgfx::w.container);
        for (int step = 0; step < 20; ++step) {
            unsigned op = rng() % 9;
            if (op == 8) op = 7; // the hooked entries twice as often (seven of them)
            if (!original) ++ops[op];
            const unsigned via = rng() % 6;
            drawfx::Note("op", {op, via});
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            switch (op) {
            case 0: { // QueryInterface through a face
                static constexpr uint32_t kIids[] = {NodeFace::kIid,
                                                     cIGeometryNode::kIid,
                                                     cGeometryNode::kIidRender,
                                                     cGeometryNode::kIidUncounted,
                                                     cIObjectGraphNode::kIid,
                                                     cISGResource::kIid,
                                                     cGZPersistResource::kIid,
                                                     0xfb859324,
                                                     0x3b253dc7,
                                                     sgfx::kIidTree,
                                                     1,
                                                     0x12345678,
                                                     0x7188304c,
                                                     0x7188304e};
                const uint32_t iid = kIids[rng() % 14];
                const bool noOut = rng() % 8 == 0;
                void *out = nullptr;
                const uint32_t before = nodefx::CountOf(base);
                const bool r = nodefx::FaceAt(base, via)->QueryInterface(iid, noOut ? nullptr : &out);
                drawfx::Note("qi", {iid, uint8_t(r), Ptr(out), nodefx::CountOf(base) - before});
                if (out && nodefx::CountOf(base) != before)
                    drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                break;
            }
            case 1: // AddRef / Release through a face
                drawfx::Note("addref", nodefx::FaceAt(base, via)->AddRef());
                drawfx::Note("release", nodefx::FaceAt(base, via + 1)->Release());
                break;
            case 2: // sources through the +0 face
                AddSources<T>(base, rng);
                break;
            case 3: { // the names of a source through the +0 face
                for (unsigned k = rng() % 3; k > 0; --k) FileName<T>(base, rng); // several names for one source
                GeometrySubsetNames out;
                if (rng() % 3 == 0) {
                    out.emplace_back();
                    out.back().mName = "earlier";
                    out.back().mMaterial = "earlier";
                    out.back().mValue = 7;
                }
                // Half the lists ask for a source FileName filed for (4-6), the rest any of the eight.
                const unsigned pick = rng() % 2 ? 4 + rng() % 3 : rng() % kSourcesListed;
                void *const source = rng() % 8 ? nodefx::Source(pick) : nullptr;
                const bool r = Face<T>(base)->ListSubsetNames(nodefx::Key<typename T::Node>(source), &out);
                NoteNames("listed", r, out);
                if (!original && out.size() > 1) ++listedFull;
                break;
            }
            case 4: { // the type info, through the persist face's slot 4 raw (the out returned) or the virtual base
                cPersistTypeInfo info;
                if (via % 2) {
                    using TypeInfoSlot = cPersistTypeInfo *(__thiscall *)(void *, cPersistTypeInfo *);
                    void *const face = nodefx::PersistFace(base);
                    const TypeInfoSlot fn = (*reinterpret_cast<TypeInfoSlot *const *>(face))[4];
                    drawfx::Note("type out", uint8_t(fn(face, &info) == &info));
                } else {
                    info = Vbase(base)->GetTypeInfo();
                }
                sgfx::NoteTypeInfo("type", &info);
                if (info.mName) info.mName->Release();
                break;
            }
            case 5: { // Write (the type name it made released: its delete seen)
                { difftest::NotCounted bookkeeping; drawfx::gLog.reserve(drawfx::gLog.size() + 64); }
                shape::DeleteRecorder deletes;
                mgfx::gWriteDeletes = &deletes;
                deletes.Begin();
                if (via % 2) Persist(base)->Write(Writer());
                else Vbase(base)->Write(Writer());
                deletes.End();
                mgfx::gWriteDeletes = nullptr;
                NoteDeletes(deletes, base);
                deletes.Release();
                break;
            }
            case 6: { // a part copied (T::kCopy) into a test buffer, read, destroyed through its vtable
                const auto &parts = NodeAt<T>(base)->mParts;
                if constexpr (T::kCopy == 0) {
                    break; // no part copy entry of this class's own
                } else {
                    if (parts.empty()) break;
                    auto it = parts.begin();
                    std::advance(it, rng() % parts.size());
                    const typename Ty::CopyFn copy = original ? ctx.Original<typename Ty::CopyFn>(T::kCopy) : &A::CopyPart;
                    Part *const buffer = static_cast<Part *>(std::malloc(Part::kSize));
                    std::memset(buffer, 0xcd, Part::kSize);
                    // The count (+4) is 0 on every part the game makes; a seeded one shows the copy takes it, as 0x32cec0 does.
                    uint32_t *const count = reinterpret_cast<uint32_t *>(const_cast<Part *>(&it->second)) + 1;
                    const uint32_t held = *count;
                    *count = rng() % 3;
                    Part *const r = copy(buffer, nullptr, &it->second);
                    *count = held;
                    drawfx::Note("copied count", reinterpret_cast<const uint32_t *>(buffer)[1]);
                    {
                        difftest::NotCounted bookkeeping;
                        std::vector<uint32_t> words{uint8_t(r == buffer)};
                        nodefx::PartWords(words, *buffer);
                        mgfx::EmitChunks("copied part", words);
                    }
                    nodefx::NoteRefs("refs with the copy");
                    // Slot 3, the part's scalar deleting destructor (0x315b70 over 0x315810): destroyed, and with flag 1
                    // the block deleted too.
                    using PartDtor = void *(__thiscall *)(Part *, uint32_t);
                    const uint32_t flags = rng() % 2;
                    {
                        { difftest::NotCounted bookkeeping; drawfx::gLog.reserve(drawfx::gLog.size() + 64); }
                        shape::DeleteRecorder deletes;
                        deletes.Begin();
                        void *const destroyed = (*reinterpret_cast<PartDtor **>(buffer))[3](buffer, flags);
                        deletes.End();
                        drawfx::Note("part destroyed", {flags, uint8_t(destroyed == buffer)});
                        NoteDeletes(deletes, reinterpret_cast<const uint8_t *>(buffer));
                        deletes.Release();
                    }
                    nodefx::NoteRefs("refs without the copy");
                    if (!(flags & 1)) std::free(buffer);
                    if (!original) ++copied;
                    break;
                }
            }
            case 7: { // the hooked entry points direct (the image's code reaches these, our vtables don't)
                const unsigned entry = rng() % 7;
                if (!original) ++hooks[entry];
                drawfx::Note("entry", entry);
                std::snprintf(mark, sizeof mark, "step %d, entry %u", step, entry);
                sgfx::MarkStep(ctx, mark);
                switch (entry) {
                case 0: {
                    const typename Ty::QiFn fn = original ? ctx.Original<typename Ty::QiFn>(T::kQi) : &A::QueryInterface;
                    const uint32_t iid = rng() % 2 ? NodeFace::kIid : cISGResource::kIid;
                    void *out = nullptr;
                    const bool noOut = rng() % 6 == 0;
                    const uint32_t before = nodefx::CountOf(base);
                    const bool r = fn(NodeAt<T>(base), nullptr, iid, noOut ? nullptr : &out);
                    drawfx::Note("hook qi", {iid, uint8_t(r), Ptr(out), nodefx::CountOf(base) - before});
                    if (out && nodefx::CountOf(base) != before)
                        drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                    break;
                }
                case 1: {
                    const typename Ty::AddFn fn = original ? ctx.Original<typename Ty::AddFn>(T::kAdd) : &A::AddSource;
                    const unsigned pick = rng() % 6;
                    void *const source = pick == 5 ? nullptr : nodefx::Source(pick);
                    const bool r = fn(NodeAt<T>(base), nullptr, source) != false;
                    drawfx::Note("hook add", {nodefx::SourceIndex(source), T::kAddResult && r ? 1u : 0u});
                    break;
                }
                case 2: {
                    const typename Ty::ListFn fn = original ? ctx.Original<typename Ty::ListFn>(T::kList)
                                                         : reinterpret_cast<typename Ty::ListFn>(&A::ListSubsetNames);
                    if (rng() % 2) FileName<T>(base, rng);
                    GeometrySubsetNames out;
                    const bool r = fn(NodeAt<T>(base), nullptr, nodefx::Source(rng() % kSourcesListed), &out);
                    NoteNames("hook listed", r, out);
                    break;
                }
                case 3: {
                    const typename Ty::InfoFn fn = original ? ctx.Original<typename Ty::InfoFn>(T::kInfo) : &A::GetTypeInfo;
                    cPersistTypeInfo info;
                    drawfx::Note("hook type out", uint8_t(fn(nodefx::PersistFace(base), nullptr, &info) == &info));
                    sgfx::NoteTypeInfo("hook type", &info);
                    if (info.mName) info.mName->Release();
                    break;
                }
                case 4: {
                    const typename Ty::WriteFn fn = original ? ctx.Original<typename Ty::WriteFn>(T::kWrite) : &A::Write;
                    { difftest::NotCounted bookkeeping; drawfx::gLog.reserve(drawfx::gLog.size() + 64); }
                    shape::DeleteRecorder deletes;
                    mgfx::gWriteDeletes = &deletes;
                    deletes.Begin();
                    fn(nodefx::PersistFace(base), nullptr, Writer());
                    deletes.End();
                    mgfx::gWriteDeletes = nullptr;
                    NoteDeletes(deletes, base);
                    deletes.Release();
                    break;
                }
                default: { // EnsureVertexFormat, the format dropped first some calls (the parts keep theirs)
                    const typename Ty::EnsureFn fn = original ? ctx.Original<typename Ty::EnsureFn>(T::kEnsure) : &A::EnsureVertexFormat;
                    if (rng() % 2) NodeAt<T>(base)->mFormat.Reset();
                    const bool had = NodeAt<T>(base)->mFormat.mPtr != nullptr;
                    fn(NodeAt<T>(base), nullptr);
                    drawfx::Note("format", {uint8_t(had), Ptr(NodeAt<T>(base)->mFormat.mPtr)});
                    if (!original && !had) ++made;
                    break;
                }
                }
                break;
            }
            }
            nodefx::NoteContents<Node>("after", base);
        }
        nodefx::NoteWords("after", base);
        nodefx::Drop(base);
        counter.Stop();
        NoteLeft(ctx, original, counter, "ops", 0, 0);
    });
    for (unsigned k = 0; k < 8; ++k)
        if (ops[k] < 40) ctx.Fail("op %u hit %u times", k, ops[k]);
    for (unsigned k = 0; k < 7; ++k)
        if (hooks[k] < 40) ctx.Fail("hook entry %u hit %u times", k, hooks[k]);
    if ((T::kCopy && copied < 40) || made < 40 || listedFull < 40)
        ctx.Fail("paths: copied %u, formats made %u, lists of several %u", copied, made, listedFull);
}

// GetElement for the vertex fill: mgfx's element with the index byte's padding zeroed. The original pushes that byte's
// whole word to slot 54, which reads the byte only; ours passes the byte.
inline uint32_t PlainElement(drawfx::Fake &self, const uint32_t *a)
{
    const uint32_t result = mgfx::FormatElement(self, a);
    auto *const e = reinterpret_cast<nGZGraphic4::cVertexElement *>(uintptr_t(a[0]));
    std::memset(e->pad0, 0, sizeof e->pad0);
    return result;
}

// Rebuild (slot 34 of the +4 part: 0x316870 with PassParts 0x316700, MakeDeviceBuffers 0x316a00, FillVertices 0x317720
// and FillIndices 0x3176c0, one copy for both classes) over a node with parts or none, every early exit of the device
// buffers, listeners; then RemoveSource (0x317970) through the +0 face and, where the class has the hook entry, direct,
// and a second Rebuild over what is left.
template <class T> constexpr uint32_t RemoveRva()
{
    if constexpr (requires { T::kRemove; }) return T::kRemove;
    else return 0x317970; // the rug's and cutout's one copy
}

template <class T> void RebuildTest(difftest::Context &ctx)
{
    nodefx::Scope scope(T::Kind());
    unsigned paths[8] = {}, filled = 0, empty = 0, removed = 0, direct = 0;
    sgfx::CheckSides(ctx, "rebuild", 400, &Build, [&](bool original, std::mt19937 &rng) {
        drawfx::gLog.reserve(drawfx::gLog.size() + 4096);
        uint8_t *const base = nodefx::Make(ctx, original);
        if (!original) scope.base.stands.Ours(base + nodefx::kBaseOffset);
        cGeometryNode *const geometry = reinterpret_cast<cGeometryNode *>(base + nodefx::kBaseOffset);
        if (rng() % 2) geometry->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&mgfx::w.listeners[0]));
        for (unsigned k = rng() % 4; k > 0; --k) Face<T>(base)->AddSource(nodefx::Source(rng() % 6));
        nodefx::NoteContents<typename T::Node>("added", base);
        const bool had = !NodeAt<T>(base)->mParts.empty();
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
            for (auto &v : mgfx::w.boundsFloats) v = std::bit_cast<std::remove_reference_t<decltype(v)>>(float(int(rng() % 2001) - 1000) / 8.0f);
            mgfx::w.boundsElsewhere = rng() % 4 == 0;
            mgfx::w.addGroupAnswer = rng();
            mgfx::w.copyAnswer = rng();
            for (auto &f : mgfx::w.formats) { // a stream (or none), its elements, its stride
                f.value[0] = rng() % 4 != 0;
                f.value[1] = rng() % 4;
                f.value[2] = 4 * (1 + rng() % 4);
                f.value[3] = rng();
                f.On(7, &PlainElement);
            }
            NodeAt<T>(base)->mSubsets.emplace(std::piecewise_construct, std::tuple<>(), std::tuple<uint32_t>(7u)); // for Rebuild to empty
            sgfx::MarkStep(ctx, "rebuild");
            geometry->Rebuild();
            sgfx::MarkStep(ctx, "rebuilt");
            {
                difftest::NotCounted bookkeeping;
                std::vector<uint32_t> words;
                mgfx::Bits(words, mgfx::w.indexLock, 160 * 2);
                mgfx::Bits(words, mgfx::w.vertexLock, 0x800);
                const auto *const node = NodeAt<T>(base);
                words.insert(words.end(), {uint32_t(node->mSubsets.size()), uint32_t(node->mElements.size()),
                                           uint32_t(node->mRecords.size()), uint32_t(node->mBoundingBoxes.size())});
                for (const auto &r : node->mBoundingBoxes) mgfx::Bits(words, &r, sizeof r);
                mgfx::EmitChunks("locks", words);
            }
            nodefx::NoteWords("rebuilt", base);
            nodefx::NoteContents<typename T::Node>("rebuilt", base);
            nodefx::NoteRefs("rebuilt refs");

            void *const source = nodefx::Source(rng() % 6);
            const size_t before = NodeAt<T>(base)->mNames.size();
            bool entry = false;
            if constexpr (requires { &T::A::RemoveSource; }) {
                entry = rng() % 2 != 0;
                if (entry) {
                    using RemoveFn = void(__fastcall *)(typename T::Node *, void *, void *);
                    const RemoveFn fn = original ? ctx.Original<RemoveFn>(RemoveRva<T>()) : reinterpret_cast<RemoveFn>(&T::A::RemoveSource);
                    fn(NodeAt<T>(base), nullptr, source);
                }
            }
            if (!entry) Face<T>(base)->RemoveSource(nodefx::Key<typename T::Node>(source));
            else if (!original) ++direct;
            if (!original && NodeAt<T>(base)->mNames.size() != before) ++removed;
            nodefx::NoteContents<typename T::Node>("removed", base);
        }
        nodefx::Drop(base);
    });
    for (unsigned k = 0; k < 8; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
    if (filled < 40 || empty < 40 || removed < 40 || (requires { &T::A::RemoveSource; } && direct < 40))
        ctx.Fail("paths: filled %u, empty %u, removed %u, direct %u", filled, empty, removed, direct);
}

} // namespace lotfx::nodetests
