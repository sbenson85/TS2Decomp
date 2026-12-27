#pragma once
// The effects parser's particle blocks, `particles` and `metaParticles` (particles of particle effects), the commands and the
// `path` block inside them, and the group commands that name one of them inside an effect (`particleEffect`,
// `metaParticleEffect`). RVAs are 1.18.0.187.
//
// Real classes on gzcmd's command bases, as the other effect blocks' (gz/EffectCommands.h). In the game they are in two
// anonymous namespaces, one translation unit each (`.?AUcParticleEffectCommand@?A0x7c74d268@@`,
// `.?AUcMetaParticleEffectCommand@?A0x2a4d774e@@`); here they are in the global namespace. Everything is made by the
// registration functions below, for our effects parser, so none of their objects carries the game's tables.
//
// A block fills a description (ts/cTSParticlesDescription.h) and puts a copy of it in the parser's effect collection under
// the block's name when it ends. The commands both blocks have mostly run the description's own parsing
// (ts/cTSParticlesArguments.cpp).
#include "gz/EffectCommands.h"
#include "ts/cTSParticlePathBuilder.h"
#include "ts/cTSParticlesDescription.h"

#include <cstddef>
#include <cstdint>
#include <string>

// The registration functions (cdecl): a block to the effects parser (0xbcf820 calls them), and an effect's group block its
// command.
void __cdecl RegisterParticleEffectBlock(nGZCommandParser::cIBaseParser *parser);      // 0xbe7c30
void __cdecl RegisterMetaParticleEffectBlock(nGZCommandParser::cIBaseParser *parser);  // 0xbf1b00
void __cdecl RegisterParticleGroupCommand(nGZCommandParser::cIBlockCommand *block);     // 0xbe7ce0
void __cdecl RegisterMetaParticleGroupCommand(nGZCommandParser::cIBlockCommand *block); // 0xbf1bb0

// ==== the blocks ============================================================================================================

// What a `particles` block's commands work on.
struct cParticlesState {
    using Component = cTSParticlesComponentDescription;

    uint32_t mId = 0xeba93c76;            // +0 nothing reads it
    cTSParticlesDescription mDescription; // +8
    std::string mName;                    // +0x290 the description's name
};
static_assert(sizeof(cParticlesState) == 0x2a8);

// What a `metaParticles` block's commands work on. The block's Execute sets the numbers.
struct cMetaParticlesState {
    using Component = cTSMetaParticlesComponentDescription;

    uint32_t mId = 0xec0d41f4;                // +0 nothing reads it
    cTSMetaParticlesDescription mDescription; // +8
    float mTime;                              // +0x1f0 the time of force -tractor's last point
    float mTimeScale;                         // +0x1f4 force -tractorTimeScale
    uint32_t mWalkIndex;                      // +0x1f8 how many randomWalk commands so far
    uint32_t mUnidentified1fc;                // +0x1fc nothing reads or writes it
    std::string mName;                        // +0x200 the description's name
};
static_assert(offsetof(cMetaParticlesState, mName) == 0x200 && sizeof(cMetaParticlesState) == 0x218);

// cTSEffectsBlockCommandT<State>: a block that fills a State's description.
template <class State> class cTSParticlesBlockCommandT : public gzcmd::cBlockCommandT {
public:
    explicit cTSParticlesBlockCommandT(const char *commandName) : mCommandName(commandName) {}

    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3: the commands' state: this block's
    const char *GetName() override { return mCommandName; }                        // 5: folded 0x1674d0
    bool ChecksSwitches() override { return true; }                                // 7: folded 0x144910
    void EndBlock() override;                                                      // 9: a copy to the effect collection

    const char *mCommandName; // +0x44
    State mBlock;             // +0x48

protected:
    cTSEffectsParser *Parser() const;
    // `name [: base]`: the name kept, and the description's defaults, or the values of the one named `base`.
    void Begin(nGZCommandParser::cIArguments *args);
};

// `particles name [: base]` (vtable 0xe8f6c0)
class cParticleEffectCommand : public cTSParticlesBlockCommandT<cParticlesState> {
public:
    static constexpr uint32_t kVTable = 0xe8f6c0;
    cParticleEffectCommand() : cTSParticlesBlockCommandT("particles") {}
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xbe5b00
    void Execute(nGZCommandParser::cIArguments *args) override;                    // 4, 0xbe2f30
    // 9 and 12: the base's EndBlock (0xbe59b0) and the destructor (0xbe2b50)
};
static_assert(sizeof(cParticleEffectCommand) == 0x2f0);

