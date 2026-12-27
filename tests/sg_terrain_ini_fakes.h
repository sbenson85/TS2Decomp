#pragma once
// sg_terrain_ini_fakes: the terrain ini world of nTSSG::cTerrain's parameter readers (src/sg/TerrainIniFiles.h), shared by
// tests/sg_terrain_water.cpp (ReadWaterRenderParameters 0x3b7c40, lane 261112n) and tests/sg_terrain_cliff.cpp
// (ReadCliffTunables 0x3b4380, lane 261112o). Moved out of sg_terrain_water.cpp by lane 261112o, unchanged.
//
// Stand-ins for both sides (shape::StandIn): the app option's directory list (appinit::GetAppOptionList 0x1d0c60 fills the
// list through the game's allocator service with gW.count paths), each path's existence (cRZFile::PathExists 0x1c1242,
// bit n of gW.exists for call n) and each key's answer (cRZIniFile::GetString 0x9c679f: gW.found[n] for call n, its al
// the found bit; when found the value string is set to gW.values[n]). Each logs its arguments (texts hashed).
// fakes: the terrain ini path list (app option 0x0c4f28ba), cRZFile::PathExists, cRZIniFile::GetString
#include "difftest.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "gz/cGZAny.h"
#include "rz/GameAllocator.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <list>

namespace terrainini_test {

using namespace svcfx;

enum : uint32_t { evPaths = 0x5500, evExists, evGet };

// The game's operator new / delete (0x824632 / 0x824624), patched to ours so blocks either side frees are alike.
inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }
inline void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

inline uint32_t Hash(const char *s)
{
    if (!s) return 0;
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}
inline const char *TextOfString(const void *s) { return reinterpret_cast<const cRZString *>(s)->ToChar(); }

// ---- the world for a seed ----
constexpr unsigned kCalls = 64; // GetString answers, by call number
struct World {
    const char *paths[6];
    uint32_t count, exists;
    uint32_t found[kCalls];
    const char *values[kCalls];
};
inline World gW;
inline uint32_t gExistsCall, gGetCall;

using PathList = std::list<GZString, GZServiceAllocator<GZString>>;
inline uint32_t __cdecl StandPaths(uint32_t option, uint32_t list, uint32_t c, uint32_t d, uint32_t e)
{
    auto *const paths = reinterpret_cast<PathList *>(uintptr_t(list));
    Ev(evPaths), Ev(option), Ev(c), Ev(d), Ev(e), Ev(uint32_t(paths->size())), Ev(paths->empty());
    for (uint32_t i = 0; i < gW.count; ++i) paths->push_back(GZString(gW.paths[i]));
    return 1;
}
inline bool __cdecl StandExists(const cIGZString &path)
{
    const bool yes = (gW.exists >> (gExistsCall++ & 31) & 1) != 0;
    Ev(evExists), Ev(Hash(TextOfString(&path))), Ev(yes);
    return yes;
}
inline uint32_t __fastcall StandGet(cRZIniFile *self, void *, const cIGZString *section, const cIGZString *key,
                                    cIGZString *out)
{
    const uint32_t n = gGetCall++ % kCalls;
    const uint32_t answer = gW.found[n];
    Ev(evGet), Ev(Hash(self->mPath.ToChar())), Ev(Hash(TextOfString(section))), Ev(Hash(TextOfString(key))),
        Ev(Hash(TextOfString(out))), Ev(self->mLoaded), Ev(answer);
    if (answer & 0xff) reinterpret_cast<cRZString *>(out)->mString = gW.values[n];
    return answer;
}

const char *const kPaths[] = {"C:\\Terrain\\", "", "x", "D:\\a much longer directory name past fifteen\\",
                              "E:\\Res\\Config\\"};

} // namespace terrainini_test
