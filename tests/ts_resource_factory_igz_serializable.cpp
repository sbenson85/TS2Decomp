// cTSResourceFactoryForIGZSerializable against the original: a fake COM registry (reached through the director static, as
// both sides reach it), a fake record, resource, serializable and streams that log every call. Each side runs on a
// factory from its own creator. Fakes answer booleans in al with the rest of eax set, as a real callee may.
#include "difftest.h"
#include "ts/cTSResourceFactoryForIGZSerializable.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "vt_pairs.h"

#include <cstdint>
#include <string>
#include <cstring>
#include <vector>

namespace {

using Factory = cTSResourceFactoryForIGZSerializable;
using Adapters = cTSResourceFactoryForIGZSerializableAdapters;

struct Fake { void *const *vt; uint32_t id; uint32_t refs; };

struct Config {
    bool created, asked, serializable, stream, transferred;
};
Config gCfg;
std::vector<uint32_t> gLog;
Fake gDirector, gCom, gRecord, gResource, gSerializable, gStream;
uint32_t gKey[3];

uint32_t Answer(bool value) { return 0x51ab1e00u | uint32_t(value); }

uint32_t __fastcall AddRefFake(Fake *self, void *) { gLog.push_back(0x100 + self->id); return ++self->refs; }
uint32_t __fastcall ReleaseFake(Fake *self, void *) { gLog.push_back(0x200 + self->id); return --self->refs; }

void Give(Fake &object, void **out)
{
    ++object.refs;
    *out = &object;
}

uint32_t __fastcall ResourceQuery(Fake *, void *, uint32_t riid, void **out)
{
    gLog.insert(gLog.end(), {0x10u, riid});
    if (riid == Factory::kIdSerializable) {
        if (gCfg.serializable) Give(gSerializable, out);
        return Answer(gCfg.serializable);
    }
    if (gCfg.asked) Give(gResource, out);
    return Answer(gCfg.asked);
}
uint32_t __fastcall RecordQuery(Fake *, void *, uint32_t riid, void **out)
{
    gLog.insert(gLog.end(), {0x11u, riid});
    if (gCfg.stream) Give(gStream, out);
    return Answer(gCfg.stream);
}
void *__fastcall RecordKey(Fake *, void *) { gLog.push_back(0x12); return gKey; }
uint32_t __fastcall SerialWrite(Fake *, void *, Fake *stream)
{
    gLog.insert(gLog.end(), {0x13u, stream->id});
    return Answer(gCfg.transferred);
}
uint32_t __fastcall SerialRead(Fake *, void *, Fake *stream)
{
    gLog.insert(gLog.end(), {0x14u, stream->id});
    return Answer(gCfg.transferred);
}
uint32_t __fastcall ClassObject(Fake *, void *, uint32_t classId, uint32_t iid, void **out)
{
    gLog.insert(gLog.end(), {0x15u, classId, iid});
    if (gCfg.created) Give(gResource, out);
    return Answer(gCfg.created);
}
Fake *__fastcall DirectorCom(Fake *, void *) { return &gCom; }

void *P(auto *function) { return reinterpret_cast<void *>(function); }
void *gDirectorVT[13], *gComVT[4], *gRecordVT[4], *gResourceVT[3], *gSerialVT[5], *gStreamVT[3];

class Fixture {
public:
    explicit Fixture(difftest::Context &ctx) : mCtx(ctx)
    {
        gDirectorVT[12] = P(&DirectorCom);
        gComVT[3] = P(&ClassObject);
        gRecordVT[0] = P(&RecordQuery);
        gRecordVT[3] = P(&RecordKey);
        gResourceVT[0] = P(&ResourceQuery);
        gSerialVT[3] = P(&SerialWrite);
        gSerialVT[4] = P(&SerialRead);
        for (void **table : {gResourceVT, gSerialVT, gStreamVT, gRecordVT}) {
            table[1] = P(&AddRefFake);
            table[2] = P(&ReleaseFake);
        }
        mDirector = *ctx.image.At<void *>(0x10c9390);
        mGuard = *ctx.image.At<int32_t>(0x10c93f4);
        *ctx.image.At<void *>(0x10c9390) = gDirectorVT;
        *ctx.image.At<int32_t>(0x10c93f4) = INT32_MIN;
    }
    ~Fixture()
    {
        *mCtx.image.At<void *>(0x10c9390) = mDirector;
        *mCtx.image.At<int32_t>(0x10c93f4) = mGuard;
    }

private:
    difftest::Context &mCtx;
    void *mDirector;
    int32_t mGuard;
};

void Reset(uint32_t seed)
{
    gCfg = {(seed & 1) != 0, (seed & 2) != 0, (seed & 4) != 0, (seed & 8) != 0, (seed & 16) != 0};
    gLog.clear();
    gCom = {gComVT, 1, 1};
    gRecord = {gRecordVT, 2, 1};
    gResource = {gResourceVT, 3, 1};
    gSerializable = {gSerialVT, 4, 1};
    gStream = {gStreamVT, 5, 1};
    gKey[0] = 0xabc00000u + seed;
    gKey[1] = 7;
    gKey[2] = 9;
}

Factory *Make(difftest::Context &ctx, int side)
{
    return side ? Factory::Create() : ctx.Original<Factory *(__cdecl *)()>(0x1f6740)();
}

std::vector<uint32_t> Finish(bool result, void *out)
{
    std::vector<uint32_t> state = gLog;
    state.insert(state.end(), {uint32_t(result), out == nullptr ? 0u : static_cast<Fake *>(out)->id, gResource.refs,
                               gSerializable.refs, gStream.refs});
    return state;
}

ifaces::cIGZPersistDBRecord *Record() { return reinterpret_cast<ifaces::cIGZPersistDBRecord *>(&gRecord); }
cIGZUnknown *Unknown(Fake &fake) { return reinterpret_cast<cIGZUnknown *>(&fake); }

template <typename Run> void Compare(difftest::Context &ctx, const char *what, Run run)
{
    const Fixture fixture(ctx);
    for (uint32_t seed = 0; seed < 64; ++seed) {
        std::vector<uint32_t> state[2];
        for (int side = 0; side < 2; ++side) {
            Reset(seed);
            Factory *factory = Make(ctx, side);
            state[side] = run(side, factory, seed);
            ::operator delete(factory);
        }
        if (state[0] != state[1]) ctx.Fail("%s differs, seed %u", what, seed);
        ++ctx.cases;
    }
}

} // namespace

