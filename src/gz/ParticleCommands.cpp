#include "gz/ParticleCommands.h"

#include "game/owned.h"
#include "gz/CommandParser.h"
#include "gz/ParticleSwitches.h"
#include "gz/cIBaseParser.h"
#include "ts/CountedRef.h"
#include "ts/EffectArguments.h"
#include "ts/cTSEffectCurve.h"
#include "ts/cTSEffectsParser.h"

#include <cmath>
#include <vector>

namespace cp = nGZCommandParser;
using fxdesc::Vector2;
using fxdesc::Vector3;

// The names that commands take for a value.
TS2_OWNED_STATIC(cp::EnumTable, 10fd18c); // align
TS2_OWNED_STATIC(cp::EnumTable, 10fd180); // texture -draw
TS2_OWNED_STATIC(cp::EnumTable, 10fd198); // -screwRadiusToSpeed, -screwAngleToSpeed

// ==== the blocks ============================================================================================================

template <class State> void cTSParticlesBlockCommandT<State>::SetContext(cp::cIBaseParser *parser, void *state)
{
    cBlockCommandT::SetContext(parser, state);
    mValue = &mBlock;
}

template <class State> cTSEffectsParser *cTSParticlesBlockCommandT<State>::Parser() const
{
    return static_cast<cTSEffectsParser *>(mState);
}

template <class State> void cTSParticlesBlockCommandT<State>::Begin(cp::cIArguments *args)
{
    using Component = typename State::Component;
    uint32_t count;
    const char *const *const words = args->Positional(&count, 1, 3);
    mBlock.mName = words[0];
    mBlock.mDescription = typename Component::Description();
    fx::CountedRef<cITSComponentDescription> base;
    if (FindBaseDescription(Parser(), words, count, Component::kComponentType, base))
        mBlock.mDescription = static_cast<const Component *>(base.Get())->mDescription;
}

template <class State> void cTSParticlesBlockCommandT<State>::EndBlock()
{
    if (cIGZUnknown *const effects = Parser()->mDescriptions.Get()) {
        auto *const component = new typename State::Component;
        component->mDescription = mBlock.mDescription;
        component->mDescription.FinishParsing();
        static_cast<cITSEffectsCollection *>(effects)->AddDescription(mBlock.mName.c_str(), component);
    }
    mBlock.mName.clear();
}

template class cTSParticlesBlockCommandT<cParticlesState>;
template class cTSParticlesBlockCommandT<cMetaParticlesState>;

void __cdecl RegisterParticleEffectBlock(cp::cIBaseParser *parser)
{
    parser->RegisterCommand(static_cast<cp::cICommand *>(new cParticleEffectCommand));
}

void __cdecl RegisterParticleGroupCommand(cp::cIBlockCommand *block) { block->AddCommand(new cGroupParticlesCommand("particleEffect")); }

void cParticleEffectCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cTSParticlesBlockCommandT::SetContext(parser, state);
    AddCommand(new cParticleColorCommand("color"));
    AddCommand(new cParticleColorCommand("color255"));
    AddCommand(new cParticleColorCommand("colour"));
    AddCommand(new cParticleColorCommand("colour255"));
    AddCommand(new cParticleAlphaCommand("alpha"));
    AddCommand(new cParticleAlphaCommand("alpha255"));
    AddCommand(new cParticleSizeCommand("size"));
    AddCommand(new cParticleAspectCommand("aspect"));
    AddCommand(new cParticleRotateCommand("rotate"));
    AddCommand(new cParticleSourceCommand("source"));
    AddCommand(new cParticleEmitCommand("emit"));
    AddCommand(new cParticleForceCommand("force"));
    AddCommand(new cParticleAttractorCommand("attractor"));
    AddCommand(new cParticleWarpCommand("warp"));
    AddCommand(new cParticleRandomWalkCommand("randomWalk"));
    AddCommand(new cParticleStretchCommand("stretch"));
    AddCommand(new cParticleLifeCommand("life"));
    AddCommand(new cParticleRateCommand("rate"));
    AddCommand(new cParticleInjectCommand("inject"));
    AddCommand(new cParticleMaintainCommand("maintain"));
    AddCommand(new cParticleMaterialCommand("material"));
    AddCommand(new cParticleTextureCommand("texture"));
    AddCommand(new cParticleShapeCommand("shape"));
    AddCommand(new cParticleFramesCommand("frames"));
    AddCommand(new cParticleAlignmentCommand("align"));
    AddCommand(new cParticleCollideCommand("collide"));
    AddCommand(new cParticleTerrainCollideCommand("terrainCollide"));
    AddCommand(new cParticleTerrainRepelCommand("terrainRepel"));
    AddCommand(new cParticleDeathEffectCommand("deathEffect"));
    AddCommand(new cParticlePathCommand);
    AddCommand(new cParticlePlaneCollisionCommand("collider-plane"));
    AddCommand(new cParticleMaterialCommand("billboardMaterial"));
}

