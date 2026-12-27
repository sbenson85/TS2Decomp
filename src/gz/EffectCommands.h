#pragma once
// The effects parser's camera, shake, water, screen, model, sequence, light and decal blocks (`camera`, `shake`, ...), the
// commands inside them, and the group commands that name one of them inside an effect (`cameraEffect`, `shakeEffect`, ...).
// RVAs are 1.18.0.187.
//
// Real classes on gzcmd's command bases. In the game they are in anonymous namespaces, one translation unit each for camera
// and shake, water, screen, model, sequence, light and decal (`.?AUcCameraEffectCommand@?A0x4da3b4cd@@` and so on); here they
// are in the global namespace. Everything is made by the registration functions below, which are hooked, so none of their
// objects carries the game's tables.
//
// A block fills an effect description (ts/cTSCompDescription.h) and puts a copy of it in the parser's effect collection
// under the block's name when it ends. `camera` and `shake` fill the same one.
#include "gz/CommandBase.h"
#include "gz/cArguments.h"
#include "ts/CountedRef.h"
#include "ts/cTSCompDescription.h"

#include <cstddef>
#include <cstdint>
#include <string>

class cTSEffectsParser;

// cTSCameraDescription::mFlags
namespace CameraFlags {
enum : uint32_t {
    kMoveCamera = 0x2,             // control -moveCamera (and -slave); `camera` sets it with kOrientCamera
    kOrientCamera = 0x4,           // control -orientCamera (and -slave)
    kOrientCameraZPole = 0x8,      // control -orientCameraZPole
    kRotation = 0x10,              // heading, pitch, roll
    kLens = 0x20,                  // fov, nearClip, farClip
    kOrbit = 0x40,                 // orbit
    kSuspendController = 0x80,     // control -suspendController
    kSelect = 0x100,               // control -select
    kZoom = 0x200,                 // control -zoom
    kRotate = 0x400,               // control -rotate
    kMoveController = 0x800,       // control -moveController
    kOrientController = 0x1000,    // control -orientController
    kNoRestoreController = 0x2000, // control -noRestoreController
    kNoStop = 0x8000,              // control -noStop; an anonymous cameraEffect's description
    kSnapshot = 0x10000,           // control -snapshot
    kPostSnapshot = 0x20000,       // control -postSnapshot
    kSlave = kMoveCamera | kOrientCamera, // control -slave
};
}
// cTSWaterDescription::mFlags
namespace WaterFlags {
enum : uint32_t { kSurface = 0x1 }; // surface given
}
// cTSScreenDescription::mFlags
namespace ScreenFlags {
enum : uint32_t {
    kLoop = 0x1,    // length -loop
    kSustain = 0x2, // length -sustain
};
}
// cTSSequenceDescription::mFlags: switches of `sequence`
namespace SequenceFlags {
enum : uint32_t {
    kLoop = 0x1,      // -loop
    kHardStart = 0x2, // -hardStart
    kNoOverlap = 0x4, // -noOverlap, -hardStop
    kNoStop = 0x8,    // -noStop, -overlap
};
}
// cTSDecalDescription::mFlags
namespace DecalFlags {
enum : uint32_t {
    kLight = 0x2,         // texture -light
    kWater = 0x4,         // texture -water
    kRepeat = 0x8,        // texture -repeat
    kTerrainScale = 0x10, // size -terrainScale
    kRing = 0x20,         // texture -ring
    kStatic = 0x40,       // life -static
};
}
// cTSDecalDescription::mLifeMode
namespace DecalLife {
enum : uint8_t {
    kLoop = 0,    // life -loop, -static
    kSingle = 1,  // life -single
    kSustain = 2, // life -sustain
};
}

