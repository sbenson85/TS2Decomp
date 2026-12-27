#pragma once
// The material script's definition, attribute and program commands (lane 261129e, SG-MATCMD group E part 1): the two
// lines of a materialDefinition block (setDefinition, addParam), the materialAttributes block and its attribute lines,
// the preCreate block, and the two lines of a shaderProgram block that name fragments and bind constants. RVAs are
// 1.18.0.187.
//
// Like groups A and B (gz/MaterialStateCommands.h, gz/MaterialShaderCommands.h) the commands are real classes on the
// gzcmd bases with our vtables; their game vtables (0xe7a29c-0xe7be88) are referenced by nothing else, so each slot body
// is in effect through the blocks that build them (the block tables are in gz/MaterialCommands.cpp). Every class shares
// the gzcmd bases' slots (0-3 and 6-9 for a command; the block's too for the two blocks).
#include "gz/MaterialCommands.h"

#include <cstdint>

namespace nGZSceneGraph {

// "setDefinition type" (vtable 0xe7a29c; Execute 0xad5a00, GetName 0xad98c0): in a materialDefinition block, names the
// material type of the definition (once).
class cSetDefinitionCommand : public cMaterialParserCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad5a00
    const char *GetName() override;                               // 5: 0xad98c0
};

// "addParam name value" (0xe7a2f8; 0xad1420, 0xad9520): in a materialDefinition block, one property of the definition.
class cAddParamCommand : public cMaterialParserCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad1420
    const char *GetName() override;                               // 5: 0xad9520
};

// "attribute name type [value]" (0xe7bd90; 0xad41a0, GetName 0x2df270 shared with other classes, so it is not a hook
// point and ours is only reached through this class's table): a line of an attributes block that adds a named float
// attribute (float1 to float4, zero unless a value is given) to the material's attributes.
class cMaterialAttributeCommand : public cMaterialParserCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad41a0
    const char *GetName() override;                               // 5: ours (0x2df270 is shared)
};

// "attributes" (0xe7be44; SetContext 0xadafe0, Execute 0xad44e0, GetName 0xad9700): a block in a material block; makes
// the material's attributes object (class 0xaad7c8cf) named after the material and holds the attribute lines.
class cMaterialAttributesCommand : public cMaterialParserBlock {
public:
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *stateInterface) override; // 3: 0xadafe0
    void Execute(nGZCommandParser::cIArguments *args) override;   // 4: 0xad44e0
    const char *GetName() override;                                 // 5: 0xad9700
    // Slot 12 (0x2c2160) is gzcmd::cBlockCommandT's deleting destructor; EndBlock (slot 9) is cBlockCommand's 0x140fe0.
};

// "preCreate [-viewerRenderType n]... [-lights type count ...] [-deformations]" (0xe7be88; Execute 0xad4e60, GetName
// 0xad9790): a block in a material block; does nothing outside the materialDefinition's own script (block 1); records what the
// material's creation is given: the viewer render types, the light counts and whether it deforms.
class cPreCreateCommand : public cMaterialParserBlock {
public:
    // Slot 3 (0x2c3c40) is gzcmd::cBlockCommandT's SetContext (no child commands); slot 12 (0x2c2160) is its deleting
    // destructor; EndBlock (slot 9) is cBlockCommand's 0x140fe0.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad4e60
    const char *GetName() override;                               // 5: 0xad9790
};

// "shaderFragment name" (0xe7b334; 0xad5c20, 0xad98e0): in a shaderProgram block that links (compile method 3), adds
// one fragment to the shader programs manager's link.
class cShaderFragmentCommand : public cMaterialParserCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad5c20
    const char *GetName() override;                               // 5: 0xad98e0
};

// "bindConstants register [-startChannel c] [-constantCount n] [-bindingID id] [-constantType t] [-data values]"
// (0xe7b384; 0xad1990, 0xad9590): in a shaderProgram block, one binding of the program's constant registers to what
// fills them (an engine source, the material's attributes by "@name", or literal values), added to the pass's shader
// program constants binder.
class cBindShaderProgramConstantsCommand : public cMaterialParserCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad1990
    const char *GetName() override;                               // 5: 0xad9590
};

} // namespace nGZSceneGraph
