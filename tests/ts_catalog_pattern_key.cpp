// Differential tests of what fills the catalogue from files and packages (src/ts/cTSCatalogPatternKey.cpp): the script
// reading 0xc13038 with a parser whose RunFile may throw, and 0xc130db with real pattern catalogue entries (ours, the
// same on both sides) behind a fake resource manager. Each side makes its own product; a catalogue that records what it
// is given reads it back through its interfaces.
//
// 0xc130db narrowed: how often the string set is asked for a text is not compared (for a wall it asks again at
// 0xc1353b and sets the same texts a second time).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"

#include "gz/CommandParser.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZExceptionBase.h"
#include "gz/cIGZPersistDBSegment.h"
#include "rz/cRZString.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSCatalogPatternKey.h"
#include "ts/cTSProductCatalogObjects.h"
#include "ts/cTSProductPartition.h"
#include "ts/cTSProductPatternTerrain.h"
#include "ts/cTSString.h"
#include "ts/cTSStringSet.h"
#include "world/cTSCANHEntry.h"
#include "world/cTSFenceEntry.h"
#include "world/cTSProductPatternEntry.h"
#include "world/cTSRoofPatternEntry.h"
#include "world/cTSTerrainPaintEntry.h"

#include <cstdarg>
#include <cstdio>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace {

std::vector<std::string> gLog;

void Log(const char *format, ...)
{
    const difftest::NotCounted notCounted;
    char text[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    gLog.emplace_back(text);
}

void CompareLogs(difftest::Context &ctx, const char *what, const std::vector<std::string> &original, const std::vector<std::string> &ours)
{
    for (size_t i = 0; i < original.size() || i < ours.size(); ++i) {
        const char *const a = i < original.size() ? original[i].c_str() : "(nothing)";
        const char *const b = i < ours.size() ? ours[i].c_str() : "(nothing)";
        if (std::strcmp(a, b) != 0) {
            ctx.Fail("%s: entry %u: %s; ours %s", what, static_cast<uint32_t>(i), a, b);
            return;
        }
    }
}

// ---- the script reading ------------------------------------------------------------------------------------------------

int gThrow = 0; // what RunFile throws: 0 nothing, 1 a parser error, 2 something that is not of the game's exceptions

void __fastcall ParserReset(void *self, void *) { Log("reset %p", self); }
void __fastcall ParserRunFile(void *self, void *, const char *path, uint32_t flags)
{
    Log("run %p '%s' %u", self, path, flags);
    if (gThrow == 1) throw nGZCommandParser::cError("a mistake");
    if (gThrow == 2) throw 7;
}

} // namespace

DIFF_TEST(TSCatalog_ReadCatalogFile, 0xc13038)
{
    using Fn = void(__cdecl *)(void *, const char *);
    // A parser object: its virtual base table's pointer at +8, the parser interface 0x10 bytes on.
    void *slots[51] = {};
    slots[9] = reinterpret_cast<void *>(&ParserReset);
    slots[12] = reinterpret_cast<void *>(&ParserRunFile);
    const int32_t bases[3] = {-8, 8, 0x10};
    const void *parser[8] = {nullptr, nullptr, bases, nullptr, nullptr, nullptr, slots, nullptr};
    for (gThrow = 0; gThrow < 3; ++gThrow) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            try {
                (side ? &tscatalog::ReadCatalogFile : ctx.Original<Fn>(0xc13038))(parser, "a/file.txt");
                Log("returned");
            } catch (int code) {
                Log("escaped %d", code);
            }
            logs[side] = gLog;
        }
        char what[32];
        std::snprintf(what, sizeof(what), "throw %d", gThrow);
        CompareLogs(ctx, what, logs[0], logs[1]);
        const char *const last = gThrow == 2 ? "escaped 7" : "returned";
        if (logs[1].size() != 3 || logs[1].back() != last) ctx.Fail("%s: the log ends in '%s'", what, logs[1].back().c_str());
    }
    gLog.clear();
}

