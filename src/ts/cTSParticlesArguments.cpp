// The particle descriptions' parsing of the commands' arguments (ts/cTSParticlesDescription.h): the commands both particle
// blocks have, an attractor's and a collider's switches, and what the end of a block fills in.
#include "ts/EffectArguments.h"
#include "ts/EffectsTransform.h"
#include "ts/cTSEffectsParser.h" // ParseEffectCurve
#include "ts/cTSParticlesDescription.h"

#include <cmath>
#include <cstring>

namespace cp = nGZCommandParser;
using fxdesc::Vector2;
using fxdesc::Vector3;

namespace {

// color255, colour255 and alpha255 (the command as the script wrote it) take values from 0 to 255.
bool TakesBytes(cp::cIArguments *args) { return std::strstr(args->Argument(0), "255") != nullptr; }

} // namespace

// ---- the commands both blocks have --------------------------------------------------------------------------------------

void cTSBaseParticlesDescription::ParseColor(cp::cIBaseParser *parser, cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 1, fxargs::kAnyCount);
    mColors.clear();
    for (uint32_t i = 0; i < count; ++i) {
        float value[3];
        const float *const color = parser->EvalColorRGB(value, words[i]);
        mColors.emplace_back(color[0], color[1], color[2]);
    }
    if (const char *const *range = args->TakeSwitchArgumentsExactly("vary", 1)) {
        Vector3 vary;
        cp::EvalVector3InRange(&vary.x, parser, range[0], 0.0f, 1.0f);
        mColorVary = vary;
    }
    if (TakesBytes(args)) {
        constexpr float kScale = 1.0f / 255.0f;
        for (fxdesc::Color &color : mColors) {
            color.r *= kScale;
            color.g *= kScale;
            color.b *= kScale;
        }
    }
}

void cTSBaseParticlesDescription::ParseAlpha(cp::cIBaseParser *parser, cp::cIArguments *args)
{
    ParseEffectCurve(&mAspect, args, parser, 0); // (the alpha: see the member)
    fxargs::TakeFraction(parser, args, "vary", mAspectVary);
    if (TakesBytes(args)) mAspect.Divide(255.0f);
}

void cTSBaseParticlesDescription::ParseSize(cp::cIBaseParser *parser, cp::cIArguments *args)
{
    ParseEffectCurve(&mSize, args, parser, 0);
    fxargs::TakeFraction(parser, args, "vary", mSizeVary);
}

void cTSBaseParticlesDescription::ParseAspect(cp::cIBaseParser *parser, cp::cIArguments *args)
{
    ParseEffectCurve(&mAlpha, args, parser, 0); // (the aspect: see the member)
    fxargs::TakeFraction(parser, args, "vary", mAlphaVary);
}

// `emit -speed speed [spread] -dir direction [spread]`: a direction's spread is one number for all three components, or a
// vector.
void cTSBaseParticlesDescription::ParseEmit(cp::cIBaseParser *parser, cp::cIArguments *args)
{
    args->PositionalExactly(0);
    fxargs::TakeSpread(parser, args, "speed", fxargs::kAnyCount, mEmitVolume);
    uint32_t count;
    if (const char *const *words = args->TakeSwitchArguments("dir", &count, 1, 2)) {
        Vector3 direction = fxargs::EvalVector(parser, words[0]);
        Vector3 spread{0.0f, 0.0f, 0.0f};
        if (static_cast<int32_t>(count) > 1) {
            const int32_t components = cp::CountValues(words[1]);
            if (components == 1)
                spread.x = spread.y = spread.z = parser->EvalFloat(words[1]);
            else if (components == 3)
                spread = fxargs::EvalVector(parser, words[1]);
            else
                throw cp::cError("Expecting float or vector3 for second -dir argument: got %d components instead", components);
        }
        if (static_cast<double>(LengthSquared(direction)) > 1e-6) direction = direction / Length(direction);
        mDirectionMin = direction - spread;
        mDirectionMax = spread + direction;
    }
}

