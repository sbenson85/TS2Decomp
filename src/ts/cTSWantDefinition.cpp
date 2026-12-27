// cTSWantDefinition (lane IL): see the header. Property names and values are the image's strings (the original reads
// them through a table of pointers at 0x1017278), written here as literals.
#include "ts/cTSWantDefinition.h"

#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSString.h"

#include <cstddef>
#include <new>
#include "ifaces/cITSPersistSystem.h"

static_assert(offsetof(cTSWantDefinition, mRefCount) == 0x08, "mRefCount");
static_assert(offsetof(cTSWantDefinition, mKey) == 0x0c, "mKey");
static_assert(offsetof(cTSWantDefinition, mId) == 0x1c, "mId");
static_assert(offsetof(cTSWantDefinition, mIsFear) == 0x21, "mIsFear");
static_assert(offsetof(cTSWantDefinition, mLevel) == 0x24, "mLevel");
static_assert(offsetof(cTSWantDefinition, mInfluence) == 0x2c, "mInfluence");
static_assert(offsetof(cTSWantDefinition, mPrimaryIcon) == 0x30, "mPrimaryIcon");
static_assert(offsetof(cTSWantDefinition, mSecondaryIcon) == 0x40, "mSecondaryIcon");
static_assert(offsetof(cTSWantDefinition, mStrings) == 0x50, "mStrings");
static_assert(offsetof(cTSWantDefinition, mCheckTree) == 0xf0, "mCheckTree");
static_assert(offsetof(cTSWantDefinition, mFeedbackTree) == 0x110, "mFeedbackTree");
static_assert(offsetof(cTSWantDefinition, mSimArrayTree) == 0x130, "mSimArrayTree");
static_assert(offsetof(cTSWantDefinition, mGameVersionFlags) == 0x150, "mGameVersionFlags");
static_assert(offsetof(cTSWantDefinition, mIntegerMultiplier) == 0x15c, "mIntegerMultiplier");
static_assert(offsetof(cTSWantDefinition, mNodeText) == 0x160, "mNodeText");
static_assert(offsetof(cTSWantDefinition, mCategory) == 0x180, "mCategory");

namespace {

// Property names.
constexpr char kId[] = "id";
constexpr char kScore[] = "score";
constexpr char kInfluence[] = "influence";
constexpr char kIsFear[] = "isFear";
constexpr char kLevel[] = "level";
constexpr char kName[] = "name";
constexpr char kNodeText[] = "nodeText";
constexpr char kCategory[] = "category";
constexpr char kFolder[] = "folder";
constexpr char kPrimaryIcon[] = "primaryIcon";
constexpr char kSecondaryIcon[] = "secondaryIcon";
constexpr char kStringSet[] = "stringSet";
constexpr char kCheckTree[] = "checkTree";
constexpr char kFeedbackTree[] = "feedbackTree";
constexpr char kSimArrayTree[] = "simArrayTree";
constexpr char kEventRequiresSim[] = "eventRequiresSim";
constexpr char kEventRequiresObject[] = "eventRequiresObject";
constexpr char kObjectType[] = "objectType";
constexpr char kIntegerOperator[] = "integerOperator";
constexpr char kIntegerMultiplier[] = "integerMultiplier";
constexpr char kGameVersionFlags[] = "gameVersionFlags";
// Level values.
constexpr char kMemorable[] = "Memorable";
constexpr char kPower[] = "Power";

constexpr char kDefaultFeedbackTree[] = "CT - Handle Feedback";
constexpr char kUnnamedFormat[] = "<unnamed want 0x%08x>";
constexpr char kMissingStringFormat[] = "#### missing string for <%s>";
constexpr char kWantsGroupName[] = "Wants"; // the persist system's group name of the want string tables

constexpr uint32_t kIconType = 0x856ddbac; // the icon keys' type and group
constexpr uint32_t kIconGroup = 0x499db772;

// The value names of objectType and integerOperator, in the order tested.
struct Mapping {
    const char *name;
    uint32_t value;
};
constexpr Mapping kObjectTypes[] = {
    {"Sim", 1}, {"Category", 3}, {"Guid", 2}, {"Career", 5}, {"Skill", 4}, {"Badge", 6},
};
constexpr Mapping kOperators[] = {
    {"Equals", 1}, {"Less_Then", 2}, {"Greater_Then", 3}, {"Less_Then_Or_Equals", 4}, {"Greater_Then_Or_Equals", 5},
};

// The persist system (cached getter 0xb390c0): slot 10 gives a group id by name.
void *PersistSystem() { return CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>(); }

// Case-sensitive, up to the text's terminator.
bool IsEqual(const cIGZString *s, const char *text) { return s->IsEqual(text, 0xffffffffu, true); }

bool Get(cIGZPropertySetString *set, const char *name, void *value)
{
    const GZServiceString key(name);
    return set->GetPropertyValue(&key, value);
}
void Put(cIGZPropertySetString *set, const char *name, void *value)
{
    const GZServiceString key(name);
    set->SetProperty(&key, value);
}

// The first mapping whose name the string equals (case-sensitive), or none.
template <size_t N> bool Match(cIGZString *s, const Mapping (&map)[N], uint32_t &out)
{
    for (const Mapping &m : map)
        if (IsEqual(s, m.name)) {
            out = m.value;
            return true;
        }
    return false;
}

} // namespace

