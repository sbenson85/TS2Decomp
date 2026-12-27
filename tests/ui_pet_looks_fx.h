#pragma once
// The looks of a contained pet for the difftests of cTSWinProcPurchaseContainedPetGrid and its dialog (lane 261226o): its
// object with the materials it wears, the catalogue's materials and the stand-ins that find them.
#include "ui_pet_dialogs_fx.h"

#include "cas/cTSMaterialBase.h"
#include "cas/cTSModelMaterialEntry.h"
#include "rz/ServiceGetters.h"
#include "sg/DesignMode.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cTSWinProcMaterialCatalog.h"

#include <memory>
#include <string>
#include <vector>

namespace clothing_test {

// A look. fakes: cITSModelMaterialEntry, cITSModelMaterialEntryBase
struct MaterialThing : Thing {
    Thing base;
    explicit MaterialThing(uint32_t number) : Thing("material" + N(number)), base("base" + N(number))
    {
        using M = cITSModelMaterialEntry;
        Get(&M::GetMaterialBase, [this] { return U(base.get()); });
        Get(&M::GetObjectGuid, [number] { return 0x9000u + number; });
        Do(SlotOf(&M::GetModelName), 1, [](const uint32_t *a) { return Text(a, "bird"); });
        Do(SlotOf(&M::GetSubsetName), 1, [](const uint32_t *a) { return Text(a, "body"); });
        base.Get(&cITSModelMaterialEntryBase::GetName, [] { return U("blue"); });
    }
    static uint32_t Text(const uint32_t *a, const char *text) // through a hidden pointer
    {
        new (reinterpret_cast<void *>(a[0])) GZString(text);
        return a[0];
    }
};

// The catalogue's search and the names of the pet's two parts are other classes' work, tested with them.
struct Looks {
    int foundInPart = 1; // of the two; 0 in neither
    std::vector<MaterialThing *> materials;
};
inline Looks gLooks;
inline bool __fastcall StandSetObject(cITSWinProcMaterialCatalog *face, void *, cITSObject *object, const cIGZString *model,
                               const cIGZString *subset)
{
    Log("SetObject(" + Tag(object) + "," + model->ToChar() + "," + subset->ToChar() + ")");
    if (subset->ToChar() != "part" + N(gLooks.foundInPart)) return false;
    auto *const catalog = static_cast<cTSWinProcMaterialCatalog *>(face);
    for (MaterialThing *material : gLooks.materials) catalog->mMaterials.emplace_back(material->As<cITSModelMaterialEntry>());
    return true;
}
inline void __cdecl StandPartNames(cIGZUnknown *object, cRZString *first, cRZString *firstModel, cRZString *second,
                            cRZString *secondModel)
{
    Log("GetPortalDesignModeNames(" + Tag(object) + ")");
    first->FromChar("part1"); // short: no allocation
    firstModel->FromChar("model1");
    second->FromChar("part2");
    secondModel->FromChar("model2");
}
struct LooksStands : PetStands {
    shape::StandIn setObject{0x7c2511,
                             shape::VirtualMemberCode(&cITSWinProcMaterialCatalog::SetObject,
                                                      static_cast<void *const *>(cTSWinProcMaterialCatalog::OwnCatalogVTable())),
                             &StandSetObject};
    shape::StandIn names{0x3aaec0, &DesignMode::GetPortalDesignModeNames, &StandPartNames};
};

constexpr uint32_t kCellDesignMode = 0x10faf7c;

// What both of them are about: the pet's object and its looks.
struct Contained {
    Thing &buyer, &pet, &selector, &master, &designMode;
    std::vector<MaterialThing *> worn; // null for an override that is none
    bool cheats = false, hasSelector = true, hasMaster = true;
    std::unique_ptr<TallTable> petTable;
    static inline Contained *sSelf = nullptr;

    explicit Contained(World &world)
        : buyer(world.New<Thing>("buyer")), pet(world.New<Thing>("pet")), selector(world.New<Thing>("petSelector")),
          master(world.New<Thing>("master")), designMode(world.New<Thing>("designMode"))
    {
        sSelf = this;
        gLooks = Looks{};
        for (uint32_t number = 1; number <= 3; ++number) gLooks.materials.push_back(&NewMaterial(world, number));
        worn = {gLooks.materials[1], nullptr, &NewMaterial(world, 9)};
        pet.Get(&cITSObject::GetObjectInfo, [this] { return hasSelector ? U(selector.get()) : 0u; });
        selector.Get(&cITSObjectSelector::GetMaster, [this] { return hasMaster ? U(master.get()) : 0u; });
        world.globals.Get(&cITSGlobals::TestingCheatsEnabled, [this] { return uint32_t(cheats); });
        world.cells.Set(kCellDesignMode, designMode.get());
        using Count = uint32_t(__fastcall *)(void *, void *);
        using At = void *(__fastcall *)(void *, void *, uint32_t);
        const Count count = [](void *, void *) { return uint32_t(sSelf->worn.size()); };
        const At at = [](void *, void *, uint32_t index) {
            return sSelf->worn[index] != nullptr ? sSelf->worn[index]->get() : nullptr;
        };
        petTable = std::make_unique<TallTable>(
            pet, std::initializer_list<std::pair<int, void *>>{
                     {SlotOf(&cITSObject::GetMaterialOverrideCount), reinterpret_cast<void *>(count)},
                     {SlotOf(&cITSObject::GetMaterialOverrideAt), reinterpret_cast<void *>(at)}});
    }
    static MaterialThing &NewMaterial(World &world, uint32_t number)
    {
        MaterialThing &made = world.New<MaterialThing>(number);
        world.Know(made.base);
        return made;
    }
};

} // namespace clothing_test
