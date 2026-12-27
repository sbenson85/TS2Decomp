// Differential tests for nTSCASCore::cTSSimFragment (src/cas/cTSSimFragment.cpp): an object's place in a catalogue bin,
// its property-set form and the product it asks its object for. See cas_data_fixture.h for how the two sides run.
//
// Narrowings:
// - 0xb86ea0 (constructor): fields only. The padding after the flag (+0xf; store at 0xb86ec5) and after the string index
//   (+0x72; store at 0xb86eb1) is never written, on either side.
// - 0xb871d0 (destructor): the vtable word it leaves in the dead object (store at 0xb871d0) is not compared (no caller
//   reads it: 0xb8fd90 frees the object next at 0xb8fda3; ours leaves it out as a dead store).
#include "cas_data_fixture.h"

#include "cas/cTSSimFragment.h"
#include "gz/cGZAny.h"

#include <map>
#include <memory>
#include <new>
#include <string>

namespace {

using namespace casdata;
using nTSCASCore::cTSSimFragment;

const void *OurFragmentTable()
{
    static const uint32_t kFaces[] = {0};
    return shape::Ours<cTSSimFragment>(kFaces).face[0];
}
const vtpair::Entry kFragmentPairs[] = {{"nTSCASCore::cTSSimFragment", cTSSimFragment::kVTable, &OurFragmentTable}};
REGISTER_VT_PAIRS(kFragmentPairs);

void LogFragment(const cTSSimFragment *fragment, int side)
{
    LogVTable(fragment, 0, side, cTSSimFragment::kVTable);
    Ev(fragment->mRefCount);
    Ev(uint32_t(fragment->mSortIndex));
    Ev(fragment->mProduct);
    Ev(*reinterpret_cast<const uint8_t *>(&fragment->mProductUnknown));
    LogKey(fragment->mKey);
    LogKey(fragment->mIconKey);
    LogKey(fragment->mStringSetKey);
    LogKey(fragment->mBinKey);
    LogKey(fragment->mObjectKey);
    LogKey(fragment->mCreator);
    Ev(fragment->mStringIndex);
}

cTSSimFragment *Make(difftest::Context &ctx, int side)
{
    return side ? cTSSimFragment::Create() : ctx.Original<cTSSimFragment *(__cdecl *)()>(0xb8b2f0)();
}

// Every field different, so a function that takes the wrong one shows.
cTSSimFragment *MakeFilled(difftest::Context &ctx, int side, std::mt19937 &rng)
{
    cTSSimFragment *const fragment = Make(ctx, side);
    fragment->mRefCount = 2 + rng() % 5;
    fragment->mSortIndex = int32_t(rng());
    fragment->mProduct = uint16_t(rng());
    fragment->mProductUnknown = rng() % 2 != 0;
    fragment->mKey = RandomKey(rng);
    fragment->mIconKey = RandomKey(rng);
    fragment->mStringSetKey = RandomKey(rng);
    fragment->mBinKey = RandomKey(rng);
    fragment->mObjectKey = RandomKey(rng);
    if (rng() % 2) fragment->mCreator = RandomKey(rng);
    fragment->mStringIndex = uint16_t(rng());
    return fragment;
}

// ---- a property set of any values ----

constexpr uint32_t kUint32 = 0xeb61e4f7, kSint32 = 0x0c264712, kString = 0x0b8bea18;

void LogAny(const cIGZAny *any)
{
    Ev(any->GetType());
    if (any->GetType() == kUint32) Ev(static_cast<const gz::AnyUint32 *>(any)->mValue);
    else if (any->GetType() == kSint32) Ev(uint32_t(static_cast<const gz::AnySint32 *>(any)->mValue));
    else if (any->GetType() == kString) propfx::LogText(static_cast<const gz::AnyString *>(any)->mString->ToChar());
    else Unexpected("a value of another type");
}

// Answers as the game's set does: a value is handed over only into one of its own type. Logs every call.
class PropertySet : public cIGZPropertySetString {
public:
    void Put(const char *name, const cIGZAny &value) { mValues[name].reset(value.Clone()); }

