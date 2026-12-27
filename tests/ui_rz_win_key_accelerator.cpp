// Differential tests for cRZWinKeyAccelerator (standalone shape, 0x18 bytes, /O1, vtable 0xe5acf0).
// Covers COM factory 0x92f7ac, constructor 0x96ef85, destructor 0x96efa6, deleting destructor 0x96efb6,
// DeleteSelf 0x96efd5, and all 16 vtable slots through our compiler vtable vs the game's original vtable.
#include "difftest.h"
#include "game/game.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "gz/cGZMessageServer.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZWin.h"
#include "shape.h"
#include "ui/cRZWinKeyAccelerator.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

namespace {

constexpr uint32_t kRvaCreate = 0x92f7acu;
constexpr uint32_t kRvaCtor = 0x96ef85u;
constexpr uint32_t kRvaDtor = 0x96efa6u;
constexpr uint32_t kRvaDeletingDtor = 0x96efb6u;
constexpr uint32_t kRvaDeleteSelf = 0x96efd5u;
constexpr uint32_t kRvaQueryInterface = 0x96f11bu;
constexpr uint32_t kRvaAddRef = 0x148fb0u;
constexpr uint32_t kRvaRelease = 0x96f1b6u;
constexpr uint32_t kRvaInit = 0x96f04fu;
constexpr uint32_t kRvaShutdown = 0x96f1cbu;
constexpr uint32_t kRvaAddKey = 0x96f153u;
constexpr uint32_t kRvaAddKeyMessageId = 0x96f18fu;
constexpr uint32_t kRvaRemoveKey = 0x96f2fbu;
constexpr uint32_t kRvaIsKeyAccelerated = 0x96f084u;
constexpr uint32_t kRvaTranslateKeyToMessage = 0x96f28eu;
constexpr uint32_t kRvaTranslateKeyToMessageId = 0x96f252u;
constexpr uint32_t kRvaTranslateMessageToMessage = 0x96f222u;
constexpr uint32_t kRvaTranslateMessageToMessageId = 0x96f1ecu;
constexpr uint32_t kRvaGetKeysForMessage = 0x96efe8u;
constexpr uint32_t kRvaProcessKeyMessage = 0x96f0d7u;

constexpr uint32_t kFrameworkGlobal = 0x10c9378u;
constexpr unsigned kSlotCount = 16u;

template <class Fn> Fn ReadVTableSlot(const void *obj, unsigned slot)
{
    void *const *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    Fn fn = nullptr;
    std::memcpy(&fn, &vt[slot], sizeof(fn));
    return fn;
}

uint32_t ReadDword(const void *p, size_t offset)
{
    uint32_t w = 0;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + offset, sizeof(w));
    return w;
}

void WriteDword(void *p, size_t offset, uint32_t w)
{
    std::memcpy(static_cast<uint8_t *>(p) + offset, &w, sizeof(w));
}

// RAII scope guard for the mapped image's g_Framework pointer (0x10c9378).
struct ScopedFrameworkGlobal {
    void **slot;
    void *saved;
    ScopedFrameworkGlobal(const difftest::Context &ctx, void *replacement)
        : slot(ctx.image.At<void *>(kFrameworkGlobal)), saved(*slot)
    {
        *slot = replacement;
    }
    ~ScopedFrameworkGlobal() { *slot = saved; }
    ScopedFrameworkGlobal(const ScopedFrameworkGlobal &) = delete;
    ScopedFrameworkGlobal &operator=(const ScopedFrameworkGlobal &) = delete;
};

struct FakeMessageServer : cIGZMessageServer {
    uint32_t addRefs = 0;
    uint32_t releases = 0;
    std::vector<cGZMessage> sent;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++addRefs; }
    uint32_t Release() override { return ++releases; }
    bool MessageSend(cGZMessage *message) override
    {
        if (message) sent.push_back(*message);
        return true;
    }
    bool MessagePost(cGZMessage *, bool) override { return false; }
    bool AddNotification(cIGZMessageTarget *, uint32_t) override { return false; }
    bool RemoveNotification(cIGZMessageTarget *, uint32_t) override { return false; }
    int32_t GeneralMessagePostToTarget(cGZMessage *, cIGZMessageTarget *) override { return 0; }
    int32_t CancelGeneralMessagePostsToTarget(cIGZMessageTarget *) override { return 0; }
    bool OnTick(uint32_t) override { return false; }
    uint32_t GetMessageQueueSize() override { return 0; }
    void SetAlwaysClearQueueOnTick(bool) override {}
};

