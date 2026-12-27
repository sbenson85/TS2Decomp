#pragma once
// Shared by tests/ts_simulator_lua_*.cpp: a package of script resources: the persist system, a segment, its records and their
// streams, as objects with a table of the slots the code under test uses. Any other slot ends the run.
#include "ts_lua_fixture.h"

#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZString.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace luasim {

inline void __fastcall UnexpectedSlot(void *object, void *)
{
    std::fprintf(stderr, "a slot no fake has was called (object %p, side %d); log ends: %s\n", object, int(gSide), gLog.empty() ? "" : gLog.back().c_str());
    std::abort();
}

// A table of `N` slots: the given ones (code of __fastcall functions with an unused edx), and UnexpectedSlot.
template <unsigned N> struct SlotTable {
    void *slots[N];
    SlotTable(std::initializer_list<std::pair<unsigned, void *>> given)
    {
        for (void *&slot : slots) slot = shape::CodeOf(&UnexpectedSlot);
        for (const auto &[slot, code] : given) slots[slot] = code;
    }
};

// What every fake starts with. The counts are only logged by LogCount: when an object is held longer than another is each
// side's own affair, that it is let go of is not.
struct FakeObject {
    explicit FakeObject(void *const *table) : table(table) {}
    void *const *table;
    int count = 0;
    void LogCount(const char *name) const { Log("%s: count %d", name, count); }
    template <class I> I *As() { return reinterpret_cast<I *>(this); }
};
inline uint32_t __fastcall FakeAddRef(FakeObject *self, void *) { return uint32_t(++self->count); }
inline uint32_t __fastcall FakeRelease(FakeObject *self, void *) { return uint32_t(--self->count); }

class ScriptResources;

struct RecordStream : FakeObject {
    RecordStream();
    std::string name;
};

struct Record : FakeObject {
    Record(ScriptResources &, std::string name, std::string text, bool hasStream) : FakeObject(Table()), data(std::move(text)), hasStream(hasStream)
    {
        stream.name = std::move(name);
    }
    static void *const *Table();

    std::string data;
    uint32_t position = 0;
    bool hasStream;
    RecordStream stream;
};

inline bool __fastcall StreamGetUint32(RecordStream *, void *, uint32_t *value)
{
    *value = 0x12345678;
    return true;
}
inline uint8_t __fastcall StreamGetGZStr(RecordStream *self, void *, cIGZString *text)
{
    text->FromChar(self->name.c_str());
    return 1;
}
inline RecordStream::RecordStream() : FakeObject(nullptr)
{
    static const SlotTable<40> slots{{1, shape::CodeOf(&FakeAddRef)}, {2, shape::CodeOf(&FakeRelease)}, {9, shape::CodeOf(&StreamGetUint32)},
                                     {15, shape::CodeOf(&StreamGetGZStr)}};
    table = slots.slots;
}

inline bool __fastcall RecordQueryInterface(Record *self, void *, uint32_t iid, void **out)
{
    const difftest::NotCounted quiet;
    Log("record.QueryInterface(%x)", iid);
    if (!self->hasStream) return false;
    ++self->stream.count;
    *out = &self->stream;
    return true;
}
inline bool __fastcall RecordClose(Record *, void *)
{
    Log("record.Close");
    return true;
}
inline uint32_t __fastcall RecordReadBytes(Record *self, void *, void *buffer, uint32_t size)
{
    Log("record.ReadBytes(%x) at %x", size, self->position);
    std::memcpy(buffer, self->data.data() + self->position, size);
    self->position += size;
    return 1;
}
inline uint32_t __fastcall RecordGetSize(Record *self, void *) { return uint32_t(self->data.size()); }
inline uint32_t __fastcall RecordGetPosition(Record *self, void *) { return self->position; }
inline void *const *Record::Table()
{
    static const SlotTable<19> slots{{0, shape::CodeOf(&RecordQueryInterface)}, {1, shape::CodeOf(&FakeAddRef)}, {2, shape::CodeOf(&FakeRelease)},
                                     {6, shape::CodeOf(&RecordClose)}, {8, shape::CodeOf(&RecordReadBytes)}, {10, shape::CodeOf(&RecordGetSize)},
                                     {12, shape::CodeOf(&RecordGetPosition)}};
    return slots.slots;
}

