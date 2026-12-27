// Property sets (cGZPropertySet...: named or numbered values of six types), their two file forms, binary and XML, and
// the resource keys that are kept in them.
#include "fixtures.h"

#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZPropertySetSerializer.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "rz/cRZSerializableStream.h"
#include "world/PropertySetKeyIO.h"

#include <algorithm>
#include <cstring>

namespace golden {
namespace {

using namespace persist;
using Access = Package::Access;
using NamedSet = cRZAutoRefCount<cGZPropertySetString>;
using NumberedSet = cRZAutoRefCount<cGZPropertySetUint32>;

constexpr uint32_t kSerialId = 0xc56b8f08u;
constexpr uint32_t kStreamId = 0x051b11bdu;
constexpr uint32_t kMachineOrder = 1;

template <class Any> bool Put(const NamedSet &set, const char *name, Any value)
{
    const GZServiceString key(name);
    return set->SetProperty(&key, &value);
}
template <class Any> bool Put(const NumberedSet &set, uint32_t key, Any value) { return set->SetProperty(&key, &value); }

uint32_t NumberOf(const NamedSet &set, const char *name)
{
    gz::AnyUint32 value(0);
    const GZServiceString key(name);
    set->GetPropertyValue(&key, &value);
    return value.mValue;
}
std::string StringOf(const NamedSet &set, const char *name)
{
    const GZServiceString key(name);
    const auto *const value = static_cast<const cIGZAny *>(set->GetProperty(&key));
    if (value == nullptr || value->GetType() != gzany::kTypeString) return "none";
    return static_cast<const gz::AnyString *>(value)->mString->ToChar();
}
// The names in the order of the set.
std::string NamesOf(const NamedSet &set)
{
    std::string names;
    GZServiceString key;
    void *value = nullptr;
    for (bool more = set->GetFirst(&key, &value); more; more = set->GetNext(&key, &value))
        names += (names.empty() ? "" : " ") + std::string(key.c_str());
    return names;
}

// A set with one value of each type.
void Fill(const NamedSet &set)
{
    Put(set, "count", gz::AnyUint32(4000000000u));
    Put(set, "offset", gz::AnySint32(-17));
    Put(set, "ratio", gz::AnyFloat32(0.625f));
    Put(set, "open", gz::AnyBoolean(1));
    Put(set, "title", gz::AnyString(*cRZString("a <title> & more").AsInterface()));
    gz::AnyStringSet tags;
    for (const char *const tag : {"red", "green", "blue"}) tags.mSet.insert(GZString(tag));
    Put(set, "tags", tags);
}
void CheckFilled(Test &t, const NamedSet &set)
{
    const auto valueOf = [&](const char *name, uint32_t type) -> const void * {
        const GZServiceString key(name);
        const auto *const value = static_cast<const cIGZAny *>(set->GetProperty(&key));
        return value != nullptr && value->GetType() == type ? value : nullptr;
    };
    const auto *const offset = static_cast<const gz::AnySint32 *>(valueOf("offset", gzany::kTypeSint32));
    const auto *const ratio = static_cast<const gz::AnyFloat32 *>(valueOf("ratio", gzany::kTypeFloat32));
    const auto *const open = static_cast<const gz::AnyBoolean *>(valueOf("open", gzany::kTypeBoolean));
    const auto *const tags = static_cast<const gz::AnyStringSet *>(valueOf("tags", gzany::kTypeStringSet));
    t.Equal("properties", set->GetCount(), 6);
    t.Equal("the unsigned number", NumberOf(set, "count"), 4000000000u);
    t.Equal("the signed number", offset ? offset->mValue : 0, -17);
    t.Equal("the float", ratio ? ratio->mValue : 0.0f, 0.625f);
    t.Equal("the boolean", open ? open->mValue : 0, 1);
    t.Equal("the text", StringOf(set, "title"), "a <title> & more");
    t.Equal("the set of texts", tags ? tags->mSet.size() : 0, 3);
    t.Equal("one of them", tags ? tags->mSet.count(GZString("green")) : 0, 1);
}

void NamedProperties(Test &t)
{
    const NamedSet set(new cGZPropertySetString);
    t.Equal("an empty set", set->GetCount(), 0);
    t.Equal("has no names", NamesOf(set), "");
    t.True("a value is set", Put(set, "Width", gz::AnyUint32(640)));
    Put(set, "Height", gz::AnyUint32(480));
    Put(set, "Name", gz::AnyString(*cRZString("window").AsInterface()));
    t.Equal("names", NamesOf(set), "Width Height Name");
    t.Equal("a value", NumberOf(set, "Width"), 640);
    t.Equal("names have no case", NumberOf(set, "wIDTH"), 640);
    t.True("a value is changed", Put(set, "WIDTH", gz::AnyUint32(800)));
    t.Equal("the first spelling stays", NamesOf(set), "Width Height Name");
    t.Equal("the changed value", NumberOf(set, "Width"), 800);
    t.True("a value of another type is refused", !Put(set, "Width", gz::AnyBoolean(1)));
    t.Equal("the value stays", NumberOf(set, "Width"), 800);

    const GZServiceString height("height"), depth("depth");
    t.True("a name that is there", set->HasProperty(&height));
    t.True("one that isn't", !set->HasProperty(&depth));
    t.True("a property is removed", set->RemoveProperty(&height));
    t.True("but not twice", !set->RemoveProperty(&height));
    t.Equal("the names left", NamesOf(set), "Width Name");
    t.Equal("a value behind the removed one", StringOf(set, "name"), "window");
    t.True("the removed name can have another type", Put(set, "Height", gz::AnyBoolean(1)));

    const NamedSet copy(new cGZPropertySetString);
    Put(copy, "Own", gz::AnyUint32(1));
    copy->CopyFrom(set.Get());
    t.Equal("a copied value", NumberOf(copy, "Width"), 800);
    Put(copy, "Width", gz::AnyUint32(1));
    t.Equal("changing the copy leaves the set", NumberOf(set, "Width"), 800);
    set->Clear();
    t.Equal("a cleared set", set->GetCount(), 0);
    t.Equal("a text of the copy", StringOf(copy, "Name"), "window");
}

void NumberedProperties(Test &t)
{
    const NumberedSet set(new cGZPropertySetUint32);
    for (const uint32_t key : {500u, 3u, 0xffffffffu, 42u}) t.True("a value is set", Put(set, key, gz::AnyUint32(key / 2)));
    std::string order;
    uint32_t key = 0;
    void *value = nullptr;
    for (bool more = set->GetFirst(&key, &value); more; more = set->GetNext(&key, &value))
        order += Hex(key) + "=" + std::to_string(static_cast<gz::AnyUint32 *>(value)->mValue) + " ";
    t.Equal("in the order of the keys", order, "0x00000003=1 0x0000002a=21 0x000001f4=250 0xffffffff=2147483647 ");
    gz::AnyUint32 number(7);
    gz::AnyFloat32 other(7);
    key = 42;
    t.True("a value of the right type", set->GetPropertyValue(&key, &number));
    t.Equal("the value", number.mValue, 21);
    t.True("a value of another type is not given", !set->GetPropertyValue(&key, &other));
    t.Equal("nor changed", other.mValue, 7.0f);
    cRZString text;
    set->KeyToString(42, text.AsInterface());
    t.Equal("a key as text", text.ToChar(), "0x0000002a");
    t.True("a property is removed", set->RemoveProperty(&key));
    t.True("it is gone", !set->HasProperty(&key));
    t.Equal("properties left", set->GetCount(), 3);
}

void BinaryForm(Test &t)
{
    const NamedSet set(new cGZPropertySetString);
    const cRZAutoRefCount<cGZPropertySetSerializerBinaryString> serializer(new cGZPropertySetSerializerBinaryString);
    cRZSerializableStream empty(kMachineOrder);
    t.True("an empty set has no binary form", !serializer->Write(static_cast<cIGZOStream *>(&empty), set.Get(), 1));
    t.Equal("nothing is written", empty.GetDataSize(), 0);

    Put(set, "ab", gz::AnyUint32(0x01020304));
    cRZSerializableStream one(kMachineOrder);
    t.True("a set is written", serializer->Write(static_cast<cIGZOStream *>(&one), set.Get(), 1));
    const uint8_t expected[] = {0xe0, 0x50, 0xe7, 0xcb, 2, 0, 1, 0, 0, 0,       // the mark, version 2, one property
                                0xf7, 0xe4, 0x61, 0xeb, 2, 0, 0, 0, 'a', 'b', // its type, its name
                                4, 3, 2, 1};
    t.Equal("the size", one.GetDataSize(), sizeof expected);
    t.True("the bytes", one.GetDataSize() == sizeof expected && std::memcmp(one.GetData(), expected, sizeof expected) == 0);

    const NamedSet full(new cGZPropertySetString), read(new cGZPropertySetString);
    Fill(full);
    cRZSerializableStream stream(kMachineOrder);
    t.True("every type is written", serializer->Write(static_cast<cIGZOStream *>(&stream), full.Get(), 1));
    t.True("and read", serializer->Read(static_cast<cIGZIStream *>(&stream), read.Get()));
    CheckFilled(t, read);

    const auto reads = [&](size_t at, uint8_t byte, size_t size) {
        Bytes bytes(expected, expected + sizeof expected);
        bytes[at] = byte;
        cRZSerializableStream changed(kMachineOrder);
        changed.SetVoid(bytes.data(), static_cast<uint32_t>(size));
        const NamedSet target(new cGZPropertySetString);
        return serializer->Read(static_cast<cIGZIStream *>(&changed), target.Get());
    };
    t.True("the bytes are read", reads(4, 2, sizeof expected));
    t.True("version 1 too", reads(4, 1, sizeof expected));
    t.True("version 3 is refused", !reads(4, 3, sizeof expected));
    t.True("another mark is", !reads(0, 0xe1, sizeof expected));
    t.True("a type that isn't known is", !reads(10, 0, sizeof expected));
    t.True("a set that is cut off is", !reads(4, 2, sizeof expected - 1));
}

void NumberedBinaryForm(Test &t)
{
    const NumberedSet set(new cGZPropertySetUint32), read(new cGZPropertySetUint32);
    Put(set, 0x10, gz::AnySint32(-1));
    Put(set, 0x20, gz::AnyString(*cRZString("text").AsInterface()));
    const cRZAutoRefCount<cGZPropertySetSerializerBinaryUint32> serializer(new cGZPropertySetSerializerBinaryUint32);
    const cRZAutoRefCount<cGZPropertySetSerializerBinaryString> named(new cGZPropertySetSerializerBinaryString);
    cRZSerializableStream stream(kMachineOrder), again(kMachineOrder);
    t.True("a numbered set is written", serializer->Write(static_cast<cIGZOStream *>(&stream), set.Get(), 1));
    t.Equal("the size", stream.GetDataSize(), 10 + 12 + 8 + 8);
    uint32_t mark = 0;
    std::memcpy(&mark, stream.GetData(), 4);
    t.Equal("its mark", Hex(mark), "0x2bea4862");
    again.SetVoid(stream.GetData(), stream.GetDataSize());
    const NamedSet wrong(new cGZPropertySetString);
    t.True("a named set doesn't read it", !named->Read(static_cast<cIGZIStream *>(&again), wrong.Get()));
    t.True("a numbered one does", serializer->Read(static_cast<cIGZIStream *>(&stream), read.Get()));
    uint32_t key = 0x10;
    gz::AnySint32 number(0);
    read->GetPropertyValue(&key, &number);
    t.Equal("the number", number.mValue, -1);
    t.Equal("properties", read->GetCount(), 2);
}

void XmlForm(Test &t)
{
    const Services services;
    const cRZAutoRefCount<cGZPropertySetSerializerString> serializer(new cGZPropertySetSerializerString);
    const NamedSet set(new cGZPropertySetString), read(new cGZPropertySetString);
    Fill(set);
    cRZSerializableStream stream(kMachineOrder);
    t.True("a set is written as XML", serializer->Write(static_cast<cIGZOStream *>(&stream), set.Get(), 0));
    const std::string text(reinterpret_cast<const char *>(stream.GetData()), stream.GetDataSize());
    const auto contains = [&](const char *part) { return text.find(part) != std::string::npos; };
    t.True("its root", contains("<cGZPropertySetString"));
    t.True("the unsigned number", contains(">4000000000</AnyUint32>"));
    t.True("the signed number", contains(">-17</AnySint32>"));
    t.True("a key", contains("key=\"offset\""));
    t.True("a type", contains("type=\"0x0c264712\""));
    t.True("a text with its signs", contains("&lt;title&gt; &amp; more"));
    t.True("the XML is read", serializer->Read(static_cast<cIGZIStream *>(&stream), read.Get()));
    CheckFilled(t, read);

    const auto readText = [&](const char *xml, const NamedSet &target) {
        cRZSerializableStream in(kMachineOrder);
        in.SetVoid(xml, static_cast<uint32_t>(std::strlen(xml)));
        return serializer->Read(static_cast<cIGZIStream *>(&in), target.Get());
    };
    const NamedSet byHand(new cGZPropertySetString), broken(new cGZPropertySetString);
    t.True("XML written by hand", readText("<?xml version=\"1.0\"?>\n<cGZPropertySetString version=\"2\">\n"
                                           "  <AnyUint32 key=\"number\" type=\"0xeb61e4f7\">12</AnyUint32>\n"
                                           "  <AnyString key=\"text\" type=\"0x0b8bea18\">a &quot;b&quot;</AnyString>\n"
                                           "</cGZPropertySetString>\n",
                                           byHand));
    t.Equal("its number", NumberOf(byHand, "number"), 12);
    t.Equal("its text", StringOf(byHand, "text"), "a \"b\"");
    t.True("XML that isn't closed", !readText("<cGZPropertySetString><AnyUint32 key=\"a\"", broken));
    t.Equal("gives nothing", broken->GetCount(), 0);
}

void InRecords(Test &t)
{
    // A set in a package's record: the reader tells the two forms apart by the first word.
    const Services services;
    const TemporaryFolder folder;
    const Package package(folder.Path("sets.package"), Access::kWrite);
    const cRZAutoRefCount<cGZPropertySetSerializerString> serializer(new cGZPropertySetSerializerString);
    const NamedSet set(new cGZPropertySetString);
    Fill(set);
    for (const uint32_t binary : {0u, 1u}) {
        // What is longer than the binary form is cut off.
        package.Write(Key(binary), Bytes(5000, 0xee));
        cRZAutoRefCount<cIGZPersistDBRecord> record;
        package.Segment().OpenRecord(Key(binary), record.AsOut(), 2);
        cRZAutoRefCount<cIGZPersistDBSerialRecord> serial;
        record->QueryInterface(kSerialId, serial.AsPPVoid());
        if (binary == 0) serial->SetSize(0);
        t.True("a set is written to a record",
               serializer->Write(serial->GetOStream(0), set.Get(), static_cast<uint8_t>(binary)));
        record->Close();
    }
    const Bytes xml = package.Read(Key(0)), binary = package.Read(Key(1));
    t.Equal("the XML's start", TextOf(Bytes(xml.begin(), xml.begin() + std::min<size_t>(xml.size(), 5))), "<?xml");
    t.Equal("the binary form's size", binary.size(),
            10 + 6 * 8 + (5 + 6 + 5 + 4 + 5 + 4) + 4 + 4 + 4 + 1 + (4 + 16) + (4 + 12 + 12));
    for (const uint32_t instance : {0u, 1u}) {
        cRZAutoRefCount<cIGZPersistDBRecord> record;
        package.Segment().OpenRecord(Key(instance), record.AsOut(), 1);
        cRZAutoRefCount<cIGZIStream> stream;
        record->QueryInterface(kStreamId, stream.AsPPVoid());
        const NamedSet read(new cGZPropertySetString);
        t.True("a set is read from a record", serializer->Read(stream.Get(), read.Get()));
        CheckFilled(t, read);
        record->Close();
    }
}

void ResourceKeys(Test &t)
{
    const NamedSet set(new cGZPropertySetString);
    const cGZPersistResourceKey key = Key(0x33, kOtherType, 0x1c050000, 0x99);
    t.True("a key is written", WriteResourceKeyToPropertySet(&key, "mesh", set.Get()));
    t.Equal("under three names", NamesOf(set), "meshrestypeid meshgroupid meshid");
    t.Equal("its type", Hex(NumberOf(set, "meshrestypeid")), Hex(kOtherType));
    cGZPersistResourceKey read = Key(1, 2, 3, 4);
    t.True("it is read", ReadResourceKeyFromPropertySet(&read, "mesh", set.Get(), nullptr));
    t.Equal("the type", Hex(read.type), Hex(kOtherType));
    t.Equal("the group", Hex(read.group), "0x1c050000");
    t.Equal("the instance", Hex(read.instance), "0x00000033");
    t.Equal("the resource is left alone", read.resource, 4);
    // What is missing keeps the caller's value.
    const GZServiceString group("meshgroupid");
    set->RemoveProperty(&group);
    read.group = 5;
    ReadResourceKeyFromPropertySet(&read, "mesh", set.Get(), nullptr);
    t.Equal("a missing group", read.group, 5);
    // The group of "the file this is in" stays itself without a file.
    Put(set, "meshgroupid", gz::AnyUint32(0xffffffffu));
    ReadResourceKeyFromPropertySet(&read, "mesh", set.Get(), nullptr);
    t.Equal("the file's own group", Hex(read.group), "0xffffffff");
    gz::AnyUint32 number(0);
    t.True("a property by its name", ReadProperty(set.Get(), "MESHID", number));
    t.Equal("its value", number.mValue, 0x33);
    t.True("no such property", !ReadProperty(set.Get(), "mesh", number));
}

} // namespace

Area PropertyTests()
{
    return {"property sets",
            {{"named values", NamedProperties},
             {"numbered values", NumberedProperties},
             {"the binary form", BinaryForm},
             {"the binary form of numbered values", NumberedBinaryForm},
             {"the XML form", XmlForm},
             {"sets in records", InRecords},
             {"resource keys in sets", ResourceKeys}}};
}

} // namespace golden
