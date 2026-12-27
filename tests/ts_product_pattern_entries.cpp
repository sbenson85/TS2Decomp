// Differential tests for the pattern catalogue's entry classes cTSCANHEntry, cTSFenceEntry, cTSRoofPatternEntry and
// cTSProductPatternEntry (src/world/).
//
//   ProductPatternEntries_Slots     the slots each class overrides and every slot of its own face, through each side's own
//                                   vtable: the game's on an original-built object, our compiler's on ours; and the
//                                   functions the game's tables hold (the inherited slots are cTSPatternBase's own, which
//                                   ts_pattern_entries.cpp tests)
//   ProductPatternEntries_Virtual   queries, saves, loads and copies on objects whose accessors are replaced by logging
//                                   ones: which of them are called through the vtables, in what order
//   ProductPatternEntries_Lifetime  the constructors and destructors
//   ProductPatternEntries_Setters   the non-virtual setters, also those whose folded bodies have no hook
//
// Compared: the result at its declared width, what out-parameters receive, the whole object (both vtable words by the table
// they are, texts by content), every call of the property set, the persist services and the copied entry in order, and
// the blocks deleted with their sizes. The junk above a bool result is not (no caller reads it).
//
// Narrowings:
//   0xc9f7b0: a new cTSCANHEntry's placement surface and thumbnail key are not compared: the original's constructor leaves
//     them as the memory was (it writes the numbers from +0xb0 to +0xb8 only, 0xc9f816), ours sets 0 (checked).
//   0xca1110: a roof pattern's texture is never null here: the original's setters read the text unchecked (0xca48b0), and so
//     do ours; an entry's texts are never null.
#include "code_patch.h"
#include "difftest.h"
#include "game/owned.h"
#include "logging_property_set.h"
#include "vt_pairs.h"
#include "world/cTSCANHEntry.h"
#include "world/cTSFenceEntry.h"
#include "world/cTSProductPatternEntry.h"
#include "world/cTSRoofPatternEntry.h"

#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

#pragma comment(linker, "/alternatename:_ts2_cTSCANHEntry_vftable=??_7cTSCANHEntry@@6BcTSPatternBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSCANHEntry_object_vftable=??_7cTSCANHEntry@@6BcITSCANHEntry@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSFenceEntry_vftable=??_7cTSFenceEntry@@6BcTSPatternBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSFenceEntry_fence_vftable=??_7cTSFenceEntry@@6BcITSFenceEntry@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSRoofPatternEntry_vftable=??_7cTSRoofPatternEntry@@6BcTSPatternBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSRoofPatternEntry_roof_vftable=??_7cTSRoofPatternEntry@@6BcITSRoofPatternEntry@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSProductPatternEntry_vftable=??_7cTSProductPatternEntry@@6BcTSPatternBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSProductPatternEntry_covering_vftable=??_7cTSProductPatternEntry@@6BcITSProductPatternEntry@@@")
extern "C" {
extern const OwnedVTable ts2_cTSCANHEntry_vftable, ts2_cTSCANHEntry_object_vftable;
extern const OwnedVTable ts2_cTSFenceEntry_vftable, ts2_cTSFenceEntry_fence_vftable;
extern const OwnedVTable ts2_cTSRoofPatternEntry_vftable, ts2_cTSRoofPatternEntry_roof_vftable;
extern const OwnedVTable ts2_cTSProductPatternEntry_vftable, ts2_cTSProductPatternEntry_covering_vftable;
}