    bool SetProperty(const GZServiceString *key, void *value) override
    {
        Ev(0x5e7);
        propfx::LogText(key->c_str());
        LogAny(static_cast<const cIGZAny *>(value));
        return true;
    }
    void *GetProperty(const GZServiceString *key) override { return Find(8, key); }
    bool GetPropertyValue(const GZServiceString *key, void *out) override
    {
        const cIGZAny *const found = Find(9, key);
        return found && static_cast<cIGZAny *>(out)->Assign(*found);
    }
    bool HasProperty(const GZServiceString *key) override { return Find(10, key) != nullptr; }

    bool QueryInterface(uint32_t, void **) override { Unexpected("QueryInterface"); }
    uint32_t AddRef() override { Unexpected("AddRef"); }
    uint32_t Release() override { Unexpected("Release"); }
    bool RemoveProperty(const GZServiceString *) override { Unexpected("RemoveProperty"); }
    void Clear() override { Unexpected("Clear"); }
    bool GetFirst(GZServiceString *, void **) override { Unexpected("GetFirst"); }
    bool GetNext(GZServiceString *, void **) override { Unexpected("GetNext"); }
    uint32_t GetCount() override { Unexpected("GetCount"); }
    void CopyFrom(cIGZPropertySetString *) override { Unexpected("CopyFrom"); }
    const char *KeyToString(uint32_t, cIGZString *) override { Unexpected("KeyToString"); }

private:
    cIGZAny *Find(uint32_t slot, const GZServiceString *key)
    {
        Ev(slot);
        propfx::LogText(key->c_str());
        const auto found = mValues.find(key->c_str());
        return found == mValues.end() ? nullptr : found->second.get();
    }
    std::map<std::string, std::unique_ptr<cIGZAny>> mValues;
};

// ---- the persist system the product comes from ----

constexpr uint32_t kPersistCell = 0x10fc684; // 0xb8bcb0's cache
constexpr uint32_t kFrameworkCell = 0x10c9378;

svcfx::Obj &Framework() { return svcfx::F(0); }
svcfx::Obj &Persist() { return svcfx::F(1); }
svcfx::Obj &Manager() { return svcfx::F(2); }
svcfx::Obj &Object() { return svcfx::F(3); } // the binable resource: slot 3 its product

// The manager's GetResource(key, iid, out, flags, reserved): the key by content; the out pointer is the caller's.
uint32_t GetResource(svcfx::Obj *self, uint32_t *a)
{
    for (unsigned i = 0; i < 4; ++i) Ev(reinterpret_cast<const uint32_t *>(uintptr_t(a[0]))[i]);
    propfx::KeyServices::Give(a[2], self->value[0] ? &Object() : nullptr);
    if (self->value[0]) ++Object().refs;
    return self->value[1] | (self->value[0] ? 1 : 0);
}

// `cached`: the getter's cell is filled already; else the framework is asked for the service.
void InstallPersist(svcfx::Globals &globals, std::mt19937 &rng, bool cached, bool found, uint16_t product)
{
    svcfx::ResetAll();
    globals.Set(kFrameworkCell, &Framework());
    globals.Set(kPersistCell, cached ? &Persist() : nullptr);
    Framework().Set(5, "ddx", 1, [](svcfx::Obj *, uint32_t *a) -> uint32_t {
        propfx::KeyServices::Give(a[2], &Persist());
        ++Persist().refs;
        return 1;
    });
    Persist().Set(3, "", &Manager());
    Manager().Values("dd");
    Manager().value[0] = found;
    Manager().value[1] = uint32_t(rng()) << 8; // junk above the bool
    Manager().Set(3, "xdxdd", 0, &GetResource);
    Object().Set(3, "", product | uint32_t(rng()) << 16); // junk above the product
}

} // namespace

