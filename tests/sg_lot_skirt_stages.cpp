// nTSSG::cLotSkirt's build stages (lane 261112q, row LT1a2b; src/sg/cLotSkirtStages.cpp).
//
// LotSkirt_TriangleNormal (0x2a5900): three corners drawn from small exact values (degenerate triangles among them:
// repeated or collinear corners, a zero length, so 1/0 and inf * 0), NaN payloads (quiet, signalling, 0xffc00001 and
// random words), infinities, -0, the largest finite and denormals; the output buffer starts as sentinels and is, on a
// quarter of the seeds, one of the corners itself (the original reads every corner before its first store).
//
// LotSkirt_BuildTileMesh (0x2f9730), LotSkirt_SetUpMaterial (0x2fbb40) and LotSkirt_BuildRoadMesh (0x2fa4c0): described
// at their tests below.
#include "code_patch.h"
#include "difftest.h"
#include "sg_framework_factory_fakes.h"
#include "ts_services_fixture.h"

#include "gz/cIGZString.h"
#include "misc/UtilitiesE.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cLotSkirt.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace lotskirtstages_test {

using svcfx::Blob;

const uint32_t kSpecial[] = {0x7fc00000u, 0xffc00001u, 0x7f800001u, 0xff800123u, 0x7fbfffffu, 0xff800000u,
                             0x7f800000u, 0x80000000u, 0x00000000u, 0x00000001u, 0x80000001u, 0x7f7fffffu,
                             0xff7fffffu, 0x00800000u};

uint32_t Word(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

uint32_t DrawCoord(std::mt19937 &gen)
{
    const uint32_t d = gen() % 12;
    if (d < 7) return Word(float(int32_t(gen() % 65) - 32) / 4.0f);
    if (d < 9) return Word(float(int32_t(gen() % 5) - 2));
    if (d < 11) return kSpecial[gen() % std::size(kSpecial)];
    return uint32_t(gen());
}

using NormalFn = void(__cdecl *)(float *, const float *, const float *, const float *);

DIFF_TEST(LotSkirt_TriangleNormal, 0x2a5900)
{
    const NormalFn ours = &nTSSG::TriangleNormal;
    for (uint32_t seed = 0; seed < 20000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2a5900u);
        uint32_t corners[3][3];
        for (auto &c : corners)
            for (uint32_t &w : c) w = DrawCoord(gen);
        switch (gen() % 6) { // degenerate shapes
        case 0: std::memcpy(corners[1], corners[0], 12); break;
        case 1: std::memcpy(corners[2], corners[gen() % 2], 12); break;
        case 2: // collinear: c = b + (b - a) in exact quarters
            for (int i = 0; i < 3; ++i) {
                const float a = float(int32_t(gen() % 33) - 16) / 4.0f, b = float(int32_t(gen() % 33) - 16) / 4.0f;
                corners[0][i] = Word(a);
                corners[1][i] = Word(b);
                corners[2][i] = Word(b + (b - a));
            }
            break;
        default: break;
        }
        const uint32_t alias = gen() % 4 == 0 ? 1 + gen() % 3 : 0; // the output is corner alias - 1
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            uint32_t buffer[4][4];
            for (int i = 0; i < 3; ++i) {
                std::memcpy(buffer[i], corners[i], 12);
                buffer[i][3] = 0x5e5e0000u + i;
            }
            for (uint32_t &w : buffer[3]) w = 0x5e5e5e5eu;
            float *out = reinterpret_cast<float *>(alias ? buffer[alias - 1] : buffer[3]);
            ctx.Mark(side ? "ours" : "original");
            (side ? ours : ctx.Original<NormalFn>(0x2a5900))(out, reinterpret_cast<float *>(buffer[0]),
                                                             reinterpret_cast<float *>(buffer[1]),
                                                             reinterpret_cast<float *>(buffer[2]));
            for (auto &row : buffer) outcome[side].insert(outcome[side].end(), row, row + 4);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "normal", seed)) return;
    }
}

// ---- the skirt block (as in tests/sg_lot_skirt_build.cpp): random words, fields drawn on purpose, all compared ----
alignas(16) uint8_t gSkirt[0x13c + 0x10];

