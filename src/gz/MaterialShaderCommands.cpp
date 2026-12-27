#include "gz/MaterialShaderCommands.h"
#include "sg/cMaterialParser.h"

#include "game/owned.h"
#include "gz/CommandParser.h" // EnumTable, ThrowUnless
#include "gz/ExpressionEvaluator.h"
#include "gz/cArguments.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/MaterialParserFunctions.h" // VertexUsageNames, LightTypeNames
#include "sg/SGShaderControllers.h"
#include "sg/cShaderInit.h"


// The name tables only these commands use (NameValueTable statics the image's start-up fills).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6b4c); // "unsupported" 0, "required" 1
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6b58); // the validator's flags: "skin" 1, "morph" 2

namespace nGZSceneGraph {

namespace cp = nGZCommandParser;

namespace {

nGZCommandParser::EnumTable &RequirementNames() { return ts2_rva_10f6b4c; }
nGZCommandParser::EnumTable &ValidatorFlagNames() { return ts2_rva_10f6b58; }

// The framework object's slot 3: GetClassObject(class id, interface id, out).
void GetClassObject(uint32_t classId, uint32_t iid, UnknownRef &out)
{
    cIGZCOM *framework = GZCOM();
    void **slot = out.AsPPVoid();
    framework->GetClassObject(classId, iid, slot);
}

cShaderInit *Shader(const cMaterialParser *state) { return reinterpret_cast<cShaderInit *>(state->mShader.Get()); }

constexpr uint32_t kValidateContextClass = 0x2d2f66ad;
constexpr uint32_t kValidateContextIid = 0x2d2f66a8; // cIValidateRenderShaderContext
constexpr uint32_t kNotifyClass = 0x2c4cc940;
constexpr uint32_t kNotifyIid = 0x2c4cc946;           // cIShaderControllerNotify
constexpr uint32_t kClipSpaceRectClass = 0x6ced5005;
constexpr uint32_t kClipSpaceRectIid = 0x2ced4fc6;

// The limits the counts must stay under.
constexpr uint32_t kTransformLimit = 0x80;
constexpr uint32_t kMorphTargetLimit = 0x40;
constexpr uint32_t kViewerRenderTypeLimit = 0x10;

// The shader's render shader context (cIValidateRenderShaderContext): the one the shader has, else a new one added to it.
class ContextRef {
public:
    explicit ContextRef(const cMaterialParser *state)
    {
        if (!Shader(state)->ObjectIs(kValidateContextIid, mObject.AsPPVoid())) {
            GetClassObject(kValidateContextClass, kValidateContextIid, mObject);
            Shader(state)->AddObject(reinterpret_cast<cIShaderObject *>(mObject.Get()));
        }
    }
    void AddVertexElement(uint32_t usage, uint8_t index, uint32_t mode)
    {
        Context()->AddVertexElement(usage, index, static_cast<uint8_t>(mode));
    }
    void SetFlag(uint32_t flag, int32_t mode)
    {
        Context()->SetFlag(flag, mode);
    }
    void SetLightCount(uint32_t type, uint32_t count)
    {
        Context()->SetLightCount(type, count);
    }
    void SetTransformCount(uint32_t count) { Context()->SetTransformCount(count); }
    void SetMorphChannelCount(uint32_t count) { Context()->SetMorphChannelCount(count); }
    void SetViewerRenderType(uint32_t type) { Context()->SetViewerRenderType(type); }

private:
    cIValidateRenderShaderContext *Context() const { return reinterpret_cast<cIValidateRenderShaderContext *>(mObject.Get()); }

    UnknownRef mObject;
};

// A vertexFormat expression: the first element is the first element index, the optional second the run length.
struct VertexRun {
    gzexpr::Value value;

