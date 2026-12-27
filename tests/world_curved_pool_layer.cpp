// Differential test for nTSWorld::cWorldCurvedPool (lane 261207f, src/world/cWorldCurvedPool.h).
//
// WorldCurvedPoolLayer_Run: a layer from the original factory (0x812ed0, constructor 0x812620, game vtables 0xe04ce8 /
// 0xe04d04 / 0xe04d50) against one from ours, each driven through its own vtables by the same random operations, so a
// slot-order mistake calls the wrong function: Init (0x811290), Shutdown (0x813200), the face's Write / Load (0x80ff70,
// 0x80f1b0), Reset (0x812f40), AddPool (0x8128b0, with 0x812970), RemovePool (0x8130b0), GetPool (0x8117f0), ListPools
// (0x810d80), the border and inside lists (0x812b10, 0x8129d0), FindPoolAt (0x812ca0), IsInPool (0x812d50), slots 16 and
// 17, QueryInterface (0x812f60; thunks 0x812fab, 0x812fb3) on every face, GetGZCLSID (0x812f30), Write (0x813210), Read
// (0x812fc0), then the last Release (deleting destructor 0x812890, destructor 0x812860). The message server (0x9c5a89),
// the persist system and the streams are recorders; a sent message is logged with the layer's contents at that moment.
// Compared after every operation: the result, the log, the count, both words at +0x10 / +0x14, the map's load factor,
// size and bucket words, and every node in list order.
//
// Narrowing: the id lists are reserved up front, so neither side grows one (vector growth is STL code, 0x41dbd0).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "ifaces/cIGZIStream.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "world/WorldService.h"
#include "world/cWorldCurvedPool.h"

#include <cstring>
#include <limits>
#include <new>
#include <random>
#include <vector>

namespace worldcurvedpool_test {

using namespace nTSWorld;
using Log = std::vector<uint32_t>;

Log gLog;
std::mt19937 gRng;
uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }
uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
const uint8_t *gObject; // the layer under test (its base)

uint32_t Word(const uint8_t *at)
{
    uint32_t w;
    std::memcpy(&w, at, 4);
    return w;
}

// The layer's state, read raw: the same reader for both sides.
void DumpState(Log &out)
{
    if (!gObject) return;
    out.push_back(Word(gObject + 4));
    out.push_back(Word(gObject + 0x10));
    out.push_back(Word(gObject + 0x14));
    out.push_back(Word(gObject + 0x18));
    out.push_back(Word(gObject + 0x20));
    out.push_back(Word(gObject + 0x30));
    out.push_back(Word(gObject + 0x34));
    const uint8_t *const head = reinterpret_cast<const uint8_t *>(uintptr_t(Word(gObject + 0x1c)));
    for (uint32_t node = Word(head); node != P(head); node = Word(reinterpret_cast<const uint8_t *>(uintptr_t(node)))) {
        for (unsigned i = 2; i < 8; ++i) out.push_back(Word(reinterpret_cast<const uint8_t *>(uintptr_t(node)) + 4 * i));
    }
}

// ---- recorders ----
struct Fake {
    const void *const *vt;
};
uint32_t __fastcall Count(void *, void *) { return 1; }

