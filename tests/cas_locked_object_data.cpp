// Differential tests for nTSCASCore::cTSCASLockedObjectData and LockedObjectKey (src/cas/cTSCASLockedObjectData.cpp): how a
// worn mesh hangs on a Sim's face, and its stream form. See cas_data_fixture.h for how the two sides run.
//
// Narrowings:
// - 0xcfdc40 (constructor, also via 0xcff0d0): mCategory (+0x18) and mSubtype (+0x1c) are not compared: the original ctor
//   stores (0xcfdc79-0xcfdc8e) skip both, ours zeroes them (// DEVIATION(init): in the header). Every user sets them before
//   reading them: the builder 0xcff2e0 and Read.
// - 0xd017c0 (Read): the padding in a LockedPointAnchor (+0x2 is stale stack; +0x9 is zeroed by movq at 0xd01c7b) is not
//   compared.
// - 0xd017c0 and 0xd020f0 (Read): the stream holds as much as its counts say; after a short read (e.g. 0xd01815, 0xd020fb)
//   the original goes on with whatever its locals held.
#include "cas_locked_object_fixture.h"

#include <new>

namespace {

using namespace casdata;

template <uint32_t kOffset> const void *OurLockedTable()
{
    static const uint32_t kFaces[] = {0, 4};
    return shape::Ours<cTSCASLockedObjectData>(kFaces).face[kOffset / 4];
}
const vtpair::Entry kLockedPairs[] = {
    {"nTSCASCore::cTSCASLockedObjectData", cTSCASLockedObjectData::kVTable, &OurLockedTable<0>},
    {"nTSCASCore::cTSCASLockedObjectData+4", cTSCASLockedObjectData::kSerializableVTable, &OurLockedTable<4>},
};
REGISTER_VT_PAIRS(kLockedPairs);

void PutKey(InStream &stream, std::mt19937 &rng)
{
    for (int i = 0; i < 4; ++i) stream.Put(uint32_t(rng()));
}
void PutPoints(InStream &stream, std::mt19937 &rng)
{
    const uint32_t count = rng() % 5;
    stream.Put(count);
    for (uint32_t i = 0; i < count * 3; ++i) stream.Put(float(int(rng() % 2001) - 1000) / 16.0f);
}

} // namespace

// The constructor 0xcfded0, Write 0xd04900 and Read 0xd020f0 of the key.
DIFF_TEST(LockedObjectKey_StreamForm, 0xcfded0)
{
    Heap heap(ctx);
    Compare(ctx, "key constructor", 0, [&](int side) {
        alignas(LockedObjectKey) uint8_t block[sizeof(LockedObjectKey)];
        std::memset(block, 0xcd, sizeof(block));
        void *const made = side ? static_cast<void *>(new (block) LockedObjectKey)
                                : ctx.Original<void *(__thiscall *)(void *)>(0xcfded0)(block);
        Ev(made == block);
        LogWornBy(*reinterpret_cast<LockedObjectKey *>(block));
    });
    for (uint32_t seed = 0; seed < 50; ++seed) {
        Compare(ctx, "key", seed, [&](int side) {
            std::mt19937 rng(seed);
            LockedObjectKey key;
            FillKey(key, rng);
            OutStream out;
            auto *const outFace = reinterpret_cast<ifaces::cIGZOStream *>(static_cast<cIGZOStream *>(&out));
            Ev(side ? key.Write(outFace) : ctx.Original<bool(__thiscall *)(void *, void *)>(0xd04900)(&key, outFace));
            InStream in;
            for (int i = 0; i < 17; ++i) in.Put(uint32_t(rng()));
            auto *const inFace = reinterpret_cast<ifaces::cIGZIStream *>(static_cast<cIGZIStream *>(&in));
            Ev(side ? key.Read(inFace) : ctx.Original<bool(__thiscall *)(void *, void *)>(0xd020f0)(&key, inFace));
            Ev(uint32_t(in.at));
            LogWornBy(key);
        });
    }
}

