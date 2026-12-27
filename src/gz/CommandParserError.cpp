#include "gz/CommandParser.h"
#include "rz/RZFrameworkHelpers.h" // the formatting buffer, 0x10cb840

#include <cstdarg>
#include <cstdio>

#pragma warning(disable : 4996) // _vsnprintf_l is what the game calls

// The hook row at 0x1d099e names the compiler's constructor (rz/RZFrameworkHelpers hook table).
#pragma comment(linker, "/alternatename:_cError_Constructor=??0cError@nGZCommandParser@@QAA@PBDZZ")
#pragma comment(linker, "/alternatename:_ts2_nGZCommandParser_cError_vftable=??_7cError@nGZCommandParser@@6B@")
extern "C" const uint8_t ts2_nGZCommandParser_cError_vftable;

namespace nGZCommandParser {

cError::cError(const char *format, ...)
{
    char *buffer = ts2_rva_10cb840;
    va_list args;
    va_start(args, format);
    // ORIGINAL-BUG: a message that fills the buffer is not terminated (see the header).
    _vsnprintf_l(buffer, sizeof(ts2_rva_10cb840), format, nullptr, args);
    va_end(args);
    mMessage.assign(buffer);
}

const void *cError::OwnVTable()
{
    return &ts2_nGZCommandParser_cError_vftable;
}

const char *cError::GetText() const
{
    return mMessage.c_str();
}

} // namespace nGZCommandParser