DIFF_TEST(GenericFactory_CreateInstance, 0x1f6310)
{
    using Fn = bool(__thiscall *)(Factory *, ifaces::cIGZPersistDBRecord *, uint32_t, void **, uint32_t, uint32_t);
    Compare(ctx, "CreateInstance", [&](int side, Factory *factory, uint32_t seed) {
        void *out = nullptr;
        const bool result = side ? factory->CreateInstance(Record(), 0x7000 + seed, &out, 1, 2)
                                 : ctx.Original<Fn>(0x1f6310)(factory, Record(), 0x7000 + seed, &out, 1, 2);
        return Finish(result, out);
    });
}

DIFF_TEST(GenericFactory_CreateInstanceByType, 0x1f63f0)
{
    using Fn = bool(__thiscall *)(Factory *, uint32_t, uint32_t, void **, uint32_t, uint32_t);
    Compare(ctx, "CreateInstanceByType", [&](int side, Factory *factory, uint32_t seed) {
        void *out = nullptr;
        const bool result = side ? factory->CreateInstanceByType(0x600 + seed, 0x7000 + seed, &out, 1, 2)
                                 : ctx.Original<Fn>(0x1f63f0)(factory, 0x600 + seed, 0x7000 + seed, &out, 1, 2);
        return Finish(result, out);
    });
}

