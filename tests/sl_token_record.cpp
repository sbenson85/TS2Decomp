// cSLTokenRecord (vtable 0xe6061c): src/gz/cSLTokenRecord.* (lane 261215d). Random scripts of calls on a record made by
// each side's constructor, over one logging serial record per side (tests/sl_token_fx.h): after every call the result,
// the record's fields and all its tokens with their values are compared, and at the end the bytes written and the heap.
// Directed cases follow for what the scripts cannot be sure to reach.
//
// Narrowed: the original leaves a new token's numbers uninitialised (slfx::Crt), and what its text reader finds behind
// the end of the record is undefined (sl_token_serial_record_io.cpp), so a text record is only cut short where its
// tokens are 32 bits and wider.
#include "sl_token_fx.h"

#include "gz/cSLTokenField.h"
#include "gz/cSLTokenRecord.h"

#include <optional>

using namespace slfx;

namespace {

using Record = cSLTokenRecord;
using Adapters = cSLTokenRecordAdapters;
using Key = cGZPersistResourceKey;
using Def = cGZPersistTokenDef;
using IO = cSLTokenSerialRecordIO;
using IOText = cSLTokenSerialRecordIO_Text;

template <class T> void DumpValues(Trace &trace, const cSLTokenFieldBase &field)
{
    const auto &values = static_cast<const cSLTokenField<T> &>(field).mpValues;
    for (uint32_t i = 0; i < field.count; ++i) trace.AddValue("  value", values[i]);
}

void DumpField(Trace &trace, const cSLTokenFieldBase &field)
{
    trace.Add(" field %x type %u count %u", field.id, field.type, field.count);
    trace.AddString("  name", field.mName);
    switch (field.type) {
    case Def::kUint8: case Def::kSint8: return DumpValues<uint8_t>(trace, field);
    case Def::kUint16: case Def::kSint16: return DumpValues<uint16_t>(trace, field);
    case Def::kUint32: case Def::kSint32: case Def::kFloat32: return DumpValues<uint32_t>(trace, field);
    case Def::kSint64: case Def::kUint64: case Def::kFloat64: return DumpValues<uint64_t>(trace, field);
    case Def::kString: return DumpValues<cRZString>(trace, field);
    case Def::kResKey: return DumpValues<Key>(trace, field);
    default: trace.Add("  of no type");
    }
}

// ---- stored tokens ----

const Def kEnd = {1, Def::kUint32, 1};

// The tokens of one test: few ids, two definitions for each, so that calls meet and collide.
struct Pool {
    std::vector<Def> defs;
    explicit Pool(Random &random)
    {
        for (uint32_t id : {2u, 3u, 5u, 0x80000000u, 0xfffffff0u})
            for (int i = 0; i < 2; ++i)
                defs.push_back({id, static_cast<uint16_t>(1 + random.Below(12)), static_cast<uint16_t>(1 + random.Below(3))});
        defs[0].type = 0;                     // no type
        defs[2].type = 13;                    // nor this
        defs[4].count = 0;                    // no values
        defs[6].type = defs[7].type;          // differs in the count alone
        defs[6].count = defs[7].count + 1;
    }
    const Def &Pick(Random &random) const { return defs[random.Below(static_cast<uint32_t>(defs.size()))]; }
};

void Append(std::string &data, const void *bytes, size_t size) { data.append(static_cast<const char *>(bytes), size); }

void AppendBinary(std::string &data, const Def &def, Random &random)
{
    Append(data, &def, sizeof(def));
    for (int i = 0; i < def.count; ++i) {
        const auto number = [&](auto value) { Append(data, &value.value, sizeof(value.value)); };
        switch (def.type) {
        case Def::kUint8: case Def::kSint8: number(Value<uint8_t>(random)); break;
        case Def::kUint16: case Def::kSint16: number(Value<uint16_t>(random)); break;
        case Def::kUint32: case Def::kSint32: number(Value<uint32_t>(random)); break;
        case Def::kFloat32: number(Value<float>(random)); break;
        case Def::kFloat64: number(Value<double>(random)); break;
        case Def::kSint64: case Def::kUint64: number(Value<uint64_t>(random)); break;
        case Def::kResKey: number(Value<uint32_t>(random)); number(Value<uint64_t>(random)); break;
        case Def::kString: {
            const uint32_t length = random.Length();
            Append(data, &length, 4);
            data += random.Text(length, true);
        }
        }
    }
}

void AppendText(std::string &data, const Def &def, Random &random)
{
    char text[120];
    std::snprintf(text, sizeof(text), "\r\nTK_%u[ %u, %d, %d ]=", def.id, def.id, def.type, def.count);
    data += text;
    for (int i = 0; i < def.count; ++i) {
        if (random.Below(4) == 0) data += " ;note\r\n";
        switch (def.type) {
        case Def::kString: data += " text" + std::to_string(random.Below(1000)); break;
        case Def::kUint64: // read in its binary form
            data.append(8, static_cast<char>(random()));
            continue;
        case Def::kResKey: data += "1, 2, " + std::to_string(random()); break;
        case Def::kFloat32: case Def::kFloat64: data += " -1.5e" + std::to_string(random.Below(30)); break;
        default: data += " " + std::to_string(static_cast<int32_t>(random())); break;
        }
        data += ",";
    }
}

// The contents of a serial record: mostly well-formed, with the type id `typeId`.
std::vector<uint8_t> Stored(uint32_t typeId, const Pool &pool, Random &random)
{
    const bool text = typeId == Record::kTextTypeId;
    const bool damaged = random.Below(3) == 0;
    std::string data;
    Append(data, &typeId, 4);
    for (uint32_t i = random.Below(5); i > 0; --i) {
        const Def &def = pool.Pick(random);
        const bool uses = def.type != 0 && def.type < 13 && def.count != 0;
        if (!uses && !damaged) continue;
        const bool wide = def.type == Def::kUint32 || def.type == Def::kSint32 || def.type == Def::kSint64 ||
                          def.type == Def::kFloat32 || def.type == Def::kFloat64;
        if (text && damaged && uses && !wide) continue;
        text ? AppendText(data, def, random) : AppendBinary(data, def, random);
    }
    if (damaged) {
        if (data.size() > 4) data.resize(4 + random.Below(static_cast<uint32_t>(data.size()) - 4));
    } else {
        text ? AppendText(data, kEnd, random) : AppendBinary(data, kEnd, random);
        data += "    ";
    }
    return {data.begin(), data.end()};
}

// ---- one side ----

constexpr struct {
    uint32_t rva;
    uint16_t type; // of the tokens this accessor is for
} kGetters[12] = {{0x9ba990, Def::kUint8},  {0x9ba990, Def::kSint8},  {0x9ba8d0, Def::kUint16}, {0x9ba8d0, Def::kSint16},
                  {0x9baa10, Def::kUint32}, {0x9ba910, Def::kSint32}, {0x9ba950, Def::kUint64}, {0x9ba950, Def::kSint64},
                  {0x9ba810, Def::kFloat32}, {0x9ba850, Def::kFloat64}, {0x9ba9d0, Def::kString}, {0x9ba890, Def::kResKey}};
constexpr uint32_t kSetters[12] = {0x9bbf20, 0x9bbf20, 0x9bbe30, 0x9bbe30, 0x9bbfc0, 0x9bbe80,
                                   0x9bbed0, 0x9bbed0, 0x9bbd40, 0x9bbd90, 0x9bbf70, 0x9bbde0};

using Accessor = bool(__fastcall *)(Record *, void *, const Def &, void *, uint32_t);
template <class Fn> Accessor AsAccessor(Fn fn) { return reinterpret_cast<Accessor>(fn); }

Accessor AdapterOf(int accessor, bool set)
{
    const Accessor get[12] = {AsAccessor(&Adapters::GetUint8),   AsAccessor(&Adapters::GetUint8),
                              AsAccessor(&Adapters::GetUint16),  AsAccessor(&Adapters::GetUint16),
                              AsAccessor(&Adapters::GetUint32),  AsAccessor(&Adapters::GetSint32),
                              AsAccessor(&Adapters::GetSint64),  AsAccessor(&Adapters::GetSint64),
                              AsAccessor(&Adapters::GetFloat32), AsAccessor(&Adapters::GetFloat64),
                              AsAccessor(&Adapters::GetString),  AsAccessor(&Adapters::GetResKey)};
    const Accessor put[12] = {AsAccessor(&Adapters::SetUint8),   AsAccessor(&Adapters::SetUint8),
                              AsAccessor(&Adapters::SetUint16),  AsAccessor(&Adapters::SetUint16),
                              AsAccessor(&Adapters::SetUint32),  AsAccessor(&Adapters::SetSint32),
                              AsAccessor(&Adapters::SetSint64),  AsAccessor(&Adapters::SetSint64),
                              AsAccessor(&Adapters::SetFloat32), AsAccessor(&Adapters::SetFloat64),
                              AsAccessor(&Adapters::SetString),  AsAccessor(&Adapters::SetResKey)};
    return set ? put[accessor] : get[accessor];
}

struct Counts {
    uint64_t opened, refusedOpen, got, set, found, created, read, written;
};

struct Subject {
    difftest::Context &ctx;
    Side side;
    Trace trace;
    FakeRecord file{&trace};
    Record *record;
    Counts counts = {};

