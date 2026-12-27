// Differential tests for the modifier-stack functions of nTSCASCore::cTSCASBodyPartSystem's interface subobject
// (vftable 0xeba198). See cas_body_part_system.h for the fixture: a whole object buffer, a modifier stack and a redo stack
// built on the heap from specs with the original record constructors, and a fake vtable copy whose slots record calls.
#include "cas_body_part_system.h"

#include <cmath>
#include <limits>

namespace bpt {

std::vector<Event> gEvents;
const uint8_t *gBase = nullptr;

namespace {

// n items of two pool names and a number.
nTSCASCore::BodyPartItemVector BuildItems(int n, std::mt19937 &rng)
{
    nTSCASCore::BodyPartItemVector items(static_cast<size_t>(n));
    for (nTSCASCore::BodyPartItem &item : items) {
        item.mFirst.mString = RandomName(rng);
        item.mSecond.mString = RandomName(rng);
        item.mValue = static_cast<decltype(item.mValue)>(rng());
    }
    return items;
}

const char *const kNames[] = {"alpha", "ALPHA", "Alpha", "beta", "gamma", "", "a_rather_long_name_over_fifteen",
                              "A_RATHER_LONG_NAME_OVER_FIFTEEN", "x", "fifteen_chars_ab", "0123456789abcde"};

} // namespace

const char *RandomName(std::mt19937 &rng)
{
    return kNames[rng() % (sizeof(kNames) / sizeof(kNames[0]))];
}

Spec RandomSpec(std::mt19937 &rng)
{
    static const int kKinds[] = {0, 1, 1, 1, 2, 3, 3, 5, 6, 7, 7, 8, 9, -1, 4};
    static const float kWeights[] = {0.0f, 1.0f, 0.5f, -1.0f, 0.25f, 0.75f, std::numeric_limits<float>::quiet_NaN(), 2.0f};
    Spec s;
    s.kind = kKinds[rng() % (sizeof(kKinds) / sizeof(kKinds[0]))];
    s.a = static_cast<int16_t>(rng() % 4 == 0 ? static_cast<int16_t>(rng()) : rng() % 4);
    s.b = static_cast<int16_t>(rng() % 3);
    s.value = static_cast<int32_t>(rng() % 3 == 0 ? rng() : rng() % 4);
    s.weight = rng() % 5 == 0 ? static_cast<float>(static_cast<int>(rng() % 200) - 100) / 17.0f : kWeights[rng() % 8];
    s.extra = rng() % 2 ? 0.0f : static_cast<float>(rng() % 100) / 7.0f;
    s.name = RandomName(rng);
    s.items = rng() % 6 == 0 ? static_cast<int>(rng() % 3) : 0;
    return s;
}

std::vector<Spec> RandomSpecs(std::mt19937 &rng, int maxCount)
{
    std::vector<Spec> v(rng() % (maxCount + 1));
    for (auto &s : v) s = RandomSpec(rng);
    return v;
}

Scenario RandomScenario(std::mt19937 &rng)
{
    Scenario sc;
    for (auto &b : sc.bytes) b = static_cast<uint8_t>(rng());
    sc.stack = RandomSpecs(rng, 6);
    sc.redo = RandomSpecs(rng, 4);
    sc.stackSpare = rng() % 3 == 0 ? 0 : static_cast<int>(rng() % 4) + 1;
    sc.redoSpare = rng() % 3 == 0 ? 0 : static_cast<int>(rng() % 4) + 1;
    return sc;
}

BodyPartEntryVector *BuildStack(const std::vector<Spec> &specs, int spare)
{
    auto *const stack = new BodyPartEntryVector;
    stack->reserve(specs.size() + static_cast<size_t>(spare));
    std::mt19937 itemRng(static_cast<uint32_t>(specs.size() * 977 + spare));
    for (const Spec &spec : specs) {
        BodyPartEntry &entry = stack->emplace_back(spec.name.c_str(), spec.kind, spec.weight, spec.extra);
        entry.mValue = spec.value;
        entry.mShortA = spec.a;
        entry.mShortB = spec.b;
        entry.mItems = BuildItems(spec.items, itemRng);
    }
    return stack;
}

void Setup(difftest::Context &, World &w, const Scenario &sc, const void *vtable)
{
    std::memset(w.front, 0xA5, sizeof(w.front));
    std::memset(w.back, 0x5A, sizeof(w.back));
    std::memcpy(w.full, sc.bytes, sizeof(w.full));
    w.stack = BuildStack(sc.stack, sc.stackSpare);
    w.redo = BuildStack(sc.redo, sc.redoSpare);
    Iface *s = w.S();
    std::memcpy(static_cast<void *>(s), &vtable, sizeof(vtable)); // the vtable word
    s->mStack = w.stack;
    s->mRedoStack = w.redo;
}

std::vector<uint8_t> Snapshot(const BodyPartEntryVector *v)
{
    std::vector<uint8_t> out;
    auto put = [&](const void *p, size_t n) {
        const uint8_t *b = static_cast<const uint8_t *>(p);
        out.insert(out.end(), b, b + n);
    };
    for (const BodyPartEntry &e : *v) {
        put(&e.mKind, 4);
        put(&e.mShortA, 2);
        put(&e.mShortB, 2);
        put(&e.mValue, 4);
        put(&e.mWeight, 4);
        const auto text = [&](const cRZString &s) {
            put(s.mString.c_str(), s.mString.size() + 1);
            put(&s.mRefCount, 4);
        };
        const uint32_t items = static_cast<uint32_t>(e.mItems.size());
        put(&items, 4);
        for (const nTSCASCore::BodyPartItem &item : e.mItems) {
            text(item.mFirst);
            text(item.mSecond);
            put(&item.mValue, 4);
        }
        put(&e.mExtra, 4);
        text(e.mName);
    }
    const uint32_t count = static_cast<uint32_t>(v->size());
    const uint32_t spare = static_cast<uint32_t>(v->capacity() - v->size());
    put(&count, 4);
    put(&spare, 4);
    return out;
}

std::vector<uint8_t> Normalised(World &w)
{
    std::vector<uint8_t> v(w.full, w.full + kObject);
    std::memset(v.data() + kIfaceOffset + 0x18, 0, 8); // the two stack pointers
    return v;
}

bool CanariesIntact(const World &w)
{
    for (uint8_t b : w.front)
        if (b != 0xA5) return false;
    for (uint8_t b : w.back)
        if (b != 0x5A) return false;
    return true;
}

VTable CopyVTable(const difftest::Context &ctx)
{
    VTable v;
    std::memcpy(v.slots, ctx.image.At(Iface::kVTable), sizeof(v.slots));
    return v;
}

} // namespace bpt