namespace {

using propfx::KeyServices;
using svcfx::Blob;
using svcfx::Ev;
using vtpair::Side;

template <const OwnedVTable &Table> const void *Own() { return &Table; }
const vtpair::Entry kPairs[] = {
    {"cTSCANHEntry", 0xeb5074, &Own<ts2_cTSCANHEntry_vftable>},
    {"cTSCANHEntry+0x78", 0xeb50e8, &Own<ts2_cTSCANHEntry_object_vftable>},
    {"cTSFenceEntry", 0xeb4fc4, &Own<ts2_cTSFenceEntry_vftable>},
    {"cTSFenceEntry+0x78", 0xeb5038, &Own<ts2_cTSFenceEntry_fence_vftable>},
    {"cTSRoofPatternEntry", 0xeb4f24, &Own<ts2_cTSRoofPatternEntry_vftable>},
    {"cTSRoofPatternEntry+0x78", 0xeb4f98, &Own<ts2_cTSRoofPatternEntry_roof_vftable>},
    {"cTSProductPatternEntry", 0xeb4e84, &Own<ts2_cTSProductPatternEntry_vftable>},
    {"cTSProductPatternEntry+0x78", 0xeb4ef8, &Own<ts2_cTSProductPatternEntry_covering_vftable>},
};
REGISTER_VT_PAIRS(kPairs);

constexpr unsigned kEntrySlots = 28, kMaxFaceSlots = 14;
constexpr uint32_t kFace = 0x78;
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
uint32_t DrawWord(std::mt19937 &rng) { return rng(); }

// ---- the classes ----

enum FieldKind { kText, kNumber, kFloat };
struct Field {
    uint32_t at;
    FieldKind kind;
    unsigned slot;        // of the own face
    const char *property; // as LoadFromPropertySet spells it
    bool built = true;    // false: the original's constructor leaves it as it was
};
struct Class {
    const char *name;
    size_t size;
    uint32_t constructor, destructor;
    uint32_t vtable, faceVTable;
    uint32_t iid; // of the own face
    unsigned faceSlots;
    std::vector<Field> fields;
    void (*construct)(void *memory);
    void (*destroy)(void *entry);
    uint32_t overrides[5]; // slots 0, 23, 24, 25, 26
    uint32_t faceFunctions[kMaxFaceSlots];
};
template <class T> void Construct(void *memory) { ::new (memory) T; }
template <class T> void Destroy(void *entry)
{
    auto *const self = static_cast<T *>(entry);
    self->T::~T();
}

const Class kClasses[] = {
    {"cTSCANHEntry", sizeof(cTSCANHEntry), 0xc9f7b0, 0xc9fda0, 0xeb5074, 0xeb50e8, cITSCANHEntry::kIid, 12,
     {{0x7c, kText, 4, "modelname"},
      {0x94, kText, 9, "sort"},
      {0xac, kNumber, 7, "placementSurface", false},
      {0xb0, kNumber, 5, "allowedinlot"},
      {0xb4, kNumber, 8, "allowedonroad"},
      {0xb8, kNumber, 6, "removeonlotplop"},
      {0xbc, kNumber, 10, "thumbnailgroupid", false},
      {0xc0, kNumber, 11, "thumbnailinstanceid", false}},
     &Construct<cTSCANHEntry>, &Destroy<cTSCANHEntry>,
     {0xca2fb0, 0xca1450, 0xca3380, 0xca0560, 0xca0d50},
     {0xca2fe1, 0xca0aef, 0xca4605, 0x2b6ed0, 0xb7b760, 0x1694c0, 0x1674c0, 0x147800, 0x1674b0, 0xca1430, 0x1674d0,
      0x145520}},
    {"cTSFenceEntry", sizeof(cTSFenceEntry), 0xc9f840, 0xc9fe60, 0xeb4fc4, 0xeb5038, cITSFenceEntry::kIid, 14,
     {{0x7c, kText, 4, "rail"},
      {0x94, kText, 5, "diagrail"},
      {0xac, kText, 6, "post"},
      {0xc4, kNumber, 8, "maywalkover"},
      {0xc8, kNumber, 10, "ishalfwall"},
      {0xcc, kNumber, 9, "posttilespacing"},
      {0xd0, kNumber, 11, "bearsload"},
      {0xd4, kNumber, 12, "noshadow"},
      {0xd8, kNumber, 13, "isgreenhouse"},
      {0xdc, kFloat, 7, "height"}},
     &Construct<cTSFenceEntry>, &Destroy<cTSFenceEntry>,
     {0xca2ff0, 0xca1790, 0xca3690, 0xca0590, 0xca0e40},
     {0xca3021, 0xca0aef, 0xca4605, 0x2b6ed0, 0xb7b760, 0xca1430, 0xca2e60, 0xca2870, 0x169f60, 0x16e970, 0x1e0950,
      0x1dff70, 0x229b60, 0x230120}},
    {"cTSRoofPatternEntry", sizeof(cTSRoofPatternEntry), 0xc9fc40, 0xca02a0, 0xeb4f24, 0xeb4f98,
     cITSRoofPatternEntry::kIid, 10,
     {{0x7c, kText, 5, "texturetop"},
      {0x94, kText, 6, "texturetopbump"},
      {0xac, kText, 7, "textureunder"},
      {0xc4, kText, 8, "textureedges"},
      {0xdc, kText, 9, "texturetrim"},
      {0xf4, kNumber, 4, "mayusebump"}},
     &Construct<cTSRoofPatternEntry>, &Destroy<cTSRoofPatternEntry>,
     {0xca30f0, 0xca23d0, 0xca4200, 0xca0630, 0xca1110},
     {0xca3121, 0xca0aef, 0xca4605, 0x2b6ed0, 0x24a310, 0xb7b760, 0xca1430, 0xca2e60, 0xca1440, 0xca4990}},
    {"cTSProductPatternEntry", sizeof(cTSProductPatternEntry), 0xc9fb80, 0xca0130, 0xeb4e84, 0xeb4ef8,
     cITSProductPatternEntry::kIid, 10,
     {{0x7c, kText, 4, "material"},
      {0x94, kText, 7, "surfacetype"},
      {0xac, kText, 6, "subsort"},
      {0xc4, kText, 5, "filename"},
      {0xdc, kNumber, 8, "brightness"},
      {0xe0, kFloat, 9, "routingcost"}},
     &Construct<cTSProductPatternEntry>, &Destroy<cTSProductPatternEntry>,
     {0xca30b0, 0xca2120, 0xca3f70, 0xca0600, 0xca1040},
     {0xca30e1, 0xca0aef, 0xca4605, 0x2b6ed0, 0xb7b760, 0xca1440, 0xca2e60, 0xca1430, 0x22fca0, 0x22fcb0}},
};
constexpr unsigned kOverridden[] = {0, 23, 24, 25, 26};

// ---- an entry of either side, in a block of ours ----

template <typename Ret, typename... Args> Ret Call(const void *fn, void *self, Args... args)
{
    return reinterpret_cast<Ret(__thiscall *)(void *, Args...)>(const_cast<void *>(fn))(self, args...);
}

struct Entry {
    Side side;
    const Class &type;
    uint8_t *block;
    bool alive = false;
    bool released = false; // the block went to a delete