// Create 0xcff0d0 with the constructor 0xcfdc40; Release 0xd02250 (+4 thunk 0xd0226d), the deleting destructor 0xcfe6f0 and
// the destructor 0xcfe260 it calls, on objects that hold something.
DIFF_TEST(CASLockedObjectData_Lifetime, 0xcff0d0)
{
    static const SlotRva kSlots[] = {
        {0, 0xd01760}, {1, 0xcfe740}, {2, 0xd02250},  {3, 0xcff140},  {4, 0xd022a0},  {5, 0x7108a0},  {6, 0x9317b0},
        {7, 0x142860}, {8, 0xd022c0}, {9, 0xd02280}, {10, 0xd02290}, {11, 0x475440}, {12, 0xcfe6f0},
    };
    static const SlotRva kSerializableSlots[] = {
        {0, 0xd017b0}, {1, 0xcfe74e}, {2, 0xd0226d}, {3, 0xd04410}, {4, 0xd017c0}, {5, 0xcff130},
    };
    CheckSlots(ctx, cTSCASLockedObjectData::kVTable, kSlots);
    CheckSlots(ctx, cTSCASLockedObjectData::kSerializableVTable, kSerializableSlots);

    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 16; ++seed) {
        Compare(ctx, "Release", seed, [&](int side) {
            std::mt19937 rng(seed);
            cTSCASLockedObjectData *const data = Make(ctx, side);
            LogLocked(data, side, true);
            Fill(data, rng);
            data->mRefCount = seed % 4;
            uint8_t *const face = reinterpret_cast<uint8_t *>(data) + (seed / 4 % 2) * 4;
            uint32_t left = 0;
            do {
                left = CallSlot<uint32_t>(face, 2);
                Ev(left);
            } while (left != 0);
        });
    }
    Compare(ctx, "constructor and destructor", 0, [&](int side) {
        std::mt19937 rng(5);
        void *const block = ::operator new(sizeof(cTSCASLockedObjectData));
        std::memset(block, 0xcd, sizeof(cTSCASLockedObjectData));
        auto *const data = static_cast<cTSCASLockedObjectData *>(block);
        if (side) ::new (block) cTSCASLockedObjectData;
        else ctx.Original<void *(__thiscall *)(void *)>(0xcfdc40)(block);
        LogLocked(data, side, true);
        Fill(data, rng);
        if (side) data->cTSCASLockedObjectData::~cTSCASLockedObjectData();
        else ctx.Original<void(__thiscall *)(void *)>(0xcfe260)(block);
        ::operator delete(block);
    });
    Compare(ctx, "deleting destructor", 0, [&](int side) {
        std::mt19937 rng(6);
        cTSCASLockedObjectData *const data = Make(ctx, side);
        Fill(data, rng);
        Ev(CallSlot<void *>(data, 12, 0u) == data);
        ::operator delete(data);
        CallSlot<void *>(Make(ctx, side), 12, 1u);
    });
}

// QueryInterface 0xd01760 and AddRef 0xcfe740 on both faces (+4 thunks 0xd017b0 and 0xcfe74e), the class id 0xcff130.
DIFF_TEST(CASLockedObjectData_QueryInterface, 0xd01760)
{
    Heap heap(ctx);
    for (const uint32_t offset : {0u, 4u}) {
        for (const uint32_t riid : {1u, 0x456b8f1du, 0x11db585bu, 0xe4fda3d4u, 0u, 0x11db585au, 0xffffffffu}) {
            Compare(ctx, "QueryInterface", riid + offset, [&](int side) {
                cTSCASLockedObjectData *const data = Make(ctx, side);
                uint8_t *const object = reinterpret_cast<uint8_t *>(data);
                Ev(CallSlot<uint32_t>(object + offset, 1));
                void *out = nullptr;
                Ev(CallSlot<bool>(object + offset, 0, riid, &out));
                Ev(out ? uint32_t(static_cast<uint8_t *>(out) - object) : ~0u);
                Ev(CallSlot<uint32_t>(object + 4, 5));
                Ev(data->mRefCount);
                data->mRefCount = 1;
                CallSlot<uint32_t>(data, 2);
            });
        }
    }
}

