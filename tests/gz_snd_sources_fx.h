#pragma once
// What the tests of the sound data sources, caches and creators of lane 261225zr share, on top of audio_hit_fakes.h: the
// random answers, the framework with the sound services, the COM registry, and a sound's stream. Each test file has its own
// copy of the state (an unnamed namespace). Include it first.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "audio_hit_fakes.h"
#include "fuzz_helpers.h"

#include "audio/cTSAudioResourceMemory.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StaticGetters.h"

namespace {

std::mt19937 gRng;
uint32_t Roll(uint32_t sides) { return gRng() % sides; }

// The table our class's objects have. The sample is built without services.
template <class T, unsigned Face = 0> const void *OwnTable()
{
    const Cell<void *> framework(0x10c9378);
    *framework.at = nullptr;
    T *const sample = new T;
    const void *table = nullptr;
    std::memcpy(&table, static_cast<const char *>(static_cast<const void *>(sample)) + Face * sizeof(table), sizeof(table));
    delete sample;
    return table;
}

template <class R, class... A> R CallSlot(void *object, uint32_t slot, A... arguments)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(object))[slot])(object, arguments...);
}

vtpair::Side SideNow() { return gOurs ? vtpair::Side::Ours : vtpair::Side::Original; }

// A new object, from the class's factory.
template <class T> T *Make(uint32_t factory, T *(__cdecl *ours)())
{
    return gOurs ? ours() : gContext->Original<T *(__cdecl *)()>(factory)();
}

[[maybe_unused]] void LogBytes(const void *bytes, size_t size)
{
    std::vector<uint32_t> words((size + 3) / 4);
    std::memcpy(words.data(), bytes, size);
    gLog.insert(gLog.end(), words.begin(), words.end());
}

// QueryInterface for each id, and the reference it takes: which face of the object the answer is.
[[maybe_unused]] void LogQueries(void *object, std::initializer_list<uint32_t> iids)
{
    for (const uint32_t iid : iids) {
        void *found = reinterpret_cast<void *>(uintptr_t(0x5e5e));
        const bool ok = CallSlot<bool>(object, 0, iid, &found);
        Log({0xf0f0, iid, ok, ok ? P(found) - P(object) : P(found)});
        if (ok) Log({CallSlot<uint32_t>(found, 2)});
    }
}

// ---- the services ----

Object gFramework, gSoundSystem, gSoundManager, gHitMan, gManager, gRegistry;
bool gHasSoundSystem, gHasSoundManager, gHasHitMan, gHasManager;

uint32_t __fastcall GetSystemService(Face *, void *, uint32_t id, uint32_t iid, void **out)
{
    struct Service {
        uint32_t id, iid;
        bool present;
        Object *object;
    };
    for (const Service &service : {Service{0x1af85bfb, 0x3af85bb7, gHasSoundManager, &gSoundManager},
                                   Service{0x23cecba0, 0x106077d2, gHasSoundSystem, &gSoundSystem},
                                   Service{0x1b2ce671, 0xbb1bd9a8, gHasHitMan, &gHitMan},
                                   Service{0x056b906e, 0x656b8efc, gHasManager, &gManager}})
        if (id == service.id && iid == service.iid && service.present) {
            ++service.object->refs;
            *out = &service.object->face;
            return Bool(true);
        }
    return Bool(false);
}
Table gFrameworkTable{S(5, &GetSystemService)};
Face *__cdecl StandGZCOM() { return &gRegistry.face; }

void SetUpServices(void **soundSystem, void **soundManager, void **hitMan, void **manager, void **registry)
{
    static Table none{};
    const std::pair<Object *, void **> objects[] = {{&gFramework, gFrameworkTable.slot}, {&gSoundSystem, soundSystem},
                                                    {&gSoundManager, soundManager},      {&gHitMan, hitMan},
                                                    {&gManager, manager},                {&gRegistry, registry}};
    for (const auto &[object, table] : objects) {
        object->refs = 100;
        object->face = {table ? table : none.slot, object};
    }
    gHasSoundSystem = gHasSoundManager = gHasHitMan = gHasManager = true;
    *GameAddress<void *>(0x10c9378) = &gFramework.face;
}
void LogServiceRefs()
{
    for (const Object *object : {&gFramework, &gSoundSystem, &gSoundManager, &gHitMan, &gManager, &gRegistry})
        Log({uint32_t(object->refs)});
}

