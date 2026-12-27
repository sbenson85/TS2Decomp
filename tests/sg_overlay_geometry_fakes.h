// The overlay geometries' shared fixture (scenegraph LTO1-LTO4; lanes 261113a / 261113b), in an anonymous namespace (one
// copy per including test file): tests/sg_overlay_geometry.cpp (the base and the lot skirt's) and
// tests/sg_overlay_geometry_kinds.cpp (the terrain's, the floor's and the neighbourhood terrain's). Build(seed,
// cells) resets every fake from the seed and points the image's caches at them; the Note* helpers log the object, the
// refs and the overlay table.
// fakes: the vertex format (11 GetStreamSize, 15 GetOffsetAny) and formats manager (3 BeginFormat, 5 EndFormat; both and
// every held object's Release log gHolder's members at the call), the declarations
// manager (3) and declarations (6 IsCreated), the device state (12 ApplyStateCommand, 13 SetTexture, 16-18), the device
// (32 DrawIndexedPrimitive), the graphic system (21, 24), four dynamic arrays (15 Lock, 16 Unlock (the buffer logged),
// 20 Reserve), the overlay node (10, 11 GetEntry over a real cTSOverlayTable, 14), two lot skirts (8-12), the bounds
// helper (4, 5) and the terrain data (gTerrain: 3 GetGrid over gTerrainGrid), the world DB (49 GetFloorVisibility, 52
// HasFloorOrGround, 58 GetDeckFoundation, 81 / 82 / 85 / 86), the wall partitions (gPartitions: 76 the tile list from
// gTiles), the state service (49 lighting, 64 the snow manager), the lighting (23, 29), the snow manager (gSnow: 9 the
// grid over gSnowGrid), the framework (gFramework, 0x10c9378: 5 GetSystemService) and the settings (gSettings: 9
// GetPropertyValue, "useSnowForShadows" from value[0]), the texture manager (23, 27) and texture (8), the allocator
// service (0x10c95d4), the game's operator new and deletes (GameHeap).
#pragma once

#include "code_patch.h"
#include "difftest.h"
#include "game/vtable.h"
#include "hook/hooks.h" // MemberAddress
#include "sgfx.h"
#include "test_helpers.h"

#include "sg/cTerrainOverlayGeometry.h"
#include "ts/cTSOverlayManager.h"
#include "rz/StaticGetters.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "simantics/ServiceRefVector.h"
#include "world/cWorldDB.h"

#include <array>
#include <bit>
#include <cfloat>
#include <climits>
#include <limits>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <optional>
#include <random>

