#pragma once
// The bodies of the property-set serializer delegates, cGZPropertySetSerializerBinaryT<Traits> and
// cGZPropertySetSerializerXmlT<Traits> (declared in src/gz/cGZPropertySetSerializer.h), one template for both key types as in
// the original. Include only where an instantiation is made: cGZPropertySetSerializer.cpp / cGZPropertySetSerializerXml.cpp
// (string keys, /O2 like the original's 0x551000-0x557400 module) and cGZPropertySetSerializerUint32Delegates.size.cpp (uint32
// keys, /O1 like 0x236be6-0x242e4d). Record formats: cGZPropertySetSerializer.h. Lanes DU / DV / DY (string bodies), EF (the
// shape), EU (the template, the uint32 instantiation).
#include "gz/cGZPropertySetSerializer.h"

#include "game/vtable.h"
#include "gz/CommandParser.h" // nGZCommandParser::FormatDecimal
#include "gz/cGZAny.h"
#include "gz/cGZExpatXmlParser.h" // the framework parser class (kClassId)
#include "gz/cGZPropertySet.h"
#include "gz/cGZXmlWriter.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "misc/HexParse.h"
#include "rz/cRZIniFile.h" // cRZIniStringHelpers::TrimBoth
#include "rz/cRZString.h"
#include "rz/RZTextParse.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <type_traits>
#include <vector>
#include "ifaces/cIGZCOM.h"

namespace gzpropser_detail {

// The set through its interface (the set argument is the interface pointer).
template <class Traits>
cIGZPropertySetT<Traits> *Properties(typename cGZPropertySetSerializerTraits<Traits>::Set *set)
{
    return static_cast<cIGZPropertySetT<Traits> *>(set);
}

inline cIGZString *Text(cRZString &s) { return s.AsInterface(); }

// XML: a key from the key attribute's text, and back.
inline void KeyFromText(cIGZString *text, GZServiceString *key)
{
    const uint32_t length = text->Strlen();
    key->assign(text->ToChar(), length);
}
inline void KeyFromText(cIGZString *text, uint32_t *key)
{
    *key = hexparse::ParseHex32(text->ToChar());
}
constexpr const char *kTypeIdFormat = "0x%08x"; // a type id, and a uint32 key
inline void KeyText(const GZServiceString *key, cRZString *text) { text->mString.assign(key->data(), key->size()); }
inline void KeyText(const uint32_t *key, cRZString *text) { text->Sprintf(kTypeIdFormat, *key); }

constexpr uint32_t kInitialReserve = 0x1fa0; // the byte-by-byte path's first reserve
constexpr const char *kUint32Format = "%u";  // an AnyUint32's text
constexpr const char *kSint32Format = "%d";  // an AnySint32's text
constexpr const char *kTrueText = "true";
constexpr const char *kFalseText = "false";
constexpr int kDecimalBufferSize = 0x100;       // an AnyFloat32's text: FormatDecimal into a 256-byte stack buffer
constexpr int kDecimalPrecision = 10;

} // namespace gzpropser_detail

// =============================================================================================================================
// Binary delegate

// string: the compiler's scalar deleting destructor 0x552160 around it; uint32: 0x236edd (the vtable store) and 0x237015.
template <class Traits> cGZPropertySetSerializerBinaryT<Traits>::~cGZPropertySetSerializerBinaryT() = default;

// slot 0 (string folded 0x555400, uint32 folded 0x237d6f: one body each with the dispatcher's): AddRef through slot 1.
template <class Traits> bool cGZPropertySetSerializerBinaryT<Traits>::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != gzpropser::kIid) return false;
    *out = static_cast<cIGZPropertySetSerializerT<Set> *>(this);
    AddRef();
    return true;
}

// slot 1 (folded 0x148fb0)
template <class Traits> uint32_t cGZPropertySetSerializerBinaryT<Traits>::AddRef()
{
    return ++mRefCount;
}

// slot 2 (folded 0x238690): the count goes down first; at 0 or below (signed) the deleting destructor (slot 5 with 1).
template <class Traits> uint32_t cGZPropertySetSerializerBinaryT<Traits>::Release()
{
    const int32_t count = static_cast<int32_t>(--mRefCount);
    if (count > 0) return static_cast<uint32_t>(count);
    delete this;
    return 0;
}