// The registration functions (cdecl). The first seven hand the blocks to the effects parser (0xbcf820 calls them), the
// others give an effect's group block its commands.
void __cdecl RegisterCameraEffectBlocks(nGZCommandParser::cIBaseParser *parser); // 0xbf6300: shake, camera
void __cdecl RegisterWaterEffectBlock(nGZCommandParser::cIBaseParser *parser);   // 0xbf6ff0
void __cdecl RegisterScreenEffectBlock(nGZCommandParser::cIBaseParser *parser);  // 0xbf83e0
void __cdecl RegisterModelEffectBlock(nGZCommandParser::cIBaseParser *parser);    // 0xbf30b0
void __cdecl RegisterSequenceEffectBlock(nGZCommandParser::cIBaseParser *parser); // 0xbf43f0
void __cdecl RegisterLightEffectBlock(nGZCommandParser::cIBaseParser *parser);    // 0xbf93d0
void __cdecl RegisterDecalEffectBlock(nGZCommandParser::cIBaseParser *parser);    // 0xbecba0
void __cdecl RegisterCameraGroupCommands(nGZCommandParser::cIBlockCommand *block); // 0xbf6420: shakeEffect, cameraEffect
void __cdecl RegisterWaterGroupCommand(nGZCommandParser::cIBlockCommand *block);   // 0xbf70d0
void __cdecl RegisterScreenGroupCommand(nGZCommandParser::cIBlockCommand *block);  // 0xbf8480
void __cdecl RegisterModelGroupCommand(nGZCommandParser::cIBlockCommand *block);    // 0xbf3190
void __cdecl RegisterSequenceGroupCommand(nGZCommandParser::cIBlockCommand *block); // 0xbf4480
void __cdecl RegisterLightGroupCommand(nGZCommandParser::cIBlockCommand *block);    // 0xbf94c0
void __cdecl RegisterDecalGroupCommand(nGZCommandParser::cIBlockCommand *block);    // 0xbecc40

// 0xbf5f20 (cdecl): the switches of `control`, which an anonymous `cameraEffect` takes too.
void __cdecl ParseCameraControl(nGZCommandParser::cIArguments *args, nGZCommandParser::cIBaseParser *parser,
                                cTSCameraDescription *description);

// The description that a block's `name : base` starts from (`words`: the command's, `count` of them) in the parser's effect
// collection; false when no base is given or there is no collection. Throws a cError when it has no such description.
bool FindBaseDescription(const cTSEffectsParser *parser, const char *const *words, uint32_t count, int32_t componentType,
                         fx::CountedRef<cITSComponentDescription> &base);

// ==== the bases =============================================================================================================

// cTSEffectsBlockCommandT: a block that fills the description of a `Component` (a cTSCompDescriptionBaseT).
template <class Component> class cTSEffectsBlockCommandT : public gzcmd::cBlockCommandT {
public:
    using Description = typename Component::Description;

    explicit cTSEffectsBlockCommandT(const char *commandName) : mCommandName(commandName) {}

    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3: the commands' state: the description
    const char *GetName() override { return mCommandName; }                        // 5: folded 0x1674d0
    bool ChecksSwitches() override { return true; }                                // 7: folded 0x144910
    void EndBlock() override;                                                      // 9: a copy to the effect collection

    const char *mCommandName; // +0x44
    Description mDescription; // +0x48
    std::string mName;        // the description's name

protected:
    cTSEffectsParser *Parser() const;
    // `name [: base]`: the name kept, and the description's defaults with `flags`, or the values of the one named `base`.
    void Begin(nGZCommandParser::cIArguments *args, uint32_t flags = 0);
    // The same, but without a base the description keeps the values it has.
    void BeginKeepingValues(nGZCommandParser::cIArguments *args);

private:
    const char *const *TakeName(nGZCommandParser::cIArguments *args, uint32_t *count);
    void TakeBase(const char *const *words, uint32_t count);
};

// cTSEffectsCommandT<Description>: a command inside a block; it sets values of the block's description.
template <class Description> class cTSEffectsCommandT : public gzcmd::cCommand {
public:
    explicit cTSEffectsCommandT(const char *name) : mName(name) {}

    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override // 3: folded 0x369510
    {
        cCommand::SetContext(parser, state);
        mDescription = static_cast<Description *>(state);
    }
    const char *GetName() override { return mName.c_str(); } // 5: folded 0xb03b80
    bool ChecksSwitches() override { return true; }           // 7: folded 0x144910
    ~cTSEffectsCommandT() override = default;                 // 9: folded 0xbcd710

    Description *mDescription = nullptr; // +0xc
    std::string mName;                   // +0x10
};
static_assert(sizeof(cTSEffectsCommandT<cTSCameraDescription>) == 0x28);

// cTSEffectsCommandT<cTSEffectsParser>: a command inside an effect's group.
class cTSEffectsGroupCommand : public gzcmd::cCommandT {
public:
    explicit cTSEffectsGroupCommand(const char *name) : mName(name) {}

