// Differential test for nTSWorld::cWorldRoof (lane 261208s, src/world/cWorldRoof.h).
//
// WorldRoof_Run: a roof layer from the original factory (0x80e5e0, constructor 0x80d0e0, game vtables 0xe04a4c /
// 0xe04a68 / 0xe04b20) against one from ours, each Init (0x80e8d0) and then driven through its own vtables by the same
// random operations over every slot of the +8 face: AddRoof (0x80d410) and AddRoofQuietly (0x80dd90) of every type 0 to
// 23 (StoreRoof 0x80d6e0 making each kind), RemoveRoof / DeleteRoof (0x80f580, 0x80f5f0), the messages (0x8102b0,
// 0x810420, 0x8104c0, 0x810170), the pattern, pitch and visibility (0x810090, 0x80ffa0, the folded getters GetPitch
// 0x1547a0 and IsVisible 0x44c530, and the folded setters), the height queries (0x80fc30, 0x80fd90, 0x80fb50,
// 0x80e650 with 0x80e760, 0x80e2d0), the lookups and id lists (0x80fed0, 0x80d570, 0x80d680, 0x80d390, 0x80ddc0), the
// point tests (0x80e9c0, 0x80f0a0, 0x80eff0, 0x80ef40, 0x80eb40, 0x80f150 with 0x80f170, 0x80ea50, 0x80ebf0 with
// 0x80f1f0, 0x80e490), the normals (0x80deb0, 0x80e180),
// the persist Write / Load (0x80ff70, 0x80f1b0, folded with the pools'), Reset (0x80e970), Shutdown (0x810270),
// QueryInterface (0x80f370; thunks 0x80f3bb, 0x80f3c3) on every face, GetGZCLSID (0x80e640), Write (0x810690), Read
// (0x80f3d0: wrong class id, bad versions 0 / 4, versions 1 to 3, empty and populated, every type), then the last
// Release (deleting destructor 0x80d370, destructor 0x80d300). The roof types themselves are the image's on the
// original side and, for the diagonal kinds (10 to 14, 19 to 21), ours on our side (verified on their own).
//
// Recorders: the message server (0x9c5a89; a sent message is logged with its data's fields, found by asking the data
// for each roof message interface, and the layer's state at that moment), the persist system (0x10faf6c), the streams,
// the framework (0x10c9378: slot 5 hands out the world database for 0x4a037ee3 and nothing else, so the pagoda kinds
// read their default settings), the world database (counted references, elevation, levels, wall height) and the ground
// height 0x7e4680 (a function of the point). Compared after every operation: the result, the log, and the layer's
// state: the level vector's size, every level map's size, mask and nodes in list order (id, and the roof's count,
// corners, type, flags, pitch, eaves, its heights and base elevation), the id map's nodes, the world reference, the last
// id, pattern, visibility and pitch.
//
// Narrowings: the layer is Init'ed first and levels stay within the 16 slots Init makes (the original indexes them
// unchecked; the world never holds more, and Shutdown is followed at once by Init); roof corners lie on whole tiles
// with the first below the second (the game's roof tool puts them so, a diagonal type's y either way; otherwise the
// original's height builders leave heights unwritten or computed from stale stack); SurfaceNormalAt and IsOnGableEnd
// are asked only for ids held (the original dereferences the roof unchecked, and its callers pass ids from the lists);
// explicit ids (AddRoof's, and a stream's) are ones the level maps do not hold, distinct within a stream (a load or an
// undo names them so; re-adding a held id orphans the old roof in its level's map, where RoofNormalAt's own lookup then
// dereferences null); the id lists are reserved up front (STL growth); the stream fake always answers, so Read's
// unchecked reads (ORIGINAL-BUG, ours start at 0) never leave a local unwritten; the visibility byte's padding
// (+0x49..+0x4b) is not compared (GameNew's fill on the original side).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "game/vtable.h"
#include "ifaces/cIGZIStream.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "world/WorldHeights.h"
#include "world/WorldMessageData.h"
#include "world/WorldService.h"
#include "world/cWorldRoof.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <utility>
#include <vector>

#pragma comment(linker, "/alternatename:_ts2_cWorldRoof_vftable=??_7cWorldRoof@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cWorldRoof_face_vftable=??_7cWorldRoof@nTSWorld@@6BcIWorldRoof@1@@")
#pragma comment(linker, "/alternatename:_ts2_cWorldRoof_serial_vftable=??_7cWorldRoof@nTSWorld@@6BcIGZSerializable@@@")
extern "C" const void *const ts2_cWorldRoof_vftable[];
extern "C" const void *const ts2_cWorldRoof_face_vftable[];
extern "C" const void *const ts2_cWorldRoof_serial_vftable[];

namespace worldroof_test {

using namespace nTSWorld;
using Log = std::vector<uint32_t>;

const vtpair::Entry kRoofPairs[] = {
    {"cWorldRoof", 0xe04a4c, [] { return static_cast<const void *>(ts2_cWorldRoof_vftable); }},
    {"cWorldRoof_face", 0xe04a68, [] { return static_cast<const void *>(ts2_cWorldRoof_face_vftable); }},
    {"cWorldRoof_serial", 0xe04b20, [] { return static_cast<const void *>(ts2_cWorldRoof_serial_vftable); }},
};
REGISTER_VT_PAIRS(kRoofPairs);

Log gLog;
std::mt19937 gRng;
uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }
uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
const uint8_t *gObject; // the layer under test (its base)
std::vector<int32_t> gIds; // the ids held, from the last dump (the same on both sides while the logs agree)
std::vector<int32_t> gLevelIds; // the ids in the level maps, from the last dump

