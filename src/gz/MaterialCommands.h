#pragma once
// The material script's commands: the commands nGZSceneGraph::cMaterialParser registers (its slot 0 at 0xad8ba0 builds
// the top-level ones) and the ones those blocks add when they are given their context (each block's slot 3). They read
// and write the parser's material state (the "state" a cCommandT keeps is the parser itself) and build material
// definitions, shaders and shader programs through objects the framework hands out. RVAs are 1.18.0.187.
//
// Shape: the commands are real classes on the gzcmd bases (gz/CommandBase.h); our cMaterialParser::Initialise
// (0xad8ba0) builds the top-level ones with our vtables and each block's slot 3 builds its children as our classes, so
// every slot is in effect through those callers (no RVA hooks; lane 261129i moved the last five, sampler, shader, pass,
// texture and shaderSource, onto the bases).
#include "gz/cBaseParser.h"
#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/EvalFunctionTable.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZUnknown.h"
#include "rz/StaticGetters2.h" // ServiceCell
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount

#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

class cIGZString;

namespace nGZCommandParser {
class cIArguments;
}

namespace nGZSceneGraph {

// A counted interface pointer as the material state keeps them (the game's cRZAutoRefCount<cIGZUnknown>).
using UnknownRef = cRZAutoRefCount<cIGZUnknown>;

// 0xace700 (__cdecl varargs): nGZCommandParser::ThrowIfNull's twin in the material commands' code, with its own 2 KB
// message buffer (0x10f73c8): throws the formatted cError when `p` is null.
void __cdecl ThrowIfNullMaterial(const void *p, const char *fmt, ...);

// One element of a pass's output vertex format (12 bytes): the pass's end hands each to the vertex format builder.
struct OutputVertexElement {
    uint32_t a;
    uint32_t b;
    uint8_t c;
};
static_assert(sizeof(OutputVertexElement) == 12, "OutputVertexElement layout");

// The material parser a command's mState points at (sg/cMaterialParser.h, which includes this header). Values of its
// mBlock the commands use: 0 top level, 3 a default state block, 4 a shader block, 5 a shader that validated, 6 one
// that did not.
class cMaterialParser;

// ---- the parser's cIBaseParser face, as the commands reach it --------------------------------------------------------
//
// The face is the virtual base of cBaseParser, which the material, lighting, effect and particle parsers all have at
// +0; the conversion reads the vbtable at +8 again for every face made, as the original does for every call.
class ParserFace {
public:
    explicit ParserFace(const void *state)
        : mFace(static_cast<nGZCommandParser::cBaseParser *>(const_cast<void *>(state)))
    {
    }
    // The face itself (as a command's SetContext stored it in mParser).
    struct Direct {};
    ParserFace(Direct, void *face) : mFace(static_cast<nGZCommandParser::cIBaseParser *>(face)) {}
    void PushOpenBlock(void *block) { mFace->PushOpenBlock(static_cast<nGZCommandParser::cIBlockCommand *>(block)); }
    void PushMetaBlock(void *block) { mFace->PushMetaBlock(block); }
    void PopMetaBlock() { mFace->PopMetaBlock(); }
    void PushNamespace(const char *name) { mFace->PushNamespace(name); }
    void PopNamespace() { mFace->PopNamespace(); }
    void ExpandVariables(cIGZString *text, bool parenthesize)
    {
        mFace->ExpandVariables(text, parenthesize);
    }
    // Slots 32 and 33 are the same function (EvalInt); the commands call one or the other.
    int32_t EvalInt(const char *text) { return mFace->EvalInt(text); }
    uint32_t EvalUint(const char *text) { return mFace->EvalUint(text); }
    bool EvalBool(const char *text) { return mFace->EvalBool(text); }
    // Slot 31 answers in st0; slots 34 / 35 write two / three floats (the last argument: how many the text must give),
    // slot 39 an RGB colour; each returns `out`.
    float EvalFloat(const char *text) { return mFace->EvalFloat(text); }
    float *EvalVector2(float *out, const char *text, uint32_t least)
    {
        return mFace->EvalVector2(out, text, least);
    }
    float *EvalVector3(float *out, const char *text, uint32_t least)
    {
        return mFace->EvalVector3(out, text, least);
    }
    // Slot 36: four floats (the last argument: how many the text must give), written to `out`, which is returned.
    float *EvalVector4(float *out, const char *text, uint32_t least)
    {
        return mFace->EvalVector4(out, text, least);
    }
    // Slot 23: the expression evaluator's table (the evaluator itself: gz/ExpressionEvaluator.h).
    nGZCommandParser::EvalFunctionTable *GetFunctions()
    {
        return mFace->GetFunctions();
    }
    // Slot 37 (0xb05190): a colour as four floats, red first; slot 38 (0xb05200): the same with alpha moved first;
    // slot 39 (0xb05260): three floats. Each returns `out`.
    float *EvalColorRGBA(float *out, const char *text)
    {
        return mFace->EvalColorRGBA(out, text);
    }
    float *EvalColorARGB(float *out, const char *text)
    {
        return mFace->EvalColorARGB(out, text);
    }
    float *EvalColorRGB(float *out, const char *text)
    {
        return mFace->EvalColorRGB(out, text);
    }

private:
    nGZCommandParser::cIBaseParser *mFace;
};

// What a block's slot 3 builds: each child is a NewChild<C>, filed in the order listed.
using BlockChild = void *(*)();
// A child: new (nothrow) and our constructor, as the command interface (null when new failed).
template <class C> void *NewChild() { return static_cast<nGZCommandParser::cICommand *>(new (std::nothrow) C); }
// The start of a hook-shaped script block's slot 3 (the lighting blocks'): the base's slot 3 (the parser, the case
// flag), the state (the interface less 4); then each child made and handed to the block's slot 10 (AddCommand).
void SetContextWithChildren(nGZCommandParser::cBlockCommandT *block, void *parser, void *stateInterface,
                            const BlockChild *children, size_t count);

// ---- the material script's commands, as real classes -------------------------------------------------------------------
//
// cMaterialParser::Initialise (ours) builds the nine top-level commands with our vtables (src/sg/cMaterialParser.cpp),
// and every block among them builds its children as our classes (NewChild), down to the texture line of a sampler or a
// stage. The game vtables of these classes are referenced by nothing else, so every slot body below is in effect
// through those callers.

// cCommandT<cMaterialParser>.
class cMaterialParserCommand : public gzcmd::cCommandT {
public:
    cMaterialParser *State() const; // sg/cMaterialParser.h
};
static_assert(sizeof(cMaterialParserCommand) == 0x10, "new 0x10 in Initialise");

// cMetaCommandT<cMaterialParser> (12 bytes, the state at +8).
class cMaterialParserMetaCommand : public gzcmd::cMetaCommandT {
public:
    cMaterialParser *State() const; // sg/cMaterialParser.h
};
static_assert(sizeof(cMaterialParserMetaCommand) == 0xc, "new 0xc in shaderProgram's SetContext");

// cBlockCommandT<cMaterialParser>.
class cMaterialParserBlock : public gzcmd::cBlockCommandT {
public:
    cMaterialParser *State() const; // sg/cMaterialParser.h

protected:
    // Each child made (its NewChild) and filed through this block's slot 10, in order (a failed new files null).
    void AddChildren(const BlockChild *children, size_t count);
};
static_assert(sizeof(cMaterialParserBlock) == 0x44, "new 0x44 in Initialise");

// The top-level-only check and the argument count check the plain commands start with.
void ThrowUnlessTopLevel(const cMaterialParser *state);
void ThrowUnlessOneArgument(nGZCommandParser::cIArguments *args);

// "flushMaterials" (vtable 0xe7a13c; Execute 0xad3dc0, GetName 0xad96d0): top level, no arguments; every default state
// released (the vector emptied, its storage kept), the default material forgotten, the material manager's slot 28 and
// the shader programs manager's slot 5.
class cFlushMaterialsCommand : public cMaterialParserCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0xad3dc0
    const char *GetName() override;                               // slot 5, 0xad96d0
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
};

