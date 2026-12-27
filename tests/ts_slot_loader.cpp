// Shape tests for cTSSlotLoader (src/ts/cTSSlotLoader.h): the creator (0x4db2e0), the reference-counting slots of both
// faces, the key accessors of the persist-resource face at +4, the descriptor accessors, SetFileRef and the class id.
// Objects start as the same random bytes on both sides (guarded); the two table words are the game's tables on the
// original side and ours on ours (vtpair).
#include "difftest.h"
#include "free_scope.h"
#include "ts_services_fixture.h"
#include "rz/cRZVariant.h"
#include "ts/cTSSlotLoader.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {
template <size_t Off>
const void *TableAt()
{
    static cTSSlotLoader sample;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&sample) + Off, sizeof(vt));
    return vt;
}
const vtpair::Entry kPairs[] = {
    {"cTSSlotLoader", cTSSlotLoader::kVTable, &TableAt<0>},
    {"cTSSlotLoader persist face", cTSSlotLoader::kPersistVTable, &TableAt<4>},
};
REGISTER_VT_PAIRS(kPairs);

struct Guarded {
    uint8_t before[16];
    alignas(cTSSlotLoader) uint8_t object[sizeof(cTSSlotLoader)];
    uint8_t after[16];
};

// A fake package: its reference count is all the loader touches in SetFileRef.
struct FakeRef {
    void **vtable;
    int refs = 0;
};
void *gRefVTable[3];
FakeRef gRef{gRefVTable};
uint32_t __fastcall RefAdd(FakeRef *r, void *) { return uint32_t(++r->refs); }
uint32_t __fastcall RefRelease(FakeRef *r, void *) { return uint32_t(--r->refs); }

Guarded Seeded(uint32_t seed, bool gameSide)
{
    Guarded g;
    std::mt19937 rng(seed);
    for (auto &b : g.before) b = uint8_t(rng());
    for (auto &b : g.object) b = uint8_t(rng());
    for (auto &b : g.after) b = uint8_t(rng());
    for (int face = 0; face < 2; ++face) {
        uint32_t w = uint32_t(uintptr_t(face ? TableAt<4>() : TableAt<0>()));
        if (gameSide) w = vtpair::ToGame(w);
        std::memcpy(g.object + face * 4, &w, 4);
    }
    // The descriptor vector is empty: its random bytes would be a wild vector (both sides start from a real one).
    std::memset(g.object + 0x1c, 0, 0x18);
    return g;
}

bool SameAround(const Guarded &a, const Guarded &b, size_t from, size_t to)
{
    return std::memcmp(a.before, b.before, 16) == 0 && std::memcmp(a.after, b.after, 16) == 0 &&
           std::memcmp(a.object + from, b.object + from, to - from) == 0;
}

// Both creators build the same bytes (word 0, word 1, zero count, zero key, nothing else).
DIFF_TEST(TSSlotLoader_Create, 0x4db2e0)
{
    difftest::FreeRecorder frees;
    uint8_t *objs[2];
    objs[0] = reinterpret_cast<uint8_t *>(ctx.Original<void *(__cdecl *)()>(0x4db2e0)());
    objs[1] = reinterpret_cast<uint8_t *>(cTSSlotLoader::Create());
    if (!objs[0] || !objs[1]) return ctx.Fail("a creator returned null");
    for (unsigned off = 8; off < sizeof(cTSSlotLoader); ++off) // (+0x26..0x27 is padding the original creator leaves unwritten)
        if (off != 0x26 && off != 0x27)
        if (objs[0][off] != objs[1][off]) ctx.Fail("created byte +%02x: original %02x ours %02x", off, objs[0][off], objs[1][off]);
    uint32_t word0[2], word1[2];
    for (int s = 0; s < 2; ++s) {
        std::memcpy(&word0[s], objs[s], 4);
        std::memcpy(&word1[s], objs[s] + 4, 4);
    }
    if (word0[0] != vtpair::ToGame(word0[1]) || word1[0] != vtpair::ToGame(word1[1])) ctx.Fail("tables differ");
    ++ctx.cases;
    // The deleting destructors free the blocks.
    ctx.Original<uint32_t(__thiscall *)(void *)>(0x4dc560)(objs[0]);
    static_cast<cITSSlotLoader *>(reinterpret_cast<cTSSlotLoader *>(objs[1]))->Release();
}

