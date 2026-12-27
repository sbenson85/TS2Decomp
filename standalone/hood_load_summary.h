// What hood_load asks of a loaded neighbourhood, and the summary of the answers: what hood_load prints and what the
// acceptance difftest (tests/hood_load_acceptance.cpp) asks of the original's neighbourhood classes and of ours.
//
// One line, `N<n>:<h> I<n>:<h> T<n>:<h> L<n>:<h> F<n>:<h> P<n>:<h> R<n>:<h> W<n>:<h> O<n>:<h> D<n>:<h> all:<h>`: per
// section the number of questions and a 64-bit FNV-1a hash (16 hex digits) of their answers, then the hash of the section
// hashes.
//  - N the neighbourhood, its manager and its group: size, code words, sync table, lot order.
//  - I its information: names, number, kind, category, slot values.
//  - T terrain: every height, the paint and normals, water, and heights between the vertices.
//  - L lots: each one's place, size, kind, rent, heights, worth, and what is found by place and by name.
//  - F families: names, funds, lots, members, flags, history.
//  - P people: every saved attribute, and the manager's searches and questions.
//  - R relationships: each person's table, the levels between people, and the family ties.
//  - W weather (from Seasons on).
//  - O occupants: each flora, road and prop with its place and bounds, and searches by rectangle.
//  - D roads: each road's corners, triangles and connections, and the tile groups a walker can follow.
//
// An answer is a list of 32-bit words: integers as they are, floats as their bit patterns (no rounding, no tolerance).
// No pointer is in an answer: an object is named by its number, or by its place in the list it came from. A text is its
// length and a hash, so no name of the game's is ever printed.
//
// Not asked, since the answer needs what a neighbourhood's package does not bring: a person's score and display name (the
// person's data, from the character packages), the extra data tables of interests and learned behaviour, and the saved
// worth of a lot (its own simulator record). Nor what depends on the inventories, which are read past and not kept: a
// family's discounts and markups (so its worth with its home), its extra members, and whether an apartment has room. Nor
// the next free lot number: it is a step of making a lot, which looks for the new file through the running game's state.
// Nor the id a new person would get (only making one shows it), nor a bridge's second saved vector, which nothing reads.
// Nor two things the original leaves uninitialised, whatever its heap held before:
//  - the normals of the terrain's last row of vertices (an ORIGINAL-BUG of RecomputeNormals), and so the paint within
//    reach of that row: the slope there decides whether a vertex spreads paint to its neighbours (KnownPaintRows);
//  - a road's orientation, which only the importer of roads sets and no package keeps (ours starts at zero).
// The questions change no record.
#pragma once

#include "hood_load_world.h"

#include "ts/cTSFamilyRelationshipArray.h"
#include "ts/cTSNHoodRoadOccupant.h"
#include "ts/cTSRelationshipTable.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace hoodload {

// ---- answers ----

enum Section { kHood, kInfo, kTerrain, kLots, kFamilies, kPeople, kRelationships, kWeather, kOccupants, kRoads, kSections };
inline constexpr char kSectionNames[kSections + 1] = "NITLFPRWOD";

struct Hash {
    uint64_t value = 0xcbf29ce484222325ull;

    void AddByte(uint8_t byte) { value = (value ^ byte) * 0x100000001b3ull; }
    void Add(uint32_t word)
    {
        for (int shift = 0; shift < 32; shift += 8) AddByte(uint8_t(word >> shift));
    }
    void Add(uint64_t word)
    {
        Add(uint32_t(word));
        Add(uint32_t(word >> 32));
    }
};

struct Answer {
    Section section;
    std::string question;
    std::vector<uint32_t> words;

    void Add(uint32_t word) { words.push_back(word); }
    void Add(int32_t word) { words.push_back(uint32_t(word)); }
    void Add(bool word) { words.push_back(word); }
    void Add(float value) { words.push_back(std::bit_cast<uint32_t>(value)); }
    void AddText(const char *text, uint32_t length)
    {
        Hash hash;
        for (uint32_t i = 0; i < length; ++i) hash.AddByte(uint8_t(text[i]));
        Add(length);
        Add(uint32_t(hash.value));
        Add(uint32_t(hash.value >> 32));
    }
    void AddText(cIGZString *text) { AddText(text->ToChar(), text->Strlen()); }
    template <class... Words> void AddAll(Words... list) { (Add(list), ...); }
    template <class Range> void AddRange(const Range &range)
    {
        Add(uint32_t(std::size(range)));
        for (const auto &word : range) Add(word);
    }

    std::string Line() const
    {
        std::string out = std::string(1, kSectionNames[section]) + " " + question + ":";
        char part[12];
        for (const uint32_t word : words) {
            std::snprintf(part, sizeof(part), " %x", word);
            out += part;
        }
        return out;
    }
};