void Put(uint32_t offset, uint32_t value) { std::memcpy(gSkirt + offset, &value, 4); }
uint32_t Get(uint32_t offset)
{
    uint32_t v;
    std::memcpy(&v, gSkirt + offset, 4);
    return v;
}
void FillSkirt(std::mt19937 &gen)
{
    for (uint32_t i = 0; i < 0x13c; i += 4) Put(i, uint32_t(gen()));
    std::memset(gSkirt + 0x13c, 0x5e, 0x10);
}
uint32_t Hash(const char *s)
{
    if (!s) return 0;
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}
uint32_t Mix(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u);
    h ^= h >> 15, h *= 0x85ebca6bu, h ^= h >> 13;
    return h;
}
// A float word from a hash: mostly exact small values, sometimes the special words or raw bits.
uint32_t FloatOf(uint32_t h)
{
    if (h % 16 == 0) return kSpecial[(h >> 4) % std::size(kSpecial)];
    if (h % 16 == 1) return h * 2654435761u;
    return Word(float(int32_t(h >> 8 & 0x3ff) - 512) / 8.0f);
}

// ---- BuildTileMesh (0x2f9730) ----
//
// LotSkirt_BuildTileMesh: the director framework's factory (tests/sg_framework_factory_fakes.h) hands out the geometry
// node, the indexed mesh builder and the bounding volume builder (both builders of the image's shape: face fake plus
// virtual-base fake), the shape and the shape-reference node; any one of the first three may be refused alone (the
// shape's and the reference node's refusals fault: ORIGINAL-BUG in the source, left out). The rectangle (+0x34) is 0-6
// by 0-6 (empty in x or z sometimes; sometimes far from 0, the base arithmetic wrapping), the blend rectangle (+0x44)
// near it (EdgeWeight 0x2fae40 runs for real on each side); the tiles vector 0-7 tiles, inside the rectangle or anywhere.
// Stood in on both sides: Sample 0x2fb310 (logs x, z and whether self is the skirt; writes three float words from a hash
// of them), ShallowWeights 0x2fb440 / DeepWeights 0x2fae90 (log the position's three words by value, x and z; write
// two), BindNamedBuilderItems 0xaed340 (logs the name's text and both pointers). The skirt terrain (+0xf0): slot 18 and
// slot 14 (x, z, normal: writes three float words and logs them). The mesh builder logs every call with its float words
// (positions, normals, two-word texture coordinates, four-word colours), the name's text and the indices. Compared: the
// result, the event log, the out cell (a sentinel; the reference node's QueryInterface writes it, counted, or not), every
// fake's count, every skirt word and the tiles.
namespace tilemesh {

using namespace svcfx;
using nTSSG::cLotSkirt;

enum : unsigned { kFw, kNode, kMesh, kMeshU, kBounds, kBoundsU, kShape, kRef, kGroup, kTerrain, kName };
constexpr uint32_t evSample = 0x7a510001u, evShallow = 0x7a510002u, evDeep = 0x7a510003u, evBind = 0x7a510004u,
                   evWords = 0x7a510005u, evName = 0x7a510006u, evNormal = 0x7a510007u;
const char kNameText[] = "lotSkirt_tiles";

struct World {
    uint32_t salt;
    uint32_t queryAnswer;
    bool queryWrites;
    int refused; // create 0-2 refused, or -1
};
World gW;

uint32_t Quiet(Obj *, uint32_t *) { return 0; }
template <unsigned N> uint32_t LogWords(Obj *, uint32_t *a) // a builder slot whose argument 0 points at N float words
{
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evWords);
    for (unsigned i = 0; i < N; ++i) Ev(w[i]);
    return 0;
}
uint32_t LogName(Obj *, uint32_t *a)
{
    Ev(evName), Ev(Hash(reinterpret_cast<const char *>(uintptr_t(a[0]))));
    return 0;
}
uint32_t TerrainNormal(Obj *, uint32_t *a) // slot 14 (x, z, normal out)
{
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(a[2]));
    Ev(evNormal);
    for (uint32_t k = 0; k < 3; ++k) out[k] = FloatOf(Mix(gW.salt ^ 0x14u, Mix(a[0] * 3 + k, a[1]))), Ev(out[k]);
    return 0;
}
uint32_t RefQuery(Obj *, uint32_t *a) // the reference node's QueryInterface (iid, out)
{
    if (gW.queryWrites) {
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &F(kRef);
        ++F(kRef).refs;
    }
    return gW.queryAnswer;
}

