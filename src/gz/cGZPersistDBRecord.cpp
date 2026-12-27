#include "gz/cGZPersistDBRecord.h"

#include "game/vtable.h"
#include "ifaces/cIGZPersistDBSegment.h"

// Ours: the compiler's table and destructor, under C names the header, the vtable pairs and the hook table use.
#pragma comment(linker, "/alternatename:_ts2_cGZPersistDBRecord_vftable=??_7cGZPersistDBRecord@@6B@")
#pragma comment(linker, "/alternatename:_cGZPersistDBRecord_Destructor=??1cGZPersistDBRecord@@UAE@XZ")

cGZPersistDBRecord::cGZPersistDBRecord(const cGZPersistResourceKey &key, cIGZUnknown *child)
    : mKey(key), mChild(child)
{
    if (child) child->AddRef();
}

cGZPersistDBRecord::~cGZPersistDBRecord() noexcept(false)
{
    if (mChild) mChild->Release();
}

bool cGZPersistDBRecord::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIdRecord && riid != kIdUnknown) return false;
    *out = this;
    AddRef();
    return true;
}

// The folded body (0x469a20, shared with cTSBehaviorNode's slot 1): a 16-bit increment that wraps at 0xffff; the
// result is the zero-extended word.
uint32_t cGZPersistDBRecord::AddRef()
{
    return ++mRefCount;
}

uint32_t cGZPersistDBRecord::Release()
{
    if (mRefCount > 1) return --mRefCount;
    // The last reference (the count is 0 or 1 and is left as it is).
    delete this;
    return 0;
}

const cGZPersistResourceKey &cGZPersistDBRecord::GetKey() const
{
    return mKey;
}

void cGZPersistDBRecord::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
}

uint32_t cGZPersistDBRecord::GetAccessFlags() const
{
    return static_cast<uint8_t>(mFlags);
}

// Close and Abort tell the child (the segment that opened the record) and then drop it, whatever its answer; false
// without a child. The original reads the child again after the call, so a child replaced during it is the one
// released.
bool cGZPersistDBRecord::Close()
{
    if (!mChild) return false;
    bool result = As<ifaces::cIGZPersistDBSegment>(mChild)->CloseRecord(As<ifaces::cIGZPersistDBRecord>(this));
    if (mChild) mChild->Release();
    mChild = nullptr;
    return result;
}

bool cGZPersistDBRecord::Abort()
{
    if (!mChild) return false;
    bool result = As<ifaces::cIGZPersistDBSegment>(mChild)->AbortRecord(As<ifaces::cIGZPersistDBRecord>(this));
    if (mChild) mChild->Release();
    mChild = nullptr;
    return result;
}

bool cGZPersistDBRecord::QueryChild(uint32_t riid, void **out)
{
    if (!mChild) return false;
    return mChild->QueryInterface(riid, out);
}

void cGZPersistDBRecord::SetChild(cIGZUnknown *child)
{
    if (child) child->AddRef(); // the new child first, so setting the same child keeps it
    if (mChild) mChild->Release();
    mChild = child;
}

bool cGZPersistDBRecord::TestHighFlags(uint8_t mask)
{
    uint8_t high = static_cast<uint8_t>(mFlags >> 8);
    return (high & mask) == mask;
}

// Set: the bits are ORed into the high byte. Clear: the high byte keeps the bits not in `bits`, and the low byte (the
// access flags) becomes 0.
void cGZPersistDBRecord::SetHighFlags(uint8_t bits, bool set)
{
    if (set) {
        mFlags = static_cast<uint16_t>((bits << 8) | mFlags);
    } else {
        // ORIGINAL-BUG: the mask the original builds for the clear case has no low byte bits, so clearing any state
        // bit also loses the access flags. Reproduced as it is.
        uint32_t high = (mFlags >> 8) & static_cast<uint8_t>(~bits);
        mFlags = static_cast<uint16_t>(high << 8);
    }
}

uint32_t cGZPersistDBRecord::SetAccessFlags(uint8_t flags)
{
    mFlags = static_cast<uint16_t>((mFlags & 0xff00) | flags);
    return mFlags;
}

// The adapters: qualified calls, so each runs our body on the object it is given.
bool __fastcall cGZPersistDBRecordAdapters::QueryInterface(cGZPersistDBRecord *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBRecord::QueryInterface(riid, out);
}

uint32_t __fastcall cGZPersistDBRecordAdapters::Release(cGZPersistDBRecord *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBRecord::Release();
}

void __fastcall cGZPersistDBRecordAdapters::SetKey(cGZPersistDBRecord *self, void *, const cGZPersistResourceKey &key)
{
    [[msvc::forceinline_calls]] self->cGZPersistDBRecord::SetKey(key);
}

uint32_t __fastcall cGZPersistDBRecordAdapters::GetAccessFlags(cGZPersistDBRecord *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBRecord::GetAccessFlags();
}

bool __fastcall cGZPersistDBRecordAdapters::Close(cGZPersistDBRecord *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBRecord::Close();
}

bool __fastcall cGZPersistDBRecordAdapters::Abort(cGZPersistDBRecord *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBRecord::Abort();
}

bool __fastcall cGZPersistDBRecordAdapters::QueryChild(cGZPersistDBRecord *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBRecord::QueryChild(riid, out);
}

void __fastcall cGZPersistDBRecordAdapters::SetChild(cGZPersistDBRecord *self, void *, cIGZUnknown *child)
{
    [[msvc::forceinline_calls]] self->cGZPersistDBRecord::SetChild(child);
}

bool __fastcall cGZPersistDBRecordAdapters::TestHighFlags(cGZPersistDBRecord *self, void *, uint8_t mask)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBRecord::TestHighFlags(mask);
}

void __fastcall cGZPersistDBRecordAdapters::SetHighFlags(cGZPersistDBRecord *self, void *, uint8_t bits, bool set)
{
    [[msvc::forceinline_calls]] self->cGZPersistDBRecord::SetHighFlags(bits, set);
}

cGZPersistDBRecord *__fastcall cGZPersistDBRecordAdapters::DeletingDestructor(cGZPersistDBRecord *self, void *,
                                                                             uint32_t flags)
{
    self->cGZPersistDBRecord::~cGZPersistDBRecord();
    if (flags & 1) ::operator delete(self, sizeof(cGZPersistDBRecord));
    return self;
}

uint32_t __fastcall cGZPersistDBRecordAdapters::SetAccessFlags(cGZPersistDBRecord *self, void *, uint8_t flags)
{
    [[msvc::forceinline_calls]] return self->cGZPersistDBRecord::SetAccessFlags(flags);
}
