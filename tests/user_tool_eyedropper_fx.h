#pragma once
// What the eyedropper looks at (over tests/user_tool_lay_fx.h): the things under the mouse as the window finds them, the
// catalogue's products, the scene's managers that highlight walls, fences and floors, the materials, and the objects'
// definitions with the fields the catalogue sorts by.
//
// A test holds EyeServices for its whole length and calls Reset at the start of each run; Point puts something else under
// the mouse.
#include "user_tool_lay_fx.h"

#include "sg/cMaterialManager.h"
#include "ts/cTSUserToolEyedropper.h"
#include "ui/ObjectRewards.h"
#include "ui/RewardProducts.h"

#include <cstdint>
#include <cstring>

namespace eyefx {

using namespace layfx;

using Eyedropper = cTSUserToolEyedropper;

// The definition an object was made from.
class Definition final : public ifaces::cITSObjectDefinitionStub<Definition> {
public:
    TOOLFX_UNASKED
    FakeDefinition *base;
    int32_t field[3]; // function sort, function subsort, community sort
    bool has[3];
    int32_t GetField(uint32_t index) override { return base->GetField(index); }
    bool TryGetField(uint32_t index, int32_t *out) override
    {
        if (index == 0x45) return base->TryGetField(index, out);
        const int which = index == 0x28 ? 0 : index == 0x5e ? 1 : index == 0x64 ? 2 : -1;
        if (which < 0) Die("definition field", std::to_string(index).c_str());
        if (has[which]) *out = field[which];
        return has[which];
    }
};

// What the catalogue sells: its own table, that of its virtual bases, and its product face (ts/cITSCatalogProduct.h).
struct Product {
    void **vt;
    const int32_t *bases;
    Plain product;
    const char *name, *material;
    bool deprecated, visible;
};
constexpr int kProducts = 8;

struct EyeWorld {
    Definition definition[kObjects];
    Product product[kProducts];
    Plain walls, fences, pools, floors, floor, materials, material, copy;
    bool noWalls, noFences, noPools, noFloors, noFloor, noDefinitions;
    uint32_t noProduct;  // bit (hash of what is asked for)
    uint32_t rewards[2]; // bit: the object's id
    // What is under the mouse.
    uint32_t kind, wallId;
    float position[3];
    float segment[6];
    int32_t awningTile[3];
    FakeModel *node;
    bool isOther; // a derived tool finds another kind
    uint32_t other;
};
inline EyeWorld gEye;

inline Product *ProductFor(uint32_t hash) { return Bit(gEye.noProduct, hash) ? nullptr : &gEye.product[hash % kProducts]; }
inline uint32_t TextHash(const char *text) // of its letters in either case
{
    uint32_t hash = 7;
    for (; *text; ++text) hash = hash * 31 + uint32_t(*text | 0x20);
    return hash;
}
inline void LogHighlight(const char *what, const float *segment, uint32_t on)
{
    Log("%s %s highlighted %u", what, Words(segment, 6).c_str(), on & 0xff);
}
inline void LogDrawn(const char *what, const char *material, const Tile *tile, uint32_t turn, uint32_t pool)
{
    Log("%s %s at %d %d %d/%d turned %u, %u", what, material, tile->x, tile->y, tile->level, tile->segments, turn & 0xffff,
        pool & 0xff);
}

struct EyeTables {
    Table database = LotT().database, walling = LotT().walling, catalog = LotT().catalog, scene = FloorT().scene;
    Table window = LotT().window, globals = FloorT().globals, messageServer = T().messageServer;
    Table main, product, walls, fences, pools, floors, floor, materials, material;