// QueryInterface on both faces, AddRef and Release of both faces (above one decrements, below frees through the deleting
// destructor 0x4daee0 and answers 0), by the counts the objects start with.
DIFF_TEST(TSSlotLoader_Life, 0x4dc560)
{
    const uint32_t ids[] = {1, 0xe4fda3d4, 0xfba4da51, 0xfba4da52, 0xfba4da50, 0xfba4da4c, 0, 2, 0xffffffff};
    for (uint32_t id : ids) {
        for (unsigned face = 0; face < 2; ++face) {
            for (uint32_t refs : {0u, 1u, 2u, 5u}) {
                uint32_t summary[2][6];
                for (int side = 0; side < 2; ++side) {
                    auto *loader = side ? static_cast<cITSSlotLoader *>(cTSSlotLoader::Create())
                                        : ctx.Original<cITSSlotLoader *(__cdecl *)()>(0x4db2e0)();
                    uint8_t *base = reinterpret_cast<uint8_t *>(loader);
                    std::memcpy(base + 8, &refs, 4);
                    void *self = base + face * 4;
                    void *out = reinterpret_cast<void *>(uintptr_t(0x99887766));
                    cIGZPersistResource *persist = side ? static_cast<cTSSlotLoader *>(loader) : nullptr;
                    bool qi;
                    if (side) qi = face ? persist->QueryInterface(id, &out) : loader->QueryInterface(id, &out);
                    else qi = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(face ? 0x4dbf5c : 0x4dbf30)(self, id, &out);
                    summary[side][0] = qi;
                    summary[side][1] = uintptr_t(out) == 0x99887766 ? 0xdeadbeef : uint32_t(uintptr_t(out) - uintptr_t(base));
                    std::memcpy(&summary[side][2], base + 8, 4);
                    summary[side][3] = side ? (face ? persist->AddRef() : loader->AddRef())
                                            : ctx.Original<uint32_t(__thiscall *)(void *)>(face ? 0x1448e9 : 0x145260)(self);
                    uint32_t left;
                    std::memcpy(&left, base + 8, 4);
                    difftest::FreeRecorder frees;
                    uint32_t steps = 0, result;
                    do {
                        const unsigned relFace = (steps & 1) ? 1 - face : face;
                        void *rself = base + relFace * 4;
                        result = side ? (relFace ? persist->Release() : loader->Release())
                                      : ctx.Original<uint32_t(__thiscall *)(void *)>(relFace ? 0x4dc577 : 0x4dc560)(rself);
                    } while (result != 0 && ++steps < 16);
                    frees.Stop();
                    summary[side][4] = left * 100 + frees.Count() * 10 + steps;
                    summary[side][5] = result;
                }
                for (int k = 0; k < 6; ++k)
                    if (summary[0][k] != summary[1][k])
                        ctx.Fail("life id %08x face %u refs %u field %d: original %08x ours %08x", id, face, refs, k,
                                 summary[0][k], summary[1][k]);
                ++ctx.cases;
            }
        }
    }
}

