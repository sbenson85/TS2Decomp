// Differential tests for the data a simulator script can hold (src/ts/SimulatorLuaData.cpp): the weather, and the data tables of objects
// and neighbours. How the two sides run and what the fakes answer: ts_simulator_lua_town.h. A function is called as a script calls it, by
// the name the library gives it. The tables are real ones: the original's cTSDataTables on its side, ours on ours; what they stand on (the
// pool of texts, the pool of nested tables) is one for both.
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/cTSSimulatorLuaCommands.jsonl):
// - 0x562c00 (ReadTableValue): a table within a table is run on our side only (SimulatorLua_TablesInTables): 0x562d38 walks the table at
//   an index from the top, where the walk's own key is by then (DEVIATION(ub-fix));
// - 0x571eb0 (setTableFromCopy): a table among the values the same: it is read at -1 (0x571f36).
//
// Functions under test (0x56e280 gives the methods their names in Lua):
// - cTSLuaWeatherInfo: the deleting destructor 0x55e930, new 0x560330, Init 0x56b0a0, GetAccumulationLevel 0x560fa0,
//   GetAccumulationType 0x560fe0, GetPondFrozenState 0x566f00, GetPrecipitationIntensity 0x566f40, GetPrecipitationType 0x566f80,
//   GetSeason 0x5677d0, GetSeasonDaysAdditional 0x567810, GetSeasonDaysStandard 0x567850, GetSeasonQuadrant 0x567900,
//   GetSkyClarity 0x567c50, GetTemperature 0x568ab0, IsCameraIndoors 0x56b330, SetAccumulationLevel 0x570360, SetAccumulationType 0x570390,
//   SetPondFrozenState 0x571370, SetPrecipitationIntensity 0x5713a0, SetPrecipitationType 0x5713d0, SetSeason 0x571bd0,
//   SetSeasonDaysAdditional 0x571c00, SetSeasonDaysStandard 0x571c30, SetSeasonQuadrant 0x571c60, SetSkyClarity 0x571d00,
//   SetTemperature 0x5722d0
// - cTSLuaDataTables: ClearTable 0x55f4c0, NewTable 0x560420, GetTableCopy 0x568140, GetTableIds 0x568400, GetTableKeys 0x5684f0,
//   GetTableName 0x5686f0, GetTableValue 0x5687f0, GetTableValues 0x5688b0, HasTable 0x56a2f0, HasTableValue 0x56a330, RemoveAll 0x56fb60,
//   RemoveTable 0x56fdb0, RemoveTableValue 0x56fdf0, SetTableFromCopy 0x571eb0, SetTableName 0x571ff0, SetTableValue 0x572130,
//   SetTableValueAsInt 0x572200
// - cTSLuaObjectDataTables: the deleting destructor 0x55e6e0, new 0x5600f0, Init 0x56ae30, Shutdown 0x5729a0
// - cTSLuaNeighborDataTables: the deleting destructor 0x55e520, new 0x55fed0, Init 0x56a810
// - ReadTableValue 0x562c00, PushTableValue 0x56d040, PushValueOfTable 0x5694c0, GetObjectTableValue 0x5695f0,
//   GetNeighborTableValue 0x569580
#include "ts_simulator_lua_town.h"

#include "rz/RZFastFixedAllocators.h"
#include "ts/cTSDataTables.h"

#include <windows.h>

#include <cstring>

