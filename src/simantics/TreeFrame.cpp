#include "simantics/TreeFrame.h"

#include "game/vtable.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/TreeInStream.h"
#include "ifaces/TreeNameSink.h"
#include "ifaces/TreeOutStream.h"
#include "ifaces/TreeOwnerReader.h"
#include "ifaces/TreeOwnerWriter.h"
#include "ifaces/TreeStreamContext.h"
#include "rz/RZFastFixedAllocators.h"

#include <cstddef>
#include <cstring>
#include <new>

namespace {

// A stream version above which the saved frames carry more fields: read from the stream's context object.
constexpr uint32_t kVersionStackObjectId = 0x19;
constexpr uint32_t kVersionTwoWords = 0xa4;

// The version the stream context says it is: stream->slot20 is the context object, whose slot 78 gives a pointer to
// the version number (shared by the frame's and the stack's Read).
uint32_t StreamVersion(void *stream)
{
    void *context = As<ifaces::TreeInStream>(stream)->GetContext();
    return *As<ifaces::TreeStreamContext>(context)->GetVersionAddress();
}

} // namespace

uint32_t TreeStreamVersion(void *stream)
{
    return StreamVersion(stream);
}

// Our vtable under a C name (cTSTreeStackElem::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cTSTreeStackElem_vftable=??_7cTSTreeStackElem@@6B@")

// User-provided empty constructor: installs the compiler vtable and default-constructs mArgs/mLocals (empty/zeroed),
// while leaving POD scalar fields untouched so +0xe, +0xf, +0x16, +0x17, +0x1f keep whatever the pool block held.
cTSTreeStackElem::cTSTreeStackElem() {}

cTSTreeStackElem *cTSTreeStackElem::NewBlock()
{
    rz::cRZFastFixedAllocator2Common *pool = &ts2_rva_1016994;
    void *block = pool->mCurrent->freeList;
    if (!block) block = pool->TakeFreePage();
    RZFixedPage *page = pool->mCurrent; // read again: TakeFreePage moved it
    page->freeList = *static_cast<void **>(block);
    ++page->used;
    // Placement new installs the compiler-emitted vtable and constructs mArgs/mLocals; fields left alone
    // (+0xe, +0xf, +0x16, +0x17, +0x1f) keep pool contents.
    cTSTreeStackElem *frame = ::new (block) cTSTreeStackElem();
    frame->mRefCount = 0;
    frame->mTreeWord = 0;
    frame->mStackObjectId = 0;
    frame->mNodeIndex = 0;
    frame->mResumeState = 0;
    frame->mLocalCount = 0;
    frame->mArgCount = 0;
    frame->mRunObjectId = 0;
    frame->mRunningOnObjectId = 0;
    frame->mCallMode = 0;
    frame->mUnidentified1e = 0;
    frame->mOwner = nullptr;
    return frame;
}

bool cTSTreeStackElem::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kIidUnknown && iid != kIidFrame) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSTreeStackElem::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSTreeStackElem::Release()
{
    if (mRefCount < 2) {
        Destroy(1);
        return 0;
    }
    return --mRefCount;
}

uint16_t cTSTreeStackElem::GetWord18() { return mRunObjectId; }
void cTSTreeStackElem::SetWord18(uint32_t value) { mRunObjectId = static_cast<uint16_t>(value); }
uint16_t cTSTreeStackElem::GetWord1a() { return mRunningOnObjectId; }
void cTSTreeStackElem::SetWord1a(uint32_t value) { mRunningOnObjectId = static_cast<uint16_t>(value); }
uint16_t cTSTreeStackElem::GetWord1c() { return mCallMode; }
void cTSTreeStackElem::SetWord1c(uint32_t value) { mCallMode = static_cast<uint16_t>(value); }
uint16_t *cTSTreeStackElem::GetStackObjectIdAddress() { return &mStackObjectId; }
uint16_t cTSTreeStackElem::GetStackObjectId() { return mStackObjectId; }
void cTSTreeStackElem::SetStackObjectId(uint32_t id) { mStackObjectId = static_cast<uint16_t>(id); }
uint16_t cTSTreeStackElem::GetNodeIndex() { return mNodeIndex; }
void cTSTreeStackElem::SetNodeIndex(uint32_t index) { mNodeIndex = static_cast<uint16_t>(index); }
uint8_t cTSTreeStackElem::GetFlag16() { return mReadOnlyData; }
int32_t cTSTreeStackElem::GetResumeState() { return static_cast<int32_t>(mResumeState); }
void cTSTreeStackElem::SetResumeState(int32_t state) { mResumeState = static_cast<uint32_t>(state); }
void *cTSTreeStackElem::GetOwner() { return mOwner; }
void cTSTreeStackElem::SetOwner(void *owner) { mOwner = owner; }
uint8_t cTSTreeStackElem::GetByte1e() { return mUnidentified1e; }
uint8_t cTSTreeStackElem::GetArgCount() { return mArgCount; }
uint8_t cTSTreeStackElem::GetLocalCount() { return mLocalCount; }
cTSTreeStackElem *cTSTreeStackElem::Self40() { return this; }
cTSTreeStackElem *cTSTreeStackElem::Self() { return this; }