// `life seconds [spread] -preroll seconds`: without -preroll, the life's middle.
void cTSBaseParticlesDescription::ParseLife(cp::cIBaseParser *parser, cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 1, fxargs::kAnyCount);
    const float life = parser->EvalFloat(words[0]);
    const float spread = static_cast<int32_t>(count) > 1 ? parser->EvalFloat(words[1]) : 0.0f;
    mLife = {life - spread, life + spread};
    if (!fxargs::TakeFloat(parser, args, "preroll", mPreroll)) mPreroll = life;
}

void cTSBaseParticlesDescription::ParseTerrainRepel(cp::cIBaseParser *parser, cp::cIArguments *args)
{
    const char *const *const words = args->PositionalExactly(2);
    mTerrainRepel[0] = parser->EvalFloat(words[0]);
    mTerrainRepel[1] = parser->EvalFloat(words[1]);
    fxargs::TakeFloat(parser, args, "scout", mTerrainRepel[2]);
    fxargs::TakeFloat(parser, args, "vertical", mTerrainRepel[3]);
    fxargs::TakeFloat(parser, args, "killHeight", mTerrainRepel[4]);
}

// ---- the end of a block -------------------------------------------------------------------------------------------------

namespace {
constexpr float kDefaultLife = 2.0f;
}

void cTSParticlesDescription::FinishParsing()
{
    const std::vector<cTSParticlePathPoint> &path = mPath.mPoints;
    if (mLife.y < 0.0f) { // no life given: as long as the path takes
        float life = path.empty() ? kDefaultLife : path.back().mTime;
        if (life <= 0.0f) life = kDefaultLife;
        mLife = {life, life};
    }
    // Nothing pushes the particles off a tractor path: it is followed as a free one.
    if (!path.empty() && (mFlags & ParticleFlags::kTractorPath) && !(mFlags & ParticleFlags::kStepped) && mDrag == 0.0f)
        mFlags = (mFlags & ~ParticleFlags::kTractorPath) | ParticleFlags::kFreePath;
}

void cTSMetaParticlesDescription::FinishParsing()
{
    if (mLife.y < 0.0f) mLife = {kDefaultLife, kDefaultLife};
}

// ---- an attractor -------------------------------------------------------------------------------------------------------

namespace {

// The direction of a line, or a plane's normal, brought to length 1.
void SetDirection(cTSParticleAttractor &attractor, const Vector3 &direction)
{
    attractor.mForceParamX = direction.x;
    attractor.mForceParamY = direction.y;
    attractor.mForceParamZ = direction.z;
    const float length = Length(direction);
    if (static_cast<double>(length) <= 1e-6) throw cp::cError("Zero normal");
    attractor.mForceParamX /= length;
    attractor.mForceParamY /= length;
    attractor.mForceParamZ /= length;
}

Vector3 Cross(const Vector3 &a, const Vector3 &b) { return {a.y * b.z - a.z * b.y, b.x * a.z - a.x * b.z, a.x * b.y - b.x * a.y}; }

} // namespace

void cTSParticleAttractor::Reset()
{
    mHasCentre = kNoShape;
    mCentre = {0.0f, 0.0f, 0.0f};
    mCurve.SetConstant(0.0f);
    mStrength = 1.0f;
    m30 = -1.0f;
}