inline std::string SummaryLine(const std::vector<Answer> &answers)
{
    uint32_t counts[kSections] = {};
    Hash sections[kSections], all;
    for (const Answer &answer : answers) {
        ++counts[answer.section];
        Hash &hash = sections[answer.section];
        hash.Add(uint32_t(answer.words.size()));
        for (const uint32_t word : answer.words) hash.Add(word);
    }
    std::string out;
    char part[48];
    for (int i = 0; i < kSections; ++i) {
        std::snprintf(part, sizeof(part), "%c%u:%016llx ", kSectionNames[i], unsigned(counts[i]),
                      static_cast<unsigned long long>(sections[i].value));
        out += part;
        all.Add(sections[i].value);
    }
    std::snprintf(part, sizeof(part), "all:%016llx", static_cast<unsigned long long>(all.value));
    return out + part;
}

// ---- the questions ----

// A list of counted objects, released with it.
struct ObjectList : ServiceRefVector {
    ObjectList() : ServiceRefVector{} {}
    ~ObjectList() { ReleaseAndFree(); }
    ObjectList(const ObjectList &) = delete;
    ObjectList &operator=(const ObjectList &) = delete;
    uint32_t Size() const { return uint32_t(mLast - mFirst); }
    template <class Face> Face *At(uint32_t index) const { return static_cast<Face *>(mFirst[index]); }
};

class HoodSuite {
public:
    explicit HoodSuite(HoodWorld &hood) : mHood(hood) {}

    std::vector<Answer> Run()
    {
        CollectLots();
        CollectPeople();
        CollectOccupants();
        AskHood();
        AskInfo();
        AskTerrain();
        AskLots();
        AskFamilies();
        AskPeople();
        AskRelationships();
        AskWeather();
        AskOccupants();
        AskRoads();
        return std::move(mAnswers);
    }

private:
    static constexpr float kTile = 10.0f;   // a neighbourhood tile in world units
    static constexpr int32_t kSquare = 16;  // the side of the searched squares, in tiles
    static constexpr int32_t kAttributes = 0xe7;
    static constexpr uint32_t kNobody = 0xffffffff; // ends a relationship table's people

    // The reference holds until the next question.
    Answer &Ask(Section section, const char *question, int32_t a = -1, int32_t b = -1)
    {
        std::string name = question;
        if (a != -1) name += " " + std::to_string(a);
        if (b != -1) name += " " + std::to_string(b);
        return mAnswers.emplace_back(Answer{section, std::move(name), {}});
    }

    // ---- the objects the answers name ----

    void CollectLots()
    {
        cITSNeighborhood *const hood = mHood.Neighborhood();
        for (void *lot = hood->RewindLots(); lot; lot = hood->NextLot()) mLots.push_back(static_cast<cITSLotInfo *>(lot));
    }

    void CollectPeople()
    {
        cITSNeighborManager *const people = mHood.Neighbors();
        for (int16_t id = people->NextNeighborId(0, 1); id != 0; id = people->NextNeighborId(id, 1))
            mPeople.push_back(static_cast<cITSNeighbor *>(people->GetNeighbor(id, 1)));
    }

    void CollectOccupants()
    {
        cITSNHoodOccupantManager *const occupants = mHood.Occupants();
        occupants->GetFloraOccupants(&mFlora);
        occupants->GetRoadOccupants(&mRoads);
        occupants->GetModelRoadOccupants(&mModelRoads);
        occupants->GetPropOccupants(&mProps);
        for (uint32_t i = 0; i < mFlora.Size(); ++i) mOccupants.push_back(mFlora.At<cITSNHoodFloraOccupant>(i)->AsOccupant());
        for (uint32_t i = 0; i < mRoads.Size(); ++i) mOccupants.push_back(mRoads.At<cITSNHoodRoadOccupant>(i)->AsOccupant());
        for (uint32_t i = 0; i < mProps.Size(); ++i) mOccupants.push_back(mProps.At<cITSNHoodPropOccupant>(i)->AsOccupant());
    }

    static int32_t NumberOf(void *lot) { return lot ? static_cast<cITSLotInfo *>(lot)->GetLotNumber() : -1; }
    static int32_t FamilyIdOf(void *family) { return family ? int32_t(static_cast<cITSFamily *>(family)->GetFamilyId()) : -1; }
    static int32_t PersonIdOf(void *person) { return person ? static_cast<cITSNeighbor *>(person)->GetId() : -1; }

    template <class List, class Item> static int32_t IndexIn(const List &list, const Item *item)
    {
        const auto found = std::find(list.begin(), list.end(), item);
        return found == list.end() ? -1 : int32_t(found - list.begin());
    }

    // ---- N ----

    void AskHood()
    {
        cITSNeighborhood *const hood = mHood.Neighborhood();
        Ask(kHood, "size").AddAll(hood->GetWidth(), hood->GetHeight(), hood->GetTerrainCellSize());
        Ask(kHood, "flags").AddAll(hood->GetFlag0(), hood->GetFlagByte());
        Ask(kHood, "settings").AddAll(hood->GetGlobalWord(), hood->GetGlobalFloatA(), hood->GetGlobalFloatB());
        const char *const text = hood->GetNameText();
        Ask(kHood, "name").AddText(text, uint32_t(std::strlen(text)));
        Answer &words = Ask(kHood, "code words");
        for (int32_t i = 0; i < 16; ++i) words.Add(hood->GetCodeWord(i));
        Answer &sync = Ask(kHood, "sync table");
        sync.Add(hood->GetSyncTableCount());
        for (int32_t i = 0; i <= int32_t(hood->GetSyncTableCount()); ++i) {
            uint16_t field = 0, extra = 0;
            sync.Add(hood->GetSyncTableEntry(i, &field, &extra));
            sync.AddAll(field, extra);
        }
        Answer &lots = Ask(kHood, "lots");
        for (cITSLotInfo *const lot : mLots) lots.Add(lot->GetLotNumber());
        AskManager();
        AskGroup();
    }

