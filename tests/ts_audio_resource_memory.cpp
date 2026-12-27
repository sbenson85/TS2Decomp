// Differential tests for the sounds kept in memory (lane 261224a, src/audio/cTSAudioResourceMemory.h).
//
// AudioResourceMemoryBuffer_Run: a buffer built by the original's constructor (0x23b4a8, vtable 0xdacd3c) and one by ours,
// loaded from a record that logs what it is asked (0x21b2e2), or from a key through the fakes of the persist system
// (0x21b203), then read and written (0x22e98a, 0x22e593) around both ends of its bytes, and released.
//
// AudioResourceMemoryRecord_Run: a record over such a buffer (0x22b41e, vtables 0xdaac1c / 0xdaad18 / 0xdaad70 / 0xdaadd4)
// driven through its own vtables: the record's slots and the ones of the faces at +4, +0x20 and +0x30, up to the Release.
//
// Compared: every answer, the bytes read, the buffer's bytes, both objects' words and the blocks left on the heap.
//
// Narrowed:
// 0x22e98a, 0x22e593: reading or writing no bytes at the end of the buffer throws on both sides (0x22e9aa, 0x22e5b6); that both
//   throw is what is compared.
#include "audio/cTSAudioResourceMemory.h"

#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey

#include <cstring>
#include <random>
#include <stdexcept>
#include <vector>

namespace audiomemory_test {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using Buffer = cTSAudioResourceMemoryBuffer;
using Record = cTSAudioResourceMemorySerialRecord;

const void *OwnBufferTable()
{
    const Buffer sample;
    return reinterpret_cast<const void *>(uintptr_t(shape::Word(&sample, 0)));
}
template <uint32_t Offset> const void *OwnRecordTable()
{
    const Record sample(nullptr);
    return reinterpret_cast<const void *>(uintptr_t(shape::Word(&sample, Offset)));
}
const vtpair::Entry kPairs[] = {
    {"cTSAudioResourceMemoryBuffer", Buffer::kVTable, &OwnBufferTable},
    {"cTSAudioResourceMemorySerialRecord", Record::kVTable, &OwnRecordTable<0>},
    {"cTSAudioResourceMemorySerialRecord +4", Record::kRecordVTable, &OwnRecordTable<4>},
    {"cTSAudioResourceMemorySerialRecord +0x20", Record::kOStreamVTable, &OwnRecordTable<0x20>},
    {"cTSAudioResourceMemorySerialRecord +0x30", Record::kIStreamVTable, &OwnRecordTable<0x30>},
};
REGISTER_VT_PAIRS(kPairs);

template <class R, class... A> R CallSlot(void *object, uint32_t slot, A... arguments)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(object))[slot])(object, arguments...);
}
uint32_t Word(const void *object, uint32_t offset) { return shape::Word(object, offset); }

enum : unsigned { kPersist, kManager, kSegment, kRecord, kFakeCount };

// The record a buffer is loaded from: `bytes` of data.
std::vector<uint8_t> gBytes;
bool gReads; // GetFieldVoid works

uint32_t RecordQuery(Obj *self, uint32_t *a)
{
    if (a[0] != 0x5af3cd35 && a[0] != cGZPersistDBSerialRecord::kIdSerial) return 0;
    if (!self->ret[0]) return 0;
    ++self->refs;
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[1]))) = self;
    return 1;
}
uint32_t RecordRead(Obj *, uint32_t *a)
{
    Ev(a[1]);
    if (!gReads) return 0;
    if (a[1]) std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gBytes.data(), a[1]);
    return 1;
}
uint32_t FindSegment(Obj *self, uint32_t *a)
{
    for (int i = 0; i < 4; ++i) Ev(reinterpret_cast<const uint32_t *>(uintptr_t(a[0]))[i]);
    if (!self->ret[34]) return 0;
    ++F(kSegment).refs;
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[1]))) = &F(kSegment);
    return 1;
}
uint32_t OpenRecord(Obj *self, uint32_t *a)
{
    for (int i = 0; i < 4; ++i) Ev(reinterpret_cast<const uint32_t *>(uintptr_t(a[0]))[i]);
    if (!self->ret[22]) return 0;
    ++F(kRecord).refs;
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[1]))) = &F(kRecord);
    return 1;
}

