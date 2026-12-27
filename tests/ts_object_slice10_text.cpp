// Differential tests for the tenth cTSObject slice's text and persist half (src/ts/cTSObjectSlice10.cpp):
// LookupSnapMessageByCode (slot 194, 0x543e20), ReadFromFileRef (263, 0x533d70), RemapObjectIds (288, 0x53a560),
// GetNameInto (299, 0x52f4c0) and GetDescriptionInto (300, 0x52f110). The placement slots are in ts_object_slice10.cpp.
//
// Each case builds the same random world twice (tests/ts_object_world.h): the object at 0 (its vtable, its tree sim
// face at +4, its context at +0x40) and recording fakes after it for everything the slots reach: the object info, its
// linked info and definition, the semi-global string owner, the persist resource manager (cell 0x10cc2d8) and the
// persist system (cell 0x10faf6c), the file reference, the object's serializable face and the stream an old portal
// save is read from, the data tables, the tree owner, the context's neighbour manager, a neighbour and its person data,
// the catalog string set and the object's slots. Texts are recording fake strings (cIGZString) in the world: the text
// a slot writes into is fake string 0, the strings the resource manager hands back are 1 and 2, and the string a
// snap-message result already holds is 3. Fakes that write a text write it through the target's FromChar, so the
// game's cRZString locals and ours both take it. Data table strings come from a fake string pool (counted, behind the
// common system's cell 0x10faf64 for our DataTableValue and the image's cached pool 0x10fc59c for the game's). The
// image's operator new / delete (its cRZStrings, its map nodes) are ours for the test's length.
//
// Narrowings (docs/verification.md):
// - The object's QueryInterface always answers its serializable face (the game's objects all have one).
// - The stream's GetSint32 always writes a count, even when it reports failure: the original reads an uninitialized
//   count after a failed read, ours reads zero (the game's streams write the count or fail the whole read).
// - Data table values come back as pooled strings without '%' (the game's object names and descriptions); formats
//   from the linked info carry at most one %s.
// - RemapObjectIds' map is compared by its entries after the call (it is a std::map, the game's layout); blocks are
//   not counted for it or for LookupSnapMessageByCode, whose texts the two sides allocate on different heaps.
// - The read-from-segment fake takes its own reference to the reader before releasing it: the game's old portal reader
//   (Release 0x53cc80) deletes itself below a count of 2, which would free the slot's stack object.
// - Slots 299 and 300 get a non-null object info (the original uses it without a null check).
#include "code_patch.h"
#include "vt_pairs.h"
#include "shape.h"
#include "ts_object_world.h"

#include "gz/cIGZSerializable.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/DataTableValue.h"

#include "hook/hooks.h"

#include <climits>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <random>
#include <string>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::World;

uint32_t gRandom = 0; // the fakes' drawn answers, in call order
uint32_t NextRandom()
{
    gRandom = gRandom * 1664525u + 1013904223u;
    return gRandom;
}

uint32_t BoolAnswer()
{
    const uint32_t answer = NextRandom();
    return (answer & 0xffffff00u) | ((answer >> 8) & 1u);
}

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

template <typename Fn, typename Member> Fn Ours(Member member)
{
    void *code = shape::MemberCodeWord(member);
    uint32_t offset = 0;
    if (shape::VcallThunkOffset(code, &offset)) {
        auto *const vt = vtpair::OurTable(cTSObject::kVTablePrimary);
        return reinterpret_cast<Fn>(vt[offset / 4]);
    }
    return reinterpret_cast<Fn>(code);
}

uint32_t Hash(const char *text)
{
    if (!text) return 0xffffffffu;
    uint32_t h = 2166136261u;
    for (; *text; ++text) h = (h ^ static_cast<uint8_t>(*text)) * 16777619u;
    return h;
}

// An address the fakes may see: a world offset, or one word for anything off the world (a stack local, a heap
// string), which differs between the two sides.
uint32_t Where(const void *p)
{
    if (!p) return ~0u;
    const auto a = reinterpret_cast<uintptr_t>(p);
    const auto base = reinterpret_cast<uintptr_t>(tsworld::gWorld->data);
    return a >= base && a < base + tsworld::kBytes ? static_cast<uint32_t>(a - base) : 0xeeeeeeeeu;
}

// ---- The world ----

constexpr size_t kTreeSimFace = 0x004;
constexpr size_t kContext = 0x040;
constexpr size_t kObjectId = 0x1cc;
constexpr size_t kDataTables = 0x2c4;