// The package, and the persist system that finds it. While it lives the service cell 0x10faf6c holds the system.
class ScriptResources {
public:
    explicit ScriptResources(difftest::Context &ctx) : mCell(ctx.image.At<void *>(0x10faf6c)), mSaved(*mCell)
    {
        static const SlotTable<75> system{{1, shape::CodeOf(&FakeAddRef)}, {2, shape::CodeOf(&FakeRelease)}, {3, shape::CodeOf(&GetResourceManager)},
                                          {18, shape::CodeOf(&HasSegmentForFile)}, {21, shape::CodeOf(&OpenSegmentFromValues)}};
        static const SlotTable<60> manager{{39, shape::CodeOf(&ManagerOpenRecord)}};
        static const SlotTable<60> segment{{1, shape::CodeOf(&FakeAddRef)}, {2, shape::CodeOf(&FakeRelease)},
                                           {19, shape::CodeOf(&GetResourceKeyList)}, {22, shape::CodeOf(&SegmentOpenRecord)}};
        mSystem.table = system.slots;
        mManager.table = manager.slots;
        mSegment.table = segment.slots;
        *mCell = &mSystem;
    }
    ~ScriptResources() { *mCell = mSaved; }
    ScriptResources(const ScriptResources &) = delete;
    ScriptResources &operator=(const ScriptResources &) = delete;

    void Add(const cGZPersistResourceKey &key, const char *name, std::string text)
    {
        mEntries.push_back({key, std::make_unique<Record>(*this, name, std::move(text), true)});
    }
    // Starts a side's run.
    void Begin()
    {
        for (Entry &entry : mEntries) entry.record->count = entry.record->stream.count = 0;
        mSegment.count = 0;
    }
    cIGZPersistDBSegment *Segment() { return mSegment.As<cIGZPersistDBSegment>(); }
    // The references left of the objects handed out.
    void LogOpen() const
    {
        const difftest::NotCounted quiet;
        for (const Entry &entry : mEntries)
            Log("%x: record %d, stream %d", entry.key.instance, entry.record->count, entry.record->stream.count);
        mSegment.LogCount("segment");
    }

    uint32_t streamless = 0;       // the instance whose record is no stream
    std::string packageDirectory;  // where the package is; empty for nowhere
    bool packageOpens = true;
    FakeObject *segmentInstead = nullptr; // what the package opens as, when set

private:
    struct Entry {
        cGZPersistResourceKey key;
        std::unique_ptr<Record> record;
    };
    struct Part : FakeObject {
        explicit Part(ScriptResources &owner) : FakeObject(nullptr), owner(owner) {}
        ScriptResources &owner;
    };

    bool Open(const char *from, const cGZPersistResourceKey &key, FakeObject **out, uint32_t mode)
    {
        const difftest::NotCounted quiet;
        Log("%s.OpenRecord(%x %x %x %x, %u)", from, key.type, key.group, key.instance, key.resource, mode);
        for (Entry &entry : mEntries) {
            if (std::memcmp(&entry.key, &key, sizeof key) != 0) continue;
            entry.record->position = 0;
            entry.record->hasStream = key.instance != streamless;
            ++entry.record->count;
            *out = entry.record.get();
            return true;
        }
        return false;
    }
    static bool __fastcall SegmentOpenRecord(Part *self, void *, const cGZPersistResourceKey &key, FakeObject **out, uint32_t mode)
    {
        return self->owner.Open("segment", key, out, mode);
    }
    static uint8_t __fastcall ManagerOpenRecord(Part *self, void *, const cGZPersistResourceKey &key, FakeObject **out, uint32_t mode)
    {
        return self->owner.Open("manager", key, out, mode);
    }
    static uint32_t __fastcall GetResourceKeyList(Part *self, void *, cIGZPersistResourceKeyList *list, cIGZPersistResourceKeyFilter *filter)
    {
        // The list's block is the caller's to free: counted.
        for (const Entry &entry : self->owner.mEntries) {
            const bool included = filter->IsKeyIncluded(&entry.key.type);
            Log("key %x %x: %d", entry.key.type, entry.key.instance, included);
            if (included) list->push_back(entry.key);
        }
        return uint32_t(list->size());
    }
    static void *__fastcall GetResourceManager(Part *self, void *) { return &self->owner.mManager; }
    static uint8_t __fastcall HasSegmentForFile(Part *self, void *, const cIGZString *directory, const cIGZString *package, uint32_t mode)
    {
        const difftest::NotCounted quiet;
        Log("HasSegmentForFile(%s, %s, %u)", directory->ToChar(), package->ToChar(), mode);
        return self->owner.packageDirectory == directory->ToChar();
    }
    static uint8_t __fastcall OpenSegmentFromValues(Part *self, void *, uint32_t iid, FakeObject **out, uint32_t mode, const char *folder,
                                                    const char *fileName, uint32_t a, uint32_t b)
    {
        const difftest::NotCounted quiet;
        Log("OpenSegmentFromValues(%x, %u, %s, %s, %u, %u)", iid, mode, folder, fileName, a, b);
        if (!self->owner.packageOpens) return 0;
        FakeObject *const segment = self->owner.segmentInstead ? self->owner.segmentInstead : &self->owner.mSegment;
        ++segment->count;
        *out = segment;
        return 1;
    }

    void **mCell;
    void *mSaved;
    Part mSystem{*this}, mManager{*this}, mSegment{*this};
    std::vector<Entry> mEntries;
};

} // namespace luasim
