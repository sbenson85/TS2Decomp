#include "rz/cRZNullStreams.h"

#include <new>

// Members of src/rz/cRZNullStreams.h.

#pragma comment(linker, "/alternatename:_ts2_cRZNullIStream_vftable=??_7cRZNullIStream@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZNullOStream_vftable=??_7cRZNullOStream@@6B@")
#pragma comment(linker, "/alternatename:_cRZNullIStream_Constructor=??0cRZNullIStream@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZNullIStream_Destructor=??1cRZNullIStream@@UAE@XZ")
#pragma comment(linker, "/alternatename:_cRZNullOStream_Constructor=??0cRZNullOStream@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZNullOStream_Destructor=??1cRZNullOStream@@UAE@XZ")

// ---- cRZNullIStream ----

cRZNullIStream::cRZNullIStream() : cRZIStream(0) {}

cRZNullIStream::~cRZNullIStream() noexcept(false) = default;

uint32_t cRZNullIStream::Skip(uint32_t)
{
    mFailed = true;
    return 0;
}

uint32_t cRZNullIStream::GetVoid(void *, uint32_t)
{
    mFailed = true;
    return 0;
}

uint32_t cRZNullIStream::GetError()
{
    return mFailed;
}

// ---- cRZNullOStream ----

cRZNullOStream::cRZNullOStream() : cRZOStream(0) {}

cRZNullOStream::~cRZNullOStream() noexcept(false) = default;

uint32_t cRZNullOStream::Flush()
{
    return 0;
}

uint32_t cRZNullOStream::SetVoid(const void *, uint32_t)
{
    return 1;
}

uint32_t cRZNullOStream::GetError()
{
    return 0;
}

// ---- the hook rows' entry points ----

uint32_t __fastcall cRZNullStreamAdapters::Skip(cRZNullIStream *self, void *, uint32_t count)
{
    return self->cRZNullIStream::Skip(count);
}

uint32_t __fastcall cRZNullStreamAdapters::GetVoid(cRZNullIStream *self, void *, void *data, uint32_t size)
{
    return self->cRZNullIStream::GetVoid(data, size);
}

cRZNullIStream *__fastcall cRZNullStreamAdapters::DeletingDestructorI(cRZNullIStream *self, void *, uint32_t flags)
{
    self->cRZNullIStream::~cRZNullIStream();
    if (flags & 1) ::operator delete(self, sizeof(cRZNullIStream));
    return self;
}

cRZNullOStream *__fastcall cRZNullStreamAdapters::DeletingDestructorO(cRZNullOStream *self, void *, uint32_t flags)
{
    self->cRZNullOStream::~cRZNullOStream();
    if (flags & 1) ::operator delete(self, sizeof(cRZNullOStream));
    return self;
}
