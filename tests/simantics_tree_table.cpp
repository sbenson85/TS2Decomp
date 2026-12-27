// Differential tests for cTSTreeTable (src/simantics/cTSTreeTable.*), in the standalone shape (docs/standalone-shape.md).
//
// The original side's table is built by the original constructor 0x430c40 (game vtables), ours by our constructor. Both are
// called through their own vtable, in the slot where the game's vtable holds the RVA under test (Slot), so a slot-order
// mistake on our side calls the wrong function. Both worlds are built from the same seed. Compared: the result, every
// call that reaches a fake with its arguments, the whole table afterwards (Capture), and the references left on every fake
// once the table is destroyed. The vtable words are the only normalised ones (Capture: the side's own table or not).
//
// Fakes: streams, the DBPF record, rows, the persist system, the framework (its class factory), the object file, the string
// set (a working list of strings and comments) and the TS globals. Pure getters of the fakes are not logged: the two sides
// may ask a row for its index a different number of times. A row made by the table itself is a real cTSTreeTableEntry (the
// original's 0x430f60 on its side), captured by its fields.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "game_allocator.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZString.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "shape.h"
#include "simantics/cTSTreeTable.h"
#include "ts/cTSPersistSystem.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <vector>

extern "C" void *ts2_rva_10cc288; // our TSGlobals() cache (src/rz/Singleton_20ddfb.size.cpp)

