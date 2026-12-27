#pragma once
// The two terrain tools (src/ts/cTSUserToolTerrainSculpt.h, src/ts/cTSUserToolTerrainPaint.h) in the world of
// tests/user_tool_terrain_fx.h: made and destroyed by their own side's code, and called through their own tables.
//
// The undo manager is a fake that makes the asking side's own records and holds the ones that are pushed. Stand-ins on both
// sides, which log what they are asked: the base's Init (it looks for services), the cursor's effect, the message ids'
// (un)subscribing, and the loading of a brush's image. Tooltips are logged where they leave the tool, in its table.
#include "user_tool_terrain_fx.h"

#include "gz/cGZTimerService.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSProductPatternTerrain.h"
#include "ts/cTSUserToolGroundCursor.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include <new>

namespace terraintoolfx {

using namespace terrainfx;

constexpr uint32_t kTimerServiceId = 0x68e9565a, kWorldServiceId = 0x4a037ee3, kWorldIid = 0x49ff7d6f;
constexpr uint32_t kMsgBrushSize = 0x4c86bd75, kMsgProductRemoved = 0x0ec2b981;
constexpr uint32_t kMessageIid = cIGZMessage2Standard::kIid;

struct ToolWorld {
    Plain framework, timer, variant, message;
    uint32_t now;
    const char *argument; // what the variant names
    bool noImage;         // a brush's image is not found
    std::vector<cTSUserToolUndoable *> pushed; // held by the undo manager
    void *(*makeRecord)(uint32_t classId);
    void (*logRecord)(cTSUserToolUndoable *record);
    const void *face; // the tool's
    uint64_t pushes;  // over the whole test
};
inline ToolWorld gToolWorld;
inline ToolWorld &V() { return gToolWorld; }

struct ToolTables {
    Table framework, timer, variant, message, undoManager = T().undoManager, window = T().window;
    ToolTables()
    {
        framework.On(5, [](Plain *, void *, uint32_t service, uint32_t iid, void **out) -> uint32_t {
            if (service == kTimerServiceId && iid == cIGZTimerService::kIid) {
                V().timer.count.Add();
                *out = &V().timer;
                return fuzz::DirtyBool(true);
            }
            if (service == kWorldServiceId && iid == kWorldIid) {
                W().worldDb.count.Add();
                *out = &W().worldDb;
                return fuzz::DirtyBool(true);
            }
            return fuzz::DirtyBool(false);
        });
        Refs(timer).On(3, [](Plain *, void *) -> uint32_t { return V().now; });
        variant.On(53, [](Plain *, void *, const char **out) -> uint32_t {
            *out = V().argument;
            return fuzz::DirtyBool(true);
        });
        // A message of another kind.
        message.On(0, [](Plain *, void *, uint32_t iid, void **) -> uint32_t {
            Log("the message is asked for %#x", iid);
            return fuzz::DirtyBool(false);
        });
        window.On(45, [](Plain *, void *, int32_t amount) -> void { Log("cost %d floats up", amount); });
        undoManager
            .On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
                Log("record of class %#x for %s", classId, Name(*out).c_str());
                auto *const record = static_cast<cTSUserToolUndoable *>(V().makeRecord(classId));
                record->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb); // as its Init does
                record->mRefCount = 1;
                *out = record;
            })
            .On(4, [](Plain *, void *, cTSUserToolUndoable *record) -> void {
                Log("pushed a record with count %u", record->mRefCount);
                V().logRecord(record);
                ++record->mRefCount;
                ++V().pushes;
                V().pushed.push_back(record);
            });
    }
};

// ---- stand-ins ----

inline bool __fastcall StandInit(cTSUserToolBuyBuild *self, void *, uint32_t argument)
{
    Log("base init %s", Name(reinterpret_cast<const void *>(argument)).c_str());
    self->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
    W().worldDb.count.Add();
    self->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
    return true;
}
inline void __fastcall StandReplaceCursor(cTSUserToolGroundCursor *, void *, const char *name) { Log("cursor %s", name); }
inline void __fastcall StandScaleCursor(cTSUserToolGroundCursor *, void *, float scale) { Log("cursor scale %08x", Bits(scale)); }
inline void __fastcall StandPlaceCursor(cTSUserToolGroundCursor *, void *, const GroundCursorPos *position)
{
    Log("cursor at %s", Words(position, 3).c_str());
}
inline void LogIds(const char *what, const MessageIdSet *ids, const void *target, const void *server)
{
    Log("%s the tool's messages %d, server %s", what, target == V().face, Name(server).c_str());
    for (const uint32_t id : *ids) Log("  %#x", id);
}
inline void __fastcall StandAddNotifications(MessageIdSet *ids, void *, const void *target, const void *server)
{
    LogIds("wants", ids, target, server);
}
inline void __fastcall StandRemoveNotifications(MessageIdSet *ids, void *, const void *target, const void *server)
{
    LogIds("drops", ids, target, server);
}
inline bool __cdecl StandLoadImage(uint32_t instance, cIGZBuffer **image, uint32_t flags)
{
    Log("load image %#x over %s, %u", instance, Name(*image).c_str(), flags);
    if (V().noImage) return false;
    G().mask.count.Add();
    *image = AsBuffer(G().mask);
    return true;
}

