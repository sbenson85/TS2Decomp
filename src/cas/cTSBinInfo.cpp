// nTSCASCore::cTSBinInfo (/O2): a catalogue bin and its property-set form. See cas/cTSBinInfo.h.
#include "cas/cTSBinInfo.h"

#include "cas/cTSSkinBase.h" // GetZeroResourceKey
#include "gz/cGZAny.h"
#include "gz/cIGZPersistDBSegment.h"
#include "misc/HexParse.h"
#include "rz/cRZString.h"
#include "ts/cTSSimDNA.h" // SkinKeyToText
#include "world/PropertySetKeyIO.h"

#include <cstring>

namespace nTSCASCore {
namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;

// The names a bin's type is stored under. A mask that is none of these is stored as "none", which no type reads back.
struct BinTypeName {
    uint32_t type;
    const char *name;
};
constexpr BinTypeName kBinTypeNames[] = {
    {kBinArchetype, "archetype"},
    {kBinClothing, "clothing"},
    {kBinCosmetics, "cosmetics"},
    {kBinGameHead, "gamehead"},
    {kBinGameSim, "gamesim"},
    {kBinGenetics, "genetics"},
    {kBinToolModifier, "toolmodifier"},
    {kBinModifier, "modifier"},
    {kBinToolSim, "toolsim"},
    {kBinCollection, "collection"},
    {kBinCommunityLotCollection, "communitylotcollection"},
    {kBinGameNpcSim, "gamenpcsim"},
    {kBinLotCollection, "lotcollection"},
    {kBinGamePetBreed, "gamepetbreed"},
    {kBinGamePetCoat, "gamepetcoat"},
    {kBinGameBodyOptions, "gamebodyoptions"},
    {kBinBreedCollection, "breedcollection"},
    {kBinSpecialOutfit, "specialoutfit"},
    {kBinHiddenPetBreed, "hiddenpetbreed"},
};

const char *NameOfBinType(uint32_t type)
{
    for (const BinTypeName &entry : kBinTypeNames) {
        if (entry.type == type) return entry.name;
    }
    return "none";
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

void WriteText(cIGZPropertySetString *set, const char *name, const char *text)
{
    gz::AnyString any(text);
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

// 0xb86e30
cTSBinInfo::cTSBinInfo() {}

// 0xb871c0
cTSBinInfo::~cTSBinInfo() {}

// 0xb8b2d0
cTSBinInfo *__cdecl cTSBinInfo::Create() { return new cTSBinInfo; }

// ---- cIGZUnknown ----

// 0xb8dd50
bool cTSBinInfo::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != kPersistResourceIid && riid != kInterfaceId) return false;
    *out = static_cast<cITSBinInfo *>(this);
    AddRef();
    return true;
}

uint32_t cTSBinInfo::AddRef() { return ++mRefCount; }

// 0xb8fd60
uint32_t cTSBinInfo::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cIGZPersistResource ----

cGZPersistResourceKey cTSBinInfo::GetKey() { return mKey; }

bool cTSBinInfo::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSBinInfo::GetType() { return mKey.type; }
uint32_t cTSBinInfo::GetGroup() { return mKey.group; }
uint32_t cTSBinInfo::GetInstance() { return mKey.instance; }

bool cTSBinInfo::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSBinInfo::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSBinInfo::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSBinInfo::GetRefCount() { return mRefCount; }

// ---- cITSBinInfo ----

uint32_t cTSBinInfo::GetTypeMask() { return mTypeMask; }
void cTSBinInfo::SetTypeMask(uint32_t mask) { mTypeMask = mask; }

const cGZPersistResourceKey &cTSBinInfo::GetIconKey() { return mIconKey; }
void cTSBinInfo::SetIconKey(const cGZPersistResourceKey &key) { mIconKey = key; } // 0xb907e0

const cGZPersistResourceKey &cTSBinInfo::GetStringSetKey() { return mStringSetKey; }
void cTSBinInfo::SetStringSetKey(const cGZPersistResourceKey &key) { mStringSetKey = key; } // 0xb90920

const cGZPersistResourceKey &cTSBinInfo::GetCreator() { return mCreator; }
void cTSBinInfo::SetCreator(const cGZPersistResourceKey &creator) { mCreator = creator; } // 0xb90790

uint16_t cTSBinInfo::GetProduct() { return mProduct; }

// 0xb90830: a bin somebody made belongs to no product of the game's.
void cTSBinInfo::SetProduct(uint16_t product)
{
    const bool isGameContent = std::memcmp(&GetCreator(), GetZeroResourceKey(), sizeof(cGZPersistResourceKey)) == 0;
    mProduct = isGameContent ? product : 0;
}

int32_t cTSBinInfo::GetSortIndex() { return mSortIndex; }
void cTSBinInfo::SetSortIndex(int32_t index) { mSortIndex = index; }

// 0xb89b60
void cTSBinInfo::SaveToPropertySet(cIGZPropertySetString *set, ResourceKeyVector *keyList)
{
    WriteText(set, "type", NameOfBinType(GetTypeMask()));

    const uint32_t iconIndex = FindOrAddResourceKey(&GetIconKey(), keyList);
    const uint32_t stringSetIndex = FindOrAddResourceKey(&GetStringSetKey(), keyList);
    WriteUint(set, "iconidx", iconIndex);
    WriteUint(set, "stringsetidx", stringSetIndex);

    GZServiceString creatorText;
    SkinKeyToText(&GetCreator(), &creatorText);
    WriteText(set, "creatorid", creatorText.c_str());

    gz::AnySint32 sortIndex(GetSortIndex());
    WriteProperty(set, "sortindex", sortIndex);
    WriteUint(set, "flags", GetFlags());
    WriteUint(set, "stringindex", GetStringIndex());
}

// 0xb8e0d0
void cTSBinInfo::LoadFromPropertySet(cIGZPropertySetString *set, const ResourceKeyVector *keyList,
                                     cIGZPersistDBSegment *segment)
{
    gz::AnyString text;
    gz::AnyUint32 number(0);

    SetTypeMask(0);
    if (ReadProperty(set, "type", text)) {
        for (const BinTypeName &entry : kBinTypeNames) {
            if (text.mString->IsEqual(cRZString(entry.name), true)) {
                SetTypeMask(entry.type);
                break;
            }
        }
    }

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
    if (keyList) {
        if (const cGZPersistResourceKey *key = ReadIndexedKey(set, "iconidx", *keyList)) SetIconKey(*key);
        if (const cGZPersistResourceKey *key = ReadIndexedKey(set, "stringsetidx", *keyList)) SetStringSetKey(*key);
    }

    if (ReadProperty(set, "creatorid", text)) {
        cGZPersistResourceKey creator{};
        hexparse::ParseGuidText(&creator, text.mString->ToChar());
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

    if (ReadProperty(set, "flags", number)) SetFlags(number.mValue);
    if (ReadProperty(set, "stringindex", number)) SetStringIndex(static_cast<uint16_t>(number.mValue));
}

void cTSBinInfo::SetFlags(uint32_t flags) { mFlags = flags; }
uint32_t cTSBinInfo::GetFlags() { return mFlags; }
void cTSBinInfo::SetStringIndex(uint16_t index) { mStringIndex = index; }
uint16_t cTSBinInfo::GetStringIndex() { return mStringIndex; }

} // namespace nTSCASCore