uint32_t __fastcall Send(Fake *, void *, uint32_t *message)
{
    gLog.push_back(0x5e4d);
    for (unsigned i = 1; i < 4; ++i) gLog.push_back(i == 2 ? message[i] & 0xff : message[i]); // count, flags, type
    gLog.push_back(message[4]);                                                             // data 1
    DumpState(gLog);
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

std::vector<uint32_t> gRead;
size_t gReadAt;
uint32_t __fastcall GetSigned(Fake *, void *, uint32_t *out)
{
    gLog.push_back(0x51);
    *out = gReadAt < gRead.size() ? gRead[gReadAt] : 0;
    ++gReadAt;
    return 1;
}
uint32_t __fastcall GetUnsigned(Fake *, void *, uint32_t *out)
{
    gLog.push_back(0x52);
    *out = gReadAt < gRead.size() ? gRead[gReadAt] : 0;
    ++gReadAt;
    return 1;
}
uint32_t __fastcall SetSigned(Fake *, void *, uint32_t value)
{
    gLog.insert(gLog.end(), {0x53u, value});
    return 1;
}
uint32_t __fastcall SetUnsigned(Fake *, void *, uint32_t value)
{
    gLog.insert(gLog.end(), {0x54u, value});
    return 1;
}
const void *gInVt[10], *gOutVt[10];
Fake gIn{gInVt}, gOut{gOutVt};

void *__cdecl GameNew(size_t n)
{
    void *const p = ::operator new(n);
    std::memset(p, 0xc5, n);
    return p;
}
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// ---- operations ----
float Coordinate()
{
    if (Draw(40) == 0) return std::numeric_limits<float>::quiet_NaN();
    static const float kOffsets[] = {0.0f, 0.005f, -0.005f, 0.02f, -0.02f, 0.5f, 0.41f, 0.43f};
    return float(int(Draw(11)) - 5) + kOffsets[Draw(8)];
}

void Step(cIWorldCurvedPool *face, Log &out)
{
    int32_t a[3] = {int(Draw(9)) - 4, int(Draw(9)) - 4, int(Draw(3)) - 1};
    int32_t b[2] = {int(Draw(9)) - 4, int(Draw(9)) - 4};
    static const uint32_t kDirections[] = {0, 2, 4, 6, 0, 2, 4, 6, 1, 8};
    const uint32_t direction = kDirections[Draw(10)];
    const int32_t id = Draw(2) ? -1 : int(Draw(10)) - 2;
    CurvedPoolIds ids;
    ids.reserve(64);
    if (Draw(3) == 0) ids.push_back(1234);
    auto listed = [&] {
        out.push_back(uint32_t(ids.size()));
        for (int32_t i : ids) out.push_back(uint32_t(i));
    };
    const uint32_t op = Draw(19);
    out.push_back(op);
    switch (op) {
    case 0: case 1: case 2: out.push_back(uint32_t(face->AddPool(a, direction, id))); break;
    case 3: out.push_back(face->RemovePool(int(Draw(10)) - 2)); break;
    case 4: {
        const CurvedPoolRecord *const pool = face->GetPool(int(Draw(10)) - 2);
        out.push_back(pool != nullptr);
        if (pool)
            out.insert(out.end(), {uint32_t(pool->mId), uint32_t(pool->mTile[0]), uint32_t(pool->mTile[1]),
                                   uint32_t(pool->mTile[2]), pool->mDirection});
        break;
    }
    case 5: face->ListPools(&ids); listed(); break;
    case 6: face->ListPoolsOnBorder(&ids, a, b); listed(); break;
    case 7: face->ListPoolsInside(&ids, a, b); listed(); break;
    case 8: {
        const float x = Coordinate(), y = Coordinate();
        int32_t found = -77;
        out.push_back(face->FindPoolAt(x, y, Draw(4) ? &found : nullptr));
        out.push_back(uint32_t(found));
        break;
    }
    case 9: case 10: {
        const float x = Coordinate(), y = Coordinate();
        out.push_back(face->IsInPool(x, y));
        break;
    }
    case 11: {
        out.push_back(face->CanAddPool(a, b));
        face->Ignored(1, 2, 3);
        break;
    }
    case 12: face->Write(reinterpret_cast<void *>(uintptr_t(0x1000 + Draw(9)))); break;
    case 13:
        if (Draw(3) == 0) face->Load(reinterpret_cast<void *>(uintptr_t(0x2000 + Draw(9))));
        break;
    case 14:
        if (Draw(4) == 0) face->Reset();
        else if (Draw(4) == 0) out.push_back(face->Shutdown());
        else out.push_back(face->Init());
        break;
    case 15: {
        void *raw = nullptr;
        face->QueryInterface(cWorldCurvedPool::kSerializableIID, &raw);
        auto *const serial = static_cast<cIGZSerializable *>(raw);
        out.push_back(P(raw) - P(gObject));
        out.push_back(serial->GetGZCLSID());
        out.push_back(serial->Write(reinterpret_cast<ifaces::cIGZOStream *>(&gOut)));
        out.push_back(serial->Release());
        break;
    }
    case 16: {
        void *raw = nullptr;
        face->QueryInterface(cWorldCurvedPool::kSerializableIID, &raw);
        auto *const serial = static_cast<cIGZSerializable *>(raw);
        const uint32_t count = Draw(5);
        gRead = {Draw(8) ? cWorldCurvedPool::kClassId : 5u, Draw(8) ? 1u : Draw(3) * 2, count};
        for (uint32_t i = 0; i < count; ++i)
            gRead.insert(gRead.end(), {uint32_t(int(Draw(14)) - 2), Draw(7) - 3, Draw(7) - 3, kDirections[Draw(10)]});
        gReadAt = 0;
        out.push_back(serial->Read(reinterpret_cast<ifaces::cIGZIStream *>(&gIn)));
        out.push_back(uint32_t(gReadAt));
        serial->Release();
        break;
    }
    case 17: {
        static const uint32_t kIds[] = {cWorldCurvedPool::kIID, cWorldCurvedPool::kSerializableIID, 1, 0x1234};
        void *faces[3] = {face, nullptr, nullptr};
        face->QueryInterface(1, &faces[1]);
        face->QueryInterface(cWorldCurvedPool::kSerializableIID, &faces[2]);
        const uint32_t riid = kIds[Draw(4)];
        for (void *from : faces) {
            void *got = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            out.push_back(static_cast<cIGZUnknown *>(from)->QueryInterface(riid, &got));
            const bool answered = P(got) != 0x5e5e5e5e;
            out.push_back(answered ? P(got) - P(gObject) : 1);
            if (answered) out.push_back(static_cast<cIGZUnknown *>(got)->Release());
            out.push_back(static_cast<cIGZUnknown *>(from)->QueryInterface(riid, nullptr));
        }
        static_cast<cIGZUnknown *>(faces[1])->Release();
        static_cast<cIGZUnknown *>(faces[2])->Release();
        break;
    }
    default:
        out.push_back(face->AddRef());
        out.push_back(face->Release());
        break;
    }
}

} // namespace worldcurvedpool_test