int32_t cTSTreeStackElem::GetTreeId()
{
    const uint32_t word = mTreeWord;
    return word == 0xffff ? -1 : static_cast<int32_t>(word & 0x7fff);
}

void cTSTreeStackElem::SetTreeId(uint32_t id)
{
    const uint16_t value = static_cast<uint16_t>(id);
    if (value == 0xffff) {
        mTreeWord = 0xffff;
        return;
    }
    mTreeWord = static_cast<uint16_t>((mTreeWord & 0x8000u) | value);
}

void cTSTreeStackElem::SetFlag16(uint32_t value)
{
    mReadOnlyData = static_cast<uint8_t>(value);
}

bool cTSTreeStackElem::IsPaused()
{
    const uint16_t word = mTreeWord;
    return word != 0xffff && (word & 0x8000u) != 0;
}

void cTSTreeStackElem::SetPaused(uint8_t paused)
{
    const uint16_t word = mTreeWord;
    if (word == 0xffff) return;
    mTreeWord = paused ? static_cast<uint16_t>(word | 0x8000u) : static_cast<uint16_t>(word & 0x7fffu);
}

void cTSTreeStackElem::SetByte1e(uint32_t value)
{
    mUnidentified1e = static_cast<uint8_t>(value);
}

void cTSTreeStackElem::SetArgCount(uint8_t count)
{
    mArgCount = count;
    mArgs.resize(count);
}

void cTSTreeStackElem::SetLocalCount(uint8_t count)
{
    mLocalCount = count;
    mLocals.resize(count);
}

uint32_t cTSTreeStackElem::GetArg(int32_t index)
{
    // ORIGINAL-BUG: only the upper bound is tested (signed), so a negative index reads before the vector.
    if (index < static_cast<int32_t>(mArgCount)) return mArgs.data()[index];
    return 0;
}

uint32_t cTSTreeStackElem::GetLocal(int32_t index)
{
    // ORIGINAL-BUG: as GetArg, no lower bound.
    if (index < static_cast<int32_t>(mLocalCount)) return mLocals.data()[index];
    return 0;
}

void cTSTreeStackElem::SetArg(int32_t index, uint32_t value)
{
    // ORIGINAL-BUG: as GetArg, no lower bound.
    if (index < static_cast<int32_t>(mArgCount)) mArgs.data()[index] = static_cast<uint16_t>(value);
}

void cTSTreeStackElem::SetArgs(int32_t count, const uint16_t *values)
{
    if (!values) return;
    for (int32_t i = 0; i < count; ++i) {
        if (static_cast<uint32_t>(i) < mArgCount) this->SetArg(i, values[i]);
    }
}

void cTSTreeStackElem::SetLocal(uint32_t index, uint32_t value)
{
    mLocals.data()[index] = static_cast<uint16_t>(value);
}

uint16_t *cTSTreeStackElem::GetArgAddress(uint32_t index)
{
    return mArgs.data() + index;
}

uint16_t *cTSTreeStackElem::GetLocalAddress(uint32_t index)
{
    return mLocals.data() + index;
}

void cTSTreeStackElem::GetTreeName(void *name)
{
    if (mOwner) {
        // The id is asked through the frame's own slot 9, as the original does.
        const uint32_t id = static_cast<uint16_t>(this->GetTreeId());
        As<ifaces::TreeOwner>(mOwner)->GetTreeName(id, name);
        return;
    }
    As<ifaces::TreeNameSink>(name)->SetText("No behavior");
}

bool cTSTreeStackElem::Write(void *stream, void *ownerWriter)
{
    ifaces::TreeOutStream *out = As<ifaces::TreeOutStream>(stream);
    out->PutWord(mStackObjectId);
    out->PutWord(static_cast<uint16_t>(this->GetTreeId()));
    out->PutWord(mNodeIndex);
    out->PutByte(mLocalCount);
    out->PutByte(mArgCount);
    out->PutWord(mRunObjectId);
    out->PutWord(mRunningOnObjectId);
    for (uint32_t i = 0; i < mArgCount; ++i) out->PutWord(mArgs.data()[i]);
    for (uint32_t i = 0; i < mLocalCount; ++i) out->PutWord(mLocals.data()[i]);
    out->PutDword(mResumeState);
    As<ifaces::TreeOwnerWriter>(ownerWriter)->WriteOwner(stream, &mOwner);
    return out->HasError() == 0;
}

