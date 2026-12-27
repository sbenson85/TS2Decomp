// cTSLotCatalogEntry differential tests. Side 0 is an entry carrying the game's vtables (virtual calls run game code),
// side 1 is our class, side 2 the hook adapter on a game-built entry. The lot record and picture objects are counted
// fakes that log AddRef / Release / GetName.
#include "difftest.h"
#include "free_recorder.h"
#include "ts/cTSLotCatalog.h"

#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using Entry = cTSLotCatalogEntry;
using Face = cITSLotCatalogEntry;
using EA = cTSLotCatalogEntryAdapters;
using Log = std::vector<uint32_t>;

struct Counted : cIGZUnknown {
    Log *log = nullptr;
    uint32_t id = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { log->push_back(0x100 + id); return 2; }
    uint32_t Release() override { log->push_back(0x200 + id); return 1; }
};

// The entry only counts its family (AddRef/Release are the cIGZUnknown slots of cITSFamily too).
cITSFamily *AsFamily(cIGZUnknown *object) { return reinterpret_cast<cITSFamily *>(object); }

// A lot record that only has to count and to give a name; GetName is its slot 19.
cIGZString *const kName = reinterpret_cast<cIGZString *>(uintptr_t(0x12340));
struct Record : cTSBaseLotInfo {
    Log *log = nullptr;
    uint32_t AddRef() override { log->push_back(0x100); return 2; }
    uint32_t Release() override { log->push_back(0x200); return 1; }
    cIGZString *GetName() override { log->push_back(0x300); return kName; }
};

Entry *Build(difftest::Context &ctx, bool ours)
{
    void *memory = ::operator new(sizeof(Entry));
    Entry *entry = ::new (memory) Entry;
    if (!ours) {
        const uint32_t base = uint32_t(reinterpret_cast<uintptr_t>(ctx.image.At<void>(Entry::kOriginalVTable)));
        const uint32_t face = uint32_t(reinterpret_cast<uintptr_t>(ctx.image.At<void>(Entry::kOriginalEntryVTable)));
        std::memcpy(memory, &base, 4);
        std::memcpy(static_cast<uint8_t *>(memory) + 8, &face, 4);
    }
    return entry;
}

} // namespace

DIFF_TEST(LotCatalogEntry_QueryInterface, 0x4c66f0)
{
    const uint32_t ids[] = {Entry::kInterfaceId, 1u, Entry::kInterfaceId + 1, 0u, cTSBaseLotInfo::kInterfaceId};
    for (uint32_t riid : ids) {
        for (int null = 0; null < 2; ++null) {
            Log logs[3];
            for (int side = 0; side < 3; ++side) {
                Entry *entry = Build(ctx, side == 1);
                void *out = reinterpret_cast<void *>(uintptr_t(0x55));
                void **p = null ? nullptr : &out;
                bool result;
                if (side == 0)
                    result = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x4c66f0)(entry, riid, p);
                else if (side == 1)
                    result = entry->QueryInterface(riid, p);
                else
                    result = EA::QueryInterface(entry, nullptr, riid, p);
                uint32_t which = 3;
                if (out == static_cast<void *>(entry)) which = 1;
                if (out == static_cast<void *>(static_cast<Face *>(entry))) which = 2;
                if (!out) which = 0;
                logs[side] = {uint32_t(result), which, entry->mRefCount};
                ::operator delete(entry);
            }
            ++ctx.cases;
            if (logs[0] != logs[1] || logs[0] != logs[2]) ctx.Fail("QueryInterface differs");
        }
    }
    // Through the entry face: the adjustor thunk 0x4c672f.
    for (uint32_t riid : ids) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            Entry *entry = Build(ctx, side == 1);
            void *out = nullptr;
            const bool result = static_cast<Face *>(entry)->QueryInterface(riid, &out);
            const uint32_t at = out ? uint32_t(static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(entry)) : 0xffffu;
            logs[side] = {uint32_t(result), at, entry->mRefCount};
            ::operator delete(entry);
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) ctx.Fail("QueryInterface through the face differs for %08x", riid);
    }
}