DIFF_TEST(GenericFactory_CreateInstanceByType3, 0x1f63d0)
{
    using Fn = bool(__thiscall *)(Factory *, uint32_t, uint32_t, void **);
    Compare(ctx, "CreateInstanceByType3", [&](int side, Factory *factory, uint32_t seed) {
        void *out = nullptr;
        const bool result = side ? factory->CreateInstanceByType3(0x600 + seed, 0x7000 + seed, &out)
                                 : ctx.Original<Fn>(0x1f63d0)(factory, 0x600 + seed, 0x7000 + seed, &out);
        return Finish(result, out);
    });
}

DIFF_TEST(GenericFactory_Read, 0x1f6cf0)
{
    using Fn = bool(__thiscall *)(Factory *, cIGZUnknown *, cIGZUnknown *);
    Compare(ctx, "Read", [&](int side, Factory *factory, uint32_t) {
        const bool result = side ? factory->Read(Unknown(gResource), Unknown(gRecord))
                                 : ctx.Original<Fn>(0x1f6cf0)(factory, Unknown(gResource), Unknown(gRecord));
        return Finish(result, nullptr);
    });
}

DIFF_TEST(GenericFactory_Write, 0x1f6f30)
{
    using Fn = bool(__thiscall *)(Factory *, cIGZUnknown *, cIGZUnknown *);
    Compare(ctx, "Write", [&](int side, Factory *factory, uint32_t) {
        const bool result = side ? factory->Write(Unknown(gResource), Unknown(gRecord))
                                 : ctx.Original<Fn>(0x1f6f30)(factory, Unknown(gResource), Unknown(gRecord));
        return Finish(result, nullptr);
    });
}

// The folded slots (0-2 and 8), through each side's own table: the game's bodies against ours.
DIFF_TEST(GenericFactory_FoldedSlots, 0x1f6740)
{
    Compare(ctx, "folded slots", [&](int, Factory *factory, uint32_t seed) {
        const uint32_t ids[] = {1, Factory::kIdFactory, Factory::kClassId, 0};
        void *out = nullptr;
        factory->mRefCount = seed % 3;
        const bool queried = factory->QueryInterface(ids[seed % 4], &out);
        const uint32_t added = factory->AddRef();
        const uint32_t released = factory->mRefCount > 1 ? factory->Release() : 0;
        const bool gaveSelf = out == factory;
        out = nullptr;
        const bool made = factory->CreateInstance3(Record(), 0x7000, &out);
        std::vector<uint32_t> state = Finish(made, out);
        state.insert(state.end(), {uint32_t(queried), uint32_t(gaveSelf), added, released, factory->mRefCount});
        return state;
    });
}

DIFF_TEST(GenericFactory_DeletingDestructor, 0x1f6180)
{
    for (uint32_t flags = 0; flags < 2; ++flags) {
        uint32_t frees_[2];
        for (int side = 0; side < 2; ++side) {
            Factory *factory = Make(ctx, side);
            factory->mRefCount = 5;
            difftest::FreeRecorder frees;
            if (!side)
                ctx.Original<Factory *(__thiscall *)(Factory *, uint32_t)>(0x1f6180)(factory, flags);
            else if (flags)
                delete factory;
            else
                factory->~Factory();
            frees.Stop();
            frees_[side] = frees.Count();
            if (!flags) {
                const void *table = *reinterpret_cast<void *const *>(factory);
                if (!vtpair::IsTableOf(table, side ? vtpair::Side::Ours : vtpair::Side::Original, Factory::kVTable))
                    ctx.Fail("destructor left another vtable, side %d", side);
                ::operator delete(factory);
            }
        }
        if (frees_[0] != frees_[1]) ctx.Fail("deleting destructor differs, flags %u", flags);
        ++ctx.cases;
    }
}

namespace {

void __fastcall Trapped(void *, void *) { __debugbreak(); }

// Gives the factory a copy of our vtable with `slot` trapped: an adapter that dispatched through its own slot (in game,
// back into its own hook) would reach the trap.
struct TrappedSlot {
    void *table[10];
    TrappedSlot(Factory *factory, int slot)
    {
        std::memcpy(table, *reinterpret_cast<void ***>(factory), sizeof(table));
        table[slot] = P(&Trapped);
        *reinterpret_cast<void ***>(factory) = table;
    }
};

} // namespace

