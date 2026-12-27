#include "ts/cTSEffectsParserCommands.h"

#include "game/owned.h"
#include "gz/CommandParser.h"
#include "gz/ParticleCommands.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/HexParse.h"
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h"
#include "ts/EffectArguments.h"
#include "ts/cITSVisualEffectFull.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSEffectsParser.h"
#include "ts/cTSEffectsResource.h"

#include <cctype>
#include <string>

namespace cp = nGZCommandParser;
using fxdesc::Vector3;

TS2_OWNED_STATIC(cp::EnumTable, 10fc874); // timeline's kinds

namespace {

std::string LowerCase(std::string text)
{
    for (char &c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

cGZPersistResourceKey EffectsResourceKey(uint32_t instance)
{
    return {cTSEffectsResource::kResourceType, 0xea5118b1, instance, 0};
}

// `name number`: a line of a lookup.
void AddId(std::map<std::string, uint32_t> &ids, cp::cIBaseParser *parser, cp::cIArguments *args)
{
    const char *const *const words = args->PositionalExactly(2);
    ids[LowerCase(words[0])] = parser->EvalUint(words[1]);
}

} // namespace

void RegisterEffectsParserCommands(cp::cIBaseParser *parser)
{
    const auto add = [parser](cp::cICommand *command) { parser->RegisterCommand(command); };
    add(new cTextureIDCommand("textureID"));
    add(new cModelIDCommand("modelID"));
    add(new cSoundIDCommand("soundID"));
    add(new cBrushIDCommand("brushID"));
    add(new cEffectIDCommand("effectID"));
    add(new cEffectGroupIDCommand);
    add(new cEffectGroupIDInstanceCommand("instance"));
    add(new cTestEffectCommand("testEffect"));
    add(new cMessageTriggerCommand("messageTrigger"));
    add(new cEffectRemapCommand("setPriority"));
    add(new cEffectsResourceCommand);
    add(new cLoadResourceCommand("loadResource"));
    add(new cTimelineCommand);
    add(new cGroupEffectCommand);
}

// ==== the lookups and messages ==============================================================================================

void cTextureIDCommand::Execute(cp::cIArguments *args) { AddId(Parser()->mTextureIds, mParser, args); }
void cModelIDCommand::Execute(cp::cIArguments *args) { AddId(Parser()->mModelIds, mParser, args); }
void cBrushIDCommand::Execute(cp::cIArguments *args) { AddId(Parser()->mBrushIds, mParser, args); }

void cSoundIDCommand::Execute(cp::cIArguments *args)
{
    const char *const *const words = args->PositionalExactly(2);
    Parser()->mSoundIds[LowerCase(words[0])] = hexparse::ParseHex32(words[1]);
}

void cEffectIDCommand::Execute(cp::cIArguments *args)
{
    const char *const *const words = args->PositionalExactly(3);
    const uint32_t first = mParser->EvalUint(words[0]);
    const uint32_t second = mParser->EvalUint(words[1]);
    const std::string effect = LowerCase(words[2]);
    if (Parser()->mDescriptions.Get()) Parser()->mDescriptions->AddMessageAlias(effect.c_str(), first, second);
}

void cEffectGroupIDInstanceCommand::Execute(cp::cIArguments *args)
{
    const char *const *const words = args->PositionalExactly(2);
    const uint32_t instance = mParser->EvalUint(words[0]);
    const std::string effect = LowerCase(words[1]);
    if (Parser()->mDescriptions.Get()) Parser()->mDescriptions->AddMessageAlias(effect.c_str(), Parser()->mEffectGroup, instance);
}

void cMessageTriggerCommand::Execute(cp::cIArguments *args)
{
    const char *const *const words = args->PositionalExactly(2);
    const EffectMessageTrigger trigger{mParser->EvalUint(words[0]), words[1]};
    if (Parser()->mDescriptions.Get()) Parser()->mDescriptions->AddMessageTrigger(trigger);
}

void cEffectRemapCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 2, 3);
    EffectRemap remap{mParser->EvalInt(words[1]), {}, false};
    if (count > 2) remap.mNewName = words[2];
    Parser()->mRemaps.emplace(words[0], remap); // the first one for a name stays
}