DIFF_TEST(WorldCurvedPoolLayer_Run, 0x812ed0)
{
    // Also reached: 0x812620, 0x812860, 0x812890, 0x812970, 0x8128b0, 0x8129d0, 0x812b10, 0x812ca0, 0x812d50, 0x812f40,
    // 0x812f60, 0x812fab, 0x812fb3, 0x812fc0, 0x8130b0, 0x813200, 0x813210, 0x812f30, 0x811290, 0x80ff70, 0x80f1b0,
    // 0x8117f0, 0x810d80.
    using namespace worldcurvedpool_test;
    svcfx::AllocatorScope allocator; // the messages (0x2c bytes from RZMemory, 0x1c03b7 and ours)
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn server(0x9c5a89, &GetCachedMessageServer, &StandServer);
    gPersistVt[72] = reinterpret_cast<const void *>(&PersistWrite);
    gPersistVt[73] = reinterpret_cast<const void *>(&PersistRead);
    gInVt[8] = reinterpret_cast<const void *>(&GetSigned);
    gInVt[9] = reinterpret_cast<const void *>(&GetUnsigned);
    gOutVt[8] = reinterpret_cast<const void *>(&SetSigned);
    gOutVt[9] = reinterpret_cast<const void *>(&SetUnsigned);

    // The cached cells (the image's, and ours where our build owns them apart).
    void **const cells[] = {GameAddress<void *>(0x10faf6c), reinterpret_cast<void **>(&ts2_rva_10faf6c),
                            GameAddress<void *>(0x10cc45c), reinterpret_cast<void **>(&ts2_rva_10cc45c)};
    void *saved[4];
    for (int i = 0; i < 4; ++i) saved[i] = *cells[i];
    *cells[0] = *cells[1] = &gPersist;
    *cells[2] = *cells[3] = &gServer; // any non-null world database

    for (uint32_t seed = 1; seed <= 3000; ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gRng.seed(seed);
            gLog.clear();
            cIWorldCurvedPool *const face = side
                ? cWorldCurvedPoolAdapters::Create()
                : reinterpret_cast<cIWorldCurvedPool *(__cdecl *)()>(GameAddress<void>(0x812ed0))();
            gObject = reinterpret_cast<const uint8_t *>(face) - 8;
            Log &out = logs[side];
            DumpState(out);
            face->AddRef();
            const uint32_t steps = 10 + Draw(60);
            for (uint32_t i = 0; i < steps; ++i) {
                Step(face, out);
                out.insert(out.end(), gLog.begin(), gLog.end());
                gLog.clear();
                DumpState(out);
            }
            gObject = nullptr;
            out.push_back(face->Release());
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) {
            size_t at = 0;
            while (at < logs[0].size() && at < logs[1].size() && logs[0][at] == logs[1][at]) ++at;
            ctx.Fail("seed %u: logs differ at %zu (%zu / %zu words): %#x / %#x", seed, at, logs[0].size(), logs[1].size(),
                     at < logs[0].size() ? logs[0][at] : 0, at < logs[1].size() ? logs[1][at] : 0);
            break;
        }
    }
    for (int i = 0; i < 4; ++i) *cells[i] = saved[i];
}
