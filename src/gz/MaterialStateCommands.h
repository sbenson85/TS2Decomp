#pragma once
// The material script's render state commands (lane 261128g, SG-MATCMD group A): the plain commands a defaultState
// block (0xadab40), a pass block (0xadb220), a sampler block (0xadb9b0) and a stage block (0xadbf10) add as children.
// Each turns its line into one render state (gz/RenderStates.h) and hands it to the block's shader: inside a
// defaultState block (mBlock 3) as a name of the whole shader (cShaderInit slot 12), inside a shader's pass (mBlock 4)
// as a name of the current pass (slot 11). Two of them build a shader component instead (slot 9). RVAs are 1.18.0.187.
//
// Every command runs only inside a defaultState or a shader block (mBlock 3 or 4; the pass-only ones and the two filter
// hints only inside a shader, mBlock 4) and otherwise does nothing at all. Names in the script are looked up in the
// enum tables the image's start-up fills (nGZCommandParser::EnumTable; Lookup throws on a name it does not know).
//
// Shape: real classes on gzcmd::cCommandT (cMaterialParserCommand, gz/MaterialCommands.h); the blocks that are ours
// build them with our vtables (NewChild), so their game vtables (0xe7aba8-0xe7b224) are referenced by nothing
// else and each slot body is in effect through those callers (the five texture sampler commands also through the
// sampler and stage blocks, gz/MaterialStageCommands.h). Every class shares gzcmd::cCommandT's slots 0-3 and 6-9 (0xaf7c30, 0x145260, 0x1d0be0, 0x24c810, 0x12e40, 0x147480, 0x6c6b0, 0x247a60).
#include "sg/cMaterialParser.h"

#include <cstdint>

namespace nGZSceneGraph {

// The commands' common work: the block check and the hand-over of a finished state to the shader.
class cMaterialStateCommand : public cMaterialParserCommand {
protected:
    // Inside a defaultState block (3) or a shader block (4).
    bool InStateBlock() const { return State()->mBlock == 3 || State()->mBlock == 4; }
    // The finished state to the block's shader: inside a defaultState block a name of the whole shader (slot 12),
    // else a name of the current pass (slot 11). The shader copies it.
    void AddState(const void *state);
};

// "cullMode name" (vtable 0xe7aba8; Execute 0xad26a0, GetName 0xad95c0): a cCullModeState (id 4) from the cull table
// (0x10f6a38).
class cCullModeCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad26a0
    const char *GetName() override;                               // 5: 0xad95c0
};

// "fillMode name" (0xe7abe0; 0xad3be0, 0xad96b0): a cFillModeState (id 5) from the fill table (0x10f6a44).
class cFillModeCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad3be0
    const char *GetName() override;                               // 5: 0xad96b0
};

// "shading name" (0xe7ac18; 0xad63d0, 0xad9910): a cShadingState (id 6) from the shading table (0x10f6a50).
class cShadingCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad63d0
    const char *GetName() override;                               // 5: 0xad9910
};

// "colorWriteEnable -red b... -green b... -blue b... -alpha b..." (0xe7ac4c; 0xad2490, 0xad95b0): a
// cColorWriteEnableState (id 7) whose four bytes are the write masks of render targets 0-3 (bit 1 red, 2 green, 4 blue,
// 8 alpha), all channels on at first; the i-th value of a channel's switch turns that channel off for target i.
class cColorWriteEnableCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad2490
    const char *GetName() override;                               // 5: 0xad95b0
};

// "alphaBlend srcColor dstColor op srcAlpha dstAlpha" (0xe7aca0; 0xad1530, 0xad9540): a cAlphaBlendState (id 0x11).
// The two source names may not be the same value; which destination value is kept depends on the sources (see the
// body), and a reverse subtract (op 1) over a zero source becomes op 2.
class cAlphaBlendCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad1530
    const char *GetName() override;                               // 5: 0xad9540
};

// "alphaTest enabled reference" (0xe7ace8; 0xad16a0, 0xad9550): a cAlphaTestState (id 0x12).
class cAlphaTestCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad16a0
    const char *GetName() override;                               // 5: 0xad9550
};

// "alphaTestFunction name" (0xe7ad20; 0xad1790, 0xad9560): a cAlphaTestFunction (id 0x13) from the alpha function
// table (0x10f6a80).
class cAlphaTestFunctionCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad1790
    const char *GetName() override;                               // 5: 0xad9560
};

// "depthTest enabled [-enableDepthWrite b]" (0xe7ad60; 0xad29f0, 0xad95f0): a cDepthTestState (id 0x14), writes on
// unless the switch says otherwise.
class cDepthTestCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad29f0
    const char *GetName() override;                               // 5: 0xad95f0
};

// "depthTestFunction name" (0xe7adac; 0xad2b00, 0xad9600): a cDepthTestFunction (id 0x15) from the depth function
// table (0x10f6a8c).
class cDepthTestFunctionCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad2b00
    const char *GetName() override;                               // 5: 0xad9600
};