void __fastcall StandSample(void *self, void *, int32_t x, int32_t z, float *out)
{
    Ev(evSample), Ev(self == gSkirt), Ev(uint32_t(x)), Ev(uint32_t(z));
    auto *w = reinterpret_cast<uint32_t *>(out);
    for (uint32_t k = 0; k < 3; ++k) w[k] = FloatOf(Mix(gW.salt, Mix(uint32_t(x) * 3 + k, uint32_t(z))));
}
void Weights(uint32_t ev, void *self, const cLotSkirt::Position &p, float *out, int32_t x, int32_t z)
{
    uint32_t pw[3];
    std::memcpy(pw, &p, 12);
    Ev(ev), Ev(self == gSkirt), Ev(pw[0]), Ev(pw[1]), Ev(pw[2]), Ev(uint32_t(x)), Ev(uint32_t(z));
    auto *w = reinterpret_cast<uint32_t *>(out);
    for (uint32_t k = 0; k < 2; ++k) w[k] = FloatOf(Mix(gW.salt ^ ev, Mix(pw[k] ^ pw[2], uint32_t(x) * 5 + uint32_t(z) + k)));
}
void __fastcall StandShallow(void *self, void *, cLotSkirt::Position p, float *out, int32_t x, int32_t z)
{
    Weights(evShallow, self, p, out, x, z);
}
void __fastcall StandDeep(void *self, void *, cLotSkirt::Position p, float *out, int32_t x, int32_t z)
{
    Weights(evDeep, self, p, out, x, z);
}
void __cdecl StandBind(const char *name, void *builder, void *part)
{
    Ev(evBind), Ev(Hash(name)), Ev(Norm(P(builder))), Ev(Norm(P(part)));
}

void Begin()
{
    ResetAll();
    gEv.reserve(1 << 14);
    fwfx::Start(kFw);
    fwfx::Register(0x7ba3838c, kNode);
    fwfx::Register(0x9bffc10d, kMesh, kMeshU);
    fwfx::Register(0x1cfeceb8, kBounds, kBoundsU);
    fwfx::Register(0xfc6eb1f7, kShape);
    fwfx::Register(0x65245517, kRef);
    if (gW.refused >= 0) fwfx::Refuse(unsigned(gW.refused));
    F(kNode).Set(32, "p", 0u);
    Obj &mesh = F(kMesh);
    mesh.Set(0, "d", 0u);
    mesh.Set(1, 0, 0u, &Quiet); // Finish (the face's slot 1, not AddRef)
    mesh.Set(9, "x", 0u, &LogWords<3>);
    mesh.Set(10, "x", 0u, &LogWords<3>);
    mesh.Set(11, "xd", 0u, &LogWords<2>);
    mesh.Set(12, "xd", 0u, &LogWords<4>);
    mesh.Set(27, "x", 0u, &LogName);
    mesh.Set(28, 0, 0u);
    mesh.Set(29, 0, 0u);
    mesh.Set(35, "d", 0u);
    mesh.Set(36, "d", 0u);
    mesh.Set(37, "dd", 0u);
    mesh.Set(38, "dd", 0u);
    fwfx::VirtualBaseFace(kMesh, kMeshU);
    fwfx::VirtualBaseFace(kBounds, kBoundsU);
    F(kShape).Set(41, "pd", 0u);
    F(kRef).Set(94, "p", 0u);
    F(kRef).Set(0, "dp", 0u, &RefQuery);
    F(kGroup).Set(45, "p", 0u);
    F(kTerrain).Set(18, "d", 0u);
    F(kTerrain).Set(14, "ddx", 0u, &TerrainNormal);
    F(kName).Set(5, 0, P(kNameText));
}

using Fn = bool(__thiscall *)(void *, const void *, void *, void **);

