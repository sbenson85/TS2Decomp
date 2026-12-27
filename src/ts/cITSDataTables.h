#pragma once
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cIGZSerializable.h"
#include "gz/cIGZString.h"
#include "ts/DataTableValue.h"
#include "ts/cITSPersistResource.h"

#include <cstdint>
#include <vector>

// cITSDataTables: a neighbour's data tables (RTTI base cITSPersistResource), implemented by cTSDataTables (src/ts/
// cTSDataTables.h; class 0x3053cf74, vtable 0xe88340, 37 slots). A set of tables by number, each with a name and a table
// of values (DataTableValue, src/ts/DataTableValue.h). The slot names are ours; the original's were lost with the symbols.
class cITSDataTables : public cITSPersistResource {
public:
    // A table's entries, walked here through the hash map's node list (the layout of DataTableMap).
    struct EntryNode {
        EntryNode *mNext;
        EntryNode *mPrevious;
        uint32_t mUnidentified08; // UNKNOWN: the entry's first word, not read by cTSLearnedBehaviors::Collect (0x55cce0)
        uint32_t mBehavior;       // in the learned-behaviour table, the only one read here
        uint32_t mUnidentified10; // UNKNOWN: the entry's third word, not read by cTSLearnedBehaviors::Collect (0x55cce0)
        int32_t mScore;
    };
    static_assert(sizeof(EntryNode) == 0x18);
    struct Entries {
        float mMaxLoadFactor;
        EntryNode *mHead; // the node list's sentinel
    };

    using TableIds = std::vector<int32_t, GZServiceAllocator<int32_t>>;

    virtual void Clear() = 0;                                                    // slot 16 (0xb62830): no tables left
    virtual uint8_t IsEmpty() = 0;                                               // slot 17 (0xb631f0)
    virtual bool AddTable(int32_t table, cIGZString *name) = 0;                  // slot 18 (0xb62960): false if it exists
    virtual bool RemoveTable(int32_t table) = 0;                                 // slot 19 (0xb63700)
    virtual bool ClearTable(int32_t table) = 0;                                  // slot 20 (0xb627a0): no entries left
    virtual bool HasTable(int32_t table) = 0;                                    // slot 21 (0xb63120)
    virtual void GetTableIds(TableIds *out) = 0;                                 // slot 22 (0xb62fb0): appended
    // slot 23 (0xb62eb0): the entries of the table with this number, null when there is no such table.
    virtual const Entries *GetEntries(int32_t table) = 0;
    virtual bool GetTable(int32_t table, DataTableMap *out) = 0;                 // slot 24 (0xb62f00): a copy
    virtual bool SetTable(int32_t table, const DataTableMap *entries) = 0;       // slot 25 (0xb639e0): the entries replaced
    virtual bool GetValue(int32_t table, const DataTableValue &key, DataTableValue *out) = 0; // slot 26 (0xb63090)
    virtual bool SetValue(int32_t table, const DataTableValue &key, const DataTableValue &value) = 0; // slot 27 (0xb63af0)
    virtual bool RemoveEntry(int32_t table, const DataTableValue &key) = 0;      // slot 28 (0xb637b0)
    virtual bool HasEntry(int32_t table, const DataTableValue &key) = 0;         // slot 29 (0xb63170)
    virtual bool GetName(int32_t table, cIGZString *out) = 0;                    // slot 30 (0xb63030)
    virtual bool SetName(int32_t table, cIGZString *name) = 0;                   // slot 31 (0xb63a90)
    virtual float GetFloatValue(int32_t table, const char *key) = 0;             // slot 32 (0xb62b90): the value as a float
    virtual int32_t GetIntValue(int32_t table, const char *key) = 0;             // slot 33 (0xb62c50)
    virtual int32_t GetIntValue2(int32_t table, const char *key) = 0;            // slot 34 (the same body as slot 33)
    virtual uint8_t GetFlagValue(int32_t table, const char *key) = 0;            // slot 35 (0xb62af0): the low payload byte
    virtual cIGZSerializable *GetSerializable() = 0;                             // slot 36 (0x1c04e0): this ? this + 4 : 0
};
