#pragma once
// The material script's texture stage commands (lane 261129f, SG-MATCMD group D): the stage block (a fixed-function
// texture stage cascade inside a shader's pass) and the commands that build its texture stage states and shader
// components, some of which the pass block (0xadb220) adds directly. RVAs are 1.18.0.187.
//
// Every command runs only inside a shader block (mBlock 4) and otherwise does nothing at all (the stage block still
// pushes itself as the open block). Names in the script are looked up in the enum tables the image's start-up fills
// (nGZCommandParser::EnumTable; Lookup throws on a name it does not know). Parameters that may name a material
// attribute ("@name") are parsed by the ParseIndexed* helpers into cIndexedFloat* values (sg/SGShaderControllers.h).
//
// Shape: real classes on gzcmd::cCommandT (cMaterialStateCommand, gz/MaterialStateCommands.h) and one block on
// gzcmd::cBlockCommandT (cMaterialParserBlock). The pass block and the stage block are ours and build them with our
// vtables (NewChild), so their game vtables are referenced by nothing else and each slot body is in effect
// through those callers. Every plain command shares gzcmd::cCommandT's slots 0-3 and 6-9 (0xaf7c30, 0x145260, 0x1d0be0,
// 0x24c810, 0x12e40, 0x147480, 0x6c6b0, 0x247a60).
#include "gz/MaterialStateCommands.h"
#include "sg/SGShaderControllers.h" // cIndexedFloat2, cIndexedFloat3

#include <cstdint>

namespace nGZSceneGraph {

class cIMaterialAttributes;

// 0xadc260 (__cdecl, 3 arguments): two indexed floats of a material script line. "@name" names a material attribute
// of the two-float group (0x9b5b3300): its flat position goes to out->mIndex and the values are left as they were; an
// attribute the material does not have, or no attributes at all, throws "unknown attribute name". Anything else is a
// pair (the cached material parser's EvalVector2, at least one value): the values, with mIndex -1.
void __cdecl ParseIndexedFloat2(cIndexedFloat2 *out, const char *text, cIMaterialAttributes *attributes);

// 0xadc340 (__cdecl, 3 arguments): three indexed floats, as ParseIndexedFloat2 with the three-float group (0x7b5b330c)
// and EvalVector3.
void __cdecl ParseIndexedFloat3(cIndexedFloat3 *out, const char *text, cIMaterialAttributes *attributes);

// 0xadc630 (__cdecl, 4 arguments): an indexed colour and alpha. "@name" names an attribute of the four-float group
// (0x5b5b331a: the colour at its position, the alpha three values on) or of the three-float group (the colour; the
// alpha is then a plain 1); only the indices are written. Anything else is an RGBA colour (the cached material
// parser's EvalColorRGBA): the colour and the alpha with mIndex -1.
void __cdecl ParseIndexedColor(cIndexedFloat3 *color, cIndexedFloat *alpha, const char *text,
                               cIMaterialAttributes *attributes);

// "colorScalar ..." (vtable 0xe7aff8; Execute 0xad1f10, GetName 0xad95a0): the pass's colour scalar, in one of three
// forms: -animAlpha wave rate phase from,to [colour] (a cAnimColorScalarAlpha component, class 0x9cb89ab9),
// -lightRadiance type index colour (a cApplyColorScalarRadiance component, class 0x0ba655e3), or a colour [alpha] with
// -applyShapeColor / -applyTextureLightColor (a cAttributeColorScalar component, class 0x2a8b1e9b).
class cColorScalarCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad1f10
    const char *GetName() override;                               // 5: 0xad95a0
};

// "ffMaterialCoef -amb c -ambAlpha a -diff c ... -specPow p -applyShapeColor n" (0xe7a9dc; 0xad3030, 0xad9660): in a
// fixed-function pass, a cAttributeFFMaterial component (class 0x89ff754b) with the material colours, added to the pass.
class cFFMaterialCoefCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad3030
    const char *GetName() override;                               // 5: 0xad9660
};

// "ffTextureMatrix -<source> -order xyzw -invert -origin -trans -rot -rot3 -scale -scalev" (0xe7aa5c; 0xad3710,
// 0xad96a0): in a fixed-function pass's stage block, a cAttributeFFTextureMatrix component (class 0x8aa6d94b) for the
// stage, added to the pass.
class cFFTextureMatrixCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad3710
    const char *GetName() override;                               // 5: 0xad96a0
};

// "textureBlend colourOp colourArgs alphaOp alphaArgs [result]" (0xe7b264; 0xad6cd0, 0xad9990): in a stage block, a
// cTextureBlendState (id 0x19) for the stage: the two operations (table 0x10f6b10) and up to three arguments each
// (comma-separated texture arguments), and the result register (current or temp).
class cTextureBlendCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad6cd0
    const char *GetName() override;                               // 5: 0xad9990
    // 0xadc410 (__thiscall, ret 4; uses nothing of the command): a texture argument (table 0x10f6af8), with an optional
    // ":modifier" (table 0x10f6b04) or-ed in.
    uint8_t ParseTextureArgument(const char *text);
};

// "ffTextureCoordsSource source" (0xe7a998; 0xad3630, 0xad9690): in a fixed-function pass's stage block, a
// cFFTextureCoordsSourceState (id 0xe) for the stage from the table 0x10f6a14.
class cFFTextureCoordsSourceCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad3630
    const char *GetName() override;                               // 5: 0xad9690
};

// "textureTransformType count [projected]" (0xe7ab64; 0xad83f0, 0xad9a10): in a stage block, a
// cFFTextureTransformTypeState (id 0x10) for the stage: the count (table 0x10f6a20; only in a fixed-function pass, else
// 0) and the projection flag (table 0x10f6a2c).
class cTextureTransformTypeCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad83f0
    const char *GetName() override;                               // 5: 0xad9a10
};

// "textureTileAnimation rate -targetType t [-targetRegister r] -tiles c,r" (0xe7a690; 0xad81f0, 0xad9a00): a
// cAnimatedTiledTexture component (class 0x7ca91c19): a fixed-function stage or a constant register, added to the pass.
class cTextureTileAnimationCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad81f0
    const char *GetName() override;                               // 5: 0xad9a00
};

// "textureMatrixAnimation -targetType t [-targetRegister r] -arot -atrans -ascale -ascalev -aorigin" (0xe7a7bc; 0xad7ac0,
// 0xad99d0): a cAnimatedTextureMatrix component (class 0x1c992c0e) with its waves, added to the pass.
class cTextureMatrixAnimationCommand : public cMaterialStateCommand {
public:
    // Slots 3 (0x24c810) and 9 (0x247a60) are gzcmd::cCommandT's SetContext and deleting destructor.
    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xad7ac0
    const char *GetName() override;                               // 5: 0xad99d0
};

// "stage" (vtable 0xe7bb68; SetContext 0xadbf10, Execute 0xad6490, GetName the folded 0xad9920, EndBlock 0xada9b0): a
// block inside a shader's pass without a pixel program, one texture stage of the cascade: the stage number counts up and
// is the block's one sampler. Its children are texture, the sampler state commands and the stage commands above.
class cStageCommand : public cMaterialParserBlock {
public:
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *stateInterface) override; // slot 3, 0xadbf10
    void Execute(nGZCommandParser::cIArguments *args) override;   // slot 4, 0xad6490
    const char *GetName() override;                               // slot 5, 0xad9920 (folded: not hooked)
    void EndBlock() override;                                     // slot 9, 0xada9b0
    // Slot 12 (0x2c2160) is gzcmd::cBlockCommandT's deleting destructor.
};

} // namespace nGZSceneGraph