struct ToolServices {
    TerrainServices terrain;
    shape::StandIn init{0x78e15f, InitCode(), &StandInit};
    shape::StandIn replaceCursor{0x79ba03, &cTSUserToolGroundCursor::ReplaceCursorEffect, &StandReplaceCursor};
    shape::StandIn scaleCursor{0x79ba13, &cTSUserToolGroundCursor::SetCursorEffectScale, &StandScaleCursor};
    shape::StandIn placeCursor{0x79b957, &cTSUserToolGroundCursor::PlaceCursorEffect, &StandPlaceCursor};
    shape::StandIn addNotifications{0x1c0458, &MessageIdSet::AddNotifications, &StandAddNotifications};
    shape::StandIn removeNotifications{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemoveNotifications};

    // So that it does not grow during a run, whose blocks are counted.
    ToolServices() { gToolWorld.pushed.reserve(256); }

    void Reset(Rng &rng)
    {
        terrain.Reset(rng);
        static ToolTables tables;
        ToolWorld &v = gToolWorld;
        Place(v.framework, tables.framework, "framework");
        Place(v.timer, tables.timer, "timer");
        Place(v.variant, tables.variant, "variant");
        Place(v.message, tables.message, "othermessage");
        gWorld.undoManager.vt = tables.undoManager.Slots();
        gWorld.window.vt = tables.window.Slots();
        v.now = 1000 + rng.Below(1000);
        if (rng.Chance(60)) {
            // An empty lot, on which most corners may be moved.
            Floors &f = gFloors;
            f.corners = f.inside = ~0u;
            f.locked = f.floors = f.awnings = f.structures = f.blocking = f.sunken = f.roads = 0;
            f.walls = f.wallVertices = 0;
            gWorld.tileObjects = 0;
            S().constrains = rng.Chance(30);
        }
        v.noImage = rng.Chance(8);
        // CompareSides puts the cells back.
        *GameAddress<const void *>(0x10c9378) = &v.framework;
        *GameAddress<const void *>(0x10f51b4) = rng.Chance(8) ? nullptr : &gWorld.sound;
    }

private:
    static void *InitCode()
    {
        static const cTSUserToolBuyBuild probe;
        void **table;
        std::memcpy(&table, &probe, sizeof(table));
        return shape::VirtualMemberCode(&cTSUserToolBuyBuild::Init, table);
    }
};

// ---- the tool ----

constexpr size_t kFace = 0x64;
constexpr int kToolSlots = 63;

// A tool of the current side's, at the same address on both. The game knows it by its second face, whose table has the
// tooltips replaced; the brush's face keeps its own.
template <class Tool> class MadeTool {
public:
    MadeTool(difftest::Context &ctx, uint32_t constructor, uint32_t destructor)
        : mDestroy(ctx.Original<void(__thiscall *)(void *)>(destructor))
    {
        std::memset(sBytes, 0xcd, sizeof(sBytes));
        void *const made = gSide ? ::new (sBytes) Tool : ctx.Original<void *(__thiscall *)(void *)>(constructor)(sBytes);
        if (made != sBytes) Log("the constructor returned another block");
        gToolWorld.face = sBytes + kFace;
        gNames[sBytes + kFace] = "face";
        std::memcpy(&mTable, sBytes + kFace, sizeof(mTable));
        std::memcpy(mCopy, mTable, sizeof(mCopy));
        SetTable(mCopy);
        Replace(19, [](void *, void *, const void *text, const float *at, uint32_t duration, int32_t style, const char *title,
                       uint32_t icon) -> void {
            Log("tooltip %s at %s: %#x %d %s %u", Name(text).c_str(), Words(at, 3).c_str(), duration, style,
                Name(title).c_str(), icon);
        });
        Replace(22, [](void *, void *) -> void { Log("no tooltips"); });
        Replace(54, [](void *, void *, uint32_t atCenter) -> void { Log("error tooltip %u", atCenter & 0xff); });
        GiveWindow();
    }
    ~MadeTool()
    {
        SetTable(mTable);
        if (gSide) Get()->Tool::~Tool();
        else mDestroy(sBytes);
        for (cTSUserToolUndoable *const record : gToolWorld.pushed) record->Release();
        gToolWorld.pushed.clear();
    }
    MadeTool(const MadeTool &) = delete;
    MadeTool &operator=(const MadeTool &) = delete;

    Tool *Get() { return reinterpret_cast<Tool *>(sBytes); }
    Tool *operator->() { return Get(); }

    // The game gives every tool the window before its Init; the base's Shutdown lets go of it.
    void GiveWindow()
    {
        if (Get()->mSceneGraphWin) return;
        W().window.count.Add();
        Get()->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
    }
    template <class R, class... A> R Slot(int slot, A... arguments)
    {
        void **table;
        std::memcpy(&table, sBytes + kFace, sizeof(table));
        return reinterpret_cast<R(__thiscall *)(void *, A...)>(table[slot])(sBytes + kFace, arguments...);
    }
    template <class L> void Replace(int slot, L lambda) { mCopy[slot] = CodeOf(lambda, &L::operator()); }

private:
    void SetTable(void **table) { std::memcpy(sBytes + kFace, &table, sizeof(table)); }
    template <class L, class R, class... A> static void *CodeOf(L lambda, R (L::*)(A...) const)
    {
        R(__fastcall *const code)(A...) = lambda;
        return reinterpret_cast<void *>(code);
    }

    alignas(8) static inline uint8_t sBytes[sizeof(Tool)];
    void(__thiscall *mDestroy)(void *);
    void **mTable;
    void *mCopy[kToolSlots];
};

