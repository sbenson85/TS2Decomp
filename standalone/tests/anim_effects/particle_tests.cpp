// The particle effect: emitters, lifetimes, forces, the terrain, stopping and restarting. The effect is stepped through
// its own vtable slot with a renderable that is in no scene.
#include "tests/anim_effects/support.h"

#include "ts/ParticleMath.h"
#include "ts/cTSParticlesDescription.h"
#include "ts/cTSParticlesEffect.h"
#include "ts/cTSParticlesRenderable.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstring>
#include <new>
#include <vector>

namespace golden {
namespace {

using fxtest::Near;

constexpr float kStep = 0.0625f;

// A level ground at height 0 over (0, 100) x (0, 100).
class Ground final : public cITSParticleSurface {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void GetBounds(float *a, float *b, float *c, float *d) override { *a = *b = 0, *c = *d = 100; }
    bool Contains(float, float) override { return true; }
    float GetHeight(float, float) override { return 0; }
    fx::Vector3 *GetNormal(fx::Vector3 *out, float, float) override
    {
        *out = {0, 0, 1};
        return out;
    }
    float GetBaseHeight() override { return 0; }
};

// A point source, particles moving along +x at 4 units a second, living 1 second, 32 a second.
struct Description : cTSParticlesDescription {
    Description()
    {
        mLife = {1, 1};
        mRate.SetConstant(32);
        mSourceMin = mSourceMax = {0, 0, 0};
        mDirectionMin = mDirectionMax = {1, 0, 0};
        mEmitVolume = {4, 4};
    }
};

struct Sim {
    cTSParticlesSettings settings{};
    cTSParticlesEffect *effect;
    int32_t stats[8] = {};

