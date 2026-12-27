#include "ts/cTSObjectTypeList.h"

#include "game/vtable.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"

#include <algorithm>
#include <new>

namespace {

// OBJD fields (cEdithObjectDefinition's index order) and types.
constexpr uint32_t kFieldType = 9;
constexpr uint32_t kFieldMultiTileMasterId = 10;
constexpr int32_t kTypePerson = 2;
constexpr int32_t kType11 = 0x11;

cITSObjectFolder *ObjectFolder()
{
    return As<cITSObjectFolder>(TSGlobals()->GetObjectDefTable());
}

char Lowercase(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
}

// The last word of every order: the record's names, then the ids.
int32_t CompareRecords(cITSObjectSelector *a, cITSObjectSelector *b)
{
    cRZString nameA, nameB;
    nameA = a->GetNameText();
    nameB = b->GetNameText();
    if (const int32_t names = nameA.CompareTo(nameB, false)) return names;
    // ORIGINAL-BUG: (0x4cc84e and its twins) ids more than 0x7fffffff apart compare the wrong way round.
    const uint32_t idA = static_cast<uint32_t>(a->GetGUID());
    return static_cast<int32_t>(idA - static_cast<uint32_t>(b->GetGUID()));
}

} // namespace

cTSObjectTypeList *cTSObjectTypeList::Create()
{
    return new (std::nothrow) cTSObjectTypeList;
}

bool cTSObjectTypeList::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = static_cast<cITSObjectTypeList *>(this);
    AddRef();
    return true;
}

uint32_t cTSObjectTypeList::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

void cTSObjectTypeList::SetFilter(uint32_t filter)
{
    mFilters |= 1u << (filter & 31);
    mChanged = true;
}

void cTSObjectTypeList::ClearFilter(uint32_t filter)
{
    mFilters &= ~(1u << (filter & 31));
    mChanged = true;
}

bool cTSObjectTypeList::HasFilter(uint32_t filter)
{
    return FilterBit(filter);
}

void cTSObjectTypeList::ResetFilters()
{
    mFilters = 0;
    mNamePattern = "*";
    mChanged = true;
}

void cTSObjectTypeList::SetSortOrder(uint32_t order)
{
    mSortOrder = order;
    mChanged = true;
}

void cTSObjectTypeList::SetFileFilter(cITSObjectFileRef *file)
{
    mFileFilter = file;
    mChanged = true;
}

void cTSObjectTypeList::SetNamePattern(const char *pattern)
{
    mNamePattern = pattern;
    mChanged = true;
}

uint32_t cTSObjectTypeList::GetFilteredCount()
{
    Refilter();
    return static_cast<uint32_t>(mSelectors.size());
}

uint32_t cTSObjectTypeList::GetCount()
{
    return static_cast<uint32_t>(mSelectors.size());
}

cITSObjectSelector *cTSObjectTypeList::GetAt(int32_t index)
{
    if (index < 0 || static_cast<size_t>(index) >= mSelectors.size()) return nullptr;
    return mSelectors[index];
}

cITSObjectSelector *cTSObjectTypeList::FindByGUID(int32_t guid)
{
    for (cITSObjectSelector *selector : mSelectors) {
        if (selector->GetGUID() == guid) return selector;
    }
    return nullptr;
}

int32_t cTSObjectTypeList::FindIndexByGUID(int32_t guid)
{
    for (size_t i = 0; i < mSelectors.size(); ++i) {
        if (mSelectors[i]->GetGUID() == guid) return static_cast<int32_t>(i);
    }
    return -1;
}

void cTSObjectTypeList::Add(cITSObjectSelector *selector)
{
    if (std::find(mSelectors.begin(), mSelectors.end(), selector) != mSelectors.end()) return;
    if (selector->GetDefinition()->IsSingleTile()) {
        mSelectors.push_back(selector);
    } else {
        cITSObjectFolder *const folder = ObjectFolder();
        cITSObjectSelector *const lead = selector->GetMaster();
        mSelectors.push_back(lead);
        for (int32_t i = 0; void *const part = folder->FindNthMultitileMember(lead, i); ++i)
            mSelectors.push_back(static_cast<cITSObjectSelector *>(part));
    }
    Sort();
}

void cTSObjectTypeList::Remove(cITSObjectSelector *selector)
{
    if (selector->GetDefinition()->IsSingleTile()) {
        RemoveEntry(selector);
    } else {
        cITSObjectFolder *const folder = ObjectFolder();
        cITSObjectSelector *const lead = selector->GetMaster();
        RemoveEntry(lead);
        int32_t next = 0;
        for (void *part = folder->FindLeadContained(lead); part; part = folder->FindNthMultitileMember(lead, next++))
            RemoveEntry(static_cast<cITSObjectSelector *>(part));
    }
    Sort();
}

void cTSObjectTypeList::RemoveEntry(cITSObjectSelector *selector)
{
    const auto found = std::find(mSelectors.begin(), mSelectors.end(), selector);
    if (found != mSelectors.end()) mSelectors.erase(found);
}

void cTSObjectTypeList::Clear()
{
    mSelectors.clear();
}

