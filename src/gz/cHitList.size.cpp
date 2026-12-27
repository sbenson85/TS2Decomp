// cHitList: see cHitList.h.
#include "gz/cHitList.h"

#include "gz/cHitTrackPlayerServices.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cRZAutoRefCount.h"

#include <cstring>
#include <initializer_list>
#include <iterator>
#include <new>
#include <vector>

namespace {

constexpr uint32_t kSerialRecordIid = 0xc56b8f08; // cIGZPersistDBSerialRecord

// The resource: a version and a count (which reading ignores: the size tells it), then the ids.
constexpr uint32_t kVersion32BitIds = 1;
constexpr uint32_t kVersion64BitIds = 0x38;
struct ResourceHeader {
    uint32_t mVersion;
    uint32_t mCount;
};

template <class Id> void AppendIds(cHitList::SoundList &sounds, const std::vector<char> &data)
{
    const size_t count = (data.size() - sizeof(ResourceHeader)) / sizeof(Id);
    for (size_t i = 0; i < count; ++i) {
        Id id;
        std::memcpy(&id, data.data() + sizeof(ResourceHeader) + i * sizeof(Id), sizeof(Id));
        sounds.push_back(id);
    }
}

uint64_t SoundId(uint32_t low, uint32_t high)
{
    return uint64_t(high) << 32 | low;
}

// Moves the oldest sound of `from` to the end of `to`, and returns it.
uint64_t MoveFront(cHitList::SoundList &from, cHitList::SoundList &to)
{
    const uint64_t id = from.front();
    from.pop_front();
    to.push_back(id);
    return id;
}

} // namespace

void cHitList::CheckLayout()
{
    static_assert(offsetof(cHitList, mRefCount) == 4);
    static_assert(offsetof(cHitList, mSounds) == 8);
    static_assert(offsetof(cHitList, mHistory) == 0x10);
    static_assert(offsetof(cHitList, mHistoryLimit) == 0x18);
    static_assert(offsetof(cHitList, mLimitSet) == 0x1c);
}

cIHitList *__cdecl cHitList::Create()
{
    return new cHitList;
}

cHitList::cHitList()
{
    ++ts2_rva_10faec0;
}

cHitList::~cHitList()
{
    --ts2_rva_10faec0;
}

bool cHitList::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 0x00000001 && riid != kIid) return false;
    *out = static_cast<cIHitList *>(this);
    AddRef();
    return true;
}

uint32_t cHitList::Release()
{
    if (mRefCount > 1) return static_cast<uint32_t>(--mRefCount);
    delete this;
    return 0;
}

void cHitList::UpdateHistoryLimit()
{
    if (!mLimitSet) mHistoryLimit = static_cast<int32_t>((mHistory.size() + mSounds.size()) / 2);
}

bool cHitList::Add(uint32_t idLow, uint32_t idHigh)
{
    mSounds.push_back(SoundId(idLow, idHigh));
    UpdateHistoryLimit();
    return true;
}

bool cHitList::Remove(uint32_t idLow, uint32_t idHigh)
{
    const uint64_t id = SoundId(idLow, idHigh);
    mSounds.remove(id);
    mHistory.remove(id);
    UpdateHistoryLimit();
    return true;
}

bool cHitList::Clear()
{
    mSounds.clear();
    mHistory.clear();
    return true;
}

bool cHitList::SetCriterion(uint32_t criterion)
{
    mHistoryLimit = static_cast<int32_t>(criterion);
    mLimitSet = true;
    return true;
}

uint32_t cHitList::RandomIndex(uint32_t count)
{
    cIHitMan *const hitMan = GetCachedHitMan();
    return hitMan ? hitMan->Random(static_cast<int32_t>(count), 0) : 0;
}

uint64_t cHitList::Choose()
{
    if (mSounds.empty()) return MoveFront(mHistory, mHistory);

    const auto chosen = std::next(mSounds.begin(), static_cast<ptrdiff_t>(RandomIndex(static_cast<uint32_t>(mSounds.size()))));
    const uint64_t id = *chosen;
    mSounds.erase(chosen);
    mHistory.push_back(id);
    while (static_cast<int32_t>(mHistory.size()) > mHistoryLimit) MoveFront(mHistory, mSounds);
    return id;
}

int32_t cHitList::GetCount()
{
    return static_cast<int32_t>(mHistory.size() + mSounds.size());
}

// ORIGINAL-BUG: tells whether there is a sound at the index, but never hands out its id (0xb378a4 writes neither): a script's
// SmartIndex goes on with whatever its caller had there.
bool cHitList::GetAt(int32_t index, uint32_t *, uint32_t *)
{
    return static_cast<uint32_t>(index) < mSounds.size() || static_cast<uint32_t>(index) < static_cast<uint32_t>(GetCount());
}