constexpr size_t kInfo = 0x1000;
constexpr size_t kLinked = 0x1010;
constexpr size_t kStringOwner = 0x1020;
constexpr size_t kDefinition = 0x1030;
constexpr size_t kResources = 0x1040;
constexpr size_t kPersist = 0x1050;
constexpr size_t kFileRef = 0x1060;
constexpr size_t kSerial = 0x1070;
constexpr size_t kStream = 0x1080;
constexpr size_t kVariant = 0x1090;
constexpr size_t kVariantValue = 0x1098;
constexpr size_t kTables = 0x10a0;  // the tables the object holds
constexpr size_t kTables2 = 0x10b0; // the tables the persist system hands back
constexpr size_t kTreeOwner = 0x10c0;
constexpr size_t kGlobals = 0x10d0;
constexpr size_t kNeighbours = 0x10e0;
constexpr size_t kNeighbour = 0x10f0;
constexpr size_t kPerson = 0x1100;
constexpr size_t kStringSet = 0x1110;
constexpr size_t kSlots = 0x1200; // slot fakes (cITSObjectSlot), 0x10 apart
constexpr int kMaxSlots = 4;
constexpr size_t kStrings = 0x1300; // fake strings, 0x10 apart
constexpr int kStringCount = 4;

void *gObjVt[320];
void *gTreeSimVt[50];
void *gInfoVt[74];
void *gStringOwnerVt[12];
void *gDefinitionVt[20];
void *gResourcesVt[48];
void *gPersistVt[80];
void *gFileRefVt[16];
void *gSerialVt[6];
void *gStreamVt[24];
void *gVariantVt[80];
void *gTablesVt[30];
void *gTreeOwnerVt[40];
void *gGlobalsVt[16];
void *gNeighboursVt[36];
void *gNeighbourVt[54];
void *gPersonVt[68];
void *gStringSetVt[38];
void *gSlotVt[12];
void *gStringVt[40];

const char *const kTexts[] = {"", "Counter", "%s's Counter", "Chair - Living - Pine Wood Deluxe (well past inline)", "x"};
const char *const kValueTexts[] = {"", "Lamp", "A description long enough to leave any inline string buffer behind."};

const char *PickText() { return kTexts[NextRandom() % std::size(kTexts)]; }

struct CaseState {
    std::string texts[kStringCount];
    int32_t refs[kStringCount] = {};
    std::map<uint32_t, uint16_t> attributes;
    int slotCount = 0;
    int16_t occupants[kMaxSlots] = {};
    std::map<int16_t, int16_t> idMap;
} gCase;

// ---- The string pool behind DataTableValue's strings ----

struct PoolEntry {
    std::string text;
    int32_t refs = 0;
};
std::map<std::string, PoolEntry> gPoolEntries;
struct FakePool {
    void **vt;
} gPool;
void *gPoolVt[12];
struct FakeCommon {
    void **vt;
} gCommon;
void *gCommonVt[24];

const char *__fastcall PoolIntern(FakePool *, void *, const char *text)
{
    PoolEntry &entry = gPoolEntries[text];
    entry.text = text;
    ++entry.refs;
    return entry.text.c_str();
}
void __fastcall PoolRelease(FakePool *, void *, const char *pooled)
{
    for (auto &[key, entry] : gPoolEntries) {
        if (entry.text.c_str() == pooled) {
            --entry.refs;
            Note(1007, nullptr, Hash(pooled), entry.refs);
            return;
        }
    }
    Note(1007, nullptr, 0xbad0bad0u);
}
void *__fastcall CommonGetPool(FakeCommon *, void *) { return &gPool; }
int32_t PoolRefs()
{
    int32_t n = 0;
    for (const auto &[key, entry] : gPoolEntries) n += entry.refs;
    return n;
}

// ---- Fake strings (gStringVt) ----

int StringIndex(const void *self) { return static_cast<int>((Rel(self) - kStrings) / 0x10); }
std::string &TextOf(const void *self) { return gCase.texts[StringIndex(self)]; }
const char *TextOf(const cIGZString *string) { return string->ToChar(); }

