// cPropertySetUint32XmlReader: see cPropertySetUint32XmlReader.h.
#include "gz/cPropertySetUint32XmlReader.h"

#include "gz/cGZAny.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZVariant.h"

#include <cstring>

void cPropertySetUint32XmlReader::CheckLayout()
{
    static_assert(offsetof(cPropertySetUint32XmlReader, mRefCount) == 0x08);
    static_assert(offsetof(cPropertySetUint32XmlReader, mProperties) == 0x0c);
    static_assert(offsetof(cPropertySetUint32XmlReader, mAttributes) == 0x10);
    static_assert(offsetof(cPropertySetUint32XmlReader, mText) == 0x18);
}

namespace {

constexpr uint32_t kUnknownIid = 1;

// A property's key: the CRC24 of its name, marked as a hashed one.
constexpr uint32_t kHashedKey = 0xff000000;

bool StartsWithDigit(const cRZString &text)
{
    const char first = *text.ToChar();
    return first >= '0' && first <= '9';
}

} // namespace

cIGZPropertySetUint32XmlReader *__cdecl cPropertySetUint32XmlReader::Create()
{
    return new cPropertySetUint32XmlReader;
}

cPropertySetUint32XmlReader::cPropertySetUint32XmlReader() = default;
cPropertySetUint32XmlReader::~cPropertySetUint32XmlReader() = default;

bool cPropertySetUint32XmlReader::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kUnknownIid:
    case cIGZPropertySetUint32XmlReader::kIid:
        *out = static_cast<cIGZPropertySetUint32XmlReader *>(this);
        break;
    case kContentHandlerIid:
        *out = static_cast<cIGZExpatContentHandler *>(this);
        break;
    default:
        return false;
    }
    AddRef();
    return true;
}

// The last reference is not counted down: the object goes with its count at 1.
uint32_t cPropertySetUint32XmlReader::Release()
{
    if (mRefCount == 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cPropertySetUint32XmlReader::StartElement(const char *, const char **attributes, uint32_t attributeCount, uint32_t)
{
    mText.mString.clear();
    // The count is of names and values, so always even.
    for (; attributeCount != 0; attributeCount -= 2, attributes += 2)
        mAttributes[cRZString(attributes[0])].mString = attributes[1];
    return true;
}

bool cPropertySetUint32XmlReader::EndElement(const char *element)
{
    cRZString value(mText);
    cRZString name;
    for (const auto &[attribute, text] : mAttributes) {
        if (attribute.mString == "Name")
            name.mString = text.mString;
        else if (attribute.mString == "Value")
            value.mString = text.mString;
    }

    // "PropertyStringString", which a set with uint32 keys can't hold, is known to the original too: nothing is done for it.
    if (std::strcmp(element, "PropertyUint32String") == 0) {
        if (!name.IsEmpty() || !value.IsEmpty()) {
            gz::AnyString any(value);
            SetProperty(name, any);
        }
    } else if (std::strcmp(element, "PropertyUint32Uint32") == 0) {
        // ORIGINAL-BUG: a value that is no number leaves the element's attributes to the next one (0xb2f643, 0xb2f704).
        if (!StartsWithDigit(value)) return false;
        gz::AnyUint32 any(StringKeyParser::ParseNumber(value.ToChar()));
        SetProperty(name, any);
    } else if (std::strcmp(element, "PropertyUint32Float32") == 0) {
        if (!StartsWithDigit(value)) return false; // so no negative number either
        gz::AnyFloat32 any(cRZVariant(value).ValFloat32());
        SetProperty(name, any);
    }
    mAttributes.clear();
    return true;
}

void cPropertySetUint32XmlReader::SetProperty(const cRZString &name, cIGZAny &value)
{
    const uint32_t key = StringKeyParser::Crc24(name.ToChar(), false) | kHashedKey;
    mProperties->SetProperty(&key, &value);
}

bool cPropertySetUint32XmlReader::CharacterData(const char *text, uint32_t)
{
    // ORIGINAL-BUG: the length is ignored, though expat's text goes on to the end of its buffer (0xb2f473).
    mText.Append(cRZString(text));
    return true;
}
