// cTSStringSet: the readers that go through the loaders (GetStringCount, GetString, GetStringInto, ...), the
// key and sort-order helpers, and the string-set factory's CreateInstance / CreateInstanceByType / Write.
#include "ts/cTSStringSet.h"
#include "ts/cTSStringSetInternal.h"

#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cIGZOStream.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSObjectFileRef.h"

#include <memory>
#include <new>
#include <utility>

namespace {

using tsstringset_detail::kSegmentKind;
using tsstringset_detail::Ref;
using tsstringset_detail::TempString;

constexpr uint32_t kOStreamIid = 0xc51b11cb;

// The text at a 1-based index: the requested language's entry (unless it is empty, for a language other than 0), else
// language 0's. Null when neither has it.
const cRZString *FindText(cTSStringSet *set, uint32_t index, signed char language)
{
    const signed char languages[2] = {language, 0};
    for (uint32_t attempt = 0; attempt < 2; ++attempt) {
        cRZStringVector *list = set->GetStrings(languages[attempt]);
        if (list == nullptr || static_cast<int32_t>(index) < 1) continue;
        if (static_cast<uint32_t>(list->Count()) < index) continue;
        const cRZString &entry = list->mFirst[index - 1];
        if (attempt == 0 && language != 0 && entry.mString.empty()) continue;
        return &entry;
    }
    return nullptr;
}

// The text GetString hands back when there is none (the original's function-local static).
const cRZString *EmptyText()
{
    struct Empty : cRZString {
        Empty() { Construct(); }
    };
    static Empty empty;
    return &empty;
}

} // namespace

// The copy of a list in a map copy: the strings are copied into a block of exactly their count.
cTSStringSetStringList::cTSStringSetStringList(const cTSStringSetStringList &other) : cRZStringVector{}
{
    const uint32_t count = static_cast<uint32_t>(other.Count());
    if (count != 0) {
        mFirst = std::allocator<cRZString>().allocate(count);
        mLast = UninitializedCopy(other.mFirst, other.mLast, mFirst, nullptr);
        mEnd = mFirst + count;
    }
}

cTSStringSetStringList &cTSStringSetStringList::operator=(const cTSStringSetStringList &other)
{
    if (this != &other) {
        cTSStringSetStringList copy(other);
        std::swap(mFirst, copy.mFirst);
        std::swap(mLast, copy.mLast);
        std::swap(mEnd, copy.mEnd);
    }
    return *this;
}

uint32_t cTSStringSet::GetStringCount(int32_t language)
{
    cRZStringVector *list = GetStrings(static_cast<signed char>(language));
    if (list == nullptr) {
        list = GetStrings(0);
        if (list == nullptr) return 0;
    }
    return static_cast<uint32_t>(list->Count());
}

const cRZString *cTSStringSet::GetString(uint32_t index, int32_t language)
{
    const cRZString *text = FindText(this, index, static_cast<signed char>(language));
    return text ? text : EmptyText();
}

bool cTSStringSet::GetStringInto(cIGZString *out, uint32_t index, int32_t language)
{
    const cRZString *text = FindText(this, index, static_cast<signed char>(language));
    if (text == nullptr) return false;
    out->Copy(*text->AsInterface());
    if (mShowSource != 0 && static_cast<signed char>(language) == -1) {
        TempString annotated;
        const int16_t instance = static_cast<int16_t>(GetInstanceId());
        const char *chars = out->ToChar();
        annotated.Sprintf("%s(%s:%d:%u)", chars, mSourceName.mString.c_str(), static_cast<int>(instance), index);
        *out = *annotated.AsInterface();
    }
    return true;
}

bool cTSStringSet::GetStringExact(cIGZString *out, uint32_t index, int32_t language)
{
    cRZStringVector *list = GetStrings(static_cast<signed char>(language));
    if (list != nullptr && static_cast<int32_t>(index) > 0 && index <= static_cast<uint32_t>(list->Count())) {
        out->Copy(*list->mFirst[index - 1].AsInterface());
        return true;
    }
    return false;
}

// The original pops 12 bytes (ret 0xc): the third argument (a language) is not used.
bool cTSStringSet::GetComment(cIGZString *out, uint32_t index, int32_t)
{
    cRZStringVector *list = GetComments(0);
    if (list != nullptr && static_cast<int32_t>(index) > 0 && index <= static_cast<uint32_t>(list->Count())) {
        out->Copy(*list->mFirst[index - 1].AsInterface());
        return true;
    }
    return false;
}

