// cSLTokenFieldBase (vtable 0xe60824) and the twelve cSLTokenField<T> (src/gz/cSLTokenField.*, lane 261215d): reading and
// writing a field's values through a codec, every accessor of every field type, the one constructor that is not inlined
// and the destructors. The image's fields come from the image's CreateField (0x9b9fd0), ours from our constructor; the
// codec is our cSLTokenSerialRecordIO on both (tested in sl_token_serial_record_io.cpp), whose record logs which overload
// each field calls.
//
// The getter 0x9ba6c0 and the setter 0x9bbc80 are four bytes long and shared by the int32_t, uint32_t and float fields,
// so they have no hook; they are tested here through both vtables.
//
// Narrowed: the original leaves the numbers of a new field uninitialised (see slfx::Crt).
#include "sl_token_fx.h"

#include "gz/cSLTokenField.h"
#include "gz/cSLTokenRecord.h"

using namespace slfx;

namespace {

using Key = cGZPersistResourceKey;
using Def = cGZPersistTokenDef;

// What the image has for cSLTokenField<T>; `accessor` is the slot of the getter that reaches the values (its setter is
// nine further), 0 for the types without one.
struct FieldRvas {
    uint32_t table, destroy, read, write, accessor, get, set;
};
template <class T> constexpr uint16_t kType = 0;
template <class T> constexpr FieldRvas kRvas = {};
#define FIELD_TYPE(T, type, ...)                                                                                       \
    template <> constexpr uint16_t kType<T> = Def::type;                                                               \
    template <> constexpr FieldRvas kRvas<T> = {__VA_ARGS__};
FIELD_TYPE(int8_t, kSint8, 0xe60b48, 0x9b9c10, 0x9bb5e0, 0x9bccb0)
FIELD_TYPE(uint8_t, kUint8, 0xe6087c, 0x9b9c50, 0x9bb620, 0x9bccf0, 11, 0x9ba660, 0x9bbc20)
FIELD_TYPE(int16_t, kSint16, 0xe60ba0, 0x9b9c90, 0x9bb660, 0x9bcd30)
FIELD_TYPE(uint16_t, kUint16, 0xe608d4, 0x9b9cd0, 0x9bb6a0, 0x9bcd70, 10, 0x9ba690, 0x9bbc50)
FIELD_TYPE(int32_t, kSint32, 0xe60984, 0x9b9d10, 0x9bb6e0, 0x9bcdb0, 8, 0x9ba6c0, 0x9bbc80)
FIELD_TYPE(uint32_t, kUint32, 0xe6092c, 0x9b9d50, 0x9bb720, 0x9bcdf0, 9, 0x9ba6c0, 0x9bbc80)
FIELD_TYPE(float, kFloat32, 0xe60a34, 0x9b9d90, 0x9bb760, 0x9bce30, 6, 0x9ba6c0, 0x9bbc80)
FIELD_TYPE(double, kFloat64, 0xe60c50, 0x9b9dd0, 0x9bb7a0, 0x9bce70)
FIELD_TYPE(Key, kResKey, 0xe60a8c, 0x9b9e10, 0x9bb7e0, 0x9bceb0, 3, 0x9ba6f0, 0x9bbcb0)
FIELD_TYPE(cRZString, kString, 0xe60ae4, 0x9b9e50, 0x9bb820, 0x9bcef0, 4, 0x9ba720, 0x9bbce0)
FIELD_TYPE(int64_t, kSint64, 0xe609dc, 0x9b9ea0, 0x9bb860, 0x9bcf30, 7, 0x9ba760, 0x9bbd10)
FIELD_TYPE(uint64_t, kUint64, 0xe60bf8, 0x9b9ee0, 0x9bb8a0, 0x9bcf70)
#undef FIELD_TYPE
constexpr uint32_t kRefused = 0x1474b0; // the shared "return false" behind every other accessor

template <class Fn> void ForEachType(Fn fn)
{
    fn(std::type_identity<int8_t>());
    fn(std::type_identity<uint8_t>());
    fn(std::type_identity<int16_t>());
    fn(std::type_identity<uint16_t>());
    fn(std::type_identity<int32_t>());
    fn(std::type_identity<uint32_t>());
    fn(std::type_identity<float>());
    fn(std::type_identity<double>());
    fn(std::type_identity<Key>());
    fn(std::type_identity<cRZString>());
    fn(std::type_identity<int64_t>());
    fn(std::type_identity<uint64_t>());
}

// The accessors' types with their getters' slots.
template <class Fn> void ForEachAccessor(Fn fn)
{
    fn(std::type_identity<Key>(), 3);
    fn(std::type_identity<cIGZString>(), 4);
    fn(std::type_identity<double>(), 5);
    fn(std::type_identity<float>(), 6);
    fn(std::type_identity<int64_t>(), 7);
    fn(std::type_identity<int32_t>(), 8);
    fn(std::type_identity<uint32_t>(), 9);
    fn(std::type_identity<uint16_t>(), 10);
    fn(std::type_identity<uint8_t>(), 11);
}

// A field of the image's, made by its CreateField on a record of its own and taken out of that.
template <class T> cSLTokenField<T> *ImageField(difftest::Context &ctx, const Def &def)
{
    void *const memory = ::operator new(sizeof(cSLTokenRecord));
    const auto record = ctx.Original<decltype(&cSLTokenRecordAdapters::Construct)>(0x9b9b00)(static_cast<cSLTokenRecord *>(memory));
    cSLTokenFieldBase *field = nullptr;
    const bool ok = ctx.Original<decltype(&cSLTokenRecordAdapters::CreateField)>(0x9b9fd0)(record, nullptr, def, field);
    SL_CHECK(ok && field);
    record->mFields.clear();
    ctx.Original<decltype(&cSLTokenRecordAdapters::DeletingDestructor)>(0x9b9f40)(record, nullptr, 1);
    SL_CHECK(vtpair::IsTableOf(*reinterpret_cast<uint32_t *>(field), vtpair::Side::Original, kRvas<T>.table));
    return static_cast<cSLTokenField<T> *>(field);
}

// No record takes a token without values, so a field of none is one of one value that is told otherwise.
template <class T> cSLTokenField<T> *MakeField(difftest::Context &ctx, Side side, const Def &def, Random random)
{
    const Def made = {def.id, def.type, def.count ? def.count : uint16_t(1)};
    cSLTokenField<T> *const field = side == kImage ? ImageField<T>(ctx, made) : new cSLTokenField<T>(made);
    field->count = def.count;
    for (uint32_t i = 0; i < def.count; ++i) {
        const Value<T> value(random);
        if constexpr (std::is_same_v<T, cRZString>)
            field->mpValues[i].mString = value.value.mString;
        else
            field->mpValues[i] = value.value;
    }
    field->mName.mString = random.Text(random.Length());
    return field;
}

template <class T> void Destroy(difftest::Context &ctx, Side side, cSLTokenField<T> *field)
{
    Pick(ctx, side, kRvas<T>.destroy, &cSLTokenFieldAdapters<T>::DeletingDestructor, cSLTokenField<T>::OwnVTable(), 0)(
        field, nullptr, 1);
}

template <class T> void Dump(Trace &trace, const cSLTokenField<T> &field)
{
    trace.Add("field %x type %u count %u", field.id, field.type, field.count);
    trace.AddString("name", field.mName);
    for (uint32_t i = 0; i < field.count; ++i) trace.AddValue("value", field.mpValues[i]);
}

// Runs `body(field, side, trace, random)` on an equal field on each side and compares; the heap must come out even.
template <class T, class Body> void OnEachSide(difftest::Context &ctx, const char *what, uint16_t count, Random &random, Body body)
{
    Trace trace[kSideCount];
    const uint32_t seed = random();
    const Def def = {random(), kType<T>, count};
    for (int i = 0; i < kSideCount; ++i) {
        const Side side = static_cast<Side>(i);
        trace[i].text.reserve(1 << 14);
        difftest::AllocationCounter heap;
        cSLTokenField<T> *const field = MakeField<T>(ctx, side, def, Random(seed));
        body(*field, side, trace[i], Random(seed));
        Dump(trace[i], *field);
        Destroy(ctx, side, field);
        heap.Stop();
        SL_CHECK(heap.Blocks() == 0);
    }
    Compare(ctx, what, trace);
}

// One accessor of one field type, at and around both ends of the array.
template <class T, class U>
void CheckAccessor(difftest::Context &ctx, int slot, uint32_t imageGet, uint32_t imageSet, Random &random, uint64_t &accepted)
{
    using Adapters = cSLTokenFieldAdapters<T>;
    using Passed = std::conditional_t<std::is_same_v<U, cIGZString>, cRZString, U>;
    for (int round = 0; round < 25; ++round) {
        const uint16_t count = static_cast<uint16_t>(random.Below(5));
        const uint32_t indices[] = {0, count - 1u, count, count + 1u, 0x80000000u, 0xffffffffu, random()};
        for (const uint32_t index : indices)
            OnEachSide<T>(ctx, "accessor", count, random, [&](cSLTokenField<T> &field, Side side, Trace &trace, Random values) {
                const void *const table = cSLTokenField<T>::OwnVTable();
                const auto get = Pick(ctx, side, imageGet, &Adapters::template GetValue<U>, table, slot);
                const auto set = Pick(ctx, side, imageSet, &Adapters::template SetValue<U>, table, slot + 9);
                Value<Passed> out(values);
                const Value<Passed> in(values);
                bool ok = get(&field, nullptr, &out.value, index);
                trace.Add("get %d", ok);
                trace.AddValue("out", out.value);
                accepted += ok;
                ok = set(&field, nullptr, &in.value, index);
                trace.Add("set %d", ok);
                accepted += ok;
            });
    }
}

} // namespace

