#include "ts/cTSInventory.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZVariant.h"
#include "ts/cTSNeighborhoodInternal.h"
#include "ts/cTSPersistDBSegmentT.h"

#include <new>

namespace {

constexpr uint32_t kUnknownInterface = 1;
constexpr uint32_t kSegmentInterface = 0x656b8f0c;    // cIGZPersistDBSegment
constexpr uint32_t kRecordOStreamInterface = 0xc51b11cb;
constexpr uint32_t kRecordIStreamInterface = 0x051b11bd;
constexpr uint32_t kRecordReadWrite = 3;             // OpenRecord's mode

constexpr uint32_t kStreamVersion = 0xbe;            // Write's; older streams carry no version of their own
constexpr size_t kMaxTokens = 0x7fff;
constexpr int16_t kMaxStack = 0x7fff;
constexpr uint16_t kMarkedForRemoval = 4;            // the token flag the matching tests skip and PurgeMarkedTokens removes

// An entry's properties: the stack count and the key.
constexpr int16_t kCountProperty = 0;
constexpr int16_t kKeyProperty = 1;

// Neighbourhood inventories before kStreamVersion could hold a token of this guid, dropped on load.
constexpr uint32_t kObsoleteNeighborhoodGuid = 0xef5079e1;

// The object id counter of a group: {kObjectIdCounterType, group, 0, 0}, the version (4) then the next id.
constexpr uint32_t kObjectIdCounterType = 0x0f9f0c21;
constexpr int32_t kObjectIdCounterVersion = 4;
constexpr int32_t kFirstObjectId = 1000;

// The resource types holding an object's records ({type, group, object id, resource}); the last also names the group's
// segment.
constexpr uint32_t kObjectResourceTypes[] = {0xaf74f8cd, 0xaf74f8e0, 0x4f6fd33d};
constexpr uint32_t kObjectDataType = 0x4f6fd33d;
constexpr uint32_t kWritableSegmentKind = 1;          // cITSPersistDBSegment::GetKind of a segment objects may move into

cIGZPersistDBSegment *FindGroupSegment(uint32_t type, uint32_t group)
{
    const cGZPersistResourceKey key = {type, group, 0, 0};
    void *segment = nullptr;
    nbhood::PersistSystem()->FindSegment(&key, kSegmentInterface, &segment);
    return static_cast<cIGZPersistDBSegment *>(segment);
}

// The same lookup into a reference held by the caller (released when `segment` goes).
void FindGroupSegment(uint32_t type, uint32_t group, cRZAutoRefCount<cIGZPersistDBSegment> &segment)
{
    const cGZPersistResourceKey key = {type, group, 0, 0};
    nbhood::PersistSystem()->FindSegment(&key, kSegmentInterface, segment.AsPPVoid());
}

bool IsObjectResource(const cGZPersistResourceKey &key, uint32_t objectId)
{
    if (key.instance != objectId)
        return false;
    for (uint32_t type : kObjectResourceTypes) {
        if (key.type == type)
            return true;
    }
    return false;
}

int16_t SaturatingAdd(int16_t a, int16_t b)
{
    const int32_t sum = a + b;
    return sum > kMaxStack ? kMaxStack : static_cast<int16_t>(sum);
}

} // namespace

// ---- construction and destruction ----

cTSInventory::cTSInventory()
{
    GZCOM()->GetClassObject(cTSInventoryToken::kClassId, cITSInventoryToken::kInterfaceId, mUnidentified10.AsPPVoid());
    mUnidentified10->AddProperty(0);
    mUnidentified10->AddProperty(0);
}

cTSInventory::~cTSInventory() noexcept
{
    mTokens.clear();
    mEntries.clear();
    mUnidentified10 = nullptr;
}

cITSInventory *cTSInventory::Create()
{
    return new (std::nothrow) cTSInventory;
}

cRZAutoRefCount<cITSInventoryToken> cTSInventory::NewToken()
{
    cRZAutoRefCount<cITSInventoryToken> token;
    GZCOM()->GetClassObject(cTSInventoryToken::kClassId, cITSInventoryToken::kInterfaceId, token.AsPPVoid());
    return token;
}

// ---- cIGZUnknown ----

