// cTSStringSet: editing, sorting, source-name annotation, and vector-resize helpers. All /O2.
// RVAs 1.18.0.187: CopyStringFrom (0x1eeca0), SetString (0x1eed90), InsertString (0x1ec360), RemoveString (0x1ee3b0),
// SetComment (0x1ee930), SortByText (0x1eefd0), SetShowSource (0x1ee690), MarkNeedsText (0x1eb250),
// cTSStringSetStringList::Resize (0x1ef460), cTSStringSetStringList::ConstructEmpty (0x1eaca0).
#include "ts/cTSStringSet.h"
#include "ts/cTSStringSetInternal.h"

#include "app/AppInit.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZFileName.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"

#include <memory>
#include <new>
#include <stdexcept>
#include <utility>

namespace {

using tsstringset_detail::CurrentLanguageCache;

void EnsureCurrentLanguageCached()
{
    signed char &cache = CurrentLanguageCache();
    if (cache == -1) {
        signed char id = static_cast<signed char>(appinit::LanguageManager()->GetLanguage());
        if (id == -1 || id == 0) id = 1;
        cache = static_cast<signed char>(id - 1);
    }
}

constexpr const char *kNeedsTextComment = "Sims 2 EP16: Needs Text";

} // namespace

// 0x1eaca0 (cdecl): default-constructs `count` empty cRZStrings in raw storage, returning the end pointer.
cRZString *__cdecl cTSStringSetStringList::ConstructEmpty(cRZString *dest, uint32_t count)
{
    for (; count != 0; --count, ++dest) ::new (dest) cRZString();
    return dest;
}

// 0x1ef460 (ret 4): resizes the string vector, destroying excess elements through their virtual destructor
// (slot 33, flags 0) or value-initialising new empty cRZStrings (reallocating with MSVC's geometric growth).
void cTSStringSetStringList::Resize(uint32_t count)
{
    const uint32_t oldSize = static_cast<uint32_t>(mLast - mFirst);
    if (count < oldSize) {
        cRZString *newLast = mFirst + count;
        for (cRZString *p = newLast; p != mLast; ++p) p->~cRZString();
        mLast = newLast;
        return;
    }
    if (count > oldSize) {
        const uint32_t oldCap = static_cast<uint32_t>(mEnd - mFirst);
        if (count > oldCap) {
            if (count > kMaxElements) throw std::length_error("vector too long");
            const uint32_t newCap = CalculateGrowth(count);
            cRZString *newFirst = std::allocator<cRZString>().allocate(newCap);
            ConstructEmpty(newFirst + oldSize, count - oldSize);
            UninitializedCopy(mFirst, mLast, newFirst, nullptr);
            ChangeArray(newFirst, count, newCap);
            return;
        }
        mLast = ConstructEmpty(mLast, count - oldSize);
    }
}

// 0x1eb250 (ret 8): marks a newly appended/inserted entry with a placeholder comment when this string set is a
// TTAs/CTSS resource or one of the standard player-facing STR# instances (0x80, 0x81, 0x93, 0x98, 0x12d, 0x12e).
void cTSStringSet::MarkNeedsText(uint32_t index, int32_t language)
{
    auto *persist = static_cast<cIGZPersistResource *>(this);
    if (persist->GetType() == kTypeTTAs || persist->GetType() == kTypeCTSS) {
        cRZString placeholder(kNeedsTextComment);
        SetComment(&placeholder, index, language);
        return;
    }
    switch (static_cast<int16_t>(GetInstanceId())) {
    case 0x80:
    case 0x81:
    case 0x93:
    case 0x98:
    case 0x12d:
    case 0x12e: {
        cRZString placeholder(kNeedsTextComment);
        SetComment(&placeholder, index, language);
        break;
    }
    default:
        break;
    }
}

// 0x1eeca0 (slot 9, ret 0xc): copies `sourceIndex` across all 44 languages from `source` into `index`.
void cTSStringSet::CopyStringFrom(cITSStringSet *source, uint32_t sourceIndex, uint32_t index)
{
    if (static_cast<int32_t>(index) > 0) {
        for (signed char language = 0; language < kLanguageCount; ++language) {
            cRZString text;
            if (source->GetStringExact(&text, sourceIndex, language)) SetString(&text, index, language);
        }
    }
}