// The record is one object for its two faces here: slot 6 is the persist record's Close, 27 and 52 the serial record's.
void MakeFakes(std::mt19937 &rng)
{
    svcfx::ResetAll();
    gBytes.resize(rng() % 6 == 0 ? 0 : 1 + rng() % 60);
    for (uint8_t &byte : gBytes) byte = uint8_t(rng());
    gReads = rng() % 10 != 0;
    F(kPersist).Set(3, "", &F(kManager));
    F(kManager).Set(34, "xx", rng() % 6 ? 1 : 0, &FindSegment);
    F(kSegment).Set(22, "xxd", rng() % 6 ? 1 : 0, &OpenRecord);
    F(kRecord).Set(0, "dx", rng() % 6 ? 1 : 0, &RecordQuery);
    F(kRecord).Set(6, "", 1);
    F(kRecord).Set(27, "xd", 0, &RecordRead);
    F(kRecord).Set(52, "", uint32_t(gBytes.size()));
}

Buffer *BuildBuffer(const difftest::Context &ctx, bool ours)
{
    void *const block = ::operator new(sizeof(Buffer));
    std::memset(block, 0xc5, sizeof(Buffer));
    if (ours) return ::new (block) Buffer;
    return static_cast<Buffer *>(ctx.Original<void *(__thiscall *)(void *)>(0x23b4a8)(block));
}
void DumpBuffer(Blob &b, const Buffer *buffer, bool ours)
{
    b.push_back(vtpair::IsTableOf(Word(buffer, 0), ours ? vtpair::Side::Ours : vtpair::Side::Original, Buffer::kVTable));
    b.push_back(Word(buffer, 4));
    b.push_back(Word(buffer, 0xc) - Word(buffer, 8));
    b.push_back(Word(buffer, 0x14));
    const auto *const data = reinterpret_cast<const uint8_t *>(uintptr_t(Word(buffer, 8)));
    for (uint32_t i = 0; i < Word(buffer, 0xc) - Word(buffer, 8); ++i) b.push_back(data[i]);
}
bool Load(const difftest::Context &ctx, Buffer *buffer, cIGZUnknown *record, bool ours)
{
    if (ours) return buffer->Load(record);
    return ctx.Original<bool(__thiscall *)(void *, void *)>(0x21b2e2)(buffer, record);
}

void RunBuffer(const difftest::Context &ctx, Blob &b, uint32_t seed, bool ours)
{
    std::mt19937 rng(seed);
    MakeFakes(rng);
    svcfx::Globals globals;
    globals.SetWord(0x10faf6c, rng() % 10 ? svcfx::P(&F(kPersist)) : 0);
    globals.SetWord(0x10c9378, 0);
    Buffer *const buffer = BuildBuffer(ctx, ours);
    DumpBuffer(b, buffer, ours);
    b.push_back(CallSlot<uint32_t>(buffer, 1));
    for (uint32_t i = 0; i < 12; ++i) {
        const uint32_t operation = rng() % 9, a = rng();
        b.push_back(0xf0000000u | operation);
        const uint32_t size = Word(buffer, 0x14);
        uint8_t bytes[80];
        for (uint32_t w = 0; w < sizeof(bytes); ++w) bytes[w] = uint8_t(a + w * 5);
        const uint32_t offset = a % (size + 2);
        const uint32_t count = (a >> 8) % 3 ? (size - offset < 70 ? size - offset : 0) + (a >> 11) % 2 : (a >> 8) % 70;
        switch (operation) {
        case 0: b.push_back(Load(ctx, buffer, a % 8 ? reinterpret_cast<cIGZUnknown *>(&F(kRecord)) : nullptr, ours)); break;
        case 1: case 2: {
            const cGZPersistResourceKey key{a, rng(), rng(), rng()};
            b.push_back(ours ? buffer->Load(key) : ctx.Original<bool(__thiscall *)(void *, const void *)>(0x21b203)(buffer, &key));
            break;
        }
        case 3: case 4: case 5: case 6:
            try {
                if (operation < 5) {
                    b.push_back(ours ? buffer->Read(bytes, offset, count)
                                     : ctx.Original<bool(__thiscall *)(void *, void *, uint32_t, uint32_t)>(0x22e98a)(
                                           buffer, bytes, offset, count));
                    for (const uint8_t byte : bytes) b.push_back(byte);
                } else {
                    b.push_back(ours ? buffer->Write(bytes, offset, count)
                                     : ctx.Original<bool(__thiscall *)(void *, const void *, uint32_t, uint32_t)>(0x22e593)(
                                           buffer, bytes, offset, count));
                }
            } catch (...) {
                b.push_back(0xe0000000u);
            }
            break;
        case 7: {
            void *found = nullptr;
            static const uint32_t kIids[] = {1, 0, 0x287fb697, 2};
            const bool ok = CallSlot<bool>(buffer, 0, kIids[a % 4], &found);
            b.push_back(ok);
            b.push_back(found == buffer);
            if (ok) b.push_back(CallSlot<uint32_t>(buffer, 2));
            break;
        }
        default: // the bytes of a load that failed are whatever the heap had
            break;
        }
        // A record that can't be read leaves the bytes it made room for zero on both sides.
        DumpBuffer(b, buffer, ours);
    }
    b.push_back(CallSlot<uint32_t>(buffer, 2));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::CaptureFakes(b);
}