uint32_t Word(const uint8_t *at)
{
    uint32_t w;
    std::memcpy(&w, at, 4);
    return w;
}
const uint8_t *At(uint32_t word) { return reinterpret_cast<const uint8_t *>(uintptr_t(word)); }
uint32_t Bits(float f) { return Word(reinterpret_cast<const uint8_t *>(&f)); }

struct Fake {
    const void *const *vt;
};
const void *gWorldVt[100];
Fake gWorld{gWorldVt};

void DumpRoof(Log &out, const uint8_t *roof)
{
    out.push_back(Word(roof + 4)); // its count
    for (unsigned at = 0xc; at < 0x40; at += 4) out.push_back(Word(roof + at));
    const uint8_t *const begin = At(Word(roof + 0x40)), *const end = At(Word(roof + 0x44));
    const uint32_t n = uint32_t(end - begin) / 4;
    out.push_back(n);
    for (uint32_t i = 0; i < n && i < 256; ++i) out.push_back(Word(begin + 4 * i));
    out.push_back(Word(roof + 0x4c));
}

// The layer's state, read raw: the same reader for both sides.
void DumpState(Log &out)
{
    if (!gObject) return;
    gIds.clear();
    gLevelIds.clear();
    out.push_back(Word(gObject + 4));
    const uint8_t *const levels = At(Word(gObject + 0x10));
    const uint32_t count = uint32_t(At(Word(gObject + 0x14)) - levels) / 0x20;
    out.push_back(count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *const map = levels + 0x20 * i;
        out.insert(out.end(), {Word(map), Word(map + 8), Word(map + 0x18), Word(map + 0x1c)});
        const uint8_t *const head = At(Word(map + 4));
        for (const uint8_t *node = At(Word(head)); node != head; node = At(Word(node))) {
            out.push_back(Word(node + 8));
            gLevelIds.push_back(int32_t(Word(node + 8)));
            DumpRoof(out, At(Word(node + 0xc)));
        }
    }
    const uint8_t *const ids = gObject + 0x1c;
    out.insert(out.end(), {Word(ids), Word(ids + 8), Word(ids + 0x18), Word(ids + 0x1c)});
    const uint8_t *const head = At(Word(ids + 4));
    for (const uint8_t *node = At(Word(head)); node != head; node = At(Word(node))) {
        out.insert(out.end(), {Word(node + 8), Word(node + 0xc)});
        gIds.push_back(int32_t(Word(node + 8)));
    }
    out.push_back(Word(gObject + 0x3c) == P(&gWorld) ? 1 : Word(gObject + 0x3c) == 0 ? 0 : 2);
    out.insert(out.end(), {Word(gObject + 0x40), Word(gObject + 0x44), Word(gObject + 0x48) & 0xff, Word(gObject + 0x4c)});
}

// ---- recorders ----
uint32_t __fastcall Count(void *, void *) { return 1; }

// Sent messages and their data, each kept alive by one reference until the operation is over.
std::vector<cIGZUnknown *> gHeld;

uint32_t __fastcall Send(Fake *, void *, uint32_t *message)
{
    gLog.push_back(0x5e4d);
    for (unsigned i = 1; i < 4; ++i) gLog.push_back(i == 2 ? message[i] & 0xff : message[i]); // count, flags, type
    auto *const data = VirtualCall<uint32_t *(__thiscall *)(void *), 32>(message);
    gLog.push_back(data != nullptr);
    if (data) {
        auto *const unknown = reinterpret_cast<cIGZUnknown *>(data);
        static const uint32_t kAsk[] = {cRoofAddSpec::kIid, cRoofRemoveSpec::kIid, cSupportChanged::kIid,
                                        cRoofVisibilityChange::kIid, 1, 0x1234};
        uint32_t kind = 0;
        for (unsigned k = 0; k < 6; ++k) {
            void *got = nullptr;
            const bool answered = unknown->QueryInterface(kAsk[k], &got);
            gLog.insert(gLog.end(), {uint32_t(answered), uint32_t(got == data)});
            if (got) gLog.push_back(unknown->Release());
            if (answered && k < 4) kind = k + 1;
        }
        const uint8_t *const d = reinterpret_cast<const uint8_t *>(data);
        switch (kind) {
        case 1: for (unsigned at = 8; at < 0x28; at += 4) gLog.push_back(Word(d + at)); break;
        case 2: gLog.push_back(Word(d + 8)); break;
        case 3:
            gLog.insert(gLog.end(), {Word(d + 8) & 0xff, Word(d + 0xc), Word(d + 0x10), Word(d + 0x14), Word(d + 0x18),
                                     Word(d + 0x1c) & 0xff, Word(d + 0x20)});
            break;
        case 4: gLog.push_back(Word(d + 8) & 0xff); break;
        default: gLog.push_back(0xbad); break;
        }
        unknown->AddRef();
        gHeld.push_back(unknown);
    }
    DumpState(gLog);
    auto *const held = reinterpret_cast<cIGZUnknown *>(message);
    held->AddRef();
    gHeld.push_back(held);
    return 1;
}
const void *const kServerVt[] = {nullptr, reinterpret_cast<const void *>(&Count), reinterpret_cast<const void *>(&Count),
                                 reinterpret_cast<const void *>(&Send)};
