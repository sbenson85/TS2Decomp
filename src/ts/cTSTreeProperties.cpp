#include "ts/cTSTreeProperties.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "rz/cRZVariant.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSObjectFileRef.h"
#include "ifaces/FamilyStringReader.h"
#include "ifaces/TreePropertiesOwner.h"
#include "ifaces/TreePropertyNameTable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSTreeProperties_vftable=??_7cTSTreeProperties@@6BcITSTreeProperties@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSTreeProperties_persist_vftable=??_7cTSTreeProperties@@6BcIGZPersistResource@@@")

namespace {
constexpr uint32_t kClassId = 0x54505250; // TPRP
constexpr uint32_t kTreePropertiesInterface = 0x1b36c800;
constexpr uint32_t kSerializableInterface = 0x1b36c827;
constexpr uint32_t kPersistResourceInterface = 0x456b8f1d;
constexpr uint32_t kNameTableClass = 0xdb4cb0f9;
constexpr uint32_t kNameTableInterface = 0xfb4cb0de;
constexpr uint32_t kLegacyStringReaderInterface = 0x3b2271c0;
constexpr uint32_t kCurrentVersion = 0x55;
constexpr uint32_t kModernStringVersion = 0x3f;
constexpr int32_t kParameterScope = 0;
constexpr int32_t kLocalScope = 1;
constexpr int32_t kMissingResource = -98;
constexpr char kUnknownScope[] = "???"; // 0xdb3ec4 (.rdata)
constexpr char kIndexFormat[] = "%d";   // 0xd9b648 (.rdata)

inline ifaces::cITSPersistSystem *PersistSystem()
{
    return As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

// Table slot 10 sets a one-based name, with language index zero.
void SetTableName(void *table, cRZString *text, int32_t index)
{
    As<ifaces::TreePropertyNameTable>(table)->SetName(text, index, 0);
}

struct TemporaryString {
    cRZString value;
    TemporaryString() : value() {}
    explicit TemporaryString(cIGZString *source) : value()
    {
        const uint32_t length = source->Strlen();
        const char *data = source->Data();
        value.mString.assign(data, length);
    }
};

struct Reference {
    void *value = nullptr;
    ~Reference() noexcept { if (value) As<cIGZUnknown>(value)->Release(); }
};
} // namespace

cTSTreeProperties *__cdecl cTSTreeProperties::Create() { return new cTSTreeProperties(nullptr, 0); }

cTSTreeProperties::cTSTreeProperties(void *owner, uint16_t tree)
    : mRefCount(0), mKey{}, mOwner(nullptr), mUnidentified23(0), mLocalNames(nullptr), mParameterNames(nullptr),
      mDescription(), mParameterFlags()
{
    // mUnidentified23 is zero-initialized to avoid indeterminate-read UB (original 0x41bcd0 leaves it untouched;
    // Construct test narrows byte +0x23). mTreeId/mModified/mUnidentified24/mUnidentified5C are written by Initialize
    // (left untouched if Initialize throws so ConstructExceptions matches the original's partial bytes).
    try {
        Initialize(owner, tree);
    } catch (...) {
        if (mParameterNames) As<cIGZUnknown>(mParameterNames)->Release();
        if (mLocalNames) As<cIGZUnknown>(mLocalNames)->Release();
        if (mOwner) As<cIGZUnknown>(mOwner)->Release();
        throw;
    }
}

void cTSTreeProperties::CopyFrom(void *other)
{
    Reference queried;
    bool copied = false;
    if (As<cIGZUnknown>(other)->QueryInterface(kTreePropertiesInterface, &queried.value)) {
        auto *source = static_cast<cTSTreeProperties *>(static_cast<cITSTreeProperties *>(queried.value));
        auto *localTable = As<ifaces::TreePropertyNameTable>(mLocalNames);
        auto *paramTable = As<ifaces::TreePropertyNameTable>(mParameterNames);
        localTable->CopyFrom(source->mLocalNames);
        paramTable->CopyFrom(source->mParameterNames);
        As<cIGZPersistResource>(localTable->GetResource())->SetGroup(0xffffffffu);
        As<cIGZPersistResource>(paramTable->GetResource())->SetGroup(0xffffffffu);
        if (&mDescription.mString != &source->mDescription.mString)
            mDescription.mString.assign(source->mDescription.mString.c_str(), source->mDescription.mString.size());
        if (&mParameterFlags != &source->mParameterFlags)
            mParameterFlags.assign(source->mParameterFlags.begin(), source->mParameterFlags.end());
        mUnidentified23 = source->mUnidentified23;
        mUnidentified24 = source->mUnidentified24;
        mUnidentified5C = source->mUnidentified5C;
        copied = true;
    }
    mModified = copied;
}

bool cTSTreeProperties::Equals(void *other)
{
    Reference queried;
    if (!As<cIGZUnknown>(other)->QueryInterface(kTreePropertiesInterface, &queried.value)) return false;
    auto *source = static_cast<cTSTreeProperties *>(static_cast<cITSTreeProperties *>(queried.value));
    if (mUnidentified23 != source->mUnidentified23 || mUnidentified24 != source->mUnidentified24 ||
        mDescription.mString != source->mDescription.mString || mParameterFlags != source->mParameterFlags)
        return false;
    auto *localTable = As<ifaces::TreePropertyNameTable>(mLocalNames);
    auto *sourceLocalTable = As<ifaces::TreePropertyNameTable>(source->mLocalNames);
    const int32_t localCount = localTable->Count(0);
    if (localCount != sourceLocalTable->Count(0)) return false;
    auto *paramTable = As<ifaces::TreePropertyNameTable>(mParameterNames);
    auto *sourceParamTable = As<ifaces::TreePropertyNameTable>(source->mParameterNames);
    const int32_t parameterCount = sourceParamTable->Count(0);
    if (paramTable->Count(0) != parameterCount) return false;
    TemporaryString left, right;
    for (int32_t i = 1; i <= localTable->Count(0); ++i) {
        localTable->GetName(&left.value, i, 0);
        sourceLocalTable->GetName(&right.value, i, 0);
        if (left.value.mString != right.value.mString) return false;
    }
    for (int32_t i = 1; i <= paramTable->Count(0); ++i) {
        paramTable->GetName(&left.value, i, 0);
        sourceParamTable->GetName(&right.value, i, 0);
        if (left.value.mString != right.value.mString) return false;
    }
    return true;
}

void cTSTreeProperties::LoadFromService()
{
    if (!GetTree()) return;
    auto *service = PersistSystem();
    const uint16_t tree = GetTreeId();
    void *resource = GetTree();
    const int32_t result = static_cast<int32_t>(service->ReadResourceFromSegment(this, resource, uint32_t(tree), 0));
    mModified = mUnidentified23 = 0;
    if (result == kMissingResource) InitializeParameters();
}

void cTSTreeProperties::SaveToService()
{
    if (!GetTree()) return;
    auto *service = PersistSystem();
    // The tree id is passed unsigned to storage, signed in the resource key.
    const uint16_t tree = GetTreeId();
    auto *resource = static_cast<cITSObjectFileRef *>(GetTree());
    if (service->WriteResourceToFileRef(As<ifaces::cIGZSerializable>(static_cast<cIGZSerializable *>(this)), resource, uint32_t(tree)) == 0) {
        resource = static_cast<cITSObjectFileRef *>(GetTree());
        const int32_t signedTree = int16_t(GetTreeId());
        const uint32_t group = resource->GetGroup();
        const uint32_t type = GetGZCLSID();
        const cGZPersistResourceKey key = {type, group, uint32_t(signedTree), 0};
        As<ifaces::cIGZPersistResourceManager>(service->GetResourceManager())->ForgetResource(&key);
    }
    mModified = 0;
}

uint8_t cTSTreeProperties::Initialize(void *owner, uint16_t tree)
{
    if (owner != mOwner) {
        void *old = mOwner;
        if (owner) As<cIGZUnknown>(owner)->AddRef();
        mOwner = owner;
        if (old) As<cIGZUnknown>(old)->Release();
    }
    mTreeId = tree;
    mModified = 0;
    mUnidentified5C = 5;
    mUnidentified24 = 0;
    cIGZCOM *framework = GZCOM();
    if (mLocalNames) { void *old = mLocalNames; mLocalNames = nullptr; As<cIGZUnknown>(old)->Release(); }
    framework->GetClassObject(kNameTableClass, kNameTableInterface, &mLocalNames);
    framework = GZCOM();
    if (mParameterNames) { void *old = mParameterNames; mParameterNames = nullptr; As<cIGZUnknown>(old)->Release(); }
    framework->GetClassObject(kNameTableClass, kNameTableInterface, &mParameterNames);
    // ORIGINAL-BUG: factory failures leave null tables which are immediately dereferenced.
    As<cIGZPersistResource>(As<ifaces::TreePropertyNameTable>(mLocalNames)->GetResource())->SetGroup(0xffffffffu);
    As<cIGZPersistResource>(As<ifaces::TreePropertyNameTable>(mParameterNames)->GetResource())->SetGroup(0xffffffffu);
    return 1;
}

cTSTreeProperties::~cTSTreeProperties() noexcept
{
    if (mParameterNames) As<cIGZUnknown>(mParameterNames)->Release();
    if (mLocalNames) As<cIGZUnknown>(mLocalNames)->Release();
    if (mOwner) As<cIGZUnknown>(mOwner)->Release();
}

bool cTSTreeProperties::QueryInterface(uint32_t id, void **out)
{
    if (id == 1 || id == kTreePropertiesInterface || id == kSerializableInterface)
        *out = static_cast<cITSTreeProperties *>(this);
    else if (id == kPersistResourceInterface)
        *out = static_cast<cIGZPersistResource *>(this);
    else
        return false;
    AddRef();
    return true;
}

uint32_t cTSTreeProperties::AddRef() { return ++mRefCount; }

uint32_t cTSTreeProperties::Release()
{
    if (mRefCount < 2) { delete this; return 0; }
    return --mRefCount;
}

uint32_t cTSTreeProperties::GetGZCLSID() { return kClassId; }

bool cTSTreeProperties::Write(ifaces::cIGZOStream *stream)
{
    stream->SetMetadata(new cRZVariant(uint32_t(kCurrentVersion)));
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kCurrentVersion);
    stream->SetUint32(0u);
    auto *paramTable = As<ifaces::TreePropertyNameTable>(mParameterNames);
    auto *localTable = As<ifaces::TreePropertyNameTable>(mLocalNames);
    const int32_t parameters = paramTable->Count(0);
    const int32_t locals = localTable->Count(0);
    stream->SetSint32(parameters);
    stream->SetSint32(locals);
    TemporaryString name;
    for (int32_t i = 1; i <= parameters; ++i) {
        paramTable->GetName(&name.value, i, 0);
        stream->SetGZStr(&name.value);
    }
    for (int32_t i = 1; i <= locals; ++i) {
        localTable->GetName(&name.value, i, 0);
        stream->SetGZStr(&name.value);
    }
    stream->SetUint32(uint32_t(mUnidentified23 != 0));
    for (int32_t i = 0; i < parameters; ++i) stream->SetUint8(mParameterFlags[i]);
    stream->SetUint32(mUnidentified5C);
    stream->SetUint32(mUnidentified24);
    return stream->GetError() == 0;
}