namespace {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using nGZSceneGraph::cGeometryRenderContext;
using nTSSG::cLotSkirtOverlayGeometry;
using nTSSG::cTerrainOverlayGeometryBase;

constexpr uint32_t kObjectTag = 0x7d000000;
constexpr uint32_t kHeightsTag = 0x7e000000;
constexpr uint32_t kRecordsTag = 0x7c000000;
constexpr uint32_t kUsagePosition = 0x5b830781;
constexpr uint32_t kUsageTexture = 0xbb8307ab;
constexpr uint32_t kBufferSize = 0x10000;
constexpr uint32_t kCompared = 0x4000;
constexpr unsigned kMaxGrid = 16;
constexpr unsigned kMaxRecords = 10;

#define OG_UNKNOWN_SLOTS {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""}, {0, Ret::Int, true, "Release", ""}
#define U {0, Ret::Int, false, "", ""}
#define U2 U, U
#define U4 U2, U2
#define U8 U4, U4
#define U16 U8, U8
#define U32 U16, U16
#define T drawfx::kTestTable

inline constexpr Slot kFormatSlots[] = {OG_UNKNOWN_SLOTS, U8, {1, Ret::Int, true, "GetStreamSize", "u"}, U, U, U,
                                        {2, Ret::Int, true, "GetOffsetAny", "ub"}};
inline constexpr drawfx::Iface kFormat{"VertexFormat", 16, kFormatSlots, false, T};
inline constexpr Slot kFormatsSlots[] = {OG_UNKNOWN_SLOTS, {0, Ret::Int, true, "BeginFormat", ""},
                                         {4, Ret::Int, true, "AddElement", "uuuu"}, {1, Ret::Int, true, "EndFormat", "a"}};
inline constexpr drawfx::Iface kFormats{"VertexFormatsManager", 6, kFormatsSlots, false, T};
inline constexpr Slot kDeclsSlots[] = {OG_UNKNOWN_SLOTS, {3, Ret::Int, true, "GetDeclaration", "aaa"}};
inline constexpr drawfx::Iface kDecls{"VertexDeclarationsManager", 4, kDeclsSlots, false, T};
inline constexpr Slot kDeclSlots[] = {OG_UNKNOWN_SLOTS, U, U, U, {0, Ret::Int, true, "IsCreated", ""}};
inline constexpr drawfx::Iface kDecl{"VertexDeclaration", 7, kDeclSlots, false, T};
inline constexpr Slot kStateSlots[] = {OG_UNKNOWN_SLOTS, U8, U, {1, Ret::Int, true, "ApplyStateCommand", "a"},
                                       {2, Ret::Int, true, "SetTexture", "ua"}, U, U,
                                       {1, Ret::Int, true, "SetVertexDeclaration", "a"},
                                       {4, Ret::Int, true, "SetStreamSource", "uauu"}, {1, Ret::Int, true, "SetIndices", "a"}};
inline constexpr drawfx::Iface kState{"DeviceState", 19, kStateSlots, false, T};
inline constexpr Slot kDeviceSlots[] = {OG_UNKNOWN_SLOTS, U16, U8, U4, U,
                                        {6, Ret::Int, true, "DrawIndexedPrimitive", "uuuuuu"}};
inline constexpr drawfx::Iface kDevice{"Device", 33, kDeviceSlots, false, T};
inline constexpr Slot kArraySlots[] = {OG_UNKNOWN_SLOTS, U8, U4, {3, Ret::Int, true, "Lock", "uuu"},
                                       {0, Ret::Int, true, "Unlock", ""}, U, U, U, {2, Ret::Int, true, "Reserve", "uu"}};
inline constexpr drawfx::Iface kArray{"DynamicArray", 21, kArraySlots, false, T};
inline constexpr Slot kSystemSlots[] = {OG_UNKNOWN_SLOTS, U16, U2, {0, Ret::Int, true, "GetCurrentDeviceIndex", ""}, U, U,
                                        {1, Ret::Int, true, "GetDevice", "u"}};
inline constexpr drawfx::Iface kSystem{"GraphicSystem", 25, kSystemSlots, false, T};

inline constexpr Slot kNodeSlots[] = {OG_UNKNOWN_SLOTS, U4, U2, U, {0, Ret::Int, true, "GetEntryCount", ""},
                                      {2, Ret::Int, true, "GetEntry", "ua"}, U, U, {0, Ret::Int, true, "GetMode", ""}};
inline constexpr drawfx::Iface kNode{"OverlayNode", 15, kNodeSlots, false, T};
inline constexpr Slot kSkirtSlots[] = {OG_UNKNOWN_SLOTS, U4, U,
                                       {2, Ret::Int, true, "GetWorldOrigin", "aa"},
                                       {3, Ret::Int, true, "GetHeights", "aaa"},
                                       {1, Ret::Int, true, "LeavesLot", "R"},
                                       {3, Ret::Int, true, "GetRectHeightRange", "Raa"},
                                       {2, Ret::Int, true, "GetHeightRange", "aa"}};
inline constexpr drawfx::Iface kSkirt{"LotSkirt", 13, kSkirtSlots, false, T};
inline constexpr Slot kHelperSlots[] = {OG_UNKNOWN_SLOTS, U, {2, Ret::Int, true, "BoundCells", "W4a"},
                                        {1, Ret::Int, true, "Bound", "a"}};
inline constexpr drawfx::Iface kHelper{"OverlayBoundsHelper", 6, kHelperSlots, false, T};
inline constexpr Slot kWorldSlots[] = {OG_UNKNOWN_SLOTS, U32, U8, U4, U2,                         // 3-48
                                       {2, Ret::Int, true, "GetFloorVisibility", "W4a"}, U2,        // 49
                                       {3, Ret::Int, true, "HasFloorOrGround", "W4bb"}, U4, U,     // 52
                                       {1, Ret::Int, true, "GetDeckFoundation", "W4"}, U16, U4, U2, // 58
                                       {0, Ret::Int, true, "GetMinX", ""}, {0, Ret::Int, true, "GetMinY", ""}, U, U,
                                       {0, Ret::Int, true, "GetWidth", ""}, {0, Ret::Int, true, "GetHeight", ""}};
inline constexpr drawfx::Iface kWorld{"WorldDB", 87, kWorldSlots, false, T};
inline constexpr Slot kServiceSlots[] = {OG_UNKNOWN_SLOTS, U32, U8, U4, U2, {0, Ret::Int, true, "GetLighting", ""},
                                         U8, U4, U2, {0, Ret::Int, true, "GetSnowManager", ""}};
inline constexpr drawfx::Iface kService{"StateService", 65, kServiceSlots, false, T};
inline constexpr Slot kTerrainSlots[] = {OG_UNKNOWN_SLOTS, {5, Ret::Int, true, "GetGrid", "aaaaa"},
                                         {2, Ret::Int, true, "BoundCells", "W4a"}, {1, Ret::Int, true, "Bound", "a"}};
inline constexpr drawfx::Iface kTerrain{"TerrainData", 6, kTerrainSlots, false, T};
inline constexpr Slot kPartitionsSlots[] = {OG_UNKNOWN_SLOTS, U32, U32, U8, U, {3, Ret::Int, true, "GetTiles", "uau"}};
inline constexpr drawfx::Iface kPartitions{"WallPartitions", 77, kPartitionsSlots, false, T};
inline constexpr Slot kSnowSlots[] = {OG_UNKNOWN_SLOTS, U4, U2, {3, Ret::Int, true, "GetGrid", "aaa"}};
inline constexpr drawfx::Iface kSnow{"SnowManager", 10, kSnowSlots, false, T};
inline constexpr Slot kFrameworkSlots[] = {OG_UNKNOWN_SLOTS, U2, {3, Ret::Int, true, "GetSystemService", "uua"}};
inline constexpr drawfx::Iface kFramework{"Framework", 6, kFrameworkSlots, false, T};
inline constexpr Slot kSettingsSlots[] = {OG_UNKNOWN_SLOTS, U4, U2, {2, Ret::Int, true, "GetPropertyValue", "aa"}};
inline constexpr drawfx::Iface kSettings{"Settings", 10, kSettingsSlots, false, T};
inline constexpr Slot kLightingSlots[] = {OG_UNKNOWN_SLOTS, U16, U4, {0, Ret::Int, true, "GetName", ""}, U4, U,
                                          {1, Ret::Int, true, "GetColor", "a"}};
inline constexpr drawfx::Iface kLighting{"Lighting", 30, kLightingSlots, false, T};
inline constexpr Slot kTexturesSlots[] = {OG_UNKNOWN_SLOTS, U16, U4, {1, Ret::Int, true, "GetTexture", "u"}, U, U, U,
                                          {3, Ret::Int, true, "SamplerStates", "aaa"}};
inline constexpr drawfx::Iface kTextures{"TextureManager", 28, kTexturesSlots, false, T};
inline constexpr Slot kTextureSlots[] = {OG_UNKNOWN_SLOTS, U4, U, {1, Ret::Int, true, "GetDeviceTexture", "u"}};
inline constexpr drawfx::Iface kTexture{"Texture", 9, kTextureSlots, false, T};
inline constexpr Slot kPlainSlots[] = {OG_UNKNOWN_SLOTS};
inline constexpr drawfx::Iface kPlain{"DeviceTexture", 3, kPlainSlots, false, T};

static_assert(std::size(kDeviceSlots) == 33 && std::size(kArraySlots) == 21 && std::size(kSystemSlots) == 25);
static_assert(std::size(kNodeSlots) == 15 && std::size(kSkirtSlots) == 13 && std::size(kWorldSlots) == 87);
static_assert(std::size(kServiceSlots) == 65 && std::size(kLightingSlots) == 30 && std::size(kTexturesSlots) == 28);
static_assert(std::size(kTerrainSlots) == 6 && std::size(kPartitionsSlots) == 77 && std::size(kSnowSlots) == 10);
static_assert(std::size(kFrameworkSlots) == 6 && std::size(kSettingsSlots) == 10);
static_assert(std::size(kTextureSlots) == 9 && std::size(kStateSlots) == 19 && std::size(kFormatSlots) == 16);

#undef T
#undef OG_UNKNOWN_SLOTS
#undef U32
#undef U16
#undef U8
#undef U4
#undef U2
#undef U

enum : unsigned { kStride, kPosition, kTexcoordOffset }; // gFormat's value words (kTexcoordOffset 0 unless a floor test sets it)

Fake gFormat, gFormats, gDecls, gDeclPre, gDeclNew[4], gState, gDevice, gSystem, gArrays[4];
Fake gNode, gSkirts[2], gHelper, gHelper2, gWorld, gService, gLighting, gTextures, gTexture, gDeviceTexture;
uint8_t gBuffers[4][kBufferSize];
cGeometryRenderContext gContext;
unsigned gNextDecl;
float gHeights[2][(kMaxGrid + 2) * (kMaxGrid + 2)];
int32_t gGridWidth, gGridDepth;
std::optional<cTSOverlayTable> gTable;
const char *gLightName;
float gLightColor[3];

// The terrain's: its data's grid (three floats a point), the snow grid (ten floats a point, the position first), the wall
// partitions' tile list.
constexpr unsigned kTerrainGridFloats = 4096, kSnowGridFloats = 16384;
constexpr uint32_t kTerrainGridTag = 0x7b000000, kSnowGridTag = 0x7a000000;
constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x4bb0d269;
Fake gTerrain, gPartitions, gSnow, gFramework, gSettings;
float gTerrainGrid[kTerrainGridFloats];
float gTerrainTexcoords[kTerrainGridFloats]; // two floats a point (the floor's), filled by the floor's tests
constexpr uint32_t kTexcoordsTag = 0x79000000;
float gSnowGrid[kSnowGridFloats];
std::vector<nTSWorld::WorldTile> gTiles;

uint32_t Hash(const void *data, unsigned n)
{
    const uint8_t *const p = static_cast<const uint8_t *>(data);
    uint32_t h = 2166136261u;
    for (unsigned i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}
template <class T> T &At(uint32_t address) { return *reinterpret_cast<T *>(uintptr_t(address)); }

uint32_t FormatStreamSize(Fake &, const uint32_t *) { return gFormat.value[kStride]; }
uint32_t FormatOffset(Fake &, const uint32_t *a)
{
    return a[0] == kUsagePosition ? gFormat.value[kPosition] : a[0] == kUsageTexture ? gFormat.value[kTexcoordOffset] : 0x1234;
}
// The geometry whose members the held objects' Release and the formats manager log when called (null: they log nothing),
// so the order of a member's store against those calls shows: the format (+0x70), the declaration (+0x74), the helper
// (+0x8c), the node (+0x90) and, on a lot geometry (gHolderLot), the skirt (+0x9c).
const uint8_t *gHolder;
bool gHolderLot;
void NoteHolder(const char *label)
{
    if (!gHolder) return;
    const auto word = [](uint32_t at) { return drawfx::Ptr(At<void *>(P(gHolder) + at)); };
    drawfx::Note(label, {word(0x70), word(0x74), word(0x8c), word(0x90), gHolderLot ? word(0x9c) : 0u});
}
uint32_t HeldRelease(Fake &self, const uint32_t *)
{
    NoteHolder("release sees");
    return uint32_t(--self.refs);
}
uint32_t BeginFormat(Fake &self, const uint32_t *)
{
    NoteHolder("begin format sees");
    return self.ret[3];
}
uint32_t EndFormat(Fake &, const uint32_t *a)
{
    NoteHolder("end format sees");
    ++gFormat.refs;
    At<void *>(a[0]) = &gFormat;
    return 0;
}
// value[0]: answer a declaration (counted); value[1]: the result.
uint32_t GetDeclaration(Fake &self, const uint32_t *a)
{
    if (self.value[0]) {
        Fake &d = gDeclNew[gNextDecl++ & 3];
        ++d.refs;
        At<void *>(a[2]) = &d;
    }
    return self.value[1];
}
uint32_t IsCreated(Fake &self, const uint32_t *) { return self.value[0]; }
uint32_t CurrentIndex(Fake &self, const uint32_t *) { return self.value[0]; }
uint32_t GetDevice(Fake &, const uint32_t *) { return P(&gDevice); }

// A render state command, field by field (the header's +5 and each state's padding are never written by the original).
void NoteCommand(const char *label, const uint8_t *c)
{
    uint32_t vtable, w8, w10;
    uint16_t size;
    std::memcpy(&vtable, c, 4);
    std::memcpy(&size, c + 6, 2);
    std::memcpy(&w8, c + 8, 4);
    switch (c[4]) {
    case 0x1e: // filter: sampler, min, mag, anisotropy
        std::memcpy(&w10, c + 0x10, 4);
        drawfx::Note(label, {vtable, c[4], size, w8, c[0xc], c[0xd], w10});
        break;
    case 0x1f: // mip: sampler, mip filter, bias
        std::memcpy(&w10, c + 0x10, 4);
        drawfx::Note(label, {vtable, c[4], size, w8, c[0xc], w10});
        break;
    case 0xe: { // coordinates source: stage, source
        uint32_t source;
        std::memcpy(&source, c + 0xc, 4);
        drawfx::Note(label, {vtable, c[4], size, w8, source});
        break;
    }
    case 0xf: { // matrix: stage, sixteen floats
        drawfx::Call call;
        call.note = label;
        call.words = {vtable, c[4], size, w8};
        for (unsigned i = 0; i < 16; ++i) {
            uint32_t cell;
            std::memcpy(&cell, c + 0xc + 4 * i, 4);
            call.words.push_back(cell);
        }
        drawfx::gLog.push_back(std::move(call));
        break;
    }
    case 0x10: // transform type: stage, count, projected
        drawfx::Note(label, {vtable, c[4], size, w8, c[0xc], c[0xd]});
        break;
    case 0x1a: // colour
        drawfx::Note(label, {vtable, c[4], size, w8});
        break;
    default: drawfx::Note(label, {vtable, c[4], size, 0xbadu}); break;
    }
}
uint32_t ApplyState(Fake &, const uint32_t *a)
{
    NoteCommand("state command", reinterpret_cast<const uint8_t *>(uintptr_t(a[0])));
    return 0;
}

unsigned BufferOf(const Fake &self) { return unsigned(&self - gArrays); }
uint32_t Lock(Fake &self, const uint32_t *)
{
    std::memset(gBuffers[BufferOf(self)], 0xcd, kBufferSize);
    return P(gBuffers[BufferOf(self)]);
}
uint32_t Unlock(Fake &self, const uint32_t *)
{
    difftest::NotCounted bookkeeping;
    const uint8_t *const buffer = gBuffers[BufferOf(self)];
    drawfx::Call c;
    c.note = "buffer";
    c.words.resize(kCompared / 4 + 2);
    c.words[0] = BufferOf(self);
    std::memcpy(&c.words[1], buffer, kCompared);
    c.words[kCompared / 4 + 1] = Hash(buffer + kCompared, kBufferSize - kCompared);
    drawfx::gLog.push_back(std::move(c));
    return 0;
}
uint32_t Reserve(Fake &self, const uint32_t *) { return self.value[0]++; }

// The node: value[0] the entry count, value[1] the mode, value[2] the built byte handed out.
uint32_t NodeEntryCount(Fake &self, const uint32_t *) { return self.value[0]; }
uint32_t NodeMode(Fake &self, const uint32_t *) { return self.value[1]; }
uint32_t NodeEntry(Fake &self, const uint32_t *a)
{
    if (a[1]) At<uint8_t>(a[1]) = uint8_t(self.value[2]);
    const size_t n = gTable->mRecords.size();
    return n ? P(&gTable->mRecords[a[0] % n]) : 0;
}

// A skirt: value[0] / [1] the origin, [2] heights handed out (0: null), [3] the rect range's shape, [4] / [5] the whole
// range, [6] which height grid.
uint32_t SkirtOrigin(Fake &self, const uint32_t *a)
{
    At<int32_t>(a[0]) = int32_t(self.value[0]);
    At<int32_t>(a[1]) = int32_t(self.value[1]);
    return 0x5a5a5a5a;
}
uint32_t SkirtHeights(Fake &self, const uint32_t *a)
{
    At<float *>(a[0]) = self.value[2] ? gHeights[self.value[6]] : nullptr;
    At<int32_t>(a[1]) = gGridWidth;
    At<int32_t>(a[2]) = gGridDepth;
    return 0x5a5a5a5a;
}
uint32_t SkirtLeaves(Fake &self, const uint32_t *a)
{
    static const uint32_t answers[] = {0, 1, 0x100, 0xffffff01u, 0x5a5a5a00u, 1};
    return answers[(Hash(&At<float>(a[0]), 16) ^ self.value[3]) % 6];
}
uint32_t SkirtRectRange(Fake &self, const uint32_t *a)
{
    const uint32_t h = Hash(&At<float>(a[0]), 16) ^ self.value[3];
    if (h & 8) {
        At<float>(a[1]) = std::bit_cast<float>(self.value[4]) - float(h & 7);
        At<float>(a[2]) = std::bit_cast<float>(self.value[5]) + float(h >> 29);
    }
    static const uint32_t answers[] = {1, 1, 0, 0x100, 0xffffff01u};
    return answers[(h >> 4) % 5];
}
uint32_t SkirtRange(Fake &self, const uint32_t *a)
{
    At<float>(a[0]) = std::bit_cast<float>(self.value[4]);
    At<float>(a[1]) = std::bit_cast<float>(self.value[5]);
    return 0x5a5a5a5a;
}

// The helper: six floats from value[0..5] (plus the cells' sum for slot 4).
uint32_t HelperCells(Fake &self, const uint32_t *a)
{
    const int32_t *const cells = &At<int32_t>(a[0]);
    float *const bound = &At<float>(a[1]);
    for (unsigned i = 0; i < 6; ++i) bound[i] = std::bit_cast<float>(self.value[i]) + float(cells[i % 4]);
    return 0;
}
uint32_t HelperBound(Fake &self, const uint32_t *a)
{
    float *const bound = &At<float>(a[0]);
    for (unsigned i = 0; i < 6; ++i) bound[i] = std::bit_cast<float>(self.value[i]);
    return 0;
}

uint32_t ServiceLighting(Fake &self, const uint32_t *) { return self.value[0] ? P(&gLighting) : 0; }
uint32_t LightingName(Fake &, const uint32_t *) { return P(gLightName); }
uint32_t LightingColor(Fake &, const uint32_t *a)
{
    std::memcpy(&At<float>(a[0]), gLightColor, sizeof gLightColor);
    return 0x5a5a5a5a;
}
uint32_t TexturesGet(Fake &, const uint32_t *) { return P(&gTexture); }
// The sampler states as the manager sees them, then changed (value[0] / [1]): what the code applies must be the changed ones.
uint32_t TexturesSampler(Fake &self, const uint32_t *a)
{
    uint8_t *const filter = &At<uint8_t>(a[0]);
    uint8_t *const mip = &At<uint8_t>(a[1]);
    NoteCommand("sampler filter", filter);
    NoteCommand("sampler mip", mip);
    if (self.value[0] & 1) filter[0xc] = uint8_t(self.value[0] >> 8);
    if (self.value[0] & 2) filter[0xd] = uint8_t(self.value[0] >> 16);
    if (self.value[0] & 4) std::memcpy(filter + 0x10, &self.value[1], 4);
    if (self.value[0] & 8) mip[0xc] = uint8_t(self.value[0] >> 24);
    if (self.value[0] & 16) std::memcpy(mip + 0x10, &self.value[1], 4);
    return 0;
}
uint32_t TextureDevice(Fake &, const uint32_t *) { return P(&gDeviceTexture); }

// The terrain data's grid: value[0] / [1] the column's and row's strides, [2] the unused word, [3] the texture
// coordinates' word when value[4] is 0 (a word, for the terrain, which does not read it), gTerrainTexcoords for 1, null
// for 2; value[5] 1 hands out a null grid (each written when asked for, as the data's are).
uint32_t TerrainGrid(Fake &self, const uint32_t *a)
{
    if (a[0]) At<const float *>(a[0]) = self.value[5] == 1 ? nullptr : gTerrainGrid;
    if (a[1]) At<uint32_t>(a[1]) = self.value[2];
    if (a[2])
        At<uint32_t>(a[2]) = self.value[4] == 0 ? self.value[3] : self.value[4] == 1 ? P(gTerrainTexcoords) : 0u;
    At<int32_t>(a[3]) = int32_t(self.value[0]);
    At<int32_t>(a[4]) = int32_t(self.value[1]);
    return 0x5a5a5a5a;
}

// The world's answers for a tile, from its words and value[0] (results with garbage high bytes: only al is read).
uint32_t TileHash(const uint32_t *a, uint32_t salt) { return Hash(&At<uint8_t>(a[0]), 16) ^ salt; }
uint32_t WorldFloorVisibility(Fake &self, const uint32_t *a)
{
    const uint32_t h = TileHash(a, self.value[0] * 3u + 1u);
    // Narrowing (lane 261208b): below 0x80. The world's GetFloorVisibility (0xd0e200) sets only bits 0-3, so how
    // BuildMasks (0x3b1a40) widens a byte with the top bit set is never seen.
    static const uint8_t visible[] = {0xf, 0x5, 0xa, 0x1, 0x8, 0x0, 0x7, 0x2, 0x43, 0x7f};
    At<uint8_t>(a[1]) = visible[(h >> 8) % 10];
    static const uint32_t answers[] = {1, 1, 1, 0, 0x100, 0xffffff01u};
    return answers[h % 6];
}
uint32_t WorldHasFloor(Fake &self, const uint32_t *a)
{
    static const uint32_t answers[] = {1, 1, 1, 0, 0x100, 0x5a5a5a01u};
    return answers[(TileHash(a, self.value[0] * 5u + 2u) ^ (a[1] & 0xff)) % 6]; // the mask is a byte
}
uint32_t WorldDeck(Fake &self, const uint32_t *a)
{
    static const uint32_t answers[] = {4, 4, 0, 3, 5, 0x104, 0xffffffffu};
    return answers[TileHash(a, self.value[0] * 7u + 3u) % 7];
}

// The wall partitions' tile list: gTiles, in a block of the side's own (freed through the allocator service).
uint32_t PartitionTiles(Fake &, const uint32_t *a)
{
    auto *const list = &At<ServiceBlockVector>(a[1]);
    if (gTiles.empty()) return 0;
    const size_t bytes = gTiles.size() * sizeof(nTSWorld::WorldTile);
    void *const block = ::operator new(bytes + 32);
    std::memcpy(block, gTiles.data(), bytes);
    list->mFirst = block;
    list->mLast = static_cast<uint8_t *>(block) + bytes;
    list->mEnd = static_cast<uint8_t *>(block) + bytes + 32;
    return 0;
}

// ServiceBlockVector::FreeBlock (0x195720) on both sides: the list's block logged (as a heap block of the side's) and
// freed, the pointers cleared.
void __fastcall FreeTiles(ServiceBlockVector *list, void *)
{
    drawfx::Note("free tiles", {drawfx::Ptr(list->mFirst), list->mFirst ? uint32_t(static_cast<uint8_t *>(list->mLast) -
                                                                                     static_cast<uint8_t *>(list->mFirst))
                                                                         : 0u});
    ::operator delete(list->mFirst);
    list->mFirst = list->mLast = list->mEnd = nullptr;
}

uint32_t ServiceSnow(Fake &, const uint32_t *) { return P(&gSnow); }
// The snow grid: value[0] / [1] the column's and row's strides.
uint32_t SnowGrid(Fake &self, const uint32_t *a)
{
    if (a[0]) At<const float *>(a[0]) = gSnowGrid;
    At<int32_t>(a[1]) = int32_t(self.value[0]);
    At<int32_t>(a[2]) = int32_t(self.value[1]);
    return 0x5a5a5a5a;
}

// The framework's settings service (counted); value[0] answers it at all.
uint32_t FrameworkService(Fake &self, const uint32_t *a)
{
    drawfx::Note("service asked", {a[0], a[1]});
    if (!self.value[0]) return 0;
    ++gSettings.refs;
    At<void *>(a[2]) = &gSettings;
    return 1;
}
// The settings' value: the key's text logged, value[0] the byte written to the any (+4), value[1] the result.
uint32_t SettingsValue(Fake &self, const uint32_t *a)
{
    const GZServiceString &key = At<GZServiceString>(a[0]);
    drawfx::Note("settings key", {uint32_t(key.size()), Hash(key.c_str(), unsigned(key.size() + 1))});
    At<uint8_t>(a[1] + 4) = uint8_t(self.value[0]);
    return self.value[1];
}

void *__fastcall AllocAllocate(void *, void *, uint32_t size) { return ::operator new(size); }
void __fastcall AllocFree(void *, void *, void *block) { ::operator delete(block); }
void *gAllocVT[8];
struct {
    void **vtable = gAllocVT;
} gAlloc;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameSizedDelete(void *p, size_t) { ::operator delete(p); }
void __cdecl GameDelete(void *p) { ::operator delete(p); }
void *__cdecl WorldDB() { return &gWorld; }

template <class T> T Pick(std::mt19937 &rng, const T *list, unsigned n) { return list[rng() % n]; }
float Wild(std::mt19937 &rng)
{
    static const float kList[] = {0, -0.0f, 1, -1, 0.5f, 2, 10, 5, 1e-7f, 1e30f, -1e30f, 3.1415927f, 100, 0.25f};
    if (rng() % 4 == 0) return Pick(rng, kList, unsigned(std::size(kList)));
    return float(int32_t(rng() % 16001) - 8000) / 64.0f;
}
float Unit(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return 0.0f;
    case 1: return 1.0f;
    case 2: return Pick(rng, std::array<float, 6>{-0.5f, 1.5f, 2.0f, -1.0f, 0.999f, 1e-3f}.data(), 6);
    default: return float(rng() % 1025) / 1024.0f;
    }
}

// The original's rounding (the 1.5 * 2^23 bias), to keep the world's lot area inside the grid.
int32_t RoundLikeGame(float v) { return std::bit_cast<int32_t>(v + 12582912.0f) - 0x4b400000; }

void MakeRecord(cTSOverlayRecord &r, std::mt19937 &rng)
{
    std::memset(&r, 0, sizeof r);
    auto cell = [&](int32_t limit) { return int32_t(rng() % uint32_t(limit)); };
    const int32_t x0 = cell(gGridWidth), z0 = cell(gGridDepth);
    int32_t x1 = x0 + cell(gGridWidth - x0), z1 = z0 + cell(gGridDepth - z0);
    switch (rng() % 8) {
    case 0: x1 = x0; break;                                      // no width
    case 1: std::swap(x1, x1), r.mCells[0] = 0; break;
    default: break;
    }
    r.mCells[0] = x0;
    r.mCells[1] = z0;
    r.mCells[2] = x1;
    r.mCells[3] = z1;
    if (rng() % 10 == 0) { // both ranges reversed: a positive product, nothing drawn
        r.mCells[0] = x1;
        r.mCells[2] = x0;
        r.mCells[1] = z1;
        r.mCells[3] = z0;
    }
    for (float &v : r.mRect) v = Wild(rng);
    for (float &v : r.mMatrix) v = Wild(rng);
    for (float &v : r.mTextureMatrix) v = Wild(rng);
    r.mColor = rng();
    r.mTexture = rng() % 4 ? rng() % 16 : rng();
    r.mDraw = uint8_t(rng());
    static const uint16_t flags[] = {0, 1, 2, 3, 0xfffe, 0x8002};
    r.mFlags = Pick(rng, flags, 6);
    r.mLayer = uint16_t(rng() % 4 ? rng() % 4 : rng());
    r.mKey = rng();
    static const uint8_t active[] = {0, 1, 1, 1, 0, 2, 0x80};
    r.mActive = Pick(rng, active, 7);
}

void ResetFakes(std::mt19937 &rng)
{
    gFormat.Reset<kFormat>(700);
    gFormats.Reset<kFormats>(701);
    gDecls.Reset<kDecls>(702);
    gDeclPre.Reset<kDecl>(703);
    for (unsigned i = 0; i < 4; ++i) gDeclNew[i].Reset<kDecl>(704 + i);
    gState.Reset<kState>(710);
    gDevice.Reset<kDevice>(711);
    gSystem.Reset<kSystem>(712);
    for (unsigned i = 0; i < 4; ++i) gArrays[i].Reset<kArray>(720 + i);
    gNode.Reset<kNode>(730);
    gSkirts[0].Reset<kSkirt>(731);
    gSkirts[1].Reset<kSkirt>(732);
    gHelper.Reset<kHelper>(733);
    gHelper2.Reset<kHelper>(740);
    gWorld.Reset<kWorld>(734);
    gService.Reset<kService>(735);
    gLighting.Reset<kLighting>(736);
    gTextures.Reset<kTextures>(737);
    gTexture.Reset<kTexture>(738);
    gDeviceTexture.Reset<kPlain>(739);
    gNextDecl = 0;

    gFormat.On(11, &FormatStreamSize);
    gFormat.On(15, &FormatOffset);
    static const uint32_t strides[] = {12, 12, 16, 20, 24, 32};
    gFormat.value[kStride] = Pick(rng, strides, 6);
    gFormat.value[kPosition] = 4 * (rng() % ((gFormat.value[kStride] - 12) / 4 + 1));
    gFormats.On(5, &EndFormat);
    gFormats.On(3, &BeginFormat);
    gHolder = nullptr;
    gHolderLot = false;
    for (Fake *held : {&gFormat, &gDeclPre, &gDeclNew[0], &gDeclNew[1], &gDeclNew[2], &gDeclNew[3], &gHelper, &gHelper2,
                       &gSkirts[0], &gSkirts[1]})
        held->On(2, &HeldRelease);
    gDecls.On(3, &GetDeclaration);
    gDecls.value[0] = rng() % 4 != 0;
    gDecls.value[1] = rng() % 3 != 0 ? 1 : 0x100;
    gDeclPre.On(6, &IsCreated);
    gDeclPre.value[0] = rng() % 2 ? 1 : 0x100;
    for (Fake &d : gDeclNew) d.On(6, &IsCreated), d.value[0] = rng() % 3 ? 1 : 0xffffff00u;
    gSystem.On(21, &CurrentIndex);
    gSystem.On(24, &GetDevice);
    gSystem.value[0] = rng() % 4;
    gState.On(12, &ApplyState);
    for (unsigned i = 0; i < 4; ++i) {
        gArrays[i].On(15, &Lock);
        gArrays[i].On(16, &Unlock);
        gArrays[i].On(20, &Reserve);
        gArrays[i].value[0] = 100 * i + rng() % 7;
        std::memset(gBuffers[i], 0xcd, kBufferSize);
    }

    gNode.On(10, &NodeEntryCount);
    gNode.On(11, &NodeEntry);
    gNode.On(14, &NodeMode);
    gNode.value[1] = rng() % 5;
    gNode.value[2] = rng() % 3 ? rng() % 2 : 0x80;

    gGridWidth = 1 + int32_t(rng() % kMaxGrid);
    gGridDepth = 1 + int32_t(rng() % kMaxGrid);
    const int32_t originX = int32_t(rng() % 2001) - 1000, originZ = int32_t(rng() % 2001) - 1000;
    for (unsigned s = 0; s < 2; ++s) {
        Fake &skirt = gSkirts[s];
        skirt.On(8, &SkirtOrigin);
        skirt.On(9, &SkirtHeights);
        skirt.On(10, &SkirtLeaves);
        skirt.On(11, &SkirtRectRange);
        skirt.On(12, &SkirtRange);
        skirt.value[0] = uint32_t(originX);
        skirt.value[1] = uint32_t(originZ);
        skirt.value[2] = rng() % 6 != 0;
        skirt.value[3] = rng();
        skirt.value[4] = std::bit_cast<uint32_t>(Wild(rng));
        skirt.value[5] = std::bit_cast<uint32_t>(Wild(rng));
        skirt.value[6] = s;
    }
    for (auto &grid : gHeights)
        for (float &h : grid) h = Wild(rng);

    gHelper.On(4, &HelperCells);
    gHelper.On(5, &HelperBound);
    for (unsigned i = 0; i < 6; ++i) gHelper.value[i] = std::bit_cast<uint32_t>(Wild(rng));

    // The world's lot area: inside the grid (the original writes the mask without a bound), sometimes empty or reversed,
    // its edges on and beside the rounding's ties.
    gWorld.Returns(81, uint32_t(originX));
    for (int tries = 0;; ++tries) {
        static const int32_t nudges[] = {0, 0, 1, -1, 4, -4, 5, -5, 6, 15, 25};
        const int32_t a = int32_t(rng() % uint32_t(gGridWidth + 1)), b = int32_t(rng() % uint32_t(gGridDepth + 1));
        const int32_t w = int32_t(rng() % uint32_t(gGridWidth + 1)), d = int32_t(rng() % uint32_t(gGridDepth + 1));
        const int32_t minX = originX + 10 * a + Pick(rng, nudges, 11), minY = originZ + 10 * b + Pick(rng, nudges, 11);
        int32_t width = 10 * w + Pick(rng, nudges, 11), height = 10 * d + Pick(rng, nudges, 11);
        if (rng() % 8 == 0) width = -width;
        const int32_t x0 = RoundLikeGame((float(minX) - float(originX)) / 10.0f);
        const int32_t z0 = RoundLikeGame((float(minY) - float(originZ)) / 10.0f);
        const int32_t x1 = RoundLikeGame(float(width) / 10.0f) + x0, z1 = RoundLikeGame(float(height) / 10.0f) + z0;
        const bool empty = x1 <= x0 || z1 <= z0;
        if (!empty && (x0 < 0 || z0 < 0 || x1 > gGridWidth || z1 > gGridDepth)) continue;
        gWorld.Returns(81, uint32_t(minX));
        gWorld.Returns(82, uint32_t(minY));
        gWorld.Returns(85, uint32_t(width));
        gWorld.Returns(86, uint32_t(height));
        break;
    }

    gService.On(49, &ServiceLighting);
    gService.value[0] = rng() % 4 != 0;
    gLighting.On(23, &LightingName);
    gLighting.On(29, &LightingColor);
    static const char *const names[] = {"neighborhood", "Neighborhood", "NEIGHB", "neig", "nei", "lot", "", "neigh"};
    gLightName = rng() % 8 ? names[rng() % 8] : nullptr;
    for (float &c : gLightColor) c = rng() % 4 ? Unit(rng) : Wild(rng);
    gTextures.On(23, &TexturesGet);
    gTextures.On(27, &TexturesSampler);
    gTextures.value[0] = rng() % 2 ? rng() : 0;
    gTextures.value[1] = rng();
    gTexture.On(8, &TextureDevice);

    std::memset(&gContext, 0, sizeof gContext);
    std::memset(&gContext.mView, 0xa5, sizeof gContext.mView);
    gContext.mView.mFlags = rng() % 2 ? rng() % 32 : rng();
    for (float &cell : gContext.mView.mMatrix) cell = Wild(rng);
    for (float &cell : gContext.mView.mOffset) cell = Wild(rng);
    gContext.mDevice = reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&gDevice);
    gContext.mState = reinterpret_cast<nGZGraphic4::cIDeviceState *>(&gState);
    gContext.mVertices = reinterpret_cast<nGZGraphic4::cIDynamicVertexArray *>(&gArrays[0]);
    gContext.mVerticesB = reinterpret_cast<nGZGraphic4::cIDynamicVertexArray *>(&gArrays[1]);
    gContext.mIndices = reinterpret_cast<nGZGraphic4::cIDynamicVertexArray *>(&gArrays[2]);
    gContext.mIndicesB = reinterpret_cast<nGZGraphic4::cIDynamicVertexArray *>(&gArrays[3]);
}