    Entry(Side builder, const Class &entryType)
        : side(builder), type(entryType), block(static_cast<uint8_t *>(::operator new(type.size)))
    {
        std::memset(block, 0xcd, type.size);
    }
    Entry(const Entry &) = delete;
    Entry &operator=(const Entry &) = delete;
    ~Entry()
    {
        if (alive) DestroyIt();
        if (!released) ::operator delete(block);
    }

    void ConstructIt()
    {
        alive = true;
        if (side == Side::Ours) return type.construct(block);
        if (Call<void *>(GameAddress<void>(type.constructor), block) != block) std::abort();
    }
    void DestroyIt()
    {
        alive = false;
        if (side == Side::Original) Call<void>(GameAddress<void>(type.destructor), block);
        else type.destroy(block);
    }

    uint32_t &WordAt(uint32_t offset) { return *reinterpret_cast<uint32_t *>(block + offset); }
    std::string &TextAt(uint32_t offset) { return *reinterpret_cast<std::string *>(block + offset); }

    // The count, the texts and every field of the class itself, whatever the setters do.
    void Fill(std::mt19937 &rng, uint32_t references)
    {
        WordAt(4) = references;
        TextAt(0x0c) = Text(rng);
        TextAt(0x24) = Text(rng);
        for (const Field &field : type.fields) {
            if (field.kind == kText) TextAt(field.at) = Text(rng);
            else WordAt(field.at) = field.kind == kFloat ? Bits(Number(rng)) : rng();
        }
    }