uint32_t __fastcall StringAddRef(void *self, void *) { return Note(1, self), ++gCase.refs[StringIndex(self)]; }
uint32_t __fastcall StringRelease(void *self, void *) { return Note(2, self), --gCase.refs[StringIndex(self)]; }
void __fastcall StringFromChar(void *self, void *, const char *text)
{
    Note(4, self, Hash(text));
    TextOf(self) = text ? text : "";
}
const char *__fastcall StringToChar(void *self, void *) { return Note(5, self), TextOf(self).c_str(); }
const char *__fastcall StringData(void *self, void *) { return Note(6, self), TextOf(self).c_str(); }
uint32_t __fastcall StringStrlen(void *self, void *) { return Note(7, self), static_cast<uint32_t>(TextOf(self).size()); }
void *__fastcall StringAppend(void *self, void *, const cIGZString *other)
{
    const char *const text = TextOf(other);
    Note(19, self, Where(other), Hash(text));
    TextOf(self) += text;
    return self;
}
void *__fastcall StringErase(void *self, void *, uint32_t start, uint32_t end)
{
    Note(26, self, start, end);
    std::string &text = TextOf(self);
    if (start < text.size()) text.erase(start, end - start);
    return self;
}
void *__cdecl StringSprintf(void *self, const char *format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    Note(31, self, Hash(format), Hash(text));
    TextOf(self) = text;
    return self;
}

// Writes a text into whatever string a fake is handed: a fake string, the game's cRZString or ours.
void WriteText(void *string, const char *text) { static_cast<cIGZString *>(string)->FromChar(text); }

// ---- Object fakes (gObjVt) and its tree sim face (gTreeSimVt) ----

uint32_t __fastcall QueryInterfaceFake(void *self, void *, uint32_t iid, void **out)
{
    Note(0, self, iid);
    *out = tsworld::gWorld->At(kSerial);
    return 1;
}
uint32_t __fastcall GetAttributeFake(void *self, void *, uint32_t index)
{
    Note(13, self, index);
    const auto it = gCase.attributes.find(index);
    return it == gCase.attributes.end() ? 0 : it->second;
}
void __fastcall SetAttributeFake(void *self, void *, uint32_t index, uint32_t value)
{
    Note(14, self, index, value & 0xffffu);
    gCase.attributes[index] = static_cast<uint16_t>(value);
}
uint32_t __fastcall GetOwnerWordFake(void *self, void *, uint32_t index)
{
    Note(15, self, index);
    return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(NextRandom() % 40 - 4)));
}
// Slots 299 and 300 use the object info without a null check, like every placed object's info in the game.
bool gInfoCanBeNull = true;
void *__fastcall GetObjectInfoFake(void *self, void *)
{
    Note(61, self);
    return !gInfoCanBeNull || NextRandom() % 8 ? tsworld::gWorld->At(kInfo) : nullptr;
}
uint32_t __fastcall GetSlotCountFake(void *self, void *) { return Note(66, self), static_cast<uint32_t>(gCase.slotCount); }
void *__fastcall GetSlotFake(void *self, void *, int32_t index)
{
    Note(68, self, index);
    return NextRandom() % 7 ? tsworld::gWorld->At(kSlots + 0x10 * static_cast<size_t>(index)) : nullptr;
}
void *__fastcall GetTreeOwnerFake(void *self, void *) { return Note(89, self), tsworld::gWorld->At(kTreeOwner); }
uint32_t __fastcall ObjectKindFake(void *self, void *)
{
    Note(98, self);
    static const int32_t kKinds[] = {8, 9, 10, 12, 11, 0, 7, -1};
    return static_cast<uint32_t>(kKinds[NextRandom() % std::size(kKinds)]);
}
void *__fastcall GetDataTablesFake(void *self, void *)
{
    Note(307, self);
    return NextRandom() % 6 ? tsworld::gWorld->At(kTables) : nullptr;
}

uint32_t __fastcall CallTreeFake(void *self, void *, void *owner, uint32_t word1a, uint32_t tree, uint32_t word18,
                                 uint32_t mode, const uint16_t *args, uint32_t result, uint32_t flag)
{
    Note(15, self, Rel(owner), word1a, tree, word18, mode, args[0], args[1], result, flag);
    return BoolAnswer();
}
// The tree sim's load may look at the object's data tables: noted as they stand when it runs.
void __fastcall LoadFromFileRefFake(void *self, void *, void *fileRef)
{
    void *tables = nullptr;
    std::memcpy(&tables, static_cast<char *>(self) - kTreeSimFace + kDataTables, sizeof tables);
    Note(48, self, Rel(fileRef), Rel(tables));
}

// ---- Info, definition, string owner ----

