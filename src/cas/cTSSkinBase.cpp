#include "cas/cTSSkinBase.h"

#include "gz/cGZAny.h"
#include "gz/cIGZString.h"
#include "ifaces/cITSPersistSystem.h"
#include "misc/HexParse.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZString.h"
#include "ts/cTSSimDNA.h" // nTSCASCore::SkinKeyToText

#include <cstring>
#include <new>

namespace nTSCASCore {

namespace {

ifaces::cITSPersistSystem *PersistSystem()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

bool IsZeroKey(const cGZPersistResourceKey &key)
{
    return std::memcmp(&key, GetZeroResourceKey(), sizeof(cGZPersistResourceKey)) == 0;
}

} // namespace

// 0x4f8e50 (__cdecl): shared all-zero 16-byte resource key / GUID (stored at 0x10d9f54).
const cGZPersistResourceKey *__cdecl GetZeroResourceKey()
{
    return &ZeroResourceKeyStorage();
}

// 0xb72230: constructor.
cTSSkinBase::cTSSkinBase()
    : mRefCount(0),
      mVersion(kDefaultVersion),
      mPriority(0),
      mProduct(kDefaultProduct),
      mAge(0),
      mGender(0),
      mSpecies(0),
      mParts(0),
      mPetCoats(0),
      mFlags(0),
      mGenetic(0.0f),
      mName(),
      mSkinType(0),
      mCreator{},
      mFamily{},
      mKey{}
{
}

// 0xb72ad0: destructor (mName's std::string destructor frees any heap buffer).
cTSSkinBase::~cTSSkinBase() = default;

// ---- cIGZUnknown ----

// 0xb7bbe0: QueryInterface (hooked in QueryInterfaces.cpp; also fills our 3 vtables + adjustor thunks).
bool cTSSkinBase::QueryInterface(uint32_t iid, void **out)
{
    // ORIGINAL-BUG: 0xb7bbe0 does not null-check out for matching IIDs.
    if (iid == kUnknownIid || iid == kPersistResourceIid || iid == cITSSkinEntryBase::kInterfaceId) {
        *out = static_cast<cITSSkinEntryBase *>(this);
        AddRef();
        return true;
    }
    if (iid == cITSBinableResource::kInterfaceId) {
        *out = static_cast<cITSBinableResource *>(this);
        AddRef();
        return true;
    }
    if (iid == kSelfDescribingIid) {
        *out = static_cast<cIGZSelfDescribing *>(this);
        AddRef();
        return true;
    }
    return false;
}

// 0x15e520 (shared folded body, implemented here, unhooked): AddRef.
uint32_t cTSSkinBase::AddRef()
{
    return ++mRefCount;
}

// 0xb814e0: Release.
uint32_t cTSSkinBase::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cIGZPersistResource ----

cGZPersistResourceKey cTSSkinBase::GetKey() { return mKey; }

bool cTSSkinBase::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSSkinBase::GetType() { return mKey.type; }
uint32_t cTSSkinBase::GetGroup() { return mKey.group; }
uint32_t cTSSkinBase::GetInstance() { return mKey.instance; }

bool cTSSkinBase::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

// 0xb81960: SetGroup.
bool cTSSkinBase::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSSkinBase::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSSkinBase::GetRefCount() { return mRefCount; }

// ---- cITSSkinEntryBase ----

uint32_t cTSSkinBase::GetSkinType() { return mSkinType; }

// 0xb7afe0: GetName.
const char *cTSSkinBase::GetName() { return mName.c_str(); }

uint32_t cTSSkinBase::GetVersion() { return mVersion; }

// 0x1ebbc0 (+4 adjustor thunk 0xb7b76c): GetProduct.
uint16_t cTSSkinBase::GetProduct() { return mProduct; }

const cGZPersistResourceKey *cTSSkinBase::GetCreator() { return &mCreator; }
const cGZPersistResourceKey *cTSSkinBase::GetFamily() { return &mFamily; }

// 0xb7ac70: IsCustomContent (product 0 means user-created content).
bool cTSSkinBase::IsCustomContent() { return GetProduct() == 0; }

// 0xb748f0: GetAge.
uint32_t cTSSkinBase::GetAge() { return mAge; }

// 0xb7a150: GetGender.
uint32_t cTSSkinBase::GetGender() { return mGender; }

// 0xb821b0: GetSpecies (0 defaults to 1 = human).
uint32_t cTSSkinBase::GetSpecies() { return mSpecies == 0 ? 1u : static_cast<uint32_t>(mSpecies); }

uint32_t cTSSkinBase::GetParts() { return mParts; }
uint32_t cTSSkinBase::GetPetCoats() { return mPetCoats; }
float cTSSkinBase::GetGenetic() { return mGenetic; }
uint32_t cTSSkinBase::GetFlags() { return mFlags; }
int16_t cTSSkinBase::GetPriority() { return mPriority; }

// 0xb81c10: SetProduct (non-zero creator forces product to 0).
void cTSSkinBase::SetProduct(uint16_t product)
{
    if (IsZeroKey(*GetCreator())) {
        mProduct = product;
    } else {
        mProduct = 0;
    }
}

// 0xb78940: WriteToPropertySet.
void cTSSkinBase::WriteToPropertySet(cIGZPropertySetString *props, void *)
{
    // Original 0xb78940 queries the persist system's resource manager and discards the result; preserve the call.
    PersistSystem()->GetResourceManager();

    GZServiceString creatorText;
    SkinKeyToText(GetCreator(), &creatorText);

    GZServiceString familyText;
    SkinKeyToText(GetFamily(), &familyText);

    auto setUint = [props](const char *name, uint32_t value) {
        GZServiceString key(name);
        gz::AnyUint32 any(value);
        props->SetProperty(&key, &any);
    };
    auto setString = [props](const char *name, const char *value) {
        GZServiceString key(name);
        gz::AnyString any(value);
        props->SetProperty(&key, &any);
    };

    if (GetSkinType() == 0) {
        setString("type", "none");
    }

    SetVersion(kDefaultVersion);
    setUint("version", GetVersion());
    setUint("product", GetProduct());
    setUint("age", GetAge());
    setUint("gender", GetGender());
    setUint("species", GetSpecies());
    setUint("parts", GetParts());
    setUint("outfit", GetParts());

    if (GetPetCoats() == 0) {
        GZServiceString key("petcoats");
        props->RemoveProperty(&key);
    } else {
        setUint("petcoats", GetPetCoats());
    }

    setUint("flags", GetFlags());
    setString("name", GetName());
    setString("creator", creatorText.c_str());
    setString("family", familyText.c_str());

    {
        GZServiceString key("genetic");
        gz::AnyFloat32 any(GetGenetic());
        props->SetProperty(&key, &any);
    }
    {
        GZServiceString key("priority");
        gz::AnySint32 any(static_cast<int32_t>(GetPriority()));
        props->SetProperty(&key, &any);
    }
}

// 0xb7fec0: ReadFromPropertySet.
void cTSSkinBase::ReadFromPropertySet(cIGZPropertySetString *props, void *, cIGZPersistDBSegment *)
{
    gz::AnyUint32 anyUint(0);
    gz::AnyString anyString;
    gz::AnyFloat32 anyFloat(0.0f);

    auto getProp = [props](const char *name, cIGZAny *out) -> bool {
        GZServiceString key(name);
        return props->GetPropertyValue(&key, out);
    };

    if (getProp("version", &anyUint)) {
        SetVersion(static_cast<uint16_t>(anyUint.mValue));
    } else {
        SetVersion(1);
    }

    if (getProp("product", &anyUint)) {
        SetProduct(static_cast<uint16_t>(anyUint.mValue));
    }

    if (getProp("age", &anyUint)) {
        uint8_t age = static_cast<uint8_t>(anyUint.mValue);
        if (GetVersion() == 1) {
            age &= 0x3f;
            if ((age & 0x0c) == 0x0c) {
                age |= 0x40;
            }
        } else {
            age &= 0x7f;
        }
        SetAge(age);
    }

    if (getProp("gender", &anyUint)) {
        SetGender(anyUint.mValue);
    }

    if (getProp("species", &anyUint)) {
        SetSpecies(anyUint.mValue);
    }

    if (getProp("parts", &anyUint) || getProp("outfit", &anyUint)) {
        SetParts(anyUint.mValue);
    }

    if (getProp("petcoats", &anyUint)) {
        SetPetCoats(anyUint.mValue);
    }

    if (getProp("flags", &anyUint)) {
        SetFlags(anyUint.mValue);
    }

    if (getProp("genetic", &anyFloat)) {
        SetGenetic(anyFloat.mValue);
    }

    gz::AnySint32 anySint(0);
    if (getProp("priority", &anySint)) {
        SetPriority(static_cast<int16_t>(anySint.mValue));
    }

    if (getProp("name", &anyString)) {
        SetName(anyString.mString->ToChar());
    }

    if (getProp("creator", &anyString)) {
        cGZPersistResourceKey creator{};
        hexparse::ParseGuidText(&creator, anyString.mString->ToChar());
        SetCreator(creator);
    }

    if (getProp("family", &anyString)) {
        cGZPersistResourceKey family{};
        hexparse::ParseGuidText(&family, anyString.mString->ToChar());
        SetFamily(family);
    }
}

// 0xb76460: CopyFrom.
void cTSSkinBase::CopyFrom(cITSSkinEntryBase *source)
{
    SetAge(source->GetAge());
    SetGender(source->GetGender());
    SetSpecies(source->GetSpecies());
    SetParts(source->GetParts());
    SetPetCoats(source->GetPetCoats());
    SetFlags(source->GetFlags());
    SetGenetic(source->GetGenetic());
    SetName(source->GetName());
    SetSkinType(source->GetSkinType());
    SetCreator(*source->GetCreator());
    SetFamily(*source->GetFamily());
    SetKey(source->GetKey());
    SetVersion(static_cast<uint16_t>(source->GetVersion()));
    SetProduct(source->GetProduct());
    SetPriority(source->GetPriority());
}

// ---- cIGZSelfDescribing ----

// 0xb7a700: Describe.
bool cTSSkinBase::Describe(void *target)
{
    cRZString name;
    name.FromChar(GetName());
    static_cast<cIGZString *>(target)->Append(name);
    return true;
}

bool cTSSkinBase::DescribeMore(void *) { return false; }

// ---- Non-virtual setters ----

// 0xb656f0: SetFamily.
void cTSSkinBase::SetFamily(const cGZPersistResourceKey &family) { mFamily = family; }

// 0xb81770: SetAge.
void cTSSkinBase::SetAge(uint32_t age) { mAge = static_cast<uint8_t>(age) & 0x7f; }

// 0xb817d0: SetCreator (non-zero creator clears mProduct).
void cTSSkinBase::SetCreator(const cGZPersistResourceKey &creator)
{
    mCreator = creator;
    if (!IsZeroKey(creator)) {
        mProduct = 0;
    }
}

// 0xb81940: SetGender.
void cTSSkinBase::SetGender(uint32_t gender) { mGender = static_cast<uint8_t>(gender); }

// 0xb81950: SetGenetic.
void cTSSkinBase::SetGenetic(float genetic) { mGenetic = genetic; }

// 0xb81ab0: SetName.
void cTSSkinBase::SetName(const char *name)
{
    if (name == nullptr) {
        mName.clear();
        return;
    }
    mName.assign(name);
}

// 0xb81c00: SetPriority.
void cTSSkinBase::SetPriority(int16_t priority) { mPriority = priority; }

// ---- Adapters (RVA hooks) ----

cTSSkinBase *__fastcall cTSSkinBaseAdapters::Construct(cTSSkinBase *memory, void *)
{
    return ::new (memory) cTSSkinBase;
}

void __fastcall cTSSkinBaseAdapters::Destruct(cTSSkinBase *self, void *)
{
    self->cTSSkinBase::~cTSSkinBase();
}

uint32_t __fastcall cTSSkinBaseAdapters::Release(cTSSkinBase *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSSkinBase::Release();
}

bool __fastcall cTSSkinBaseAdapters::SetGroup(cTSSkinBase *self, void *, uint32_t group)
{
    [[msvc::forceinline_calls]] return self->cTSSkinBase::SetGroup(group);
}

const char *__fastcall cTSSkinBaseAdapters::GetName(cTSSkinBase *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSSkinBase::GetName();
}

bool __fastcall cTSSkinBaseAdapters::IsCustomContent(cTSSkinBase *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSSkinBase::IsCustomContent();
}

uint32_t __fastcall cTSSkinBaseAdapters::GetAge(cTSSkinBase *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSSkinBase::GetAge();
}

uint32_t __fastcall cTSSkinBaseAdapters::GetGender(cTSSkinBase *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSSkinBase::GetGender();
}

uint32_t __fastcall cTSSkinBaseAdapters::GetSpecies(cTSSkinBase *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSSkinBase::GetSpecies();
}

void __fastcall cTSSkinBaseAdapters::SetProduct(cTSSkinBase *self, void *, uint16_t product)
{
    [[msvc::forceinline_calls]] self->cTSSkinBase::SetProduct(product);
}

void __fastcall cTSSkinBaseAdapters::WriteToPropertySet(cTSSkinBase *self, void *, cIGZPropertySetString *props,
                                                        void *context)
{
    [[msvc::forceinline_calls]] self->cTSSkinBase::WriteToPropertySet(props, context);
}

void __fastcall cTSSkinBaseAdapters::ReadFromPropertySet(cTSSkinBase *self, void *, cIGZPropertySetString *props,
                                                         void *context, cIGZPersistDBSegment *segment)
{
    [[msvc::forceinline_calls]] self->cTSSkinBase::ReadFromPropertySet(props, context, segment);
}

void __fastcall cTSSkinBaseAdapters::CopyFrom(cTSSkinBase *self, void *, cITSSkinEntryBase *source)
{
    [[msvc::forceinline_calls]] self->cTSSkinBase::CopyFrom(source);
}

uint16_t __fastcall cTSSkinBaseAdapters::BinableGetProduct(cITSBinableResource *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSSkinBase *>(face)->cTSSkinBase::GetProduct();
}

bool __fastcall cTSSkinBaseAdapters::Describe(cIGZSelfDescribing *face, void *, void *target)
{
    [[msvc::forceinline_calls]] return static_cast<cTSSkinBase *>(face)->cTSSkinBase::Describe(target);
}

void __fastcall cTSSkinBaseAdapters::SetFamily(void *self, void *, const void *src)
{
    std::memcpy(static_cast<uint8_t *>(self) + offsetof(cTSSkinBase, mFamily), src, sizeof(cGZPersistResourceKey));
}

} // namespace nTSCASCore