    EyeTables()
    {
        // Of several quarters at once.
        database.On(44, [](Plain *, void *, const Tile *tile) -> uint32_t { return 0x70000u | (TileHash(tile) & 0xff); })
            .On(46, [](Plain *, void *, const Tile *tile) -> uint32_t { return 0x90000u | (TileHash(tile) & 0x7f); })
            .On(59, [](Plain *, void *, const Tile *tile) -> uint32_t { return TileHash(tile); });
        walling.On(50, [](Plain *, void *, const WallSegment *wall) -> uint32_t { return SegmentHash(wall); })
            .On(51, [](Plain *, void *, WorldName *out, const WallSegment *wall) -> void * {
                return Named(out, {kPatterns[SegmentHash(wall) % std::size(kPatterns)]});
            })
            .On(52, [](Plain *, void *, WorldName *out, const WallSegment *wall) -> void * {
                return Named(out, {kPatterns[(SegmentHash(wall) + 4) % std::size(kPatterns)]});
            });
        globals.On(24, [](Plain *, void *) -> void * { return gEye.noDefinitions ? nullptr : &W().definitions; });
        catalog.On(14, [](Plain *, void *, FakeInfo *master) -> void * { return ProductFor(master->dataId); })
            .On(19, [](Plain *, void *, uint32_t key) -> void * { return ProductFor(key + 1); })
            .On(42, [](Plain *, void *, uint32_t type, const char *name, bool orDefault) -> void * {
                if (type > 1 || !orDefault) Die("find pattern", std::to_string(type).c_str());
                return ProductFor((name ? TextHash(name) : 11) + type); // nobody should ask for no name
            })
            .On(61, [](Plain *, void *, uint32_t key) -> void * { return ProductFor(key + 2); });
        main.On(8, [](Product *self, void *) -> const char * { return self->material; });
        product.On(18, [](Plain *self, void *) -> const char * { return gEye.product[self->index].name; })
            .On(23, [](Plain *self, void *) -> uint32_t { return fuzz::DirtyBool(gEye.product[self->index].visible); })
            .On(27, [](Plain *self, void *) -> uint32_t { return fuzz::DirtyBool(gEye.product[self->index].deprecated); });
        SceneSlots();
        MaterialSlots();

        window.On(33, [](Plain *, void *, int32_t x, int32_t y, float *position, float *segment, int32_t *awningTile,
                         FakeModel **node, uint32_t *wallId, float *distance) -> uint32_t {
            Log("pick %d %d, awning %s, %s %u %08x", x, y, Words(awningTile, 3).c_str(), Name(*node).c_str(), *wallId,
                Bits(*distance));
            if (gEye.kind) std::memcpy(position, gEye.position, sizeof(gEye.position));
            std::memcpy(segment, gEye.segment, sizeof(gEye.segment));
            if (gEye.kind == Eyedropper::kAwning) std::memcpy(awningTile, gEye.awningTile, sizeof(gEye.awningTile));
            *node = gEye.node;
            *wallId = gEye.wallId;
            *distance = 4.5f;
            return gEye.kind;
        });
        messageServer.On(4, [](Plain *, void *, cIGZMessage2Standard *message, uint32_t urgent) -> bool {
            LogMessage(uint8_t(urgent) ? "post urgently" : "post", message);
            constexpr uint32_t kFloorPatternTool = 0x897ccf8f, kWallPatternTool = 0x49876dc3; // they are given a name
            const uint32_t tool = message->HasData1() ? message->GetData1() : 0;
            if (!message->HasData2()) {
                Log("  of nothing");
            } else if (tool == kFloorPatternTool || tool == kWallPatternTool) {
                const auto *const pattern = static_cast<const char *>(message->GetVoid2());
                Log("  of pattern %s", pattern ? pattern : "(null)");
            } else {
                Log("  of %#x", message->GetData2());
            }
            return true;
        });
    }

private:
    void SceneSlots()
    {
        scene.On(34, [](Plain *, void *) -> void * { return gEye.noWalls ? nullptr : &gEye.walls; })
            .On(35, [](Plain *, void *) -> void * { return gEye.noFences ? nullptr : &gEye.fences; })
            .On(38, [](Plain *, void *) -> void * { return gEye.noFloors ? nullptr : &gEye.floors; })
            .On(62, [](Plain *, void *) -> void * { return gEye.noPools ? nullptr : &gEye.pools; });
        walls.On(8, [](Plain *, void *, const float *segment, uint32_t on) -> bool {
            LogHighlight("wall", segment, on);
            return true;
        });
        fences.On(19, [](Plain *, void *, const float *segment, uint32_t on) -> bool {
            LogHighlight("fence", segment, on);
            return true;
        });
        pools.On(10, [](Plain *, void *, const float *segment, uint32_t on) -> bool {
            LogHighlight("pool wall", segment, on);
            return true;
        });
        floors.On(19, [](Plain *, void *, int32_t level) -> void * {
            Log("floor of level %d", level);
            return gEye.noFloor ? nullptr : &gEye.floor;
        });
        floor
            .On(7, [](Plain *, void *, const char *material, const Tile *tile, uint32_t turn, uint32_t pool) -> void {
                LogDrawn("floor", material, tile, turn, pool);
            })
            .On(8, [](Plain *, void *, const char *material, const Tile *tile, uint32_t turn, uint32_t pool) -> void {
                LogDrawn("ceiling", material, tile, turn, pool);
            });
    }
    void MaterialSlots()
    {
        materials
            .On(19, [](Plain *, void *, const char *name) -> uint32_t {
                Log("material %s", name);
                return TextHash(name) % 50;
            })
            .On(20, [](Plain *, void *, int32_t index) -> void { Log("material %d held", index); })
            .On(21, [](Plain *, void *, int32_t index) -> void { Log("material %d let go", index); })
            .On(23, [](Plain *, void *, void *added, uint32_t flags) -> uint32_t {
                Log("material added: %s %u", Name(added).c_str(), flags);
                return 77;
            })
            .On(33, [](Plain *, void *, nGZSceneGraph::MaterialInfo *out, int32_t index) -> void * {
                *out = {"name", &gEye.material, nullptr, index, 1};
                return out;
            });
        Refs(material)
            .On(7, [](Plain *self, void *) -> void * {
                Log("%s cloned", Name(self).c_str());
                return &gEye.copy;
            })
            .On(10, [](Plain *self, void *, const char *name) -> void { Log("%s is named %s", Name(self).c_str(), name); })
            .On(13, [](Plain *self, void *, const char *name, const char *value) -> void {
                Log("%s has %s %s", Name(self).c_str(), name, value);
            });
    }
};

struct EyeStands {
    static bool Reward(int which, cITSObject *object)
    {
        if (!object) Die("reward", "object");
        return Bit(gEye.rewards[which], uint32_t(reinterpret_cast<FakeObject *>(object)->id));
    }
    static bool __cdecl Aspiration(cITSObject *object) { return Reward(0, object); }
    static bool __cdecl Career(cITSObject *object) { return Reward(1, object); }
};

struct EyeServices {
    LotServices lot;
    Cell materials{0x10f8fcc, &gEye.materials};
    Cell tooltipStyle{0x10dd284, reinterpret_cast<const void *>(uintptr_t(0x5a5c01))};
    shape::StandIn aspiration{0x777e55, static_cast<bool (*)(cITSObject *)>(&IsAspirationReward), &EyeStands::Aspiration};
    shape::StandIn career{0x777f30, static_cast<bool (*)(cITSObject *)>(&IsCareerReward), &EyeStands::Career};