// The terrain's fakes (after the rest, so the lot's seeds draw what they did before). Strides and grids sized so every
// point and mask word a record's cells reach is inside them (the original reads them unchecked).
void ResetTerrainFakes(std::mt19937 &rng, drawfx::Cells &cells)
{
    gTerrain.Reset<kTerrain>(750);
    gPartitions.Reset<kPartitions>(751);
    gSnow.Reset<kSnow>(752);
    gFramework.Reset<kFramework>(753);
    gSettings.Reset<kSettings>(754);

    gTerrain.On(2, &HeldRelease);
    gTerrain.On(3, &TerrainGrid);
    gTerrain.On(4, &HelperCells);
    gTerrain.On(5, &HelperBound);
    gTerrain.value[0] = uint32_t(2 * (gGridDepth + 1) + rng() % 3); // a column's points (two a row)
    static const uint32_t rowStrides[] = {2, 2, 2, 1, 3, 0};
    gTerrain.value[1] = Pick(rng, rowStrides, 6);
    gTerrain.value[2] = rng();
    gTerrain.value[3] = rng();
    for (float &v : gTerrainGrid) v = rng() % 16 ? Wild(rng) : Pick(rng, std::array<float, 5>{
        std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(), -0.0f, FLT_MIN}.data(), 5);
    drawfx::AddRange(gTerrainGrid, sizeof gTerrainGrid, kTerrainGridTag);

    gSnow.On(9, &SnowGrid);
    static const uint32_t snowColumns[] = {2, 2, 1, 3};
    gSnow.value[0] = Pick(rng, snowColumns, 4);
    gSnow.value[1] = uint32_t(2 * gGridWidth + 1 + rng() % 3);
    for (float &v : gSnowGrid) v = rng() % 16 ? Wild(rng) : Pick(rng, std::array<float, 4>{
        std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -0.0f, -1e-38f}.data(), 4);
    drawfx::AddRange(gSnowGrid, sizeof gSnowGrid, kSnowGridTag);

    gService.On(64, &ServiceSnow);
    gWorld.On(49, &WorldFloorVisibility);
    gWorld.On(52, &WorldHasFloor);
    gWorld.On(58, &WorldDeck);
    gWorld.value[0] = rng();
    gPartitions.On(76, &PartitionTiles);

    gFramework.On(5, &FrameworkService);
    gFramework.value[0] = 1; // a missing settings service is dereferenced by the original (ORIGINAL-BUG in Render)
    gSettings.On(9, &SettingsValue);
    static const uint32_t snowBytes[] = {0, 0, 1, 0x80, 0xff};
    gSettings.value[0] = Pick(rng, snowBytes, 5);
    gSettings.value[1] = rng() % 2;
    cells.Set(0x10c9378, &gFramework);
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    std::mt19937 rng(seed * 2654435761u + 41u);
    gAllocVT[3] = reinterpret_cast<void *>(&AllocAllocate);
    gAllocVT[4] = reinterpret_cast<void *>(&AllocFree);
    cells.Set(0x10c95d4, &gAlloc); // the allocator service (GZServiceAllocator)
    cells.Set(0x10c95d8, uint32_t(INT_MIN));
    ResetFakes(rng);
    cells.Set(0x10caa24, &gFormats);  // the cached vertex formats manager
    cells.Set(0x10caa28, &gDecls);    // the cached vertex declarations manager
    cells.Set(0x10ca87c, &gSystem);   // the cached graphic system
    cells.Set(0x10cc458, &gService);  // the cached scene-graph state service
    cells.Set(0x10f8f94, &gTextures); // the cached texture manager

    gTable.emplace();
    const unsigned records = rng() % 8 ? 1 + rng() % kMaxRecords : 0;
    for (unsigned i = 0; i < records; ++i) {
        cTSOverlayRecord r;
        MakeRecord(r, rng);
        gTable->mRecords.push_back(r);
    }
    for (unsigned i = 0; i < records; ++i)
        if (!gTable->mRecords[i].mActive && rng() % 2) gTable->mFree.push_back(i);
    if (records) drawfx::AddRange(gTable->mRecords.data(), records * sizeof(cTSOverlayRecord), kRecordsTag);
    gNode.value[0] = rng() % 8 ? records : rng() % 4;
    drawfx::AddRange(gHeights, sizeof gHeights, kHeightsTag);
    ResetTerrainFakes(rng, cells);
}

