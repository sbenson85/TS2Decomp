// cSLTokenResourceFactory (vtable 0xe606b4): src/gz/cSLTokenResourceFactory.* (lane 261215d). The resource, the COM
// object and the serial record are doubles that log each call (tests/sl_token_fx.h); the resource uses the token record
// it is given through the interface, as a resource of the game's would.
//
// Narrowed: the original goes by the pointer a resource's QueryInterface leaves behind, ours also by its answer; every
// QueryInterface in the game sets the one exactly when it returns the other. A failed allocation of the token record
// (a null dereference in the original) is run on ours alone.
#include "sl_token_fx.h"

#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistTokenResource.h"
#include "gz/cSLTokenRecord.h"
#include "gz/cSLTokenResourceFactory.h"
#include "rz/StaticGetters.h"
#include "world_proxy_no_memory.h"

#include <new>

using namespace slfx;

namespace {

using Factory = cSLTokenResourceFactory;
using Adapters = cSLTokenResourceFactoryAdapters;
using Def = cGZPersistTokenDef;

const Def kNumber = {0x10, Def::kUint32, 2};

class FakeResource : public cIGZPersistTokenResource {
public:
    explicit FakeResource(Trace *trace) : mTrace(trace) {}

    bool mIsTokenResource = true;
    bool mWritesText = false;
    bool mAnswer = true; // of ReadTokens and WriteTokens
    uint32_t mRefs = 1;

    bool QueryInterface(uint32_t riid, void **out) override
    {
        mTrace->Add("resource.QueryInterface %x", riid);
        if (!mIsTokenResource) return false;
        ++mRefs;
        *out = static_cast<cIGZPersistTokenResource *>(this);
        return true;
    }
    uint32_t AddRef() override { return mTrace->Add("resource.AddRef"), ++mRefs; }
    uint32_t Release() override { return mTrace->Add("resource.Release"), --mRefs; }
    bool ReadTokens(cIGZPersistTokenRecord *record) override
    {
        uint32_t value = 0;
        const bool ok = record->GetUint32(kNumber, &value, 1);
        mTrace->Add("ReadTokens: type id %x, text %d, number %d %x", record->GetTypeId(), record->IsText(), ok, value);
        return mAnswer;
    }
    bool WriteTokens(cIGZPersistTokenRecord *record) override
    {
        const uint32_t values[2] = {0x12345678, 0xfffffffe};
        const bool ok = record->SetUint32(kNumber, &values[0], 0) && record->SetUint32(kNumber, &values[1], 1);
        mTrace->Add("WriteTokens: type id %x, text %d, %d", record->GetTypeId(), record->IsText(), ok);
        return mAnswer;
    }
    void UnidentifiedSlot5() override { mTrace->Add("unexpected slot 5"); }
    bool WritesText() override { return mTrace->Add("WritesText"), mWritesText; }

private:
    Trace *mTrace;
};

class FakeCOM : public cIGZCOM {
public:
    Trace *mTrace = nullptr;
    uint32_t mAnswer = 0;
    void *mObject = nullptr;

    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **ppv) override
    {
        mTrace->Add("GetClassObject %x %x", classId, iid);
        *ppv = mObject;
        return mAnswer;
    }

    bool QueryInterface(uint32_t, void **) override { return Unexpected(); }
    uint32_t AddRef() override { return Unexpected(); }
    uint32_t Release() override { return Unexpected(); }
    cIGZFrameWork *FrameWork() override { return Unexpected(), nullptr; }
    bool AddLibrary(const cIGZString &) override { return Unexpected(); }
    void FreeUnusedLibraries() override { Unexpected(); }
    bool CreateGuid(uint32_t *) override { return Unexpected(); }
    bool CreateGuids(uint32_t *, uint32_t) override { return Unexpected(); }
    bool RealInit() override { return Unexpected(); }
    void RealShutdown() override { Unexpected(); }
    void SetServiceRunning(bool) override { Unexpected(); }
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { return Unexpected(); }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { return Unexpected(); }

private:
    bool Unexpected() { return mTrace->Add("unexpected call of the COM object"), false; }
};