DIFF_TEST(cSLTokenField_Accessors, 0x9ba660)
{
    Crt crt;
    Random random(0xf1e1d);
    ForEachType([&]<class T>(std::type_identity<T>) {
        ForEachAccessor([&]<class U>(std::type_identity<U>, int slot) {
            const bool holds = slot == static_cast<int>(kRvas<T>.accessor);
            const uint32_t get = holds ? kRvas<T>.get : kRefused;
            const uint32_t set = holds ? kRvas<T>.set : kRefused;
            SL_CHECK(HasSlot(kRvas<T>.table, slot, get));
            SL_CHECK(HasSlot(kRvas<T>.table, slot + 9, set));
            uint64_t accepted = 0;
            CheckAccessor<T, U>(ctx, slot, get, set, random, accepted);
            SL_CHECK(holds ? accepted > 50 : accepted == 0);
        });
    });
}

DIFF_TEST(cSLTokenField_ReadWrite, 0x9bb720)
{
    Crt crt;
    Random random(0x2ead);
    ForEachType([&]<class T>(std::type_identity<T>) {
        SL_CHECK(HasSlot(kRvas<T>.table, 0, kRvas<T>.destroy));
        SL_CHECK(HasSlot(kRvas<T>.table, 1, kRvas<T>.read));
        SL_CHECK(HasSlot(kRvas<T>.table, 2, kRvas<T>.write));
        uint64_t accepted = 0, refused = 0;
        for (int round = 0; round < 150; ++round) {
            const uint16_t count = static_cast<uint16_t>(random.Below(5));
            const int failAt = random.Below(3) == 0 ? 1 + random.Below(5) : 0;
            const bool reading = round % 2 == 0;
            const uint32_t size = random.Below(80);
            OnEachSide<T>(ctx, reading ? "read" : "write", count, random,
                          [&](cSLTokenField<T> &field, Side side, Trace &trace, Random values) {
                              using Adapters = cSLTokenFieldAdapters<T>;
                              FakeRecord record(&trace);
                              record.mFailAt = failAt;
                              if (reading) {
                                  record.mData.resize(4 + size);
                                  values.Fill(record.mData.data(), record.mData.size());
                                  if (std::is_same_v<T, cRZString>)
                                      for (size_t at = 4; at + 4 <= record.mData.size();) {
                                          const uint32_t length = values.Below(20);
                                          std::memcpy(&record.mData[at], &length, 4);
                                          at += 4 + length;
                                      }
                                  record.mPosition = 4;
                              }
                              record.mData.reserve(1 << 12);
                              cSLTokenSerialRecordIO io(&record);
                              const void *const table = cSLTokenField<T>::OwnVTable();
                              const auto run = reading ? Pick(ctx, side, kRvas<T>.read, &Adapters::Read, table, 1)
                                                       : Pick(ctx, side, kRvas<T>.write, &Adapters::Write, table, 2);
                              const bool ok = run(&field, nullptr, &io);
                              trace.Add("= %d", ok);
                              trace.AddBytes("record", record.mData.data(), record.mData.size());
                              ++(ok ? accepted : refused);
                          });
        }
        SL_CHECK(accepted > 60 && refused > 20);
    });
}