constexpr uint32_t kFaces[] = {4, 0x20, 0x30};
constexpr uint32_t kFaceTables[] = {Record::kRecordVTable, Record::kOStreamVTable, Record::kIStreamVTable};

void DumpRecord(Blob &b, const void *record, const void *buffer, bool ours)
{
    const auto side = ours ? vtpair::Side::Ours : vtpair::Side::Original;
    b.push_back(vtpair::IsTableOf(Word(record, 0), side, Record::kVTable));
    for (int f = 0; f < 3; ++f) b.push_back(vtpair::IsTableOf(Word(record, kFaces[f]), side, kFaceTables[f]));
    for (uint32_t offset = 8; offset < 0x50; offset += 4) {
        if (offset == 0x20 || offset == 0x30) continue;
        if (offset == 0x44) b.push_back(Word(record, offset) == svcfx::P(buffer) && buffer ? 1 : Word(record, offset) ? 2 : 0);
        else if (offset == 0x40) b.push_back(Word(record, offset) & 0xff); // mSkipByteSwap; the rest isn't written
        else b.push_back(Word(record, offset));
    }
}

void RunRecord(const difftest::Context &ctx, Blob &b, uint32_t seed, bool ours)
{
    std::mt19937 rng(seed);
    MakeFakes(rng);
    gReads = true;
    F(kRecord).ret[0] = 1;
    Buffer *const buffer = rng() % 12 ? BuildBuffer(ctx, ours) : nullptr;
    if (buffer) {
        CallSlot<uint32_t>(buffer, 1);
        Load(ctx, buffer, reinterpret_cast<cIGZUnknown *>(&F(kRecord)), ours);
    }
    void *const block = ::operator new(sizeof(Record));
    std::memset(block, 0xc5, sizeof(Record));
    cIGZPersistDBSerialRecord *const record =
        ours ? ::new (block) Record(buffer)
             : static_cast<cIGZPersistDBSerialRecord *>(ctx.Original<void *(__thiscall *)(void *, void *)>(0x22b41e)(block, buffer));
    DumpRecord(b, record, buffer, ours);
    b.push_back(record->AddRef());
    auto *const base = record->AsPersistDBRecord();
    b.push_back(svcfx::P(base) - svcfx::P(record));

    for (uint32_t i = 0; i < 24; ++i) {
        const uint32_t operation = rng() % 17, a = rng();
        b.push_back(0xf0000000u | operation);
        uint8_t bytes[80];
        for (uint32_t w = 0; w < sizeof(bytes); ++w) bytes[w] = uint8_t(a + w * 5);
        const uint32_t size = record->GetSize(), position = record->GetPosition();
        const uint32_t count = a % 4 == 0 ? size - position + (a >> 8) % 2 : (a >> 8) % 20;
        const int32_t offset = static_cast<int32_t>((a >> 8) % 25) - 12;
        try {
            switch (operation) {
            case 0: case 1: b.push_back(record->GetFieldVoid(bytes, count)); break;
            case 2: b.push_back(record->SetFieldVoid(bytes, count)); break;
            case 3: b.push_back(size), b.push_back(position); break;
            case 4: b.push_back(record->SetSize(a)); break;
            case 5: b.push_back(record->SeekAbsolute(a % (size + 2))); break;
            case 6: b.push_back(record->SeekRelative(offset)); break;
            case 7: b.push_back(base->ReadBytes(bytes, count) & 0xff); break; // 0x22c8bc sets al only
            case 8: b.push_back(base->WriteBytes(bytes, count) & 0xff); break; // 0x22e68e
            case 9: b.push_back(base->GetSize()), b.push_back(base->GetPosition()); break;
            case 10: b.push_back(base->SetSize(a)); break;
            case 11: b.push_back(base->SeekAbsolute(a % (size + 2))); break;
            case 12: b.push_back(base->SeekRelative(offset)); break;
            case 13: b.push_back(record->GetFieldUint32Array(reinterpret_cast<uint32_t *>(bytes), 1 + a % 3)); break;
            case 14: b.push_back(record->SetFieldUint16(uint16_t(a))); break;
            case 15: {
                void *found = nullptr;
                static const uint32_t kIids[] = {1, cGZPersistDBSerialRecord::kIdSerial, 2};
                const bool ok = record->QueryInterface(kIids[a % 3], &found);
                b.push_back(ok);
                b.push_back(ok ? svcfx::P(found) - svcfx::P(record) : 0);
                if (ok) b.push_back(record->Release());
                break;
            }
            default: { // the streams' raw read and write (their slot 17): the record's
                void *const stream = reinterpret_cast<uint8_t *>(record) + kFaces[1 + a % 2];
                b.push_back(CallSlot<uint32_t>(stream, 17, static_cast<void *>(bytes), count) & 0xff);
                break;
            }
            }
        } catch (...) {
            b.push_back(0xe0000000u);
        }
        for (const uint8_t byte : bytes) b.push_back(byte);
        DumpRecord(b, record, buffer, ours);
        if (buffer) DumpBuffer(b, buffer, ours);
    }
    // Let go, or deleted through one of its other faces.
    if (const uint32_t face = rng() % 6; face < 3) {
        constexpr uint32_t kDeletingDestructorSlots[] = {19, 21, 21};
        CallSlot<void *>(reinterpret_cast<uint8_t *>(record) + kFaces[face], kDeletingDestructorSlots[face], 1u);
    } else {
        b.push_back(record->Release());
    }
    if (buffer) b.push_back(CallSlot<uint32_t>(buffer, 2));
}