// `metaParticles name [: base]` (vtable 0xe900c8)
class cMetaParticleEffectCommand : public cTSParticlesBlockCommandT<cMetaParticlesState> {
public:
    static constexpr uint32_t kVTable = 0xe900c8;
    cMetaParticleEffectCommand() : cTSParticlesBlockCommandT("metaParticles") {}
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xbefd10
    void Execute(nGZCommandParser::cIArguments *args) override;                    // 4, 0xbed9e0
    // 9 and 12: the base's EndBlock (0xbefbc0) and the destructor (0xbed360)
};
static_assert(sizeof(cMetaParticleEffectCommand) == 0x260);

// ==== path ==================================================================================================================

// What a `path` block's commands work on.
struct cPathState {
    explicit cPathState(uint32_t id) : mId(id) {}

    uint32_t mId; // +0 nothing reads it
    cTSParticlePathBuilder mPath;
};

// cTSEffectsBlockCommandT<cPathState>: the `path` block inside a particle block with the state `BlockState`; its end stores
// the path in the block's description.
template <class BlockState> class cPathBlockCommandT : public gzcmd::cBlockCommand {
public:
    explicit cPathBlockCommandT(uint32_t id) : mPathState(id) {}

    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3
    const char *GetName() override { return mCommandName; }                        // 5: folded 0x1674d0
    bool ChecksSwitches() override { return true; }                                // 7: folded 0x144910

    BlockState *mBlock = nullptr;      // +0x40
    const char *mCommandName = "path"; // +0x44
    cPathState mPathState;             // +0x48

protected:
    void StorePath(); // the path ended, and its points stored in the description
};

// `path -tractor -noSnap -preExtend -postExtend` in `particles` (vtable 0xe8f660)
class cParticlePathCommand : public cPathBlockCommandT<cParticlesState> {
public:
    static constexpr uint32_t kVTable = 0xe8f660;
    cParticlePathCommand() : cPathBlockCommandT(0xd01ae32a) {}
    void Execute(nGZCommandParser::cIArguments *args) override; // 4, 0xbe3be0
    void EndBlock() override;                                   // 9, 0xbe5a90
    // 3 and 12: the base's SetContext (0xbe6a30) and the destructor (0xbe2b80)

    bool mPreExtend;  // +0x80 Execute sets both
    bool mPostExtend; // +0x81
};
static_assert(sizeof(cParticlePathCommand) == 0x84);

// `path -tractor` in `metaParticles` (vtable 0xe8fe70)
class cMetaParticlePathCommand : public cPathBlockCommandT<cMetaParticlesState> {
public:
    static constexpr uint32_t kVTable = 0xe8fe70;
    cMetaParticlePathCommand() : cPathBlockCommandT(0xad5c3612) {}
    void Execute(nGZCommandParser::cIArguments *args) override; // 4, 0xbee8a0
    void EndBlock() override;                                   // 9, 0xbefca0
    // 3 and 12: the base's SetContext (0xbf0900) and the destructor (0xbe2b80, folded with the particles path's)

    bool mTractor; // +0x80 Execute sets it
};
static_assert(sizeof(cMetaParticlePathCommand) == 0x84);

// ==== the commands ==========================================================================================================

// A command inside a particle block: it sets values of the block's description.
template <class State> class cTSParticlesCommandT : public cTSEffectsCommandT<State> {
public:
    using cTSEffectsCommandT<State>::cTSEffectsCommandT;

protected:
    State &Block() const { return *cTSEffectsCommandT<State>::mDescription; }
    auto &Description() const { return Block().mDescription; }
};

// A command: its class, the game's vtable and the game's slot 4.
#define PARTICLE_COMMAND(cls, base, vtable)                                                                            \
    class cls : public base {                                                                                          \
    public:                                                                                                            \
        static constexpr uint32_t kVTable = vtable;                                                                    \
        using base::base;                                                                                              \
        void Execute(nGZCommandParser::cIArguments *args) override;                                                    \
    }
// The other slots are the bases': SetContext (folded 0x369510, a group command's 0x24c810), the destructor (folded 0xbcd710).