void *__fastcall GetDefinitionFake(void *self, void *) { return Note(1004, self), tsworld::gWorld->At(kDefinition); }
void *__fastcall GetLinkedInfoFake(void *self, void *) { return Note(1027, self), tsworld::gWorld->At(kLinked); }
void __fastcall InfoGetNameIntoFake(void *self, void *, void *text)
{
    Note(1049, self, Where(text));
    WriteText(text, PickText());
}
void __fastcall InfoGetDescriptionIntoFake(void *self, void *, void *text)
{
    Note(1053, self, Where(text));
    WriteText(text, PickText());
}
uint32_t __fastcall GetStringGroupFake(void *self, void *) { return Note(1066, self), NextRandom(); }
void *__fastcall GetSemiGlobalOwnerFake(void *self, void *)
{
    Note(1070, self);
    return NextRandom() % 3 ? tsworld::gWorld->At(kStringOwner) : nullptr;
}
uint32_t __fastcall GetPrivateGroupFake(void *self, void *) { return Note(1111, self), NextRandom(); }
uint32_t __fastcall GetFieldFake(void *self, void *, uint32_t index)
{
    Note(1203, self, index);
    static const int32_t kAnswers[] = {0, 1, 1, 2, 0x101, -1};
    return static_cast<uint32_t>(kAnswers[NextRandom() % std::size(kAnswers)]);
}

// ---- Persist ----

void NoteKey(uint32_t slot, const void *self, const uint32_t *key, uint32_t iid, uint32_t a4, uint32_t a5)
{
    Note(slot, self, key[0], key[1], key[2], key[3], iid, a4, a5);
}

// The persist resource manager's GetResource (slot 3): a fake string, counted up, or nothing.
uint32_t __fastcall ResourcesGetResourceFake(void *self, void *, const uint32_t *key, uint32_t iid, void **out,
                                             int32_t a4, uint32_t a5)
{
    NoteKey(2003, self, key, iid, static_cast<uint32_t>(a4), a5);
    const uint32_t answer = BoolAnswer();
    if (answer & 1) {
        void *const string = tsworld::gWorld->At(kStrings + 0x10 * (1 + NextRandom() % 2));
        StringAddRef(string, nullptr);
        *out = string;
    }
    return answer;
}

// The persist system's GetResource (slot 5): data tables for the data tables key, the string set otherwise.
uint32_t __fastcall PersistGetResourceFake(void *self, void *, const uint32_t *key, uint32_t iid, void **out,
                                           uint32_t a4, uint32_t a5)
{
    NoteKey(3005, self, key, iid, a4, a5);
    const uint32_t answer = BoolAnswer();
    if (answer & 1) *out = tsworld::gWorld->At(iid == 0x3053cf67 ? kTables2 : kStringSet);
    return answer;
}

uint32_t __fastcall ReadResourceFromSegmentFake(void *self, void *, void *resource, void *fileRef, uint32_t instance,
                                                uint32_t metadata)
{
    Note(3073, self, Where(resource), Rel(fileRef), instance, metadata);
    if (resource != tsworld::gWorld->data) {
        // The old portal reader: what a persist system asks of a serializable.
        auto *const reader = static_cast<cIGZSerializable *>(resource);
        Note(3074, nullptr, reader->GetGZCLSID());
        void *face = nullptr;
        const uint32_t asked = NextRandom() % 3 == 0 ? 0x12345678u : (NextRandom() % 2 ? 0xe4fda3d4u : 1u);
        const bool found = reader->QueryInterface(asked, &face);
        Note(3074, nullptr, asked, found, face == resource);
        if (found) {
            // The original's Release deletes the reader once its count drops below 2, and the reader lives on the
            // reading slot's stack; a persist system only releases what it added on top of the query's reference.
            auto *const serial = static_cast<cIGZSerializable *>(face);
            Note(3074, nullptr, serial->AddRef());
            Note(3074, nullptr, serial->Release());
        }
        Note(3074, nullptr, reader->Read(reinterpret_cast<ifaces::cIGZIStream *>(tsworld::gWorld->At(kStream))));
    }
    return BoolAnswer();
}

uint32_t __fastcall GetGroupFake(void *self, void *) { return Note(1311, self), NextRandom(); }

uint32_t __fastcall SerialAddRef(void *self, void *) { return Note(1401, self), NextRandom() % 9; }
uint32_t __fastcall SerialRelease(void *self, void *) { return Note(1402, self), NextRandom() % 9; }
uint32_t __fastcall SerialRead(void *self, void *, void *stream) { return Note(1404, self, Rel(stream)), BoolAnswer(); }