DIFF_TEST(LotSkirt_BuildTileMesh, 0x2f9730)
{
    Globals globals;
    shape::StandIn sample(0x2fb310, &cLotSkirt::Sample, &StandSample);
    shape::StandIn shallow(0x2fb440, &cLotSkirt::ShallowWeights, &StandShallow);
    shape::StandIn deep(0x2fae90, &cLotSkirt::DeepWeights, &StandDeep);
    shape::StandIn bind(0xaed340, &nGZSceneGraph::BindNamedBuilderItems, &StandBind);
    const Fn original = ctx.Original<Fn>(0x2f9730);
    static const uint32_t kAnswers[] = {0, 1, 0x100, 0xffffff01u};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2f9730u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        FillSkirt(gen);
        // The rectangle: 1-6 wide and deep, sometimes empty either way, sometimes far from the origin.
        int32_t x0 = int32_t(draw(9)) - 4, z0 = int32_t(draw(9)) - 4;
        if (draw(8) == 0) x0 += draw(2) ? int32_t(0x7fff0000) : int32_t(0x80000010u);
        if (draw(8) == 0) z0 += draw(2) ? int32_t(0x7fff0000) : int32_t(0x80000010u);
        const int32_t x1 = draw(12) == 0 ? x0 - 1 - int32_t(draw(2)) : x0 + int32_t(draw(6));
        const int32_t z1 = draw(12) == 0 ? z0 - 1 - int32_t(draw(2)) : z0 + int32_t(draw(6));
        const int32_t rect[4] = {x0, z0, x1, z1};
        for (uint32_t i = 0; i < 4; ++i) Put(0x34 + i * 4, uint32_t(rect[i]));
        for (uint32_t i = 0; i < 4; ++i) // the blend rectangle: the same, one in, or anything
            Put(0x44 + i * 4, draw(3) == 0 ? uint32_t(gen()) : uint32_t(rect[i] + (draw(2) ? (i < 2 ? 1 : -1) : 0)));
        Put(0xe8, P(&F(kGroup)));
        Put(0xf0, P(&F(kTerrain)));
        // The tiles: inside the rectangle (lower corners), or anywhere.
        cLotSkirt::Tile tiles[8];
        const uint32_t count = draw(4) == 0 ? 0 : 1 + draw(7);
        for (uint32_t t = 0; t < count; ++t) {
            if (draw(6) == 0) tiles[t] = {int32_t(gen()), int32_t(gen())};
            else tiles[t] = {x0 + int32_t(draw(6)), z0 + int32_t(draw(6))};
        }
        for (uint32_t t = count; t < 8; ++t) tiles[t] = {0x5e5e5e5e, 0x5e5e5e5e};
        gW.salt = uint32_t(gen());
        gW.queryWrites = draw(4) != 0;
        gW.queryAnswer = kAnswers[draw(4)];
        gW.refused = draw(3) == 0 ? int(draw(3)) : -1;
        const std::vector<uint8_t> before(gSkirt, gSkirt + sizeof gSkirt);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            Begin();
            nTSSG::SkirtVectorSpan span{tiles, tiles + count, tiles + 8};
            uint32_t outCell = 0x5e5e5e5eu;
            AddRange(&outCell, 4, 0xd7100000u);
            void *const name = &F(kName);
            ctx.Mark(side ? "ours" : "original");
            const bool result = side == 0 ? original(gSkirt, &span, name, reinterpret_cast<void **>(&outCell))
                                          : reinterpret_cast<cLotSkirt *>(gSkirt)->BuildTileMesh(
                                                &span, static_cast<cIGZString *>(name), reinterpret_cast<void **>(&outCell));
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xeeee);
            b.push_back(result);
            b.push_back(fwfx::gCreates);
            b.push_back(NormOut(outCell));
            CaptureFakes(b);
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4) b.push_back(Get(i));
            b.push_back(span.mBegin == tiles), b.push_back(span.mEnd == tiles + count);
            for (const auto &t : tiles) b.push_back(uint32_t(t.x)), b.push_back(uint32_t(t.z));
        }
        if (!Same(ctx, outcome[0], outcome[1], "tile mesh", seed)) return;
    }
}

} // namespace tilemesh

// ---- SetUpMaterial (0x2fbb40) ----
//
// LotSkirt_SetUpMaterial: the material from the director framework's factory (tests/sg_framework_factory_fakes.h; a
// refused create faults, ORIGINAL-BUG in the source, left out). The lot terrain (+0xe4): slot 28 answers a string fake
// whose slot 7 (length) and slot 6 (characters) are logged in their order; the length may be shorter than the
// characters, zero, or cover embedded NULs. When that text is empty: the skirt terrain's (+0xf0) slot 28 (logs the key's
// offset in the skirt, the vector's three incoming words and the count) fills the kinds vector with 0-3 bytes in a test
// block (registered; the allocator service fake at 0x10c95d4 logs its free), slot 32 logs the kind's low byte (the
// original's upper three are stale) and writes a text or nothing into the out string (through the string's own vtable,
// the game's cRZString, so both sides run the same code), the lot terrain's slot 27 logs the string it gets. When still
// empty: the world DB cell 0x10cc45c holds the world fake, or is empty and the service object 0x10c9378's slot 5
// acquires it (counted, then released); its slot 35 object's slot 40 writes a text or nothing. Every out string is
// logged as the same pointer as the first or not, with its text. The prefix string 0xffef00 is built per side with an
// empty, short, 15-, 16- or long text; the material and flagged material names (+0x78 / +0x98) start with random texts
// (heap or inline). The material manager (GetCachedQueriedObject 0xae8900, stood in on both sides) is a fake or none.
// Compared: the event log (the material's name, definition and property texts by bytes), every fake's count, both
// names' sizes, capacities and bytes, every other skirt word, the prefix string afterwards and the world cell.
namespace material {

using namespace svcfx;
using nTSSG::cLotSkirt;

enum : unsigned { kFw, kMaterial, kManager, kLot, kLotName, kSkirtTerrain, kWorld, kTextures, kService, kAlloc };
constexpr uint32_t evManager = 0x7a520001u, evText = 0x7a520002u, evKinds = 0x7a520003u, evKind = 0x7a520004u,
                   evOut = 0x7a520005u, evAcquire = 0x7a520006u;

struct World {
    std::string lotText; // the lot terrain string's characters; its length answers lotLength
    uint32_t lotLength;
    uint32_t kindCount; // 0: the kinds list stays empty
    uint8_t kinds[8];
    bool kindWrites;
    std::string kindText;
    bool worldWrites;
    std::string worldText;
    bool managerSet;
    bool cellSet;
};
World gW;
const void *gOut;
alignas(4) uint8_t gKinds[8];

uint32_t HashBytes(const char *s, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) h = (h ^ uint8_t(s[i])) * 16777619u;
    return h;
}
void LogText(const std::string &s) { Ev(evText), Ev(uint32_t(s.size())), Ev(HashBytes(s.data(), s.size())); }
void LogCString(uint32_t word)
{
    const char *s = reinterpret_cast<const char *>(uintptr_t(word));
    Ev(evText), Ev(uint32_t(std::strlen(s))), Ev(Hash(s));
}
// An out string (a cRZString on the caller's stack): the same as the first one seen or not, and its text.
void LogOut(uint32_t word)
{
    const void *p = reinterpret_cast<const void *>(uintptr_t(word));
    if (!gOut) gOut = p;
    Ev(evOut), Ev(p == gOut);
    LogText(static_cast<const cRZString *>(p)->mString);
}
void Write(uint32_t word, const std::string &text)
{
    reinterpret_cast<cIGZString *>(uintptr_t(word))->FromChar(text.data(), uint32_t(text.size()));
}

