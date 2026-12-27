// The records these are kept in: a neighbour's person data (career, aspiration, influence, turn-ons), records of older
// layouts, and the record of one relationship.
#include "areas.h"
#include "fakes.h"

#include "ifaces/cIGZPersistDBRecordStub.h"
#include "rz/cRZSerializableStream.h"
#include "ts/cTSAttractionManager.h"
#include "ts/cTSRelationshipEntry.h"

#include <set>
#include <string>

namespace golden {
namespace {

// Person data words of age, gender, school, the aspiration meter, semester, influence, the fixed meter and the last one.
constexpr uint32_t kWords[] = {0x3a, 0x41, 0x6b, 0x6c, 0xa0, 0xa1, 0xa2, 0xae, 0xb0, 0xb1, 0xb2, 0xc1, 0xe6};

void CareerWordsSaved(Test &t)
{
    World w;
    PersonData data;
    data.mId = 0x77;
    w.definitions.mRecords[0x77] = static_cast<ifaces::NbrPersonData *>(&data);
    const Counted<cTSNeighbor> sim = NewNeighbor(9, data);
    uint16_t value = 1000;
    for (const uint32_t word : kWords) sim->SetAttribute(word, value += 7);
    sim->SetExtraWord(1, 0x01020304);
    sim->SetExtraWord(2, 0xfffefdfc);
    const Bytes bytes = Saved(*sim);
    const Counted<cTSNeighbor> back = Hold(cTSNeighbor::Create());
    if (!t.True("Read", Load(*back, bytes))) return;
    value = 1000;
    for (const uint32_t word : kWords) t.Equal("word " + std::to_string(word), back->GetAttribute(word), value += 7);
    t.Equal("the id", back->GetId(), 9);
    t.Equal("the data id", back->GetPersonDataId(), 0x77u);
    t.Equal("the first extra word", back->GetExtraWord(1), 0x01020304u);
    t.Equal("the second", back->GetExtraWord(2), 0xfffefdfcu);
    t.True("saved the same", Saved(*back) == bytes);
}

void Put(Bytes &bytes, uint32_t value, int size)
{
    for (int i = 0; i < size; ++i) bytes.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

// A record of a version and attribute layout, with `count` attributes, the i-th being 100 + i.
Bytes OldRecord(uint32_t version, uint32_t layout, uint32_t count)
{
    Bytes bytes;
    Put(bytes, version, 4);
    Put(bytes, layout, 4);
    Put(bytes, layout, 4);
    for (uint32_t i = 0; i < count; ++i) Put(bytes, 100 + i, 2);
    Put(bytes, 12, 2); // id
    Put(bytes, 0, 4);  // data id
    Put(bytes, 3, 4);  // the relationship table: version 3, nobody
    Put(bytes, 0, 4);
    if (version >= 0x70) Put(bytes, 0, 1);
    return bytes;
}

void ShorterLayouts(Test &t)
{
    World w;
    struct Case {
        uint32_t layout, count;
    };
    for (const Case &c : {Case{0x24, 0xba}, Case{0x30, 0xd8}, Case{0x35, 0xe6}}) {
        const Counted<cTSNeighbor> sim = Hold(cTSNeighbor::Create());
        sim->SetAttribute(0xe6, 0x1234);
        const std::string name = "layout " + std::to_string(c.layout) + ": ";
        if (!t.True(name + "Read", Load(*sim, OldRecord(0x70, c.layout, c.count)))) continue;
        t.Equal(name + "the last it has", sim->GetAttribute(c.count - 1), 100 + c.count - 1);
        t.Equal(name + "the first it lacks", sim->GetAttribute(c.count), 0);
        t.Equal(name + "the id", sim->GetId(), 12);
    }
}

void ExtraWordsSinceTheNewestVersion(Test &t)
{
    World w;
    const Counted<cTSNeighbor> sim = Hold(cTSNeighbor::Create());
    sim->SetExtraWord(1, 5);
    if (!t.True("an older record", Load(*sim, OldRecord(0x70, 0x36, 0xe7)))) return;
    t.Equal("leaves them", sim->GetExtraWord(1), 5u);
    Bytes newer = OldRecord(0x71, 0x36, 0xe7);
    Put(newer, 8, 4);
    Put(newer, 9, 4);
    if (!t.True("the newest", Load(*sim, newer))) return;
    t.Equal("reads the first", sim->GetExtraWord(1), 8u);
    t.Equal("and the second", sim->GetExtraWord(2), 9u);
}

void CutRecord(Test &t)
{
    World w;
    const Counted<cTSNeighbor> sim = Hold(cTSNeighbor::Create());
    Bytes bytes = Saved(*sim);
    t.Equal("a whole record", Load(*sim, bytes), true);
    bytes.resize(bytes.size() - 6);
    t.Equal("a cut record", Load(*sim, bytes), false);
}

void PeopleKnownSaved(Test &t)
{
    World w;
    PersonData data;
    const Counted<cTSNeighbor> sim = NewNeighbor(3, data);
    auto *const table = static_cast<cITSRelationshipTable *>(sim->GetRelationshipTable());
    for (const uint32_t other : {4u, 17u, 30000u}) table->SetValueCount(3, other, 9);
    const Counted<cTSNeighbor> back = Hold(cTSNeighbor::Create());
    if (!t.True("Read", Load(*back, Saved(*sim)))) return;
    auto *const read = static_cast<cITSRelationshipTable *>(back->GetRelationshipTable());
    std::set<uint32_t> people;
    for (uint32_t p = read->GetFirstPerson(); p != UINT32_MAX; p = read->GetNextPerson(p)) people.insert(p);
    t.True("who is known", people == std::set<uint32_t>{4, 17, 30000});
}

void TurnOnsSaved(Test &t)
{
    World w;
    const Counted<cTSAttractionManager> attraction = Hold(cTSAttractionManager::Create());
    attraction->Init();
    PersonData data;
    const Counted<cTSNeighbor> sim = NewNeighbor(3, data);
    uint16_t on[3] = {}, off[3] = {};
    for (const uint32_t index : {1u, 15u, 30u})
        attraction->SetFlag(attraction->GetAttraction(index), true, &on[0], &on[1], &on[2]);
    attraction->SetFlag(attraction->GetAttraction(2), false, &off[0], &off[1], &off[2]);
    const uint32_t onWords[] = {0xb6, 0xb7, 0xc9}, offWords[] = {0xb8, 0xb9, 0xca};
    for (int i = 0; i < 3; ++i) {
        sim->SetAttribute(onWords[i], on[i]);
        sim->SetAttribute(offWords[i], off[i]);
    }
    const Counted<cTSNeighbor> back = Hold(cTSNeighbor::Create());
    if (!t.True("Read", Load(*back, Saved(*sim)))) return;
    w.neighbors.mPeople[3] = back.get();
    cTSAttractionPtrVector turnOns, turnOffs;
    attraction->GetTurnOns(3, &turnOns);
    attraction->GetTurnOffs(3, &turnOffs);
    std::string got;
    for (const cTSAttraction *each : turnOns) got += std::to_string(each->mIndex) + ";";
    got += "/";
    for (const cTSAttraction *each : turnOffs) got += std::to_string(each->mIndex) + ";";
    t.Equal("turn-ons / turn-offs", got, "1;15;30;/2;");
}

// A persist record that reads from and writes to a stream of the test.
class Record final : public Refusing<ifaces::cIGZPersistDBRecordStub, Record> {
public:
    Record() { stream.AddRef(); } // ours: the entry's reference must not be the last
    uint8_t QueryInterface(uint32_t iid, void *out) override
    {
        if (iid == cTSRelationshipEntry::kStreamReaderId) {
            stream.GetIStream()->AddRef();
            *static_cast<void **>(out) = stream.GetIStream();
        } else if (iid == cTSRelationshipEntry::kStreamWriterId) {
            stream.GetOStream()->AddRef();
            *static_cast<void **>(out) = stream.GetOStream();
        } else {
            return 0;
        }
        return 1;
    }
    cRZSerializableStream stream{1};
};

Counted<cTSRelationshipEntry> Entry() { return Hold(new cTSRelationshipEntry(cGZPersistResourceKey{1, 2, 0x50006, 0})); }

void RelationshipRecord(Test &t)
{
    World w;
    const Counted<cTSRelationshipEntry> entry = Entry();
    entry->SetValueCount(9);
    entry->SetValue(0, static_cast<uint32_t>(-40));
    entry->SetValue(1, 0x8000);
    entry->SetValue(8, 75);
    Record record;
    t.Equal("written", entry->WriteToRecord(&record), true);
    t.Equal("size: version, count, values", record.stream.GetDataSize(), 4u * 11);
    const Counted<cTSRelationshipEntry> back = Entry();
    if (!t.True("read", back->ReadFromRecord(&record))) return;
    t.Equal("how many", back->GetValueCount(), 9u);
    t.Equal("the first value", static_cast<int32_t>(back->GetValue(0)), -40);
    t.Equal("the flags", back->GetValue(1), 0x8000u);
    t.Equal("the last", back->GetValue(8), 75u);
}

void RelationshipRecordVersions(Test &t)
{
    World w;
    for (const uint32_t version : {1u, 3u}) {
        Record record;
        const Bytes bytes = Words({version, 1, 5});
        record.stream.GetOStream()->SetVoid(bytes.data(), static_cast<uint32_t>(bytes.size()));
        const Counted<cTSRelationshipEntry> entry = Entry();
        entry->SetValueCount(2);
        const std::string name = "version " + std::to_string(version) + ": ";
        t.Equal(name + "refused", entry->ReadFromRecord(&record), false);
        t.Equal(name + "the old values are gone", entry->GetValueCount(), 0u);
    }
}

} // namespace

Area RecordTests()
{
    return {"records",
            {{"a Sim's career and aspiration words", &CareerWordsSaved},
             {"records of shorter layouts", &ShorterLayouts},
             {"extra words since the newest version", &ExtraWordsSinceTheNewestVersion},
             {"a cut record", &CutRecord},
             {"the people a Sim knows", &PeopleKnownSaved},
             {"turn-ons and turn-offs", &TurnOnsSaved},
             {"a relationship's record", &RelationshipRecord},
             {"relationship records of other versions", &RelationshipRecordVersions}}};
}

} // namespace golden
