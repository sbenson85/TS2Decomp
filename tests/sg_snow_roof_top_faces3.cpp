// Narrowing (lane 261209q): the shared roof globals this code reads (the diagonal step matrix 0x100fde0, the name cells 0x100f964,
// 0x100fd94, 0x100fd98, 0x100fd9c and 0x100fdb8, the snow vectors 0x100f97c and 0x10da514) are read-only constants in the source
// (every Ghidra cross-reference is a read), so this test no longer draws, writes or restores them: it checks the image's own bytes.
// Cases with drawn or NaN values in those cells are not covered, and the paths that needed them (infinite or NaN steps, NaN base
// vectors) have no counter. Names handed to the shape and the face are logged as their characters, not their addresses.
// Differential tests for the pagoda snow roofs' slot 14, the six-class slot 24 and the round snow roofs' slot 19
// (scenegraph row LT3g3; src/sg/SquareSnowTopFaces.cpp, src/sg/SquareSnowMesh.cpp, src/sg/RoundSnowFaces.cpp). Hook
// shape: the original and ours run on the same block (gBigRoof of tests/sg_base_roof_fixture.h, on a copy of each
// class's image vtable in turn, each checked to hold the body at its slot) over that fixture's fakes and the pieces of
// tests/sg_gable_roof_common.h.
//
// - Slot 14 (shared_vf_3e65b0 of the pagoda gable and half gable, 0x3e8370 of the pagoda hipped):
//   tests/sg_snow_top_faces_fixture.h's runner with the pagoda cover test (0x3ed7e0) stood in.
// - Slot 24 (shared_vf_3eb6e0): the base elevation (+0x60: nice, wide, NaN payloads, -0, infinities, denormals), the
//   group name cell 0x100f964 (the image's or a drawn word); the roof's slots 9, 14, 17, 18, the roof object's 0 and 1
//   and the mesh's 0, 1, 27 log; in half the cases slot 17, the mesh reset and slot 9 move the base (read once, after
//   slot 17 and before the reset) and slot 9 the name cell. Five float modes (x87 53 / 24-bit nearest, 53-bit down, up,
//   chop). No frame: nothing to unwind.
// - Slot 19 (0x3efc50 octagonal, 0x3ee320 conical, 0x3ef070 dome; each referenced by its own vtable only): the class's
//   mesh writer (0x3d9320, 0x3d6680, 0x3d7590: the image's on both sides) patched to a logging stand-in, GroundHeightAt
//   (0x7e4680) and BindNamedBuilderItems (0xaed340) stood in on both sides; the manager's slot 9, the node's 94 and the
//   shape's 52, 42 and 41 custom fakes. Corners of sizes 1, 2, odd, even and large on each axis in either order, eaves,
//   NaN corners of drawn payloads (quiet and signalling; the two spans different NaNs, a NaN radius against a different
//   NaN pitch), spans whose turn is a whole number (the segment count's one-less step), counts at and over 48, the
//   ground a float's value (a double's in the 53-bit modes, where the body's x87 subtraction and ours agree on it),
//   NaNs, infinities. One case in three throws from one place (writer, ground, slot 9, 94, 52, 42, 41, bind) at its
//   first call: the held node's release on unwind is compared. In half the cases each callee changes what the body
//   reads after it (the mesh builder, the level word, the shape, the geometry node) or must not read again (corners,
//   pitch). Five float modes.
// - The plain round roofs' slot 19 (0x3ee060 conical, 0x3eedc0 dome, 0x3ef9c0 octagonal; lane 261212r,
//   src/sg/cRoundRoof.cpp) the same way, with their mesh writers (0x3d5de0, 0x3d6cc0, 0x3d7c40: ours on our side) stood
//   in, and the shape's 34 (BindMaterial) logging its names' characters.
#include "sg_gable_roof_common.h"
#include "sg/SquareSnowRoofTypes.h"
#include "sg_snow_top_faces_fixture.h"

#include "misc/ClassesRound3.h"
#include "sg/SGUtilities.h"
#include "sg/cRoundRoof.h"
#include "sg/SquareSnowRoofTypes.h"
#include "world/WorldHeights.h"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>