// The tool's factory gives the second face; the deleting destructor there (slot 16) frees the whole object.
template <class Tool, class LogTool> void CompareCreate(difftest::Context &ctx, uint32_t rva, LogTool logTool)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(rva);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const face = gSide ? Tool::Create() : create();
        auto *const tool = reinterpret_cast<Tool *>(static_cast<uint8_t *>(face) - kFace);
        Log("tables %d %d", HasTable(tool, 0, Tool::kVTable), HasTable(tool, kFace, Tool::kToolVTable));
        logTool(tool);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(face);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(face, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
// The deleting destructor, through the brush's face or the tool's (a thunk).
enum class Through { Brush, Tool };
template <class Tool> void CompareDeletingDestructor(difftest::Context &ctx, uint32_t createRva, Through through)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(createRva);
    shape::DeleteRecorder deletes;
    CompareSides(ctx, 4, 100, [&](Rng &rng) {
        auto *const face = static_cast<uint8_t *>(gSide ? static_cast<void *>(Tool::Create()) : create());
        uint8_t *const whole = face - kFace;
        const bool throughBrush = through == Through::Brush;
        uint8_t *const object = throughBrush ? whole : face;
        void **table;
        std::memcpy(&table, object, sizeof(table));
        const uint32_t flags = rng.Below(4);
        deletes.Begin();
        const void *const result =
            reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[throughBrush ? 0 : 16])(object, flags);
        deletes.End();
        Log("flags %u returns the block %d", flags, result == whole);
        bool freed = false;
        for (int i = 0; i < deletes.Count(); ++i) {
            if (deletes.At(i).block != whole) continue;
            freed = true;
            Log("frees %u bytes", deletes.At(i).size);
        }
        Log("%d blocks freed", deletes.Count());
        deletes.Release();
        if (!freed) ::operator delete(whole, sizeof(Tool));
    });
}

inline GroundCursorPos AnyPosition(Rng &rng, uint32_t offLevel)
{
    const auto place = [&rng](int32_t from, int32_t to) {
        const float part = float(rng.Below(4)) * 0.0625f;
        // Now and then past the lot's edge.
        return part + (rng.Chance(75) ? rng.Quarter(from, 4 * uint32_t(to - from + 1)) : rng.Quarter(-1, 48));
    };
    const float x = place(F().minX, W().maxX), y = place(F().minY, W().maxY);
    return {x, y, rng.Chance(offLevel) ? 1 : 0};
}

// Hands the tool a standard message, with the word or the object in it.
template <class Tool> void SendMessage(MadeTool<Tool> &tool, uint32_t type, uint32_t word, cIGZUnknown *object)
{
    cRZMessage2Standard message;
    message.AddRef();
    message.SetType(type);
    message.SetData1(word);
    if (object) message.SetIGZUnknown(object);
    Log("message %#x with %u: %d", type, word,
        tool.template Slot<bool>(3, reinterpret_cast<uint32_t>(static_cast<cIGZMessage2Standard *>(&message))));
}
template <class Tool> void SendOtherMessage(MadeTool<Tool> &tool)
{
    Log("other message: %d", tool.template Slot<bool>(3, reinterpret_cast<uint32_t>(&gToolWorld.message)));
}

} // namespace terraintoolfx