namespace {

using namespace luatown;
using namespace nTSSimulatorLua;

// ---- the weather ----

struct Weather : FakeObject {
    Weather();
    bool daytime = true;
};
// The word at a slot, told apart from the others'; its sign shows in the script.
template <unsigned Getter> uint32_t __fastcall WeatherWord(Weather *, void *) { return 0x80000000u + Getter; }
template <unsigned Setter> void __fastcall SetWeatherWord(Weather *, void *, uint32_t value, uint8_t notify)
{
    Log("weather slot %u = %x, %u", Setter, value, notify);
}
template <unsigned Getter> std::pair<unsigned, void *> WeatherGetter() { return {Getter, shape::CodeOf(&WeatherWord<Getter>)}; }
template <unsigned Setter> std::pair<unsigned, void *> WeatherSetter() { return {Setter, shape::CodeOf(&SetWeatherWord<Setter>)}; }
Weather::Weather() : FakeObject(nullptr)
{
    static const SlotTable<42> slots{
        CountedRef(1), CountedRef(2), WeatherGetter<17>(), WeatherSetter<18>(), WeatherGetter<19>(), WeatherSetter<20>(), WeatherGetter<21>(),
        WeatherSetter<22>(), WeatherGetter<23>(), WeatherSetter<24>(), WeatherGetter<25>(), WeatherSetter<26>(), WeatherGetter<27>(),
        WeatherSetter<28>(), WeatherGetter<29>(), WeatherSetter<30>(), WeatherGetter<31>(), WeatherSetter<32>(), WeatherGetter<33>(),
        On(34, [](Weather *, int32_t value) { Log("temperature = %d", value); }), WeatherGetter<35>(), WeatherSetter<36>(), WeatherGetter<37>(),
        WeatherSetter<38>(), On(39, [](Weather *self) { return Junk8(self->daytime); })};
    table = slots.slots;
}

DIFF_TEST(SimulatorLua_Weather, 0x56b0a0)
{
    World world(ctx);
    Compare(world, "weather", [&](World &) {
        Town town(ctx);
        Weather weather;
        town.weather = &weather;
        {
            ScriptRunner scripts(town);
            scripts.Run("w = WeatherInfo.new()");
            weather.LogCount("weather");
            for (const char *name : {"Season", "SeasonQuadrant", "SeasonDaysStandard", "SeasonDaysAdditional", "PrecipitationType",
                                     "PrecipitationIntensity", "AccumulationLevel", "AccumulationType", "Temperature", "SkyClarity", "PondFrozenState"}) {
                const std::string text = name;
                scripts.Run(("log(w:get" + text + "())").c_str());
                scripts.Run(("log(w:set" + text + "(3), w:set" + text + "(-2.5))").c_str());
            }
            scripts.Run("log(w:isCameraIndoors())");
            weather.daytime = false;
            scripts.Run("log(w:isCameraIndoors())");
            scripts.Run("log(describe(w)) shutdown(w)");
            weather.LogCount("weather");
            scripts.Run("WeatherInfo.new()");
            weather.LogCount("weather");
        }
        weather.LogCount("weather");
        town.weather = nullptr;
        ScriptRunner scripts(town);
        scripts.Run("w = WeatherInfo.new() log(describe(w)) init(0, w)");
    });
}

// ---- what the data tables stand on ----

// The common system's pool of texts. The texts lie in the same place on both sides: a text's address is its hash, and so its place among
// the entries of a table.
alignas(16) char gTextArena[0x4000];
struct TextPool : FakeObject {
    TextPool();
    std::map<std::string, std::pair<const char *, int>> texts; // where, and how often it is held
    size_t used = 0;