// ---- entries becoming products -----------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kTypes[] = {0xcca8e925, 0xaca8ea06, 0x6d619378, 0x4dcadb7e, 0x2cb230b8, 0xac8ce8fa};

const char *Text(std::mt19937 &gen)
{
    static const char *const kTexts[] = {"", "short", "Brick Red", "a text longer than fifteen characters", "x"};
    return kTexts[gen() % std::size(kTexts)];
}
uint32_t Flag(std::mt19937 &gen) { return gen() % 3; } // the entries' flags are numbers: 0, 1 and what is neither
float Number(std::mt19937 &gen)
{
    static constexpr float kNumbers[] = {0.0f, 1.0f, -0.0f, 2.5f, -3.0f, 1e6f};
    return kNumbers[gen() % std::size(kNumbers)];
}

// Everything a case's fakes answer; the same for both sides.
struct World {
    cGZPersistResourceKey key{};
    cITSPatternEntryBase *entry = nullptr; // null: the manager does not have it
    bool hasStrings = true;
    cRZString name, description, price, elsewhere{"text of another language"};
    bool hasSegment = false;
    std::string path;
    bool kindOne = false;
    std::string tableText;
} gWorld;

struct Fake {
    void **slots;
};
void *gStringSlots[38], *gSegmentSlots[33], *gManagerSlots[54], *gFrameworkSlots[40];
Fake gStrings{gStringSlots}, gSegment{gSegmentSlots}, gManager{gManagerSlots}, gFramework{gFrameworkSlots};

template <int kId> uint32_t __fastcall FakeAddRef(void *, void *)
{
    Log("addref %d", kId);
    return 2;
}
template <int kId> uint32_t __fastcall FakeRelease(void *, void *)
{
    Log("release %d", kId);
    return 1;
}
const cRZString *__fastcall StringsGetString(void *, void *, uint32_t index, int32_t language)
{
    if (index == 1 && language == -1) return &gWorld.name;
    if (index == 2 && language == -1) return &gWorld.description;
    if (index == 3 && language == 0) return &gWorld.price;
    return &gWorld.elsewhere;
}
void __fastcall SegmentGetPath(void *, void *, cIGZString &path) { path.FromChar(gWorld.path.c_str()); }
uint32_t __fastcall ManagerGetResource(void *, void *, const cGZPersistResourceKey &key, uint32_t iid, void **out, uint32_t flags,
                                       uint32_t reserved)
{
    Log("resource %x %x %x %x as %x flags %x %x", key.type, key.group, key.instance, key.resource, iid, flags, reserved);
    if (iid == cITSPatternEntryBase::kIid && gWorld.entry) {
        gWorld.entry->AddRef();
        *out = gWorld.entry;
        return 1;
    }
    if (iid == cITSStringSet::kIid && gWorld.hasStrings) {
        *out = &gStrings;
        return 1;
    }
    return 0;
}
uint8_t __fastcall ManagerFindSegment(void *, void *, const cGZPersistResourceKey &key, cIGZPersistDBSegment **out)
{
    Log("segment %x %x", key.type, key.instance);
    if (!gWorld.hasSegment) return 0;
    *out = reinterpret_cast<cIGZPersistDBSegment *>(&gSegment);
    return 1;
}
uint8_t __fastcall FrameworkGetService(void *, void *, uint32_t service, uint32_t iid, void **out)
{
    Log("service %x %x", service, iid);
    *out = &gManager;
    return 1;
}

// The string tables' texts and the products' build tips: other code, tested by its own files.
cTSString *__fastcall StandTableText(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group, uint32_t type)
{
    const difftest::NotCounted notCounted;
    Log("table text %x %x %x %x", table, entry, group, type);
    self->ConstructEmpty();
    self->mString.mString = gWorld.tableText;
    return self;
}
void __cdecl StandApplyMaterialValue(cCatalogProduct *face, uint32_t value)
{
    uint32_t sortValue = 0;
    reinterpret_cast<cITSProduct *>(face)->GetSortValue(&sortValue);
    Log("material value %x of %x", value, sortValue);
}