    void AskManager()
    {
        cITSNeighborhoodManager *const manager = mHood.Neighborhoods();
        const char *const prefix = mHood.Prefix().c_str();
        const uint32_t number = uint32_t(mHood.Info()->GetNumber());
        Answer &answer = Ask(kHood, "manager");
        answer.Add(manager->First() == mHood.Info());
        answer.Add(manager->Next() == nullptr);
        answer.AddAll(manager->GetById(number) == mHood.Info(),
                      manager->GetById(number + 1) == nullptr, manager->GetByName(prefix) == mHood.Info());
    }

    void AskGroup()
    {
        cITSNeighborhoodGroupData *const group = mHood.GroupData();
        const uint32_t number = uint32_t(mHood.Info()->GetNumber());
        Answer &order = Ask(kHood, "group order");
        for (uint32_t lot = group->BeginIteration(); lot; lot = group->Next()) order.Add(NumberOf(reinterpret_cast<void *>(lot)));
        Answer &keys = Ask(kHood, "group keys");
        for (uint32_t lot = group->NextKey(0); lot; lot = group->NextKey(int32_t(lot)))
            keys.AddAll(lot, NumberOf(reinterpret_cast<void *>(group->QueryByKey(int32_t(lot)))),
                        group->GetByKey(int32_t(lot)) == mHood.Neighborhood());
        Ask(kHood, "group").AddAll(group->GetFirst() == mHood.Neighborhood(), group->GetById(number) == mHood.Neighborhood());
    }

    // ---- I ----

    void AskInfo()
    {
        cITSNeighborhoodInfo *const info = mHood.Info();
        Ask(kInfo, "name").AddText(info->GetName()->AsInterface());
        Ask(kInfo, "description").AddText(info->GetDescription()->AsInterface());
        Ask(kInfo, "file prefix").AddText(info->GetFilePrefix()->AsInterface());
        Ask(kInfo, "fourth text").AddText(info->GetTextD()->AsInterface());
        Ask(kInfo, "numbers").AddAll(info->GetNumber(), info->GetKind(), info->GetFieldAC(), info->GetCategory());
        Answer &flags = Ask(kInfo, "flags");
        for (uint32_t bit = 0; bit < 32; ++bit) flags.Add(info->HasFlags(1u << bit));
        Answer &slots = Ask(kInfo, "slot values");
        for (uint32_t i = 0; i < 4; ++i) slots.Add(info->GetSlotValue(i));
        Ask(kInfo, "matches")
            .AddAll(info->IsNumber(info->GetNumber()), info->IsNumber(info->GetNumber() + 1),
                    info->MatchesName(mHood.Prefix().c_str()), info->MatchesName(""));
        Ask(kInfo, "kinds").AddAll(info->IsKind567(), info->IsCategory13WithFlag4(), info->IsCategory16WithFlag4());
    }

    // ---- T ----

    void AskTerrain()
    {
        cITSNHoodTerrain *const terrain = mHood.Terrain();
        const uint32_t width = mHood.Neighborhood()->GetWidth(), height = mHood.Neighborhood()->GetHeight();
        Answer &heights = Ask(kTerrain, "heights");
        for (uint32_t y = 0; y <= height; ++y)
            for (uint32_t x = 0; x <= width; ++x) heights.Add(terrain->GetHeightAt(int32_t(x), int32_t(y)));
        // No package keeps the paint or the normals: the game computes both when it shows the hood.
        terrain->RebuildDerivedMaps();
        Answer &normals = Ask(kTerrain, "normals");
        for (uint32_t y = 0; y < height; y += 3) {
            for (uint32_t x = 0; x <= width; x += 3) {
                cTSNHoodTerrainVec3 normal{};
                terrain->GetVertexNormal(x, y, &normal);
                normals.AddAll(normal.x, normal.y, normal.z);
            }
        }
        Answer &water = Ask(kTerrain, "water");
        water.Add(terrain->GetWaterLevel());
        for (uint32_t y = 0; y <= height; ++y)
            for (uint32_t x = 0; x <= width; ++x)
                water.AddAll(terrain->GetWaterDepthAt(x, y), terrain->IsVertexUnderWater(x, y), terrain->IsCellUnderWater(x, y),
                             terrain->IsCellAboveWater(x, y));

        Answer &between = Ask(kTerrain, "interpolated heights"); // from just outside to just outside
        for (float z = -7.25f; z < float(height + 1) * kTile; z += 27.625f) {
            for (float x = -7.25f; x < float(width + 1) * kTile; x += 27.625f) {
                int32_t vertexX = 0, vertexY = 0;
                terrain->WorldToVertex(x, z, &vertexX, &vertexY);
                between.AddAll(terrain->IsInWorld(x, z), terrain->GetInterpolatedHeight(x, z), vertexX, vertexY);
            }
        }
        Answer &ranges = Ask(kTerrain, "height ranges");
        for (uint32_t y = 0; y < height; y += kSquare) {
            for (uint32_t x = 0; x < width; x += kSquare) {
                const uint32_t rect[4] = {x, y, x + kSquare, y + kSquare};
                float low = 0, high = 0;
                terrain->GetHeightRange(rect, &low, &high);
                ranges.AddAll(low, high);
            }
        }
        AskPaint(width, height);
    }

