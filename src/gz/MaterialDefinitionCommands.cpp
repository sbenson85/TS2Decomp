#include "gz/MaterialDefinitionCommands.h"
#include "sg/cMaterialParser.h"

#include "game/owned.h"
#include "gz/CommandParser.h" // EnumTable, ThrowUnless, cError
#include "gz/ExpressionEvaluator.h"
#include "gz/GraphicServices.h" // GetShaderProgramsManagerCached
#include "gz/MaterialCommandThrowers.h" // ThrowIfNullReleasing
#include "gz/cArguments.h"
#include "gz/cFloatEvents.h"
#include "gz/cShaderProgramsDX.h"
#include "gz/cVector4fEvent.h"
#include "rz/StaticGetters.h"  // GZCOM
#include "sg/SGShaderControllers.h"
#include "sg/cApplyShaderProgramConstants.h"
#include "sg/cMaterialAttributes.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cShaderInit.h"

#include "game/vtable.h"

#include <algorithm>
#include <cstring>

// The name tables only these commands use (NameValueTable statics the image's start-up fills; the light types are
// sg/MaterialParserFunctions.h's).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f69d8); // the light types
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6b1c); // the constant binding sources ("bindingID")
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6b28); // the constant types

namespace nGZSceneGraph {

namespace cp = nGZCommandParser;

namespace {

nGZCommandParser::EnumTable &LightTypes() { return ts2_rva_10f69d8; }
nGZCommandParser::EnumTable &BindingIds() { return ts2_rva_10f6b1c; }
nGZCommandParser::EnumTable &ConstantTypes() { return ts2_rva_10f6b28; }

// COM's GetClassObject into a holder. The callers fetch COM themselves, before releasing what the out holder held (the
// order the original makes its calls in).
void GetClassObject(cIGZCOM *framework, uint32_t classId, uint32_t iid, UnknownRef &out)
{
    void **slot = out.AsPPVoid();
    framework->GetClassObject(classId, iid, slot);
}

cShaderInit *Shader(const cMaterialParser *state) { return reinterpret_cast<cShaderInit *>(state->mShader.Get()); }

cIMaterialDefinition *Definition(const cMaterialParser *state)
{
    return reinterpret_cast<cIMaterialDefinition *>(state->mMaterialDefinition.Get());
}

cIMaterialAttributes *Attributes(const cMaterialParser *state)
{
    return reinterpret_cast<cIMaterialAttributes *>(state->mAttributes.Get());
}

constexpr uint32_t kAttributesClass = 0xaad7c8cf;
constexpr uint32_t kAttributesIid = 0x0ace5c2b;
constexpr uint32_t kBinderClass = 0xaa60fff1;
constexpr uint32_t kBinderIid = 0x8a60ffeb;

// preCreate's limits: viewer render types under 0x10, at most 8 lights of the first four types and 4 of the others.
constexpr uint32_t kViewerRenderTypeLimit = 0x10;
constexpr uint32_t kFirstOtherLightType = 4;
constexpr uint32_t kMostLightsA = 8;
constexpr uint32_t kMostLightsB = 4;

// The binding sources bindConstants gives its own treatment: literal values and the material's attribute data.
constexpr uint8_t kSourceValues = 0x18;
constexpr uint8_t kSourceAttribute = 0x19;
constexpr uint8_t kSourceBoolean = 0xe;

} // namespace

// ---- setDefinition ---------------------------------------------------------------------------------------------------

void cSetDefinitionCommand::Execute(cp::cIArguments *args)
{
    cp::ThrowUnless(Definition(State())->GetMaterialType() == 0, "Multiple setShaders encountered");
    args->CheckSwitchesUsed();
    const char *const *values = args->PositionalExactly(1);
    Definition(State())->SetMaterialType(values[0]);
}
const char *cSetDefinitionCommand::GetName() { return "setDefinition"; }

// ---- addParam --------------------------------------------------------------------------------------------------------

void cAddParamCommand::Execute(cp::cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *values = args->PositionalExactly(2);
    Definition(State())->SetProperty(values[0], values[1]);
}
const char *cAddParamCommand::GetName() { return "addParam"; }

// ---- attribute -------------------------------------------------------------------------------------------------------

void cMaterialAttributeCommand::Execute(cp::cIArguments *args)
{
    cp::ThrowUnless(State()->mBlock == 1 || State()->mBlock == 2, "Syntax error -- unexpected command");
    args->CheckSwitchesUsed();
    uint32_t count = 0;
    const char *const *words = args->Positional(&count, 2, 3);
    const char *type = words[1];
    ParserFace face(State());

    // The value given (or zero) in the event of the type's width; the attribute is added from that event.
    nGZEvent::cFloatEvent float1(0.0f);
    nGZEvent::cVector2fEvent float2(0.0f, 0.0f);
    nGZEvent::cVector3fEvent float3(0.0f, 0.0f, 0.0f);
    nGZEvent::cVector4fEvent float4(0.0f, 0.0f, 0.0f, 0.0f);
    cIMaterialAttributeSource *source;
    uint32_t key;
    if (std::strcmp(type, "float1") == 0) {
        if (count == 3) float1.mValue = face.EvalFloat(words[2]);
        source = reinterpret_cast<cIMaterialAttributeSource *>(&float1);
        key = float1.GetEventType();
    } else if (std::strcmp(type, "float2") == 0) {
        if (count == 3) {
            float value[4];
            face.EvalVector2(value, words[2], 1);
            float2.mValue[0] = value[0];
            float2.mValue[1] = value[1];
        }
        source = reinterpret_cast<cIMaterialAttributeSource *>(&float2);
        key = float2.GetEventType();
    } else if (std::strcmp(type, "float3") == 0) {
        if (count == 3) {
            float value[4];
            face.EvalVector3(value, words[2], 1);
            for (int i = 0; i < 3; ++i) float3.mValue[i] = value[i];
        }
        source = reinterpret_cast<cIMaterialAttributeSource *>(&float3);
        key = float3.GetEventType();
    } else if (std::strcmp(type, "float4") == 0) {
        if (count == 3) {
            float value[4];
            face.EvalVector4(value, words[2], 1);
            for (int i = 0; i < 4; ++i) float4.mValue[i] = value[i];
        }
        source = reinterpret_cast<cIMaterialAttributeSource *>(&float4);
        key = float4.GetEventType();
    } else {
        throw cp::cError("Unknown material attribute type");
    }

    AttributeRef found;
    Attributes(State())->FindAttribute(&found, words[0], key);
    cp::ThrowUnless(found.mName == nullptr, "Material attribute already defined");
    Attributes(State())->AddAttribute(words[0], source);
}
const char *cMaterialAttributeCommand::GetName() { return "attribute"; }

// ---- attributes ------------------------------------------------------------------------------------------------------

void cMaterialAttributesCommand::SetContext(cp::cIBaseParser *parser, void *stateInterface)
{
    cMaterialParserBlock::SetContext(parser, stateInterface);
    // The child the block takes: the attribute line (the game's vtable 0xe7bd90).
    static constexpr BlockChild children[] = {
        &NewChild<cMaterialAttributeCommand>,
    };
    AddChildren(children, 1);
}

void cMaterialAttributesCommand::Execute(cp::cIArguments *args)
{
    cp::ThrowUnless(args->Count() == 1, "Wrong number of arguments");
    ParserFace(State()).PushOpenBlock(this);
    cIGZCOM *framework = GZCOM();
    // (Taking the holder's address for the out-parameter releases what it held, after the framework getter.)
    GetClassObject(framework, kAttributesClass, kAttributesIid, State()->mAttributes);
    Attributes(State())->SetName(State()->mResourceName.cell.GetText());
}
const char *cMaterialAttributesCommand::GetName() { return "attributes"; }

// ---- preCreate -------------------------------------------------------------------------------------------------------

void cPreCreateCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 1) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    ParserFace face(State());

    while (args->HasSwitch("viewerRenderType")) {
        const char *const *values = args->TakeSwitchArgumentsExactly("viewerRenderType", 1);
        const uint32_t type = face.EvalUint(values[0]);
        cp::ThrowUnless(type < kViewerRenderTypeLimit, "Viewer render type out of range");
        State()->mViewerRenderTypes.push_back(type);
    }

    uint32_t count = 0;
    if (const char *const *values = args->TakeSwitchArguments("lights", &count, 2, 0x7fffffff)) {
        cp::ThrowUnless((count & 1) == 0, "Bad -lights switch param count");
        // One more set of light counts, by light type.
        const size_t set = State()->mLights.size();
        State()->mLights.resize(set + 1);
        uint32_t withoutShadows = 0; // the first four types
        uint32_t others = 0;
        for (uint32_t i = 0; i < count; i += 2) {
            const uint32_t type = static_cast<uint32_t>(LightTypes().Lookup(values[i]));
            const uint32_t lights = face.EvalUint(values[i + 1]);
            // The type indexes the set's 13 words unchecked (the name table gives only values below that).
            State()->mLights[set].words[type] = lights;
            if (type >= kFirstOtherLightType)
                others += lights;
            else
                withoutShadows += lights;
        }
        cp::ThrowUnless(withoutShadows <= kMostLightsA && others <= kMostLightsB, "Too many lights");
    }

    if (args->TakeSwitch("deformations")) State()->mDeformations = 1;
    args->CheckSwitchesUsed();
}
const char *cPreCreateCommand::GetName() { return "preCreate"; }