template <class Traits> bool cGZPropertySetSerializerBinaryT<Traits>::ReadKey(void *stream, Key *key)
{
    if constexpr (std::is_same_v<Key, GZServiceString>) {
        cRZString name;
        if (!ReadText(stream, &name)) return false;
        *key = GZServiceString(name.ToChar());
        return true;
    } else {
        uint32_t value;
        if (!static_cast<ifaces::cIGZIStream *>(stream)->GetUint32(&value)) return false;
        *key = value;
        return true;
    }
}

template <class Traits> bool cGZPropertySetSerializerBinaryT<Traits>::WriteKey(void *stream, const Key *key)
{
    if constexpr (std::is_same_v<Key, GZServiceString>) {
        // (The original also gives up on a heap key with a null buffer, which a std::string never has.)
        return WriteText(stream, key->c_str());
    } else {
        return static_cast<ifaces::cIGZOStream *>(stream)->SetUint32(*key);
    }
}

// u32 length, then that many bytes into the text (Resize first; no read for an empty text).
template <class Traits> bool cGZPropertySetSerializerBinaryT<Traits>::ReadText(void *stream, cRZString *text)
{
    auto *in = static_cast<ifaces::cIGZIStream *>(stream);
    uint32_t length;
    if (!in->GetUint32(&length)) return false;
    text->AsInterface()->Resize(length);
    if (length == 0) return true;
    return in->GetVoid(text->mString.data(), length);
}

// A null text fails; else u32 strlen, then the bytes (none for an empty text).
template <class Traits> bool cGZPropertySetSerializerBinaryT<Traits>::WriteText(void *stream, const char *text)
{
    if (text == nullptr) return false;
    auto *out = static_cast<ifaces::cIGZOStream *>(stream);
    const uint32_t length = static_cast<uint32_t>(std::strlen(text));
    if (!out->SetUint32(length)) return false;
    if (length == 0) return true;
    return out->SetVoid(const_cast<char *>(text), length);
}

// Reads the magic (the traits' own: 0xcbe750e0 string, 0x2bea4862 uint32), the version (kept in mVersion; above 2 fails) and the
// count, then each property: type, key, value by type, stored with the set's SetProperty (its result ignored). Any failed read
// or unknown type returns 0 with the properties before it already set.
template <class Traits> bool cGZPropertySetSerializerBinaryT<Traits>::Read(void *stream, Set *set)
{
    auto *in = static_cast<ifaces::cIGZIStream *>(stream);
    auto *properties = gzpropser_detail::Properties<Traits>(set);
    uint32_t magic;
    if (!in->GetUint32(&magic)) return false;
    Key key{};
    if (magic != Policy::kMagic) return false;
    if (!in->GetUint16(&mVersion) || mVersion > 2) return false;
    uint32_t count;
    if (!in->GetUint32(&count)) return false;
    while (count != 0) {
        --count;
        uint32_t type;
        if (!in->GetUint32(&type)) return false;
        if (!ReadKey(stream, &key)) return false;
        switch (type) {
        case gzany::kTypeStringSet: {
            uint32_t strings;
            if (!in->GetUint32(&strings)) return false;
            // An empty set stored under the key (the set keeps a clone), then the strings go into the stored one.
            {
                gz::AnyStringSet empty;
                properties->SetProperty(&key, &empty);
            }
            // ORIGINAL-BUG: when the key already holds a value of another type, SetProperty fails and this is that
            // value: the strings are inserted into whatever lies at its +4 (a corrupt or hand-made record only).
            void *stored = properties->GetProperty(&key);
            for (uint32_t i = 0; i < strings; ++i) {
                cRZString text;
                if (!ReadText(stream, &text)) return false;
                if (stored) {
                    const GZString element(text.ToChar());
                    static_cast<gz::AnyStringSet *>(stored)->mSet.insert(element);
                }
            }
            break;
        }
        case gzany::kTypeString: {
            cRZString text;
            if (!ReadText(stream, &text)) return false;
            gz::AnyString value(*text.AsInterface());
            properties->SetProperty(&key, &value);
            break;
        }
        case gzany::kTypeSint32: {
            int32_t number;
            if (!in->GetSint32(&number)) return false;
            gz::AnySint32 value(number);
            properties->SetProperty(&key, &value);
            break;
        }
        case gzany::kTypeFloat32: {
            float number;
            if (!in->GetFloat32(&number)) return false;
            gz::AnyFloat32 value(number);
            properties->SetProperty(&key, &value);
            break;
        }
        case gzany::kTypeBoolean: {
            uint8_t flag = 0;
            if (!in->GetUint8(&flag)) return false;
            gz::AnyBoolean value(flag != 0);
            properties->SetProperty(&key, &value);
            break;
        }
        case gzany::kTypeUint32: {
            uint32_t number;
            if (!in->GetUint32(&number)) return false;
            gz::AnyUint32 value(number);
            properties->SetProperty(&key, &value);
            break;
        }
        default:
            return false;
        }
    }
    return true;
}

