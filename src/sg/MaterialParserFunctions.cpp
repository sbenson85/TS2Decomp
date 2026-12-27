// The material parser's expression functions (lane 261128e). Classes and layout: sg/MaterialParserFunctions.h.
#include "sg/MaterialParserFunctions.h"

#include "gz/ExpressionEvaluator.h"      // ExpectChar, ParseExpression
#include "gz/GraphicServices.h"          // GetCurrentDeviceCached, GetCurrentDeviceEnum, GetVertexFormatsManagerCached
#include "gz/ParserFunctions.h"          // ReadName
#include "gz/cDeviceDX.h"                // cIDeviceDX::GetResourceManager
#include "gz/cDeviceEnum.h"              // cIDeviceEnum::HasProcessingCap, GetLimit
#include "gz/cDeviceResourceManagerDX.h" // cIDeviceResourceManager::GetFreeMemory
#include "gz/cVertexFormat.h"            // cIVertexFormatsManager, cIVertexFormat

#include <string>

namespace nGZSceneGraph {

using gzexpr::Value;
using nGZCommandParser::ExpressionEvaluator;
using nGZCommandParser::NameToken;
using nGZGraphic4::cIVertexFormat;
using nGZGraphic4::cVertexElement;

namespace {

// A value of one element.
Value Scalar(float x) { return Value{{x, 0.0f, 0.0f, 0.0f}, 1}; }

// The type FindElementAny answers when the format has no such element.
constexpr uint32_t kNoElement = 6;

// The element usages these functions ask for by id.
constexpr uint32_t kBlendWeights = 0xfbd70111;
constexpr uint32_t kMorphDeltas = 0xdcf2cfdc;
constexpr uint32_t kBlendIndices = 0x3bd70105;

ExpressionEvaluator *Evaluator(void *parser) { return static_cast<ExpressionEvaluator *>(parser); }

// A name (ReadName: blanks, then letters and digits).
NameToken ReadName(void *parser, const char **cursor)
{
    NameToken name;
    nGZCommandParser::ReadName(&name, cursor);
    return name;
}

// "(name)".
NameToken ReadNameArgument(void *parser, const char **cursor)
{
    nGZCommandParser::ExpectChar(cursor, '(');
    const NameToken name = ReadName(parser, cursor);
    nGZCommandParser::ExpectChar(cursor, ')');
    return name;
}

nGZGraphic4::cIDeviceEnum *DeviceEnum() { return static_cast<nGZGraphic4::cIDeviceEnum *>(nGZGraphic4::GetCurrentDeviceEnum()); }

} // namespace

uint32_t cMaterialParserFunction::ContextWord() const { return Parser()->mRenderShaderContextData.w[2]; } // the shape's flags and vertex format

namespace {

// The vertex format the context word's bits 4-10 name (not counted), or null.
cIVertexFormat *ContextFormat(uint32_t word)
{
    auto *const formats = static_cast<nGZGraphic4::cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
    return formats->GetFormat((word >> 4) & 0x7f);
}

} // namespace

// ---- the device queries ----

// 0xacf5d0
// ORIGINAL-BUG: none of the three device queries checks for a current device (or its enumeration); without one they
// fault.
Value cQueryIntegerDeviceCapFunction::Evaluate(const char **cursor, void *parser)
{
    const NameToken name = ReadNameArgument(parser, cursor);
    const int32_t cap = IntegerCapNames().LookupToken(name.text, name.length);
    return Scalar(static_cast<float>(DeviceEnum()->GetLimit(static_cast<uint32_t>(cap))));
}
// DEVIATION(prose): 0xad1300 our wording
const char *cQueryIntegerDeviceCapFunction::GetHelp() { return "gives an integer capability of the graphics device"; }
const char *cQueryIntegerDeviceCapFunction::GetName() { return "queryIntegerGraphicsDeviceCap"; }

// 0xacf530
Value cQueryBooleanDeviceCapFunction::Evaluate(const char **cursor, void *parser)
{
    const NameToken name = ReadNameArgument(parser, cursor);
    const int32_t cap = BooleanCapNames().LookupToken(name.text, name.length);
    return Scalar(DeviceEnum()->HasProcessingCap(static_cast<uint32_t>(cap)) != 0 ? 1.0f : 0.0f);
}
// DEVIATION(prose): 0xad12f0 our wording
const char *cQueryBooleanDeviceCapFunction::GetHelp() { return "gives a yes/no capability of the graphics device"; }
const char *cQueryBooleanDeviceCapFunction::GetName() { return "queryBooleanGraphicsDeviceCap"; }

// 0xacf4c0
Value cQueryAvailableVideoMemoryFunction::Evaluate(const char **, void *)
{
    nGZGraphic4::cIDeviceResourceManager *const resources = nGZGraphic4::GetCurrentDeviceCached()->GetResourceManager();
    return Scalar(static_cast<float>(resources->GetFreeMemory()));
}
// DEVIATION(prose): 0xad12e0 our wording
const char *cQueryAvailableVideoMemoryFunction::GetHelp() { return "gives the free video memory"; }
const char *cQueryAvailableVideoMemoryFunction::GetName() { return "queryAvailableMemory"; }

// ---- the render shader context ----

// 0xacfab0: the counts are four-bit running totals, eight to a word.
// ORIGINAL-BUG: a type whose value is 0 reads the nibble "before" it at index 0xffffffff, two gigabytes past the
// context; the light type table's values start at 1 in practice.
Value cRSCNumLightsOfTypeFunction::Evaluate(const char **cursor, void *parser)
{
    const NameToken name = ReadNameArgument(parser, cursor);
    const uint32_t type = static_cast<uint32_t>(LightTypeNames().LookupToken(name.text, name.length));
    // w[0..1]: four-bit running totals of the lights by type.
    const uint32_t *const totals = Parser()->mRenderShaderContextData.w;
    auto total = [totals](uint32_t i) { return (totals[i >> 3] >> ((i & 7) * 4)) & 0xf; };
    const uint32_t count = total(type) - total(type - 1);
    return Scalar(static_cast<float>(static_cast<double>(count)));
}
// DEVIATION(prose): 0xad1350 our wording
const char *cRSCNumLightsOfTypeFunction::GetHelp() { return "Counts the lights of one type in this shader context"; }
const char *cRSCNumLightsOfTypeFunction::GetName() { return "numLightsOfType"; }

// 0xacfc20
Value cRSCShapeHasBlendFunction::Evaluate(const char **, void *) { return Scalar(static_cast<float>(static_cast<int32_t>((ContextWord() >> 3) & 1))); }
// DEVIATION(prose): 0xad1380 our wording
const char *cRSCShapeHasBlendFunction::GetHelp() { return "Tells whether this shape blends"; }
const char *cRSCShapeHasBlendFunction::GetName() { return "shapeHasBlend"; }

// 0xacf730: both arguments are read (and the usage looked up) before the index must be a number.
Value cRSCHasVertexFormatElementFunction::Evaluate(const char **cursor, void *parser)
{
    nGZCommandParser::ExpectChar(cursor, '(');
    const NameToken usage = ReadName(parser, cursor);
    nGZCommandParser::ExpectChar(cursor, ',');
    Value index;
    Evaluator(parser)->ParseExpression(&index, cursor);
    nGZCommandParser::ExpectChar(cursor, ')');
    cIVertexFormat *const format = ContextFormat(ContextWord());
    if (!format) return Scalar(0.0f);
    const int32_t id = VertexUsageNames().LookupToken(usage.text, usage.length);
    if (index.type != 1) throw nGZCommandParser::cError("not a scalar expression");
    cVertexElement element;
    const cVertexElement *const found =
        format->FindElementAny(&element, static_cast<uint32_t>(id), static_cast<uint8_t>(static_cast<int32_t>(index.v[0])));
    return Scalar(found->type != kNoElement ? 1.0f : 0.0f);
}
// DEVIATION(prose): 0xad1320 our wording
const char *cRSCHasVertexFormatElementFunction::GetHelp() { return "Tells whether the vertex format has that element"; }
const char *cRSCHasVertexFormatElementFunction::GetName() { return "hasVertexFormat"; }

// 0xacf9e0: the element is asked for twice when it is there (the second answer's type is the one read).
Value cRSCMaxBonesPerVertexFunction::Evaluate(const char **, void *)
{
    cIVertexFormat *const format = ContextFormat(ContextWord());
    if (!format) return Scalar(0.0f);
    int32_t bones = 0;
    cVertexElement element;
    if (format->FindElementAny(&element, kBlendIndices, 0)->type != kNoElement) {
        switch (format->FindElementAny(&element, kBlendIndices, 0)->type) {
        case 0: bones = 1; break;
        case 1: bones = 2; break;
        case 2: bones = 4; break;
        default: break;
        }
    }
    return Scalar(static_cast<float>(bones));
}
// DEVIATION(prose): 0xad1340 our wording
const char *cRSCMaxBonesPerVertexFunction::GetHelp() { return "Gives the most bones any one vertex of this geometry uses"; }
const char *cRSCMaxBonesPerVertexFunction::GetName() { return "maxBonesPerVertex"; }

// 0xacfc70: the usage is looked up only when there is a format.
Value cRSCVertexFormatElementRangeFunction::Evaluate(const char **cursor, void *parser)
{
    const NameToken usage = ReadNameArgument(parser, cursor);
    cIVertexFormat *const format = ContextFormat(ContextWord());
    if (!format) return Scalar(-1.0f);
    const int32_t id = VertexUsageNames().LookupToken(usage.text, usage.length);
    return Scalar(static_cast<float>(format->GetMaxIndex(static_cast<uint32_t>(id))));
}
// DEVIATION(prose): 0xad1390 our wording
const char *cRSCVertexFormatElementRangeFunction::GetHelp() { return "Gives the highest index of a vertex element"; }
const char *cRSCVertexFormatElementRangeFunction::GetName() { return "vertexFormatRange"; }

// 0xacf670
Value cRSCHasDeformationsFunction::Evaluate(const char **, void *)
{
    cIVertexFormat *const format = ContextFormat(ContextWord());
    if (!format) return Scalar(0.0f);
    cVertexElement element;
    const bool deformed = format->FindElementAny(&element, kBlendWeights, 0)->type != kNoElement ||
                          format->FindElementAny(&element, kMorphDeltas, 0)->type != kNoElement;
    return Scalar(deformed ? 1.0f : 0.0f);
}
// DEVIATION(prose): 0xad1310 our wording
const char *cRSCHasDeformationsFunction::GetHelp() { return "Tells whether this geometry can deform"; }
const char *cRSCHasDeformationsFunction::GetName() { return "hasDeformations"; }

namespace {
float TransformCount(uint32_t word) { return static_cast<float>(static_cast<int32_t>((word >> 15) & 0x7f)); }
// DEVIATION(prose): 0xad1370 our wording
const char kTransformsHelp[] = "Counts the transforms of this geometry";
} // namespace

// 0xacfbd0 (also numPoseTransforms', inherited)
Value cRSCNumTransformsFunction::Evaluate(const char **, void *) { return Scalar(TransformCount(ContextWord())); }
const char *cRSCNumTransformsFunction::GetHelp() { return kTransformsHelp; }
const char *cRSCNumTransformsFunction::GetName() { return "numTransforms"; }

// 0xad9830 (face slot 5; numTransforms' is 0xad9840)
const char *cRSCNumPoseTransformsFunction::GetName() { return "numPoseTransforms"; }

// 0xacfb80
Value cRSCNumMorphTargetsFunction::Evaluate(const char **, void *) { return Scalar(static_cast<float>(static_cast<int32_t>((ContextWord() >> 22) & 0x3f))); }
// DEVIATION(prose): 0xad1360 our wording
const char *cRSCNumMorphTargetsFunction::GetHelp() { return "Counts the morph targets of this geometry"; }
const char *cRSCNumMorphTargetsFunction::GetName() { return "numMorphTargets"; }

// 0xacfd40
Value cRSCViewerRenderTypeFunction::Evaluate(const char **, void *) { return Scalar(static_cast<float>(static_cast<int32_t>((ContextWord() >> 11) & 0xf))); }
// DEVIATION(prose): 0xad13a0 our wording
const char *cRSCViewerRenderTypeFunction::GetHelp() { return "Gives how the current viewer renders"; }
const char *cRSCViewerRenderTypeFunction::GetName() { return "viewerRenderType"; }

// 0xacf840: the flag's name is looked up as a terminated copy (Lookup, not LookupToken).
Value cRSCIsEnabledFunction::Evaluate(const char **cursor, void *parser)
{
    const NameToken name = ReadNameArgument(parser, cursor);
    const std::string flag(name.text, name.length);
    const uint32_t bit = static_cast<uint32_t>(ContextFlagNames().Lookup(flag.c_str())) & 0x1f;
    return Scalar(static_cast<float>(static_cast<int32_t>(((ContextWord() & 0xf) >> bit) & 1)));
}
// DEVIATION(prose): 0xad1330 our wording
const char *cRSCIsEnabledFunction::GetHelp() { return "Tells whether a shader context flag is set"; }
const char *cRSCIsEnabledFunction::GetName() { return "isEnabled"; }

} // namespace nGZSceneGraph
