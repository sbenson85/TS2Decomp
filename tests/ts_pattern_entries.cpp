// Differential tests for the pattern catalogue's entries: cTSPatternBase and cTSTerrainPaintEntry (src/world/).
//
//   TSPatternEntries_Slots     every slot of both classes (and of the terrain paint face) through each side's own vtable: the
//                              game's on an original-built object, our compiler's on ours; and the functions the
//                              game's tables hold
//   TSPatternEntries_Adapters  each RVA hook adapter against the original function, both on original-built objects; the
//                              entry's own slot holds a trap, so an adapter that went back through the vtable (and so into
//                              its hook) is caught
//   TSPatternEntries_Virtual   queries, saves, loads and copies on objects whose accessors are replaced by logging ones: which
//                              of them are called through the vtable, in what order
//   TSPatternEntries_Lifetime  both constructors and destructors
//   TSPatternEntries_Setters   the non-virtual setters, also those whose folded bodies have no hook
//
// Compared: the result at its declared width, what out-parameters receive, the whole object (both vtable words by the table
// they are, texts by content), every call of the property set, the persist services and the copied entry in order, and
// the blocks deleted with their sizes. The junk above a bool result is not (no caller reads it).
// Narrowing: a paint's texture name or sound suffix is never given as null: the original hands it to std::string, ours takes
// it as no text.
#include "code_patch.h"
#include "difftest.h"
#include "logging_property_set.h"
#include "vt_pairs.h"
#include "world/cTSPatternBase.h"
#include "world/cTSTerrainPaintEntry.h"

#include <iterator>

