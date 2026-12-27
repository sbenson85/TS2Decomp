#include "simantics/TreeStack.h"

#include "game/vtable.h"
#include "ifaces/TreeInStream.h"
#include "ifaces/TreeOutStream.h"

cTSTreeStack::cTSTreeStack() = default;

// Gives the references of the frames still on it back and frees the storage.
cTSTreeStack::~cTSTreeStack() = default;

bool cTSTreeStack::QueryInterface(uint32_t iid, void **out)
{
    if (iid != kIidUnknown && iid != kIidStack) return false;
    *out = this;
    AddRef();
    return true;
}

void cTSTreeStack::Reset(uint32_t reserve)
{
    Clear();
    // Room for `reserve` frames when the vector is smaller (a request above max_size is the vector's length error).
    if (reserve > mFrames.capacity()) mFrames.reserve(reserve);
}

uint8_t cTSTreeStack::NewFrame(uint32_t iid, void **out)
{
    cTSTreeStackElem *frame = cTSTreeStackElem::NewBlock();
    frame->AddRef();
    const uint8_t ok = frame->QueryInterface(iid, out);
    frame->Release();
    return ok;
}

void cTSTreeStack::Push(cTSTreeStackElem *frame, uint32_t, void *)
{
    // A local reference around the push (the original's holder); the vector's own copy takes another.
    TreeFrameRef local(frame);
    mFrames.push_back(local);
}

void cTSTreeStack::Pop(uint32_t, void *)
{
    if (mFrames.empty()) throw kErrorEmpty;
    mFrames.pop_back(); // gives the top frame's reference back first
}

void cTSTreeStack::Clear()
{
    // Gives back every reference and keeps the storage: the end follows the beginning.
    mFrames.clear();
}

cTSTreeStackElem *cTSTreeStack::GetAt(int32_t index)
{
    if (index < 0 || static_cast<uint32_t>(index) >= mFrames.size()) return nullptr;
    return mFrames[static_cast<uint32_t>(index)].get();
}

const cTSTreeStackElem *cTSTreeStack::GetAt(int32_t index) const
{
    if (index < 0 || static_cast<uint32_t>(index) >= mFrames.size()) return nullptr;
    return mFrames[static_cast<uint32_t>(index)].get();
}

uint8_t cTSTreeStack::Write(void *stream, void *argument)
{
    ifaces::TreeOutStream *out = As<ifaces::TreeOutStream>(stream);
    const int32_t count = Count();
    out->PutDword(static_cast<uint32_t>(count));
    out->PutDword(0);
    for (int32_t i = 0; i < count; ++i)
        mFrames[static_cast<uint32_t>(i)].get()->Write(stream, argument);
    return out->HasError() == 0;
}

uint8_t cTSTreeStack::Read(void *stream, void *ownerReader, uint32_t defaultWord)
{
    ifaces::TreeInStream *in = As<ifaces::TreeInStream>(stream);
    if (TreeStreamVersion(stream) > 0x19) {
        int32_t count = 0;
        int32_t second = 0;
        in->GetDword(reinterpret_cast<uint32_t *>(&count));
        in->GetDword(reinterpret_cast<uint32_t *>(&second));
        for (int32_t i = 0; i < count; ++i) {
            // A new frame pushed like NewFrame + Push: pool block, a reference while it goes onto the vector (the
            // original builds it inline, with the same stores as NewFrame), then read into the new top frame.
            cTSTreeStackElem *frame = cTSTreeStackElem::NewBlock();
            {
                TreeFrameRef local(frame);
                mFrames.push_back(local);
            }
            mFrames.back().get()->Read(stream, ownerReader, defaultWord);
        }
    }
    return in->HasError() == 0;
}

bool __fastcall cTSTreeStackAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSTreeStack::QueryInterface(iid, out);
}

void __fastcall cTSTreeStackAdapters::Reset(Self *self, void *, uint32_t reserve)
{
    [[msvc::forceinline_calls]] self->cTSTreeStack::Reset(reserve);
}

uint8_t __fastcall cTSTreeStackAdapters::NewFrame(Self *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSTreeStack::NewFrame(iid, out);
}

void __fastcall cTSTreeStackAdapters::Push(Self *self, void *, cTSTreeStackElem *frame, uint32_t debugging, void *context)
{
    [[msvc::forceinline_calls]] self->cTSTreeStack::Push(frame, debugging, context);
}

void __fastcall cTSTreeStackAdapters::Pop(Self *self, void *, uint32_t debugging, void *context)
{
    [[msvc::forceinline_calls]] self->cTSTreeStack::Pop(debugging, context);
}

void __fastcall cTSTreeStackAdapters::Clear(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->cTSTreeStack::Clear();
}

cTSTreeStackElem *__fastcall cTSTreeStackAdapters::GetAt(Self *self, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return self->cTSTreeStack::GetAt(index);
}

uint8_t __fastcall cTSTreeStackAdapters::Write(Self *self, void *, void *stream, void *argument)
{
    [[msvc::forceinline_calls]] return self->cTSTreeStack::Write(stream, argument);
}

uint8_t __fastcall cTSTreeStackAdapters::Read(Self *self, void *, void *stream, void *ownerReader, uint32_t defaultWord)
{
    [[msvc::forceinline_calls]] return self->cTSTreeStack::Read(stream, ownerReader, defaultWord);
}

cTSTreeStack *__fastcall cTSTreeStackAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cTSTreeStack::~cTSTreeStack();
    if (flags & 1) ::operator delete(self, sizeof(cTSTreeStack));
    return self;
}