template <class Run> void Compare(difftest::Context &ctx, const char *name, uint32_t seeds, Run &&run)
{
    Blob first; // what is made once stays: the vtables the pairs are read from, the exceptions' state
    run(ctx, first, 1, false);
    run(ctx, first, 1, true);
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            blobs[side].reserve(0x8000);
            const difftest::AllocationCounter counter;
            run(ctx, blobs[side], seed, side == 1);
            blobs[side].push_back(uint32_t(counter.Blocks()));
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, blobs[0], blobs[1], name, seed)) return;
    }
}

} // namespace audiomemory_test

using namespace audiomemory_test;

DIFF_TEST(AudioResourceMemoryBuffer_Run, 0x21b2e2)
{
    // Also reached: 0x23b4a8 (constructor), 0x23b4ce / 0x23b4f1 (destructor), 0x21b203, 0x22e98a, 0x22e593.
    svcfx::AllocatorScope allocator;
    Compare(ctx, "AudioResourceMemoryBuffer_Run", 4000, &RunBuffer);
}

DIFF_TEST(AudioResourceMemoryRecord_Run, 0x22b41e)
{
    // Also reached: 0x22b69c, 0x22b7ad, 0x22c876, 0x22c8bc, 0x22e648, 0x22e68e, 0x22ca1e, 0x22ca2a, 0x22ca16, 0x22e5fa, 0x22e61a,
    // 0x22e622, 0x22e640, and the thunks 0x22b703, 0x22b70b and 0x22b713 of the deleting destructor.
    svcfx::AllocatorScope allocator;
    Compare(ctx, "AudioResourceMemoryRecord_Run", 4000, &RunRecord);
}
