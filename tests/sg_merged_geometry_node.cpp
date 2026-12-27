// nTSSG::cMergedGeometryNode (lane 261113d, src/sg/cMergedGeometryNode.cpp) against the original. The world, fakes and
// stand-ins: tests/sg_merged_geometry_fakes.h.
//
//   SG_MergedGeometryNode_Construct  the factory 0x34fc20 (constructor 0x34e480 inside), the deleting destructor 0x34e850
//                                    with every flag shape, the constructor and destructor 0x34e770 on a raw buffer: the
//                                    allocations with the vtable words by role at each, the words, the deletes.
//   SG_MergedGeometryNode_Faces      QueryInterface 0x34ff60 through every face, the +8 face's GetTypeInfo 0x3507e0 and
//                                    Write 0x3508d0 (and the virtual base's, through the image's thunks), AddRef / Release;
//                                    the three hooked entry points called direct (returned out, the deletes).
//   SG_MergedGeometryNode_Rebuild    slot 34 0x34f6f0 and MakeDeviceBuffers 0x34f880 over every exit (no device, not
//                                    ready, the reset failing, either array failing, no indices, the full fill, no groups).
//   SG_MergedGeometryNode_Helpers    UpdateBounds 0x34fab0, UpdateGroup 0x34faf0, PassGroups 0x34f5b0, FillVertices
//                                    0x34fdc0, FillIndices 0x34fcb0 called directly.
//
// Stood in on both sides: cBaseGeometryNode's slots 52-54 (0x3f4550, 0x3f4620, 0x3f47d0) and the format maker 0x3bba30
// (tests/sg_base_geometry_node.cpp), the device-state reset 0xa419e0 and the event registry 0xa42f30 (verified; stood in
// to choose their answers, as in tests/sg_geometry_node.cpp).
#include "sg_merged_geometry_fakes.h"

#include <bit>
#include <cfloat>
#include <cstdio>

