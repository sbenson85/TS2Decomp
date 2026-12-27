// nTSSG::cObject's Clone 0x25a180 (bounded-node slot 15, `this` = the object + 0x7c; lane 261126r, src/sg/cObjectSkins.h)
// against the original. The object: 0x180 bytes laid out as cObject (vbptr at +4; its cIObject face fake embedded at
// +0x144, or at +0x170 with a decoy at +0x144), the other words random; now and then `this` is 0x7c (a null object). The
// clone: without a context a real cTransformNode (the node and transform registries scoped, the event manager stood in),
// with one the context's FindClone answers a transform node fake (counted). cTransformNodeImpl::CloneInto 0xa3ae50 is
// stood in on both sides (noting its `this` as an offset into the object, the source, the clone, the clone's Impl as an
// offset into the clone, the mode and the context). Modes 0-3 (2 skips the copy); the iids the transform node's, the
// tree's, the graph's or another. Noted: the out (then released), the fakes' counts, the frees' sizes.
// Narrowing: a context's FindClone always answers a clone (the original reads it unchecked).
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "sg/SGNodeInterfaces.h"
#include "sg/cObjectSkins.h"
#include "sg/cTransformNode.h"
#include "sg/cTransformNodeImpl.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace {

using drawfx::Fake;
using namespace nGZSceneGraph;

constexpr uint32_t kObjectSize = 0x180, kThisFace = 0x144, kMovedFace = 0x170, kAggregateFace = 0x13c;
constexpr uint32_t kNodeFace = 0x7c;

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
    int32_t vbtable[3];
};

struct World {
    Object object;
    Fake face, decoy, context, clone;
    sgfx::Manager manager;
    uint32_t faceAt;
};
World gw;

void __fastcall StandCloneInto(cTransformNodeImpl *self, void *, cICompositionTreeNode *source, cICompositionTreeNode *clone,
                               cTransformNodeImpl *cloneImpl, uint32_t mode, cINodeCloneContext *context)
{
    const uintptr_t object = reinterpret_cast<uintptr_t>(gw.object.bytes);
    const uintptr_t at = reinterpret_cast<uintptr_t>(self);
    drawfx::Note("clone into", {uint32_t(at - object), drawfx::Ptr(source), drawfx::Ptr(clone),
                                uint32_t(reinterpret_cast<uintptr_t>(cloneImpl) - reinterpret_cast<uintptr_t>(clone)), mode,
                                drawfx::Ptr(context)});
}

using CloneFn = void(__fastcall *)(void *, void *, uint32_t, uint32_t, void **, cINodeCloneContext *);

} // namespace

// Verifies (lane 261126r): cObject's Clone 0x25a180.
DIFF_TEST(SG_ObjectSkinsClone, 0x25a180)
{
    World &w = gw;
    shape::StandIn into{0xa3ae50, &cTransformNodeImpl::CloneInto, &StandCloneInto};
    sgfx::RegistryScope node(sgfx::kNodeRegistry);
    sgfx::RegistryScope transform(sgfx::kTransformRegistry);
    unsigned reached[2] = {};
    sgfx::CheckSides(
        ctx, "cObject clone", 600,
        [&](uint32_t seed, drawfx::Cells &cells) {
            sgfx::gPool.Reset(cells);
            sgfx::gReader.Reset();
            sgfx::gWriter.Reset();
            w.manager.Drop();
            w.manager.Use(cells, cTransformNodeBehaviorTraits::kEventManagerCell);
            w.faceAt = (seed & 1) ? kMovedFace : kThisFace;
            w.face.Reset<sgfx::kNode>(100);
            w.decoy.Reset<sgfx::kNode>(101);
            sgfx::MakeNode<sgfx::kTransformNode>(w.clone, 102);
        },
        [&](bool original, std::mt19937 &rng) {
            Object &o = w.object;
            for (uint32_t at = 8; at < kObjectSize; at += 4) *reinterpret_cast<uint32_t *>(o.bytes + at) = uint32_t(rng());
            o.vbtable[0] = -4;
            o.vbtable[1] = int32_t(kAggregateFace) - 4;
            o.vbtable[2] = int32_t(w.faceAt) - 4;
            *reinterpret_cast<const int32_t **>(o.bytes + 4) = o.vbtable;
            w.face.Embed(o.bytes + w.faceAt);
            if (w.faceAt != kThisFace) w.decoy.Embed(o.bytes + kThisFace);
            const bool withContext = rng() % 2;
            if (!original) ++reached[withContext];
            sgfx::MakeCloneContext(w.context, &w.clone);
            const uint32_t mode = rng() % 4;
            static const uint32_t kIids[] = {cITransformNode::kIid, sgfx::kIidTree, sgfx::kIidGraph, 0x12345678};
            const uint32_t iid = kIids[rng() % 4];
            void *const self = rng() % 8 ? static_cast<void *>(o.bytes + kNodeFace) : reinterpret_cast<void *>(uintptr_t(kNodeFace));
            void *out = nullptr;
            difftest::FreeRecorder freed;
            CloneFn fn = original ? ctx.Original<CloneFn>(0x25a180) : reinterpret_cast<CloneFn>(&nTSSG::cObjectSkinBodies::Clone);
            fn(self, nullptr, mode, iid, &out, withContext ? reinterpret_cast<cINodeCloneContext *>(&w.context) : nullptr);
            drawfx::Note("out", {uint32_t(out != nullptr), out ? drawfx::Ptr(out) : 0u});
            if (out) static_cast<cIGZUnknown *>(out)->Release();
            freed.Stop();
            size_t sizes[16];
            const size_t k = freed.SortedSizes(sizes, 16);
            drawfx::Call c;
            c.note = "freed";
            for (size_t i = 0; i < k; ++i) c.words.push_back(uint32_t(sizes[i]));
            drawfx::gLog.push_back(std::move(c));
            drawfx::Note("counts", {uint32_t(w.face.refs), uint32_t(w.decoy.refs), uint32_t(w.context.refs),
                                    uint32_t(w.clone.refs)});
            ++ctx.cases;
        });
    w.manager.Drop();
    if (!reached[0] || !reached[1]) ctx.Fail("a case was never run");
}