namespace {
namespace treetable {

using Blob = std::vector<uint32_t>;
using Table = cTSTreeTable;

uint32_t P(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
template <class F> void *Code(F *function) { return reinterpret_cast<void *>(function); }

template <class R, class... A> R CallSlot(const void *face, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(const void *, A...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}

// The slot of the game's vtable (the table interface's, or the resource face's) that holds `rva`.
unsigned SlotIn(uint32_t vtable, unsigned count, uint32_t rva)
{
    const unsigned slot = shape::SlotOf(vtable, count, rva);
    if (slot == ~0u) {
        std::printf("  no slot holds 0x%x\n", rva);
        std::abort();
    }
    return slot;
}
unsigned Slot(uint32_t rva) { return SlotIn(Table::kVTable, 27, rva); }
unsigned ResourceSlot(uint32_t rva) { return SlotIn(Table::kResourceVTable, 12, rva); }

// ---- the event log ----

enum Event : uint32_t {
    evRelease = 0xE000, evIn, evOut, evOwner, evRecordQuery, evOpenRecord, evRecordName, evRowWrite, evRowSetName,
    evRowSetIndex, evRowClear, evRowDump, evClassObject, evResource, evFileOpen, evSetString, evSetComment, evGetString,
    evCommit, evShowSource, evSetKey, evText,
};
Blob gLog;
void Note(std::initializer_list<uint32_t> words) { gLog.insert(gLog.end(), words); }
void PushText(Blob &out, const char *text, size_t length)
{
    out.push_back(evText);
    out.push_back(uint32_t(length));
    for (size_t i = 0; i < length; ++i) out.push_back(uint8_t(text[i]));
}
void NoteText(const cIGZString *text) { PushText(gLog, text->ToChar(), text->Strlen()); }

// ---- counted fakes ----

struct Fake {
    void **vt;
    uint32_t id;
    int32_t refs = 0;
};
bool gNoteReleases; // for the destructor's order
uint32_t __fastcall FakeAddRef(Fake *self, void *) { return uint32_t(++self->refs); }
uint32_t __fastcall FakeRelease(Fake *self, void *)
{
    if (gNoteReleases) Note({evRelease, self->id});
    return uint32_t(--self->refs);
}

// What the fakes answer, set per case.
struct World {
    std::vector<uint32_t> narrow, wide; // the input stream's 16-bit and 32-bit values, in order; zeros when they run out
    size_t narrowAt = 0, wideAt = 0;
    std::string streamName, recordName; // GetGZStr's and the record's fixed-size name
    uint32_t streamError = 0;
    uint32_t goodQueries = ~0u; // how many of the record's QueryInterface calls succeed
    uint32_t recordKey[4] = {};
    uint32_t group = 0, openError = 0, commitError = 0;
    uint32_t resources = ~0u; // bit n: the persist system finds the n-th string set it is asked for
    uint32_t resourceCalls = 0;
    bool debugging = false, hasTree = false;
    std::string treeName;
    std::vector<std::string> strings, comments;
    uint32_t commentReads = 0;
} gWorld;

void *gInVT[24], *gOutVT[24], *gRecordVT[4], *gPersistVT[6], *gFrameworkVT[4], *gFileVT[24], *gSetVT[34], *gResourceVT[5],
    *gGlobalsVT[33], *gRowVT[93], *gTreeVT[3];
Fake gIn{gInVT, 1}, gOut{gOutVT, 2}, gRecord{gRecordVT, 3}, gPersist{gPersistVT, 4}, gFramework{gFrameworkVT, 5},
    gFile{gFileVT, 6}, gSet{gSetVT, 7}, gResource{gResourceVT, 8}, gGlobals{gGlobalsVT, 9}, gTree{gTreeVT, 10};
Fake *const kFakes[] = {&gIn, &gOut, &gRecord, &gPersist, &gFramework, &gFile, &gSet, &gResource, &gGlobals, &gTree};

// ---- the streams ----

void *gOwner; // the stream's metadata variant, counted
void *__fastcall StreamSetOwner(Fake *self, void *, void *variant)
{
    CallSlot<uint32_t>(variant, 1);
    Note({evOwner, self->id, CallSlot<uint32_t>(variant, 3), *CallSlot<const uint32_t *>(variant, 78)});
    if (gOwner) CallSlot<uint32_t>(gOwner, 2);
    gOwner = variant;
    return variant;
}
void *__fastcall StreamGetOwner(Fake *, void *) { return gOwner; }
uint8_t __fastcall StreamError(Fake *, void *) { return uint8_t(gWorld.streamError); }

template <int S, class T> uint8_t __fastcall InGet(Fake *, void *, T *out)
{
    std::vector<uint32_t> &script = sizeof(T) == 4 ? gWorld.wide : gWorld.narrow;
    size_t &at = sizeof(T) == 4 ? gWorld.wideAt : gWorld.narrowAt;
    const uint32_t value = at < script.size() ? script[at] : 0;
    ++at;
    Note({evIn, S, value});
    std::memcpy(out, &value, sizeof(T));
    return 1;
}
uint8_t __fastcall InString(Fake *, void *, cIGZString *out)
{
    Note({evIn, 15});
    out->FromChar(gWorld.streamName.c_str());
    return 1;
}
uint32_t __fastcall InVoid(Fake *, void *, void *data, uint32_t size)
{
    Note({evIn, 17, size});
    std::memset(data, 0, size);
    std::memcpy(data, gWorld.recordName.data(), gWorld.recordName.size());
    return 1;
}
template <int S, class T> uint32_t __fastcall OutSet(Fake *, void *, T value)
{
    uint32_t word = 0;
    std::memcpy(&word, &value, sizeof(T));
    Note({evOut, S, word});
    return 1;
}
uint8_t __fastcall OutChars(Fake *, void *, const char *text)
{
    Note({evOut, 14});
    PushText(gLog, text, std::strlen(text));
    return 1;
}
uint32_t __fastcall OutString(Fake *, void *, const cIGZString *text)
{
    Note({evOut, 15});
    NoteText(text);
    return 1;
}
uint32_t __fastcall OutVoid(Fake *, void *, const void *data, uint32_t size)
{
    Note({evOut, 17});
    PushText(gLog, static_cast<const char *>(data), size);
    return 1;
}

// ---- the record, the services and the files ----

bool __fastcall RecordQuery(Fake *, void *, uint32_t riid, void **out)
{
    Note({evRecordQuery, riid});
    if (gWorld.goodQueries == 0) return false;
    --gWorld.goodQueries;
    Fake *const stream = riid == 0x051b11bd ? &gIn : riid == 0xc51b11cb ? &gOut : nullptr;
    if (!stream) return false;
    ++stream->refs;
    *out = stream;
    return true;
}
const uint32_t *__fastcall RecordKey(Fake *, void *) { return gWorld.recordKey; }

uint32_t __fastcall PersistGetResource(Fake *, void *, const uint32_t *key, uint32_t riid, void **out, uint32_t a4, uint32_t a5)
{
    Note({evResource, key[0], key[1], key[2], key[3], riid, a4, a5});
    const bool found = (gWorld.resources >> (gWorld.resourceCalls++ % 32)) & 1;
    if (!found) return 0;
    ++gSet.refs;
    *out = &gSet;
    return 1;
}
bool __fastcall FrameworkClassObject(Fake *, void *, uint32_t classId, uint32_t riid, void **out)
{
    Note({evClassObject, classId, riid});
    Fake *const made = classId == 0x0b54e37d ? &gFile : &gSet;
    if (made == &gSet) { // a new string set is empty
        gWorld.strings.clear();
        gWorld.comments.clear();
    }
    ++made->refs;
    *out = made;
    return true;
}
uint32_t __fastcall FileOpen(Fake *, void *, uint32_t group, uint32_t mode)
{
    Note({evFileOpen, group, mode});
    return gWorld.openError;
}
uint32_t __fastcall FileGroup(Fake *, void *) { return gWorld.group; }
bool __fastcall FileOpenRecord(Fake *, void *, uint32_t type, uint32_t instance, Fake **out)
{
    Note({evOpenRecord, type, instance});
    if (!gWorld.hasTree) return false;
    ++gTree.refs;
    *out = &gTree;
    return true;
}
void __fastcall FileRecordName(Fake *, void *, Fake *record, cIGZString *out)
{
    Note({evRecordName, record->id});
    out->FromChar(gWorld.treeName.c_str());
}
bool __fastcall GlobalsDebugging(Fake *, void *) { return gWorld.debugging; }
Fake *__cdecl StandFramework() { return &gFramework; }

// ---- the string set ----

Fake *__fastcall SetResource(Fake *, void *) { return &gResource; }
bool __fastcall ResourceSetKey(Fake *, void *, const uint32_t *key)
{
    Note({evSetKey, key[0], key[1], key[2], key[3]});
    return true;
}
uint32_t __fastcall SetCount(Fake *, void *, int32_t language)
{
    Note({evGetString, 0, uint32_t(language)});
    return uint32_t(gWorld.strings.size());
}
// Leaves `out` alone when there is no such string.
bool Fetch(const std::vector<std::string> &from, cIGZString *out, uint32_t number)
{
    if (number - 1 >= from.size()) return false;
    out->FromChar(from[number - 1].c_str());
    return true;
}
bool __fastcall SetGetString(Fake *, void *, cIGZString *out, uint32_t number, int32_t language)
{
    Note({evGetString, number, uint32_t(language)});
    return Fetch(gWorld.strings, out, number);
}
bool __fastcall SetGetComment(Fake *, void *, cIGZString *out, uint32_t number, int32_t)
{
    ++gWorld.commentReads;
    return Fetch(gWorld.comments, out, number);
}
void Store(std::vector<std::string> &to, const cIGZString *text, uint32_t number)
{
    NoteText(text);
    if (number - 1 >= 1000) return;
    if (to.size() < number) to.resize(number);
    to[number - 1].assign(text->ToChar(), text->Strlen());
}
void __fastcall SetSetString(Fake *, void *, const cIGZString *text, uint32_t number, int32_t language)
{
    Note({evSetString, number, uint32_t(language)});
    Store(gWorld.strings, text, number);
}
void __fastcall SetSetComment(Fake *, void *, const cIGZString *text, uint32_t number, int32_t language)
{
    Note({evSetComment, number, uint32_t(language)});
    Store(gWorld.comments, text, number);
}
uint32_t __fastcall SetCommit(Fake *, void *)
{
    Note({evCommit});
    return gWorld.commitError;
}
void __fastcall SetShowSource(Fake *, void *, uint8_t show) { Note({evShowSource, show}); }

// ---- the rows ----

struct Row : Fake {
    uint32_t index = 0;
    uint16_t check = 0, action = 0;
    bool debugOnly = false;
    cRZString name;
};
std::vector<std::unique_ptr<Row>> gRows;

uint32_t __fastcall RowWrite(Row *self, void *, void *stream)
{
    Note({evRowWrite, self->id, P(stream)});
    return 1;
}
uint32_t __fastcall RowIndex(Row *self, void *) { return self->index; }
void __fastcall RowSetIndex(Row *self, void *, uint32_t index)
{
    Note({evRowSetIndex, self->id, index});
    self->index = index;
}
bool __fastcall RowDebugOnly(Row *self, void *) { return self->debugOnly; }
void __fastcall RowClear(Row *self, void *) { Note({evRowClear, self->id}); }
uint32_t __fastcall RowCheck(Row *self, void *) { return self->check; }
uint32_t __fastcall RowAction(Row *self, void *) { return self->action; }
const cRZString *__fastcall RowName(Row *self, void *) { return &self->name; }
void __fastcall RowSetName(Row *self, void *, const cIGZString &name)
{
    Note({evRowSetName, self->id});
    NoteText(&name);
}
uint32_t __fastcall RowDump(Row *self, void *, void *stream, uint32_t line)
{
    Note({evRowDump, self->id, P(stream), line});
    return line + 1 + self->id % 3;
}

void SetupVTables()
{
    for (Fake *fake : kFakes) {
        fake->vt[1] = Code(&FakeAddRef);
        fake->vt[2] = Code(&FakeRelease);
    }
    gRowVT[1] = Code(&FakeAddRef);
    gRowVT[2] = Code(&FakeRelease);
    gInVT[5] = Code(&InGet<5, uint8_t>);
    gInVT[6] = Code(&InGet<6, int16_t>);
    gInVT[8] = Code(&InGet<8, int32_t>);
    gInVT[9] = Code(&InGet<9, uint32_t>);
    gInVT[12] = Code(&InGet<12, float>);
    gInVT[15] = Code(&InString);
    gInVT[17] = Code(&InVoid);
    gOutVT[5] = Code(&OutSet<5, uint8_t>);
    gOutVT[6] = Code(&OutSet<6, int16_t>);
    gOutVT[9] = Code(&OutSet<9, uint32_t>);
    gOutVT[14] = Code(&OutChars);
    gOutVT[15] = Code(&OutString);
    gOutVT[17] = Code(&OutVoid);
    for (void **stream : {gInVT, gOutVT}) {
        stream[18] = Code(&StreamError);
        stream[19] = Code(&StreamSetOwner);
        stream[20] = Code(&StreamGetOwner);
    }
    gRecordVT[0] = Code(&RecordQuery);
    gRecordVT[3] = Code(&RecordKey);
    gPersistVT[5] = Code(&PersistGetResource);
    gFrameworkVT[3] = Code(&FrameworkClassObject);
    gFileVT[5] = Code(&FileOpen);
    gFileVT[11] = Code(&FileGroup);
    gFileVT[19] = Code(&FileOpenRecord);
    gFileVT[23] = Code(&FileRecordName);
    gSetVT[3] = Code(&SetResource);
    gSetVT[5] = Code(&SetCount);
    gSetVT[7] = Code(&SetGetString);
    gSetVT[10] = Code(&SetSetString);
    gSetVT[15] = Code(&SetGetComment);
    gSetVT[16] = Code(&SetSetComment);
    gSetVT[21] = Code(&SetCommit);
    gSetVT[33] = Code(&SetShowSource);
    gResourceVT[4] = Code(&ResourceSetKey);
    gGlobalsVT[32] = Code(&GlobalsDebugging);
    gRowVT[3] = Code(&RowWrite);
    gRowVT[8] = Code(&RowIndex);
    gRowVT[9] = Code(&RowSetIndex);
    gRowVT[39] = Code(&RowDebugOnly);
    gRowVT[75] = Code(&RowClear);
    gRowVT[76] = Code(&RowAction);
    gRowVT[78] = Code(&RowCheck);
    gRowVT[90] = Code(&RowName);
    gRowVT[91] = Code(&RowSetName);
    gRowVT[92] = Code(&RowDump);
}

// The allocator the real rows' memory comes from, as in simantics_tree_table_entry.cpp.
struct ServiceEnv {
    GeneralAllocator *allocator = GameAddress<GeneralAllocator>(0x10cb098);
    bool built = false;
    void **cache = GameAddress<void *>(0x10c95d4);
    int *guard = GameAddress<int>(0x10c95d8);
    void *savedCache;
    int savedGuard;
    alignas(8) uint8_t object[16] = {};
    ServiceEnv()
    {
        const uint8_t *bytes = reinterpret_cast<const uint8_t *>(allocator);
        bool zero = true;
        for (size_t i = 0; i < sizeof(GeneralAllocator); ++i) zero = zero && bytes[i] == 0;
        if (zero) {
            allocator->Construct(nullptr, 0, 0, 0, nullptr, nullptr);
            built = true;
        }
        savedCache = *cache;
        savedGuard = *guard;
        const void *vtable = GameAddress<void>(0xda3cd4);
        std::memcpy(object, &vtable, sizeof(vtable));
        *cache = object;
        *guard = INT32_MIN;
    }
    ServiceEnv(const ServiceEnv &) = delete;
    ~ServiceEnv()
    {
        *cache = savedCache;
        *guard = savedGuard;
        if (built) difftest_alloc::ShutdownAndRelease(allocator);
    }
};

// While alive: the framework getter stood in, the persist system and the TS globals in their caches.
class Services {
public:
    Services() : mFramework(0x1ae18d, &GZCOM, &StandFramework)
    {
        SetupVTables();
        void **const cells[] = {GameAddress<void *>(0x10faf6c), Cell(&ts2_rva_10faf6c),
                                GameAddress<void *>(0x10cc288), Cell(&ts2_rva_10cc288)};
        for (int i = 0; i < 4; ++i) {
            mCells[i] = cells[i];
            mSaved[i] = *cells[i];
            *cells[i] = i < 2 ? &gPersist : &gGlobals;
        }
    }
    ~Services()
    {
        for (int i = 3; i >= 0; --i) *mCells[i] = mSaved[i]; // (backwards: two cells may be one)
    }

private:
    static void **Cell(void *cache) { return static_cast<void **>(cache); }

    ServiceEnv mAllocator;
    shape::StandIn mFramework;
    void **mCells[4];
    void *mSaved[4];
};

// ---- the table ----

void PushRealRow(Blob &out, const cTSTreeTableEntry &row)
{
    uint32_t multiplier, attenuation;
    std::memcpy(&multiplier, &row.mMemoryIterativeMultiplier, 4);
    std::memcpy(&attenuation, &row.mCustomAttenuation, 4);
    for (uint32_t word : {uint32_t(0xE17), uint32_t(row.mRefCount), uint32_t(row.mCheckTreeId), uint32_t(row.mActionTreeId),
                          uint32_t(uint16_t(row.mUIDisplayType)), uint32_t(row.mAttenuation), attenuation, uint32_t(row.mFlags),
                          uint32_t(row.mIndex), uint32_t(row.mAutonomyThreshold), uint32_t(row.mJoinIndex),
                          uint32_t(row.mFacialAnimType), multiplier, uint32_t(row.mIconTableIndex), uint32_t(row.mIconGuid)})
        out.push_back(word);
    PushText(out, row.mName.mString.mString.data(), row.mName.mString.mString.size());
    for (const auto &ads : row.mMotiveAds) {
        out.push_back(uint32_t(ads.size()));
        for (const auto &ad : ads) out.insert(out.end(), {uint16_t(ad.mFirst), uint16_t(ad.mSecond), uint16_t(ad.mThird)});
    }
    for (const auto &stage : row.mTraitAds) {
        out.push_back(uint32_t(stage.size()));
        for (const auto &values : stage) {
            out.push_back(uint32_t(values.size()));
            for (const auto &v : values) out.insert(out.end(), {uint16_t(v.mFirst), uint16_t(v.mSecond), uint16_t(v.mThird)});
        }
    }
}

void PushRow(Blob &out, const void *row)
{
    if (!row) {
        out.push_back(0);
    } else if (*static_cast<void **const *>(row) == gRowVT) {
        out.push_back(static_cast<const Row *>(static_cast<const Fake *>(row))->id);
    } else {
        PushRealRow(out, *static_cast<const cTSTreeTableEntry *>(row));
    }
}

void Capture(Blob &out, difftest::Context &ctx, int side, const Table *table)
{
    const void *const *words = static_cast<const void *const *>(static_cast<const void *>(table));
    out.push_back(words[0] == (side == 0 ? ctx.image.At<void>(Table::kVTable) : Table::OwnVTable()));
    out.push_back(words[1] == (side == 0 ? ctx.image.At<void>(Table::kResourceVTable) : Table::OwnResourceVTable()));
    out.push_back(uint32_t(table->mRefCount));
    out.push_back(uint32_t(table->mUnidentified0c));
    out.push_back(uint32_t(table->mUnidentified10));
    const uint32_t *const key = reinterpret_cast<const uint32_t *>(&table->mKey);
    out.insert(out.end(), key, key + 4);
    out.push_back(static_cast<const void *>(table->mFile.Get()) == &gFile);
    PushText(out, table->mName.mString.data(), table->mName.mString.size());
    out.push_back(uint32_t(table->mEntries.size()));
    for (const auto &row : table->mEntries) PushRow(out, row.Get());
}

Table *Make(difftest::Context &ctx, int side, uint32_t unidentified10)
{
    void *const memory = ::operator new(sizeof(Table));
    std::memset(memory, 0xcd, sizeof(Table));
    if (side == 0)
        return static_cast<Table *>(ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x430c40)(memory, unidentified10));
    return new (memory) Table(unidentified10);
}

std::string Word(std::mt19937 &r, uint32_t length)
{
    std::string text;
    for (uint32_t i = 0; i < length; ++i) text += char('a' + r() % 26);
    return text;
}

// Everything but the rows: every field differs from its neighbours.
void SeedFields(Table *table, std::mt19937 &r, uint32_t seed)
{
    table->mRefCount = 1 + seed % 3;
    table->mUnidentified0c = r() % 2;
    uint32_t *const key = reinterpret_cast<uint32_t *>(&table->mKey);
    for (int i = 0; i < 4; ++i) key[i] = r();
    table->mName.mString = Word(r, r() % 3 == 0 ? 0 : r() % 30);
    if (r() % 2) table->mFile = reinterpret_cast<cITSObjectFileRef *>(&gFile);
}

Row *NewRow(std::mt19937 &r)
{
    gRows.push_back(std::make_unique<Row>());
    Row *const row = gRows.back().get();
    row->vt = gRowVT;
    row->id = 0x100 + uint32_t(gRows.size());
    const uint32_t indices[] = {0, 1, 2, 3, 4, 5, 6, 0xffffffffu, 0x80000000u};
    row->index = indices[r() % (r() % 4 ? 7 : 9)];
    row->check = uint16_t(r() % 4 ? r() % 3 : 0xffffu);
    row->action = uint16_t(r() % 4 ? r() % 3 : 0x9000u);
    row->debugOnly = r() % 2;
    row->name.mString = Word(r, r() % 20);
    return row;
}
void AddRows(Table *table, std::mt19937 &r, uint32_t count, bool nulls)
{
    for (uint32_t i = 0; i < count; ++i) {
        Row *const row = nulls && r() % 4 == 0 ? nullptr : NewRow(r);
        table->mEntries.emplace_back(reinterpret_cast<cITSTreeTableEntry *>(row));
    }
}

struct Run {
    difftest::Context &ctx;
    int side;
    Table *table;
    std::mt19937 &r;
    Blob &out;
};
enum class Rows { None, Some, WithNulls };

// One side of a case: the table and the world from `seed`, the call, then everything there is to compare.
Blob RunSide(difftest::Context &ctx, int side, uint32_t seed, Rows rows, const std::function<void(Run &)> &call)
{
    ctx.Mark(side == 0 ? "original" : "ours");
    std::mt19937 r(seed * 2654435761u + 17);
    gWorld = World();
    gRows.clear();
    gLog.clear();
    gNoteReleases = false;
    for (Fake *fake : kFakes) fake->refs = 1;
    Table *const table = Make(ctx, side, r());
    SeedFields(table, r, seed);
    if (rows != Rows::None) AddRows(table, r, seed % 6, rows == Rows::WithNulls);
    Blob out;
    Run run{ctx, side, table, r, out};
    call(run);
    out.insert(out.end(), gLog.begin(), gLog.end());
    out.push_back(uint32_t(gWorld.narrowAt));
    out.push_back(uint32_t(gWorld.wideAt));
    if (run.table) {
        Capture(out, ctx, side, run.table);
        CallSlot<void *>(run.table, 26, 1u);
    }
    if (gOwner) out.push_back(CallSlot<uint32_t>(gOwner, 2)); // the last reference: 0
    gOwner = nullptr;
    for (Fake *fake : kFakes) out.push_back(uint32_t(fake->refs));
    for (const auto &row : gRows) out.push_back(uint32_t(row->refs));
    return out;
}

void Sweep(difftest::Context &ctx, const char *name, uint32_t seeds, Rows rows, const std::function<void(Run &)> &call)
{
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        const Blob original = RunSide(ctx, 0, seed, rows, call);
        const Blob ours = RunSide(ctx, 1, seed, rows, call);
        ++ctx.cases;
        if (original == ours) continue;
        size_t at = 0;
        while (at < original.size() && at < ours.size() && original[at] == ours[at]) ++at;
        ctx.Fail("%s seed %u: word %u (%u / %u words): %08x / %08x", name, seed, unsigned(at), unsigned(original.size()),
                 unsigned(ours.size()), at < original.size() ? original[at] : 0, at < ours.size() ? ours[at] : 0);
        return;
    }
}

const void *ResourceFace(const Table *table) { return reinterpret_cast<const uint8_t *>(table) + 4; }

// The input stream's values: a table in either layout, then small numbers for the rows (their counts are among them).
void ScriptTable(std::mt19937 &r)
{
    const uint32_t errors[] = {0, 0, 0, 1, 0x80};
    gWorld.streamError = errors[r() % 5];
    gWorld.streamName = Word(r, r() % 30);
    const uint32_t rows = r() % 5;
    if (r() % 8 < 5) {
        const uint32_t versions[] = {0x44, 0x46, 0x47, 0x48, 0x54, 0x55};
        gWorld.narrow = {0xffff, 0xffff, rows};
        gWorld.wide = {versions[r() % 6], uint32_t(r())};
    } else {
        const uint32_t counts[] = {rows, rows, rows, 0xffff, 0xfff0};
        const uint32_t versions[] = {7, 8, 9, 10, 0x30, 0x8000, 0, 0xffff};
        uint32_t count = counts[r() % 5];
        const uint32_t version = versions[r() % 8];
        if (count == 0xffff && version == 0xffff) count = rows; // (that would be the marker)
        gWorld.narrow = {count, version};
    }
    for (int i = 0; i < 200; ++i) {
        const uint32_t value = r() % 3 ? r() % 600 : 0;
        gWorld.narrow.push_back(r() % 8 ? value : 0x8000u | value); // (tree numbers are signed in a row's stand-in name)
        gWorld.wide.push_back(r() % 5);
    }
}

// The record, the files and the string sets for saving.
void ScriptNames(std::mt19937 &r)
{
    for (uint32_t &word : gWorld.recordKey) word = r(); // (instances of more than 16 bits among them)
    gWorld.group = r();
    gWorld.openError = r() % 5 ? 0 : 1 + r() % 3;
    gWorld.commitError = r() % 4 ? 0 : 1 + r() % 3;
    gWorld.resources = r() % 3 ? ~0u : uint32_t(r());
    for (uint32_t i = r() % 9; i > 0; --i) gWorld.strings.push_back(Word(r, r() % 9));
    for (uint32_t i = r() % 9; i > 0; --i) gWorld.comments.push_back((r() % 3 ? "" : "!") + Word(r, r() % 9));
}

} // namespace treetable
} // namespace