// The hooks' entry points against the originals.
DIFF_TEST(GenericFactory_Adapters, 0x1f6310)
{
    using Make5 = bool(__thiscall *)(Factory *, ifaces::cIGZPersistDBRecord *, uint32_t, void **, uint32_t, uint32_t);
    using ByType5 = bool(__thiscall *)(Factory *, uint32_t, uint32_t, void **, uint32_t, uint32_t);
    using ByType3 = bool(__thiscall *)(Factory *, uint32_t, uint32_t, void **);
    using Transfer = bool(__thiscall *)(Factory *, cIGZUnknown *, cIGZUnknown *);
    Compare(ctx, "CreateInstance adapter", [&](int side, Factory *factory, uint32_t seed) {
        void *out = nullptr;
        bool result;
        if (side) {
            const TrappedSlot trap(factory, 3);
            result = Adapters::CreateInstance(factory, nullptr, Record(), 0x7000 + seed, &out, 1, 2);
        } else {
            result = ctx.Original<Make5>(0x1f6310)(factory, Record(), 0x7000 + seed, &out, 1, 2);
        }
        return Finish(result, out);
    });
    Compare(ctx, "CreateInstanceByType adapter", [&](int side, Factory *factory, uint32_t seed) {
        void *out = nullptr;
        bool result;
        if (side) {
            const TrappedSlot trap(factory, 4);
            result = Adapters::CreateInstanceByType(factory, nullptr, 0x600 + seed, 0x7000 + seed, &out, 1, 2);
        } else {
            result = ctx.Original<ByType5>(0x1f63f0)(factory, 0x600 + seed, 0x7000 + seed, &out, 1, 2);
        }
        return Finish(result, out);
    });
    Compare(ctx, "CreateInstanceByType3 adapter", [&](int side, Factory *factory, uint32_t seed) {
        void *out = nullptr;
        bool result;
        if (side) {
            const TrappedSlot trap(factory, 9);
            result = Adapters::CreateInstanceByType3(factory, nullptr, 0x600 + seed, 0x7000 + seed, &out);
        } else {
            result = ctx.Original<ByType3>(0x1f63d0)(factory, 0x600 + seed, 0x7000 + seed, &out);
        }
        return Finish(result, out);
    });
    Compare(ctx, "Read adapter", [&](int side, Factory *factory, uint32_t) {
        bool result;
        if (side) {
            const TrappedSlot trap(factory, 5);
            result = Adapters::Read(factory, nullptr, Unknown(gResource), Unknown(gRecord));
        } else {
            result = ctx.Original<Transfer>(0x1f6cf0)(factory, Unknown(gResource), Unknown(gRecord));
        }
        return Finish(result, nullptr);
    });
    Compare(ctx, "Write adapter", [&](int side, Factory *factory, uint32_t) {
        bool result;
        if (side) {
            const TrappedSlot trap(factory, 6);
            result = Adapters::Write(factory, nullptr, Unknown(gResource), Unknown(gRecord));
        } else {
            result = ctx.Original<Transfer>(0x1f6f30)(factory, Unknown(gResource), Unknown(gRecord));
        }
        return Finish(result, nullptr);
    });
    for (uint32_t flags = 0; flags < 4; ++flags) {
        uint32_t state[2][2];
        for (int side = 0; side < 2; ++side) {
            Factory *factory = Make(ctx, side);
            difftest::FreeRecorder frees;
            Factory *returned;
            if (side) {
                const TrappedSlot trap(factory, 7);
                returned = Adapters::DeletingDestructor(factory, nullptr, flags);
            } else {
                returned = ctx.Original<Factory *(__thiscall *)(Factory *, uint32_t)>(0x1f6180)(factory, flags);
            }
            frees.Stop();
            state[side][0] = frees.Count();
            state[side][1] = uint32_t(returned == factory);
            if (!(flags & 1)) ::operator delete(factory);
        }
        if (state[0][0] != state[1][0] || state[0][1] != state[1][1]) ctx.Fail("deleting destructor adapter differs, flags %u", flags);
        ++ctx.cases;
    }
}