    void LogState(bool justBuilt = false)
    {
        Ev(vtpair::IsTableOf(WordAt(0), side, type.vtable));
        Ev(vtpair::IsTableOf(WordAt(kFace), side, type.faceVTable));
        Ev(WordAt(4));
        Ev(WordAt(8));
        propfx::LogText(TextAt(0x0c).c_str());
        propfx::LogText(TextAt(0x24).c_str());
        for (uint32_t at = 0x3c; at < kFace; at += 4) Ev(WordAt(at));
        for (const Field &field : type.fields) {
            if (field.kind == kText) propfx::LogText(TextAt(field.at).c_str());
            else if (field.built || !justBuilt) Ev(WordAt(field.at));
        }
    }
};

// A pointer's place in the entry.
void LogPointer(const Entry &entry, const void *pointer)
{
    const uint32_t offset = Address(pointer) - Address(entry.block);
    Ev(offset < entry.type.size ? offset : 0xbad);
}

// ---- the entry CopyFrom copies: both sides call the same one ----

template <class Face> class FakeFace : public Face {
public:
    FakeFace(std::mt19937 &rng, bool nullTexts)
    {
        for (unsigned slot = 0; slot < kMaxFaceSlots; ++slot) {
            texts[slot] = nullTexts ? TextOrNull(rng) : Text(rng);
            words[slot] = rng();
            floats[slot] = Number(rng);
        }
    }
    int references = 0;

    bool QueryInterface(uint32_t, void **) override { return Ev(0xf00), false; }
    uint32_t AddRef() override { return Ev(0xf01), ++references; }
    uint32_t Release() override { return Ev(0xf02), --references; }
    cITSPatternEntryBase *GetPatternEntry() override { return Ev(0xf03), nullptr; }

protected:
    const char *TextOf(unsigned slot) { return Ev(0xf00 + slot), texts[slot]; }
    uint32_t WordOf(unsigned slot) { return Ev(0xf00 + slot), words[slot]; }
    float FloatOf(unsigned slot) { return Ev(0xf00 + slot), floats[slot]; }

private:
    const char *texts[kMaxFaceSlots];
    uint32_t words[kMaxFaceSlots];
    float floats[kMaxFaceSlots];
};

class FakeObject : public FakeFace<cITSCANHEntry> {
public:
    using FakeFace::FakeFace;
    const char *GetModelName() override { return TextOf(4); }
    uint32_t IsAllowedInLot() override { return WordOf(5); }
    uint32_t GetRemoveOnLotPlop() override { return WordOf(6); }
    uint32_t GetPlacementSurface() override { return WordOf(7); }
    uint32_t IsAllowedOnRoad() override { return WordOf(8); }
    const char *GetSort() override { return TextOf(9); }
    uint32_t GetThumbnailGroup() override { return WordOf(10); }
    uint32_t GetThumbnailInstance() override { return WordOf(11); }
};
class FakeFence : public FakeFace<cITSFenceEntry> {
public:
    using FakeFace::FakeFace;
    const char *GetRailModel() override { return TextOf(4); }
    const char *GetDiagonalRailModel() override { return TextOf(5); }
    const char *GetPostModel() override { return TextOf(6); }
    float GetHeight() override { return FloatOf(7); }
    uint32_t MayWalkOver() override { return WordOf(8); }
    uint32_t GetPostSpacing() override { return WordOf(9); }
    uint32_t IsHalfWall() override { return WordOf(10); }
    uint32_t BearsLoad() override { return WordOf(11); }
    uint32_t HasNoShadow() override { return WordOf(12); }
    uint32_t IsGreenhouse() override { return WordOf(13); }
};
class FakeRoof : public FakeFace<cITSRoofPatternEntry> {
public:
    using FakeFace::FakeFace;
    uint32_t MayUseBump() override { return WordOf(4); }
    const char *GetTopTexture() override { return TextOf(5); }
    const char *GetTopBumpTexture() override { return TextOf(6); }
    const char *GetUnderTexture() override { return TextOf(7); }
    const char *GetEdgeTexture() override { return TextOf(8); }
    const char *GetTrimTexture() override { return TextOf(9); }
};
class FakeCovering : public FakeFace<cITSProductPatternEntry> {
public:
    using FakeFace::FakeFace;
    const char *GetMaterial() override { return TextOf(4); }
    const char *GetFileName() override { return TextOf(5); }
    const char *GetSubsort() override { return TextOf(6); }
    const char *GetSurfaceType() override { return TextOf(7); }
    uint32_t GetBrightness() override { return WordOf(8); }
    float GetRoutingCost() override { return FloatOf(9); }
};

// The catalogue's facts are a real cTSPatternBase's; the face it is asked for is the fake of the copying class, or none.
class OtherEntry : public cTSPatternBase {
public:
    OtherEntry(std::mt19937 &rng, const Class &type)
        : mType(type), mHasFace(rng() % 4 != 0), mObject(rng, true), mFence(rng, true), mRoof(rng, false),
          mCovering(rng, true)
    {
        SetKind(PatternKind(rng() % 8));
        SetName(TextOrNull(rng));
        SetDescription(TextOrNull(rng));
        SetGuid(rng());
        SetCost(rng());
        SetCrapScore(Number(rng));
    }
    bool QueryInterface(uint32_t riid, void **out) override
    {
        Ev(0xe00);
        Ev(riid);
        if (!mHasFace || riid != mType.iid) return false;
        switch (riid) {
        case cITSCANHEntry::kIid: return Give<cITSCANHEntry>(mObject, out);
        case cITSFenceEntry::kIid: return Give<cITSFenceEntry>(mFence, out);
        case cITSRoofPatternEntry::kIid: return Give<cITSRoofPatternEntry>(mRoof, out);
        default: return Give<cITSProductPatternEntry>(mCovering, out);
        }
    }
    uint32_t AddRef() override { return Ev(0xe01), 2; }
    uint32_t Release() override { return Ev(0xe02), 1; }
    void LogReferences()
    {
        for (const int references : {mObject.references, mFence.references, mRoof.references, mCovering.references})
            Ev(uint32_t(references));
    }

private:
    template <class Face> static bool Give(Face &face, void **out)
    {
        *out = &face;
        face.AddRef();
        return true;
    }
    const Class &mType;
    bool mHasFace;
    FakeObject mObject;
    FakeFence mFence;
    FakeRoof mRoof;
    FakeCovering mCovering;
};

// ---- one call of a slot's function ----

struct Scene {
    std::mt19937 &rng;
    shape::DeleteRecorder &deletes;
};

// A property set as a pattern file has it, with gaps and values of the wrong type.
void FillSet(propfx::LoggingPropertySet &set, std::mt19937 &rng, const Class &type)
{
    for (const char *name : {"name", "description"})
        if (rng() % 2) set.Put(name, std::string(Text(rng)));
    if (rng() % 2) set.Put("cost", uint32_t(rng()));
    if (rng() % 2) set.Put("type", std::string(rng() % 2 ? "floor" : "wall"));
    for (const Field &field : type.fields) {
        const uint32_t draw = rng() % 8;
        if (draw == 0) continue;
        const FieldKind kind = draw == 1 ? FieldKind((field.kind + 1 + rng() % 2) % 3) : field.kind;
        if (kind == kText) set.Put(field.property, std::string(Text(rng)));
        else if (kind == kNumber) set.Put(field.property, uint32_t(rng()));
        else set.Put(field.property, Number(rng));
    }
}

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
    const uint32_t own = entry.type.iid;
    const uint32_t ids[] = {1, 0x456b8f1d, cITSPatternEntryBase::kIid, 0, own, own, own + 1, own - 1,
                            kClasses[rng() % std::size(kClasses)].iid};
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

// Calls `fn`, a slot function of the entry's primary vtable, with arguments drawn for the slot.
void CallEntrySlot(const void *fn, unsigned slot, Entry &entry, Scene &scene)
{
    std::mt19937 &rng = scene.rng;
    void *const self = entry.block;
    switch (slot) {
    case 0: CallQueryInterface(fn, self, entry, rng); break;
    case 1: Ev(Call<uint32_t>(fn, self)); break;
    case 2: CallRelease(fn, self, entry, scene.deletes); break;
    case 23: {
        propfx::LoggingPropertySet set;
        Call<void>(fn, self, static_cast<cIGZPropertySetString *>(&set));
        break;
    }
    case 24: {
        propfx::LoggingPropertySet set;
        FillSet(set, rng, entry.type);
        Call<void>(fn, self, static_cast<cIGZPropertySetString *>(&set), KeyServices::Segment());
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
        OtherEntry other(rng, entry.type);
        Call<void>(fn, self, static_cast<cITSPatternEntryBase *>(&other));
        other.LogReferences();
        break;
    }
    default: std::abort(); // a slot the class inherits
    }
}

// The same for the class's own face; `fn` takes the face.
void CallFaceSlot(const void *fn, unsigned slot, Entry &entry, Scene &scene)
{
    void *const face = entry.block + kFace;
    switch (slot) {
    case 0: CallQueryInterface(fn, face, entry, scene.rng); return;
    case 1: Ev(Call<uint32_t>(fn, face)); return;
    case 2: CallRelease(fn, face, entry, scene.deletes); return;
    case 3: LogPointer(entry, Call<void *>(fn, face)); return;
    default: break;
    }
    for (const Field &field : entry.type.fields) {
        if (field.slot != slot) continue;
        if (field.kind == kText) { // the entry's own text, not a copy
            const char *const text = Call<const char *>(fn, face);
            propfx::LogText(text);
            Ev(text == entry.TextAt(field.at).c_str());
        } else if (field.kind == kFloat) {
            Ev(Bits(Call<float>(fn, face)));
        } else {
            Ev(Call<uint32_t>(fn, face));
        }
        return;
    }
    std::abort(); // a slot without a field: the table above is wrong
}

// A side's run: a filled entry, `act` on it, then the state it is left in (when it still is one).
template <typename Act> Blob Run(Side side, const Class &type, uint32_t seed, shape::DeleteRecorder &deletes, Act &&act)
{
    std::mt19937 rng(seed);
    svcfx::ResetAll();
    svcfx::Globals globals;
    KeyServices::Install(globals, rng, rng());
    {
        Entry entry(side, type);
        entry.ConstructIt();
        const uint32_t counts[] = {0, 1, 1, 2, 3, 0x80000000u, 0xffffffffu};
        entry.Fill(rng, counts[rng() % std::size(counts)]);
        Scene scene{rng, deletes};
        act(entry, scene);
        if (entry.alive) entry.LogState();
        svcfx::CaptureFakes(svcfx::gEv);
        deletes.Release();
    }
    return svcfx::gEv;
}

// ---- accessors that only log, put in a copy of either side's vtables ----

struct Canned {
    const char *texts[kMaxFaceSlots];
    uint32_t words[kMaxFaceSlots];
    float floats[kMaxFaceSlots];
} gCanned;

uint32_t __fastcall LogAddRef(void *) { return Ev(0xa01), 7; }
template <unsigned Slot> const char *__fastcall LogTextSlot(void *) { return Ev(0xb00 + Slot), gCanned.texts[Slot]; }
template <unsigned Slot> uint32_t __fastcall LogWordSlot(void *) { return Ev(0xb00 + Slot), gCanned.words[Slot]; }
template <unsigned Slot> float __fastcall LogFloatSlot(void *) { return Ev(0xb00 + Slot), gCanned.floats[Slot]; }

template <unsigned... Slot> void *LoggingSlot(FieldKind kind, unsigned slot, std::integer_sequence<unsigned, Slot...>)
{
    static void *const kFunctions[3][sizeof...(Slot)] = {
        {reinterpret_cast<void *>(&LogTextSlot<Slot>)...},
        {reinterpret_cast<void *>(&LogWordSlot<Slot>)...},
        {reinterpret_cast<void *>(&LogFloatSlot<Slot>)...},
    };
    return kFunctions[kind][slot];
}

struct LoggingTables {
    void *entry[kEntrySlots], *face[kMaxFaceSlots];

