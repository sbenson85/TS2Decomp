// The `metaParticles` block and its commands (gz/ParticleCommands.h).
#include "gz/ParticleCommands.h"

#include "game/owned.h"
#include "gz/CommandParser.h"
#include "gz/ParticleSwitches.h"
#include "gz/cIBaseParser.h"
#include "ts/EffectArguments.h"
#include "ts/cTSEffectCurve.h"
#include "ts/cTSEffectsParser.h"

#include <vector>

namespace cp = nGZCommandParser;
using fxdesc::Vector3;

TS2_OWNED_STATIC(cp::EnumTable, 10fd204); // the names align takes

// ==== the block =============================================================================================================

void __cdecl RegisterMetaParticleEffectBlock(cp::cIBaseParser *parser)
{
    parser->RegisterCommand(static_cast<cp::cICommand *>(new cMetaParticleEffectCommand));
}

void __cdecl RegisterMetaParticleGroupCommand(cp::cIBlockCommand *block)
{
    block->AddCommand(new cGroupMetaParticlesCommand("metaParticleEffect"));
}

void cMetaParticleEffectCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cTSParticlesBlockCommandT::SetContext(parser, state);
    AddCommand(new cMetaParticleColorCommand("color"));
    AddCommand(new cMetaParticleColorCommand("color255"));
    AddCommand(new cMetaParticleColorCommand("colour"));
    AddCommand(new cMetaParticleColorCommand("colour255"));
    AddCommand(new cMetaParticleAlphaCommand("alpha"));
    AddCommand(new cMetaParticleAlphaCommand("alpha255"));
    AddCommand(new cMetaParticleSizeCommand("size"));
    AddCommand(new cMetaParticleAspectCommand("aspect"));
    AddCommand(new cMetaParticleRotateCommand("rotate"));
    AddCommand(new cMetaParticleSourceCommand("source"));
    AddCommand(new cMetaParticleEmitCommand("emit"));
    AddCommand(new cMetaParticleForceCommand("force"));
    AddCommand(new cMetaParticleAttractorCommand("attractor"));
    AddCommand(new cMetaParticlePathCommand);
    AddCommand(new cMetaParticleWarpCommand("warp"));
    AddCommand(new cMetaParticleRandomWalkCommand("randomWalk"));
    AddCommand(new cMetaParticleLifeCommand("life"));
    AddCommand(new cMetaParticleRateCommand("rate"));
    AddCommand(new cMetaParticleInjectCommand("inject"));
    AddCommand(new cMetaParticleMaintainCommand("maintain"));
    AddCommand(new cMetaParticleAlignmentCommand("align"));
    AddCommand(new cMetaParticleCollisionCommand("collide"));
    AddCommand(new cMetaParticleTerrainCollideCommand("terrainCollide"));
    AddCommand(new cMetaParticleTerrainRepelCommand("terrainRepel"));
    AddCommand(new cMetaParticleEffectBaseCommand("effect"));
}

void cMetaParticleEffectCommand::Execute(cp::cIArguments *args)
{
    Begin(args);
    // A tractor path goes on from the base's last point.
    const std::vector<cTSParticlePathPoint> &path = mBlock.mDescription.mPath.mPoints;
    mBlock.mTime = path.empty() ? 0.0f : path.back().mTime;
    mBlock.mTimeScale = 1.0f;
    mBlock.mWalkIndex = 0;
    mParser->PushOpenBlock(this);
}

void cMetaParticlePathCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    mTractor = args->TakeSwitch("tractor");
    mPathState.mPath.BeginPath();
    mParser->PushOpenBlock(this);
}

void cMetaParticlePathCommand::EndBlock()
{
    StorePath();
    uint64_t &flags = mBlock->mDescription.mFlags;
    flags |= MetaParticleFlags::kPath;
    if (!mTractor) flags |= MetaParticleFlags::kFreePath;
}

// ==== the commands ==========================================================================================================

void cGroupMetaParticlesCommand::Execute(cp::cIArguments *args)
{
    AddNamedEffect(args, cTSMetaParticlesComponentDescription::kComponentType);
}

void cMetaParticleColorCommand::Execute(cp::cIArguments *args) { Description().ParseColor(mParser, args); }
void cMetaParticleAlphaCommand::Execute(cp::cIArguments *args) { Description().ParseAlpha(mParser, args); }
void cMetaParticleSizeCommand::Execute(cp::cIArguments *args) { Description().ParseSize(mParser, args); }
void cMetaParticleLifeCommand::Execute(cp::cIArguments *args) { Description().ParseLife(mParser, args); }
void cMetaParticleAspectCommand::Execute(cp::cIArguments *args) { Description().ParseAspect(mParser, args); }

