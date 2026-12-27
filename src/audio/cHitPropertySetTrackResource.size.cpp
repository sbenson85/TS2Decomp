// cHitPropertySetTrackResource (lane 261223o): see cHitPropertySetTrackResource.h. The game built this module for size (/O1).
#include "audio/cHitPropertySetTrackResource.h"

#include "audio/HitTrackProperties.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySetSerializer.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"

#include <new>

namespace {

constexpr uint32_t kSerialRecordIid = 0xc56b8f08; // cIGZPersistDBSerialRecord

// The text form: "TKDT", a version, a name, then a number for each of these, all separated by commas, then "ETKD".
// A property the set does not have is left empty.
struct TextField {
    uint32_t property;
    bool hexadecimal;           // how WriteText writes it; ReadText takes either
    uint32_t sinceVersion = 0;  // the first version whose lines have it
};
constexpr TextField kTextFields[] = {
    {hittrack::kPatch, true},
    {hittrack::kTrackDataSource, true},
    {hittrack::kArgumentsType, false},
    {hittrack::kPriority, false},
    {hittrack::kControlGroup, false},
    {hittrack::kUnidentified25, false, 1},
    {hittrack::kPositional, false},
    {hittrack::kReferenceDistance, false},
    {hittrack::kEnvironmentModel, true},
    {hittrack::kDuckPriority, false},
    {hittrack::kLooped, false},
    {hittrack::kExternalVolume, false},
    {hittrack::kHitList, true},
    {hittrack::kUnidentified35, true},
    {hittrack::kSubtrack, true},
    {hittrack::kUnidentified3b, true},
    {hittrack::kStartDelay, false},
    {hittrack::kFadeInTime, false},
    {hittrack::kFadeOutTime, false},
    {hittrack::kSemitonesDown, false},
    {hittrack::kSemitonesUp, false},
    {hittrack::kPitch, false, 2},
    {hittrack::kVolume, false, 2},
    {hittrack::kExternalPan, false, 2},
    {hittrack::kFadeRegister, false, 2},
    {hittrack::kHeadRelative, false, 2},
    {hittrack::kInterruptible, false, 2},
};

// The text of a record: a number (the length of the rest, or already the text's first word), then the text.
constexpr uint32_t kTrackDataTag = 0x544b4432; // "2DKT": a word and the line's own "TKDT" follow it, both skipped

cRZString RecordText(cIGZIStream *stream)
{
    cRZString text;
    uint32_t tag = 0;
    cRZAutoRefCount<cIGZPersistDBSerialRecord> record;
    if (stream->QueryInterface(kSerialRecordIid, record.AsPPVoid())) {
        uint32_t size = record->GetSize();
        text.Resize(size);
        record->GetFieldUint32(&tag);
        if (tag == size - sizeof(tag)) {
            record->GetFieldUint32(&tag);
            size -= sizeof(tag);
        }
        record->GetFieldVoid(text.mString.data(), size - sizeof(tag));
    }
    return cRZString(text.ToChar() + (tag == kTrackDataTag ? 8 : 0));
}

// Takes the first field off `line`.
cRZString NextField(cRZString &line)
{
    cRZString field;
    rzini::SplitOff(line, ",", field);
    return field;
}

} // namespace

// 0xb2e226
bool cHitPropertySetTrackResource::QueryInterface(uint32_t riid, void **out)
{
    if (riid != cIHitResource::kIid && riid != cIHitResource::kPersistResourceIid)
        return cGZPropertySetUint32::QueryInterface(riid, out);
    *out = static_cast<cIHitResource *>(this);
    AddRef();
    return true;
}

// 0xb2fa56
bool cHitPropertySetTrackResource::Read(cIGZIStream *stream, uint32_t a, uint32_t b)
{
    SetNumber(hittrack::kOwnSound, mKey.instance);
    if (mKey.type == kTextType) return ReadText(stream, a, b);
    cGZPropertySetSerializerUint32 serializer;
    return serializer.Read(stream, this);
}

// 0xb309ce
bool cHitPropertySetTrackResource::Write(cIGZOStream *stream, uint32_t a, uint32_t b)
{
    switch (mKey.type) {
    case kTextType: return WriteText(stream, a, b);
    case kXmlType: return WriteXml(stream, a, b);
    default: return false;
    }
}

// 0xb2d530
bool cHitPropertySetTrackResource::Clone(uint32_t riid, void **out)
{
    auto *const clone = new cHitPropertySetTrackResource(mKey);
    clone->CopyFrom(this);
    if (clone->QueryInterface(riid, out)) return true;
    delete clone; // DEVIATION(leak-fix): 0xb2d530 forgets the copy when it does not have the interface
    return false;
}

void cHitPropertySetTrackResource::SetNumber(uint32_t property, uint32_t value)
{
    gz::AnyUint32 number(value);
    SetProperty(&property, &number);
}

// slot 15, 0xb2fac9
bool cHitPropertySetTrackResource::ReadText(cIGZIStream *stream, uint32_t, uint32_t)
{
    cRZString line = RecordText(stream);
    NextField(line); // "TKDT"
    const uint32_t version = StringKeyParser::ParseNumber(NextField(line).ToChar());
    NextField(line); // the name

    bool positional = false;
    for (const TextField &field : kTextFields) {
        if (version < field.sinceVersion) continue;
        const cRZString text = NextField(line);
        const uint32_t value = text.IsEmpty() ? 0 : StringKeyParser::ParseNumber(text.ToChar());

        if (field.property == hittrack::kEnvironmentModel) {
            const uint32_t standard = positional ? hittrack::kSem3dDefault : hittrack::kSem2dDefault;
            SetNumber(field.property, value ? value : standard);
            continue;
        }
        if (text.IsEmpty()) continue;
        if (field.property == hittrack::kPatch && value == mKey.instance) return false;
        if (field.property == hittrack::kPositional) positional = value != 0;
        SetNumber(field.property, value);
    }
    return true;
}

// slot 16, 0xb30a8c
bool cHitPropertySetTrackResource::WriteText(cIGZOStream *stream, uint32_t, uint32_t)
{
    cRZString line("TKDT,2,,"); // version 2, without a name
    for (const TextField &field : kTextFields) {
        gz::AnyUint32 value(0);
        cRZString text(",");
        if (GetPropertyValue(&field.property, &value))
            text.Sprintf(field.hexadecimal ? "0x%08lx," : "%ld,", value.mValue);
        line += text.ToChar();
    }
    line += "ETKD";
    stream->SetVoid(line.ToChar(), line.Strlen());
    return true;
}

// slot 17, 0xb313cf (0xb3139d)
bool cHitPropertySetTrackResource::WriteXml(cIGZOStream *stream, uint32_t, uint32_t)
{
    cGZPropertySetSerializerUint32 serializer;
    return serializer.Write(stream, this, false);
}

// 0xb2ced5
cHitPropertySetTrackResource *__fastcall cHitPropertySetTrackResourceAdapters::Construct(void *memory, void *,
                                                                                        const cGZPersistResourceKey &key)
{
    return ::new (memory) cHitPropertySetTrackResource(key);
}