bool cTSTreeProperties::Read(ifaces::cIGZIStream *stream)
{
    uint32_t discarded = 0, version = 0;
    int32_t parameters = 0, locals = 0;
    stream->GetUint32(&discarded);
    stream->GetUint32(&version);
    stream->GetUint32(&discarded);
    stream->SetMetadata(new cRZVariant(uint32_t(version)));
    stream->GetSint32(&parameters);
    stream->GetSint32(&locals);
    TemporaryString name;
    if (version < kModernStringVersion) {
        Reference legacy;
        if (As<cIGZUnknown>(stream)->QueryInterface(kLegacyStringReaderInterface, &legacy.value)) {
            auto *reader = As<ifaces::FamilyStringReader>(legacy.value);
            for (int32_t i = 1; i <= parameters; ++i) {
                reader->ReadStringInto(&name.value);
                SetTableName(mParameterNames, &name.value, i);
            }
            for (int32_t i = 1; i <= locals; ++i) {
                reader->ReadStringInto(&name.value);
                SetTableName(mLocalNames, &name.value, i);
            }
        }
    } else {
        for (int32_t i = 1; i <= parameters; ++i) {
            stream->GetGZStr(&name.value);
            SetTableName(mParameterNames, &name.value, i);
        }
        for (int32_t i = 1; i <= locals; ++i) {
            stream->GetGZStr(&name.value);
            SetTableName(mLocalNames, &name.value, i);
        }
    }
    if (version > 0) {
        // ORIGINAL-BUG: the original leaves flag uninitialized on a failed read (reusing a nonzero stack slot:
        // the stream pointer for legacy versions or the loop counter >= 1 for modern versions), so a failed read
        // always sets mUnidentified23 to 1.
        int32_t flag = 1;
        stream->GetSint32(&flag);
        mUnidentified23 = flag != 0;
    }
    mParameterFlags.clear();
    mParameterFlags.insert(mParameterFlags.begin(), uint32_t(parameters), uint8_t(0));
    if (version > 1)
        for (int32_t i = 0; i < parameters; ++i) stream->GetUint8(&mParameterFlags[i]);
    // Original 0x41c7a0 reads both fields through cIGZIStream slot 8 (GetSint32) while Write uses SetUint32.
    if (version > 2) stream->GetSint32(reinterpret_cast<int32_t *>(&mUnidentified5C));
    if (version > 3) stream->GetSint32(reinterpret_cast<int32_t *>(&mUnidentified24));
    return stream->GetError() == 0;
}

