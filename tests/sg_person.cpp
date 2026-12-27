// Differential tests of cPerson's vtordisp thunks onto bodies we have (lanes 261205d, 261206n): 0x28df5c, 0x28d14c,
// 0x28ac7b, 0x28cace, 0x28fb62, 0x28e20b and the cIObject face's MakeIterator44 thunk 0x28afd6. The class itself is
// tested in tests/sg_person_class.cpp, sg_person_outfit.cpp, sg_person_animation.cpp and sg_person_scene.cpp.
//
// Each thunk runs with its body stood in on both sides (the image's and ours): the stand-in logs `this` relative to the
// buffer and its arguments and returns a drawn value. The vtordisp d (signed, -16 to 16) is stored at face - 4 and the
// face is the body's this + N + d. The original thunk and our forwarder must give the body the same `this` and
// arguments and hand back its return.
#include "code_patch.h"
#include "difftest.h"
#include "sg/cPersonAdapters.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

using namespace nTSSG;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cRigidTransform;

namespace {

uintptr_t gBase = 0; // the buffer the current side runs on

uint32_t Rel(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p) - gBase); }

struct Log {
    uint32_t calls = 0, self = ~0u, a0 = ~0u, a1 = ~0u, a2 = ~0u;
    bool operator==(const Log &) const = default;
};
Log gLog;
uint32_t gRet = 0;

using QIFn = bool(__fastcall *)(void *, void *, uint32_t, void **);

bool __fastcall StandQI(void *self, void *, uint32_t iid, void **out)
{
    ++gLog.calls;
    gLog.self = Rel(self);
    gLog.a0 = iid;
    gLog.a1 = uint32_t(reinterpret_cast<uintptr_t>(out));
    return gRet & 1;
}
uint32_t __fastcall StandCount(void *self, void *)
{
    ++gLog.calls;
    gLog.self = Rel(self);
    return gRet;
}
cIAnimRequest *__fastcall StandRequestAt(void *self, void *, int32_t index)
{
    ++gLog.calls;
    gLog.self = Rel(self);
    gLog.a0 = uint32_t(index);
    return reinterpret_cast<cIAnimRequest *>(uintptr_t(gRet));
}
void *__fastcall StandIterator44(void *self, void *, void *out, uint32_t a, const void *filter)
{
    ++gLog.calls;
    gLog.self = Rel(self);
    gLog.a0 = uint32_t(reinterpret_cast<uintptr_t>(out));
    gLog.a1 = a;
    gLog.a2 = uint32_t(reinterpret_cast<uintptr_t>(filter));
    return reinterpret_cast<void *>(uintptr_t(gRet));
}
void __fastcall StandRemoveExtension(void *self, void *, cIExtension *extension)
{
    ++gLog.calls;
    gLog.self = Rel(self);
    gLog.a0 = uint32_t(reinterpret_cast<uintptr_t>(extension));
}
cRigidTransform *__fastcall StandTransform(void *self, void *, cRigidTransform *out)
{
    ++gLog.calls;
    gLog.self = Rel(self);
    gLog.a0 = uint32_t(reinterpret_cast<uintptr_t>(out));
    return reinterpret_cast<cRigidTransform *>(uintptr_t(gRet));
}

constexpr uint32_t kBodyAt = 0x40; // the body's `this` in the buffer

// Runs `call(face)` on both sides for drawn vtordisps; the return (masked to `retMask`) and the body's log must match.
template <class Call>
void RunThunk(difftest::Context &ctx, const char *name, uint32_t n, uint32_t seed, uint32_t retMask, Call call)
{
    static const int32_t kDisplacements[] = {0, 4, 8, 16, -4, -8, -16};
    std::mt19937 rng(seed);
    for (int trial = 0; trial < 1000; ++trial) {
        const int32_t d = kDisplacements[rng() % 7];
        gRet = uint32_t(rng());
        const uint32_t a0 = uint32_t(rng()), a1 = uint32_t(rng());
        Log logs[2];
        uint32_t rets[2];
        std::vector<uint8_t> bufs[2];
        for (int side = 0; side < 2; ++side) {
            bufs[side].assign(kBodyAt + n + 0x40, 0xcd);
            uint8_t *face = bufs[side].data() + kBodyAt + n + d;
            std::memcpy(face - 4, &d, 4);
            gBase = reinterpret_cast<uintptr_t>(bufs[side].data());
            gLog = {};
            rets[side] = call(side == 0, face, a0, a1) & retMask;
            logs[side] = gLog;
        }
        ++ctx.cases;
        if (rets[0] != rets[1]) ctx.Fail("%s d %d: return 0x%x vs 0x%x", name, d, rets[0], rets[1]);
        if (!(logs[0] == logs[1]))
            ctx.Fail("%s d %d: body called %u/%u times, this 0x%x vs 0x%x", name, d, logs[0].calls, logs[1].calls,
                     logs[0].self, logs[1].self);
        if (logs[0].self != kBodyAt) ctx.Fail("%s d %d: the original's body this 0x%x", name, d, logs[0].self);
        if (bufs[0] != bufs[1]) ctx.Fail("%s d %d: buffer differs", name, d);
    }
}

} // namespace

DIFF_TEST(SG_Person_QueryInterfaceThunk, 0x28df5c)
{
    shape::StandIn body(0x28df70, &cPersonAdapters::QueryInterface, &StandQI);
    const QIFn orig = ctx.Original<QIFn>(0x28df5c);
    RunThunk(ctx, "QueryInterface", 0x384, 0x28df5c, 0xff, [&](bool o, void *face, uint32_t iid, uint32_t out) {
        void **p = reinterpret_cast<void **>(uintptr_t(out));
        return uint32_t(o ? orig(face, nullptr, iid, p) : cPersonThunkAdapters::QueryInterface::Call(face, nullptr, iid, p));
    });
}

