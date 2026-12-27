// cTSEffectsParser (lanes WU, 261202a): see ts/cTSEffectsParser.h.
#include "ts/cTSEffectsParser.h"

#include "gz/CommandParser.h"
#include "gz/EffectCommands.h"
#include "gz/ParticleCommands.h"
#include "gz/cBaseParser.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ts/cTSEffectCurve.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSEffectsParserCommands.h"
#include "ts/cTSEffectsResource.h"

#include <cctype>
#include <cmath>
#include <cstring>
#include <new>
#include <vector>

using nGZCommandParser::cBaseParser;

// ---- construction and destruction ------------------------------------------------------------------------------------
// The members' initializers are the constructor's stores; the destructor is the members' own, in reverse order.

cTSEffectsParser::cTSEffectsParser() = default;
cTSEffectsParser::~cTSEffectsParser() noexcept = default;

cIGZUnknown *__cdecl cTSEffectsParser::Create()
{
    void *const memory = ::operator new(sizeof(cTSEffectsParser));
    if (!memory) return nullptr;
    return static_cast<cIGZUnknown *>(::new (memory) cTSEffectsParser());
}

// ---- the bodies ------------------------------------------------------------------------------------------------------

bool cTSEffectsParser::Initialise(uint8_t caseSensitive)
{
    if (!cBaseParser::Initialise(caseSensitive)) return false;
    SetVersionRange(1, 0x16);
    // The registrars of the command files take the parser by its cIBaseParser face.
    nGZCommandParser::cIBaseParser *const face = this;
    RegisterEffectsParserCommands(face);
    RegisterParticleEffectBlock(face);
    RegisterDecalEffectBlock(face);
    RegisterMetaParticleEffectBlock(face);
    RegisterModelEffectBlock(face);
    RegisterSequenceEffectBlock(face);
    RegisterCameraEffectBlocks(face);
    RegisterWaterEffectBlock(face);
    RegisterScreenEffectBlock(face);
    RegisterLightEffectBlock(face);
    return true;
}

void cTSEffectsParser::Reset()
{
    cBaseParser::Reset();
    mRemaps.clear();
    for (const fx::CountedRef<cITSVisualEffect> &effect : mTestEffects)
        if (effect.Get()) effect->StopEffect(1);
    mTestEffects.clear();
    mTestEffectStarts.clear();
    mEffectName.mString.clear();
    mOpenResource = nullptr;
    mGameTime = mRealTime = 0;
    mLocations.clear();
}

bool cTSEffectsParser::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kEffectsIID) {
        *out = static_cast<cITSEffectsParser *>(this);
        AddRef();
        return true;
    }
    return cBaseParser::QueryInterface(iid, out);
}

void cTSEffectsParser::SetManager(cIGZUnknown *manager)
{
    mManager.Assign(static_cast<cITSEffectsManager *>(manager));
    mTrackLocations = 0;
}
void cTSEffectsParser::SetDescriptions(cIGZUnknown *descriptions)
{
    mDescriptions.Assign(static_cast<cITSEffectsCollection *>(descriptions));
}
void cTSEffectsParser::SetResourceManager(cIGZUnknown *resources)
{
    mResourceManager.Assign(static_cast<cIGZPersistResourceManager *>(resources));
}
void cTSEffectsParser::SetTargetSegment(cIGZUnknown *segment) { mTargetSegment.Assign(static_cast<cIGZPersistDBSegment *>(segment)); }

const char *cTSEffectsParser::FindLocation(const char *name, int32_t variant)
{
    cRZString key;
    key.Sprintf("%s:%d", name, variant);
    for (char &c : key.mString) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const char *result = nullptr;
    const auto found = mLocations.find(key.mString);
    if (found != mLocations.end()) result = found->second.c_str();
    return result;
}

void cTSEffectsParser::Apply()
{
    for (size_t i = 0; i < mTestEffects.size(); ++i) mTestEffects[i]->StartEffect(mTestEffectStarts[i]);
}

// ---- the group commands' components ----------------------------------------------------------------------------------

namespace {

using nGZCommandParser::cError;
using nGZCommandParser::cIArguments;

constexpr double kTwoPi = 6.2831855f; // the game's float constant, widened

// The three angles of a rotation command: the argument turned to radians in double, then the sine and cosine of the double.
struct Turn {
    float sine, cosine;
};
Turn TurnOf(float turns)
{
    const double angle = static_cast<double>(turns) * kTwoPi;
    return {static_cast<float>(std::sin(angle)), static_cast<float>(std::cos(angle))};
}

// "-flag index bool": the debug flags' bit `index` is part of the mask, and part of the value when the bool is true.
constexpr uint32_t kLastDebugFlag = 0x1f;

} // namespace