void LogProduct(cITSProduct *p)
{
    uint32_t sortValue = 0, group = 0, instance = 0;
    const bool sorted = p->GetSortValue(&sortValue), pictured = p->GetThumbnailResource(0, &group, &instance);
    Log("key '%s' name '%s' price %x", p->GetKeyText(), p->GetNameText(), p->GetPrice());
    Log("description '%s'", p->GetDescription());
    Log("score %g %g visible %d subsort '%s' deprecated %d substitute %d first %d", p->GetScoreScale(), p->GetScoreBase(),
        p->IsVisibleInCatalog(), p->GetSubsort(), p->IsDeprecated(), p->IsSubstitute(), p->SortsFirst());
    Log("file '%s' sort %d %x thumbnail %d %x %x", p->GetFileName(), sorted, sortValue, pictured, group, instance);
}
void LogFence(cITSProductFence *f)
{
    LogProduct(f);
    Log("part %x guid %x kind %u surface %d attach %d cut %d bottom %d top %d", f->GetPartitionId(), f->GetGuid(),
        static_cast<uint32_t>(f->GetKind()), f->MayChangeSurface(), f->MayAttachObjects(), f->MayCutAway(), f->RequiresFlatBottom(),
        f->RequiresFlatTop());
    Log("diagonal %d locomotion %d placement %d load %d light %d", f->MayPlaceDiagonally(), f->BlocksLocomotion(), f->BlocksPlacement(),
        f->BearsLoad(), f->BlocksLight());
    Log("rail '%s' '%s' post '%s' %u sun %d rooms %d", f->GetRailModelName(), f->GetDiagRailModelName(), f->GetPostModelName(),
        f->GetPostSpacing(), f->IsIgnoredBySunHeight(), f->DividesRooms());
}

class RecordingCatalog : public cTSCatalog {
public:
    bool AllSegmentsOfKindOne(void *product) override
    {
        uint32_t sortValue = 0;
        const bool sorted = static_cast<cITSProduct *>(product)->GetSortValue(&sortValue);
        Log("kind one? %d %x", sorted, sortValue);
        return gWorld.kindOne;
    }
    void AddPattern(uint32_t type, void *pattern) override
    {
        auto *const p = static_cast<cITSProductPattern *>(pattern);
        Log("add pattern %u", type);
        LogProduct(p);
        Log("pattern %u '%s' id '%s' material '%s' surface '%s' cost %g file '%s'", static_cast<uint32_t>(p->GetPatternType()),
            p->GetPatternName(), p->GetStringId(), p->GetMaterialName(), p->GetSurfaceType(), p->GetRoutingCost(), p->GetPatternFileName());
    }
    void AddRoofPattern(void *pattern) override
    {
        auto *const p = static_cast<cITSProductRoofPattern *>(pattern);
        Log("add roof pattern");
        LogProduct(p);
        Log("roof %x guid %x top '%s' bump '%s' %d under '%s' edges '%s' trim '%s'", p->GetRoofPatternId(), p->GetGuid(), p->GetTopTexture(),
            p->GetTopBumpTexture(), p->MayUseBump(), p->GetUnderTexture(), p->GetEdgesTexture(), p->GetTrimTexture());
    }
    void AddFence(void *fence, bool isDefault) override
    {
        Log("add fence %d", isDefault);
        LogFence(static_cast<cITSProductFence *>(fence));
    }
    void AddHalfWall(void *source) override
    {
        Log("add half wall");
        LogFence(static_cast<cITSProductFence *>(static_cast<cTSProductFence *>(source)));
    }
    void AddExtra(void *extra) override
    {
        auto *const p = static_cast<nTSCatalogProducts::cITSProductNeighborhoodObject *>(extra);
        Log("add extra");
        LogProduct(p);
        Log("guid %x kind %u model '%s' lot %d plop %d road %d surface %u", p->GetGuid(), static_cast<uint32_t>(p->GetKind()),
            p->GetModelName()->ToChar(), p->IsAllowedInLot(), p->IsRemovedOnLotPlop(), p->IsAllowedOnRoad(),
            static_cast<uint32_t>(p->GetPlacementSurface()));
    }
    void AddTerrainPaint(void *paint) override
    {
        auto *const p = static_cast<nTSCatalogProducts::cITSProductTerrainPaint *>(paint);
        Log("add terrain paint");
        LogProduct(p);
        const char *const suffix = p->GetSoundSuffix();
        Log("paint '%s' sound '%s' width %g flags %d %d", p->GetName(), suffix ? suffix : "(none)", p->GetBrushWidth(), p->TestFlags(1),
            p->TestFlags(2));
    }
};