bool cTSInventory::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kUnknownInterface:
    case kInterfaceId:
        *out = static_cast<cITSInventory *>(this);
        break;
    case kSerializableInterfaceId:
        *out = static_cast<cIGZSerializable *>(this);
        break;
    default:
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSInventory::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cIGZSerializable ----

bool cTSInventory::Write(ifaces::cIGZOStream *out)
{
    out->SetUint32(kStreamVersion);
    out->SetSint32(static_cast<int32_t>(mEntries.size()));
    for (const auto &entry : mEntries)
        entry->Write(out);
    out->SetSint32(static_cast<int32_t>(mTokens.size()));
    for (const auto &token : mTokens)
        token->Write(out);
    return out->GetError() == 0; // a byte: the output streams answer only the low one
}

// Tokens and entries whose object definition is missing are dropped; entries are given the count and key properties
// they lack.
bool cTSInventory::Read(ifaces::cIGZIStream *stream)
{
    cIGZIStream *in = As<cIGZIStream>(stream);
    ifaces::GscObjectDefTable *definitions = TSGlobals()->GetObjectDefTable();
    uint32_t version = *in->GetOwner()->AsUint32Ref();
    if (version >= kStreamVersion)
        in->GetUint32(&version);

    cRZAutoRefCount<cIGZUnknown> definition; // the last token's, held across both loops

    mEntries.clear();
    int32_t count = 0;
    in->GetSint32(&count);
    for (int32_t i = 0; i < count; ++i) {
        cRZAutoRefCount<cITSInventoryToken> token; // each token read is let go (if dropped) before the next
        GZCOM()->GetClassObject(cTSInventoryToken::kClassId, cITSInventoryToken::kInterfaceId, token.AsPPVoid());
        token->Read(stream);
        definition = static_cast<cIGZUnknown *>(definitions->FindRecord(token->GetGuid()));
        if (!definition)
            continue;
        const int16_t properties = static_cast<int16_t>(token->GetPropertyCount());
        if (properties < 1) {
            token->AddProperty(1); // a count of one
            token->AddProperty(0); // key 0
        } else if (properties < 2) {
            token->AddProperty(0);
        }
        mEntries.push_back(token);
    }

    mTokens.clear();
    in->GetSint32(&count);
    for (int32_t i = 0; i < count; ++i) {
        cRZAutoRefCount<cITSInventoryToken> token;
        GZCOM()->GetClassObject(cTSInventoryToken::kClassId, cITSInventoryToken::kInterfaceId, token.AsPPVoid());
        token->Read(stream);
        definition = static_cast<cIGZUnknown *>(definitions->FindRecord(token->GetGuid()));
        if (version < kStreamVersion && mOwnerKind == 0 && token->GetGuid() == kObsoleteNeighborhoodGuid)
            definition = nullptr; // dropped, and its definition let go at once
        else if (definition)
            mTokens.push_back(token);
    }

    SetTokensDirty(true);
    SetDirty(true);
    return static_cast<uint8_t>(in->GetError()) == 0; // the low byte alone, as the streams answer it
}

// ---- owner ----

void cTSInventory::SetOwner(uint16_t kind, uint16_t id)
{
    mOwnerKind = kind;
    mOwnerId = id;
}

// ---- tokens ----

void cTSInventory::DeleteObjectRecords(cITSInventoryToken *token)
{
    if (mGroup)
        TSGlobals()->GetObjectTable()->DeleteObjectRecords(token->GetObjectId(), mGroup, nullptr);
}

void cTSInventory::ClearTokens(bool deleteObjects)
{
    if (mGroup && deleteObjects) {
        for (const auto &token : mTokens) {
            if (token && token->GetObjectId() != 0) {
                // the object table is asked for per token deleted, before the token's id
                ifaces::GscObjectTable *objects = TSGlobals()->GetObjectTable();
                objects->DeleteObjectRecords(token->GetObjectId(), mGroup, nullptr);
            }
        }
    }
    mTokens.clear();
    SetTokensDirty(true);
}

void cTSInventory::ClearEntries()
{
    mEntries.clear();
    SetDirty(true);
}

int16_t cTSInventory::AddToken(cITSInventoryToken *token)
{
    mTokens.push_back(cRZAutoRefCount<cITSInventoryToken>(token));
    SetTokensDirty(true);
    return static_cast<int16_t>(mTokens.size() - 1);
}

