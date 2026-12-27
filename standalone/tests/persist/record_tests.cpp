// One record of a package while it is open: its bytes, position and size, what Close keeps and Abort drops, the typed
// fields of the serial interface, and the set of change records that is written with them.
#include "fixtures.h"

#include "gz/cGZDBSerialRecordAsIGZFile.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "rz/cRZVariant.h"
#include "ts/ChangeRecordSet.h"

#include <filesystem>
#include <limits>

namespace golden {
namespace {

using namespace persist;
using Access = Package::Access;
using Record = cRZAutoRefCount<cIGZPersistDBRecord>;
using Serial = cRZAutoRefCount<cIGZPersistDBSerialRecord>;

constexpr uint32_t kSerialId = 0xc56b8f08u;
constexpr uint32_t kForReading = 1, kForWriting = 2;

Serial SerialOf(const Record &record)
{
    Serial serial;
    record->QueryInterface(kSerialId, serial.AsPPVoid());
    return serial;
}

Record Open(const Package &package, uint32_t instance, uint32_t mode)
{
    Record record;
    package.Segment().OpenRecord(Key(instance), record.AsOut(), mode);
    return record;
}

void OpenRecords(Test &t)
{
    const TemporaryFolder folder;
    const Package package(folder.Path("open.package"), Access::kWrite);
    Record record;
    t.True("no record opens for reading", !package.Segment().OpenRecord(Key(1), record.AsOut(), kForReading));
    t.True("a new record", package.Segment().CreateNewRecord(Key(1), record.AsOut()));
    if (!t.True("is there", record.Get() != nullptr)) return;
    t.Equal("its instance", record->GetKey().instance, 1);
    t.True("bytes are written", record->WriteBytes("0123456789", 10) != 0);
    t.Equal("the position after them", record->GetPosition(), 10);
    t.True("back to the fourth", record->SeekAbsolute(4));
    record->WriteBytes("four", 4);
    t.True("two forward", record->SeekRelative(1));
    t.Equal("the position", record->GetPosition(), 9);
    t.True("not before the start", !record->SeekRelative(-10));
    char two[3]{};
    record->SeekAbsolute(3);
    record->ReadBytes(two, 2);
    t.Equal("bytes read while it is written", std::string(two), "3f");
    t.True("the record is known to be open", package.File().IsRecordOpen(Words(Key(1))));
    t.True("nothing else writes it", !package.Write(Key(1), BytesOf("other")));
    t.True("nothing deletes it", !package.Segment().DeleteRecord(Key(1)));
    t.True("closing it", package.Segment().CloseRecord(record.Get()));
    t.True("it is open no more", !package.File().IsRecordOpen(Words(Key(1))));
    t.Equal("what it holds", TextOf(package.Read(Key(1))), "0123four89");
    t.True("a record that is there is not made again", !package.Segment().CreateNewRecord(Key(1), record.AsOut()));

    record = Open(package, 1, kForWriting);
    if (!t.True("it opens for writing", record.Get() != nullptr)) return;
    t.Equal("with its size", record->GetSize(), 10);
    record->SetSize(4);
    t.True("closing it by itself", record->Close());
    t.Equal("cut to four", TextOf(package.Read(Key(1))), "0123");

    record = Open(package, 1, kForWriting);
    record->WriteBytes("dropped", 7);
    t.True("dropping what was written", package.Segment().AbortRecord(record.Get()));
    t.Equal("the record is as it was", TextOf(package.Read(Key(1))), "0123");

    record = Open(package, 1, kForReading);
    char all[8]{};
    record->ReadBytes(all, 4);
    t.Equal("bytes read", std::string(all), "0123");
    t.Equal("nothing more is read", record->ReadBytes(all, 1), 0);
    t.True("a record being read is closed", record->Close());
}

void BigRecords(Test &t)
{
    // From two million bytes on a record that is written waits in a temporary file.
    constexpr uint32_t kPart = 500000, kParts = 5;
    constexpr uint32_t kSpillType = 0x7e57b160u;
    const auto spillFiles = [] {
        uint32_t count = 0;
        for (const auto &entry : std::filesystem::directory_iterator(std::filesystem::temp_directory_path()))
            count += entry.path().filename().string().starts_with("Record_7e57b160_");
        return count;
    };
    const uint32_t before = spillFiles();
    const TemporaryFolder folder;
    const Package package(folder.Path("big.package"), Access::kWrite);
    const Bytes noise = NoiseBytes(9, kPart);
    Record record;
    package.Segment().CreateNewRecord(Key(1, kSpillType), record.AsOut());
    if (!t.True("a new record", record.Get() != nullptr)) return;
    for (uint32_t i = 0; i < kParts; ++i) {
        t.Equal("temporary files", spillFiles() - before, i * kPart >= 2000000 ? 1 : 0);
        record->WriteBytes(noise.data(), kPart);
    }
    t.Equal("its size", record->GetSize(), kPart * kParts);
    t.True("closing it", record->Close());
    record = nullptr;
    t.Equal("the temporary file is gone", spillFiles() - before, 0);
    const Bytes whole = package.Read(Key(1, kSpillType));
    if (!t.Equal("the record's size", whole.size(), kPart * kParts)) return;
    uint32_t same = 0;
    for (uint32_t i = 0; i < kParts; ++i) same += Crc32(whole.data() + i * kPart, kPart) == Crc32(noise);
    t.Equal("whole parts", same, kParts);
}

void SerialFields(Test &t)
{
    const TemporaryFolder folder;
    const Package package(folder.Path("fields.package"), Access::kWrite);
    const cGZPersistResourceKey key = Key(77, kOtherType, kOtherGroup, 88);
    const uint16_t halves[] = {1, 0x200, 0xffff};
    const float floats[] = {0.5f, -1.25f};
    {
        Record record;
        package.Segment().CreateNewRecord(Key(1), record.AsOut());
        const Serial serial = SerialOf(record);
        if (!t.True("a record has the serial interface", serial.Get() != nullptr)) return;
        serial->SetFieldUint8(0xfe);
        serial->SetFieldSint8(-2);
        serial->SetFieldUint16(0xfedc);
        serial->SetFieldSint16(-300);
        serial->SetFieldUint32(0xfedcba98u);
        serial->SetFieldSint32(std::numeric_limits<int32_t>::min());
        serial->SetFieldUint64(0x0123456789abcdefull);
        serial->SetFieldSint64(-5);
        serial->SetFieldFloat32(0.1f);
        serial->SetFieldFloat64(-0.1);
        t.Equal("the numbers' size", serial->GetSize(), 1 + 1 + 2 + 2 + 4 + 4 + 8 + 8 + 4 + 8);
        serial->SetFieldString(cRZString("a string").AsInterface());
        t.Equal("a string: its length and its text", serial->GetSize(), 42 + 4 + 8);
        serial->SetFieldResKey(&key);
        serial->SetFieldUint16Array(halves, 3);
        serial->SetFieldFloat32Array(floats, 2);
        serial->SetFieldBlob("abcdef", 2, 3);
        record->Close();
    }
    const Bytes bytes = package.Read(Key(1));
    if (!t.True("the record's bytes", bytes.size() > 54)) return;
    t.Equal("low bytes first", bytes[2] + bytes[3] * 256, 0xfedc);

    const Record record = Open(package, 1, kForReading);
    const Serial serial = SerialOf(record);
    if (!t.True("it opens for reading", serial.Get() != nullptr)) return;
    uint8_t u8 = 0;
    int8_t s8 = 0;
    uint16_t u16 = 0, readHalves[3]{};
    int16_t s16 = 0;
    uint32_t u32 = 0;
    int32_t s32 = 0;
    uint64_t u64 = 0;
    int64_t s64 = 0;
    float f32 = 0, readFloats[2]{};
    double f64 = 0;
    cRZString text;
    cGZPersistResourceKey readKey{};
    char blob[7]{};
    serial->GetFieldUint8(&u8);
    serial->GetFieldSint8(&s8);
    serial->GetFieldUint16(&u16);
    serial->GetFieldSint16(&s16);
    serial->GetFieldUint32(&u32);
    serial->GetFieldSint32(&s32);
    serial->GetFieldUint64(&u64);
    serial->GetFieldSint64(&s64);
    serial->GetFieldFloat32(&f32);
    serial->GetFieldFloat64(&f64);
    serial->GetFieldString(text.AsInterface());
    serial->GetFieldResKey(&readKey);
    serial->GetFieldUint16Array(readHalves, 3);
    serial->GetFieldFloat32Array(readFloats, 2);
    serial->GetFieldBlob(blob, 2, 3);
    t.Equal("uint8", u8, 0xfe);
    t.Equal("sint8", s8, -2);
    t.Equal("uint16", u16, 0xfedc);
    t.Equal("sint16", s16, -300);
    t.Equal("uint32", Hex(u32), "0xfedcba98");
    t.Equal("sint32", s32, std::numeric_limits<int32_t>::min());
    t.Equal("uint64", u64, 0x0123456789abcdefull);
    t.Equal("sint64", s64, -5);
    t.Equal("float32", f32, 0.1f);
    t.Equal("float64", f64, -0.1);
    t.Equal("string", text.ToChar(), "a string");
    t.Equal("a key's type", Hex(readKey.type), Hex(kOtherType));
    t.Equal("a key's group", Hex(readKey.group), Hex(kOtherGroup));
    t.Equal("a key's instance", readKey.instance, 77);
    t.Equal("the uint16 array", readHalves[0] + readHalves[1] + readHalves[2], 1 + 0x200 + 0xffff);
    t.Equal("the float32 array", readFloats[0] * 100 + readFloats[1], 48.75f);
    t.Equal("the blob", std::string(blob), "abcdef");
    t.True("nothing is left", !serial->GetFieldUint8(&u8));
}

void SerialVariants(Test &t)
{
    const TemporaryFolder folder;
    const Package package(folder.Path("variants.package"), Access::kWrite);
    const float floats[] = {1.5f, 2.5f, -3.5f};
    cRZVariant list;
    list.SetFloat32Array(floats, 3);
    {
        Record record;
        package.Segment().CreateNewRecord(Key(1), record.AsOut());
        const Serial serial = SerialOf(record);
        const cRZVariant number(int32_t(-1234)), yes(true), half(0.5), text(*cRZString("a text").AsInterface());
        for (const cRZVariant *const variant : {&number, &yes, &half, &text, &static_cast<const cRZVariant &>(list)})
            t.True("a variant is written", serial->SetFieldVariant(variant));
        record->Close();
    }
    const Record record = Open(package, 1, kForReading);
    const Serial serial = SerialOf(record);
    cRZAutoRefCount<cRZVariant> read[5];
    for (auto &variant : read) serial->GetFieldVariant(variant.AsOut());
    for (const auto &variant : read)
        if (!t.True("a variant is read", variant.Get() != nullptr)) return;
    t.Equal("the number's type", read[0]->GetType(), cRZVariant::kTypeSint32);
    t.Equal("the number", read[0]->ValSint32(), -1234);
    t.Equal("the boolean's type", read[1]->GetType(), cRZVariant::kTypeBool);
    t.Equal("the boolean", read[1]->ValBool(), 1);
    t.Equal("the half", read[2]->ValFloat64(), 0.5);
    t.Equal("the text's length", read[3]->GetCount(), 6);
    cRZString text;
    read[3]->GetValString(*text.AsInterface(), 0, 0);
    t.Equal("the text", text.ToChar(), "a text");
    t.Equal("the list's type", read[4]->GetType(), cRZVariant::kTypeFloat32Array);
    t.Equal("the list's length", read[4]->GetCount(), 3);
    t.Equal("the list's last", read[4]->GetFloat32Array()[2], -3.5f);
    t.True("a variant equals its copy", read[4]->IsEqual(list));
    t.True("and no other", !read[4]->IsEqual(*read[0].Get()));
}

void RecordAsFile(Test &t)
{
    const TemporaryFolder folder;
    const Package package(folder.Path("asfile.package"), Access::kWrite);
    Record record;
    package.Segment().CreateNewRecord(Key(1), record.AsOut());
    const Serial serial = SerialOf(record);
    const cRZAutoRefCount<cGZDBSerialRecordAsIGZFile> wrapper(new cGZDBSerialRecordAsIGZFile(serial.Get()));
    cIGZFile &file = *wrapper->AsFile();
    t.True("a record's file is open", file.IsOpen());
    t.True("it can't be opened", !file.Open(1, 2, 1));
    t.True("written", file.Write("the text of a record", 20));
    t.Equal("its length", file.Length(), 20);
    t.Equal("the position", file.Position(), 20);
    t.Equal("from the end", file.Seek(-6, 2), 14);
    char text[32]{};
    uint32_t count = 20;
    t.True("reading more than is left", file.ReadWithCount(text, count));
    t.Equal("is cut", count, 6);
    t.Equal("the last word", std::string(text), "record");
    t.Equal("from the start", file.Seek(4, 0), 4);
    t.Equal("from there", file.Seek(5, 1), 9);
    t.Equal("no such origin", file.Seek(0, 3), -1);
    uint32_t access = 0, creation = 0, sharing = 0;
    t.True("its modes", file.GetOpenModes(&access, &creation, &sharing));
    t.Equal("reading and writing", access, 3);
    t.True("a record's file can't be removed", !file.Remove());
    t.True("cut to eight", file.SetLength(8));
    t.True("closing it closes the record", file.Close());
    t.True("it is open no more", !file.IsOpen());
    t.Equal("its length then", file.Length(), 0);
    t.Equal("the record", TextOf(package.Read(Key(1))), "the text");
}

// The value a set has for a key and change number, 0 when it has none.
int32_t Taken(ChangeRecordSet &set, uint32_t instance, uint32_t changeId)
{
    const cGZPersistResourceKey key = Key(instance);
    cRZAutoRefCount<cRZVariant> value;
    const bool there = set.Take(&key, changeId, value.AsOut()) != 0; // (AsOut stores at the end of its statement)
    return there ? value->ValSint32() : 0;
}

void ChangeRecords(Test &t)
{
    ChangeRecordSet set;
    const auto put = [&](uint32_t instance, uint32_t changeId, int32_t value) {
        const cGZPersistResourceKey key = Key(instance);
        const cRZVariant variant(value);
        set.Put(&key, changeId, &variant);
    };
    t.Equal("a new set is unchanged", set.mChanged, 0);
    put(1, 10, 111);
    put(2, 20, 222);
    put(3, 30, 333);
    t.Equal("a set with records is changed", set.mChanged, 1);
    t.Equal("a record", Taken(set, 1, 10), 111);
    t.Equal("it stays", Taken(set, 1, 10), 111);
    put(1, 11, 112);
    t.Equal("a newer one replaces it", Taken(set, 1, 11), 112);
    t.Equal("records", set.mRecords.size(), 3);
    t.Equal("one that was written before its file changed", Taken(set, 2, 21), 0);
    t.Equal("is dropped", set.mRecords.size(), 2);
    t.Equal("for good", Taken(set, 2, 20), 0);
    set.mChanged = 0;
    const cGZPersistResourceKey none = Key(9), third = Key(3);
    set.Erase(&none);
    t.Equal("nothing erased, nothing changed", set.mChanged, 0);
    set.Erase(&third);
    t.Equal("one erased", set.mChanged, 1);
    t.Equal("one is left", set.mRecords.size(), 1);

    // The keys' hash and equality: the hash leaves the resource out, equality doesn't.
    const cGZPersistResourceKey key{1, 20, 300, 4000}, other{1, 20, 300, 4001};
    t.Equal("a key's hash", ChangeRecordKeyHash{}(key), 321);
    t.Equal("another resource's hash", ChangeRecordKeyHash{}(other), 321);
    t.True("a key equals itself", ChangeRecordKeyEqual{}(key, key));
    t.True("but not one with another resource", !ChangeRecordKeyEqual{}(key, other));
}

void ChangeRecordsInAPackage(Test &t)
{
    const TemporaryFolder folder;
    const Package package(folder.Path("changes.package"), Access::kWrite);
    constexpr uint32_t kCount = 50;
    {
        ChangeRecordSet set;
        for (uint32_t i = 0; i < kCount; ++i) {
            const cGZPersistResourceKey key = Key(i);
            const cRZVariant value(static_cast<int32_t>(1000 + i));
            set.Put(&key, 7 * i, &value);
        }
        Record record;
        package.Segment().CreateNewRecord(Key(1, kOtherType), record.AsOut());
        t.True("the set is written", set.Write(SerialOf(record).Get()) != 0);
        t.Equal("it is unchanged then", set.mChanged, 0);
        record->Close();
    }
    const Bytes bytes = package.Read(Key(1, kOtherType));
    if (!t.True("the bytes", bytes.size() > 8)) return;
    t.Equal("the version", bytes[0], 1);
    t.Equal("the count", bytes[4], kCount);
    const auto read = [&](const Bytes &data, ChangeRecordSet &set) {
        package.Write(Key(2, kOtherType), data);
        Record record;
        package.Segment().OpenRecord(Key(2, kOtherType), record.AsOut(), kForReading);
        const bool done = set.Read(SerialOf(record).Get()) != 0;
        record->Close();
        return done;
    };
    ChangeRecordSet set;
    const cGZPersistResourceKey old = Key(999);
    const cRZVariant one(int32_t(1));
    set.Put(&old, 1, &one);
    t.True("the set is read", read(bytes, set));
    t.Equal("records", set.mRecords.size(), kCount);
    t.Equal("the one it had before is gone", Taken(set, 999, 1), 0);
    uint32_t right = 0;
    for (uint32_t i = 0; i < kCount; ++i) right += Taken(set, i, 7 * i) == static_cast<int32_t>(1000 + i);
    t.Equal("the right values", right, kCount);

    Bytes newer = bytes;
    newer[0] = 2;
    ChangeRecordSet refused;
    t.True("another version is refused", !read(newer, refused));
    t.Equal("with no record", refused.mRecords.size(), 0);
    t.True("so is a set that is cut off", !read(Bytes(bytes.begin(), bytes.end() - 3), refused));
}

} // namespace

Area RecordTests()
{
    return {"records",
            {{"open records: positions, sizes, Close and Abort", OpenRecords},
             {"a record of more than two million bytes", BigRecords},
             {"typed fields", SerialFields},
             {"variants", SerialVariants},
             {"a record as a file", RecordAsFile},
             {"change records: newer and older ones", ChangeRecords},
             {"change records written and read", ChangeRecordsInAPackage}}};
}

} // namespace golden
