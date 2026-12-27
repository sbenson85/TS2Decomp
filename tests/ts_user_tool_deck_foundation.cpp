// Differential tests for the tool that builds and removes decks, foundations, pools and stages
// (src/ts/cTSUserToolDeckFoundation.h, vtable 0xde9f30): its life, its slots, the drag and the preview. Its rules are in
// tests/ts_user_tool_deck_foundation_rules.cpp.
//
// A tool is built, called through its own table and destroyed by its own side's code. The preview's shape and node, the
// floors, the toolbar and the records are fakes; what is done to them is logged, and what builds and removes a deck.
//
// Narrowings (docs/verification.md):
// 0x697ae2 narrowed: the area's two corners are on one level: 0x696e62 gives them the drag's (0x697062), or a pool the
//   cursor's (0x697094). The original takes a rectangle's level from the first corner alone (0x697c0d).
// 0x696e62 narrowed: the lot's bottom is never a negative zero, which the original turns into a positive one by adding an
//   offset of nothing (0x6972bd). The preview's box is the same.
#include "ts_user_tool_deck_foundation_fx.h"

#include "rz/StaticGetters.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "ts/UserToolBuyBuildHelpers.h"

#include <cstdint>
#include <cstring>
#include <string>

using namespace deckfx;

namespace {

constexpr uint32_t kTrials = 1500;
constexpr int kToolSlots = 63;
constexpr int kFloors = 12, kLowestFloor = -4;

const void *OwnVTable()
{
    static const DeckTool probe;
    const void *table;
    std::memcpy(&table, &probe, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {{"cTSUserToolDeckFoundation", DeckTool::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

// The mesh builder: its own interface, and the one of the geometry node's parts as a virtual base.
struct FakeMesh {
    void **vt;
    const int32_t *bases;
    Plain part;
};

struct Preview {
    Plain com, shape, node, geometry, floors, floor[kFloors], toolbar, catalog, product, variant;
    FakeMesh mesh;
    uint32_t parts; // the shape's
    int32_t toolbarLevel;
    bool noFloors, noFloor;
    uint32_t productId, kind, variantNumber, wallStyle, supports[2], layout;
    int32_t spacing;
};
Preview gPreview;

std::string TileWords(const void *tile)
{
    uint8_t quarters;
    std::memcpy(&quarters, static_cast<const uint8_t *>(tile) + 12, 1);
    return Words(tile, 3) + " " + std::to_string(quarters);
}

struct PreviewTables {
    Table com, shape, node, geometry, mesh, meshPart, floors, floor, toolbar, catalog, product, variant, sceneSystem,
        sceneManager, window, globals;

    PreviewTables()
        : sceneSystem(T().sceneSystem), sceneManager(T().sceneManager), window(T().window), globals(SiteT().globals)
    {
        com.On(3, [](Plain *, void *, uint32_t classId, uint32_t iid, void **out) -> uint32_t {
            Log("new %#x %#x", classId, iid);
            Preview &p = gPreview;
            switch (classId) {
            case 0xfc6eb1f7: p.shape.count.Add(), *out = &p.shape; break;
            case 0x65245517: p.node.count.Add(), *out = &p.node; break;
            case 0x7ba3838c: p.geometry.count.Add(), *out = &p.geometry; break;
            case 0x9bffc10d: p.mesh.part.count.Add(), *out = &p.mesh; break;
            default: Die("com", std::to_string(classId).c_str());
            }
            return 1;
        });
        Refs(shape)
            .On(41, [](Plain *, void *, Plain *part, int32_t lod) -> uint32_t {
                Log("shape gets %s at %d", Name(part).c_str(), lod);
                return ++gPreview.parts;
            })
            .On(42, [](Plain *, void *, int32_t lod) -> uint32_t {
                Log("shape loses its part at %d", lod);
                return --gPreview.parts;
            })
            .On(52, [](Plain *, void *, nGZSceneGraph::cShapeLodInfo *out) -> void * {
                std::memset(out, 0xee, sizeof(*out));
                out->mPartCount = gPreview.parts;
                return out;
            });
        Refs(node)
            .On(94, [](Plain *, void *, Plain *added) -> void { Log("node gets %s", Name(added).c_str()); })
            .On(95, [](Plain *, void *, Plain *removed) -> void { Log("node loses %s", Name(removed).c_str()); });
        Refs(geometry).On(32, [](Plain *, void *, void *part) -> void { Log("geometry gets %s", Name(part).c_str()); });
        Refs(meshPart);
        mesh.On(0, [](FakeMesh *, void *, uint32_t keep) -> void { Log("mesh reset %u", keep & 0xff); })
            .On(1, [](FakeMesh *, void *) -> void { Log("mesh finished"); })
            .On(9, [](FakeMesh *, void *, const float *at) -> void { Log("position %s", Words(at, 3).c_str()); })
            .On(10, [](FakeMesh *, void *, const float *normal) -> void { Log("normal %s", Words(normal, 3).c_str()); })
            .On(27, [](FakeMesh *, void *, const char *name) -> void { Log("group %s", name); })
            .On(28, [](FakeMesh *, void *) -> void { Log("group marked"); })
            .On(29, [](FakeMesh *, void *) -> void { Log("group done"); })
            .On(30, [](FakeMesh *, void *, uint32_t count, const uint32_t *indices, int32_t offset) -> void {
                Log("positions %s from %d", Words(indices, int(count)).c_str(), offset);
            })
            .On(36, [](FakeMesh *, void *, uint32_t index) -> void { Log("normal of number %u", index); });

        floors
            .On(14, [](Plain *, void *, const WorldTile *tile, void *object) -> void {
                Log("refresh %s %s", TileWords(tile).c_str(), Name(object).c_str());
                Saw("a tile got its look back");
            })
            .On(19, [](Plain *, void *, int32_t level) -> void * {
                if (level < kLowestFloor || level >= kLowestFloor + kFloors) Die("floor", std::to_string(level).c_str());
                return gPreview.noFloor ? nullptr : &gPreview.floor[level - kLowestFloor];
            });
        floor
            .On(7, [](Plain *self, void *, const char *material, const WorldTile *tile, uint32_t rotation, uint32_t pool) -> void {
                Log("%s shows %s at %s %u %u", Name(self).c_str(), material, TileWords(tile).c_str(), rotation & 0xffff,
                    pool & 0xff);
                Saw("a tile was coloured");
            })
            .On(11, [](Plain *self, void *, uint32_t thick, uint32_t deferred) -> void {
                Log("%s thick %u deferred %u", Name(self).c_str(), thick & 0xff, deferred & 0xff);
            });

        toolbar.On(26, [](Plain *, void *) -> int32_t { return gPreview.toolbarLevel; })
            .On(27, [](Plain *, void *, int32_t level) -> void {
                Log("toolbar level %d", level);
                Saw("the toolbar went up");
                gPreview.toolbarLevel = level;
            });

        catalog.On(38, [](Plain *, void *, uint32_t id) -> void * {
            if (id != gPreview.productId) Die("catalogue", std::to_string(id).c_str());
            return &gPreview.product;
        });
        product.On(12, [](Plain *, void *) -> uint32_t { return gPreview.kind; })
            .On(13, [](Plain *, void *) -> uint32_t { return gPreview.kind; }) // the deck of the kind's number
            .On(14, [](Plain *, void *) -> uint32_t { return gPreview.wallStyle; })
            .On(15, [](Plain *, void *) -> const char * { return "the pattern"; })
            .On(17, [](Plain *, void *) -> uint32_t { return gPreview.supports[0]; })
            .On(19, [](Plain *, void *) -> uint32_t { return gPreview.supports[1]; })
            .On(20, [](Plain *, void *) -> int32_t { return gPreview.spacing; })
            .On(21, [](Plain *, void *) -> uint32_t { return gPreview.layout; })
            .On(22, [](Plain *, void *) -> uint32_t { return gPreview.variantNumber; });
        variant.On(78, [](Plain *, void *) -> void * { return &gPreview.productId; });
        globals.On(16, [](Plain *, void *) -> void * { return &gPreview.catalog; });

        sceneSystem.On(38, [](Plain *, void *) -> void * { return gPreview.noFloors ? nullptr : &gPreview.floors; })
            // The terrain: the original asks for it (0x697ba8) and leaves the answer.
            .On(39, [](Plain *, void *) -> void * { return nullptr; });
        sceneManager.On(9, [](Plain *, void *, Plain *removed) -> void { Log("scene loses %s", Name(removed).c_str()); });
        window
            .On(38, [](Plain *, void *, int32_t cost, uint32_t flags) -> void {
                Log("cost %d flags %u", cost, flags & 0xff);
                Saw(flags & 0xff ? "too dear" : "affordable");
            })
            .On(39, [](Plain *, void *) -> void { Log("cost hidden"); })
            .On(41, [](Plain *, void *, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t diagonal) -> void {
                Log("dimensions %d %d %d %d %u", x1, y1, x2, y2, diagonal & 0xff);
            })
            .On(42, [](Plain *, void *) -> void { Log("dimensions hidden"); });
    }
};
PreviewTables &PreviewT()
{
    static PreviewTables tables;
    return tables;
}

// ---- what the tool calls that is not under test ----

using Cursor = cTSUserToolGroundCursor;
// For the table of the tool's base, which is not one that is made by itself.
struct BaseProbe final : Cursor {
    uint32_t UnidentifiedSlot15() override { return 0; }
};
template <class Member> void *BaseCode(Member member)
{
    static const BaseProbe probe;
    void **table;
    std::memcpy(&table, static_cast<const void *>(&probe), sizeof(table));
    return shape::VirtualMemberCode(member, table);
}

struct ToolStands {
    static cIGZCOM *__cdecl Com() { return reinterpret_cast<cIGZCOM *>(&gPreview.com); }
    static bool __fastcall Shutdown(void *, void *)
    {
        Log("base shut down");
        return Mix({50}) % 2 != 0;
    }
    static void __fastcall Activate(void *, void *) { Log("base activated"); }
    static void __fastcall Deactivate(void *, void *) { Log("base deactivated"); }
    static void __fastcall ReplaceEffect(void *, void *, const char *name) { Log("cursor effect %s", name); }
    static void __fastcall PlaceEffect(void *, void *, const GroundCursorPos *at) { Log("cursor at %s", Words(at, 3).c_str()); }
    static void __cdecl ShowErrors(cTSUserToolBuyBuild *, const SnapState *state, uint32_t flag)
    {
        LogReports("shown", *state);
        Log("  %u", flag);
    }
    static void __fastcall ShowErrorsOriginal(cTSUserToolBuyBuild *self, void *, const SnapState *state, uint32_t flag)
    {
        ShowErrors(self, state, flag);
    }
    static bool __cdecl Build(uint32_t product, const TileCoord *from, const TileCoord *to, float elevation,
                              cTSUserToolUndoableDeckFoundation *record)
    {
        Log("build %u %s to %s at %08x with %s", product, Words(from, 3).c_str(), Words(to, 3).c_str(), Bits(elevation),
            Name(record).c_str());
        Saw("built");
        return Mix({51}) % 2 != 0;
    }
    static bool __cdecl Remove(uint32_t product, const TileCoord *from, const TileCoord *to, float elevation,
                               cTSUserToolUndoableDeckFoundation *record, SnapState *report)
    {
        Log("remove %u %s to %s at %08x with %s", product, Words(from, 3).c_str(), Words(to, 3).c_str(), Bits(elevation),
            Name(record).c_str());
        LogReports("  fresh", *report);
        Saw("removed");
        return Mix({52}) % 2 != 0;
    }
    static int32_t __stdcall Price(const uint32_t *deckId, bool resale)
    {
        return *deckId == kNoDeck ? 0 : int32_t(Mix({53, *deckId}) % 90 / (resale ? 2 : 1));
    }
    static nGZSceneGraph::cIGeometryNode **__cdecl BoxMesh(nGZSceneGraph::cIGeometryNode **out, const float *low,
                                                           const float *high)
    {
        Log("box %s to %s", Words(low, 3).c_str(), Words(high, 3).c_str());
        gPreview.geometry.count.Add();
        *out = reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(&gPreview.geometry);
        return out;
    }
    static void __cdecl BindItems(const char *name, cIGZUnknown *builder, cIGZUnknown *part)
    {
        Log("%s for %s in %s", name, Name(builder).c_str(), Name(part).c_str());
        Saw(std::strstr(name, "Not") ? "a faulty box" : "a fine box");
    }
};

// A patch of the original's code only, where ours is a function with a different calling convention.
struct ToolServices : SiteServices {
    recordfx::Cell toolbar{0x10cc28c, &gPreview.toolbar};
    // The sounds' keys; the game's static initialisers do not run here.
    recordfx::Cell deckDown{0x10de5ec, reinterpret_cast<void *>(uintptr_t(0x51))};
    recordfx::Cell deckUp{0x10de5f0, reinterpret_cast<void *>(uintptr_t(0x52))};
    recordfx::Cell deckSection{0x10de5f4, reinterpret_cast<void *>(uintptr_t(0x53))};
    recordfx::Cell poolDown{0x10de608, reinterpret_cast<void *>(uintptr_t(0x54))};
    recordfx::Cell poolUp{0x10de60c, reinterpret_cast<void *>(uintptr_t(0x55))};
    shape::StandIn com{0x1ae18d, &GZCOM, &ToolStands::Com};
    shape::StandIn init{0x78e15f, BaseCode(&cTSUserToolBuyBuild::Init), &StandInit};
    shape::StandIn shutdown{0x79ba72, BaseCode(&Cursor::Shutdown), &ToolStands::Shutdown};
    shape::StandIn activate{0x78eb3c, BaseCode(&cTSUserToolGroundBased::OnActivateTool), &ToolStands::Activate};
    shape::StandIn deactivate{0x78eb4b, BaseCode(&cTSUserToolGroundBased::OnDeactivateTool), &ToolStands::Deactivate};
    shape::StandIn replaceEffect{0x79ba03, &Cursor::ReplaceCursorEffect, &ToolStands::ReplaceEffect};
    shape::StandIn placeEffect{0x79b957, &Cursor::PlaceCursorEffect, &ToolStands::PlaceEffect};
    shape::CodePatch showErrors{GameAddress<void>(0x78e94f), &ToolStands::ShowErrorsOriginal};
    shape::CodePatch showErrorsOurs{&UserToolBuyBuildHelpers::ShowSnapErrors, &ToolStands::ShowErrors};
    shape::StandIn build{0x79f4b8, &deckfoundation::BuildDeck, &ToolStands::Build};
    shape::StandIn remove{0x79f674, &deckfoundation::RemoveDeck, &ToolStands::Remove};
    shape::StandIn price{0x6bc7c0, &cTSUserToolUndoableDeckFoundation::PriceOf, &ToolStands::Price};
    shape::StandIn boxMesh{0xaef5b0, &nGZSceneGraph::MakeBoxMesh, &ToolStands::BoxMesh};
    shape::StandIn bindItems{0xaed340, &nGZSceneGraph::BindNamedBuilderItems, &ToolStands::BindItems};
};

// ---- the tool in its world ----

void ResetPreview(Rng &rng)
{
    static const int32_t bases[] = {-4, int32_t(offsetof(FakeMesh, part)) - 4};
    Preview &p = gPreview;
    PreviewTables &t = PreviewT();
    Place(p.com, t.com, "com");
    Place(p.shape, t.shape, "shape");
    Place(p.node, t.node, "shapenode");
    Place(p.geometry, t.geometry, "geometry");
    Place(p.mesh.part, t.meshPart, "mesh");
    p.mesh.vt = t.mesh.Slots();
    p.mesh.bases = bases;
    gNames[&p.mesh] = "mesh builder";
    Place(p.floors, t.floors, "floors");
    for (int i = 0; i < kFloors; ++i) Place(p.floor[i], t.floor, "floor", i);
    Place(p.toolbar, t.toolbar, "toolbar");
    Place(p.catalog, t.catalog, "catalogue");
    Place(p.product, t.product, "product");
    Place(p.variant, t.variant, "variant");
    W().sceneSystem.vt = t.sceneSystem.Slots();
    W().sceneManager.vt = t.sceneManager.Slots();
    W().window.vt = t.window.Slots();
    W().globals.vt = t.globals.Slots();
    p.parts = rng.Below(3);
    p.toolbarLevel = int32_t(rng.Below(5)) - 1;
    p.noFloors = p.noFloor = false;
    p.productId = rng.Next();
    p.kind = 1 + rng.Below(4);
    p.variantNumber = rng.Chance(95) ? rng.Below(2) : 2;
    p.wallStyle = 1 + rng.Below(5);
    p.supports[0] = rng.Next();
    p.supports[1] = rng.Next();
    p.spacing = int32_t(rng.Below(5));
    p.layout = rng.Below(16);
    *GameAddress<const void *>(0x10f51b4) = rng.Chance(90) ? &W().sound : nullptr;
}

enum Step { kInit = 4, kShutdown = 5, kSetMode = 11, kActivate = 38, kDeactivate = 49, kGiveUp = 50, kMove = 55, kDown, kUp, kDrag };

struct DragTool : MadeTool {
    DragTool(difftest::Context &ctx, Rng &rng) : MadeTool(ctx, rng)
    {
        ResetPreview(rng);
        Get()->mButtonDown = rng.Chance(50);
        Get()->mUnidentified4C = rng.Chance(10);
        Get()->mSuppressUndoCost = rng.Chance(15);
        Replace(22, kToolSlots, [](void *, void *) -> void { Log("tooltips gone"); });
        Replace(24, kToolSlots, [](void *, void *, const char *name, const float *at) -> void {
            Log("effect %s at %s", name, Words(at, 3).c_str());
        });
        Replace(53, kToolSlots, [](void *, void *, const void *record) -> void {
            Log("pushes %s", Name(record).c_str());
            Saw("a record was pushed");
        });
        Replace(54, kToolSlots, [](void *, void *, uint32_t atCenter) -> void { Log("error tooltip %u", atCenter & 0xff); });
    }
    // Ready for a drag, with one area done or under way.
    void Prepare(Rng &rng)
    {
        Run(rng, kInit);
        Run(rng, kActivate);
        DrawArea(rng);
        Get()->mTo.level = Get()->mFrom.level;
        Get()->mIsMarked = rng.Chance(80);
        Get()->mMayPlace = rng.Chance(50);
        Get()->mIsDragging = rng.Chance(50);
        Get()->mWantedMode = Mode(rng.Below(4));
        gLog.clear();
    }
    void Run(Rng &rng, Step step)
    {
        Log("step %d", step);
        GroundCursorPos at{rng.Quarter(2, 28), rng.Quarter(2, 28), rng.Chance(75) ? 0 : int32_t(rng.Below(4)) - 1};
        if (rng.Chance(50)) at.x = float(int32_t(at.x)), at.y = float(int32_t(at.y));
        // The same place again makes no sound.
        if (step == kDrag && rng.Chance(20)) at = {Get()->mLastCursor.x, Get()->mLastCursor.y, Get()->mLastCursor.level};
        const uint32_t word = rng.Next();
        switch (step) {
        case kInit: Log("answers %d", Slot<bool>(kInit, static_cast<void *>(&gPreview.variant))); break;
        case kShutdown: Log("answers %d", Slot<bool>(kShutdown)); break;
        // Only the low half of the number means anything.
        case kSetMode: Slot<void>(kSetMode, (word << 16) | (word >> 16) % 6); break;
        case kActivate:
        case kDeactivate:
        case kGiveUp: Slot<void>(step); break;
        default: Slot<void>(step, &at); break;
        }
        LogState();
    }
};

// Some of a tool's life, with the step in it.
void CompareStep(difftest::Context &ctx, Step step)
{
    static constexpr Step kSteps[] = {kSetMode, kMove, kDown, kDrag, kDrag, kUp, kGiveUp};
    const ToolServices services;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        DragTool tool(ctx, rng);
        const auto runAny = [&](uint32_t most) {
            for (uint32_t n = rng.Below(most + 1); n; --n) tool.Run(rng, rng.Pick(kSteps));
        };
        tool.Run(rng, kInit);
        tool.Run(rng, kActivate);
        if (step == kUp || step == kDrag) tool.Run(rng, kDown);
        if (step == kUp) tool.Run(rng, kDrag);
        else runAny(3);
        tool.Run(rng, step);
        if (step == kDeactivate) tool.Run(rng, kActivate);
        if (step != kShutdown) runAny(2);
        if (rng.Chance(70)) tool.Run(rng, kDeactivate);
        if (rng.Chance(70)) tool.Run(rng, kShutdown);
    });
}

// A member called on a tool that is ready for it: `body(rng, call, tool)`.
template <class Member, class Body>
void CompareToolMember(difftest::Context &ctx, uint32_t rva, Member ours, size_t outcomes, Body body)
{
    const ToolServices services;
    const auto original = Original(ctx, rva, ours);
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        DragTool tool(ctx, rng);
        tool.Prepare(rng);
        body(rng, [&](auto... arguments) {
            return gSide ? (tool.Get()->*ours)(arguments...) : original(tool.Get(), arguments...);
        }, tool);
        tool.LogState();
    });
}
void CompareToolMember(difftest::Context &ctx, uint32_t rva, void (DeckTool::*ours)(), size_t outcomes)
{
    CompareToolMember(ctx, rva, ours, outcomes, [](Rng &, auto call, DragTool &) { call(); });
}

void LogMade(const DeckTool *tool)
{
    Log("table %d count %u", HasTable(tool, 0, DeckTool::kVTable), tool->mRefCount);
    Log("records %s deck %08x wall %s", Words(&tool->mWallRecord, 2).c_str(), tool->mDeckId, Words(&tool->mWallStyle, 5).c_str());
    Log("dragging %d outline %s height %s", tool->mIsDragging, Words(&tool->mOutline, 3).c_str(),
        Words(&tool->mElevation, 5).c_str());
    Log("supports %d may place %d foundation %d pool %d %d marked %d", tool->mHasCornerSupports, tool->mMayPlace,
        tool->mIsFoundation, tool->mIsPool, tool->mUnidentifiedC7, tool->mIsMarked);
    Log("area %s preview %s afford %d", Words(&tool->mFrom, 6).c_str(), Words(&tool->mPreviewShape, 2).c_str(), tool->mCanAfford);
    for (const auto &names : tool->mCursorEffects) {
        for (const cRZString &name : names) Log("cursor '%s'", name.ToChar());
    }
}

// Through the object's own table: the block is let go of when bit 0 of the flags is set.
void *DeleteThroughTable(void *tool, uint32_t flags)
{
    void **const table = *static_cast<void ***>(tool);
    return reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(tool, flags);
}

} // namespace

