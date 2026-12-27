#pragma once
// The switches that commands of both particle blocks take (gz/ParticleCommands.cpp, gz/MetaParticleCommands.cpp). The two
// descriptions number their flags differently, so the flags to set are arguments.
#include "gz/cArguments.h"
#include "gz/cIBaseParser.h"
#include "ts/cTSParticlesDescription.h"

#include <cstdint>

struct cParticlesState;

// The box particles start in, around the origin.
struct ParticleSourceBox {
    fxdesc::Vector3 mMin{0.0f, 0.0f, 0.0f};
    fxdesc::Vector3 mMax{0.0f, 0.0f, 0.0f};
    void Grow(const fxdesc::Vector3 &halfSize);
    void Move(const fxdesc::Vector3 &offset);
};

// source -point, -square, -quad, -cube, -box, -circle, -sphere, -ellipse, -ellipsoid, -ring or -torus: the box, `roundFlag` for
// the round ones, and the description's ring width; false when none of them is given.
bool TakeSourceShape(nGZCommandParser::cIBaseParser *parser, nGZCommandParser::cIArguments *args, cTSBaseParticlesDescription &d,
                     uint64_t &flags, uint64_t roundFlag, ParticleSourceBox &box);
// source -belowHeight, -aboveHeight, -heightRange
void TakeHeightRange(nGZCommandParser::cIBaseParser *parser, nGZCommandParser::cIArguments *args, cTSBaseParticlesDescription &d,
                     uint64_t &flags, uint64_t heightFlag);

// force -gravity: down.
void TakeGravity(nGZCommandParser::cIBaseParser *parser, nGZCommandParser::cIArguments *args, cTSBaseParticlesDescription &d);
// force -bomb strength [centre], with at most `most` words
void TakeBomb(nGZCommandParser::cIBaseParser *parser, nGZCommandParser::cIArguments *args, uint32_t most, cTSBaseParticlesDescription &d);
// force -terrainRepel: two to five of the values terrainRepel has.
void TakeTerrainRepel(nGZCommandParser::cIBaseParser *parser, nGZCommandParser::cIArguments *args, cTSBaseParticlesDescription &d,
                      uint64_t &flags, uint64_t repelFlag);

// warp -wiggle, -wiggleDir: a warp each.
void TakeWiggles(nGZCommandParser::cIBaseParser *parser, nGZCommandParser::cIArguments *args, cTSBaseParticlesDescription &d);
// warp -bloomAlpha, -bloomSize: a value from 0 to 1 as a byte.
uint8_t BloomByte(float value);

// terrainCollide's flags in a description.
struct TerrainCollideFlags {
    uint64_t mPinToTerrain, mSticky, mKillOutsideTerrain, mLimitHeight;
};
// terrainCollide -bounce, -pinToTerrain, -sticky, -killOutsideTerrain, -death, -deathByWater, -limitHeight
void TakeTerrainCollision(nGZCommandParser::cIBaseParser *parser, nGZCommandParser::cIArguments *args, cTSBaseParticlesDescription &d,
                          uint64_t &flags, const TerrainCollideFlags &bits);
// `collide name ...`: a collider added, after -reset the only one.
void AddNamedCollider(nGZCommandParser::cIBaseParser *parser, nGZCommandParser::cIArguments *args, const char *name,
                      cTSBaseParticlesDescription &d);

// rate, inject and maintain -loop, -single, -sustain, -sizeScale, -areaScale, -volumeScale, -delay, -trigger; of `particles` also
// -speedScale and -cycleKill.
void __cdecl TakeRateSwitches(nGZCommandParser::cIArguments *args, nGZCommandParser::cIBaseParser *parser, cParticlesState &block); // 0xbe7020
// (`metaParticles`: rate and inject only)
void __cdecl TakeMetaRateSwitches(nGZCommandParser::cIArguments *args, cTSMetaParticlesDescription &d,
                                  nGZCommandParser::cIBaseParser *parser); // 0xbf0ef0
