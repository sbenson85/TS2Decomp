// Differential tests for the small records and helpers of nTSCASCore::cTSCASBodyPartSystem (lane 261224c): the modifier
// stack's record, the region pairs and their limits, a part's resource name, a modifier's text, the name maps, the locked
// object manager, the geometry cache and the two cheats. Everything they build is real on both sides; the allocator service is
// a logged one (cas_logged_allocator.h), so every block's size and order is compared, and the heap's blocks by their number.
//
// Narrowings:
// - 0xcddc80 and 0xcddd40 (the record's constructors) take the record's value (+0x8) as their third argument. Every caller
//   passes 0 there (0xcf5686, 0xcf56fb, 0xcf5e78; 0xcf58df, 0xcf5992, 0xcf5dee), and ours has no such argument: only 0 is
//   compared.
// - 0xce08d0 and 0xce0920 (the name maps' deleting destructors) store their tables again before the object goes (0xce08f5,
//   0xce0928); ours leaves those stores out, as the compiler may, and the tables of a destroyed object are not compared.
// - 0xcf7700 (SetPartOffsetLimits) adds the two limits to their vector one after the other (0xcf7e6b, 0xcf7ea0), which
//   allocates it twice; ours assigns both. The blocks left are compared, not those of the way there.
#include "cas_body_part_system_tables.h"
#include "cas_logged_allocator.h"
#include "cas_tree_view.h"
#include "vt_pairs.h"

#include "cas/ModifierText.h"
#include "cas/cTSCASBodyPartSystemMesh.h"
#include "cas/cTSCASCheats.h"

#include <iterator>
#include <memory>
#include <optional>

namespace {

using namespace nTSCASCore;
using castest::BlocksOf;
using castest::LoggedAllocator;
using System = cTSCASBodyPartSystem;
using Rng = std::mt19937;

const void *OurLockedObjectsTable()
{
    static cTSCASLockedObjectManager manager;
    return shape::VTableAt(&manager, 0);
}
const void *OurNameMapTable()
{
    static cNameMap map;
    return shape::VTableAt(&map, 0);
}
const vtpair::Entry kPairs[] = {
    {"nTSCASCore::cNameMap", cNameMap::kVTable, &OurNameMapTable},
    {"nTSCASCore::cTSCASLockedObjectManager", cTSCASLockedObjectManager::kVTable, &OurLockedObjectsTable},
};
REGISTER_VT_PAIRS(kPairs);

const char *const kTexts[] = {"", "nose", "fifteen_chars_a", "sixteen_chars_ab", "a name much longer than a string holds by itself"};
const char *PickText(Rng &rng) { return kTexts[rng() % std::size(kTexts)]; }

// What a call did, as text: shows itself where the two sides differ.
struct Record {
    std::string mText;
    void Word(uint32_t word)
    {
        char digits[12];
        std::snprintf(digits, sizeof(digits), "%x ", word);
        mText += digits;
    }
    void Words(const void *data, size_t bytes)
    {
        for (size_t i = 0; i < bytes / 4; ++i) Word(static_cast<const uint32_t *>(data)[i]);
    }
    void Text(const std::string &text)
    {
        mText += '"' + text + "\" ";
        Word(static_cast<uint32_t>(text.capacity()));
    }
    void Text(const cRZString &text)
    {
        Text(text.mString);
        Word(static_cast<uint32_t>(text.mRefCount));
        Word(vtpair::IsTable(shape::Word(&text, 0), cRZString::kVTable));
    }
    void Entry(const BodyPartEntry &entry)
    {
        Words(&entry, offsetof(BodyPartEntry, mItems));
        Word(static_cast<uint32_t>(entry.mItems.size()));
        Word(static_cast<uint32_t>(entry.mItems.capacity()));
        for (const BodyPartItem &item : entry.mItems) Text(item.mFirst), Text(item.mSecond), Word(item.mValue);
        Words(&entry.mExtra, 4);
        Text(entry.mName);
    }
    // Runs `call`, and writes down the blocks it took and gave back.
    template <class Call> void Blocks(Call &&call)
    {
        LoggedAllocator::log.clear();
        Word(static_cast<uint32_t>(BlocksOf(call)));
        for (const int64_t block : LoggedAllocator::log) Word(static_cast<uint32_t>(block));
    }
};

// `run(record, original)` on both sides.
template <class Run> bool Check(difftest::Context &ctx, const char *name, Run run)
{
    Record records[2];
    run(records[0], true);
    run(records[1], false);
    ++ctx.cases;
    if (records[0].mText == records[1].mText) return true;
    ctx.Fail("%s:\n  original %.600s\n  ours     %.600s", name, records[0].mText.c_str(), records[1].mText.c_str());
    return false;
}

void Fill(BodyPartEntry &entry, Rng &rng)
{
    entry.mKind = static_cast<int32_t>(rng() % 9);
    entry.mShortA = static_cast<int16_t>(rng());
    entry.mShortB = static_cast<int16_t>(rng());
    entry.mValue = static_cast<int32_t>(rng());
    entry.mWeight = static_cast<float>(rng() % 200) / 8.0f;
    entry.mExtra = static_cast<float>(rng() % 200) / 8.0f;
    entry.mItems.resize(rng() % 4);
    for (BodyPartItem &item : entry.mItems) {
        item.mFirst.mString = PickText(rng);
        item.mSecond.mString = PickText(rng);
        item.mValue = rng();
    }
    entry.mName.mString = PickText(rng);
}

// A record's memory, with whatever was there before.
struct EntryMemory {
    alignas(BodyPartEntry) uint8_t mBytes[sizeof(BodyPartEntry)];
    EntryMemory() { std::memset(mBytes, 0xcd, sizeof(mBytes)); }
    BodyPartEntry *At() { return reinterpret_cast<BodyPartEntry *>(mBytes); }
};

} // namespace