// The path's commands: each gives one position, velocity, speed or time. The game compiled them once for each of the two
// blocks; those of metaParticles have the vtables 0xe8fd68, 0xe8fd94, 0xe8fdc0, 0xe8fdec, 0xe8fe18 and 0xe8fe44, with the same
// slots.
using cPathCommand = cTSEffectsCommandT<cPathState>;
PARTICLE_COMMAND(cPathPointCommand, cPathCommand, 0xe8f558);      // 0xbe57b0: p, position
PARTICLE_COMMAND(cPathDeltaPointCommand, cPathCommand, 0xe8f584); // 0xbe5730: dp, deltaPosition
PARTICLE_COMMAND(cPathVelocityCommand, cPathCommand, 0xe8f5b0);   // 0xbe5870: v, velocity
PARTICLE_COMMAND(cPathSpeedCommand, cPathCommand, 0xe8f5dc);      // 0xbe57f0: s, speed
PARTICLE_COMMAND(cPathTimeCommand, cPathCommand, 0xe8f608);       // 0xbe5830: t, time
PARTICLE_COMMAND(cPathDeltaTimeCommand, cPathCommand, 0xe8f634);  // 0xbe5770: dt, deltaTime

using cParticleCommand = cTSParticlesCommandT<cParticlesState>;
PARTICLE_COMMAND(cParticleColorCommand, cParticleCommand, 0xe8ed78);          // 0xbe2ed0: color, colour, color255, colour255
PARTICLE_COMMAND(cParticleAlphaCommand, cParticleCommand, 0xe8eda4);          // 0xbe2c70: alpha, alpha255
PARTICLE_COMMAND(cParticleSizeCommand, cParticleCommand, 0xe8edd0);           // 0xbe43c0: size
PARTICLE_COMMAND(cParticleAspectCommand, cParticleCommand, 0xe8edfc);         // 0xbe2c90: aspect
PARTICLE_COMMAND(cParticleRotateCommand, cParticleCommand, 0xe8ee28);         // 0xbe4000: rotate
PARTICLE_COMMAND(cParticleSourceCommand, cParticleCommand, 0xe8eed8);         // 0xbe43e0: source
PARTICLE_COMMAND(cParticleEmitCommand, cParticleCommand, 0xe8efb4);           // 0xbe30c0: emit
PARTICLE_COMMAND(cParticleForceCommand, cParticleCommand, 0xe8f000);          // 0xbe31a0: force
PARTICLE_COMMAND(cParticleAttractorCommand, cParticleCommand, 0xe8f0e0);      // 0xbe2cc0: attractor
PARTICLE_COMMAND(cParticleWarpCommand, cParticleCommand, 0xe8f10c);           // 0xbe5050: warp
PARTICLE_COMMAND(cParticleRandomWalkCommand, cParticleCommand, 0xe8f170);     // 0xbe3dd0: randomWalk
PARTICLE_COMMAND(cParticleStretchCommand, cParticleCommand, 0xe8f19c);        // 0xbe4b40: stretch
PARTICLE_COMMAND(cParticleLifeCommand, cParticleCommand, 0xe8f1c8);           // 0xbe3ab0: life
PARTICLE_COMMAND(cParticleRateCommand, cParticleCommand, 0xe8f1f4);           // 0xbe3fc0: rate
PARTICLE_COMMAND(cParticleInjectCommand, cParticleCommand, 0xe8f220);         // 0xbe3a60: inject
PARTICLE_COMMAND(cParticleMaintainCommand, cParticleCommand, 0xe8f24c);       // 0xbe3ad0: maintain
PARTICLE_COMMAND(cParticleMaterialCommand, cParticleCommand, 0xe8f278);       // 0xbe3b20: material, billboardMaterial
PARTICLE_COMMAND(cParticleTextureCommand, cParticleCommand, 0xe8f2c4);        // 0xbe4d70: texture
PARTICLE_COMMAND(cParticleShapeCommand, cParticleCommand, 0xe8f374);          // 0xbe4300: shape
PARTICLE_COMMAND(cParticleFramesCommand, cParticleCommand, 0xe8f3cc);         // 0xbe39c0: frames
PARTICLE_COMMAND(cParticleAlignmentCommand, cParticleCommand, 0xe8f408);      // 0xbe2c40: align
PARTICLE_COMMAND(cParticleCollideCommand, cParticleCommand, 0xe8f434);        // 0xbe2da0: collide
PARTICLE_COMMAND(cParticleTerrainCollideCommand, cParticleCommand, 0xe8f460); // 0xbe4b80: terrainCollide
PARTICLE_COMMAND(cParticleTerrainRepelCommand, cParticleCommand, 0xe8f4d4);   // 0xbe4d30: terrainRepel
PARTICLE_COMMAND(cParticlePlaneCollisionCommand, cParticleCommand, 0xe8f500); // 0xbe3ca0: collider-plane
PARTICLE_COMMAND(cParticleDeathEffectCommand, cParticleCommand, 0xe8f52c);    // 0xbe2ef0: deathEffect