using namespace treetable;

// The constructor, and the class factory 0x432820.
DIFF_TEST(TreeTable_Construct, 0x430c40)
{
    for (uint32_t argument : {0u, 0x10u, 0xfedcba98u}) {
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Table *const table = Make(ctx, side, argument);
            Capture(out[side], ctx, side, table);
            CallSlot<void *>(table, 26, 1u);
        }
        ++ctx.cases;
        if (out[0] != out[1]) ctx.Fail("constructor argument %#x: the tables differ", argument);
    }
    Blob out[2];
    for (int side = 0; side < 2; ++side) {
        Table *const table = static_cast<Table *>(side == 0 ? ctx.Original<void *(__cdecl *)()>(0x432820)() : Table::Create());
        Capture(out[side], ctx, side, table);
        CallSlot<void *>(table, 26, 1u);
    }
    ++ctx.cases;
    if (out[0] != out[1]) ctx.Fail("the class factory: the tables differ");
}

// QueryInterface on both faces (the second through the thunk 0x433a42), with AddRef and the out-parameter left alone.
DIFF_TEST(TreeTable_QueryInterface, 0x4339f0)
{
    Services services;
    static const uint32_t kIds[] = {1, Table::kInterfaceId, Table::kSerializableId, Table::kResourceId, Table::kClassId, 0, 0x12345678};
    for (uint32_t riid : kIds) {
        for (bool second : {false, true}) {
            Sweep(ctx, "QueryInterface", 6, Rows::Some, [&](Run &run) {
                void *out = reinterpret_cast<void *>(uintptr_t(0x1234));
                run.out.push_back(CallSlot<bool>(second ? ResourceFace(run.table) : run.table, 0, riid, &out));
                run.out.push_back(P(out) == 0x1234 ? 0xffff : P(out) - P(run.table));
                run.out.push_back(CallSlot<uint32_t>(second ? ResourceFace(run.table) : run.table, 1));
            });
        }
    }
}