int32_t cTSInventory::CreateToken(uint32_t guid, uint16_t flags, int16_t category)
{
    if (mTokens.size() >= kMaxTokens)
        return -1;
    cRZAutoRefCount<cITSInventoryToken> token = NewToken();
    token->SetGuid(guid);
    token->SetFlags(flags);
    token->SetCategory(category);
    mTokens.push_back(token);
    SetTokensDirty(true);
    return static_cast<int32_t>(mTokens.size() - 1);
}

bool cTSInventory::MatchesFlags(cITSInventoryToken *token, uint16_t value, uint16_t mask, int16_t category)
{
    const uint16_t flags = token->GetFlags();
    const bool flagsMatch = !(flags & kMarkedForRemoval) && static_cast<uint16_t>(value & mask) == (flags & mask);
    return flagsMatch && token->GetCategory() == category;
}

bool cTSInventory::MatchesGuidAndFlags::operator()(cITSInventoryToken *token) const
{
    return token->GetGuid() == guid &&
           MatchesFlags(token, static_cast<uint16_t>(value), static_cast<uint16_t>(mask), category);
}

bool cTSInventory::IsMarked::operator()(cITSInventoryToken *token) const
{
    return (token->GetFlags() & kMarkedForRemoval) != 0;
}

template <class Test> bool cTSInventory::RemoveTokensIf(Test test)
{
    bool removed = false;
    for (auto it = mTokens.begin(); it != mTokens.end();) {
        cITSInventoryToken *token = it->Get();
        if (token && test(token)) {
            removed = true;
            DeleteObjectRecords(token);
            it = mTokens.erase(it);
        } else {
            ++it;
        }
    }
    SetTokensDirty(true);
    return removed;
}

bool cTSInventory::RemoveTokensWithGuid(uint32_t guid) { return RemoveTokensIf(HasGuid{guid}); }

bool cTSInventory::RemoveTokens(uint32_t guid, int16_t value, int16_t mask, int16_t category)
{
    return RemoveTokensIf(MatchesGuidAndFlags{guid, value, mask, category});
}

bool cTSInventory::PurgeMarkedTokens() { return RemoveTokensIf(IsMarked{}); }

bool cTSInventory::RemoveTokenAt(int16_t index)
{
    if (!InRange(mTokens, index))
        return false;
    const auto it = mTokens.begin() + index;
    if (*it)
        DeleteObjectRecords(it->Get());
    mTokens.erase(it);
    SetTokensDirty(true);
    return true;
}

cTSInventory::Iterator cTSInventory::TokenAt(int16_t index)
{
    return InRange(mTokens, index) ? mTokens.begin() + index : mTokens.end();
}

// Moves the item at `from` to `to` (both in range) as a copy (CopyFrom: everything but the value).
bool cTSInventory::MoveToken(InventoryTokenList &list, int16_t from, int16_t to)
{
    cITSInventoryToken *original = list[from].Get();
    cRZAutoRefCount<cITSInventoryToken> copy = NewToken();
    copy->CopyFrom(original);
    list.erase(list.begin() + from);
    list.insert(list.begin() + to, copy);
    return true;
}

bool cTSInventory::MoveTokenUp(int16_t index)
{
    if (index == 0 || !InRange(mTokens, index))
        return false;
    MoveToken(mTokens, index, index - 1);
    SetTokensDirty(true);
    return true;
}

bool cTSInventory::MoveTokenDown(int16_t index)
{
    // The original's unsigned test (index >= size - 1) lets any index but -1 through on an empty list and then reads
    // past the end; refused here.
    if (index < 0 || static_cast<size_t>(index) + 1 >= mTokens.size())
        return false;
    MoveToken(mTokens, index, index + 1);
    SetTokensDirty(true);
    return true;
}

// Forwards from `start` (clamped to 0), or backwards from two before `start` (from the last when `start - 1` is out of
// range).
template <class Test> cTSInventory::Iterator cTSInventory::FindTokenFrom(int16_t start, bool backwards, Test test)
{
    if (backwards) {
        const int16_t from = static_cast<int16_t>(start - 1);
        size_t i = InRange(mTokens, from) ? static_cast<size_t>(from) : mTokens.size();
        while (i > 0) {
            --i;
            if (test(mTokens[i].Get()))
                return mTokens.begin() + i;
        }
        return mTokens.end();
    }
    for (auto it = TokenAt(start < 0 ? 0 : start); it != mTokens.end(); ++it) {
        if (test(it->Get()))
            return it;
    }
    return mTokens.end();
}

