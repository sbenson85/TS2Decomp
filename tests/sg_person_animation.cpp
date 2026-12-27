// Differential tests of nTSSG::cPerson's skeleton (lane 261223zzf; src/sg/cPersonAnimation.cpp): the poses, the morphs, the
// physics of the loose parts, and whether the person is drawn, on a whole person in a drawn world of fakes
// (tests/sg_person_fx.h says what is compared and what is not). SetUpSkeleton is in tests/sg_person_outfit.cpp.
//
// Stood in for on both sides, as they have their own tests: the scene graph's MakeDynamicsBehaviors (0xae5840),
// AttachAnimation (0xae1f50), ShapeRefOfNodeOrSubtree (0xaeba70) and GetDetailObject (0xaead80), and ApplyOutfitMorphs
// (0x3ad940). AnimatedFaceOf (0xae1ed0) runs for real on each side.
//
// Narrowings: the custom choreography queue is always there for PlayIdlePose, and the sim object for PlayNeutralFacePose:
// the game uses them unchecked (0x28c3ee, 0x28c0a2).
#include "sg_person_fx.h"

#include "sg/DetailObject.h"
#include "sg/cPersonInternals.h"
#include "ui/cTSWinSimView.h"

using namespace personfx;

namespace {

struct AnimWorld {
    const char *parts[3];  // AnimNameParts' answers
    uint32_t poses;        // bit n: the n-th request is made
    bool hasBehaviors, attaches, hasShape;
    Fake shape, display;
    Shared behaviors;
};
AnimWorld ga;

uint32_t NameParts(Fake &, const uint32_t *a)
{
    for (unsigned i = 0; i < 3; ++i) reinterpret_cast<cIGZString *>(uintptr_t(a[i]))->FromChar(ga.parts[i]);
    return 0;
}
uint32_t MakeRequest(Fake &, const uint32_t *a)
{
    Note("the pick flag", *reinterpret_cast<const uint32_t *>(uintptr_t(a[15])));
    const bool made = ga.poses & 1;
    ga.poses >>= 1;
    return made ? P(&gw.made.object) : 0;
}
bool __cdecl StandBehaviors(void *skeleton, uint32_t enable, uint32_t freeze, void **out)
{
    Note("MakeDynamicsBehaviors", {Ptr(skeleton), enable & 0xff, freeze & 0xff});
    return ga.hasBehaviors && Give(P(out), ga.behaviors);
}
bool __cdecl StandAttach(void **out, void *target, void *scene, const void *placement, void *animation, int32_t now,
                         int32_t start, float from, float to, uint32_t endMode, uint32_t rank, float weight, void *blend,
                         uint32_t mirrored, uint32_t loops, float rate, float angle,
                         const nGZCompGeom::RigidTransform3 *root, cIGZUnknown *a18, void *a19, uint32_t a20, uint32_t a21)
{
    const auto bits = [](float value) { return std::bit_cast<uint32_t>(value); };
    Note("AttachAnimation", {Ptr(target), Ptr(scene), Ptr(placement), Ptr(animation), uint32_t(now), uint32_t(start),
                             bits(from), bits(to), endMode, rank, bits(weight), Ptr(blend), mirrored & 0xff, loops,
                             bits(rate), bits(angle), Ptr(root), Ptr(a18), Ptr(a19), a20, a21});
    Note("the last one is let go", *out == nullptr);
    return ga.attaches && Give(P(out), gw.dynamics);
}
void *__cdecl StandShapeRef(void *node)
{
    Note("ShapeRefOfNodeOrSubtree", Ptr(node));
    return ga.hasShape ? &ga.shape : nullptr;
}
void __cdecl StandMorphs(int32_t age, uint32_t fitness, nGZSceneDBAnim::cIChoreoQueue *queue)
{
    Note("ApplyOutfitMorphs", {uint32_t(age), fitness, Ptr(queue)});
}
void *__cdecl DisplayList() { return &ga.display; }

struct Stands {
    Services services;
    shape::StandIn behaviors{0xae5840, &nGZSceneGraph::MakeDynamicsBehaviors, &StandBehaviors};
    shape::StandIn attach{0xae1f50, &nGZSceneGraph::AttachAnimation, &StandAttach};
    shape::StandIn shapeRef{0xaeba70, &nGZSceneGraph::ShapeRefOfNodeOrSubtree, &StandShapeRef};
    shape::StandIn detail{0xaead80, &nGZSceneGraph::GetDetailObject, &DisplayList};
    shape::StandIn morphs{0x3ad940, &ApplyOutfitMorphs, &StandMorphs};
};

void DrawAnimation(Rng &rng)
{
    AnimWorld &w = ga;
    static const char *const kPrefixes[] = {"a-", "c-", "p-", "d-", "", "pet-", "Pa-"};
    static const char *const kAges[] = {"", "a-", "p-", "t-", "an age of quite some length-"};
    w.parts[0] = Pick(rng, kPrefixes);
    w.parts[1] = Coin(rng) ? "m-" : "f-";
    w.parts[2] = Pick(rng, kAges);
    w.poses = rng();
    w.hasBehaviors = Often(rng);
    w.attaches = Often(rng);
    w.hasShape = Often(rng);
    w.behaviors.Reset<animfx::kOpaque>(103);
    w.shape.Reset<kShapeRef>(101);
    w.display.Reset<kDisplayList>(102);
    if (Often(rng)) w.shape.AddFace(0x1c585e30, w.shape); // cIRenderableNode
    const uint32_t frame = rng() % 3 ? rng() : 0;
    w.display.Returns(43, frame);
    w.shape.Returns(89, frame - (Often(rng) ? 1 : rng() % 3));
    gw.primary.On(25, &NameParts);
    gw.animatable.On(0, &MakeRequest);
    if (Coin(rng)) Person().mShapeRef.Assign(reinterpret_cast<cIGZUnknown *>(&w.shape));
    else Person().mShapeRef.Assign(nullptr);
}

} // namespace