    // 3: cCommandT's (0x24c810)
    const char *GetName() override { return mName.c_str(); } // 5: folded 0xb03b80
    bool ChecksSwitches() override { return true; }           // 7: folded 0x144910
    ~cTSEffectsGroupCommand() override = default;             // 9: folded 0xbcd710

    std::string mName; // +0x10

protected:
    cTSEffectsParser *Parser() const;
    void AddNamedEffect(nGZCommandParser::cIArguments *args, int32_t componentType); // `<command> name`
};
static_assert(sizeof(cTSEffectsGroupCommand) == 0x28);

// ==== camera and shake ======================================================================================================

using cCameraEffectBlock = cTSEffectsBlockCommandT<cTSCameraComponentDescription>;
static_assert(sizeof(cCameraEffectBlock) == 0x128);

// `camera name [: base]` (vtable 0xe908b4)
class cCameraEffectCommand : public cCameraEffectBlock {
public:
    static constexpr uint32_t kVTable = 0xe908b4;
    cCameraEffectCommand() : cTSEffectsBlockCommandT("camera") {}
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xbf57e0
    void Execute(nGZCommandParser::cIArguments *args) override;                    // 4, 0xbf5020
    // 9 and 12, folded with shake's: the base's EndBlock (0xbf5720) and the destructor (0xbf4f20)
};

// `shake name [: base]` (vtable 0xe90620)
class cShakeEffectCommand : public cCameraEffectBlock {
public:
    static constexpr uint32_t kVTable = 0xe90620;
    cShakeEffectCommand() : cTSEffectsBlockCommandT("shake") {}
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xbf5c70
    void Execute(nGZCommandParser::cIArguments *args) override;                    // 4, 0xbf54e0
    // 9 and 12: the same as camera's (0xbf5720, 0xbf4f20)
};

// A command of a block: its class, the game's vtable and the game's slot 4.
#define EFFECT_COMMAND(cls, base, vtable)                                                                              \
    class cls : public base {                                                                                          \
    public:                                                                                                            \
        static constexpr uint32_t kVTable = vtable;                                                                    \
        using base::base;                                                                                              \
        void Execute(nGZCommandParser::cIArguments *args) override;                                                    \
    }

using cCameraCommand = cTSEffectsCommandT<cTSCameraDescription>;
EFFECT_COMMAND(cCameraControlCommand, cCameraCommand, 0xe90728);  // 0xbf4fe0: control
EFFECT_COMMAND(cCameraLifeCommand, cCameraCommand, 0xe90754);     // 0xbf5230: life
EFFECT_COMMAND(cCameraHeadingCommand, cCameraCommand, 0xe90780);  // 0xbf5200: heading
EFFECT_COMMAND(cCameraPitchCommand, cCameraCommand, 0xe907ac);    // 0xbf52c0: pitch
EFFECT_COMMAND(cCameraRollCommand, cCameraCommand, 0xe907d8);     // 0xbf52f0: roll
EFFECT_COMMAND(cCameraFOVCommand, cCameraCommand, 0xe90804);      // 0xbf51a0: fov
EFFECT_COMMAND(cCameraNearClipCommand, cCameraCommand, 0xe90830); // 0xbf5260: nearClip
EFFECT_COMMAND(cCameraFarClipCommand, cCameraCommand, 0xe9085c);  // 0xbf51d0: farClip
EFFECT_COMMAND(cCameraOrbitCommand, cCameraCommand, 0xe90888);    // 0xbf5290: orbit
EFFECT_COMMAND(cShakeLengthCommand, cCameraCommand, 0xe9053c);    // 0xbf5680: length -fade
EFFECT_COMMAND(cShakeAmplitudeCommand, cCameraCommand, 0xe905c8); // 0xbf5460: amplitude
EFFECT_COMMAND(cShakeFrequencyCommand, cCameraCommand, 0xe905f4); // 0xbf5660: frequency
EFFECT_COMMAND(cShakeAspectCommand, cCameraCommand, 0xe90570);    // 0xbf5480: shakeAspect
EFFECT_COMMAND(cShakeBaseTableCommand, cCameraCommand, 0xe9059c); // 0xbf54b0: table