// "bindMaterials" (0xe7a19c; 0xad1940, 0xad9580): top level, no arguments; the material manager's slot 29.
class cBindMaterialsCommand : public cMaterialParserCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0xad1940
    const char *GetName() override;                               // slot 5, 0xad9580
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
};

// "enableSoftwareVertexPrograms" (0xe7a1d8; 0xad2c80, 0xad9620): top level, no arguments; the graphics option 4 set.
class cEnableSoftwareVertexProgramsCommand : public cMaterialParserCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0xad2c80
    const char *GetName() override;                               // slot 5, 0xad9620
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
};

// "enableShaderProgramDebugging -vertex|-pixel" (0xe7a224; 0xad2bc0, 0xad9610): top level, no positional arguments,
// one switch or both; the graphics option 8 (pixel) or 2 (vertex only) set and the state's +0x272 flag.
class cEnableShaderProgramDebuggingCommand : public cMaterialParserCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0xad2bc0
    const char *GetName() override;                               // slot 5, 0xad9610
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
};

// "defaultMaterial name" (0xe7bff4; 0xad2760, 0xad95d0): top level; the state's default material cell (+0x1b8) set to
// the name's cell.
class cDefaultMaterialCommand : public cMaterialParserCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0xad2760
    const char *GetName() override;                               // slot 5, 0xad95d0
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
};