// ---- The modifier stack's record ---------------------------------------------------------------------------------------

DIFF_TEST(cTSCASBodyPartSystem_RecordConstruct, 0xcddc80)
{
    const auto make = ctx.Original<void *(__thiscall *)(void *, const char *, int32_t, int32_t, float)>(0xcddc80);
    const auto makeWithExtra = ctx.Original<void *(__thiscall *)(void *, const char *, int32_t, int32_t, float, float)>(0xcddd40);
    LoggedAllocator allocator(ctx);
    bpt::ImageHeap heap(ctx);
    Rng rng(0xcddc80);
    for (int i = 0; i < 2000; ++i) {
        const char *const name = PickText(rng);
        const int32_t kind = static_cast<int32_t>(rng() % 12) - 2;
        const float weight = static_cast<float>(rng() % 200) / 8.0f - 9.0f, extra = static_cast<float>(rng() % 200) / 8.0f - 9.0f;
        const bool hasExtra = rng() % 2 != 0;
        Check(ctx, "BodyPartEntry(name, kind, weight, extra)", [&](Record &record, bool original) {
            EntryMemory memory;
            record.Blocks([&] {
                if (!original) hasExtra ? new (memory.At()) BodyPartEntry(name, kind, weight, extra) : new (memory.At()) BodyPartEntry(name, kind, weight);
                else if (hasExtra) makeWithExtra(memory.At(), name, kind, 0, weight, extra);
                else make(memory.At(), name, kind, 0, weight);
            });
            record.Entry(*memory.At());
            std::destroy_at(memory.At());
        });
    }
}