void cLoadResourceCommand::Execute(cp::cIArguments *args)
{
    const uint32_t instance = mParser->EvalUint(args->PositionalExactly(1)[0]);
    cRZAutoRefCount<cIGZPersistResourceManager> resources;
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(resources.AsPPVoid());
    if (!resources) return;
    cRZAutoRefCount<cITSEffectsResource> resource;
    if (!static_cast<uint8_t>(resources->GetResource(EffectsResourceKey(instance), cTSEffectsResource::kInterfaceId, resource.AsPPVoid(), 0, 0)))
        throw cp::cError("Effects resource 0x%08x not found\n", instance);
    resource->MergeInto(static_cast<cTSEffectsCollection *>(Parser()->mDescriptions.Get()));
}

void cTestEffectCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 1, 2);
    const std::string name = words[0];
    Vector3 source{32.0f, 32.0f, 10.0f}, target{0.0f, 0.0f, 0.0f};
    float sourceScale = 1.0f, scale = 1.0f;
    if (count > 1) {
        if (cp::CountValues(words[1]) == 3) {
            source = fxargs::EvalVector(mParser, words[1]);
        } else {
            // ORIGINAL-BUG: a position with any count other than three is read, and dropped.
            float position[2];
            mParser->EvalVector2(position, words[1], 1);
        }
    }
    fxargs::TakeFloat(mParser, args, "sourceScale", sourceScale);
    fxargs::TakeFloat(mParser, args, "scale", scale);
    fxargs::TakeVector(mParser, args, "trans", target);

    cTSEffectsParser *const parser = Parser();
    if (!parser->mManager->HasEffect(name.c_str())) throw cp::cError("No such effect");
    cRZAutoRefCount<nTSSG::cITSVisualEffectFull> effect;
    if (!parser->mManager->CreateVisualEffect(name.c_str(), effect.AsPPVoid())) return;
    parser->mTestEffects.emplace_back(effect.Get());

    const auto placeAt = [](const Vector3 &position, float size) {
        fx::EffectsTransform place;
        place.Reset();
        place.scale = size;
        place.translation = {position.x, position.y, position.z};
        place.flags = fx::EffectsTransform::kTranslated;
        place.Version() = 2;
        return place;
    };
    const fx::EffectsTransform from = placeAt(source, sourceScale);
    effect->UpdateFrom(&from);
    const fx::EffectsTransform inside = placeAt(target, scale);
    effect->UpdateInside(&inside);

    float speed;
    if (fxargs::TakeFloat(mParser, args, "speed", speed)) effect->Event(0, &speed, 1);
    Vector3 aim;
    if (fxargs::TakeVector(mParser, args, "target", aim)) effect->EventAlias(5, &aim.x, 1);
    parser->mTestEffectStarts.push_back(args->TakeSwitch("hard") ? 1 : 0);
}

// ==== the blocks ============================================================================================================

cTSEffectsParser *cTSEffectsParserBlockCommand::Parser() const { return static_cast<cTSEffectsParser *>(mState); }

void cEffectGroupIDCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cBlockCommandT::SetContext(parser, state);
    AddCommand(new cEffectGroupIDInstanceCommand("instance"));
}

void cEffectGroupIDCommand::Execute(cp::cIArguments *args)
{
    Parser()->mEffectGroup = mParser->EvalUint(args->PositionalExactly(1)[0]);
    mParser->PushOpenBlock(this);
}

void cEffectsResourceCommand::Execute(cp::cIArguments *args)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 2, 3);
    cTSEffectsParser *const parser = Parser();
    if (parser->mOpenResource) throw cp::cError("Can't nest resource blocks");
    if (parser->mResourceManager.Get()) {
        const uint32_t instance = mParser->EvalUint(words[0]);
        if (count > 2) mParser->EvalUint(words[1]); // the group: not used
        const char *const name = words[count > 2 ? 2 : 1];
        const cGZPersistResourceKey key = EffectsResourceKey(instance);
        if (!parser->mResourceManager->GetNewResource(key, cTSEffectsResource::kInterfaceId, parser->mOpenResource.AsPPVoid(), 0, 0))
            throw cp::cError("Could not create effects resource 0x%08x", instance);
        parser->mOpenResource->SetName(name);
        parser->mResourceKey = key;
        mOuterDescriptions = parser->mDescriptions;
        cRZAutoRefCount<cITSEffectsCollection> collection;
        parser->mOpenResource->QueryInterface(cTSEffectsCollection::kInterfaceId, collection.AsPPVoid());
        parser->mDescriptions.Assign(collection.Get());
    }
    parser->PushOpenBlock(this);
}

