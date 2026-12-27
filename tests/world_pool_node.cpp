// nTSSG::cPoolGeometryNode (lane 261207h, WL-B2b) against the original.
//
// Pool_Node: per seed, a node from the original factory 0x353970 and one from ours over the same little lot (pool rooms,
// their tiles, wall segments), then the same random operations through their vtables: Load (the build), Disturb, Update,
// MarkDirty, QueryInterface, GetTypeInfo, Write and the last Release. After each: the surface part, the height fields,
// the elements and bounds, the device locks, and the log of every service call.
// The services are the merged node's (tests/sg_merged_geometry_fakes.h). Stand-ins over both sides: the base node's
// ComputeBounds, AddGroup and CopyElement, the ground height 0x7dddc0 and the foundation query 0x7e0380.
#include "free_recorder.h"
#include "sg_merged_geometry_fakes.h"

#include "sg/cPoolGeometryNode.h"
#include "world/WorldHeights.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cWorldDB.h"
#include "sg_geometry_words.h"

#include <algorithm>
#include <set>

namespace {

using drawfx::P;
using drawfx::Ptr;
using mgfx::w;
using Node = nTSSG::cPoolGeometryNode;
using Face = nTSSG::cIPoolGeometryNode;
using Vectors = nTSSG::LotGeometryVectors;
using nTSWorld::WorldTile;
using worldmath::TileQuadrant;

constexpr uint32_t kFactory = 0x353970;
constexpr uint32_t kFaceOffset = 0x168;
constexpr uint32_t kWorldDbCell = 0x10cc45c, kFormatsCell = 0x10caa24;
constexpr uint32_t kPosition = 0x5b830781, kNormal = 0x3b83078b, kTexCoord = 0xbb8307ab;
constexpr unsigned kFormatCount = 8;

uint32_t Mix(uint32_t a, uint32_t b) { return (a * 2654435761u) ^ (b * 40503u + (a >> 7)); }
uint32_t Raw(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

// ---- the vertex formats ----
struct Format {
    void *const *vtable;
    int32_t refs;
    uint32_t id, count;
    struct Element {
        uint32_t usage, type, offset;
        uint8_t index;
    } elements[4];
    uint32_t stride;
};
Format gFormats[kFormatCount];
uint32_t gNextFormat, gStreams;

uint32_t __fastcall FormatAddRef(Format *f, void *) { return uint32_t(++f->refs); }
uint32_t __fastcall FormatRelease(Format *f, void *) { return uint32_t(--f->refs); }
uint32_t __fastcall FormatStreams(Format *, void *) { return gStreams; }
uint32_t __fastcall FormatElements(Format *f, void *) { return f->count; }
void *__fastcall FormatElement(Format *f, void *, uint8_t *out, uint32_t stream, uint32_t i)
{
    drawfx::Note("get element", {f->id, stream, i});
    std::memset(out, 0, 16);
    std::memcpy(out, &f->elements[i].usage, 4);
    out[4] = f->elements[i].index;
    return out;
}
uint32_t __fastcall FormatStride(Format *f, void *, uint32_t stream)
{
    drawfx::Note("stream size", {f->id, stream});
    return f->stride;
}
uint32_t __fastcall FormatOffset(Format *f, void *, uint32_t usage, uint32_t index)
{
    drawfx::Note("offset", {f->id, usage, index & 0xff});
    for (uint32_t i = 0; i < f->count; ++i)
        if (f->elements[i].usage == usage) return f->elements[i].offset;
    return 0;
}
void *gFormatTable[18];

struct Formats {
    void *const *vtable;
} gFormatsManager;
void *gFormatsTable[10];
uint32_t __fastcall FormatsBegin(Formats *, void *)
{
    drawfx::Note("begin format", 0u);
    Format &f = gFormats[gNextFormat % kFormatCount];
    f.count = 0;
    f.stride = 0;
    return 1;
}
uint32_t __fastcall FormatsAdd(Formats *, void *, uint32_t stream, uint32_t type, uint32_t usage, uint32_t index)
{
    drawfx::Note("add element", {stream, type, usage, index & 0xff});
    Format &f = gFormats[gNextFormat % kFormatCount];
    if (f.count < 4) {
        f.elements[f.count++] = {usage, type, f.stride, uint8_t(index)};
        f.stride += (type + 1) * 4;
    }
    return 1;
}
uint32_t __fastcall FormatsEnd(Formats *, void *, Format **out)
{
    Format &f = gFormats[gNextFormat++ % kFormatCount];
    drawfx::Note("end format", f.id);
    ++f.refs;
    *out = &f;
    return 1;
}

// ---- the lot ----
struct Lot {
    uint32_t seed;
    std::vector<uint16_t> rooms;
    std::vector<WorldTile> tiles[4];
    std::vector<worldstructure::WallSegment> segments;
} gLot;

struct Object {
    void *const *vtable;
};
Object gWorldDb, gPartitions;
void *gWorldTable[40], *gPartitionsTable[84];

void *__fastcall GetPartitions(Object *, void *) { return &gPartitions; }
uint32_t __fastcall SegmentCount(Object *, void *) { return uint32_t(gLot.segments.size()); }
void *__fastcall GetSegment(Object *, void *, worldstructure::WallSegment *out, uint32_t i)
{
    drawfx::Note("segment", i);
    *out = gLot.segments.at(i);
    return out;
}
using ServiceTiles = std::vector<WorldTile, GZServiceAllocator<WorldTile>>;
using RoomIds = std::set<uint16_t, std::less<uint16_t>, GZServiceAllocator<uint16_t>>;
void __fastcall GetRoomTiles(Object *, void *, uint32_t room, ServiceTiles *out, uint32_t kind)
{
    drawfx::Note("room tiles", {room & 0xffff, kind});
    for (const WorldTile &t : gLot.tiles[(room & 0xffff) % 4]) out->push_back(t);
}
TileQuadrant *__fastcall FirstQuadrant(Object *, void *, TileQuadrant *out, uint32_t room, uint32_t kind)
{
    drawfx::Note("first quadrant", {room & 0xffff, kind});
    *out = {int32_t(room & 0xffff), 100, -1, 1};
    return out;
}
void __fastcall ListRooms(Object *, void *, int32_t level, uint32_t kind, RoomIds *out)
{
    drawfx::Note("list rooms", {uint32_t(level), kind});
    for (uint16_t r : gLot.rooms) out->insert(r);
}

void BuildLot(uint32_t seed)
{
    std::mt19937 rng(seed * 7919 + 5);
    gLot.seed = seed;
    gLot.rooms.clear();
    for (auto &t : gLot.tiles) t.clear();
    gLot.segments.clear();
    const unsigned rooms = seed % 11 == 0 ? 0 : 1 + rng() % 3;
    unsigned total = 0;
    for (unsigned r = 0; r < rooms; ++r) {
        gLot.rooms.push_back(uint16_t(r + 1));
        for (unsigned k = rng() % 3 + (r == 0); k && total < 4; --k, ++total) {
            WorldTile t{};
            // (0, 0) matters: it is where SetLayerTexCoords' corner-wall branch lands
            t.x = int32_t(rng() % 4);
            t.y = int32_t(rng() % 4);
            t.level = -1;
            t.segments = int8_t(rng() % 5 == 0 ? rng() % 16 : (rng() % 2 ? 0xf : 1 << rng() % 4));
            gLot.tiles[(r + 1) % 4].push_back(t);
        }
    }
    for (unsigned n = rng() % 24; n; --n) {
        worldstructure::WallSegment s;
        const int level = rng() % 6 == 0 ? int(rng() % 2) : -1;
        const float x = float(rng() % 4 + 1), y = float(rng() % 4 + 1);
        static constexpr int kWays[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
        const int way = int(rng() % 8);
        const int length = rng() % 7 == 0 ? 2 : 1;
        s.from.x = x, s.from.y = y, s.from.level = level;
        s.to.x = x + float(kWays[way][0] * length), s.to.y = y + float(kWays[way][1] * length), s.to.level = level;
        gLot.segments.push_back(s);
    }
}

bool __cdecl StandFoundation(const TileQuadrant *t)
{
    drawfx::Note("foundation", {uint32_t(t->x), uint32_t(t->y), uint32_t(t->level), t->quadrant});
    return Mix(gLot.seed + uint32_t(t->x), uint32_t(t->y) * 16 + t->quadrant) % 4 != 0;
}
float *__cdecl StandGround(float *out, const float *in)
{
    drawfx::Note("ground", {Raw(in[0]), Raw(in[1]), Raw(in[2])});
    const float z = float(Mix(gLot.seed + Raw(in[0]), Raw(in[1])) % 64) / 128.0f - 0.25f;
    out[0] = in[0], out[1] = in[1], out[2] = z;
    return out;
}

// ---- the base node's slots 52-54 ----
nGZCompGeom::BoundBox *__fastcall StandBounds(nTSSG::cBaseGeometryNode *self, void *, nGZCompGeom::BoundBox *out)
{
    drawfx::Note("compute bounds", {Ptr(self), uint32_t(out != nullptr)});
    std::memcpy(out, w.boundsFloats, sizeof w.boundsFloats);
    return out;
}
void __fastcall StandAddGroup(nTSSG::cBaseGeometryNode *self, void *, const char *name, uint32_t *count,
                              uint32_t *vertexTotal, uint32_t *indexTotal, uint32_t vertexCount, uint32_t indexCount,
                              Format *format, const nGZCompGeom::BoundBox *bounds)
{
    sgfx::NoteText("add group", name);
    uint32_t box[6];
    std::memcpy(box, bounds, sizeof box);
    drawfx::Note("add group", {Ptr(self), *count, *vertexTotal, *indexTotal, vertexCount, indexCount, format->id});
    drawfx::Note("group box", {box[0], box[1], box[2], box[3], box[4], box[5]});
    nGZSceneGraph::cGeometryNodeElement &e = mgfx::NodeOf(self)->mElements.emplace_back();
    e.mFirstIndex = *indexTotal;
    e.mBaseVertex = *vertexTotal;
    ++*count;
    *vertexTotal += vertexCount;
    *indexTotal += indexCount;
}
template <class V> void CopyAll(uint8_t *dest, Format *format, uint32_t offset, const V &values)
{
    for (size_t i = 0; i < values.size(); ++i)
        std::memcpy(dest + i * format->stride + offset, &values[i], sizeof values[i]);
}
void __fastcall StandCopyElement(nTSSG::cBaseGeometryNode *self, void *, uint8_t *dest, Format *format, uint32_t usage,
                                 uint32_t index, Vectors *buffers)
{
    drawfx::Note("copy element", {Ptr(self), uint32_t(dest - w.vertexLock), format->id, usage, index & 0xff});
    uint32_t offset = 0;
    for (uint32_t i = 0; i < format->count; ++i)
        if (format->elements[i].usage == usage) offset = format->elements[i].offset;
    if (usage == kPosition) CopyAll(dest, format, offset, buffers->mPositions);
    if (usage == kNormal) CopyAll(dest, format, offset, buffers->mNormals);
    if (usage == kTexCoord) CopyAll(dest, format, offset, buffers->mTexCoords[0]);
}

struct Stands {
    shape::CodePatch bounds{0x3f4550u, reinterpret_cast<const void *>(&StandBounds)};
    shape::CodePatch addGroup{0x3f4620u, reinterpret_cast<const void *>(&StandAddGroup)};
    shape::CodePatch copyElement{0x3f47d0u, reinterpret_cast<const void *>(&StandCopyElement)};
    shape::StandIn foundation{0x7e0380u, &worldheights::IsDeckFoundationTile, &StandFoundation};
    shape::StandIn ground{0x7dddc0u, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn reset{0xa419e0, &nGZSceneGraph::cGeometryNode::ResetDeviceState, &mgfx::StandDeviceReset};
    shape::StandIn registry{0xa42f30, &nGZSceneGraph::cGeometryNodeBehaviorTraits::RegistryFor,
                            &pdfx::StandRegistry<mgfx::kRegistry.map>};
    std::optional<shape::CodePatch> ours[3];
    void Ours(const uint8_t *base)
    {
        if (ours[0]) return;
        void *const *vt = *reinterpret_cast<void *const *const *>(base);
        using B = nTSSG::cBaseGeometryNode;
        ours[0].emplace(shape::VirtualMemberCode(&B::ComputeBounds, vt), reinterpret_cast<const void *>(&StandBounds));
        ours[1].emplace(shape::VirtualMemberCode(&B::AddGroup, vt), reinterpret_cast<const void *>(&StandAddGroup));
        ours[2].emplace(shape::VirtualMemberCode(&B::CopyElement, vt),
                        reinterpret_cast<const void *>(&StandCopyElement));
    }
};

struct Scope {
    svcfx::AllocatorScope allocator;
    sgfx::RegistryScope registry{mgfx::kRegistry};
    mgfx::MissingRecordScope missing;
    Stands stands;
};

// mgfx's director, but only the presence of the out pointer noted: the original hands GetClassObject the node's own
// array member, ours a local stored there on return.
constexpr std::array<drawfx::Slot, 4> MakeDirectorSlots()
{
    auto s = mgfx::kDirectorSlots;
    s[3] = {3, drawfx::Ret::Int, true, "GetClassObject", "uuW0"};
    return s;
}
constexpr auto kDirectorSlots = MakeDirectorSlots();
constexpr drawfx::Iface kDirector{"COMDirector", 4, kDirectorSlots.data(), false, drawfx::kTestTable};

void Build(uint32_t seed, drawfx::Cells &cells)
{
    mgfx::Build(seed, cells);
    mgfx::w.director.Reset<kDirector>(603);
    mgfx::w.director.On(3, &mgfx::DirectorGetClassObject);
    std::mt19937 rng(seed * 31 + 7);
    gFormatTable[1] = reinterpret_cast<void *>(&FormatAddRef);
    gFormatTable[2] = reinterpret_cast<void *>(&FormatRelease);
    gFormatTable[4] = reinterpret_cast<void *>(&FormatStreams);
    gFormatTable[6] = reinterpret_cast<void *>(&FormatElements);
    gFormatTable[7] = reinterpret_cast<void *>(&FormatElement);
    gFormatTable[11] = reinterpret_cast<void *>(&FormatStride);
    gFormatTable[15] = reinterpret_cast<void *>(&FormatOffset);
    for (unsigned i = 0; i < kFormatCount; ++i) {
        gFormats[i] = {};
        gFormats[i].vtable = gFormatTable;
        gFormats[i].refs = 1;
        gFormats[i].id = 900 + i;
        drawfx::AddRange(&gFormats[i], sizeof gFormats[i], 0x6f000000 | (i << 8));
    }
    gNextFormat = 0;
    gStreams = seed % 13 == 0 ? 0 : 1;
    gFormatsTable[3] = reinterpret_cast<void *>(&FormatsBegin);
    gFormatsTable[4] = reinterpret_cast<void *>(&FormatsAdd);
    gFormatsTable[5] = reinterpret_cast<void *>(&FormatsEnd);
    gFormatsManager.vtable = gFormatsTable;
    cells.Set(kFormatsCell, &gFormatsManager);

    gWorldTable[39] = reinterpret_cast<void *>(&GetPartitions);
    gPartitionsTable[55] = reinterpret_cast<void *>(&SegmentCount);
    gPartitionsTable[56] = reinterpret_cast<void *>(&GetSegment);
    gPartitionsTable[76] = reinterpret_cast<void *>(&GetRoomTiles);
    gPartitionsTable[77] = reinterpret_cast<void *>(&FirstQuadrant);
    gPartitionsTable[82] = reinterpret_cast<void *>(&ListRooms);
    gWorldDb.vtable = gWorldTable;
    gPartitions.vtable = gPartitionsTable;
    cells.Set(kWorldDbCell, &gWorldDb);
    BuildLot(seed);

    const unsigned path = rng() % 24;
    w.graphics.value[1] = path == 0 ? 0xffffffffu : 0;
    w.device.value[0] = path == 1 ? 0 : 1;
    w.resetAnswer = path == 2 ? 0 : 1;
    w.arrays[0].value[0] = path == 3 ? 0 : 1;
    w.arrays[1].value[0] = path == 4 ? 0 : 1;
    const float box[6] = {float(rng() % 5), float(rng() % 5), -float(rng() % 4), float(5 + rng() % 5),
                          float(5 + rng() % 5), float(rng() % 3)};
    std::memcpy(w.boundsFloats, box, sizeof box);
}

// ---- noting ----
Node *NodeAt(uint8_t *base) { return reinterpret_cast<Node *>(base); }

void FieldWords(std::vector<uint32_t> &words, const nTSSG::cHeightField *f)
{
    words.push_back(f != nullptr);
    if (!f) return;
    words.insert(words.end(), {uint32_t(f->mWidth), uint32_t(f->mHeight), Raw(f->mCellSize), Raw(f->mCellsPerUnit),
                               uint32_t(f->mHeights.size()), uint32_t(f->mWet.size()),
                               uint32_t(f->mVertexCells.size())});
    for (float h : f->mHeights) words.push_back(Raw(h));
    for (char c : f->mWet) words.push_back(uint8_t(c));
    for (int32_t c : f->mVertexCells) words.push_back(uint32_t(c));
}

void NoteState(const char *label, uint8_t *base)
{
    difftest::NotCounted bookkeeping;
    Node *n = NodeAt(base);
    std::vector<uint32_t> words;
    words.insert(words.end(), {uint32_t(n->mParts.size()), Raw(n->mTime), uint32_t(n->mRippling), Raw(n->mWaveSpeed),
                               Raw(n->mDamping), Raw(n->mDampingScale), Raw(n->mRestEnergy), Raw(n->mDisturbScale)});
    for (const auto &ref : n->mParts) {
        const Node::cPoolGeomPart &part = *ref.mPtr;
        const Vectors &b = part.mBuffers;
        words.push_back(uint32_t(b.mPositions.size()));
        mgfx::Bits(words, b.mPositions.data(), b.mPositions.size() * sizeof b.mPositions[0]);
        words.push_back(uint32_t(b.mNormals.size()));
        mgfx::Bits(words, b.mNormals.data(), b.mNormals.size() * sizeof b.mNormals[0]);
        words.push_back(uint32_t(b.mTexCoords[0].size()));
        mgfx::Bits(words, b.mTexCoords[0].data(), b.mTexCoords[0].size() * sizeof b.mTexCoords[0][0]);
        words.push_back(uint32_t(part.mIndices.size()));
        for (uint16_t i : part.mIndices) words.push_back(i);
        mgfx::Bits(words, &part.mBox, sizeof part.mBox);
        words.push_back(uint32_t(part.mVertexByHash.size()));
        words.push_back(part.mFormat.mPtr ? reinterpret_cast<Format *>(part.mFormat.mPtr)->id : 0);
    }
    FieldWords(words, n->mGrid.mPtr);
    FieldWords(words, n->mPrevious.mPtr);
    for (const auto &e : n->mElements) words.insert(words.end(), {ElementWords(e)[2], e.mFirstIndex, e.mBaseVertex});
    words.push_back(0xeeee);
    for (const auto &r : n->mBoundingBoxes) mgfx::Bits(words, &r, sizeof r);
    words.push_back(InfoWords(n->mRenderInfo)[0]);
    mgfx::Bits(words, &InfoWords(n->mRenderInfo)[5], 24);
    words.insert(words.end(), {uint32_t(n->mSubsets.size()), uint32_t(n->mRecords.size()), uint32_t(n->mBoundsInfo),
                               uint32_t(n->mBoundsRecords != nullptr)});
    mgfx::EmitChunks(label, words);
    std::vector<uint32_t> locks;
    mgfx::Bits(locks, w.vertexLock, sizeof w.vertexLock);
    mgfx::Bits(locks, w.indexLock, sizeof w.indexLock);
    uint32_t hash = 2166136261u;
    for (uint32_t v : locks) hash = (hash ^ v) * 16777619u;
    drawfx::Note("locks", {hash, locks[0], locks[1]});
    drawfx::Note("refs", {uint32_t(w.arrays[0].refs), uint32_t(w.arrays[1].refs), uint32_t(w.device.refs),
                          uint32_t(gFormats[0].refs), uint32_t(gFormats[1].refs), uint32_t(gFormats[2].refs),
                          uint32_t(gFormats[3].refs), uint32_t(gFormats[4].refs)});
}

// SetLayerTexCoords (0x351be0) looks vertices up by QuadrantCentre (0x7dd580) of each wall's pool side and, for a
// corner, of the tile stepped to. A layer has the surface's x and y; the number of those lookups that could hit.
unsigned CentreHits(const Node::cPoolGeomPart &surface, unsigned &checked)
{
    difftest::NotCounted bookkeeping;
    unsigned hits = 0;
    const auto check = [&](const TileQuadrant &quadrant) {
        float centre[3];
        worldmath::QuadrantCentre(centre, &quadrant);
        ++checked;
        for (const auto &v : surface.mBuffers.mPositions)
            if (v.v[0] == centre[0] && v.v[1] == centre[1]) ++hits;
    };
    for (const auto &segment : gLot.segments) {
        if (segment.from.level >= 0) continue;
        TileQuadrant sides[2];
        worldrect::SegmentToQuadrants(&sides[0], &segment.from.x);
        worldrect::ReversedSegmentToQuadrants(&sides[1], &segment.from.x);
        for (const TileQuadrant &side : sides) {
            if (worldmath::IsSideQuadrant(static_cast<int8_t>(side.quadrant))) {
                check(side);
            } else {
                TileQuadrant step;
                worldmath::StepQuadrantTile(&step, &side, 2);
                check(step);
            }
        }
    }
    return hits;
}

// Every compiler thunk of the node's own vtables, called through the face it adjusts from. The cIPoolGeometryNode
// face (+0x168): QueryInterface 0x353cec, AddRef 0x3521d9, Release 0x353d91 (Load 0x353f77, Update 0x353f38, Disturb
// 0x3521f5 and MarkDirty 0x353e39 by the ops). The cISGResource face (+0x170): QueryInterface 0x353cfa, AddRef
// 0x3521e7, Release 0x353d9f, Read 0x353d75, GetTypeInfo 0x353e55, Write 0x35423b, GetRecord18 0x353ce1, GetRecord19
// 0x353cd6. The faces +8, +0x14, +0x40: QueryInterface 0x353d5d, 0x353d65, 0x353d6d.
void ThroughThunks(uint8_t *base, bool original)
{
    auto *const face = reinterpret_cast<cIGZUnknown *>(base + kFaceOffset);
    auto *const resource = reinterpret_cast<nGZSceneGraph::cISGResource *>(base + kFaceOffset + 8);
    for (cIGZUnknown *const via : {face, static_cast<cIGZUnknown *>(resource),
                                   reinterpret_cast<cIGZUnknown *>(base + 8),
                                   reinterpret_cast<cIGZUnknown *>(base + 0x14),
                                   reinterpret_cast<cIGZUnknown *>(base + 0x40)}) {
        void *out = nullptr;
        const bool r = via->QueryInterface(1, &out);
        drawfx::Note("thunk qi", {uint8_t(r), Ptr(out)});
        if (out) drawfx::Note("thunk qi release", static_cast<cIGZUnknown *>(out)->Release());
    }
    for (cIGZUnknown *const via : {face, static_cast<cIGZUnknown *>(resource)}) {
        drawfx::Note("thunk addref", via->AddRef());
        drawfx::Note("thunk release", via->Release());
    }
    sgfx::gReader.Reset();
    sgfx::gReader.Version(1).Version(7).Version(4).Version(1);
    resource->Read(reinterpret_cast<ifaces::cIGZPersistReader *>(&sgfx::gReader.fake));
    if (original) { // Read rebuilds, as in op 0
        NodeAt(base)->mGrid.Reset();
        NodeAt(base)->mPrevious.Reset();
    }
    cPersistTypeInfo info = resource->GetTypeInfo();
    sgfx::NoteTypeInfo("thunk type", &info);
    if (info.mName) info.mName->Release();
    resource->Write(reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
    sgfx::NoteText("record 18", static_cast<const char *>(resource->GetRecord18()));
    sgfx::NoteText("record 19", static_cast<const char *>(resource->GetRecord19()));
}

float Pick(std::mt19937 &rng, float low, float high)
{
    return low + (high - low) * float(rng() % 4097) / 4096.0f;
}

} // namespace

DIFF_TEST(Pool_Node, kFactory)
{
    // Also reached: cPoolGeomPart::cPoolGeomPart 0x3509e0, cPoolGeometryNode 0x350be0, ~cPoolGeometryNode 0x350e80,
    // cPoolGeomPart::`scalar deleting destructor' 0x351090, `scalar deleting destructor' 0x3511a0, AddSurfaceTile
    // 0x3511d0, AddLayerTile 0x351790, SetLayerTexCoords 0x351be0, Disturb 0x352200, Rebuild 0x3523d0,
    // MakeDeviceBuffers 0x3525f0, WriteSurface 0x352840, BuildGrid 0x352b90, AddCeilingLayer 0x352f00, BuildPools
    // 0x3531b0, EnsureLayerFormat 0x353890, EnsureSurfaceFormat 0x353900, MarkWetCells 0x3539f0, FillIndices
    // 0x353bc0, FillVertices 0x353c20, QueryInterface 0x353d10, ClassId 0x3539e0,
    // MarkDirty 0x353e39, GetTypeInfo 0x353e70, Update
    // 0x353f40, Load 0x353f77, Step 0x353fa0, Simulate 0x354000, Midpoint 0x354200, Write 0x354250.
    Scope scope;
    unsigned built = 0, empty = 0, disturbed = 0, stepped = 0, rested = 0, written = 0;
    unsigned relaid = 0, centres = 0, centreHits = 0;
    sgfx::CheckSides(ctx, "pool node", 600, Build, [&](bool original, std::mt19937 &rng) {
        using Factory = Face *(__cdecl *)();
        Face *const face = original ? ctx.Original<Factory>(kFactory)() : Node::Create();
        uint8_t *const base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
        if (!original) scope.stands.Ours(base);
        drawfx::AddRange(base, Node::kSize, sgfx::kNodeTag);
        Node *const node = NodeAt(base);
        drawfx::Note("addref", face->AddRef());
        node->mKey.type = 0x1000 + rng() % 0x100;
        ++w.container.refs;
        node->mContainer.mPtr = reinterpret_cast<decltype(node->mContainer.mPtr)>(&w.container);
        if (rng() % 2) node->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&w.listeners[0]));
        NoteState("made", base);
        using ClassId = uint32_t(__cdecl *)(); // 0x3539e0
        drawfx::Note("class id", original ? ctx.Original<ClassId>(0x3539e0)() : Node::ClassId());

        for (int step = 0; step < 24; ++step) {
            const unsigned op = step == 0 && rng() % 5 ? 0 : rng() % 9;
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            drawfx::Note("op", op);
            switch (op) {
            case 0:
                if (rng() % 3 == 0) { // stale entries from before: the rebuild drops them
                    node->mSubsets.emplace();
                    // (the three references the rebuild also drops, planted so the releases show)
                    for (auto *ref : {&node->mIndexArray, &node->mVertexArray, &node->mSecondStreamArray}) {
                        if (ref->mPtr) continue;
                        auto *const held = reinterpret_cast<cIGZUnknown *>(&sgfx::gReader.typeNames[0]);
                        held->AddRef();
                        ref->mPtr = held;
                    }
                    node->mRecords.resize(node->mRecords.size() + 1);
                }
            {
                const bool another = rng() % 3 == 0; // the lot changed since the last build
                if (another) BuildLot(rng() % 4096);
                const bool rippled = node->mGrid.mPtr != nullptr;
                if (rng() % 2) face->Load();
                else node->Rebuild();
                // ORIGINAL-BUG 0x3523d0: the original keeps the old pool's height fields (ours drops them, or the
                // next Disturb would index past the buffers). Dropped here for the original, so that ours must.
                if (original) {
                    node->mGrid.Reset();
                    node->mPrevious.Reset();
                }
                if (!original) {
                    ++(node->mParts.empty() ? empty : built);
                    if (!node->mParts.empty()) centreHits += CentreHits(*node->mParts[0].mPtr, centres);
                }
                if (another && rippled) {
                    NoteState("rebuilt", base);
                    face->Disturb(Pick(rng, 0.0f, 5.0f), Pick(rng, 0.0f, 5.0f), 1.0f, 3);
                    if (!original && node->mGrid.mPtr) ++relaid;
                }
                break;
            }
            case 1:
            case 2: {
                const float x = Pick(rng, -0.5f, 5.5f), y = Pick(rng, -0.5f, 5.5f);
                const float amount = Pick(rng, -2.0f, 4.0f);
                const int32_t level = int32_t(rng() % 7);
                face->Disturb(x, y, amount, level);
                if (!original && node->mRippling) ++disturbed;
                break;
            }
            case 3:
            case 4: {
                const bool was = node->mRippling;
                face->Update(rng() % 4 == 0 ? 1.0f / 30.0f : Pick(rng, 0.0f, 0.15f));
                if (!original && was) ++(node->mRippling ? stepped : rested);
                break;
            }
            case 5:
                if (rng() % 2) {
                    face->MarkDirty();
                } else {
                    node->mRestEnergy = rng() % 3 == 0 ? 1.0e9f : (rng() % 2 ? 0.01f : (rng() % 2 ? -1.0f : 0.0f));
                    node->mWaveSpeed = rng() % 2 ? 30.0f : Pick(rng, 1.0f, 40.0f);
                    node->mDamping = rng() % 2 ? 0.01f : Pick(rng, 0.0f, 0.9f);
                    node->mDampingScale = rng() % 2 ? 100.0f : Pick(rng, 0.0f, 200.0f);
                    node->mDisturbScale = rng() % 2 ? 0.25f : Pick(rng, 0.1f, 2.0f);
                }
                break;
            case 6: {
                static constexpr uint32_t kIids[] = {Face::kIid, nGZSceneGraph::cIGeometryNode::kIid,
                                                     0xfb859324, 1, 0x12345678};
                const uint32_t iid = kIids[rng() % 5];
                void *out = nullptr;
                const bool noOut = rng() % 8 == 0;
                cIGZUnknown *const via = rng() % 2 ? static_cast<cIGZUnknown *>(face)
                                                   : static_cast<cIGZUnknown *>(
                                                         reinterpret_cast<cIGZUnknown *>(base));
                const uint32_t before = reinterpret_cast<const uint32_t *>(base + 4)[0];
                const bool r = via->QueryInterface(iid, noOut ? nullptr : &out);
                const uint32_t counted = reinterpret_cast<const uint32_t *>(base + 4)[0] - before;
                drawfx::Note("qi", {iid, uint8_t(r), Ptr(out), counted});
                // a counted answer given back (the uncounted ones are not)
                if (out && counted) drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                break;
            }
            case 7: {
                cPersistTypeInfo info = node->GetTypeInfo();
                sgfx::NoteTypeInfo("type", &info);
                if (info.mName) info.mName->Release();
                node->Write(reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
                if (!original) ++written;
                break;
            }
            case 8:
                sgfx::gReader.Reset();
                sgfx::gReader.Version(1).Version(7).Version(4).Version(1); // pool, node (7: no container record), graph, resource
                node->Read(reinterpret_cast<ifaces::cIGZPersistReader *>(&sgfx::gReader.fake));
                if (original) { // Read rebuilds, so as after op 0
                    node->mGrid.Reset();
                    node->mPrevious.Reset();
                }
                break;
            }
            NoteState("after", base);
        }
        ThroughThunks(base, original);
        // fields for the destructor to free (the rebuilds drop them)
        face->Disturb(Pick(rng, 0.0f, 5.0f), Pick(rng, 0.0f, 5.0f), 1.0f, 3);
        NoteState("thunks", base);
        {
            // what the destructor frees, by size: the parts and both height fields with their vectors
            size_t sizes[256];
            difftest::FreeRecorder freed;
            uint32_t left = 0;
            if (rng() % 2) {
                left = face->Release();
            } else { // the deleting destructor through the face at +0x14 (slot 12: thunk 0x350f69)
                using Delete = void *(__fastcall *)(void *, void *, uint32_t);
                (*reinterpret_cast<Delete **>(base + 0x14))[12](base + 0x14, nullptr, 1);
            }
            freed.Stop();
            const size_t n = freed.SortedSizes(sizes, 256);
            drawfx::Note("last release", left);
            for (size_t i = 0; i < n; ++i) drawfx::Note("freed", uint32_t(sizes[i]));
        }
        drawfx::Note("end refs", {uint32_t(gFormats[0].refs), uint32_t(gFormats[1].refs), uint32_t(gFormats[2].refs),
                                  uint32_t(gFormats[3].refs), uint32_t(gFormats[4].refs), uint32_t(w.arrays[0].refs),
                                  uint32_t(w.arrays[1].refs), uint32_t(w.container.refs)});
    });
    w.manager.Drop();
    if (built < 200 || empty < 20 || disturbed < 200 || stepped < 100 || rested < 20 || written < 100)
        ctx.Fail("paths: built %u, empty %u, disturbed %u, stepped %u, rested %u, written %u", built, empty, disturbed,
                 stepped, rested, written);
    if (relaid < 50 || centres < 1000 || centreHits != 0)
        ctx.Fail("relaid %u; %u lookups by quadrant centre, %u of them on a vertex", relaid, centres, centreHits);
}