DIFF_TEST(cTSCASBodyPartSystem_RecordCopy, 0xcddbc0)
{
    const auto copy = ctx.Original<BodyPartEntry *(__thiscall *)(void *, const BodyPartEntry *)>(0xcddbc0);
    const auto destroy = ctx.Original<void(__thiscall *)(BodyPartEntry *)>(0xcdf820);
    LoggedAllocator allocator(ctx);
    bpt::ImageHeap heap(ctx);
    Rng rng(0xcddbc0);
    for (int i = 0; i < 3000; ++i) {
        BodyPartEntry source;
        Fill(source, rng);
        source.mName.mRefCount = 3; // the source's own: a copy starts at none
        Check(ctx, "BodyPartEntry(other)", [&](Record &record, bool original) {
            EntryMemory memory;
            record.Blocks([&] { original ? copy(memory.At(), &source) : new (memory.At()) BodyPartEntry(source); });
            record.Entry(*memory.At());
            record.Entry(source);
            record.Blocks([&] { original ? destroy(memory.At()) : std::destroy_at(memory.At()); });
        });
        source.mName.mRefCount = 0;
    }
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

DIFF_TEST(cTSCASBodyPartSystem_RecordAssign, 0xce01a0)
{
    const auto assign = ctx.Original<BodyPartEntry *(__thiscall *)(BodyPartEntry *, const BodyPartEntry *)>(0xce01a0);
    LoggedAllocator allocator(ctx);
    bpt::ImageHeap heap(ctx);
    Rng rng(0xce01a0);
    for (int i = 0; i < 4000; ++i) {
        const uint32_t seed = rng();
        const bool toItself = rng() % 10 == 0;
        Check(ctx, "BodyPartEntry = other", [&](Record &record, bool original) {
            Rng fill(seed);
            BodyPartEntry from, to;
            Fill(from, fill);
            Fill(to, fill);
            from.mName.mRefCount = 5;
            to.mName.mRefCount = 7; // stays
            const BodyPartEntry &source = toItself ? to : from;
            BodyPartEntry *result = nullptr;
            record.Blocks([&] { result = original ? assign(&to, &source) : &(to = source); });
            record.Word(result == &to);
            record.Entry(to);
            record.Entry(from);
            from.mName.mRefCount = to.mName.mRefCount = 0;
        });
    }
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// Stacks that already have weights for the name (0xcf4310 sums them), in either case, and stacks that must grow.
DIFF_TEST(cTSCASBodyPartSystem_PushNamedWeight, 0xcf5930)
{
    using namespace bpt;
    const auto push = ctx.Original<void(__thiscall *)(void *, const char *, float, uint8_t)>(0xcf5930);
    Rng rng(0xcf5930);
    const VTable vt = CopyVTable(ctx);
    Env env(ctx);
    ImageHeap heap(ctx);
    int added = 0;
    for (int i = 0; i < 3000; ++i) {
        const Scenario sc = RandomScenario(rng);
        const char *const name = RandomName(rng);
        const float weight = static_cast<float>(rng() % 200) / 8.0f - 9.0f;
        const bool merged = rng() % 2 != 0;
        Compare(ctx, "PushNamedWeight", sc, vt, [&](World &w, bool original) -> uint64_t {
            if (original) push(w.full, name, weight, merged);
            else reinterpret_cast<System *>(w.full)->PushNamedWeight(name, weight, merged);
            added += w.stack->back().mExtra != 0.0f;
            return w.stack->size();
        });
    }
    if (added < 100) ctx.Fail("only %d weights came on top of others", added);
}

// ---- The region pairs and their limits ---------------------------------------------------------------------------------

DIFF_TEST(cTSCASBodyPartSystem_AddRegionPair, 0xce0b30)
{
    const auto add = ctx.Original<void(__thiscall *)(void *, const char *, const char *, const char *, const char *)>(0xce0b30);
    LoggedAllocator allocator(ctx);
    bpt::ImageHeap heap(ctx);
    Rng rng(0xce0b30);
    for (int i = 0; i < 400; ++i) {
        const uint32_t seed = rng();
        Check(ctx, "AddRegionPair", [&](Record &record, bool original) {
            Rng fill(seed);
            alignas(8) uint8_t bytes[sizeof(System)] = {};
            auto *const system = reinterpret_cast<System *>(bytes);
            std::vector<SurfaceRecord, CasAlloc<SurfaceRecord>> pairs;
            system->mRecords = &pairs;
            for (uint32_t n = 1 + fill() % 9; n > 0; --n) {
                const char *names[4];
                for (const char *&name : names) name = fill() % 5 == 0 ? nullptr : PickText(fill);
                record.Blocks([&] {
                    if (original) add(system, names[0], names[1], names[2], names[3]);
                    else system->AddRegionPair(names[0], names[1], names[2], names[3]);
                });
            }
            record.Word(static_cast<uint32_t>(pairs.capacity()));
            for (const SurfaceRecord &pair : pairs) for (const std::string &text : pair.mText) record.Text(text);
        });
    }
}

// A few parts and regions, so that limits are set again and found: kind 7 is kind 3, and a key counts for id 0 only. What is
// found among the limits and what is not, by the region and by the part.
DIFF_TEST(cTSCASBodyPartSystem_PartOffsetLimits, 0xcf7700)
{
    using Set = void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, const char *, const char *, float, float);
    using Get = void(__thiscall *)(const void *, uint32_t, uint32_t, uint32_t, const char *, const char *, float *, float *);
    const auto set = ctx.Original<Set>(0xcf7700);
    const auto get = ctx.Original<Get>(0xcecea0);
    LoggedAllocator allocator(ctx);
    bpt::ImageHeap heap(ctx);
    Rng rng(0xcf7700);
    int found = 0, missing = 0;
    for (int i = 0; i < 400; ++i) {
        const uint32_t seed = rng();
        Check(ctx, "SetPartOffsetLimits, GetPartOffsetLimits", [&](Record &record, bool original) {
            Rng fill(seed);
            alignas(8) uint8_t bytes[sizeof(System)] = {};
            auto *const system = reinterpret_cast<System *>(bytes);
            OffsetLimitTable limits;
            system->mOffsetLimits = &limits;
            const auto part = [&](uint32_t (&at)[3]) {
                at[0] = fill() % 2 == 0 ? 3 : 2 + fill() % 6;
                at[1] = fill() % 3;
                at[2] = fill() % 4 == 0 ? fill() % 0x203 : fill() % 8 / 7;
            };
            uint32_t at[3];
            for (uint32_t n = fill() % 40; n > 0; --n) {
                part(at);
                const char *const first = PickText(fill), *const second = PickText(fill);
                const float low = static_cast<float>(fill() % 99), high = static_cast<float>(fill() % 99);
                const size_t live = LoggedAllocator::live.size();
                const long long blocks = BlocksOf([&] {
                    if (original) set(system, at[0], at[1], at[2], first, second, low, high);
                    else system->SetPartOffsetLimits(at[0], at[1], at[2], first, second, low, high);
                });
                record.Word(static_cast<uint32_t>(blocks));
                record.Word(static_cast<uint32_t>(LoggedAllocator::live.size() - live));
            }
            for (const auto &[first, seconds] : limits) {
                record.Text(first);
                for (const auto &[second, parts] : seconds) {
                    record.Text(second);
                    for (const auto &[key, range] : parts) record.Word(static_cast<uint32_t>(key)), record.Words(range.data(), range.size() * 4);
                }
            }
            for (int n = 0; n < 40; ++n) {
                part(at);
                const char *const first = PickText(fill), *const second = PickText(fill);
                float range[2] = {1.5f, 2.5f};
                if (original) get(system, at[0], at[1], at[2], first, second, &range[0], &range[1]);
                else system->GetPartOffsetLimits(at[0], at[1], at[2], first, second, &range[0], &range[1]);
                record.Words(range, 8);
                ++(range[0] == -9999.0f ? missing : found);
            }
        });
    }
    if (found < 2000 || missing < 2000) ctx.Fail("%d limits found, %d not", found, missing);
}

// ---- Names and texts ---------------------------------------------------------------------------------------------------

// Every age (and one past them), kind, key and part, with every category of ears and tails alone, none, all and some.
DIFF_TEST(cTSCASBodyPartSystem_GetPartResourceName, 0xcf18b0)
{
    const auto name = ctx.Original<bool(__thiscall *)(const void *, uint32_t, uint32_t, uint32_t, cRZString *)>(0xcf18b0);
    bpt::ImageHeap heap(ctx);
    Rng rng(0xcf18b0);
    std::vector<uint32_t> categories = {0, 0x3fff, 0xffffffff};
    for (uint32_t bit = 1; bit != 0; bit <<= 1) categories.push_back(bit);
    for (int i = 0; i < 20; ++i) categories.push_back(rng());
    alignas(8) uint8_t bytes[sizeof(System)] = {};
    auto *const system = reinterpret_cast<System *>(bytes);
    for (uint32_t age = 0; age < 6; ++age) {
        system->mAge = age;
        for (const uint32_t mask : categories) {
            system->mCategoryMask = mask;
            for (uint32_t kind = 0; kind < 10; ++kind) {
                for (uint32_t key = 0; key < 3; ++key) {
                    for (uint32_t id = 0; id < 7; ++id) {
                        cRZString texts[2] = {cRZString("before"), cRZString("before")};
                        const bool a = name(system, kind, key, id, &texts[0]);
                        const bool b = system->GetPartResourceName(kind, key, id, &texts[1]);
                        ++ctx.cases;
                        if (a != b || texts[0].mString != texts[1].mString) {
                            ctx.Fail("GetPartResourceName(age %u, categories %x, kind %u, key %u, id %u): %d %s, ours %d %s", age, mask,
                                     kind, key, id, a, texts[0].ToChar(), b, texts[1].ToChar());
                            return;
                        }
                    }
                }
            }
        }
    }
}

// Texts in both forms, with parts missing, empty or too many, blanks, signs, and numbers that are none.
DIFF_TEST(cTSCASBodyPartSystem_ParseModifierText, 0xb5ebe0)
{
    const auto parse = ctx.Original<bool(__cdecl *)(const cRZString *, cRZString *, int32_t *, float *)>(0xb5ebe0);
    bpt::ImageHeap heap(ctx);
    Rng rng(0xb5ebe0);
    static const char *const kParts[] = {"",   "nose",  "a modifier with a long name", "2",    "-7", " 12", "1.25", "-0.5",
                                         ".5", "1e2",   "x",                           "4x",   " ",  "0",   "1.0e", "99999",
                                         "+3", "0.125", "2147483647",                  "--1"};
    static const char *const kDelimiters[] = {":", ":", ":", ";", ";", "", "::", ":;"};
    int parsed = 0;
    for (int i = 0; i < 20000; ++i) {
        std::string text;
        const char *const usual = kDelimiters[rng() % std::size(kDelimiters)];
        for (uint32_t n = rng() % 3 == 0 ? rng() % 6 : 3; n > 0; --n) {
            text += kParts[rng() % std::size(kParts)];
            if (n > 1 || rng() % 6 == 0) text += rng() % 8 == 0 ? kDelimiters[rng() % std::size(kDelimiters)] : usual;
        }
        Check(ctx, ("ParseModifierText \"" + text + "\"").c_str(), [&](Record &record, bool original) {
            const cRZString source(text.c_str());
            cRZString name("before");
            int32_t kind = 1234;
            float weight = 5.5f;
            const bool ok = (original ? parse : &ParseModifierText)(&source, &name, &kind, &weight);
            parsed += ok;
            record.Word(ok);
            record.Text(name);
            record.Word(static_cast<uint32_t>(kind));
            record.Words(&weight, 4);
            record.Text(source);
        });
    }
    if (parsed < 5000) ctx.Fail("only %d texts were modifiers", parsed);
}

DIFF_TEST(cTSCASBodyPartSystem_FormatModifierText, 0xb5f0b0)
{
    const auto format = ctx.Original<bool(__cdecl *)(const cRZString *, const int32_t *, const float *, cRZString *)>(0xb5f0b0);
    bpt::ImageHeap heap(ctx);
    Rng rng(0xb5f0b0);
    for (int i = 0; i < 2000; ++i) {
        const cRZString name(PickText(rng));
        const int32_t kind = static_cast<int32_t>(rng() % 3 == 0 ? rng() : rng() % 9);
        const float weight = static_cast<float>(static_cast<int32_t>(rng())) / static_cast<float>(1u << (rng() % 31));
        Check(ctx, "FormatModifierText", [&](Record &record, bool original) {
            cRZString text("before");
            record.Word((original ? format : &FormatModifierText)(&name, &kind, &weight, &text));
            record.Text(text);
        });
    }
}

// ---- The members the system owns ---------------------------------------------------------------------------------------

namespace {

using DeletingDestructor = void *(__thiscall *)(void *, uint32_t);
DeletingDestructor OurDeletingDestructor(void *object) { return (*static_cast<const DeletingDestructor *const *>(object))[0]; }

// An object's deleting destructor, with and without the flag that frees it: the object is freed or left to the test.
template <class Object, class Prepare>
void CheckDeleting(difftest::Context &ctx, const char *name, uint32_t rva, Prepare prepare)
{
    const auto original = ctx.Original<DeletingDestructor>(rva);
    for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
        for (uint32_t seed = 0; seed < 100; ++seed) {
            Check(ctx, name, [&](Record &record, bool image) {
                bpt::Fakes fakes;
                Rng rng(seed);
                auto *const object = new Object;
                prepare(*object, rng, fakes);
                const DeletingDestructor destroy = image ? original : OurDeletingDestructor(object);
                void *result = nullptr;
                record.Blocks([&] { result = destroy(object, flags); });
                record.Word(result == object);
                for (const auto &fake : fakes.mObjects) record.Word(static_cast<uint32_t>(fake->mCount));
                if ((flags & 1) == 0) ::operator delete(object, sizeof(Object));
            });
        }
    }
    if (!LoggedAllocator::live.empty()) ctx.Fail("%s: %zu service blocks left", name, LoggedAllocator::live.size());
}

} // namespace

