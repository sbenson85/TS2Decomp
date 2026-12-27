#include "rz/RZFileStreams.h"
#include "game/game.h"
#include "game/import.h"
#include "game/vtable.h"
#include "gz/cIGZString.h"
#include "rz/RZTextConvert.h"
#include "rz/RZTextParse.h"
#include "rz/cRZString.h"
#include "ifaces/cIGZIStream.h"

#include <cstdio>
#include <cstring>
#include <new>

// Our tables and the constructors / destructors under C names (the header's externs).
#pragma comment(linker, "/alternatename:_ts2_cRZTextOStream_vftable=??_7cRZTextOStream@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZTextODSStream_vftable=??_7cRZTextODSStream@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZOFStream_vftable=??_7cRZOFStream@@6B@")
#pragma comment(linker, "/alternatename:_cRZTextOStream_Constructor=??0cRZTextOStream@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZTextOStream_Destructor=??1cRZTextOStream@@UAE@XZ")
#pragma comment(linker, "/alternatename:_cRZTextODSStream_Constructor=??0cRZTextODSStream@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZTextODSStream_Destructor=??1cRZTextODSStream@@UAE@XZ")
#pragma comment(linker, "/alternatename:_cRZOFStream_ConstructorFromString=??0cRZOFStream@@QAE@ABVcIGZString@@EIEE@Z")
#pragma comment(linker, "/alternatename:_cRZOFStream_ConstructorFromChars=??0cRZOFStream@@QAE@PBDEIEE@Z")
#pragma comment(linker, "/alternatename:_cRZOFStream_Destructor=??1cRZOFStream@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cRZIFStream_vftable=??_7cRZIFStream@@6B@")
#pragma comment(linker, "/alternatename:_cRZIFStream_Constructor=??0cRZIFStream@@QAE@ABVcIGZString@@EI@Z")
#pragma comment(linker, "/alternatename:_cRZIFStream_Destructor=??1cRZIFStream@@UAE@XZ")

// The game allocates the streams with these sizes; ours are the same classes.
static_assert(sizeof(std::ofstream) == 0xb0, "std::ofstream matches the game's 0xb0 bytes");
static_assert(sizeof(std::ifstream) == 0xb8, "std::ifstream matches the game's 0xb8 bytes");

namespace {

// rdstate() of the stream behind the pointer at +0x10: an std::istream or std::ostream subobject at
// offset 0 of either file stream, each reaching the same basic_ios through its virtual base.
std::ios::iostate StateOf(const std::ios *ios)
{
    return ios->rdstate();
}

uint8_t StreamGood(const std::ios &ios)
{
    return StateOf(&ios) == 0 ? 1 : 0;
}

// The open mode bits as the original computes them, from the raw argument bytes.
int OutputMode(uint8_t binary, uint8_t append)
{
    const int appendOrTrunc = ((append ^ 1) * 8) + 8;  // std::ios::app (8) for 1, trunc (0x10) for 0
    return appendOrTrunc | (binary << 5) | std::ios::out;
}

int InputMode(uint8_t binary)
{
    return (binary << 5) | std::ios::in;
}

// The constructors' heap stream, opened in the nothrow storage on the converted path.
std::ofstream *OpenOutput(void *storage, const cIGZString &path, uint8_t binary, uint8_t append)
{
    const cRZString name = rzfilestreams::ConvertPath(path);
    return ::new (storage) std::ofstream(name.ToChar(), OutputMode(binary, append), cRZOFStream::kShareDenyNone);
}

} // namespace

// ---- 0x1b5fa4 ----

cRZString __cdecl rzfilestreams::ConvertPath(const cIGZString &path)
{
    cRZString out;
    RZText::ConvertStringToString(path, *out.AsInterface(), -1);
    return out;
}

// ---- cRZTextOStream ----

cRZTextOStream::cRZTextOStream() = default;

cRZTextOStream::~cRZTextOStream() noexcept(false) = default;

uint8_t cRZTextOStream::WriteText(const char *text)
{
    return SetRZCharStr(text);
}

uint8_t cRZTextOStream::WriteFormatted(const char *format, int32_t value)
{
    cRZString text;
    text.Sprintf(format, value);
    return WriteText(text.ToChar());
}

uint32_t cRZTextOStream::SetSint8(int8_t value)
{
    return WriteFormatted(ts2_rva_ff2414, value);
}

