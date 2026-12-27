// The neighbours, the thumbnails and the stand-ins of the pet dialogs' differential tests (tests/ui_pet_dialogs_fx.h).
#include "ui_pet_dialogs_fx.h"

namespace clothing_test {

Pets *gPets = nullptr;
std::map<std::string, std::string> gTexts;
bool gPropertiesLoad = true;

Pets::Pets(World &w)
    : world(w), manager(w.New<Thing>("neighbors")), uiServices(w.New<Thing>("uiServices")),
      thumbnails(w.New<Thing>("thumbnails")), context(w.New<Thing>("context"))
{
    using T = cITSUIThumbnailService;
    using Context = cITSUIThumbnailFactoryCASContext;
    const InFake inFake;
    gPets = this;
    world.globals.Get(&cITSGlobals::GetNeighborManager, [this] { return hasManager ? U(manager.get()) : 0u; });
    manager.Get(&ifaces::cITSNeighborManager::GetNeighbor, [this](const uint32_t *a) {
        const auto it = neighbors.find(a[0]);
        return it == neighbors.end() ? 0u : U(it->second->get());
    });
    uiServices.Get(&cITSUIServiceManager::GetService3, [this] { return hasThumbnails ? U(thumbnails.get()) : 0u; });
    world.cells.Set(kCellUIServices, uiServices.get());

    DrawsWide<11>(&T::GetScaledSimThumbnail, "GetScaledSimThumbnail", 4);
    DrawsWide<27>(&T::GetScaledMaterialThumbnail, "GetScaledMaterialThumbnail", 6);
    DrawsWide<29>(&T::GetScaledCatalogThumbnail, "GetScaledCatalogThumbnail", 5);
    Draws(&T::GetCatalogThumbnail, "GetCatalogThumbnail", 3);
    DrawsWide<34>(&T::RenderScaledObjectThumbnail, "RenderScaledObjectThumbnail", 4);
    Draws(&T::RenderObjectThumbnail, "RenderObjectThumbnail", 2);
    Draws(&T::GetKeyThumbnail, "GetKeyThumbnail", 2, &Pets::drawsOwnPictures);
    thumbnails.SpyWide<59>(&T::GetResourceThumbnail, "GetResourceThumbnail",
                                                [this](const uint32_t *a) { return Draw(a[4], drawsOwnPictures); });
    DrawsWide<61>(&T::GetScaledPrebuiltThumbnail, "GetScaledPrebuiltThumbnail", 4);
    Draws(&T::GetPrebuiltThumbnail, "GetPrebuiltThumbnail", 2);
    Draws(&T::GetThumbnailWithProperties, "GetThumbnailWithProperties", 3);

    context.Spy(&Context::SetKeepBody, "SetKeepBody");
    context.Get(&Context::GetCacheKey, [this] { return U(&cacheKey); });
}

Pets::~Pets() { gPets = nullptr; }

void Pets::HavePersonLearn()
{
    using Fn = void(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t);
    const Fn collect = [](void *, void *, uint32_t out, uint32_t kinds, uint32_t score) {
        const InFake inFake;
        const uint32_t words[] = {out, kinds, score};
        gPets->ofPerson.HandOut("person", words);
    };
    tables.push_back(std::make_unique<TallTable>(
        world.person, std::initializer_list<std::pair<int, void *>>{
                          {SlotOf(&cITSPerson::CollectLearnedBehaviors), reinterpret_cast<void *>(collect)}}));
}

namespace {

bool __cdecl StandApplyAlphaMask(cIGZBuffer *mask, cIGZBuffer *target)
{
    Log("ApplyAlphaMask(" + Tag(mask) + "," + Tag(target) + ")");
    return true;
}
bool __cdecl StandScaleBuffer(cIGZBuffer *source, int32_t width, int32_t height, uint32_t iid, void **out, uint8_t zero)
{
    const InFake inFake;
    Log("ScaleBuffer(" + Tag(source) + "," + N(width) + "," + N(height) + "," + Hex(iid) + "," + N(zero) + ")");
    return gPets->Draw(U(out), true) != 0;
}
bool __cdecl StandLoadUIImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    const InFake inFake;
    Log("LoadUIImageResource(" + Hex(instance) + "," + Hex(iid) + "," + Hex(group) + ")");
    gPets->NewImage("resource" + Hex(instance)).HandOut(U(out));
    return true;
}
bool __cdecl StandFitBuffer(cIGZBuffer *source, uint32_t width, uint32_t height, uint32_t iid, void **out)
{
    const InFake inFake;
    Log("FitBuffer(" + Tag(source) + "," + N(width) + "," + N(height) + "," + Hex(iid) + ")");
    return gPets->Draw(U(out), true) != 0;
}
bool __fastcall StandLoadProperties(cTSUIPropertyTable *, void *, void *window, uint32_t id)
{
    if (id == 0x3000 && gTexts.empty()) return false;
    Log("LoadFromChild(" + Tag(window) + "," + Hex(id) + ")");
    return gPropertiesLoad;
}
const char *__fastcall StandGetText(const cTSUIPropertyTable *, void *, const char *key)
{
    const InFake inFake;
    const auto it = gTexts.find(key);
    return it == gTexts.end() ? nullptr : it->second.c_str();
}
bool __cdecl StandOverlayContext(const Key *key, uint32_t age, uint32_t gender, uint32_t species, uint32_t iid, void **out)
{
    const InFake inFake;
    Log("CreateOverlayThumbnailContext(" + KeyText(key) + "," + Hex(age) + "," + Hex(gender) + "," + Hex(species) + "," +
        Hex(iid) + ")");
    if (key->instance == 0x99) return false;
    gPets->context.HandOut(U(out));
    return true;
}

} // namespace

struct PetStands::Pictures {
    shape::StandIn mask{0x741d03, &ui_image::ApplyAlphaMask, &StandApplyAlphaMask};
    shape::StandIn scale{0x7444d5, &ui_image::ScaleBuffer, &StandScaleBuffer};
    shape::StandIn fit{0x74206a, &ui_image::FitBuffer, &StandFitBuffer};
    shape::StandIn properties{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadProperties};
    shape::StandIn text{0x744cd6, &cTSUIPropertyTable::GetText, &StandGetText};
    shape::StandIn load{0x743877, &ui_image::LoadUIImageResource, &StandLoadUIImage};
    shape::StandIn overlay{0x74e074, &CreateOverlayThumbnailContext, &StandOverlayContext};
};
PetStands::PetStands() : pictures(std::make_unique<Pictures>()) { gTexts.clear(); }
PetStands::~PetStands() { gTexts.clear(); }

std::vector<std::string> EachSide(difftest::Context &ctx, const std::string &what,
                                  const std::function<void(World &, Pets &)> &body)
{
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        World world(ctx, side, true);
        Pets pets(world);
        long blocks;
        {
            difftest::AllocationCounter counter;
            body(world, pets);
            blocks = long(counter.Blocks());
        }
        Log("counts " + world.CountsText() + " blocks " + N(blocks) + "/" + N(ServiceBlocks()));
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, what, logs[0], logs[1]);
    if (logs[1].back().find("blocks 0/0") == std::string::npos)
        ctx.Fail("%s: ours leaks: %s", what.c_str(), logs[1].back().c_str());
    return logs[0];
}

} // namespace clothing_test