namespace {

using namespace mgfx;
using namespace nGZSceneGraph;

constexpr uint32_t kRebuild = 0x34f6f0;
constexpr uint32_t kMakeDeviceBuffers = 0x34f880;

cIGZUnknown *FaceAt(uint8_t *base, unsigned via)
{
    static constexpr uint32_t kFaces[] = {0x00, 0x08, 0x14, 0x40, kFaceOffset, 0x150};
    return reinterpret_cast<cIGZUnknown *>(base + kFaces[via % 6]);
}
cIGZPersistSerializableReferent *PersistFace(uint8_t *base)
{
    return reinterpret_cast<cIGZPersistSerializableReferent *>(base + 8);
}
cISGResource *Vbase(uint8_t *base) { return static_cast<cISGResource *>(NodeOf(base)); }
uint32_t CountOf(const uint8_t *base) { return reinterpret_cast<const uint32_t *>(base)[1]; }

// A float's bits: the specials (NaN payloads of both signs, quiet and signalling, the infinities, -0, the extremes, a
// denormal) or a plain value.
uint32_t FloatBits(std::mt19937 &rng)
{
    static constexpr uint32_t kSpecial[] = {0x00000000, 0x80000000, 0x7fc12345, 0xffc00001, 0x7f812345, 0x7f800000,
                                            0xff800000, 0x7f7fffff, 0xff7fffff, 0x00000001, 0x3f800000, 0xbf800000};
    if (rng() % 3 == 0) return kSpecial[rng() % 12];
    return std::bit_cast<uint32_t>(float(int(rng() % 2001) - 1000) / 8.0f);
}
void RandomBox(std::mt19937 &rng, void *box)
{
    uint32_t bits[6];
    for (uint32_t &b : bits) b = FloatBits(rng);
    std::memcpy(box, bits, sizeof bits);
}

// The sources: 0-5 positions each, 0-7 indices (near the 16-bit top some of the time), a flag bitset,
// a box. The same on both sides (the seed's draws); the vectors are the test's.
void MakeSources(std::mt19937 &rng)
{
    for (unsigned i = 0; i < kSources; ++i) {
        TestSource &s = w.sources[i];
        s.mRefCount = 0;
        const unsigned vertices = rng() % 6;
        s.mBuffers.mPositions.resize(vertices);
        for (unsigned k = 0; k < vertices; ++k) {
            s.mBuffers.mPositions[k].v[0] = float(k * 3 + 0 + i);
            s.mBuffers.mPositions[k].v[1] = float(k * 3 + 1 + i);
            s.mBuffers.mPositions[k].v[2] = float(k * 3 + 2 + i);
        }
        const uint32_t flags = rng() % 4 ? rng() % 8 : rng();
        std::memcpy(&s.mBuffers.mFlags, &flags, 4);
        const unsigned indices = rng() % 8;
        s.mIndices.clear();
        for (unsigned k = 0; k < indices; ++k) {
            const unsigned pick = rng() % 4;
            s.mIndices.push_back(uint16_t(pick == 0 ? 0xffff - rng() % 4 : pick == 1 ? rng() % 4 : rng()));
        }
        RandomBox(rng, &s.mBox);
        s.mSource.mPtr = nullptr;
    }
}
void DropSources()
{
    for (TestSource &s : w.sources) {
        s.mBuffers.mPositions.clear();
        s.mBuffers.mPositions.shrink_to_fit();
        s.mIndices.clear();
        s.mIndices.shrink_to_fit();
        s.mSource.mPtr = nullptr;
    }
}

// Groups (named, 1-3 sources under distinct keys; some with a held format and stale counts).
void MakeGroups(uint8_t *base, std::mt19937 &rng, unsigned groups, bool formats)
{
    static const char *const kNames[] = {"wall", "floor", "roof", "trim"};
    cMergedGeometryNode *m = MergedOf(base);
    const unsigned first = rng() % 4;
    for (unsigned g = 0; g < groups; ++g) {
        cMergedGeometryGroup &group = m->mGroups[kNames[(first + g) % 4]];
        const unsigned sources = 1 + rng() % 3;
        for (unsigned s = 0; s < sources; ++s) {
            const void *const key =
                reinterpret_cast<const void *>(uintptr_t((s * 0x40 + rng() % 0x40) | (rng() % 4 == 0 ? 0x80000000u : 0)));
            TestSource &source = w.sources[rng() % kSources];
            ++source.mRefCount; // the group's reference (the test's count, no call)
            group.mSources[key].mPtr = &source;
        }
        RandomBox(rng, &group.mBox);
        group.mVertexCount = rng() % 16;
        group.mIndexCount = rng() % 16;
        if (formats || rng() % 2) {
            Fake &f = w.formats[rng() % kFormats];
            ++f.refs;
            group.mFormat.mPtr = reinterpret_cast<nGZGraphic4::cIVertexFormat *>(&f);
        }
    }
}

// The formats' answers: stream counts (none, negative ones), element counts, strides, the pad bytes' seed.
void SetFormats(std::mt19937 &rng)
{
    static constexpr uint32_t kStreams[] = {0, 1, 2, 0xffffffff, 0x80000000, 1};
    for (Fake &f : w.formats) {
        f.value[0] = kStreams[rng() % 6];
        f.value[1] = rng() % 4;
        f.value[2] = 4 + 4 * (rng() % 8);
        f.value[3] = rng();
    }
}

// A node from either side's factory, counted once by the test, its range set and watched by the fakes.
uint8_t *Make(difftest::Context &ctx, bool original)
{
    nTSSG::cIMergedGeometryNode *face = Maker(ctx, original)();
    uint8_t *const base = BaseOf(face);
    drawfx::AddRange(base, kSize, sgfx::kNodeTag);
    w.node = base;
    drawfx::Note("count", {CountOf(base), face->AddRef()});
    return base;
}

// The node's last reference dropped through its own face: the blocks freed, what the fakes and the pool hold.
void Drop(uint8_t *base)
{
    difftest::FreeRecorder freed;
    const uint32_t r = FaceAt(base, 4)->Release();
    w.node = nullptr;
    freed.Stop();
    size_t sizes[64];
    const size_t n = freed.SortedSizes(sizes, 64);
    drawfx::Call c;
    c.note = "freed";
    c.words.push_back(r);
    for (size_t i = 0; i < n; ++i) c.words.push_back(uint32_t(sizes[i]));
    drawfx::gLog.push_back(std::move(c));
    NoteRefs("fake refs");
    sgfx::gPool.NoteCounts();
    sgfx::gResources.NoteRefs();
}

// A counted reference to one of the held objects (their Release notes the holder), or none some of the time.
template <class Ref> void Hold(Ref &ref, std::mt19937 &rng)
{
    if (rng() % 3 != 0) { // a third of the time none: a drawn case, both branches compared
        Fake &f = w.objects[rng() % kObjects];
        ++f.refs;
        ref.mPtr = reinterpret_cast<decltype(ref.mPtr)>(&f);
    }
}

// Held references for Rebuild to drop (+0xb8, +0xbc, +0xc0, and +0xc4 ReleaseElementResources drops), some elements
// (their device objects held, prepared), subsets (pool cells the node owns) and records (counted references): Rebuild
// empties each list, so the order of its clears and releases shows in the holder notes and the pool's closes.
void Prefill(uint8_t *base, std::mt19937 &rng)
{
    cGeometryNode *g = NodeOf(base);
    for (auto *ref : {&g->mIndexArray, &g->mVertexArray, &g->mSecondStreamArray, &g->mDeviceSecondStreamArray}) Hold(*ref, rng);
    for (unsigned k = rng() % 3; k > 0; --k) {
        cGeometryNodeElement &e = g->mElements.emplace_back();
        e.mFirstIndex = rng() % 64;
        e.mPrepared = uint16_t(rng() % 2 ? 0 : 1 + rng() % 0xffff);
        for (unsigned r = 2; r < 6; ++r) Hold(e.mRefs[r], rng);
    }
    static const char *const kSubsets[] = {"body", "trim", "glass"};
    for (unsigned k = rng() % 3; k > 0; --k) {
        const uint32_t h = sgfx::gPool.Handle(kSubsets[rng() % 3]);
        ++sgfx::gPool.counts[sgfx::gPool.Index(h)]; // the node's reference
        cGeometryNodeCell cell;
        cell.mCell.mValue = h;
        g->mSubsets.emplace(std::move(cell), rng() % 8);
    }
    for (unsigned k = rng() % 3; k > 0; --k) {
        cGeometryNodeRefRecord &r = g->mRecords.emplace_back();
        Hold(r.mRef, rng);
        for (uint32_t *x : {&r.mVertexCount, &r.mBaseVertex, &r.mStream1Start}) *x = rng();
    }
    if (rng() % 2) {
        g->mBoundingBoxes.resize(1 + rng() % 2);
        for (auto &r : g->mBoundingBoxes) {
            uint32_t bits[sizeof r / 4];
            for (uint32_t &b : bits) b = rng();
            std::memcpy(&r, bits, sizeof r);
        }
        g->mBoundsRecords = nullptr;
        g->mBoundsInfo = uint32_t(g->mBoundingBoxes.size());
    }
}

void NoteLocks(const char *label)
{
    std::vector<uint32_t> words;
    Bits(words, w.indexLock, 160 * 2);
    Bits(words, w.vertexLock, 32);
    EmitChunks(label, words);
}

void NoteAll(const char *label, uint8_t *base)
{
    NoteWords(label, base);
    NoteContents(label, base);
    NoteLocks(label);
    NoteRefs(label);
}

// ---- the deletes ----
void NoteDeletes(const shape::DeleteRecorder &deletes, const uint8_t *base)
{
    drawfx::Call c;
    c.note = "deletes";
    c.words.push_back(uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) {
        c.words.push_back(deletes.At(i).size);
        c.words.push_back(deletes.At(i).block == base);
    }
    drawfx::gLog.push_back(std::move(c));
}

// The three containers filled before a destruction (lane 261113e): +0x12c mBoundsByName (a box by name; half of
// them shaped like a long std::string over a test block, so a value type with a destructor deletes it), +0x134 the
// groups with counted sources and formats (one under a long name some seeds), +0x13c mNames (short and long strings,
// keys of both signs). Our std::map makes the nodes on both sides: the image's inserters use the same operator new and
// node sizes (0x40, 0x54, sources 0x18, 0x2c), and both destructors free them through the recorded deletes.
struct Filled {
    void *bait[2] = {};
    unsigned baits = 0;
    bool byName = false, groups = false, names = false;
};
std::string FillName(std::mt19937 &rng, char tag)
{
    std::string s(rng() % 2 ? 1 + rng() % 15 : 16 + rng() % 48, tag); // in the buffer, or a heap block
    s += char('0' + rng() % 10);
    return s;
}
Filled FillContainers(uint8_t *base, std::mt19937 &rng)
{
    Filled f;
    cMergedGeometryNode *m = MergedOf(base);
    for (unsigned k = rng() % 3; k > 0; --k) {
        uint32_t e[6];
        for (uint32_t &x : e) x = rng();
        if (rng() % 2) { // a long string's shape: pointer, size, capacity
            void *bait = std::malloc(64);
            f.bait[f.baits++] = bait;
            e[0] = P(bait);
            e[4] = 16 + rng() % 16;
            e[5] = 31;
        } else {
            e[5] %= 16; // a buffer's shape: nothing to free
        }
        std::memcpy(&m->mBoundsByName[FillName(rng, char('a' + k))], e, sizeof e);
        f.byName = true;
    }
    const unsigned groups = rng() % 3;
    MakeGroups(base, rng, groups, rng() % 2 != 0);
    if (rng() % 2) {
        cMergedGeometryGroup &group = m->mGroups[std::string(20 + rng() % 30, 'g')];
        TestSource &source = w.sources[rng() % kSources];
        ++source.mRefCount;
        group.mSources[reinterpret_cast<const void *>(uintptr_t(rng()))].mPtr = &source;
    }
    f.groups = !m->mGroups.empty();
    for (unsigned k = rng() % 3; k > 0; --k) {
        m->mNames.emplace(reinterpret_cast<const void *>(uintptr_t(rng())), FillName(rng, char('m' + k)));
        f.names = true;
    }
    NoteContents("filled", base);
    return f;
}

} // namespace