    void AskPaint(uint32_t width, uint32_t height)
    {
        cITSNHoodTerrain *const terrain = mHood.Terrain();
        TerrainTypeIdVector types;
        terrain->GetTerrainTypeIds(&types);
        Answer &kinds = Ask(kTerrain, "terrain types");
        cRZString text;
        kinds.AddAll(terrain->GetMaxTypeId(), terrain->GetTerrainTypeName(text.AsInterface()));
        kinds.AddText(text.AsInterface());
        for (const uint8_t type : types) {
            cRZString name, other;
            kinds.AddAll(type, terrain->GetTypeName(type, name.AsInterface()), terrain->GetTypeAltName(type, other.AsInterface()),
                         terrain->GetTypeFlag(type));
            kinds.AddText(name.AsInterface());
            kinds.AddText(other.AsInterface());
        }
        AskWeights(width, height);
        Answer &flags = Ask(kTerrain, "vertex flags");
        for (uint32_t y = 0; y <= height; ++y) {
            for (uint32_t x = 0; x <= width; ++x) {
                for (uint32_t bit = 0; bit < 2; ++bit) {
                    const uint32_t vertex[3] = {x, y, bit};
                    if (terrain->GetVertexFlag(vertex)) flags.AddAll(x, y, bit);
                }
            }
        }
        const uint32_t rows = KnownPaintRows(height);
        for (uint32_t y = 0; y < rows; y += kSquare) {
            for (uint32_t x = 0; x < width; x += kSquare) {
                const uint32_t rect[4] = {x, y, x + kSquare, (std::min)(y + kSquare, rows - 1)};
                TerrainTypeIdVector all, most;
                terrain->GetRectTerrainTypes(rect, &all);
                terrain->GetRectTypeWeights(rect, &most, 3);
                Answer &answer = Ask(kTerrain, "paint in square", int32_t(x), int32_t(y));
                answer.AddRange(all);
                answer.AddRange(most);
            }
        }
    }

    // The rows of vertices whose paint no vertex of the last row (`height`) can have changed: a vertex paints the ones up to
    // its paint's radius away (cTSNHoodTerrain::ComputePaintWeights).
    static uint32_t KnownPaintRows(uint32_t height)
    {
        int32_t reach = 0;
        for (const auto &[id, info] : NHoodPaintInfos()) reach = (std::max)(reach, info.mRadiusCells);
        return height > uint32_t(reach) ? height - uint32_t(reach) : 0;
    }

    void AskWeights(uint32_t width, uint32_t height)
    {
        cITSNHoodTerrain *const terrain = mHood.Terrain();
        Answer &paint = Ask(kTerrain, "paint");
        const uint32_t rows = KnownPaintRows(height);
        paint.AddAll(rows);
        for (uint32_t y = 0; y < rows; ++y) {
            for (uint32_t x = 0; x <= width; ++x) {
                TerrainTypeIdVector here;
                terrain->GetVertexTerrainTypes(x, y, &here);
                for (const uint8_t type : here) paint.AddAll(x, y, type, terrain->GetVertexTypeWeight(type, x, y));
            }
        }
    }

    // ---- L ----