uint8_t cTSTreeProperties::IsModified() { return mModified; }
void *cTSTreeProperties::GetOwner() { return mOwner; }
uint16_t cTSTreeProperties::GetTreeId() { return mTreeId; }

void cTSTreeProperties::InitializeParameters()
{
    for (int32_t i = 0; i < 4; ++i) {
        TemporaryString name;
        name.value.mString = "param " + std::to_string(i);
        SetTableName(mParameterNames, &name.value, i + 1);
    }
    mParameterFlags.insert(mParameterFlags.begin(), 4, uint8_t(1));
    mModified = mUnidentified23 = 1;
}

void *cTSTreeProperties::GetTree()
{
    return As<ifaces::TreePropertiesOwner>(mOwner)->GetTree(uint32_t(mTreeId));
}

void cTSTreeProperties::GetScopeName(int32_t scope, cIGZString *out)
{
    out->FromChar(scope == kParameterScope ? "parameter" : scope == kLocalScope ? "local" : kUnknownScope);
}

int32_t cTSTreeProperties::GetNameCount(int32_t scope)
{
    void *table = GetNameTable(scope);
    return table ? As<ifaces::TreePropertyNameTable>(table)->Count(0) : 0;
}

void cTSTreeProperties::GetName(int32_t scope, int16_t index, cIGZString *out)
{
    // Initialize result from out to preserve the original's Strlen/Data call sequence (observed by GetName test).
    TemporaryString result(out);
    void *table = GetNameTable(scope);
    TemporaryString name;
    if (table) As<ifaces::TreePropertyNameTable>(table)->GetName(&name.value, int32_t(index) + 1, 0);
    if (table && !name.value.mString.empty())
        result.value.mString.assign(name.value.mString.c_str(), name.value.mString.size());
    else
        result.value.mString.clear();
    out->Copy(*result.value.AsInterface());
}