// 0xb8b2f0 with the constructor 0xb86ea0 it calls.
DIFF_TEST(SimFragment_Create, 0xb8b2f0)
{
    Heap heap(ctx);
    Compare(ctx, "Create", 0, [&](int side) {
        cTSSimFragment *const fragment = Make(ctx, side);
        LogFragment(fragment, side);
        ::operator delete(fragment);
    });
    Compare(ctx, "constructor", 0, [&](int side) {
        void *const block = ::operator new(sizeof(cTSSimFragment));
        std::memset(block, 0xcd, sizeof(cTSSimFragment));
        if (side) ::new (block) cTSSimFragment;
        else ctx.Original<void *(__thiscall *)(void *)>(0xb86ea0)(block);
        LogFragment(static_cast<cTSSimFragment *>(block), side);
        ::operator delete(block);
    });
}

// Release 0xb8fd90 frees the last reference's object; the destructor 0xb871d0 alone leaves its fields as they are.
DIFF_TEST(SimFragment_Release, 0xb8fd90)
{
    Heap heap(ctx);
    for (uint32_t refs = 0; refs < 4; ++refs) {
        Compare(ctx, "Release", refs, [&](int side) {
            cTSSimFragment *const fragment = Make(ctx, side);
            fragment->mRefCount = refs;
            uint32_t left = 0;
            do {
                left = CallSlot<uint32_t>(fragment, 2);
                Ev(left);
            } while (left != 0); // Compare sees a block that stays, and the harness one freed twice
        });
    }
    Compare(ctx, "destructor", 0, [&](int side) {
        std::mt19937 rng(7);
        cTSSimFragment *const fragment = MakeFilled(ctx, side, rng);
        if (side) fragment->cTSSimFragment::~cTSSimFragment();
        else ctx.Original<void(__thiscall *)(void *)>(0xb871d0)(fragment);
        const auto *const words = reinterpret_cast<const uint32_t *>(fragment);
        for (unsigned i = 1; i < sizeof(cTSSimFragment) / 4; ++i) {
            const uint32_t written = i == 0xc / 4 ? 0xffffff : i == 0x70 / 4 ? 0xffff : 0xffffffff;
            Ev(words[i] & written);
        }
        ::operator delete(fragment);
    });
}

DIFF_TEST(SimFragment_QueryInterface, 0xb8dd80)
{
    Heap heap(ctx);
    for (const uint32_t riid : {1u, 0x456b8f1du, 0x0c560f33u, 0u, 0x0c560f39u, 0x456b8f1cu, 0xffffffffu}) {
        Compare(ctx, "QueryInterface", riid, [&](int side) {
            cTSSimFragment *const fragment = Make(ctx, side);
            void *out = nullptr;
            Ev(CallSlot<bool>(fragment, 0, riid, &out));
            Ev(out == fragment ? 1 : out ? 2 : 0);
            LogFragment(fragment, side);
            ::operator delete(fragment);
        });
    }
}