    const char *Intern(const char *text)
    {
        const difftest::NotCounted quiet;
        auto &[at, held] = texts[text];
        if (!at) {
            at = std::strcpy(gTextArena + used, text);
            used += (std::strlen(text) + 16) & ~size_t(15);
        }
        ++held;
        return at;
    }
    void Release(const char *text)
    {
        const difftest::NotCounted quiet;
        --texts[text].second;
    }
};
TextPool::TextPool() : FakeObject(nullptr)
{
    static const SlotTable<10> slots{On(6, [](TextPool *self, const char *text) { return self->Intern(text); }),
                                     On(7, [](TextPool *self, const char *text) { self->Release(text); })};
    table = slots.slots;
}

struct CommonSystem : FakeObject {
    CommonSystem();
    TextPool texts;
};
CommonSystem::CommonSystem() : FakeObject(nullptr)
{
    static const SlotTable<40> slots{On(20, [](CommonSystem *self) { return &self->texts; })};
    table = slots.slots;
}

// The pool of nested tables, with pages of its own.
using TablePool = rz::cRZFastFixedAllocator2<0x20>;
RZFixedPage *__fastcall NewPage(void *)
{
    auto *const page = static_cast<RZFixedPage *>(VirtualAlloc(nullptr, TablePool::kPageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    page->next = page->prev = page;
    char *const blocks = reinterpret_cast<char *>(page) + TablePool::kHeader;
    for (uint32_t i = TablePool::kBlocks; i-- > 0;) {
        std::memcpy(blocks + i * 0x20, &page->freeList, sizeof page->freeList);
        page->freeList = blocks + i * 0x20;
    }
    return page;
}
void __fastcall FreePage(void *, void *, RZFixedPage *page) { VirtualFree(page, 0, MEM_RELEASE); }
void *__fastcall AllocateTable(TablePool *pool, void *) { return pool->TablePool::Alloc(); }
void __fastcall FreeTable(TablePool *pool, void *, void *block) { pool->TablePool::Free(block); }

class DataTableServices {
public:
    explicit DataTableServices(difftest::Context &ctx) : mPool(ctx.image.At<uint32_t>(0x10fc590)), mCommon(ctx.image.At<void *>(0x10faf64)),
                                                         mTexts(ctx.image.At<void *>(0x10fc59c)), mTextsGuard(ctx.image.At<int32_t>(0x10fc5a0))
    {
        std::memcpy(mSavedPool, mPool, sizeof mSavedPool);
        mSaved[0] = *mCommon, mSaved[1] = *mTexts, mSavedGuard = *mTextsGuard;
        static void *const pool[] = {shape::CodeOf(&AllocateTable), shape::CodeOf(&FreeTable), shape::CodeOf(&NewPage), shape::CodeOf(&FreePage)};
        mPage = NewPage(nullptr);
        mPool[0] = uint32_t(uintptr_t(pool));
        mPool[1] = uint32_t(uintptr_t(mPage));
        mPool[2] = 0;
        *mCommon = &mSystem;
        *mTexts = &mSystem.texts; // the original's cached pointer, its guard as after its first use
        *mTextsGuard = INT32_MIN;
    }
    ~DataTableServices()
    {
        FreePage(nullptr, nullptr, mPage);
        std::memcpy(mPool, mSavedPool, sizeof mSavedPool);
        *mCommon = mSaved[0], *mTexts = mSaved[1], *mTextsGuard = mSavedGuard;
    }
    // What is still held: the texts, and the nested tables.
    void LogHeld() const
    {
        const difftest::NotCounted quiet;
        for (const auto &[text, held] : mSystem.texts.texts)
            if (held.second != 0) Log("text '%s' is held %d times", text.c_str(), held.second);
        Log("%u nested tables", mPage->used & 0x3fffffff);
    }

private:
    uint32_t *mPool;
    void **mCommon, **mTexts;
    int32_t *mTextsGuard;
    uint32_t mSavedPool[3];
    void *mSaved[2];
    int32_t mSavedGuard;
    RZFixedPage *mPage;
    CommonSystem mSystem;
};

// Tables of the running side, which the test holds too.
struct Tables : cRZAutoRefCount<cITSDataTables> {
    Tables() : cRZAutoRefCount(OfSide<cTSDataTables *(__cdecl *)()>(0xb62a80, &cTSDataTables::Create)()) {}
    void LogCounts() const { LogCountsOf(Get()); }
};

// dump(t): the entries, tables among them with theirs.
constexpr const char kDump[] = "function dump(t) for k, v in pairs(t) do if type(v) == 'table' then log(k, '{') dump(v) log('}') else log(k, v) end end end";

DIFF_TEST(SimulatorLua_ObjectTables, 0x56ae30)
{
    World world(ctx);
    Compare(world, "tables", [&](World &) {
        DataTableServices services(ctx);
        {
            Town town(ctx);
            const Tables tables;
            Object &object = town.AddObject(-20);
            object.name = "an object with a name longer than a small string";
            object.tables = tables.Get();
            ScriptRunner scripts(town);
            scripts.Run(kDump);
            scripts.Run("d = ObjectDataTable.new(-20)");
            tables.LogCounts();
            scripts.Run("log(d:newTable(5, 'first')) d:newTable(-6, 'a table with a name longer than a small string') d:newTable(7.9, '')");
            scripts.Run("d:newTable(5, 'again')");
            scripts.Run("log(d:hasTable(5), d:hasTable(-6), d:hasTable(7), d:hasTable(8))");
            scripts.Run("dump(d:getTableIds())");
            scripts.Run("log(d:getTableName(5), d:getTableName(-6), d:getTableName(7))");
            scripts.Run("log(d:setTableName(7, 'a new name, which is longer than a small string')) log(d:getTableName(7))");
            // Values and keys of every kind.
            scripts.Run("log(d:setTableValue(5, 'one', 1.1), d:setTableValue(5, 'two', 'a text'), d:setTableValue(5, 2.6, true))");
            scripts.Run("d:setTableValue(5, false, -3) d:setTableValueAsInt(5, 'whole', 16777217.9) log(d:setTableValueAsInt(5, 'text', 'as it is'))");
            scripts.Run("d:setTableValue(5, 'rounded', 16777217) d:setTableValueAsInt(5, -4000000000, false)");
            scripts.Run("log(d:getTableValue(5, 'one'), d:getTableValue(5, 'two'), d:getTableValue(5, 2), d:getTableValue(5, 3), d:getTableValue(5, false))");
            scripts.Run("log(d:getTableValue(5, 'whole'), d:getTableValue(5, 'text'), d:getTableValue(5, 'rounded'), d:getTableValue(5, -4000000000))");
            scripts.Run("log(d:getTableValue(5, 'none'), d:getTableValue(99, 'one'))");
            scripts.Run("log(d:hasTableValue(5, 'one'), d:hasTableValue(5, 2.2), d:hasTableValue(5, 'none'), d:hasTableValue(99, 'one'))");
            scripts.Run("dump(d:getTableKeys(5)) dump(d:getTableValues(5)) dump(d:getTableCopy(5))");
            scripts.Run("dump(d:getTableKeys(7)) dump(d:getTableValues(7)) dump(d:getTableCopy(7))"); // empty
            scripts.Run("log(d:removeTableValue(5, 'one')) d:removeTableValue(5, 2) dump(d:getTableCopy(5))");
            scripts.Run("d:removeTableValue(5, 'none')");
            scripts.Run("log(d:clearTable(5), d:clearTable(99), d:hasTable(5)) dump(d:getTableCopy(5))");
            scripts.Run("log(d:removeTable(-6), d:removeTable(-6), d:hasTable(-6)) dump(d:getTableIds())");
            for (const char *script : {"d:getTableKeys(99)", "d:getTableValues(99)", "d:getTableCopy(99)", "d:setTableFromCopy(99, {1})", "d:setTableValue(99, 1, 2)",
                                       "d:setTableValueAsInt(99, 1, 2)", "d:removeTableValue(99, 1)", "d:getTableName(99)", "d:setTableName(99, 'name')"})
                scripts.Run(script);
            for (const char *script : {"d:setTableValue(5, print, 1)", "d:setTableValue(5, 1, print)", "d:setTableValue(5, 1)", "d:hasTableValue(5, nil)",
                                       "d:setTableValueAsInt(5, 1, d)", "d:setTableFromCopy(5, {1, print})", "d:getTableValue(5, print)"})
                scripts.Run(script);
            scripts.Run("log(d:removeAll()) dump(d:getTableIds())");
            services.LogHeld();
        }
        services.LogHeld();
    });
    Compare(world, "copies", [&](World &) {
        DataTableServices services(ctx);
        {
            Town town(ctx);
            const Tables tables;
            town.AddObject(20).tables = tables.Get();
            ScriptRunner scripts(town);
            scripts.Run(kDump);
            scripts.Run("d = ObjectDataTable.new(20) d:newTable(1, 'a') d:newTable(2, 'b') d:setTableValue(1, 'before', 1)");
            scripts.Run("log(d:setTableFromCopy(1, {5, 6.5, 'seven', name = 'n', [2.5] = false, [true] = 8})) dump(d:getTableCopy(1))");
            scripts.Run("d:setTableFromCopy(2, d:getTableCopy(1)) dump(d:getTableCopy(2)) dump(d:getTableKeys(2)) dump(d:getTableValues(2))");
            scripts.Run("d:setTableFromCopy(1, {}) dump(d:getTableCopy(1))");
            // A table as a value: read at an index from the bottom, as each argument is.
            scripts.Run("d:setTableValue(2, 'nested', {1.5, 'x', b = true}) d:setTableValueAsInt(2, 'again', {[3] = 2.5}) d:setTableValue(2, 'empty', {})");
            scripts.Run("dump(d:getTableValue(2, 'nested')) dump(d:getTableValue(2, 'again')) dump(d:getTableValue(2, 'empty'))");
            scripts.Run("dump(d:getTableCopy(2)) dump(d:getTableValues(2))");
            scripts.Run("d:setTableValue(2, {1, 2}, 'by a table') log(d:getTableValue(2, {1, 2}), d:getTableValue(2, {1, 3})) dump(d:getTableKeys(2))");
            services.LogHeld();
        }
        services.LogHeld();
    });
    Compare(world, "instances", [&](World &) {
        DataTableServices services(ctx);
        Town town(ctx);
        const Tables tables;
        town.AddObject(20).tables = tables.Get();
        {
            ScriptRunner scripts(town);
            scripts.Run("d = ObjectDataTable.new(20) log(describe(d)) init(20, d) shutdown(d)");
            tables.LogCounts();
            scripts.Run("ObjectDataTable.new(20)");
            tables.LogCounts();
            scripts.Run("ObjectDataTable.new(21)"); // there is none
        }
        tables.LogCounts();
    });
}

DIFF_TEST(SimulatorLua_NeighborTables, 0x56a810)
{
    World world(ctx);
    Compare(world, "neighbor", [&](World &) {
        DataTableServices services(ctx);
        Town town(ctx);
        const Tables tables;
        Neighbor &neighbor = town.AddNeighbor(-9, 0x1009);
        neighbor.character.name = "a character with a name longer than a small string";
        neighbor.tables = tables.Get();
        {
            ScriptRunner scripts(town);
            scripts.Run(kDump);
            scripts.Run("d = NeighborDataTable.new(-9) d:newTable(5, 'first') d:setTableValue(5, 'key', 12) dump(d:getTableCopy(5))");
            scripts.Run("d:newTable(5, 'again')");
            scripts.Run("log(describe(d)) init(-9, d) shutdown(d)");
            tables.LogCounts();
            scripts.Run("NeighborDataTable.new(-9)");
            scripts.Run("NeighborDataTable.new(8)"); // there is none
        }
        tables.LogCounts();
    });
}

DIFF_TEST(SimulatorLua_TableLibrary, 0x5695f0)
{
    World world(ctx);
    Compare(world, "library", [&](World &) {
        DataTableServices services(ctx);
        Town town(ctx);
        const Tables ofObject, ofNeighbor;
        town.AddObject(-20).tables = ofObject.Get();
        town.AddNeighbor(-9, 0x1009).tables = ofNeighbor.Get();
        ScriptRunner scripts(town);
        scripts.Run("d = ObjectDataTable.new(-20) d:newTable(5, 'a') d:setTableValue(5, 'key', 'of the object') d:setTableValue(5, 3, 0.5)");
        scripts.Run("d = NeighborDataTable.new(-9) d:newTable(5, 'a') d:setTableValue(5, 'key', 'of the neighbor')");
        scripts.Run("log(nDataTable.GetObjectTableValue(-20, 5, 'key'), nDataTable.GetObjectTableValue(-20, 5, 3.9))");
        scripts.Run("log(nDataTable.GetObjectTableValue(-20, 5, 4), nDataTable.GetObjectTableValue(-20, 6, 'key'))");
        scripts.Run("nDataTable.GetObjectTableValue(21, 5, 'key')");
        scripts.Run("log(nDataTable.GetNeighborTableValue(-9, 5, 'key'), nDataTable.GetNeighborTableValue(-9, 5, 3), nDataTable.GetNeighborTableValue(-9, 6, 'key'))");
        scripts.Run("nDataTable.GetNeighborTableValue(8, 5, 'key')");
    });
}

// ---- values ----

using ReadFn = bool(__cdecl *)(cIGZLua5Thread *, int32_t, DataTableValue *, NumberKind);
using PushFn = int(__cdecl *)(cIGZLua5Thread *, const DataTableValue &);

// read(value, kind): the value read with numbers of that kind, pushed again.
int __cdecl ReadAndPush(lua_State *state)
{
    cIGZLua5Thread *const thread = nGZLua5::ThreadOf(state);
    const auto numbers = static_cast<NumberKind>(thread->ToInteger(2));
    for (const int32_t index : {1, -thread->GetTop()}) { // the first argument, from either end
        DataTableValue value;
        const bool read = OfSide<ReadFn>(0x562c00, &ReadTableValue)(thread, index, &value, numbers);
        const float number = value.AsFloat();
        Log("read %d, kind %d, number %g %x, text '%s', flag %d", read, value.GetKind(), number, value.AsInt(),
            value.GetKind() == DataTableValue::kString ? value.GetString() : "", value.GetKind() == DataTableValue::kBool && value.AsFlagByte());
        Log("pushed %d", OfSide<PushFn>(0x56d040, &PushTableValue)(thread, value));
        Log("as %s", ValueAt(state, -1).c_str());
        thread->Pop(1);
    }
    return 0;
}
// A value of a kind there is not.
int __cdecl PushOddValue(lua_State *state)
{
    const struct { uint8_t kind; uint32_t payload; } odd{6, 0};
    static_assert(sizeof odd == sizeof(DataTableValue));
    return OfSide<PushFn>(0x56d040, &PushTableValue)(nGZLua5::ThreadOf(state), reinterpret_cast<const DataTableValue &>(odd));
}

DIFF_TEST(SimulatorLua_TableValues, 0x562c00)
{
    World world(ctx);
    Compare(world, "values", [&](World &) {
        DataTableServices services(ctx);
        {
            Interpreter lua;
            ScriptContext context;
            lua.main->SetUserData(&context);
            lua.main->Register(&ReadAndPush, "read");
            lua.main->Register(&PushOddValue, "odd");
            for (const char *kind : {"0", "1", "2", "3"}) {
                for (const char *value : {"0", "2.75", "-2.75", "16777217", "4000000000", "-1", "true", "false", "'text'", "''"})
                    lua.Run((std::string("read(") + value + ", " + kind + ")").c_str());
            }
            lua.Run("read(print, 0)");
            lua.Run("odd()");
            Log("code %x", context.errorCode);
        }
        services.LogHeld();
    });
}

// Ours alone: tables within tables come back as they went in (the original walks the wrong value).
DIFF_TEST(SimulatorLua_TablesInTables, 0x571eb0)
{
    World world(ctx);
    world.Begin(Side::Ours);
    {
        DataTableServices services(ctx);
        {
            Town town(ctx);
            const Tables tables;
            town.AddObject(20).tables = tables.Get();
            ScriptRunner scripts(town);
            scripts.Run("d = ObjectDataTable.new(20) d:newTable(1, 'a')");
            scripts.Run("d:setTableFromCopy(1, {x = {4, y = {5, z = 'deep'}}}) t = d:getTableCopy(1) log('copy', t.x[1], t.x.y[1], t.x.y.z)");
            scripts.Run("d:setTableValue(1, 'v', {6, {7, {8}}}) t = d:getTableValue(1, 'v') log('value', t[1], t[2][1], t[2][2][1])");
        }
        services.LogHeld();
    }
    for (const char *line : {"log ['copy', 4, 5, 'deep']", "log ['value', 6, 7, 8]", "0 nested tables"}) {
        ++ctx.cases;
        if (std::find(gLog.begin(), gLog.end(), line) == gLog.end()) ctx.Fail("no line \"%s\"", line);
    }
}

} // namespace