uint32_t cRZTextOStream::SetUint8(uint8_t value)
{
    return WriteFormatted(ts2_rva_ff2418, value);
}

uint32_t cRZTextOStream::SetSint16(int16_t value)
{
    return WriteFormatted(ts2_rva_ff2414, value);
}

uint32_t cRZTextOStream::SetUint16(uint16_t value)
{
    return WriteFormatted(ts2_rva_ff2418, value);
}

uint32_t cRZTextOStream::SetSint32(int32_t value)
{
    return WriteFormatted(ts2_rva_ff2414, value);
}

uint32_t cRZTextOStream::SetUint32(uint32_t value)
{
    return WriteFormatted(ts2_rva_ff2418, static_cast<int32_t>(value));
}

uint32_t cRZTextOStream::SetSint64(int64_t value)
{
    cRZString text;
    text.Sprintf(ts2_rva_ff241c, value);
    return WriteText(text.ToChar());
}

uint32_t cRZTextOStream::SetUint64(uint64_t value)
{
    cRZString text;
    text.Sprintf(ts2_rva_ff2420, value);
    return WriteText(text.ToChar());
}

uint32_t cRZTextOStream::SetFloat32(float value)
{
    cRZString text;
    text.Sprintf(ts2_rva_ff2424, static_cast<double>(value));
    return WriteText(text.ToChar());
}

uint32_t cRZTextOStream::SetFloat64(double value)
{
    cRZString text;
    // The original narrows the value to float and widens it back before formatting.
    const float narrowed = static_cast<float>(value);
    text.Sprintf(ts2_rva_ff2424, static_cast<double>(narrowed));
    return WriteText(text.ToChar());
}

uint32_t cRZTextOStream::SetGZStr(const cIGZString *text)
{
    return WriteText(text->ToChar());
}

uint32_t cRZTextOStream::SetVoid(const void *data, uint32_t size)
{
    const auto *bytes = static_cast<const int8_t *>(data);
    bool ok = WriteText(ts2_rva_da2dcc) != 0;
    for (uint32_t i = 1; i <= size; ++i) {
        if (!ok) return 0;
        char buffer[kHexDumpBufferSize];
        std::snprintf(buffer, sizeof(buffer), ts2_rva_da2dd8, static_cast<int>(bytes[i - 1]));
        const bool wrote = WriteText(buffer) != 0;
        ok = wrote;
        if (i % kHexDumpBytesPerLine == 0) ok = wrote && WriteText(ts2_rva_d9e644) != 0;
    }
    if (!ok) return 0;
    if (!WriteText(ts2_rva_d9e644)) return 0;
    return 1;
}

uint32_t cRZTextOStream::GetError()
{
    return 1;
}

// ---- cRZTextODSStream ----

cRZTextODSStream::cRZTextODSStream() = default;

cRZTextODSStream::~cRZTextODSStream() noexcept(false) = default;

uint32_t cRZTextODSStream::Flush()
{
    return 0;
}

uint8_t cRZTextODSStream::SetRZCharStr(const char *text)
{
    reinterpret_cast<void(__stdcall *)(const char *)>(ts2_rva_d9a110)(text);
    return 1;
}

// ---- cRZOFStream ----

cRZOFStream::cRZOFStream(const cIGZString &path, uint8_t binary, uint32_t order, uint8_t autoFlush, uint8_t append)
{
    static_assert(offsetof(cRZOFStream, mStream) == 0x10, "cRZOFStream: stream at +0x10");
    static_assert(offsetof(cRZOFStream, mBinary) == 0x14, "cRZOFStream: binary flag at +0x14");
    static_assert(offsetof(cRZOFStream, mAutoFlush) == 0x15, "cRZOFStream: auto-flush flag at +0x15");
    void *storage = ::operator new(sizeof(std::ofstream), std::nothrow);
    mStream = storage ? OpenOutput(storage, path, binary, append) : nullptr;
    mBinary = binary;
    mAutoFlush = autoFlush;
    cRZOStream::SetByteOrder(order);
}

cRZOFStream::cRZOFStream(const char *path, uint8_t binary, uint32_t order, uint8_t autoFlush, uint8_t append)
{
    void *storage = ::operator new(sizeof(std::ofstream), std::nothrow);
    std::ofstream *stream = nullptr;
    if (storage) {
        const cRZString source(path);
        stream = OpenOutput(storage, source, binary, append);
    }
    mStream = stream;
    mBinary = binary;
    mAutoFlush = autoFlush;
    cRZOStream::SetByteOrder(order);
}

