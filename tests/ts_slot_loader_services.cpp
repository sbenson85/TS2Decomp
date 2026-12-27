// Tests for the cTSSlotLoader methods that reach services: BuildSlots (0x4db980), ReadFromFile (0x4dbdb0), WriteToFile
// (0x4dc580) and GetSlotName (0x4db580). The persist system (cell 0x10faf6c), the resource manager, the package, the string
// set and the framework's GetClassObject are fakes that log every call as words; both sides must log alike and leave the same
// slots (byte for byte, tables and padding aside), descriptors and lists.
#include "difftest.h"
#include "game_allocator.h"
#include "ts_services_fixture.h"
#include "ts/cTSSlot.h"
#include "ts/cTSSlotDescriptor.h"
#include "ts/cTSSlotLoader.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {
struct Fake {
    void **vt;
    int refs;
};
std::vector<uint32_t> gLog;
uint32_t gReadResult, gWriteResult, gGroup, gStringCount, gStringResult;
int32_t gSegment;
const char *gLastText;

void *gPersistVT[80], *gMgrVT[16], *gRefVT[16], *gStrSetVT[40], *gOutVT[8], *gSlotVT[24];
Fake gPersist{gPersistVT}, gMgr{gMgrVT}, gRef{gRefVT}, gStrSet{gStrSetVT}, gOut{gOutVT}, gSlot{gSlotVT};

uint32_t __fastcall Add(Fake *f, void *) { return uint32_t(++f->refs); }
uint32_t __fastcall Rel(Fake *f, void *) { return uint32_t(--f->refs); }
void *__fastcall GetMgr(Fake *, void *) { return &gMgr; }
uint32_t __fastcall ReadSeg(Fake *, void *, void *, void *, uint32_t instance, uint32_t metadata)
{
    gLog.insert(gLog.end(), {0x1, instance, metadata});
    return gReadResult;
}
uint32_t __fastcall WriteRef(Fake *, void *, void *, void *, uint32_t instance)
{
    gLog.insert(gLog.end(), {0x2, instance});
    return gWriteResult;
}
uint8_t __fastcall Forget(Fake *, void *, const uint32_t *key)
{
    gLog.insert(gLog.end(), {0x3, key[0], key[1], key[2], key[3]});
    return 1;
}
uint32_t __fastcall RefGroup(Fake *, void *) { return gGroup; }
uint32_t __fastcall SetLoad(Fake *, void *, void *, uint32_t instance)
{
    gLog.insert(gLog.end(), {0x4, instance});
    return 1;
}
uint32_t __fastcall SetCount(Fake *, void *, int32_t language)
{
    gLog.insert(gLog.end(), {0x5, uint32_t(language)});
    return gStringCount;
}
uint8_t __fastcall SetGet(Fake *, void *, void *, uint32_t index, int32_t language)
{
    gLog.insert(gLog.end(), {0x6, index, uint32_t(language)});
    return uint8_t(gStringResult);
}
void __fastcall OutFrom(Fake *, void *, const char *text)
{
    gLog.insert(gLog.end(), {0x7, uint32_t(text[0])});
}
int32_t __fastcall SlotSegment(Fake *, void *) { return gSegment; }
uint32_t gClassObjects;
uint32_t GetClassObject(svcfx::Obj *, uint32_t *args)
{
    gLog.insert(gLog.end(), {0x8, args[0], args[1]});
    ++gClassObjects;
    gStrSet.refs = 1;
    void *outPtr = reinterpret_cast<void *>(uintptr_t(args[2]));
    void **out = static_cast<void **>(outPtr);
    *out = &gStrSet;
    return 0;
}