// ==== its life ====

DIFF_TEST(DeckTool_Constructor, 0x693344)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        LogMade(tool.Get());
        tool.LogState();
    });
}
DIFF_TEST(DeckTool_Create, 0x693eb7)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x693eb7);
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        void *const made = gSide ? DeckTool::Create() : create();
        LogMade(static_cast<DeckTool *>(made));
        DeleteThroughTable(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(DeckTool_Destructor, 0x6934a4)
{
    const ToolServices services;
    CompareSeeded(ctx, 20, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            DragTool tool(ctx, rng);
            if (rng.Chance(80)) tool.Prepare(rng);
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(DeckTool_DeletingDestructor, 0x6935b9)
{
    const auto create = ctx.Original<void *(__cdecl *)()>(0x693eb7);
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? DeckTool::Create() : create();
        if (rng.Chance(50)) HoldRecord(static_cast<DeckTool *>(block)->mDeckRecord, int(rng.Below(4)));
        const uint32_t flags = rng.Below(4);
        void *const result = DeleteThroughTable(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, cTSUserToolBase::kVTable));
            ::operator delete(block, sizeof(DeckTool));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// ==== the slots ====

DIFF_TEST(DeckTool_Init, 0x693f48) { CompareStep(ctx, kInit); }
DIFF_TEST(DeckTool_Shutdown, 0x697d28) { CompareStep(ctx, kShutdown); }
DIFF_TEST(DeckTool_SetMode, 0x697dd8) { CompareStep(ctx, kSetMode); }
DIFF_TEST(DeckTool_ClassId, 0x693eec)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        Log("class %#x", tool.Slot<uint32_t>(15));
    });
}
DIFF_TEST(DeckTool_OnActivateTool, 0x693651) { CompareStep(ctx, kActivate); }
DIFF_TEST(DeckTool_OnDeactivateTool, 0x693da4) { CompareStep(ctx, kDeactivate); }
DIFF_TEST(DeckTool_GiveUp, 0x6935db) { CompareStep(ctx, kGiveUp); }
DIFF_TEST(DeckTool_CursorMoves, 0x6968e9) { CompareStep(ctx, kMove); }
DIFF_TEST(DeckTool_ButtonDown, 0x696698) { CompareStep(ctx, kDown); }
DIFF_TEST(DeckTool_ButtonUp, 0x696910)
{
    CompareStep(ctx, kUp);
    RequireSeen(ctx, {"built", "a record was pushed"});
}
DIFF_TEST(DeckTool_Drag, 0x69676c)
{
    CompareStep(ctx, kDrag);
    RequireSeen(ctx, {"a tile was coloured", "a tile got its look back", "a fine box", "a faulty box"});
}

