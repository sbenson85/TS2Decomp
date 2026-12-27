// Differential tests for nTSCASCore::cTSBinInfo (src/cas/cTSBinInfo.cpp): a catalogue bin and its property-set form.
// See cas_data_fixture.h for how the two sides run.
//
// Narrowings:
// - 0xb86e30 (constructor): fields only. The padding after the 16-bit fields (+0x1e, +0x26; stores at 0xb86e3b, 0xb86e41)
//   is never written, on either side.
// - 0xb871c0 (destructor): the vtable word it leaves in the dead object (store at 0xb871c0) is not compared (no caller
//   reads it: 0xb8fd60 frees the object next at 0xb8fd73; ours leaves it out as a dead store).
#include "cas_data_fixture.h"

#include "cas/cTSBinInfo.h"
#include "gz/cGZAny.h"

#include <map>
#include <memory>
#include <new>
#include <string>

namespace {

using namespace casdata;
using nTSCASCore::cTSBinInfo;

const void *OurBinTable()
{
    static const uint32_t kFaces[] = {0};
    return shape::Ours<cTSBinInfo>(kFaces).face[0];
}
const vtpair::Entry kBinPairs[] = {{"nTSCASCore::cTSBinInfo", cTSBinInfo::kVTable, &OurBinTable}};
REGISTER_VT_PAIRS(kBinPairs);

void LogBin(const cTSBinInfo *bin, int side)
{
    LogVTable(bin, 0, side, cTSBinInfo::kVTable);
    Ev(bin->mRefCount);
    Ev(bin->mTypeMask);
    LogKey(bin->mCreator);
    Ev(bin->mProduct);
    Ev(uint32_t(bin->mSortIndex));
    Ev(bin->mStringIndex);
    Ev(bin->mFlags);
    LogKey(bin->mKey);
    LogKey(bin->mIconKey);
    LogKey(bin->mStringSetKey);
}

cTSBinInfo *Make(difftest::Context &ctx, int side)
{
    return side ? cTSBinInfo::Create() : ctx.Original<cTSBinInfo *(__cdecl *)()>(0xb8b2d0)();
}

// Every field different, so a function that takes the wrong one shows.
cTSBinInfo *MakeFilled(difftest::Context &ctx, int side, std::mt19937 &rng)
{
    cTSBinInfo *const bin = Make(ctx, side);
    bin->mRefCount = 2 + rng() % 5;
    bin->mTypeMask = rng();
    if (rng() % 2) bin->mCreator = RandomKey(rng);
    bin->mProduct = uint16_t(rng());
    bin->mSortIndex = int32_t(rng());
    bin->mStringIndex = uint16_t(rng());
    bin->mFlags = rng();
    bin->mKey = RandomKey(rng);
    bin->mIconKey = RandomKey(rng);
    bin->mStringSetKey = RandomKey(rng);
    return bin;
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

struct NamedType {
    uint32_t type;
    const char *name;
};
constexpr NamedType kTypes[] = {
    {0x20, "archetype"},       {0x80, "clothing"},         {0x10, "cosmetics"},    {0x2, "gamehead"},
    {0x1, "gamesim"},          {0x8, "genetics"},          {0x1000, "toolmodifier"}, {0x40, "modifier"},
    {0x4, "toolsim"},          {0x100, "collection"},      {0x400, "communitylotcollection"},
    {0x200, "gamenpcsim"},     {0x500, "lotcollection"},   {0x2000, "gamepetbreed"}, {0x4000, "gamepetcoat"},
    {0x8000, "gamebodyoptions"}, {0x10000, "breedcollection"}, {0x20000, "specialoutfit"}, {0x40000, "hiddenpetbreed"},
};

} // namespace

// 0xb8b2d0 with the constructor 0xb86e30 it calls.
DIFF_TEST(BinInfo_Create, 0xb8b2d0)
{
    Heap heap(ctx);
    Compare(ctx, "Create", 0, [&](int side) {
        cTSBinInfo *const bin = Make(ctx, side);
        LogBin(bin, side);
        ::operator delete(bin);
    });
    Compare(ctx, "constructor", 0, [&](int side) {
        void *const block = ::operator new(sizeof(cTSBinInfo));
        std::memset(block, 0xcd, sizeof(cTSBinInfo));
        if (side) ::new (block) cTSBinInfo;
        else ctx.Original<void *(__thiscall *)(void *)>(0xb86e30)(block);
        LogBin(static_cast<cTSBinInfo *>(block), side);
        ::operator delete(block);
    });
}

// Release 0xb8fd60 frees the last reference's object; the destructor 0xb871c0 alone leaves its fields as they are.
DIFF_TEST(BinInfo_Release, 0xb8fd60)
{
    Heap heap(ctx);
    for (uint32_t refs = 0; refs < 4; ++refs) {
        Compare(ctx, "Release", refs, [&](int side) {
            cTSBinInfo *const bin = Make(ctx, side);
            bin->mRefCount = refs;
            uint32_t left = 0;
            do {
                left = CallSlot<uint32_t>(bin, 2);
                Ev(left);
            } while (left != 0); // Compare sees a block that stays, and the harness one freed twice
        });
    }
    Compare(ctx, "destructor", 0, [&](int side) {
        std::mt19937 rng(7);
        cTSBinInfo *const bin = MakeFilled(ctx, side, rng);
        if (side) bin->cTSBinInfo::~cTSBinInfo();
        else ctx.Original<void(__thiscall *)(void *)>(0xb871c0)(bin);
        const auto *const words = reinterpret_cast<const uint32_t *>(bin);
        for (unsigned i = 1; i < sizeof(cTSBinInfo) / 4; ++i) Ev(i == 0x1c / 4 || i == 0x24 / 4 ? words[i] & 0xffff : words[i]);
        ::operator delete(bin);
    });
}

DIFF_TEST(BinInfo_QueryInterface, 0xb8dd50)
{
    Heap heap(ctx);
    for (const uint32_t riid : {1u, 0x456b8f1du, 0x6c4f3599u, 0u, 0x6c4f359du, 0x456b8f1cu, 0xffffffffu}) {
        Compare(ctx, "QueryInterface", riid, [&](int side) {
            cTSBinInfo *const bin = Make(ctx, side);
            void *out = nullptr;
            Ev(CallSlot<bool>(bin, 0, riid, &out));
            Ev(out == bin ? 1 : out ? 2 : 0);
            LogBin(bin, side);
            ::operator delete(bin);
        });
    }
}

// The accessors: the bin's own 0xb907e0, 0xb90920, 0xb90790 and 0xb90830, and those folded with other classes'.
DIFF_TEST(BinInfo_Accessors, 0xb90830)
{
    static const SlotRva kSlots[] = {
        {0, 0xb8dd50},  {1, 0x148fb0},  {2, 0xb8fd60},  {3, 0x470df0},  {4, 0x471210},  {5, 0x147770},  {6, 0x1457d0},
        {7, 0x147800},  {8, 0x471250},  {9, 0x4711f0},  {10, 0x471200}, {11, 0x147a30}, {12, 0x46390},  {13, 0x14a260},
        {14, 0x44c520}, {15, 0xb907e0}, {16, 0x1d3f80}, {17, 0xb90920}, {18, 0x57ea10}, {19, 0xb90790}, {20, 0x46bf40},
        {21, 0xb90830}, {22, 0x15e550}, {23, 0x458280}, {24, 0xb89b60}, {25, 0xb8e0d0}, {26, 0x1f9ac0}, {27, 0x15f390},
        {28, 0x451d00}, {29, 0x450f80},
    };
    CheckSlots(ctx, cTSBinInfo::kVTable, kSlots);

    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Compare(ctx, "accessors", seed, [&](int side) {
            std::mt19937 rng(seed);
            cTSBinInfo *const bin = MakeFilled(ctx, side, rng);
            Ev(CallSlot<uint32_t>(bin, 1));
            for (const unsigned slot : {5u, 6u, 7u, 11u, 12u, 22u, 27u}) Ev(CallSlot<uint32_t>(bin, slot));
            for (const unsigned slot : {20u, 29u}) Ev(CallSlot<uint16_t>(bin, slot));
            cGZPersistResourceKey copy{};
            Ev(CallSlot<cGZPersistResourceKey *>(bin, 3, &copy) == &copy);
            LogKey(copy);
            for (const unsigned slot : {14u, 16u, 18u})
                Ev(uint32_t(CallSlot<uint8_t *>(bin, slot) - reinterpret_cast<uint8_t *>(bin)));

            const cGZPersistResourceKey key = RandomKey(rng);
            Ev(CallSlot<bool>(bin, 4, &key));
            LogBin(bin, side);
            for (const unsigned slot : {8u, 9u, 10u}) Ev(CallSlot<bool>(bin, slot, uint32_t(rng())));
            for (const unsigned slot : {13u, 23u, 26u}) CallSlot<void>(bin, slot, uint32_t(rng()));
            CallSlot<void>(bin, 28, uint16_t(rng()));
            LogBin(bin, side);
            for (const unsigned slot : {15u, 17u, 19u}) {
                const cGZPersistResourceKey other = RandomKey(rng);
                CallSlot<void>(bin, slot, &other);
                LogBin(bin, side);
            }
            // A product sticks only while no word of the creator is set.
            for (unsigned word = 0; word < 5; ++word) {
                bin->mCreator = {};
                if (word < 4) reinterpret_cast<uint32_t *>(&bin->mCreator)[word] = 1u << rng() % 32;
                bin->mProduct = 0x5555;
                CallSlot<void>(bin, 21, uint16_t(rng() | 1));
                Ev(bin->mProduct);
            }
            ::operator delete(bin);
        });
    }
}