// Writes the set in its own order (GetFirst / GetNext): magic, version 2, count, then per property the type, the key and the
// value. An empty set writes nothing and returns 0 (GetFirst fails first). Texts are written up to their first NUL. At the end
// a stream with the record face is cut to its position (SetSize(GetPosition())).
template <class Traits> bool cGZPropertySetSerializerBinaryT<Traits>::Write(void *stream, Set *set, uint8_t)
{
    auto *out = static_cast<ifaces::cIGZOStream *>(stream);
    auto *properties = gzpropser_detail::Properties<Traits>(set);
    Key key{};
    void *value;
    if (!properties->GetFirst(&key, &value)) return false;
    if (!out->SetUint32(Policy::kMagic)) return false;
    if (!out->SetUint16(gzpropser::kBinaryVersionWritten)) return false;
    if (!out->SetUint32(properties->GetCount())) return false;
    do {
        const auto *any = static_cast<const cIGZAny *>(value);
        if (!out->SetUint32(any->GetType())) return false;
        if (!WriteKey(stream, &key)) return false;
        bool written;
        switch (any->GetType()) {
        case gzany::kTypeStringSet: {
            const auto *strings = static_cast<const gz::AnyStringSet *>(value);
            if (!out->SetUint32(static_cast<uint32_t>(strings->mSet.size()))) return false;
            for (const GZString &text : strings->mSet)
                if (!WriteText(stream, text.c_str())) return false;
            written = true;
            break;
        }
        case gzany::kTypeString:
            written = WriteText(stream, static_cast<const gz::AnyString *>(value)->mString->ToChar());
            break;
        case gzany::kTypeSint32:
            written = out->SetSint32(static_cast<const gz::AnySint32 *>(value)->mValue);
            break;
        case gzany::kTypeFloat32: {
            written = out->SetFloat32(static_cast<const gz::AnyFloat32 *>(value)->mValue);
            break;
        }
        case gzany::kTypeBoolean:
            written = out->SetUint8(static_cast<const gz::AnyBoolean *>(value)->mValue != 0);
            break;
        case gzany::kTypeUint32:
            written = out->SetUint32(static_cast<const gz::AnyUint32 *>(value)->mValue);
            break;
        default:
            written = false;
        }
        if (!written) return false;
    } while (properties->GetNext(&key, &value));

    cRZAutoRefCount<ifaces::cIGZPersistDBRecord> record;
    if (As<cIGZUnknown>(stream)->QueryInterface(gzpropser::kSeekableStreamIid, record.AsPPVoid())) {
        record->SetSize(record->GetPosition());
    }
    return true;
}

// ---- the binary delegate's RVA hooks' adapters (qualified calls, bodies inlined; see the header) ----

template <class Traits>
cGZPropertySetSerializerBinaryT<Traits> *__fastcall cGZPropertySetSerializerBinaryAdapters<Traits>::Construct(void *memory, void *)
{
    return ::new (memory) Self;
}

template <class Traits> void __fastcall cGZPropertySetSerializerBinaryAdapters<Traits>::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
}

template <class Traits>
bool __fastcall cGZPropertySetSerializerBinaryAdapters<Traits>::Read(Self *self, void *, void *stream, Set *set)
{
    [[msvc::forceinline_calls]] return self->Self::Read(stream, set);
}

template <class Traits>
bool __fastcall cGZPropertySetSerializerBinaryAdapters<Traits>::Write(Self *self, void *, void *stream, Set *set, uint8_t binary)
{
    [[msvc::forceinline_calls]] return self->Self::Write(stream, set, binary);
}