namespace sgroof {
namespace {

// ======== slot 14: the pagodas' ========

constexpr uint32_t kPagodaGableVTables[2] = {0xdc1960, 0xdc1af4}; // cPagodaGableRoofSnow, cPagodaHalfGableRoofSnow
constexpr uint32_t kPagodaHippedVTables[1] = {0xdc17c8};          // cPagodaHippedRoofSnow

template <class Roof> void OurTop(uint8_t *block, Mesh *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    reinterpret_cast<Roof *>(block)->Roof::AddTopFaces(mesh, positionBase, normalIndex);
}

// ======== slot 24: shared_vf_3eb6e0 ========

// cHippedRoofSnow, cMansardRoofSnow, cHalfGableRoofSnow, cHalfHippedRoofSnow, cPagodaHippedRoofSnow,
// cPagodaHalfGableRoofSnow
constexpr uint32_t kMeshVTables[6] = {0xdc04a8, 0xdc07e0, 0xdc0974, 0xdc0b08, 0xdc17c8, 0xdc1af4};

uint32_t gMeshChanges = 0;

void MoveBase(float scale)
{
    PutFloat(gBigRoof, 0x60, float(int32_t(Mix(gSeed, gMeshChanges++) >> 8 & 0xff) - 128) * scale);
}

// Slot 17: the fixture's (logged, the heights record); then (perturbing) the base moved (read after it).
const float *const *__fastcall MeshSlot17(void *self, void *)
{
    const float *const *r = RoofSlot17(self, nullptr);
    if (gPerturb) MoveBase(0.0625f);
    return r;
}

// The mesh's reset: logged as the fixture's; then (perturbing) the base elevation moved (read before it).
void __fastcall SnowFaceReset(Face *self, void *, uint32_t v)
{
    FaceReset(self, nullptr, v);
    if (gPerturb) MoveBase(0.125f);
}

// Slot 9: logged as the common fake; then (perturbing) the group name cell and the base moved (neither read again).
void __fastcall SnowSlot9(void *self, void *, Mesh *mesh, float x, float y, float z)
{
    RoofSlot9(self, nullptr, mesh, x, y, z);
    if (!gPerturb) return;
    ++gMeshChanges;
    MoveBase(0.25f);
}

float DrawBase(std::mt19937 &gen, unsigned kind)
{
    switch (kind) {
    case 0: return Nice(gen, 2.0f);
    case 1: return Wide(gen, 2.0f);
    case 2: return QuietNaN(gen);
    case 3: return -0.0f;
    case 4: return gen() % 2 ? INFINITY : -INFINITY;
    default: {
        const uint32_t w = (uint32_t(gen()) & 0x807fffffu) | 1u; // a denormal of either sign
        float f;
        std::memcpy(&f, &w, 4);
        return f;
    }
    }
}

void RunSnowMeshAfterCounts(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *, Mesh *)>(0x3eb6e0);
    for (uint32_t vt : kMeshVTables)
        if (GameAddress<void *>(vt)[24] != reinterpret_cast<void *>(original)) ctx.Fail("vtable 0x%x's slot 24 is not 0x3eb6e0", vt);
    Cells cells;
    uint32_t kinds[6] = {}, perVtable[6] = {}, changed = 0;
    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "square snow mesh after counts at %s", kModes[mode].name);
        for (uint32_t seed = 0; seed < 900; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            const unsigned v = seed % 6, kind = seed / 6 % 6;
            Blob outcome[2];
            for (int run = 0; run < 2; ++run) {
                BeginSide();
                gFaceVT[0] = reinterpret_cast<void *>(&SnowFaceReset);
                std::mt19937 gen(draw * 2654435761u + 0x3eb6e0u);
                BeginBigRoof(kMeshVTables[v]);
                gBigRoofVT[9] = reinterpret_cast<void *>(&SnowSlot9);
                gBigRoofVT[14] = reinterpret_cast<void *>(&RoofSlot14);
                gBigRoofVT[17] = reinterpret_cast<void *>(&MeshSlot17);
                gBlock = gBigRoof;
                for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(gen()));
                PutBlockPointer(gBigRoof, 0, gBigRoofVT);
                PutBlockPointer(gBigRoof, 8, &gFaces[0]);
                PutBlockPointer(gBigRoof, 0xc, &F(kShape));
                PutBlockPointer(gBigRoof, 0x10, &F(kNode));
                PutFloat(gBigRoof, 0x60, DrawBase(gen, kind));
                DrawRoofObject(gen);
                gCounts[0] = DrawVertexCount(gen), gCounts[1] = DrawVertexCount(gen);
                gHeightsRecord[0] = gHeights[gen() % 2];
                gPerturb = gen() % 2, gSeed = uint32_t(gen()), gMeshChanges = 0;
                Face *mesh = &gFaces[1 + gen() % 3];
                if (run == 0 && mode == 0) ++kinds[kind], ++perVtable[v], changed += gPerturb;
                ctx.Mark(run ? "ours" : "original");
                difftest::AllocationCounter heap;
                if (run)
                    reinterpret_cast<nTSSG::cHippedRoofSnow *>(gBigRoof)->cHippedRoofSnow::BuildSnowMesh(reinterpret_cast<Mesh *>(mesh));
                else original(gBigRoof, reinterpret_cast<Mesh *>(mesh));
                heap.Stop();
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
                b.push_back(gMeshChanges);
                BlockWords(b, gBigRoof, sizeof gBigRoof);
                svcfx::CaptureFakes(b);
                outcome[run] = b;
            }
            ++ctx.cases;
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    for (int k = 0; k < 6; ++k)
        if (kinds[k] < 40) ctx.Fail("path: base kind %d hit %u times (under 40)", k, kinds[k]);
    for (int k = 0; k < 6; ++k)
        if (perVtable[k] < 40) ctx.Fail("path: vtable 0x%x hit %u times (under 40)", kMeshVTables[k], perVtable[k]);
    if (changed < 40) ctx.Fail("path: perturbed cases %u (under 40)", changed);
}