namespace {

using propfx::KeyServices;
using svcfx::Blob;
using svcfx::Ev;
using vtpair::Side;

constexpr unsigned kEntrySlots = 28, kPaintSlots = 7;
constexpr uint32_t kPaintFace = 0x78;
constexpr uint32_t kUntouched = 0x5a5a5a5a;

uint32_t Bits(float value) { return std::bit_cast<uint32_t>(value); }
uint32_t Address(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

const char *const kTexts[] = {
    "", "a", "fifteen letters", "sixteen letters!", "a text too long for the string's own buffer, so it goes to the heap",
    "another long one, of a different length than the first one has",
};
const char *Text(std::mt19937 &rng) { return kTexts[rng() % std::size(kTexts)]; }
const char *TextOrNull(std::mt19937 &rng) { return rng() % 5 ? Text(rng) : nullptr; }
float Number(std::mt19937 &rng) { return float(int32_t(rng() % 4001) - 2000) / 16.0f; }
cGZPersistResourceKey RandomKey(std::mt19937 &rng)
{
    const uint32_t type = rng(), group = rng() % 3 ? rng() : 0x6f000000u | (rng() & 0xffffff), instance = rng();
    return {type, group, instance, uint32_t(rng())};
}
void LogKey(const cGZPersistResourceKey &key)
{
    for (const uint32_t word : {key.type, key.group, key.instance, key.resource}) Ev(word);
}

// ---- an entry of either side, in a block of ours ----

template <typename Ret, typename... Args> Ret Call(const void *fn, void *self, Args... args)
{
    return reinterpret_cast<Ret(__thiscall *)(void *, Args...)>(const_cast<void *>(fn))(self, args...);
}

struct Entry {
    Side side;
    bool paint;
    uint8_t *block;
    bool alive = true;     // not destroyed by the call under test
    bool released = false; // the block went to a delete

    Entry(Side builder, bool isPaint, bool construct = true)
        : side(builder), paint(isPaint), block(static_cast<uint8_t *>(::operator new(Size())))
    {
        std::memset(block, 0xcd, Size());
        if (construct) Construct(side == Side::Original ? GameAddress<void>(paint ? 0xc9fd20 : 0xc9f920) : nullptr);
    }
    Entry(const Entry &) = delete;
    Entry &operator=(const Entry &) = delete;
    ~Entry()
    {
        if (alive && side == Side::Original) Call<void>(GameAddress<void>(paint ? 0xca0460 : 0xc9ff70), block);
        else if (alive && paint) reinterpret_cast<cTSTerrainPaintEntry *>(block)->~cTSTerrainPaintEntry();
        else if (alive) reinterpret_cast<cTSPatternBase *>(block)->~cTSPatternBase();
        if (!released) ::operator delete(block);
    }

    size_t Size() const { return paint ? sizeof(cTSTerrainPaintEntry) : sizeof(cTSPatternBase); }
    uint32_t &WordAt(uint32_t offset) { return *reinterpret_cast<uint32_t *>(block + offset); }
    std::string &TextAt(uint32_t offset) { return *reinterpret_cast<std::string *>(block + offset); }

    // `constructor`: an original or adapter; null: ours.
    void *Construct(const void *constructor)
    {
        if (constructor) return Call<void *>(constructor, block);
        if (paint) return ::new (block) cTSTerrainPaintEntry;
        return ::new (block) cTSPatternBase;
    }

    // Every field, whatever the setters do.
    void Fill(std::mt19937 &rng, uint32_t references)
    {
        WordAt(4) = references;
        WordAt(8) = rng() % 9;
        TextAt(0x0c) = Text(rng);
        TextAt(0x24) = Text(rng);
        for (uint32_t at = 0x3c; at < 0x50; at += 4) WordAt(at) = rng();
        WordAt(0x50) = Bits(Number(rng));
        WordAt(0x54) = Bits(Number(rng));
        for (const uint32_t at : {0x58u, 0x68u}) *reinterpret_cast<cGZPersistResourceKey *>(block + at) = RandomKey(rng);
        if (!paint) return;
        TextAt(0x7c) = Text(rng);
        TextAt(0x94) = Text(rng);
        WordAt(0xac) = rng();
    }

    void LogState()
    {
        Ev(vtpair::IsTableOf(WordAt(0), side, paint ? cTSTerrainPaintEntry::kVTable : cTSPatternBase::kVTable));
        Ev(WordAt(4));
        Ev(WordAt(8));
        propfx::LogText(TextAt(0x0c).c_str());
        propfx::LogText(TextAt(0x24).c_str());
        for (uint32_t at = 0x3c; at < 0x78; at += 4) Ev(WordAt(at));
        if (!paint) return;
        Ev(vtpair::IsTableOf(WordAt(kPaintFace), side, cTSTerrainPaintEntry::kPaintFaceVTable));
        propfx::LogText(TextAt(0x7c).c_str());
        propfx::LogText(TextAt(0x94).c_str());
        Ev(WordAt(0xac));
    }
};

// A pointer's place in the entry.
void LogPointer(const Entry &entry, const void *pointer)
{
    const uint32_t offset = Address(pointer) - Address(entry.block);
    Ev(offset < entry.Size() ? offset : 0xbad);
}

// ---- the entry CopyFrom copies: both sides call the same one ----

class FakePaint : public cITSTerrainPaintEntry {
public:
    explicit FakePaint(std::mt19937 &rng) : texture(Text(rng)), suffix(Text(rng)), width(rng()) {}
    const char *texture, *suffix;
    uint32_t width;
    int references = 0;

    bool QueryInterface(uint32_t, void **) override { return Ev(0xf0), false; }
    uint32_t AddRef() override { return Ev(0xf1), ++references; }
    uint32_t Release() override { return Ev(0xf2), --references; }
    cITSPatternEntryBase *GetPatternEntry() override { return Ev(0xf3), nullptr; }
    const char *GetTextureName() override { return Ev(0xf4), texture; }
    const char *GetSoundSuffix() override { return Ev(0xf5), suffix; }
    uint32_t GetBrushWidth() override { return Ev(0xf6), width; }
};

class FakeEntry : public cITSPatternEntryBase {
public:
    explicit FakeEntry(std::mt19937 &rng)
        : paint(rng), isPaint(rng() % 2), name(TextOrNull(rng)), description(TextOrNull(rng)), key(RandomKey(rng)),
          stringSetKey(RandomKey(rng)), niceness(Number(rng)), crapScore(Number(rng))
    {
        for (uint32_t &number : numbers) number = rng();
    }
    FakePaint paint;
    bool isPaint;
    const char *name, *description;
    cGZPersistResourceKey key, stringSetKey;
    float niceness, crapScore;
    uint32_t numbers[6];

    bool QueryInterface(uint32_t riid, void **out) override
    {
        Ev(0xe0);
        Ev(riid);
        if (!isPaint) return false;
        *out = static_cast<cITSTerrainPaintEntry *>(&paint);
        paint.AddRef();
        return true;
    }
    uint32_t AddRef() override { return Ev(0xe1), 2; }
    uint32_t Release() override { return Ev(0xe2), 1; }
    cGZPersistResourceKey GetKey() override { return Ev(0xe3), key; }
    bool SetKey(const cGZPersistResourceKey &) override { return Ev(0xe4), false; }
    uint32_t GetType() override { return Ev(0xe5), 0; }
    uint32_t GetGroup() override { return Ev(0xe6), 0; }
    uint32_t GetInstance() override { return Ev(0xe7), 0; }
    bool SetType(uint32_t) override { return Ev(0xe8), false; }
    bool SetGroup(uint32_t) override { return Ev(0xe9), false; }
    bool SetInstance(uint32_t) override { return Ev(0xea), false; }
    uint32_t GetRefCount() override { return Ev(0xeb), 1; }
    cGZPersistResourceKey GetStringSetKey() override { return Ev(0xec), stringSetKey; }
    PatternKind GetPatternKind() override { return Ev(0xed), PatternKind(numbers[0]); }
    const char *GetName() override { return Ev(0xee), name; }
    const char *GetDescription() override { return Ev(0xef), description; }
    float GetNicenessMultiplier() override { return Ev(0xd0), niceness; }
    float GetCrapScore() override { return Ev(0xd1), crapScore; }
    uint32_t GetGuid() override { return Ev(0xd2), numbers[1]; }
    uint32_t GetVersion() override { return Ev(0xd3), numbers[2]; }
    uint32_t GetDeprecated() override { return Ev(0xd4), numbers[3]; }
    uint32_t GetShowInCatalog() override { return Ev(0xd5), numbers[4]; }
    uint32_t GetCost() override { return Ev(0xd6), numbers[5]; }
    void SaveToPropertySet(cIGZPropertySetString *) override { Ev(0xd7); }
    void LoadFromPropertySet(cIGZPropertySetString *, cIGZUnknown *) override { Ev(0xd8); }
    void CopyFrom(cITSPatternEntryBase *) override { Ev(0xd9); }
    bool SetStringSetKey(const cGZPersistResourceKey &) override { return Ev(0xda), false; }
};

// ---- a property set as a pattern file has it, with gaps and values of the wrong type ----

const char *const kTypeNames[] = {
    "floor", "wall", "roof", "fence", "canh", "terrainPaint", // the six, and then: other case, near misses, nothing
    "Floor", "WALL", "terrainpaint", "TerrainPaint", "floo", "floors", "terrain", "", "unknown",
};

void PutKey(propfx::LoggingPropertySet &set, std::mt19937 &rng, const std::string &prefix, uint32_t fileGroup)
{
    if (rng() % 5) set.Put(prefix + "restypeid", uint32_t(rng()));
    if (rng() % 5) set.Put(prefix + "groupid", KeyServices::Group(rng, fileGroup));
    if (rng() % 5) set.Put(prefix + "id", uint32_t(rng()));
}

void FillSet(propfx::LoggingPropertySet &set, std::mt19937 &rng, uint32_t fileGroup)
{
    for (const char *name : {"name", "description", "texturetname", "soundsuffix"}) {
        if (rng() % 4) set.Put(name, std::string(Text(rng)));
        else if (rng() % 2) set.Put(name, uint32_t(rng()));
    }
    for (const char *name : {"guid", "cost", "version", "deprecated", "showincatalog", "brushwidth"}) {
        if (rng() % 4) set.Put(name, uint32_t(rng()));
        else if (rng() % 2) set.Put(name, std::string("text"));
    }
    for (const char *name : {"nicenessmultiplier", "crapscore"}) {
        if (rng() % 4) set.Put(name, Number(rng));
        else if (rng() % 2) set.Put(name, uint32_t(rng()));
    }
    if (rng() % 6) set.Put("type", std::string(kTypeNames[rng() % std::size(kTypeNames)]));
    PutKey(set, rng, "resource", fileGroup);
    PutKey(set, rng, "stringset", fileGroup);
}

void *__fastcall NoFramework(void *, void *) { return nullptr; }

// ---- one call of a slot's function ----

struct Scene {
    std::mt19937 &rng;
    shape::DeleteRecorder &deletes;
    uint32_t fileGroup;
};

void LogDeletes(Entry &entry, shape::DeleteRecorder &deletes)
{
    Ev(deletes.Count());
    for (int i = 0; i < deletes.Count(); ++i) {
        const bool isEntry = deletes.At(i).block == entry.block;
        Ev(isEntry);
        Ev(deletes.At(i).size);
        entry.released |= isEntry;
    }
}

void CallQueryInterface(const void *fn, void *self, Entry &entry, std::mt19937 &rng)
{
    const uint32_t ids[] = {1, 0x456b8f1d, 0xac8ce8f0, 0x4dcadb79, 0, 0xac8ce8f1, 0x4dcadb78, uint32_t(rng())};
    void *out = reinterpret_cast<void *>(uintptr_t(kUntouched));
    Ev(Call<bool>(fn, self, ids[rng() % std::size(ids)], &out));
    if (Address(out) == kUntouched) Ev(kUntouched);
    else LogPointer(entry, out);
}

void CallRelease(const void *fn, void *self, Entry &entry, shape::DeleteRecorder &deletes)
{
    deletes.Begin();
    const uint32_t left = Call<uint32_t>(fn, self);
    deletes.End();
    Ev(left);
    LogDeletes(entry, deletes);
    entry.alive = !entry.released;
}

// A text slot: the entry's own text, not a copy.
void CallTextSlot(const void *fn, void *self, Entry &entry, uint32_t offset)
{
    const char *const text = Call<const char *>(fn, self);
    propfx::LogText(text);
    Ev(text == entry.TextAt(offset).c_str());
}

// Calls `fn`, a slot function of the entry's primary vtable, with arguments drawn for the slot.
void CallEntrySlot(const void *fn, unsigned slot, Entry &entry, Scene &scene)
{
    std::mt19937 &rng = scene.rng;
    void *const self = entry.block;
    switch (slot) {
    case 0: CallQueryInterface(fn, self, entry, rng); break;
    case 2: CallRelease(fn, self, entry, scene.deletes); break;
    case 3:
    case 12: {
        cGZPersistResourceKey key = {kUntouched, kUntouched, kUntouched, kUntouched};
        Ev(Call<cGZPersistResourceKey *>(fn, self, &key) == &key);
        LogKey(key);
        break;
    }
    case 4:
    case 27: {
        const cGZPersistResourceKey key = RandomKey(rng);
        Ev(Call<bool>(fn, self, &key));
        LogKey(key);
        break;
    }
    case 8:
    case 9:
    case 10: Ev(Call<bool>(fn, self, uint32_t(rng()))); break;
    case 14: CallTextSlot(fn, self, entry, 0x0c); break;
    case 15: CallTextSlot(fn, self, entry, 0x24); break;
    case 16:
    case 17: Ev(Bits(Call<float>(fn, self))); break;
    case 23: {
        propfx::LoggingPropertySet set;
        Call<void>(fn, self, static_cast<cIGZPropertySetString *>(&set));
        break;
    }
    case 24: {
        propfx::LoggingPropertySet set;
        FillSet(set, rng, scene.fileGroup);
        Call<void>(fn, self, static_cast<cIGZPropertySetString *>(&set), rng() % 4 ? KeyServices::Segment() : nullptr);
        break;
    }
    case 25: {
        const uint32_t flags = rng() % 2;
        scene.deletes.Begin();
        void *const result = Call<void *>(fn, self, flags);
        scene.deletes.End();
        Ev(result == self);
        LogDeletes(entry, scene.deletes);
        entry.alive = false;
        break;
    }
    case 26: {
        FakeEntry other(rng);
        Call<void>(fn, self, static_cast<cITSPatternEntryBase *>(&other));
        Ev(other.paint.references);
        break;
    }
    default: Ev(Call<uint32_t>(fn, self)); break; // AddRef and the plain getters: 1, 5-7, 11, 13, 18-22
    }
}

// The same for the terrain paint face; `fn` takes the face.
void CallPaintSlot(const void *fn, unsigned slot, Entry &entry, Scene &scene)
{
    void *const face = entry.block + kPaintFace;
    switch (slot) {
    case 0: CallQueryInterface(fn, face, entry, scene.rng); break;
    case 2: CallRelease(fn, face, entry, scene.deletes); break;
    case 3: LogPointer(entry, Call<void *>(fn, face)); break;
    case 4: CallTextSlot(fn, face, entry, 0x7c); break;
    case 5: CallTextSlot(fn, face, entry, 0x94); break;
    default: Ev(Call<uint32_t>(fn, face)); break; // 1 AddRef, 6 GetBrushWidth
    }
}

// A side's run: a filled entry, `act` on it, then the state it is left in (when it still is one).
template <typename Act> Blob Run(Side side, bool paint, uint32_t seed, shape::DeleteRecorder &deletes, Act &&act)
{
    std::mt19937 rng(seed);
    svcfx::ResetAll();
    svcfx::Globals globals;
    const uint32_t fileGroup = rng() % 2 ? 0x7f000000u | (rng() & 0xffffff) : rng();
    KeyServices::Install(globals, rng, fileGroup);
    if (rng() % 4 == 0) {
        svcfx::detail::gDirectorVT[12] = reinterpret_cast<void *>(&NoFramework);
        globals.Set(KeyServices::kFrameworkCell, nullptr);
    }
    {
        Entry entry(side, paint);
        const uint32_t counts[] = {0, 1, 1, 2, 3, 0x80000000u, 0xffffffffu};
        entry.Fill(rng, counts[rng() % std::size(counts)]);
        Scene scene{rng, deletes, fileGroup};
        act(entry, scene);
        if (entry.alive) entry.LogState();
        svcfx::CaptureFakes(svcfx::gEv);
        deletes.Release();
    }
    return svcfx::gEv;
}

// ---- accessors that only log, put in a copy of either side's vtables ----

struct Canned {
    cGZPersistResourceKey key, stringSetKey;
    uint32_t numbers[6];
    float scores[2];
    const char *texts[4];
} gCanned;

template <uint32_t Slot, uint32_t Value = 0> uint32_t __fastcall LogNumber(void *)
{
    return Ev(0xa00 + Slot), gCanned.numbers[Value];
}
template <uint32_t Slot, uint32_t Value> float __fastcall LogScore(void *) { return Ev(0xa00 + Slot), gCanned.scores[Value]; }
template <uint32_t Slot, uint32_t Value> const char *__fastcall LogTextSlot(void *)
{
    return Ev(0xa00 + Slot), gCanned.texts[Value];
}
template <uint32_t Slot> cGZPersistResourceKey *__fastcall LogGetKey(void *, void *, cGZPersistResourceKey *out)
{
    Ev(0xa00 + Slot);
    *out = Slot == 3 ? gCanned.key : gCanned.stringSetKey;
    return out;
}
template <uint32_t Slot> bool __fastcall LogSetKey(void *, void *, const cGZPersistResourceKey &key)
{
    Ev(0xa00 + Slot);
    LogKey(key);
    return false;
}

struct LoggingTables {
    void *entry[kEntrySlots], *paint[kPaintSlots];

    LoggingTables(Entry &object, std::mt19937 &rng)
    {
        gCanned.key = RandomKey(rng);
        gCanned.stringSetKey = RandomKey(rng);
        for (uint32_t &number : gCanned.numbers) number = rng();
        gCanned.numbers[0] = rng() % 8; // the kind
        for (float &score : gCanned.scores) score = Number(rng);
        for (const char *&text : gCanned.texts) text = Text(rng);

        const auto put = [](void **table, unsigned slot, auto fn) { table[slot] = reinterpret_cast<void *>(fn); };
        std::memcpy(entry, shape::VTableAt(object.block, 0), sizeof(entry));
        put(entry, 1, &LogNumber<1>);
        put(entry, 3, &LogGetKey<3>);
        put(entry, 4, &LogSetKey<4>);
        put(entry, 12, &LogGetKey<12>);
        put(entry, 13, &LogNumber<13, 0>);
        put(entry, 14, &LogTextSlot<14, 0>);
        put(entry, 15, &LogTextSlot<15, 1>);
        put(entry, 16, &LogScore<16, 0>);
        put(entry, 17, &LogScore<17, 1>);
        put(entry, 18, &LogNumber<18, 1>);
        put(entry, 19, &LogNumber<19, 2>);
        put(entry, 20, &LogNumber<20, 3>);
        put(entry, 21, &LogNumber<21, 4>);
        put(entry, 22, &LogNumber<22, 5>);
        put(entry, 27, &LogSetKey<27>);
        shape::VTableAt(object.block, 0) = entry;
        if (!object.paint) return;
        std::memcpy(paint, shape::VTableAt(object.block, kPaintFace), sizeof(paint));
        put(paint, 4, &LogTextSlot<0x104, 2>);
        put(paint, 5, &LogTextSlot<0x105, 3>);
        put(paint, 6, &LogNumber<0x106, 1>);
        shape::VTableAt(object.block, kPaintFace) = paint;
    }
};

// ---- which functions the slots hold ----

// The game's tables, slot by slot: what TSPatternEntries_Slots reaches through each of them. Bodies folded with other
// classes' (of another family) and those under 5 bytes have no hook; they are in effect through our own vtables.
constexpr uint32_t kBaseFunctions[kEntrySlots] = {
    0xca3030, 0x148fb0, 0xca4610, 0xca2860, 0xca47f0, 0x1dff70, 0x229b60, 0x230120, 0xca4960, 0x6101c0,
    0x4cb7c0, 0x147a30, 0xb7a6f0, 0x46390,  0x154780, 0x4da230, 0xca2a30, 0x4db660, 0x1674b0, 0x1674c0,
    0x145520, 0x169f60, 0x1674d0, 0xca1bc0, 0xca3a60, 0xca05c0, 0xca0f60, 0xb81a20,
};
constexpr uint32_t kTerrainPaintFunctions[kEntrySlots] = {
    0xca3130, 0x146a50, 0xca4600, 0xca2860, 0xca47f0, 0x1dff70, 0x229b60, 0x230120, 0xca4960, 0x6101c0,
    0x4cb7c0, 0x147a30, 0xb7a6f0, 0x46390,  0x154780, 0x4da230, 0xca2a30, 0x4db660, 0x1674b0, 0x1674c0,
    0x145520, 0x169f60, 0x1674d0, 0xca2680, 0xca4480, 0xca0660, 0xca11e0, 0xb81a20,
};
constexpr uint32_t kPaintFaceFunctions[kPaintSlots] = {
    0xca3161, 0xca0aef, 0xca4605, 0x2b6ed0, 0xb7b760, 0xca1430, 0x147800,
};

template <unsigned N> void CheckTable(difftest::Context &ctx, uint32_t table, const uint32_t (&functions)[N])
{
    for (unsigned slot = 0; slot < N; ++slot) {
        ++ctx.cases;
        if (shape::GameVTable(table)[slot] != GameAddress<void>(functions[slot]))
            ctx.Fail("slot %u of the game's table %#x is not %#x", slot, table, functions[slot]);
    }
}

// ---- the hooked functions and their adapters ----

int gTrapped = 0;

struct Adapter {
    bool paint;
    unsigned slot;
    uint32_t rva;
    const void *ours;
    unsigned words;    // stack arguments
    bool face = false; // a slot of the terrain paint face's table
};
using Base = cTSPatternBaseAdapters;
using Paint = cTSTerrainPaintEntryAdapters;
#define ADAPTER(paint, slot, rva, fn, words) {paint, slot, rva, reinterpret_cast<const void *>(&fn), words}
const Adapter kAdapters[] = {
    ADAPTER(false, 0, 0xca3030, Base::QueryInterface, 2),
    ADAPTER(false, 2, 0xca4610, Base::Release, 0),
    ADAPTER(false, 3, 0xca2860, Base::GetKey, 1),
    ADAPTER(false, 4, 0xca47f0, Base::SetKey, 1),
    ADAPTER(false, 8, 0xca4960, Base::SetType, 1),
    ADAPTER(false, 23, 0xca1bc0, Base::SaveToPropertySet, 1),
    ADAPTER(false, 24, 0xca3a60, Base::LoadFromPropertySet, 2),
    ADAPTER(false, 25, 0xca05c0, Base::DeletingDestructor, 1),
    ADAPTER(false, 26, 0xca0f60, Base::CopyFrom, 1),
    ADAPTER(true, 0, 0xca3130, Paint::QueryInterface, 2),
    ADAPTER(true, 23, 0xca2680, Paint::SaveToPropertySet, 1),
    ADAPTER(true, 24, 0xca4480, Paint::LoadFromPropertySet, 2),
    ADAPTER(true, 25, 0xca0660, Paint::DeletingDestructor, 1),
    ADAPTER(true, 26, 0xca11e0, Paint::CopyFrom, 1),
    {true, 5, 0xca1430, reinterpret_cast<const void *>(&Paint::GetSoundSuffix), 0, true},
};
#undef ADAPTER

Blob RunAdapter(const Adapter &adapter, const void *fn, uint32_t seed, shape::DeleteRecorder &deletes)
{
    return Run(Side::Original, adapter.paint, seed, deletes, [&](Entry &entry, Scene &scene) {
        void *table[kEntrySlots];
        const uint32_t at = adapter.face ? kPaintFace : 0;
        void **const game = shape::VTableAt(entry.block, at);
        std::memcpy(table, game, (adapter.face ? kPaintSlots : kEntrySlots) * sizeof(void *));
        table[adapter.slot] = shape::TrapFor<&shape::Count<gTrapped>>(adapter.words);
        shape::VTableAt(entry.block, at) = table;
        (adapter.face ? CallPaintSlot : CallEntrySlot)(fn, adapter.slot, entry, scene);
        if (entry.alive) shape::VTableAt(entry.block, at) = game;
    });
}

// A setter with drawn values: the original, ours, and the hook's adapter where it has one.
template <typename Arg>
void RunSetter(difftest::Context &ctx, shape::DeleteRecorder &deletes, const char *name, bool paint, uint32_t rva,
               const void *adapter, void (*ours)(Entry &, Arg), Arg (*draw)(std::mt19937 &))
{
    for (uint32_t seed = 1; seed <= 60; ++seed) {
        const auto run = [&](Side side, auto &&set) {
            return Run(side, paint, seed, deletes, [&](Entry &entry, Scene &scene) { set(entry, draw(scene.rng)); });
        };
        const auto call = [](const void *fn) { return [fn](Entry &entry, Arg value) { Call<void>(fn, entry.block, value); }; };
        const Blob original = run(Side::Original, call(GameAddress<void>(rva)));
        svcfx::Same(ctx, original, run(Side::Ours, ours), name, seed);
        if (adapter) svcfx::Same(ctx, original, run(Side::Original, call(adapter)), name, seed);
    }
}

uint32_t DrawWord(std::mt19937 &rng) { return rng(); }
cTSPatternBase &AsBase(Entry &entry) { return *reinterpret_cast<cTSPatternBase *>(entry.block); }
cTSTerrainPaintEntry &AsPaint(Entry &entry) { return *reinterpret_cast<cTSTerrainPaintEntry *>(entry.block); }

struct Scope {
    svcfx::AllocatorScope allocators;
    shape::CodePatch allocate{0x824632u, shape::CodeOf(&propfx::NewForImage)};
    shape::DeleteRecorder deletes; // also the image's deletes
};

} // namespace

DIFF_TEST(TSPatternEntries_Slots, 0xca1bc0)
{
    CheckTable(ctx, cTSPatternBase::kVTable, kBaseFunctions);
    CheckTable(ctx, cTSTerrainPaintEntry::kVTable, kTerrainPaintFunctions);
    CheckTable(ctx, cTSTerrainPaintEntry::kPaintFaceVTable, kPaintFaceFunctions);
    Scope scope;
    for (const bool paint : {false, true}) {
        for (unsigned slot = 0; slot < kEntrySlots; ++slot) {
            const uint32_t seeds = slot == 24 ? 1500 : slot == 23 || slot == 26 ? 400 : 100;
            char name[60];
            std::snprintf(name, sizeof(name), "%s slot %u", paint ? "cTSTerrainPaintEntry" : "cTSPatternBase", slot);
            for (uint32_t seed = 1; seed <= seeds; ++seed) {
                const auto run = [&](Side side) {
                    return Run(side, paint, seed, scope.deletes, [&](Entry &entry, Scene &scene) {
                        CallEntrySlot(shape::VTableAt(entry.block, 0)[slot], slot, entry, scene);
                    });
                };
                const Blob original = run(Side::Original);
                svcfx::Same(ctx, original, run(Side::Ours), name, seed);
            }
        }
    }
    for (unsigned slot = 0; slot < kPaintSlots; ++slot) {
        char name[60];
        std::snprintf(name, sizeof(name), "terrain paint face slot %u", slot);
        for (uint32_t seed = 1; seed <= 100; ++seed) {
            const auto run = [&](Side side) {
                return Run(side, true, seed, scope.deletes, [&](Entry &entry, Scene &scene) {
                    CallPaintSlot(shape::VTableAt(entry.block, kPaintFace)[slot], slot, entry, scene);
                });
            };
            const Blob original = run(Side::Original);
            svcfx::Same(ctx, original, run(Side::Ours), name, seed);
        }
    }
}

DIFF_TEST(TSPatternEntries_Adapters, 0xca3a60)
{
    Scope scope;
    gTrapped = 0;
    for (const Adapter &adapter : kAdapters) {
        char name[60];
        std::snprintf(name, sizeof(name), "adapter of %#x", adapter.rva);
        for (uint32_t seed = 1; seed <= 200; ++seed) {
            const Blob original = RunAdapter(adapter, GameAddress<void>(adapter.rva), seed, scope.deletes);
            svcfx::Same(ctx, original, RunAdapter(adapter, adapter.ours, seed, scope.deletes), name, seed);
        }
    }
    ++ctx.cases;
    if (gTrapped) ctx.Fail("%d calls went back through the entry's own slot", gTrapped);
}

DIFF_TEST(TSPatternEntries_Virtual, 0xca0f60)
{
    Scope scope;
    for (const bool paint : {false, true}) {
        for (const unsigned slot : {0u, 23u, 24u, 26u}) {
            char name[60];
            std::snprintf(name, sizeof(name), "%s slot %u, logging accessors", paint ? "terrain paint" : "base", slot);
            for (uint32_t seed = 1; seed <= 300; ++seed) {
                const auto run = [&](Side side) {
                    return Run(side, paint, seed, scope.deletes, [&](Entry &entry, Scene &scene) {
                        void **const own = shape::VTableAt(entry.block, 0);
                        void **const ownPaint = paint ? shape::VTableAt(entry.block, kPaintFace) : nullptr;
                        const LoggingTables tables(entry, scene.rng);
                        CallEntrySlot(own[slot], slot, entry, scene);
                        shape::VTableAt(entry.block, 0) = own;
                        if (paint) shape::VTableAt(entry.block, kPaintFace) = ownPaint;
                    });
                };
                const Blob original = run(Side::Original);
                svcfx::Same(ctx, original, run(Side::Ours), name, seed);
            }
        }
    }
}

DIFF_TEST(TSPatternEntries_Lifetime, 0xc9f920)
{
    Scope scope;
    for (const bool paint : {false, true}) {
        const auto construct = [&](Side side, const void *constructor) {
            svcfx::ResetAll();
            Entry entry(side, paint, false);
            Ev(entry.Construct(constructor) == entry.block);
            entry.LogState();
            return svcfx::gEv;
        };
        const void *const constructor = paint ? reinterpret_cast<const void *>(&Paint::Constructor)
                                              : reinterpret_cast<const void *>(&Base::Constructor);
        const Blob built = construct(Side::Original, GameAddress<void>(paint ? 0xc9fd20 : 0xc9f920));
        svcfx::Same(ctx, built, construct(Side::Ours, nullptr), "constructor", paint);
        svcfx::Same(ctx, built, construct(Side::Ours, constructor), "constructor adapter", paint);

        const void *const destructor = paint ? reinterpret_cast<const void *>(&Paint::Destructor)
                                             : reinterpret_cast<const void *>(&Base::Destructor);
        for (uint32_t seed = 1; seed <= 100; ++seed) {
            const auto destroy = [&](const void *fn) {
                return Run(Side::Original, paint, seed, scope.deletes, [&](Entry &entry, Scene &scene) {
                    scene.deletes.Begin();
                    Call<void>(fn, entry.block);
                    scene.deletes.End();
                    LogDeletes(entry, scene.deletes); // the long texts, last member first
                    entry.alive = false;
                });
            };
            const Blob original = destroy(GameAddress<void>(paint ? 0xca0460 : 0xc9ff70));
            svcfx::Same(ctx, original, destroy(destructor), "destructor", seed);
        }
    }
}

DIFF_TEST(TSPatternEntries_Setters, 0xca4810)
{
    Scope scope;
    const auto text = [&](const char *name, bool paint, uint32_t rva, const void *adapter, void (*ours)(Entry &, const char *)) {
        RunSetter<const char *>(ctx, scope.deletes, name, paint, rva, adapter, ours, paint ? &Text : &TextOrNull);
    };
    const auto word = [&](const char *name, bool paint, uint32_t rva, void (*ours)(Entry &, uint32_t)) {
        RunSetter<uint32_t>(ctx, scope.deletes, name, paint, rva, nullptr, ours, &DrawWord);
    };
    const auto score = [&](const char *name, uint32_t rva, const void *adapter, void (*ours)(Entry &, float)) {
        RunSetter<float>(ctx, scope.deletes, name, false, rva, adapter, ours, &Number);
    };
    text("SetName", false, 0xca4810, nullptr, [](Entry &e, const char *value) { AsBase(e).SetName(value); });
    text("SetDescription", false, 0xca4710, nullptr, [](Entry &e, const char *value) { AsBase(e).SetDescription(value); });
    word("SetKind", false, 0x14a260, [](Entry &e, uint32_t value) { AsBase(e).SetKind(PatternKind(value)); });
    word("SetGuid", false, 0x20c6f0, [](Entry &e, uint32_t value) { AsBase(e).SetGuid(value); });
    word("SetVersion", false, 0x3bdbd0, [](Entry &e, uint32_t value) { AsBase(e).SetVersion(value); });
    word("SetCost", false, 0x3326e0, [](Entry &e, uint32_t value) { AsBase(e).SetCost(value); });
    word("SetDeprecated", false, 0x1e4d40, [](Entry &e, uint32_t value) { AsBase(e).SetDeprecated(value); });
    word("SetShowInCatalog", false, 0x3a6450, [](Entry &e, uint32_t value) { AsBase(e).SetShowInCatalog(value); });
    score("SetNicenessMultiplier", 0xca4850, reinterpret_cast<const void *>(&Base::SetNicenessMultiplier),
          [](Entry &e, float value) { AsBase(e).SetNicenessMultiplier(value); });
    score("SetCrapScore", 0x4dc9d0, nullptr, [](Entry &e, float value) { AsBase(e).SetCrapScore(value); });
    text("SetTextureName", true, 0xca48d0, reinterpret_cast<const void *>(&Paint::SetTextureName),
         [](Entry &e, const char *value) { AsPaint(e).SetTextureName(value); });
    text("SetSoundSuffix", true, 0xbd4190, nullptr, [](Entry &e, const char *value) { AsPaint(e).SetSoundSuffix(value); });
    word("SetBrushWidth", true, 0x4820e0, [](Entry &e, uint32_t value) { AsPaint(e).SetBrushWidth(value); });
}