// "material" (0xe7bf74; SetContext 0xadb060, Execute 0xad4570, GetName 0xad9710, EndBlock the base's 0x140fe0): a block
// inside a material definition or the default state block (mBlock 1 or 2), one argument; its children are
// materialAttributes, preCreate and shader.
class cMaterialCommand : public cMaterialParserBlock {
public:
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *stateInterface) override; // slot 3, 0xadb060
    void Execute(nGZCommandParser::cIArguments *args) override;   // slot 4, 0xad4570
    const char *GetName() override;                               // slot 5, 0xad9710
    // Slot 12 (0x2c2160) is gzcmd::cBlockCommandT's deleting destructor; EndBlock (slot 9) is cBlockCommand's 0x140fe0.
};

// ---- texture (vtable 0xe7a55c) ---------------------------------------------------------------------------------------
// A line of a sampler block naming the texture its samplers use: the name resolved against the material's resource
// group, a generated texture made and added to the texture manager when the line asks for one (noise, ramps, mip test,
// cube maps; a render-target density texture when every viewer render type bit is set), and the texture with default
// filter states given to each sampler of the block. Built by the sampler and stage blocks' slot 3.
class cTextureCommand : public cMaterialParserCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0xad6f30
    const char *GetName() override;                               // slot 5, 0xad99a0: "texture"
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
};

// ---- materialDefinition (vtable 0xe7a330) --------------------------------------------------------------------------
// A top-level block naming a material definition: gets one from the framework (class 0x49596978) and fills it with the
// block's setDefinition / addParam lines; its end registers it with the material manager.
// Top level (Initialise builds it: vtable 0xe7a330).
class cMaterialDefinitionCommand : public cMaterialParserBlock {
public:
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *stateInterface) override; // slot 3, 0xadb160 (ret 8)
    void Execute(nGZCommandParser::cIArguments *args) override;   // slot 4, 0xad45d0 (ret 4)
    const char *GetName() override;                               // slot 5, 0xad9720: "materialDefinition"
    void EndBlock() override;                                     // slot 9, 0xad9b60
    // Slot 12 (0x2c2160) is gzcmd::cBlockCommandT's deleting destructor.
};

// ---- sampler (vtable 0xe7bbbc) -------------------------------------------------------------------------------------
// Inside a shader's pass with a pixel program: the samplers a texture block applies to (by name, through the pixel
// program's constant table, or a number).
// Built by the pass block's slot 3.
class cSamplerCommand : public cMaterialParserBlock {
public:
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *stateInterface) override; // slot 3, 0xadb9b0
    void Execute(nGZCommandParser::cIArguments *args) override;   // slot 4, 0xad57c0
    const char *GetName() override;                               // slot 5, 0xad98a0: "sampler"
    void EndBlock() override;                                     // slot 9, 0xad9de0
    // Slot 12 (0x2c2160) is gzcmd::cBlockCommandT's deleting destructor.
};

// ---- shaderSource (vtable 0xe7b2f0) --------------------------------------------------------------------------------
// The text between shaderSource and endShaderSource is collected, line by line, into the state's source.
// Built by the shaderProgram block's slot 3.
class cShaderSourceCommand : public cMaterialParserMetaCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0xad6320 (ret 4)
    const char *GetName() override;                               // slot 5, 0xad9900: "shaderSource"
    // Slot 9, 0xad8b30 (ret 4): called with the rest of the line when the block is opened by another command's line;
    // with nothing on it, the block is pushed as the open meta block.
    void Open(const char *rest) override;
    // Slot 10, 0xad9400 (ret 8): each line while the block is open (`line` a line object: slot 5 its text, slot 4 sets
    // it, slots 6 / 7 its expanded text and length). endShaderSource closes the block (false); when the line runs
    // (`active`), "__parseCommand" lines are run as commands (true), others expanded and appended to the source.
    bool HandleLine(cIGZString *line, uint32_t active) override;
    // Slots 3 (0x24c860) and 11 (0xacfdc0) are gzcmd::cMetaCommandT's SetContext and deleting destructor.
};