DIFF_TEST(LotCatalogEntry_Destroy, 0x4c1190)
{
    // Every combination of held references, with and without the delete flag.
    for (uint32_t held = 0; held < 16; ++held) {
        for (uint32_t flags = 0; flags < 2; ++flags) {
            Log logs[3];
            for (int side = 0; side < 3; ++side) {
                Log &log = logs[side];
                Record record;
                record.log = &log;
                Counted others[3];
                for (uint32_t i = 0; i < 3; ++i) others[i].log = &log, others[i].id = i + 1;
                Entry *entry = Build(ctx, side == 1);
                if (held & 1) entry->Entry::SetBaseLotInfo(&record);
                if (held & 2) entry->Entry::SetFamily(AsFamily(&others[0]));
                if (held & 4) entry->Entry::SetPicture(&others[1]);
                if (held & 8) entry->Entry::SetThumbnail(&others[2]);
                difftest::FreeRecorder frees;
                if (side == 0)
                    ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x4c1190)(entry, flags);
                else if (side == 1) {
                    if (flags)
                        delete entry;
                    else
                        entry->~Entry();
                } else
                    EA::DeletingDestructor(entry, nullptr, flags);
                frees.Stop();
                log.push_back(frees.Freed(entry));
                if (!flags) ::operator delete(entry);
            }
            ++ctx.cases;
            if (logs[0] != logs[1] || logs[0] != logs[2]) ctx.Fail("Destroy differs");
        }
    }
}

// Also runs, through each side's vtable, the bodies shared with other classes: SetIndex 0x1489e0, SetFamily 0x4c7e30,
// SetPicture 0x4b8d20, GetSortRank 0x450f70.
DIFF_TEST(LotCatalogEntry_Slots, 0x229fb0)
{
    // Every setter then getter in turn, replacing references (including with themselves and with null).
    for (uint32_t seed = 0; seed < 40; ++seed) {
        Log logs[3];
        for (int side = 0; side < 3; ++side) {
            Log &log = logs[side];
            Record records[2];
            Counted others[2];
            for (int i = 0; i < 2; ++i) records[i].log = &log, others[i].log = &log, others[i].id = i + 1;
            Entry *entry = Build(ctx, side == 1);
            Face *face = entry;
            // The catalogue writes these two before anything reads them; start every side from the same values.
            face->SetIndex(0);
            face->SetLotId(0);
            std::mt19937 r(seed);
            for (int step = 0; step < 60; ++step) {
                const uint32_t pick = r() % 3, value = r();
                cITSBaseLotInfo *info = pick < 2 ? &records[pick] : nullptr;
                cIGZUnknown *other = pick < 2 ? &others[pick] : nullptr;
                switch (r() % 7) {
                case 0: face->SetIndex(int32_t(value)); break;
                case 1: face->SetBaseLotInfo(info); break;
                case 2: face->SetFamily(AsFamily(other)); break;
                case 3: face->SetPicture(other); break;
                case 4: face->SetValue(int32_t(value)), face->SetLotId(~value); break;
                case 5: face->SetThumbnail(other); break;
                default:
                    if (side == 0)
                        ctx.Original<void(__thiscall *)(void *, uint16_t)>(0x229fb0)(face, uint16_t(value));
                    else if (side == 1)
                        face->SetSortRank(uint16_t(value));
                    else
                        EA::SetSortRank(face, nullptr, uint16_t(value));
                }
                log.insert(log.end(), {uint32_t(face->GetIndex()), face->GetLotId(), uint32_t(face->GetValue()), face->GetSortRank()});
                auto which = [&](const void *p) {
                    for (uint32_t i = 0; i < 2; ++i)
                        if (p == static_cast<cITSBaseLotInfo *>(&records[i]) || p == &others[i]) return i + 1;
                    return p ? 9u : 0u;
                };
                log.insert(log.end(), {which(face->GetBaseLotInfo()), which(face->GetFamily()), which(face->GetPicture()),
                                       which(face->GetThumbnail())});
                if (face->GetBaseLotInfo()) {
                    cIGZString *name;
                    if (side == 0)
                        name = ctx.Original<cIGZString *(__thiscall *)(void *)>(0x4c3d20)(face);
                    else if (side == 1)
                        name = face->GetName();
                    else
                        name = EA::GetName(face, nullptr);
                    log.push_back(name == kName);
                }
            }
            entry->Entry::~Entry(); // drops the references still held (logged alike on every side)
            ::operator delete(entry);
        }
        ++ctx.cases;
        if (logs[0] != logs[1] || logs[0] != logs[2]) ctx.Fail("Slots differs");
    }
}