bool cTSStringSet::GetName(cIGZString *out)
{
    GetStrings(0); // loads the name
    out->Copy(*mName.AsInterface());
    return true;
}

void cTSStringSet::SetName(const cIGZString *text)
{
    for (signed char language = 0; language < kLanguageCount; ++language) GetStrings(language);
    mName.Copy(*text);
}

bool cTSStringSet::IsWritable()
{
    Ref segment;
    auto *persist = As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    if (persist->FindSegment(reinterpret_cast<const cGZPersistResourceKey *>(mKey), kSegmentKind, &segment.object) == 0)
        return false;
    persist = As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    return persist->IsSegmentWritable(As<ifaces::cIGZPersistDBSegment>(segment.object)) != 0;
}

// Slot 4: takes over another set's texts, comments and name (the other is asked for its cTSStringSet face).
void cTSStringSet::CopyFrom(cIGZUnknown *other)
{
    if (other == nullptr) return;
    Ref held;
    other->QueryInterface(kClassIid, &held.object);
    if (held.object != nullptr) {
        auto *source = static_cast<cTSStringSet *>(held.object);
        source->LoadAllLanguages();
        source->GetComments(0);
        source->GetName(mName.AsInterface());
        mStrings = source->mStrings;
        mComments = source->mComments;
        mKey[0] = mKey[1] = mKey[2] = 0; // original leaves mKey[3] untouched
    }
}

uint32_t cTSStringSet::AppendStringFrom(cITSStringSet *source, uint32_t sourceIndex)
{
    if (static_cast<int32_t>(sourceIndex) < 1) return 0;
    const uint32_t index = GetStringCount(0) + 1;
    CopyStringFrom(source, sourceIndex, index);
    return index;
}

uint32_t cTSStringSet::AppendString(const cIGZString *text, int32_t language)
{
    const uint32_t index = GetStringCount(0) + 1;
    SetString(text, index, language);
    return index;
}

void cTSStringSet::SetKeyFromFile(cITSObjectFileRef *file, uint32_t instance, uint32_t type)
{
    uint32_t key[4];
    key[0] = type;
    key[1] = 0;
    if (file != nullptr) key[1] = file->GetGroup();
    key[2] = static_cast<uint16_t>(instance);
    key[3] = 0;
    SetKey(key);
}

// Positions 0..count (count + 1 entries) in order; the sort starts from here.
void cTSStringSet::ResetSortOrder()
{
    mSortOrder.clear();
    const int32_t count = static_cast<int32_t>(GetStringCount(0));
    for (int32_t i = 0; i < count + 1; ++i) mSortOrder.push_back(static_cast<uint32_t>(i));
}

uint32_t cTSStringSet::GetSortedIndex(uint32_t position)
{
    if (position < mSortOrder.size()) return mSortOrder[position];
    ResetSortOrder(); // inlined in the original, through the same slot-5 call
    return position;
}

// ---- cTSResourceFactoryStringSet ----

bool cTSResourceFactoryStringSet::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t, uint32_t)
{
    const cGZPersistResourceKey &recordKey = As<cIGZPersistDBRecord>(record)->GetKey();
    const uint32_t key[4] = {recordKey.type, recordKey.group, recordKey.instance, recordKey.resource};
    auto *set = new cTSStringSet();
    set->AddRef();
    set->SetKey(key);
    const bool answered = set->QueryInterface(riid, out);
    set->Release();
    return answered;
}

bool cTSResourceFactoryStringSet::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    auto *set = new cTSStringSet();
    set->AddRef();
    static_cast<cIGZPersistResource *>(set)->SetType(type);
    const bool answered = set->QueryInterface(riid, out);
    set->Release();
    return answered;
}

