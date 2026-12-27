// Differential tests of nTSSG::cExplicitShearBoundNode (lane 261126ad, scenegraph SG-LOT): the game's node (operator new
// and its constructor 0x3cffc0, as the fence manager makes them; vtables 0xdbfc54 / 0xdbfd9c) against ours, each side
// building its own nodes. The pilot (sg_transform_pilot.h) drives the trees; the shape and the line are its fakes, so the
// sheared frames 71-75 hand them are noted. Each node gets a random shear through slot 80 (the side's own table) and most
// get the fake shape. The frame helpers 0x3d0030 / 0x3d00d0 are compared on their own, and the constructor, destructor
// and deleting destructor on a node of their own.
// The slots the pilot drives: 71 GetBoundBoxIn 0x3d0340, 72 GetBoundBox 0x3d0480, 73 IntersectsBound 0x3d0170,
// 74 IntersectsLinear 0x3d0200, 75 FirstHitLinear 0x3d0290, 80 SetShear 0x3d0550.
#include "sg/cExplicitShearBoundNode.h"
#include "game/vtable.h"
#include "sg_transform_pilot.h"

#include <cmath>
#include <cstring>

namespace {

using namespace nGZSceneGraph;
using nTSSG::cExplicitShearBoundNode;

constexpr uint32_t kCtor = 0x3cffc0;
constexpr uint32_t kDtor = 0x3cfff0;
constexpr uint32_t kDeleting = 0x3d0010;
constexpr uint32_t kShearFrame = 0x3d0030;
constexpr uint32_t kShearRigid = 0x3d00d0;

difftest::Context *gCtx;

uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}
float Float(uint32_t b)
{
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

// Shears: zero (both signs), small integers, decimals, wide exponents, infinities and the odd NaN.
float Shear(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return rng() % 2 ? 0.0f : -0.0f;
    case 1:
    case 2: return float(int(rng() % 9) - 4);
    case 3:
    case 4: return float(int(rng() % 20001) - 10000) / 1000.0f;
    case 5: return Float((rng() & 0x80000000u) | ((96 + rng() % 64) << 23) | (rng() & 0x7fffff));
    case 6: return rng() % 2 ? Float(0x7f800000) : Float(0xff800000);
    default: return Float(0x7fc00000u | (rng() & 0x803fffffu));
    }
}

void *Filled()
{
    void *const memory = ::operator new(cExplicitShearBoundNode::kSize);
    std::memset(memory, 0xcd, cExplicitShearBoundNode::kSize);
    return memory;
}
void *MakeOriginalAt(void *memory) { return gCtx->Original<void *(__thiscall *)(void *)>(kCtor)(memory); }
void *MakeOurAt(void *memory) { return static_cast<cExplicitShearBoundNode *>(memory)->Construct(); }
cICompositionTreeNode *AsNode(void *p)
{
    return static_cast<cICompositionTreeNode *>(static_cast<cIExplicitBoundNode *>(static_cast<cExplicitBoundNode *>(
        static_cast<cExplicitShearBoundNode *>(p))));
}
cICompositionTreeNode *__cdecl MakeOriginal() { return AsNode(MakeOriginalAt(Filled())); }
cICompositionTreeNode *__cdecl MakeOurs() { return AsNode(MakeOurAt(Filled())); }

// Slot 80 through the node's own table (the image's on the original side).
void SetShear(cICompositionTreeNode *n, float shear)
{
    VirtualCall<void(__thiscall *)(void *, float), 80>(static_cast<cIExplicitBoundNode *>(n), shear);
}

