#include "gz/cIEventHeader.h"

#include <new>

// Our vtable under a C name (cIEventHeader::OwnVTable, the header): the table the destructor stores.
#pragma comment(linker, "/alternatename:_ts2_cIEventHeader_vftable=??_7cIEventHeader@nGZEvent@@6B@")

namespace nGZEvent {

cIEventHeader *__fastcall cIEventHeaderAdapters::DeletingDestructor(cIEventHeader *self, void *, uint32_t flags)
{
    self->cIEventHeader::~cIEventHeader();
    if (flags & 1) ::operator delete(self, sizeof(cIEventHeader));
    return self;
}

} // namespace nGZEvent