void cMetaParticleTerrainRepelCommand::Execute(cp::cIArguments *args)
{
    Description().mFlags |= MetaParticleFlags::kTerrainRepel;
    Description().ParseTerrainRepel(mParser, args);
}

void cMetaParticleEmitCommand::Execute(cp::cIArguments *args)
{
    Description().ParseEmit(mParser, args);
    if (args->TakeSwitch("base")) Description().mFlags |= MetaParticleFlags::kBaseEmit;
}

void cMetaParticleEffectBaseCommand::Execute(cp::cIArguments *args) { Description().mEffect = args->PositionalExactly(1)[0]; }

void cMetaParticleRateCommand::Execute(cp::cIArguments *args)
{
    ParseEffectCurveOr(&Description().mRate, args, mParser, 30.0f);
    TakeMetaRateSwitches(args, Description(), mParser);
}

void cMetaParticleInjectCommand::Execute(cp::cIArguments *args)
{
    cTSMetaParticlesDescription &d = Description();
    d.mRate.SetConstant(mParser->EvalFloat(args->PositionalExactly(1)[0]));
    d.mFlags |= MetaParticleFlags::kInject;
    TakeMetaRateSwitches(args, d, mParser);
}

void cMetaParticleMaintainCommand::Execute(cp::cIArguments *args)
{
    cTSMetaParticlesDescription &d = Description();
    d.mRate.SetConstant(mParser->EvalFloat(args->PositionalExactly(1)[0]));
    d.mFlags |= MetaParticleFlags::kMaintain;
    fxargs::TakePair(mParser, args, "delay", 1, 2, d.mDelayRange);
}

void cMetaParticleRotateCommand::Execute(cp::cIArguments *args)
{
    cTSMetaParticlesDescription &d = Description();
    ParseEffectCurve(&d.mRotateCurve, args, mParser, 0);
    fxargs::TakeFraction(mParser, args, "vary", d.mRotateVary);
    fxargs::TakeFloat(mParser, args, "offset", d.mRotateOffset);
}

void cMetaParticleAlignmentCommand::Execute(cp::cIArguments *args)
{
    cTSMetaParticlesDescription &d = Description();
    d.mAlignment = static_cast<uint8_t>(ts2_rva_10fd204.Lookup(args->PositionalExactly(1)[0]));
    fxargs::TakeFloat(mParser, args, "damp", d.mDamp);
    const char *const *bank = args->TakeSwitchArgumentsExactly("bank", 2);
    if (!bank) {
        bank = args->TakeSwitchArgumentsExactly("windBank", 2);
        if (!bank) return;
        d.mFlags |= MetaParticleFlags::kWindBank;
    }
    d.mBank.x = mParser->EvalFloat(bank[0]);
    d.mBank.y = mParser->EvalFloat(bank[1]);
}

void cMetaParticleAttractorCommand::Execute(cp::cIArguments *args)
{
    cTSParticleAttractor attractor;
    attractor.Parse(mParser, args);
    Description().mAttractors.push_back(attractor);
    Description().mFlags |= MetaParticleFlags::kAttractor;
}

namespace {

void ParseTerrainCollide(cp::cIBaseParser *parser, cp::cIArguments *args, cTSMetaParticlesDescription &d)
{
    d.mFlags |= MetaParticleFlags::kTerrainCollide;
    TakeTerrainCollision(parser, args, d, d.mFlags,
                         {MetaParticleFlags::kPinToTerrain, MetaParticleFlags::kSticky, MetaParticleFlags::kKillOutsideTerrain,
                          MetaParticleFlags::kLimitHeight});
}

} // namespace

// `collide name ...`; without a name it is terrainCollide.
void cMetaParticleCollisionCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const name = args->Positional(&count, 0, 1);
    if (static_cast<int32_t>(count) > 0) {
        Description().mFlags |= MetaParticleFlags::kCollide;
        AddNamedCollider(mParser, args, name[0], Description());
    } else {
        ParseTerrainCollide(mParser, args, Description());
    }
}

void cMetaParticleTerrainCollideCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    ParseTerrainCollide(mParser, args, Description());
}