// ---- shader (vtable 0xe7bf0c) --------------------------------------------------------------------------------------
// A shader inside a material (or default state) definition: gets the shader from the default state of the viewer
// render type, or a new one from the framework; its end validates it against the render shader context.
// Built by the material and defaultState blocks' slot 3.
class cShaderCommand : public cMaterialParserBlock {
public:
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *stateInterface) override; // slot 3, 0xadbb60
    void Execute(nGZCommandParser::cIArguments *args) override;   // slot 4, 0xad5a60
    const char *GetName() override;                               // slot 5, 0xad98d0: "shader"
    void EndBlock() override;                                     // slot 9, 0xad9e00
    // Slot 12 (0x2c2160) is gzcmd::cBlockCommandT's deleting destructor.
};

// ---- defaultState (vtable 0xe7bfac) --------------------------------------------------------------------------------
// A top-level block giving the shader a viewer render type starts from: the shader built in the block is stored at
// that render type in the state's default states.
// Top level (Initialise builds it: vtable 0xe7bfac).
class cDefaultStateCommand : public cMaterialParserBlock {
public:
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *stateInterface) override; // slot 3, 0xadab40
    void Execute(nGZCommandParser::cIArguments *args) override;   // slot 4, 0xad27f0
    const char *GetName() override;                               // slot 5, 0xad95e0: "defaultState"
    void EndBlock() override;                                     // slot 9, 0xad9a60
    // Slot 12 (0x2c2160) is gzcmd::cBlockCommandT's deleting destructor.
};

// ---- pass (vtable 0xe7bc84) ----------------------------------------------------------------------------------------
// A pass of a shader: the pass index counts up; fixed-function passes get their state object here; the end checks the
// programs and builds the output vertex format.
// Built by the shader block's slot 3.
class cPassCommand : public cMaterialParserBlock {
public:
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *stateInterface) override; // slot 3, 0xadb220
    void Execute(nGZCommandParser::cIArguments *args) override;   // slot 4, 0xad4bc0
    const char *GetName() override;                               // slot 5, 0xad9780: "pass"
    void EndBlock() override;                                     // slot 9, 0xad9bc0
    // Slot 12 (0x2c2160) is gzcmd::cBlockCommandT's deleting destructor.
};

// ---- shaderProgram (vtable 0xe7b4e0) -------------------------------------------------------------------------------
// A vertex, pixel or preprocess program of a pass (or a fragment link at the top level): the source is collected by
// the block's lines, compiled at its end by the shader compiler service, and the program (and its constants) given to
// the shader.
// Top level (Initialise builds it: vtable 0xe7b4e0).
class cShaderProgramCommand : public cMaterialParserBlock {
public:
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *stateInterface) override; // slot 3, 0xadbdf0
    void Execute(nGZCommandParser::cIArguments *args) override;   // slot 4, 0xad5c80
    const char *GetName() override;                               // slot 5, 0xad98f0: "shaderProgram"
    void EndBlock() override;                                     // slot 9, 0xad9fb0
    // Slot 12 (0x2c2160) is gzcmd::cBlockCommandT's deleting destructor.
    // 0xad0310 (__thiscall): empties the source; a buffer grown past 4 KB is given back for a fresh 4 KB one.
    void ResetSource();
};

// A constant of a compiled program as its constant table describes it (slot 5 of the table; D3DXCONSTANT_DESC's
// layout), and the table of constants shaderProgram binds by name (0xe78f18, 9 entries of 0x28 bytes).
struct AutoBoundConstant {
    const char *name;     // +0
    uint32_t registerSet; // +4
    // cShaderConstant's fields of the same names.
    uint32_t type;
    uint32_t shape;
    uint32_t vectorColumns; // +0x10
    uint32_t matrixRows;
    uint32_t matrixColumns;
    uint32_t mUnused1C; // 0 in all nine entries and never read (shaderProgram's match skips it)
    uint32_t elements; // +0x20
    uint32_t source; // +0x24 its low byte goes to the binding
};
static_assert(sizeof(AutoBoundConstant) == 0x28, "AutoBoundConstant layout");

// What shaderProgram hands the constant binder (slot 14) for an auto-bound constant (0x20 bytes).
struct ConstantBinding {
    uint8_t source;
    uint8_t stage; // 3 for a pixel program, 0 otherwise
    uint16_t kind; // 4
    uint32_t registerIndex;
    uint32_t registerCount;
    int32_t minusOne;
    uint32_t zero[4];
};
static_assert(sizeof(ConstantBinding) == 0x20, "ConstantBinding layout");

static_assert(sizeof(cSamplerCommand) == 0x44 && sizeof(cShaderCommand) == 0x44 && sizeof(cPassCommand) == 0x44 &&
                  sizeof(cTextureCommand) == 0x10 && sizeof(cShaderSourceCommand) == 0xc,
              "material command layout");

} // namespace nGZSceneGraph
