// Rotations, effect transforms, effect curves, noise and camera smoothing.
#include "tests/gfx/support.h"

#include "misc/Quaternion.h"
#include "numerics/PerlinNoise.h"
#include "sg/cTSCameraSmoothValue.h"
#include "ts/EffectsPosition.h"
#include "ts/EffectsTransform.h"
#include "ts/ParticleCurve.h"
#include "ts/cTSEffectCurve.h"

#include <algorithm>
#include <cmath>

namespace golden {
namespace {

using namespace gfx;
using math::Quaternion;

constexpr double kPi = 3.14159265358979323846;
constexpr double kRootHalf = 0.70710678118654752440;

void NearQuaternion(Test &test, const std::string &what, const Quaternion &q, double x, double y, double z, double w)
{
    Near(test, what + " x", q.x, x);
    Near(test, what + " y", q.y, y);
    Near(test, what + " z", q.z, z);
    Near(test, what + " w", q.w, w);
}

void QuaternionFromAxis(Test &test)
{
    const float axis[3] = {0.0f, 0.0f, 2.0f}; // the length does not count
    NearQuaternion(test, "quarter turn about z", Quaternion::FromAxisHalfAngle(axis, kPi / 4), 0, 0, kRootHalf, kRootHalf);
    const float slanted[3] = {3.0f, 0.0f, 4.0f};
    NearQuaternion(test, "half turn about (3,0,4)", Quaternion::FromAxisHalfAngle(slanted, kPi / 2), 0.6, 0, 0.8, 0);
    NearQuaternion(test, "no turn", Quaternion::FromAxisHalfAngle(slanted, 0.0), 0, 0, 0, 1);
}

void QuaternionProducts(Test &test)
{
    const Quaternion aboutZ = {0.0f, 0.0f, float(kRootHalf), float(kRootHalf)};
    const Quaternion aboutX = {float(kRootHalf), 0.0f, 0.0f, float(kRootHalf)};
    Quaternion q = aboutZ;
    test.True("answers itself", q.PreMultiplyNormalised(&aboutX) == &q);
    NearQuaternion(test, "x * z", q, 0.5, -0.5, 0.5, 0.5);
    q.PreMultiplyConjugateNormalised(&aboutX);
    NearQuaternion(test, "x' * x * z", q, 0, 0, kRootHalf, kRootHalf);
    // The order counts: z * x turns the other way about y.
    q = aboutX;
    q.PreMultiplyNormalised(&aboutZ);
    NearQuaternion(test, "z * x", q, 0.5, 0.5, 0.5, 0.5);
    // Lengths do not add up: the result is a unit quaternion.
    const Quaternion three = {0.0f, 0.0f, 0.0f, 3.0f};
    q = {0.0f, 5.0f, 0.0f, 0.0f};
    q.PreMultiplyNormalised(&three);
    NearQuaternion(test, "normalised", q, 0, 1, 0, 0);
}

void QuaternionBetween(Test &test)
{
    const float x[3] = {1.0f, 0.0f, 0.0f}, y[3] = {0.0f, 1.0f, 0.0f};
    const float minusX[3] = {-1.0f, 0.0f, 0.0f}, minusY[3] = {0.0f, -1.0f, 0.0f};
    Quaternion q{};
    q.SetRotationBetween(x, y);
    NearQuaternion(test, "x to y", q, 0, 0, kRootHalf, kRootHalf);
    q.SetRotationBetween(y, x);
    NearQuaternion(test, "y to x", q, 0, 0, -kRootHalf, kRootHalf);
    q.SetRotationBetween(x, x);
    NearQuaternion(test, "x to x", q, 0, 0, 0, 1);
    // Opposite directions: a half turn about an axis at right angles to them.
    q.SetRotationBetween(x, minusX);
    NearQuaternion(test, "x to -x", q, 0, 0, -1, 0);
    q.SetRotationBetween(y, minusY);
    NearQuaternion(test, "y to -y", q, 1, 0, 0, 0);
}

void TransformApply(Test &test)
{
    fx::EffectsTransform t;
    t.Reset();
    test.Equal("identity flags", t.flags, 0);
    fx::Vector3 p = {1.0f, 2.0f, 3.0f};
    t.Apply(&p);
    Near3(test, "identity", &p.x, 1, 2, 3, 0);

    t.TurnZ(1.0f, 0.0f); // a quarter turn: x to y, y to -x
    t.ScaleBy(2.0f);
    t.Translate({10.0f, 20.0f, 30.0f});
    test.Equal("flags", t.flags, 7);
    test.Equal("a version for each change", t.Version(), 3);
    p = {1.0f, 2.0f, 3.0f};
    t.Apply(&p);
    Near3(test, "rotated, scaled, moved", &p.x, 6, 22, 36, 0);
    t.ToLocal(&p);
    Near3(test, "and back", &p.x, 1, 2, 3, 0);
    p = {1.0f, 2.0f, 3.0f};
    t.Rotate(&p);
    Near3(test, "rotated only", &p.x, -2, 1, 3, 0);
    t.ScaleBy(3.0f);
    t.Translate({1.0f, 1.0f, 1.0f});
    test.Equal("scales multiply", t.scale, 6.0f);
    Near3(test, "moves add, not scaled", &t.translation.x, 11, 21, 31, 0);
    t.Reset();
    test.Equal("reset flags", t.flags, 0);
    test.Equal("reset version", t.Version(), 0);
}

void TransformRotations(Test &test)
{
    const float quarter = float(kPi / 2);
    const auto turned = [](void (fx::EffectsTransform::*rotate)(float), float angle, fx::Vector3 p) {
        fx::EffectsTransform t;
        t.Reset();
        (t.*rotate)(angle);
        t.Apply(&p);
        return p;
    };
    fx::Vector3 p = turned(&fx::EffectsTransform::RotateX, quarter, {0, 1, 0});
    Near3(test, "about x: y to z", &p.x, 0, 0, 1);
    p = turned(&fx::EffectsTransform::RotateY, quarter, {0, 0, 1});
    Near3(test, "about y: z to x", &p.x, 1, 0, 0);
    p = turned(&fx::EffectsTransform::RotateZ, quarter, {1, 0, 0});
    Near3(test, "about z: x to y", &p.x, 0, 1, 0);
    p = turned(&fx::EffectsTransform::RotateZ, float(kPi / 6), {2, 0, 5});
    Near3(test, "about z by 30 degrees", &p.x, 1.7320508f, 1, 5);

    // Each new turn is made in the turned frame: about z, then about the new x.
    fx::EffectsTransform t;
    t.Reset();
    t.TurnZ(1.0f, 0.0f);
    t.TurnX(1.0f, 0.0f);
    p = {0, 1, 0};
    t.Apply(&p);
    Near3(test, "z then x: y to z", &p.x, 0, 0, 1, 0);
    p = {0, 0, 1};
    t.Apply(&p);
    Near3(test, "z then x: z to x", &p.x, 1, 0, 0, 0);
}

void TransformPosition(Test &test)
{
    fx::EffectsTransform local, parent;
    local.Reset();
    local.Translate({1.0f, 0.0f, 4.0f});
    parent.Reset();
    float out[3];
    fx::EffectPosition(&local, &parent, out);
    Near3(test, "in the identity", out, 1, 0, 4, 0);
    parent.TurnZ(1.0f, 0.0f);
    parent.ScaleBy(3.0f);
    parent.Translate({100.0f, 200.0f, 300.0f});
    fx::EffectPosition(&local, &parent, out);
    Near3(test, "in a placed parent", out, 100, 203, 312, 0);
}

void EffectCurveValues(Test &test)
{
    cTSEffectCurve curve;
    test.Equal("a new curve is a list", curve.mKind, cTSEffectCurve::kList);
    test.Equal("of one value", curve.mValues.size(), 1u);
    test.Equal("zero", curve.mValues[0], 0.0f);
    curve.SetValues({1.0f, 4.0f, 2.0f});
    test.Equal("three keys", curve.mValues.size(), 3u);
    test.Equal("largest key", curve.GetMax(), 4.0f);
    curve.Scale(0.5f);
    test.Equal("scaled", curve.mValues[1], 2.0f);
    curve.Divide(0.25f);
    test.Equal("divided", curve.mValues[1], 8.0f);
    curve.SetValues({3.0f, 3.0f, 3.0f});
    test.Equal("equal keys become one", curve.mValues.size(), 1u);
    test.Equal("dividing by 0", ErrorOf([&] { curve.Divide(0.0f); }), "Invalid division by 0!");
    test.Equal("a refused division changes nothing", curve.mValues[0], 3.0f);

    curve.SetKind(cTSEffectCurve::kWave);
    test.Equal("a wave has four values", curve.mValues.size(), 4u);
    test.Equal("its amplitude", curve.mValues[0], 1.0f);
    Near(test, "its frequency, one turn", curve.mValues[1], 2 * kPi);
    curve.SetValues({-2.0f, 0.5f, 0.25f, 10.0f});
    Near(test, "frequencies are given in turns", curve.mValues[1], kPi);
    test.Equal("the crest", curve.GetMax(), 12.0f);
    const auto refused = [&](std::vector<float> values) { return ErrorOf([&] { curve.SetValues(values); }) != "(no error)"; };
    test.True("a wave without amplitude is refused", refused({0.0f, 1.0f}));
    test.True("a wave without frequency is refused", refused({1.0f, 0.0f}));
    test.Equal("a refused wave changes nothing", curve.mValues[0], -2.0f);
    test.True("a wave times 0 is refused", ErrorOf([&] { curve.Scale(0.0f); }) != "(no error)");
}

void EffectCurveEvaluation(Test &test)
{
    cTSEffectCurve curve(7.0f);
    test.Equal("a constant", fx::EvaluateCurve(curve, 0.3f), 7.0f);
    curve.SetValues({0.0f, 10.0f, 4.0f});
    test.Equal("first key", fx::EvaluateCurve(curve, 0.0f), 0.0f);
    test.Equal("between the first two", fx::EvaluateCurve(curve, 0.25f), 5.0f);
    test.Equal("middle key", fx::EvaluateCurve(curve, 0.5f), 10.0f);
    test.Equal("between the last two", fx::EvaluateCurve(curve, 0.75f), 7.0f);
    test.Equal("last key", fx::EvaluateCurve(curve, 1.0f), 4.0f);
    test.Equal("before the start", fx::EvaluateCurve(curve, -0.1f), 0.0f);
    test.Equal("after the end", fx::EvaluateCurve(curve, 1.1f), 0.0f);

    curve.SetKind(cTSEffectCurve::kWave);
    curve.SetValues({3.0f, 1.0f, 0.25f, 5.0f});
    Near(test, "wave at its phase", fx::EvaluateCurve(curve, 0.25f), 5.0);
    Near(test, "wave a quarter on", fx::EvaluateCurve(curve, 0.5f), 8.0);
    Near(test, "wave three quarters on", fx::EvaluateCurve(curve, 1.0f), 2.0, 1e-5);
}

void PerlinNoiseField(Test &test)
{
    nGZNumerics::cPerlinNoise noise;
    noise.Init(3, 1234);
    test.True("three dimensions", noise.IsValidDimension(3));
    test.True("no fourth", !noise.IsValidDimension(4));
    // Noise is 0 on the lattice, and repeats every 256 cells.
    Near(test, "1D lattice", noise.Noise1(5.0f), 0, 0);
    Near(test, "2D lattice", noise.Noise2(5.0f, 9.0f), 0, 0);
    Near(test, "3D lattice", noise.Noise3(5.0f, 9.0f, 2.0f), 0, 0);
    const float sample = noise.Noise1(3.5f);
    test.True("not 0 between", sample != 0.0f);
    Near(test, "halfway, a quarter of the slopes' difference", sample, (noise.mGradient1[3] - noise.mGradient1[4]) * 0.25f);
    test.Equal("period", noise.Noise1(259.5f), sample);
    test.Equal("2D period", noise.Noise2(3.25f, 260.5f), noise.Noise2(3.25f, 4.5f));

    bool unit = true, bounded = true;
    std::vector<bool> seen(256);
    for (int i = 0; i < 256; ++i) {
        const float *g = noise.mGradient2[i], *h = noise.mGradient3[i];
        unit = unit && std::fabs(g[0] * g[0] + g[1] * g[1] - 1.0f) < 1e-5f;
        unit = unit && std::fabs(h[0] * h[0] + h[1] * h[1] + h[2] * h[2] - 1.0f) < 1e-5f;
        bounded = bounded && std::fabs(noise.Noise3(i * 0.37f, i * 0.11f, i * 0.73f)) <= 1.0f;
        seen[noise.mPermutation[i]] = true;
    }
    test.True("unit gradients", unit);
    test.True("within one", bounded);
    test.True("a permutation", std::find(seen.begin(), seen.end(), false) == seen.end());

    // The seed decides everything.
    nGZNumerics::cPerlinNoise again, other;
    again.Init(3, 1234);
    other.Init(3, 1235);
    test.Equal("same seed", again.Noise3(1.3f, 2.4f, 3.6f), noise.Noise3(1.3f, 2.4f, 3.6f));
    test.True("another seed", other.Noise3(1.3f, 2.4f, 3.6f) != noise.Noise3(1.3f, 2.4f, 3.6f));

    // Octaves: each twice as fine and `gain` times as strong.
    test.Equal("no octave", noise.Fractal1(3.3f, 1.0f, 0.5f, 0), 0.0f);
    Near(test, "two octaves", noise.Fractal1(3.25f, 2.0f, 0.5f, 2), 2.0f * noise.Noise1(3.25f) + noise.Noise1(6.5f));
}

void PerlinOctaves(Test &test)
{
    const auto count = nGZNumerics::cPerlinNoise::OctaveCountOf;
    test.Equal("without gain", count(1.0f, 1.0f, 0.0f, 1.0f, 0.1f), 1);
    test.Equal("without any limit", count(1.0f, 1.0f, 0.5f, 0.0f, 0.0f), -1);
    test.Equal("down to an eighth", count(1.0f, 1.0f, 0.5f, 0.0f, 0.125f), 3);
    test.Equal("down to a scale", count(16.0f, 1.0f, 0.5f, 1.0f, 0.0f), 4);
    test.Equal("the nearer limit", count(4.0f, 1.0f, 0.5f, 1.0f, 0.125f), 2);
    test.Equal("at least one", count(1.0f, 1.0f, 0.5f, 8.0f, 0.125f), 1);
}

void CameraSmoothing(Test &test)
{
    cTSCameraSmoothFloat value;
    value.SetTarget(5.0f);
    test.Equal("starts at its first target", value.mCurrent, 5.0f);
    value.SetTarget(105.0f);
    test.Equal("then waits for a step", value.mCurrent, 5.0f);
    value.Step(50);
    test.Equal("a frame goes a tenth of the way", value.mCurrent, 15.0f);
    value.Step(100);
    test.Equal("two frames, two tenths", value.mCurrent, 33.0f);
    value.Step(0);
    test.Equal("no time, no change", value.mCurrent, 33.0f);
    value.Step(5000);
    test.Equal("never past the target", value.mCurrent, 105.0f);
    value.Snap(1.0f);
    test.Equal("snap", value.mCurrent, 1.0f);

    value.mMinChange = 2.0f;
    value.mMinChangeSq = 4.0f;
    value.SetTarget(11.0f);
    value.Step(50);
    test.Equal("at least the smallest change", value.mCurrent, 3.0f);
    value.SetTarget(4.5f);
    value.Step(50);
    test.Equal("nearer than that: arrived", value.mCurrent, 4.5f);

    cTSCameraSmoothVec3 point;
    point.SetTarget({0.0f, 0.0f, 0.0f});
    point.SetTarget({10.0f, -20.0f, 40.0f});
    point.Step(50);
    Near3(test, "a point", &point.mCurrent.x, 1, -2, 4);
    point.Step(10000);
    Near3(test, "a point arrives", &point.mCurrent.x, 10, -20, 40, 0);

    cTSCameraSmoothQuat turn;
    turn.SetTarget({0.0f, 0.0f, 0.0f, 1.0f});
    turn.SetTarget({1.0f, 0.0f, 0.0f, 0.0f});
    turn.Step(50);
    NearQuaternion(test, "a rotation", turn.mCurrent, 0.1, 0, 0, 0.9);
}

void CameraSmoothAngles(Test &test)
{
    cTSCameraSmoothFloat angle;
    angle.Snap(0.1f);
    angle.SetTarget(float(2 * kPi - 0.1)); // 0.2 back, not 6.08 on
    angle.StepAngle(50);
    Near(test, "the short way over 0", angle.mCurrent, 0.08);
    angle.Snap(-1.0f);
    angle.SetTarget(-1.0f);
    angle.StepAngle(50);
    Near(test, "brought into one turn", angle.mCurrent, 2 * kPi - 1);
    angle.Snap(1.0f);
    angle.SetTarget(2.0f);
    angle.StepAngle(50);
    Near(test, "the plain way", angle.mCurrent, 1.1);
}

} // namespace

Area GraphicsMathTests()
{
    return {"graphics maths",
            {{"quaternions from an axis", QuaternionFromAxis},
             {"quaternion products", QuaternionProducts},
             {"the rotation between two directions", QuaternionBetween},
             {"effect transforms", TransformApply},
             {"effect rotations", TransformRotations},
             {"an effect's place in its parent", TransformPosition},
             {"effect curve values", EffectCurveValues},
             {"effect curve evaluation", EffectCurveEvaluation},
             {"Perlin noise", PerlinNoiseField},
             {"noise octave counts", PerlinOctaves},
             {"camera smoothing", CameraSmoothing},
             {"camera angles", CameraSmoothAngles}}};
}

} // namespace golden