// Release on both faces (the second through the thunk 0x4343f7) down to the delete: the count, what is released, in order,
// and the blocks freed.
DIFF_TEST(TreeTable_Release, 0x4343e0)
{
    Services services;
    for (uint32_t references : {0u, 1u, 2u, 3u}) {
        for (bool second : {false, true}) {
            Sweep(ctx, "Release", 12, Rows::WithNulls, [&](Run &run) {
                run.table->mRefCount = references;
                gNoteReleases = true;
                gLog.reserve(1024);
                difftest::FreeRecorder frees;
                const uint32_t left = CallSlot<uint32_t>(second ? ResourceFace(run.table) : run.table, 2);
                frees.Stop();
                gNoteReleases = false;
                const bool freed = frees.Freed(run.table) != 0;
                run.out.insert(run.out.end(), {left, uint32_t(frees.Count()), uint32_t(freed)});
                if (freed) run.table = nullptr;
            });
        }
    }
}

// With and without its delete bit.
DIFF_TEST(TreeTable_DeletingDestructor, 0x431220)
{
    Services services;
    for (uint32_t flags : {0u, 1u}) {
        Sweep(ctx, "deleting destructor", 24, Rows::WithNulls, [&](Run &run) {
            run.table->mName.mString.assign(run.r() % 2 ? 5 : 50, 'n');
            gNoteReleases = true;
            gLog.reserve(1024);
            difftest::FreeRecorder frees;
            void *const result = CallSlot<void *>(run.table, Slot(0x431220), flags);
            frees.Stop();
            gNoteReleases = false;
            run.out.insert(run.out.end(), {uint32_t(result == run.table), uint32_t(frees.Count()), uint32_t(frees.Freed(run.table) != 0)});
            if (!flags) ::operator delete(run.table);
            run.table = nullptr;
        });
    }
}

