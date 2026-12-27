#pragma once
// What the small Build-mode tools ask for besides the lot of tests/user_tool_lay_fx.h: the price of a build tool in the
// catalogue, the scene's floors and terrain that show what a tool would do, the effects at the mouse; and one tool taken
// through a few steps in a row.
#include "user_tool_lay_fx.h"

#include <cstddef>
#include <cstdint>
#include <functional>

namespace smallfx {

using namespace layfx;

struct Small {
    // A build tool in the catalogue: its own table, that of its virtual bases, and its product face (ts/cITSProduct.h).
    struct Product {
        void **vt;
        const int32_t *bases;
        Plain face;
    } product;
    uint32_t productClass; // the one the catalogue has
    int32_t price;
    bool noCatalog, noProduct;
    Plain floor, sceneTerrain, cursor, post;
    bool runs; // the effects
};
inline Small gSmall;
inline Small &Sm() { return gSmall; }

inline cITSVisualEffect *AsEffect(Plain &effect) { return reinterpret_cast<cITSVisualEffect *>(&effect); }

struct SmallTables {
    Table database = LotT().database, globals = FloorT().globals, catalog = LotT().catalog;
    Table floorManager = LotT().floorManager, scene = FloorT().scene, terrain = FloorT().terrain, product, floor;
    Table sceneTerrain, effect;

    SmallTables()
    {
        database.On(71, [](Plain *, void *, const Tile *tile) -> uint32_t {
            return fuzz::DirtyBool(tile->x >= 0 && tile->y >= 0 && Bit(F().inside, TileHash(tile)));
        });
        // Of a whole tile too.
        database.On(44, [](Plain *, void *, const Tile *tile) -> uint32_t { return 0x70000u | TileHash(tile); });
        terrain
            .On(10, [](Plain *, void *, int32_t x, int32_t y, float height) -> void {
                Log("water at %d %d goes to %08x", x, y, Bits(height));
            })
            .On(12, [](Plain *, void *, int32_t x, int32_t y) -> float { return float(x) * 0.25f - float(y) * 0.125f; });
        globals.On(16, [](Plain *, void *) -> void * { return Sm().noCatalog ? nullptr : &F().catalog; });
        catalog.On(77, [](Plain *, void *, uint32_t key) -> void * {
            if (key != Sm().productClass) Die("build tool", std::to_string(key).c_str());
            return Sm().noProduct ? nullptr : &Sm().product;
        });
        product.On(20, [](Plain *, void *) -> int32_t { return Sm().price; });
        scene.On(39, [](Plain *, void *) -> void * { return &Sm().sceneTerrain; });
        floorManager
            .On(14, [](Plain *, void *, const Tile *tile, void *object) -> void {
                Log("floor %d %d %d/%d drawn again for %s", tile->x, tile->y, tile->level, tile->segments, Name(object).c_str());
            })
            .On(19, [](Plain *, void *, int32_t level) -> void * {
                Log("the floor of level %d", level);
                return &Sm().floor;
            });
        floor.On(7, [](Plain *, void *, const char *material, const Tile *tile, uint32_t turn, uint32_t pool) -> void {
            Log("shows %s at %d %d %d/%d turned %u, %u", material, tile->x, tile->y, tile->level, tile->segments,
                turn & 0xffff, pool & 0xff);
        });
        sceneTerrain
            .On(15, [](Plain *, void *, const Tile *tile) -> void {
                Log("no grass at %d %d %d/%d", tile->x, tile->y, tile->level, tile->segments);
            })
            .On(23, [](Plain *, void *, uint32_t x, uint32_t y) -> float { return float(x) * 0.75f + float(y) * 0.0625f; });
        Refs(effect)
            .On(4, [](Plain *self, void *, uint32_t how) -> void { Log("%s stops %u", Name(self).c_str(), how); })
            .On(5, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(Sm().runs); })
            .On(7, [](Plain *self, void *, uint32_t on) -> void { Log("%s suspended %u", Name(self).c_str(), on & 0xff); })
            .On(8, [](Plain *self, void *, uint32_t on) -> void { Log("%s hidden %u", Name(self).c_str(), on & 0xff); });
    }
};
inline SmallTables &SmallT()
{
    static SmallTables tables;
    return tables;
}