// 0xcff140, 0xd022a0, 0xd022c0, 0xd02280, 0xd02290 and the folded getters.
DIFF_TEST(CASLockedObjectData_ResourceKey, 0xcff140)
{
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 50; ++seed) {
        Compare(ctx, "resource key", seed, [&](int side) {
            std::mt19937 rng(seed);
            cTSCASLockedObjectData *const data = Make(ctx, side);
            Fill(data, rng);
            data->mRefCount = 1 + seed;
            for (const unsigned slot : {5u, 6u, 7u, 11u}) Ev(CallSlot<uint32_t>(data, slot));
            cGZPersistResourceKey copy{};
            Ev(CallSlot<cGZPersistResourceKey *>(data, 3, &copy) == &copy);
            LogKey(copy);
            const cGZPersistResourceKey key = RandomKey(rng);
            Ev(CallSlot<bool>(data, 4, &key));
            LogLocked(data, side);
            for (const unsigned slot : {8u, 9u, 10u}) {
                Ev(CallSlot<bool>(data, slot, uint32_t(rng())));
                LogLocked(data, side);
            }
            data->mRefCount = 1;
            CallSlot<uint32_t>(data, 2);
        });
    }
}

DIFF_TEST(CASLockedObjectData_Write, 0xd04410)
{
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Compare(ctx, "Write", seed, [&](int side) {
            std::mt19937 rng(seed);
            cTSCASLockedObjectData *const data = Make(ctx, side);
            Fill(data, rng);
            OutStream stream;
            Ev(CallSlot<bool>(reinterpret_cast<uint8_t *>(data) + 4, 3, static_cast<cIGZOStream *>(&stream)));
            LogLocked(data, side);
            CallSlot<uint32_t>(data, 2);
        });
    }
}

// Versions 0 to 5 and any, over an object that holds something already; coat colours that come twice.
DIFF_TEST(CASLockedObjectData_Read, 0xd017c0)
{
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 700; ++seed) {
        Compare(ctx, "Read", seed, [&](int side) {
            std::mt19937 rng(seed);
            cTSCASLockedObjectData *const data = Make(ctx, side);
            if (rng() % 4) Fill(data, rng);
            else data->mCategory = data->mSubtype = data->mRefCount = 1;

            const uint32_t version = seed % 7 == 6 ? rng() : seed % 7;
            InStream stream;
            stream.Put(version);
            stream.Put(rng() % 2 ? uint32_t(rng()) : 1u << rng() % 16); // category bits
            stream.Put(uint32_t(rng()));
            for (int i = 0; i < 17; ++i) stream.Put(uint32_t(rng()));
            PutKey(stream, rng);
            const uint32_t materials = rng() % 4;
            stream.Put(materials);
            for (uint32_t i = 0; i < materials; ++i) stream.PutText(RandomText(rng)).PutText(RandomText(rng));
            PutPoints(stream, rng);
            PutPoints(stream, rng);
            const uint32_t ids = rng() % 5;
            stream.Put(ids);
            for (uint32_t i = 0; i < ids; ++i) stream.Put(uint32_t(rng()));
            const uint32_t anchors = rng() % 5;
            stream.Put(anchors);
            for (uint32_t i = 0; i < anchors; ++i) PutKey(stream, rng); // four words, wider than the fields
            if (version >= 2) {
                const uint32_t links = rng() % 5;
                stream.Put(links);
                for (uint32_t i = 0; i < links * 2; ++i) stream.Put(uint32_t(rng()));
            }
            const uint32_t coatColors = rng() % 4;
            stream.Put(coatColors);
            for (uint32_t i = 0; i < coatColors; ++i) {
                stream.Put(int32_t(rng() % 4) - 1);
                const uint32_t count = rng() % 3;
                stream.Put(count);
                for (uint32_t j = 0; j < count; ++j) {
                    stream.PutText(RandomText(rng));
                    PutKey(stream, rng);
                }
            }

            Ev(CallSlot<bool>(reinterpret_cast<uint8_t *>(data) + 4, 4, static_cast<cIGZIStream *>(&stream)));
            Ev(uint32_t(stream.at));
            LogLocked(data, side);
            CallSlot<uint32_t>(data, 2);
        });
    }
}