void SetUp()
{
    gPersistVT[1] = gMgrVT[1] = gRefVT[1] = gStrSetVT[1] = reinterpret_cast<void *>(&Add);
    gPersistVT[2] = gMgrVT[2] = gRefVT[2] = gStrSetVT[2] = reinterpret_cast<void *>(&Rel);
    gPersistVT[3] = reinterpret_cast<void *>(&GetMgr);
    gPersistVT[72] = reinterpret_cast<void *>(&WriteRef);
    gPersistVT[73] = reinterpret_cast<void *>(&ReadSeg);
    gMgrVT[10] = reinterpret_cast<void *>(&Forget);
    gRefVT[11] = reinterpret_cast<void *>(&RefGroup);
    gStrSetVT[5] = reinterpret_cast<void *>(&SetCount);
    gStrSetVT[7] = reinterpret_cast<void *>(&SetGet);
    gStrSetVT[20] = reinterpret_cast<void *>(&SetLoad);
    gOutVT[4] = reinterpret_cast<void *>(&OutFrom);
    gSlotVT[7] = reinterpret_cast<void *>(&SlotSegment);
    gRef.refs = 10;
    gStrSet.refs = 10;
    gLog.clear();
    gClassObjects = 0;
}

struct Plug {
    svcfx::Globals globals;
    Plug()
    {
        svcfx::F(svcfx::gFrameworkIndex).Reset(0x1234);
        svcfx::F(svcfx::gFrameworkIndex).Set(3, "xxx", 0, &GetClassObject);
        globals.Set(svcfx::kPersistCell, &gPersist);
    }
};

cITSSlotLoader *NewLoader(difftest::Context &ctx, int side)
{
    return side ? static_cast<cITSSlotLoader *>(cTSSlotLoader::Create()) : ctx.Original<cITSSlotLoader *(__cdecl *)()>(0x4db2e0)();
}

uint8_t *Bytes(cITSSlotLoader *l) { return reinterpret_cast<uint8_t *>(l); }
void SetWords(cITSSlotLoader *l, unsigned off, const uint32_t *w, unsigned n) { std::memcpy(Bytes(l) + off, w, n * 4); }

DIFF_TEST(TSSlotLoader_ReadWriteFile, 0x4dbdb0)
{
    Plug plug;
    for (uint32_t readResult : {0u, 1u, 0xffu})
        for (uint32_t writeResult : {0u, 1u, 0x80000000u})
            for (uint32_t instance : {0u, 1u, 0x7fffu, 0x8000u, 0xffffu, 0x12345678u, 0xffffffffu}) {
                std::vector<uint32_t> logs[2];
                uint32_t results[2][3];
                for (int side = 0; side < 2; ++side) {
                    SetUp();
                    gReadResult = readResult, gWriteResult = writeResult, gGroup = 0x5a5a0000 + instance;
                    cITSSlotLoader *loader = NewLoader(ctx, side);
                    loader->SetFileRef(reinterpret_cast<cITSObjectFileRef *>(&gRef), 0);
                    results[side][0] = loader->ReadFromFile(instance);
                    // A source other than the held list: WriteToFile copies it (one descriptor, held by the test's array).
                    static uint32_t held[1];
                    held[0] = 0;
                    uint32_t src[3] = {uint32_t(uintptr_t(held)), uint32_t(uintptr_t(held)), uint32_t(uintptr_t(held))};
                    results[side][1] = loader->WriteToFile(instance, reinterpret_cast<const cITSSlotLoader::DescriptorList *>(src));
                    results[side][2] = loader->WriteToFile(instance, loader->GetDescriptors()); // the loader's own list: no copy
                    results[side][2] = results[side][2] * 8 + uint32_t(gRef.refs);
                    logs[side] = gLog;
                    loader->Release();
                    logs[side].push_back(uint32_t(gRef.refs));
                }
                ++ctx.cases;
                if (logs[0] != logs[1] || std::memcmp(results[0], results[1], sizeof(results[0])))
                    ctx.Fail("read %u write %08x instance %08x differs (results %u/%u %u/%u %u/%u, log %zu/%zu words)", readResult,
                             writeResult, instance, results[0][0], results[1][0], results[0][1], results[1][1], results[0][2],
                             results[1][2], logs[0].size(), logs[1].size());
            }
}

