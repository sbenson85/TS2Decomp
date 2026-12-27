#pragma once
// What the particle blocks' commands (gz/ParticleCommands.h) and the particle descriptions' own parsing
// (ts/cTSParticlesArguments.cpp) share: the values in a command's words and switches.
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "gz/cIBaseParser.h"
#include "ts/cTSCompDescription.h" // fxdesc::Vector3

#include <cmath>
#include <cstdint>
#include <vector>

namespace fxdesc {
inline Vector3 operator+(const Vector3 &a, const Vector3 &b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vector3 operator-(const Vector3 &a, const Vector3 &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vector3 operator*(const Vector3 &a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline Vector3 operator/(const Vector3 &a, float s) { return {a.x / s, a.y / s, a.z / s}; }
inline float LengthSquared(const Vector3 &v) { return v.x * v.x + v.y * v.y + v.z * v.z; }
inline float Length(const Vector3 &v) { return static_cast<float>(std::sqrt(static_cast<double>(LengthSquared(v)))); }
} // namespace fxdesc

namespace fxargs {

using Parser = nGZCommandParser::cIBaseParser;
using Arguments = nGZCommandParser::cIArguments;

constexpr uint32_t kAnyCount = 0x7fffffff; // no upper limit on a switch's or a command's words

inline fxdesc::Vector3 EvalVector(Parser *parser, const char *text)
{
    float value[3];
    const float *const result = parser->EvalVector3(value, text, 1);
    return {result[0], result[1], result[2]};
}

// A number from 0 to 1.
inline float EvalFraction(Parser *parser, const char *text) { return nGZCommandParser::EvalFloatInRange(parser, text, 0.0f, 1.0f); }

// The numbers of the words from `first` on.
inline std::vector<float> EvalFloats(Parser *parser, const char *const *words, uint32_t count, uint32_t first = 0)
{
    std::vector<float> values;
    for (int32_t i = static_cast<int32_t>(first); i < static_cast<int32_t>(count); ++i) values.push_back(parser->EvalFloat(words[i]));
    return values;
}

// `middle [spread]`: the range from middle - spread to middle + spread.
inline fxdesc::Vector2 EvalSpread(Parser *parser, const char *const *words, uint32_t count)
{
    const float middle = parser->EvalFloat(words[0]);
    const float spread = static_cast<int32_t>(count) > 1 ? parser->EvalFloat(words[1]) : 0.0f;
    return {middle - spread, spread + middle};
}

// A switch's value into `value`, which stays as it is without the switch; whether it was given.
inline bool TakeFloat(Parser *parser, Arguments *args, const char *name, float &value)
{
    const char *const *const words = args->TakeSwitchArgumentsExactly(name, 1);
    if (words) value = parser->EvalFloat(words[0]);
    return words != nullptr;
}
inline bool TakeFraction(Parser *parser, Arguments *args, const char *name, float &value)
{
    const char *const *const words = args->TakeSwitchArgumentsExactly(name, 1);
    if (words) value = EvalFraction(parser, words[0]);
    return words != nullptr;
}
inline bool TakeVector(Parser *parser, Arguments *args, const char *name, fxdesc::Vector3 &value)
{
    const char *const *const words = args->TakeSwitchArgumentsExactly(name, 1);
    if (words) value = EvalVector(parser, words[0]);
    return words != nullptr;
}
// -name middle [spread]
inline void TakeSpread(Parser *parser, Arguments *args, const char *name, uint32_t most, fxdesc::Vector2 &value)
{
    uint32_t count;
    if (const char *const *words = args->TakeSwitchArguments(name, &count, 1, most)) value = EvalSpread(parser, words, count);
}
// -name lowest [highest]
inline void TakePair(Parser *parser, Arguments *args, const char *name, uint32_t least, uint32_t most, fxdesc::Vector2 &value)
{
    uint32_t count;
    if (const char *const *words = args->TakeSwitchArguments(name, &count, least, most)) {
        float pair[2];
        nGZCommandParser::EvalFloatPair(pair, parser, words, static_cast<int32_t>(count));
        value = {pair[0], pair[1]};
    }
}

} // namespace fxargs
