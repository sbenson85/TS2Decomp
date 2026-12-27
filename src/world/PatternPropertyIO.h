#pragma once
#include "gz/cGZAny.h"
#include "world/PropertySetKeyIO.h"

#include <cstdint>
#include <string>

// The values a pattern entry (cTSPatternBase and the classes derived from it) keeps in its property set: texts,
// numbers and a few floats.

// Null empties the text.
inline void AssignText(std::string &target, const char *text)
{
    if (text) target = text;
    else target.clear();
}

inline void WriteText(cIGZPropertySetString *set, const char *name, const char *text)
{
    gz::AnyString value(text);
    WriteProperty(set, name, value);
}

inline void WriteNumber(cIGZPropertySetString *set, const char *name, uint32_t number)
{
    gz::AnyUint32 value(number);
    WriteProperty(set, name, value);
}

inline void WriteFloat(cIGZPropertySetString *set, const char *name, float number)
{
    gz::AnyFloat32 value(number);
    WriteProperty(set, name, value);
}

// The number under `name`, or `fallback` when the set has none.
inline uint32_t ReadNumberOr(cIGZPropertySetString *set, const char *name, uint32_t fallback)
{
    gz::AnyUint32 value(0);
    return ReadProperty(set, name, value) ? value.mValue : fallback;
}