// ======== slot 19: the round roofs' (0x3efc50, 0x3ee320, 0x3ef070) ========

constexpr uint32_t evWriter = 0x19a0, evGround = 0x19a4, evBind = 0x19a5, evRoundThrow = 0x19a6;

enum RoundKind : unsigned { kOctogonal, kConical, kDome };
// The places a case may throw from: the mesh writer, the ground, the manager's node lookup (slot 9), the node taking the
// shape (94), the shape's state (52), flag (42) and geometry node (41), the bind.
enum Thrower : unsigned { tWriter, tGround, tLookup, tTake, tState, tFlag, tGeometry, tBind, kThrowers };

struct RoundCentre {
    float x, y, z;
};

unsigned gRoundThrow = kThrowers;
uint32_t gRoundCalls[kThrowers] = {}, gRoundChanges = 0;
bool gRoundCounting = false;
uint32_t gSegments[2] = {}, gExactTurns = 0;
bool gGround53 = false; // the drawn ground may have a 53-bit significand (the 53-bit modes only)
double gGroundValue = 0.0;

// A call counted for its place; the drawn place throws at its first call.
void RoundThrow(Thrower t)
{
    ++gRoundCalls[t];
    if (gRoundThrow != t) return;
    Ev(evRoundThrow), Ev(t);
    throw int(0x5eed1000 + t);
}

// What a callee may change that the code reads again after it (the mesh builder +8 after the ground, the roof object's
// level word +0x10, the shape +0xc, the geometry node +0x10) or must not (the corners after the getters, the pitch +0x44
// once read).
void RoundPerturb(uint32_t salt)
{
    if (!gPerturb) return;
    const uint32_t h = Mix(gSeed ^ salt, gRoundChanges++);
    if (h % 3 == 0) PutBlockPointer(gBigRoof, 8, h >> 4 & 1 ? &gFaces[2] : nullptr);
    if (h % 5 == 0) PutBlockWord(gRoofObject, 0x10, h >> 8 & 7);
    if (h % 7 == 0) PutFloat(gRoofObject, 8 + (h >> 10 & 4), float(int32_t(h >> 12 & 0xff) - 128) * 0.5f);
    if (h % 11 == 0) PutFloat(gBigRoof, 0x44, float(h >> 16 & 0xff) * 0.0625f);
    if (h % 13 == 0) PutBlockPointer(gBigRoof, 0xc, &F(kPart68));
    if (h % 17 == 0) PutBlockPointer(gBigRoof, 0x10, h >> 20 & 1 ? &F(kPart6c) : nullptr);
}

void LogCentre(const RoundCentre &c) { Ev(Bits(c.x)), Ev(Bits(c.y)), Ev(Bits(c.z)); }

// The segment count as the test sees it (the writer's r): counted, not compared (the log compares it).
void CountSegments(float r, uint32_t count)
{
    if (!gRoundCounting) return;
    ++gSegments[count > 48];
    const float turn = r * 6.2831855f;
    const float biased = (turn + 0.5f) + 12582912.0f;
    const uint32_t n = Bits(biased) + 0xb4c00000u;
    if (float(int32_t(n - 1)) == turn) ++gExactTurns;
}