// Minimal fake framework implementing slot 5 (GetSystemService) for AcquireMessageServer (0x762db4).
struct FakeFramework {
    void *const *vtable;
    cIGZMessageServer *serverToReturn = nullptr;
    bool succeed = true;
    uint32_t calls = 0;
    uint32_t lastServiceId = 0;
    uint32_t lastIid = 0;

    static bool __fastcall GetSystemService(FakeFramework *self, void *, uint32_t serviceId, uint32_t iid,
                                            void **out)
    {
        ++self->calls;
        self->lastServiceId = serviceId;
        self->lastIid = iid;
        if (!self->succeed || !self->serverToReturn) {
            *out = nullptr;
            return false;
        }
        *out = self->serverToReturn;
        self->serverToReturn->AddRef();
        return true;
    }

    static void *const *VTable()
    {
        static void *vt[16] = {};
        if (!vt[5]) {
            void *fn = nullptr;
            auto ptr = &FakeFramework::GetSystemService;
            std::memcpy(&fn, &ptr, sizeof(fn));
            vt[5] = fn;
        }
        return vt;
    }

    FakeFramework() : vtable(VTable()) {}
};

// Snapshot of a cRZWinKeyAccelerator object's observable state (excluding raw tree pointers).
struct AccelSnapshot {
    uint32_t refCount = 0;
    uint8_t initialized = 0;
    uintptr_t server = 0;
    std::vector<std::pair<uint32_t, cGZMessage>> entries;

    bool operator==(const AccelSnapshot &o) const
    {
        if (refCount != o.refCount || initialized != o.initialized || server != o.server) return false;
        if (entries.size() != o.entries.size()) return false;
        for (size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].first != o.entries[i].first) return false;
            if (std::memcmp(&entries[i].second, &o.entries[i].second, sizeof(cGZMessage)) != 0) return false;
        }
        return true;
    }
};

AccelSnapshot Snapshot(const cRZWinKeyAccelerator *obj)
{
    AccelSnapshot s;
    s.refCount = obj->mRefCount;
    s.initialized = obj->mInitialized ? 1 : 0;
    s.server = reinterpret_cast<uintptr_t>(obj->mMessageServer);
    for (const auto &kv : obj->mAccelerators) {
        s.entries.push_back(kv);
    }
    return s;
}

cGZMessage MakeMsg(uint32_t id, uint32_t d1, uint32_t d2, uint32_t d3)
{
    cGZMessage m{};
    m.mId = id;
    m.mData1 = d1;
    m.mNumber = d2;
    m.mData3 = d3;
    return m;
}

template <class Fn> Fn ImageFn(const difftest::Context &ctx, uint32_t rva)
{
    void *addr = ctx.image.At(rva);
    Fn fn = nullptr;
    std::memcpy(&fn, &addr, sizeof(fn));
    return fn;
}

// Helper to construct an original-side cRZWinKeyAccelerator in raw storage or on heap.
cRZWinKeyAccelerator *OrigCtor(const difftest::Context &ctx, void *mem)
{
    auto fn = ImageFn<cRZWinKeyAccelerator *(__thiscall *)(void *)>(ctx, kRvaCtor);
    return fn(mem);
}

void OrigDtor(const difftest::Context &ctx, void *mem)
{
    auto fn = ImageFn<void(__thiscall *)(void *)>(ctx, kRvaDtor);
    fn(mem);
}

cRZWinKeyAccelerator *OrigCreate(const difftest::Context &ctx)
{
    auto fn = ImageFn<cRZWinKeyAccelerator *(__cdecl *)()>(ctx, kRvaCreate);
    return fn();
}

} // namespace