// Each `randomWalk` sets the next of the description's walks.
void cMetaParticleRandomWalkCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSMetaParticlesDescription &d = Description();
    d.mFlags |= args->TakeSwitch("sync") ? MetaParticleFlags::kSyncWalk : MetaParticleFlags::kRandomWalk;
    // ORIGINAL-BUG: the index is not bounded: a third randomWalk in a block writes past the two walks (over mPreferDir and
    // align's values).
    cTSParticleWalk &walk = d.mWalks[Block().mWalkIndex];
    fxargs::TakeSpread(mParser, args, "delay", 2, walk.mDelay);
    fxargs::TakeSpread(mParser, args, "strength", 2, walk.mStrength);
    uint32_t count;
    if (const char *const *turn = args->TakeSwitchArguments("turn", &count, 1, 2)) {
        walk.mTurn[0] = fxargs::EvalFraction(mParser, turn[0]);
        walk.mTurn[1] = static_cast<int32_t>(count) > 1 ? fxargs::EvalFraction(mParser, turn[1]) : 0.0f;
    }
    const char *const *const mix = args->TakeSwitchArgumentsExactly("mix", 1);
    if (mix) walk.mMix = fxargs::EvalFraction(mParser, mix[0]);
    if (args->TakeSwitch("wait")) d.mFlags |= MetaParticleFlags::kWalkWait;
    // ORIGINAL-BUG: -preferDir takes no value; the direction is read from -mix's (without a -mix, through a null pointer).
    if (args->TakeSwitch("preferDir")) d.mPreferDir = fxargs::EvalVector(mParser, mix[0]);
    ++Block().mWalkIndex;
}

void cMetaParticleWarpCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSMetaParticlesDescription &d = Description();
    fxargs::TakeFloat(mParser, args, "screw", d.mScrew);
    TakeWiggles(mParser, args, d);
    // The strength, then the size (both 0 to 1 here).
    if (const char *const *bloom = args->TakeSwitchArgumentsExactly("bloomAlpha", 2)) {
        d.mBloom[1] = BloomByte(mParser->EvalFloat(bloom[0]));
        d.mBloom[0] = BloomByte(mParser->EvalFloat(bloom[1]));
    }
    if (const char *const *bloom = args->TakeSwitchArgumentsExactly("bloomSize", 2)) {
        d.mBloom[3] = BloomByte(mParser->EvalFloat(bloom[0]));
        d.mBloom[2] = BloomByte(mParser->EvalFloat(bloom[1]));
    }
}

void cMetaParticleSourceCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSMetaParticlesDescription &d = Description();
    d.mFlags &= ~MetaParticleFlags::kRoundSource;
    ParticleSourceBox box;
    if (!TakeSourceShape(mParser, args, d, d.mFlags, MetaParticleFlags::kRoundSource, box)) {
        // The terrain, with the lowest and the highest height above it.
        uint32_t count;
        const char *const *heights = args->TakeSwitchArguments("terrain", &count, 0, 2);
        if (heights) {
            d.mFlags |= MetaParticleFlags::kTerrainSource;
        } else {
            heights = args->TakeSwitchArguments("terrainWindySide", &count, 0, 2);
            if (!heights) throw cp::cError("no source shape specified");
            d.mFlags |= MetaParticleFlags::kTerrainSource | MetaParticleFlags::kWindySide;
        }
        if (static_cast<int32_t>(count) > 0) {
            float range[2];
            cp::EvalFloatPair(range, mParser, heights, static_cast<int32_t>(count));
            box.mMin.z = range[0];
            box.mMax.z = range[1];
        }
    }
    Vector3 offset;
    if (fxargs::TakeVector(mParser, args, "offset", offset)) box.Move(offset);
    d.mSourceMax = box.mMax;
    d.mSourceMin = box.mMin;
    if (args->TakeSwitch("scaleParticles")) d.mFlags |= MetaParticleFlags::kScaleParticles;
    if (args->TakeSwitch("pinToTerrain")) d.mFlags |= MetaParticleFlags::kSourcePinToTerrain;
    if (args->TakeSwitch("pinToWater")) d.mFlags |= MetaParticleFlags::kPinToWater;
    if (args->TakeSwitch("terrainOnly")) {
        d.mFlags |= MetaParticleFlags::kHeightRange;
        d.mHeightRange.x = 0.0f;
    }
    if (args->TakeSwitch("waterOnly")) {
        d.mFlags |= MetaParticleFlags::kHeightRange;
        d.mHeightRange.y = 0.0f;
    }
    TakeHeightRange(mParser, args, d, d.mFlags, MetaParticleFlags::kHeightRange);
    if (args->TakeSwitch("killOutsideTerrain")) d.mFlags |= MetaParticleFlags::kKillOutsideTerrain;
    if (args->TakeSwitch("resetIncoming")) d.mFlags |= MetaParticleFlags::kResetIncoming;
}