cRZOFStream::~cRZOFStream() noexcept(false)
{
    delete mStream;
}

uint32_t cRZOFStream::Flush()
{
    mStream->flush();
    return 0;
}

uint32_t cRZOFStream::SetSint8(int8_t value)
{
    if (mBinary) return cRZOStream::SetSint8(value);
    return cRZTextOStream::SetSint8(value);
}

uint32_t cRZOFStream::SetUint8(uint8_t value)
{
    if (mBinary) return cRZOStream::SetUint8(value);
    return cRZTextOStream::SetUint8(value);
}

uint32_t cRZOFStream::SetSint16(int16_t value)
{
    if (mBinary) return cRZOStream::SetSint16(value);
    return cRZTextOStream::SetSint16(value);
}

uint32_t cRZOFStream::SetUint16(uint16_t value)
{
    if (mBinary) return cRZOStream::SetUint16(value);
    return cRZTextOStream::SetUint16(value);
}

uint32_t cRZOFStream::SetSint32(int32_t value)
{
    if (mBinary) return cRZOStream::SetSint32(value);
    return cRZTextOStream::SetSint32(value);
}

uint32_t cRZOFStream::SetUint32(uint32_t value)
{
    if (mBinary) return cRZOStream::SetUint32(value);
    return cRZTextOStream::SetUint32(value);
}

uint32_t cRZOFStream::SetSint64(int64_t value)
{
    if (mBinary) return cRZOStream::SetSint64(value);
    return cRZTextOStream::SetSint64(value);
}

uint32_t cRZOFStream::SetUint64(uint64_t value)
{
    if (mBinary) return cRZOStream::SetUint64(value);
    return cRZTextOStream::SetUint64(value);
}

uint32_t cRZOFStream::SetFloat32(float value)
{
    if (mBinary) return cRZOStream::SetFloat32(value);
    return cRZTextOStream::SetFloat32(value);
}

uint32_t cRZOFStream::SetFloat64(double value)
{
    if (mBinary) return cRZOStream::SetFloat64(value);
    return cRZTextOStream::SetFloat64(value);
}

uint8_t cRZOFStream::SetRZCharStr(const char *text)
{
    uint8_t result;
    if (mBinary) {
        result = static_cast<uint8_t>(SetVoid(text, static_cast<uint32_t>(std::strlen(text))));
    } else {
        *mStream << text;
        result = StreamGood(*mStream);
    }
    if (mAutoFlush) Flush();
    return result;
}

uint32_t cRZOFStream::SetGZStr(const cIGZString *text)
{
    if (mBinary) return cRZOStream::SetGZStr(text);
    return cRZTextOStream::SetGZStr(text);
}

uint32_t cRZOFStream::SetVoid(const void *data, uint32_t size)
{
    mStream->write(static_cast<const char *>(data), static_cast<std::streamsize>(size));
    return StreamGood(*mStream);
}

uint32_t cRZOFStream::GetError()
{
    return StateOf(mStream) != 0 ? 1 : 0;
}

// ---- the hook rows' entry points ----