uint32_t LotSetTexture(Obj *, uint32_t *a) // slot 27 (string)
{
    LogOut(a[0]);
    return 0;
}
uint32_t SkirtKinds(Obj *, uint32_t *a) // slot 28 (key, vector *, count)
{
    auto *v = reinterpret_cast<uint32_t *>(uintptr_t(a[1]));
    Ev(evKinds), Ev(a[0] - P(gSkirt)), Ev(v[0]), Ev(v[1]), Ev(v[2]), Ev(a[2]);
    if (gW.kindCount) {
        std::memcpy(gKinds, gW.kinds, sizeof gKinds);
        v[0] = P(gKinds), v[1] = P(gKinds + gW.kindCount), v[2] = P(gKinds + sizeof gKinds);
    }
    return 0;
}
uint32_t SkirtKindTexture(Obj *, uint32_t *a) // slot 32 (kind byte, out string)
{
    Ev(evKind), Ev(a[0] & 0xff);
    LogOut(a[1]);
    if (gW.kindWrites) Write(a[1], gW.kindText);
    return 0;
}
uint32_t WorldTexture(Obj *, uint32_t *a) // the textures object's slot 40 (out string)
{
    LogOut(a[0]);
    if (gW.worldWrites) Write(a[0], gW.worldText);
    return 0;
}
uint32_t Acquire(Obj *, uint32_t *a) // the service object's slot 5 (service, iid, out)
{
    Ev(evAcquire);
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &F(kWorld);
    ++F(kWorld).refs;
    return 1;
}
uint32_t LogName(Obj *, uint32_t *a)
{
    LogCString(a[0]);
    return 0;
}
uint32_t LogProperty(Obj *, uint32_t *a)
{
    LogCString(a[0]), LogCString(a[1]);
    return 0;
}
void *__cdecl StandManager()
{
    Ev(evManager);
    return gW.managerSet ? &F(kManager) : nullptr;
}

void Begin()
{
    ResetAll();
    gEv.reserve(1 << 12);
    gOut = nullptr;
    fwfx::Start(kFw);
    fwfx::Register(0x49596978, kMaterial);
    F(kMaterial).Set(10, "x", 0u, &LogName);
    F(kMaterial).Set(12, "x", 0u, &LogName);
    F(kMaterial).Set(13, "xx", 0u, &LogProperty);
    F(kManager).Set(23, "pd", 0u);
    F(kLot).Set(28, 0, P(&F(kLotName)));
    F(kLot).Set(27, "x", 0u, &LotSetTexture);
    F(kLotName).Set(7, 0, gW.lotLength);
    F(kLotName).Set(6, 0, P(gW.lotText.data()));
    F(kSkirtTerrain).Set(28, "xxx", 0u, &SkirtKinds);
    F(kSkirtTerrain).Set(32, "xx", 0u, &SkirtKindTexture);
    F(kWorld).Set(35, 0, P(&F(kTextures)));
    F(kTextures).Set(40, "x", 0u, &WorldTexture);
    F(kService).Set(5, "ddx", 0u, &Acquire);
    F(kAlloc).Set(4, "p", 0u);
    AddRange(gKinds, sizeof gKinds, 0xd7200000u);
}