    void Reset(Rng &rng)
    {
        lot.Reset(rng);
        static EyeTables tables;
        EyeWorld &e = gEye;
        W().worldDb.vt = tables.database.Slots();
        W().window.vt = tables.window.Slots();
        W().sceneSystem.vt = tables.scene.Slots();
        W().globals.vt = tables.globals.Slots();
        W().messageServer.vt = tables.messageServer.Slots();
        F().catalog.vt = tables.catalog.Slots();
        F().walling.vt = tables.walling.Slots();
        Place(e.walls, tables.walls, "walls");
        Place(e.fences, tables.fences, "fences");
        Place(e.pools, tables.pools, "pools");
        Place(e.floors, tables.floors, "floors");
        Place(e.floor, tables.floor, "floor");
        Place(e.materials, tables.materials, "materials");
        Place(e.material, tables.material, "its material");
        Place(e.copy, tables.material, "its copy");
        e.noWalls = rng.Chance(8);
        e.noFences = rng.Chance(8);
        e.noPools = rng.Chance(8);
        e.noFloors = rng.Chance(5);
        e.noFloor = rng.Chance(5);
        e.noDefinitions = rng.Chance(5);
        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        e.noProduct = mask() & mask() & mask();
        for (uint32_t &rewards : e.rewards) rewards = mask() & mask() & mask();

        static const int32_t bases[] = {-4, 0x7000, int32_t(offsetof(Product, product)) - 4, 0x7000};
        static constexpr const char *kNames[] = {nullptr, "", "Oak", "Tile", "Brick", "Chair"};
        static constexpr const char *kMaterials[] = {nullptr, "", "mat_oak", "mat_tile", "mat_brick", "mat_stone"};
        for (int i = 0; i < kProducts; ++i) {
            Product &product = e.product[i];
            product.vt = tables.main.Slots();
            product.bases = bases;
            Place(product.product, tables.product, "product", i);
            product.name = rng.Pick(kNames);
            product.material = rng.Pick(kMaterials);
            product.deprecated = rng.Chance(20);
            product.visible = rng.Chance(75);
        }
        for (int i = 0; i < kObjects; ++i) ResetObject(rng, i);
        e.kind = 0;
        e.node = nullptr;
        Point(rng, true);
    }