cHitList::Place cHitList::Find(uint32_t index)
{
    if (index < mSounds.size()) return {&mSounds, std::next(mSounds.begin(), static_cast<ptrdiff_t>(index))};
    if (index >= static_cast<uint32_t>(GetCount())) return {};
    return {&mHistory, std::next(mHistory.begin(), static_cast<ptrdiff_t>(index - mSounds.size()))};
}

bool cHitList::SetAt(int32_t index, uint32_t idLow, uint32_t idHigh)
{
    const Place place = Find(static_cast<uint32_t>(index));
    if (!place.mList) return false;
    *place.mAt = SoundId(idLow, idHigh);
    return true;
}

bool cHitList::RemoveAt(int32_t index)
{
    const Place place = Find(static_cast<uint32_t>(index));
    if (!place.mList) return false;
    place.mList->erase(place.mAt);
    return true;
}

bool cHitList::Read(cIGZUnknown *record, uint32_t, uint32_t)
{
    cRZAutoRefCount<cIGZPersistDBSerialRecord> stream;
    record->QueryInterface(kSerialRecordIid, stream.AsPPVoid());
    if (!stream) return false;

    const uint32_t size = stream->GetSize();
    std::vector<char> data(size);
    stream->GetFieldVoid(data.data(), size);
    uint32_t version;
    std::memcpy(&version, data.data(), sizeof(version));
    if (version == kVersion32BitIds) AppendIds<uint32_t>(mSounds, data);
    else if (version == kVersion64BitIds) AppendIds<uint64_t>(mSounds, data);
    SetCriterion(static_cast<uint32_t>(mSounds.size() / 3 + 1));
    return true;
}

// Each list is turned once round, which leaves it as it was.
bool cHitList::Write(cIGZOStream *stream, uint32_t, uint32_t)
{
    stream->SetUint32(kVersion64BitIds);
    stream->SetUint32(static_cast<uint32_t>(mSounds.size() + mHistory.size()));
    for (const SoundList *list : {&mSounds, &mHistory})
        for (const uint64_t id : *list) {
            stream->SetUint32(static_cast<uint32_t>(id));
            stream->SetUint32(static_cast<uint32_t>(id >> 32));
        }
    return true;
}

// ---- the game's entry points ----

cHitList *__fastcall cHitListAdapters::Construct(void *memory, void *)
{
    return new (memory) cHitList;
}

void __fastcall cHitListAdapters::Destruct(cHitList *list, void *)
{
    list->cHitList::~cHitList();
}

cHitList *__fastcall cHitListAdapters::DeletingDestructor(cHitList *list, void *, uint32_t flags)
{
    list->cHitList::~cHitList();
    if (flags & 1) ::operator delete(list, sizeof(cHitList));
    return list;
}

uint32_t __fastcall cHitListAdapters::RandomIndex(cHitList *list, void *, uint32_t count)
{
    return list->RandomIndex(count);
}

bool __fastcall cHitListAdapters::QueryInterface(cHitList *list, void *, uint32_t riid, void **out)
{
    return list->cHitList::QueryInterface(riid, out);
}

uint32_t __fastcall cHitListAdapters::Release(cHitList *list, void *)
{
    return list->cHitList::Release();
}

bool __fastcall cHitListAdapters::Add(cHitList *list, void *, uint32_t idLow, uint32_t idHigh)
{
    return list->cHitList::Add(idLow, idHigh);
}

bool __fastcall cHitListAdapters::Remove(cHitList *list, void *, uint32_t idLow, uint32_t idHigh)
{
    return list->cHitList::Remove(idLow, idHigh);
}

bool __fastcall cHitListAdapters::Clear(cHitList *list, void *)
{
    return list->cHitList::Clear();
}

bool __fastcall cHitListAdapters::SetCriterion(cHitList *list, void *, uint32_t criterion)
{
    return list->cHitList::SetCriterion(criterion);
}

uint64_t __fastcall cHitListAdapters::Choose(cHitList *list, void *)
{
    return list->cHitList::Choose();
}

int32_t __fastcall cHitListAdapters::GetCount(cHitList *list, void *)
{
    return list->cHitList::GetCount();
}

bool __fastcall cHitListAdapters::GetAt(cHitList *list, void *, int32_t index, uint32_t *idLow, uint32_t *idHigh)
{
    return list->cHitList::GetAt(index, idLow, idHigh);
}

bool __fastcall cHitListAdapters::SetAt(cHitList *list, void *, int32_t index, uint32_t idLow, uint32_t idHigh)
{
    return list->cHitList::SetAt(index, idLow, idHigh);
}

bool __fastcall cHitListAdapters::RemoveAt(cHitList *list, void *, int32_t index)
{
    return list->cHitList::RemoveAt(index);
}

bool __fastcall cHitListAdapters::Read(cHitList *list, void *, cIGZUnknown *record, uint32_t b, uint32_t c)
{
    return list->cHitList::Read(record, b, c);
}

bool __fastcall cHitListAdapters::Write(cHitList *list, void *, cIGZOStream *stream, uint32_t b, uint32_t c)
{
    return list->cHitList::Write(stream, b, c);
}