// Every slot without collaborators, on both faces. Byte results are compared as bytes.
DIFF_TEST(TreeTable_Accessors, 0x433680)
{
    Services services;
    Sweep(ctx, "getters", 60, Rows::WithNulls, [](Run &run) {
        const Table *const t = run.table;
        const void *const face = ResourceFace(t);
        for (unsigned slot : {1u, Slot(0x4328c0), Slot(0x433080), 8u, 9u}) run.out.push_back(CallSlot<uint32_t>(t, slot));
        run.out.push_back(CallSlot<uint8_t>(t, 10));
        for (unsigned slot : {23u, 24u, 25u}) run.out.push_back(P(CallSlot<void *>(t, slot)) - P(t));
        uint32_t key[4] = {};
        CallSlot<void *>(face, ResourceSlot(0x4330a0), &key[0]); // (a structure result: its address is the hidden argument)
        run.out.insert(run.out.end(), key, key + 4);
        for (unsigned slot : {1u, 5u, 6u, 7u, 11u}) run.out.push_back(CallSlot<uint32_t>(face, slot));
        cRZString name;
        run.out.push_back(CallSlot<bool>(t, Slot(0x4330c0), static_cast<cIGZString *>(&name)));
        PushText(run.out, name.mString.data(), name.mString.size());
    });
    Sweep(ctx, "Init", 30, Rows::Some,
          [](Run &run) { run.out.push_back(CallSlot<bool>(run.table, Slot(0x433680), uint32_t(run.r()))); });
    Sweep(ctx, "slot 11", 12, Rows::None, [](Run &run) { CallSlot<void>(run.table, 11, bool(run.r() % 2)); });
    Sweep(ctx, "SetName", 30, Rows::Some, [](Run &run) {
        cRZString name;
        name.mString = Word(run.r, run.r() % 60);
        CallSlot<void>(run.table, Slot(0x435370), static_cast<const cIGZString *>(&name));
    });
    Sweep(ctx, "SetKey", 12, Rows::None, [](Run &run) {
        const uint32_t key[4] = {uint32_t(run.r()), uint32_t(run.r()), uint32_t(run.r()), uint32_t(run.r())};
        run.out.push_back(CallSlot<bool>(ResourceFace(run.table), ResourceSlot(0x4352a0), &key[0]));
    });
    for (unsigned slot : {ResourceSlot(0x4355d0), ResourceSlot(0x435250), ResourceSlot(0x435290)}) {
        Sweep(ctx, "SetType / SetGroup / SetInstance", 12, Rows::None,
              [&](Run &run) { run.out.push_back(CallSlot<bool>(ResourceFace(run.table), slot, uint32_t(run.r()))); });
    }
}

