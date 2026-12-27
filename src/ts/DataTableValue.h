#pragma once
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <utility>

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

// DataTableValue and DataTableMap: the cells and the tables of cTSDataTables (src/ts/cTSDataTables.h). RVAs 1.18.0.187; /O2.
//
// A value is a tag byte and a payload word (8 bytes): a float, a signed or unsigned integer, a flag, a pooled string
// (the common system's string pool: equal text is one pointer) or a table of values (a DataTableMap held by pointer, in
// the pool at 0x10fc590). A table maps values to values; the key is any value (the game uses strings). The original names
// were lost with the symbols (the tag set is the stream format of cTSDataTables::Write): these names are ours.

class DataTableValue;
class cGenericDataTableContainer;

// The table's hash: the payload word itself, so a string key hashes by its pooled pointer (0xb62690); a nested table hashes
// by its size, `size * 5 + 5`. The bucket is `hash & mask`, as MSVC's unordered containers do with any user hash.
struct DataTableHash {
    size_t operator()(const DataTableValue &value) const;
};
struct DataTableEqual {
    bool operator()(const DataTableValue &a, const DataTableValue &b) const;
};

using DataTableMap = std::unordered_map<DataTableValue, DataTableValue, DataTableHash, DataTableEqual,
                                         GZServiceAllocator<std::pair<const DataTableValue, DataTableValue>>>;

class DataTableValue {
public:
    enum Kind : uint8_t {
        kFloat = 0,
        kInt = 1,
        kUint = 2, // what a new value starts as (payload 0)
        kBool = 3,
        kString = 4,
        kTable = 5,
    };

    DataTableValue() : mKind(kUint), mPayload(0) {}         // 0xb61fd0
    explicit DataTableValue(int32_t value) : mKind(kInt), mPayload(static_cast<uint32_t>(value)) {} // 0xb61fa0
    explicit DataTableValue(const char *text) : DataTableValue() { SetString(text); } // 0xb61fb0
    DataTableValue(const DataTableValue &other) : DataTableValue() { Assign(other); } // 0xb61f80
    // ORIGINAL-BUG: assigning a table cell to itself frees the table before copying from it (use after free) in the
    // original; ours skips self-assignment. No caller does it, and the test leaves it out.
    DataTableValue &operator=(const DataTableValue &other) // 0xb624c0
    {
        if (this != &other) Assign(other);
        return *this;
    }
    ~DataTableValue() { Clear(); } // 0xb62340

    // The setters destroy the old content first, then take the new one.
    void SetFloat(float value);              // 0xb638e0
    void SetInt(int32_t value);              // 0xb63900
    void SetUint(uint32_t value);            // 0xb63b80
    void SetBool(bool value);                // 0xb638c0
    // Precondition (as in the original): the argument of SetString / SetTable does not point into this value's own old payload.
    void SetString(const char *text);        // 0xb63920: the pool's copy of the text, counted up
    void SetTable(const DataTableMap *table); // 0xb63950: a table of its own, a copy of this one (empty for null)

    // Release a pooled string or free a nested table; the value is a zero unsigned again. 0xb62740
    void Clear();

    Kind GetKind() const { return static_cast<Kind>(mKind); }
    // 0xb62840: a float as it is, an integer converted; anything else 0.
    float AsFloat() const;
    // 0xb62890: an integer as it is, a float rounded to the nearest; anything else 0.
    int32_t AsInt() const;
    // The low byte of the payload (the flag of a boolean; the other kinds give a byte of their word).
    uint8_t AsFlagByte() const { return static_cast<uint8_t>(mPayload.u); }
    const char *GetString() const { return mPayload.text; }
    const cGenericDataTableContainer *GetTable() const { return mPayload.table; }

    // 0xb624e0: the same kind and the same payload word; strings compare their text (when both are set), tables their
    // contents (0xb61a60).
    bool Equals(const DataTableValue &other) const;
    // 0xb62690 (DataTableHash).
    size_t Hash() const;