// The persist face's key accessors, the descriptor accessors and the class id.
DIFF_TEST(TSSlotLoader_Accessors, 0x1ebbd0)
{
    std::mt19937 rng(0x51071);
    gRefVTable[1] = reinterpret_cast<void *>(&RefAdd);
    gRefVTable[2] = reinterpret_cast<void *>(&RefRelease);
    for (unsigned iter = 0; iter < 64; ++iter) {
        const uint32_t seed = rng();
        Guarded games = Seeded(seed, true);
        Guarded ours = Seeded(seed, false);
        auto *og = games.object;
        auto *ol = reinterpret_cast<cTSSlotLoader *>(ours.object);
        auto *oi = reinterpret_cast<cIGZPersistResource *>(ours.object + 4);
        auto *ocl = static_cast<cITSSlotLoader *>(ol);
        const uint32_t v = rng();
        const uint32_t w = rng();
        const uint32_t x = rng();

        // GetKey: the key comes back through the hidden pointer.
        uint32_t keyA[4]{1, 2, 3, 4}, keyB[4]{1, 2, 3, 4};
        ctx.Original<void *(__thiscall *)(void *, void *)>(0x1ebbd0)(og + 4, keyA);
        const cGZPersistResourceKey k = oi->GetKey();
        std::memcpy(keyB, &k, 16);
        if (std::memcmp(keyA, keyB, 16)) ctx.Fail("GetKey differs");
        const uint32_t types[] = {ctx.Original<uint32_t(__thiscall *)(void *)>(0x46390)(og + 4),
                                  ctx.Original<uint32_t(__thiscall *)(void *)>(0x145770)(og + 4),
                                  ctx.Original<uint32_t(__thiscall *)(void *)>(0x149cf0)(og + 4),
                                  ctx.Original<uint32_t(__thiscall *)(void *)>(0x147a30)(og + 4),
                                  ctx.Original<uint32_t(__thiscall *)(void *)>(0x4db4b0)(og)};
        const uint32_t mine[] = {oi->GetType(), oi->GetGroup(), oi->GetInstance(), oi->GetRefCount(), ocl->GetGZCLSID()};
        for (int i = 0; i < 5; ++i)
            if (types[i] != mine[i]) ctx.Fail("key accessor %d: original %08x ours %08x", i, types[i], mine[i]);
        // The setters.
        const bool a1 = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x1eefc0)(og + 4, v);
        const bool a2 = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x1eeb70)(og + 4, w);
        const bool a3 = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x1eec40)(og + 4, x);
        const bool b1 = oi->SetType(v), b2 = oi->SetGroup(w), b3 = oi->SetInstance(x);
        if (a1 != b1 || a2 != b2 || a3 != b3) ctx.Fail("setter results differ");
        {
            uint32_t afterA[4], afterB[4];
            ctx.Original<void *(__thiscall *)(void *, void *)>(0x1ebbd0)(og + 4, afterA);
            const cGZPersistResourceKey kb = oi->GetKey();
            std::memcpy(afterB, &kb, 16);
            if (std::memcmp(afterA, afterB, 16)) ctx.Fail("key after the three setters differs");
        }
        cGZPersistResourceKey nk{v, w, x, rng()};
        const bool s1 = ctx.Original<bool(__thiscall *)(void *, const void *)>(0x1eec50)(og + 4, &nk);
        const bool s2 = oi->SetKey(nk);
        if (s1 != s2) ctx.Fail("SetKey result differs");

        // The descriptors: the vector's address and cleared state; the persist-resource slot answers the +4 face.
        const uintptr_t d1 = uintptr_t(ctx.Original<void *(__thiscall *)(void *)>(0x23eec0)(og)) - uintptr_t(og);
        const uintptr_t d2 = uintptr_t(ocl->GetDescriptors()) - uintptr_t(ol);
        const uintptr_t p1 = uintptr_t(ctx.Original<void *(__thiscall *)(void *)>(0x1c04e0)(og)) - uintptr_t(og);
        const uintptr_t p2 = uintptr_t(ocl->GetPersistResource()) - uintptr_t(ol);
        if (d1 != d2 || p1 != p2) ctx.Fail("descriptor/persist accessors differ: %x %x / %x %x", unsigned(d1), unsigned(d2), unsigned(p1), unsigned(p2));

        // SetFileRef: the reference count of the package and the fields.
        gRef.refs = 5;
        const uint16_t instance = uint16_t(rng());
        ctx.Original<bool(__thiscall *)(void *, void *, uint16_t)>(0x4db880)(og, &gRef, instance);
        const int refsOrig = gRef.refs;
        gRef.refs = 5;
        ocl->SetFileRef(reinterpret_cast<cITSObjectFileRef *>(&gRef), instance);
        if (refsOrig != gRef.refs) ctx.Fail("SetFileRef reference count: original %d ours %d", refsOrig, gRef.refs);
        ocl->SetFileRef(nullptr, 0);
        ctx.Original<bool(__thiscall *)(void *, void *, uint16_t)>(0x4db880)(og, nullptr, 0);

        // ClearDescriptors on empty vectors leaves the same bytes.
        ctx.Original<void(__thiscall *)(void *)>(0x4dafe0)(og);
        ocl->ClearDescriptors();
        // Word 0 and 4 differ by table; the rest must match.
        if (std::memcmp(games.object + 8, ours.object + 8, sizeof(cTSSlotLoader) - 8) ||
            std::memcmp(games.before, ours.before, 16) || std::memcmp(games.after, ours.after, 16))
            ctx.Fail("loader bytes differ after the accessors");
        ++ctx.cases;
    }
}

