// nTSCASCore::cTSSimFragment (/O2): an object's place in a catalogue bin and its property-set form. See
// cas/cTSSimFragment.h.
#include "cas/cTSSimFragment.h"

#include "cas/cTSSkinBase.h" // cITSBinableResource
#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/HexParse.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimDNA.h" // SkinKeyToText
#include "world/PropertySetKeyIO.h"

#include <cstring>

namespace nTSCASCore {
namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;

cITSPersistSystem *PersistSystem() // 0xb8bcb0
{
    return CachedService<cITSPersistSystem, ts2_rva_10fc684, 0x056b906e, 0x9af5e924>();
}

bool HasProperty(cIGZPropertySetString *set, const char *name)
{
    const GZServiceString key(name);
    return set->HasProperty(&key);
}

void WriteUint(cIGZPropertySetString *set, const char *name, uint32_t value)
{
    gz::AnyUint32 any(value);
    WriteProperty(set, name, any);
}

// The key a stored index names in the record's key list; null when there is no such property or key.
const cGZPersistResourceKey *ReadIndexedKey(cIGZPropertySetString *set, const char *name, const ResourceKeyVector &keyList)
{
    gz::AnyUint32 index(0);
    if (!ReadProperty(set, name, index) || index.mValue >= keyList.size()) return nullptr;
    return &keyList[index.mValue];
}

} // namespace

// 0xb86ea0
cTSSimFragment::cTSSimFragment() {}

// 0xb871d0
cTSSimFragment::~cTSSimFragment() {}

// 0xb8b2f0
cTSSimFragment *__cdecl cTSSimFragment::Create() { return new cTSSimFragment; }

// ---- cIGZUnknown ----

// 0xb8dd80
bool cTSSimFragment::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != kPersistResourceIid && riid != kInterfaceId) return false;
    *out = static_cast<cITSSimFragment *>(this);
    AddRef();
    return true;
}

uint32_t cTSSimFragment::AddRef() { return ++mRefCount; }

// 0xb8fd90
uint32_t cTSSimFragment::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cIGZPersistResource ----

cGZPersistResourceKey cTSSimFragment::GetKey() { return mKey; }

bool cTSSimFragment::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSSimFragment::GetType() { return mKey.type; }
uint32_t cTSSimFragment::GetGroup() { return mKey.group; }
uint32_t cTSSimFragment::GetInstance() { return mKey.instance; }

bool cTSSimFragment::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSSimFragment::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSSimFragment::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSSimFragment::GetRefCount() { return mRefCount; }

// ---- cITSSimFragment ----

void cTSSimFragment::SetIconKey(const cGZPersistResourceKey &key) { mIconKey = key; }
const cGZPersistResourceKey &cTSSimFragment::GetIconKey() { return mIconKey; }

void cTSSimFragment::SetStringSetKey(const cGZPersistResourceKey &key) { mStringSetKey = key; }
const cGZPersistResourceKey &cTSSimFragment::GetStringSetKey() { return mStringSetKey; }

void cTSSimFragment::SetStringIndex(uint16_t index) { mStringIndex = index; } // 0xb90910
uint16_t cTSSimFragment::GetStringIndex() { return mStringIndex; }            // 0xb90a40

void cTSSimFragment::SetBinKey(const cGZPersistResourceKey &key) { mBinKey = key; } // 0xb90780
const cGZPersistResourceKey &cTSSimFragment::GetBinKey() { return mBinKey; }

// 0xb907f0
void cTSSimFragment::SetObjectKey(const cGZPersistResourceKey &key)
{
    if (std::memcmp(&mObjectKey, &key, sizeof(key)) == 0) return;
    mObjectKey = key;
    mProductUnknown = true;
}
const cGZPersistResourceKey &cTSSimFragment::GetObjectKey() { return mObjectKey; }

void cTSSimFragment::SetCreator(const cGZPersistResourceKey &creator) { mCreator = creator; } // 0xb907a0
const cGZPersistResourceKey &cTSSimFragment::GetCreator() { return mCreator; }

void cTSSimFragment::SetSortIndex(int32_t index) { mSortIndex = index; }
int32_t cTSSimFragment::GetSortIndex() { return mSortIndex; }

// 0xb90900
void cTSSimFragment::SetProduct(uint16_t product)
{
    mProduct = product;
    mProductUnknown = false;
}

// 0xb8dce0
uint16_t cTSSimFragment::GetProduct()
{
    if (mProductUnknown) LookUpProduct();
    return mProduct;
}