void cParticleEffectCommand::Execute(cp::cIArguments *args)
{
    Begin(args);
    Parser()->PushOpenBlock(this);
}

// ==== path ==================================================================================================================

template <class BlockState> void cPathBlockCommandT<BlockState>::SetContext(cp::cIBaseParser *parser, void *state)
{
    cBlockCommand::SetContext(parser, state);
    mBlock = static_cast<BlockState *>(state);
    mValue = &mPathState;
    AddCommand(new cPathPointCommand("p"));
    AddCommand(new cPathDeltaPointCommand("dp"));
    AddCommand(new cPathVelocityCommand("v"));
    AddCommand(new cPathSpeedCommand("s"));
    AddCommand(new cPathTimeCommand("t"));
    AddCommand(new cPathDeltaTimeCommand("dt"));
    AddCommand(new cPathPointCommand("position"));
    AddCommand(new cPathDeltaPointCommand("deltaPosition"));
    AddCommand(new cPathVelocityCommand("velocity"));
    AddCommand(new cPathSpeedCommand("speed"));
    AddCommand(new cPathTimeCommand("time"));
    AddCommand(new cPathDeltaTimeCommand("deltaTime"));
}

template <class BlockState> void cPathBlockCommandT<BlockState>::StorePath()
{
    cTSParticlePath &path = mBlock->mDescription.mPath;
    mPathState.mPath.EndPath();
    path.mPoints.clear();
    path.mFlags = 0;
    mPathState.mPath.GetPoints(&path.mPoints);
}

template class cPathBlockCommandT<cParticlesState>;
template class cPathBlockCommandT<cMetaParticlesState>;

void cParticlePathCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    uint64_t &flags = mBlock->mDescription.mFlags;
    flags |= args->TakeSwitch("tractor") ? ParticleFlags::kTractorPath : ParticleFlags::kFreePath;
    if (args->TakeSwitch("noSnap"))
        flags &= ~ParticleFlags::kSnapPath;
    else
        flags |= ParticleFlags::kSnapPath;
    mPreExtend = args->TakeSwitch("preExtend");
    mPostExtend = args->TakeSwitch("postExtend");
    mPathState.mPath.BeginPath();
    mParser->PushOpenBlock(this);
}

void cParticlePathCommand::EndBlock()
{
    StorePath();
    uint32_t &flags = mBlock->mDescription.mPath.mFlags;
    if (mPreExtend) flags |= cTSParticlePath::kPreExtend;
    if (mPostExtend) flags |= cTSParticlePath::kPostExtend;
}

void cPathPointCommand::Execute(cp::cIArguments *args)
{
    mDescription->mPath.AddPosition(fxargs::EvalVector(mParser, args->PositionalExactly(1)[0]));
}
void cPathDeltaPointCommand::Execute(cp::cIArguments *args)
{
    mDescription->mPath.AddDeltaPosition(fxargs::EvalVector(mParser, args->PositionalExactly(1)[0]));
}
void cPathVelocityCommand::Execute(cp::cIArguments *args)
{
    mDescription->mPath.AddVelocity(fxargs::EvalVector(mParser, args->PositionalExactly(1)[0]));
}
void cPathSpeedCommand::Execute(cp::cIArguments *args) { mDescription->mPath.AddSpeed(mParser->EvalFloat(args->PositionalExactly(1)[0])); }
void cPathTimeCommand::Execute(cp::cIArguments *args) { mDescription->mPath.AddTime(mParser->EvalFloat(args->PositionalExactly(1)[0])); }
void cPathDeltaTimeCommand::Execute(cp::cIArguments *args)
{
    mDescription->mPath.AddDeltaTime(mParser->EvalFloat(args->PositionalExactly(1)[0]));
}