uint32_t __fastcall StreamGetSint32(void *self, void *, int32_t *out)
{
    Note(1508, self);
    *out = static_cast<int32_t>(NextRandom() % 9 ? NextRandom() % 4 : NextRandom() % 3 - 2);
    return BoolAnswer();
}
uint32_t __fastcall StreamGetFloat32(void *self, void *, float *out)
{
    Note(1512, self);
    *out = static_cast<float>(NextRandom() % 100);
    return BoolAnswer();
}
uint32_t __fastcall StreamGetError(void *self, void *)
{
    Note(1518, self);
    const uint32_t answer = NextRandom();
    return answer % 3 ? answer & 0xffffff00u : answer;
}
void *__fastcall StreamGetMetadata(void *self, void *) { return Note(1520, self), tsworld::gWorld->At(kVariant); }
void *__fastcall VariantAsUint32Ref(void *self, void *) { return Note(1678, self), tsworld::gWorld->At(kVariantValue); }

// ---- Data tables ----

uint32_t __fastcall TablesAddRef(void *self, void *) { return Note(1701, self), NextRandom() % 9; }
uint32_t __fastcall TablesRelease(void *self, void *) { return Note(1702, self), NextRandom() % 9; }
uint32_t __fastcall GetValueFake(void *self, void *, int32_t table, const DataTableValue *key, DataTableValue *out)
{
    uint8_t kind;
    uint32_t payload;
    std::memcpy(&kind, key, 1);
    std::memcpy(&payload, reinterpret_cast<const uint8_t *>(key) + 4, 4);
    Note(1726, self, table, kind, payload);
    const uint32_t answer = BoolAnswer();
    if (answer & 1) {
        // An assignment: the old pooled string (if any) goes back first.
        uint8_t oldKind;
        const char *old;
        std::memcpy(&oldKind, out, 1);
        std::memcpy(&old, reinterpret_cast<const uint8_t *>(out) + 4, 4);
        if (oldKind == DataTableValue::kString && old) PoolRelease(&gPool, nullptr, old);
        const uint8_t newKind = DataTableValue::kString;
        const char *const text = PoolIntern(&gPool, nullptr, kValueTexts[NextRandom() % std::size(kValueTexts)]);
        std::memcpy(out, &newKind, 1);
        std::memcpy(reinterpret_cast<uint8_t *>(out) + 4, &text, 4);
    }
    return answer;
}

// ---- Tree owner, neighbours, string set, slots ----

uint32_t __fastcall FindTreeFake(void *self, void *, cIGZString *name, uint32_t skipGlobal, uint32_t skipSemiGlobal)
{
    Note(1831, self, Hash(name->ToChar()), skipGlobal & 0xffu, skipSemiGlobal & 0xffu);
    const uint32_t answer = NextRandom();
    return answer % 4 == 0 ? answer & 0xffff0000u : answer;
}

void *__fastcall GetNeighborManagerFake(void *self, void *) { return Note(1910, self), tsworld::gWorld->At(kNeighbours); }
void *__fastcall GetNeighborFake(void *self, void *, int32_t id, uint32_t includeAll)
{
    Note(2016, self, id, includeAll & 0xffu);
    return NextRandom() % 4 ? tsworld::gWorld->At(kNeighbour) : nullptr;
}
void *__fastcall GetPersonDataFake(void *self, void *) { return Note(2110, self), tsworld::gWorld->At(kPerson); }
uint32_t __fastcall GetDisplayNameFake(void *self, void *, void *text)
{
    Note(2140, self, Where(text));
    const uint32_t answer = BoolAnswer();
    if (answer & 1) WriteText(text, PickText());
    return answer;
}
uint32_t __fastcall GetFirstNameFake(void *self, void *, void *text)
{
    Note(2249, self, Where(text));
    const uint32_t answer = BoolAnswer();
    if (answer & 1) WriteText(text, PickText());
    return answer;
}
uint32_t __fastcall StringSetAddRef(void *self, void *) { return Note(2301, self), NextRandom() % 9; }
uint32_t __fastcall StringSetRelease(void *self, void *) { return Note(2302, self), NextRandom() % 9; }
uint32_t __fastcall GetStringIntoFake(void *self, void *, void *out, uint32_t index, int32_t language)
{
    Note(2307, self, Where(out), index, language);
    const uint32_t answer = BoolAnswer();
    if (answer & 1) WriteText(out, PickText());
    return answer;
}

