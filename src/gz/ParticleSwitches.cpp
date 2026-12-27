#include "gz/ParticleSwitches.h"

#include "gz/ParticleCommands.h"
#include "ts/EffectArguments.h"

#include <cmath>
#include <cstring>

namespace cp = nGZCommandParser;
using fxdesc::Vector3;

// ---- source ---------------------------------------------------------------------------------------------------------------

void ParticleSourceBox::Grow(const Vector3 &halfSize)
{
    mMin = mMin - halfSize;
    mMax = mMax + halfSize;
}

void ParticleSourceBox::Move(const Vector3 &offset)
{
    mMin = offset + mMin;
    mMax = offset + mMax;
}

bool TakeSourceShape(cp::cIBaseParser *parser, cp::cIArguments *args, cTSBaseParticlesDescription &d, uint64_t &flags,
                     uint64_t roundFlag, ParticleSourceBox &box)
{
    if (args->TakeSwitch("point")) return true;
    if (const char *const *square = args->TakeSwitchArgumentsExactly("square", 1)) {
        const float r = parser->EvalFloat(square[0]);
        box.Grow({r, r, 0.0f});
    } else if (const char *const *quad = args->TakeSwitchArgumentsExactly("quad", 1)) {
        float size[2];
        parser->EvalVector2(size, quad[0], 1);
        box.Grow({size[0], size[1], 0.0f});
    } else if (const char *const *cube = args->TakeSwitchArgumentsExactly("cube", 1)) {
        const float r = parser->EvalFloat(cube[0]);
        box.Grow({r, r, r});
    } else if (const char *const *sides = args->TakeSwitchArgumentsExactly("box", 1)) {
        box.Grow(fxargs::EvalVector(parser, sides[0]));
    } else if (const char *const *circle = args->TakeSwitchArgumentsExactly("circle", 1)) {
        flags |= roundFlag;
        const float r = parser->EvalFloat(circle[0]);
        box.Grow({r, r, 0.0f});
    } else if (const char *const *sphere = args->TakeSwitchArgumentsExactly("sphere", 1)) {
        flags |= roundFlag;
        const float r = parser->EvalFloat(sphere[0]);
        box.Grow({r, r, r});
    } else if (const char *const *ellipse = args->TakeSwitchArgumentsExactly("ellipse", 1)) {
        flags |= roundFlag;
        box.Grow(fxargs::EvalVector(parser, ellipse[0]));
    } else if (const char *const *ellipsoid = args->TakeSwitchArgumentsExactly("ellipsoid", 1)) {
        flags |= roundFlag;
        box.Grow(fxargs::EvalVector(parser, ellipsoid[0]));
    } else if (const char *const *ring = args->TakeSwitchArgumentsExactly("ring", 2)) { // the radius, the width
        const float r = parser->EvalFloat(ring[0]);
        d.mSourceRing = fxargs::EvalFraction(parser, ring[1]);
        box.Grow({r, r, 0.0f});
    } else if (const char *const *torus = args->TakeSwitchArgumentsExactly("torus", 2)) {
        const Vector3 size = fxargs::EvalVector(parser, torus[0]);
        d.mSourceRing = fxargs::EvalFraction(parser, torus[1]);
        box.Grow(size);
    } else {
        return false;
    }
    return true;
}

void TakeHeightRange(cp::cIBaseParser *parser, cp::cIArguments *args, cTSBaseParticlesDescription &d, uint64_t &flags,
                     uint64_t heightFlag)
{
    if (fxargs::TakeFloat(parser, args, "belowHeight", d.mHeightRange.y)) flags |= heightFlag;
    if (fxargs::TakeFloat(parser, args, "aboveHeight", d.mHeightRange.x)) flags |= heightFlag;
    if (const char *const *range = args->TakeSwitchArgumentsExactly("heightRange", 2)) {
        flags |= heightFlag;
        d.mHeightRange.x = parser->EvalFloat(range[0]);
        d.mHeightRange.y = parser->EvalFloat(range[1]);
    }
}

// ---- force ----------------------------------------------------------------------------------------------------------------