DIFF_TEST(cTSCASBodyPartSystem_NameMapsDelete, 0xce08d0)
{
    LoggedAllocator allocator(ctx);
    bpt::ImageHeap heap(ctx);
    Check(ctx, "~cNameMap", [&](Record &record, bool original) {
        auto *const map = new cNameMap;
        original ? ctx.Original<void(__thiscall *)(void *)>(0xcdf930)(map) : map->cNameMap::~cNameMap();
        record.Word(vtpair::IsTable(shape::Word(map, 0), cNameMap::kVTable));
        ::operator delete(map, sizeof(cNameMap));
    });
    CheckDeleting<cNameMap>(ctx, "cNameMap", 0xce0920, [](cNameMap &, Rng &, bpt::Fakes &) {});
    CheckDeleting<cFloatNameMap>(ctx, "cFloatNameMap", 0xce08d0, [](cFloatNameMap &map, Rng &rng, bpt::Fakes &) {
        for (uint32_t n = rng() % 8; n > 0; --n) map.mFloats[PickText(rng)].assign(rng() % 4, 0.5f);
    });
}

DIFF_TEST(cTSCASLockedObjectManager_Delete, 0xcfe720)
{
    LoggedAllocator allocator(ctx);
    bpt::ImageHeap heap(ctx);
    CheckDeleting<cTSCASLockedObjectManager>(
        ctx, "cTSCASLockedObjectManager", 0xcfe720,
        [](cTSCASLockedObjectManager &manager, Rng &rng, bpt::Fakes &fakes) { bpt::Fill(manager, rng, fakes); });
}

