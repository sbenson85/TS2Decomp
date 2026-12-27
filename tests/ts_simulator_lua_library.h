#pragma once
// Shared by tests/ts_simulator_lua_ui.cpp and tests/ts_simulator_lua_world.cpp: what the libraries of a simulator script (nUI, nWorld)
// reach. As in ts_simulator_lua_town.h, whose helpers these use, both sides run the same scripts, each with the library its own
// 0x56e280 registers; every object of the game is a fake with a table of the slots the functions use, and any other slot ends the run.
// The fakes log what they are asked, and their answers depend on it.
//
// fakes: cITSGlobals, GscObjectTable, GscObjectDefTable, cITSObject, cIGZMessageServer2
#include "ts_simulator_lua_town.h"

#include "gz/cIGZMessage2Standard.h"
#include "rz/RZMemory.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace lualibrary {

using namespace luasim;
using luatown::CountedRef;
using luatown::Junk16;
using luatown::Junk8;
using luatown::On;

// A word of the image that holds `value` while this lives.
struct Cell {
    Cell(difftest::Context &ctx, uint32_t rva, void *value) : at(ctx.image.At<void *>(rva)), saved(*at) { *at = value; }
    ~Cell() { *at = saved; }
    Cell(const Cell &) = delete;
    Cell &operator=(const Cell &) = delete;
    void **at;
    void *saved;
};

// The part of an object that covers several tiles (interface 0x5a6216f6): the lead one leads to the others.
struct Thing;
struct Part : FakeObject {
    Part();
    Part *lead = nullptr, *next = nullptr;
    Thing *object = nullptr;
};
inline Part::Part() : FakeObject(nullptr)
{
    static const SlotTable<12> slots{CountedRef(1), CountedRef(2), On(6, [](Part *self) { return self->lead; }), On(7, [](Part *self) { return self->next; }),
                                     On(11, [](Part *self) { return self->object; })};
    table = slots.slots;
}

// An object on the lot.
struct Thing : FakeObject {
    Thing();
    int16_t id = 0;
    uint32_t flags = 0;
    std::map<uint32_t, int16_t> attributes;
    int32_t position[2] = {}; // 16.16
    int16_t level = 1;
    int32_t facing = 0;
    uint8_t tile[3] = {}; // y, x, level from 1
    bool forwards = false, knowsTiles = false;
    Part *part = nullptr;
    // What PlanRoute finds.
    bool route = true;
    float found[2] = {};
    int32_t foundLevel = 0, foundFacing = 0;
    // What ExpandStringTokens does.
    const char *expanded = nullptr;
    void *person = nullptr;
};
inline Thing::Thing() : FakeObject(nullptr)
{
    static const SlotTable<264> slots{
        On(0, [](Thing *self, uint32_t iid, void **out) {
            Log("%d.QueryInterface(%x)", self->id, iid);
            if (!self->part) return Junk8(false);
            ++self->part->count;
            *out = self->part;
            return Junk8(true);
        }),
        CountedRef(1), CountedRef(2), On(13, [](Thing *self, uint32_t index) { return Junk16(self->attributes[index]); }),
        On(25, [](Thing *self, uint32_t mask) { return Junk8((self->flags & mask) != 0); }), On(33, [](Thing *self) { return self->position; }),
        On(36, [](Thing *self) { return Junk16(self->level); }), On(43, [](Thing *self) { return self->facing; }), On(47, [](Thing *self) { return Junk16(self->id); }),
        On(101, [](Thing *self, uint8_t *out) { return std::copy_n(self->tile, 3, out), out; }), On(104, [](Thing *self) { return Junk8(self->forwards); }),
        On(107, [](Thing *self) { return Junk8(self->knowsTiles); }),
        On(170, [](Thing *self, int32_t *facing, uint32_t flag) { Log("%d.SetFacing(%d, %u)", self->id, *facing, flag); }),
        On(171, [](Thing *self, nTSWorld::WorldPoint *point, float height, uint32_t flags) {
            Log("%d.SetPosition(%g %g %d, %g, %u)", self->id, point->x, point->y, point->level, height, flags);
        }),
        On(186, [](Thing *self, const TSObjectRouteRequest *r, nTSWorld::WorldPoint *out, int32_t *outFacing) {
            // (what *outFacing held is not logged: the original has not set it)
            Log("%d.PlanRoute(%u: %x %x %d; %d; %u %u %u %u %u %u; %d; %d %d %x) from %g %g %d", self->id, r->mHasOrigin, r->mX, r->mY, r->mLevel, r->mDirection,
                r->mSameRoom, r->mAvoidOccupied, r->mAvoidWalls, r->mRespectByteTiles, r->mClearAttr2aBit8, r->mUseMargin, r->mApproachRotation, r->mDestObjectId,
                r->mDestFacingNotch, r->mAllowedDirectionsMask, out->x, out->y, out->level);
            *out = {self->found[0], self->found[1], self->foundLevel};
            *outFacing = self->foundFacing;
            return Junk8(self->route);
        }),
        On(215, [](Thing *self) { Log("%d.BeginPlacementChange", self->id); }), On(216, [](Thing *self) { Log("%d.EndPlacementChange", self->id); }),
        On(262, [](Thing *self, cIGZString *text, int32_t stackObjectId, FakeObject *frame, int16_t *outPair, void **outPerson) {
            Log("%d.ExpandStringTokens('%s', %d, frame %d, %d) into %d", self->id, text->ToChar(), stackObjectId & 0xffff, frame->count, outPair != nullptr,
                *outPerson != nullptr);
            if (self->expanded) text->FromChar(self->expanded);
            *outPerson = self->person;
        })};
    table = slots.slots;
}