DIFF_TEST(SG_MergedGeometryNode_Construct, kFactory)
{
    Scope scope;
    using Construct = cMergedGeometryNode *(__fastcall *)(cMergedGeometryNode *, void *, uint32_t);
    using Destruct = void(__fastcall *)(cMergedGeometryNode *, void *);
    using Deleting = cMergedGeometryNode *(__fastcall *)(cMergedGeometryNode *, void *, uint32_t);
    static constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff};
    unsigned modes[3] = {}, freedBlocks = 0, keptBlocks = 0;
    unsigned filledByName = 0, filledGroups = 0, filledNames = 0, baited = 0;
    sgfx::CheckSides(ctx, "construct", 192, Build, [&](bool original, std::mt19937 &rng) {
        const unsigned mode = rng() % 3;
        drawfx::Note("mode", mode);
        if (!original) ++modes[mode];
        const Deleting deleting = original ? ctx.Original<Deleting>(0x34e850) : &A::DeletingDestruct;
        uint8_t *base = nullptr;
        if (mode == 0) {
            {
                RoleRecorder recorder;
                base = BaseOf(Maker(ctx, original)());
            }
            drawfx::Note("count", CountOf(base));
        } else {
            base = static_cast<uint8_t *>(std::malloc(kSize));
            std::memset(base, 0, kSize);
            const Construct construct = original ? ctx.Original<Construct>(0x34e480) : &A::Construct;
            cMergedGeometryNode *r;
            {
                RoleRecorder recorder(base);
                r = construct(reinterpret_cast<cMergedGeometryNode *>(base), nullptr, 1);
            }
            drawfx::Note("constructed", P(r) - P(base));
        }
        RoleRecorder::Note("allocations");
        drawfx::AddRange(base, kSize, sgfx::kNodeTag);
        NoteWords("built", base);
        NoteContents("built", base);
        if (rng() % 2) NodeOf(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[0]));
        MakeSources(rng);
        const Filled filled = FillContainers(base, rng);
        if (!original) {
            filledByName += filled.byName;
            filledGroups += filled.groups;
            filledNames += filled.names;
            baited += filled.baits != 0;
        }

        drawfx::gLog.reserve(drawfx::gLog.size() + 256); // no log growth inside the delete window
        shape::DeleteRecorder deletes;
        RoleRecorder::sNode = base; // the destructor's stages, seen at Disconnect
        bool keep = true;
        if (mode == 1) {
            const Destruct destruct = original ? ctx.Original<Destruct>(0x34e770) : &A::Destruct;
            deletes.Begin();
            destruct(reinterpret_cast<cMergedGeometryNode *>(base), nullptr);
            deletes.End();
        } else {
            uint32_t flags = kFlags[rng() % 8];
            if (mode == 2) flags &= ~1u;
            else if (rng() % 4) flags |= 1u; // mode 0: mostly the delete (mode 2 keeps the block)
            drawfx::Note("flags", flags);
            deletes.Begin();
            cMergedGeometryNode *r = deleting(reinterpret_cast<cMergedGeometryNode *>(base), nullptr, flags);
            deletes.End();
            drawfx::Note("deleted", P(r) - P(base));
            keep = !(flags & 1);
        }
        RoleRecorder::sNode = nullptr;
        NoteDeletes(deletes, base);
        if (deletes.Overflowed()) ctx.Fail("mode %u: more than %d deletes", mode, shape::DeleteRecorder::kMax);
        for (unsigned i = 0; i < filled.baits; ++i) { // the 24 bytes are plain: nothing frees them
            const bool gone = deletes.Deleted(filled.bait[i]);
            drawfx::Note("bait deleted", gone);
            if (!gone) std::free(filled.bait[i]);
        }
        if (deletes.Deleted(base) == keep) ctx.Fail("mode %u: the node %s", mode, keep ? "deleted" : "kept");
        if (keep) {
            NoteRoles("roles after", base);
            std::free(base);
            if (!original) ++keptBlocks;
        } else if (!original) {
            ++freedBlocks;
        }
        deletes.Release();
        NoteRefs("fake refs");
        sgfx::gPool.NoteCounts();
        sgfx::gResources.NoteRefs();
    });
    w.manager.Drop();
    DropSources();
    if (modes[0] < 40 || modes[1] < 40 || modes[2] < 40 || freedBlocks < 40 || keptBlocks < 40)
        ctx.Fail("paths: modes %u %u %u, freed %u, kept %u", modes[0], modes[1], modes[2], freedBlocks, keptBlocks);
    if (filledByName < 40 || filledGroups < 40 || filledNames < 40 || baited < 40)
        ctx.Fail("paths: filled by name %u, groups %u, names %u, baited %u", filledByName, filledGroups, filledNames,
                 baited);
}