// ==== the commands of `particles` ===========================================================================================

void cGroupParticlesCommand::Execute(cp::cIArguments *args) { AddNamedEffect(args, cTSParticlesComponentDescription::kComponentType); }

void cParticleColorCommand::Execute(cp::cIArguments *args) { Description().ParseColor(mParser, args); }
void cParticleAlphaCommand::Execute(cp::cIArguments *args) { Description().ParseAlpha(mParser, args); }
void cParticleSizeCommand::Execute(cp::cIArguments *args) { Description().ParseSize(mParser, args); }
void cParticleLifeCommand::Execute(cp::cIArguments *args) { Description().ParseLife(mParser, args); }

void cParticleAspectCommand::Execute(cp::cIArguments *args)
{
    Description().ParseAspect(mParser, args);
    Description().mFlags |= ParticleFlags::kAspect;
}

void cParticleTerrainRepelCommand::Execute(cp::cIArguments *args)
{
    Description().mFlags |= ParticleFlags::kTerrainRepel;
    Description().ParseTerrainRepel(mParser, args);
}

void cParticleEmitCommand::Execute(cp::cIArguments *args)
{
    cTSParticlesDescription &d = Description();
    d.ParseEmit(mParser, args);
    if (args->TakeSwitch("base")) d.mFlags |= ParticleFlags::kBaseEmit;
    if (args->TakeSwitch("radial")) d.mFlags |= ParticleFlags::kRadialEmit;
    if (args->TakeSwitch("scaleExisting")) d.mFlags |= ParticleFlags::kScaleExisting;
    const auto nearZero = [](float value) { return std::fabs(static_cast<double>(value)) < 1e-6; };
    if (nearZero(d.mEmitVolume.x) && nearZero(d.mEmitVolume.y)) d.mFlags |= ParticleFlags::kNoEmitVolume;
}

namespace {
constexpr float kDefaultRate = 30.0f;
}

void cParticleRateCommand::Execute(cp::cIArguments *args)
{
    cTSParticlesDescription &d = Description();
    ParseEffectCurveOr(&d.mRate, args, mParser, kDefaultRate);
    TakeRateSwitches(args, mParser, Block());
}

void cParticleInjectCommand::Execute(cp::cIArguments *args)
{
    cTSParticlesDescription &d = Description();
    ParseEffectConstantOr(&d.mRate, args, mParser, kDefaultRate);
    d.mFlags |= ParticleFlags::kInject;
    TakeRateSwitches(args, mParser, Block());
}

void cParticleMaintainCommand::Execute(cp::cIArguments *args)
{
    cTSParticlesDescription &d = Description();
    ParseEffectConstantOr(&d.mRate, args, mParser, kDefaultRate);
    d.mFlags |= ParticleFlags::kMaintain;
    TakeRateSwitches(args, mParser, Block());
}

void cParticleStretchCommand::Execute(cp::cIArguments *args)
{
    Description().mStretch = mParser->EvalFloat(args->PositionalExactly(1)[0]);
}

void cParticleDeathEffectCommand::Execute(cp::cIArguments *args) { Description().mDeathEffect = args->PositionalExactly(1)[0]; }

void cParticleAlignmentCommand::Execute(cp::cIArguments *args)
{
    Description().mAlignment = static_cast<uint8_t>(ts2_rva_10fd18c.Lookup(args->PositionalExactly(1)[0]));
}

void cParticleFramesCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSParticlesDescription &d = Description();
    fxargs::TakeFloat(mParser, args, "speed", d.mFrameSpeed);
    if (const char *const *count = args->TakeSwitchArgumentsExactly("count", 1))
        d.mFrameCount = static_cast<uint8_t>(mParser->EvalUint(count[0]));
    if (const char *const *start = args->TakeSwitchArgumentsExactly("start", 1))
        d.mFrameStart = static_cast<uint8_t>(mParser->EvalUint(start[0]));
}