// The mesh writers (thiscall, callee-cleans; the image's on both sides): logged, may throw, then perturb.
void __fastcall StandConicalWriter(void *self, void *, float r, float rise, Mesh *mesh, RoundCentre c, uint32_t count)
{
    Ev(evWriter + kConical), Ev(Norm(P(self))), Ev(Bits(r)), Ev(Bits(rise)), Ev(Norm(P(mesh))), LogCentre(c), Ev(count);
    CountSegments(r, count);
    RoundThrow(tWriter);
    RoundPerturb(0x3d6680u);
}
void __fastcall StandOctogonalWriter(void *self, void *, float rise, float spanLess, Mesh *mesh, RoundCentre c)
{
    Ev(evWriter + kOctogonal), Ev(Norm(P(self))), Ev(Bits(rise)), Ev(Bits(spanLess)), Ev(Norm(P(mesh))), LogCentre(c);
    RoundThrow(tWriter);
    RoundPerturb(0x3d9320u);
}
void __fastcall StandDomeWriter(void *self, void *, float r, Mesh *mesh, RoundCentre c, uint32_t count)
{
    Ev(evWriter + kDome), Ev(Norm(P(self))), Ev(Bits(r)), Ev(Norm(P(mesh))), LogCentre(c), Ev(count);
    CountSegments(r, count);
    RoundThrow(tWriter);
    RoundPerturb(0x3d7590u);
}

// GroundHeightAt (0x7e4680; ours on our side): the point and its words logged; may throw; perturbs; the drawn height.
bool gNativeCorner;
double __cdecl StandRoundGround(const nTSWorld::WorldPoint *point)
{
    uint32_t w[3];
    std::memcpy(w, point, sizeof w);
    const bool expectedStorage = gNativeCorner ? Norm(P(point)) == 0x5ac00000u : P(point) == P(gRoofObject + 8);
    Ev(evGround), Ev(expectedStorage ? 1u : (gNativeCorner ? 2u : 3u)), Ev(w[0]), Ev(w[1]), Ev(w[2]);
    RoundThrow(tGround);
    RoundPerturb(0x7e4680u);
    return gGroundValue;
}

// BindNamedBuilderItems (0xaed340; ours on our side): the name as its characters (ours is a constant in the source, the
// original's a string in the image), the builder and part.
void __cdecl StandRoundBind(const char *name, cIGZUnknown *builder, cIGZUnknown *part)
{
    Ev(evBind);
    for (const char *c = name;; ++c) {
        Ev(uint8_t(*c));
        if (!*c) break;
    }
    Ev(Norm(P(builder))), Ev(Norm(P(part)));
    RoundThrow(tBind);
}

// The manager's slot 9 (the level's node: one of two fakes), the node's 94 and the shape's 52, 42, 41: may throw;
// perturb after.
uint32_t RoundLookup(Obj *, uint32_t *)
{
    RoundThrow(tLookup);
    return P(&F(gSeed >> 7 & 1 ? kPart6c : kLevel));
}
uint32_t RoundTake(Obj *, uint32_t *)
{
    RoundThrow(tTake);
    RoundPerturb(94);
    return 0;
}
uint32_t RoundState(Obj *self, uint32_t *args)
{
    RoundThrow(tState);
    const uint32_t r = ShapeState(self, args);
    RoundPerturb(52);
    return r;
}
uint32_t RoundFlag(Obj *, uint32_t *)
{
    RoundThrow(tFlag);
    RoundPerturb(42);
    return 0;
}
uint32_t RoundGeometry(Obj *, uint32_t *)
{
    RoundThrow(tGeometry);
    RoundPerturb(41);
    return 0;
}

// The corner pair along one axis: a size (1, 2, odd, even, large; a half unit more in one case in four) in either
// order, from a drawn start.
const char *const kSizeNames[5] = {"1", "2", "odd", "even", "large"};
void DrawAxis(std::mt19937 &gen, uint32_t off0, uint32_t off1, unsigned size, bool reversed)
{
    float span;
    switch (size) {
    case 0: span = 1.0f; break;
    case 1: span = 2.0f; break;
    case 2: span = float(3 + 2 * (gen() % 7)); break;
    case 3: span = float(4 + 2 * (gen() % 7)); break;
    default: span = float(20 + gen() % 45); break;
    }
    if (gen() % 4 == 0) span += 0.5f;
    const float start = gen() % 4 ? float(int32_t(gen() % 129)) * 0.5f : Nice(gen, 64.0f);
    PutFloat(gRoofObject, reversed ? off1 : off0, start);
    PutFloat(gRoofObject, reversed ? off0 : off1, start + span);
}

// A NaN of a drawn payload: quiet, or (one in four) signalling; either sign.
float DrawNaN(std::mt19937 &gen)
{
    if (gen() % 4) return QuietNaN(gen);
    const uint32_t w = (uint32_t(gen()) & 0x803fffffu) | 0x7f800001u;
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}