std::string DrawText(std::mt19937 &gen)
{
    static const uint32_t kLengths[] = {0, 1, 5, 15, 16, 17, 31, 40};
    const uint32_t n = kLengths[gen() % std::size(kLengths)];
    std::string s;
    for (uint32_t i = 0; i < n; ++i) s.push_back(char('a' + gen() % 26));
    if (n > 2 && gen() % 6 == 0) s[gen() % n] = '\0'; // an embedded NUL
    return s;
}

std::string *At(uint32_t offset) { return reinterpret_cast<std::string *>(gSkirt + offset); }
void PushString(Blob &b, const std::string &s)
{
    b.push_back(uint32_t(s.size())), b.push_back(uint32_t(s.capacity()));
    for (size_t i = 0; i < s.size(); i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, s.data() + i, s.size() - i < 4 ? s.size() - i : 4);
        b.push_back(w);
    }
}

using Fn = void(__thiscall *)(void *);

DIFF_TEST(LotSkirt_SetUpMaterial, 0x2fbb40)
{
    Globals globals;
    globals.Set(0x10c9378, &F(kService));
    globals.Set(0x10c95d4, &F(kAlloc));
    globals.SetWord(0x10c95d8, 0x80000000u);
    globals.Set(0x10cc45c, nullptr);
    shape::StandIn manager(0xae8900, &GetCachedQueriedObject, &StandManager);
    auto *const prefix = GameAddress<cRZString>(0xffef00);
    uint8_t prefixBytes[sizeof(cRZString)];
    std::memcpy(prefixBytes, prefix, sizeof prefixBytes);
    const Fn original = ctx.Original<Fn>(0x2fbb40);
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fbb40u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        FillSkirt(gen);
        Put(0xe4, P(&F(kLot)));
        Put(0xf0, P(&F(kSkirtTerrain)));
        // The lot terrain's text: often empty (the other sources' paths), its length all of it, part of it or 0.
        gW.lotText = draw(3) == 0 ? DrawText(gen) : std::string(draw(2) ? "" : "xyz");
        gW.lotLength = uint32_t(gW.lotText.size());
        if (gW.lotLength && draw(3) == 0) gW.lotLength = draw(gW.lotLength + 1);
        gW.kindCount = draw(3) == 0 ? 0 : 1 + draw(3);
        for (uint8_t &k : gW.kinds) k = uint8_t(gen());
        gW.kindWrites = draw(4) != 0;
        gW.kindText = draw(4) == 0 ? std::string() : DrawText(gen);
        gW.worldWrites = draw(5) != 0;
        gW.worldText = DrawText(gen);
        gW.managerSet = draw(4) != 0;
        gW.cellSet = draw(3) != 0;
        // 0xffef00 is initialized once at startup (StaticInitRZStrings slot 187) to "lotSkirt_Plain" and never written.
        const std::string prefixText = "lotSkirt_Plain";
        const std::string plainText = DrawText(gen), flaggedText = DrawText(gen);
        const std::vector<uint8_t> before(gSkirt, gSkirt + sizeof gSkirt);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            ::new (At(0x7c)) std::string(plainText);
            ::new (At(0x9c)) std::string(flaggedText);
            ::new (&prefix->mString) std::string(prefixText);
            *GameAddress<void *>(0x10cc45c) = gW.cellSet ? &F(kWorld) : nullptr;
            Begin();
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(gSkirt);
            else reinterpret_cast<cLotSkirt *>(gSkirt)->SetUpMaterial();
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xeeee);
            b.push_back(fwfx::gCreates);
            b.push_back(NormOut(*GameAddress<uint32_t>(0x10cc45c)));
            CaptureFakes(b);
            PushString(b, *At(0x7c));
            PushString(b, *At(0x9c));
            PushString(b, prefix->mString);
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4)
                if ((i < 0x7c || i >= 0x94) && (i < 0x9c || i >= 0xb4)) b.push_back(Get(i));
            At(0x7c)->~basic_string();
            At(0x9c)->~basic_string();
            prefix->mString.~basic_string();
        }
        if (!Same(ctx, outcome[0], outcome[1], "material", seed)) break;
    }
    std::memcpy(prefix, prefixBytes, sizeof prefixBytes);
}

} // namespace material