void cTSTreeProperties::SetName(int32_t scope, int16_t index, cIGZString *text)
{
    void *table = GetNameTable(scope);
    TemporaryString name(text);
    if (name.value.mString.empty()) name.value.Sprintf(kIndexFormat, int32_t(index));
    if (table) {
        SetTableName(table, &name.value, int32_t(index) + 1);
        if (scope == kParameterScope && int32_t(index) == int32_t(mParameterFlags.size())) mParameterFlags.push_back(1);
        mModified = 1;
    }
    mUnidentified23 = 0;
}

void cTSTreeProperties::RemoveName(int32_t scope, int16_t index)
{
    if (index < 0 || index >= int16_t(GetNameCount(scope))) return;
    void *table = GetNameTable(scope);
    if (table) {
        auto *nameTable = As<ifaces::TreePropertyNameTable>(table);
        const int32_t count = nameTable->Count(0);
        if (index == count - 1) {
            nameTable->RemoveName(int32_t(index) + 1, 0xffffffffu);
            if (scope == kParameterScope) mParameterFlags.pop_back();
        } else {
            TemporaryString empty;
            SetTableName(table, &empty.value, int32_t(index) + 1);
        }
        mModified = 1;
    }
    mUnidentified23 = 0;
}

bool cTSTreeProperties::GetParameterFlag(int16_t index)
{
    return index < 0 || uint32_t(index) >= mParameterFlags.size() || mParameterFlags[index] != 0;
}

void cTSTreeProperties::SetParameterFlag(int16_t index, uint8_t value)
{
    if (index >= 0 && uint32_t(index) < mParameterFlags.size()) mParameterFlags[index] = value;
}

uint8_t cTSTreeProperties::GetUnidentified23() { return mUnidentified23; }
void cTSTreeProperties::ClearUnidentified23() { mUnidentified23 = 0; }
void cTSTreeProperties::GetDescription(cIGZString *out) { out->Copy(*mDescription.AsInterface()); }

void cTSTreeProperties::SetDescription(const cIGZString *text)
{
    mDescription.AsInterface()->Copy(*text);
    mModified = 1;
}