void cEffectsResourceCommand::EndBlock()
{
    cTSEffectsParser *const parser = Parser();
    cIGZPersistResourceManager *const resources = parser->mResourceManager.Get();
    if (!resources || !parser->mOpenResource) return;
    const cGZPersistResourceKey &key = parser->mResourceKey;
    fx::CountedRef<cIGZPersistDBSegment> segment = parser->mTargetSegment;
    if (!segment.Get() && !resources->FindSegmentWithID(key.group, segment.Address()))
        throw cp::cError("couldn't find segment for effect group 0x%08x\n", key.group);
    if (segment.Get() && !resources->SaveResource(key, segment.Get()))
        throw cp::cError("couldn't save effects resource key 0x%08x\n", key.instance);
    parser->mDescriptions = mOuterDescriptions;
    parser->mOpenResource = nullptr;
}

void cTimelineCommand::Execute(cp::cIArguments *args)
{
    enum { kRealTime, kGameTime };
    const int32_t kind = ts2_rva_10fc874.Lookup(args->PositionalExactly(1)[0]);
    cTSEffectsParser *const parser = Parser();
    mOuterRealTime = parser->mRealTime;
    mOuterGameTime = parser->mGameTime;
    if (kind == kRealTime) parser->mRealTime = 1;
    if (kind == kGameTime) parser->mGameTime = 1;
    parser->PushOpenBlock(this);
}

void cTimelineCommand::EndBlock()
{
    Parser()->mRealTime = mOuterRealTime;
    Parser()->mGameTime = mOuterGameTime;
}

void cGroupEffectCommand::SetContext(cp::cIBaseParser *parser, void *state)
{
    cBlockCommandT::SetContext(parser, state);
    AddCommand(new cGroupGroupCommand("visualEffect"));
    AddCommand(new cGroupSelectCommand);
    AddCommand(new cGroupParticleSequenceCommand);
    AddCommand(new cGroupStatesCommand);
    RegisterParticleGroupCommand(this);
    RegisterDecalGroupCommand(this);
    RegisterMetaParticleGroupCommand(this);
    RegisterSoundGroupCommand(this);
    RegisterModelGroupCommand(this);
    RegisterSequenceGroupCommand(this);
    RegisterCameraGroupCommands(this);
    RegisterWaterGroupCommand(this);
    RegisterScreenGroupCommand(this);
    RegisterBrushGroupCommand(this);
    RegisterLightGroupCommand(this);
}

void cGroupEffectCommand::Execute(cp::cIArguments *args)
{
    cTSEffectsParser *const parser = Parser();
    std::string &effectName = parser->mEffectName.mString;
    if (!effectName.empty()) throw cp::cError("Can't nest effects! (Perhaps you meant visualEffect?)");
    const char *const name = args->PositionalExactly(1)[0];
    int32_t priority = 1;
    if (const char *const *words = args->TakeSwitchArgumentsExactly("priority", 1)) priority = cp::EvalIntInRange(parser, words[0], 1, 5);
    effectName = name;
    parser->mEffect = EffectEntry();
    if (parser->mTrackLocations) parser->mEffectLocation.Sprintf("%s:%d", mParser->GetFileName(), mParser->GetLine());
    TakeFlags(args);

    const auto remap = parser->mRemaps.find(effectName);
    if (remap != parser->mRemaps.end()) {
        priority = remap->second.mPriority;
        if (!remap->second.mNewName.empty()) effectName = remap->second.mNewName;
        remap->second.mUsed = true;
    }
    parser->mEffect.mVariant = static_cast<uint16_t>(priority);

    parser->mSelectGroup = 0;
    parser->mSelectCount = 0;
    parser->mChainFollowers = 0;
    parser->mAttachEvents = 0;
    parser->PushOpenBlock(this);
}