cRZTextOStream *__fastcall cRZTextOStreamAdapters::DeletingDestructor(cRZTextOStream *self, void *, uint32_t flags)
{
    self->cRZTextOStream::~cRZTextOStream();
    if (flags & 1) ::operator delete(self, sizeof(cRZTextOStream));
    return self;
}
uint32_t __fastcall cRZTextOStreamAdapters::SetSint8(cRZTextOStream *self, void *, int8_t value)
{
    return self->cRZTextOStream::SetSint8(value);
}
uint32_t __fastcall cRZTextOStreamAdapters::SetUint8(cRZTextOStream *self, void *, uint8_t value)
{
    return self->cRZTextOStream::SetUint8(value);
}
uint32_t __fastcall cRZTextOStreamAdapters::SetSint16(cRZTextOStream *self, void *, int16_t value)
{
    return self->cRZTextOStream::SetSint16(value);
}
uint32_t __fastcall cRZTextOStreamAdapters::SetUint16(cRZTextOStream *self, void *, uint16_t value)
{
    return self->cRZTextOStream::SetUint16(value);
}
uint32_t __fastcall cRZTextOStreamAdapters::SetSint32(cRZTextOStream *self, void *, int32_t value)
{
    return self->cRZTextOStream::SetSint32(value);
}
uint32_t __fastcall cRZTextOStreamAdapters::SetUint32(cRZTextOStream *self, void *, uint32_t value)
{
    return self->cRZTextOStream::SetUint32(value);
}
uint32_t __fastcall cRZTextOStreamAdapters::SetSint64(cRZTextOStream *self, void *, int64_t value)
{
    return self->cRZTextOStream::SetSint64(value);
}
uint32_t __fastcall cRZTextOStreamAdapters::SetUint64(cRZTextOStream *self, void *, uint64_t value)
{
    return self->cRZTextOStream::SetUint64(value);
}
uint32_t __fastcall cRZTextOStreamAdapters::SetFloat32(cRZTextOStream *self, void *, float value)
{
    return self->cRZTextOStream::SetFloat32(value);
}
uint32_t __fastcall cRZTextOStreamAdapters::SetFloat64(cRZTextOStream *self, void *, double value)
{
    return self->cRZTextOStream::SetFloat64(value);
}
uint32_t __fastcall cRZTextOStreamAdapters::SetGZStr(cRZTextOStream *self, void *, const cIGZString *text)
{
    return self->cRZTextOStream::SetGZStr(text);
}
uint32_t __fastcall cRZTextOStreamAdapters::SetVoid(cRZTextOStream *self, void *, const void *data, uint32_t size)
{
    return self->cRZTextOStream::SetVoid(data, size);
}

cRZTextODSStream *__fastcall cRZTextODSStreamAdapters::DeletingDestructor(cRZTextODSStream *self, void *,
                                                                          uint32_t flags)
{
    self->cRZTextODSStream::~cRZTextODSStream();
    if (flags & 1) ::operator delete(self, sizeof(cRZTextODSStream));
    return self;
}
uint8_t __fastcall cRZTextODSStreamAdapters::SetRZCharStr(cRZTextODSStream *self, void *, const char *text)
{
    return self->cRZTextODSStream::SetRZCharStr(text);
}

cRZOFStream *__fastcall cRZOFStreamAdapters::DeletingDestructor(cRZOFStream *self, void *, uint32_t flags)
{
    self->cRZOFStream::~cRZOFStream();
    if (flags & 1) ::operator delete(self, sizeof(cRZOFStream));
    return self;
}
uint32_t __fastcall cRZOFStreamAdapters::Flush(cRZOFStream *self, void *) { return self->cRZOFStream::Flush(); }
uint32_t __fastcall cRZOFStreamAdapters::SetSint8(cRZOFStream *self, void *, int8_t value)
{
    return self->cRZOFStream::SetSint8(value);
}
uint32_t __fastcall cRZOFStreamAdapters::SetUint8(cRZOFStream *self, void *, uint8_t value)
{
    return self->cRZOFStream::SetUint8(value);
}
uint32_t __fastcall cRZOFStreamAdapters::SetSint16(cRZOFStream *self, void *, int16_t value)
{
    return self->cRZOFStream::SetSint16(value);
}
uint32_t __fastcall cRZOFStreamAdapters::SetUint16(cRZOFStream *self, void *, uint16_t value)
{
    return self->cRZOFStream::SetUint16(value);
}
uint32_t __fastcall cRZOFStreamAdapters::SetSint32(cRZOFStream *self, void *, int32_t value)
{
    return self->cRZOFStream::SetSint32(value);
}
uint32_t __fastcall cRZOFStreamAdapters::SetUint32(cRZOFStream *self, void *, uint32_t value)
{
    return self->cRZOFStream::SetUint32(value);
}
uint32_t __fastcall cRZOFStreamAdapters::SetSint64(cRZOFStream *self, void *, int64_t value)
{
    return self->cRZOFStream::SetSint64(value);
}
uint32_t __fastcall cRZOFStreamAdapters::SetUint64(cRZOFStream *self, void *, uint64_t value)
{
    return self->cRZOFStream::SetUint64(value);
}
uint32_t __fastcall cRZOFStreamAdapters::SetFloat32(cRZOFStream *self, void *, float value)
{
    return self->cRZOFStream::SetFloat32(value);
}
uint32_t __fastcall cRZOFStreamAdapters::SetFloat64(cRZOFStream *self, void *, double value)
{
    return self->cRZOFStream::SetFloat64(value);
}
uint8_t __fastcall cRZOFStreamAdapters::SetRZCharStr(cRZOFStream *self, void *, const char *text)
{
    return self->cRZOFStream::SetRZCharStr(text);
}
uint32_t __fastcall cRZOFStreamAdapters::SetGZStr(cRZOFStream *self, void *, const cIGZString *text)
{
    return self->cRZOFStream::SetGZStr(text);
}
uint32_t __fastcall cRZOFStreamAdapters::SetVoid(cRZOFStream *self, void *, const void *data, uint32_t size)
{
    return self->cRZOFStream::SetVoid(data, size);
}