Fake gServer{kServerVt};
void *__cdecl StandServer() { return &gServer; }

uint32_t __fastcall PersistWrite(Fake *, void *, const void *resource, const void *fileRef, uint32_t instance)
{
    gLog.insert(gLog.end(), {0x7e72u, P(resource) - P(gObject), P(fileRef), instance});
    return 0;
}
uint32_t __fastcall PersistRead(Fake *, void *, const void *resource, const void *segment, uint32_t instance, uint32_t meta)
{
    gLog.insert(gLog.end(), {0x7e73u, P(resource) - P(gObject), P(segment), instance, meta});
    DumpState(gLog);
    return Draw(2);
}
const void *gPersistVt[74];
Fake gPersist{gPersistVt};

// The framework: the world database for its ids, nothing for anything else (the pagoda settings).
uint32_t __fastcall GetService(Fake *, void *, uint32_t cls, uint32_t iid, void **out)
{
    gLog.insert(gLog.end(), {0x5e5u, cls, iid});
    if (cls != 0x4a037ee3) return 0;
    *out = &gWorld;
    gLog.push_back(0xadd);
    return 1;
}
const void *gFrameworkVt[8];
Fake gFramework{gFrameworkVt};

int32_t gLevelCount;
float gElevation, gWallHeight;
uint32_t __fastcall WorldAddRef(Fake *, void *) { gLog.push_back(0xa1); return 2; }
uint32_t __fastcall WorldRelease(Fake *, void *) { gLog.push_back(0xa2); return 1; }
float __fastcall WorldElevation(Fake *, void *, const uint32_t *tile)
{
    gLog.insert(gLog.end(), {0xe1e, tile[0], tile[1], tile[2]});
    return gElevation;
}
int32_t __fastcall WorldMaxLevel(Fake *, void *) { gLog.push_back(0x89); return gLevelCount - 1; }
int32_t __fastcall WorldLevelCount(Fake *, void *) { gLog.push_back(0x90); return gLevelCount; }
// The world's bounds: 0 to 64 (floats, slots 75 to 78) and tiles 0 to 63 (ints, slots 81 to 84).
template <int Slot> float __fastcall WorldBoundF(Fake *, void *) { gLog.push_back(0xb0 + Slot); return Slot < 77 ? 0.0f : 64.0f; }
template <int Slot> int32_t __fastcall WorldBound(Fake *, void *) { gLog.push_back(0xb0 + Slot); return Slot < 83 ? 0 : 63; }
float __fastcall WorldWallHeight(Fake *, void *) { gLog.push_back(0x95); return gWallHeight; }

double __cdecl StandGround(const WorldPoint *point)
{
    gLog.insert(gLog.end(), {0x6d, Bits(point->x), Bits(point->y), uint32_t(point->level)});
    return double(point->level) * 3.0 + double(int32_t(std::floor(point->x)) & 3) * 0.25 + (point->y < 2.0f ? 0.5 : 0.0);
}

std::vector<uint32_t> gRead;
size_t gReadAt;
uint32_t __fastcall GetWord(Fake *, void *, uint32_t *out)
{
    gLog.push_back(0x51);
    *out = gReadAt < gRead.size() ? gRead[gReadAt] : 0;
    ++gReadAt;
    return 1;
}
uint32_t __fastcall SetWord(Fake *, void *, uint32_t value)
{
    gLog.insert(gLog.end(), {0x53u, value});
    return 1;
}
const void *gInVt[13], *gOutVt[13];
Fake gIn{gInVt}, gOut{gOutVt};

// Unset slots of the fakes fault at an address naming them (base + slot), so a missed callee shows in the report.
template <uint32_t Base, uint32_t Slot> void __fastcall Unset() { *reinterpret_cast<volatile uint32_t *>(uintptr_t(Base + Slot)) = 0; }
template <uint32_t Base, size_t N, uint32_t... S> void FillUnset(const void *(&vt)[N], std::integer_sequence<uint32_t, S...>)
{
    ((vt[S] = vt[S] ? vt[S] : reinterpret_cast<const void *>(&Unset<Base, S>)), ...);
}

