// cTSPersistSystem::SetKeyedObject (slot 63 of the ITS face, 0x1e5200; src/ts/cTSPersistSystem.cpp): the keyed-object
// table (+0x248) takes a counted reference for a key. The table is the game's own (constructor 0x1d8a50, the setter's
// try_emplace 0x1d75b0 on both sides), pre-filled alike on each side by the original setter; the objects are probes
// (tests/slot_probe.h) whose AddRef / Release (slots 1, 2) log. Compared: the AddRef / Release calls and the table
// afterwards (its size, then each node's key and object, in list order). Our side runs the hooked adapter. The tables'
// nodes are not freed (a few hundred 16-byte nodes): the game has no free-standing destructor for the table alone.
#include "difftest.h"
#include "slot_probe.h"
#include "gz/cGZPersistResourceManager.h"
#include "ts/cTSPersistSystem.h"

#include <cstring>
#include <random>
#include <vector>

namespace {
constexpr uint32_t kItsFace = 0xa8; // the ITS face within the object (the original's `this`)
constexpr uint32_t kTable = 0x248;  // the keyed-object table within the object

// The table's contents: its size, then (key, which probe or 0xff) per node in list order.
std::vector<uint32_t> TableSummary(const uint8_t *object, const probe::Object *objects)
{
    cGZPersistHashMap table;
    std::memcpy(&table, object + kTable, sizeof(table));
    std::vector<uint32_t> s{table.size};
    for (cGZPersistListNode *n = table.head->next; n != table.head; n = n->next) {
        uint32_t which = 0xff;
        for (uint32_t i = 0; i < 3; ++i)
            if (n->value == uint32_t(uintptr_t(&objects[i]))) which = i;
        if (n->value == 0) which = 0xfe;
        s.insert(s.end(), {n->key, which});
    }
    return s;
}
} // namespace

DIFF_TEST(TSPersistSystem_SetKeyedObject, 0x1e5200)
{
    using SetFn = void(__thiscall *)(void *, uint32_t, void *);
    using BuildFn = void(__thiscall *)(void *);
    auto orig = ctx.Original<SetFn>(0x1e5200);
    auto build = ctx.Original<BuildFn>(0x1d8a50);
    probe::Table table;
    table.Set<1, 0>();
    table.Set<2, 0>();
    probe::Object objects[3] = {{table.slots, {}}, {table.slots, {}}, {table.slots, {}}};
    std::vector<uint8_t> blocks[2] = {std::vector<uint8_t>(sizeof(cTSPersistSystem)), std::vector<uint8_t>(sizeof(cTSPersistSystem))};
    std::mt19937 rng(0x1e5200);
    for (int i = 0; i < 400; ++i) {
        // Up to three keys already set (some to null), then one set: an existing key or a new one, to null, to the
        // object it holds, or to another.
        const unsigned filled = rng() % 4;
        uint32_t keys[3], held[3];
        for (unsigned k = 0; k < 3; ++k) {
            keys[k] = rng() % 2 ? 100u + k : rng();
            held[k] = rng() % 4;
        }
        const uint32_t key = rng() % 3 ? keys[rng() % 3] : rng();
        const unsigned pick = rng() % 4; // 3: null
        std::vector<uint32_t> logs[2], after[2];
        for (int side = 0; side < 2; ++side) {
            uint8_t *object = blocks[side].data();
            std::memset(object, 0, blocks[side].size());
            build(object + kTable);
            for (unsigned k = 0; k < filled; ++k) orig(object + kItsFace, keys[k], held[k] < 3 ? &objects[held[k]] : nullptr);
            void *next = pick < 3 ? &objects[pick] : nullptr;
            probe::Reset(i);
            if (side == 0) orig(object + kItsFace, key, next);
            else cTSPersistSystemAdapters::SetKeyedObject(reinterpret_cast<cITSPersistSystem *>(object + kItsFace), nullptr, key, next);
            logs[side] = probe::Log();
            after[side] = TableSummary(object, objects);
        }
        ++ctx.cases;
        if (logs[0] != logs[1] || after[0] != after[1])
            ctx.Fail("SetKeyedObject case %d (key 0x%x, object %u): original %zu log words, table %zu words; ours %zu, %zu", i,
                     key, pick, logs[0].size(), after[0].size(), logs[1].size(), after[1].size());
    }
}