// ---- BuildRoadMesh (0x2fa4c0) ----
//
// LotSkirt_BuildRoadMesh: the same framework factory and builder fakes as the tile mesh; the node, the mesh builder,
// the bounding volume builder or the shape may be refused alone (the reference node's refusal faults: ORIGINAL-BUG in
// the source, left out). The road tiles (+0x6c) are 0-7 tiles near a small rectangle (sometimes anywhere), keys from a
// small set (0 among them, runs and repeats), eight random texture coordinate words each. The rectangles (+0x34 /
// +0x44) lie around them (EdgeWeight 0x2fae40 runs for real). Stood in on both sides: Sample 0x2fb310 (logs self, x and
// z; writes three float words from a hash, or, on some seeds, nothing after the first tile, so the corners carry over).
// TriangleNormal 0x2a5900 runs for real (the original's on its side, ours on ours). The road material (+0xb8) is a
// cRZString on the game's vtable with a random text (empty, inline, heap, an embedded NUL). The mesh builder logs every
// call with its words and the group names' texts; the shape logs AddPart and each BindMaterial's two texts. Compared:
// the result, the event log, every fake's count, every skirt word, the road material's text and the road tiles.
namespace roadmesh {

using namespace svcfx;
using nTSSG::cLotSkirt;

enum : unsigned { kFw, kNode, kMesh, kMeshU, kBounds, kBoundsU, kShape, kRef, kGroup };
constexpr uint32_t evSample = 0x7a530001u, evWords = 0x7a530002u, evName = 0x7a530003u, evBind = 0x7a530004u;

struct World {
    uint32_t salt;
    bool stale; // Sample writes nothing after the first tile's corners
    int refused; // create 0-3 refused, or -1
};
World gW;
uint32_t gSamples;

uint32_t Quiet(Obj *, uint32_t *) { return 0; }
template <unsigned N> uint32_t LogWords(Obj *, uint32_t *a)
{
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evWords);
    for (unsigned i = 0; i < N; ++i) Ev(w[i]);
    return 0;
}
void LogC(uint32_t word)
{
    const char *s = reinterpret_cast<const char *>(uintptr_t(word));
    Ev(uint32_t(std::strlen(s))), Ev(Hash(s));
}
uint32_t LogName(Obj *, uint32_t *a)
{
    Ev(evName), LogC(a[0]);
    return 0;
}
uint32_t LogBind(Obj *, uint32_t *a) // the shape's slot 34 (material, subset)
{
    Ev(evBind), LogC(a[0]), LogC(a[1]), Ev(a[0] == a[1]);
    return 0;
}

void __fastcall StandSample(void *self, void *, int32_t x, int32_t z, float *out)
{
    Ev(evSample), Ev(self == gSkirt), Ev(uint32_t(x)), Ev(uint32_t(z));
    if (gW.stale && gSamples++ >= 4) return;
    auto *w = reinterpret_cast<uint32_t *>(out);
    for (uint32_t k = 0; k < 3; ++k) w[k] = FloatOf(Mix(gW.salt, Mix(uint32_t(x) * 3 + k, uint32_t(z))));
}

void Begin()
{
    ResetAll();
    gEv.reserve(1 << 14);
    gSamples = 0;
    fwfx::Start(kFw);
    fwfx::Register(0x7ba3838c, kNode);
    fwfx::Register(0x9bffc10d, kMesh, kMeshU);
    fwfx::Register(0x1cfeceb8, kBounds, kBoundsU);
    fwfx::Register(0xfc6eb1f7, kShape);
    fwfx::Register(0x65245517, kRef);
    if (gW.refused >= 0) fwfx::Refuse(unsigned(gW.refused));
    F(kNode).Set(32, "p", 0u);
    Obj &mesh = F(kMesh);
    mesh.Set(0, "d", 0u);
    mesh.Set(1, 0, 0u, &Quiet); // Finish (the face's slot 1, not AddRef)
    mesh.Set(9, "x", 0u, &LogWords<3>);
    mesh.Set(10, "x", 0u, &LogWords<3>);
    mesh.Set(11, "xd", 0u, &LogWords<2>);
    mesh.Set(12, "xd", 0u, &LogWords<4>);
    mesh.Set(27, "x", 0u, &LogName);
    mesh.Set(28, 0, 0u);
    mesh.Set(29, 0, 0u);
    mesh.Set(35, "d", 0u);
    mesh.Set(36, "d", 0u);
    mesh.Set(37, "dd", 0u);
    mesh.Set(38, "dd", 0u);
    fwfx::VirtualBaseFace(kMesh, kMeshU);
    fwfx::VirtualBaseFace(kBounds, kBoundsU);
    F(kShape).Set(41, "pd", 0u);
    F(kShape).Set(34, "xx", 0u, &LogBind);
    F(kRef).Set(94, "p", 0u);
    F(kGroup).Set(45, "p", 0u);
}

