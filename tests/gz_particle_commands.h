#pragma once
// What the effect command tests' world (tests/gz_effect_commands_fx.h) adds to the material tests' world
// (tests/gz_material_commands.h): its state block serves as the effects parser or as a block's description. Also the fill for
// one of the parser's name tables, which the particle command tests use.
#include "gz_material_commands.h"

#include "gz/ParticleCommands.h"
#include "ts/cTSEffectCurve.h"
#include "ts/cTSEffectsParser.h"
#include "ts/cTSParticlesDescription.h"

#include <cmath>

namespace ptest {

using namespace mattest;
namespace cp = nGZCommandParser;

// A call to a stand-in of a game function: object id 50 + which, `self` unused.
inline void Log(int which, uint32_t a0 = 0, uint32_t a1 = 0, uint32_t a2 = 0, uint32_t a3 = 0)
{
    gLog.push_back({50 + which, 0, 0, {a0, a1, a2, a3}});
}
inline uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

// Where a pointer the commands pass points: the world's blocks are fixed between the sides; stack and heap blocks are
// not (they are logged as markers or offsets).
inline uint8_t *gStateBase = nullptr;  // the particles state (or the effects parser) of the case
inline uint8_t *gObjectBase = nullptr; // the command object of the case
inline uint32_t Where(const void *p)
{
    const uint8_t *b = static_cast<const uint8_t *>(p);
    if (gStateBase && b >= gStateBase && b < gStateBase + kStateSize) return 0x57A70000u + static_cast<uint32_t>(b - gStateBase);
    if (gObjectBase && b >= gObjectBase && b < gObjectBase + 0x300) return 0x0B1E0000u + static_cast<uint32_t>(b - gObjectBase);
    if (OnStack(p)) return 0x57AC0000u;
    return p ? 0x4EA90000u : 0; // elsewhere (a heap block)
}

// The parser's ranged float (cdecl: face, text, least, most): answers from gRanged in turn.
inline float gRanged[4] = {};
inline int gRangedNext = 0;
inline float __cdecl RangedFloat(void *face, const char *text, float least, float most)
{
    Log(15, reinterpret_cast<uint32_t>(face), reinterpret_cast<uint32_t>(text), Bits(least), Bits(most));
    return gRanged[gRangedNext++ % 4];
}

// The rotate curve's parse (cdecl: curve, args, face, least).
inline void __cdecl RotateCurve(void *curve, void *args, void *face, uint32_t least)
{
    Log(44, Where(curve), reinterpret_cast<uint32_t>(args), reinterpret_cast<uint32_t>(face), least);
}

// ---- the description manager (the effects parser's +0x1b0) and a found description ------------------------------------
inline uint32_t gFindResult = 0;
inline void *gFound = nullptr; // what slot 8 writes to its out-parameter
inline uint32_t __fastcall ManagerFind(void *self, void *, const char *name, uint32_t flag, void **out)
{
    Record(self, 8, reinterpret_cast<uint32_t>(name), flag, Arg(out));
    *out = gFound;
    return gFindResult;
}

// ---- the face's float and vector slots (answers from tables, in turn) ----------------------------------------------------
inline float gFloats[8] = {};
inline int gFloatNext = 0;
inline float gVectors[4][3] = {};
inline int gVectorNext = 0;
inline float gElsewhere[3] = {};
inline bool gReturnElsewhere = false;
inline float __fastcall FaceEvalFloat(void *self, void *, const char *text)
{
    Record(self, 31, reinterpret_cast<uint32_t>(text));
    return gFloats[gFloatNext++ % 8];
}
inline float *__fastcall FaceEvalVector2(void *self, void *, float *out, const char *text, uint32_t least)
{
    Record(self, 34, Arg(out), reinterpret_cast<uint32_t>(text), least);
    const float *v = gVectors[gVectorNext++ % 4];
    for (int k = 0; k < 2; ++k) out[k] = v[k];
    return gReturnElsewhere ? gElsewhere : out;
}

// One of the parser's name tables (unset in the harness's image: the alignment names 0x10fd18c, texture -draw's
// 0x10fd180, the screw speed tables' 0x10fd198): filled for the tests, put back after.
struct EnumTableFill {
    difftest::Context &ctx;
    uint32_t table;
    uint8_t saved[sizeof(std::vector<cp::EnumEntry>)];
    EnumTableFill(difftest::Context &c, uint32_t rva, int32_t bias) : ctx(c), table(rva)
    {
        const std::vector<cp::EnumEntry> entries = {{"a", bias}, {"bb", 3 + bias}, {"ccc", 0x101 + bias}, {"dddd", 0x7f + bias}};
        std::memcpy(saved, ctx.image.At(table), sizeof(saved));
        new (ctx.image.At(table)) std::vector<cp::EnumEntry>(entries);
    }
    ~EnumTableFill()
    {
        using V = std::vector<cp::EnumEntry>;
        ctx.image.At<V>(table)->~V();
        std::memcpy(ctx.image.At(table), saved, sizeof(saved));
    }
    EnumTableFill(const EnumTableFill &) = delete;
    EnumTableFill &operator=(const EnumTableFill &) = delete;
};

inline const char *const kTexts[] = {"", "smoke", "a much longer name than fifteen", "x y", "light", "plane"};

// ---- the block tests' helpers ------------------------------------------------------------------------------------------

using SetContextFn = void(__thiscall *)(void *, void *, void *);
using ExecuteFn = void(__thiscall *)(void *, void *);
using VoidFn = void(__thiscall *)(void *);
using DtorFn = void *(__thiscall *)(void *, uint32_t);

inline std::vector<Region> With(World &w, void *object, size_t size)
{
    std::vector<Region> r = w.Regions();
    r.push_back({object, size});
    return r;
}

template <class A, class B, class After, class Before>
void Run(difftest::Context &ctx, const char *what, const std::vector<Region> &regions, A a, B b, After after, Before before)
{
    Differential(
        ctx, what, regions, [&] { return RunGuarded(a); }, [&] { return RunGuarded(b); }, after, before);
}

alignas(16) inline uint8_t gObject[0x300];

inline void RandomObject(World &w, size_t size)
{
    for (size_t i = 0; i < size; i += 4) *reinterpret_cast<uint32_t *>(gObject + i) = w.gen();
    gObjectBase = gObject;
    gStateBase = w.state;
}

inline const char *const kBlockWords[] = {"fire", ":", "base", "", "a much longer description name", ";", "::"};

} // namespace ptest