// An x span whose turn (as the conical and dome compute it, at the thread's modes) is a whole number k: the x corners
// 0 and that span, y flat, no eaves. False when no span near k / pi gives it.
bool DrawExactTurn(std::mt19937 &gen)
{
    const uint32_t k = 8 + gen() % 440;
    float dx = float(double(k) / 3.14159265358979);
    uint32_t bits = Bits(dx) - 64;
    for (int i = 0; i < 128; ++i, ++bits) {
        std::memcpy(&dx, &bits, 4);
        volatile float sq = dx * dx;
        const float r0 = float(std::sqrt(double(sq)));
        volatile float r = r0 * 0.5f;
        volatile float turn = r * 6.2831855f;
        if (turn != float(k)) continue;
        PutFloat(gRoofObject, 8, 0.0f), PutFloat(gRoofObject, 0x14, dx);
        const float y = float(int32_t(gen() % 64));
        PutFloat(gRoofObject, 0xc, y), PutFloat(gRoofObject, 0x18, y);
        gRoofObject[0x24] = 0;
        return true;
    }
    return false;
}

// The ground: a float's value (as GroundHeightAt's at 24-bit precision), or in the 53-bit modes a double's too; NaNs
// of drawn payloads, infinities.
double DrawGround(std::mt19937 &gen)
{
    switch (gen() % 8) {
    case 0: return double(QuietNaN(gen));
    case 1: return gen() % 2 ? INFINITY : -INFINITY;
    case 2: return gGround53 ? double(Nice(gen, 8.0f)) + double(gen() % 4096) * 0x1p-40 : double(Wide(gen, 8.0f));
    case 3: return gGround53 ? double(int32_t(gen())) * 0x1p-20 : double(Nice(gen, 8.0f));
    default: return double(Nice(gen, 8.0f));
    }
}

// One span as the body's subtraction gives it (for the counters: NaN or not, and which NaN).
float SpanOf(float max, float min) { return float(double(max) - double(min)); }

struct RoundBody {
    const char *name;
    uint32_t rva, vtable;
    RoundKind kind;
    void (*ours)(uint8_t *);
    bool plain = false; // the plain roof's slot 19 (its own mesh writer; materials bound), not the snow roof's
};