void *__cdecl GameNew(size_t n)
{
    void *const p = ::operator new(n);
    std::memset(p, 0xc5, n);
    return p;
}
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// ---- operations ----
// A coordinate: whole or half tiles mostly, now and then a fraction off.
float Coordinate()
{
    float v = float(Draw(13)) * (Draw(4) ? 1.0f : 0.5f);
    const uint32_t kind = Draw(12);
    if (kind == 0) v += 0.25f;
    if (kind == 1) v -= 0.01f;
    if (kind == 2) v = std::nextafter(v, 100.0f);
    return v;
}
int32_t Level() { return int32_t(Draw(4)); }
int32_t AnyId()
{
    if (!gIds.empty() && Draw(4)) return gIds[Draw(uint32_t(gIds.size()))];
    return int32_t(Draw(16)) - 1;
}
// A roof's corners: {x, y, level word} each, b mostly beyond a.
void Corners(float *a, float *b)
{
    // On whole tiles and in order, as the game's roof tool places them (otherwise the original's height builders leave
    // heights unwritten or computed from stale stack); query points keep Coordinate's off-grid steps.
    a[0] = float(Draw(13));
    a[1] = float(Draw(13));
    b[0] = a[0] + float(1 + Draw(6));
    b[1] = a[1] + float(1 + Draw(6));
    const uint32_t level = uint32_t(Level());
    std::memcpy(&a[2], &level, 4);
    std::memcpy(&b[2], &level, 4);
}
// The game's corner layout from a test's float[3] (the level word stored by memcpy).
tRoofCorner AsCorner(const float *c)
{
    tRoofCorner corner;
    std::memcpy(&corner, c, sizeof corner);
    return corner;
}

float Pitch()
{
    static const float kPitches[] = {0.5f, 0.25f, 1.0f, 0.75f, 0.0f, 2.0f, 0.3f};
    return kPitches[Draw(7)];
}

// An explicit id for a new roof: one the level maps do not hold (nor, for a stream, one it already names), as on a
// load or an undo; the game never re-adds a held id, which would leave the old roof orphaned in its level's map.
int32_t NewId(uint32_t id, std::vector<int32_t> *named)
{
    auto taken = [&](int32_t at) {
        return std::find(gLevelIds.begin(), gLevelIds.end(), at) != gLevelIds.end() ||
               (named && std::find(named->begin(), named->end(), at) != named->end());
    };
    int32_t at = int32_t(id);
    if (!named) return taken(at) ? -1 : at;
    while (taken(at)) at += 16;
    named->push_back(at);
    return at;
}

// An id the layer holds a roof for, or -1. The id map can name roofs the level maps no longer hold (Shutdown empties
// only the level maps), and the game's callers take their ids from the level lists.
int32_t HeldId(cIWorldRoof *face)
{
    if (gIds.empty()) return -1;
    const int32_t id = gIds[Draw(uint32_t(gIds.size()))];
    return face->GetRoof(id) ? id : -1;
}