cTSInventory::Iterator cTSInventory::FindTokenByFlags(int16_t start, uint16_t value, uint16_t mask, bool backwards,
                                                      int16_t category)
{
    return FindTokenFrom(start, backwards,
                         [&](cITSInventoryToken *token) { return MatchesFlags(token, value, mask, category); });
}

cTSInventory::Iterator cTSInventory::FindToken(uint32_t guid, int16_t start, uint16_t value, uint16_t mask,
                                               bool backwards, int16_t category)
{
    return FindTokenFrom(start, backwards, [&](cITSInventoryToken *token) {
        const uint32_t tokenGuid = token->GetGuid();
        return MatchesFlags(token, value, mask, category) && tokenGuid == guid;
    });
}

cITSInventoryToken *cTSInventory::FindTokenIf(cITSInventoryTokenFilter *filter)
{
    for (const auto &token : mTokens) {
        if (filter->Accept(token.Get()))
            return token.Get();
    }
    return nullptr;
}

cITSInventoryToken *cTSInventory::GetTokenAt(int16_t index)
{
    return InRange(mTokens, index) ? mTokens[index].Get() : nullptr;
}

int32_t cTSInventory::CountTokens(uint16_t value, uint16_t mask, int16_t category)
{
    int32_t count = 0;
    for (const auto &token : mTokens) {
        if (MatchesFlags(token.Get(), value, mask, category))
            ++count;
    }
    return count;
}

// ---- entries ----

void cTSInventory::AddToStack(cITSInventoryToken *entry, int16_t count)
{
    const int16_t old = static_cast<int16_t>(entry->GetProperty(kCountProperty));
    entry->SetProperty(kCountProperty, SaturatingAdd(old, count));
}

bool cTSInventory::AddEntry(cITSInventoryToken *entry)
{
    if (entry->GetPropertyCount() != 2)
        return false;
    const int16_t count = static_cast<int16_t>(entry->GetProperty(kCountProperty));
    if (count <= 0)
        return false;
    const Iterator stack = FindEntry(entry->GetGuid(), entry->GetProperty(kKeyProperty));
    if (stack == mEntries.end())
        mEntries.push_back(cRZAutoRefCount<cITSInventoryToken>(entry));
    else
        AddToStack(stack->Get(), count);
    SetDirty(true);
    return true;
}

bool cTSInventory::AddEntryCount(uint32_t guid, uint16_t key, uint16_t flags, int16_t count)
{
    if (count < 1)
        return false;
    const Iterator stack = FindEntry(guid, key);
    if (stack == mEntries.end()) {
        cRZAutoRefCount<cITSInventoryToken> entry = NewToken();
        entry->SetGuid(guid);
        entry->SetFlags(flags);
        entry->AddProperty(count);
        entry->AddProperty(static_cast<int16_t>(key));
        mEntries.push_back(entry);
    } else {
        AddToStack(stack->Get(), count);
    }
    SetDirty(true);
    return true;
}

bool cTSInventory::RemoveEntryCount(uint32_t guid, uint16_t key, int16_t count)
{
    if (count <= 0)
        return false;
    const Iterator stack = FindEntry(guid, key);
    if (stack == mEntries.end())
        return false;
    const int16_t old = static_cast<int16_t>((*stack)->GetProperty(kCountProperty));
    const int16_t remaining = old > count ? static_cast<int16_t>(old - count) : 0;
    if (remaining == 0)
        mEntries.erase(stack);
    else
        (*stack)->SetProperty(kCountProperty, remaining);
    SetDirty(true);
    return true;
}

bool cTSInventory::RemoveEntry(uint32_t guid, uint16_t key)
{
    const Iterator stack = FindEntry(guid, key);
    if (stack == mEntries.end())
        return false;
    mEntries.erase(stack);
    SetDirty(true);
    return true;
}