void RunRoundSnow(difftest::Context &ctx, const RoundBody &body)
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(body.rva);
    if (GameAddress<void *>(body.vtable)[19] != reinterpret_cast<void *>(original))
        ctx.Fail("vtable 0x%x's slot 19 is not 0x%x", body.vtable, body.rva);
    Cells cells;
    const uint32_t writerRva = body.plain ? (body.kind == kConical ? 0x3d5de0u : body.kind == kOctogonal ? 0x3d7c40u : 0x3d6cc0u)
                               : body.kind == kConical   ? 0x3d6680u
                               : body.kind == kOctogonal ? 0x3d9320u
                                                         : 0x3d7590u;
    const void *writerStand = body.kind == kConical     ? reinterpret_cast<const void *>(&StandConicalWriter)
                              : body.kind == kOctogonal ? reinterpret_cast<const void *>(&StandOctogonalWriter)
                                                        : reinterpret_cast<const void *>(&StandDomeWriter);
    // Ours (src/sg/RoundSnowMesh.cpp) stood in too: our RebuildSnow calls it.
    const void *writerOurs = body.plain ? (body.kind == kConical     ? shape::CodeOf(&nTSSG::cConicalRoof::BuildMesh)
                                           : body.kind == kOctogonal ? shape::CodeOf(&nTSSG::cOctogonalRoof::BuildMesh)
                                                                     : shape::CodeOf(&nTSSG::cDomeRoof::BuildMesh))
                             : body.kind == kConical ? shape::CodeOf(&nTSSG::cConicalRoofSnow::WriteConeSnowMesh)
                             : body.kind == kOctogonal
                                 ? shape::CodeOf(&nTSSG::cOctogonalRoofSnow::WriteOctagonSnowMesh)
                                 : shape::CodeOf(&nTSSG::cDomeRoofSnow::WriteDomeSnowMesh);
    shape::StandIn writer{writerRva, writerOurs, writerStand};
    shape::StandIn ground{0x7e4680u, &worldheights::GroundHeightAt, &StandRoundGround};
    shape::StandIn bind{0xaed340u, &nGZSceneGraph::BindNamedBuilderItems, &StandRoundBind};
    std::memset(gSegments, 0, sizeof gSegments), gExactTurns = 0;
    uint32_t sizes[2][5] = {}, orders[2][2] = {}, paths[2][2] = {}, nodes[2] = {}, thrownAt[kThrowers] = {};
    uint32_t nanPairs = 0, pitchPairs = 0, changed = 0, unthrown = 0, exactDrawn = 0, oneNaN = 0, axisPairs = 0;
    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        gGround53 = kModes[mode].precision == difftest::X87Pc::Bits53;
        char label[96];
        std::snprintf(label, sizeof label, "%s at %s", body.name, kModes[mode].name);
        for (uint32_t seed = 0; seed < 700; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            const bool cached = seed % 2, stateSet = seed / 2 % 2;
            Blob outcome[2];
            for (int side = 0; side < 2; ++side) {
                BeginSide();
                BeginBigRoof(body.vtable);
                gBigRoofVT[7] = reinterpret_cast<void *>(&RoofSlotPlain<7>);
                gBigRoofVT[8] = reinterpret_cast<void *>(&RoofSlotPlain<8>);
                svcfx::AddRange(gShapeState, sizeof gShapeState, 0x7a0000);
                std::mt19937 g(draw * 2654435761u + body.rva);
                for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(g()));
                PutBlockPointer(gBigRoof, 0, gBigRoofVT);
                PutBlockPointer(gBigRoof, 8, g() % 4 ? &gFaces[1 + g() % 3] : nullptr);
                PutBlockPointer(gBigRoof, 0xc, &F(kShape));
                PutBlockPointer(gBigRoof, 0x10, g() % 4 ? &F(kNode) : nullptr);
                PutFloat(gBigRoof, 0x44, g() % 4 ? Nice(g, 2.0f) : g() % 3 ? DrawNaN(g) : Wide(g, 2.0f));
                DrawRoofObject(g);
                // The type and eaves flag the getters test: types 1, 0x12 and 2 put the eaves on one side only (by
                // +0x25 / +0x26 / +0x27), so a NaN or infinite eaves width there makes a span with one NaN end.
                static const uint32_t kRoundTypes[] = {1, 0x12, 2, 1, 0x12, 2, 0, 6};
                PutBlockWord(gRoofObject, 0x20, g() % 6 ? kRoundTypes[g() % 8] : uint32_t(g()));
                gRoofObject[0x24] = g() % 8 ? uint8_t(g() % 4 != 0) : uint8_t(g());
                // The extent: x and y sizes and orders; eaves widths (on the sides the type and flags give).
                const unsigned sizeX = g() % 5, sizeY = g() % 5;
                const bool reverseX = g() % 2, reverseY = g() % 2;
                DrawAxis(g, 8, 0x14, sizeX, reverseX);
                DrawAxis(g, 0xc, 0x18, sizeY, reverseY);
                for (uint32_t off : {0x30u, 0x34u}) PutFloat(gRoofObject, off, g() % 3 ? 0.5f : Nice(g, 1.0f));
                bool exact = false;
                if (body.kind != kOctogonal && g() % 6 == 0) exact = DrawExactTurn(g);
                else if (g() % 4 == 0) {
                    // NaN corners of drawn payloads: the first corner's (both getters take it) on x, y or both, the
                    // second's (the getters drop it) now and then, mostly with a NaN eaves width on that axis too
                    // (the x87 then picks between the corner's NaN and the width's on the eaves side only).
                    const unsigned which = g() % 3;
                    for (uint32_t axis = 0; axis < 2; ++axis) {
                        if (which == (axis ? 0u : 1u)) continue;
                        PutFloat(gRoofObject, 8 + 4 * axis, DrawNaN(g));
                        if (g() % 4) PutFloat(gRoofObject, 0x30 + 4 * axis, DrawNaN(g));
                    }
                    if (g() % 4 == 0) PutFloat(gRoofObject, 0x14 + 4 * (g() % 2), DrawNaN(g));
                } else if (g() % 5 == 0) {
                    // Finite corners, an eaves width NaN or infinite on x, y or both.
                    for (uint32_t off : {0x30u, 0x34u})
                        if (g() % 3) PutFloat(gRoofObject, off, g() % 4 ? DrawNaN(g) : g() % 2 ? INFINITY : -INFINITY);
                }
                gGroundValue = DrawGround(g);
                F(kMgr).Set(9, "d", 0u, &RoundLookup);
                for (unsigned node : {unsigned(kLevel), unsigned(kPart6c)}) F(node).Set(94, "p", 0u, &RoundTake);
                for (unsigned shape : {unsigned(kShape), unsigned(kPart68)}) {
                    F(shape).Set(52, "p", 0u, &RoundState);
                    F(shape).Set(42, "d", 0u, &RoundFlag);
                    F(shape).Set(41, "pd", 0u, &RoundGeometry);
                    if (body.plain) F(shape).Set(34, "xx", 0u, &LogBindNames);
                }
                gStateWord = stateSet ? (g() % 2 ? 1u : uint32_t(g()) | 0x100u) : 0u;
                gStateOwn = g() % 3 == 0;
                gPerturb = g() % 2, gSeed = uint32_t(g()), gRoundChanges = 0;
                gRoundThrow = g() % 3 == 0 ? Thrower(g() % kThrowers) : kThrowers;
                std::memset(gRoundCalls, 0, sizeof gRoundCalls);
                *GameAddress<void *>(kSgCell) = cached ? &F(kSys) : nullptr;
                gRoundCounting = side == 0;
                if (side == 0) {
                    // The NaN pairs the body adds or multiplies: the two spans' squares, and the radius and pitch.
                    const auto &object = *reinterpret_cast<const nTSWorld::tRoofObject *>(gRoofObject);
                    const float ends[2][2] = {{object.GetMaxX(), object.GetMinX()}, {object.GetMaxY(), object.GetMinY()}};
                    const float dx = SpanOf(ends[0][0], ends[0][1]);
                    const float dy = SpanOf(ends[1][0], ends[1][1]);
                    float pitch;
                    std::memcpy(&pitch, gBigRoof + 0x44, 4);
                    nanPairs += dx != dx && dy != dy && Bits(dx) != Bits(dy);
                    for (const auto &end : ends) {
                        const bool maxNaN = end[0] != end[0], minNaN = end[1] != end[1];
                        oneNaN += maxNaN != minNaN;
                        axisPairs += maxNaN && minNaN && Bits(end[0]) != Bits(end[1]);
                    }
                    pitchPairs += (dx != dx || dy != dy) && pitch != pitch && Bits(dx) != Bits(pitch) && Bits(dy) != Bits(pitch);
                    if (mode == 0) ++sizes[0][sizeX], ++sizes[1][sizeY], ++orders[0][reverseX], ++orders[1][reverseY];
                    changed += gPerturb, exactDrawn += exact;
                }
                gNativeCorner = side != 0;
                ctx.Mark(side ? "ours" : "original");
                uint32_t thrown = 0;
                difftest::AllocationCounter heap;
                try {
                    if (side) body.ours(gBigRoof);
                    else original(gBigRoof);
                } catch (int e) {
                    thrown = uint32_t(e);
                }
                heap.Stop();
                gRoundCounting = false;
                if (side == 0) {
                    if (gRoundThrow != kThrowers) ++(thrown ? thrownAt[gRoundThrow] : unthrown);
                    if (!thrown) ++paths[cached][stateSet], ++nodes[gSeed >> 7 & 1];
                }
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(thrown), b.push_back(Norm(*GameAddress<uint32_t>(kSgCell)));
                b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations())), b.push_back(gRoundChanges);
                for (uint32_t calls : gRoundCalls) b.push_back(calls);
                for (uint32_t off = 0; off < sizeof gRoofObject; off += 4) b.push_back(BlockWord(gRoofObject, off));
                BlockWords(b, gBigRoof, sizeof gBigRoof);
                svcfx::CaptureFakes(b);
                outcome[side] = b;
            }
            ++ctx.cases;
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    for (int a = 0; a < 2; ++a) {
        for (int s = 0; s < 5; ++s)
            if (sizes[a][s] < 40) ctx.Fail("path: axis %d size %s hit %u times (under 40)", a, kSizeNames[s], sizes[a][s]);
        for (int o = 0; o < 2; ++o)
            if (orders[a][o] < 40) ctx.Fail("path: axis %d corner order %d hit %u times (under 40)", a, o, orders[a][o]);
    }
    for (int c = 0; c < 2; ++c)
        for (int s = 0; s < 2; ++s)
            if (paths[c][s] < 40) ctx.Fail("path: cell %d state word %d hit %u times (under 40)", c, s, paths[c][s]);
    for (int k = 0; k < 2; ++k)
        if (nodes[k] < 40) ctx.Fail("path: level node %d hit %u times (under 40)", k, nodes[k]);
    if (nanPairs < 40) ctx.Fail("path: two spans of different NaNs hit %u times (under 40)", nanPairs);
    if (oneNaN < 40) ctx.Fail("path: a span with one NaN end hit %u times (under 40)", oneNaN);
    // Two different NaN ends within one axis are unreachable: a NaN first corner is both getters' value, and an eaves
    // width added to it keeps the corner's NaN (the getters are verified at those NaN pairs); the counter checks it.
    if (axisPairs) ctx.Fail("path: a span with two different NaN ends hit %u times (thought unreachable)", axisPairs);
    if (body.kind != kDome && pitchPairs < 40)
        ctx.Fail("path: a NaN radius and a different NaN pitch hit %u times (under 40)", pitchPairs);
    if (changed < 40) ctx.Fail("path: perturbed cases %u (under 40)", changed);
    if (unthrown < 40) ctx.Fail("path: a drawn throw not reached hit %u times (under 40)", unthrown);
    for (unsigned t = 0; t < kThrowers; ++t)
        if (thrownAt[t] < 40) ctx.Fail("path: a throw from place %u hit %u times (under 40)", t, thrownAt[t]);
    if (body.kind != kOctogonal) {
        for (int k = 0; k < 2; ++k)
            if (gSegments[k] < 40)
                ctx.Fail("path: segment count %s 48 hit %u times (under 40)", k ? "over" : "at", gSegments[k]);
        if (gExactTurns < 40)
            ctx.Fail("path: the exact-turn step hit %u times (under 40; %u exact turns drawn)", gExactTurns, exactDrawn);
    }
}

