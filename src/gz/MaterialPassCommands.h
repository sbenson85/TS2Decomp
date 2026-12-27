#pragma once
// The material script's fixed-function pass commands (lane 261129d, SG-MATCMD group C): the commands a shader's pass
// block (0xadb220) adds as children, two of which (renderTarget, ffPerVertexColor) a defaultState block (0xadab40)
// adds too. Each builds a render state (gz/RenderStates.h) or a shader component (sg/SGShaderControllers.h) and hands
// it to the block's shader, or adds to the pass's output vertex format. RVAs are 1.18.0.187.
//
// Every command runs only inside a shader block (mBlock 4; renderTarget and ffPerVertexColor inside a defaultState
// block, mBlock 3, too) and otherwise does nothing at all. Names in the script are looked up in the enum tables the
// image's start-up fills (nGZCommandParser::EnumTable; Lookup throws on a name it does not know).
//
// Shape: real classes on gzcmd::cCommandT (cMaterialStateCommand, gz/MaterialStateCommands.h); the two blocks are ours
// and build them with our vtables (NewChild), so their game vtables are referenced by nothing else and each
// slot body is in effect through those callers. Every class shares gzcmd::cCommandT's slots 0-3 and 6-9 (0xaf7c30,
// 0x145260, 0x1d0be0, 0x24c810, 0x12e40, 0x147480, 0x6c6b0, 0x247a60).
#include "gz/MaterialStateCommands.h"
#include "sg/SGShaderControllers.h" // cIndexedFloat

#include <cstdint>

namespace nGZSceneGraph {

class cIMaterialAttributes;

// 0xadc1a0 (__cdecl, 3 arguments): one indexed float of a material script line. "@name" names a material attribute:
// its position (in the flat numbering of `attributes`' values, group 0xbb22dd17) goes to out->mIndex and mValue is left
// as it was; an attribute the material does not have, or no attributes at all, throws "unknown attribute name".
// Anything else is a number (the material parser's EvalFloat): mValue, with mIndex -1.
void __cdecl ParseIndexedFloat(cIndexedFloat *out, const char *text, cIMaterialAttributes *attributes);

// "ffDepthOffset offset" (vtable 0xe7a520; Execute 0xad2cd0, GetName 0xad9630): a cFFDepthOffset component (class
// 0xcd30a7c0) with the offset, added to the pass.
class cFFDepthOffsetCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad2cd0
    const char *GetName() override;                               // 5: 0xad9630
};

// "nonStandardLight type value" (0xe7a650; 0xad4680, 0xad9730): a cApplyNonStandardLightState component (class
// 0x4c168c03) with the light type (the light type table 0x10f69d8) and the value, added to the pass.
class cNonStandardLightCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad4680
    const char *GetName() override;                               // 5: 0xad9730
};

// "ffIdentityModelTransform" (0xe7a828; 0xad2dc0, 0xad9640): in a fixed-function pass, the pass's transform component
// (interface 0xca0ca1d4, which the pass block added) stops using the item's transform.
class cFFIdentityModelTransformCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad2dc0
    const char *GetName() override;                               // 5: 0xad9640
};

// "ffScaleModelTransform scale" (0xe7a898; 0xad3520, 0xad9680): in a fixed-function pass, a
// cAttributeFFScaleModelToViewTransform component (class 0xab94424b) with the scale (a number or "@attribute"),
// added to the pass.
class cFFScaleModelTransformCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad3520
    const char *GetName() override;                               // 5: 0xad9680
};

// "ffLighting -enable b -localViewer b -normalizeNormals b" (0xe7a8dc; 0xad2e80, 0xad9650): a cFFLightingState (id 9;
// on, local viewer, no normalizing by default) for the pass; with lighting on, the pass (which must be fixed-function)
// also gets a cApplyFFLightStates component (class 0xec0819ae).
class cFFLightingCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad2e80
    const char *GetName() override;                               // 5: 0xad9650
};

// "ffPerVertexColor -enable b -amb s -diff s -spec s -emit s" (0xe7a93c; 0xad3380, 0xad9670): a cFFPerVertexColorState
// (id 0xd) whose colour sources come from the colour source table (0x10f6a08). Inside a pass, the pass must be
// fixed-function.
class cFFPerVertexColorCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad3380
    const char *GetName() override;                               // 5: 0xad9670
};

// "outVertexFormat type usage [index]" (0xe7b2b4; 0xad4b00, 0xad9770): one element of the pass's output vertex format
// (the element type table 0x10f69c0, the vertex usage table 0x10f69b4, the usage index or 0), appended to the parser
// state's list for the pass's end.
class cOutputVertexFormatCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad4b00
    const char *GetName() override;                               // 5: 0xad9770
};

// "renderTarget name [switches]" (0xe7a37c; 0xad5180, 0xad9890): a cApplyRenderTarget component (class 0xec181829)
// that renders into the named target. A name in the render target kind table (0x10f69e4) is one of the context's own
// surfaces; any other name is a render target texture, made and added to the texture manager the first time
// (-fixed w,h or -ratio sx,sy of the display; -ratio needs non-power-of-two textures, else the shader is not ready).
// A texture that is not created leaves the shader not ready (mBlock 6) and adds nothing. The component goes to the
// whole shader in a defaultState block, else to the pass.
class cRenderTargetCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad5180
    const char *GetName() override;                               // 5: 0xad9890
};

} // namespace nGZSceneGraph