    // Something else under the mouse, now and then the same.
    static void Point(Rng &rng, bool always = false)
    {
        EyeWorld &e = gEye;
        if (rng.Chance(15) && !always) return;
        static constexpr uint32_t kTargets[] = {0, 1, 1, 2, 2, 3, 3, 4, 4, 4, 4, 4, 5, 5, 6, 6, 7};
        e.kind = rng.Pick(kTargets);
        e.node = e.kind == Eyedropper::kObject || rng.Chance(10) ? &W().model[rng.Below(kObjects)] : nullptr;
        e.wallId = rng.Chance(40) ? 0x12d : rng.Below(16);
        const float at[3] = {rng.Quarter(3, 24), rng.Quarter(3, 24), FromBits(int32_t(rng.Below(3)))};
        std::memcpy(e.position, at, sizeof(at));
        for (int i = 0; i < 6; ++i) e.segment[i] = i % 3 == 2 ? FromBits(int32_t(rng.Below(3))) : float(3 + rng.Below(6));
        for (int32_t &tile : e.awningTile) tile = int32_t(rng.Below(6));
        e.isOther = rng.Chance(30);
        e.other = rng.Pick(kTargets);
        // The kind for an object comes with one.
        if (e.other == Eyedropper::kObject && !e.node) e.other = Eyedropper::kNothing;
    }

private:
    static void ResetObject(Rng &rng, int i)
    {
        static constexpr int32_t kKinds[] = {4, 4, 0xb, 0xc, 0x13};
        static constexpr uint16_t kPlacementTypes[] = {0, 1, 0xa7, 0xb6, 0x76, 0x13};
        FakeObject &object = W().object[i];
        Definition &definition = gEye.definition[i];
        definition.base = &W().definition[i];
        for (int f = 0; f < 3; ++f) {
            definition.field[f] = int32_t(rng.Below(4)) - 1;
            definition.has[f] = rng.Chance(85);
        }
        if (rng.Chance(50)) definition.base->field45 = 0;
        // As the interface that both are.
        W().master[i].definition = reinterpret_cast<FakeDefinition *>(&definition);
        object.attribute[0x2b] =
            uint16_t((rng.Next() & 0xffdd) | (rng.Chance(80) ? 2 : 0) | (rng.Chance(15) ? 0x20 : 0));
        object.attribute[0x3b] = rng.Pick(kPlacementTypes);
        object.kind = rng.Pick(kKinds);
        if (rng.Chance(8)) W().info[i].dataId = 0xd216baae;
    }
};

} // namespace eyefx