// GetEntry (0x433100), FindEntryByIndex (0x432e60) and FindEntryByTrees (0x432ea0).
DIFF_TEST(TreeTable_Find, 0x432ea0)
{
    Services services;
    Sweep(ctx, "GetEntry", 60, Rows::WithNulls, [](Run &run) {
        for (int32_t position : {INT32_MIN, -1, 0, 1, 2, 3, 4, 5, 6, INT32_MAX})
            PushRow(run.out, CallSlot<void *>(run.table, Slot(0x433100), position));
    });
    Sweep(ctx, "FindEntryByIndex", 60, Rows::WithNulls, [](Run &run) {
        for (uint32_t index : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 0xffffffffu, 0x80000000u})
            PushRow(run.out, CallSlot<void *>(run.table, Slot(0x432e60), index));
    });
    Sweep(ctx, "FindEntryByTrees", 120, Rows::WithNulls, [](Run &run) {
        for (uint32_t check : {0u, 1u, 2u, 0xffffu, 0x9000u}) {
            for (uint32_t action : {0u, 1u, 2u, 0x9000u, 0xffffu})
                PushRow(run.out, CallSlot<void *>(run.table, Slot(0x432ea0), check, action));
        }
    });
}

DIFF_TEST(TreeTable_AddEntry, 0x431410)
{
    Services services;
    Sweep(ctx, "AddEntry", 400, Rows::Some, [](Run &run) {
        for (uint32_t i = 1 + run.r() % 4; i > 0; --i) {
            const uint32_t check = run.r() % 4 ? run.r() % 4 : 0xffff, action = run.r() % 4 ? run.r() % 4 : 0x9000;
            run.out.push_back(CallSlot<uint32_t>(run.table, Slot(0x431410), check, action));
        }
    });
}