void Step(cIWorldRoof *face, Log &out)
{
    const WorldPoint point{Coordinate(), Coordinate(), Level()};
    RoofIds ids;
    ids.reserve(256);
    if (Draw(4) == 0) ids.push_back(1234);
    auto listed = [&] {
        out.push_back(uint32_t(ids.size()));
        for (int32_t i : ids) out.push_back(uint32_t(i));
    };
    float a[3], b[3];
    const uint32_t op = Draw(28);
    out.push_back(op);
    switch (op) {
    case 0: case 1: case 2: case 3: {
        Corners(a, b);
        if (Draw(6) == 0) { // only the posted spec reads the second corner's level
            const uint32_t other = uint32_t(Level());
            std::memcpy(&b[2], &other, 4);
        }
        const int32_t id = Draw(3) ? -1 : NewId(Draw(14), nullptr);
        const int32_t type = int32_t(Draw(24));
        const bool diagonal = type == 10 || type == 11 || type == 13 || type == 20 || type == 21;
        if (diagonal && Draw(3) == 0) std::swap(a[1], b[1]); // a diagonal roof's other orientation
        const tRoofCorner ca = AsCorner(a), cb = AsCorner(b);
        out.push_back(uint32_t(face->AddRoof(&ca, &cb, type, Pitch(), Draw(3), id)));
        break;
    }
    case 4: {
        Corners(a, b);
        const int32_t id = Draw(3) ? -1 : NewId(Draw(14), nullptr);
        const tRoofCorner ca = AsCorner(a), cb = AsCorner(b);
        out.push_back(uint32_t(face->AddRoofQuietly(&ca, &cb, int32_t(Draw(24)), Draw(3), id)));
        break;
    }
    case 5: out.push_back(face->RemoveRoof(AnyId())); break;
    case 6: out.push_back(face->DeleteRoof(AnyId())); break;
    case 7:
        switch (Draw(3)) {
        case 0: face->PostAllRoofsChanged(); break;
        case 1: face->PostRefresh(); break;
        default: out.push_back(face->UnidentifiedSlot14(Draw(5))); break;
        }
        break;
    case 8: out.push_back(face->PostLevelChanged(int32_t(Draw(7)) - 1)); break;
    case 9:
        switch (Draw(8)) {
        case 0: face->SetRoofPattern(Draw(3) ? 0x1000 + Draw(5) : gRng()); break;
        case 1: out.push_back(face->GetRoofPattern()); break;
        case 2: face->SetPitch(Pitch()); break;
        case 3: out.push_back(Bits(face->GetPitch())); break;
        case 4: face->SetRoofPitch(AnyId(), Pitch()); break;
        case 5: face->SetVisible(Draw(2) != 0); break;
        case 6: out.push_back(face->IsVisible()); break;
        default: out.push_back(face->GetRoofCount()); break;
        }
        break;
    case 10: out.push_back(Bits(face->CeilingHeightAt(&point, Draw(2) != 0))); break;
    case 11: out.push_back(Bits(face->RoofCeilingHeightAt(&point))); break;
    case 12: {
        int32_t level = 0x5e5e;
        out.push_back(Bits(face->TopRoofHeight(point.x, point.y, &level, Draw(2) != 0)));
        out.push_back(uint32_t(level));
        break;
    }
    case 13: {
        const tRoofObject *const roof = face->GetRoof(AnyId());
        out.push_back(roof != nullptr);
        if (roof) DumpRoof(out, reinterpret_cast<const uint8_t *>(roof) - 8);
        break;
    }
    case 14:
        switch (Draw(4)) {
        case 0: face->GetRoofIdsOnLevel(&ids, Level(), Draw(2) != 0); break;
        case 1: face->GetRoofIdsOfType(&ids, int32_t(Draw(5)) - 1, int32_t(Draw(24))); break;
        case 2: face->GetAllRoofIds(&ids); break;
        default: {
            const float x0 = Coordinate(), y0 = Coordinate();
            face->ListRoofsInRect(&ids, int32_t(Draw(6)) - 1, x0, x0 + Coordinate(), y0, y0 + Coordinate());
            break;
        }
        }
        listed();
        break;
    case 15: out.push_back(Bits(face->RoofHeightAt(AnyId(), point.x, point.y, Level(), Draw(2) != 0))); break;
    case 16: {
        const WorldPoint p{point.x, point.y, int32_t(Draw(5)) - 1};
        out.push_back(face->HasRoofAt(&p, Draw(2) != 0));
        break;
    }
    case 17: {
        const float at[3] = {point.x, point.y, float(point.level)};
        switch (Draw(5)) {
        case 0: out.push_back(face->RoofContainsPoint(AnyId(), at)); break;
        case 1: out.push_back(face->RidgeEdgesAt(AnyId(), point.x, point.y, point.level)); break;
        case 2: out.push_back(face->HipEdgesAt(AnyId(), point.x, point.y, point.level)); break;
        case 3: out.push_back(face->IsOverEavesAt(AnyId(), point.x, point.y)); break;
        default: out.push_back(face->HasGableEnds(AnyId())); break;
        }
        break;
    }
    case 18: {
        const int32_t id = HeldId(face);
        if (Draw(2) || id < 0) {
            const WorldPoint p{point.x, point.y, Draw(5) ? point.level : -1};
            out.push_back(face->IsOnAnyGableEnd(&p));
        } else {
            out.push_back(face->IsOnGableEnd(id, &point));
        }
        break;
    }
    case 19:
        if (Draw(2)) {
            static const float kClearances[] = {0.5f, 2.0f, 3.0f, 0.1f, 10.0f};
            out.push_back(face->IsClearOfRoofs(kClearances[Draw(5)], &point, Draw(2) != 0));
        } else {
            const int32_t tile[3] = {int32_t(point.x), int32_t(point.y), point.level};
            out.push_back(face->TileUnderRoof(tile));
        }
        break;
    case 20: {
        float normal[3] = {7.0f, 7.0f, 7.0f};
        const int32_t id = HeldId(face);
        if (Draw(2) || id < 0) {
            out.push_back(face->RoofNormalAt(point.x, point.y, point.level, normal));
        } else {
            const tRoofObject *const roof = face->GetRoof(id);
            const float height = Draw(3) ? face->RoofHeightAt(id, point.x, point.y, int32_t(roof->mLevel), true)
                                         : float(Draw(8)) * 0.5f;
            out.push_back(face->SurfaceNormalAt(id, point.x, point.y, height, normal));
        }
        out.insert(out.end(), {Bits(normal[0]), Bits(normal[1]), Bits(normal[2])});
        break;
    }
    case 21:
        if (Draw(2)) face->Write(reinterpret_cast<void *>(uintptr_t(0x1000 + Draw(9))));
        else if (Draw(3) == 0) face->Load(reinterpret_cast<void *>(uintptr_t(0x2000 + Draw(9))));
        break;
    case 22: {
        void *raw = nullptr;
        face->QueryInterface(cWorldRoof::kSerializableIID, &raw);
        auto *const serial = static_cast<cIGZSerializable *>(raw);
        out.push_back(P(raw) - P(gObject));
        out.push_back(serial->GetGZCLSID());
        out.push_back(serial->Write(reinterpret_cast<ifaces::cIGZOStream *>(&gOut)));
        out.push_back(serial->Release());
        break;
    }
    case 23: {
        void *raw = nullptr;
        face->QueryInterface(cWorldRoof::kSerializableIID, &raw);
        auto *const serial = static_cast<cIGZSerializable *>(raw);
        const uint32_t version = Draw(8) ? 1 + Draw(3) : Draw(2) * 4;
        const uint32_t count = Draw(4) ? Draw(5) : 0;
        gRead = {Draw(10) ? cWorldRoof::kClassId : 0xab9406a0u, version, count};
        std::vector<int32_t> streamIds;
        for (uint32_t i = 0; i < count; ++i) {
            Corners(a, b);
            const uint32_t level = Word(reinterpret_cast<const uint8_t *>(&a[2]));
            gRead.insert(gRead.end(), {uint32_t(NewId(Draw(16), &streamIds)), Bits(a[0]), Bits(a[1]), level, Bits(b[0]), Bits(b[1]), Draw(6) ? level : uint32_t(Level()), Draw(24),
                                       0x2000 + Draw(3)});
            if (version > 1) gRead.push_back(Bits(Pitch()));
            if (version > 2) gRead.push_back(Draw(3));
        }
        gReadAt = 0;
        out.push_back(serial->Read(reinterpret_cast<ifaces::cIGZIStream *>(&gIn)));
        out.push_back(uint32_t(gReadAt));
        serial->Release();
        break;
    }
    case 24: {
        static const uint32_t kIds[] = {cWorldRoof::kIID, cWorldRoof::kSerializableIID, 1, 0x1234, cWorldRoof::kClassId};
        void *faces[3] = {face, nullptr, nullptr};
        face->QueryInterface(1, &faces[1]);
        face->QueryInterface(cWorldRoof::kSerializableIID, &faces[2]);
        const uint32_t riid = kIds[Draw(5)];
        for (void *from : faces) {
            void *got = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            out.push_back(static_cast<cIGZUnknown *>(from)->QueryInterface(riid, &got));
            const bool answered = P(got) != 0x5e5e5e5e;
            out.push_back(answered ? P(got) - P(gObject) : 1);
            if (answered && got) out.push_back(static_cast<cIGZUnknown *>(got)->Release());
            out.push_back(static_cast<cIGZUnknown *>(from)->QueryInterface(riid, nullptr)); // no out: refused
        }
        static_cast<cIGZUnknown *>(faces[1])->Release();
        static_cast<cIGZUnknown *>(faces[2])->Release();
        break;
    }
    case 25: {
        // A roof one level up whose box (not its slopes) holds a point over a roof on the point's own level:
        // IsClearOfRoofs' RoofHeightAbove falls back to the ground there (0x80e760's level + 1 / NearCorners path).
        Corners(a, b);
        const int32_t level = int32_t(Draw(14));
        std::memcpy(&a[2], &level, 4);
        std::memcpy(&b[2], &level, 4);
        const tRoofCorner lowA = AsCorner(a), lowB = AsCorner(b);
        out.push_back(uint32_t(face->AddRoof(&lowA, &lowB, int32_t(Draw(24)), Pitch(), Draw(3), -1)));
        const int32_t upper = level + 1;
        std::memcpy(&a[2], &upper, 4);
        std::memcpy(&b[2], &upper, 4);
        // Flat at an elevation of -1, the upper roof answers exactly -1, the original's mark for "not on a slope".
        const tRoofCorner upA = AsCorner(a), upB = AsCorner(b);
        out.push_back(uint32_t(face->AddRoof(&upA, &upB, int32_t(Draw(24)), Draw(2) ? 0.0f : Pitch(), Draw(3), -1)));
        const WorldPoint inside{a[0] + (b[0] - a[0]) * float(Draw(9)) / 8.0f,
                                a[1] + (b[1] - a[1]) * float(Draw(9)) / 8.0f, level};
        static const float kClearances[] = {0.5f, 2.0f, 3.0f, 0.1f, 10.0f};
        out.push_back(face->IsClearOfRoofs(kClearances[Draw(5)], &inside, Draw(2) != 0));
        break;
    }
    case 26: {
        // Directed layouts the random ops rarely meet. The level stays clear of the top slot for the room roof's tiles.
        Corners(a, b);
        const int32_t level = int32_t(Draw(14));
        auto add = [&](float x0, float y0, float x1, float y1, int32_t type, float pitch) {
            const tRoofCorner c0{x0, y0, uint32_t(level)}, c1{x1, y1, uint32_t(level)};
            const int32_t id = face->AddRoof(&c0, &c1, type, pitch, 0, -1);
            out.push_back(uint32_t(id));
            return id;
        };
        static const int32_t kDiagonal[] = {10, 11, 13, 14, 20, 21};
        switch (Draw(4)) {
        case 0: {
            // Roofs meeting along an edge or at a corner: RoofNormalAt's several normals (0x80deb0).
            const int32_t type = int32_t(Draw(24));
            const float pitch = Pitch();
            const float w = b[0] - a[0], h = b[1] - a[1];
            // Unlike roofs: normals that do not cancel, so their order shows. At one pitch their z ties, so the set's
            // x-then-y order alone decides the order of the sum.
            const uint32_t mixing = Draw(3); // 0 like roofs, 1 unlike types at one pitch, 2 unlike types and pitches
            const auto addOther = [&](float x0, float y0, float x1, float y1) {
                const int32_t otherType = mixing ? int32_t(Draw(24)) : type;
                const float otherPitch = mixing == 2 ? Pitch() : pitch;
                add(x0, y0, x1, y1, otherType, otherPitch);
            };
            add(a[0], a[1], b[0], b[1], type, pitch);
            addOther(b[0], a[1], b[0] + w, b[1]);
            addOther(a[0], b[1], b[0], b[1] + h);
            addOther(b[0], b[1], b[0] + w, b[1] + h);
            float normal[3] = {7.0f, 7.0f, 7.0f};
            const float y = Draw(2) ? b[1] : a[1] + h * float(Draw(9)) / 8.0f;
            out.push_back(face->RoofNormalAt(b[0], y, level, normal));
            out.insert(out.end(), {Bits(normal[0]), Bits(normal[1]), Bits(normal[2])});
            break;
        }
        case 1: {
            // A wide room roof and tiles one level up across its wall-inset bounds (0x80e490).
            b[0] = a[0] + float(4 + Draw(8));
            b[1] = a[1] + float(4 + Draw(8));
            add(a[0], a[1], b[0], b[1], 6, Pitch());
            for (unsigned i = 0; i < 4; ++i) {
                const int32_t tile[3] = {int32_t(a[0]) + int32_t(Draw(unsigned(b[0] - a[0]) + 3)) - 1,
                                         int32_t(a[1]) + int32_t(Draw(unsigned(b[1] - a[1]) + 3)) - 1,
                                         level + int32_t(Draw(3))};
                out.push_back(face->TileUnderRoof(tile));
            }
            break;
        }
        case 2: {
            // A square anti-diagonal roof (the low corner's y the high one) of the single-edge types, with points on
            // both unit-slope lines through its corners, inside the box and out: the only roofs on which 0x80f1f0's
            // tie on which side is the wide one moves edges 0 and 3. (Such a roof's ridge flags send 13 and 21 to
            // edges 0 and 3 together and 14 to edges 1 and 2, so the tie cannot change an answer.)
            static const int32_t kSingleEdge[] = {13, 14, 21};
            const float side = float(1 + Draw(6));
            const float x0 = a[0], y0 = a[1] + side, x1 = a[0] + side, y1 = a[1];
            const int32_t id = add(x0, y0, x1, y1, kSingleEdge[Draw(3)], Pitch());
            if (id < 0) break;
            for (unsigned i = 0; i < 4; ++i) {
                const float x = x0 + float(Draw(unsigned(side) + 3)) - 1.0f;
                const float y = (Draw(2) ? y0 - x0 : y1 - x1) + x;
                const WorldPoint at{x, y, level};
                out.push_back(face->IsOnGableEnd(id, &at));
            }
            break;
        }
        default: {
            // Points on the four unit-slope lines through a roof's corners (the diagonal gable edges, 0x80f1f0) or on
            // its box's sides (0x80ebf0).
            const int32_t type = Draw(2) ? kDiagonal[Draw(6)] : int32_t(Draw(24));
            if (Draw(2)) b[1] = a[1] + (b[0] - a[0]); // square: the single-edge cases tell the diagonals apart
            if (Draw(2)) std::swap(a[1], b[1]);
            const int32_t id = add(a[0], a[1], b[0], b[1], type, Pitch());
            if (id < 0) break;
            for (unsigned i = 0; i < 4; ++i) {
                float x = a[0] + float(Draw(unsigned(b[0] - a[0]) + 1));
                const float *const corner = Draw(2) ? a : b;
                float y = corner[1] + (Draw(2) ? x - corner[0] : corner[0] - x);
                if (Draw(2)) { // or on the box's sides, the orthogonal gables
                    const float lowY = (std::min)(a[1], b[1]), highY = (std::max)(a[1], b[1]);
                    const float side = lowY + float(Draw(unsigned(highY - lowY) + 1));
                    if (Draw(2)) { x = Draw(2) ? a[0] : b[0]; y = side; }
                    else y = Draw(2) ? lowY : highY;
                }
                const WorldPoint at{x, y, level};
                out.push_back(face->IsOnGableEnd(id, &at));
            }
            break;
        }
        }
        break;
    }
    default:
        switch (Draw(8)) {
        case 0: face->Reset(); break;
        case 1:
            out.push_back(face->Shutdown());
            out.push_back(face->Init());
            break;
        case 2: out.push_back(face->Init()); break;
        default:
            out.push_back(face->AddRef());
            out.push_back(face->Release());
            break;
        }
        break;
    }
}

} // namespace worldroof_test