// Built, filled, emptied (its map stays usable), filled again and destroyed.
DIFF_TEST(cTSCASLockedObjectManager_Lifetime, 0xcfdf50)
{
    const auto make = ctx.Original<void *(__thiscall *)(void *)>(0xcfdf50);
    const auto clear = ctx.Original<void(__thiscall *)(void *)>(0xcfebc0);
    const auto destroy = ctx.Original<void(__thiscall *)(void *)>(0xcfe450);
    LoggedAllocator allocator(ctx);
    bpt::ImageHeap heap(ctx);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Check(ctx, "cTSCASLockedObjectManager", [&](Record &record, bool original) {
            alignas(8) uint8_t bytes[sizeof(cTSCASLockedObjectManager)];
            std::memset(bytes, 0xcd, sizeof(bytes));
            auto *const manager = reinterpret_cast<cTSCASLockedObjectManager *>(bytes);
            bpt::Fakes fakes;
            Rng rng(seed);
            const auto counts = [&] {
                record.Word(TreeView::Of(manager->mObjects).LooksEmpty());
                for (const auto &fake : fakes.mObjects) record.Word(static_cast<uint32_t>(fake->mCount));
            };
            record.Blocks([&] { original ? make(manager) : new (manager) cTSCASLockedObjectManager; });
            record.Word(vtpair::IsTable(shape::Word(manager, 0), cTSCASLockedObjectManager::kVTable));
            counts();
            bpt::Fill(*manager, rng, fakes);
            record.Blocks([&] { original ? clear(manager) : manager->Clear(); });
            counts();
            bpt::Fill(*manager, rng, fakes);
            record.Blocks([&] { original ? destroy(manager) : manager->cTSCASLockedObjectManager::~cTSCASLockedObjectManager(); });
            for (const auto &fake : fakes.mObjects) record.Word(static_cast<uint32_t>(fake->mCount));
        });
    }
}