bool cTSInventory::RemoveEntryAt(int16_t index)
{
    if (!InRange(mEntries, index))
        return false;
    mEntries.erase(mEntries.begin() + index);
    SetDirty(true);
    return true;
}

cTSInventory::Iterator cTSInventory::FindEntry(uint32_t guid, uint16_t key)
{
    for (auto it = mEntries.begin(); it != mEntries.end(); ++it) {
        if ((*it)->GetGuid() == guid && (*it)->GetProperty(kKeyProperty) == key)
            return it;
    }
    return mEntries.end();
}

// The first entry of `key` after index `after` (from the first when `after` is negative). The original walks with
// `!= end`, so an `after` past the end runs off the list; callers pass one in range, and ours stops at the end.
cTSInventory::Iterator cTSInventory::FindEntryByKey(int32_t key, int16_t after)
{
    for (size_t i = after < 0 ? 0 : after + 1; i < mEntries.size(); ++i) {
        if (static_cast<int16_t>(mEntries[i]->GetProperty(kKeyProperty)) == key)
            return mEntries.begin() + i;
    }
    return mEntries.end();
}

cTSInventory::Iterator cTSInventory::EntryAt(int16_t index)
{
    return InRange(mEntries, index) ? mEntries.begin() + index : mEntries.end();
}

bool cTSInventory::MoveEntryUp(int16_t index)
{
    if (index == 0 || !InRange(mEntries, index))
        return false;
    MoveToken(mEntries, index, index - 1);
    SetDirty(true);
    return true;
}

bool cTSInventory::MoveEntryDown(int16_t index)
{
    // The original's unsigned test (index >= size - 1) lets any index but -1 through on an empty list and then reads
    // past the end; refused here.
    if (index < 0 || static_cast<size_t>(index) + 1 >= mEntries.size())
        return false;
    MoveToken(mEntries, index, index + 1);
    SetDirty(true);
    return true;
}

// ---- objects ----

int32_t cTSInventory::ReserveObjectIds(int32_t count, uint32_t group, cIGZPersistDBSegment *segment)
{
    const cGZPersistResourceKey key = {kObjectIdCounterType, group, 0, 0};
    if (!segment) {
        segment = FindGroupSegment(kObjectIdCounterType, group);
        if (!segment)
            return 0;
        segment->Release(); // FindSegment's reference: the persist system keeps its segments alive
    }

    int32_t next = 0;
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (!segment->TestForRecord(key)) {
        // ORIGINAL-BUG: a new counter starts at kFirstObjectId whatever `count` asks to reserve.
        if (segment->CreateNewRecord(key, record.AsOut())) {
            cRZAutoRefCount<cIGZOStream> out;
            if (record->QueryInterface(kRecordOStreamInterface, out.AsPPVoid())) {
                next = kFirstObjectId;
                out->SetSint32(kObjectIdCounterVersion);
                out->SetSint32(next);
            }
            segment->CloseRecord(record.Get());
            segment->Flush();
        }
        return next;
    }

    if (!segment->OpenRecord(key, record.AsOut(), kRecordReadWrite))
        return 0;
    cRZAutoRefCount<cIGZIStream> in;
    if (record->QueryInterface(kRecordIStreamInterface, in.AsPPVoid())) {
        int32_t version = 0;
        in->GetSint32(&version);
        in->GetSint32(&next);
    }
    cRZAutoRefCount<cIGZOStream> out;
    if (count) {
        next += count;
        record->SeekAbsolute(0);
        if (record->QueryInterface(kRecordOStreamInterface, out.AsPPVoid())) {
            out->SetSint32(kObjectIdCounterVersion);
            out->SetSint32(next);
        }
    }
    segment->CloseRecord(record.Get());
    segment->Flush();
    record = nullptr; // let go before the streams
    return next;
}