DIFF_TEST(TreeTable_RemoveEntry, 0x434420)
{
    Services services;
    Sweep(ctx, "RemoveEntry", 200, Rows::WithNulls, [](Run &run) {
        for (uint32_t i = 1 + run.r() % 4; i > 0; --i) {
            const void *row = NewRow(run.r); // one the table does not have
            const size_t count = run.table->mEntries.size();
            const uint32_t pick = run.r() % 6;
            if (pick == 0) row = nullptr;
            else if (pick > 1 && count) row = run.table->mEntries[run.r() % count].Get();
            run.out.push_back(CallSlot<uint32_t>(run.table, Slot(0x434420), row));
        }
    });
}

DIFF_TEST(TreeTable_UnloadTrees, 0x431560)
{
    Services services;
    Sweep(ctx, "UnloadTrees", 30, Rows::WithNulls, [](Run &run) { CallSlot<void>(run.table, Slot(0x431560)); });
}

DIFF_TEST(TreeTable_DumpText, 0x431fd0)
{
    Services services;
    Sweep(ctx, "DumpText", 60, Rows::Some, [](Run &run) {
        run.out.push_back(CallSlot<uint32_t>(run.table, Slot(0x431fd0), static_cast<void *>(&gOut), uint32_t(run.r() % 1000)));
    });
}