// ---- cRZIFStream ----

cRZIFStream::cRZIFStream(const cIGZString &path, uint8_t binary, uint32_t order) : cRZIStream(order)
{
    static_assert(offsetof(cRZIFStream, mStream) == 0x10, "cRZIFStream: stream at +0x10");
    static_assert(offsetof(cRZIFStream, mBinary) == 0x14, "cRZIFStream: binary flag at +0x14");
    std::ifstream *stream = static_cast<std::ifstream *>(::operator new(sizeof(std::ifstream), std::nothrow));
    if (stream) {
        const cRZString name = rzfilestreams::ConvertPath(path);
        stream = ::new (stream) std::ifstream(name.ToChar(), InputMode(binary), kShareDenyNone);
    }
    mStream = stream;
    mBinary = binary;
    mStream->unsetf(std::ios::skipws);
}

cRZIFStream::~cRZIFStream() noexcept(false)
{
    delete mStream;
}

bool cRZIFStream::Good() const
{
    return StreamGood(*mStream) != 0;
}

uint32_t cRZIFStream::Skip(uint32_t count)
{
    mStream->ignore(static_cast<std::streamsize>(count), std::char_traits<char>::eof());
    return Good();
}

bool cRZIFStream::GetSint8(int8_t *value)
{
    if (mBinary) return cRZIStream::GetSint8(value);
    *mStream >> *reinterpret_cast<char *>(value);
    return Good();
}

bool cRZIFStream::GetUint8(uint8_t *value)
{
    return cRZIFStream::GetSint8(reinterpret_cast<int8_t *>(value));
}

bool cRZIFStream::GetSint16(int16_t *value)
{
    if (mBinary) return cRZIStream::GetSint16(value);
    *mStream >> *value;
    return Good();
}

bool cRZIFStream::GetUint16(uint16_t *value)
{
    if (mBinary) return cRZIStream::GetSint16(reinterpret_cast<int16_t *>(value));
    *mStream >> *value;
    return Good();
}

bool cRZIFStream::GetSint32(int32_t *value)
{
    if (mBinary) return cRZIStream::GetSint32(value);
    *mStream >> *reinterpret_cast<long *>(value);
    return Good();
}

bool cRZIFStream::GetUint32(uint32_t *value)
{
    if (mBinary) return cRZIStream::GetSint32(reinterpret_cast<int32_t *>(value));
    *mStream >> *reinterpret_cast<unsigned long *>(value);
    return Good();
}

bool cRZIFStream::GetSint64(int64_t *value)
{
    if (mBinary) return cRZIStream::GetSint64(value);
    char digits[kDigitBufferSize] = {};
    int length = 0;
    int count = 0;
    char c;
    if (GetUint8(reinterpret_cast<uint8_t *>(&c))) {
        bool collect;
        if (c == '-' || c == '+') {
            length = 1;
            digits[0] = c;
            collect = true;
        } else if (static_cast<uint8_t>(c - '0') <= 9) {
            length = 1;
            count = 1;
            digits[0] = c;
            collect = true;
        } else {
            collect = digits[0] != 0; // see the header: the original reads an uninitialised byte here
        }
        if (collect) {
            do {
                if (!GetUint8(reinterpret_cast<uint8_t *>(&c))) break;
                digits[length++] = c;
                ++count;
            } while (count <= kMaxDigits);
        }
    }
    digits[length] = 0;
    *value = static_cast<int64_t>(rztext::ParseInt64(digits));
    return Good();
}

bool cRZIFStream::GetUint64(uint64_t *value)
{
    if (mBinary) return cRZIStream::GetSint64(reinterpret_cast<int64_t *>(value));
    char digits[kDigitBufferSize];
    int length = 0;
    char c;
    if (GetUint8(reinterpret_cast<uint8_t *>(&c))) {
        const bool digit = static_cast<uint8_t>(c - '0') <= 9;
        if (digit || c == '+') {
            if (c != '+') digits[length++] = c;
            do {
                if (!GetUint8(reinterpret_cast<uint8_t *>(&c))) break;
                digits[length++] = c;
            } while (length <= kMaxDigits);
        }
    }
    digits[length] = 0;
    *value = static_cast<uint64_t>(rztext::ParseInt64(digits));
    return Good();
}