template <class Entry> std::unique_ptr<Entry> NewEntry(std::mt19937 &gen)
{
    static constexpr uint32_t kVersions[] = {0, 1, 2, 3, 0x80000000u};
    static constexpr uint32_t kGuids[] = {0, 5, 0x1234abcd, 0xfedcba98u};
    auto entry = std::make_unique<Entry>();
    entry->AddRef(); // the test's own
    entry->SetVersion(kVersions[gen() % std::size(kVersions)]);
    entry->SetGuid(kGuids[gen() % std::size(kGuids)]);
    entry->SetDeprecated(Flag(gen));
    entry->SetShowInCatalog(Flag(gen));
    entry->SetNicenessMultiplier(Number(gen));
    entry->SetCrapScore(Number(gen));
    entry->SetStringSetKey({0x53545223, gen(), gen(), gen()});
    return entry;
}

std::unique_ptr<cTSPatternBase> RandomEntry(uint32_t type, std::mt19937 &gen)
{
    switch (type) {
    case 0xaca8ea06: {
        auto entry = NewEntry<cTSRoofPatternEntry>(gen);
        entry->SetMayUseBump(Flag(gen));
        entry->SetTopTexture(Text(gen));
        entry->SetTopBumpTexture(Text(gen));
        entry->SetUnderTexture(Text(gen));
        entry->SetEdgeTexture(Text(gen));
        entry->SetTrimTexture(Text(gen));
        return entry;
    }
    case 0x6d619378: {
        static const char *const kSorts[] = {"flora", "stone",      "landmark", "effects", "misc", "effects", "Stone",
                                              "",      "miscellany", "LANDMARK", "tree",    "flor"};
        auto entry = NewEntry<cTSCANHEntry>(gen);
        entry->SetModelName(Text(gen));
        entry->SetSort(kSorts[gen() % std::size(kSorts)]);
        entry->SetPlacementSurface(gen() % 8 == 0 ? 0xffffffffu : gen() % 4);
        entry->SetAllowedInLot(Flag(gen));
        entry->SetAllowedOnRoad(Flag(gen));
        entry->SetRemoveOnLotPlop(Flag(gen));
        entry->SetThumbnailGroup(gen());
        entry->SetThumbnailInstance(gen());
        return entry;
    }
    case 0x4dcadb7e: {
        auto entry = NewEntry<cTSTerrainPaintEntry>(gen);
        entry->SetTextureName(Text(gen));
        entry->SetSoundSuffix(Text(gen));
        entry->SetBrushWidth(gen() % 4 == 0 ? 0xfffffff0u : gen() % 9);
        return entry;
    }
    case 0x2cb230b8: {
        auto entry = NewEntry<cTSFenceEntry>(gen);
        entry->SetRailModel(Text(gen));
        entry->SetDiagonalRailModel(Text(gen));
        entry->SetPostModel(Text(gen));
        entry->SetMayWalkOver(Flag(gen));
        entry->SetIsHalfWall(Flag(gen));
        entry->SetPostSpacing(gen() % 5);
        entry->SetBearsLoad(Flag(gen));
        entry->SetHasNoShadow(Flag(gen));
        entry->SetIsGreenhouse(Flag(gen));
        entry->SetHeight(Number(gen));
        return entry;
    }
    default: {
        auto entry = NewEntry<cTSProductPatternEntry>(gen);
        entry->SetKind(static_cast<PatternKind>(gen() % 4 ? 1 + gen() % 2 : gen() % 7));
        entry->SetMaterial(Text(gen));
        entry->SetSurfaceType(Text(gen));
        entry->SetSubsort(Text(gen));
        entry->SetFileName(Text(gen));
        entry->SetRoutingCost(Number(gen));
        return entry;
    }
    }
}

} // namespace

