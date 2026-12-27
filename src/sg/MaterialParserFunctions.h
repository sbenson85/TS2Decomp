#pragma once
// The material parser's expression functions (lane 261128e; the three device queries first written hook-shaped by lane
// 261127h): the fourteen functions nGZSceneGraph::cMaterialParser::Initialise (0xad8ba0) registers, as real classes on
// gzexpr::cFunctionT (gz/ExpressionFunctionBase.h). RVAs are 1.18.0.187.
//
// Standalone shape (docs/standalone-shape.md): Initialise (ours, hooked) builds these with our own vtables, and nothing
// else in the image references the game's vtables for them, so the game's slot bodies are reached by nothing: in effect
// through that caller. The game's classes are cFunctionT<cMaterialParser> children (RTTI names cRSC*Function for the
// render shader context ones, the RTTI names used here); their shared slots are the base's (gzexpr's comments), and each
// has its own Evaluate (function vtable slot 0), GetHelp (slot 2) and GetName (face slot 5), except numPoseTransforms,
// derived from numTransforms (RTTI), which keeps its Evaluate (0xacfbd0) and GetHelp (0xad1370). The effects side builds its own copies of the two device-cap queries
// (vtables 0xeb7a38 / 0xeb7a0c) which share their GetName bodies 0xad97b0 / 0xad97c0; ours are separate functions.
//
// Every function's value is one element (v[0], the other lanes 0, type 1). The state they read is the material parser
// (mState, cFunctionT's +0xc): its render shader context, the light-count nibbles at +0x1c4 and the context word at
// +0x1cc (bits 0-3 the context flags, 3 the shape's blend, 4-10 the vertex format id, 11-14 the viewer's render type,
// 15-21 the transform count, 22-27 the morph target count; see sg/cMaterialParser.h, mRenderShaderContextData).
#include "game/owned.h"
#include "gz/CommandParser.h" // EnumTable
#include "gz/ExpressionFunctionBase.h"
#include "sg/cMaterialParser.h" // mRenderShaderContextData

#include <cstdint>

// The name tables these functions look their argument up in (NameValueTable statics the image's start-up builds).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f69b4); // the vertex element usages ("position", "normal", ...)
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f69d8); // the light types
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6b7c); // the render shader context's flags
// The device caps (from {name, value} arrays: 0xe78d38 for the booleans, hasFixedFunctionVPHW 0, hasProgrammableVPHW 2,
// hasUByte4VertexType 4, hasCubeMapSupport 6; 0xe78d00 for the integers, numSimultaneousRTs 1, maxSimultaneousTextures
// 3, maxVertexProgramVersionMajorHW / MinorHW 4 / 5, maxPixelProgramVersionMajor / Minor 8 / 9).
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6b70); // the boolean cap names
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f6b64); // the integer cap names