FakeCOM *gCOM = nullptr;
cIGZCOM *__cdecl GetFakeCOM() { return gCOM; }

ifaces::cIGZPersistDBSerialRecord *AsView(FakeRecord &file)
{
    return reinterpret_cast<ifaces::cIGZPersistDBSerialRecord *>(static_cast<cIGZPersistDBSerialRecord *>(&file));
}

// A factory of `side`'s in memory that held something else.
struct Subject {
    difftest::Context &ctx;
    Side side;
    Factory *factory;

    Subject(difftest::Context &ctx, Side side) : ctx(ctx), side(side)
    {
        void *const memory = ::operator new(sizeof(Factory));
        std::memset(memory, 0xa5, sizeof(Factory));
        factory = Function(0x9b9b60, &Adapters::Construct, -1)(memory);
        SL_CHECK(factory == memory && factory->mRefCount == 0);
        SL_CHECK(vtpair::IsTableOf(*reinterpret_cast<uint32_t *>(factory),
                                   side == kImage ? vtpair::Side::Original : vtpair::Side::Ours, Factory::kVTable));
    }
    ~Subject() { Function(0x9b9f70, &Adapters::DeletingDestructor, 7)(factory, nullptr, 1); }

    template <class Fn> Fn Function(uint32_t rva, Fn adapter, int slot)
    {
        return Pick(ctx, side, rva, adapter, Factory::OwnVTable(), slot);
    }
    bool Read(FakeResource &resource, FakeRecord &file)
    {
        return Function(0x9bbae0, &Adapters::ReadRecord, 10)(factory, nullptr, &resource, AsView(file));
    }
    bool Write(FakeResource &resource, FakeRecord &file)
    {
        return Function(0x9bbb80, &Adapters::WriteRecord, 11)(factory, nullptr, &resource, AsView(file));
    }
};

// A stored record: its type id and kNumber with `count` of its two values, with the end token or without.
std::vector<uint8_t> Stored(uint32_t typeId, uint32_t count, bool end)
{
    std::string data(reinterpret_cast<const char *>(&typeId), 4);
    const auto word = [&](uint32_t value) { data.append(reinterpret_cast<const char *>(&value), 4); };
    if (typeId == cSLTokenRecord::kTextTypeId) {
        data += "\r\nTK_1[ 16, 3, 2 ]=";
        for (uint32_t i = 0; i < count; ++i) data += " 7" + std::to_string(i) + ",";
        if (end) data += "\r\nTK_TKR_End[ 1, 3, 1 ]= 0,    ";
    } else {
        for (const uint32_t value : {0x10u, 0x00020003u}) word(value);
        for (uint32_t i = 0; i < count; ++i) word(0x70000000 + i);
        if (end)
            for (const uint32_t value : {1u, 0x00010003u, 0u}) word(value);
    }
    return {data.begin(), data.end()};
}

constexpr uint32_t kText = cSLTokenRecord::kTextTypeId, kBinary = cSLTokenRecord::kBinaryTypeId;

} // namespace

DIFF_TEST(cSLTokenResourceFactory_ReadRecord, 0x9bbae0)
{
    SL_CHECK(HasSlot(Factory::kVTable, 10, 0x9bbae0));
    Crt crt;
    uint32_t read = 0, refused = 0;
    for (const uint32_t typeId : {kText, kBinary, 0u, 0x12345678u})
        for (int damage = 0; damage < 4; ++damage) // none, no end token, a value missing, no type id
            for (int resourceCase = 0; resourceCase < 3; ++resourceCase)
                for (int failAt = 0; failAt < 3; ++failAt) {
                    Trace trace[kSideCount];
                    for (int side = 0; side < kSideCount; ++side) {
                        Subject subject(ctx, static_cast<Side>(side));
                        FakeResource resource(&trace[side]);
                        FakeRecord file(&trace[side]);
                        file.mData = Stored(typeId, damage == 2 ? 1 : 2, damage == 0);
                        if (damage == 3) file.mData.resize(3);
                        file.mFailAt = failAt;
                        resource.mIsTokenResource = resourceCase != 1;
                        resource.mAnswer = resourceCase != 2;
                        trace[side].text.reserve(1 << 14);

                        difftest::FillStackBelow();
                        difftest::AllocationCounter heap;
                        const bool ok = subject.Read(resource, file);
                        heap.Stop();
                        trace[side].Add("read = %d", ok);
                        SL_CHECK(heap.Blocks() == 0 && heap.Bytes() == 0);
                        SL_CHECK(resource.mRefs == 1 && file.mRefs == 1 && subject.factory->mRefCount == 0);
                        ++(ok ? read : refused);
                        // Without a type id there is nothing to read, and that is no failure.
                        if (resourceCase == 2 && (typeId == 0 || damage == 3)) SL_CHECK(ok);
                        if (resourceCase == 0 && damage == 0 && failAt == 0) SL_CHECK(ok == (typeId != 0x12345678u));
                    }
                    Compare(ctx, "ReadRecord", trace);
                }
    SL_CHECK(read > 50 && refused > 50);
}