struct SmallServices {
    LotServices lot;

    void Reset(Rng &rng, uint32_t productClass)
    {
        lot.Reset(rng);
        SmallTables &t = SmallT();
        Small &s = gSmall;
        W().worldDb.vt = t.database.Slots();
        W().globals.vt = t.globals.Slots();
        W().sceneSystem.vt = t.scene.Slots();
        F().terrain.vt = t.terrain.Slots();
        F().catalog.vt = t.catalog.Slots();
        F().floorManager.vt = t.floorManager.Slots();
        // The product face is the second of the virtual bases.
        static const int32_t bases[] = {-4, 0x7000, int32_t(offsetof(Small::Product, face)) - 4};
        s.product.vt = nullptr;
        s.product.bases = bases;
        Place(s.product.face, t.product, "build tool");
        Place(s.floor, t.floor, "floor");
        Place(s.sceneTerrain, t.sceneTerrain, "scene terrain");
        Place(s.cursor, t.effect, "cursor");
        Place(s.post, t.effect, "post");
        s.productClass = productClass;
        s.price = int32_t(rng.Below(60)) + 1;
        s.noCatalog = rng.Chance(5);
        s.noProduct = rng.Chance(10);
        s.runs = rng.Chance(60);
    }
};

// Some corners of the ground and the floors above it are off by a little, or by a level.
inline void RoughenGround(Rng &rng)
{
    for (auto &column : F().elevation) {
        for (auto &corner : column) {
            for (float &height : corner) {
                if (rng.Chance(15)) height += rng.Quarter(-8, 64);
            }
        }
    }
}

// A tool that was shut down let go of the window. The game gives it back before it uses the tool again.
template <class Tool> void GiveWindow(Tool *tool)
{
    if (tool->mSceneGraphWin) return;
    W().window.count.Add();
    tool->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
}

// The slots of a build tool's base that these tests do not look into.
template <class Tool> void ReplaceBaseSlots(Tool &tool, int slots)
{
    tool.Replace(54, slots, [](void *, void *, uint32_t atCenter) -> void { Log("error tooltip %u", atCenter & 0xff); });
}
// The effects' too: they get a place from slot 26 and are made by slot 28.
template <class Tool> void ReplaceEffectSlots(Tool &tool, int slots)
{
    tool.Replace(26, slots, [](void *, void *, const fx::Vector3 *at, cITSVisualEffect *effect) -> void {
        Log("%s at %s", Name(effect).c_str(), Words(at, 3).c_str());
    });
    tool.Replace(28, slots, [](void *, void *, const char *name, cITSVisualEffect **slot) -> void {
        Plain &effect = std::strcmp(name, "AnchorPost") == 0 ? Sm().post : Sm().cursor;
        Log("%s in place of %s", name, Name(*slot).c_str());
        if (*slot) reinterpret_cast<Plain *>(*slot)->count.Drop();
        effect.count.Add();
        *slot = AsEffect(effect);
    });
}

// A member of the tool that is not virtual: the original at the RVA, or ours.
template <class R, class T, class... P, class... A>
R CallMember(difftest::Context &ctx, uint32_t rva, R (T::*member)(P...), T *tool, A... arguments)
{
    if (gSide) return (tool->*member)(arguments...);
    return ctx.Original<R(__thiscall *)(T *, P...)>(rva)(tool, arguments...);
}
// A tool from its factory, given what `prepare` puts in it, and taken down by its slot 16.
template <class T, class Prepare>
void CompareCreated(difftest::Context &ctx, uint32_t factory, cIGZUnknown *(__cdecl *create)(), Prepare prepare)
{
    const auto original = ctx.Original<void *(__cdecl *)()>(factory);
    SmallServices services;
    CompareSeeded(ctx, 4, 300, [&](Rng &rng) {
        services.Reset(rng, 0);
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? static_cast<void *>(create()) : original();
        auto *const tool = static_cast<T *>(block);
        Log("table %d count %u holds %llu", HasTable(block, 0, T::kVTable), tool->mRefCount,
            static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(block);
        Log("class %#x", reinterpret_cast<uint32_t(__thiscall *)(void *)>(table[15])(block));
        prepare(rng, tool);
        // Bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) ::operator delete(block, sizeof(T));
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

} // namespace smallfx