    Subject(difftest::Context &ctx, Side side, Random random) : ctx(ctx), side(side)
    {
        trace.text.reserve(1 << 19);
        file.mData.reserve(1 << 14);
        random.Fill(&file.mDB.mKey, sizeof(Key));
        void *const memory = ::operator new(sizeof(Record));
        std::memset(memory, 0xa5, sizeof(Record));
        record = Function(0x9b9b00, &Adapters::Construct, -1)(static_cast<Record *>(memory));
        SL_CHECK(record == memory);
        SL_CHECK(vtpair::IsTableOf(*reinterpret_cast<uint32_t *>(record),
                                   side == kImage ? vtpair::Side::Original : vtpair::Side::Ours, Record::kVTable));
        Dump();
    }

    template <class Fn> Fn Function(uint32_t rva, Fn adapter, int slot)
    {
        return Pick(ctx, side, rva, adapter, Record::OwnVTable(), slot);
    }

    void Dump()
    {
        difftest::NotCounted bookkeeping;
        trace.Add("refs %u, %s, type id %x, open %d text %d writing %d, %u tokens", record->mRefCount,
                  record->mpRecord == &file ? "the record" : record->mpRecord ? "another record" : "no record",
                  record->mTypeId, record->mOpen, record->mText, record->mWriting, record->mFields.size());
        for (const auto &[id, field] : record->mFields) {
            trace.Add(" %x:", id);
            DumpField(trace, *field);
        }
    }
    void Result(const char *what, uint32_t result)
    {
        trace.Add("%s = %u", what, result);
        Dump();
    }