template <class Roof> void OurRound(uint8_t *block) { reinterpret_cast<Roof *>(block)->Roof::Rebuild(); }

} // namespace
} // namespace sgroof

DIFF_TEST(PagodaGableRoofSnow_SnowTopFaces, 0x3e65b0)
{
    static const sgroof::snowtop::Body kBody = {"pagoda gable snow top faces", 0x3e65b0, sgroof::kPagodaGableVTables, 2,
                                                &sgroof::OurTop<nTSSG::cPagodaGableRoofSnow>, true, true};
    sgroof::snowtop::RunTopFaces(ctx, kBody);
}

DIFF_TEST(PagodaHippedRoofSnow_SnowTopFaces, 0x3e8370)
{
    static const sgroof::snowtop::Body kBody = {"pagoda hipped snow top faces", 0x3e8370, sgroof::kPagodaHippedVTables, 1,
                                                &sgroof::OurTop<nTSSG::cPagodaHippedRoofSnow>, true, true};
    sgroof::snowtop::RunTopFaces(ctx, kBody);
}

DIFF_TEST(SquareSnowRoof_BuildSnowMeshAfterCounts, 0x3eb6e0) { sgroof::RunSnowMeshAfterCounts(ctx); }

DIFF_TEST(OctogonalRoofSnow_RebuildSnow, 0x3efc50)
{
    static const sgroof::RoundBody kBody = {"octagonal snow rebuild", 0x3efc50, 0xdc1570, sgroof::kOctogonal,
                                            &sgroof::OurRound<nTSSG::cOctogonalRoofSnow>};
    sgroof::RunRoundSnow(ctx, kBody);
}