// Keeps the messages it is given, as a queue does; Check tells whether it was then the only one.
class MessageServer : FakeObject {
public:
    explicit MessageServer(difftest::Context &ctx) : FakeObject(nullptr), mCell(ctx, 0x10f519c, this)
    {
        static const SlotTable<12> slots{On(3, [](MessageServer *self, cIGZMessage2Standard *message) { return self->Take("send", message, 0); }),
                                         On(4, [](MessageServer *self, cIGZMessage2Standard *message, uint32_t urgent) {
                                             return self->Take("post", message, urgent & 0xff); // 0xc67674 has a byte (cmp byte ptr)
                                         })};
        table = slots.slots;
    }
    ~MessageServer()
    {
        for (cIGZMessage2Standard *message : mMessages) Log("message released: %u", message->Release());
    }
    bool answer = true;

private:
    uint32_t Take(const char *how, cIGZMessage2Standard *message, uint32_t urgent)
    {
        Log("%s %x (%u): %d %x, %d %x, %d %x", how, message->GetType(), urgent, message->HasData1(), message->GetData1(), message->HasData2(), message->GetData2(),
            message->HasData3(), message->GetData3());
        message->AddRef();
        mMessages.push_back(message);
        return Junk8(answer);
    }
    // The blocks of messages come from the game's heap (0x1c03b7 is a jump to 0x1be3b0), which is not there: from the test's instead.
    static void *__cdecl Allocate(uint32_t size) { return ::operator new(size); }
    static void __cdecl Free(void *block) { ::operator delete(block); }
    shape::StandIn mAllocate{0x1be3b0u, &RZMemory::Malloc, &Allocate};
    shape::StandIn mFree{0x1be3a1u, &RZMemory::Free, &Free};
    std::vector<cIGZMessage2Standard *> mMessages;
    Cell mCell;
};

// The simulator's globals: the objects of the lot and the definitions.
class Globals {
public:
    explicit Globals(difftest::Context &ctx) : mCell(ctx, 0x10cc288, &mGlobals)
    {
        static const SlotTable<40> globals{On(24, [](View *self) { return &self->owner.mDefinitions; }), On(26, [](View *self) { return &self->owner.mObjects; })};
        static const SlotTable<30> definitions{On(14, [](View *self, uint32_t guid) { return Find(self->owner.mDefinitionByGuid, guid); })};
        static const SlotTable<60> objects{On(29, [](View *self, int32_t id) { return Find(self->owner.mThingById, id); }),
                                           On(30, [](View *self, int32_t id) { return Find(self->owner.mThingById, id); }),
                                           On(39, [](View *self) { return self->owner.selected; })};
        mGlobals.table = globals.slots;
        mDefinitions.table = definitions.slots;
        mObjects.table = objects.slots;
    }
    Thing &AddThing(int32_t id)
    {
        auto &thing = mThingById[id] = std::make_unique<Thing>();
        thing->id = int16_t(id);
        return *thing;
    }
    luatown::Selector &AddDefinition(uint32_t guid)
    {
        auto &definition = mDefinitionByGuid[guid] = std::make_unique<luatown::Selector>();
        definition->guid = guid;
        return *definition;
    }
    void LogHeld() const
    {
        const difftest::NotCounted quiet;
        for (const auto &[id, thing] : mThingById) {
            if (thing->count != 0) Log("object %d is held %d times", id, thing->count);
            if (thing->part && thing->part->count != 0) Log("part of %d is held %d times", id, thing->part->count);
        }
    }
    luatown::Person *selected = nullptr;

private:
    struct View : FakeObject {
        explicit View(Globals &owner) : FakeObject(nullptr), owner(owner) {}
        Globals &owner;
    };
    template <class Key, class T> static T *Find(const std::map<Key, std::unique_ptr<T>> &in, Key id)
    {
        const auto found = in.find(id);
        return found != in.end() ? found->second.get() : nullptr;
    }
    View mGlobals{*this}, mDefinitions{*this}, mObjects{*this};
    std::map<int32_t, std::unique_ptr<Thing>> mThingById;
    std::map<uint32_t, std::unique_ptr<luatown::Selector>> mDefinitionByGuid;
    Cell mCell;
};

// An interpreter with the simulator's library (as luatown::ScriptRunner, with the context for the test to fill).
class Scripts {
public:
    explicit Scripts(Globals &globals) : mGlobals(globals)
    {
        using RegisterFn = bool(__cdecl *)(cIGZLua5Thread *);
        mLua.emplace();
        const size_t before = gLog.size();
        OfSide<RegisterFn>(0x56e280, &nTSSimulatorLua::RegisterSimulatorLibrary)(mLua->main);
        {
            const difftest::NotCounted quiet; // (as ScriptRunner: how often making a library sets the precision)
            gLog.erase(std::remove_if(gLog.begin() + before, gLog.end(), [](const std::string &line) { return line.rfind("precision ", 0) == 0; }), gLog.end());
        }
        mLua->main->SetUserData(&context);
        Run("function show(t) for k = 0, 9 do if type(t[k]) == 'table' then log(k) show(t[k]) elseif t[k] ~= nil then log(k, t[k]) end end end");
    }
    ~Scripts()
    {
        context = {};
        mLua.reset();
        mGlobals.LogHeld();
    }
    void Run(const char *script)
    {
        Log("> %s", script);
        mLua->Run(script);
        if (context.errorCode != 0) Log("code %x", context.errorCode);
        context.errorCode = 0;
    }
    void NoContext() { mLua->main->SetUserData(nullptr); }

    nTSSimulatorLua::ScriptContext context;

private:
    Globals &mGlobals;
    std::optional<Interpreter> mLua;
};

} // namespace lualibrary