    LoggingTables(Entry &object, std::mt19937 &rng)
    {
        for (unsigned slot = 0; slot < kMaxFaceSlots; ++slot) {
            gCanned.texts[slot] = Text(rng);
            gCanned.words[slot] = rng();
            gCanned.floats[slot] = Number(rng);
        }
        std::memcpy(entry, shape::VTableAt(object.block, 0), sizeof(entry));
        entry[1] = reinterpret_cast<void *>(&LogAddRef);
        shape::VTableAt(object.block, 0) = entry;
        std::memcpy(face, shape::VTableAt(object.block, kFace), object.type.faceSlots * sizeof(void *));
        for (const Field &field : object.type.fields)
            face[field.slot] = LoggingSlot(field.kind, field.slot, std::make_integer_sequence<unsigned, kMaxFaceSlots>{});
        shape::VTableAt(object.block, kFace) = face;
    }
};

// ---- which functions the game's slots hold ----

// cTSPatternBase's functions, which the entry classes keep but for AddRef, Release and the five overrides (0 here).
constexpr uint32_t kInherited[kEntrySlots] = {
    0,        0x146a50, 0xca4600, 0xca2860, 0xca47f0, 0x1dff70, 0x229b60, 0x230120, 0xca4960, 0x6101c0,
    0x4cb7c0, 0x147a30, 0xb7a6f0, 0x46390,  0x154780, 0x4da230, 0xca2a30, 0x4db660, 0x1674b0, 0x1674c0,
    0x145520, 0x169f60, 0x1674d0, 0,        0,        0,        0,        0xb81a20,
};

void CheckTable(difftest::Context &ctx, uint32_t table, const uint32_t *functions, unsigned count)
{
    for (unsigned slot = 0; slot < count; ++slot) {
        ++ctx.cases;
        if (shape::GameVTable(table)[slot] != GameAddress<void>(functions[slot]))
            ctx.Fail("slot %u of the game's table %#x is not %#x", slot, table, functions[slot]);
    }
}

// ---- the setters ----

// A setter with drawn values: the original's, and ours.
template <class T, typename Arg, void (T::*Set)(Arg)>
void CheckSetter(difftest::Context &ctx, shape::DeleteRecorder &deletes, const Class &type, uint32_t rva,
                 Arg (*draw)(std::mt19937 &))
{
    char name[60];
    std::snprintf(name, sizeof(name), "%s setter %#x", type.name, rva);
    for (uint32_t seed = 1; seed <= 60; ++seed) {
        const auto run = [&](Side side) {
            return Run(side, type, seed, deletes, [&](Entry &entry, Scene &scene) {
                const Arg value = draw(scene.rng);
                if (side == Side::Original) Call<void>(GameAddress<void>(rva), entry.block, value);
                else (reinterpret_cast<T *>(entry.block)->*Set)(value);
            });
        };
        const Blob original = run(Side::Original);
        svcfx::Same(ctx, original, run(Side::Ours), name, seed);
    }
}

struct Scope {
    svcfx::AllocatorScope allocators;
    shape::CodePatch allocate{0x824632u, shape::CodeOf(&propfx::NewForImage)};
    shape::DeleteRecorder deletes; // also the image's deletes
};

} // namespace