DIFF_TEST(ConicalRoofSnow_RebuildSnow, 0x3ee320)
{
    static const sgroof::RoundBody kBody = {"conical snow rebuild", 0x3ee320, 0xdc1318, sgroof::kConical,
                                            &sgroof::OurRound<nTSSG::cConicalRoofSnow>};
    sgroof::RunRoundSnow(ctx, kBody);
}

DIFF_TEST(DomeRoofSnow_RebuildSnow, 0x3ef070)
{
    static const sgroof::RoundBody kBody = {"dome snow rebuild", 0x3ef070, 0xdc13e0, sgroof::kDome,
                                            &sgroof::OurRound<nTSSG::cDomeRoofSnow>};
    sgroof::RunRoundSnow(ctx, kBody);
}

DIFF_TEST(ConicalRoof_Rebuild, 0x3ee060)
{
    static const sgroof::RoundBody kBody = {"conical rebuild", 0x3ee060, 0xdc1250, sgroof::kConical,
                                            &sgroof::OurRound<nTSSG::cConicalRoof>, true};
    sgroof::RunRoundSnow(ctx, kBody);
}

DIFF_TEST(DomeRoof_Rebuild, 0x3eedc0)
{
    static const sgroof::RoundBody kBody = {"dome rebuild", 0x3eedc0, 0xdc14a8, sgroof::kDome,
                                            &sgroof::OurRound<nTSSG::cDomeRoof>, true};
    sgroof::RunRoundSnow(ctx, kBody);
}

DIFF_TEST(OctogonalRoof_Rebuild, 0x3ef9c0)
{
    static const sgroof::RoundBody kBody = {"octagonal rebuild", 0x3ef9c0, 0xdc1638, sgroof::kOctogonal,
                                            &sgroof::OurRound<nTSSG::cOctogonalRoof>, true};
    sgroof::RunRoundSnow(ctx, kBody);
}