DIFF_TEST(cTSCASBodyPartSystem_GeometryCacheLifetime, 0xd0a9e0)
{
    const auto make = ctx.Original<void *(__thiscall *)(void *)>(0xd0a970);
    const auto clear = ctx.Original<void(__thiscall *)(void *)>(0xd0a9e0);
    const auto destroy = ctx.Original<void(__thiscall *)(void *)>(0xd0a980);
    LoggedAllocator allocator(ctx);
    bpt::ImageHeap heap(ctx);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Check(ctx, "PartGeometryCache", [&](Record &record, bool original) {
            alignas(4) uint8_t bytes[sizeof(PartGeometryCache)];
            std::memset(bytes, 0xcd, sizeof(bytes));
            auto *const cache = reinterpret_cast<PartGeometryCache *>(bytes);
            bpt::Fakes fakes;
            Rng rng(seed);
            const auto fill = [&] {
                if (rng() % 5 == 0) return; // without its map
                cache->mContainers = new PartGeometryCache::Map;
                for (uint32_t n = rng() % 6; n > 0; --n) {
                    auto &container = (*cache->mContainers)[{rng() % 3, rng() % 2, rng() % 2, rng() % 2}];
                    if (container.Get() != nullptr || rng() % 5 == 0) continue;
                    bpt::CountedFake *const fake = fakes.New();
                    fake->mCount = 1;
                    *container.AsPPVoid() = fake;
                }
            };
            record.Blocks([&] { original ? make(cache) : new (cache) PartGeometryCache; });
            record.Word(shape::Word(cache, 0));
            fill();
            record.Blocks([&] { original ? clear(cache) : cache->Clear(); });
            record.Word(shape::Word(cache, 0));
            fill();
            record.Blocks([&] { original ? destroy(cache) : std::destroy_at(cache); });
            for (const auto &fake : fakes.mObjects) record.Word(static_cast<uint32_t>(fake->mCount));
        });
    }
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu service blocks left", LoggedAllocator::live.size());
}