DIFF_TEST(WorldRoof_Run, 0x80e5e0)
{
    // Also reached: 0x80d0e0, 0x80d300, 0x80d370, 0x80d390, 0x80d410, 0x80d570, 0x80d680, 0x80d6e0, 0x80dd90, 0x80ddc0,
    // 0x80deb0, 0x80e180, 0x80e2d0, 0x80e490, 0x80e640, 0x80e650, 0x80e760, 0x80e8d0, 0x80e970, 0x80e9c0, 0x80ea50,
    // 0x80eb40, 0x80ebf0, 0x80ef40, 0x80eff0, 0x80f0a0, 0x80f150, 0x80f170, 0x80f1b0, 0x80f1f0, 0x80f370, 0x80f3bb,
    // 0x80f3c3, 0x80f3d0, 0x80f580, 0x80f5f0, 0x80fb50, 0x80fc30, 0x80fd90, 0x80fed0, 0x80ff70, 0x80ffa0, 0x810090,
    // 0x810170, 0x810270, 0x8102b0, 0x810420, 0x8104c0, 0x810690.
    using namespace worldroof_test;
    svcfx::AllocatorScope allocator; // the messages and the id lists
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn server(0x9c5a89, &GetCachedMessageServer, &StandServer);
    shape::StandIn ground(0x7e4680, &worldheights::GroundHeightAt, &StandGround);
    gPersistVt[72] = reinterpret_cast<const void *>(&PersistWrite);
    gPersistVt[73] = reinterpret_cast<const void *>(&PersistRead);
    for (const void **vt : {gInVt, gOutVt}) {
        for (unsigned slot : {8u, 9u, 12u}) vt[slot] = vt == gInVt ? reinterpret_cast<const void *>(&GetWord)
                                                                  : reinterpret_cast<const void *>(&SetWord);
    }
    gFrameworkVt[5] = reinterpret_cast<const void *>(&GetService);
    gWorldVt[1] = reinterpret_cast<const void *>(&WorldAddRef);
    gWorldVt[2] = reinterpret_cast<const void *>(&WorldRelease);
    gWorldVt[62] = reinterpret_cast<const void *>(&WorldElevation);
    gWorldVt[75] = reinterpret_cast<const void *>(&WorldBoundF<75>);
    gWorldVt[76] = reinterpret_cast<const void *>(&WorldBoundF<76>);
    gWorldVt[77] = reinterpret_cast<const void *>(&WorldBoundF<77>);
    gWorldVt[78] = reinterpret_cast<const void *>(&WorldBoundF<78>);
    gWorldVt[81] = reinterpret_cast<const void *>(&WorldBound<81>);
    gWorldVt[82] = reinterpret_cast<const void *>(&WorldBound<82>);
    gWorldVt[83] = reinterpret_cast<const void *>(&WorldBound<83>);
    gWorldVt[84] = reinterpret_cast<const void *>(&WorldBound<84>);
    gWorldVt[89] = reinterpret_cast<const void *>(&WorldMaxLevel);
    gWorldVt[90] = reinterpret_cast<const void *>(&WorldLevelCount);
    gWorldVt[95] = reinterpret_cast<const void *>(&WorldWallHeight);

    FillUnset<0x1000>(gWorldVt, std::make_integer_sequence<uint32_t, 100>());
    FillUnset<0x2000>(gFrameworkVt, std::make_integer_sequence<uint32_t, 8>());
    FillUnset<0x3000>(gInVt, std::make_integer_sequence<uint32_t, 13>());
    FillUnset<0x4000>(gOutVt, std::make_integer_sequence<uint32_t, 13>());
    FillUnset<0x5000>(gPersistVt, std::make_integer_sequence<uint32_t, 74>());

    // The cached cells (the image's, and ours where our build owns them apart).
    void **const cells[] = {GameAddress<void *>(0x10faf6c), reinterpret_cast<void **>(&ts2_rva_10faf6c),
                            GameAddress<void *>(0x10cc45c), reinterpret_cast<void **>(&ts2_rva_10cc45c),
                            GameAddress<void *>(0x10c9378), &GlobalFrameworkFace()};
    void *const fakes[] = {&gPersist, &gPersist, &gWorld, &gWorld, &gFramework, &gFramework};
    void *saved[6];
    for (int i = 0; i < 6; ++i) {
        saved[i] = *cells[i];
        *cells[i] = fakes[i];
    }

    for (uint32_t seed = 1; seed <= 1500; ++seed) {
        Log logs[2];
        std::vector<size_t> stepAt; // where each step's words start (both sides agree up to the first difference)
        for (int side = 0; side < 2; ++side) {
            gRng.seed(seed);
            gLog.clear();
            gIds.clear();
            gLevelCount = 1 + int32_t(Draw(6));
            static const float kElevations[] = {0.0f, 1.5f, -2.0f, 3.25f, -1.0f, -4.0f};
            gElevation = kElevations[Draw(6)];
            gWallHeight = Draw(4) ? 3.0f : 2.5f;
            cIWorldRoof *const face = side
                ? cWorldRoofAdapters::Create()
                : reinterpret_cast<cIWorldRoof *(__cdecl *)()>(GameAddress<void>(0x80e5e0))();
            gObject = reinterpret_cast<const uint8_t *>(face) - 8;
            Log &out = logs[side];
            DumpState(out);
            face->AddRef();
            out.push_back(face->Init());
            out.insert(out.end(), gLog.begin(), gLog.end());
            gLog.clear();
            DumpState(out);
            const uint32_t steps = 10 + Draw(50);
            for (uint32_t i = 0; i < steps; ++i) {
                if (side == 0) stepAt.push_back(out.size());
                Step(face, out);
                for (cIGZUnknown *held : gHeld) gLog.push_back(held->Release());
                gHeld.clear();
                out.insert(out.end(), gLog.begin(), gLog.end());
                gLog.clear();
                DumpState(out);
            }
            gObject = nullptr;
            out.push_back(face->Release());
            out.insert(out.end(), gLog.begin(), gLog.end());
            gLog.clear();
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) {
            size_t at = 0;
            while (at < logs[0].size() && at < logs[1].size() && logs[0][at] == logs[1][at]) ++at;
            size_t step = 0;
            while (step + 1 < stepAt.size() && stepAt[step + 1] <= at) ++step;
            const size_t start = stepAt.empty() ? 0 : stepAt[step];
            ctx.Fail("seed %u: logs differ at %zu (%zu / %zu words), step %zu (op %u) word %zu: %#x / %#x", seed, at,
                     logs[0].size(), logs[1].size(), step, start < logs[0].size() ? logs[0][start] : 0, at - start,
                     at < logs[0].size() ? logs[0][at] : 0, at < logs[1].size() ? logs[1][at] : 0);
            break;
        }
    }
    for (int i = 0; i < 6; ++i) *cells[i] = saved[i];
}