DIFF_TEST(ProductPatternEntries_Slots, 0xca3690)
{
    Scope scope;
    for (const Class &type : kClasses) {
        uint32_t functions[kEntrySlots];
        std::copy(std::begin(kInherited), std::end(kInherited), functions);
        for (unsigned i = 0; i < std::size(kOverridden); ++i) functions[kOverridden[i]] = type.overrides[i];
        CheckTable(ctx, type.vtable, functions, kEntrySlots);
        CheckTable(ctx, type.faceVTable, type.faceFunctions, type.faceSlots);

        for (const unsigned slot : {0u, 1u, 2u, 23u, 24u, 25u, 26u}) {
            char name[60];
            std::snprintf(name, sizeof(name), "%s slot %u", type.name, slot);
            for (uint32_t seed = 1; seed <= (slot >= 23 ? 400u : 100u); ++seed) {
                const auto run = [&](Side side) {
                    return Run(side, type, seed, scope.deletes, [&](Entry &entry, Scene &scene) {
                        CallEntrySlot(shape::VTableAt(entry.block, 0)[slot], slot, entry, scene);
                    });
                };
                const Blob original = run(Side::Original);
                svcfx::Same(ctx, original, run(Side::Ours), name, seed);
            }
        }
        for (unsigned slot = 0; slot < type.faceSlots; ++slot) {
            char name[60];
            std::snprintf(name, sizeof(name), "%s own face slot %u", type.name, slot);
            for (uint32_t seed = 1; seed <= 100; ++seed) {
                const auto run = [&](Side side) {
                    return Run(side, type, seed, scope.deletes, [&](Entry &entry, Scene &scene) {
                        CallFaceSlot(shape::VTableAt(entry.block, kFace)[slot], slot, entry, scene);
                    });
                };
                const Blob original = run(Side::Original);
                svcfx::Same(ctx, original, run(Side::Ours), name, seed);
            }
        }
    }
}