namespace {

using namespace bpt;

constexpr int kAgeOffset = kIfaceOffset + 0x118; // the selector read by the gated pushes

// A name that sometimes is not in the pool.
const char *QueryName(std::mt19937 &rng)
{
    return rng() % 8 == 0 ? "nothing_like_it" : RandomName(rng);
}

// Makes the newest record a kind-1 record with a pool name about half of the time, so the top-of-stack paths are reached.
void BiasTop(Scenario &sc, std::mt19937 &rng, int32_t kind)
{
    if (sc.stack.empty() || rng() % 2) return;
    sc.stack.back().kind = kind;
    sc.stack.back().name = RandomName(rng);
}

void SetAge(Scenario &sc, std::mt19937 &rng)
{
    const uint32_t age = rng() % 4 == 0 ? 0 : static_cast<uint32_t>(rng() % 5);
    std::memcpy(sc.bytes + kAgeOffset, &age, 4);
}

} // namespace

DIFF_TEST(cTSCASBodyPartSystem_HasActiveMorph, 0xcf3220)
{
    std::mt19937 rng(0xcf3220);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, const char *)>(0xcf3220);
    const VTable vt = CopyVTable(ctx);
    Env env(ctx);
    for (int i = 0; i < 6000; ++i) {
        Scenario sc = RandomScenario(rng);
        const char *name = QueryName(rng);
        Compare(ctx, "HasActiveMorph", sc, vt, [&](World &w, bool original) -> uint64_t {
            // The original returns al only (the upper bits are leftovers).
            return (original ? orig(w.S(), name) : static_cast<uint32_t>(w.S()->HasActiveMorph(name))) & 0xff;
        });
    }
}

