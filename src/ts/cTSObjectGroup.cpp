// cTSObjectGroup (lane 261218za): standalone-shape implementation (/O2).
#include "ts/cTSObjectGroup.h"

#include <new>

// 0x5499b0 (42 B): zero-initialises refcount and member vector.
cTSObjectGroup::cTSObjectGroup() = default;

// 0x5499e0 (110 B, slot 9 deleting dtor): destroys mMembers and frees self when flags & 1.
cTSObjectGroup::~cTSObjectGroup() = default;

cTSObjectGroup *__fastcall cTSObjectGroupAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSObjectGroup;
}

// 0x549aa0 (37 B, slot 0): accepts cIGZUnknown (1) and cITSObjectGroup (0xec0da1c2).
bool cTSObjectGroup::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cITSObjectGroup::kInterfaceId) return false;
    *out = this;
    AddRef();
    return true;
}

// Slot 1 (folded 0x148fb0): increments refcount.
uint32_t cTSObjectGroup::AddRef() { return ++mRefCount; }

// Slot 2 (folded 0x153f50): decrements refcount; deletes this on zero.
uint32_t cTSObjectGroup::Release()
{
    const uint32_t refs = --mRefCount;
    if (refs == 0) {
        delete this;
        return 0;
    }
    return refs;
}

// 0x549b80 (73 B, slot 3): writes member count (int32) and each member ID (int16) to stream; returns !stream->GetError().
bool cTSObjectGroup::Save(cIGZOStream *stream)
{
    const int32_t count = GetMemberCount();
    stream->SetSint32(count);
    for (int32_t i = 0; i < count; ++i) {
        stream->SetSint16(mMembers[static_cast<size_t>(i)]);
    }
    // Original 0x549bbf tests al only (test al, al; sete al).
    return static_cast<uint8_t>(stream->GetError()) == 0;
}

// 0x549ad0 (108 B, slot 4): reads count (int32) and appends count member IDs (int16) from stream; returns !stream->GetError().
bool cTSObjectGroup::Load(cIGZIStream *stream)
{
    int32_t count = 0;
    stream->GetSint32(&count);
    for (int32_t i = 0; i < count; ++i) {
        int16_t id = 0;
        stream->GetSint16(&id);
        mMembers.push_back(id);
    }
    // Original 0x549b31 tests al only (test al, al; sete al).
    return static_cast<uint8_t>(stream->GetError()) == 0;
}

// 0x549a50 (40 B, slot 5): appends objectId to mMembers.
void cTSObjectGroup::AddMember(int16_t objectId) { mMembers.push_back(objectId); }

// 0x549b40 (60 B, slot 6): removes the first occurrence of objectId from mMembers.
void cTSObjectGroup::RemoveMember(int16_t objectId)
{
    for (auto it = mMembers.begin(); it != mMembers.end(); ++it) {
        if (*it == objectId) {
            mMembers.erase(it);
            return;
        }
    }
}

// 0x549a90 (14 B, slot 7): returns mMembers[index].
int16_t cTSObjectGroup::GetMemberId(uint32_t index) { return mMembers[index]; }

// 0x549a80 (9 B, slot 8): returns member count.
int32_t cTSObjectGroup::GetMemberCount() { return static_cast<int32_t>(mMembers.size()); }