DIFF_TEST(ProductPatternEntries_Virtual, 0xca1790)
{
    Scope scope;
    for (const Class &type : kClasses) {
        for (const unsigned slot : {0u, 23u, 24u, 26u}) {
            char name[60];
            std::snprintf(name, sizeof(name), "%s slot %u, logging accessors", type.name, slot);
            for (uint32_t seed = 1; seed <= 100; ++seed) {
                const auto run = [&](Side side) {
                    return Run(side, type, seed, scope.deletes, [&](Entry &entry, Scene &scene) {
                        void **const own = shape::VTableAt(entry.block, 0);
                        void **const ownFace = shape::VTableAt(entry.block, kFace);
                        const LoggingTables tables(entry, scene.rng);
                        CallEntrySlot(own[slot], slot, entry, scene);
                        shape::VTableAt(entry.block, 0) = own;
                        shape::VTableAt(entry.block, kFace) = ownFace;
                    });
                };
                const Blob original = run(Side::Original);
                svcfx::Same(ctx, original, run(Side::Ours), name, seed);
            }
        }
    }
}

DIFF_TEST(ProductPatternEntries_Lifetime, 0xc9f840)
{
    Scope scope;
    for (const Class &type : kClasses) {
        const auto construct = [&](Side side) {
            svcfx::ResetAll();
            Entry entry(side, type);
            entry.ConstructIt();
            entry.LogState(true);
            for (const Field &field : type.fields) {
                if (!field.built && side == Side::Ours && entry.WordAt(field.at) != 0)
                    ctx.Fail("%s: +%#x is not 0 after our constructor", type.name, field.at);
            }
            return svcfx::gEv;
        };
        const Blob built = construct(Side::Original);
        svcfx::Same(ctx, built, construct(Side::Ours), type.name, 0);

        for (uint32_t seed = 1; seed <= 100; ++seed) {
            const auto destroy = [&](Side side) {
                return Run(side, type, seed, scope.deletes, [&](Entry &entry, Scene &scene) {
                    scene.deletes.Begin();
                    entry.DestroyIt();
                    scene.deletes.End();
                    LogDeletes(entry, scene.deletes); // the long texts, last member first
                });
            };
            const Blob original = destroy(Side::Original);
            svcfx::Same(ctx, original, destroy(Side::Ours), type.name, seed);
        }
    }
}