uint32_t cTSTreeProperties::GetUnidentified24() { return mUnidentified24; }
void cTSTreeProperties::SetUnidentified24(uint32_t value) { mUnidentified24 = value; }
uint32_t cTSTreeProperties::GetUnidentified5C() { return mUnidentified5C; }
void cTSTreeProperties::SetUnidentified5C(uint32_t value) { mUnidentified5C = value; }

void *cTSTreeProperties::GetNameTable(int32_t scope)
{
    return scope == kParameterScope ? mParameterNames : scope == kLocalScope ? mLocalNames : nullptr;
}

cIGZPersistResource *cTSTreeProperties::AsPersistResource() { return static_cast<cIGZPersistResource *>(this); }

// cIGZPersistResource (+4)
cGZPersistResourceKey cTSTreeProperties::GetKey() { return mKey; }
bool cTSTreeProperties::SetKey(const cGZPersistResourceKey &key) { mKey = key; return true; }
uint32_t cTSTreeProperties::GetType() { return mKey.type; }
uint32_t cTSTreeProperties::GetGroup() { return mKey.group; }
uint32_t cTSTreeProperties::GetInstance() { return mKey.instance; }
bool cTSTreeProperties::SetType(uint32_t type) { mKey.type = type; return true; }
bool cTSTreeProperties::SetGroup(uint32_t group) { mKey.group = group; return true; }
bool cTSTreeProperties::SetInstance(uint32_t instance) { mKey.instance = instance; return true; }
uint32_t cTSTreeProperties::GetRefCount() { return mRefCount; }

// ---- RVA hook adapters (docs/standalone-shape.md, step 6) ----

using Adapters = cTSTreePropertiesAdapters;

Adapters::Self *__fastcall Adapters::Construct(Self *self, void *, void *owner, uint16_t tree)
{
    return ::new (self) Self(owner, tree);
}

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint8_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t id, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(id, out);
}

uint32_t __fastcall Adapters::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}

uint32_t __fastcall Adapters::GetGZCLSID(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetGZCLSID();
}

uint8_t __fastcall Adapters::Initialize(Self *self, void *, void *owner, uint16_t tree)
{
    [[msvc::forceinline_calls]] return self->Self::Initialize(owner, tree);
}

void __fastcall Adapters::CopyFrom(Self *self, void *, void *other)
{
    [[msvc::forceinline_calls]] return self->Self::CopyFrom(other);
}

bool __fastcall Adapters::Equals(Self *self, void *, void *other)
{
    [[msvc::forceinline_calls]] return self->Self::Equals(other);
}

void __fastcall Adapters::LoadFromService(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::LoadFromService();
}

void __fastcall Adapters::SaveToService(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::SaveToService();
}

bool __fastcall Adapters::Write(Self *self, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Write(stream);
}

bool __fastcall Adapters::Read(Self *self, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Read(stream);
}

void __fastcall Adapters::InitializeParameters(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::InitializeParameters();
}

void *__fastcall Adapters::GetTree(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetTree();
}

void __fastcall Adapters::GetScopeName(Self *self, void *, int32_t scope, cIGZString *out)
{
    [[msvc::forceinline_calls]] return self->Self::GetScopeName(scope, out);
}

int32_t __fastcall Adapters::GetNameCount(Self *self, void *, int32_t scope)
{
    [[msvc::forceinline_calls]] return self->Self::GetNameCount(scope);
}

void __fastcall Adapters::GetName(Self *self, void *, int32_t scope, int16_t index, cIGZString *out)
{
    [[msvc::forceinline_calls]] return self->Self::GetName(scope, index, out);
}

void __fastcall Adapters::SetName(Self *self, void *, int32_t scope, int16_t index, cIGZString *text)
{
    [[msvc::forceinline_calls]] return self->Self::SetName(scope, index, text);
}

void __fastcall Adapters::RemoveName(Self *self, void *, int32_t scope, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::RemoveName(scope, index);
}

bool __fastcall Adapters::GetParameterFlag(Self *self, void *, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetParameterFlag(index);
}

void __fastcall Adapters::SetParameterFlag(Self *self, void *, int16_t index, uint8_t value)
{
    [[msvc::forceinline_calls]] return self->Self::SetParameterFlag(index, value);
}

void __fastcall Adapters::ClearUnidentified23(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::ClearUnidentified23();
}

void __fastcall Adapters::SetDescription(Self *self, void *, const cIGZString *text)
{
    [[msvc::forceinline_calls]] return self->Self::SetDescription(text);
}

void *__fastcall Adapters::GetNameTable(Self *self, void *, int32_t scope)
{
    [[msvc::forceinline_calls]] return self->Self::GetNameTable(scope);
}