uint32_t __fastcall GetOccupantIdFake(void *self, void *)
{
    Note(2404, self);
    return static_cast<uint32_t>(static_cast<int32_t>(gCase.occupants[(Rel(self) - kSlots) / 0x10]));
}
void __fastcall SetOccupantIdFake(void *self, void *, uint32_t id)
{
    Note(2408, self, id & 0xffffu);
    gCase.occupants[(Rel(self) - kSlots) / 0x10] = static_cast<int16_t>(id);
}

// ---- The harness ----

// One image cell set for a test's length (restored after).
struct ImageCell {
    void **cell;
    void *saved;
    ImageCell(difftest::Context &ctx, uint32_t rva, void *value) : cell(ctx.image.At<void *>(rva)), saved(*cell)
    {
        *cell = value;
    }
    ~ImageCell() { *cell = saved; }
    ImageCell(const ImageCell &) = delete;
    ImageCell &operator=(const ImageCell &) = delete;
};

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block) { ::operator delete(block); }

void SetUpVtables()
{
    Set(gObjVt, 0, &QueryInterfaceFake);
    Set(gObjVt, 13, &GetAttributeFake);
    Set(gObjVt, 14, &SetAttributeFake);
    Set(gObjVt, 15, &GetOwnerWordFake);
    Set(gObjVt, 61, &GetObjectInfoFake);
    Set(gObjVt, 66, &GetSlotCountFake);
    Set(gObjVt, 68, &GetSlotFake);
    Set(gObjVt, 89, &GetTreeOwnerFake);
    Set(gObjVt, 98, &ObjectKindFake);
    Set(gObjVt, 307, &GetDataTablesFake);
    Set(gTreeSimVt, 15, &CallTreeFake);
    Set(gTreeSimVt, 48, &LoadFromFileRefFake);

    Set(gInfoVt, 4, &GetDefinitionFake);
    Set(gInfoVt, 27, &GetLinkedInfoFake);
    Set(gInfoVt, 49, &InfoGetNameIntoFake);
    Set(gInfoVt, 53, &InfoGetDescriptionIntoFake);
    Set(gInfoVt, 66, &GetStringGroupFake);
    Set(gInfoVt, 70, &GetSemiGlobalOwnerFake);
    Set(gStringOwnerVt, 11, &GetPrivateGroupFake);
    Set(gDefinitionVt, 3, &GetFieldFake);

    Set(gResourcesVt, 3, &ResourcesGetResourceFake);
    Set(gPersistVt, 5, &PersistGetResourceFake);
    Set(gPersistVt, 73, &ReadResourceFromSegmentFake);
    Set(gFileRefVt, 11, &GetGroupFake);
    Set(gSerialVt, 1, &SerialAddRef);
    Set(gSerialVt, 2, &SerialRelease);
    Set(gSerialVt, 4, &SerialRead);
    Set(gStreamVt, 8, &StreamGetSint32);
    Set(gStreamVt, 12, &StreamGetFloat32);
    Set(gStreamVt, 18, &StreamGetError);
    Set(gStreamVt, 20, &StreamGetMetadata);
    Set(gVariantVt, 78, &VariantAsUint32Ref);

    Set(gTablesVt, 1, &TablesAddRef);
    Set(gTablesVt, 2, &TablesRelease);
    Set(gTablesVt, 26, &GetValueFake);
    Set(gTreeOwnerVt, 31, &FindTreeFake);
    Set(gGlobalsVt, 10, &GetNeighborManagerFake);
    Set(gNeighboursVt, 16, &GetNeighborFake);
    Set(gNeighbourVt, 10, &GetPersonDataFake);
    Set(gNeighbourVt, 40, &GetDisplayNameFake);
    Set(gPersonVt, 49, &GetFirstNameFake);
    Set(gStringSetVt, 1, &StringSetAddRef);
    Set(gStringSetVt, 2, &StringSetRelease);
    Set(gStringSetVt, 7, &GetStringIntoFake);
    Set(gSlotVt, 4, &GetOccupantIdFake);
    Set(gSlotVt, 8, &SetOccupantIdFake);

    Set(gStringVt, 1, &StringAddRef);
    Set(gStringVt, 2, &StringRelease);
    Set(gStringVt, 4, &StringFromChar);
    Set(gStringVt, 5, &StringToChar);
    Set(gStringVt, 6, &StringData);
    Set(gStringVt, 7, &StringStrlen);
    Set(gStringVt, 19, &StringAppend);
    Set(gStringVt, 26, &StringErase);
    Set(gStringVt, 31, &StringSprintf);

    Set(gPoolVt, 6, &PoolIntern);
    Set(gPoolVt, 7, &PoolRelease);
    gPool.vt = gPoolVt;
    Set(gCommonVt, 20, &CommonGetPool);
    gCommon.vt = gCommonVt;
}