DIFF_TEST(ProductPatternEntries_Setters, 0xca4750)
{
    Scope scope;
#define TEXT(T, setter, rva, draw) CheckSetter<T, const char *, &T::setter>(ctx, scope.deletes, type, rva, &draw)
#define WORD(T, setter, rva) CheckSetter<T, uint32_t, &T::setter>(ctx, scope.deletes, type, rva, &DrawWord)
#define FLOAT(T, setter, rva) CheckSetter<T, float, &T::setter>(ctx, scope.deletes, type, rva, &Number)
    {
        const Class &type = kClasses[0];
        TEXT(cTSCANHEntry, SetModelName, 0xb81bc0, TextOrNull);
        TEXT(cTSCANHEntry, SetSort, 0xca4750, TextOrNull);
        WORD(cTSCANHEntry, SetPlacementSurface, 0x4820e0);
        WORD(cTSCANHEntry, SetAllowedInLot, 0xca4700);
        WORD(cTSCANHEntry, SetAllowedOnRoad, 0x482520);
        WORD(cTSCANHEntry, SetRemoveOnLotPlop, 0x94c3c0);
        WORD(cTSCANHEntry, SetThumbnailGroup, 0x3af6b0);
        WORD(cTSCANHEntry, SetThumbnailInstance, 0x157200);
    }
    {
        const Class &type = kClasses[1];
        TEXT(cTSFenceEntry, SetRailModel, 0xb81bc0, TextOrNull);
        TEXT(cTSFenceEntry, SetDiagonalRailModel, 0xca4750, TextOrNull);
        TEXT(cTSFenceEntry, SetPostModel, 0xca4860, TextOrNull);
        WORD(cTSFenceEntry, SetMayWalkOver, 0xca4800);
        WORD(cTSFenceEntry, SetIsHalfWall, 0xb81ce0);
        WORD(cTSFenceEntry, SetPostSpacing, 0xb81b30);
        WORD(cTSFenceEntry, SetBearsLoad, 0xa695c0);
        WORD(cTSFenceEntry, SetHasNoShadow, 0xa6ca60);
        WORD(cTSFenceEntry, SetIsGreenhouse, 0x22e6a0);
        FLOAT(cTSFenceEntry, SetHeight, 0xca47d0);
    }
    {
        const Class &type = kClasses[2];
        TEXT(cTSRoofPatternEntry, SetTopTexture, 0xca48d0, Text);
        TEXT(cTSRoofPatternEntry, SetTopBumpTexture, 0xbd4190, Text);
        TEXT(cTSRoofPatternEntry, SetUnderTexture, 0xca4930, Text);
        TEXT(cTSRoofPatternEntry, SetEdgeTexture, 0xca48a0, Text);
        TEXT(cTSRoofPatternEntry, SetTrimTexture, 0xca4900, Text);
        WORD(cTSRoofPatternEntry, SetMayUseBump, 0x5c8be0);
    }
    {
        const Class &type = kClasses[3];
        TEXT(cTSProductPatternEntry, SetMaterial, 0xb81bc0, TextOrNull);
        TEXT(cTSProductPatternEntry, SetSurfaceType, 0xca4750, TextOrNull);
        TEXT(cTSProductPatternEntry, SetSubsort, 0xca4860, TextOrNull);
        TEXT(cTSProductPatternEntry, SetFileName, 0xca4790, TextOrNull);
        WORD(cTSProductPatternEntry, SetBrightness, 0x41a810);
        FLOAT(cTSProductPatternEntry, SetRoutingCost, 0x41a8b0);
    }
#undef TEXT
#undef WORD
#undef FLOAT
}