// ==== the drag ====

DIFF_TEST(DeckTool_SetEffectNames, 0x69795b) { CompareToolMember(ctx, 0x69795b, &DeckTool::SetEffectNames, 100); }
DIFF_TEST(DeckTool_UpdateMode, 0x697e2d) { CompareToolMember(ctx, 0x697e2d, &DeckTool::UpdateMode, 100); }
DIFF_TEST(DeckTool_StartDrag, 0x697d61)
{
    // The height is stored (0x697db4) before the lot gets another level (0x697dba).
    static const DeckTool *dragged;
    static Table noting = [] {
        Table world(SiteT().world);
        world.On(7, [](Plain *, void *, int32_t low, int32_t high) -> void {
            Log("levels %d %d, the deck at %s", low, high, Words(&dragged->mElevation, 1).c_str());
            Saw("the lot got a level");
        });
        return world;
    }();
    CompareToolMember(ctx, 0x697d61, &DeckTool::StartDrag, 100, [](Rng &rng, auto call, DragTool &tool) {
        dragged = tool.Get();
        W().worldDb.vt = noting.Slots();
        const GroundCursorPos start{float(2 + rng.Below(8)), float(2 + rng.Below(8)), int32_t(rng.Below(4)) - 1};
        call(&start);
    });
    RequireSeen(ctx, {"the lot got a level"});
}
DIFF_TEST(DeckTool_FinishDrag, 0x693e49)
{
    CompareToolMember(ctx, 0x693e49, &DeckTool::FinishDrag, 100);
    RequireSeen(ctx, {"a record was pushed"});
}
DIFF_TEST(DeckTool_UpdateArea, 0x696e62)
{
    CompareToolMember(ctx, 0x696e62, &DeckTool::UpdateArea, 500, [](Rng &rng, auto call, DragTool &tool) {
        LayerVertex cursor = AnyVertex(rng, int32_t(rng.Below(4)) - 1);
        // As the drag's slots give it.
        if (rng.Chance(80)) cursor.x = float(int32_t(cursor.x)), cursor.y = float(int32_t(cursor.y));
        if (rng.Chance(5)) cursor = tool->mDragStart;
        const bool answer = call(&cursor);
        Log("answers %d", answer);
        Saw(answer ? "yes" : "no");
    });
    RequireSeen(ctx, {"yes", "no", "a tile was coloured", "a fine box", "a faulty box", "too dear", "affordable"});
}
DIFF_TEST(DeckTool_Build, 0x693ce3)
{
    CompareToolMember(ctx, 0x693ce3, &DeckTool::Build, 300);
    RequireSeen(ctx, {"the toolbar went up"});
}
DIFF_TEST(DeckTool_Remove, 0x697409) { CompareToolMember(ctx, 0x697409, &DeckTool::Remove, 300); }
DIFF_TEST(DeckTool_UpdateCost, 0x696bb8)
{
    CompareToolMember(ctx, 0x696bb8, &DeckTool::UpdateCost, 300, [](Rng &rng, auto call, DragTool &tool) {
        // Slot 51, which a derived tool may answer otherwise.
        if (rng.Chance(20)) {
            tool.Replace(51, kToolSlots, [](void *, void *) -> uint32_t { return fuzz::DirtyBool(Mix({54}) % 2 != 0); });
        }
        call();
    });
    RequireSeen(ctx, {"too dear", "affordable"});
}