// The object's words but the vtables: pointers as records, the set's head as present, the vector as its sizes and words,
// the rest as data.
void NoteObject(const char *label, const uint8_t *mem, size_t size)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = label;
    const uint32_t *const w = reinterpret_cast<const uint32_t *>(mem);
    for (unsigned at = 8; at < size; at += 4) {
        const uint32_t v = w[at / 4];
        switch (at) {
        case 0x44: case 0x4c: case 0x70: case 0x74: case 0x8c: case 0x90: case 0x9c: case 0xa0:
            c.words.push_back(drawfx::PointerAt(v, [at] { return "overlay geometry word " + std::to_string(at); }));
            break;
        case 0x94: c.words.push_back(v != 0); break;
        case 0xb4: {
            const uint32_t *const begin = reinterpret_cast<const uint32_t *>(uintptr_t(w[0xb4 / 4]));
            const uint32_t *const end = reinterpret_cast<const uint32_t *>(uintptr_t(w[0xb8 / 4]));
            const uint32_t *const cap = reinterpret_cast<const uint32_t *>(uintptr_t(w[0xbc / 4]));
            c.words.push_back(begin != nullptr);
            c.words.push_back(uint32_t(end - begin));
            c.words.push_back(uint32_t(cap - begin));
            for (const uint32_t *p = begin; p != end; ++p) c.words.push_back(*p);
            break;
        }
        case 0xb8: case 0xbc: break;
        default: c.words.push_back(v); break;
        }
    }
    drawfx::gLog.push_back(std::move(c));
}