// ---- Read and Write over fake streams and fake descriptors ----
// Everything the loader does to the stream and to the descriptors it holds is logged as words; both sides must log alike.
struct FakeDescriptor {
    void **vtable;
    int refs = 0;
    uint32_t id = 0;
};
void *gDescVTable[8];
std::vector<uint32_t> gLog;
FakeDescriptor gDescs[8];
unsigned gNextDesc;
uint32_t gInputs[16];
unsigned gInputIndex;
uint32_t gFailMask;
uint8_t gStreamError;

uint32_t __fastcall DescAdd(FakeDescriptor *d, void *) { return uint32_t(++d->refs); }
uint32_t __fastcall DescRelease(FakeDescriptor *d, void *) { return uint32_t(--d->refs); }
bool __fastcall DescWrite(FakeDescriptor *d, void *, void *) { gLog.insert(gLog.end(), {0x100, d->id}); return true; }
bool __fastcall DescRead(FakeDescriptor *d, void *, void *) { gLog.insert(gLog.end(), {0x101, d->id}); return true; }

uint8_t __fastcall GetU32(void *, void *, uint32_t *out)
{
    const unsigned i = gInputIndex++;
    const bool ok = !(gFailMask >> i & 1);
    gLog.insert(gLog.end(), {0x200, uint32_t(ok)});
    if (ok) *out = gInputs[i];
    return ok;
}
uint8_t __fastcall SetU32(void *, void *, uint32_t value) { gLog.insert(gLog.end(), {0x201, value}); return 1; }
uint8_t __fastcall StreamErr(void *, void *) { gLog.insert(gLog.end(), {0x202, gStreamError}); return gStreamError; }
void __fastcall SetMeta(void *, void *, const uint8_t *variant)
{
    uint32_t payload, count;
    uint16_t type;
    std::memcpy(&payload, variant + 4, 4);
    std::memcpy(&type, variant + 0xe, 2);
    std::memcpy(&count, variant + 0x10, 4);
    gLog.insert(gLog.end(), {0x203, payload, type, count});
}
struct FakeStream { void **vtable; };
void *gStreamVT[24];
FakeStream gStream{gStreamVT};

uint32_t GetClassObject(svcfx::Obj *, uint32_t *args)
{
    gLog.insert(gLog.end(), {0x300, args[0], args[1]});
    FakeDescriptor *d = &gDescs[gNextDesc++ % 8];
    d->id = gNextDesc;
    ++d->refs;
    void *outPtr = reinterpret_cast<void *>(uintptr_t(args[2]));
    void **out = static_cast<void **>(outPtr);
    *out = d;
    return 0;
}

void ResetFakes()
{
    gDescVTable[1] = reinterpret_cast<void *>(&DescAdd);
    gDescVTable[2] = reinterpret_cast<void *>(&DescRelease);
    gDescVTable[3] = reinterpret_cast<void *>(&DescWrite);
    gDescVTable[4] = reinterpret_cast<void *>(&DescRead);
    for (FakeDescriptor &d : gDescs) d = FakeDescriptor{gDescVTable};
    gNextDesc = 0;
    gStreamVT[9] = reinterpret_cast<void *>(&GetU32);
    gStreamVT[18] = reinterpret_cast<void *>(&StreamErr);
    gStreamVT[19] = reinterpret_cast<void *>(&SetMeta);
    gLog.clear();
    gInputIndex = 0;
}