    explicit Sim(cTSParticlesDescription &d, uint32_t seed = 1234)
        : effect(static_cast<cTSParticlesEffect *>(cTSParticlesEffect::Create(&d)))
    {
        fx::GameRandom().Seed(seed);
        effect->AddRef();
        settings.mRateFactor = settings.mSizeFactor = 1;
        effect->mSettings = &settings;
        effect->mVisible = false;
        effect->mRenderable.Assign(new (std::nothrow) nGZSceneGraph::cTSParticlesRenderable(effect));
        effect->Prepare();
    }
    ~Sim()
    {
        effect->mStopMode = 1;
        effect->ClearParticles();
        effect->Release();
    }
    Sim(const Sim &) = delete;
    Sim &operator=(const Sim &) = delete;
    void Run(int steps, float dt = kStep)
    {
        for (int i = 0; i < steps; ++i) effect->AddToScene(std::bit_cast<void *>(dt), stats);
    }
    int Count() const { return effect->mCount; }
    std::vector<cTSParticle> Particles() const
    {
        std::vector<cTSParticle> all;
        for (const cTSParticle *p : effect->mParticles) all.push_back(*p);
        return all;
    }
    // Every particle's age, motion and looks, bit for bit. Fields the description does not use keep what the pooled
    // slot held before, and are not compared.
    bool Same(const Sim &other) const
    {
        const auto a = Particles(), b = other.Particles();
        if (a.size() != b.size()) return false;
        const auto bits = [](const auto &x, const auto &y) { return std::memcmp(&x, &y, sizeof x) == 0; };
        for (size_t i = 0; i < a.size(); ++i)
            if (!bits(a[i].mAge, b[i].mAge) || !bits(a[i].mLife, b[i].mLife) || !bits(a[i].mPosition, b[i].mPosition) ||
                !bits(a[i].mVelocity, b[i].mVelocity) || !bits(a[i].mSize, b[i].mSize) || !bits(a[i].mColor, b[i].mColor) ||
                !bits(a[i].mAlpha, b[i].mAlpha))
                return false;
        return true;
    }
};

void ContinuousEmission(Test &test)
{
    Description d;
    Sim sim(d);
    sim.effect->Start(0);
    test.True("running", sim.effect->IsRunning());
    sim.Run(1);
    test.Equal("two in the first step", sim.Count(), 2);
    sim.Run(7);
    test.Equal("half a second", sim.Count(), 16);
}

void KillOnExpiry(Test &test)
{
    Description d;
    Sim sim(d);
    sim.effect->Start(0);
    sim.Run(32);
    // Ages are a 32nd of a second apart, and the one that reaches its life of 1 is gone.
    test.Equal("the oldest die as new ones come", sim.Count(), 31);
    float oldest = 0;
    for (const cTSParticle &p : sim.Particles()) oldest = (std::max)(oldest, p.mAge);
    test.True("nobody past its life", oldest < 1.0f);
    sim.Run(32);
    test.Equal("steady", sim.Count(), 31);
}

void SoftStop(Test &test)
{
    Description d;
    Sim sim(d);
    sim.effect->Start(0);
    sim.Run(8);
    sim.effect->Stop(0);
    test.True("still running", sim.effect->IsRunning());
    sim.Run(1);
    test.Equal("no new particles", sim.Count(), 16);
    sim.Run(16);
    test.Equal("all expired", sim.Count(), 0);
    test.True("then not running", !sim.effect->IsRunning());
}

void HardStop(Test &test)
{
    Description d;
    Sim sim(d);
    sim.effect->Start(0);
    sim.Run(8);
    sim.effect->Stop(1);
    test.Equal("cleared", sim.Count(), 0);
    test.True("not running", !sim.effect->IsRunning());
    test.True("list empty", sim.effect->mParticles.empty());
}

void RestartedEffectRepeats(Test &test)
{
    Description d;
    d.mLife = {0.5f, 1.5f};
    d.mDirectionMin = {-1, -1, 0};
    d.mDirectionMax = {1, 1, 1};
    d.mEmitVolume = {1, 5};
    Sim reused(d, 5);
    reused.effect->Start(0);
    reused.Run(13);
    reused.effect->Stop(1);
    fx::GameRandom().Seed(99);
    reused.effect->Start(0);
    reused.Run(20);
    Sim first(d, 99);
    first.effect->Start(0);
    first.Run(20);
    test.True("particles", first.Count() > 10);
    test.True("same particles after a restart", first.Same(reused));
}

void SeedDecides(Test &test)
{
    Description d;
    d.mDirectionMin = {-1, -1, -1};
    d.mDirectionMax = {1, 1, 1};
    std::vector<cTSParticle> runs[3];
    const uint32_t seeds[3] = {7, 7, 8};
    for (int i = 0; i < 3; ++i) {
        Sim sim(d, seeds[i]);
        sim.effect->Start(0);
        sim.Run(8);
        runs[i] = sim.Particles();
    }
    test.Equal("equal counts", runs[0].size(), runs[1].size());
    test.Equal("same seed, same velocity", runs[0].at(3).mVelocity.x, runs[1].at(3).mVelocity.x);
    test.True("another seed differs", runs[0].at(3).mVelocity.x != runs[2].at(3).mVelocity.x);
}

void StraightMotion(Test &test)
{
    Description d;
    Sim sim(d);
    sim.effect->Start(0);
    sim.Run(8);
    for (const cTSParticle &p : sim.Particles()) {
        Near(test, "speed kept", p.mVelocity.x, 4);
        Near(test, "position is speed times age", p.mPosition.x, 4 * p.mAge, 1e-4);
    }
}

void Gravity(Test &test)
{
    Description d;
    d.mForce = {0, 0, -8};
    Sim sim(d);
    sim.effect->Start(0);
    sim.Run(8);
    for (const cTSParticle &p : sim.Particles()) {
        Near(test, "falling speed", p.mVelocity.z, -8 * p.mAge, 1e-4);
        Near(test, "fall", p.mPosition.z, -4 * p.mAge * p.mAge, 1e-3);
    }
}

void Drag(Test &test)
{
    Description d, slowed;
    slowed.mDrag = 0.5f;
    Sim free(d), damped(slowed);
    free.effect->Start(0);
    damped.effect->Start(0);
    free.Run(8);
    damped.Run(8);
    const auto slow = damped.Particles();
    test.True("slower", slow.at(0).mVelocity.x < free.Particles().at(0).mVelocity.x);
    test.True("not stopped", slow.at(0).mVelocity.x > 2);
    test.True("older are slower", slow.front().mVelocity.x < slow.back().mVelocity.x);
}

void Attractor(Test &test)
{
    Description d;
    d.mDirectionMin = d.mDirectionMax = {0, 1, 0};
    d.mAttractors.resize(1);
    d.mAttractors[0].SetCentre({10, 0, 0});
    d.mAttractors[0].SetStrength(20); // the range its curve covers
    cTSEffectCurve pull;
    pull.SetValues({20});
    d.mAttractors[0].SetCurve(pull);
    d.mFlags = ParticleFlags::kAttractor;
    Sim sim(d);
    sim.effect->Start(0);
    sim.Run(8);
    const auto all = sim.Particles();
    test.True("pulled toward the centre", all.at(0).mPosition.x > 0.5f);
    test.True("pulled further with age", all.front().mPosition.x > all.back().mPosition.x);
}

void Wind(Test &test)
{
    Description d;
    d.mFlags = ParticleFlags::kRandomWalk;
    d.mDirectionMin = d.mDirectionMax = {0, 0, 1};
    Sim sim(d, 77);
    sim.effect->Start(0);
    sim.Run(16);
    const fx::Vector3 w = sim.effect->mWind;
    Near(test, "gust strength is the walk's", std::sqrt(w.x * w.x + w.y * w.y + w.z * w.z), 50, 1e-3);
    float drift = 0;
    for (const cTSParticle &p : sim.Particles())
        drift = (std::max)(drift, std::fabs(p.mVelocity.x) + std::fabs(p.mVelocity.y));
    test.True("particles drift", drift > 1);
    Sim again(d, 77);
    again.effect->Start(0);
    again.Run(16);
    test.True("same seed, same drift", sim.Same(again));
}

// Particles thrown straight down from height 1 over the ground.
struct Falling {
    Description d;
    Ground ground;
    Falling(float bounce)
    {
        d.mFlags = ParticleFlags::kTerrainCollide;
        d.mBounce = bounce;
        d.mDirectionMin = d.mDirectionMax = {0, 0, -1};
    }
    std::vector<cTSParticle> Run()
    {
        Sim sim(d);
        sim.effect->mSurface.Assign(&ground);
        sim.effect->mSurfaceRange[0] = sim.effect->mSurfaceRange[1] = 100;
        fx::EffectsTransform place, world;
        place.Reset();
        world.Reset();
        place.translation = {50, 50, 1};
        place.flags |= fx::EffectsTransform::kTranslated;
        sim.effect->Update(&place, &world);
        sim.effect->Start(0);
        sim.Run(8);
        const auto all = sim.Particles();
        sim.effect->mSurface.Reset();
        return all;
    }
};

void GroundStops(Test &test)
{
    const auto all = Falling(0).Run();
    Near(test, "the old one rests on the ground", all.at(0).mPosition.z, 0, 1e-4);
    Near(test, "it lost its fall", all.at(0).mVelocity.z, 0, 1e-4);
    test.True("the newest still falls", all.back().mPosition.z > 0.5f && all.back().mVelocity.z < -3);
}

void GroundBounces(Test &test)
{
    const auto all = Falling(0.5f).Run();
    Near(test, "upwards at half the speed", all.at(0).mVelocity.z, 2, 1e-4);
    test.True("above the ground", all.at(0).mPosition.z >= 0);
}

void BurstMode(Test &test)
{
    Description d;
    d.mFlags = ParticleFlags::kInject;
    d.mRate.SetConstant(12);
    d.mRateMode = 1;
    d.mLife = {0.25f, 0.25f};
    Sim sim(d);
    sim.effect->Start(0);
    sim.Run(1);
    test.Equal("one burst", sim.Count(), 12);
    sim.Run(1);
    test.Equal("no second burst", sim.Count(), 12);
    sim.Run(4);
    test.Equal("expired", sim.Count(), 0);
    test.True("finished", !sim.effect->IsRunning());
}

void MaintainMode(Test &test)
{
    Description d;
    d.mFlags = ParticleFlags::kMaintain;
    d.mRate.SetConstant(5);
    d.mLife = {0.2f, 0.2f};
    Sim sim(d);
    sim.effect->Start(0);
    for (int i = 0; i < 20; ++i) {
        sim.Run(1);
        test.Equal("kept at five, step " + std::to_string(i), sim.Count(), 5);
    }
}

void LimitedRate(Test &test)
{
    Description d;
    d.mRateMode = 1;
    d.mRateVary = 0.25f;
    Sim sim(d);
    sim.effect->Start(0);
    sim.Run(8);
    test.True("stopping after its period", sim.effect->mStopping);
    test.True("a quarter second's particles", sim.Count() >= 6 && sim.Count() <= 8);
    sim.Run(32);
    test.True("finished", !sim.effect->IsRunning() && sim.Count() == 0);
}

void DelayedStart(Test &test)
{
    Description d;
    d.mDelayRange = {0.25f, 0.25f};
    Sim sim(d);
    sim.effect->Start(0);
    sim.Run(3);
    test.Equal("waiting", sim.Count(), 0);
    sim.Run(2);
    test.True("emitting after the delay", sim.Count() > 0);
}

void EventScales(Test &test)
{
    Description d;
    Sim sim(d);
    const float twice = 2;
    test.True("rate event", sim.effect->HandleEvent(2, &twice, 1));
    test.True("speed event", sim.effect->HandleEvent(0, &twice, 1));
    test.True("unknown event", !sim.effect->HandleEvent(999, &twice, 1));
    sim.effect->Start(0);
    sim.Run(4);
    test.Equal("twice the rate", sim.Count(), 16);
    Near(test, "twice the speed", sim.Particles().at(0).mVelocity.x, 8);
}

void BoundsAndStatistics(Test &test)
{
    Description d;
    Sim sim(d);
    sim.effect->Start(0);
    sim.Run(8);
    test.True("box along the path", sim.effect->mBound.mMin.x >= -1.0f && sim.effect->mBound.mMax.x > 1.0f);
    test.True("counted", sim.stats[2] > 0);
    test.Equal("no late counters", sim.stats[4], 0);
}

void RandomShapes(Test &test)
{
    fx::GameRandom().Seed(3);
    const float box[6] = {-2, -1, 0, 2, 1, 4};
    int outsideBox = 0, outsideEllipsoid = 0;
    for (int i = 0; i < 500; ++i) {
        fx::Vector3 v;
        fx::RandomInBox(&v, box);
        outsideBox += v.x < -2 || v.x > 2 || v.y < -1 || v.y > 1 || v.z < 0 || v.z > 4;
        fx::RandomInEllipsoid(&v, box);
        const float x = v.x / 2, y = v.y, z = (v.z - 2) / 2;
        outsideEllipsoid += x * x + y * y + z * z > 1.0001f;
    }
    test.Equal("box", outsideBox, 0);
    test.Equal("ellipsoid", outsideEllipsoid, 0);
    const fx::Vector3 in{3, 0, 4};
    fx::Vector3 out;
    fx::Normalize(&out, &in);
    Near(test, "unit x", out.x, 0.6);
    Near(test, "unit z", out.z, 0.8);
}

} // namespace

Area ParticleTests()
{
    return {"particle simulation",
            {{"continuous emission", ContinuousEmission},
             {"kill on expiry", KillOnExpiry},
             {"soft stop", SoftStop},
             {"hard stop", HardStop},
             {"restart repeats the effect", RestartedEffectRepeats},
             {"the seed decides the stream", SeedDecides},
             {"straight motion", StraightMotion},
             {"gravity", Gravity},
             {"drag", Drag},
             {"attractor", Attractor},
             {"wind walk", Wind},
             {"ground stops", GroundStops},
             {"ground bounces", GroundBounces},
             {"burst mode", BurstMode},
             {"maintain mode", MaintainMode},
             {"limited rate ends itself", LimitedRate},
             {"delayed start", DelayedStart},
             {"event scales", EventScales},
             {"bounds and statistics", BoundsAndStatistics},
             {"random shapes and normalise", RandomShapes}}};
}

} // namespace golden