    // The expression's value by the parser face's evaluator (the table of its slot 23).
    VertexRun(const cMaterialParser *state, const char *text)
    {
        cp::ExpressionEvaluator::Of(ParserFace(state).GetFunctions())->Evaluate(&value, text);
    }
    // One or two elements.
    void Check() const
    {
        cp::ThrowUnless(value.type <= 2, "Too many elements in expression");
        cp::ThrowUnless(value.type >= 1, "Too few elements in expression");
    }
    float First() const { return value.v[0]; }
    float Length() const { return value.v[1]; }
    bool HasLength() const { return value.type == 2; }
};

// The run's length as the element count: at least 1 (a missing or NaN length is 1), as a byte.
uint8_t RunCount(const VertexRun &run)
{
    return static_cast<uint8_t>(static_cast<int32_t>(run.Length() > 1.0f ? run.Length() : 1.0f));
}

void AddRun(ContextRef &context, uint32_t usage, const VertexRun &run, uint8_t count, uint32_t mode)
{
    for (int32_t i = 0; i < count; ++i)
        context.AddVertexElement(usage, static_cast<uint8_t>(static_cast<int32_t>(static_cast<float>(i) + run.First())), mode);
}

} // namespace

// ---- renderClipSpaceRect ---------------------------------------------------------------------------------------------

void cRenderClipSpaceRectCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(args->Count() == 1, "Wrong number of arguments");
    UnknownRef component;
    GetClassObject(kClipSpaceRectClass, kClipSpaceRectIid, component);
    Shader(State())->SetObject00(State()->mPassIndex, reinterpret_cast<cIShaderObject *>(component.Get()));
}
const char *cRenderClipSpaceRectCommand::GetName() { return "renderClipSpaceRect"; }

// ---- sendNotifyString ------------------------------------------------------------------------------------------------

void cSendNotifyStringCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    UnknownRef component;
    GetClassObject(kNotifyClass, kNotifyIid, component);
    const char *const *values = args->PositionalExactly(1);
    reinterpret_cast<cIShaderControllerNotify *>(component.Get())->SetNotifyString(values[0]);
    Shader(State())->AddPartB(State()->mPassIndex, reinterpret_cast<cIShaderObject *>(component.Get()));
    args->CheckSwitchesUsed();
}
const char *cSendNotifyStringCommand::GetName() { return "sendNotifyString"; }

// ---- validateRenderShaderContext -------------------------------------------------------------------------------------

void cValidateRenderShaderContextCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    ContextRef context(State());
    ParserFace face(State());

    if (const char *const *p = args->TakeSwitchArgumentsExactly("vertexFormat", 3)) {
        const uint32_t usage = VertexUsageNames().Lookup(p[0]);
        const VertexRun run(State(), p[1]);
        const uint32_t mode = RequirementNames().Lookup(p[2]);
        run.Check();
        // A two element run whose length is not above 0 (nor a NaN) adds nothing.
        if (!(run.HasLength() && !(run.Length() > 0.0f))) {
            const uint8_t count = RunCount(run);
            if (count != 0) AddRun(context, usage, run, count, mode);
        }
    }
    if (const char *const *p = args->TakeSwitchArgumentsExactly("flag", 2)) {
        const int32_t flag = ValidatorFlagNames().Lookup(p[0]);
        const int32_t mode = RequirementNames().Lookup(p[1]);
        context.SetFlag(flag, mode);
    }
    if (const char *const *p = args->TakeSwitchArgumentsExactly("numLights", 2)) {
        const int32_t type = LightTypeNames().Lookup(p[0]);
        const uint32_t count = face.EvalUint(p[1]);
        context.SetLightCount(type, count);
    }
    if (const char *const *p = args->TakeSwitchArgumentsExactly("numTransforms", 1)) {
        const uint32_t count = face.EvalUint(p[0]);
        cp::ThrowUnless(count < kTransformLimit, "Too many transforms");
        context.SetTransformCount(count);
    }
    if (const char *const *p = args->TakeSwitchArgumentsExactly("numMorphTargets", 1)) {
        const uint32_t count = face.EvalUint(p[0]);
        cp::ThrowUnless(count < kMorphTargetLimit, "Too many morph targets");
        context.SetMorphChannelCount(count);
    }
    if (const char *const *p = args->TakeSwitchArgumentsExactly("viewerRenderType", 1)) {
        const uint32_t type = face.EvalUint(p[0]);
        cp::ThrowUnless(type < kViewerRenderTypeLimit, "Viewer render type out of range");
        context.SetViewerRenderType(type);
    }
    args->CheckSwitchesUsed();
}
const char *cValidateRenderShaderContextCommand::GetName() { return "validateRenderShaderContext"; }

// ---- the predicates --------------------------------------------------------------------------------------------------

void cVertexFormatPredicateCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    uint32_t given;
    const char *const *p = args->Positional(&given, 3, 0x7fffffff);
    const VertexRun run(State(), p[1]);
    run.Check();
    // A two element run whose length is not above 0 (a NaN length still counts) adds nothing.
    if (run.HasLength() && 0.0f >= run.Length()) return;
    const uint32_t usage = VertexUsageNames().Lookup(p[0]);
    const bool required = ParserFace(State()).EvalBool(p[2]);
    const uint8_t count = RunCount(run);
    ContextRef context(State());
    if (count != 0) AddRun(context, usage, run, count, required);
}
const char *cVertexFormatPredicateCommand::GetName() { return "vertexFormatPred"; }

void cFlagPredicateCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    args->CheckSwitchesUsed();
    const char *const *p = args->PositionalExactly(2);
    const int32_t flag = ValidatorFlagNames().Lookup(p[0]);
    const bool required = ParserFace(State()).EvalBool(p[1]);
    ContextRef context(State());
    context.SetFlag(flag, required);
}
const char *cFlagPredicateCommand::GetName() { return "flagPred"; }

void cNumLightsPredicateCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    const char *const *p = args->PositionalExactly(2);
    const int32_t type = LightTypeNames().Lookup(p[0]);
    const uint32_t count = ParserFace(State()).EvalUint(p[1]);
    ContextRef context(State());
    context.SetLightCount(type, count);
    args->CheckSwitchesUsed();
}
const char *cNumLightsPredicateCommand::GetName() { return "numLightsPred"; }

void cNumPoseTransformsPredicateCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    const char *const *p = args->PositionalExactly(1);
    const uint32_t count = ParserFace(State()).EvalUint(p[0]);
    args->TakeSwitch("upperBound");
    cp::ThrowUnless(count < kTransformLimit, "Too many transforms");
    ContextRef context(State());
    context.SetTransformCount(count);
    args->CheckSwitchesUsed();
}
const char *cNumPoseTransformsPredicateCommand::GetName() { return "numPoseTransformsPred"; }

void cNumMorphTargetsPredicateCommand::Execute(cp::cIArguments *args)
{
    if (!InStateBlock()) return;
    const char *const *p = args->PositionalExactly(1);
    const uint32_t count = ParserFace(State()).EvalUint(p[0]);
    args->TakeSwitch("upperBound");
    cp::ThrowUnless(count < kMorphTargetLimit, "Too many morph targets");
    ContextRef context(State());
    context.SetMorphChannelCount(count);
    args->CheckSwitchesUsed();
}
const char *cNumMorphTargetsPredicateCommand::GetName() { return "numMorphTargetsPred"; }

void cViewerRenderTypePredicateCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    uint32_t given;
    const char *const *p = args->Positional(&given, 1, 2);
    ParserFace face(State());
    const uint32_t type = face.EvalUint(p[0]);
    if (!(static_cast<int32_t>(given) > 1 && !face.EvalBool(p[1]))) {
        ContextRef context(State());
        context.SetViewerRenderType(type);
    }
    args->CheckSwitchesUsed();
}
const char *cViewerRenderTypePredicateCommand::GetName() { return "viewerRenderTypePred"; }

// ---- supportedRenderShaderContexts -----------------------------------------------------------------------------------

void cSupportedRenderShaderContextsCommand::Execute(cp::cIArguments *args)
{
    if (State()->mBlock != 4) return;
    cp::ThrowUnless(args->PositionalCount() == 0, "Wrong number of arguments");
    uint32_t count;
    const char *const *texts = args->TakeSwitchArguments("lightCounts", &count, 2, 0x7fffffff);
    const bool all = args->TakeSwitch("allLights");
    cp::ThrowUnless(!(texts && all), "Conflicting -lightCounts/-allLights switches");
    if (texts) {
        cp::ThrowUnless((count & 1) == 0, "Bad -lightCounts switch param count");
        for (uint32_t i = 0; i < count; i += 2) {
            const uint32_t type = LightTypeNames().Lookup(texts[i]);
            float range[2];
            ParserFace(State()).EvalVector2(range, texts[i + 1], 1);
            cp::ThrowUnless(range[1] >= range[0] && range[0] >= 0.0f, "Bad light counts");
            Shader(State())->SetRange(type, static_cast<int32_t>(range[0]), static_cast<int32_t>(range[1]));
        }
    }
    if (all) {
        for (uint32_t type = 1; type < 0xd; ++type) Shader(State())->SetRange(type, 0, 0xff);
    }
    args->CheckSwitchesUsed();
}
const char *cSupportedRenderShaderContextsCommand::GetName() { return "supportedRenderShaderContexts"; }

} // namespace nGZSceneGraph