// 0x1eed90 (slot 10, ret 0xc): sets the 1-based `index` in `language`, seeding a missing/empty language from
// language 0, padding gaps with empty strings, and calling MarkNeedsText when appending past the end.
void cTSStringSet::SetString(const cIGZString *text, uint32_t index, int32_t language)
{
    if (static_cast<int32_t>(index) <= 0) return;
    cRZStringVector *list = GetStrings(static_cast<signed char>(language));
    if (list == nullptr || list->Count() == 0) {
        list = GetOrAddStrings(static_cast<signed char>(language));
        cRZStringVector *base = GetStrings(0);
        if (base != nullptr && list != base) list->AssignCounted(base->mFirst, static_cast<uint32_t>(base->Count()));
    }
    uint32_t count = static_cast<uint32_t>(list->Count());
    if (count < index) {
        for (; count < index - 1; ++count) {
            cRZString empty;
            list->PushBackAny(empty);
        }
        const uint32_t len = text->Strlen();
        const char *data = text->Data();
        cRZString value(data, len);
        list->PushBackAny(value);
        MarkNeedsText(index, language);
        return;
    }
    list->mFirst[index - 1] = *text;
}

// 0x1ec360 (slot 11, ret 0xc): loads all languages, inserts `text` at 1-based `index` in language 0 (resizing with
// empty strings if needed) and every other loaded language (padding from language 0 first), then inserts an empty
// comment in language 0 and marks it as needing text. The third argument is unused.
void cTSStringSet::InsertString(const cIGZString *text, uint32_t index, int32_t)
{
    for (signed char language = 0; language < kLanguageCount; ++language) GetStrings(language);
    cTSStringSetStringList *base = GetStrings(0);
    if (base == nullptr) {
        EnsureCurrentLanguageCached();
        base = &mStrings[0];
    }
    const uint32_t pos = index - 1;
    if (static_cast<uint32_t>(base->Count()) < pos) base->Resize(pos);
    {
        const uint32_t len = text->Strlen();
        const char *data = text->Data();
        cRZString value(data, len);
        cRZString *outIt = nullptr;
        base->Insert(&outIt, base->mFirst + pos, value);
    }
    for (auto &entry : mStrings) {
        if (entry.first == 0) continue;
        cRZStringVector &list = entry.second;
        while (static_cast<uint32_t>(list.Count()) < pos) list.PushBackAny(base->mFirst[list.Count()]);
        const uint32_t len = text->Strlen();
        const char *data = text->Data();
        cRZString value(data, len);
        cRZString *outIt = nullptr;
        list.Insert(&outIt, list.mFirst + pos, value);
    }
    cTSStringSetStringList *comments = GetComments(0);
    if (comments != nullptr) {
        if (static_cast<uint32_t>(comments->Count()) < pos) comments->Resize(pos);
        cRZString empty;
        cRZString *outIt = nullptr;
        comments->Insert(&outIt, comments->mFirst + pos, empty);
        MarkNeedsText(index, 0);
    }
}

// 0x1ee3b0 (slot 14, ret 8): loads all languages, erases 1-based `index` from every loaded language that contains it
// and from language 0's comments. The second argument is unused.
void cTSStringSet::RemoveString(uint32_t index, int32_t)
{
    for (signed char language = 0; language < kLanguageCount; ++language) GetStrings(language);
    const uint32_t pos = index - 1;
    for (auto &entry : mStrings) {
        cRZStringVector &list = entry.second;
        if (pos < static_cast<uint32_t>(list.Count())) {
            cRZString *outIt = nullptr;
            list.Erase(&outIt, list.mFirst + pos);
        }
    }
    cRZStringVector *comments = GetComments(0);
    if (comments != nullptr && pos < static_cast<uint32_t>(comments->Count())) {
        cRZString *outIt = nullptr;
        comments->Erase(&outIt, comments->mFirst + pos);
    }
}

// 0x1ee930 (slot 16, ret 0xc): sets the 1-based `index` comment in language 0, creating language 0's comment vector
// if missing and padding gaps with empty strings. The third argument is unused.
void cTSStringSet::SetComment(const cIGZString *text, uint32_t index, int32_t)
{
    if (static_cast<int32_t>(index) <= 0) return;
    cRZStringVector *list = GetComments(0);
    if (list == nullptr) {
        EnsureCurrentLanguageCached();
        list = &mComments[0];
    }
    uint32_t count = static_cast<uint32_t>(list->Count());
    if (count < index) {
        for (; count < index - 1; ++count) {
            cRZString empty;
            list->PushBackAny(empty);
        }
        const uint32_t len = text->Strlen();
        const char *data = text->Data();
        cRZString value(data, len);
        list->PushBackAny(value);
        return;
    }
    list->mFirst[index - 1] = *text;
}