DIFF_TEST(cSLTokenResourceFactory_WriteRecord, 0x9bbb80)
{
    SL_CHECK(HasSlot(Factory::kVTable, 11, 0x9bbb80));
    Crt crt;
    for (const bool text : {false, true})
        for (int resourceCase = 0; resourceCase < 3; ++resourceCase)
            for (int failAt = 0; failAt < 5; ++failAt) {
                Trace trace[kSideCount];
                for (int side = 0; side < kSideCount; ++side) {
                    Subject subject(ctx, static_cast<Side>(side));
                    FakeResource resource(&trace[side]);
                    FakeRecord file(&trace[side]);
                    resource.mIsTokenResource = resourceCase != 1;
                    resource.mAnswer = resourceCase != 2;
                    resource.mWritesText = text;
                    file.mFailAt = failAt;
                    trace[side].text.reserve(1 << 14);

                    difftest::FillStackBelow();
                    difftest::AllocationCounter heap;
                    const bool ok = subject.Write(resource, file);
                    heap.Stop();
                    trace[side].Add("write = %d", ok);
                    trace[side].AddBytes("file", file.mData.data(), file.mData.size());
                    SL_CHECK(ok == (resourceCase == 0)); // whether the bytes arrived is not reported
                    SL_CHECK(heap.Blocks() == 0 && heap.Bytes() == 0);
                    SL_CHECK(resource.mRefs == 1 && file.mRefs == 1);

                    // What one factory stores, the other way round gives back.
                    if (resourceCase == 0 && failAt == 0) SL_CHECK(subject.Read(resource, file));
                }
                Compare(ctx, "WriteRecord", trace);
            }
}

// Ours alone: the original uses the null record.
DIFF_TEST(cSLTokenResourceFactory_NoMemory, 0x9bbb80)
{
    for (int run = 0; run < 4; ++run) {
        Trace trace;
        trace.text.reserve(1 << 12);
        const bool writing = run & 1;
        Subject subject(ctx, run & 2 ? kSlots : kAdapter);
        FakeResource resource(&trace);
        FakeRecord file(&trace);
        if (!writing) file.mData = Stored(kBinary, 2, true);
        bool ok = true;
        {
            proxyfx::FailNew fail(0);
            ok = writing ? subject.Write(resource, file) : subject.Read(resource, file);
        }
        SL_CHECK(!ok && proxyfx::gNews == 1);
        SL_CHECK(resource.mRefs == 1 && file.mRefs == 1);
        SL_CHECK(trace.text.find("Tokens:") == std::string::npos); // the resource was not asked for any
    }
}

DIFF_TEST(cSLTokenResourceFactory_ReadTypeId, 0x9bb5b0)
{
    SL_CHECK(HasSlot(Factory::kVTable, 12, 0x9bb5b0));
    for (const uint32_t typeId : {kText, kBinary, 0u, 1u, 0xffffffffu})
        for (uint32_t size = 0; size <= 5; ++size)
            for (int failAt = 0; failAt < 2; ++failAt) {
                Trace trace[kSideCount];
                for (int side = 0; side < kSideCount; ++side) {
                    Subject subject(ctx, static_cast<Side>(side));
                    FakeRecord file(&trace[side]);
                    file.mData = Stored(typeId, 0, false);
                    file.mData.resize(size);
                    file.mFailAt = failAt;
                    difftest::FillStackBelow();
                    const uint32_t found =
                        subject.Function(0x9bb5b0, &Adapters::ReadTypeId, 12)(subject.factory, nullptr, AsView(file));
                    trace[side].Add("type id %x", found);
                    SL_CHECK(found == (size >= 4 && failAt == 0 ? typeId : 0));
                }
                Compare(ctx, "ReadTypeId", trace);
            }
}