// "forceDepthTestFailCondition condition -else function" (0xe7adec; 0xad4060, 0xad96f0): pass only. A new
// nGZSceneGraph::cApplyForceDepthTestFailCondition component (class 0xad081810, interface 0x4d0817c1) given the
// condition (its slot 14, from the table at 0x10f6a98) and the depth function used otherwise (slot 15, from the depth
// function table), added to the pass (cShaderInit slot 9). Exactly one positional argument and one switch.
class cForceDepthTestFailConditionCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad4060
    const char *GetName() override;                               // 5: 0xad96f0
};

// "applyStencilStateForOverlappingReflections" (0xe7ae88; 0xad1850, 0xad9570): pass only, no arguments. A new
// component (class 0x6df17b6f, interface 0x6df17b79) added to the pass.
class cApplyStencilStateForOverlappingReflectionsCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad1850
    const char *GetName() override;                               // 5: 0xad9570
};

// "stencil enabled [-writeMask n]" (0xe7aee0; 0xad6540, 0xad9930): a cStencilState (id 0x16); the word at +0xc is the
// stencil write mask (RenderStates.h calls it mReference), all bits by default.
class cStencilCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad6540
    const char *GetName() override;                               // 5: 0xad9930
};

// "stencilFunction name [-refValue n] [-mask n]" (0xe7af18; 0xad6650, 0xad9940): a cStencilFunctionState (id 0x17)
// from the stencil function table (0x10f6aa4); reference 0 and mask all bits by default.
class cStencilFunctionCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad6650
    const char *GetName() override;                               // 5: 0xad9940
};

// "stencilOperation [-onFail op] [-onDepthTestFail op] [-onPass op]" (0xe7af68; 0xad6780, 0xad9950): a
// cStencilOperationState (id 0x18) from the stencil op table (0x10f6ab0); no positional arguments.
class cStencilOperationCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad6780
    const char *GetName() override;                               // 5: 0xad9950
};

// "fog enabled b9 bA mode color start end density" (0xe7afc8; Execute 0xad3ea0; GetName 0xad96e0, a body the image
// shares with the lighting script's fog command, so never hooked): a cFogState (id 8). Named apart from
// nGZCommandParser::cFogCommand (gz/LightingCommands.h), the lighting script's.
class cMaterialFogCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad3ea0
    const char *GetName() override;                               // 5: shared_vf 0xad96e0
};

// "addSpecular enabled" (0xe7b078; 0xad1450, 0xad9530): a cSpecularAddState (id 0x1b).
class cAddSpecularCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad1450
    const char *GetName() override;                               // 5: 0xad9530
};

// "textureAddressing u [v [w]]" (0xe7b0b0; 0xad6b80, 0xad9980): a cTextureAddressingState (id 0x1c) from the
// addressing table (0x10f6ac8), one for each of the block's samplers. Also a stage block's child.
class cTextureAddressingCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad6b80
    const char *GetName() override;                               // 5: 0xad9980
};

// "texCoordInterpolation setting name..." (0xe7b0f0; 0xad6a50, 0xad9970): a cTexCoordInterpolationState (id 0x1d):
// the first value, then up to four names from the table at 0x10f6ad4 or-ed together.
class cTexCoordInterpolationCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad6a50
    const char *GetName() override;                               // 5: 0xad9970
};

// "textureFilterHint min mag [anisotropy]" (0xe7b134; 0xad7870, 0xad99c0): shader only. A cTextureFilterState (id
// 0x1e) from the filter table (0x10f6ae0), fitted to each sampler's texture (FitTextureSamplerStates, or the cube one)
// and added to the pass for that sampler. A texture that is not created yet marks the shader as not valid (mBlock 6).
// Also a stage block's child.
class cTextureFilterHintCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad7870
    const char *GetName() override;                               // 5: 0xad99c0
};

// "textureFilter" (0xe7b1a4; Execute textureFilterHint's 0xad7870, GetName 0xad99b0).
class cTextureFilterCommand : public cTextureFilterHintCommand {
public:
    const char *GetName() override; // 5: 0xad99b0
};

// "textureMIPFilterHint mip [bias]" (0xe7b1e0; 0xad7fa0, 0xad99f0): shader only. A cTextureMipFilterState (id 0x1f)
// from the mip filter table (0x10f6aec), fitted to each sampler's texture and added to the pass. Also a stage block's
// child.
class cTextureMipFilterHintCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad7fa0
    const char *GetName() override;                               // 5: 0xad99f0
};

// "textureMIPFilter" (0xe7b224; Execute textureMIPFilterHint's 0xad7fa0, GetName 0xad99e0).
class cTextureMipFilterCommand : public cTextureMipFilterHintCommand {
public:
    const char *GetName() override; // 5: 0xad99e0
};

} // namespace nGZSceneGraph