DIFF_TEST(cSLTokenField_DeletingDestructors, 0x9b9d50)
{
    Crt crt;
    Random random(0xde1);
    ForEachType([&]<class T>(std::type_identity<T>) {
        for (uint32_t flags = 0; flags < 4; ++flags)
            for (uint16_t count = 0; count < 4; ++count) {
                size_t sizes[kSideCount][16] = {};
                size_t frees[kSideCount] = {};
                const uint32_t seed = random();
                for (int i = 0; i < kSideCount; ++i) {
                    const Side side = static_cast<Side>(i);
                    auto *const field = MakeField<T>(ctx, side, {7, kType<T>, count}, Random(seed));
                    const auto destroy = Pick(ctx, side, kRvas<T>.destroy, &cSLTokenFieldAdapters<T>::DeletingDestructor,
                                              cSLTokenField<T>::OwnVTable(), 0);
                    difftest::FreeRecorder recorder;
                    void *const result = destroy(field, nullptr, flags);
                    recorder.Stop();
                    SL_CHECK(result == field);
                    SL_CHECK(recorder.Freed(field) == ((flags & 1) != 0));
                    frees[i] = recorder.SortedSizes(sizes[i], 16);
                    if (!(flags & 1)) ::operator delete(field, sizeof(*field));
                }
                SL_CHECK(frees[kImage] >= 1 + (flags & 1)); // the array, and the field
                for (int i = kAdapter; i < kSideCount; ++i)
                    SL_CHECK(frees[i] == frees[kImage] && std::memcmp(sizes[i], sizes[kImage], sizeof(sizes[i])) == 0);
            }
    });
}