    void Store(const std::vector<uint8_t> &data)
    {
        difftest::NotCounted bookkeeping;
        file.mData = data;
        file.mPosition = 0;
    }

    bool Open(int how, uint32_t typeId)
    {
        difftest::FillStackBelow();
        bool ok = false;
        if (how == 0) ok = Function(0x9bac90, &Adapters::OpenForRead, 3)(record, nullptr, &file);
        if (how == 1) ok = Function(0x9bad70, &Adapters::OpenForReadAs, 4)(record, nullptr, &file, typeId);
        if (how == 2) ok = Function(0x9bae50, &Adapters::OpenForTextWrite, 5)(record, nullptr, &file);
        if (how == 3) ok = Function(0x9bae20, &Adapters::OpenForBinaryWrite, 6)(record, nullptr, &file);
        ++(ok ? counts.opened : counts.refusedOpen);
        Result("open", ok);
        return ok;
    }
    void Close()
    {
        Function(0x9bc0a0, &Adapters::Close, -1)(record);
        Result("close", 0);
    }
    bool Get(int accessor, const Def &def, uint32_t index, Random &random)
    {
        const Accessor get = Function(kGetters[accessor].rva, AdapterOf(accessor, false), 12 + accessor);
        Value<cRZString> text(random);
        Value<Key> bytes(random); // 16 bytes: no value is larger
        void *const out = accessor == 10 ? static_cast<void *>(static_cast<cIGZString *>(&text.value)) : &bytes.value;
        const bool ok = get(record, nullptr, def, out, index);
        trace.AddValue("text", text.value);
        trace.AddValue("bytes", bytes.value);
        counts.got += ok;
        Result("get", ok);
        return ok;
    }
    bool Set(int accessor, const Def &def, uint32_t index, Random &random)
    {
        const Accessor set = Function(kSetters[accessor], AdapterOf(accessor, true), 24 + accessor);
        Value<cRZString> text(random);
        struct { double d; uint64_t spare; } bytes = {};
        if (accessor == 8) {
            const Value<float> value(random);
            std::memcpy(&bytes, &value.value, 4);
        } else if (accessor == 9) {
            bytes.d = Value<double>(random).value;
        } else {
            random.Fill(&bytes, sizeof(bytes));
        }
        void *const in = accessor == 10 ? static_cast<void *>(static_cast<cIGZString *>(&text.value)) : &bytes;
        const bool ok = set(record, nullptr, def, in, index);
        counts.set += ok;
        Result("set", ok);
        return ok;
    }
    bool HasToken(const Def &def)
    {
        const bool ok = Function(0x9bae80, &Adapters::HasToken, 10)(record, nullptr, def);
        Result("has", ok);
        return ok;
    }
    bool SetName(const Def &def, const char *text, uint32_t length)
    {
        const cRZString name(text, length);
        const bool ok = Function(0x9bc010, &Adapters::SetTokenName, 11)(record, nullptr, def, &name);
        Result("name", ok);
        return ok;
    }
    bool FindOrCreate(bool create, const Def &def)
    {
        cSLTokenFieldBase *const untouched = reinterpret_cast<cSLTokenFieldBase *>(&file);
        cSLTokenFieldBase *field = untouched;
        const bool ok = create ? Function(0x9b9fd0, &Adapters::CreateField, -1)(record, nullptr, def, field)
                               : Function(0x9ba7a0, &Adapters::FindField, -1)(record, nullptr, def, field);
        if (field == untouched || !field)
            trace.Add(field ? "untouched" : "null");
        else if (ok || !create)
            DumpField(trace, *field);
        else
            trace.Add("a field"); // the dropped one, or the equal one
        (create ? counts.created : counts.found) += ok;
        Result(create ? "create" : "find", ok);
        return ok;
    }
    // The two loops on their own, with a codec over another record.
    bool ReadOrWriteAll(bool write, bool text, const std::vector<uint8_t> &data, int failAt)
    {
        FakeRecord other(&trace);
        {
            difftest::NotCounted bookkeeping;
            other.mData.reserve(1 << 14);
            if (!write) other.mData = data;
        }
        other.mPosition = 4;
        other.mFailAt = failAt;
        IO binary(&other);
        IOText textual(&other);
        IO *const io = text ? &textual : &binary;
        difftest::FillStackBelow();
        const bool ok = write ? Function(0x9bd0e0, &Adapters::WriteAll, -1)(record, nullptr, io)
                              : Function(0x9bba60, &Adapters::ReadAll, -1)(record, nullptr, io);
        trace.AddBytes("other record", other.mData.data(), other.mData.size());
        (write ? counts.written : counts.read) += ok;
        Result(write ? "write all" : "read all", ok);
        difftest::NotCounted bookkeeping;
        std::vector<uint8_t>().swap(other.mData);
        return ok;
    }
    void Query(uint32_t riid)
    {
        void *out = this;
        const bool ok = Function(0x9baef0, &Adapters::QueryInterface, 0)(record, nullptr, riid, &out);
        trace.Add("out %s", out == record ? "the object" : out == this ? "untouched" : "another");
        Result("query", ok);
    }
    uint32_t Release() { return Function(0x9bbac0, &Adapters::Release, 2)(record); }
    uint32_t TypeId() { return Function(0x9ba790, &Adapters::GetTypeId, 8)(record); }
    bool IsText()
    {
        // Four bytes and shared, so without a hook or an adapter: on both our sides through our table (slot 9).
        using Fn = bool(__fastcall *)(Record *);
        if (side == kImage) return ctx.Original<Fn>(0x4576f0)(record);
        return static_cast<cIGZPersistTokenRecord *>(record)->IsText();
    }
    uint32_t AddRef()
    {
        // Shared as well: slot 1 of our table.
        using Fn = uint32_t(__fastcall *)(Record *);
        if (side == kImage) return ctx.Original<Fn>(0x148fb0)(record);
        return static_cast<cIGZUnknown *>(record)->AddRef();
    }
    void GetKey(Random &random)
    {
        Value<Key> key(random);
        const bool ok = Function(0x9baa50, &Adapters::GetKey, 7)(record, nullptr, key.value);
        trace.AddValue("key", key.value);
        Result("key", ok);
    }
    bool SetText(const Def &def, uint32_t index, const std::string &text)
    {
        const cRZString value(text.data(), static_cast<uint32_t>(text.size()));
        const bool ok = Function(0x9bbf70, &Adapters::SetString, 34)(record, nullptr, def, &value, index);
        Result("set text", ok);
        return ok;
    }
    // Gives up every reference; the last one deletes the record, which leaves nothing to destroy.
    void ReleaseAll()
    {
        for (uint32_t left = record->mRefCount; left > 1; --left) SL_CHECK(Release() == left - 1);
        SL_CHECK(Release() == 0);
        record = nullptr;
        TraceFile("released");
    }
    void Destroy(uint32_t flags)
    {
        if (!record) return;
        Record *const result = Function(0x9b9f40, &Adapters::DeletingDestructor, 36)(record, nullptr, flags);
        SL_CHECK(result == record);
        if (!(flags & 1)) ::operator delete(static_cast<void *>(record), sizeof(Record));
        TraceFile("destroyed");
    }
    void TraceFile(const char *what)
    {
        trace.Add("%s; the file has %u references", what, file.mRefs);
        trace.AddBytes("file", file.mData.data(), file.mData.size());
    }
};

// Runs `body` on a record of each side's, destroys it and compares the traces and the heap.
template <class Body> void OnEachSide(difftest::Context &ctx, const char *what, uint32_t seed, Counts &total, Body body)
{
    Trace trace[kSideCount];
    long long blocks[kSideCount], bytes[kSideCount];
    for (int i = 0; i < kSideCount; ++i) {
        difftest::AllocationCounter heap;
        {
            std::optional<Subject> subject;
            {
                // Its buffers are the test's, its record is not.
                subject.emplace(ctx, static_cast<Side>(i), Random(seed));
            }
            Random random(seed);
            body(*subject, random);
            subject->Destroy(seed & 3);
            trace[i] = subject->trace;
            for (size_t n = 0; n < sizeof(Counts) / sizeof(uint64_t); ++n)
                reinterpret_cast<uint64_t *>(&total)[n] += reinterpret_cast<const uint64_t *>(&subject->counts)[n];
        }
        heap.Stop();
        blocks[i] = heap.Blocks() - 1; // the copied trace
        bytes[i] = heap.Bytes() - static_cast<long long>(trace[i].text.capacity());
    }
    Compare(ctx, what, trace);
    ++ctx.cases;
    for (int i = kAdapter; i < kSideCount; ++i)
        if (blocks[i] != blocks[kImage] || bytes[i] != bytes[kImage])
            ctx.Fail("%s, seed %u: %lld blocks of %lld bytes left, %s %lld of %lld", what, seed, blocks[kImage],
                     bytes[kImage], kSideNames[i], blocks[i], bytes[i]);
}

uint32_t AnIndex(const Def &def, Random &random)
{
    const uint32_t choices[] = {0, 0, 0, def.count - 1u, def.count - 1u, def.count, 0xffffffffu, random()};
    return choices[random.Below(8)];
}

int AccessorFor(const Def &def, Random &random)
{
    if (random.Below(4) != 0)
        for (int i = 0; i < 12; ++i)
            if (kGetters[i].type == def.type) return i;
    return static_cast<int>(random.Below(12));
}

uint32_t ATypeId(Random &random)
{
    const uint32_t choices[] = {Record::kTextTypeId, Record::kTextTypeId, Record::kBinaryTypeId, Record::kBinaryTypeId,
                                Record::kBinaryTypeId, 0, random()};
    return choices[random.Below(7)];
}

void Step(Subject &subject, const Pool &pool, Random &random)
{
    const Def def = pool.Pick(random);
    switch (random.Below(24)) {
    case 0: case 1: case 2: {
        const uint32_t typeId = ATypeId(random);
        {
            difftest::NotCounted bookkeeping;
            subject.Store(Stored(typeId, pool, random));
        }
        const int how = static_cast<int>(random.Below(4));
        if (how == 1) subject.file.mPosition = 4;
        subject.file.mFailAt = random.Below(5) == 0 ? 1 + random.Below(12) : 0;
        subject.Open(how, typeId);
        subject.file.mFailAt = 0;
        break;
    }
    case 3:
        subject.file.mFailAt = random.Below(3) == 0 ? 1 + random.Below(12) : 0;
        subject.Close();
        subject.file.mFailAt = 0;
        break;
    case 4: case 5: case 6: case 7: case 8: case 9:
        subject.Set(AccessorFor(def, random), def, AnIndex(def, random), random);
        break;
    case 10: case 11: case 12: case 13:
        subject.Get(AccessorFor(def, random), def, AnIndex(def, random), random);
        break;
    case 14: subject.HasToken(def); break;
    case 15: {
        difftest::NotCounted bookkeeping;
        const std::string name = random.Text(random.Length());
        subject.SetName(def, name.data(), static_cast<uint32_t>(name.size()));
        break;
    }
    case 16: subject.FindOrCreate(false, def); break;
    case 17: subject.FindOrCreate(true, def); break;
    case 18: {
        const bool text = random.Below(2) != 0;
        std::vector<uint8_t> data;
        {
            difftest::NotCounted bookkeeping;
            data = Stored(text ? Record::kTextTypeId : Record::kBinaryTypeId, pool, random);
        }
        subject.ReadOrWriteAll(false, text, data, 0);
        difftest::NotCounted bookkeeping;
        std::vector<uint8_t>().swap(data);
        break;
    }
    case 19: subject.ReadOrWriteAll(true, random.Below(2) != 0, {}, random.Below(2) ? 1 + random.Below(16) : 0); break;
    case 20: {
        const uint32_t riids[] = {1, 0xa2ace662, 0, random()};
        subject.Query(riids[random.Below(4)]);
        break;
    }
    case 21:
        if (random.Below(2) == 0)
            subject.Result("add ref", subject.AddRef());
        else if (subject.record->mRefCount > 1)
            subject.Result("release", subject.Release());
        break;
    case 22: subject.GetKey(random); break;
    case 23:
        subject.Result("type id", subject.TypeId());
        subject.Result("is text", subject.IsText());
        break;
    }
}

} // namespace