DIFF_TEST(SG_MergedGeometryNode_Faces, 0x34ff60)
{
    Scope scope;
    unsigned ops[6] = {}, hooks[3] = {};
    sgfx::CheckSides(ctx, "faces", 96, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = Make(ctx, original);
        // Write's cGeometryNode part: a key and a held container (nothing to load).
        NodeOf(base)->mKey.type = 0x1000 + rng() % 0x100;
        ++w.container.refs;
        NodeOf(base)->mContainer.mPtr = reinterpret_cast<decltype(NodeOf(base)->mContainer.mPtr)>(&w.container);
        for (int step = 0; step < 16; ++step) {
            const unsigned op = rng() % 6;
            if (!original) ++ops[op];
            const unsigned via = rng() % 6;
            drawfx::Note("op", {op, via});
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            switch (op) {
            case 0: { // QueryInterface
                static constexpr uint32_t kIids[] = {nTSSG::cIMergedGeometryNode::kIid,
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
                                                     0x8fd79c0a,
                                                     0x0fd79c0b};
                const uint32_t iid = kIids[rng() % 14];
                const bool noOut = rng() % 8 == 0;
                void *out = nullptr;
                const uint32_t before = CountOf(base);
                const bool r = FaceAt(base, via)->QueryInterface(iid, noOut ? nullptr : &out);
                drawfx::Note("qi", {iid, uint8_t(r), Ptr(out), CountOf(base) - before});
                // a counted answer given back (the uncounted ones are not)
                if (out && CountOf(base) != before) drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                break;
            }
            case 1: // AddRef / Release through a face
                drawfx::Note("addref", FaceAt(base, via)->AddRef());
                drawfx::Note("release", FaceAt(base, via + 1)->Release());
                break;
            case 2: { // the type info, through the +8 face or the virtual base's thunk
                cPersistTypeInfo info;
                if (via % 2) { // the +8 face's slot 4 called raw: the returned pointer is the out (eax)
                    using TypeInfoFn = cPersistTypeInfo *(__thiscall *)(void *, cPersistTypeInfo *);
                    void *face = PersistFace(base);
                    const TypeInfoFn fn = (*reinterpret_cast<TypeInfoFn *const *>(face))[4];
                    drawfx::Note("type out", uint8_t(fn(face, &info) == &info));
                } else {
                    info = Vbase(base)->GetTypeInfo();
                }
                sgfx::NoteTypeInfo("type", &info);
                if (info.mName) info.mName->Release();
                break;
            }
            case 3: { // Write (the type name it made, released: its delete seen)
                drawfx::gLog.reserve(drawfx::gLog.size() + 64); // no log growth inside the delete window
                shape::DeleteRecorder deletes;
                gWriteDeletes = &deletes;
                deletes.Begin();
                if (via % 2)
                    PersistFace(base)->Write(reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
                else
                    Vbase(base)->Write(reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
                deletes.End();
                gWriteDeletes = nullptr;
                NoteDeletes(deletes, base);
                break;
            }
            case 4: // a listener (the release later tells it)
                NodeOf(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[via % 2]));
                break;
            case 5: { // the hooked entry points direct (the image's code reaches these, our vtables don't)
                using QiFn = bool(__fastcall *)(cMergedGeometryNode *, void *, uint32_t, void **);
                using InfoFn = cPersistTypeInfo *(__fastcall *)(void *, void *, cPersistTypeInfo *);
                using WriteFn = void(__fastcall *)(void *, void *, ifaces::cIGZPersistWriter *);
                void *const persist = PersistFace(base);
                if (!original) ++hooks[via % 3];
                if (via % 3 == 0) {
                    const QiFn fn = original ? ctx.Original<QiFn>(0x34ff60) : &A::QueryInterface;
                    const uint32_t iid = rng() % 2 ? nTSSG::cIMergedGeometryNode::kIid : cISGResource::kIid;
                    void *out = nullptr;
                    const uint32_t before = CountOf(base);
                    const bool r = fn(reinterpret_cast<cMergedGeometryNode *>(base), nullptr, iid, &out);
                    drawfx::Note("hook qi", {iid, uint8_t(r), Ptr(out), CountOf(base) - before});
                    if (out && CountOf(base) != before) drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                } else if (via % 3 == 1) {
                    const InfoFn fn = original ? ctx.Original<InfoFn>(0x3507e0) : &A::GetTypeInfo;
                    cPersistTypeInfo info;
                    drawfx::Note("hook type out", uint8_t(fn(persist, nullptr, &info) == &info));
                    sgfx::NoteTypeInfo("hook type", &info);
                    if (info.mName) info.mName->Release();
                } else {
                    const WriteFn fn = original ? ctx.Original<WriteFn>(0x3508d0) : &A::Write;
                    drawfx::gLog.reserve(drawfx::gLog.size() + 64);
                    shape::DeleteRecorder deletes;
                    gWriteDeletes = &deletes;
                    deletes.Begin();
                    fn(persist, nullptr, reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
                    deletes.End();
                    gWriteDeletes = nullptr;
                    NoteDeletes(deletes, base);
                }
                break;
            }
            }
        }
        NoteWords("after", base);
        Drop(base);
    });
    w.manager.Drop();
    for (unsigned k = 0; k < 6; ++k)
        if (ops[k] < 40) ctx.Fail("op %u hit %u times", k, ops[k]);
    for (unsigned k = 0; k < 3; ++k)
        if (hooks[k] < 40) ctx.Fail("hook entry %u hit %u times", k, hooks[k]);
}

// The paths of a rebuild: 0 no device (index -1), 1 the device not ready, 2 the reset failing, 3 the vertex array's
// Create failing, 4 the index array's, 5 no indices at all, 6 the full fill, 7 no groups, 8 an array's Create throwing
// an int (through the original's frames: its .PAD catch takes char * only, so the test catches it).
DIFF_TEST(SG_MergedGeometryNode_Rebuild, kRebuild)
{
    Scope scope;
    using Rebuild = void(__fastcall *)(cMergedGeometryNode *, void *);
    using MakeBuffers = void(__fastcall *)(cMergedGeometryNode *, void *, uint32_t, uint32_t);
    unsigned paths[9] = {}, direct = 0, rebuilt = 0;
    sgfx::CheckSides(ctx, "rebuild", 720, Build, [&](bool original, std::mt19937 &rng) {
        MakeSources(rng);
        SetFormats(rng);
        const unsigned path = rng() % 9;
        const bool viaRebuild = rng() % 4 != 0;
        if (!original) {
            ++paths[path];
            ++(viaRebuild ? rebuilt : direct);
        }
        drawfx::Note("path", {path, viaRebuild});
        uint8_t *const base = Make(ctx, original);
        if (rng() % 2) NodeOf(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[0]));
        if (rng() % 3 == 0) NodeOf(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[1]));
        const unsigned groups = path == 7 ? 0 : 1 + rng() % 3;
        MakeGroups(base, rng, groups, !viaRebuild);
        Prefill(base, rng);
        if (!viaRebuild) { // the elements FillVertices / FillIndices read, one per group
            cGeometryNode *g = NodeOf(base);
            g->mElements.clear();
            for (unsigned k = 0; k < groups; ++k) {
                cGeometryNodeElement &e = g->mElements.emplace_back();
                e.mFirstIndex = rng() % 64;
                e.mBaseVertex = rng() % 16;
            }
        }
        static constexpr uint32_t kFails[] = {0, 0x100, 0xffffff00};
        static constexpr uint32_t kPasses[] = {1, 0xffffffff, 0x101};
        w.graphics.value[1] = path == 0 ? 0xffffffffu : rng() % 3;
        w.device.value[0] = path == 1 ? kFails[rng() % 3] : kPasses[rng() % 3];
        w.resetAnswer = path == 2 ? kFails[rng() % 3] : kPasses[rng() % 3];
        w.arrays[0].value[0] = path == 3 ? kFails[rng() % 3] : kPasses[rng() % 3];
        w.arrays[1].value[0] = path == 4 ? kFails[rng() % 3] : kPasses[rng() % 3];
        if (path == 5)
            for (cMergedGeometryPiece &s : w.sources) s.mIndices.clear();
        w.arrays[0].value[1] = w.arrays[1].value[1] = 0;
        if (path == 8) w.arrays[rng() % 2].value[1] = 1 + rng() % 0x7fffffff;
        RandomBox(rng, w.boundsFloats);
        w.boundsElsewhere = rng() % 4 == 0;
        w.addGroupAnswer = rng();
        w.copyAnswer = rng();
        NoteAll("before", base);
        sgfx::MarkStep(ctx, "call");
        const bool rebuildDirect = rng() % 2 != 0;
        const uint32_t vertexTotal = rng() % 64, indexTotal = path == 5 ? 0 : rng() % 64;
        try {
            if (viaRebuild) {
                if (rebuildDirect)
                    NodeOf(base)->Rebuild();
                else
                    (original ? ctx.Original<Rebuild>(kRebuild) : &A::Rebuild)(MergedOf(base), nullptr);
            } else {
                drawfx::Note("totals", {vertexTotal, indexTotal});
                (original ? ctx.Original<MakeBuffers>(kMakeDeviceBuffers) : &A::MakeDeviceBuffers)(
                    MergedOf(base), nullptr, vertexTotal, indexTotal);
            }
        } catch (int thrown) { // path 8: not the char * the function catches, so not caught there
            drawfx::Note("thrown", uint32_t(thrown));
        }
        sgfx::MarkStep(ctx, "after");
        NoteAll("after", base);
        Drop(base);
        DropSources();
    });
    w.manager.Drop();
    for (unsigned k = 0; k < 9; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
    if (direct < 40 || rebuilt < 40) ctx.Fail("direct %u, rebuilt %u", direct, rebuilt);
}

