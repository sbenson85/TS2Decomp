// cTSNeighborGeneticDataTable: the slots its vtables share with other classes, and the adjustor thunks of its two other
// faces (lane 261217h). Each side builds its table with its own constructor (0x4f0ac0 / ours) and every call goes through
// that table's own vtables, so the slot order is under test as well as the bodies:
//   +0 (0xdcdf6c): AddRef 0x15e520, IsModified 0x46a260, Count 0x15f390, GetRefCount 0x145770, GetPersistResource 0x3a4f40
//   +4 (0xdcdfc8): thunks 0x4f111e, 0x1f4daf, 0x4f16af; CollectReferenced 0x18a7a0
//   +8 (0xdcdfe4): thunks 0x4f1126, 0x1f4db7, 0x4f16b7, 0x4f1099; GetKey 0x1ebbd0, SetKey 0x1eec50, GetType 0x46390,
//       GetGroup 0x145770, GetInstance 0x149cf0, SetType 0x1eefc0, SetGroup 0x1eeb70, SetInstance 0x1eec40
// The bodies of the class's own slots are tested in ts_neighbor_genetic_data_table.cpp and ..._io.cpp.
#include "sided_object.h"

#include "ts/cTSNeighborGeneticDataTable.h"

#include <iterator>
#include <random>

namespace {

using namespace sided;
using Table = cTSNeighborGeneticDataTable;

constexpr Face kFaces[] = {{0, Table::kVTable}, {4, Table::kContainerVTable}, {8, Table::kPersistVTable}};

Table *Build(int side)
{
    void *const memory = ::operator new(sizeof(Table));
    std::memset(memory, 0, sizeof(Table)); // the padding after mModified is compared below
    if (side == 0) return Game<Table *(__thiscall *)(void *)>(0x4f0ac0)(memory);
    return cTSNeighborGeneticDataTableAdapters::Construct(memory, nullptr);
}

void State(Blob &b, const Table &table)
{
    b.insert(b.end(), {table.mRefCount, table.mKey.type, table.mKey.group, table.mKey.instance, table.mKey.resource,
                       uint32_t(table.mModified), uint32_t(table.mData.size())});
}

} // namespace

// Random runs of calls: every shared slot of the three faces, between the class's own calls that change what they answer.
DIFF_TEST(NeighborGeneticDataTable_SharedSlots, 0x4f1099)
{
    for (uint32_t seed = 0; seed < 256; ++seed) {
        Blob runs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            Blob &b = runs[side];
            Table *const table = Build(side);
            for (const Face &face : kFaces) TableWord(b, side, table, face);
            void *const persist = At(table, 8);
            State(b, *table);
            for (int step = 0; step < 60; ++step) {
                const uint32_t slot = rng() % 18, word = rng();
                b.push_back(slot);
                switch (slot) {
                case 0: b.push_back(CallSlot<uint8_t>(table, 10)); break;
                case 1: CallSlot<void>(table, 11); break; // SetModified
                case 2: b.push_back(CallSlot<uint8_t>(table, 6)); break; // Clear
                case 3: b.push_back(CallSlot<uint8_t>(table, 8, word % 8, static_cast<void *>(nullptr))); break; // Set
                case 4: b.push_back(CallSlot<uint32_t>(table, 13)); break;
                case 5: b.push_back(CallSlot<uint32_t>(table, 18)); break;
                case 6: b.push_back(Where(CallSlot<void *>(table, 21), table, sizeof(Table))); break;
                case 7: b.push_back(CallSlot<uint8_t>(At(table, 4), 3, word)); break;
                case 8: {
                    uint32_t key[4] = {};
                    b.push_back(CallSlot<uint32_t *>(persist, 3, &key[0]) == key);
                    b.insert(b.end(), key, key + 4);
                    break;
                }
                case 9: {
                    const uint32_t key[4] = {word, uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
                    b.push_back(CallSlot<uint8_t>(persist, 4, &key[0]));
                    break;
                }
                case 10: b.push_back(CallSlot<uint32_t>(persist, 5)); break;
                case 11: b.push_back(CallSlot<uint32_t>(persist, 6)); break;
                case 12: b.push_back(CallSlot<uint32_t>(persist, 7)); break;
                case 13: b.push_back(CallSlot<uint8_t>(persist, 8, word)); break;
                case 14: b.push_back(CallSlot<uint8_t>(persist, 9, word)); break;
                case 15: b.push_back(CallSlot<uint8_t>(persist, 10, word)); break;
                case 16: b.push_back(CallSlot<uint32_t>(persist, 11)); break;
                case 17: b.push_back(CallSlot<uint32_t>(At(table, word % 3 * 4), 1)); break; // AddRef through a face
                }
                State(b, *table);
            }
            table->mRefCount = 1;
            difftest::FreeRecorder rec;
            b.push_back(CallSlot<uint32_t>(At(table, seed % 3 * 4), 2));
            rec.Stop();
            b.push_back(rec.Freed(table));
            FreedSizes(b, rec);
        }
        ++ctx.cases;
        if (runs[0] != runs[1]) ctx.Fail("seed %u differs", seed);
    }
}

// QueryInterface, AddRef and Release through each face: which face comes out, and the count.
DIFF_TEST(NeighborGeneticDataTable_FaceThunks, 0x4f111e)
{
    const uint32_t ids[] = {0, 1, Table::kIid, Table::kClassId, 0x456b8f1d, 0x8db5bf48, 0xe4fda3d4, 0xffffffff};
    for (const Face &face : kFaces) {
        for (uint32_t i = 0; i < std::size(ids) * 3; ++i) {
            Blob runs[2];
            for (int side = 0; side < 2; ++side) {
                Blob &b = runs[side];
                Table *const table = Build(side);
                table->mRefCount = 1 + i / uint32_t(std::size(ids));
                void *out = reinterpret_cast<void *>(uintptr_t(kUntouched));
                b.push_back(CallSlot<uint8_t>(At(table, face.offset), 0, ids[i % std::size(ids)], &out));
                b.push_back(Where(out, table, sizeof(Table)));
                State(b, *table);
                b.push_back(CallSlot<uint32_t>(At(table, face.offset), 1));
                while (table->mRefCount > 1) b.push_back(CallSlot<uint32_t>(At(table, face.offset), 2));
                difftest::FreeRecorder rec;
                b.push_back(CallSlot<uint32_t>(At(table, face.offset), 2));
                rec.Stop();
                b.push_back(rec.Freed(table));
            }
            ++ctx.cases;
            if (runs[0] != runs[1]) ctx.Fail("face +%x, case %u differs", face.offset, i);
        }
    }
}