// Slot 6: the record's stream gets the name field (padded to 0x40 bytes) and then every loaded text and comment.
bool cTSResourceFactoryStringSet::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    Ref set;
    if (!resource->QueryInterface(cTSStringSet::kClassIid, &set.object)) return false;
    Ref stream;
    if (!record->QueryInterface(kOStreamIid, &stream.object)) return false;
    auto *out = static_cast<cIGZOStream *>(stream.object);
    auto *target = static_cast<cTSStringSet *>(set.object);
    const uint32_t nameLength = target->mName.Strlen();
    out->SetVoid(target->mName.ToChar(), nameLength);
    for (int32_t padding = static_cast<int32_t>(0x40 - target->mName.Strlen()); padding > 0; --padding) out->SetUint8(0);
    target->WriteStrings(As<ifaces::cIGZOStream>(out));
    return true;
}

// ---- cTSStringSetAdapters (for cTSStringSetRead.cpp methods) ----

uint32_t __fastcall cTSStringSetAdapters::GetStringCount(Self *self, void *, int32_t language)
{
    [[msvc::forceinline_calls]] return self->Self::GetStringCount(language);
}

const cRZString *__fastcall cTSStringSetAdapters::GetString(Self *self, void *, uint32_t index, int32_t language)
{
    [[msvc::forceinline_calls]] return self->Self::GetString(index, language);
}

bool __fastcall cTSStringSetAdapters::GetStringInto(Self *self, void *, cIGZString *out, uint32_t index, int32_t language)
{
    [[msvc::forceinline_calls]] return self->Self::GetStringInto(out, index, language);
}

bool __fastcall cTSStringSetAdapters::GetStringExact(Self *self, void *, cIGZString *out, uint32_t index, int32_t language)
{
    [[msvc::forceinline_calls]] return self->Self::GetStringExact(out, index, language);
}

bool __fastcall cTSStringSetAdapters::GetComment(Self *self, void *, cIGZString *out, uint32_t index, int32_t unusedLanguage)
{
    [[msvc::forceinline_calls]] return self->Self::GetComment(out, index, unusedLanguage);
}

bool __fastcall cTSStringSetAdapters::GetName(Self *self, void *, cIGZString *out)
{
    [[msvc::forceinline_calls]] return self->Self::GetName(out);
}

void __fastcall cTSStringSetAdapters::SetName(Self *self, void *, const cIGZString *text)
{
    [[msvc::forceinline_calls]] self->Self::SetName(text);
}

bool __fastcall cTSStringSetAdapters::IsWritable(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::IsWritable();
}

void __fastcall cTSStringSetAdapters::CopyFrom(Self *self, void *, cIGZUnknown *other)
{
    [[msvc::forceinline_calls]] self->Self::CopyFrom(other);
}

uint32_t __fastcall cTSStringSetAdapters::AppendStringFrom(Self *self, void *, cITSStringSet *source, uint32_t sourceIndex)
{
    [[msvc::forceinline_calls]] return self->Self::AppendStringFrom(source, sourceIndex);
}

uint32_t __fastcall cTSStringSetAdapters::AppendString(Self *self, void *, const cIGZString *text, int32_t language)
{
    [[msvc::forceinline_calls]] return self->Self::AppendString(text, language);
}

void __fastcall cTSStringSetAdapters::SetKeyFromFile(Self *self, void *, cITSObjectFileRef *file, uint32_t instance, uint32_t type)
{
    [[msvc::forceinline_calls]] self->Self::SetKeyFromFile(file, instance, type);
}

void __fastcall cTSStringSetAdapters::ResetSortOrder(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::ResetSortOrder();
}

uint32_t __fastcall cTSStringSetAdapters::GetSortedIndex(Self *self, void *, uint32_t position)
{
    [[msvc::forceinline_calls]] return self->Self::GetSortedIndex(position);
}

bool __fastcall cTSResourceFactoryStringSetAdapters::CreateInstance(Self *self, void *, ifaces::cIGZPersistDBRecord *record, uint32_t riid,
                                                                    void **out, uint32_t a4, uint32_t a5)
{
    [[msvc::forceinline_calls]] return self->Self::CreateInstance(record, riid, out, a4, a5);
}

bool __fastcall cTSResourceFactoryStringSetAdapters::CreateInstanceByType(Self *self, void *, uint32_t type, uint32_t riid, void **out,
                                                                          uint32_t a4, uint32_t a5)
{
    [[msvc::forceinline_calls]] return self->Self::CreateInstanceByType(type, riid, out, a4, a5);
}

bool __fastcall cTSResourceFactoryStringSetAdapters::Write(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record)
{
    [[msvc::forceinline_calls]] return self->Self::Write(resource, record);
}