template <class Predicate> void ComparePredicate(difftest::Context &ctx, uint32_t rva, Predicate ours)
{
    const auto original = ctx.Original<bool(__thiscall *)(const void *)>(rva);
    CompareSides(ctx, 2, 60, [&](Rng &rng) {
        MadeTool tool(ctx, rng);
        tool->mMode = Mode(rng.Below(4));
        tool->mShape = Shape(rng.Below(3));
        Log("answers %d", gSide ? ours(*tool.Get()) : original(tool.Get()));
    });
}
DIFF_TEST(DeckTool_IsBuilding, 0x693ef2)
{
    ComparePredicate(ctx, 0x693ef2, [](const DeckTool &tool) { return tool.IsBuilding(); });
}
DIFF_TEST(DeckTool_IsUpward, 0x693f31)
{
    ComparePredicate(ctx, 0x693f31, [](const DeckTool &tool) { return tool.IsUpward(); });
}
DIFF_TEST(DeckTool_IsRectangle, 0x693f26)
{
    ComparePredicate(ctx, 0x693f26, [](const DeckTool &tool) { return tool.IsRectangle(); });
}
DIFF_TEST(DeckTool_IsShapeKnown, 0x693f09)
{
    ComparePredicate(ctx, 0x693f09, [](const DeckTool &tool) { return tool.IsShapeKnown(); });
}