void cGroupEffectCommand::TakeFlags(cp::cIArguments *args)
{
    using namespace EffectFlags;
    static constexpr struct {
        const char *name;
        uint32_t flags;
    } kSwitches[] = {
        {"viewRelative", kViewRelative},
        {"cameraFacing", kViewRelative | kCameraFacing | kIgnoreOrientation},
        {"cameraAttached", kCameraAttached},
        {"noAutoStop", kNoAutoStop},
        {"hardStop", kHardStop},
        {"noPropagate", kIgnoreParams},
        {"ignoreParams", kIgnoreParams},
        {"applyCursor", kApplyCursor},
        {"rigid", kRigid},
        {"ignoreScale", kIgnoreScale},
        {"ignoreOrientation", kIgnoreOrientation},
        {"orientZPole", kOrientZPole},
        {"detach", kDetach},
    };
    EffectEntry &effect = Parser()->mEffect;
    for (const auto &option : kSwitches)
        if (args->TakeSwitch(option.name)) effect.mFlags |= option.flags;
    if (args->TakeSwitch("gameTime") || Parser()->mGameTime) effect.mFlags |= kGameTime;
    if (args->TakeSwitch("realTime") || Parser()->mRealTime) effect.mFlags |= kRealTime;
    if (const char *const *words = args->TakeSwitchArgumentsExactly("clampScreenSize", 2)) {
        effect.mFlags |= kClampScreenSize;
        // Narrowing (0xbce972): original stores words[0] before evaluating words[1]; only observable if EvalFloat throws and discards the effect.
        effect.SetDistanceRange({mParser->EvalFloat(words[0]), mParser->EvalFloat(words[1])});
        if (args->TakeSwitch("noSmoothClamp")) effect.mFlags |= kNoSmoothClamp;
    }
    uint32_t count;
    if (const char *const *words = args->TakeSwitchArguments("notify", &count, 1, 2)) {
        effect.mFlags |= kNotify;
        effect.mParams[1] = StringKeyParser::ParseNumber(words[0]);
        if (count > 1) effect.mParams[2] = StringKeyParser::ParseNumber(words[1]);
    }
}

void cGroupEffectCommand::EndBlock()
{
    cTSEffectsParser *const parser = Parser();
    cRZString &name = parser->mEffectName;
    if (parser->mDescriptions.Get()) parser->mDescriptions->AddEffect(name.ToChar(), &parser->mEffect);
    if (parser->mTrackLocations) {
        cRZString key;
        key.Sprintf("%s:%d", name.ToChar(), parser->mEffect.mVariant);
        parser->mLocations[LowerCase(key.mString)] = parser->mEffectLocation.mString;
    }
    name.mString.clear();
}

// ==== inside an effect ======================================================================================================

void cGroupGroupCommand::Execute(cp::cIArguments *args)
{
    const char *const name = args->PositionalExactly(1)[0];
    cTSEffectsParser *const parser = Parser();
    if (parser->mDescriptions.Get() && !parser->mDescriptions->GetEffect(name, nullptr))
        throw cp::cError("Unknown visual effect: %s", name);
    EffectComponent component;
    component.mName = name;
    component.mType = 0;
    component.mChoiceGroup = static_cast<uint16_t>(parser->mSelectGroup);
    parser->AddComponent(args, component);
}

void cGroupSelectCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSEffectsParser *const parser = Parser();
    parser->mSelectGroup = ++parser->mSelectCount;
    parser->mSelectStart = static_cast<uint32_t>(parser->mEffect.mComponents.size());
    parser->PushOpenBlock(this);
}