// The accessors: the fragment's own (0xb90910, 0xb90a40, 0xb90780, 0xb907f0, 0xb907a0, 0xb90900) and those folded with
// other classes'.
DIFF_TEST(SimFragment_Accessors, 0xb907f0)
{
    static const SlotRva kSlots[] = {
        {0, 0xb8dd80},  {1, 0x148fb0},  {2, 0xb8fd90},  {3, 0x147790},  {4, 0x47d420},  {5, 0x149cf0},  {6, 0x149d00},
        {7, 0x148ba0},  {8, 0x1eec40},  {9, 0x47d410},  {10, 0x1f5270}, {11, 0x147a30}, {12, 0xb81cb0}, {13, 0x1758b0},
        {14, 0xb90930}, {15, 0x1c6e40}, {16, 0xb90910}, {17, 0xb90a40}, {18, 0xb90780}, {19, 0x1c8800}, {20, 0xb907f0},
        {21, 0x60abb0}, {22, 0xb907a0}, {23, 0x208280}, {24, 0x14a260}, {25, 0x46390},  {26, 0xb90900}, {27, 0xb8dce0},
        {28, 0xb8a400}, {29, 0xb8ed20},
    };
    CheckSlots(ctx, cTSSimFragment::kVTable, kSlots);

    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Compare(ctx, "accessors", seed, [&](int side) {
            std::mt19937 rng(seed);
            cTSSimFragment *const fragment = MakeFilled(ctx, side, rng);
            Ev(CallSlot<uint32_t>(fragment, 1));
            for (const unsigned slot : {5u, 6u, 7u, 11u, 25u}) Ev(CallSlot<uint32_t>(fragment, slot));
            Ev(CallSlot<uint16_t>(fragment, 17));
            cGZPersistResourceKey copy{};
            Ev(CallSlot<cGZPersistResourceKey *>(fragment, 3, &copy) == &copy);
            LogKey(copy);
            for (const unsigned slot : {13u, 15u, 19u, 21u, 23u})
                Ev(uint32_t(CallSlot<uint8_t *>(fragment, slot) - reinterpret_cast<uint8_t *>(fragment)));

            const cGZPersistResourceKey key = RandomKey(rng);
            Ev(CallSlot<bool>(fragment, 4, &key));
            LogFragment(fragment, side);
            for (const unsigned slot : {8u, 9u, 10u}) Ev(CallSlot<bool>(fragment, slot, uint32_t(rng())));
            CallSlot<void>(fragment, 24, uint32_t(rng()));
            CallSlot<void>(fragment, 16, uint32_t(rng())); // junk above the 16-bit index
            LogFragment(fragment, side);
            for (const unsigned slot : {12u, 14u, 18u, 20u, 22u}) {
                const cGZPersistResourceKey other = RandomKey(rng);
                CallSlot<void>(fragment, slot, &other);
                LogFragment(fragment, side);
            }
            CallSlot<void>(fragment, 26, uint32_t(rng()));
            LogFragment(fragment, side);
            // The product is forgotten when any word of the object's key changes, and kept for the same key.
            for (unsigned word = 0; word < 5; ++word) {
                cGZPersistResourceKey object = fragment->mObjectKey;
                if (word < 4) reinterpret_cast<uint32_t *>(&object)[word] ^= 1u << rng() % 32;
                fragment->mProductUnknown = false;
                CallSlot<void>(fragment, 20, &object);
                LogFragment(fragment, side);
            }
            ::operator delete(fragment);
        });
    }
}

// Slot 27 0xb8dce0 with 0xb90d60: the product known, or asked of the object, which may be missing.
DIFF_TEST(SimFragment_GetProduct, 0xb90d60)
{
    Heap heap(ctx);
    svcfx::Globals globals;
    static constexpr uint16_t kProducts[] = {0, 1, 0x7fff, 0x8000, 0xfffe, 0xffff, 0x1234};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Compare(ctx, "GetProduct", seed, [&](int side) {
            std::mt19937 rng(seed);
            InstallPersist(globals, rng, seed % 5 != 0, seed % 3 != 0, kProducts[seed % std::size(kProducts)]);
            cTSSimFragment *const fragment = MakeFilled(ctx, side, rng);
            Ev(CallSlot<uint16_t>(fragment, 27));
            LogFragment(fragment, side);
            Ev(CallSlot<uint16_t>(fragment, 27)); // known by now: the object is not asked again
            // The lookup itself asks whether or not the product is known.
            if (side) fragment->LookUpProduct();
            else ctx.Original<void(__thiscall *)(void *)>(0xb90d60)(fragment);
            LogFragment(fragment, side);
            Ev(uint32_t(Object().refs));
            ::operator delete(fragment);
        });
    }
}