DIFF_TEST(TreeTable_Write, 0x4356d0)
{
    Services services;
    Sweep(ctx, "Write", 60, Rows::Some, [](Run &run) {
        const uint32_t errors[] = {0, 1, 0x80};
        gWorld.streamError = errors[run.r() % 3];
        run.out.push_back(CallSlot<uint8_t>(run.table, Slot(0x4356d0), static_cast<void *>(&gOut)));
    });
}

DIFF_TEST(TreeTable_Read, 0x433b10)
{
    Services services;
    Sweep(ctx, "Read", 800, Rows::Some, [](Run &run) {
        ScriptTable(run.r);
        run.out.push_back(CallSlot<uint8_t>(run.table, Slot(0x433b10), static_cast<void *>(&gIn)));
    });
}

// The whole record: the key, the fixed-size name, the table (Read), the rows' names.
//
// Narrowed (docs/verification.md), because the original's result is not defined there: a name of 0x40 bytes without a
// terminator and a record whose first stream query fails. The original never clears its stack buffer (ebp-0xd0); the failed
// query skips the fill (0x4345c0), GetVoid reads 0x40 bytes into it (0x4345d0), and the scan for the terminator (0x4345e0)
// has no bound.
//
// The original also reads each row's comment into a string it never looks at. Ours does not; a comment read changes nothing
// in the string set, so it is only counted.
DIFF_TEST(TreeTable_ReadFrom, 0x434520)
{
    Services services;
    uint32_t commentReads[2] = {};
    Sweep(ctx, "ReadFrom", 1000, Rows::Some, [&](Run &run) {
        std::mt19937 &r = run.r;
        ScriptTable(r);
        const uint32_t nameLengths[] = {0, 1, 12, 0x3f};
        gWorld.recordName = Word(r, nameLengths[r() % 4]);
        gWorld.goodQueries = r() % 6 ? 2 : 1;
        for (uint32_t &word : gWorld.recordKey) word = r();
        gWorld.group = r();
        gWorld.resources = r() % 6 ? 1 : 0;
        gWorld.debugging = r() % 2;
        gWorld.hasTree = r() % 2;
        gWorld.treeName = Word(r, r() % 3 * 9);
        for (uint32_t i = r() % 6; i > 0; --i) gWorld.strings.push_back(Word(r, r() % 2 * 8));
        run.out.push_back(CallSlot<uint8_t>(run.table, Slot(0x434520), static_cast<void *>(&gRecord)));
        commentReads[run.side] += gWorld.commentReads;
    });
    if (commentReads[0] == 0 || commentReads[1] != 0) ctx.Fail("comment reads: %u / %u", commentReads[0], commentReads[1]);
}

// The record, then (through SaveNames and StoreEntryNames) the rows' names.
DIFF_TEST(TreeTable_WriteTo, 0x434ab0)
{
    Services services;
    Sweep(ctx, "WriteTo", 600, Rows::Some, [](Run &run) {
        ScriptNames(run.r);
        if (run.r() % 8 == 0) gWorld.goodQueries = 0;
        const uint32_t nameLengths[] = {0, 1, 0x3f, 0x40, 0x41, 0x60};
        run.table->mName.mString = Word(run.r, nameLengths[run.r() % 6]);
        run.out.push_back(CallSlot<uint8_t>(run.table, Slot(0x434ab0), static_cast<void *>(&gRecord)));
        run.out.push_back(gWorld.commentReads);
    });
}

// The two functions WriteTo saves the names with, for their results (WriteTo drops them).
DIFF_TEST(TreeTable_SaveNames, 0x431590)
{
    Services services;
    for (bool storeOnly : {false, true}) {
        Sweep(ctx, storeOnly ? "StoreEntryNames" : "SaveNames", 600, Rows::Some, [&](Run &run) {
            ScriptNames(run.r);
            const uint32_t instance = run.r();
            cITSObjectFileRef &file = *reinterpret_cast<cITSObjectFileRef *>(&gFile);
            bool result;
            if (run.side == 0)
                result = ctx.Original<bool(__thiscall *)(Table *, void *, uint32_t)>(storeOnly ? 0x434c40 : 0x431590)(run.table, &file, instance);
            else
                result = storeOnly ? run.table->StoreEntryNames(file, instance) : run.table->SaveNames(file, instance);
            run.out.push_back(result);
            run.out.push_back(gWorld.commentReads);
        });
    }
}