DIFF_TEST(TSCatalog_AddPatternEntryProduct, 0xc130db)
{
    using Fn = void(__cdecl *)(const cGZPersistResourceKey *, cTSCatalog *);
    using Construct4 = cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t);

    gStringSlots[2] = reinterpret_cast<void *>(&FakeRelease<1>);
    gStringSlots[6] = reinterpret_cast<void *>(&StringsGetString);
    gSegmentSlots[2] = reinterpret_cast<void *>(&FakeRelease<2>);
    gSegmentSlots[11] = reinterpret_cast<void *>(&SegmentGetPath);
    gManagerSlots[1] = reinterpret_cast<void *>(&FakeAddRef<3>);
    gManagerSlots[2] = reinterpret_cast<void *>(&FakeRelease<3>);
    gManagerSlots[3] = reinterpret_cast<void *>(&ManagerGetResource);
    gManagerSlots[34] = reinterpret_cast<void *>(&ManagerFindSegment);
    gFrameworkSlots[5] = reinterpret_cast<void *>(&FrameworkGetService);
    void **const framework = ctx.image.At<void *>(0x10c9378);
    void *const savedFramework = *framework;
    *framework = &gFramework;
    shape::StandIn tableText(0x1d0e90u, static_cast<Construct4>(&cTSString::Construct), &StandTableText);
    shape::StandIn materialValue(0xc146e7u, &cTSCatalog::ApplyMaterialValue, &StandApplyMaterialValue);

    static const char *const kPrices[] = {"", "0", "125", " 42 simoleons", "-7", "free"};
    RecordingCatalog catalog;
    std::mt19937 gen(0xc130db);
    for (int i = 0; i < 1500; ++i) {
        const uint32_t type = kTypes[gen() % 30 == 0 ? 5 : gen() % 5];
        const std::unique_ptr<cTSPatternBase> entry = RandomEntry(type, gen);
        gWorld.key = {type, gen() % 2 ? gen() : 0x4c8cc5c0u, gen(), gen()};
        gWorld.entry = gen() % 25 ? entry.get() : nullptr;
        gWorld.hasStrings = gen() % 25 != 0;
        gWorld.name = Text(gen);
        gWorld.description = Text(gen);
        gWorld.price = kPrices[gen() % std::size(kPrices)];
        gWorld.hasSegment = gen() % 3 != 0;
        gWorld.path = Text(gen);
        gWorld.kindOne = gen() % 2;
        gWorld.tableText = Text(gen);

        std::vector<std::string> logs[2];
        long long blocks[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            const Fn function = side ? &tscatalog::AddPatternEntryProduct : ctx.Original<Fn>(0xc130db);
            difftest::AllocationCounter counter;
            function(&gWorld.key, &catalog);
            counter.Stop();
            blocks[side] = counter.Blocks();
            Log("the entry's references: %u", entry->GetRefCount());
            logs[side] = gLog;
        }
        char what[64];
        std::snprintf(what, sizeof(what), "case %d (type %08x)", i, type);
        CompareLogs(ctx, what, logs[0], logs[1]);
        if (blocks[0] != blocks[1]) ctx.Fail("%s: %d blocks left, ours %d", what, static_cast<int>(blocks[0]), static_cast<int>(blocks[1]));
    }
    gWorld.entry = nullptr;
    gLog.clear();
    *framework = savedFramework;
}