EFFECT_COMMAND(cGroupShakeCommand, cTSEffectsGroupCommand, 0xe90658); // 0xbf5430: shakeEffect name
// 0xbf5320: `cameraEffect name`, or `cameraEffect` with control's switches, which makes a description without a name.
EFFECT_COMMAND(cGroupCameraCommand, cTSEffectsGroupCommand, 0xe908ec);

// ==== water =================================================================================================================

// `water name [: base]` (vtable 0xe90a18)
class cWaterEffectCommand : public cTSEffectsBlockCommandT<cTSWaterComponentDescription> {
public:
    static constexpr uint32_t kVTable = 0xe90a18;
    cWaterEffectCommand() : cTSEffectsBlockCommandT("water") {}
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xbf6cf0
    void Execute(nGZCommandParser::cIArguments *args) override;                    // 4, 0xbf6900
    // 9 and 12: the base's EndBlock (0xbf6c50) and the destructor (0xbf67a0)
};
static_assert(sizeof(cWaterEffectCommand) == 0x88);

using cWaterCommand = cTSEffectsCommandT<cTSWaterDescription>;
EFFECT_COMMAND(cWaterDropCommand, cWaterCommand, 0xe90990); // 0xbf6890: drop (also named control) -size -depth, both needed
// 0xbf6ab0: surface columns rows -style -speed -damp -largeWave -stopResidual -dropScale
EFFECT_COMMAND(cWaterSurfaceCommand, cWaterCommand, 0xe909c4);

EFFECT_COMMAND(cGroupWaterCommand, cTSEffectsGroupCommand, 0xe90a50); // 0xbf6860: waterEffect name

// ==== screen ================================================================================================================

// `screen name [: base]` (vtable 0xe90c30)
class cScreenEffectCommand : public cTSEffectsBlockCommandT<cTSScreenComponentDescription> {
public:
    static constexpr uint32_t kVTable = 0xe90c30;
    cScreenEffectCommand() : cTSEffectsBlockCommandT("screen") {}
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xbf7d40
    void Execute(nGZCommandParser::cIArguments *args) override;                    // 4, 0xbf7830
    void EndBlock() override;                                                      // 9, 0xbf7c10: a screen without colours is white
    // 12: the destructor (0xbf7490)
};
static_assert(sizeof(cScreenEffectCommand) == 0xa8);

using cScreenCommand = cTSEffectsCommandT<cTSScreenDescription>;
EFFECT_COMMAND(cScreenModeCommand, cScreenCommand, 0xe90b54);     // 0xbf7b60: mode
EFFECT_COMMAND(cScreenStrengthCommand, cScreenCommand, 0xe90bac); // 0xbf7b90: strength
EFFECT_COMMAND(cScreenLengthCommand, cScreenCommand, 0xe90b80);   // 0xbf7ac0: length -delay -loop -sustain
EFFECT_COMMAND(cScreenColorCommand, cScreenCommand, 0xe90bd8);    // 0xbf7580: color, colour, color255, colour255
EFFECT_COMMAND(cScreenTextureCommand, cScreenCommand, 0xe90c04);  // 0xbf7bb0: texture

EFFECT_COMMAND(cGroupScreenCommand, cTSEffectsGroupCommand, 0xe90c68); // 0xbf7550: screenEffect name

// ==== model =================================================================================================================

// `model name [: base]` (vtable 0xe90294)
class cModelEffectCommand : public cTSEffectsBlockCommandT<cTSModelComponentDescription> {
public:
    static constexpr uint32_t kVTable = 0xe90294;
    cModelEffectCommand() : cTSEffectsBlockCommandT("model") {}
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xbf2e40
    void Execute(nGZCommandParser::cIArguments *args) override;                    // 4, 0xbf2ba0
    void EndBlock() override;                                                      // 9, 0xbf2d60
    // 12: the destructor (0xbf28d0)
};
static_assert(sizeof(cModelEffectCommand) == 0x94);

using cModelCommand = cTSEffectsCommandT<cTSModelDescription>;
EFFECT_COMMAND(cModelNameCommand, cModelCommand, 0xe90268); // 0xbf2d00: name

// 0xbf2a00: `modelEffect name`, or `modelEffect -name -size -color -alpha`, which makes a description without a name.
EFFECT_COMMAND(cGroupModelCommand, cTSEffectsGroupCommand, 0xe902cc);

// ==== sequence ==============================================================================================================