void NoteRefs()
{
    drawfx::Note("refs", {uint32_t(gFormat.refs), uint32_t(gDeclPre.refs), uint32_t(gDeclNew[0].refs),
                          uint32_t(gDeclNew[1].refs), uint32_t(gDeclNew[2].refs), uint32_t(gDeclNew[3].refs),
                          uint32_t(gSkirts[0].refs), uint32_t(gSkirts[1].refs), uint32_t(gHelper.refs),
                          uint32_t(gNode.refs), uint32_t(gTexture.refs), uint32_t(gDeviceTexture.refs),
                          uint32_t(gHelper2.refs)});
}

void NoteTable()
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = "table";
    c.words.push_back(uint32_t(gTable->mRecords.size()));
    for (const cTSOverlayRecord &r : gTable->mRecords) c.words.push_back(r.mActive);
    c.words.push_back(0xfeed);
    for (const uint32_t index : gTable->mFree) c.words.push_back(index);
    drawfx::gLog.push_back(std::move(c));
}

using Adapters = nTSSG::cTerrainOverlayGeometryAdapters;
using CtorFn = void *(__fastcall *)(void *, void *);
using DtorFn = void(__fastcall *)(void *, void *);
using Fn0 = uint32_t(__fastcall *)(void *, void *);
using Fn1 = uint32_t(__fastcall *)(void *, void *, uint32_t);
using Fn2 = uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t);
using Fn3 = uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t);
using Fn4 = uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t);

