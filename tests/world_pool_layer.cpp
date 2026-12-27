// Differential test for nTSWorld::cWorldPool (lane 261207f, src/world/cWorldPool.h).
//
// WorldPoolLayer_Run: a layer from the original factory (0x811220, constructor 0x810b00, game vtables 0xe04bd0 /
// 0xe04bec / 0xe04c38) against one from ours, each driven through its own vtables by the same random operations: Init
// (0x811290), Shutdown (0x8121e0), the face's Write / Load (0x80ff70, 0x80f1b0), Reset (0x8112e0), AddPool (0x810dc0,
// with 0x810fa0), RemovePool (0x811fc0), GetPool (0x8117f0), ListPools (0x810d80), the inside and border lists
// (0x8116c0, 0x811540), the cut test (0x811350), the remainders (0x8118e0), CanAddPool (0x811040), DepthAt (0x811840),
// QueryInterface (0x811e00; thunks 0x811e4b, 0x811e53) on every face, GetGZCLSID (0x811280), Write (0x8121f0), Read
// (0x811e60), then the last Release (deleting destructor 0x810d60, destructor 0x810d30). The message server
// (0x9c5a89), the persist system, the streams, the world database's GetDeckFoundation and the unreplaced 0x7e24f0 are
// recorders; a sent message is logged with its data object (and that object's QueryInterface) and the layer's contents
// at that moment. Compared after every operation: the result, the log, the count, the words at +0x10 / +0x14, the
// map's load factor, size and bucket words, and every node in list order.
//
// Narrowings: the id and rectangle lists are reserved up front, so neither side grows one (STL code); the word at
// +0x14 (the world database, which nothing reads) is not initialised by 0x810b00, so its fill reads as null here.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "game/vtable.h"
#include "ifaces/cIGZIStream.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "world/WorldCatalog.h"
#include "world/WorldService.h"
#include "world/cWorldPool.h"

#include <cmath>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace worldpool_test {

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
    // The constructor 0x810b00 leaves +0x14 as allocated (GameNew's fill) until Init; ours starts it null.
    out.push_back(Word(gObject + 0x14) == 0xc5c5c5c5 ? 0 : Word(gObject + 0x14));
    out.push_back(Word(gObject + 0x18));
    out.push_back(Word(gObject + 0x20));
    out.push_back(Word(gObject + 0x30));
    out.push_back(Word(gObject + 0x34));
    const uint8_t *const head = reinterpret_cast<const uint8_t *>(uintptr_t(Word(gObject + 0x1c)));
    for (uint32_t node = Word(head); node != P(head); node = Word(reinterpret_cast<const uint8_t *>(uintptr_t(node)))) {
        for (unsigned i = 2; i < 12; ++i) out.push_back(Word(reinterpret_cast<const uint8_t *>(uintptr_t(node)) + 4 * i));
    }
}

// ---- recorders ----
struct Fake {
    const void *const *vt;
};
uint32_t __fastcall Count(void *, void *) { return 1; }

// Sent messages and their data, each kept alive by one reference until the operation is over, so that what the sender
// failed to release (or released twice) shows in the counts.
std::vector<cIGZUnknown *> gHeld;

