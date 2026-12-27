// Differential tests for cGZPersistBinaryResourceFactory in the standalone shape
// (src/gz/cGZPersistBinaryResourceFactory.cpp, lane 261217h): 0x9beb30 the constructor, 0x9bed20 Read, 0x9bee70 Write,
// 0x9bebb0 the deleting destructor, 0x9bebe0 CreateResource.
// Original side: a factory the game's constructor built, through the game's vtable; ours: one our constructor's hook entry
// built, through ours. The resource and the record are logging doubles (real classes deriving from our interfaces); each
// call logs the factory's lock depth too, so what runs under the lock shows.
#include "sided_object.h"

#include "gz/cGZPersistBinaryResource.h"
#include "gz/cGZPersistBinaryResourceFactory.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistDBRecord.h"

#include <random>

namespace {

using namespace sided;
using Factory = cGZPersistBinaryResourceFactory;

constexpr Face kPrimary{0, Factory::kVTable};

void *Construct(int side, void *memory)
{
    return side == 0 ? Game<void *(__thiscall *)(void *)>(0x9beb30)(memory)
                     : cGZPersistBinaryResourceFactoryAdapters::Construct(memory, nullptr);
}
void *Create(int side) { return Construct(side, ::operator new(sizeof(Factory))); }
void Destroy(void *factory) { CallSlot<void *>(factory, 7, 1u); }

// What the doubles do in one case, and what they were asked.
struct Script {
    bool hasFace, setsFace;    // QueryInterface: the answer; whether it hands the face out
    uint32_t size;             // of the record, or of the resource's data
    bool hasData;              // the resource's data pointer is not null
    uint32_t transfer;         // what ReadBytes / WriteBytes answers (only the low byte is an answer)
    bool setData;              // what SetData answers
};
Script gScript;
Blob *gLog;
const Factory *gFactory;
uint8_t gBytes[256];

uint32_t Hash(const void *data, uint32_t size)
{
    uint32_t hash = 0x811c9dc5;
    for (uint32_t i = 0; i < size; ++i) hash = (hash ^ static_cast<const uint8_t *>(data)[i]) * 0x01000193;
    return hash;
}
template <class... T> void Log(uint32_t what, T... values)
{
    gLog->push_back(what);
    gLog->push_back(uint32_t(gFactory->mLock.mBlock->lockCount));
    (gLog->push_back(uint32_t(values)), ...);
}

struct FakeFace : cIGZPersistBinaryResource {
    bool QueryInterface(uint32_t, void **) override { Log(0x100); return false; }
    uint32_t AddRef() override { Log(0x101); return 2; }
    uint32_t Release() override { Log(0x102); return 1; }
    bool SetData(const void *data, uint32_t size) override
    {
        Log(0x103, data != nullptr, size, data != nullptr ? Hash(data, size) : 0);
        return gScript.setData;
    }
    // GetData and GetSize: the original asks for the data twice, which nothing can tell; only the lock shows.
    void *GetData() override
    {
        if (gFactory->mLock.mBlock->lockCount != 1) Log(0x104);
        return gScript.hasData ? gBytes : nullptr;
    }
    uint32_t GetSize() override
    {
        if (gFactory->mLock.mBlock->lockCount != 1) Log(0x105);
        return gScript.size;
    }
};
FakeFace gFace;

struct FakeResource : cIGZUnknown {
    bool QueryInterface(uint32_t riid, void **out) override
    {
        Log(0x200, riid, *out == nullptr);
        if (gScript.setsFace) *out = static_cast<cIGZPersistBinaryResource *>(&gFace);
        return gScript.hasFace;
    }
    uint32_t AddRef() override { Log(0x201); return 2; }
    uint32_t Release() override { Log(0x202); return 1; }
};
FakeResource gResource;

struct FakeRecord : cIGZPersistDBRecord {
    cGZPersistResourceKey key{};
    bool QueryInterface(uint32_t, void **) override { Log(0x300); return false; }
    uint32_t AddRef() override { Log(0x301); return 2; }
    uint32_t Release() override { Log(0x302); return 1; }
    const cGZPersistResourceKey &GetKey() const override { Log(0x303); return key; }
    void SetKey(const cGZPersistResourceKey &) override { Log(0x304); }
    uint32_t GetAccessFlags() const override { Log(0x305); return 0; }
    bool Close() override { Log(0x306); return true; }
    bool Abort() override { Log(0x307); return true; }
    uint32_t ReadBytes(void *buffer, uint32_t size) override
    {
        Log(0x308, size);
        std::memcpy(buffer, gBytes, size);
        return gScript.transfer;
    }
    uint32_t WriteBytes(const void *data, uint32_t size) override
    {
        Log(0x309, data == gBytes, size);
        return gScript.transfer;
    }
    uint32_t GetSize() override { Log(0x30a); return gScript.size; }
    bool SetSize(uint32_t) override { Log(0x30b); return true; }
    uint32_t GetPosition() override { Log(0x30c); return 0; }
    bool SeekAbsolute(uint32_t) override { Log(0x30d); return true; }
    bool SeekRelative(int32_t) override { Log(0x30e); return true; }
    bool QueryChild(uint32_t, void **) override { Log(0x30f); return false; }
    void SetChild(cIGZUnknown *) override { Log(0x310); }
    bool TestHighFlags(uint8_t) override { Log(0x311); return false; }
    void SetHighFlags(uint8_t, bool) override { Log(0x312); }
};
FakeRecord gRecord;

// Read (slot 5) or Write (slot 6) over every script. The records answer 0 or 1 in the low byte (a bool to the original,
// whose Write hands that byte on as it is); the bytes above it are junk.
void Transfers(difftest::Context &ctx, int slot)
{
    for (uint32_t i = 0; i < sizeof(gBytes); ++i) gBytes[i] = uint8_t(i * 37 + 11);
    for (uint32_t bits = 0; bits < 16; ++bits)
        for (uint32_t size : {0u, 1u, 5u, 256u})
            for (uint32_t transfer : {0u, 1u, 0x100u, 0x101u, 0xffffff00u, 0xffffff01u}) {
                gScript = {(bits & 1) != 0, (bits & 3) != 0, size, (bits & 4) != 0, transfer, (bits & 8) != 0};
                Blob runs[2];
                for (int side = 0; side < 2; ++side) {
                    void *const factory = Create(side);
                    gFactory = static_cast<const Factory *>(factory);
                    gLog = &runs[side];
                    difftest::AllocationCounter heap;
                    const uint8_t answer = CallSlot<uint8_t>(factory, slot, static_cast<cIGZUnknown *>(&gResource),
                                                             static_cast<cIGZUnknown *>(&gRecord));
                    heap.Stop();
                    runs[side].push_back(answer);
                    runs[side].push_back(uint32_t(heap.Blocks())); // the transfer buffer is freed (the log's own block is on both sides)
                    runs[side].push_back(uint32_t(gFactory->mLock.mBlock->lockCount));
                    runs[side].push_back(uint32_t(gFactory->mRefCount));
                    Destroy(factory);
                }
                ++ctx.cases;
                if (runs[0] != runs[1]) ctx.Fail("script %x, size %u, transfer %08x differs", bits, size, transfer);
            }
}

} // namespace