// The base's destructor, which the fields' own ones end with: it frees the name.
DIFF_TEST(cSLTokenFieldBase_Destruct, 0x9b9bb0)
{
    SL_CHECK(HasSlot(cSLTokenFieldBase::kVTable, 0, 0x9b9f20));
    for (const uint32_t length : {0u, 15u, 16u, 40u, 5000u})
        for (int mode = 0; mode < 3; ++mode) { // the destructor alone; the deleting one that keeps, and that frees
            size_t sizes[kSideCount][4] = {};
            size_t frees[kSideCount] = {};
            for (int i = 0; i < kSideCount; ++i) {
                const Side side = static_cast<Side>(i);
                void *const memory = ::operator new(sizeof(cSLTokenFieldBase));
                auto *const field = static_cast<cSLTokenFieldBase *>(memory);
                *static_cast<const void **>(memory) = side == kImage ? GameAddress<const void>(cSLTokenFieldBase::kVTable)
                                                                     : cSLTokenFieldBase::OwnVTable();
                ::new (&field->mName) cRZString(std::string(length, 'n').c_str());
                difftest::FreeRecorder recorder;
                if (mode == 0)
                    Pick(ctx, side, 0x9b9bb0, &cSLTokenFieldBaseAdapters::Destruct, nullptr, -1)(field);
                else
                    Pick(ctx, side, 0x9b9f20, &cSLTokenFieldBaseAdapters::DeletingDestructor, cSLTokenFieldBase::OwnVTable(),
                         0)(field, nullptr, mode - 1);
                recorder.Stop();
                SL_CHECK(recorder.Freed(memory) == (mode == 2));
                frees[i] = recorder.SortedSizes(sizes[i], 4);
                if (mode != 2) ::operator delete(memory, sizeof(cSLTokenFieldBase));
            }
            SL_CHECK(frees[kImage] == (length > 15 ? 1u : 0u) + (mode == 2 ? 1u : 0u));
            for (int i = kAdapter; i < kSideCount; ++i)
                SL_CHECK(frees[i] == frees[kImage] && std::memcmp(sizes[i], sizes[kImage], sizeof(sizes[i])) == 0);
        }
}

DIFF_TEST(cSLTokenField_Uint32Construct, 0x9b9a80)
{
    using Field = cSLTokenField<uint32_t>;
    Crt crt;
    Random random(0xc0);
    for (const uint32_t count : {0u, 1u, 2u, 7u, 1000u, 0xffffu}) {
        const Def def = {random(), static_cast<uint16_t>(random()), static_cast<uint16_t>(count)};
        long long bytes[kSideCount];
        for (int i = 0; i < kSideCount; ++i) {
            const Side side = static_cast<Side>(i);
            auto *const field = static_cast<Field *>(::operator new(sizeof(Field)));
            random.Fill(static_cast<void *>(field), sizeof(Field));
            difftest::AllocationCounter heap;
            SL_CHECK(Pick(ctx, side, 0x9b9a80, &cSLTokenFieldAdapters<uint32_t>::Construct, nullptr, -1)(field, nullptr, def) ==
                     field);
            heap.Stop();
            SL_CHECK(heap.Blocks() == 1);
            bytes[i] = heap.Bytes();
            SL_CHECK(vtpair::IsTableOf(*reinterpret_cast<uint32_t *>(field),
                                       side == kImage ? vtpair::Side::Original : vtpair::Side::Ours, kRvas<uint32_t>.table));
            SL_CHECK(field->id == def.id && field->type == def.type && field->count == def.count);
            SL_CHECK(field->mName.Strlen() == 0 && field->mName.mRefCount == 0);
            uint32_t sum = 0;
            for (uint32_t j = 0; j < count; ++j) sum |= field->mpValues[j];
            SL_CHECK(sum == 0);
            Destroy(ctx, side, field);
        }
        SL_CHECK(bytes[kAdapter] == bytes[kImage]);
    }
}