// The image's function at `rva` on the original side, ours (an entry point of the hook table) on the other.
template <class Fn> Fn Pick2(difftest::Context &ctx, bool original, uint32_t rva, const void *ours)
{
    return original ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(const_cast<void *>(ours));
}
template <class F> const void *Code(F f) { return reinterpret_cast<const void *>(f); }

uint8_t *NewBlock(size_t size)
{
    uint8_t *const mem = static_cast<uint8_t *>(::operator new(size));
    std::memset(mem, 0xa5, size);
    drawfx::AddRange(mem, size, kObjectTag);
    return mem;
}

// The game's operator new and deletes, ours for the scope.
struct GameHeap {
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch sized{0x824624, reinterpret_cast<const void *>(&GameSizedDelete)};
    shape::CodePatch unsized{0x82540f, reinterpret_cast<const void *>(&GameDelete)};
};

void *ConstructLot(difftest::Context &ctx, bool original, uint8_t *mem)
{
    void *const geometry = Pick2<CtorFn>(ctx, original, 0x3ae3d0, Code(&Adapters::ConstructLot))(mem, nullptr);
    // Narrowing (lane 261208b): 0x3ae3d0 leaves the mask strides (+0xc0, +0xc4) unset, ours starts them at 0.
    if (original) std::memset(mem + 0xc0, 0, 8);
    return geometry;
}
void DeleteLot(difftest::Context &ctx, bool original, void *geometry)
{
    Pick2<Fn1>(ctx, original, 0x3aeab0, Code(&Adapters::DeletingDestructorLot))(geometry, nullptr, 0);
}

} // namespace