    void AskLots()
    {
        cITSNeighborhood *const hood = mHood.Neighborhood();
        std::vector<void *> records;
        for (cITSLotInfo *const lot : mLots) records.push_back(lot->GetBaseLotInfo());
        for (cITSLotInfo *const lot : mLots) {
            const int32_t number = lot->GetLotNumber();
            AskLot(lot, number);
            AskLotRecord(static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo()), number);

            int32_t value = 0;
            uint8_t flagA = 0, flagB = 0;
            Answer &worth = Ask(kLots, "worth", number);
            worth.Add(hood->GetLotValue(number, &value, &flagA, &flagB, 0));
            worth.AddAll(value, flagA, flagB);

            int32_t rect[4] = {};
            lot->GetBounds(rect);
            Answer &found = Ask(kLots, "found", number);
            found.AddAll(NumberOf(hood->GetLot(number)), NumberOf(hood->FindLotByName(lot->GetName()->AsInterface())),
                         NumberOf(hood->FindLotAt(rect[0], rect[1])), NumberOf(hood->FindLotAt(rect[0] - 1, rect[1])),
                         NumberOf(hood->FindLotOverlapping(rect)));
            rect[0] -= 40;
            rect[2] += 40;
            LotRecordVector touching;
            hood->CollectLotsOverlapping(rect, &touching);
            found.Add(uint32_t(touching.size()));
            for (void *const record : touching) found.Add(IndexIn(records, record));
        }
        Ask(kLots, "missing")
            .AddAll(NumberOf(hood->GetLot(0)), NumberOf(hood->GetLot(0x7fffffff)), NumberOf(hood->FindLotAt(-1, -1)));
    }

    void AskLot(cITSLotInfo *lot, int32_t number)
    {
        Answer &texts = Ask(kLots, "texts", number);
        texts.AddText(lot->GetName()->AsInterface());
        texts.AddText(lot->GetDescription()->AsInterface());

        Answer &place = Ask(kLots, "place", number);
        int32_t x = 0, y = 0;
        lot->GetOrigin(&x, &y);
        place.AddAll(x, y);
        lot->GetSize(&x, &y);
        place.AddAll(x, y);
        int32_t rect[4] = {};
        lot->GetBounds(rect);
        place.AddRange(rect);
        lot->GetInnerBounds(rect);
        place.AddRange(rect);
        lot->GetEdgeStrip(rect);
        place.AddRange(rect);
        place.AddAll(lot->GetElevation(), lot->GetRotation(), lot->GetRelativeRotation());

        Answer &kind = Ask(kLots, "kind", number);
        kind.AddAll(lot->GetLotType(), lot->GetUnidentified4C(), lot->GetLotId(), lot->HasLotResources(), lot->GetCappedBaseByte(),
                    lot->GetBaseRentHigh(), lot->GetBaseRentLow());
        const int32_t connections = lot->GetConnectionCount();
        kind.Add(connections);
        for (int32_t i = 0; i < connections; ++i)
            kind.AddAll(lot->GetConnectionUnidentified0(i), lot->GetConnectionUnidentified1(i), lot->GetConnectionUnidentified2(i),
                        lot->GetConnectionUnidentified3(i));
        for (cITSNeighbor *const person : mPeople) {
            const uint32_t mapped = lot->GetMappedValue(int16_t(person->GetId()));
            if (mapped != 100) kind.AddAll(person->GetId(), mapped); // 100: no entry
        }
    }

    void AskLotRecord(cITSBaseLotInfo *record, int32_t number)
    {
        Answer &answer = Ask(kLots, "record", number);
        int32_t x = 0, y = 0;
        record->GetSize(&x, &y);
        answer.AddAll(x, y);
        record->GetInnerSize(&x, &y);
        answer.AddAll(x, y, record->GetLotType(), record->GetRotation(), record->GetRoadHeight());
        for (uint32_t side = 0; side < 8; ++side) answer.Add(record->HasRoadOnSide(side));
        answer.AddText(record->GetName());
        answer.AddText(record->GetDescription());
        answer.AddAll(record->GetFlags(), record->GetExtraFlags(), record->GetApartmentCount(), record->GetRentHigh(),
                      record->GetRentLow(), record->GetLotClass());
        LotHeightVector heights;
        answer.Add(record->GetHeights(&heights));
        answer.AddRange(heights);
    }

    // ---- F ----

    using FamilyIds = std::vector<uint16_t, GZServiceAllocator<uint16_t>>;

    void AskFamilies()
    {
        cITSFamilyManager *const families = mHood.Families();
        FamilyIds ids, homeless;
        families->GetFamilyIds(&ids);
        families->GetHomelessFamilyIds(&homeless);
        Answer &list = Ask(kFamilies, "families");
        list.Add(families->GetFamilyCount());
        list.AddRange(ids);
        list.AddRange(homeless);
        list.AddAll(FamilyIdOf(families->GetFamily(-2)), FamilyIdOf(families->GetFamily(0x7fff))); // -2: the lowest playable id
        for (const uint16_t id : ids) AskFamily(static_cast<cITSFamily *>(families->GetFamily(id)), id);
        Answer &lots = Ask(kFamilies, "families of lots");
        for (cITSLotInfo *const lot : mLots)
            lots.AddAll(FamilyIdOf(families->FindFamilyByLot(lot->GetLotNumber())),
                        FamilyIdOf(families->FindFamilyByBusinessLot(lot->GetLotNumber())));
        for (const cGZPersistResourceKey &key : mHood.Keys(cTSFamilyHistory::kClassId)) AskHistory(key);
    }

    void AskFamily(cITSFamily *family, int32_t id)
    {
        Answer &texts = Ask(kFamilies, "texts", id);
        texts.AddText(family->GetName()->AsInterface());
        texts.AddText(family->GetDescription()->AsInterface());
        Ask(kFamilies, "family", id)
            .AddAll(family->GetFamilyId(), family->GetHomeLot(), family->GetBusinessLot(), family->GetVacationLot(),
                    family->GetUniqueId(0), family->GetField68(), family->GetFunds(), family->GetField70(), family->GetField0C(),
                    family->GetFlag79(), family->GetFlagBit0(), family->GetFlagBit1(), family->GetFlagBit2(), family->GetFlagBit3());

        Answer &members = Ask(kFamilies, "members", id);
        for (const uint32_t flags : {1u, 2u, 3u}) members.Add(family->CountMembers(flags));
        for (int32_t i = -1; i <= int32_t(family->CountMembers(3)); ++i) {
            const uint32_t member = family->GetMemberId(i);
            members.AddAll(member, family->HasMemberId(member));
        }
        FamilyServiceIdSet related;
        family->CopyIdSet(&related);
        Ask(kFamilies, "related ids", id).AddRange(related);
        Answer &lots = Ask(kFamilies, "family lots", id);
        for (cITSLotInfo *const lot : mLots) lots.Add(family->IsFamilyLot(uint32_t(lot->GetLotNumber())));
    }

    void AskHistory(const cGZPersistResourceKey &key)
    {
        Answer &answer = Ask(kFamilies, "history", int32_t(key.instance));
        auto *const history = mHood.Resource<cITSFamilyHistory>(key, kFamilyHistoryIid);
        answer.Add(history != nullptr);
        if (!history) return;
        FamilyHistoryEntryServiceVector entries;
        history->GetEntries(&entries);
        answer.Add(uint32_t(entries.size()));
        for (const FamilyHistoryEntry &entry : entries) {
            answer.AddRange(entry.words);
            answer.AddAll(entry.objectsValue, entry.architectureValue, entry.houseSquareFeet, entry.houseSize);
            answer.AddRange(entry.budgetValues);
            answer.AddAll(entry.archSpend, entry.funds, entry.maxAspirationScore, entry.minAspirationScore,
                          entry.agingTurnedOn, entry.freeWillTurnedOn, entry.onCommunityLot, entry.friendCount);
            answer.Add(uint32_t(entry.texts.size()));
            for (const FamilyHistoryText &text : entry.texts) answer.AddText(text.value.Data(), uint32_t(std::strlen(text.value.Data())));
        }
        history->Release();
    }

    // ---- P ----

    void AskPeople()
    {
        cITSNeighborManager *const manager = mHood.Neighbors();
        Answer &people = Ask(kPeople, "people");
        people.AddAll(manager->HighestNeighborId(), manager->CountFlaggedNeighbors(), manager->IsDirty());
        for (cITSNeighbor *const person : mPeople) people.Add(person->GetId());
        Answer &current = Ask(kPeople, "people not retired");
        for (int16_t id = manager->NextNeighborId(0, 0); id != 0; id = manager->NextNeighborId(id, 0)) current.Add(id);
        for (const uint32_t mask : {0u, 1u, 2u, 4u, 8u, 0x10u, 0x20u, 0xffu}) {
            for (const bool everyone : {false, true}) {
                NeighborIdVector ids;
                manager->GetNeighborIds(&ids, mask, everyone);
                Ask(kPeople, "people of kinds", int32_t(mask), everyone).AddRange(ids);
            }
        }
        for (cITSNeighbor *const person : mPeople) AskPerson(person);
        Ask(kPeople, "missing")
            .AddAll(PersonIdOf(manager->GetNeighbor(0, 1)), PersonIdOf(manager->GetNeighbor(manager->HighestNeighborId() + 1, 1)),
                    PersonIdOf(manager->FindNeighborByKey(0)), PersonIdOf(manager->FindNeighborByKey(1)));
    }

    void AskPerson(cITSNeighbor *person)
    {
        cITSNeighborManager *const manager = mHood.Neighbors();
        const int32_t id = person->GetId();
        Ask(kPeople, "person", id)
            .AddAll(person->GetId2(), person->GetPersonDataId(), person->GetLayoutVersion(), person->GetFlag20(), person->IsModified(),
                    person->GetExtraWord(0), person->GetExtraWord(1), person->GetExtraWord(2), person->GetPersonData() != nullptr,
                    PersonIdOf(manager->FindNeighborByKey(person->GetPersonDataId())), PersonIdOf(manager->GetNeighbor(id, 0)));
        Answer &attributes = Ask(kPeople, "attributes", id);
        const uint16_t *const values = person->GetAttributes(1); // 1: the record stays unmodified
        for (int32_t i = 0; i < kAttributes; ++i) attributes.Add(values[i]);
        attributes.AddAll(person->GetAttribute(0), person->GetAttribute(kAttributes - 1), person->GetAttribute(kAttributes));
        Ask(kPeople, "ages", id)
            .AddAll(person->GetSpeciesMask(), person->GetGenderMask(), person->GetAgeMask(), person->GetLifeStage(), person->IsHuman(),
                    person->IsPet(), person->IsGender0(), person->IsGender1(), person->IsBaby(), person->IsToddler(), person->IsChild(),
                    person->IsTeen(), person->IsAdultWithFlag(), person->IsAdult(), person->IsElder(), person->HasKindInfo11(),
                    person->IsPersonDataFlagged());
        Answer &questions = Ask(kPeople, "questions", id);
        for (const int16_t query : {0, 2, 5, 6, 7, 8, 10, 11}) {
            uint32_t out = 0;
            const uint32_t answer = manager->QueryNeighbor(int16_t(id), query, &out);
            // 2, 7, 8 and 10 answer 16 bits: the upper half is what the function they ask left in the register.
            const bool isShort = query == 2 || query == 7 || query == 8 || query == 10;
            questions.AddAll(isShort ? answer & 0xffff : answer, out);
        }
        questions.Add(person->GetRelatedCount());
    }

    // ---- R ----

    void AskRelationships()
    {
        for (cITSNeighbor *const person : mPeople) {
            Answer &answer = Ask(kRelationships, "table", person->GetId());
            auto *const table = static_cast<cITSRelationshipTable *>(person->GetRelationshipTable());
            answer.Add(table != nullptr);
            if (!table) continue;
            answer.AddAll(table->GetPersonCount(), table->IsModified());
            for (uint32_t other = table->GetFirstPerson(); other != kNobody; other = table->GetNextPerson(other)) {
                const uint32_t count = table->GetValueCount(other);
                answer.AddAll(other, count);
                for (uint32_t i = 0; i < count; ++i) answer.Add(table->GetValue(other, i));
            }
        }
        for (cITSNeighbor *const person : mPeople) {
            Answer &answer = Ask(kRelationships, "levels", person->GetId());
            for (cITSNeighbor *const other : mPeople)
                answer.AddAll(person->GetRelationshipLevel(other, 0), person->GetRelationshipLevel(other, 1));
        }
        AskFamilyTies();
        // Last, as it gives a family a new set of related ids.
        cITSFamilyManager *const families = mHood.Families();
        FamilyIds ids;
        families->GetFamilyIds(&ids);
        for (const uint16_t id : ids) {
            for (const bool extended : {false, true}) {
                NeighborIdVector related;
                Answer &answer = Ask(kRelationships, "related to family", id, extended);
                answer.Add(mHood.Neighbors()->CollectRelatedIds(families->GetFamily(id), &related, extended));
                answer.AddRange(related);
            }
        }
    }

    void AskFamilyTies()
    {
        const std::vector<cGZPersistResourceKey> keys = mHood.Keys(cTSFamilyRelationshipArray::kClassId);
        Ask(kRelationships, "family tie records").Add(uint32_t(keys.size()));
        if (keys.empty()) return;
        auto *const array = mHood.Resource<cITSFamilyRelationshipArray>(keys.front(), cTSFamilyRelationshipArray::kInterfaceId);
        Answer &state = Ask(kRelationships, "family ties read");
        state.Add(array != nullptr);
        if (!array) return;
        state.Add(array->IsDirty());
        for (cITSNeighbor *const person : mPeople) {
            auto *const ties = As<cITSFamilyRelationship>(array->GetRelationship(person->GetId()));
            Answer &answer = Ask(kRelationships, "family ties", person->GetId());
            answer.Add(ties != nullptr);
            if (!ties) continue;
            uint16_t sim = 0;
            for (int32_t i = 0; ties->GetTie(i, &sim); ++i) {
                int32_t type = 0;
                answer.Add(sim);
                answer.Add(ties->GetTieType(sim, &type));
                answer.Add(type);
            }
            SimIdVector children, siblings;
            answer.Add(ties->GetChildren(&children));
            answer.AddRange(children);
            answer.Add(ties->GetSiblings(&siblings));
            answer.AddRange(siblings);
        }
        array->Release();
    }

    // ---- W ----

    void AskWeather()
    {
        cITSWeatherInfo *const weather = mHood.Weather();
        Answer &answer = Ask(kWeather, "weather");
        answer.Add(weather != nullptr);
        if (!weather) return;
        cRZString name;
        answer.Add(weather->GetName(*name.AsInterface()));
        answer.AddText(name.AsInterface());
        answer.AddAll(weather->IsDirty(), weather->GetSeason(), weather->GetSeasonQuadrant(), weather->GetSeasonDaysStandard(),
                      weather->GetSeasonDaysAdditional(), weather->GetPrecipitationType(), weather->GetPrecipitationIntensity(),
                      weather->GetAccumulationLevel(), weather->GetAccumulationType(), weather->GetTemperature(),
                      weather->GetSkyClarity(), weather->GetPondFrozenState(), weather->GetDaytime());
    }

    // ---- O ----

    void AskOccupants()
    {
        Ask(kOccupants, "counts").AddAll(mFlora.Size(), mRoads.Size(), mModelRoads.Size(), mProps.Size());
        for (uint32_t i = 0; i < mOccupants.size(); ++i) {
            cITSNHoodOccupant *const occupant = mOccupants[i];
            Answer &answer = Ask(kOccupants, "occupant", int32_t(i));
            float position[3] = {}, low[3] = {}, high[3] = {};
            int32_t tiles[4] = {};
            occupant->GetPosition(position);
            occupant->GetBounds(low, high);
            occupant->GetTileBounds(tiles);
            answer.AddAll(occupant->GetOccupantType(), occupant->GetLayer());
            answer.AddRange(position);
            answer.AddRange(low);
            answer.AddRange(high);
            answer.AddRange(tiles);
            answer.AddAll(occupant->IntersectsBounds(low, high), occupant->GetProductFlag());
            cITSProductNeighborhoodObject *const product = occupant->GetCatalogResource();
            answer.Add(product ? uint32_t(product->GetKey()) : 0u);
        }
        for (uint32_t i = 0; i < mFlora.Size(); ++i) AskModel("flora", i, mFlora.At<cITSNHoodFloraOccupant>(i));
        for (uint32_t i = 0; i < mProps.Size(); ++i) AskModel("prop", i, mProps.At<cITSNHoodPropOccupant>(i));

        const int32_t width = int32_t(mHood.Neighborhood()->GetWidth()), height = int32_t(mHood.Neighborhood()->GetHeight());
        for (int32_t y = 0; y < height; y += kSquare) {
            for (int32_t x = 0; x < width; x += kSquare) {
                const int32_t rect[4] = {x, y, x + kSquare - 1, y + kSquare - 1};
                Answer &answer = Ask(kOccupants, "in square", x, y);
                for (const uint8_t types : {uint8_t(1), uint8_t(2), uint8_t(8), uint8_t(0xff)}) { // flora, roads, props, all
                    ObjectList found;
                    answer.Add(mHood.Occupants()->FindOccupantsInRect(rect, types, &found));
                    answer.Add(found.Size());
                    for (uint32_t i = 0; i < found.Size(); ++i) answer.Add(IndexIn(mOccupants, found.At<cITSNHoodOccupant>(i)));
                }
            }
        }
    }

    template <class Occupant> void AskModel(const char *question, uint32_t index, Occupant *occupant)
    {
        cRZString model;
        Answer &answer = Ask(kOccupants, question, int32_t(index));
        answer.Add(occupant->GetModelName(model.AsInterface()));
        answer.AddText(model.AsInterface());
        answer.AddAll(occupant->GetRotation(), occupant->GetHeight());
    }

    // ---- D ----

    void AskRoads()
    {
        cITSNHoodOccupantManager *const manager = mHood.Occupants();
        for (uint32_t i = 0; i < mRoads.Size(); ++i) AskRoad(mRoads.At<cITSNHoodRoadOccupant>(i), int32_t(i));
        for (uint32_t i = 0; i < mModelRoads.Size(); ++i) {
            auto *const road = mModelRoads.At<cITSNHoodRoadOccupantWithModel>(i);
            Answer &answer = Ask(kRoads, "bridge", int32_t(i));
            float position[3] = {}, rotation[4] = {};
            cRZString model;
            road->GetModelPosition(position);
            road->GetModelRotation(rotation);
            road->GetModelName(model.AsInterface());
            answer.AddRange(position);
            answer.AddRange(rotation);
            answer.AddText(model.AsInterface());
        }
        for (const uint32_t most : {1u, 8u, 64u}) {
            Answer &answer = Ask(kRoads, "groups", int32_t(most));
            answer.Add(manager->BuildRoadGroups(most));
            cTSNHoodRoadTileVector tiles;
            for (uint32_t group = 0; manager->GetRoadGroup(group, &tiles); ++group) {
                answer.Add(uint32_t(tiles.size()));
                for (const cTSNHoodRoadTile &tile : tiles) answer.AddAll(tile.x, tile.y);
            }
        }
    }

    void AskRoad(cITSNHoodRoadOccupant *road, int32_t index)
    {
        Answer &answer = Ask(kRoads, "road", index);
        answer.AddAll(road->GetRoadType(), road->GetUnidentified80(), road->GetUnidentifiedFlag(), road->IsIntersection(),
                      road->GetGroupMark(), mHood.Occupants()->GetOccupantLayerMask(road));
        for (uint32_t side = 0; side < 4; ++side) answer.Add(road->HasRoadConnection(side));
        cTSNHoodRoadCorner corners[4] = {};
        road->GetQuad(corners);
        for (const cTSNHoodRoadCorner &corner : corners)
            answer.AddAll(corner.mPosition.x, corner.mPosition.y, corner.mPosition.z, corner.mUV.x, corner.mUV.y);
        const uint32_t triangles = road->GetTriangleCount();
        answer.Add(triangles);
        for (uint32_t i = 0; i <= triangles; ++i) { // one past the last: refused
            cTSNHoodRoadTriangle triangle{};
            answer.Add(road->GetTriangle(i, &triangle));
            answer.Add(triangle.mType);
            for (const auto &position : triangle.mPositions) answer.AddAll(position.x, position.y, position.z);
            for (const auto &uv : triangle.mUVs) answer.AddAll(uv.x, uv.y);
        }
        int32_t tiles[4] = {};
        road->AsOccupant()->GetTileBounds(tiles);
        for (const cTSNHoodRoadTileCoord &tile : {cTSNHoodRoadTileCoord{tiles[0], tiles[1]}, cTSNHoodRoadTileCoord{tiles[2], tiles[3]}}) {
            cTSNHoodRoadTileCoordVector connected;
            road->GetConnectedTileCorners(&tile, &connected);
            answer.Add(uint32_t(connected.size()));
            for (const cTSNHoodRoadTileCoord &corner : connected) answer.AddAll(corner.mX, corner.mY);
        }
    }

    HoodWorld &mHood;
    std::vector<cITSLotInfo *> mLots;
    std::vector<cITSNeighbor *> mPeople;
    ObjectList mFlora, mRoads, mModelRoads, mProps;
    std::vector<cITSNHoodOccupant *> mOccupants; // the flora, then the roads, then the props
    std::vector<Answer> mAnswers;
};

} // namespace hoodload
