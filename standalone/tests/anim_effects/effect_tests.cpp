// Effect curves, particle paths, the particle description's serializers and the effects text parser.
#include "tests/anim_effects/support.h"

#include "sg/cStringPool.h" // used by the header below

#include "tests/world/scenegraph_suite.h"

#include "tests/gfx/support.h"
#include "ts/ParticleCurve.h"
#include "ts/cTSEffectsCollection.h"
#include "ts/cTSEffectsParser.h"
#include "ts/cTSParticlesDescription.h"

namespace golden {
namespace {

using fxtest::Near;

void CurveMaximaAndSimplify(Test &test)
{
    cTSEffectCurve curve;
    curve.SetValues({1, 5, 2});
    test.Equal("largest of a list", curve.GetMax(), 5.0f);
    curve.SetValues({3, 3, 3});
    test.Equal("equal values become one", curve.mValues.size(), size_t(1));
    test.Equal("the constant", curve.mValues[0], 3.0f);
}

void CurveScaling(Test &test)
{
    cTSEffectCurve curve;
    curve.SetValues({2, 4});
    curve.Scale(3);
    test.Equal("scaled", curve.mValues[1], 12.0f);
    curve.Divide(2);
    test.Equal("divided", curve.mValues[0], 3.0f);
    test.True("division by 0 refused", gfx::Contains(gfx::ErrorOf([&] { curve.Divide(0); }), "division by 0"));
}

void CurveWave(Test &test)
{
    cTSEffectCurve curve;
    curve.SetKind(cTSEffectCurve::kWave);
    curve.SetValues({2, 1, 0, 5});
    Near(test, "offset at the phase", fx::EvaluateCurve(curve, 0), 5);
    Near(test, "crest", fx::EvaluateCurve(curve, 0.25f), 7);
    Near(test, "trough", fx::EvaluateCurve(curve, 0.75f), 3);
    Near(test, "maximum", curve.GetMax(), 7);
    test.True("zero amplitude refused",
              gfx::Contains(gfx::ErrorOf([&] { curve.SetValues({0, 1}); }), "First coefficient"));
}

void CurveRamp(Test &test)
{
    cTSEffectCurve alpha;
    alpha.SetValues({0, 1, 1, 0});
    Near(test, "fade in", fx::EvaluateCurve(alpha, 1.0f / 6), 0.5);
    Near(test, "hold", fx::EvaluateCurve(alpha, 0.5f), 1);
    Near(test, "fade out", fx::EvaluateCurve(alpha, 5.0f / 6), 0.5);
    test.Equal("outside", fx::EvaluateCurve(alpha, 1.5f), 0.0f);
}

void CurveSerialised(Test &test)
{
    cTSEffectCurve list, wave;
    list.SetValues({1.5f, -2, 8});
    wave.SetKind(cTSEffectCurve::kWave);
    wave.SetValues({2, 1, 0.5f, 3});
    MemoryOut out;
    list.Write(&out);
    wave.Write(&out);
    MemoryIn in(out.mBytes);
    cTSEffectCurve list2, wave2;
    list2.Read(&in);
    wave2.Read(&in);
    test.True("all read", in.AtEnd());
    test.True("list", list2.mKind == list.mKind && list2.mValues == list.mValues);
    test.True("wave", wave2.mKind == wave.mKind && wave2.mValues == wave.mValues);
}

cTSParticlePath StraightPath()
{
    cTSParticlePath path;
    path.mPoints.resize(2);
    path.mPoints[0] = {{0, 0, 0}, {1, 0, 0}, 0};
    path.mPoints[1] = {{10, 0, 0}, {1, 0, 0}, 10};
    return path;
}

void PathInterpolation(Test &test)
{
    const cTSParticlePath path = StraightPath();
    cTSParticlePathPoint out{};
    test.True("inside", path.Evaluate(2.5f, &out));
    Near(test, "position", out.mPosition.x, 2.5);
    Near(test, "velocity", out.mVelocity.x, 1);
    test.True("not extended before", !path.Evaluate(-1, &out));
    test.True("not extended after", !path.Evaluate(11, &out));
}

void PathExtension(Test &test)
{
    cTSParticlePath path = StraightPath();
    path.mFlags = cTSParticlePath::kPreExtend | cTSParticlePath::kPostExtend;
    cTSParticlePathPoint out{};
    test.True("before", path.Evaluate(-2, &out));
    Near(test, "carried back", out.mPosition.x, -2);
    test.True("after", path.Evaluate(15, &out));
    Near(test, "carried on", out.mPosition.x, 15);
}

void Fill(cTSParticlesDescription &d)
{
    d.mFlags = ParticleFlags::kMaintain | ParticleFlags::kRoundSource;
    d.mLife = {1, 3};
    d.mPreroll = 0.5f;
    d.mRate.SetValues({10, 40});
    d.mSize.SetValues({1, 2, 0});
    d.mDrag = 0.25f;
    d.mForce = {0, 0, -9.8f};
    d.mColors = {{1, 0, 0}, {0, 0, 1}};
    d.mMaterial = "sprite";
    d.mDeathEffect = "puff";
    d.mAttractors.resize(1);
    d.mAttractors[0].SetStrength(4);
    d.mColliders.resize(1);
    d.mColliders[0].mName = "floor";
    d.mColliders[0].mBounce = 0.5f;
    d.mPath = StraightPath();
}

void DescriptionDefaults(Test &test)
{
    cTSParticlesDescription d;
    test.Equal("one white colour", d.mColors.size(), size_t(1));
    test.Equal("its red", d.mColors[0].r, 1.0f);
    test.Equal("rate", d.mRate.mValues[0], 30.0f);
    test.Equal("size", d.mSize.mValues[0], 1.0f);
    test.Equal("drag", d.mDrag, 0.0f);
    test.Equal("flags", d.mFlags, uint64_t(0));
    d.FinishParsing();
    test.Equal("a life given when the block has none", d.mLife.y, 2.0f);
}

void DescriptionSerialised(Test &test)
{
    cTSParticlesDescription d, read;
    Fill(d);
    MemoryOut out;
    cTSParticlesDescription::Write(&out, &d);
    MemoryIn in(out.mBytes);
    cTSParticlesDescription::Read(&in, cTSParticlesDescription::kVersion, &read);
    test.True("all read", in.AtEnd());
    test.Equal("flags", read.mFlags, d.mFlags);
    test.Equal("life", read.mLife.y, 3.0f);
    test.True("rate curve", read.mRate.mValues == d.mRate.mValues);
    test.True("size curve", read.mSize.mValues == d.mSize.mValues);
    test.Equal("colours", read.mColors.size(), size_t(2));
    test.Equal("material", read.mMaterial, "sprite");
    test.Equal("death effect", read.mDeathEffect, "puff");
    test.Equal("collider", read.mColliders.size() ? read.mColliders[0].mName : "", "floor");
    test.Equal("its bounce", read.mColliders.size() ? read.mColliders[0].mBounce : -1, 0.5f);
    test.Equal("attractor strength", read.mAttractors.size() ? read.mAttractors[0].mStrength : -1, 4.0f);
    test.Equal("path points", read.mPath.mPoints.size(), size_t(2));
    MemoryOut again;
    cTSParticlesDescription::Write(&again, &read);
    test.True("written again the same", again.mBytes == out.mBytes);
}

// The effects parser putting its descriptions into a collection of ours.
struct Parsed {
    cTSEffectsCollection *effects = cTSEffectsCollection::Create();
    gfx::ParserRef<cTSEffectsParser> parser;
    explicit Parsed(const char *script)
    {
        effects->AddRef();
        parser->SetDescriptions(effects);
        parser.Run(script);
    }
    ~Parsed()
    {
        parser->SetDescriptions(nullptr);
        effects->Release();
    }
    const cTSParticlesDescription *Find(const char *name)
    {
        cITSComponentDescription *found = nullptr;
        if (!effects->GetDescription(name, 1, &found)) return nullptr;
        const auto *const d = static_cast<const cTSParticlesDescription *>(found->GetDescription());
        found->Release(); // the collection keeps it
        return d;
    }
};

const char *const kScript = "particles glow\n"
                            "  life 4 1\n"
                            "  size 1 2 0.5\n"
                            "  rate 20\n"
                            "  color (1,0,0) (0,1,0)\n"
                            "end\n";

void ParsedBlock(Test &test)
{
    Parsed parsed(kScript);
    const cTSParticlesDescription *const d = parsed.Find("glow");
    test.True("described", d != nullptr);
    if (!d) return;
    test.Equal("shortest life", d->mLife.x, 3.0f);
    test.Equal("longest life", d->mLife.y, 5.0f);
    test.Equal("preroll is the life", d->mPreroll, 4.0f);
    test.Equal("size keys", d->mSize.mValues.size(), size_t(3));
    test.Equal("middle size", d->mSize.mValues.at(1), 2.0f);
    test.Equal("rate", d->mRate.mValues.at(0), 20.0f);
    test.Equal("colours", d->mColors.size(), size_t(2));
}

void ParsedInheritance(Test &test)
{
    Parsed parsed("particles base\n  life 2\n  rate 7\nend\n"
                  "particles child : base\n  rate 9\nend\n");
    const cTSParticlesDescription *const base = parsed.Find("base"), *const child = parsed.Find("child");
    test.True("both", base && child);
    if (!base || !child) return;
    test.Equal("inherited life", child->mLife.y, 2.0f);
    test.Equal("own rate", child->mRate.mValues.at(0), 9.0f);
    test.Equal("base rate kept", base->mRate.mValues.at(0), 7.0f);
    test.True("unknown name", parsed.Find("missing") == nullptr);
}

} // namespace

Area EffectDescriptionTests()
{
    return {"effect curves and descriptions",
            {{"curve maximum and simplification", CurveMaximaAndSimplify},
             {"curve scaling", CurveScaling},
             {"wave curve", CurveWave},
             {"alpha ramp", CurveRamp},
             {"curve serialization", CurveSerialised},
             {"path interpolation", PathInterpolation},
             {"path extension", PathExtension},
             {"particle description defaults", DescriptionDefaults},
             {"particle description serialization", DescriptionSerialised},
             {"parsed particle block", ParsedBlock},
             {"parsed block inheriting another", ParsedInheritance}}};
}

} // namespace golden