DIFF_TEST(cTSCASBodyPartSystem_TopMorphWeight, 0xce1690)
{
    std::mt19937 rng(0xce1690);
    auto orig = ctx.Original<float(__thiscall *)(void *, const char *)>(0xce1690);
    const VTable vt = CopyVTable(ctx);
    Env env(ctx);
    for (int i = 0; i < 6000; ++i) {
        Scenario sc = RandomScenario(rng);
        BiasTop(sc, rng, 1);
        const char *name = QueryName(rng);
        Compare(ctx, "TopMorphWeight", sc, vt, [&](World &w, bool original) -> uint64_t {
            return FloatBits(original ? orig(w.S(), name) : w.S()->TopMorphWeight(name));
        });
    }
}

// Slot 50 takes a second argument it ignores (ret 8).
DIFF_TEST(cTSCASBodyPartSystem_SumNamedWeights, 0xcf4310)
{
    std::mt19937 rng(0xcf4310);
    auto orig = ctx.Original<float(__thiscall *)(void *, const char *, uint32_t)>(0xcf4310);
    const VTable vt = CopyVTable(ctx);
    Env env(ctx);
    for (int i = 0; i < 8000; ++i) {
        Scenario sc = RandomScenario(rng);
        sc.stack = RandomSpecs(rng, 8);
        const char *name = QueryName(rng);
        const uint32_t unused = static_cast<uint32_t>(rng());
        Compare(ctx, "SumNamedWeights", sc, vt, [&](World &w, bool original) -> uint64_t {
            return FloatBits(original ? orig(w.S(), name, unused) : w.S()->SumNamedWeights(name, unused));
        });
    }
}

DIFF_TEST(cTSCASBodyPartSystem_ClearPartWeight, 0xcf7370)
{
    std::mt19937 rng(0xcf7370);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, int32_t, int32_t)>(0xcf7370);
    const VTable vt = CopyVTable(ctx);
    Env env(ctx);
    for (int i = 0; i < 8000; ++i) {
        Scenario sc = RandomScenario(rng);
        sc.stack = RandomSpecs(rng, 8);
        const int32_t value = static_cast<int32_t>(rng() % 5);
        const int32_t category = rng() % 3 == 0 ? -1 : static_cast<int32_t>(rng() % 5);
        Compare(ctx, "ClearPartWeight", sc, vt, [&](World &w, bool original) -> uint64_t {
            // Only al is meaningful.
            return (original ? orig(w.S(), value, category) : static_cast<uint32_t>(w.S()->ClearPartWeight(value, category))) &
                   0xff;
        });
    }
}

// Slot 39: some kind-3 records are named by the text form of the GUID (read from the game's format string).
DIFF_TEST(cTSCASBodyPartSystem_ClearGuidPartWeights, 0xcf7220)
{
    std::mt19937 rng(0xcf7220);
    auto orig = ctx.Original<void(__thiscall *)(void *, const uint32_t *)>(0xcf7220);
    const VTable vt = CopyVTable(ctx);
    Env env(ctx);
    const char *format = ctx.image.At<const char>(0xdce3cc);
    for (int i = 0; i < 4000; ++i) {
        Scenario sc = RandomScenario(rng);
        sc.stack = RandomSpecs(rng, 6);
        uint32_t guid[4];
        for (auto &g : guid) g = rng() % 4 == 0 ? 0 : static_cast<uint32_t>(rng());
        char text[64];
        std::snprintf(text, sizeof(text), format, guid[0], guid[1] >> 16, guid[1] & 0xffff, guid[2] >> 16, guid[2] & 0xffff,
                      guid[3]);
        for (auto &s : sc.stack) {
            if (rng() % 3 == 0) s.name = text;
            if (rng() % 8 == 0) s.name = std::string(text) + "x"; // a prefix match must not count
        }
        Compare(ctx, "ClearGuidPartWeights", sc, vt, [&](World &w, bool original) -> uint64_t {
            if (original) orig(w.S(), guid);
            else w.S()->ClearGuidPartWeights(guid);
            return 0;
        });
    }
}