namespace {

// force -tractorRel or -tractor `position speed [seconds]` or `position velocity [seconds]`: a point added to the path. A speed
// is towards the position, from the path's last point or, for the first, from the middle of the source. -tractorRel's position is
// relative to the last point. The time goes on by the seconds; without them the point's time is 0.
void TakeTractor(cp::cIBaseParser *parser, cp::cIArguments *args, cMetaParticlesState &block)
{
    uint32_t count;
    const char *const *words = args->TakeSwitchArguments("tractorRel", &count, 2, 3);
    const bool relative = words != nullptr;
    if (!relative) words = args->TakeSwitchArguments("tractor", &count, 2, 3);
    if (!words) return;

    cTSMetaParticlesDescription &d = block.mDescription;
    std::vector<cTSParticlePathPoint> &path = d.mPath.mPoints;
    cTSParticlePathPoint point;
    point.mPosition = fxargs::EvalVector(parser, words[0]);
    if (cp::CountValues(words[1]) == 1) {
        const float speed = parser->EvalFloat(words[1]) / block.mTimeScale;
        const Vector3 from = path.empty() ? (d.mSourceMin + d.mSourceMax) * 0.5f : path.back().mPosition;
        point.mVelocity = point.mPosition - from;
        if (LengthSquared(point.mVelocity) > 0.0f) point.mVelocity = point.mVelocity * (speed / Length(point.mVelocity));
    } else {
        point.mVelocity = fxargs::EvalVector(parser, words[1]) / block.mTimeScale;
    }
    if (relative && !path.empty()) point.mPosition = point.mPosition + path.back().mPosition;
    point.mTime = 0.0f;
    if (static_cast<int32_t>(count) > 2) {
        block.mTime = parser->EvalFloat(words[2]) * block.mTimeScale + block.mTime;
        point.mTime = block.mTime;
    }
    path.push_back(point);
    d.mFlags |= MetaParticleFlags::kPath;
}

} // namespace

void cMetaParticleForceCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSMetaParticlesDescription &d = Description();
    std::vector<cTSParticlePathPoint> &path = d.mPath.mPoints;
    if (args->TakeSwitch("reset")) {
        d.mForce = {0.0f, 0.0f, 0.0f};
        path.clear();
        d.mPath.mFlags = 0;
    }
    TakeGravity(mParser, args, d);
    uint32_t count;
    if (const char *const *words = args->TakeSwitchArguments("wind", &count, 1, 2)) { // a direction, a strength
        Vector3 wind = fxargs::EvalVector(mParser, words[0]);
        if (static_cast<double>(LengthSquared(wind)) > 1e-6) wind = wind / Length(wind);
        if (static_cast<int32_t>(count) > 1) wind = wind * mParser->EvalFloat(words[1]);
        d.mForce = wind + d.mForce;
    }
    fxargs::TakeFloat(mParser, args, "globalWind", d.mGlobalWind);
    TakeBomb(mParser, args, 2, d);
    fxargs::TakeFloat(mParser, args, "drag", d.mDrag);
    cTSParticleAttractor attractor;
    if (attractor.Parse(mParser, args, "attractor")) {
        d.mAttractors.push_back(attractor);
        d.mFlags |= MetaParticleFlags::kAttractor;
    }
    TakeTractor(mParser, args, Block());
    fxargs::TakeFloat(mParser, args, "tractorResetSpeed", d.mTractorResetSpeed);
    // The path so far, and the life, in the new time scale.
    if (float scale; fxargs::TakeFloat(mParser, args, "tractorTimeScale", scale)) {
        Block().mTimeScale = scale;
        Block().mTime *= scale;
        d.mLife = {d.mLife.x * scale, d.mLife.y * scale};
        for (cTSParticlePathPoint &point : path) {
            point.mVelocity = point.mVelocity / scale;
            point.mTime *= scale;
        }
    }
    if (args->TakeSwitch("path")) d.mFlags |= MetaParticleFlags::kFreePath;
    TakeTerrainRepel(mParser, args, d, d.mFlags, MetaParticleFlags::kTerrainRepel);
}