DIFF_TEST(PersistBinaryResourceFactory_Construct, 0x9beb30)
{
    for (uint32_t seed = 1; seed <= 8; ++seed) {
        Blob runs[2];
        for (int side = 0; side < 2; ++side) {
            Blob &b = runs[side];
            std::mt19937 rng(seed);
            auto *const memory = static_cast<uint32_t *>(::operator new(sizeof(Factory)));
            for (uint32_t i = 0; i < sizeof(Factory) / 4; ++i) memory[i] = rng();
            b.push_back(Construct(side, memory) == memory);
            auto *const factory = reinterpret_cast<Factory *>(memory);
            TableWord(b, side, factory, kPrimary);
            b.push_back(factory->mRefCount);
            TableWord(b, side, factory, {8, cRZCriticalSection::kVTable});
            b.push_back(uint32_t(factory->mLock.mBlock->lockCount));
            difftest::FreeRecorder rec;
            Destroy(factory);
            rec.Stop();
            FreedSizes(b, rec);
        }
        ++ctx.cases;
        if (runs[0] != runs[1]) ctx.Fail("seed %u differs", seed);
    }
}

DIFF_TEST(PersistBinaryResourceFactory_UnknownSlots, 0x9bebb0)
{
    UnknownSlots(ctx, {sizeof(Factory), 4, {kPrimary}, {0, cGZPersistResourceFactory::kVTable}, 7,
                       {0, 1, Factory::kIdFactory, Factory::kIdResourceIface}, &Create});
}

DIFF_TEST(PersistBinaryResourceFactory_Read, 0x9bed20) { Transfers(ctx, 5); }
DIFF_TEST(PersistBinaryResourceFactory_Write, 0x9bee70) { Transfers(ctx, 6); }

// CreateResource (slot 9), and CreateInstanceByType (slot 4, the base's), which comes to it: a resource of any type, asked
// for the interface; none is left behind when it has none.
DIFF_TEST(PersistBinaryResourceFactory_CreateResource, 0x9bebe0)
{
    for (int slot : {9, 4})
        for (uint32_t type : {0u, 0x856ddbacu, 0xffffffffu})
            for (uint32_t id : {0u, 1u, Factory::kIdResourceIface, cIGZPersistBinaryResource::kIid, 0xca63d8e8u}) {
                Blob runs[2];
                for (int side = 0; side < 2; ++side) {
                    Blob &b = runs[side];
                    void *const factory = Create(side);
                    auto *out = reinterpret_cast<void *>(uintptr_t(kUntouched));
                    difftest::AllocationCounter heap;
                    const uint8_t answer = slot == 9 ? CallSlot<uint8_t>(factory, slot, type, id, &out)
                                                     : CallSlot<uint8_t>(factory, slot, type, id, &out, 0u, 0u);
                    heap.Stop();
                    b.push_back(answer);
                    b.push_back(uint32_t(heap.Allocations()));
                    b.push_back(uint32_t(heap.Blocks()));
                    if (answer != 0) {
                        uint8_t *const object = static_cast<uint8_t *>(out) - (id == cIGZPersistBinaryResource::kIid ? 0x1c : 0);
                        TableWord(b, side, object, {0, cGZPersistBinaryResource::kVTable});
                        TableWord(b, side, object, {0x1c, cGZPersistBinaryResource::kBinaryFaceVTable});
                        for (uint32_t at = 4; at < 0x1c; at += 4) b.push_back(vtpair::WordAt(object, at));
                        for (uint32_t at = 0x20; at < 0x2c; at += 4) b.push_back(vtpair::WordAt(object, at));
                        CallSlot<uint32_t>(out, 2);
                    } else {
                        b.push_back(uint32_t(reinterpret_cast<uintptr_t>(out)));
                    }
                    Destroy(factory);
                }
                ++ctx.cases;
                if (runs[0] != runs[1]) ctx.Fail("slot %d type %08x id %08x differs", slot, type, id);
            }
}