// ---- Pushes --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSCASBodyPartSystem_PushMarker, 0xcf59e0)
{
    std::mt19937 rng(0xcf59e0);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0xcf59e0);
    const VTable vt = CopyVTable(ctx);
    Env env(ctx);
    for (int i = 0; i < 1500; ++i) {
        Scenario sc = RandomScenario(rng);
        Compare(ctx, "PushMarker", sc, vt, [&](World &w, bool original) -> uint64_t {
            if (original) orig(w.S());
            else w.S()->PushMarker();
            return 0;
        });
    }
}

DIFF_TEST(cTSCASBodyPartSystem_PushKind0, 0xcf5e50)
{
    std::mt19937 rng(0xcf5e50);
    auto orig = ctx.Original<void(__thiscall *)(void *, const char *)>(0xcf5e50);
    const VTable vt = CopyVTable(ctx);
    Env env(ctx);
    for (int i = 0; i < 1500; ++i) {
        Scenario sc = RandomScenario(rng);
        const char *name = RandomName(rng);
        Compare(ctx, "PushKind0", sc, vt, [&](World &w, bool original) -> uint64_t {
            if (original) orig(w.S(), name);
            else w.S()->PushKind0(name);
            return 0;
        });
    }
}

// Slot 33: only when the +0x118 selector is non-zero; the item vector (0x44-byte items) is copied.
DIFF_TEST(cTSCASBodyPartSystem_PushKind5, 0xcf5ce0)
{
    std::mt19937 rng(0xcf5ce0);
    auto orig = ctx.Original<void(__thiscall *)(void *, const void *)>(0xcf5ce0);
    const VTable vt = CopyVTable(ctx);
    Env env(ctx);
    for (int i = 0; i < 2000; ++i) {
        Scenario sc = RandomScenario(rng);
        SetAge(sc, rng);
        // The source vector is shared by both sides (the original copies from it and does not change it).
        Spec holder;
        holder.items = static_cast<int>(rng() % 4);
        std::vector<Spec> one{holder};
        BodyPartEntryVector *src = BuildStack(one, 0);
        const BodyPartEntry &record = src->front();
        Compare(ctx, "PushKind5", sc, vt, [&](World &w, bool original) -> uint64_t {
            if (original) orig(w.S(), &record.mItems);
            else w.S()->PushKind5(&record.mItems);
            return 0;
        });
    }
}

// Slot 35: a named weight (a cRZString and a float at +0x20); only when the selector is non-zero, and then it sets +0x12a.
DIFF_TEST(cTSCASBodyPartSystem_PushKind6, 0xcf5da0)
{
    std::mt19937 rng(0xcf5da0);
    auto orig = ctx.Original<void(__thiscall *)(void *, const void *)>(0xcf5da0);
    const VTable vt = CopyVTable(ctx);
    Env env(ctx);
    for (int i = 0; i < 2000; ++i) {
        Scenario sc = RandomScenario(rng);
        SetAge(sc, rng);
        nTSCASCore::NamedWeight source;
        source.mName.Construct(RandomName(rng));
        source.mWeight = static_cast<float>(rng() % 100) / 8.0f;
        Compare(ctx, "PushKind6", sc, vt, [&](World &w, bool original) -> uint64_t {
            if (original) orig(w.S(), &source);
            else w.S()->PushKind6(&source);
            return 0;
        });
    }
}
