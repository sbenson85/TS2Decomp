#include "gz/cSLTokenSerialRecordIO.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistTokenRecord.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"

#include <cstdio>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cSLTokenSerialRecordIO_vftable=??_7cSLTokenSerialRecordIO@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cSLTokenSerialRecordIO_Text_vftable=??_7cSLTokenSerialRecordIO_Text@@6B@")

// ---- binary ----

cSLTokenSerialRecordIO::cSLTokenSerialRecordIO(cIGZPersistDBSerialRecord *record)
    : mpRecord(record), mPosition(sizeof(uint32_t)), mLimit(record->GetSize())
{
}

bool cSLTokenSerialRecordIO::Advance(uint32_t size)
{
    mPosition += size;
    return mPosition < mLimit;
}

bool cSLTokenSerialRecordIO::ReadDef(cGZPersistTokenDef *def)
{
    return Advance(sizeof(*def)) && mpRecord->GetFieldUint32(&def->id) && mpRecord->GetFieldUint16(&def->type) &&
           mpRecord->GetFieldUint16(&def->count);
}

bool cSLTokenSerialRecordIO::Read(uint8_t *out) { return Advance(sizeof(*out)) && mpRecord->GetFieldUint8(out); }
bool cSLTokenSerialRecordIO::Read(int8_t *out) { return Advance(sizeof(*out)) && mpRecord->GetFieldSint8(out); }
bool cSLTokenSerialRecordIO::Read(uint16_t *out) { return Advance(sizeof(*out)) && mpRecord->GetFieldUint16(out); }
bool cSLTokenSerialRecordIO::Read(int16_t *out) { return Advance(sizeof(*out)) && mpRecord->GetFieldSint16(out); }
bool cSLTokenSerialRecordIO::Read(uint32_t *out) { return Advance(sizeof(*out)) && mpRecord->GetFieldUint32(out); }
bool cSLTokenSerialRecordIO::Read(int32_t *out) { return Advance(sizeof(*out)) && mpRecord->GetFieldSint32(out); }
bool cSLTokenSerialRecordIO::Read(uint64_t *out) { return Advance(sizeof(*out)) && mpRecord->GetFieldUint64(out); }
bool cSLTokenSerialRecordIO::Read(int64_t *out) { return Advance(sizeof(*out)) && mpRecord->GetFieldSint64(out); }
bool cSLTokenSerialRecordIO::Read(float *out) { return Advance(sizeof(*out)) && mpRecord->GetFieldFloat32(out); }
bool cSLTokenSerialRecordIO::Read(double *out) { return Advance(sizeof(*out)) && mpRecord->GetFieldFloat64(out); }

// The serial record bounds its own reads, so GetFieldString takes no bytes from past the end. The length is only known
// afterwards, so the position follows it, and a string may end exactly where the record does.
bool cSLTokenSerialRecordIO::Read(cRZString *out)
{
    if (!mpRecord->GetFieldString(out)) return false;
    mPosition += out->Strlen() + sizeof(uint32_t);
    return mPosition <= mLimit;
}

// A key is stored as type, group and instance.
bool cSLTokenSerialRecordIO::Read(cGZPersistResourceKey *out)
{
    return Advance(3 * sizeof(uint32_t)) && mpRecord->GetFieldResKey(out);
}

// ORIGINAL-BUG (0x9bcfb0): only the id's write is checked.
bool cSLTokenSerialRecordIO::WriteDef(const cRZString &, const cGZPersistTokenDef &def)
{
    if (!mpRecord->SetFieldUint32(def.id)) return false;
    mpRecord->SetFieldUint16(def.type);
    mpRecord->SetFieldUint16(def.count);
    return true;
}

bool cSLTokenSerialRecordIO::Write(const uint8_t *value) { return mpRecord->SetFieldUint8(*value); }
bool cSLTokenSerialRecordIO::Write(const int8_t *value) { return mpRecord->SetFieldSint8(*value); }
bool cSLTokenSerialRecordIO::Write(const uint16_t *value) { return mpRecord->SetFieldUint16(*value); }
bool cSLTokenSerialRecordIO::Write(const int16_t *value) { return mpRecord->SetFieldSint16(*value); }
bool cSLTokenSerialRecordIO::Write(const uint32_t *value) { return mpRecord->SetFieldUint32(*value); }
bool cSLTokenSerialRecordIO::Write(const int32_t *value) { return mpRecord->SetFieldSint32(*value); }
bool cSLTokenSerialRecordIO::Write(const uint64_t *value) { return mpRecord->SetFieldUint64(*value); }
bool cSLTokenSerialRecordIO::Write(const int64_t *value) { return mpRecord->SetFieldSint64(*value); }
bool cSLTokenSerialRecordIO::Write(const float *value) { return mpRecord->SetFieldFloat32(*value); }
bool cSLTokenSerialRecordIO::Write(const double *value) { return mpRecord->SetFieldFloat64(*value); }
bool cSLTokenSerialRecordIO::Write(const cRZString *value) { return mpRecord->SetFieldString(value); }
bool cSLTokenSerialRecordIO::Write(const cGZPersistResourceKey *value) { return mpRecord->SetFieldResKey(value); }