std::string DrawText(std::mt19937 &gen)
{
    static const uint32_t kLengths[] = {0, 1, 5, 15, 16, 17, 31, 40};
    const uint32_t n = kLengths[gen() % std::size(kLengths)];
    std::string s;
    for (uint32_t i = 0; i < n; ++i) s.push_back(char('a' + gen() % 26));
    if (n > 2 && gen() % 6 == 0) s[gen() % n] = '\0';
    return s;
}

std::string *At(uint32_t offset) { return reinterpret_cast<std::string *>(gSkirt + offset); }

using Fn = bool(__thiscall *)(void *);

DIFF_TEST(LotSkirt_BuildRoadMesh, 0x2fa4c0)
{
    Globals globals;
    shape::StandIn sample(0x2fb310, &cLotSkirt::Sample, &StandSample);
    const Fn original = ctx.Original<Fn>(0x2fa4c0);
    static const uint32_t kKeys[] = {0, 1, 2, 7, 0x80000000u, 0xffffffffu};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fa4c0u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        FillSkirt(gen);
        const int32_t x0 = int32_t(draw(9)) - 4, z0 = int32_t(draw(9)) - 4;
        const int32_t rect[4] = {x0, z0, x0 + int32_t(draw(7)), z0 + int32_t(draw(7))};
        for (uint32_t i = 0; i < 4; ++i) Put(0x34 + i * 4, uint32_t(rect[i]));
        for (uint32_t i = 0; i < 4; ++i)
            Put(0x44 + i * 4, draw(3) == 0 ? uint32_t(gen()) : uint32_t(rect[i] + (draw(2) ? (i < 2 ? 1 : -1) : 0)));
        Put(0xb8, P(GameAddress<uint8_t>(cRZString::kVTable)));
        Put(0xd4, 0);
        Put(0xe8, P(&F(kGroup)));
        cLotSkirt::RoadTile tiles[8];
        const uint32_t count = draw(5) == 0 ? 0 : 1 + draw(7);
        uint32_t key = kKeys[draw(std::size(kKeys))];
        for (uint32_t t = 0; t < 8; ++t) {
            auto &tile = tiles[t];
            if (t >= count) {
                std::memset(&tile, 0x5e, sizeof tile);
                continue;
            }
            if (draw(8) == 0) tile.x = int32_t(gen()), tile.z = int32_t(gen());
            else tile.x = x0 + int32_t(draw(8)) - 1, tile.z = z0 + int32_t(draw(8)) - 1;
            if (t && draw(2)) key = kKeys[draw(std::size(kKeys))];
            tile.key = key;
            for (float &uv : tile.uv) {
                const uint32_t w = FloatOf(uint32_t(gen()));
                std::memcpy(&uv, &w, 4);
            }
        }
        gW.salt = uint32_t(gen());
        gW.stale = draw(5) == 0;
        gW.refused = draw(3) == 0 ? int(draw(4)) : -1;
        const std::string roadText = DrawText(gen);
        const std::vector<uint8_t> before(gSkirt, gSkirt + sizeof gSkirt);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            ::new (At(0xbc)) std::string(roadText);
            cLotSkirt::RoadTile copy[8];
            std::memcpy(copy, tiles, sizeof copy);
            Put(0x6c, P(copy)), Put(0x70, P(copy + count)), Put(0x74, P(copy + 8));
            Begin();
            ctx.Mark(side ? "ours" : "original");
            const bool result = side == 0 ? original(gSkirt) : reinterpret_cast<cLotSkirt *>(gSkirt)->BuildRoadMesh();
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xeeee);
            b.push_back(result);
            b.push_back(fwfx::gCreates);
            CaptureFakes(b);
            material::PushString(b, *At(0xbc));
            for (uint32_t i = 0; i < sizeof gSkirt; i += 4)
                if ((i < 0xbc || i >= 0xd4) && (i < 0x6c || i >= 0x78)) b.push_back(Get(i));
            b.push_back(Get(0x6c) == P(copy)), b.push_back(Get(0x70) == P(copy + count));
            b.push_back(Get(0x74) == P(copy + 8));
            const auto *w = reinterpret_cast<const uint32_t *>(copy);
            b.insert(b.end(), w, w + sizeof copy / 4);
            At(0xbc)->~basic_string();
        }
        if (!Same(ctx, outcome[0], outcome[1], "road mesh", seed)) return;
    }
}

} // namespace roadmesh

} // namespace lotskirtstages_test