// Every type mask (and some that are none), with and without a key list that may hold the keys already.
DIFF_TEST(BinInfo_SaveToPropertySet, 0xb89b60)
{
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Compare(ctx, "SaveToPropertySet", seed, [&](int side) {
            std::mt19937 rng(seed);
            cTSBinInfo *const bin = MakeFilled(ctx, side, rng);
            if (seed % 24 < std::size(kTypes)) bin->mTypeMask = kTypes[seed % 24].type;
            else if (seed % 24 == 23) bin->mTypeMask = 0;
            if (rng() % 4 == 0) bin->mIconKey = bin->mStringSetKey;
            PropertySet set;
            nTSCASCore::ResourceKeyVector keys;
            for (uint32_t i = rng() % 4; i > 0; --i) keys.push_back(RandomKey(rng));
            if (rng() % 3 == 0) keys.push_back(bin->mIconKey);
            if (rng() % 3 == 0) keys.push_back(bin->mStringSetKey);
            const bool withList = rng() % 5 != 0;
            CallSlot<void>(bin, 24, static_cast<cIGZPropertySetString *>(&set), withList ? &keys : nullptr);
            for (const cGZPersistResourceKey &key : keys) LogKey(key);
            LogBin(bin, side);
            ::operator delete(bin);
        });
    }
}