cTSWantDefinition::cTSWantDefinition()
    : mPrimaryIcon{kIconType, kIconGroup, 0, 0}, mSecondaryIcon{kIconType, kIconGroup, 0, 0}
{
    for (cRZString &s : mStrings) s.Construct();
    mCheckTree.Construct();
    mFeedbackTree.Construct();
    mSimArrayTree.Construct();
    mNodeText.Construct();
    mCategory.Construct();
}

cTSWantDefinition::~cTSWantDefinition()
{
    mCategory.Destruct();
    mNodeText.Destruct();
    mSimArrayTree.Destruct();
    mFeedbackTree.Destruct();
    mCheckTree.Destruct();
    for (uint32_t i = kStringCount; i-- > 0;) mStrings[i].Destruct();
}

bool cTSWantDefinition::QueryInterface(uint32_t iid, void **out)
{
    if (iid == 1 || iid == kIid) {
        *out = static_cast<cITSWantDefinition *>(this);
    } else if (iid == kPersistResourceIid) {
        *out = static_cast<cIGZPersistResource *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSWantDefinition::AddRef() { return uint32_t(++mRefCount); }

uint32_t cTSWantDefinition::Release()
{
    if (mRefCount > 1) return uint32_t(--mRefCount);
    delete this;
    return 0;
}

uint32_t cTSWantDefinition::GetId() { return mId; }

cRZString *cTSWantDefinition::GetName()
{
    if (mNodeText.mString.empty()) mNodeText.Sprintf(kUnnamedFormat, mId);
    return &mNodeText;
}

cRZString *cTSWantDefinition::GetCategory() { return &mCategory; }
int32_t cTSWantDefinition::GetScore() { return mScore; }
int32_t cTSWantDefinition::GetInfluence() { return mInfluence; }
uint8_t cTSWantDefinition::IsFear() { return mIsFear; }
uint32_t cTSWantDefinition::GetLevel() { return mLevel; }
cGZPersistResourceKey *cTSWantDefinition::GetPrimaryIcon() { return &mPrimaryIcon; }
cGZPersistResourceKey *cTSWantDefinition::GetSecondaryIcon() { return &mSecondaryIcon; }

void cTSWantDefinition::GetString(uint32_t index, cIGZString *out)
{
    cRZString &s = mStrings[index];
    if (!s.mString.empty()) {
        out->Copy(*s.AsInterface());
        return;
    }
    // "<" + the name + ">"
    cRZString text;
    text.mString.assign(1, '<');
    const cRZString *const name = GetName();
    text.mString.append(name->mString.data(), name->mString.size());
    text.mString.append(1, '>');
    out->Copy(*text.AsInterface());
}

cRZString *cTSWantDefinition::GetCheckTree() { return &mCheckTree; }
cRZString *cTSWantDefinition::GetFeedbackTree() { return &mFeedbackTree; }
cRZString *cTSWantDefinition::GetSimArrayTree() { return &mSimArrayTree; }
uint32_t cTSWantDefinition::GetObjectType() { return mObjectType; }
uint32_t cTSWantDefinition::GetIntegerOperator() { return mIntegerOperator; }
int32_t cTSWantDefinition::GetIntegerMultiplier() { return mIntegerMultiplier; }
uint32_t cTSWantDefinition::GetGameVersionFlags() { return mGameVersionFlags; }

void cTSWantDefinition::WriteProperties(cIGZPropertySetString *set)
{
    {
        gz::AnyUint32 value(mId);
        Put(set, kId, &value);
    }
    {
        gz::AnySint32 value(mScore);
        Put(set, kScore, &value);
    }
    {
        gz::AnySint32 value(mInfluence);
        Put(set, kInfluence, &value);
    }
    {
        gz::AnyUint32 value(mIsFear);
        Put(set, kIsFear, &value);
    }
    // nodeText: a new string with the node text's characters (its slots 7 and 6), held by an AnyString.
    const uint32_t length = mNodeText.AsInterface()->Strlen();
    const char *const characters = mNodeText.AsInterface()->Data();
    auto *const copy = static_cast<cRZString *>(::operator new(sizeof(cRZString)));
    copy->Construct();
    copy->mString.assign(characters, length);
    gz::AnyString value;
    copy->AddRef();
    value.mString = copy->AsInterface();
    Put(set, kNodeText, &value);
}

void cTSWantDefinition::ReadProperties(cIGZPropertySetString *set)
{
    // One value local per type, reused from property to property (a failed lookup leaves it as it was).
    gz::AnyString text;
    gz::AnyUint32 number(0);
    gz::AnySint32 signedNumber(0);
    gz::AnyBoolean flag(0);

    if (Get(set, kId, &number)) mId = number.mValue;
    if (Get(set, kScore, &signedNumber)) mScore = signedNumber.mValue;
    if (Get(set, kInfluence, &signedNumber)) mInfluence = signedNumber.mValue;
    mIsFear = Get(set, kIsFear, &flag) ? flag.mValue : uint8_t(uint32_t(mScore) >> 31);
    if (Get(set, kLevel, &text)) {
        if (IsEqual(text.mString, kPower)) mLevel = 2;
        else mLevel = IsEqual(text.mString, kMemorable) ? 1 : 0;
    }
    if (Get(set, kPrimaryIcon, &number)) mPrimaryIcon.instance = number.mValue;
    if (Get(set, kSecondaryIcon, &number)) mSecondaryIcon.instance = number.mValue;
    if (Get(set, kCheckTree, &text)) *mCheckTree.AsInterface() = *text.mString;
    if (Get(set, kFeedbackTree, &text)) *mFeedbackTree.AsInterface() = *text.mString;
    else mFeedbackTree.mString.assign(kDefaultFeedbackTree);
    if (Get(set, kSimArrayTree, &text)) *mSimArrayTree.AsInterface() = *text.mString;
    if (Get(set, kEventRequiresSim, &flag) && flag.mValue) mObjectType = 1;
    if (Get(set, kEventRequiresObject, &flag) && flag.mValue) mObjectType = 2;
    if (Get(set, kGameVersionFlags, &number)) mGameVersionFlags = number.mValue;
    if (Get(set, kObjectType, &text)) Match(text.mString, kObjectTypes, mObjectType);
    if (Get(set, kIntegerOperator, &text)) Match(text.mString, kOperators, mIntegerOperator);
    if (Get(set, kIntegerMultiplier, &signedNumber)) mIntegerMultiplier = signedNumber.mValue;
    if (Get(set, kNodeText, &text) || Get(set, kName, &text)) *mNodeText.AsInterface() = *text.mString;
    if (Get(set, kCategory, &text) || Get(set, kFolder, &text)) *mCategory.AsInterface() = *text.mString;
    else mCategory.mString.assign(ts2_rva_dd85d4);

    // stringSet: entries 1-4 of that string table (group "Wants") become mStrings[1..4]; a missing entry 1 says so, a
    // missing 2 or 3 repeats entry 1, a missing 4 stays empty.
    if (Get(set, kStringSet, &number) && number.mValue < 0x8000 && number.mValue != 0) {
        const uint16_t table = uint16_t(number.mValue);
        const uint32_t group = As<ifaces::cITSPersistSystem>(PersistSystem())->GetGroupIdForPathChars(kWantsGroupName);
        for (uint16_t entry = 1; entry < kStringCount; ++entry) {
            alignas(4) uint8_t loaderBytes[sizeof(cTSString)];
            auto *const loader = reinterpret_cast<cTSString *>(loaderBytes);
            loader->Construct(table, entry, group, cTSString::kStringTableType);
            alignas(4) uint8_t bytes[sizeof(cRZString)];
            auto *const value = reinterpret_cast<cRZString *>(bytes);
            value->Construct();
            value->mString.assign(loader->mString.mString);
            if (value->mString.empty()) {
                if (entry == 1) value->Sprintf(kMissingStringFormat, GetName()->mString.c_str());
                else if (entry != 4) value->mString.assign(mStrings[1].mString);
            }
            mStrings[entry].mString.assign(value->mString);
            value->Destruct();
            loader->Destruct();
        }
    }
}

cGZPersistResourceKey cTSWantDefinition::GetKey() { return mKey; }

bool cTSWantDefinition::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSWantDefinition::GetType() { return mKey.type; }
uint32_t cTSWantDefinition::GetGroup() { return mKey.group; }
uint32_t cTSWantDefinition::GetInstance() { return mKey.instance; }

bool cTSWantDefinition::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSWantDefinition::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSWantDefinition::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSWantDefinition::GetRefCount() { return uint32_t(mRefCount); }

cTSWantDefinition *__fastcall cTSWantDefinitionAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSWantDefinition;
}
