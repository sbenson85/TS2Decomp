#pragma once
// Two more of the material commands' throw helpers (lane 261127h): twins of nGZCommandParser::ThrowIfNull and of
// ThrowIfNullMaterial (gz/MaterialCommands.h), each with its own 2 KB message buffer in the game's data. The texture
// filter hint commands use the first, the shader program constant binding the second.
#include "game/owned.h"

#include <cstdint>

class cIGZUnknown;

TS2_OWNED_STATIC(char, 10f7bc8)[0x800]; // ThrowIfNullTexture's message buffer
TS2_OWNED_STATIC(char, 10f83c8)[0x800]; // ThrowIfNullReleasing's

namespace nGZSceneGraph {

// 0xace6b0 (__cdecl, varargs): throws the formatted cError when `p` is null (the whole word is tested); its buffer is
// 0x10f7bc8.
void __cdecl ThrowIfNullTexture(const void *p, const char *fmt, ...);

// 0xace750 (__cdecl, varargs): the same for a counted reference passed by value (the game's cRZAutoRefCount): when
// `p` is not null the reference is dropped (its Release, slot 2) and nothing else happens; when null the formatted
// cError is thrown. Its buffer is 0x10f83c8.
void __cdecl ThrowIfNullReleasing(cIGZUnknown *p, const char *fmt, ...);

} // namespace nGZSceneGraph