void cGroupSelectCommand::EndBlock()
{
    cTSEffectsParser *const parser = Parser();
    std::vector<EffectComponent> &components = parser->mEffect.mComponents;
    parser->mSelectGroup = 0;
    if (components.empty()) return; // DEVIATION(ub-fix): the original writes before the start of the (null) list

    uint32_t total = 0, unweighted = 0;
    for (size_t i = parser->mSelectStart; i < components.size(); ++i) {
        // ORIGINAL-BUG: a weight that was given counts as 1, not as what it is.
        if (components[i].mChoiceWeight != 0) ++total;
        else ++unweighted;
    }
    if (unweighted != 0) {
        const uint32_t share = (0x10000 - total) / unweighted;
        for (size_t i = parser->mSelectStart; i < components.size(); ++i) {
            if (components[i].mChoiceWeight != 0) continue;
            components[i].mChoiceWeight = static_cast<uint16_t>(share);
            total += share;
        }
    }
    // The last one takes what is missing to 0xffff. ORIGINAL-BUG: with nothing in the select that is the component before it.
    components.back().mChoiceWeight += static_cast<uint16_t>(0xffff - total);
}

void cGroupParticleSequenceCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    Parser()->mChainFollowers = 1;
    Parser()->PushOpenBlock(this);
}

void cGroupParticleSequenceCommand::EndBlock() { Parser()->mChainFollowers = 0; }

void cGroupStatesCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    Parser()->mAttachEvents = 1;
    Parser()->PushOpenBlock(this);
}

void cGroupStatesCommand::EndBlock() { Parser()->mAttachEvents = 0; }

void __cdecl RegisterSoundGroupCommand(cp::cIBlockCommand *block) { block->AddCommand(new cGroupSoundCommand("soundEffect")); }

void cGroupSoundCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSEffectsParser *const parser = Parser();
    const fx::CountedRef<cTSSoundComponentDescription> component(new cTSSoundComponentDescription);
    cTSSoundDescription &sound = component->mDescription;

    const char *const *const words = args->TakeSwitchArgumentsExactly("name", 1);
    if (!words) throw cp::cError("Need at least -name for anonymous soundEffect");
    const std::string name = LowerCase(words[0]);
    const auto id = parser->mSoundIds.find(name);
    sound.mSound = id != parser->mSoundIds.end() ? id->second : StringKeyParser::Crc24(name.c_str(), false) | 0xff000000;

    float rate;
    if (fxargs::TakeFloat(parser, args, "locationUpdateRate", rate)) sound.mRepeatPeriod = rate > 0.0f ? 1.0f / rate : 0.0f;
    fxargs::TakeFloat(parser, args, "length", sound.mDuration);
    if (fxargs::TakeFloat(parser, args, "volume", sound.mVolume)) sound.mFlags |= 2;
    if (args->TakeSwitch("virtualize")) sound.mFlags |= 1;
    parser->AddGroupObject(args, component.Get(), sound.mDuration == 0.0f);
}

void __cdecl RegisterBrushGroupCommand(cp::cIBlockCommand *block) { block->AddCommand(new cGroupBrushCommand("brushEffect")); }

void cGroupBrushCommand::Execute(cp::cIArguments *args)
{
    args->PositionalExactly(0);
    cTSEffectsParser *const parser = Parser();
    const fx::CountedRef<cTSBrushComponentDescription> component(new cTSBrushComponentDescription);
    cTSBrushDescription &brush = component->mDescription;

    // ORIGINAL-BUG: the name is not used, not even to look the brush's number up.
    if (!args->TakeSwitchArgumentsExactly("name", 1)) throw cp::cError("need at least -name for an anonymous brush effect");
    fxargs::TakeFloat(parser, args, "rate", brush.mRate);
    if (fxargs::TakeFloat(parser, args, "apply", brush.mRate)) brush.mApplies = 1;
    fxargs::TakeFloat(parser, args, "length", brush.mLength);
    if (const char *const *words = args->TakeSwitchArgumentsExactly("zoom", 1))
        brush.mZoom = cp::EvalIntInRange(parser, words[0], 1, 5) - 1;
    fxargs::TakePair(parser, args, "strength", 1, 2, brush.mStrength);
    fxargs::TakePair(parser, args, "width", 1, 2, brush.mWidth);
    fxargs::TakeFloat(parser, args, "level", brush.mLevel);
    parser->AddGroupObject(args, component.Get(), false);
}