struct Services {
    Cell<void *> framework{0x10c9378};
    shape::StandIn registry{0x1ae18d, &GZCOM, &StandGZCOM};
};

// ---- a sound's stream ----

// Reads bytes, and logs it. `failAt` is the read that fails (0: none).
class Stream : public cTSAudioResourceMemorySerialRecord {
public:
    explicit Stream(const std::vector<uint8_t> &bytes, uint32_t failAt = 0)
        : cTSAudioResourceMemorySerialRecord(Load(bytes).Get()), mFailAt(failAt)
    {
    }

    bool GetFieldVoid(void *out, uint32_t size) override
    {
        if (mLogs) Log({0x27, size, GetPosition()});
        mLargestRead = std::max(mLargestRead, size);
        if (++mReads == mFailAt) return false;
        return size == 0 || cTSAudioResourceMemorySerialRecord::GetFieldVoid(out, size);
    }
    bool SeekAbsolute(uint32_t position) override
    {
        if (mLogs) Log({0x55, position});
        return cTSAudioResourceMemorySerialRecord::SeekAbsolute(position);
    }
    bool Close() override
    {
        Log({0x106});
        return true;
    }

    bool HasFailed() const { return mFailAt != 0 && mReads >= mFailAt; }

    bool mLogs = true;
    uint32_t mLargestRead = 0;

private:
    static cRZAutoRefCount<cTSAudioResourceMemoryBuffer> Load(const std::vector<uint8_t> &bytes)
    {
        struct Bytes : cTSAudioResourceMemorySerialRecord {
            explicit Bytes(const std::vector<uint8_t> &bytes) : cTSAudioResourceMemorySerialRecord(nullptr), mBytes(bytes) {}
            uint32_t GetSize() override { return uint32_t(mBytes.size()); }
            bool GetFieldVoid(void *out, uint32_t size) override
            {
                std::memcpy(out, mBytes.data(), size);
                return true;
            }
            const std::vector<uint8_t> &mBytes;
        };
        cRZAutoRefCount<cTSAudioResourceMemoryBuffer> buffer(new cTSAudioResourceMemoryBuffer);
        const cRZAutoRefCount<cIGZPersistDBSerialRecord> record(new Bytes(bytes));
        buffer->Load(record.Get());
        return buffer;
    }

    uint32_t mFailAt, mReads = 0;
};

// ---- the comparison ----

int gLeaks; // blocks that the original loses and ours doesn't, counted by the test

// Runs `run(seed)` on both sides, each from the same random numbers: the logs are the same, and what is left on the heap.
template <class F> void CompareSides(difftest::Context &ctx, uint32_t seeds, F run)
{
    for (const uint32_t seed : fuzz::Seeds(seeds, 1)) {
        Words logs[2];
        long long blocks[2];
        gLeaks = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gOurs = side == 1;
            gContext = &ctx;
            Words().swap(gLog); // its memory is counted
            gRng.seed(seed);
            {
                const difftest::AllocationCounter counter;
                run(seed);
                Words log;
                log.swap(gLog);
                blocks[side] = counter.Blocks() - (log.capacity() ? 1 : 0);
                logs[side].swap(log);
            }
        }
        ++ctx.cases;
        if (Differs(ctx, "the logs", logs[0], logs[1], seed)) return;
        if (blocks[0] - gLeaks != blocks[1]) {
            ctx.Fail("seed %u: %d blocks left, %d of them known, ours %d", seed, int(blocks[0]), gLeaks, int(blocks[1]));
            return;
        }
    }
}

} // namespace