// 0x1eefd0 (slot 29): rebuilds mSortOrder as 0..count(0) and bubble-sorts positions 1..count ascending by
// GetStringInto(-1) text.
void cTSStringSet::SortByText()
{
    mSortOrder.clear();
    const int32_t count = static_cast<int32_t>(GetStringCount(0));
    for (int32_t i = 0; i < count + 1; ++i) mSortOrder.push_back(static_cast<uint32_t>(i));
    cRZString first, second;
    bool swapped;
    do {
        swapped = false;
        for (int32_t i = 1; i < count; ++i) {
            GetStringInto(&first, mSortOrder[i], -1);
            GetStringInto(&second, mSortOrder[i + 1], -1);
            if (second.mString < first.mString) {
                std::swap(mSortOrder[i], mSortOrder[i + 1]);
                swapped = true;
            }
        }
    } while (swapped);
}

// 0x1ee690 (slot 33, ret 4): sets mShowSource; when non-zero, resolves the segment's base file name into mSourceName
// (stripping any '.' suffix), and for "objects" scans the object folder's portals and objects for this key's group to
// use the selector's display name instead.
void cTSStringSet::SetShowSource(uint8_t show)
{
    mShowSource = show;
    if (show == 0) return;

    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    auto *persist = As<::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    auto *manager = As<::cIGZPersistResourceManager>(persist->GetResourceManager());
    auto *persistSelf = static_cast<cIGZPersistResource *>(this);
    const cGZPersistResourceKey key = persistSelf->GetKey();
    if (manager->FindSegmentWithKey(key, segment.AsOut()) != 0) {
        cRZString segmentPath;
        segment->GetPath(segmentPath);
        {
            cRZString fullPath(segmentPath.ToChar());
            cRZFileName::SplitInto(&fullPath, nullptr, nullptr, &mSourceName, nullptr);
        }
        const int32_t dot = mSourceName.Find(".", 0, true);
        if (dot != -1) mSourceName.Erase(static_cast<uint32_t>(dot), 0xffffffffu);
        if (mSourceName.IsEqual("objects", 0xffffffffu, false)) {
            auto *folder = As<cITSObjectFolder>(TSGlobals()->GetObjectDefTable());
            const uint32_t group = persistSelf->GetKey().group;
            const int32_t portalCount = folder->GetPortalCount();
            for (int32_t i = 0; i < portalCount; ++i) {
                auto *selector = static_cast<cITSObjectSelector *>(folder->GetPortalAt(static_cast<uint32_t>(i)));
                if (selector != nullptr && selector->GetGroup() == group) {
                    selector->GetDisplayName(&mSourceName);
                    break;
                }
            }
            const int32_t objectCount = folder->GetAllObjectCount();
            for (int32_t i = 0; i < objectCount; ++i) {
                auto *selector = static_cast<cITSObjectSelector *>(folder->GetObjectAt(i));
                if (selector != nullptr && selector->GetGroup() == group) {
                    selector->GetDisplayName(&mSourceName);
                    break;
                }
            }
        }
    }
}

// ---- cTSStringSetAdapters (for cTSStringSetEdit.cpp methods) ----

void __fastcall cTSStringSetAdapters::CopyStringFrom(Self *self, void *, cITSStringSet *source, uint32_t sourceIndex, uint32_t index)
{
    [[msvc::forceinline_calls]] self->Self::CopyStringFrom(source, sourceIndex, index);
}

void __fastcall cTSStringSetAdapters::SetString(Self *self, void *, const cIGZString *text, uint32_t index, int32_t language)
{
    [[msvc::forceinline_calls]] self->Self::SetString(text, index, language);
}

void __fastcall cTSStringSetAdapters::InsertString(Self *self, void *, const cIGZString *text, uint32_t index, int32_t unusedLanguage)
{
    [[msvc::forceinline_calls]] self->Self::InsertString(text, index, unusedLanguage);
}

void __fastcall cTSStringSetAdapters::RemoveString(Self *self, void *, uint32_t index, int32_t unusedLanguage)
{
    [[msvc::forceinline_calls]] self->Self::RemoveString(index, unusedLanguage);
}

void __fastcall cTSStringSetAdapters::SetComment(Self *self, void *, const cIGZString *text, uint32_t index, int32_t unusedLanguage)
{
    [[msvc::forceinline_calls]] self->Self::SetComment(text, index, unusedLanguage);
}

void __fastcall cTSStringSetAdapters::SortByText(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::SortByText();
}

void __fastcall cTSStringSetAdapters::SetShowSource(Self *self, void *, uint8_t show)
{
    [[msvc::forceinline_calls]] self->Self::SetShowSource(show);
}