struct Cfg {
    using Interface = cIExplicitBoundNode;
    static constexpr uint32_t kFactory = kCtor;
    static constexpr uint32_t kSize = cExplicitShearBoundNode::kSize;
    static constexpr int kLevel = 2;
    static constexpr uint32_t kIid = cIExplicitBoundNode::kIid;
    static constexpr uint32_t kEventCell = cExplicitBoundNodeBehaviorTraits::kEventManagerCell;
    static constexpr bool kTiedHits = true; // slot 75's hit < t at its boundary
    static sgfx::Factory OriginalFactory(difftest::Context &ctx)
    {
        gCtx = &ctx;
        return &MakeOriginal;
    }
    static cICompositionTreeNode *Create() { return MakeOurs(); }
    static void Prepare(cICompositionTreeNode *n, std::mt19937 &rng);
};
using P = sgtp::Pilot<Cfg>;

void Cfg::Prepare(cICompositionTreeNode *n, std::mt19937 &rng)
{
    SetShear(n, Shear(rng));
    if (rng() % 4) static_cast<cIExplicitBoundNode *>(n)->SetShape(reinterpret_cast<nGZCompGeom::cIShape *>(&P::w.parts.shape));
}

using ShearFrameFn = void(__cdecl *)(const AffineTransform3 *, float, AffineTransform3 *);
using ShearRigidFn = void(__cdecl *)(const cRigidTransform *, float, AffineTransform3 *);

float Num(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0:
    case 1: return float(int(rng() % 9) - 4);
    case 2:
    case 3: return float(int(rng() % 20001) - 10000) / 100.0f;
    case 4: return Float((rng() & 0x80000000u) | ((100 + rng() % 56) << 23) | (rng() & 0x7fffff));
    default: return rng() % 16 ? 0.5f : Float(0x7fc00000u | (rng() & 0x803fffffu));
    }
}

} // namespace

DIFF_TEST(SG_ExplicitShearBoundNode_Factory, kCtor) { P::Factory(ctx); }
DIFF_TEST(SG_ExplicitShearBoundNode_Slots, 0x3d0340) { P::Slots(ctx); }
DIFF_TEST(SG_ExplicitShearBoundNode_Events, kCtor) { P::Events(ctx); }
DIFF_TEST(SG_ExplicitShearBoundNode_Persist, kCtor) { P::Persist(ctx); }

// 0x3d0030 and 0x3d00d0 on their own: random frames (every flag combination, so the scale is taken out or not) and rigid
// transforms, random shears; the output frame (all 13 words, over guards) compared bit for bit, written apart from the
// input and (the frame helper) over it.
DIFF_TEST(SG_ExplicitShearBoundNode_ShearFrames, kShearFrame)
{
    const ShearFrameFn frameFn[2] = {ctx.Original<ShearFrameFn>(kShearFrame), &cExplicitShearBoundNode::ShearFrame};
    const ShearRigidFn rigidFn[2] = {ctx.Original<ShearRigidFn>(kShearRigid), &cExplicitShearBoundNode::ShearRigid};
    std::mt19937 rng(0x3d0030);
    unsigned failures = 0, scaled = 0, over = 0;
    struct alignas(16) Block {
        uint32_t guard0;
        AffineTransform3 in;
        uint32_t guard1;
        AffineTransform3 out;
        uint32_t guard2;
    };
    for (unsigned i = 0; i < 6000 && failures < 10; ++i) {
        Block b[2];
        std::memset(&b[0], 0x5c, sizeof(Block));
        b[0].in.mFlags = rng() % 8 ? (rng() & 0x1f) : rng();
        for (float &m : b[0].in.mMatrix) m = Num(rng);
        for (float &o : b[0].in.mOffset) o = Num(rng);
        b[1] = b[0];
        const float shear = Shear(rng);
        const bool inPlace = rng() % 4 == 0;
        for (unsigned s = 0; s < 2; ++s) frameFn[s](&b[s].in, shear, inPlace ? &b[s].in : &b[s].out);
        ++ctx.cases;
        scaled += (b[0].in.mFlags & 4) != 0;
        over += inPlace;
        if (std::memcmp(&b[0], &b[1], sizeof(Block)) != 0) {
            ctx.Fail("ShearFrame case %u (flags %08x, shear %08x, %s): differs", i, b[0].in.mFlags, Bits(shear),
                     inPlace ? "in place" : "apart");
            ++failures;
        }
    }
    for (unsigned i = 0; i < 6000 && failures < 10; ++i) {
        struct alignas(16) RigidBlock {
            cRigidTransform in;
            uint32_t guard0;
            AffineTransform3 out;
            uint32_t guard1;
        } b[2];
        std::memset(&b[0], 0x5c, sizeof(RigidBlock));
        for (float &v : b[0].in.mValues) v = Num(rng);
        if (rng() % 2) { // unit quaternions as well
            float *q = b[0].in.mValues + 3;
            const float len = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
            if (len > 0.0f && std::isfinite(len))
                for (unsigned k = 0; k < 4; ++k) q[k] /= len;
        }
        b[1] = b[0];
        const float shear = Shear(rng);
        for (unsigned s = 0; s < 2; ++s) rigidFn[s](&b[s].in, shear, &b[s].out);
        ++ctx.cases;
        if (std::memcmp(&b[0], &b[1], sizeof(RigidBlock)) != 0) {
            ctx.Fail("ShearRigid case %u (shear %08x): differs", i, Bits(shear));
            ++failures;
        }
    }
    std::printf("  shear frames: flag 4 in %u, in place %u\n", scaled, over);
    if (scaled < 1500 || over < 1000) ctx.Fail("too few scaled or in-place cases");
}