using cMetaParticleCommand = cTSParticlesCommandT<cMetaParticlesState>;
PARTICLE_COMMAND(cMetaParticleColorCommand, cMetaParticleCommand, 0xe8fb70);     // 0xbe2ed0: color, colour, color255, colour255
PARTICLE_COMMAND(cMetaParticleAlphaCommand, cMetaParticleCommand, 0xe8fb9c);     // 0xbe2c70: alpha, alpha255
PARTICLE_COMMAND(cMetaParticleSizeCommand, cMetaParticleCommand, 0xe8fbc8);      // 0xbe43c0: size
PARTICLE_COMMAND(cMetaParticleAspectCommand, cMetaParticleCommand, 0xe8fbf4);    // 0xbed5c0: aspect
PARTICLE_COMMAND(cMetaParticleRotateCommand, cMetaParticleCommand, 0xe8fc20);    // 0xbeec20: rotate
PARTICLE_COMMAND(cMetaParticleSourceCommand, cMetaParticleCommand, 0xe8fc4c);    // 0xbeecc0: source
PARTICLE_COMMAND(cMetaParticleEmitCommand, cMetaParticleCommand, 0xe8fcb0);      // 0xbedd30: emit
PARTICLE_COMMAND(cMetaParticleForceCommand, cMetaParticleCommand, 0xe8fcdc);     // 0xbedd80: force
PARTICLE_COMMAND(cMetaParticleAttractorCommand, cMetaParticleCommand, 0xe8fd3c); // 0xbed5e0: attractor
PARTICLE_COMMAND(cMetaParticleWarpCommand, cMetaParticleCommand, 0xe8fea8);      // 0xbef7d0: warp
PARTICLE_COMMAND(cMetaParticleRandomWalkCommand, cMetaParticleCommand, 0xe8fed4); // 0xbee8e0: randomWalk
PARTICLE_COMMAND(cMetaParticleLifeCommand, cMetaParticleCommand, 0xe8ff20);      // 0xbe3ab0: life
PARTICLE_COMMAND(cMetaParticleRateCommand, cMetaParticleCommand, 0xe8ff4c);      // 0xbeebe0: rate
PARTICLE_COMMAND(cMetaParticleInjectCommand, cMetaParticleCommand, 0xe8ff78);    // 0xbee7a0: inject
PARTICLE_COMMAND(cMetaParticleMaintainCommand, cMetaParticleCommand, 0xe8ffa4);  // 0xbee800: maintain
PARTICLE_COMMAND(cMetaParticleAlignmentCommand, cMetaParticleCommand, 0xe8ffd0); // 0xbed480: align
PARTICLE_COMMAND(cMetaParticleCollisionCommand, cMetaParticleCommand, 0xe90018); // 0xbed6c0: collide
PARTICLE_COMMAND(cMetaParticleTerrainCollideCommand, cMetaParticleCommand, 0xe90044); // 0xbef5f0: terrainCollide
PARTICLE_COMMAND(cMetaParticleTerrainRepelCommand, cMetaParticleCommand, 0xe90070); // 0xbef7a0: terrainRepel
PARTICLE_COMMAND(cMetaParticleEffectBaseCommand, cMetaParticleCommand, 0xe9009c); // 0xbed9a0: effect

PARTICLE_COMMAND(cGroupParticlesCommand, cTSEffectsGroupCommand, 0xe8f73c);     // 0xbe2c10: particleEffect name
PARTICLE_COMMAND(cGroupMetaParticlesCommand, cTSEffectsGroupCommand, 0xe90100); // 0xbed450: metaParticleEffect name

#undef PARTICLE_COMMAND
