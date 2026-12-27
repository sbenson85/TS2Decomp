// Variants in a package record's binary form (cGZPersistDBSerialRecord::GetFieldVariant and SetFieldVariant) and the
// serializable stream over a record that cannot take or give all its bytes. The record is one in memory.
#include "areas.h"

#include "audio/cTSAudioResourceMemory.h"
#include "rz/cRZSerializableStream.h"
#include "rz/cRZVariant.h"

#include <new>
#include <utility>

namespace golden {
namespace {

using namespace rcol;

// A record whose bytes are here; `mRoom` limits what can be written, as a full disk does.
class Record : public cTSAudioResourceMemorySerialRecord {
public:
    explicit Record(Bytes bytes = {}) : cTSAudioResourceMemorySerialRecord(nullptr), mBytes(std::move(bytes)) { AddRef(); }
    bool GetFieldVoid(void *out, uint32_t size) override
    {
        if (size > mBytes.size() - mAt) return false;
        if (size) std::memcpy(out, mBytes.data() + mAt, size);
        mAt += size;
        return true;
    }
    bool SetFieldVoid(const void *data, uint32_t size) override
    {
        if (mBytes.size() + size > mRoom) return false;
        const auto *bytes = static_cast<const uint8_t *>(data);
        mBytes.insert(mBytes.end(), bytes, bytes + size);
        return true;
    }
    uint32_t GetSize() override { return static_cast<uint32_t>(mBytes.size()); }
    uint32_t GetPosition() override { return static_cast<uint32_t>(mAt); }
    bool SeekAbsolute(uint32_t position) override
    {
        if (position > mBytes.size()) return false;
        mAt = position;
        return true;
    }
    bool Close() override { return true; }