DIFF_TEST(TSSlotLoader_GetSlotName, 0x4db580)
{
    Plug plug;
    for (uint32_t instance : {0u, 7u, 0xffffu})
        for (uint32_t count : {0u, 3u})
            for (uint32_t got : {0u, 1u})
                for (int32_t segment : {-1, 0, 1, 3, 4, 0x7fffffff, int32_t(0x80000000)}) {
                    std::vector<uint32_t> logs[2];
                    for (int side = 0; side < 2; ++side) {
                        SetUp();
                        gStringCount = count, gStringResult = got, gSegment = segment;
                        cITSSlotLoader *loader = NewLoader(ctx, side);
                        loader->SetFileRef(reinterpret_cast<cITSObjectFileRef *>(&gRef), uint16_t(instance));
                        for (int call = 0; call < 2; ++call) // the second call finds the string set cached
                            loader->GetSlotName(reinterpret_cast<cITSSlot *>(&gSlot), reinterpret_cast<cIGZString *>(&gOut));
                        loader->SetFileRef(nullptr, 0); // drops the string set
                        logs[side] = gLog;
                        logs[side].push_back(uint32_t(gRef.refs));
                        logs[side].push_back(uint32_t(gStrSet.refs));
                        loader->Release();
                    }
                    ++ctx.cases;
                    if (logs[0] != logs[1])
                        ctx.Fail("instance %u count %u got %u segment %d differs (log %zu/%zu words)", instance, count, got,
                                 segment, logs[0].size(), logs[1].size());
                }
}

// The image's atexit (a function-local static inside the original registers one): its CRT is not initialised in the harness,
// so it is patched to do nothing while the original runs.
int __cdecl NoAtexit(void (*)()) { return 0; }
struct AtexitStub {
    uint8_t *site;
    uint8_t saved[5];
    explicit AtexitStub(difftest::Context &ctx) : site(ctx.image.At<uint8_t>(0x824cbe))
    {
        std::memcpy(saved, site, 5);
        DWORD old;
        VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old);
        const int32_t rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&NoAtexit) - (reinterpret_cast<uintptr_t>(site) + 5));
        site[0] = 0xE9;
        std::memcpy(site + 1, &rel, 4);
    }
    ~AtexitStub() { std::memcpy(site, saved, 5); }
};

// The allocator service the list growth reaches through a function-local static (cache 0x10c95d4, guard 0x10c95d8): the
// first call builds it, so both cells are put back after the test.
struct ServiceStaticGuard {
    uint32_t *cells[2];
    uint32_t saved[2];
    explicit ServiceStaticGuard(difftest::Context &ctx)
        : cells{ctx.image.At<uint32_t>(0x10c95d4), ctx.image.At<uint32_t>(0x10c95d8)}, saved{*cells[0], *cells[1]}
    {
    }
    ~ServiceStaticGuard()
    {
        *cells[0] = saved[0];
        *cells[1] = saved[1];
    }
};

// What a slot kind leaves after BuildSlots: its bytes but the tables (words 0 and 8) and the padding.
template <class Slot, size_t Size, class List>
void Digest(std::vector<uint32_t> &log, const List &list, unsigned padLo, unsigned padHi)
{
    const unsigned count = static_cast<unsigned>(list.size());
    log.push_back(0x9000 + count);
    for (unsigned i = 0; i < count && i < 16; ++i) {
        auto *face = reinterpret_cast<const uint8_t *>(list[i].Get());
        const uint8_t *base = face - 0x20;
        for (unsigned off = 4; off < Size; ++off)
            if (!(off >= 0x20 && off < 0x24) && !(off >= padLo && off < padHi)) log.push_back(base[off]);
    }
}