DIFF_TEST(cSLTokenRecord_Scripts, 0x9b9fd0)
{
    Crt crt;
    Counts total = {};
    for (uint32_t seed = 1; seed <= 1500; ++seed)
        OnEachSide(ctx, "script", seed, total, [&](Subject &subject, Random &random) {
            std::optional<Pool> pool;
            {
                difftest::NotCounted bookkeeping;
                pool.emplace(random);
            }
            for (int step = 0; step < 30; ++step) Step(subject, *pool, random);
            difftest::NotCounted bookkeeping;
            pool.reset();
        });
    SL_CHECK(total.opened > 1000 && total.refusedOpen > 1000);
    SL_CHECK(total.got > 1000 && total.set > 1000);
    SL_CHECK(total.found > 200 && total.created > 200);
    SL_CHECK(total.read > 200 && total.written > 200);
}

// The image's table: each body is where the slots of ours (and so the calls through them) have it.
DIFF_TEST(cSLTokenRecord_Slots, 0x9ba790)
{
    constexpr uint32_t kFirst[12] = {0x9baef0, 0x148fb0, 0x9bbac0, 0x9bac90, 0x9bad70, 0x9bae50,
                                     0x9bae20, 0x9baa50, 0x9ba790, 0x4576f0, 0x9bae80, 0x9bc010};
    for (int i = 0; i < 12; ++i) {
        SL_CHECK(HasSlot(Record::kVTable, i, kFirst[i]));
        SL_CHECK(HasSlot(Record::kVTable, 12 + i, kGetters[i].rva));
        SL_CHECK(HasSlot(Record::kVTable, 24 + i, kSetters[i]));
    }
    SL_CHECK(HasSlot(Record::kVTable, 36, 0x9b9f40));
}

