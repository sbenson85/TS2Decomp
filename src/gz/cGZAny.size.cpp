// The property sets' own instantiations of the cIGZAny values (0x1bexxx), AnyString's constructors and AnyStringSet
// (0x236xxx-0x238xxx): /O1 code. See gz/cGZAny.h.
#include "gz/cGZAny.h"

#include "gz/cIGZString.h"
#include "rz/cRZString.h"
#include "rz/nGZLog.h"

#include <new>

// Our compiler's tables under the C names gz/cGZAny.h declares.
#pragma comment(linker, "/alternatename:_ts2_AnySint32_vftable=??_7AnySint32@gz@@6B@")
#pragma comment(linker, "/alternatename:_ts2_AnyFloat32_vftable=??_7AnyFloat32@gz@@6B@")
#pragma comment(linker, "/alternatename:_ts2_AnyAny_vftable=??_7AnyAny@gz@@6B@")
#pragma comment(linker, "/alternatename:_ts2_AnyString_vftable=??_7AnyString@gz@@6B@")
#pragma comment(linker, "/alternatename:_ts2_AnyStringSet_vftable=??_7AnyStringSet@gz@@6B@")

namespace gz {

// ---- AnySint32 ----

// The folded body 0x1bf068 (AnyFloat32's and AnyAny's slot 1 too): the dword copied from a value of the same type.
bool AnySint32::Assign(const cIGZAny &source)
{
    const uint32_t sourceType = source.GetType();
    if (sourceType == GetType()) {
        mValue = static_cast<const AnySint32 &>(source).mValue;
        return true;
    }
    return false;
}

int32_t AnySint32::Compare(const cIGZAny &other) const
{
    const int32_t value = static_cast<const AnySint32 &>(other).mValue;
    if (mValue < value) return -1;
    return mValue > value ? 1 : 0;
}

cIGZAny *AnySint32::Clone() const
{
    return new AnySint32(*this);
}

uint32_t AnySint32::GetType() const
{
    return gzany::kTypeSint32;
}

const char *AnySint32::GetTypeName() const
{
    return "AnySint32";
}

// ---- AnyFloat32 ----

bool AnyFloat32::Assign(const cIGZAny &source)
{
    const uint32_t sourceType = source.GetType();
    if (sourceType == GetType()) {
        mValue = static_cast<const AnyFloat32 &>(source).mValue;
        return true;
    }
    return false;
}

int32_t AnyFloat32::Compare(const cIGZAny &other) const
{
    const float value = static_cast<const AnyFloat32 &>(other).mValue;
    if (value > mValue) return -1;
    return mValue > value ? 1 : 0;
}

cIGZAny *AnyFloat32::Clone() const
{
    return new AnyFloat32(*this);
}

uint32_t AnyFloat32::GetType() const
{
    return gzany::kTypeFloat32;
}

const char *AnyFloat32::GetTypeName() const
{
    return "AnyFloat32";
}

// ---- AnyAny ----

bool AnyAny::Assign(const cIGZAny &source)
{
    const uint32_t sourceType = source.GetType();
    if (sourceType == GetType()) {
        mHeld = static_cast<const AnyAny &>(source).mHeld;
        return true;
    }
    return false;
}

int32_t AnyAny::Compare(const cIGZAny &other) const
{
    const uintptr_t value = reinterpret_cast<uintptr_t>(static_cast<const AnyAny &>(other).mHeld);
    const uintptr_t mine = reinterpret_cast<uintptr_t>(mHeld);
    if (value > mine) return -1;
    return value < mine ? 1 : 0;
}

cIGZAny *AnyAny::Clone() const
{
    return new AnyAny(*this);
}

uint32_t AnyAny::GetType() const
{
    return gzany::kTypeAnyAny;
}

const char *AnyAny::GetTypeName() const
{
    return "AnyAny";
}

// ---- AnyString ----

AnyString::AnyString(const AnyString &source) : mString(source.mString)
{
    if (mString) mString->AddRef();
}

// If the string's constructor throws, the new-expression frees its block and the half-built Any's base destructor
// leaves cIGZAny's vtable, as the original's frame does.
AnyString::AnyString(const cIGZString &text) : mString(nullptr)
{
    Share(new cRZString(text));
}

AnyString::AnyString(const char *text) : mString(nullptr)
{
    Share(new cRZString(text));
}

AnyString::~AnyString()
{
    if (mString) mString->Release();
}

void AnyString::Share(cIGZString *string)
{
    if (string == mString) return;
    if (string) string->AddRef();
    cIGZString *old = mString;
    mString = string;
    if (old) old->Release();
}

bool AnyString::Assign(const cIGZAny &source)
{
    const uint32_t sourceType = source.GetType();
    if (sourceType == GetType()) {
        Share(static_cast<const AnyString &>(source).mString);
        return true;
    }
    return false;
}

// Neither string is checked for null, as in the original (0x1befeb calls slot 15 straight through both): comparing a
// value that holds no string, such as a default-constructed AnyString, crashes there too.
int32_t AnyString::Compare(const cIGZAny &other) const
{
    return mString->CompareTo(*static_cast<const AnyString &>(other).mString, true);
}

cIGZAny *AnyString::Clone() const
{
    return new AnyString(*this);
}

uint32_t AnyString::GetType() const
{
    return gzany::kTypeString;
}

const char *AnyString::GetTypeName() const
{
    return "AnyString";
}

// ---- AnyStringSet ----

// The set is built from source's strings in source's list order (the range constructor: default buckets, then one
// insert per string), not copied bucket for bucket.
AnyStringSet::AnyStringSet(const AnyStringSet &source) : mSet(source.mSet.begin(), source.mSet.end()) {}

bool AnyStringSet::Contains(const GZString &text) const
{
    return mSet.find(text) != mSet.end();
}

bool AnyStringSet::Assign(const cIGZAny &source)
{
    const uint32_t sourceType = source.GetType();
    if (sourceType == GetType()) {
        mSet = static_cast<const AnyStringSet &>(source).mSet;
        return true;
    }
    return false;
}

// Not an ordering: 1 when every string of each set is in the other, 0 otherwise or when other is null (a reference
// formed from a null pointer by a caller: the original tests it). other is taken to be an AnyStringSet without looking
// at its type.
int32_t AnyStringSet::Compare(const cIGZAny &other) const
{
    auto *set = static_cast<const AnyStringSet *>(&other);
    if (set) {
        for (const GZString &text : mSet)
            if (!set->Contains(text)) return 0;
        for (const GZString &text : set->mSet)
            if (!Contains(text)) return 0;
        return 1;
    }
    return 0;
}

cIGZAny *AnyStringSet::Clone() const
{
    return new AnyStringSet(*this);
}

uint32_t AnyStringSet::GetType() const
{
    return gzany::kTypeStringSet;
}

const char *AnyStringSet::GetTypeName() const
{
    return "AnyStringSet";
}

template struct AnyAdapters<AnySint32>;
template struct AnyAdapters<AnyFloat32>;
template struct AnyAdapters<AnyAny>;
template struct AnyAdapters<AnyString>;
template struct AnyAdapters<AnyStringSet>;

// ---- the hooked constructors and destructors ----

AnyString *__fastcall AnyStringAdapters::CopyConstruct(void *memory, void *, const AnyString *source)
{
    return ::new (memory) AnyString(*source);
}

AnyString *__fastcall AnyStringAdapters::ConstructFromString(void *memory, void *, const cIGZString *text)
{
    return ::new (memory) AnyString(*text);
}

AnyString *__fastcall AnyStringAdapters::ConstructFromChar(void *memory, void *, const char *text)
{
    return ::new (memory) AnyString(text);
}

void __fastcall AnyStringAdapters::Destruct(AnyString *self, void *)
{
    self->AnyString::~AnyString();
}

AnyStringSet *__fastcall AnyStringSetAdapters::CopyConstruct(void *memory, void *, const AnyStringSet *source)
{
    return ::new (memory) AnyStringSet(*source);
}

void __fastcall AnyStringSetAdapters::Destruct(AnyStringSet *self, void *)
{
    self->AnyStringSet::~AnyStringSet();
}

bool __fastcall AnyStringSetAdapters::Contains(const AnyStringSet *self, void *, const GZString *text)
{
    [[msvc::forceinline_calls]] return self->AnyStringSet::Contains(*text);
}

} // namespace gz

// ---- the string set ----

size_t GZStringHash::operator()(const GZString &text) const
{
    return nGZLog::HashChars(text.c_str());
}

std::pair<GZStringSet::iterator, bool> GZStringSetOps::InsertSize(const GZString &text)
{
    return mSet.insert(text);
}

GZStringSet::iterator GZStringSetOps::Find(const GZString &text)
{
    return mSet.find(text);
}