// Sets with every property present, absent or of the wrong type; the keys under both their old and their new names.
DIFF_TEST(BinInfo_LoadFromPropertySet, 0xb8e0d0)
{
    Heap heap(ctx);
    svcfx::Globals globals;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        Compare(ctx, "LoadFromPropertySet", seed, [&](int side) {
            std::mt19937 rng(seed);
            const uint32_t fileGroup = rng();
            propfx::KeyServices::Install(globals, rng, fileGroup);
            cTSBinInfo *const bin = MakeFilled(ctx, side, rng);
            PropertySet set;
            const auto put = [&](const char *name, const cIGZAny &value) {
                const uint32_t kind = rng() % 8;
                if (kind == 0) return;
                if (kind == 1) set.Put(name, gz::AnyString("17"));
                else if (kind == 2) set.Put(name, gz::AnySint32(int32_t(rng() % 4)));
                else set.Put(name, value);
            };

            std::string type = seed % 24 < std::size(kTypes) ? kTypes[seed % 24].name : seed % 2 ? "none" : "";
            if (rng() % 6 == 0 && !type.empty()) type[rng() % type.size()] ^= 0x20; // the names are case-sensitive
            if (rng() % 8 == 0) type += "s";
            put("type", gz::AnyString(type.c_str()));

            for (const char *const prefix : {"icon", "stringset"}) {
                if (rng() % 2) continue;
                const std::string name(prefix);
                put((name + "restypeid").c_str(), gz::AnyUint32(rng()));
                put((name + "groupid").c_str(), gz::AnyUint32(propfx::KeyServices::Group(rng, fileGroup)));
                put((name + "id").c_str(), gz::AnyUint32(rng()));
            }
            nTSCASCore::ResourceKeyVector keys;
            for (uint32_t i = rng() % 4; i > 0; --i) keys.push_back(RandomKey(rng));
            put("iconidx", gz::AnyUint32(rng() % 5)); // some past the end of the list
            put("stringsetidx", gz::AnyUint32(rng() % 5));

            char creator[40];
            std::snprintf(creator, sizeof(creator), "%08x-%04x-%04x-%04x-%08x%04x", unsigned(rng()), unsigned(rng() & 0xffff),
                          unsigned(rng() & 0xffff), unsigned(rng() & 0xffff), unsigned(rng()), unsigned(rng() & 0xffff));
            put("creatorid", gz::AnyString(rng() % 6 ? creator : rng() % 2 ? "" : "nobody"));
            if (rng() % 2) put("sortindex", gz::AnyUint32(rng()));
            else put("sortindex", gz::AnySint32(int32_t(rng())));
            put("flags", gz::AnyUint32(rng()));
            put("stringindex", gz::AnyUint32(rng()));

            CallSlot<void>(bin, 25, static_cast<cIGZPropertySetString *>(&set), rng() % 5 ? &keys : nullptr,
                           rng() % 4 ? propfx::KeyServices::Segment() : nullptr);
            LogBin(bin, side);
            ::operator delete(bin);
        });
    }
}