// The deleting destructor has no name to call without dispatch: its two steps by hand.
template <class Traits>
cGZPropertySetSerializerBinaryT<Traits> *__fastcall cGZPropertySetSerializerBinaryAdapters<Traits>::DeletingDestructor(Self *self, void *,
                                                                                                                     uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

template <class Traits>
bool __fastcall cGZPropertySetSerializerBinaryAdapters<Traits>::ReadKey(Self *self, void *, void *stream, Key *key)
{
    [[msvc::forceinline_calls]] return self->Self::ReadKey(stream, key);
}

template <class Traits>
bool __fastcall cGZPropertySetSerializerBinaryAdapters<Traits>::ReadText(Self *self, void *, void *stream, cRZString *text)
{
    [[msvc::forceinline_calls]] return self->Self::ReadText(stream, text);
}

template <class Traits>
bool __fastcall cGZPropertySetSerializerBinaryAdapters<Traits>::WriteKey(Self *self, void *, void *stream, const Key *key)
{
    [[msvc::forceinline_calls]] return self->Self::WriteKey(stream, key);
}

// =============================================================================================================================
// XML delegate

// The compiler stores both vtables, then each string is built. (The original writes every dword of the object, the small-
// string buffers included: the STL's string constructor zeroes its 16-byte buffer too, so nothing is left as it was.)
template <class Traits> cGZPropertySetSerializerXmlT<Traits>::cGZPropertySetSerializerXmlT() = default;

// (The compiler stores the two vtables back), then the strings, mText first. Slot 5 is the compiler's scalar deleting
// destructor around it.
template <class Traits> cGZPropertySetSerializerXmlT<Traits>::~cGZPropertySetSerializerXmlT() = default;

// slot 0 (the handler face's is the compiler's thunk): AddRef through slot 1.
template <class Traits> bool cGZPropertySetSerializerXmlT<Traits>::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1 || riid == gzpropser::kIid) {
        *out = static_cast<cIGZPropertySetSerializerT<Set> *>(this);
    } else if (riid == gzxml::kHandlerIid) {
        *out = static_cast<cIGZExpatContentHandler *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

// slot 1 (folded 0x145260)
template <class Traits> uint32_t cGZPropertySetSerializerXmlT<Traits>::AddRef()
{
    return ++mRefCount;
}

// slot 2 (folded 0x242830): the count goes down first; at 0 or below (signed) the deleting destructor (slot 5 with 1).
template <class Traits> uint32_t cGZPropertySetSerializerXmlT<Traits>::Release()
{
    const int32_t count = static_cast<int32_t>(--mRefCount);
    if (count > 0) return static_cast<uint32_t>(count);
    delete this;
    return 0;
}

template <class Traits> bool cGZPropertySetSerializerXmlT<Traits>::KeyFromString(cIGZString *text, Key *key)
{
    gzpropser_detail::KeyFromText(text, key);
    return true;
}

template <class Traits> void cGZPropertySetSerializerXmlT<Traits>::AssignRootName(cRZString *text)
{
    text->mString.assign(Policy::kRootName);
}

template <class Traits> bool cGZPropertySetSerializerXmlT<Traits>::KeyToText(const Key *key, cRZString *text)
{
    gzpropser_detail::KeyText(key, text);
    return true;
}

// slot 3: the whole stream into a buffer (in one read when the stream is seekable, else byte by byte), then one Parse call
// through a new expat parser object whose content handler is this object.
template <class Traits> bool cGZPropertySetSerializerXmlT<Traits>::Read(void *stream, Set *set)
{
    using namespace gzpropser_detail;
    cRZAutoRefCount<cIGZExpatXmlParser> parser;
    cIGZCOM *framework = GZCOM();
    framework->GetClassObject(cGZExpatXmlParser::kClassId, cIGZExpatXmlParser::kIid, parser.AsPPVoid());
    if (!parser) return false;
    if (!parser->SetContentHandler(this)) return false;

    std::vector<char> data;
    cRZAutoRefCount<ifaces::cIGZPersistDBRecord> seekable;
    if (static_cast<cIGZUnknown *>(stream)->QueryInterface(gzpropser::kSeekableStreamIid, seekable.AsPPVoid())) {
        data.resize(seekable->GetSize());
        char *begin = data.data();
        const uint32_t length = uint32_t(data.size());
        if (!static_cast<ifaces::cIGZIStream *>(stream)->GetVoid(begin, length)) return false;
    } else {
        data.reserve(kInitialReserve);
        uint8_t byte;
        while (static_cast<ifaces::cIGZIStream *>(stream)->GetSint8(&byte)) data.push_back(char(byte));
    }
    mTarget = set;
    return parser->Parse(data.data(), uint32_t(data.size()), true);
}

// slot 4: the set as XML through a new framework XML writer, in the set's own order (format in cGZPropertySetSerializer.h),
// then the writer's text into the stream in one SetVoid; a stream with the record face is then cut to its position. An empty
// set writes nothing and returns 0. A value of a type it does not know stops the writing with 0 and nothing reaches the
// stream. The writer escapes the texts, not this code.
template <class Traits> bool cGZPropertySetSerializerXmlT<Traits>::Write(void *stream, Set *set, uint8_t)
{
    using namespace gzpropser_detail;
    auto *properties = Properties<Traits>(set);
    if (properties->GetCount() == 0) return false;

    cRZAutoRefCount<cIGZXmlBufferWriter> document; // the cIGZXmlBufferWriter face
    cRZAutoRefCount<cIGZXmlWriter> writer;         // its cIGZXmlWriter face (released first)
    cIGZCOM *framework = GZCOM();
    if (!static_cast<uint8_t>(
            framework->GetClassObject(gzpropser::kXmlWriterClass, gzpropser::kXmlWriterClass, document.AsPPVoid())))
        return false;
    // (The QI's result is not checked: the writer class always has the face.)
    document->QueryInterface(gzpropser::kXmlWriterIid, writer.AsPPVoid());
    writer->StartDocument();

    cRZString root;
    AssignRootName(&root);
    writer->StartElement(root.ToChar());

    Key key{};
    cRZString valueText; // a value's text (reused from property to property)
    cRZString keyText;
    cRZString typeText;
    void *value = nullptr;
    properties->GetFirst(&key, &value); // (its result is not checked: the count was not 0)
    do {
        KeyToText(&key, &keyText);
        const auto *any = static_cast<const cIGZAny *>(value);
        typeText.Sprintf(kTypeIdFormat, any->GetType());
        const uint32_t type = any->GetType();
        const char *element;
        switch (type) {
        case gzany::kTypeFloat32: element = "AnyFloat32"; break;
        case gzany::kTypeSint32: element = "AnySint32"; break;
        case gzany::kTypeString: element = "AnyString"; break;
        case gzany::kTypeStringSet: element = "AnyStringSet"; break;
        case gzany::kTypeBoolean: element = "AnyBoolean"; break;
        case gzany::kTypeUint32: element = "AnyUint32"; break;
        default: return false;
        }
        writer->StartElement(element);
        writer->Attribute(Policy::kKeyAttribute, keyText.ToChar());
        writer->Attribute(Policy::kTypeAttribute, typeText.ToChar());
        switch (type) {
        case gzany::kTypeFloat32: {
            char digits[kDecimalBufferSize];
            digits[0] = 0;
            nGZCommandParser::FormatDecimal(double(static_cast<const gz::AnyFloat32 *>(value)->mValue), digits, kDecimalBufferSize,
                                            kDecimalPrecision);
            writer->Text(digits);
            break;
        }
        case gzany::kTypeSint32:
            valueText.Sprintf(kSint32Format, static_cast<const gz::AnySint32 *>(value)->mValue);
            writer->Text(valueText.ToChar());
            break;
        case gzany::kTypeString:
            *Text(valueText) = *static_cast<const gz::AnyString *>(value)->mString;
            writer->Text(valueText.ToChar());
            break;
        case gzany::kTypeStringSet:
            valueText.mString.clear();
            for (const GZString &member : static_cast<const gz::AnyStringSet *>(value)->mSet) {
                writer->StartElement(Policy::kElementName);
                writer->Text(member.c_str());
                writer->EndElement(Policy::kElementName);
            }
            break;
        case gzany::kTypeBoolean:
            writer->Text(static_cast<const gz::AnyBoolean *>(value)->mValue ? kTrueText : kFalseText);
            break;
        default: // kTypeUint32
            valueText.Sprintf(kUint32Format, static_cast<const gz::AnyUint32 *>(value)->mValue);
            writer->Text(valueText.ToChar());
            break;
        }
        writer->EndElement(element);
    } while (properties->GetNext(&key, &value));
    writer->EndElement(root.ToChar());

    const uint32_t length = document->GetLength();
    const char *text = document->GetText();
    if (!static_cast<uint8_t>(static_cast<ifaces::cIGZOStream *>(stream)->SetVoid(text, length))) return false;

    cRZAutoRefCount<ifaces::cIGZPersistDBRecord> record;
    if (As<cIGZUnknown>(stream)->QueryInterface(gzpropser::kSeekableStreamIid, record.AsPPVoid())) {
        record->SetSize(record->GetPosition());
    }
    return true;
}

// handler slot 5: text inside a property or an <Element> is appended to mText (its slot 20).
template <class Traits> bool cGZPropertySetSerializerXmlT<Traits>::CharacterData(const char *text, uint32_t length)
{
    if (mState == XmlReadState::kInProperty || mState == XmlReadState::kInElement)
        gzpropser_detail::Text(mText)->Append(text, length);
    return true;
}

// handler slot 3.
template <class Traits>
bool cGZPropertySetSerializerXmlT<Traits>::StartElement(const char *name, const char **attributes, uint32_t, uint32_t)
{
    using namespace gzpropser_detail;
    switch (mState) {
    case XmlReadState::kOutside: {
        // Only the root element (case-insensitive) opens the set.
        cRZString root;
        AssignRootName(&root);
        const bool isRoot = root.IsEqual(name, false);
        if (isRoot) mState = XmlReadState::kInRoot;
        return isRoot;
    }
    case XmlReadState::kInRoot: {
        // A property: its key and type attributes (case-insensitive names; the last of each wins).
        mValueType = 0;
        mKey.mString.clear();
        while (attributes && *attributes) {
            const char *attribute = attributes[0];
            const char *value = attributes[1];
            attributes += 2;
            if (_stricmp(Policy::kKeyAttribute, attribute) == 0) {
                mKey.mString.assign(value, std::strlen(value)); // (uint32: 0x1adad0, assign(const char *))
            } else if (_stricmp(Policy::kTypeAttribute, attribute) == 0) {
                mValueType = hexparse::ParseHex32(value);
            }
        }
        if (mKey.mString.size() == 0 || mValueType == 0) return false;
        mState = XmlReadState::kInProperty;
        mText.mString.clear();
        if (mValueType != gzany::kTypeStringSet) return true;

        // A StringSet: an empty one is stored now, and its members are inserted into the stored copy.
        Key key{};
        if (!KeyFromString(Text(mKey), &key)) return false;
        bool stored;
        {
            gz::AnyStringSet empty; // the original's local at 0x236cab
            stored = Properties<Traits>(mTarget)->SetProperty(&key, &empty);
        }
        if (!stored) return false;
        void *held = Properties<Traits>(mTarget)->GetProperty(&key);
        if (!held) return false;
        mStringSet = held;
        return true;
    }
    case XmlReadState::kInProperty:
        // Only a StringSet property has children: <Element>.
        if (!mStringSet || _stricmp(Policy::kElementName, name) != 0) return false;
        mText.mString.clear();
        mState = XmlReadState::kInElement;
        return true;
    case XmlReadState::kInElement:
        return false;
    default:
        return true;
    }
}

// handler slot 4.
template <class Traits> bool cGZPropertySetSerializerXmlT<Traits>::EndElement(const char *name)
{
    using namespace gzpropser_detail;
    switch (mState) {
    case XmlReadState::kOutside:
        return false;
    case XmlReadState::kInRoot:
        mState = XmlReadState::kOutside;
        return true;
    case XmlReadState::kInElement: {
        // The end of a StringSet member: its text joins the set.
        mState = XmlReadState::kInProperty;
        if (!mStringSet || _stricmp(Policy::kElementName, name) != 0) return false;
        GZString member(mText.mString.c_str());
        static_cast<gz::AnyStringSet *>(mStringSet)->mSet.insert(member);
        return true;
    }
    case XmlReadState::kInProperty:
        break;
    default:
        return true;
    }

    // The end of a property: its trimmed text converted by type and set under its key.
    mState = XmlReadState::kInRoot;
    rzini::TrimBoth(mText);
    Key key{};
    if (!KeyFromString(Text(mKey), &key)) return false;
    const char *text = mText.mString.c_str();
    auto *target = Properties<Traits>(mTarget);
    switch (mValueType) {
    case gzany::kTypeFloat32: {
        const float value = float(rztext::ParseDouble(text));
        gz::AnyFloat32 any(value);
        target->SetProperty(&key, &any);
        return true;
    }
    case gzany::kTypeSint32: {
        int32_t value = 0;
        if (std::sscanf(text, kSint32Format, &value) == 1) {
            gz::AnySint32 any(value);
            target->SetProperty(&key, &any);
        }
        return true;
    }
    case gzany::kTypeString: {
        gz::AnyString any(*Text(mText));
        target->SetProperty(&key, &any);
        return true;
    }
    case gzany::kTypeStringSet:
        mStringSet = nullptr; // its members were inserted as they ended
        return true;
    case gzany::kTypeBoolean: {
        gz::AnyBoolean any(Text(mText)->IsEqual(kTrueText, false));
        target->SetProperty(&key, &any);
        return true;
    }
    case gzany::kTypeUint32: {
        gz::AnyUint32 any(StringKeyParser::ParseNumber(text));
        target->SetProperty(&key, &any);
        return true;
    }
    default:
        return false; // an unknown type: nothing set
    }
}

// ---- the XML delegate's RVA hooks' adapters (qualified calls, bodies inlined; see the header) ----

template <class Traits>
cGZPropertySetSerializerXmlT<Traits> *__fastcall cGZPropertySetSerializerXmlAdapters<Traits>::Construct(void *memory, void *)
{
    return ::new (memory) Self;
}

template <class Traits> void __fastcall cGZPropertySetSerializerXmlAdapters<Traits>::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
}