void cParticleMaterialCommand::Execute(cp::cIArguments *args)
{
    const char *const *const name = args->PositionalExactly(1);
    cTSParticlesDescription &d = Description();
    if (d.mFlags & ParticleFlags::kShape) throw cp::cError("Cannot specify %s with a shape", GetName());
    d.mMaterial = name[0];
    d.mFlags |= ParticleFlags::kMaterial;
    if (args->TakeSwitch("light")) d.mFlags |= ParticleFlags::kLit;
}

void cParticleShapeCommand::Execute(cp::cIArguments *args)
{
    const char *const *const name = args->PositionalExactly(1);
    cTSParticlesDescription &d = Description();
    if (d.mFlags & ParticleFlags::kMaterial) throw cp::cError("Cannot specify shape with a custom material");
    d.mMaterial = name[0];
    d.mFlags |= ParticleFlags::kShape;
    if (args->TakeSwitch("light")) d.mFlags |= ParticleFlags::kLit;
}

// `texture name ...`: the name may be left out once there is one.
void cParticleTextureCommand::Execute(cp::cIArguments *args)
{
    cTSParticlesDescription &d = Description();
    uint32_t count = 1;
    const char *const *const name = d.mMaterial.empty() ? args->PositionalExactly(1) : args->Positional(&count, 0, 1);
    if (d.mFlags & ParticleFlags::kShape) throw cp::cError("Cannot specify %s with a shape", GetName());
    if (d.mFlags & ParticleFlags::kMaterial) throw cp::cError("Cannot specify %s with a custom material", GetName());
    if (static_cast<int32_t>(count) > 0) d.mMaterial = name[0];
    d.mFlags &= ~(ParticleFlags::kAcceptOverride | ParticleFlags::kAcceptComposite);
    if (const char *const *tile = args->TakeSwitchArguments("tile", &count, 1, 2)) { // how many frames across and down
        d.mTile[0] = static_cast<uint8_t>(mParser->EvalUint(tile[0]));
        d.mTile[1] = static_cast<int32_t>(count) > 1 ? static_cast<uint8_t>(mParser->EvalUint(tile[1])) : 1;
        if ((d.mTile[0] & (d.mTile[0] - 1)) != 0 || (d.mTile[1] & (d.mTile[1] - 1)) != 0)
            throw cp::cError("Tile counts must be factors of two");
    }
    if (const char *const *draw = args->TakeSwitchArgumentsExactly("draw", 1))
        d.mDraw = static_cast<uint8_t>(ts2_rva_10fd180.Lookup(draw[0]));
    if (const char *const *layer = args->TakeSwitchArgumentsExactly("layer", 1))
        d.mLayer = static_cast<float>(mParser->EvalInt(layer[0]));
    if (const char *const *layer = args->TakeSwitchArgumentsExactly("directLayer", 1)) {
        d.mLayer = static_cast<float>(mParser->EvalInt(layer[0]));
        d.mFlags |= ParticleFlags::kDirectLayer;
    }
    if (args->TakeSwitch("light")) d.mFlags |= ParticleFlags::kLit;
    if (args->TakeSwitch("acceptOverride")) d.mFlags |= ParticleFlags::kAcceptOverride;
    if (args->TakeSwitch("acceptComposite")) d.mFlags |= ParticleFlags::kAcceptComposite;
}

void cParticleRandomWalkCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSParticlesDescription &d = Description();
    d.mFlags |= ParticleFlags::kRandomWalk;
    fxargs::TakeSpread(mParser, args, "delay", fxargs::kAnyCount, d.mWalkDelay);
    fxargs::TakeSpread(mParser, args, "strength", fxargs::kAnyCount, d.mWalkStrength);
    uint32_t count;
    if (const char *const *turn = args->TakeSwitchArguments("turn", &count, 1, fxargs::kAnyCount)) {
        d.mWalkTurn.x = fxargs::EvalFraction(mParser, turn[0]);
        d.mWalkTurn.y = static_cast<int32_t>(count) > 1 ? fxargs::EvalFraction(mParser, turn[1]) : 0.0f;
    }
}

void cParticleAttractorCommand::Execute(cp::cIArguments *args)
{
    cTSParticleAttractor attractor;
    attractor.Parse(mParser, args);
    Description().mAttractors.push_back(attractor);
    Description().mFlags |= ParticleFlags::kAttractor;
}