struct Harness {
    ImageCell resources;
    ImageCell persist;
    ImageCell common;
    ImageCell poolCache;
    ImageCell poolGuard;
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    // The world's fakes move with the world, so the service cells are pointed at the current world in Build.
    explicit Harness(difftest::Context &ctx)
        : resources(ctx, 0x10cc2d8, nullptr), persist(ctx, 0x10faf6c, nullptr), common(ctx, 0x10faf64, &gCommon),
          poolCache(ctx, 0x10fc59c, &gPool), poolGuard(ctx, 0x10fc5a0, reinterpret_cast<void *>(INT32_MIN))
    {
        SetUpVtables();
        gHarness = this;
    }
    ~Harness() { gHarness = nullptr; }
    static inline Harness *gHarness = nullptr;
};

// ---- Building ----

void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    gCase = CaseState{};
    gPoolEntries.clear();
    gRandom = r();
    *Harness::gHarness->resources.cell = w.At(kResources);
    *Harness::gHarness->persist.cell = w.At(kPersist);

    w.Put<void *>(0, gObjVt);
    w.Put<void *>(kTreeSimFace, gTreeSimVt);
    w.Link(kContext, kGlobals);
    const std::pair<size_t, void **> fakes[] = {
        {kInfo, gInfoVt},         {kLinked, gInfoVt},         {kStringOwner, gStringOwnerVt},
        {kDefinition, gDefinitionVt}, {kResources, gResourcesVt}, {kPersist, gPersistVt},
        {kFileRef, gFileRefVt},   {kSerial, gSerialVt},       {kStream, gStreamVt},
        {kVariant, gVariantVt},   {kTables, gTablesVt},       {kTables2, gTablesVt},
        {kTreeOwner, gTreeOwnerVt}, {kGlobals, gGlobalsVt},   {kNeighbours, gNeighboursVt},
        {kNeighbour, gNeighbourVt}, {kPerson, gPersonVt},     {kStringSet, gStringSetVt},
    };
    for (const auto &[at, vtable] : fakes) w.Put<void *>(at, vtable);
    for (int i = 0; i < kMaxSlots; ++i) w.Put<void *>(kSlots + 0x10 * static_cast<size_t>(i), gSlotVt);
    for (int i = 0; i < kStringCount; ++i) {
        w.Put<void *>(kStrings + 0x10 * static_cast<size_t>(i), gStringVt);
        gCase.texts[i] = kTexts[r() % std::size(kTexts)];
        gCase.refs[i] = static_cast<int32_t>(r() % 3 + 1);
    }

    // The object's own fields.
    w.Put<uint16_t>(kObjectId, static_cast<uint16_t>(r() % 4 ? r() % 300 : r()));
    if (r() % 4) w.Link(kDataTables, kTables);
    else w.Put<void *>(kDataTables, nullptr), w.PointerCell(kDataTables);

    // Ids: the attributes holding object ids, the slots' occupants and the map between them draw from a small pool.
    const int16_t kIds[] = {0, 1, 2, 3, 7, 8, 30, -1, -5, 0x1234};
    auto id = [&] { return kIds[r() % std::size(kIds)]; };
    for (const uint32_t attribute : {0x2u, 0x5au, 0x5fu, 0xbu, 0x13u})
        gCase.attributes[attribute] = static_cast<uint16_t>(id());
    gCase.slotCount = static_cast<int>(r() % (kMaxSlots + 1));
    for (int i = 0; i < kMaxSlots; ++i) gCase.occupants[i] = id();
    const int entries = static_cast<int>(r() % 6);
    for (int i = 0; i < entries; ++i) {
        const int16_t from = id();
        gCase.idMap[from] = r() % 3 == 0 ? from : id();
    }
}

uint32_t MapHash(const std::map<int16_t, int16_t> &map)
{
    uint32_t h = static_cast<uint32_t>(map.size());
    for (const auto &[from, to] : map)
        h = (h * 31 + static_cast<uint16_t>(from)) * 31 + static_cast<uint16_t>(to);
    return h;
}

// The state the fakes keep off the world: texts, string counts, attributes, occupants, the pool.
void NoteState()
{
    for (int i = 0; i < kStringCount; ++i) Note(990, nullptr, Hash(gCase.texts[i].c_str()), gCase.refs[i]);
    for (const auto &[index, value] : gCase.attributes) Note(991, nullptr, index, value);
    for (int i = 0; i < kMaxSlots; ++i) Note(992, nullptr, static_cast<uint16_t>(gCase.occupants[i]));
    Note(993, nullptr, PoolRefs());
}

} // namespace