DIFF_TEST(RZWinKeyAccelerator_CreateCtorDtorLifecycle, 0x92f7ac)
{
    // Reference all covered RVAs for status tracking: 0x92f7ac 0x96ef85 0x96efa6 0x96efb6 0x96efd5 0x96f1b6
    {
        // Warm allocator
        auto *w = new cRZWinKeyAccelerator();
        delete w;
    }

    // 1. Placement ctor + dtor on random-filled storage
    for (uint32_t seed = 0; seed < 8; ++seed) {
        alignas(8) uint8_t bufA[sizeof(cRZWinKeyAccelerator)];
        alignas(8) uint8_t bufB[sizeof(cRZWinKeyAccelerator)];
        for (size_t i = 0; i < sizeof(bufA); ++i) {
            uint8_t b = static_cast<uint8_t>((seed * 37u + i * 13u) ^ 0xa5u);
            bufA[i] = b;
            bufB[i] = b;
        }
        cRZWinKeyAccelerator *a = OrigCtor(ctx, bufA);
        cRZWinKeyAccelerator *b = ::new (bufB) cRZWinKeyAccelerator();
        if (static_cast<void *>(a) != bufA || static_cast<void *>(b) != bufB) {
            return ctx.Fail("ctor return pointer mismatch");
        }
        if (!(Snapshot(a) == Snapshot(b))) return ctx.Fail("ctor initial state mismatch");
        if (ReadDword(a, 0) != shape::P(shape::GameVTable(cRZWinKeyAccelerator::kOriginalVTable)) ||
            ReadDword(b, 0) != shape::P(cRZWinKeyAccelerator::OwnVTable())) {
            return ctx.Fail("ctor vtable mismatch");
        }
        // Add entries then destroy via deleting dtor (flags=0) and plain dtor
        cGZMessage m = MakeMsg(0x100 + seed, 1, 2, 3);
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, const cGZMessage &)>(a, 5)(a, 0x41 + seed, m);
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, const cGZMessage &)>(b, 5)(b, 0x41 + seed, m);
        if (seed & 1) {
            auto delA = ReadVTableSlot<void *(__thiscall *)(void *, uint32_t)>(a, 15);
            auto delB = ReadVTableSlot<void *(__thiscall *)(void *, uint32_t)>(b, 15);
            if (delA(a, 0) != a || delB(b, 0) != b) return ctx.Fail("deleting dtor(0) return mismatch");
        } else {
            OrigDtor(ctx, a);
            b->~cRZWinKeyAccelerator();
        }
    }

    // 2. Create (0x92f7ac) -> AddRef -> Release (0x96f1b6) -> DeleteSelf (0x96efd5) -> deleting dtor(1) (0x96efb6)
    FakeMessageServer srvA, srvB;
    FakeFramework fwA, fwB;
    fwA.serverToReturn = &srvA;
    fwB.serverToReturn = &srvB;

    auto runCreateRelease = [&](bool useOurs, FakeFramework &fw, int64_t &leakedBlocks) -> uint32_t {
        ScopedFrameworkGlobal guard(ctx, &fw);
        difftest::AllocationCounter ac;
        cRZWinKeyAccelerator *obj = useOurs ? cRZWinKeyAccelerator::Create() : OrigCreate(ctx);
        auto addRef = ReadVTableSlot<uint32_t(__thiscall *)(void *)>(obj, 1);
        auto release = ReadVTableSlot<uint32_t(__thiscall *)(void *)>(obj, 2);
        auto init = ReadVTableSlot<bool(__thiscall *)(void *)>(obj, 3);
        auto addKey = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t)>(obj, 6);

        uint32_t r1 = addRef(obj);
        uint32_t r2 = addRef(obj);
        init(obj);
        addKey(obj, 0x41, 0x1234);
        uint32_t r3 = release(obj);
        uint32_t r4 = release(obj);
        leakedBlocks = ac.Blocks();
        return (r1 << 24) | (r2 << 16) | (r3 << 8) | r4;
    };

    int64_t leakedA = 0, leakedB = 0;
    uint32_t seqA = runCreateRelease(false, fwA, leakedA);
    uint32_t seqB = runCreateRelease(true, fwB, leakedB);
    if (seqA != seqB || seqB != 0x01020100u) return ctx.Fail("Create/AddRef/Release sequence mismatch");
    if (srvA.addRefs != srvB.addRefs || srvA.releases != srvB.releases || srvB.addRefs != 2 || srvB.releases != 2) {
        return ctx.Fail("DeleteSelf Shutdown/server refcount mismatch");
    }
    if (leakedA != 0 || leakedB != 0) return ctx.Fail("allocation leak in Create/Release");

    // 3. Release when mRefCount == 0 (jbe 1 triggers DeleteSelf)
    {
        cRZWinKeyAccelerator *a = OrigCreate(ctx);
        cRZWinKeyAccelerator *b = cRZWinKeyAccelerator::Create();
        uint32_t ra = ReadVTableSlot<uint32_t(__thiscall *)(void *)>(a, 2)(a);
        uint32_t rb = ReadVTableSlot<uint32_t(__thiscall *)(void *)>(b, 2)(b);
        if (ra != rb || rb != 0) return ctx.Fail("Release from 0 mismatch");
    }

    return;
}

