// cDebugStream (lane FB): see rz/cDebugStream.h. RVAs are 1.18.0.187.
#include "rz/cDebugStream.h"

#include "rz/cRZVariant.h" // the owned format strings "%d" d9b648, "%u" d9d510, "%f" dce3c8

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cDebugStream_vftable=??_7cDebugStream@@6B@")
#pragma comment(linker, "/alternatename:_cDebugStream_Destructor=??1cDebugStream@@UAE@XZ")

namespace {

// The value's text, formatted into a local string.
template <typename T>
cRZString Format(const char *format, T value)
{
    cRZString text;
    text.Sprintf(format, value);
    return text;
}

} // namespace

cDebugStream::~cDebugStream() noexcept(false) = default;

uint32_t cDebugStream::SetSint8(int8_t value)
{
    mLine.Append(Format(ts2_rva_d9b648, static_cast<int>(value)));
    return static_cast<uint8_t>(cRZOFStream::SetSint8(value));
}

uint32_t cDebugStream::SetUint8(uint8_t value)
{
    mLine.Append(Format(ts2_rva_d9d510, static_cast<uint32_t>(value)));
    return static_cast<uint8_t>(cRZOFStream::SetUint8(value));
}

uint32_t cDebugStream::SetSint16(int16_t value)
{
    mLine.Append(Format(ts2_rva_d9b648, static_cast<int>(value)));
    return static_cast<uint8_t>(cRZOFStream::SetSint16(value));
}

uint32_t cDebugStream::SetUint16(uint16_t value)
{
    mLine.Append(Format(ts2_rva_d9d510, static_cast<uint32_t>(value)));
    return static_cast<uint8_t>(cRZOFStream::SetUint16(value));
}

uint32_t cDebugStream::SetSint32(int32_t value)
{
    mLine.Append(Format(ts2_rva_d9b648, value));
    return static_cast<uint8_t>(cRZOFStream::SetSint32(value));
}

uint32_t cDebugStream::SetUint32(uint32_t value)
{
    mLine.Append(Format(ts2_rva_d9d510, value));
    return static_cast<uint8_t>(cRZOFStream::SetUint32(value));
}

uint32_t cDebugStream::SetFloat32(float value)
{
    mLine.Append(Format(ts2_rva_dce3c8, static_cast<double>(value)));
    return static_cast<uint8_t>(cRZOFStream::SetFloat32(value));
}

uint8_t cDebugStream::SetRZCharStr(const char *text)
{
    cRZString line;
    line.FromChar(text);
    if (line.IsEqual(ts2_rva_1014980, 0xffffffffu, true)) mLine.mString.clear();
    else mLine.Append(line);
    return cRZOFStream::SetRZCharStr(text);
}

uint32_t cDebugStream::SetGZStr(const cIGZString *text)
{
    if (text->IsEqual(ts2_rva_1014980, 0xffffffffu, true)) mLine.mString.clear();
    else mLine.Append(*text);
    return static_cast<uint8_t>(cRZOFStream::SetGZStr(text));
}

// ---- the hook rows' entry points ----

cDebugStream *__fastcall cDebugStreamAdapters::DeletingDestructor(cDebugStream *self, void *, uint32_t flags)
{
    self->cDebugStream::~cDebugStream();
    if (flags & 1) ::operator delete(self, cDebugStream::kSize);
    return self;
}
uint32_t __fastcall cDebugStreamAdapters::SetSint8(cDebugStream *self, void *, int8_t value)
{
    return self->cDebugStream::SetSint8(value);
}
uint32_t __fastcall cDebugStreamAdapters::SetUint8(cDebugStream *self, void *, uint8_t value)
{
    return self->cDebugStream::SetUint8(value);
}
uint32_t __fastcall cDebugStreamAdapters::SetSint16(cDebugStream *self, void *, int16_t value)
{
    return self->cDebugStream::SetSint16(value);
}
uint32_t __fastcall cDebugStreamAdapters::SetUint16(cDebugStream *self, void *, uint16_t value)
{
    return self->cDebugStream::SetUint16(value);
}
uint32_t __fastcall cDebugStreamAdapters::SetSint32(cDebugStream *self, void *, int32_t value)
{
    return self->cDebugStream::SetSint32(value);
}
uint32_t __fastcall cDebugStreamAdapters::SetUint32(cDebugStream *self, void *, uint32_t value)
{
    return self->cDebugStream::SetUint32(value);
}
uint32_t __fastcall cDebugStreamAdapters::SetFloat32(cDebugStream *self, void *, float value)
{
    return self->cDebugStream::SetFloat32(value);
}
uint8_t __fastcall cDebugStreamAdapters::SetRZCharStr(cDebugStream *self, void *, const char *text)
{
    return self->cDebugStream::SetRZCharStr(text);
}
uint32_t __fastcall cDebugStreamAdapters::SetGZStr(cDebugStream *self, void *, const cIGZString *text)
{
    return self->cDebugStream::SetGZStr(text);
}