// ---- text ----

namespace {
constexpr char kValueEnd = ',';
} // namespace

bool cSLTokenSerialRecordIO_Text::NextChar(char &c)
{
    return Advance(1) && mpRecord->GetFieldVoid(&c, 1);
}

bool cSLTokenSerialRecordIO_Text::ReadToken(cRZString &token, char delimiter)
{
    token.mString.clear();
    // ORIGINAL-BUG (0x9baa80): `c` is not initialised there, and it is looked at before the read's result is. So the
    // first character at the end of the record is whatever the stack held (0 here), and later ones repeat the last
    // character: a token that fails ends with that character twice.
    char c = 0;
    for (;;) {
        bool ok = NextChar(c);
        if (c == delimiter) {
            // ORIGINAL-BUG (0x9baa80): the terminator becomes part of the token, so a string value is one character
            // longer than its text, and blanks before the delimiter are never trimmed.
            token.mString += '\0';
            rzini::TrimBoth(token);
            return true;
        }
        if (c == ';') {
            do {
                if (!ok) return false;
                ok = NextChar(c);
            } while (c != '\r');
        } else if (c != '\n') {
            if (c == '\r' || c == '\t') c = ' ';
            token.mString += c;
        }
        if (!ok) return false;
    }
}

template <class T> bool cSLTokenSerialRecordIO_Text::ReadNumber(const char *format, T *out, char delimiter)
{
    cRZString token;
    if (!ReadToken(token, delimiter)) return false;
    if (std::sscanf(token.ToChar(), format, out) == 1) return true;
    *out = 0;
    return false;
}

bool cSLTokenSerialRecordIO_Text::ReadUint32(uint32_t *out, char delimiter) { return ReadNumber("%u", out, delimiter); }

bool cSLTokenSerialRecordIO_Text::ReadDef(cGZPersistTokenDef *def)
{
    cRZString text;
    uint32_t id;
    uint32_t type;
    uint32_t count;
    // The name is not kept, and neither is what stands between ']' and '='.
    if (!ReadToken(text, '[') || !ReadUint32(&id, ',') || !ReadUint32(&type, ',') || !ReadUint32(&count, ']') ||
        !ReadToken(text, '='))
        return false;
    // As in the original (0x9bb940): type and count are parsed as 32 bits and their upper halves dropped.
    def->id = id;
    def->type = static_cast<uint16_t>(type);
    def->count = static_cast<uint16_t>(count);
    return true;
}

// ORIGINAL-BUG (0x9bb1a0, 0x9bb1c0): the value is stored even when the token could not be read. The number is not
// initialised there, and its stack slot holds the reader's own `this`: the low byte or word of that address is stored.
// It is 0 here.
bool cSLTokenSerialRecordIO_Text::Read(uint8_t *out)
{
    uint32_t value = 0;
    const bool ok = ReadUint32(&value, kValueEnd);
    *out = static_cast<uint8_t>(value);
    return ok;
}

// "%u" accepts a sign, so negative numbers survive the conversion.
bool cSLTokenSerialRecordIO_Text::Read(int8_t *out)
{
    uint32_t value = 0;
    const bool ok = ReadUint32(&value, kValueEnd);
    *out = static_cast<int8_t>(value);
    return ok;
}

bool cSLTokenSerialRecordIO_Text::Read(uint16_t *out)
{
    uint32_t value = 0;
    const bool ok = ReadUint32(&value, kValueEnd);
    *out = static_cast<uint16_t>(value);
    return ok;
}

bool cSLTokenSerialRecordIO_Text::Read(int16_t *out)
{
    uint32_t value = 0;
    const bool ok = ReadUint32(&value, kValueEnd);
    *out = static_cast<int16_t>(value);
    return ok;
}

bool cSLTokenSerialRecordIO_Text::Read(uint32_t *out) { return ReadUint32(out, kValueEnd); }
bool cSLTokenSerialRecordIO_Text::Read(int32_t *out) { return ReadNumber("%d", out, kValueEnd); }
bool cSLTokenSerialRecordIO_Text::Read(int64_t *out) { return ReadNumber("%I64d", out, kValueEnd); }
bool cSLTokenSerialRecordIO_Text::Read(double *out) { return ReadNumber("%lf", out, kValueEnd); }

bool cSLTokenSerialRecordIO_Text::Read(float *out)
{
    cRZString token;
    if (!ReadToken(token, kValueEnd)) return false;
    double value = 0.0;
    const bool ok = std::sscanf(token.ToChar(), "%lf", &value) == 1;
    *out = ok ? static_cast<float>(value) : 0.0f;
    return ok;
}