DIFF_TEST(RZWinKeyAccelerator_QueryInterfaceInitShutdown, 0x96f11b)
{
    // Covers 0x96f11b 0x148fb0 0x96f04f 0x96f1cb
    alignas(8) uint8_t bufA[sizeof(cRZWinKeyAccelerator)] = {};
    alignas(8) uint8_t bufB[sizeof(cRZWinKeyAccelerator)] = {};
    cRZWinKeyAccelerator *a = OrigCtor(ctx, bufA);
    cRZWinKeyAccelerator *b = ::new (bufB) cRZWinKeyAccelerator();

    auto qiA = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, void **)>(a, 0);
    auto qiB = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, void **)>(b, 0);

    const uint32_t iids[] = {cIGZWinKeyAccelerator::kIid, 1u, 0u, 0x42e3ea4bu, 0xffffffffu};
    for (uint32_t iid : iids) {
        void *outA = reinterpret_cast<void *>(static_cast<uintptr_t>(0xdeadbeefu));
        void *outB = reinterpret_cast<void *>(static_cast<uintptr_t>(0xdeadbeefu));
        bool ra = qiA(a, iid, &outA);
        bool rb = qiB(b, iid, &outB);
        if (ra != rb) return ctx.Fail("QI return mismatch");
        if (ra && (outA != a || outB != b)) return ctx.Fail("QI out pointer mismatch");
        if (!ra && (outA != outB)) return ctx.Fail("QI failed out mutated");
        if (a->mRefCount != b->mRefCount) return ctx.Fail("QI refcount mismatch");
    }

    // Init & Shutdown across: null framework, failing GetSystemService, valid server, double Init, double Shutdown
    auto initA = ReadVTableSlot<bool(__thiscall *)(void *)>(a, 3);
    auto initB = ReadVTableSlot<bool(__thiscall *)(void *)>(b, 3);
    auto shutA = ReadVTableSlot<bool(__thiscall *)(void *)>(a, 4);
    auto shutB = ReadVTableSlot<bool(__thiscall *)(void *)>(b, 4);

    // Shutdown before Init (no-op)
    if (shutA(a) != shutB(b) || !(Snapshot(a) == Snapshot(b))) return ctx.Fail("Shutdown before Init mismatch");

    // Init with null framework
    {
        ScopedFrameworkGlobal guard(ctx, nullptr);
        if (initA(a) != initB(b) || !(Snapshot(a) == Snapshot(b))) return ctx.Fail("Init(null fw) mismatch");
        if (!b->mInitialized || b->mMessageServer != nullptr) return ctx.Fail("Init(null fw) state");
        // Second Init is a no-op
        if (initA(a) != initB(b) || !(Snapshot(a) == Snapshot(b))) return ctx.Fail("double Init mismatch");
        if (shutA(a) != shutB(b) || !(Snapshot(a) == Snapshot(b))) return ctx.Fail("Shutdown(null server) mismatch");
    }

    // Init with failing GetSystemService
    {
        FakeFramework failA, failB;
        failA.succeed = false;
        failB.succeed = false;
        {
            ScopedFrameworkGlobal guardA(ctx, &failA);
            if (!initA(a)) return ctx.Fail("orig Init(fail fw) returned false");
        }
        {
            ScopedFrameworkGlobal guardB(ctx, &failB);
            if (!initB(b)) return ctx.Fail("ours Init(fail fw) returned false");
        }
        if (failA.calls != failB.calls || failB.calls != 1) return ctx.Fail("Init(fail fw) call count mismatch");
        if (!(Snapshot(a) == Snapshot(b)) || !b->mInitialized || b->mMessageServer != nullptr) {
            return ctx.Fail("Init(fail fw) state mismatch");
        }
        if (shutA(a) != shutB(b) || !(Snapshot(a) == Snapshot(b))) return ctx.Fail("Shutdown(fail fw) mismatch");
    }

    // Init with fake framework returning fake message server
    FakeMessageServer srvA, srvB;
    FakeFramework fwA, fwB;
    fwA.serverToReturn = &srvA;
    fwB.serverToReturn = &srvB;
    {
        {
            ScopedFrameworkGlobal guardA(ctx, &fwA);
            bool ra = initA(a);
            if (!ra) return ctx.Fail("orig Init(fw) returned false");
            initA(a); // second Init must not re-acquire
        }
        {
            ScopedFrameworkGlobal guardB(ctx, &fwB);
            bool rb = initB(b);
            if (!rb) return ctx.Fail("ours Init(fw) returned false");
            initB(b); // second Init must not re-acquire
        }
        if (fwA.calls != fwB.calls || fwB.calls != 1) return ctx.Fail("GetSystemService call count mismatch");
        if (srvA.addRefs != srvB.addRefs || srvA.releases != srvB.releases || srvB.addRefs != 2 || srvB.releases != 1) {
            return ctx.Fail("Init server refcount mismatch");
        }
        if (a->mInitialized != b->mInitialized || !b->mInitialized) return ctx.Fail("Init mInitialized mismatch");
        if (a->mMessageServer != &srvA || b->mMessageServer != &srvB) return ctx.Fail("Init mMessageServer mismatch");

        if (shutA(a) != shutB(b)) return ctx.Fail("Shutdown return mismatch");
        if (srvA.releases != srvB.releases || srvB.releases != 2) return ctx.Fail("Shutdown server release mismatch");
        if (a->mMessageServer != nullptr || b->mMessageServer != nullptr || b->mInitialized) {
            return ctx.Fail("Shutdown state mismatch");
        }
        // Double shutdown
        if (shutA(a) != shutB(b) || srvA.releases != srvB.releases) return ctx.Fail("double Shutdown mismatch");
    }

    OrigDtor(ctx, a);
    b->~cRZWinKeyAccelerator();
    return;
}