DIFF_TEST(SG_Person_EnableRootIKTarget, 0x28cd90)
{
    Stands stands;
    const Body body{0x28cd90, &cPersonAdapters::EnableRootIKTarget, kPrimary0, kNoSlot};
    Check(ctx, "EnableRootIKTarget", 100, &DrawAnimation, [&](Rng &rng) {
        body(Often(rng) ? reinterpret_cast<nGZSceneDBAnim::cIChoreoQueue *>(&gw.queue.object) : nullptr);
    });
}

DIFF_TEST(SG_Person_PlayIdlePose, 0x28c300)
{
    Stands stands;
    const Body body{0x28c300, &cPersonAdapters::PlayIdlePose, kPrimary0, 70};
    Check(ctx, "PlayIdlePose", 2000,
          [](Rng &rng) {
              DrawAnimation(rng);
              gw.hasCustomQueue = true;
          },
          [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_PlayNeutralFacePose, 0x28c020)
{
    Stands stands;
    const Body body{0x28c020, &cPersonAdapters::PlayNeutralFacePose, kPrimary0, 71};
    Check(ctx, "PlayNeutralFacePose", 2000,
          [](Rng &rng) {
              DrawAnimation(rng);
              gw.hasPerson = true;
              gw.data[nTSSG::person::kSpeciesData] = uint16_t(rng() % 5);
              if (Coin(rng)) gw.data[nTSSG::person::kAgeData] = uint16_t(rng() % 5);
              if (rng() % 8 == 0) gw.queue.own.Returns(54, 0u);
              if (rng() % 8 == 0) gw.animManager.Returns(14, 0u);
          },
          [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_ApplyMorphs, 0x28bf50)
{
    Stands stands;
    const Body body{0x28bf50, &cPersonAdapters::ApplyMorphs, kPerson0, 9};
    Check(ctx, "ApplyMorphs", 500, &DrawAnimation, [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_RestartQueue, 0x28be70)
{
    Stands stands;
    const Body body{0x28be70, &cPersonAdapters::RestartQueue, kPerson0, 10};
    Check(ctx, "RestartQueue", 500, &DrawAnimation, [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_StartDynamics, 0x28e060)
{
    Stands stands;
    const Body body{0x28e060, &cPersonAdapters::StartDynamics, kPerson0, 11};
    Check(ctx, "StartDynamics", 1000, &DrawAnimation, [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_StopDynamics, 0x28f890)
{
    Stands stands;
    const Body body{0x28f890, &cPersonAdapters::StopDynamics, kPerson0, 12};
    Check(ctx, "StopDynamics", 1000, &DrawAnimation, [&](Rng &) { body(); });
}

DIFF_TEST(SG_Person_IsRendered, 0x28cdf0)
{
    Stands stands;
    const Body body{0x28cdf0, &cPersonAdapters::IsRendered, kPerson0, 20};
    Check(ctx, "IsRendered", 2000, &DrawAnimation, [&](Rng &) { Note("is rendered", body()); });
}