bool cRZIFStream::GetFloat32(float *value)
{
    if (mBinary) return cRZIStream::GetFloat32(value);
    *mStream >> *value;
    return Good();
}

bool cRZIFStream::GetFloat64(double *value)
{
    if (mBinary) return cRZIStream::GetFloat64(value);
    *mStream >> *value;
    return Good();
}

uint8_t cRZIFStream::GetRZCharStr(char *buffer, uint32_t size)
{
    if (mBinary) return cRZIStream::GetRZCharStr(buffer, size);
    mStream->get(buffer, static_cast<std::streamsize>(size), '\0');
    return Good();
}

uint8_t cRZIFStream::GetGZStr(cIGZString *text)
{
    if (mBinary) return cRZIStream::GetGZStr(text);
    cRZString collected;
    char c = 0;
    // ORIGINAL-BUG (see the header): the original keeps looping after a failed read.
    while (*mStream >> c, !mStream->fail() && c != 0) collected.mString.push_back(c);
    text->Copy(*collected.AsInterface());
    return Good();
}

uint32_t cRZIFStream::GetError()
{
    return StateOf(mStream) != 0 ? 1 : 0;
}

uint32_t cRZIFStream::GetVoid(void *data, uint32_t size)
{
    mStream->read(static_cast<char *>(data), static_cast<std::streamsize>(size));
    return Good();
}

// The hook rows' entry points.
cRZIFStream *__fastcall cRZIFStreamAdapters::DeletingDestructor(cRZIFStream *self, void *, uint32_t flags)
{
    self->cRZIFStream::~cRZIFStream();
    if (flags & 1) ::operator delete(self, sizeof(cRZIFStream));
    return self;
}
uint32_t __fastcall cRZIFStreamAdapters::Skip(cRZIFStream *self, void *, uint32_t count)
{
    return self->cRZIFStream::Skip(count);
}
bool __fastcall cRZIFStreamAdapters::GetSint8(cRZIFStream *self, void *, int8_t *value)
{
    return self->cRZIFStream::GetSint8(value);
}
bool __fastcall cRZIFStreamAdapters::GetSint16(cRZIFStream *self, void *, int16_t *value)
{
    return self->cRZIFStream::GetSint16(value);
}
bool __fastcall cRZIFStreamAdapters::GetUint16(cRZIFStream *self, void *, uint16_t *value)
{
    return self->cRZIFStream::GetUint16(value);
}
bool __fastcall cRZIFStreamAdapters::GetSint32(cRZIFStream *self, void *, int32_t *value)
{
    return self->cRZIFStream::GetSint32(value);
}
bool __fastcall cRZIFStreamAdapters::GetUint32(cRZIFStream *self, void *, uint32_t *value)
{
    return self->cRZIFStream::GetUint32(value);
}
bool __fastcall cRZIFStreamAdapters::GetSint64(cRZIFStream *self, void *, int64_t *value)
{
    return self->cRZIFStream::GetSint64(value);
}
bool __fastcall cRZIFStreamAdapters::GetUint64(cRZIFStream *self, void *, uint64_t *value)
{
    return self->cRZIFStream::GetUint64(value);
}
bool __fastcall cRZIFStreamAdapters::GetFloat32(cRZIFStream *self, void *, float *value)
{
    return self->cRZIFStream::GetFloat32(value);
}
bool __fastcall cRZIFStreamAdapters::GetFloat64(cRZIFStream *self, void *, double *value)
{
    return self->cRZIFStream::GetFloat64(value);
}
uint8_t __fastcall cRZIFStreamAdapters::GetRZCharStr(cRZIFStream *self, void *, char *buffer, uint32_t size)
{
    return self->cRZIFStream::GetRZCharStr(buffer, size);
}
uint8_t __fastcall cRZIFStreamAdapters::GetGZStr(cRZIFStream *self, void *, cIGZString *text)
{
    return self->cRZIFStream::GetGZStr(text);
}
uint32_t __fastcall cRZIFStreamAdapters::GetVoid(cRZIFStream *self, void *, void *data, uint32_t size)
{
    return self->cRZIFStream::GetVoid(data, size);
}