// `sequence name [: base] -loop -noOverlap -hardStop -hardStart -noStop -overlap` (vtable 0xe903f8)
class cSequenceEffectCommand : public cTSEffectsBlockCommandT<cTSSequenceComponentDescription> {
public:
    static constexpr uint32_t kVTable = 0xe903f8;
    cSequenceEffectCommand() : cTSEffectsBlockCommandT("sequence") {}
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xbf4130
    void Execute(nGZCommandParser::cIArguments *args) override;                    // 4, 0xbf3b80
    void EndBlock() override;                                                      // 9, 0xbf3ff0
    // 12: the destructor (0xbf3a80)
};
static_assert(sizeof(cSequenceEffectCommand) == 0x74);

// Each adds an entry to the sequence: an effect, or none, and how long to stay at it (an entry's mPosition: the shortest and
// the longest time, in that order).
using cSequenceCommand = cTSEffectsCommandT<cTSSequenceDescription>;
EFFECT_COMMAND(cSequencePlayCommand, cSequenceCommand, 0xe903a0); // 0xbf3d70: play effect [shortest [longest]]
EFFECT_COMMAND(cSequenceWaitCommand, cSequenceCommand, 0xe903cc); // 0xbf3ec0: wait shortest [longest]

EFFECT_COMMAND(cGroupSequenceCommand, cTSEffectsGroupCommand, 0xe9044c); // 0xbf3b50: sequenceEffect name

// ==== light =================================================================================================================

// `light name [: base]` (vtable 0xe90db8). There are no commands inside it.
class cLightEffectCommand : public cTSEffectsBlockCommandT<cTSLightComponentDescription> {
public:
    static constexpr uint32_t kVTable = 0xe90db8;
    cLightEffectCommand() : cTSEffectsBlockCommandT("light") {}
    void Execute(nGZCommandParser::cIArguments *args) override; // 4, 0xbf8fe0
    void EndBlock() override;                                   // 9, 0xbf9160
    // 3 and 12: the base's SetContext (0xbf9210) and the destructor (0xbf8e50)
};
static_assert(sizeof(cLightEffectCommand) == 0x9c);

// 0xbf8f10: `lightEffect name`, or `lightEffect` alone, which makes a description of defaults without a name.
EFFECT_COMMAND(cGroupLightCommand, cTSEffectsGroupCommand, 0xe90df0);

// ==== decal =================================================================================================================

// `decal name [: base]` (vtable 0xe8fa8c)
class cDecalEffectCommand : public cTSEffectsBlockCommandT<cTSDecalComponentDescription> {
public:
    static constexpr uint32_t kVTable = 0xe8fa8c;
    cDecalEffectCommand() : cTSEffectsBlockCommandT("decal") {}
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xbec320
    void Execute(nGZCommandParser::cIArguments *args) override;                    // 4, 0xbebdb0
    // 9 and 12: the base's EndBlock (0xbec260) and the destructor (0xbeb8d0)
};
static_assert(sizeof(cDecalEffectCommand) == 0xec);

using cDecalCommand = cTSEffectsCommandT<cTSDecalDescription>;
EFFECT_COMMAND(cDecalColorCommand, cDecalCommand, 0xe8f934);  // 0xbebb60: color, colour, color255, colour255
EFFECT_COMMAND(cDecalAlphaCommand, cDecalCommand, 0xe8f964);  // 0xbeb990: alpha, alpha255 -vary
EFFECT_COMMAND(cDecalSizeCommand, cDecalCommand, 0xe8f990);   // 0xbec050: size -vary -terrainScale
EFFECT_COMMAND(cDecalAspectCommand, cDecalCommand, 0xe8f9cc); // 0xbebb40: aspect
EFFECT_COMMAND(cDecalRotateCommand, cDecalCommand, 0xe8f9f8); // 0xbebff0: rotate -vary
EFFECT_COMMAND(cDecalLifeCommand, cDecalCommand, 0xe8fa24);   // 0xbebf30: life [seconds] -static -loop -single -sustain
// 0xbec0d0: texture [name] -draw -light -water -ring -repeat -offset; no name when the block's base has given one
EFFECT_COMMAND(cDecalTextureCommand, cDecalCommand, 0xe8fa58);

EFFECT_COMMAND(cGroupDecalCommand, cTSEffectsGroupCommand, 0xe8fac4); // 0xbec210: decalEffect name

#undef EFFECT_COMMAND