    // 0xb63c10 / 0xb63340: the stream format (a tag byte, then the payload; a table as its entry count and the entries).
    bool Write(ifaces::cIGZOStream *out) const;
    bool Read(ifaces::cIGZIStream *in);

private:
    void Assign(const DataTableValue &other); // the setter of the other's kind (the original's helper takes register arguments)

    uint8_t mKind; // +0
    union Payload {
        uint32_t u;
        int32_t i;
        float f;
        const char *text;
        cGenericDataTableContainer *table;
        constexpr Payload(uint32_t word = 0) : u(word) {}
    } mPayload; // +4
};
static_assert(sizeof(DataTableValue) == 8, "tag, payload");

static_assert(sizeof(DataTableMap) == 0x20, "the table's hash map");

// 0xb63eb0 / 0xb63540: a table's stream form, an entry count and then each key and its value.
bool WriteDataTableMap(const DataTableMap &table, ifaces::cIGZOStream *out);
bool ReadDataTableMap(DataTableMap &table, ifaces::cIGZIStream *in);

// The nested table of a value: a DataTableMap taken from the pool of 0x20-byte blocks (the game's allocator at 0x10fc590).
class cGenericDataTableContainer : public DataTableMap {
public:
    static void *operator new(size_t size);
    static void operator delete(void *block, size_t size);
};
static_assert(sizeof(cGenericDataTableContainer) == 0x20, "the pool's block size");

// The RVA hooks' entry points for the value's old functions (src/hook/tables/cTSDataTables.cpp): the game's code keeps
// values of its own on the stack and in its tables. Original calling convention (this in ecx, the arguments on the stack,
// the callee cleaning up); constructors return the object.
struct DataTableValueAdapters {
    using Self = DataTableValue;
    static Self *__fastcall Construct(Self *self, void *);                               // 0xb61fd0
    static Self *__fastcall ConstructInt(Self *self, void *, int32_t value);             // 0xb61fa0
    static Self *__fastcall ConstructString(Self *self, void *, const char *text);       // 0xb61fb0
    static Self *__fastcall ConstructCopy(Self *self, void *, const Self *other);        // 0xb61f80
    static Self *__fastcall Assign(Self *self, void *, const Self *other);               // 0xb624c0
    static void __fastcall Destruct(Self *self, void *);                                 // 0xb62340
    static float __fastcall AsFloat(const Self *self, void *);                           // 0xb62840
    static int32_t __fastcall AsInt(const Self *self, void *);                           // 0xb62890
    static void __fastcall SetFloat(Self *self, void *, float value);                    // 0xb638e0
    static void __fastcall SetInt(Self *self, void *, int32_t value);                    // 0xb63900
    static void __fastcall SetUint(Self *self, void *, uint32_t value);                  // 0xb63b80
    static void __fastcall SetBool(Self *self, void *, uint32_t value);                  // 0xb638c0
    static void __fastcall SetString(Self *self, void *, const char *text);              // 0xb63920
    static void __fastcall SetTable(Self *self, void *, const DataTableMap *table);      // 0xb63950
    static bool __fastcall Equals(const Self *self, void *, const Self *other);          // 0xb624e0
    static size_t __fastcall Hash(const void *functor, void *, const Self *value);       // 0xb62690
    // The stream helpers are cTSDataTables members in the original (this unused), (stream, value-or-entries), callee cleans 8.
    static bool __fastcall Write(const void *, void *, ifaces::cIGZOStream *out, const Self *value);                // 0xb63c10
    static bool __fastcall Read(const void *, void *, ifaces::cIGZIStream *in, Self *value);                        // 0xb63340
    static bool __fastcall WriteEntries(const void *, void *, ifaces::cIGZOStream *out, const DataTableMap *table); // 0xb63eb0
    static bool __fastcall ReadEntries(const void *, void *, ifaces::cIGZIStream *in, DataTableMap *table);         // 0xb63540
};