void TakeGravity(cp::cIBaseParser *parser, cp::cIArguments *args, cTSBaseParticlesDescription &d)
{
    float gravity;
    if (fxargs::TakeFloat(parser, args, "gravity", gravity)) d.mForce = d.mForce + Vector3{0.0f, 0.0f, -gravity};
}

void TakeBomb(cp::cIBaseParser *parser, cp::cIArguments *args, uint32_t most, cTSBaseParticlesDescription &d)
{
    uint32_t count;
    if (const char *const *bomb = args->TakeSwitchArguments("bomb", &count, 1, most)) {
        d.mBomb = parser->EvalFloat(bomb[0]);
        if (static_cast<int32_t>(count) > 1) d.mBombCentre = fxargs::EvalVector(parser, bomb[1]);
    }
}

void TakeTerrainRepel(cp::cIBaseParser *parser, cp::cIArguments *args, cTSBaseParticlesDescription &d, uint64_t &flags,
                      uint64_t repelFlag)
{
    uint32_t count;
    if (const char *const *repel = args->TakeSwitchArguments("terrainRepel", &count, 2, 5)) {
        for (int32_t i = 0; i < static_cast<int32_t>(count); ++i) d.mTerrainRepel[i] = parser->EvalFloat(repel[i]);
        flags |= repelFlag;
    }
}

// ---- warp -----------------------------------------------------------------------------------------------------------------

void TakeWiggles(cp::cIBaseParser *parser, cp::cIArguments *args, cTSBaseParticlesDescription &d)
{
    if (const char *const *words = args->TakeSwitchArgumentsExactly("wiggle", 4)) {
        // How fast the wave goes round with z and with time, its size, its direction (a turn about z).
        constexpr double kTwoPi = 6.2831855f;
        cTSParticleWarp warp;
        const float along = parser->EvalFloat(words[0]);
        warp.mValue = parser->EvalFloat(words[1]);
        warp.mFirst = {0.0f, 0.0f, along};
        const float size = parser->EvalFloat(words[2]);
        const double angle = static_cast<double>(fxargs::EvalFraction(parser, words[3])) * kTwoPi;
        warp.mSecond = {static_cast<float>(std::cos(angle)) * size, static_cast<float>(std::sin(angle)) * -size, 0.0f};
        d.mWarps.push_back(warp);
    }
    uint32_t count;
    if (const char *const *words = args->TakeSwitchArguments("wiggleDir", &count, 2, 3)) {
        cTSParticleWarp warp;
        warp.mValue = parser->EvalFloat(words[0]);
        warp.mSecond = fxargs::EvalVector(parser, words[1]);
        warp.mFirst = static_cast<int32_t>(count) > 2 ? fxargs::EvalVector(parser, words[2]) : Vector3{0.0f, 0.0f, 0.0f};
        d.mWarps.push_back(warp);
    }
}

uint8_t BloomByte(float value)
{
    // Rounded to 256ths: around 49152 a float's last bit is 1/256. A full 1 is 255.
    const float sum = static_cast<float>(static_cast<double>(value) + 49152.0);
    uint32_t bits;
    std::memcpy(&bits, &sum, sizeof(bits));
    constexpr uint32_t kZero = 0x47400000; // 49152.0f
    const uint32_t steps = bits - kZero;
    return static_cast<uint8_t>(steps - (steps >> 8));
}

// ---- collisions -----------------------------------------------------------------------------------------------------------

void TakeTerrainCollision(cp::cIBaseParser *parser, cp::cIArguments *args, cTSBaseParticlesDescription &d, uint64_t &flags,
                          const TerrainCollideFlags &bits)
{
    fxargs::TakeFloat(parser, args, "bounce", d.mBounce);
    if (args->TakeSwitch("pinToTerrain")) flags |= bits.mPinToTerrain;
    if (args->TakeSwitch("sticky")) flags |= bits.mSticky;
    if (args->TakeSwitch("killOutsideTerrain")) flags |= bits.mKillOutsideTerrain;
    fxargs::TakeFraction(parser, args, "death", d.mDeath);
    fxargs::TakeFraction(parser, args, "deathByWater", d.mDeathByWater);
    if (fxargs::TakeFloat(parser, args, "limitHeight", d.mLimitHeight)) flags |= bits.mLimitHeight;
}