// ---- shaderFragment --------------------------------------------------------------------------------------------------

void cShaderFragmentCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    args->CheckSwitchesUsed();
    cp::ThrowUnless(State()->mCompileMethod == 3, "Not in a link block");
    const char *const *values = args->PositionalExactly(1);
    static_cast<nGZGraphic4::cIShaderProgramsManager *>(nGZGraphic4::GetShaderProgramsManagerCached())->AddFragment(values[0]);
}
const char *cShaderFragmentCommand::GetName() { return "shaderFragment"; }

// ---- bindConstants ---------------------------------------------------------------------------------------------------

void cBindShaderProgramConstantsCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    ParserFace face(State());
    const uint32_t wordCount = args->PositionalCount();
    cp::ThrowUnless(wordCount != 0, "Missing base register argument");
    const char *const *words = args->PositionalExactly(wordCount);

    // The pass's binder for this program (the shader's own, else a new one given to it).
    UnknownRef binder;
    if (State()->mProgramTarget == 0) {
        if (!Shader(State())->PartAIs(State()->mPassIndex, kBinderIid, binder.AsPPVoid())) {
            cIGZCOM *framework = GZCOM();
            GetClassObject(framework, kBinderClass, kBinderIid, binder);
            Shader(State())->AddPartA(State()->mPassIndex, reinterpret_cast<cIShaderObject *>(binder.Get()));
        }
    } else {
        cp::ThrowUnless(State()->mFixedFunctionPass == 0, "In a fixed function pass");
        if (!Shader(State())->PartBIs(State()->mPassIndex, kBinderIid, binder.AsPPVoid())) {
            cIGZCOM *framework = GZCOM();
            GetClassObject(framework, kBinderClass, kBinderIid, binder);
            Shader(State())->AddPartB(State()->mPassIndex, reinterpret_cast<cIShaderObject *>(binder.Get()));
        }
    }

    cApplyShaderProgramConstants::Binding binding{};
    binding.mFile = 6;
    binding.mChannel = 4; // (the start channel, mDimension, is zero)
    binding.mRegister = face.EvalUint(words[0]);
    binding.mCount = 1;
    binding.mOffset = -1;

    if (const char *const *start = args->TakeSwitchArgumentsExactly("startChannel", 1)) {
        switch (start[0][0]) {
        case '0': case 'X': case 'x': binding.mDimension = 0; break;
        case '1': case 'Y': case 'y': binding.mDimension = 1; break;
        case '2': case 'Z': case 'z': binding.mDimension = 2; break;
        case '3': case 'W': case 'w': binding.mDimension = 3; break;
        default:
            cp::ThrowUnless(false, "BindConstants: Couldn't parse start channel, must be a number (0-3) or Channel (x, y, z, w)");
        }
    }
    if (const char *const *countArg = args->TakeSwitchArgumentsExactly("constantCount", 1))
        binding.mCount = face.EvalUint(countArg[0]);

    binding.mSource = kSourceValues;
    if (const char *const *id = args->TakeSwitchArgumentsExactly("bindingID", 1))
        binding.mSource = static_cast<uint8_t>(BindingIds().Lookup(id[0]));

    const bool pixel = State()->mProgramTarget == 2;
    if (const char *const *type = args->TakeSwitchArgumentsExactly("constantType", 1)) {
        // The register file: the constant type (0 float, 1 integer, 2 boolean) in the target's files.
        const int32_t kind = ConstantTypes().Lookup(type[0]);
        if (pixel) {
            if (kind == 0) binding.mFile = 5;
            else if (kind == 1) binding.mFile = 4;
            else if (kind == 2) binding.mFile = 3;
        } else {
            if (kind == 0) binding.mFile = 2;
            else if (kind == 1) binding.mFile = 1;
            else if (kind == 2) binding.mFile = 0;
        }
    } else {
        binding.mFile = pixel ? 3 : 0;
    }

    if (binding.mSource == kSourceValues || binding.mSource == kSourceBoolean) {
        // ORIGINAL-BUG: with no -data switch the values are the second word, read even when there is only one.
        const char *const *data = args->TakeSwitchArgumentsExactly("data", 1);
        const char *text = data ? data[0] : words[1];
        if (text[0] == '@') {
            // The material's attribute of that name: its data's place and width.
            cIGZUnknown *held = State()->mAttributes.Get();
            if (held) held->AddRef();
            ThrowIfNullReleasing(held, "No attributes associated with this material, but @ symbol was used");
            cIMaterialAttributes *attributes = Attributes(State());
            const uint32_t groups = attributes->GetGroupCount();
            bool found = false;
            for (uint32_t g = 0; g < groups && !found; ++g) {
                const uint32_t key = attributes->GetGroupKey(g);
                const uint32_t members = attributes->GetAttributeCount(key);
                for (uint32_t m = 0; m < members; ++m) {
                    AttributeRef ref;
                    attributes->GetAttribute(&ref, m, key);
                    if (std::strcmp(ref.mName, text + 1) == 0) {
                        binding.mOffset = static_cast<int32_t>(ref.mPosition);
                        binding.mSource = kSourceAttribute;
                        binding.mChannel = static_cast<uint8_t>(ref.mWidth >> 2);
                        found = true;
                        break;
                    }
                }
            }
        } else {
            gzexpr::Value value;
            cp::ExpressionEvaluator::Of(face.GetFunctions())->Evaluate(&value, text);
            const uint32_t room = 4u - binding.mDimension;
            const uint32_t given = std::min<uint32_t>(room, value.type);
            for (uint32_t k = 0; k < given; ++k) binding.mValues[binding.mDimension + k] = value.v[k];
        }
    }

    reinterpret_cast<cIApplyShaderProgramConstants *>(binder.Get())->AddConstant(&binding);
    args->CheckSwitchesUsed();
}
const char *cBindShaderProgramConstantsCommand::GetName() { return "bindConstants"; }

} // namespace nGZSceneGraph