// 0x543e20: LookupSnapMessageByCode, slot 194.
DIFF_TEST(TSObject_LookupSnapMessageByCode, 0x543e20)
{
    using Fn = bool(__thiscall *)(void *, uint32_t, cRZAutoRefCount<cIGZString> *);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x543e20);
    const Fn ours = Ours<Fn>(&cTSObject::LookupSnapMessageByCode);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const uint32_t code = NextRandom() % 3 ? NextRandom() % 0x40 : NextRandom();
            uint32_t found;
            {
                cRZAutoRefCount<cIGZString> out;
                if (NextRandom() % 2) out = reinterpret_cast<cIGZString *>(w.At(kStrings + 0x30));
                found = fn(w.data, code, &out);
                cIGZString *const result = out.Get();
                Note(900, nullptr, Where(result), result ? Hash(result->ToChar()) : 0);
            }
            NoteState();
            return found;
        };
    };
    tsworld::Compare(ctx, "LookupSnapMessageByCode", 5000, Build, run(original), run(ours));
}

// 0x533d70: ReadFromFileRef, slot 263 (the old portal reader's Read runs inside it).
DIFF_TEST(TSObject_ReadFromFileRef, 0x533d70)
{
    using Fn = bool(__thiscall *)(void *, void *, int32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x533d70);
    const Fn ours = Ours<Fn>(&cTSObject::ReadFromFileRef);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            static const int32_t kVersions[] = {0x7f, 0x83, 0x84, 0x85, 0, -1};
            const uint32_t pick = NextRandom();
            const int32_t version = pick % 8 < 6 ? kVersions[pick % 8] : static_cast<int32_t>(NextRandom());
            const uint32_t read = fn(w.data, w.At(kFileRef), version);
            NoteState();
            return read;
        };
    };
    tsworld::Compare(ctx, "ReadFromFileRef", 5000, Build, run(original), run(ours));
}

// 0x53a560: RemapObjectIds, slot 288.
DIFF_TEST(TSObject_RemapObjectIds, 0x53a560)
{
    using Fn = bool(__thiscall *)(void *, std::map<int16_t, int16_t> *, int16_t, bool);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x53a560);
    const Fn ours = Ours<Fn>(&cTSObject::RemapObjectIds);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const int16_t offset = static_cast<int16_t>(NextRandom() % 3 ? NextRandom() % 200 : NextRandom());
            const uint32_t runTree = NextRandom() % 4;
            const uint32_t done = fn(w.data, &gCase.idMap, offset, runTree == 1 || runTree == 3);
            Note(901, nullptr, MapHash(gCase.idMap));
            NoteState();
            return done;
        };
    };
    tsworld::Compare(ctx, "RemapObjectIds", 5000, Build, run(original), run(ours));
}

// 0x52f4c0: GetNameInto, slot 299.
DIFF_TEST(TSObject_GetNameInto, 0x52f4c0)
{
    using Fn = void(__thiscall *)(void *, void *, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x52f4c0);
    const Fn ours = Ours<Fn>(&cTSObject::GetNameInto);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            static const uint32_t kArgs[] = {0, 1, 0x100};
            fn(w.data, w.At(kStrings), kArgs[NextRandom() % 3]);
            NoteState();
            return 0u;
        };
    };
    gInfoCanBeNull = false;
    tsworld::Compare(ctx, "GetNameInto", 6000, Build, run(original), run(ours));
    gInfoCanBeNull = true;
}

// 0x52f110: GetDescriptionInto, slot 300.
DIFF_TEST(TSObject_GetDescriptionInto, 0x52f110)
{
    using Fn = void(__thiscall *)(void *, void *, uint32_t);
    Harness harness(ctx);
    const Fn original = ctx.Original<Fn>(0x52f110);
    const Fn ours = Ours<Fn>(&cTSObject::GetDescriptionInto);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            static const uint32_t kArgs[] = {0, 1, 0x100};
            fn(w.data, w.At(kStrings), kArgs[NextRandom() % 3]);
            NoteState();
            return 0u;
        };
    };
    gInfoCanBeNull = false;
    tsworld::Compare(ctx, "GetDescriptionInto", 6000, Build, run(original), run(ours));
    gInfoCanBeNull = true;
}