// Clears the object ids of tokens whose object has no record in the group (`missing`) or is already in `knownIds`
// (`duplicates`), adds the rest to `knownIds`, and moves the group's id counter past the largest id
// (`reserved`: how far).
void cTSInventory::ValidateTokens(KnownResourceIds *knownIds, int32_t *duplicates, int32_t *missing, int32_t *reserved)
{
    if (!mGroup)
        return;
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    FindGroupSegment(kObjectDataType, mGroup, segment);
    if (!segment)
        return;

    uint32_t largest = 0;
    for (const auto &token : mTokens) {
        if (!token)
            continue;
        const uint32_t id = token->GetObjectId();
        if (id == 0)
            continue;
        const cGZPersistResourceKey key = {kObjectDataType, mGroup, id, 0};
        if (!segment->TestForRecord(key)) {
            token->SetObjectId(0);
            if (missing)
                ++*missing;
        } else if (knownIds->find(static_cast<int32_t>(id)) != knownIds->end()) {
            token->SetObjectId(0);
            if (duplicates)
                ++*duplicates;
        } else {
            if (id > largest)
                largest = id;
            knownIds->insert(static_cast<int32_t>(id));
        }
    }

    if (largest) {
        const int32_t next = ReserveObjectIds(0, mGroup, segment.Get());
        if (next < static_cast<int32_t>(largest)) {
            const int32_t skipped = static_cast<int32_t>(largest) - next;
            ReserveObjectIds(skipped, mGroup, segment.Get());
            if (reserved)
                *reserved = skipped;
        }
    }
}

// Copies token `index` of `from` into this inventory. With `moveObject`, the object's records are copied from `from`'s
// group into this one under a newly reserved id (the copies are deleted again if one fails); the source records stay.
bool cTSInventory::TransferToken(cITSInventory *from, int16_t index, bool copyProperties, bool moveObject)
{
    const Iterator it = from->TokenAt(index);
    if (it == from->TokensEnd())
        return false;
    const cRZAutoRefCount<cITSInventoryToken> source = *it;
    if (!source || mTokens.size() >= kMaxTokens)
        return false;

    cRZAutoRefCount<cITSInventoryToken> token = NewToken();
    token->SetGuid(source->GetGuid());
    token->SetFlags(source->GetFlags());
    token->SetCategory(source->GetCategory());
    token->SetValue(static_cast<int16_t>(source->GetValue()));
    if (copyProperties) {
        for (auto property = source->PropertiesBegin(); property != source->PropertiesEnd(); ++property)
            token->AddProperty(*property);
    }

    if (moveObject && source->GetObjectId() != 0) {
        // The segments are let go before the token joins the list.
        if (!mGroup)
            return false;
        cRZAutoRefCount<cIGZPersistDBSegment> target;
        FindGroupSegment(kObjectDataType, mGroup, target);
        if (!target || !target->IsWritable())
            return false;
        cRZAutoRefCount<cITSPersistDBSegment> typed;
        if (target->QueryInterface(cITSPersistDBSegment::kIid, typed.AsPPVoid()) &&
            typed->GetKind() != kWritableSegmentKind)
            return false;
        cRZAutoRefCount<cIGZPersistDBSegment> origin;
        FindGroupSegment(kObjectDataType, from->GetOwnerGroup(), origin);
        if (!origin)
            return false;

        const uint32_t oldId = source->GetObjectId();
        const uint32_t newId = static_cast<uint32_t>(ReserveObjectIds(1, mGroup, target.Get()));
        cIGZPersistResourceKeyList copied;
        cIGZPersistResourceKeyList keys;
        origin->GetResourceKeyList(&keys, nullptr);
        for (const cGZPersistResourceKey &key : keys) {
            if (!IsObjectResource(key, oldId))
                continue;
            const cGZPersistResourceKey newKey = {key.type, mGroup, newId, key.resource};
            // ORIGINAL-BUG: 0x4e91f0 clears the way for the copy in the source segment, not the target.
            if (origin->TestForRecord(newKey))
                origin->DeleteRecord(newKey);
            if (!nbhood::PersistSystem()->CopyRecord(&key, As<ifaces::cIGZPersistDBSegment>(origin.Get()), &newKey,
                                                     As<ifaces::cIGZPersistDBSegment>(target.Get()))) {
                for (const cGZPersistResourceKey &done : copied)
                    target->DeleteRecord(done);
                return false;
            }
            copied.push_back(newKey);
        }
        token->SetObjectId(newId);
        target->Flush();
    }

    mTokens.push_back(token);
    SetTokensDirty(true);
    return true;
}