DIFF_TEST(SG_Person_CountThunk, 0x28d14c)
{
    shape::StandIn body(0x2721e0, &animatable_faces::cAnimatableAdapters::Count, &StandCount);
    using Fn = uint32_t(__fastcall *)(void *, void *);
    const Fn orig = ctx.Original<Fn>(0x28d14c);
    RunThunk(ctx, "Count", 0x1e0, 0x28d14c, ~0u, [&](bool o, void *face, uint32_t, uint32_t) {
        return o ? orig(face, nullptr) : cPersonThunkAdapters::Count::Call(face, nullptr);
    });
}

DIFF_TEST(SG_Person_RequestAtThunk, 0x28ac7b)
{
    shape::StandIn body(0x26d530, &animatable_faces::cAnimatableAdapters::RequestAt, &StandRequestAt);
    using Fn = cIAnimRequest *(__fastcall *)(void *, void *, int32_t);
    const Fn orig = ctx.Original<Fn>(0x28ac7b);
    RunThunk(ctx, "RequestAt", 0x1e0, 0x28ac7b, ~0u, [&](bool o, void *face, uint32_t index, uint32_t) {
        const int32_t i = int32_t(index);
        return uint32_t(reinterpret_cast<uintptr_t>(o ? orig(face, nullptr, i)
                                                       : cPersonThunkAdapters::RequestAt::Call(face, nullptr, i)));
    });
}

DIFF_TEST(SG_Person_RemoveExtensionThunk, 0x28e20b)
{
    shape::StandIn body(0x264320, &object_templates::cObjectTemplateAdapters::GraphRemoveExtension,
                        &StandRemoveExtension);
    using Fn = void(__fastcall *)(void *, void *, cIExtension *);
    const Fn orig = ctx.Original<Fn>(0x28e20b);
    RunThunk(ctx, "RemoveExtension", 0x314, 0x28e20b, 0, [&](bool o, void *face, uint32_t extension, uint32_t) {
        cIExtension *e = reinterpret_cast<cIExtension *>(uintptr_t(extension));
        o ? orig(face, nullptr, e) : cPersonThunkAdapters::RemoveExtension::Call(face, nullptr, e);
        return 0u;
    });
}

DIFF_TEST(SG_Person_GetWorldTransformThunk, 0x28cace)
{
    shape::StandIn body(0x25cd00, &object_templates::cObjectTemplateAdapters::BoundedGetWorldTransform,
                        &StandTransform);
    using Fn = cRigidTransform *(__fastcall *)(void *, void *, cRigidTransform *);
    const Fn orig = ctx.Original<Fn>(0x28cace);
    RunThunk(ctx, "GetWorldTransform", 0x314, 0x28cace, ~0u, [&](bool o, void *face, uint32_t out, uint32_t) {
        cRigidTransform *p = reinterpret_cast<cRigidTransform *>(uintptr_t(out));
        return uint32_t(reinterpret_cast<uintptr_t>(o ? orig(face, nullptr, p)
                                                       : cPersonThunkAdapters::GetWorldTransform::Call(face, nullptr, p)));
    });
}

// The local-transform body (cIObject slot 53) behind its vtordisp thunk.
DIFF_TEST(SG_Person_GetLocalTransformThunk, 0x28fb62)
{
    shape::StandIn body(0x267740, &object_templates::cObjectTemplateAdapters::TransformGetLocalTransform,
                        &StandTransform);
    using Fn = cRigidTransform *(__fastcall *)(void *, void *, cRigidTransform *);
    const Fn orig = ctx.Original<Fn>(0x28fb62);
    RunThunk(ctx, "GetLocalTransform", 0x314, 0x28fb62, ~0u, [&](bool o, void *face, uint32_t out, uint32_t) {
        cRigidTransform *p = reinterpret_cast<cRigidTransform *>(uintptr_t(out));
        return uint32_t(reinterpret_cast<uintptr_t>(o ? orig(face, nullptr, p)
                                                       : cPersonThunkAdapters::GetLocalTransform::Call(face, nullptr, p)));
    });
}

// The composition-tree iterator builder (cIObject slot 44, body 0x259bc0) behind its vtordisp thunk; the filter
// pointer is drawn from the two arguments so all three reach the body.
DIFF_TEST(SG_Person_MakeIterator44Thunk, 0x28afd6)
{
    shape::StandIn body(0x259bc0, &object_templates::cObjectTemplateAdapters::TreeMakeIterator44, &StandIterator44);
    using Fn = void *(__fastcall *)(void *, void *, void *, uint32_t, const void *);
    const Fn orig = ctx.Original<Fn>(0x28afd6);
    RunThunk(ctx, "MakeIterator44", 0x314, 0x28afd6, ~0u, [&](bool o, void *face, uint32_t out, uint32_t a) {
        void *p = reinterpret_cast<void *>(uintptr_t(out));
        const void *filter = reinterpret_cast<const void *>(uintptr_t(out ^ (a * 0x9e3779b9u)));
        return uint32_t(reinterpret_cast<uintptr_t>(
            o ? orig(face, nullptr, p, a, filter) : cPersonThunkAdapters::MakeIterator44::Call(face, nullptr, p, a, filter)));
    });
}