bool cTSParticleAttractor::Parse(cp::cIBaseParser *parser, cp::cIArguments *args, const char *switchName)
{
    uint32_t count;
    if (switchName) {
        const char *const *const words = args->TakeSwitchArguments(switchName, &count, 3, fxargs::kAnyCount);
        if (!words) return false;
        mHasCentre = kPoint;
        mCentre = fxargs::EvalVector(parser, words[0]);
        mStrength = parser->EvalFloat(words[1]);
        mCurve.SetValues(fxargs::EvalFloats(parser, words, count, 2));
        return true;
    }

    const char *const *const words = args->Positional(&count, 2, fxargs::kAnyCount);
    if (!words) return false;
    mStrength = parser->EvalFloat(words[0]);
    mCurve.SetValues(fxargs::EvalFloats(parser, words, count, 1));

    const char *const *point = args->TakeSwitchArgumentsExactly("local", 1);
    if (!point) point = args->TakeSwitchArgumentsExactly("point", 1);
    if (point) {
        mHasCentre = kPoint;
        mCentre = fxargs::EvalVector(parser, point[0]);
    } else if (const char *const *line = args->TakeSwitchArgumentsExactly("line", 2)) { // a point on it, its direction
        mHasCentre = kLine;
        mCentre = fxargs::EvalVector(parser, line[0]);
        SetDirection(*this, fxargs::EvalVector(parser, line[1]));
    } else if (const char *const *plane = args->TakeSwitchArgumentsExactly("plane", 3)) { // a point on it, two directions in it
        mHasCentre = kPlane;
        mCentre = fxargs::EvalVector(parser, plane[0]);
        const Vector3 first = fxargs::EvalVector(parser, plane[1]);
        const Vector3 second = fxargs::EvalVector(parser, plane[2]);
        SetDirection(*this, Cross(first, second));
    } else if (const char *const *sphere = args->TakeSwitchArgumentsExactly("sphere", 2)) { // the centre, the radius
        mHasCentre = kSphere;
        mCentre = fxargs::EvalVector(parser, sphere[0]);
        mForceParamX = parser->EvalFloat(sphere[1]);
        mForceParamY = 0.0f;
        mForceParamZ = 0.0f;
    } else {
        mHasCentre = kNoShape;
    }
    if (const char *const *death = args->TakeSwitchArguments("death", &count, 0, 1))
        m30 = static_cast<int32_t>(count) > 0 ? parser->EvalFloat(death[0]) : 0.1f;
    return true;
}

// ---- a collider ---------------------------------------------------------------------------------------------------------

namespace {

// A turn (1 is all the way round) about one of the axes of `transform`.
using TurnAxis = void (fx::EffectsTransform::*)(float sine, float cosine);
void TurnBy(fx::EffectsTransform &transform, TurnAxis axis, float turns)
{
    constexpr double kTwoPi = 6.2831855f;
    const double angle = static_cast<double>(turns) * kTwoPi;
    (transform.*axis)(static_cast<float>(std::sin(angle)), static_cast<float>(std::cos(angle)));
}

} // namespace

void cTSParticleCollider::Parse(cp::cIBaseParser *parser, cp::cIArguments *args)
{
    uint32_t count;
    if (const char *const *bounce = args->TakeSwitchArguments("bounce", &count, 1, 2)) {
        m40 = parser->EvalFloat(bounce[0]);
        if (static_cast<int32_t>(count) > 1) m44 = parser->EvalFloat(bounce[1]);
    }
    fxargs::TakeFloat(parser, args, "slide", m44);
    fxargs::TakeFloat(parser, args, "absorb", mDrag);
    fxargs::TakeFloat(parser, args, "radius", mBounce);
    fxargs::TakeFloat(parser, args, "death", mKillChance);
    if (const char *const *effect = args->TakeSwitchArgumentsExactly("collideEffect", 1)) mHitEffect = effect[0];
    if (const char *const *effect = args->TakeSwitchArgumentsExactly("deathEffect", 1)) mKillEffect = effect[0];
    if (args->TakeSwitch("debug")) mFlags |= 1;
    if (const char *const *basis = args->TakeSwitchArgumentsExactly("basis", 3))
        for (int i = 0; i < 3; ++i) mPlane[i] = fxargs::EvalVector(parser, basis[i]);
    // -rect centre width height [turns about z [about y [about z again]]]: a corner and the two sides.
    if (const char *const *rect = args->TakeSwitchArguments("rect", &count, 3, 6)) {
        const Vector3 centre = fxargs::EvalVector(parser, rect[0]);
        fx::Vector3 sides[2] = {{parser->EvalFloat(rect[1]), 0.0f, 0.0f}, {0.0f, parser->EvalFloat(rect[2]), 0.0f}};
        fx::EffectsTransform turn;
        turn.Reset();
        static constexpr TurnAxis kTurns[3] = {&fx::EffectsTransform::TurnZ, &fx::EffectsTransform::TurnY, &fx::EffectsTransform::TurnZ};
        for (int32_t i = 3; i < static_cast<int32_t>(count); ++i) TurnBy(turn, kTurns[i - 3], parser->EvalFloat(rect[i]));
        for (int i = 0; i < 2; ++i) {
            turn.Rotate(&sides[i]);
            mPlane[i + 1] = {sides[i].x, sides[i].y, sides[i].z};
        }
        mPlane[0] = centre - (mPlane[1] + mPlane[2]) * 0.5f;
    }
}
