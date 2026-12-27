// Differential test for nTSSG::cAnimatable's request rebinding (primary slot 19, 0x270fb0; src/sg/AnimatableRebind.cpp).
// Hook shape: the original runs on the same object image and fakes as ours (tests/sg_animatable_update_fx.h, rebind).
//
// Compared after each run: the event log (every call with its arguments; AddTarget's transform and GrowByShapeBounds'
// box by their words), the object's words, the fakes, the references and the cells.
//
// Narrowings (docs/lane/test.md): FindExtension always writes the queue (the original uses it unchecked when it queues a
// request again; an animatable object always has one); the multi-tile query always writes its reference (used unchecked;
// a multi-tile object always has its host chain); the state service is always there (the camera path reads it
// unchecked; it exists from startup). The request list stays 0..3 long (Count is the list's size). No throw path.
#include "sg_animatable_update_fx.h"

#include "free_recorder.h"

namespace {

using namespace animupd;
using rebind::gR;
using rebind::ObjectDraw;
using rebind::RequestDraw;
using nTSSG::animatable_faces::cAnimatableAdapters;

void DrawRequest(std::mt19937 &gen, RequestDraw &d)
{
    d.choreo = gen() % 6 != 0;
    d.animQi = Pick(gen, {1, 1, 1, 1, 0, 0x100});
    d.animWritten = (d.animQi & 0xff) || gen() % 3 == 0;
    // The pair's id: an object's (positive), none, the object itself (-1), other negatives.
    d.pairId = Pick(gen, {1, 2, 3, 5, 0x7fffffffu, 0, 0xffffffffu, 0xffffffffu, 0xfffffffeu, 0x80000000u});
    d.tag = gen();
    d.transform54 = gen();
    d.lookAtQi = Pick(gen, {0, 1, 0x100});
    d.lookAtWritten = gen() % 2;
    for (uint32_t &w : d.transform) w = FloatBits(gen);
    // The target: the camera (-1), none (0), an object's id, other negatives.
    d.int7C = Pick(gen, {0xffffffffu, 0xffffffffu, 0, 0, 1, 2, 3, 6, 0xfffffffeu, 0x80000000u});
    // The request's kind: aimed at the owner (8, and 8 only in its low byte) or not.
    d.int50 = Pick(gen, {8, 8, 0x108, 0, 7, 9, gen()});
    // The point word: kind in bits 12..15 (0..3 the points, 4..15 none) with junk above, the index below.
    const uint32_t kind = Pick(gen, {0, 0, 1, 1, 2, 2, 3, 3, 4, 5, 15});
    const uint32_t index = Pick(gen, {0, 1, 2, 3, 0xfff, 0x800, gen() & 0xfff});
    d.int9C = (gen() & 0xffff0000u) | kind << 12 | index;
    d.node = gen() % 3 == 0 ? 0u : gen() | 1u;
}

void DrawObject(std::mt19937 &gen, ObjectDraw &d)
{
    d.multi = Pick(gen, {0, 0, 1, 0x100});
    d.host = gen() % 4;
    d.queryModel = Pick(gen, {1, 1, 0, 0x100});
    d.queryWritten = (d.queryModel & 0xff) || gen() % 3 == 0;
    d.findModel = Pick(gen, {1, 1, 1, 0, 0x100});
    d.findWritten = (d.findModel & 0xff) || gen() % 3 == 0;
    // The point counts against the index: none, one, around the drawn indices, negative.
    d.joints = Pick(gen, {0, 1, 2, 3, 4, 0x1000, 0xffffffffu, 0x80000000u});
    d.bones = Pick(gen, {0, 1, 2, 3, 4, 0x1000, 0xffffffffu, 0x80000000u});
    d.slots = Pick(gen, {0, 1, 2, 3, 4, 0x1000, 0xffffffffu, 0x80000000u});
    d.key = gen();
    d.named = gen() % 4;
    d.pointName = gen() % 3;
    d.posStatic = gen() % 2;
    for (uint32_t &w : d.pos) w = FloatBits(gen);
}

void DrawCase(std::mt19937 &gen)
{
    rebind::Draw &d = gR;
    d.count = Pick(gen, {0, 1, 2, 3, 3, 3});
    d.queueAnswer = Pick(gen, {0, 1, 0x100});
    d.owner92 = gen();
    for (RequestDraw &r : d.r) DrawRequest(gen, r);
    for (ObjectDraw &o : d.o) DrawObject(gen, o);
    for (uint32_t &f : d.find) f = gen() % 4;
    for (uint32_t &w : d.box) w = FloatBits(gen);
    d.tagged = gen() % 3 != 0;
    d.pointNode = gen() % 4 != 0;
    d.cameraNode = gen() % 4 != 0;
    d.parent = gen() % 4 != 0;
    d.tick = gen();
    gD.channelOwner = gen() % 4 != 0;
}

} // namespace

// 0x270fb0 RebindRequests: 0..3 requests, each with or without a choreography request, an animation (true only in a
// high byte, written or not); the pair's id positive (found or not, model or not, tagged node or not), -1, 0 or other
// negatives; a look-at or not; the target the camera (node or not), the owner (8 in the kind, also with junk), an object
// by id (none, one of two, the owner) or none; multi-tile or not (host none, an object, the owner); the model found or
// not; the point kind 0 (the box), 1..3 (index below, at and past the count, negative counts; named or not, empty or
// long names; static or scratch positions) or none; the target's node none (a look-at ended, the channel owner or not);
// the animation's node set or not.
DIFF_TEST(sg_animatable_rebind, 0x270fb0)
{
    rebind::Fixture fixture;
    using Fn = void(__thiscall *)(void *);
    auto original = ctx.Original<Fn>(0x270fb0);
    gEv.reserve(1 << 14);
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x270fb0u);
        DrawCase(gen);
        uint8_t start[kObjectSize];
        for (uint8_t &byte : start) byte = uint8_t(gen());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            rebind::Start(start);
            ctx.Mark(side ? "ours" : "original");
            // The block balance of the call: the point's name is a local string (a long one on the heap, filled by
            // the name lookup) that the body must free.
            difftest::AllocationCounter heap;
            if (side == 0) original(gObject);
            else cAnimatableAdapters::RebindRequests(gObject, nullptr);
            heap.Stop();
            Blob b = gEv;
            b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Bytes()));
            rebind::Capture(b);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], "rebind", seed);
    }
}
