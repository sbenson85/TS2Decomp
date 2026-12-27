#pragma once
// How the game's Lua reads a number from text: in C, since the Lua library itself calls it (gz/lua50/ts2_luauser.h).
#ifdef __cplusplus
extern "C" {
#endif

// 0xc93250: strtod's contract for decimal numbers only (no hexadecimal, infinity or NaN, and always a '.'). Each digit after the
// point adds its value times a power of ten made by repeated multiplication, so a fraction can differ from strtod's in the last bits:
// script constants have exactly these values.
double __cdecl GZLua5_StringToNumber(const char *text, char **end);

#ifdef __cplusplus
}
#endif