// With and without a key list that may hold the keys already.
DIFF_TEST(SimFragment_SaveToPropertySet, 0xb8a400)
{
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Compare(ctx, "SaveToPropertySet", seed, [&](int side) {
            std::mt19937 rng(seed);
            cTSSimFragment *const fragment = MakeFilled(ctx, side, rng);
            if (rng() % 4 == 0) fragment->mIconKey = fragment->mStringSetKey;
            if (rng() % 4 == 0) fragment->mObjectKey = fragment->mBinKey;
            PropertySet set;
            nTSCASCore::ResourceKeyVector keys;
            for (uint32_t i = rng() % 4; i > 0; --i) keys.push_back(RandomKey(rng));
            for (const cGZPersistResourceKey *key :
                 {&fragment->mObjectKey, &fragment->mBinKey, &fragment->mIconKey, &fragment->mStringSetKey}) {
                if (rng() % 3 == 0) keys.push_back(*key);
            }
            const bool withList = rng() % 5 != 0;
            CallSlot<void>(fragment, 28, static_cast<cIGZPropertySetString *>(&set), withList ? &keys : nullptr);
            for (const cGZPersistResourceKey &key : keys) LogKey(key);
            LogFragment(fragment, side);
            ::operator delete(fragment);
        });
    }
}

// Sets with every property present, absent or of the wrong type; the keys under both their old and their new names.
DIFF_TEST(SimFragment_LoadFromPropertySet, 0xb8ed20)
{
    Heap heap(ctx);
    svcfx::Globals globals;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        Compare(ctx, "LoadFromPropertySet", seed, [&](int side) {
            std::mt19937 rng(seed);
            const uint32_t fileGroup = rng();
            propfx::KeyServices::Install(globals, rng, fileGroup);
            cTSSimFragment *const fragment = MakeFilled(ctx, side, rng);
            PropertySet set;
            const auto put = [&](const std::string &name, const cIGZAny &value) {
                const uint32_t kind = rng() % 8;
                if (kind == 0) return;
                if (kind == 1) set.Put(name.c_str(), gz::AnyString("17"));
                else if (kind == 2) set.Put(name.c_str(), gz::AnySint32(int32_t(rng() % 4)));
                else set.Put(name.c_str(), value);
            };

            nTSCASCore::ResourceKeyVector keys;
            for (uint32_t i = rng() % 6; i > 0; --i) keys.push_back(RandomKey(rng));
            for (const char *const prefix : {"icon", "stringset", "bin", "object"}) {
                const std::string name(prefix);
                if (rng() % 2) {
                    put(name + "restypeid", gz::AnyUint32(rng()));
                    put(name + "groupid", gz::AnyUint32(propfx::KeyServices::Group(rng, fileGroup)));
                    put(name + "id", gz::AnyUint32(rng()));
                }
                put(name + "idx", gz::AnyUint32(rng() % 7)); // some past the end of the list
            }

            char creator[40];
            std::snprintf(creator, sizeof(creator), "%08x-%04x-%04x-%04x-%08x%04x", unsigned(rng()), unsigned(rng() & 0xffff),
                          unsigned(rng() & 0xffff), unsigned(rng() & 0xffff), unsigned(rng()), unsigned(rng() & 0xffff));
            put("creatorid", gz::AnyString(rng() % 6 ? creator : rng() % 2 ? "" : "nobody"));
            if (rng() % 2) put("sortindex", gz::AnyUint32(rng()));
            else put("sortindex", gz::AnySint32(int32_t(rng())));
            put("stringindex", gz::AnyUint32(rng()));

            CallSlot<void>(fragment, 29, static_cast<cIGZPropertySetString *>(&set), rng() % 5 ? &keys : nullptr,
                           rng() % 4 ? propfx::KeyServices::Segment() : nullptr);
            LogFragment(fragment, side);
            ::operator delete(fragment);
        });
    }
}