// The constructor (made in place, returns this, the node's words and its own), then the end: Release, the destructor
// 0x3cfff0 and a delete, or the deleting destructor 0x3d0010 with bit 0 set or clear (returns this; the sizes freed).
DIFF_TEST(SG_ExplicitShearBoundNode_Construct, kCtor)
{
    gCtx = &ctx;
    P::Registries registries;
    sgfx::CheckSides(ctx, "construct", 128, P::Build, [&](bool original, std::mt19937 &rng) {
        void *const memory = Filled();
        void *const made = original ? MakeOriginalAt(memory) : MakeOurAt(memory);
        drawfx::Note("in place", uint8_t(made == memory));
        cICompositionTreeNode *const n = AsNode(made);
        drawfx::Note("count", P::CountOf(n));
        n->AddRef();
        sgfx::Nodes &ns = P::w.nodes;
        ns.at[0] = n;
        ns.count = 1;
        ns.size = Cfg::kSize;
        drawfx::AddRange(n, Cfg::kSize, sgfx::kNodeTag);
        ns.NoteWords("new node", 0b101);
        ns.NoteShape("new node");
        const float shear = Shear(rng);
        SetShear(n, shear);
        ns.NoteWords("sheared", 0b101);
        ns.count = 0;
        const unsigned end = rng() % 4;
        drawfx::Note("end", end);
        difftest::FreeRecorder freed;
        switch (end) {
        case 0: n->Release(); break;
        case 1:
            if (original) gCtx->Original<void(__thiscall *)(void *)>(kDtor)(made);
            else static_cast<cExplicitShearBoundNode *>(made)->Destruct();
            ::operator delete(made);
            break;
        default: {
            const uint32_t flags = end == 2 ? 1 : 0;
            void *const back = original ? gCtx->Original<void *(__thiscall *)(void *, uint32_t)>(kDeleting)(made, flags)
                                        : static_cast<cExplicitShearBoundNode *>(made)->DeletingDestructor(flags);
            drawfx::Note("returns this", uint8_t(back == made));
            if (!flags) ::operator delete(made);
            break;
        }
        }
        freed.Stop();
        size_t sizes[16];
        const size_t count = freed.SortedSizes(sizes, 16);
        drawfx::Call c;
        c.note = "freed";
        for (size_t i = 0; i < count; ++i) c.words.push_back(uint32_t(sizes[i]));
        drawfx::gLog.push_back(std::move(c));
    });
    P::w.manager.Drop();
}