DIFF_TEST(TSSlotLoader_Read, 0x4dc390)
{
    svcfx::Globals globals;
    svcfx::F(svcfx::gFrameworkIndex).Reset(0x1234);
    svcfx::F(svcfx::gFrameworkIndex).Set(3, "xxx", 0, &GetClassObject);
    std::mt19937 rng(0x5100);
    const uint32_t versions[] = {0, 1, 2, 0x46, 0x47, 0x48, 0x49, 0xffffffff, 0x80000000};
    const uint32_t counts[] = {0, 1, 3, 8};
    for (uint32_t version : versions)
        for (uint32_t count : counts)
            for (uint32_t err : {0u, 1u, 0xffu})
                for (uint32_t fail : {0u, 1u, 2u, 4u}) { // (a failed count read leaves the original looping over an unset count: not exercised) {
                    std::vector<uint32_t> logs[2];
                    uint32_t state[2][4];
                    bool results[2];
                    for (int side = 0; side < 2; ++side) {
                        ResetFakes();
                        gInputs[0] = rng() | 1, gInputs[1] = version, gInputs[2] = rng(), gInputs[3] = count;
                        gFailMask = fail, gStreamError = uint8_t(err);
                        auto *loader = side ? static_cast<cITSSlotLoader *>(cTSSlotLoader::Create())
                                            : ctx.Original<cITSSlotLoader *(__cdecl *)()>(0x4db2e0)();
                        auto read = [&] {
                            return side ? loader->Read(reinterpret_cast<ifaces::cIGZIStream *>(&gStream))
                                        : ctx.Original<bool(__thiscall *)(void *, void *)>(0x4dc390)(loader, &gStream);
                        };
                        read();
                        // A second read into the same loader replaces the descriptors the first one left.
                        gInputIndex = 0;
                        results[side] = read();
                        state[side][0] = 0;
                        const uint32_t *vec = reinterpret_cast<const uint32_t *>(reinterpret_cast<const uint8_t *>(loader) + 0x28);
                        state[side][1] = uint32_t((vec[1] - vec[0]) / 4);
                        state[side][2] = 0;
                        for (unsigned i = 0; i < state[side][1] && i < 8; ++i)
                            state[side][2] = state[side][2] * 31 + reinterpret_cast<FakeDescriptor *>(uintptr_t(reinterpret_cast<const uint32_t *>(uintptr_t(vec[0]))[i]))->id;
                        state[side][3] = 0;
                        for (const FakeDescriptor &d : gDescs) state[side][3] = state[side][3] * 7 + uint32_t(d.refs);
                        logs[side] = gLog;
                        loader->Release();
                    }
                    ++ctx.cases;
                    if (results[0] != results[1] || logs[0] != logs[1] || std::memcmp(state[0], state[1], sizeof(state[0])))
                        ctx.Fail("Read version %08x count %u err %u fail %u differs (result %d/%d, log %zu/%zu words)", version,
                                 count, err, fail, results[0], results[1], logs[0].size(), logs[1].size());
                }
}

DIFF_TEST(TSSlotLoader_Write, 0x4dcc10)
{
    std::mt19937 rng(0x5101);
    for (uint32_t count : {0u, 1u, 2u, 5u})
        for (uint32_t err : {0u, 1u, 0xffu}) {
            std::vector<uint32_t> logs[2];
            bool results[2];
            for (int side = 0; side < 2; ++side) {
                ResetFakes();
                gStreamVT[9] = reinterpret_cast<void *>(&SetU32);
                gStreamError = uint8_t(err);
                auto *loader = side ? static_cast<cITSSlotLoader *>(cTSSlotLoader::Create())
                                    : ctx.Original<cITSSlotLoader *(__cdecl *)()>(0x4db2e0)();
                // Fill the vector with fakes the way the loader would hold them: push through the original/our own
                // container (the vector's storage belongs to the side that grows it).
                static uint32_t held[8];
                for (uint32_t i = 0; i < count; ++i) gDescs[i].id = i + 1, held[i] = uint32_t(uintptr_t(&gDescs[i]));
                const uint32_t vec[3] = {uint32_t(uintptr_t(held)), uint32_t(uintptr_t(held + count)), uint32_t(uintptr_t(held + 8))};
                std::memcpy(reinterpret_cast<uint8_t *>(loader) + 0x28, vec, 12);
                results[side] = side ? loader->Write(reinterpret_cast<ifaces::cIGZOStream *>(&gStream))
                                     : ctx.Original<bool(__thiscall *)(void *, void *)>(0x4dcc10)(loader, &gStream);
                logs[side] = gLog;
                std::memset(reinterpret_cast<uint8_t *>(loader) + 0x28, 0, 12); // the array is the test's, not the heap's
                loader->Release();
            }
            ++ctx.cases;
            if (results[0] != results[1] || logs[0] != logs[1])
                ctx.Fail("Write count %u err %u differs (result %d/%d, log %zu/%zu words)", count, err, results[0], results[1],
                         logs[0].size(), logs[1].size());
        }
    (void)rng;
}
} // namespace