DIFF_TEST(RZWinKeyAccelerator_MapOpsAndTranslate, 0x96f153)
{
    // Covers 0x96f153 0x96f18f 0x96f2fb 0x96f084 0x96f28e 0x96f252 0x96f222 0x96f1ec 0x96efe8 0x96f0d7
    alignas(8) uint8_t bufA[sizeof(cRZWinKeyAccelerator)] = {};
    alignas(8) uint8_t bufB[sizeof(cRZWinKeyAccelerator)] = {};
    cRZWinKeyAccelerator *a = OrigCtor(ctx, bufA);
    cRZWinKeyAccelerator *b = ::new (bufB) cRZWinKeyAccelerator();

    auto addKeyA = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, const cGZMessage &)>(a, 5);
    auto addKeyB = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, const cGZMessage &)>(b, 5);
    auto addIdA = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t)>(a, 6);
    auto addIdB = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t)>(b, 6);
    auto remA = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(a, 7);
    auto remB = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(b, 7);
    auto isAccA = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(a, 8);
    auto isAccB = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(b, 8);
    auto trKeyMsgA = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, cGZMessage *)>(a, 9);
    auto trKeyMsgB = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, cGZMessage *)>(b, 9);
    auto trKeyIdA = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t *)>(a, 10);
    auto trKeyIdB = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t *)>(b, 10);
    auto trMsgMsgA = ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &, cGZMessage *)>(a, 11);
    auto trMsgMsgB = ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &, cGZMessage *)>(b, 11);
    auto trMsgIdA = ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &, uint32_t *)>(a, 12);
    auto trMsgIdB = ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &, uint32_t *)>(b, 12);
    auto getKeysA = ReadVTableSlot<uint32_t(__thiscall *)(void *, uint32_t, uint32_t *, uint32_t *)>(a, 13);
    auto getKeysB = ReadVTableSlot<uint32_t(__thiscall *)(void *, uint32_t, uint32_t *, uint32_t *)>(b, 13);
    auto procA = ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &)>(a, 14);
    auto procB = ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &)>(b, 14);

    // Populate with varied keys: plain, shift/ctrl/alt, key-up, high-bit key (0x80000041), duplicate key
    const struct {
        uint32_t key;
        cGZMessage msg;
    } kItems[] = {
        {0x00000041u, MakeMsg(0x1001u, 10u, 20u, 30u)},
        {0x00000041u, MakeMsg(0x9999u, 99u, 99u, 99u)}, // duplicate: emplace keeps first
        {0x00010042u, MakeMsg(0x1001u, 11u, 21u, 31u)}, // Shift+B, same messageId 0x1001
        {0x00020043u, MakeMsg(0x1002u, 12u, 22u, 32u)}, // Ctrl+C
        {0x00040044u, MakeMsg(0x1001u, 13u, 23u, 33u)}, // Alt+D, same messageId 0x1001
        {0x10030045u, MakeMsg(0x1003u, 14u, 24u, 34u)}, // Ctrl+Shift+E key-up
        {0x00070070u, MakeMsg(0x1004u, 15u, 25u, 35u)}, // Ctrl+Shift+Alt+F1
        {0x80000046u, MakeMsg(0x1005u, 16u, 26u, 36u)}, // unsigned high-bit ordering check
        {0x00000010u, MakeMsg(0x1006u, 17u, 27u, 37u)}, // VK_SHIFT: must still be rejected by TranslateKeyToMessage
        {0x00000011u, MakeMsg(0x1007u, 18u, 28u, 38u)}, // VK_CONTROL: must still be rejected
        {0x00000012u, MakeMsg(0x1008u, 19u, 29u, 39u)}, // VK_MENU: must still be rejected
    };
    for (const auto &it : kItems) {
        if (addKeyA(a, it.key, it.msg) != addKeyB(b, it.key, it.msg)) return ctx.Fail("AddKey return mismatch");
    }
    if (addIdA(a, 0x00000047u, 0x1001u) != addIdB(b, 0x00000047u, 0x1001u)) {
        return ctx.Fail("AddKeyMessageId return mismatch");
    }
    if (!(Snapshot(a) == Snapshot(b))) return ctx.Fail("map state mismatch after AddKey");

    // RemoveKey: missing and present
    if (remA(a, 0xdeadbeefu) != remB(b, 0xdeadbeefu) || remA(a, 0x00000047u) != remB(b, 0x00000047u)) {
        return ctx.Fail("RemoveKey return mismatch");
    }
    if (!(Snapshot(a) == Snapshot(b))) return ctx.Fail("map state mismatch after RemoveKey");

    // Re-add 0x47 for further tests
    addIdA(a, 0x00000047u, 0x1001u);
    addIdB(b, 0x00000047u, 0x1001u);

    // IsKeyAccelerated: all 4 combinations of matchModifiers / matchKeyUp (with junk upper bytes)
    const uint32_t probeKeys[] = {0x41u, 0x42u, 0x00010042u, 0x45u, 0x10000045u, 0x00030045u, 0x10030045u, 0x99u};
    for (uint32_t pk : probeKeys) {
        for (uint32_t mm = 0; mm < 2; ++mm) {
            for (uint32_t mu = 0; mu < 2; ++mu) {
                uint32_t mmWide = mm | 0xab00u;
                uint32_t muWide = mu | 0xcd00u;
                bool ra = isAccA(a, pk, mmWide, muWide);
                bool rb = isAccB(b, pk, mmWide, muWide);
                if (ra != rb) return ctx.Fail("IsKeyAccelerated mismatch");
            }
        }
    }

    // TranslateKeyToMessage & TranslateKeyToMessageId
    const struct {
        uint32_t vk;
        uint32_t mods;
        uint32_t down;
    } kLookups[] = {
        {0x10u, 0u, 1u},          // VK_SHIFT rejected
        {0x11u, 0u, 1u},          // VK_CONTROL rejected
        {0x12u, 0u, 1u},          // VK_MENU rejected
        {0x41u, 0xffffffffu, 1u}, // -1 mods rejected
        {0x41u, 0u, 1u},          // hit
        {0x41u, 0x70u, 1u},       // bits 4..6 masked off by 0xffffff8f -> hits 0x41!
        {0x41u, 0u, 0u},          // key-up miss
        {0x42u, 1u, 1u},          // Shift+B hit
        {0x43u, 2u, 1u},          // Ctrl+C hit
        {0x44u, 4u, 1u},          // Alt+D hit
        {0x45u, 3u, 0u},          // Ctrl+Shift+E key-up hit
        {0x45u, 3u, 1u},          // Ctrl+Shift+E key-down miss
        {0x70u, 7u, 1u},          // Ctrl+Shift+Alt+F1 hit
        {0x46u, 0x8000u, 1u},     // high-bit key hit
        {0x41u, 0u, 0x5501u},     // junk upper bytes on bool=1
        {0x45u, 3u, 0xaa00u},     // junk upper bytes on bool=0
    };
    for (const auto &lk : kLookups) {
        cGZMessage mA = MakeMsg(0xaaaa, 0xbbbb, 0xcccc, 0xdddd);
        cGZMessage mB = mA;
        bool ra = trKeyMsgA(a, lk.vk, lk.mods, lk.down, &mA);
        bool rb = trKeyMsgB(b, lk.vk, lk.mods, lk.down, &mB);
        if (ra != rb || std::memcmp(&mA, &mB, sizeof(mA)) != 0) {
            return ctx.Fail("TranslateKeyToMessage mismatch");
        }
        uint32_t idA = 0xfeedfaceu, idB = 0xfeedfaceu;
        bool ia = trKeyIdA(a, lk.vk, lk.mods, lk.down, &idA);
        bool ib = trKeyIdB(b, lk.vk, lk.mods, lk.down, &idB);
        if (ia != ib || idA != idB) return ctx.Fail("TranslateKeyToMessageId mismatch");
    }

    // TranslateMessageToMessage, TranslateMessageToMessageId, ProcessKeyMessage
    FakeMessageServer srvA, srvB;
    FakeFramework fwA, fwB;
    fwA.serverToReturn = &srvA;
    fwB.serverToReturn = &srvB;

    const WindowMessage kWinMsgs[] = {
        {WindowMessage::kKeyDown, 0x41, 0, 0},
        {WindowMessage::kKeyUp, 0x45, 3, 0},
        {WindowMessage::kKeyDown, 0x45, 3, 0},   // miss
        {WindowMessage::kKeyChar, 0x41, 0, 0},   // non-keyDown/Up
        {WindowMessage::kMouseDown, 0x41, 0, 0}, // non-keyDown/Up
    };

    // First with mMessageServer == nullptr
    for (const auto &wm : kWinMsgs) {
        cGZMessage mA = MakeMsg(1, 2, 3, 4), mB = mA;
        if (trMsgMsgA(a, wm, &mA) != trMsgMsgB(b, wm, &mB) || std::memcmp(&mA, &mB, sizeof(mA)) != 0) {
            return ctx.Fail("TranslateMessageToMessage mismatch");
        }
        uint32_t idA = 0x1111, idB = 0x1111;
        if (trMsgIdA(a, wm, &idA) != trMsgIdB(b, wm, &idB) || idA != idB) {
            return ctx.Fail("TranslateMessageToMessageId mismatch");
        }
        if (procA(a, wm) != procB(b, wm)) return ctx.Fail("ProcessKeyMessage(null server) mismatch");
    }

    // Now Init with fake message server and run ProcessKeyMessage
    {
        ScopedFrameworkGlobal guardA(ctx, &fwA);
        ReadVTableSlot<bool(__thiscall *)(void *)>(a, 3)(a);
    }
    {
        ScopedFrameworkGlobal guardB(ctx, &fwB);
        ReadVTableSlot<bool(__thiscall *)(void *)>(b, 3)(b);
    }
    for (const auto &wm : kWinMsgs) {
        if (procA(a, wm) != procB(b, wm)) return ctx.Fail("ProcessKeyMessage(with server) mismatch");
    }
    if (srvA.sent.size() != srvB.sent.size() || srvB.sent.size() != 2) {
        return ctx.Fail("ProcessKeyMessage sent count mismatch");
    }
    for (size_t i = 0; i < srvA.sent.size(); ++i) {
        if (std::memcmp(&srvA.sent[i], &srvB.sent[i], sizeof(cGZMessage)) != 0) {
            return ctx.Fail("ProcessKeyMessage sent payload mismatch");
        }
    }

    // GetKeysForMessage: capacity 0, 2 (< 4 matches), 4 (exact), 8 (> 4 matches), and unknown messageId
    for (uint32_t msgId : {0x1001u, 0x1002u, 0xdeadbeefu}) {
        for (uint32_t cap : {0u, 2u, 4u, 8u}) {
            uint32_t outA[8], outB[8];
            std::memset(outA, 0xcc, sizeof(outA));
            std::memset(outB, 0xcc, sizeof(outB));
            uint32_t countA = cap, countB = cap;
            uint32_t totA = getKeysA(a, msgId, outA, &countA);
            uint32_t totB = getKeysB(b, msgId, outB, &countB);
            if (totA != totB || countA != countB || std::memcmp(outA, outB, sizeof(outA)) != 0) {
                return ctx.Fail("GetKeysForMessage mismatch");
            }
        }
    }

    ReadVTableSlot<bool(__thiscall *)(void *)>(a, 4)(a);
    ReadVTableSlot<bool(__thiscall *)(void *)>(b, 4)(b);
    OrigDtor(ctx, a);
    b->~cRZWinKeyAccelerator();
    return;
}