namespace nGZSceneGraph {

inline nGZCommandParser::EnumTable &VertexUsageNames() { return ts2_rva_10f69b4; }
inline nGZCommandParser::EnumTable &LightTypeNames() { return ts2_rva_10f69d8; }
inline nGZCommandParser::EnumTable &ContextFlagNames() { return ts2_rva_10f6b7c; }
inline nGZCommandParser::EnumTable &BooleanCapNames() { return ts2_rva_10f6b70; }
inline nGZCommandParser::EnumTable &IntegerCapNames() { return ts2_rva_10f6b64; }

// cFunctionT<cMaterialParser>: the base of the fourteen, whose parser state is the material parser.
class cMaterialParserFunction : public gzexpr::cFunctionT {
protected:
    uint32_t ContextWord() const;
    const cMaterialParser *Parser() const { return static_cast<const cMaterialParser *>(mState); }
};

#define SG_MATERIAL_PARSER_FUNCTION(Name)                                                                            \
    class Name : public cMaterialParserFunction {                                                                    \
    public:                                                                                                          \
        gzexpr::Value Evaluate(const char **cursor, void *parser) override;                                          \
        const char *GetHelp() override;                                                                              \
        const char *GetName() override;                                                                              \
    }

// "queryIntegerGraphicsDeviceCap(name)" (vtables 0xe7c030 / 0xe7c040; Evaluate 0xacf5d0, GetHelp 0xad1300, GetName
// 0xad97c0): the current device enumeration's GetLimit (slot 21) of the integer cap, as an unsigned number.
SG_MATERIAL_PARSER_FUNCTION(cQueryIntegerDeviceCapFunction);
// "queryBooleanGraphicsDeviceCap(name)" (0xe7c12c / 0xe7c13c; 0xacf530, 0xad12f0, 0xad97b0): its HasProcessingCap
// (slot 20) of the boolean cap, as 1 or 0.
SG_MATERIAL_PARSER_FUNCTION(cQueryBooleanDeviceCapFunction);
// "queryAvailableMemory" (0xe7c0c8 / 0xe7c0d8; 0xacf4c0, 0xad12e0, 0xad97a0): the current device's resource manager's
// free memory (its slot 16). It reads nothing after the name (no parentheses).
SG_MATERIAL_PARSER_FUNCTION(cQueryAvailableVideoMemoryFunction);
// "numLightsOfType(type)" (0xe7c1c0 / 0xe7c1d0; 0xacfab0, 0xad1350, 0xad9810): the context's light count nibble for the
// type less the one before it (the nibbles are running totals), as an unsigned number.
SG_MATERIAL_PARSER_FUNCTION(cRSCNumLightsOfTypeFunction);
// "shapeHasBlend" (0xe7c254 / 0xe7c264; 0xacfc20, 0xad1380, 0xad9850): bit 3 of the context word.
SG_MATERIAL_PARSER_FUNCTION(cRSCShapeHasBlendFunction);
// "hasVertexFormat(usage, index)" (0xe7c2bc / 0xe7c2cc; 0xacf730, 0xad1320, 0xad97e0): whether the geometry's vertex
// format has an element of the usage and index (FindElementAny's answer not type 6); 0 when the format id names none.
SG_MATERIAL_PARSER_FUNCTION(cRSCHasVertexFormatElementFunction);
// "maxBonesPerVertex" (0xe7c32c / 0xe7c33c; 0xacf9e0, 0xad1340, 0xad9800): from the type of the format's blend index
// element (usage 0x3bd70105): one to three floats give 1, 2, 4; none or another type 0.
SG_MATERIAL_PARSER_FUNCTION(cRSCMaxBonesPerVertexFunction);
// "vertexFormatRange(usage)" (0xe7c3d0 / 0xe7c3e0; 0xacfc70, 0xad1390, 0xad9860): the format's highest index of the usage
// (GetMaxIndex); -1 when the format id names none.
SG_MATERIAL_PARSER_FUNCTION(cRSCVertexFormatElementRangeFunction);
// "hasDeformations" (0xe7c444 / 0xe7c454; 0xacf670, 0xad1310, 0xad97d0): whether the format has a blend weight element
// (usage 0xfbd70111) or a morph element (usage 0xdcf2cfdc), index 0.
SG_MATERIAL_PARSER_FUNCTION(cRSCHasDeformationsFunction);
// "numTransforms" (0xe7c4c4 / 0xe7c4d4; 0xacfbd0, 0xad1370, 0xad9840): bits 15-21 of the context word.
SG_MATERIAL_PARSER_FUNCTION(cRSCNumTransformsFunction);
// "numPoseTransforms" (0xe7c52c / 0xe7c53c; GetName 0xad9830): numTransforms with another name (its RTTI base is
// cRSCNumTransformsFunction, whose Evaluate 0xacfbd0 and GetHelp 0xad1370 it keeps): the same bits.
class cRSCNumPoseTransformsFunction : public cRSCNumTransformsFunction {
public:
    const char *GetName() override;
};
// "numMorphTargets" (0xe7c570 / 0xe7c580; 0xacfb80, 0xad1360, 0xad9820): bits 22-27 of the context word.
SG_MATERIAL_PARSER_FUNCTION(cRSCNumMorphTargetsFunction);
// "viewerRenderType" (0xe7c5d8 / 0xe7c5e8; 0xacfd40, 0xad13a0, 0xad9870): bits 11-14 of the context word.
SG_MATERIAL_PARSER_FUNCTION(cRSCViewerRenderTypeFunction);
// "isEnabled(flag)" (0xe7c634 / 0xe7c644; 0xacf840, 0xad1330, 0xad97f0): the context flag's bit of the context word's
// low four bits (the flag's value taken modulo 32).
SG_MATERIAL_PARSER_FUNCTION(cRSCIsEnabledFunction);
#undef SG_MATERIAL_PARSER_FUNCTION

static_assert(sizeof(cRSCHasVertexFormatElementFunction) == 0x10, "new 0x10 in Initialise");

} // namespace nGZSceneGraph