bool cTSObjectTypeList::MatchesPattern(const char *name) const
{
    // ORIGINAL-BUG: (0x4ccb3e) after a mismatch behind a '*' the pattern starts again but the name does not step back, so a
    // name whose first try at the rest of the pattern overlaps the real match fails ("*aab" and "aaab").
    const char *pattern = mNamePattern.ToChar();
    const char *star = nullptr; // the last '*' passed
    for (;;) {
        bool anyRun = false;
        for (; *pattern == '*'; ++pattern) {
            star = pattern;
            anyRun = true;
        }
        if (!anyRun && Lowercase(*name) != Lowercase(*pattern)) {
            if (!star) return false;
            pattern = star + 1;
            anyRun = true;
        }
        if (anyRun) {
            for (; Lowercase(*name) != Lowercase(*pattern); ++name) {
                if (!*name) return false;
            }
        }
        if (!*name) return true; // both ended
        ++name;
        ++pattern;
    }
}

bool cTSObjectTypeList::PassesFilters(cITSObjectSelector *selector) const
{
    ifaces::cITSObjectDefinition *const definition = selector->GetDefinition();
    if (FilterBit(kOmitMultiTileLeads) && !definition->IsSingleTile() && definition->IsMultiTileLead()) return false;
    if (FilterBit(kOmitMultiTileParts) && !definition->IsSingleTile() && !definition->IsMultiTileLead()) return false;
    if (FilterBit(kPersonsOnly) && definition->GetField(kFieldType) != kTypePerson) return false;
    if (FilterBit(kOmitPersons) && definition->GetField(kFieldType) == kTypePerson) return false;
    if (FilterBit(kOmitType11) && definition->GetField(kFieldType) == kType11) return false;
    if (FilterBit(kWritableOnly) && !selector->GetSourceFileRef()->HasWritableSegment()) return false;
    return !mFileFilter || selector->GetSourceFileRef() == mFileFilter;
}

bool cTSObjectTypeList::PassesPattern(cITSObjectSelector *selector) const
{
    switch (mSortOrder) {
    case kDisplayName: {
        cRZString name;
        selector->GetDisplayName(&name);
        return MatchesPattern(name.ToChar());
    }
    case kFileName:
        return MatchesPattern(selector->GetMaster() ? selector->GetMaster()->GetNameText() : selector->GetNameText());
    case kCatalogName: {
        cRZString name;
        selector->CopyCatalogName(&name);
        return MatchesPattern(name.ToChar());
    }
    default:
        return true;
    }
}

void cTSObjectTypeList::Refilter()
{
    if (!mChanged) return;
    mChanged = false;
    mSelectors.clear();
    if (cITSObjectFolder *const folder = ObjectFolder()) {
        const int32_t count = folder->GetAllObjectCount();
        for (int32_t i = 0; i < count; ++i) {
            auto *const selector = static_cast<cITSObjectSelector *>(folder->GetObjectAt(i));
            if (PassesFilters(selector) && PassesPattern(selector)) mSelectors.push_back(selector);
        }
    }
    Sort();
}

void cTSObjectTypeList::Sort()
{
    if (mSelectors.size() <= 1) return;
    Order order;
    switch (mSortOrder) {
    case kDisplayName: order = &DisplayNameBefore; break;
    case kFileName: order = &FileNameBefore; break;
    case kCatalogName: order = &CatalogNameBefore; break;
    default: return;
    }
    std::sort(mSelectors.begin(), mSelectors.end(), order);
}

bool __cdecl cTSObjectTypeList::DisplayNameBefore(cITSObjectSelector *const &a, cITSObjectSelector *const &b)
{
    cRZString nameA, nameB;
    a->GetDisplayName(&nameA);
    b->GetDisplayName(&nameB);
    if (const int32_t names = nameA.CompareTo(nameB, false)) return names < 0;

    ifaces::cITSObjectDefinition *const definitionA = a->GetDefinition();
    ifaces::cITSObjectDefinition *const definitionB = b->GetDefinition();
    if (!definitionA->IsSingleTile() && !definitionB->IsSingleTile()) {
        const int32_t groupB = definitionB->GetField(kFieldMultiTileMasterId);
        if (const int32_t groups = definitionA->GetField(kFieldMultiTileMasterId) - groupB) return groups < 0;
        const bool leadB = definitionB->IsMultiTileLead();
        const bool leadA = definitionA->IsMultiTileLead();
        if (leadA != leadB) return leadB;
    }
    return CompareRecords(a, b) < 0;
}

bool __cdecl cTSObjectTypeList::FileNameBefore(cITSObjectSelector *const &a, cITSObjectSelector *const &b)
{
    ifaces::cITSObjectDefinition *const definitionA = a->GetDefinition();
    ifaces::cITSObjectDefinition *const definitionB = b->GetDefinition();
    cRZString nameA, nameB;
    if (cITSObjectSelector *const named = definitionA->IsSingleTile() ? a : a->GetMaster()) nameA = named->GetNameText();
    if (cITSObjectSelector *const named = definitionB->IsSingleTile() ? b : b->GetMaster()) nameB = named->GetNameText();
    if (const int32_t names = nameA.CompareTo(nameB, false)) return names < 0;
    return CompareRecords(a, b) < 0;
}

bool __cdecl cTSObjectTypeList::CatalogNameBefore(cITSObjectSelector *const &a, cITSObjectSelector *const &b)
{
    ifaces::cITSObjectDefinition *const definitionA = a->GetDefinition();
    ifaces::cITSObjectDefinition *const definitionB = b->GetDefinition();
    cRZString nameA, nameB;
    (definitionA->IsSingleTile() ? a : a->GetMaster())->CopyCatalogName(&nameA);
    (definitionB->IsSingleTile() ? b : b->GetMaster())->CopyCatalogName(&nameB);
    if (const int32_t names = nameA.CompareTo(nameB, false)) return names < 0;
    return CompareRecords(a, b) < 0;
}