DIFF_TEST(SG_MergedGeometryNode_Helpers, 0x34fab0)
{
    Scope scope;
    using Self = cMergedGeometryNode;
    using UpdateBounds = void(__fastcall *)(Self *, void *);
    using UpdateGroup = void(__fastcall *)(Self *, void *, cMergedGeometryGroup *);
    using PassGroups = void(__fastcall *)(Self *, void *, uint32_t *, uint32_t *);
    using FillVertices = void(__fastcall *)(Self *, void *, cMergedGeometryGroup *, uint8_t *, nGZGraphic4::cIVertexFormat *,
                                            uint32_t);
    using FillIndices = void(__fastcall *)(Self *, void *, cMergedGeometryGroup *, uint16_t *, uint32_t);
    unsigned helpers[5] = {};
    sgfx::CheckSides(ctx, "helpers", 384, Build, [&](bool original, std::mt19937 &rng) {
        MakeSources(rng);
        SetFormats(rng);
        const unsigned helper = rng() % 5;
        if (!original) ++helpers[helper];
        drawfx::Note("helper", helper);
        uint8_t *const base = Make(ctx, original);
        Self *const self = MergedOf(base);
        const unsigned groups = 1 + rng() % 3;
        MakeGroups(base, rng, groups, false);
        Prefill(base, rng);
        cGeometryNode *g = NodeOf(base);
        g->mElements.clear();
        for (unsigned k = 0; k < groups; ++k) {
            cGeometryNodeElement &e = g->mElements.emplace_back();
            e.mFirstIndex = rng() % 64;
            e.mBaseVertex = rng() % 16;
        }
        RandomBox(rng, w.boundsFloats);
        w.boundsElsewhere = rng() % 4 == 0;
        w.addGroupAnswer = rng();
        w.copyAnswer = rng();
        const unsigned i = rng() % groups;
        auto it = self->mGroups.begin();
        std::advance(it, i);
        cMergedGeometryGroup *const group = &it->second;
        NoteAll("before", base);
        sgfx::MarkStep(ctx, "call");
        switch (helper) {
        case 0:
            (original ? ctx.Original<UpdateBounds>(0x34fab0) : &A::UpdateBounds)(self, nullptr);
            break;
        case 1:
            (original ? ctx.Original<UpdateGroup>(0x34faf0) : &A::UpdateGroup)(self, nullptr, group);
            break;
        case 2: {
            uint32_t totals[2] = {rng() % 2 ? 0u : rng() % 100, rng() % 2 ? 0u : rng() % 100};
            (original ? ctx.Original<PassGroups>(0x34f5b0) : &A::PassGroups)(self, nullptr, &totals[0], &totals[1]);
            drawfx::Note("totals", {totals[0], totals[1]});
            break;
        }
        case 3: {
            Fake &f = w.formats[rng() % kFormats];
            uint8_t *const lock = w.vertexLock + rng() % 64;
            (original ? ctx.Original<FillVertices>(0x34fdc0) : &A::FillVertices)(
                self, nullptr, group, lock, reinterpret_cast<nGZGraphic4::cIVertexFormat *>(&f), i);
            break;
        }
        case 4:
            (original ? ctx.Original<FillIndices>(0x34fcb0) : &A::FillIndices)(self, nullptr, group, w.indexLock + rng() % 8,
                                                                               i);
            break;
        }
        sgfx::MarkStep(ctx, "after");
        NoteAll("after", base);
        Drop(base);
        DropSources();
    });
    w.manager.Drop();
    for (unsigned k = 0; k < 5; ++k)
        if (helpers[k] < 40) ctx.Fail("helper %u hit %u times", k, helpers[k]);
}