    Bytes mBytes;
    size_t mAt = 0;
    size_t mRoom = ~size_t{0};
};

Bytes Words(std::initializer_list<uint32_t> words, const Bytes &tail = {})
{
    Bytes out(words.size() * 4);
    size_t at = 0;
    for (const uint32_t word : words) Put32(out, at, word), at += 4;
    out.insert(out.end(), tail.begin(), tail.end());
    return out;
}

Bytes Counting(size_t size)
{
    Bytes out(size);
    for (size_t i = 0; i < size; ++i) out[i] = static_cast<uint8_t>(i % 2);
    return out;
}

struct Kind {
    const char *name;
    uint32_t code;
    uint32_t element; // bytes of one element
};
constexpr Kind kScalars[] = {{"uint8", 1, 1},  {"uint16", 2, 2}, {"uint32", 3, 4},  {"uint64", 4, 8},
                             {"sint8", 5, 1},  {"sint16", 6, 2}, {"sint32", 7, 4},  {"sint64", 8, 8},
                             {"float32", 9, 4}, {"float64", 0xa, 8}, {"bool", 0xb, 1}};

enum class Answer { kRead, kRefused, kNoMemory };

// Reads one variant; when it comes, `again` is what writing it gives.
Answer Read(const Bytes &bytes, Bytes *again = nullptr)
{
    Record record(bytes);
    cRZVariant *value = nullptr;
    try {
        if (!record.GetFieldVariant(&value)) return value ? Answer::kRead : Answer::kRefused;
    } catch (const std::bad_alloc &) {
        return Answer::kNoMemory;
    }
    if (again) {
        Record out;
        out.SetFieldVariant(value);
        *again = out.mBytes;
    }
    value->Release();
    return Answer::kRead;
}

std::vector<std::pair<std::string, Bytes>> Samples()
{
    std::vector<std::pair<std::string, Bytes>> samples;
    for (const Kind &kind : kScalars) {
        samples.emplace_back(kind.name, Words({kind.code}, Counting(kind.element == 1 ? 1 : kind.element)));
        samples.emplace_back(std::string(kind.name) + " array",
                             Words({kind.code | 0x8000u, 3}, Counting(3 * kind.element)));
    }
    samples.emplace_back("bytes", Words({0x8000, 5}, Counting(5)));
    samples.emplace_back("a long array", Words({0x8003, 200}, Counting(800))); // past the reader's stack buffer
    return samples;
}

void VariantRoundTrips(Test &t)
{
    std::string refused, changed;
    for (const auto &[name, bytes] : Samples()) {
        Bytes again;
        if (Read(bytes, &again) != Answer::kRead) refused += name + "; ";
        else if (again != bytes) changed += name + "; ";
    }
    t.Equal("sound variants refused", refused, "");
    t.Equal("variants written back otherwise", changed, "");
    t.Equal("samples", Samples().size(), 24u);
}

void VariantCuts(Test &t)
{
    std::string taken;
    size_t cuts = 0;
    for (const auto &[name, bytes] : Samples())
        for (size_t n = 0; n < bytes.size(); ++n, ++cuts)
            if (Read(Cut(bytes, n)) != Answer::kRefused) taken += name + " at " + std::to_string(n) + "; ";
    t.Equal("cut variants not refused", taken, "");
    t.True("every length was tried", cuts > 900);
}

void VariantBadCodes(Test &t)
{
    const Bytes tail = Counting(64);
    for (const uint32_t code : {0xdu, 0xfu, 0x10u, 0x11u, 0x12u, 0x100u, 0x7fffu, 0x800du, 0x800fu, 0x8012u, 0xffffu,
                                0x10001u, 0x80000001u, 0xffffffffu})
        t.True("code " + std::to_string(code), Read(Words({code, 1}, tail)) == Answer::kRefused);
    t.True("the empty code needs nothing", Read(Words({0})) == Answer::kRead);
}

void VariantHugeCounts(Test &t)
{
    // A count the record cannot hold is refused; one that no block can be had for throws.
    for (const uint32_t code : {0x8000u, 0x8001u, 0x8002u, 0x8003u, 0x8004u, 0x800au}) {
        const std::string name = "code " + std::to_string(code);
        t.True(name + ", a thousand of three", Read(Words({code, 1000}, Counting(3))) == Answer::kRefused);
        t.True(name + ", all ones", Read(Words({code, 0xffffffffu}, Counting(16))) == Answer::kNoMemory);
    }
    t.True("a count whose size wraps 32 bits", Read(Words({0x8003, 0x40000001u}, Counting(16))) == Answer::kNoMemory);
}

void VariantStrings(Test &t)
{
    constexpr uint32_t kString = 0x800c;
    const auto record = [](uint32_t header, const Bytes &tail) { return Words({kString, header}, tail); };
    t.True("more units than allowed", Read(record(200001, Counting(16))) == Answer::kRefused);
    t.True("all the units a header can say", Read(record(0x00ffffff, Counting(16))) == Answer::kRefused);
    t.True("all the wide units", Read(record(0x10ffffff, Counting(16))) == Answer::kRefused);
    t.True("units that are not there", Read(record(100, Bytes{'a', 'b'})) == Answer::kRefused);
    t.True("wide units that are not there", Read(record(0x10000004, Bytes{'a', 0})) == Answer::kRefused);
    Bytes written;
    {
        Record out;
        const cRZVariant text("golden");
        cRZVariant value(text);
        value.AddRef();
        out.SetFieldVariant(&value);
        written = out.mBytes;
    }
    size_t taken = 0, cuts = 0;
    for (size_t n = 0; n < written.size(); ++n, ++cuts) taken += Read(Cut(written, n)) == Answer::kRead;
    t.True("a written char array is there", written.size() > 8);
    t.Equal("cut char arrays taken", taken, 0u);
}

void VariantFullRecord(Test &t)
{
    std::string taken, over;
    size_t rooms = 0;
    for (const auto &[name, bytes] : Samples()) {
        Record source(bytes);
        cRZVariant *value = nullptr;
        if (!source.GetFieldVariant(&value)) {
            t.Fail(name + " does not read");
            continue;
        }
        for (size_t room = 0; room < bytes.size(); ++room, ++rooms) {
            Record out;
            out.mRoom = room;
            if (out.SetFieldVariant(value)) taken += name + " in " + std::to_string(room) + "; ";
            if (out.mBytes.size() > room) over += name + "; ";
        }
        value->Release();
    }
    t.Equal("writes into too little room that say they worked", taken, "");
    t.Equal("writes past the room", over, "");
    t.True("every room was tried", rooms > 900);
}

void VariantDamage(Test &t)
{
    fuzz::Random random(0x261227);
    size_t read = 0, refused = 0, noMemory = 0;
    for (const auto &[name, bytes] : Samples()) {
        for (int i = 0; i < 40; ++i) {
            Bytes changed = bytes;
            const uint32_t at = random.Below(static_cast<uint32_t>(changed.size()));
            const uint8_t change = static_cast<uint8_t>(1 + random.Below(255));
            // Not the top half of an array's count: blocks of hundreds of megabytes are slow to fill.
            if ((bytes[1] & 0x80) && (at == 6 || at == 7)) continue;
            changed[at] ^= change;
            const Answer answer = Read(changed);
            read += answer == Answer::kRead;
            refused += answer == Answer::kRefused;
            noMemory += answer == Answer::kNoMemory;
        }
    }
    t.Equal("read", read, 487u);
    // Whether a very large block can be had depends on the process, so the two ways of saying no are counted together.
    t.Equal("refused or no memory", refused + noMemory, 429u);
}

// The serializable stream's own reader and writer do not look at what the record answers.
void StreamOverFullRecord(Test &t)
{
    cRZSerializableStream source(0);
    const Bytes payload = Counting(32);
    source.SetVoid(payload.data(), 32);
    size_t sayWorked = 0, within = 0;
    for (size_t room = 0; room < 36; ++room) {
        Record out;
        out.mRoom = room;
        sayWorked += source.Write(reinterpret_cast<ifaces::cIGZOStream *>(out.GetOStream(0)));
        within += out.mBytes.size() <= room;
    }
    t.Equal("writes that say they worked", sayWorked, 36u);
    t.Equal("writes within the room", within, 36u);
    Record whole;
    source.Write(reinterpret_cast<ifaces::cIGZOStream *>(whole.GetOStream(0)));
    t.Equal("size then bytes", whole.mBytes.size(), 36u);
    t.Equal("size written", Get32(whole.mBytes, 0), 32u);
}

} // namespace

Area StreamFuzz()
{
    return {"variants and streams",
            {{"variant: sound values go round", VariantRoundTrips},
             {"variant: cut at every byte", VariantCuts},
             {"variant: codes no reader has", VariantBadCodes},
             {"variant: array counts out of range", VariantHugeCounts},
             {"variant: string headers out of range", VariantStrings},
             {"variant: a record with too little room", VariantFullRecord},
             {"variant: damaged bytes", VariantDamage},
             {"serializable stream: a record with too little room", StreamOverFullRecord}}};
}

} // namespace golden
