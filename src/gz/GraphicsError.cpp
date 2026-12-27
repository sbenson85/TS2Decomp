#include "gz/GraphicsError.h"

// Our vtable under a C name (cError::OwnVTable).
#pragma comment(linker, "/alternatename:_ts2_nGZGraphic4_cError_vftable=??_7cError@nGZGraphic4@@6B@")
extern "C" const unsigned char ts2_nGZGraphic4_cError_vftable;

namespace nGZGraphic4 {

const void *cError::OwnVTable()
{
    return &ts2_nGZGraphic4_cError_vftable;
}

const char *cError::GetText() const
{
    switch (mCode) {
    case 0: return "kInternalDriverError";   // the image's 0xd9cd74
    case 1: return "kDirect3DCreateFailure"; // 0xd9cd8c
    case 2: return "kNoAdapters";            // 0xd9cda4
    default: return "UNKNOWN";               // 0xd9ca34
    }
}

const char *__fastcall cErrorAdapters::GetText(const cError *self, void *)
{
    [[msvc::forceinline_calls]] return self->cError::GetText();
}

} // namespace nGZGraphic4