// Adds the stack at `index` of `from` to this inventory's (the source keeps it).
bool cTSInventory::MergeEntryFrom(cITSInventory *from, int16_t index)
{
    const Iterator it = from->EntryAt(index);
    if (it == from->EntriesEnd())
        return false;
    cITSInventoryToken *source = it->Get();
    if (!source)
        return false;
    const int16_t count = static_cast<int16_t>(source->GetProperty(kCountProperty));
    if (count > 0) {
        const uint16_t key = source->GetProperty(kKeyProperty);
        const Iterator stack = FindEntry(source->GetGuid(), key);
        if (stack == mEntries.end()) {
            cRZAutoRefCount<cITSInventoryToken> entry = NewToken();
            entry->SetGuid(source->GetGuid());
            entry->SetFlags(source->GetFlags());
            entry->SetCategory(source->GetCategory());
            entry->AddProperty(count);
            entry->AddProperty(static_cast<int16_t>(key));
            mEntries.push_back(entry);
        } else {
            AddToStack(stack->Get(), count);
        }
        SetDirty(true);
    }
    return true;
}

// ---- adapters (the RVA hooks) ----

using Adapters = cTSInventoryAdapters;

Adapters::Self *__fastcall Adapters::Construct(Self *memory, void *) { return ::new (memory) Self; }

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

bool __fastcall Adapters::Write(Self *self, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Write(stream);
}

bool __fastcall Adapters::Read(Self *self, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Read(stream);
}

uint32_t __fastcall Adapters::GetGZCLSID(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetGZCLSID();
}

void __fastcall Adapters::SetOwner(Self *self, void *, uint16_t kind, uint16_t id)
{
    [[msvc::forceinline_calls]] self->Self::SetOwner(kind, id);
}

void __fastcall Adapters::ClearTokens(Self *self, void *, bool deleteObjects)
{
    [[msvc::forceinline_calls]] self->Self::ClearTokens(deleteObjects);
}

void __fastcall Adapters::ClearEntries(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::ClearEntries();
}

int16_t __fastcall Adapters::AddToken(Self *self, void *, Token *token)
{
    [[msvc::forceinline_calls]] return self->Self::AddToken(token);
}

int32_t __fastcall Adapters::CreateToken(Self *self, void *, uint32_t guid, uint16_t flags, int16_t category)
{
    [[msvc::forceinline_calls]] return self->Self::CreateToken(guid, flags, category);
}

bool __fastcall Adapters::RemoveTokens(Self *self, void *, uint32_t guid, int16_t value, int16_t mask, int16_t category)
{
    [[msvc::forceinline_calls]] return self->Self::RemoveTokens(guid, value, mask, category);
}

bool __fastcall Adapters::PurgeMarkedTokens(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::PurgeMarkedTokens();
}

bool __fastcall Adapters::RemoveTokenAt(Self *self, void *, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::RemoveTokenAt(index);
}

Adapters::Iterator *__fastcall Adapters::TokenAt(Self *self, void *, Iterator *out, int16_t index)
{
    [[msvc::forceinline_calls]] *out = self->Self::TokenAt(index);
    return out;
}

bool __fastcall Adapters::MoveTokenUp(Self *self, void *, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::MoveTokenUp(index);
}

bool __fastcall Adapters::MoveTokenDown(Self *self, void *, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::MoveTokenDown(index);
}

Adapters::Iterator *__fastcall Adapters::FindTokenByFlags(Self *self, void *, Iterator *out, int16_t start, uint16_t value,
                                                          uint16_t mask, bool backwards, int16_t category)
{
    [[msvc::forceinline_calls]] *out = self->Self::FindTokenByFlags(start, value, mask, backwards, category);
    return out;
}

Adapters::Iterator *__fastcall Adapters::FindToken(Self *self, void *, Iterator *out, uint32_t guid, int16_t start,
                                                   uint16_t value, uint16_t mask, bool backwards, int16_t category)
{
    [[msvc::forceinline_calls]] *out = self->Self::FindToken(guid, start, value, mask, backwards, category);
    return out;
}

Adapters::Token *__fastcall Adapters::FindTokenIf(Self *self, void *, cITSInventoryTokenFilter *filter)
{
    [[msvc::forceinline_calls]] return self->Self::FindTokenIf(filter);
}

Adapters::Token *__fastcall Adapters::GetTokenAt(Self *self, void *, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetTokenAt(index);
}