// Every type of token, written in both forms by the record's own close and read back by the next open: what was set is
// what comes out, and the types that no accessor serves (ORIGINAL-BUG in cSLTokenRecord.cpp) still keep their place. Not uint64_t in the text form: it is
// read back as binary there (ORIGINAL-BUG in cSLTokenSerialRecordIO.cpp) and swallows what follows; the scripts have it.
DIFF_TEST(cSLTokenRecord_RoundTrip, 0x9bc0a0)
{
    Crt crt;
    Counts total = {};
    for (uint32_t seed = 1; seed <= 24; ++seed) {
        const bool text = seed % 2 != 0;
        OnEachSide(ctx, text ? "text round trip" : "binary round trip", seed, total, [&](Subject &subject, Random &random) {
            constexpr uint16_t kAnswered[] = {Def::kUint8, Def::kUint16, Def::kUint32, Def::kSint32,
                                              Def::kFloat32, Def::kSint64, Def::kString, Def::kResKey};
            const auto answered = [&](uint16_t type) {
                for (const uint16_t one : kAnswered)
                    if (one == type) return true;
                return false;
            };
            const uint16_t count = static_cast<uint16_t>(1 + seed % 3);
            const auto def = [&](int type) {
                return Def{0x80000000u - 3u * type, static_cast<uint16_t>(type), count};
            };
            SL_CHECK(subject.Open(text ? 2 : 3, 0));
            SL_CHECK(subject.IsText() == text);
            SL_CHECK(subject.TypeId() == (text ? Record::kTextTypeId : Record::kBinaryTypeId));
            SL_CHECK(!subject.Open(0, 0) && !subject.Open(1, Record::kBinaryTypeId) && !subject.Open(2, 0) && !subject.Open(3, 0));
            const auto skipped = [&](int i) { return text && kGetters[i].type == Def::kUint64; };
            for (int i = 0; i < 12; ++i) {
                if (skipped(i)) continue;
                const Def one = def(kGetters[i].type);
                for (uint32_t index = 0; index < count; ++index) {
                    if (one.type == Def::kString) {
                        char value[40];
                        std::snprintf(value, sizeof(value), "%*u", index == 1 ? 30 : 3, random.Below(1000));
                        SL_CHECK(subject.SetText(one, index, value));
                    } else {
                        SL_CHECK(subject.Set(i, one, index, random) == answered(one.type));
                    }
                }
                SL_CHECK(!subject.Set(i, one, count, random));
                SL_CHECK(subject.HasToken(one));
            }
            {
                difftest::NotCounted bookkeeping;
                const std::string name(300, 'n');
                subject.SetName(def(Def::kUint32), name.data(), 300);
                subject.SetName(def(Def::kString), "a\0b", 3);
                subject.SetName(def(Def::kResKey), "", 0);
            }
            subject.Close();
            SL_CHECK(subject.file.mRefs == 1 && subject.record->mFields.empty() && subject.TypeId() == 0);

            subject.file.mPosition = 0;
            const bool opened = subject.Open(0, 0);
            SL_CHECK(opened);
            SL_CHECK(subject.record->mFields.size() == (text ? 11u : 12u));
            if (opened)
                for (int i = 0; i < 12; ++i)
                    for (uint32_t index = 0; index <= count && !skipped(i); ++index)
                        SL_CHECK(subject.Get(i, def(kGetters[i].type), index, random) ==
                                 (answered(kGetters[i].type) && index < count));
            subject.ReleaseAll();
        });
    }
}