bool cSLTokenSerialRecordIO_Text::Read(cRZString *out) { return ReadToken(*out, kValueEnd); }

// ORIGINAL-BUG (0x9bb470): a key is three numbers, and its fourth field is left as it was.
bool cSLTokenSerialRecordIO_Text::Read(cGZPersistResourceKey *out)
{
    uint32_t type;
    uint32_t group;
    uint32_t instance;
    if (!Read(&type) || !Read(&group) || !Read(&instance)) return false;
    out->type = type;
    out->group = group;
    out->instance = instance;
    return true;
}

// "%d" for the unsigned id is the original's: an id from 0x80000000 is written as a negative number, which "%u" reads back
// as the same id. The 16-bit type and count are never negative.
bool cSLTokenSerialRecordIO_Text::WriteDef(const cRZString &name, const cGZPersistTokenDef &def)
{
    cRZString text;
    text.Sprintf("%c%c%s[ %d, %d, %d ]= ", '\r', '\n', name.ToChar(), def.id, def.type, def.count);
    return mpRecord->SetFieldVoid(text.ToChar(), text.Strlen());
}

template <class T> bool cSLTokenSerialRecordIO_Text::WriteFormatted(const char *format, T value)
{
    cRZString text;
    text.Sprintf(format, value);
    return mpRecord->SetFieldVoid(text.ToChar(), text.Strlen());
}

bool cSLTokenSerialRecordIO_Text::Write(const uint8_t *value) { return WriteFormatted("%u, ", *value); }
bool cSLTokenSerialRecordIO_Text::Write(const int8_t *value) { return WriteFormatted("%d, ", *value); }
bool cSLTokenSerialRecordIO_Text::Write(const uint16_t *value) { return WriteFormatted("%u, ", *value); }
bool cSLTokenSerialRecordIO_Text::Write(const int16_t *value) { return WriteFormatted("%d, ", *value); }
bool cSLTokenSerialRecordIO_Text::Write(const uint32_t *value) { return WriteFormatted("%u, ", *value); }
bool cSLTokenSerialRecordIO_Text::Write(const int32_t *value) { return WriteFormatted("%d, ", *value); }
bool cSLTokenSerialRecordIO_Text::Write(const uint64_t *value) { return WriteFormatted("%I64u, ", *value); }
bool cSLTokenSerialRecordIO_Text::Write(const int64_t *value) { return WriteFormatted("%I64d, ", *value); }
// ORIGINAL-BUG (0x9bc840, 0x9bc910): the numbers lose precision in the text form: "%f" keeps six decimals (a small float
// becomes 0), "%g" six significant digits.
bool cSLTokenSerialRecordIO_Text::Write(const float *value) { return WriteFormatted("%f, ", *value); }
bool cSLTokenSerialRecordIO_Text::Write(const double *value) { return WriteFormatted("%g, ", *value); }
bool cSLTokenSerialRecordIO_Text::Write(const cRZString *value) { return WriteFormatted("%s, ", value->ToChar()); }

bool cSLTokenSerialRecordIO_Text::Write(const cGZPersistResourceKey *value)
{
    return Write(&value->type) && Write(&value->group) && Write(&value->instance);
}

// ---- RVA hook adapters ----

using IOAdapters = cSLTokenSerialRecordIOAdapters;
using TextAdapters = cSLTokenSerialRecordIO_TextAdapters;

cSLTokenSerialRecordIO *__fastcall IOAdapters::Construct(Self *self, void *, cIGZPersistDBSerialRecord *record)
{
    return ::new (self) cSLTokenSerialRecordIO(record);
}

cSLTokenSerialRecordIO *__fastcall IOAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~cSLTokenSerialRecordIO();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall IOAdapters::ReadDef(Self *self, void *, cGZPersistTokenDef *def)
{
    [[msvc::forceinline_calls]] return self->Self::ReadDef(def);
}

bool __fastcall IOAdapters::WriteDef(Self *self, void *, const cRZString &name, const cGZPersistTokenDef &def)
{
    [[msvc::forceinline_calls]] return self->Self::WriteDef(name, def);
}

bool __fastcall TextAdapters::ReadDef(Self *self, void *, cGZPersistTokenDef *def)
{
    [[msvc::forceinline_calls]] return self->Self::ReadDef(def);
}

bool __fastcall TextAdapters::WriteDef(Self *self, void *, const cRZString &name, const cGZPersistTokenDef &def)
{
    [[msvc::forceinline_calls]] return self->Self::WriteDef(name, def);
}

bool __fastcall TextAdapters::ReadToken(Self *self, void *, cRZString &token, char delimiter)
{
    [[msvc::forceinline_calls]] return self->ReadToken(token, delimiter);
}

bool __fastcall TextAdapters::ReadUint32(Self *self, void *, uint32_t *out, char delimiter)
{
    [[msvc::forceinline_calls]] return self->ReadUint32(out, delimiter);
}