// The deleting destructor has no name to call without dispatch: its two steps by hand.
template <class Traits>
cGZPropertySetSerializerXmlT<Traits> *__fastcall cGZPropertySetSerializerXmlAdapters<Traits>::DeletingDestructor(Self *self, void *,
                                                                                                               uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

template <class Traits>
bool __fastcall cGZPropertySetSerializerXmlAdapters<Traits>::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

template <class Traits> bool __fastcall cGZPropertySetSerializerXmlAdapters<Traits>::Read(Self *self, void *, void *stream, Set *set)
{
    [[msvc::forceinline_calls]] return self->Self::Read(stream, set);
}

template <class Traits>
bool __fastcall cGZPropertySetSerializerXmlAdapters<Traits>::Write(Self *self, void *, void *stream, Set *set, uint8_t binary)
{
    [[msvc::forceinline_calls]] return self->Self::Write(stream, set, binary);
}

template <class Traits>
bool __fastcall cGZPropertySetSerializerXmlAdapters<Traits>::KeyFromString(Self *self, void *, void *text, void *key)
{
    [[msvc::forceinline_calls]] return self->Self::KeyFromString(static_cast<cIGZString *>(text), static_cast<Key *>(key));
}

template <class Traits>
void __fastcall cGZPropertySetSerializerXmlAdapters<Traits>::AssignRootName(Self *self, void *, cRZString *text, const void *)
{
    [[msvc::forceinline_calls]] self->Self::AssignRootName(text);
}

template <class Traits>
bool __fastcall cGZPropertySetSerializerXmlAdapters<Traits>::KeyToText(Self *self, void *, const Key *key, cRZString *text)
{
    [[msvc::forceinline_calls]] return self->Self::KeyToText(key, text);
}

// The handler face's adapters: `this` is the +4 face (never null: the __assume drops the cast's null test).
template <class Traits>
bool __fastcall cGZPropertySetSerializerXmlAdapters<Traits>::StartElement(cIGZExpatContentHandler *face, void *, const char *name,
                                                                         const char **attributes, uint32_t unused3, uint32_t unused4)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::StartElement(name, attributes, unused3, unused4);
}

template <class Traits>
bool __fastcall cGZPropertySetSerializerXmlAdapters<Traits>::EndElement(cIGZExpatContentHandler *face, void *, const char *name)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::EndElement(name);
}

template <class Traits>
bool __fastcall cGZPropertySetSerializerXmlAdapters<Traits>::CharacterData(cIGZExpatContentHandler *face, void *, const char *text,
                                                                          uint32_t length)
{
    __assume(face != nullptr);
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::CharacterData(text, length);
}