void cParticleCollideCommand::Execute(cp::cIArguments *args)
{
    AddNamedCollider(mParser, args, args->PositionalExactly(1)[0], Description());
    Description().mFlags |= ParticleFlags::kCollide;
}

// `collider-plane corner side side`
void cParticlePlaneCollisionCommand::Execute(cp::cIArguments *args)
{
    const char *const *const plane = args->PositionalExactly(3);
    cTSParticleCollider collider;
    collider.mName = "plane";
    collider.mBounce = 1.0f;
    collider.Parse(mParser, args);
    for (int i = 0; i < 3; ++i) collider.mPlane[i] = fxargs::EvalVector(mParser, plane[i]);
    Description().mColliders.push_back(collider);
}

void cParticleTerrainCollideCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSParticlesDescription &d = Description();
    d.mFlags |= ParticleFlags::kTerrainCollide;
    TakeTerrainCollision(mParser, args, d, d.mFlags,
                         {ParticleFlags::kPinToTerrain, ParticleFlags::kSticky, ParticleFlags::kKillOutsideTerrain, ParticleFlags::kLimitHeight});
}

// Each `rotate` sets the same turn until one gives a shape's -axis; the next one then sets the second turn.
void cParticleRotateCommand::Execute(cp::cIArguments *args)
{
    cTSParticlesDescription &d = Description();
    // ORIGINAL-BUG: the limit of two is only checked with -axis: a third `rotate` writes past the arrays before that.
    const uint8_t turn = d.mRotateCount;
    ParseEffectCurve(&d.mRotateCurve[turn], args, mParser, 0);
    float vary;
    if (fxargs::TakeFraction(mParser, args, "vary", vary)) d.mRotateVary[turn] = vary > 0.0f ? Vector2{-vary, vary} : Vector2{1.0f, 1.0f};
    fxargs::TakePair(mParser, args, "multVaryRange", 2, fxargs::kAnyCount, d.mRotateVary[turn]);
    fxargs::TakeFloat(mParser, args, "offset", d.mRotateOffset[turn]);
    if (const char *const *axis = args->TakeSwitchArgumentsExactly("axis", 1)) {
        if (!(d.mFlags & ParticleFlags::kShape)) throw cp::cError("Cannot specify rotate -axis except on a shape");
        if (turn > 1) throw cp::cError("Too many rotate commands - limit of 2");
        d.mRotateAxis[turn] = fxargs::EvalVector(mParser, axis[0]);
        ++d.mRotateCount;
    }
    uint32_t count;
    if (const char *const *pivots = args->TakeSwitchArguments("pivot", &count, 1, fxargs::kAnyCount)) {
        d.mPivots.clear();
        for (uint32_t i = 0; i < count; ++i) {
            const Vector3 pivot = fxargs::EvalVector(mParser, pivots[i]);
            d.mPivots.emplace_back(pivot.x, pivot.y, pivot.z);
        }
    }
    fxargs::TakeVector(mParser, args, "pivotVary", d.mPivotVary);
}

void cParticleSourceCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSParticlesDescription &d = Description();
    d.mFlags &= ~ParticleFlags::kRoundSource;
    ParticleSourceBox box;
    if (!TakeSourceShape(mParser, args, d, d.mFlags, ParticleFlags::kRoundSource, box)) throw cp::cError("no source shape specified");
    Vector3 offset;
    if (fxargs::TakeVector(mParser, args, "offset", offset)) box.Move(offset);
    d.mSourceMax = box.mMax;
    d.mSourceMin = box.mMin;
    if (const char *const *constrain = args->TakeSwitchArgumentsExactly("constrain", 1)) d.mConstrain = constrain[0];
    fxargs::TakeVector(mParser, args, "constrainOffset", d.mConstrainOffset);
    if (args->TakeSwitch("scaleParticles")) d.mFlags |= ParticleFlags::kScaleParticles;
    TakeHeightRange(mParser, args, d, d.mFlags, ParticleFlags::kHeightRange);
    if (args->TakeSwitch("resetIncoming")) d.mFlags |= ParticleFlags::kResetIncoming;
}