// ==== the preview ====

DIFF_TEST(DeckTool_ClearMarks, 0x69747d)
{
    CompareToolMember(ctx, 0x69747d, &DeckTool::ClearMarks, 300);
    RequireSeen(ctx, {"a tile got its look back"});
}
DIFF_TEST(DeckTool_MarkArea, 0x697ae2)
{
    CompareToolMember(ctx, 0x697ae2, &DeckTool::MarkArea, 300, [](Rng &rng, auto call, DragTool &) { call(rng.Chance(50)); });
    RequireSeen(ctx, {"a tile was coloured"});
}
DIFF_TEST(DeckTool_MarkTile, 0x697a51)
{
    CompareToolMember(ctx, 0x697a51, &DeckTool::MarkTile, 200, [](Rng &rng, auto call, DragTool &) {
        const TileQuadrant tile{int32_t(rng.Below(9)), int32_t(rng.Below(9)), int32_t(rng.Below(4)) - 1,
                                uint8_t(rng.Chance(50) ? 0xf : 1u << rng.Below(4))};
        call(&tile, "a material", reinterpret_cast<nTSSG::cIFloor *>(&gPreview.floor[rng.Below(kFloors)]));
    });
    RequireSeen(ctx, {"a tile was coloured"});
}
DIFF_TEST(DeckTool_RebuildFloor, 0x697ecc)
{
    const ToolServices services;
    const auto original = ctx.Original<void(__cdecl *)(int32_t)>(0x697ecc);
    CompareSeeded(ctx, 6, 200, [&](Rng &rng) {
        ResetPreview(rng);
        gPreview.noFloors = rng.Chance(20);
        gPreview.noFloor = rng.Chance(20);
        const int32_t level = int32_t(rng.Below(6)) - 1;
        gSide ? RebuildFloor(level) : original(level);
    });
}
DIFF_TEST(DeckTool_MakeDiamondMesh, 0x6936d8)
{
    const ToolServices services;
    const auto original = ctx.Original<void *(__cdecl *)(void **, const float *, const float *)>(0x6936d8);
    CompareSeeded(ctx, 200, 1000, [&](Rng &rng) {
        ResetPreview(rng);
        const nGZCompGeom::Vec3 low{rng.Quarter(0, 60), rng.Quarter(0, 60), rng.Quarter(-8, 60)};
        const nGZCompGeom::Vec3 high{rng.Quarter(0, 60), rng.Quarter(0, 60), rng.Quarter(-8, 60)};
        // What the place held before is not looked at.
        void *made = &gPreview;
        bool returnsPlace;
        if (gSide) {
            auto *node = reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(&gPreview);
            returnsPlace = MakeDiamondMesh(&node, &low, &high) == &node;
            made = node;
        } else {
            returnsPlace = original(&made, &low.x, &high.x) == &made;
        }
        Log("made %s, returns its place %d", Name(made).c_str(), returnsPlace);
        if (made) gPreview.geometry.count.Drop();
    });
}