uint32_t __fastcall Send(Fake *, void *, uint32_t *message)
{
    gLog.push_back(0x5e4d);
    for (unsigned i = 1; i < 4; ++i) gLog.push_back(i == 2 ? message[i] & 0xff : message[i]); // count, flags, type
    auto *const data = VirtualCall<uint32_t *(__thiscall *)(void *), 32>(message);
    for (unsigned i = 1; i < 11; ++i) gLog.push_back(data[i]);
    auto *const unknown = reinterpret_cast<cIGZUnknown *>(data);
    static const uint32_t kAsk[] = {cPoolSpecData::kIID, 1, 0x1234};
    for (const uint32_t riid : kAsk) {
        void *got = nullptr;
        gLog.push_back(unknown->QueryInterface(riid, &got));
        gLog.push_back(got == data);
        if (got) gLog.push_back(unknown->Release());
        if (riid != cPoolSpecData::kIID) gLog.push_back(unknown->QueryInterface(riid, nullptr));
    }
    DumpState(gLog);
    for (cIGZUnknown *held : {reinterpret_cast<cIGZUnknown *>(message), unknown}) {
        held->AddRef();
        gHeld.push_back(held);
    }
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

uint32_t __fastcall Deck(Fake *, void *, const uint32_t *tile)
{
    gLog.insert(gLog.end(), {0xdecu, tile[0], tile[1], tile[2], tile[3] & 0xff});
    return Draw(1000);
}
bool __cdecl IsPoolFoundation(const uint32_t *foundation)
{
    gLog.insert(gLog.end(), {0x24f0u, *foundation});
    return (*foundation & 1) != 0;
}
const void *gWorldVt[59];
Fake gWorld{gWorldVt};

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
const void *gInVt[13], *gOutVt[13];
Fake gIn{gInVt}, gOut{gOutVt};

void *__cdecl GameNew(size_t n)
{
    void *const p = ::operator new(n);
    std::memset(p, 0xc5, n);
    return p;
}
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// ---- operations ----
uint32_t Bits(float f) { return Word(reinterpret_cast<const uint8_t *>(&f)); }
// A corner coordinate: mostly whole, sometimes off by a fraction or a few representable values.
float Coordinate()
{
    float v = float(int(Draw(9)) - 4);
    const uint32_t kind = Draw(16);
    if (kind == 0) v += 0.5f;
    if (kind == 1) v -= 0.005f;
    if (kind == 2) v += 0.02f;
    if (kind == 3 || kind == 4) {
        static const int kSteps[] = {1, 30, 31, 32, 33, 40};
        const float toward = kind == 3 ? -100.0f : 100.0f;
        for (int i = kSteps[Draw(6)]; i > 0; --i) v = std::nextafter(v, toward);
    }
    return v;
}

void Step(cIWorldPool *face, Log &out)
{
    float p[3] = {Coordinate(), Coordinate(), float(int(Draw(3)) - 1)};
    float q[3] = {Coordinate(), Coordinate(), 7.0f};
    int32_t a[2] = {int(Draw(9)) - 4, int(Draw(9)) - 4};
    int32_t b[2] = {int(Draw(9)) - 4, int(Draw(9)) - 4};
    if (Draw(12) == 0) { // about the size limit
        a[0] = a[1] = 0;
        b[0] = Draw(2) ? 30 : -30;
        b[1] = 29 + int(Draw(3));
    }
    const int32_t id = Draw(2) ? -1 : int(Draw(10)) - 2;
    PoolIds ids;
    ids.reserve(64);
    if (Draw(3) == 0) ids.push_back(1234);
    auto listed = [&] {
        out.push_back(uint32_t(ids.size()));
        for (int32_t i : ids) out.push_back(uint32_t(i));
    };
    const uint32_t op = Draw(21);
    out.push_back(op);
    switch (op) {
    case 0: case 1: case 2:
        out.push_back(uint32_t(face->AddPool(p, q, int(Draw(5)), float(Draw(7)) * 0.5f, float(Draw(7)) * 0.25f, id)));
        break;
    case 3: out.push_back(face->RemovePool(int(Draw(10)) - 2)); break;
    case 4: {
        const PoolRecord *const pool = face->GetPool(int(Draw(10)) - 2);
        out.push_back(pool != nullptr);
        if (pool) for (unsigned i = 0; i < 9; ++i) out.push_back(Word(reinterpret_cast<const uint8_t *>(pool) + 4 * i));
        break;
    }
    case 5: face->ListPools(&ids); listed(); break;
    case 6: face->ListPoolsOnBorder(&ids, a, b); listed(); break;
    case 7: face->ListPoolsInside(&ids, a, b); listed(); break;
    case 8: out.push_back(face->CutsPoolsCleanly(a, b)); break;
    case 9: {
        PoolRects rects;
        rects.reserve(128);
        face->ListRemainders(&rects, a, b);
        out.push_back(uint32_t(rects.size()));
        for (const PoolRect &r : rects) out.insert(out.end(), {Bits(r.minX), Bits(r.minY), Bits(r.maxX), Bits(r.maxY)});
        break;
    }
    case 10:
        if (Draw(6) == 0) { // two pools side by side that make one rectangle about the size limit
            const float from[3] = {0.0f, 0.0f, 0.0f}, to[3] = {20.0f, 30.0f, 0.0f};
            out.push_back(uint32_t(face->AddPool(from, to, 0, 0.0f, 0.0f, -1)));
            a[0] = 20;
            a[1] = 0;
            b[0] = 29 + int(Draw(3));
            b[1] = 30;
        }
        out.push_back(face->CanAddPool(a, b));
        break;
    case 11: out.push_back(Bits(face->DepthAt(p))); break;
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
        face->QueryInterface(cWorldPool::kSerializableIID, &raw);
        auto *const serial = static_cast<cIGZSerializable *>(raw);
        out.push_back(P(raw) - P(gObject));
        out.push_back(serial->GetGZCLSID());
        out.push_back(serial->Write(reinterpret_cast<ifaces::cIGZOStream *>(&gOut)));
        out.push_back(serial->Release());
        break;
    }
    case 16: {
        void *raw = nullptr;
        face->QueryInterface(cWorldPool::kSerializableIID, &raw);
        auto *const serial = static_cast<cIGZSerializable *>(raw);
        const uint32_t count = Draw(5);
        gRead = {Draw(8) ? cWorldPool::kClassId : 5u, Draw(8) ? 1u : Draw(3) * 2, count};
        for (uint32_t i = 0; i < count; ++i)
            gRead.insert(gRead.end(), {uint32_t(int(Draw(14)) - 2), Bits(Coordinate()), Bits(Coordinate()), Draw(3) - 1,
                                       Draw(6), Draw(6), Draw(5), Bits(0.5f * Draw(5)), Bits(0.25f * Draw(5))});
        gReadAt = 0;
        out.push_back(serial->Read(reinterpret_cast<ifaces::cIGZIStream *>(&gIn)));
        out.push_back(uint32_t(gReadAt));
        serial->Release();
        break;
    }
    case 17: {
        static const uint32_t kIds[] = {cWorldPool::kIID, cWorldPool::kSerializableIID, 1, 0x1234};
        void *faces[3] = {face, nullptr, nullptr};
        face->QueryInterface(1, &faces[1]);
        face->QueryInterface(cWorldPool::kSerializableIID, &faces[2]);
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

} // namespace worldpool_test

DIFF_TEST(WorldPoolLayer_Run, 0x811220)
{
    // Also reached: 0x810b00, 0x810d30, 0x810d60, 0x810d80, 0x810dc0, 0x810fa0, 0x811040, 0x811280, 0x811290,
    // 0x8112e0, 0x811350, 0x811540, 0x8116c0, 0x8117f0, 0x811840, 0x8118e0, 0x811e00, 0x811e4b, 0x811e53, 0x811e60,
    // 0x811fc0, 0x8121e0, 0x8121f0, 0x80ff70, 0x80f1b0.
    using namespace worldpool_test;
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
    gInVt[12] = reinterpret_cast<const void *>(&GetSigned); // floats go through as their bits
    gOutVt[12] = reinterpret_cast<const void *>(&SetSigned);
    gWorldVt[58] = reinterpret_cast<const void *>(&Deck);
    shape::StandIn poolFoundation(0x7e24f0, &worldcatalog::IsDeckFoundation, &IsPoolFoundation);

    // The cached cells (the image's, and ours where our build owns them apart).
    void **const cells[] = {GameAddress<void *>(0x10faf6c), reinterpret_cast<void **>(&ts2_rva_10faf6c),
                            GameAddress<void *>(0x10cc45c), reinterpret_cast<void **>(&ts2_rva_10cc45c)};
    void *saved[4];
    for (int i = 0; i < 4; ++i) saved[i] = *cells[i];
    *cells[0] = *cells[1] = &gPersist;
    *cells[2] = *cells[3] = &gWorld;

    for (uint32_t seed = 1; seed <= 3000; ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gRng.seed(seed);
            gLog.clear();
            cIWorldPool *const face = side
                ? cWorldPoolAdapters::Create()
                : reinterpret_cast<cIWorldPool *(__cdecl *)()>(GameAddress<void>(0x811220))();
            gObject = reinterpret_cast<const uint8_t *>(face) - 8;
            Log &out = logs[side];
            DumpState(out);
            face->AddRef();
            const uint32_t steps = 10 + Draw(60);
            for (uint32_t i = 0; i < steps; ++i) {
                Step(face, out);
                for (cIGZUnknown *held : gHeld) gLog.push_back(held->Release());
                gHeld.clear();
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