// ---- The cheats --------------------------------------------------------------------------------------------------------

namespace {

std::vector<std::string> gCalls;
uint32_t gSwitches = 0; // bit 0: "on" was given; bit 1: "off"

uint32_t __fastcall HasSwitch(void *, void *, const char *name)
{
    gCalls.push_back(std::string("has ") + name);
    return (std::strcmp(name, "on") == 0 ? gSwitches & 1 : std::strcmp(name, "off") == 0 ? gSwitches >> 1 & 1 : 0) | 0x5a00;
}
void __fastcall SetLimits(void *, void *, uint32_t on) { gCalls.push_back("limits " + std::to_string(on & 0xff)); }
void __fastcall ClearData(void *, void *, uint32_t what) { gCalls.push_back("clear " + std::to_string(what)); }
uint32_t __fastcall ReleaseSystem(void *, void *)
{
    gCalls.push_back("release");
    return 1;
}

// The framework's slot 5: the system, for whoever asks.
void *gAskedSystem = nullptr;
bool __fastcall GetSystemService(void *, void *, uint32_t service, uint32_t iid, void **out)
{
    gCalls.push_back("service " + std::to_string(service) + " " + std::to_string(iid));
    *out = gAskedSystem;
    return true;
}

} // namespace

// Both commands' slots 3-6, against a system and arguments that write down what they are asked; the system from its cell or,
// when that is empty, from the framework. (The command itself is not used, but for its table.)
// The help is in our own words (0xceab80, 0xceab90 return the game's): only that both sides have one is compared.
DIFF_TEST(cTSCASBodyPartSystem_Cheats, 0xceaba0)
{
    const void *systemTable[bpt::kSlots] = {}, *argumentsTable[17] = {}, *frameworkTable[6] = {};
    systemTable[2] = reinterpret_cast<const void *>(&ReleaseSystem);
    systemTable[3] = reinterpret_cast<const void *>(&ClearData);
    systemTable[67] = reinterpret_cast<const void *>(&SetLimits);
    argumentsTable[12] = reinterpret_cast<const void *>(&HasSwitch);
    frameworkTable[5] = reinterpret_cast<const void *>(&GetSystemService);
    const void *const *system = systemTable, *const *arguments = argumentsTable, *const *framework = frameworkTable;
    gAskedSystem = &system;
    void **const cell = ctx.image.At<void *>(0x10faf70);
    void *const saved = *cell;
    void **const frameworkCell = ctx.image.At<void *>(0x10c9378);
    void *const savedFramework = *frameworkCell;
    *frameworkCell = &framework;

    using Execute = void(__thiscall *)(void *, void *);
    using SetContext = void(__thiscall *)(void *, void *, void *);
    using GetName = const char *(__thiscall *)(void *);
    using GetHelp = const char *(__thiscall *)(void *, uint32_t);
    cBlendLimitCheat limits;
    cPurgeFaceSystemMemoryCheat purge;
    const struct {
        cStatelessCheat *ours;
        uint32_t execute, name, help;
    } cheats[] = {{&limits, 0xceaba0, 0xcf43b0, 0xceab80}, {&purge, 0xceac00, 0xcf43c0, 0xceab90}};
    int parsers[2] = {}, states[2] = {};
    for (const auto &cheat : cheats) {
        for (void *const state : {static_cast<void *>(nullptr), static_cast<void *>(&states[0]), static_cast<void *>(&states[1])}) {
            uint32_t kept[2][3];
            for (int side = 0; side < 2; ++side) {
                auto *const parser = reinterpret_cast<nGZCommandParser::cIBaseParser *>(&parsers[0]);
                cheat.ours->mState = &parsers[1];
                if (side == 0) ctx.Original<SetContext>(0x369510)(cheat.ours, parser, state);
                else cheat.ours->SetContext(parser, state);
                for (int k = 0; k < 3; ++k) kept[side][k] = shape::Word(cheat.ours, k + 1);
            }
            ++ctx.cases;
            if (std::memcmp(kept[0], kept[1], sizeof(kept[0])) != 0) ctx.Fail("SetContext: state %x, ours %x", kept[0][2], kept[1][2]);
        }
        for (uint32_t i = 0; i < 8; ++i) {
            gSwitches = i % 4;
            void *const cached = i < 4 ? &system : nullptr;
            std::vector<std::string> calls[2];
            *cell = cached;
            ctx.Original<Execute>(cheat.execute)(cheat.ours, &arguments);
            calls[0].swap(gCalls);
            if (*cell != &system) ctx.Fail("Execute (0x%x): the system was not kept in its cell", cheat.execute);
            *cell = cached;
            cheat.ours->Execute(reinterpret_cast<nGZCommandParser::cIArguments *>(&arguments));
            calls[1].swap(gCalls);
            ++ctx.cases;
            if (calls[0] != calls[1] || calls[0].empty()) ctx.Fail("Execute (0x%x), switches %u: other calls", cheat.execute, gSwitches);
        }
        const char *const name = ctx.Original<GetName>(cheat.name)(cheat.ours);
        ++ctx.cases;
        if (std::strcmp(name, cheat.ours->GetName()) != 0) ctx.Fail("GetName: %s, ours %s", name, cheat.ours->GetName());
        for (const uint32_t index : {0u, 1u, 7u}) {
            const char *const help = ctx.Original<GetHelp>(cheat.help)(cheat.ours, index);
            ++ctx.cases;
            if (*help == 0 || *cheat.ours->GetHelp(index) == 0) ctx.Fail("GetHelp(%u): an empty text", index);
        }
    }
    *cell = saved;
    *frameworkCell = savedFramework;
}