void cTSEffectsParser::ParseComponent(cIArguments *args, EffectComponent &component)
{
    fx::EffectsTransform &place = component.mPlacement;
    // `-switch` arguments are evaluated in the order the switches are taken: the placement first.
    if (const char *const *argv = args->TakeSwitchArgumentsExactly("offset", 1)) {
        float offset[3];
        EvalVector3(offset, argv[0], 1);
        place.Translate({offset[0], offset[1], offset[2]});
    }
    if (const char *const *argv = args->TakeSwitchArgumentsExactly("rotateZ", 1)) {
        const Turn turn = TurnOf(EvalFloat(argv[0]));
        place.TurnZ(turn.sine, turn.cosine);
    }
    if (const char *const *argv = args->TakeSwitchArgumentsExactly("rotateY", 1)) {
        place.RotateY(static_cast<float>(static_cast<double>(EvalFloat(argv[0])) * kTwoPi));
    }
    if (const char *const *argv = args->TakeSwitchArgumentsExactly("rotateX", 1)) {
        place.RotateX(static_cast<float>(static_cast<double>(EvalFloat(argv[0])) * kTwoPi));
    }
    if (const char *const *argv = args->TakeSwitchArgumentsExactly("rotateXYZ", 3)) {
        // The turns about z, y and x, in that order.
        const Turn z = TurnOf(EvalFloat(argv[2]));
        place.TurnZ(z.sine, z.cosine);
        const Turn y = TurnOf(EvalFloat(argv[1]));
        place.TurnY(y.sine, y.cosine);
        const Turn x = TurnOf(EvalFloat(argv[0]));
        place.TurnX(x.sine, x.cosine);
    }
    if (const char *const *argv = args->TakeSwitchArgumentsExactly("rotateZXY", 3)) {
        const Turn y = TurnOf(EvalFloat(argv[2]));
        place.TurnY(y.sine, y.cosine);
        const Turn x = TurnOf(EvalFloat(argv[1]));
        place.TurnX(x.sine, x.cosine);
        const Turn z = TurnOf(EvalFloat(argv[0]));
        place.TurnZ(z.sine, z.cosine);
    }
    if (const char *const *argv = args->TakeSwitchArgumentsExactly("scale", 1)) place.ScaleBy(EvalFloat(argv[0]));

    // The detail range: lodRange gives both ends, lod one value for both, and neither gives 1..5. A select's members share
    // their group's range, so no LOD there.
    if (const char *const *range = args->TakeSwitchArgumentsExactly("lodRange", 2)) {
        if (mSelectGroup != 0) throw cError("Can't specify LOD in a select");
        component.mMinDetail = static_cast<uint8_t>(EvalUint(range[0]));
        component.mMaxDetail = static_cast<uint8_t>(EvalUint(range[1]));
    } else if (const char *const *lod = args->TakeSwitchArgumentsExactly("lod", 1)) {
        if (mSelectGroup != 0) throw cError("Can't specify LOD in a select");
        component.mMinDetail = component.mMaxDetail = static_cast<uint8_t>(EvalUint(lod[0]));
    } else {
        component.mMinDetail = 1;
        component.mMaxDetail = 5;
    }

    // Each scale: one value for both ends, or the two.
    static const char *const kScaleNames[3] = {"emitScale", "sizeScale", "alphaScale"};
    for (int i = 0; i < 3; ++i) {
        uint32_t count;
        if (const char *const *argv = args->TakeSwitchArguments(kScaleNames[i], &count, 1, 2)) {
            const float first = EvalFloat(argv[0]);
            component.mBlend[2 * i] = first;
            component.mBlend[2 * i + 1] = static_cast<int32_t>(count) < 2 ? first : EvalFloat(argv[1]);
        }
    }

    if (const char *const *argv = args->TakeSwitchArgumentsExactly("prob", 1)) {
        if (mSelectGroup == 0) throw cError("-prob only valid inside a select group");
        // The weight in 0..65535: the value scaled and rounded to nearest even (the magic 1.5 * 2^23 sum), the low 16 bits.
        const float weight = static_cast<float>(static_cast<double>(EvalFloat(argv[0])) * 65535.0 + 12582912.0);
        int32_t bits;
        std::memcpy(&bits, &weight, sizeof(bits));
        component.mChoiceWeight = static_cast<uint16_t>(bits);
    }
    if (const char *const *argv = args->TakeSwitchArgumentsExactly("timeScale", 1)) component.mWeight = EvalFloat(argv[0]);

    if (args->TakeSwitch("ignoreLength")) component.mComponentFlags |= 1;
    if (args->TakeSwitch("respectLength")) component.mComponentFlags &= ~1u;
    if (args->TakeSwitch("ignoreParams")) component.mComponentFlags |= 0x20;
    while (const char *const *argv = args->TakeSwitchArgumentsExactly("flag", 2)) {
        const int32_t index = EvalInt(argv[0]);
        const bool value = EvalBool(argv[1]);
        if (static_cast<uint32_t>(index) > kLastDebugFlag) throw cError("invalid flag");
        component.mDebugMask |= 1u << index;
        if (value) component.mDebugValue |= 1u << index;
    }
}