DIFF_TEST(RZWinKeyAccelerator_Slots, 0x96f04f)
{
    // Table-driven check that every slot 0..15 of our vtable matches the game's vtable 0xe5acf0 in order and behavior.
    const uint32_t slotRvas[kSlotCount] = {
        kRvaQueryInterface, kRvaAddRef,         kRvaRelease,
        kRvaInit,           kRvaShutdown,       kRvaAddKey,
        kRvaAddKeyMessageId, kRvaRemoveKey,     kRvaIsKeyAccelerated,
        kRvaTranslateKeyToMessage, kRvaTranslateKeyToMessageId, kRvaTranslateMessageToMessage,
        kRvaTranslateMessageToMessageId, kRvaGetKeysForMessage, kRvaProcessKeyMessage,
        kRvaDeletingDtor,
    };
    for (unsigned s = 0; s < kSlotCount; ++s) {
        if (shape::SlotOf(cRZWinKeyAccelerator::kOriginalVTable, kSlotCount, slotRvas[s]) != s) {
            return ctx.Fail("slot table mismatch against game vtable 0xe5acf0");
        }
    }

    alignas(8) uint8_t bufA[sizeof(cRZWinKeyAccelerator)] = {};
    alignas(8) uint8_t bufB[sizeof(cRZWinKeyAccelerator)] = {};
    cRZWinKeyAccelerator *a = OrigCtor(ctx, bufA);
    cRZWinKeyAccelerator *b = ::new (bufB) cRZWinKeyAccelerator();

    void *outA = nullptr;
    void *outB = nullptr;
    if (ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, void **)>(a, 0)(a, cIGZWinKeyAccelerator::kIid, &outA) !=
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, void **)>(b, 0)(b, cIGZWinKeyAccelerator::kIid, &outB)) {
        return ctx.Fail("slot 0 mismatch");
    }
    if (ReadVTableSlot<uint32_t(__thiscall *)(void *)>(a, 1)(a) !=
        ReadVTableSlot<uint32_t(__thiscall *)(void *)>(b, 1)(b)) {
        return ctx.Fail("slot 1 mismatch");
    }
    if (ReadVTableSlot<uint32_t(__thiscall *)(void *)>(a, 2)(a) !=
        ReadVTableSlot<uint32_t(__thiscall *)(void *)>(b, 2)(b)) {
        return ctx.Fail("slot 2 mismatch");
    }
    {
        ScopedFrameworkGlobal guard(ctx, nullptr);
        if (ReadVTableSlot<bool(__thiscall *)(void *)>(a, 3)(a) !=
            ReadVTableSlot<bool(__thiscall *)(void *)>(b, 3)(b)) {
            return ctx.Fail("slot 3 mismatch");
        }
    }
    if (ReadVTableSlot<bool(__thiscall *)(void *)>(a, 4)(a) !=
        ReadVTableSlot<bool(__thiscall *)(void *)>(b, 4)(b)) {
        return ctx.Fail("slot 4 mismatch");
    }
    cGZMessage msg = MakeMsg(0x5555u, 1u, 2u, 3u);
    if (ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, const cGZMessage &)>(a, 5)(a, 0x41u, msg) !=
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, const cGZMessage &)>(b, 5)(b, 0x41u, msg)) {
        return ctx.Fail("slot 5 mismatch");
    }
    if (ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t)>(a, 6)(a, 0x42u, 0x6666u) !=
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t)>(b, 6)(b, 0x42u, 0x6666u)) {
        return ctx.Fail("slot 6 mismatch");
    }
    if (ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(a, 7)(a, 0x42u) !=
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(b, 7)(b, 0x42u)) {
        return ctx.Fail("slot 7 mismatch");
    }
    if (ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, bool, bool)>(a, 8)(a, 0x41u, true, true) !=
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, bool, bool)>(b, 8)(b, 0x41u, true, true)) {
        return ctx.Fail("slot 8 mismatch");
    }
    cGZMessage outMsgA{}, outMsgB{};
    if (ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t, bool, cGZMessage *)>(a, 9)(a, 0x41u, 0u, true,
                                                                                                 &outMsgA) !=
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t, bool, cGZMessage *)>(b, 9)(b, 0x41u, 0u, true,
                                                                                                 &outMsgB)) {
        return ctx.Fail("slot 9 mismatch");
    }
    uint32_t outIdA = 0, outIdB = 0;
    if (ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t, bool, uint32_t *)>(a, 10)(a, 0x41u, 0u, true,
                                                                                                &outIdA) !=
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, uint32_t, bool, uint32_t *)>(b, 10)(b, 0x41u, 0u, true,
                                                                                                &outIdB)) {
        return ctx.Fail("slot 10 mismatch");
    }
    WindowMessage wm{WindowMessage::kKeyDown, 0x41, 0, 0};
    if (ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &, cGZMessage *)>(a, 11)(a, wm, &outMsgA) !=
        ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &, cGZMessage *)>(b, 11)(b, wm, &outMsgB)) {
        return ctx.Fail("slot 11 mismatch");
    }
    if (ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &, uint32_t *)>(a, 12)(a, wm, &outIdA) !=
        ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &, uint32_t *)>(b, 12)(b, wm, &outIdB)) {
        return ctx.Fail("slot 12 mismatch");
    }
    uint32_t keysA[2] = {}, keysB[2] = {};
    uint32_t cntA = 2, cntB = 2;
    if (ReadVTableSlot<uint32_t(__thiscall *)(void *, uint32_t, uint32_t *, uint32_t *)>(a, 13)(a, 0x5555u, keysA,
                                                                                                &cntA) !=
        ReadVTableSlot<uint32_t(__thiscall *)(void *, uint32_t, uint32_t *, uint32_t *)>(b, 13)(b, 0x5555u, keysB,
                                                                                                &cntB)) {
        return ctx.Fail("slot 13 mismatch");
    }
    if (ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &)>(a, 14)(a, wm) !=
        ReadVTableSlot<bool(__thiscall *)(void *, const WindowMessage &)>(b, 14)(b, wm)) {
        return ctx.Fail("slot 14 mismatch");
    }
    if (ReadVTableSlot<void *(__thiscall *)(void *, uint32_t)>(a, 15)(a, 0) != a ||
        ReadVTableSlot<void *(__thiscall *)(void *, uint32_t)>(b, 15)(b, 0) != b) {
        return ctx.Fail("slot 15 mismatch");
    }
    return;
}