Adapters::Iterator *__fastcall Adapters::TokensEnd(Self *self, void *, Iterator *out)
{
    [[msvc::forceinline_calls]] *out = self->Self::TokensEnd();
    return out;
}

int32_t __fastcall Adapters::CountTokens(Self *self, void *, uint16_t value, uint16_t mask, int16_t category)
{
    [[msvc::forceinline_calls]] return self->Self::CountTokens(value, mask, category);
}

bool __fastcall Adapters::AddEntry(Self *self, void *, Token *entry)
{
    [[msvc::forceinline_calls]] return self->Self::AddEntry(entry);
}

bool __fastcall Adapters::AddEntryCount(Self *self, void *, uint32_t guid, uint16_t key, uint16_t flags, int16_t count)
{
    [[msvc::forceinline_calls]] return self->Self::AddEntryCount(guid, key, flags, count);
}

bool __fastcall Adapters::RemoveEntryCount(Self *self, void *, uint32_t guid, uint16_t key, int16_t count)
{
    [[msvc::forceinline_calls]] return self->Self::RemoveEntryCount(guid, key, count);
}

bool __fastcall Adapters::RemoveEntry(Self *self, void *, uint32_t guid, uint16_t key)
{
    [[msvc::forceinline_calls]] return self->Self::RemoveEntry(guid, key);
}

bool __fastcall Adapters::RemoveEntryAt(Self *self, void *, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::RemoveEntryAt(index);
}

Adapters::Iterator *__fastcall Adapters::FindEntry(Self *self, void *, Iterator *out, uint32_t guid, uint16_t key)
{
    [[msvc::forceinline_calls]] *out = self->Self::FindEntry(guid, key);
    return out;
}

Adapters::Iterator *__fastcall Adapters::FindEntryByKey(Self *self, void *, Iterator *out, int32_t key, int16_t after)
{
    [[msvc::forceinline_calls]] *out = self->Self::FindEntryByKey(key, after);
    return out;
}

Adapters::Iterator *__fastcall Adapters::EntryAt(Self *self, void *, Iterator *out, int16_t index)
{
    [[msvc::forceinline_calls]] *out = self->Self::EntryAt(index);
    return out;
}

bool __fastcall Adapters::MoveEntryUp(Self *self, void *, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::MoveEntryUp(index);
}

bool __fastcall Adapters::MoveEntryDown(Self *self, void *, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::MoveEntryDown(index);
}

Adapters::Iterator *__fastcall Adapters::EntriesBegin(Self *self, void *, Iterator *out)
{
    [[msvc::forceinline_calls]] *out = self->Self::EntriesBegin();
    return out;
}

Adapters::Iterator *__fastcall Adapters::EntriesEnd(Self *self, void *, Iterator *out)
{
    [[msvc::forceinline_calls]] *out = self->Self::EntriesEnd();
    return out;
}

void __fastcall Adapters::ValidateTokens(Self *self, void *, KnownResourceIds *knownIds, int32_t *duplicates,
                                         int32_t *missing, int32_t *reserved)
{
    [[msvc::forceinline_calls]] self->Self::ValidateTokens(knownIds, duplicates, missing, reserved);
}

bool __fastcall Adapters::TransferToken(Self *self, void *, cITSInventory *from, int16_t index, bool copyProperties,
                                        bool moveObject)
{
    [[msvc::forceinline_calls]] return self->Self::TransferToken(from, index, copyProperties, moveObject);
}

bool __fastcall Adapters::MergeEntryFrom(Self *self, void *, cITSInventory *from, int16_t index)
{
    [[msvc::forceinline_calls]] return self->Self::MergeEntryFrom(from, index);
}

bool __fastcall Adapters::RemoveTokensWithGuidIf(Self *self, void *, Self::HasGuid test)
{
    return self->RemoveTokensIf(test);
}

bool __fastcall Adapters::RemoveMatchingTokensIf(Self *self, void *, Self::MatchesGuidAndFlags test)
{
    return self->RemoveTokensIf(test);
}

bool __fastcall Adapters::RemoveMarkedTokensIf(Self *self, void *, Self::IsMarked test)
{
    return self->RemoveTokensIf(test);
}

void __fastcall Adapters::DeleteObjectRecords(Self *self, void *, Token *token) { self->DeleteObjectRecords(token); }