DIFF_TEST(cSLTokenResourceFactory_CreateResource, 0x9ba640)
{
    SL_CHECK(HasSlot(Factory::kVTable, 9, 0x9ba640));
    shape::StandIn getCOM{0x1ae18d, &GZCOM, &GetFakeCOM};
    Random random(9);
    FakeCOM com;
    for (const bool hasCOM : {true, false})
        for (const uint32_t answer : {0u, 1u, 0xffffff00u, 0xabcdef01u}) { // a bool in al
            const uint32_t type = random(), riid = random();
            Trace trace[kSideCount];
            for (int side = 0; side < kSideCount; ++side) {
                Subject subject(ctx, static_cast<Side>(side));
                gCOM = hasCOM ? &com : nullptr;
                com.mTrace = &trace[side];
                com.mAnswer = answer;
                com.mObject = &com;
                void *out = &trace;
                const bool ok = subject.Function(0x9ba640, &Adapters::CreateResource, 9)(subject.factory, nullptr, type,
                                                                                         riid, &out);
                trace[side].Add("create = %d", ok);
                SL_CHECK(ok == (hasCOM && (answer & 0xff) != 0));
                SL_CHECK(out == (hasCOM ? static_cast<void *>(&com) : &trace));
            }
            Compare(ctx, "CreateResource", trace);
        }
    gCOM = nullptr;
}

DIFF_TEST(cSLTokenResourceFactory_DeletingDestructor, 0x9b9f70)
{
    SL_CHECK(HasSlot(Factory::kVTable, 7, 0x9b9f70));
    for (const uint32_t flags : {0u, 1u, 2u, 3u, 0xfffffffeu})
        for (int side = 0; side < kSideCount; ++side) {
            alignas(8) uint8_t memory[sizeof(Factory)];
            difftest::AllocationCounter heap;
            void *const block = flags & 1 ? ::operator new(sizeof(Factory)) : memory;
            Factory *const factory =
                Pick(ctx, static_cast<Side>(side), 0x9b9b60, &Adapters::Construct, nullptr, -1)(block);
            Factory *const result = Pick(ctx, static_cast<Side>(side), 0x9b9f70, &Adapters::DeletingDestructor,
                                         Factory::OwnVTable(), 7)(factory, nullptr, flags);
            heap.Stop();
            SL_CHECK(result == block);
            SL_CHECK(heap.Blocks() == 0 && heap.Bytes() == 0);
        }
}

DIFF_TEST(cSLTokenResourceFactory_Create, 0x9b31e0)
{
    long long blocks = 0, bytes = 0; // what the original allocates: the factory and its base's containers
    for (int side = 0; side < kSideCount; ++side) {
        difftest::AllocationCounter heap;
        Factory *const factory = Pick(ctx, static_cast<Side>(side), 0x9b31e0, &Factory::Create, nullptr, -1)();
        if (side == kImage) blocks = heap.Blocks(), bytes = heap.Bytes();
        SL_CHECK(heap.Allocated(factory, 1));
        SL_CHECK(heap.Blocks() == blocks && heap.Bytes() == bytes);
        SL_CHECK(factory->mRefCount == 0);
        SL_CHECK(vtpair::IsTableOf(*reinterpret_cast<uint32_t *>(factory),
                                   side == kImage ? vtpair::Side::Original : vtpair::Side::Ours, Factory::kVTable));
        Pick(ctx, static_cast<Side>(side), 0x9b9f70, &Adapters::DeletingDestructor, Factory::OwnVTable(), 7)(factory, nullptr, 1);
        heap.Stop();
        SL_CHECK(heap.Blocks() == 0 && heap.Bytes() == 0);
    }
}