bool cTSTreeStackElem::Read(void *stream, void *ownerReader, uint32_t defaultWord)
{
    ifaces::TreeInStream *in = As<ifaces::TreeInStream>(stream);
    const uint32_t version = StreamVersion(stream);
    uint16_t treeId = 0;
    uint8_t count = 0;
    if (version > kVersionStackObjectId) in->GetWord(&mStackObjectId);
    in->GetWord(&treeId);
    this->SetTreeId(treeId);
    in->GetWordB(&mNodeIndex);
    in->GetByte(&count);
    this->SetLocalCount(count);
    in->GetByte(&count);
    this->SetArgCount(count);
    if (version > kVersionTwoWords) {
        in->GetWord(&mRunObjectId);
        in->GetWord(&mRunningOnObjectId);
    } else {
        mRunObjectId = static_cast<uint16_t>(defaultWord);
        mRunningOnObjectId = static_cast<uint16_t>(defaultWord);
    }
    for (uint32_t i = 0; i < mArgCount; ++i) in->GetWord(&mArgs.data()[i]);
    for (uint32_t i = 0; i < mLocalCount; ++i) in->GetWord(&mLocals.data()[i]);
    in->GetDword(&mResumeState);
    mReadOnlyData = 0;
    As<ifaces::TreeOwnerReader>(ownerReader)->ReadOwner(stream, &mOwner);
    return in->HasError() == 0;
}

cTSTreeStackElem *cTSTreeStackElem::Destroy(uint32_t flags)
{
    // The vectors give their storage back and end up empty (locals first, as the original does).
    std::vector<uint16_t>().swap(mLocals);
    std::vector<uint16_t>().swap(mArgs);
    if (flags & 1) {
        // Bit 2 of the flags (placement) calls a function that does nothing; otherwise the block goes back to the pool.
        if (!(flags & 4)) reinterpret_cast<RZFastFixed0x3c *>(&ts2_rva_1016994)->Free(this);
    }
    return this;
}

// ---- hook-table adapters (direct non-virtual dispatch) ----

bool __fastcall cTSTreeStackElemAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out) { [[msvc::forceinline_calls]] return self->Self::QueryInterface(iid, out); }
int32_t __fastcall cTSTreeStackElemAdapters::GetTreeId(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::GetTreeId(); }
void __fastcall cTSTreeStackElemAdapters::SetTreeId(Self *self, void *, uint32_t id) { [[msvc::forceinline_calls]] self->Self::SetTreeId(id); }
void __fastcall cTSTreeStackElemAdapters::SetFlag16(Self *self, void *, uint32_t value) { [[msvc::forceinline_calls]] self->Self::SetFlag16(value); }
bool __fastcall cTSTreeStackElemAdapters::IsPaused(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::IsPaused(); }
void __fastcall cTSTreeStackElemAdapters::SetPaused(Self *self, void *, uint8_t paused) { [[msvc::forceinline_calls]] self->Self::SetPaused(paused); }
void __fastcall cTSTreeStackElemAdapters::SetByte1e(Self *self, void *, uint32_t value) { [[msvc::forceinline_calls]] self->Self::SetByte1e(value); }
void __fastcall cTSTreeStackElemAdapters::SetArgCount(Self *self, void *, uint8_t count) { [[msvc::forceinline_calls]] self->Self::SetArgCount(count); }
void __fastcall cTSTreeStackElemAdapters::SetLocalCount(Self *self, void *, uint8_t count) { [[msvc::forceinline_calls]] self->Self::SetLocalCount(count); }
uint32_t __fastcall cTSTreeStackElemAdapters::GetArg(Self *self, void *, int32_t index) { [[msvc::forceinline_calls]] return self->Self::GetArg(index); }
uint32_t __fastcall cTSTreeStackElemAdapters::GetLocal(Self *self, void *, int32_t index) { [[msvc::forceinline_calls]] return self->Self::GetLocal(index); }
void __fastcall cTSTreeStackElemAdapters::SetArg(Self *self, void *, int32_t index, uint32_t value) { [[msvc::forceinline_calls]] self->Self::SetArg(index, value); }
void __fastcall cTSTreeStackElemAdapters::SetArgs(Self *self, void *, int32_t count, const uint16_t *values) { [[msvc::forceinline_calls]] self->Self::SetArgs(count, values); }
void __fastcall cTSTreeStackElemAdapters::SetLocal(Self *self, void *, uint32_t index, uint32_t value) { [[msvc::forceinline_calls]] self->Self::SetLocal(index, value); }
uint16_t *__fastcall cTSTreeStackElemAdapters::GetArgAddress(Self *self, void *, uint32_t index) { [[msvc::forceinline_calls]] return self->Self::GetArgAddress(index); }
uint16_t *__fastcall cTSTreeStackElemAdapters::GetLocalAddress(Self *self, void *, uint32_t index) { [[msvc::forceinline_calls]] return self->Self::GetLocalAddress(index); }
void __fastcall cTSTreeStackElemAdapters::GetTreeName(Self *self, void *, void *name) { [[msvc::forceinline_calls]] self->Self::GetTreeName(name); }
bool __fastcall cTSTreeStackElemAdapters::Write(Self *self, void *, void *stream, void *ownerWriter) { [[msvc::forceinline_calls]] return self->Self::Write(stream, ownerWriter); }
bool __fastcall cTSTreeStackElemAdapters::Read(Self *self, void *, void *stream, void *ownerReader, uint32_t defaultWord) { [[msvc::forceinline_calls]] return self->Self::Read(stream, ownerReader, defaultWord); }
cTSTreeStackElem *__fastcall cTSTreeStackElemAdapters::Destroy(Self *self, void *, uint32_t flags) { [[msvc::forceinline_calls]] return self->Self::Destroy(flags); }