DIFF_TEST(TSSlotLoader_BuildSlots, 0x4db980)
{
    Plug plug;
    difftest_alloc::GameAllocatorFixture allocator; // the lists grow and free through the game's allocator
    ServiceStaticGuard serviceStatics(ctx);
    AtexitStub atexitStub(ctx);
    std::mt19937 rng(0x5102);
    const uint16_t types[] = {0, 1, 2, 3, 4, 5, 0x100, 0xffff};
    const int32_t segments[] = {-1, 0, 1, 5, -2, 0x7fffffff};
    for (uint32_t iter = 0; iter < 400; ++iter) {
        const uint32_t group = (iter % 2) ? 0x77 : 0;
        const uint32_t readResult = (iter % 7 == 3) ? 1 : 0;
        const unsigned nDesc = iter % 6;
        const unsigned nullMask = (iter / 6) % 8;
        const uint32_t seed = rng();
        std::vector<uint32_t> logs[2];
        bool results[2];
        for (int side = 0; side < 2; ++side) {
            SetUp();
            gReadResult = readResult;
            cITSSlotLoader *loader = NewLoader(ctx, side);
            std::memcpy(Bytes(loader) + 0x10, &group, 4);
            // The descriptors (ours on both sides, random but for the tables, the count, the type and the segment id).
            std::mt19937 r(seed);
            static uint32_t held[8];
            std::vector<cTSSlotDescriptor *> descs;
            for (unsigned d = 0; d < nDesc; ++d) {
                auto *desc = static_cast<cTSSlotDescriptor *>(cTSSlotDescriptor::Create());
                uint8_t *b = reinterpret_cast<uint8_t *>(desc);
                for (unsigned k = 8; k < sizeof(cTSSlotDescriptor); ++k) b[k] = uint8_t(r());
                const uint32_t refs = 1000;
                std::memcpy(b + 4, &refs, 4);
                desc->SetType(types[r() % 8]);
                desc->SetSegmentId(segments[r() % 6]);
                held[d] = uint32_t(uintptr_t(desc));
                descs.push_back(desc);
            }
            const uint32_t vec[3] = {uint32_t(uintptr_t(held)), uint32_t(uintptr_t(held + nDesc)), uint32_t(uintptr_t(held + 8))};
            SetWords(loader, 0x28, vec, 3);
            loader->SetFileRef(reinterpret_cast<cITSObjectFileRef *>(&gRef), 0);
            // Real GZServiceAllocator-backed lists: destructing them frees through GeneralAllocator on both sides,
            // catching any CRT vs GeneralAllocator heap mismatch immediately.
            cITSSlotLoader::ObjectSlotList objectList;
            cITSSlotLoader::RoutingSlotList routingList;
            cITSSlotLoader::TargetSlotList targetList;
            auto *objects = (nullMask & 1) ? nullptr : &objectList;
            auto *routing = (nullMask & 2) ? nullptr : &routingList;
            auto *targets = (nullMask & 4) ? nullptr : &targetList;
            results[side] = loader->BuildSlots(iter, objects, routing, targets);
            logs[side] = gLog;
            uint32_t after[3];
            std::memcpy(after, Bytes(loader) + 0x28, 12);
            logs[side].push_back((after[1] - after[0]) / 4);
            for (cTSSlotDescriptor *desc : descs) {
                const uint8_t *b = reinterpret_cast<const uint8_t *>(desc);
                for (unsigned k = 4; k < sizeof(cTSSlotDescriptor); ++k) logs[side].push_back(b[k]);
            }
            Digest<cTSObjectSlot, 0x30>(logs[side], objectList, 0x26, 0x28);
            Digest<cTSRoutingSlot, 0x50>(logs[side], routingList, 0, 0);
            Digest<cTSTargetSlot, 0x24>(logs[side], targetList, 0, 0);
            std::memset(Bytes(loader) + 0x28, 0, 12); // the held array is the test's
            loader->Release();
            for (cTSSlotDescriptor *desc : descs) (void)desc; // (the descriptors outlive the case: leaked, a few hundred bytes)
        }
        ++ctx.cases;
        if (results[0] != results[1] || logs[0] != logs[1])
            ctx.Fail("BuildSlots iteration %u (group %x, %u descriptors, null mask %u) differs (result %d/%d, log %zu/%zu words)",
                     iter, group, nDesc, nullMask, results[0], results[1], logs[0].size(), logs[1].size());
    }
}
} // namespace