// The last reference stores an open record's tokens and lets go of the file, as the destructor does.
DIFF_TEST(cSLTokenRecord_LastRelease, 0x9bbac0)
{
    Crt crt;
    Counts total = {};
    for (uint32_t seed = 0; seed < 48; ++seed)
        OnEachSide(ctx, "last release", seed, total, [&](Subject &subject, Random &random) {
            const int how = static_cast<int>(seed % 4); // 0: never opened
            for (uint32_t refs = seed / 4 % 3; refs > 0; --refs) {
                subject.Query(1);
                const uint32_t before = subject.record->mRefCount;
                SL_CHECK(subject.AddRef() == before + 1 && subject.record->mRefCount == before + 1);
            }
            if (how == 1) {
                const uint32_t typeId = Record::kBinaryTypeId;
                difftest::NotCounted bookkeeping;
                std::string data;
                Append(data, &typeId, 4);
                AppendBinary(data, {9, Def::kString, 2}, random);
                AppendBinary(data, kEnd, random);
                subject.Store({data.begin(), data.end()});
            }
            if (how != 0) SL_CHECK(subject.Open(how == 1 ? 0 : how, 0));
            const Def def = {7, Def::kUint32, 2}, other = {7, Def::kUint16, 2}, none = {8, 0, 1}, empty = {8, Def::kUint32, 0};
            SL_CHECK(subject.Set(4, def, 1, random));
            SL_CHECK(!subject.Set(4, none, 0, random) && !subject.Set(4, empty, 0, random));
            if (seed / 12 % 2) {
                // Another definition of the same id takes the token's place (and the original drops the first one).
                SL_CHECK(!subject.HasToken(other) && !subject.FindOrCreate(false, other));
                SL_CHECK(subject.Set(2, other, 1, random) && subject.HasToken(other) && !subject.HasToken(def));
            }
            SL_CHECK(!subject.FindOrCreate(true, seed / 12 % 2 ? other : def));
            subject.file.mFailAt = how > 1 && seed / 24 % 2 ? 1 + static_cast<int>(random.Below(4)) : 0;
            subject.ReleaseAll();
            SL_CHECK(subject.file.mRefs == 1);
        });
}
