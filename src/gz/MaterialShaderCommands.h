#pragma once
// The material script's shader commands (lane 261129c, SG-MATCMD group B): the children a shader block (0xadb220's
// sibling cShaderCommand) adds that describe what the shader needs of the render context (the validateRenderShaderContext
// command and its predicate forms), which contexts it supports, and two that hand the shader a component: a notify string
// and a clip space rectangle. RVAs are 1.18.0.187.
//
// validateRenderShaderContext is a child of the defaultState block as well; renderClipSpaceRect belongs to the pass
// block. The block table that builds each child is in gz/MaterialCommands.cpp. Like group A (gz/MaterialStateCommands.h)
// the commands are real classes on gzcmd::cCommandT with our vtables; their game vtables (0xe7a4a0-0xe7ba9c) are
// referenced by nothing else, so each slot body is in effect through the blocks that build them. Every class shares
// gzcmd::cCommandT's slots 0-3 and 6-9 (0xaf7c30, 0x145260, 0x1d0be0, 0x24c810, 0x12e40, 0x147480, 0x6c6b0, 0x247a60).
//
// The shader's render shader context (class 0x2d2f66ad, cIValidateRenderShaderContext) is found, or created and added,
// by the shader's ObjectIs; the commands then tell it vertex elements, flags, light counts, transform and morph target
// counts and the viewer render type. Names are looked up in the enum tables the image's start-up fills.
#include "gz/MaterialStateCommands.h"

#include <cstdint>

namespace nGZSceneGraph {

// "validateRenderShaderContext -vertexFormat usage count mode -flag name mode -numLights type count -numTransforms n
// -numMorphTargets n -viewerRenderType n" (vtable 0xe7b7e8; Execute 0xad84f0, GetName 0xad9a20): in a defaultState or a
// shader block, each switch given adds its requirement to the shader's render shader context.
class cValidateRenderShaderContextCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad84f0
    const char *GetName() override;                               // 5: 0xad9a20
};

// "vertexFormatPred usage count-expression required" (0xe7b914; 0xad8840, 0xad9a30): one required or forbidden vertex
// element run, given as positional arguments.
class cVertexFormatPredicateCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad8840
    const char *GetName() override;                               // 5: 0xad9a30
};

// "flagPred name bool" (0xe7b954; 0xad3ca0, 0xad96c0): a context flag required or not.
class cFlagPredicateCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad3ca0
    const char *GetName() override;                               // 5: 0xad96c0
};

// "numLightsPred type count" (0xe7b98c; 0xad4780, 0xad9740): how many lights of a type the shader takes.
class cNumLightsPredicateCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad4780
    const char *GetName() override;                               // 5: 0xad9740
};

// "numPoseTransformsPred n [-upperBound]" (0xe7b9c8; 0xad49d0, 0xad9760): the number of pose transforms (under 0x80).
class cNumPoseTransformsPredicateCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad49d0
    const char *GetName() override;                               // 5: 0xad9760
};

// "numMorphTargetsPred n [-upperBound]" (0xe7ba18; 0xad48a0, 0xad9750): the number of morph targets (under 0x40).
class cNumMorphTargetsPredicateCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad48a0
    const char *GetName() override;                               // 5: 0xad9750
};

// "viewerRenderTypePred type [condition]" (0xe7ba58; 0xad8a00, 0xad9a40): only in a shader block; the viewer render type
// the shader is for, unless the optional condition is false.
class cViewerRenderTypePredicateCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad8a00
    const char *GetName() override;                               // 5: 0xad9a40
};

// "supportedRenderShaderContexts -lightCounts type range ... | -allLights" (0xe7ba9c; 0xad68b0, 0xad9960): only in a shader
// block; the light count ranges the shader supports, per light type.
class cSupportedRenderShaderContextsCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad68b0
    const char *GetName() override;                               // 5: 0xad9960
};

// "sendNotifyString text" (0xe7a4e0; 0xad5930, 0xad98b0): only in a shader block; a notify component (class
// 0x2c4cc940) given the text, added to the current pass.
class cSendNotifyStringCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad5930
    const char *GetName() override;                               // 5: 0xad98b0
};

// "renderClipSpaceRect" (0xe7a4a0; 0xad50b0, 0xad9880): a pass block child that is only run in a shader block; sets the
// current pass's object 0 to a render clip space rectangle component (class 0x6ced5005). Takes no arguments.
class cRenderClipSpaceRectCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad50b0
    const char *GetName() override;                               // 5: 0xad9880
};

} // namespace nGZSceneGraph