namespace {

// The screw switches of force and warp.
void TakeScrew(cp::cIBaseParser *parser, cp::cIArguments *args, cTSParticlesDescription &d)
{
    float screw;
    if (fxargs::TakeFloat(parser, args, "screw", screw)) d.mScrew = screw * 0.02f;
    uint32_t count;
    if (const char *const *radius = args->TakeSwitchArguments("screwRadius", &count, 1, fxargs::kAnyCount))
        SetEffectCurve(&d.mScrewRadius, radius, count, parser, 0.0f);
    if (const char *const *speed = args->TakeSwitchArgumentsExactly("screwRadiusToSpeed", 1))
        d.mScrewRadiusToSpeed = static_cast<uint8_t>(ts2_rva_10fd198.Lookup(speed[0]));
    fxargs::TakeFraction(parser, args, "screwRadiusVary", d.mScrewRadiusVary);
    if (fxargs::TakeFloat(parser, args, "screwRadiusMax", d.mScrewRadiusMax) && d.mScrewRadiusMax < 0.0f) d.mScrewRadiusMax = 100.0f;
    if (const char *const *angle = args->TakeSwitchArguments("screwAngle", &count, 1, fxargs::kAnyCount))
        SetEffectCurve(&d.mScrewAngle, angle, count, parser, 0.0f);
    if (const char *const *speed = args->TakeSwitchArgumentsExactly("screwAngleToSpeed", 1))
        d.mScrewAngleToSpeed = static_cast<uint8_t>(ts2_rva_10fd198.Lookup(speed[0]));
    fxargs::TakeFraction(parser, args, "screwAngleVary", d.mScrewAngleVary);
}

} // namespace

void cParticleWarpCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSParticlesDescription &d = Description();
    TakeScrew(mParser, args, d);
    TakeWiggles(mParser, args, d);
    // A bloom is a strength (0 to 1) and a size (0 to 16), one for the alpha and one for the size.
    const auto readBloom = [this](const char *const *words, uint8_t &strength, uint8_t &size) {
        strength = BloomByte(mParser->EvalFloat(words[0]));
        size = BloomByte(mParser->EvalFloat(words[1]) * 0.0625f);
    };
    if (const char *const *words = args->TakeSwitchArgumentsExactly("screenBloom", 2)) {
        readBloom(words, d.mBloom[1], d.mBloom[0]);
        readBloom(words, d.mBloom[3], d.mBloom[2]);
    }
    if (const char *const *words = args->TakeSwitchArgumentsExactly("bloomAlpha", 2)) readBloom(words, d.mBloom[1], d.mBloom[0]);
    if (const char *const *words = args->TakeSwitchArgumentsExactly("bloomSize", 2)) readBloom(words, d.mBloom[3], d.mBloom[2]);
}

void cParticleForceCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSParticlesDescription &d = Description();
    if (args->TakeSwitch("reset")) d.mForce = {0.0f, 0.0f, 0.0f};
    TakeGravity(mParser, args, d);
    uint32_t count;
    if (const char *const *words = args->TakeSwitchArguments("wind", &count, 1, fxargs::kAnyCount)) { // a direction, a strength
        Vector3 wind = fxargs::EvalVector(mParser, words[0]);
        if (static_cast<int32_t>(count) > 1) wind = wind * mParser->EvalFloat(words[1]);
        d.mForce = wind + d.mForce;
    }
    fxargs::TakeFloat(mParser, args, "globalWind", d.mGlobalWind);
    TakeScrew(mParser, args, d);
    TakeBomb(mParser, args, fxargs::kAnyCount, d);
    fxargs::TakeFloat(mParser, args, "drag", d.mDrag);

    cTSParticleAttractor attractor;
    if (attractor.Parse(mParser, args, "attractor")) {
        d.mAttractors.push_back(attractor);
        d.mFlags |= ParticleFlags::kAttractor;
    }
    attractor.Reset();
    if (const char *const *preset = args->TakeSwitchArguments("presetAttractor", &count, 2, fxargs::kAnyCount)) { // a strength, a curve
        attractor.SetStrength(mParser->EvalFloat(preset[0]));
        cTSEffectCurve curve;
        curve.SetValues(fxargs::EvalFloats(mParser, preset, count, 1));
        attractor.SetCurve(curve);
        d.mAttractors.push_back(attractor);
        d.mFlags |= ParticleFlags::kAttractor;
    }
    TakeTerrainRepel(mParser, args, d, d.mFlags, ParticleFlags::kTerrainRepel);
}