// 0xb90d60
void cTSSimFragment::LookUpProduct()
{
    uint16_t product = kNoProduct;
    auto *const resources = static_cast<cIGZPersistResourceManager *>(PersistSystem()->GetResourceManager());
    cRZAutoRefCount<cITSBinableResource> object;
    if (static_cast<uint8_t>(resources->GetResource(GetObjectKey(), cITSBinableResource::kInterfaceId, object.AsPPVoid(), 0, 0)))
        product = object->GetProduct();
    SetProduct(product);
}

// 0xb8a400
void cTSSimFragment::SaveToPropertySet(cIGZPropertySetString *set, ResourceKeyVector *keyList)
{
    const uint32_t iconIndex = FindOrAddResourceKey(&GetIconKey(), keyList);
    const uint32_t stringSetIndex = FindOrAddResourceKey(&GetStringSetKey(), keyList);
    const uint32_t binIndex = FindOrAddResourceKey(&GetBinKey(), keyList);
    const uint32_t objectIndex = FindOrAddResourceKey(&GetObjectKey(), keyList);
    WriteUint(set, "iconidx", iconIndex);
    WriteUint(set, "stringsetidx", stringSetIndex);
    WriteUint(set, "binidx", binIndex);
    WriteUint(set, "objectidx", objectIndex);

    GZServiceString creatorText;
    SkinKeyToText(&GetCreator(), &creatorText);
    gz::AnyString creator(creatorText.c_str());
    WriteProperty(set, "creatorid", creator);

    gz::AnySint32 sortIndex(GetSortIndex());
    WriteProperty(set, "sortindex", sortIndex);
    WriteUint(set, "stringindex", GetStringIndex());
}

// 0xb8ed20
void cTSSimFragment::LoadFromPropertySet(cIGZPropertySetString *set, const ResourceKeyVector *keyList,
                                         cIGZPersistDBSegment *segment)
{
    // Older sets hold the keys themselves, newer ones their places in the record's key list.
    if (HasProperty(set, "iconrestypeid")) {
        cGZPersistResourceKey key{};
        ReadResourceKeyFromPropertySet(&key, "icon", set, segment);
        SetIconKey(key);
    }
    if (HasProperty(set, "stringsetrestypeid")) {
        cGZPersistResourceKey key{};
        ReadResourceKeyFromPropertySet(&key, "stringset", set, segment);
        SetStringSetKey(key);
    }
    if (HasProperty(set, "binrestypeid")) {
        cGZPersistResourceKey key{};
        ReadResourceKeyFromPropertySet(&key, "bin", set, segment);
        SetBinKey(key);
    }
    if (HasProperty(set, "objectrestypeid")) {
        cGZPersistResourceKey key{};
        ReadResourceKeyFromPropertySet(&key, "object", set, segment);
        SetObjectKey(key);
    }
    if (keyList) {
        if (const cGZPersistResourceKey *key = ReadIndexedKey(set, "iconidx", *keyList)) SetIconKey(*key);
        if (const cGZPersistResourceKey *key = ReadIndexedKey(set, "stringsetidx", *keyList)) SetStringSetKey(*key);
        if (const cGZPersistResourceKey *key = ReadIndexedKey(set, "binidx", *keyList)) SetBinKey(*key);
        if (const cGZPersistResourceKey *key = ReadIndexedKey(set, "objectidx", *keyList)) SetObjectKey(*key);
    }

    gz::AnyString creatorText;
    if (ReadProperty(set, "creatorid", creatorText)) {
        cGZPersistResourceKey creator{};
        hexparse::ParseGuidText(&creator, creatorText.mString->ToChar());
        SetCreator(creator);
    }

    // The sort index is stored signed or, by some tools, unsigned; a value of any other type is ignored.
    const GZServiceString sortIndexName("sortindex");
    if (const auto *sortIndex = static_cast<const cIGZAny *>(set->GetProperty(&sortIndexName))) {
        gz::AnyUint32 asUint(0);
        gz::AnySint32 asSint(0);
        if (asUint.Assign(*sortIndex)) {
            SetSortIndex(static_cast<int32_t>(asUint.mValue));
        } else if (asSint.Assign(*sortIndex)) {
            SetSortIndex(asSint.mValue);
        }
    }

    gz::AnyUint32 stringIndex(0);
    if (ReadProperty(set, "stringindex", stringIndex)) SetStringIndex(static_cast<uint16_t>(stringIndex.mValue));
}

} // namespace nTSCASCore