// AddPiece (0x34f0d0): the group found by name without case (or a new empty one), the piece held under its key (the old
// one released only when it differs), and the key and name appended to the names multimap after equal keys.
DIFF_TEST(SG_MergedGeometryNode_AddPiece, 0x34f0d0)
{
    Scope scope;
    using Self = cMergedGeometryNode;
    using AddPiece = void(__fastcall *)(Self *, void *, const void *, cMergedGeometryPiece *, const char *);
    static const char *const kNames[] = {"wall", "WALL", "Floor", "roof", "trim", "", "glass",
                                         "a group name past sixteen", "wall2", "TRIM"};
    unsigned paths[4] = {}; // new group, same piece, null piece, another piece
    sgfx::CheckSides(ctx, "addpiece", 512, Build, [&](bool original, std::mt19937 &rng) {
        MakeSources(rng);
        uint8_t *const base = Make(ctx, original);
        Self *const self = MergedOf(base);
        MakeGroups(base, rng, rng() % 4, false);
        std::vector<const void *> keys;
        for (const auto &g : self->mGroups)
            for (const auto &s : g.second.mSources) keys.push_back(s.first);
        for (unsigned k = rng() % 4; k > 0; --k) {
            const void *const key =
                !keys.empty() && rng() % 2 ? keys[rng() % keys.size()] : reinterpret_cast<const void *>(uintptr_t(rng() % 8));
            self->mNames.emplace(key, std::string(1 + rng() % 20, char('n' + k)));
        }
        unsigned calls = 1 + rng() % 3;
        for (; calls > 0; --calls) {
            const char *const name = kNames[rng() % 10];
            const void *key = !keys.empty() && rng() % 2
                                  ? keys[rng() % keys.size()]
                                  : reinterpret_cast<const void *>(uintptr_t(rng() % 4 ? rng() % 0x100 : rng()));
            cMergedGeometryPiece *piece = nullptr;
            const unsigned kind = rng() % 3;
            auto group = self->mGroups.find(name);
            if (kind == 0) {
                if (group != self->mGroups.end() && !group->second.mSources.empty() && rng() % 2) {
                    auto held = group->second.mSources.begin();
                    std::advance(held, rng() % group->second.mSources.size());
                    key = held->first;
                    piece = held->second.mPtr;
                }
            } else if (kind == 1) {
                piece = &w.sources[rng() % kSources];
            }
            if (!original) {
                if (group == self->mGroups.end()) ++paths[0];
                else if (piece == nullptr) ++paths[2];
                else {
                    auto held = group->second.mSources.find(key);
                    ++paths[held != group->second.mSources.end() && held->second.mPtr == piece ? 1 : 3];
                }
            }
            // the name handed through a buffer of its own: the original keeps no pointer to it
            char text[40];
            std::strcpy(text, name);
            drawfx::Note("call", {uint32_t(reinterpret_cast<uintptr_t>(key)),
                                  piece ? uint32_t(static_cast<TestSource *>(piece) - w.sources) : 0xffffffffu});
            sgfx::NoteText("name", text);
            NoteAll("before", base);
            sgfx::MarkStep(ctx, "call");
            (original ? ctx.Original<AddPiece>(0x34f0d0) : &A::AddPiece)(self, nullptr, key, piece, text);
            std::memset(text, 'x', sizeof text - 1);
            if (group == self->mGroups.end()) {
                // A new group's box and counts are the original's uninitialised stack words (ORIGINAL-BUG, see
                // AddPiece; ours zeroes them): set on both sides here, everything else of the group compared.
                cMergedGeometryGroup &added = self->mGroups.find(name)->second;
                std::memset(&added.mBox, 0xa5, sizeof added.mBox);
                added.mVertexCount = added.mIndexCount = 0xa5a5a5a5u;
            }
            sgfx::MarkStep(ctx, "after");
            NoteAll("after", base);
            for (const auto &n : self->mNames) {
                drawfx::Note("named", {uint32_t(reinterpret_cast<uintptr_t>(n.first)), uint32_t(n.second.size()),
                                       uint32_t(n.second.capacity())});
                sgfx::NoteText("named", n.second.c_str());
            }
        }
        Drop(base);
        DropSources();
    });
    w.manager.Drop();
    for (unsigned k = 0; k < 4; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
}