namespace {
// The flags every group component starts with: from the parser's two flag bytes, and the command's own.
void SetFlag(uint32_t &flags, uint32_t bit, bool on)
{
    if (on) flags |= bit;
    else flags &= ~bit;
}
} // namespace

void cTSEffectsParser::AddGroupEffect(cIArguments *args, const char *name, int32_t kind, bool ignoreLength)
{
    EffectComponent component;
    if (mDescriptions.Get() && !mDescriptions->GetDescription(name, kind, nullptr)) throw cError("No such description: '%s'", name);
    component.mName.assign(GetNamespacePath());
    component.mName.append(name);
    component.mChoiceGroup = static_cast<uint16_t>(mSelectGroup);
    component.mType = kind;
    SetFlag(component.mComponentFlags, 2, mChainFollowers != 0);
    SetFlag(component.mComponentFlags, 8, mAttachEvents != 0);
    SetFlag(component.mComponentFlags, 1, ignoreLength);
    AddComponent(args, component);
}

void cTSEffectsParser::AddGroupObject(cIArguments *args, cITSComponentDescription *description, bool ignoreLength)
{
    EffectComponent component;
    if (mDescriptions.Get()) component.mIndex = static_cast<int32_t>(mDescriptions->AddDescription(nullptr, description));
    component.mType = description->GetType();
    component.mChoiceGroup = static_cast<uint16_t>(mSelectGroup);
    SetFlag(component.mComponentFlags, 1, ignoreLength);
    AddComponent(args, component);
}

void cTSEffectsParser::AddComponent(cIArguments *args, EffectComponent &component)
{
    ParseComponent(args, component);
    mEffect.mComponents.push_back(component);
    mEffect.mParams[0] |= component.mDebugMask;
}

// ---- the curve ---------------------------------------------------------------------------------------------------------

void __cdecl ParseEffectCurve(cTSEffectCurve *curve, cIArguments *args, nGZCommandParser::cIBaseParser *face, uint32_t least)
{
    uint32_t kind = cTSEffectCurve::kList;
    uint32_t count = 0;
    const char *const *items;
    if (args->HasSwitch("sin")) {
        kind = cTSEffectCurve::kWave;
        items = args->TakeSwitchArguments("sin", &count, least, 0x7fffffff);
    } else {
        items = args->Positional(&count, least, 0x7fffffff);
    }
    curve->SetKind(kind);
    std::vector<float> values;
    for (uint32_t i = 0; i < count; ++i) values.push_back(face->EvalFloat(items[i]));
    curve->SetValues(values);
}

void ParseEffectCurveOr(cTSEffectCurve *curve, cIArguments *args, nGZCommandParser::cIBaseParser *face, float fallback)
{
    uint32_t count = 0;
    const char *const *words;
    if (args->HasSwitch("sin")) {
        words = args->TakeSwitchArguments("sin", &count, 0, 0x7fffffff);
        curve->SetKind(cTSEffectCurve::kWave);
    } else {
        words = args->Positional(&count, 0, 0x7fffffff);
        curve->SetKind(cTSEffectCurve::kList);
    }
    SetEffectCurve(curve, words, count, face, fallback);
}

void SetEffectCurve(cTSEffectCurve *curve, const char *const *words, uint32_t count, nGZCommandParser::cIBaseParser *face, float fallback)
{
    if (static_cast<int32_t>(count) < 1) {
        curve->SetConstant(fallback);
        return;
    }
    std::vector<float> values;
    for (uint32_t i = 0; i < count; ++i) values.push_back(face->EvalFloat(words[i]));
    curve->SetValues(values);
}

void ParseEffectConstantOr(cTSEffectCurve *curve, cIArguments *args, nGZCommandParser::cIBaseParser *face, float fallback)
{
    uint32_t count;
    const char *const *const words = args->Positional(&count, 0, 0x7fffffff);
    curve->SetConstant(static_cast<int32_t>(count) > 0 ? face->EvalFloat(words[0]) : fallback);
}