void AddNamedCollider(cp::cIBaseParser *parser, cp::cIArguments *args, const char *name, cTSBaseParticlesDescription &d)
{
    cTSParticleCollider collider;
    collider.mName = name;
    collider.Parse(parser, args);
    if (args->TakeSwitch("reset")) d.mColliders.clear();
    d.mColliders.push_back(collider);
}

// ---- rate, inject and maintain ---------------------------------------------------------------------------------------------

// How often the particles are emitted: -loop period [count], -single [period] or -sustain period [count].
void __cdecl TakeRateSwitches(cp::cIArguments *args, cp::cIBaseParser *parser, cParticlesState &block)
{
    cTSParticlesDescription &d = block.mDescription;
    uint32_t count;
    if (const char *const *loop = args->TakeSwitchArguments("loop", &count, 1, 2)) {
        d.mRateVary = parser->EvalFloat(loop[0]);
        d.mRateMode = static_cast<int32_t>(count) < 2 ? 0 : parser->EvalUint(loop[1]);
    } else if (const char *const *single = args->TakeSwitchArguments("single", &count, 0, 1)) {
        d.mRateVary = static_cast<int32_t>(count) < 1 ? 1.0f : parser->EvalFloat(single[0]);
        d.mRateMode = 1;
    } else if (const char *const *sustain = args->TakeSwitchArguments("sustain", &count, 1, 2)) {
        d.mFlags |= ParticleFlags::kSustain;
        d.mRateVary = parser->EvalFloat(sustain[0]);
        d.mRateMode = static_cast<int32_t>(count) > 1 ? parser->EvalUint(sustain[1]) : 1;
    }
    if (args->TakeSwitch("sizeScale")) d.mFlags |= ParticleFlags::kSizeScale;
    if (args->TakeSwitch("areaScale")) d.mFlags |= ParticleFlags::kAreaScale;
    if (args->TakeSwitch("volumeScale")) d.mFlags |= ParticleFlags::kVolumeScale;
    fxargs::TakeFloat(parser, args, "speedScale", d.mRateBySpeed);
    fxargs::TakePair(parser, args, "delay", 1, fxargs::kAnyCount, d.mDelayRange);
    fxargs::TakePair(parser, args, "trigger", 1, fxargs::kAnyCount, d.m30);
    if (args->TakeSwitch("cycleKill")) d.mFlags |= ParticleFlags::kCycleKill;
}

void __cdecl TakeMetaRateSwitches(cp::cIArguments *args, cTSMetaParticlesDescription &d, cp::cIBaseParser *parser)
{
    uint32_t count;
    if (const char *const *loop = args->TakeSwitchArguments("loop", &count, 1, 2)) {
        d.mRateVary = parser->EvalFloat(loop[0]);
        if (static_cast<int32_t>(count) > 1) d.mRateMode = parser->EvalUint(loop[1]);
    }
    if (const char *const *single = args->TakeSwitchArguments("single", &count, 0, 1)) {
        d.mRateVary = static_cast<int32_t>(count) < 1 ? 0.001f : parser->EvalFloat(single[0]);
        d.mRateMode = 1;
    }
    if (args->TakeSwitch("sustain")) d.mFlags |= MetaParticleFlags::kSustain;
    if (args->TakeSwitch("sizeScale")) d.mFlags |= MetaParticleFlags::kSizeScale;
    if (args->TakeSwitch("areaScale")) d.mFlags |= MetaParticleFlags::kAreaScale;
    if (args->TakeSwitch("volumeScale")) d.mFlags |= MetaParticleFlags::kVolumeScale;
    fxargs::TakePair(parser, args, "delay", 1, 2, d.mDelayRange);
    fxargs::TakePair(parser, args, "trigger", 1, 2, d.m30);
}
