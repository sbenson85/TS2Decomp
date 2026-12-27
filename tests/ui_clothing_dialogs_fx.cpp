// The world and the stand-ins of the clothing dialogs' differential tests (tests/ui_clothing_dialogs_fx.h).
#include "ui_clothing_dialogs_fx.h"

namespace clothing_test {

World *gWorld = nullptr;
int gFakeDepth = 0;
std::map<std::string, float> gFloats;
std::map<std::string, uint32_t> gNumbers;

std::string Tag(const void *p)
{
    if (p == nullptr) return "null";
    const auto it = gWorld->names.find(p);
    return it == gWorld->names.end() ? "<unknown>" : it->second;
}

// ---- The world's services -------------------------------------------------------------------------------------------

void World::SetServices()
{
    framework.Do(5, 3, [this](const uint32_t *a) { // GetSystemService; the other services are in their cells
        if (a[0] != 0x441e5070 || a[1] != 0x54b7d5) return Answered<bool>(0);
        languages.HandOut(a[2]);
        return Answered<bool>(1);
    });
    winMgr.Get(&ifaces::cIGZWinMgr::GetMainWindow, [this] { return hasMainWindow ? U(mainWindow.get()) : 0u; });
    winMgr.Get(&ifaces::cIGZWinMgr::GetCursorManager, [this] { return U(cursors.get()); });
    winMgr.Do(SlotOf(&ifaces::cIGZWinMgr::DoModal), 1, [this](const uint32_t *a) {
        Log("winMgr.DoModal(" + Tag(reinterpret_cast<void *>(a[0])) + ") " + AtModal());
        return 1u;
    });
    cursors.Spy(&ifaces::cRZCursorManager::PushAutoCursor, "PushAutoCursor");
    cursors.Spy(&ifaces::cRZCursorManager::PopAutoCursor, "PopAutoCursor");

    globals.Get(&cITSGlobals::GetFamilyManager, [this] { return hasFamilies ? U(families.get()) : 0u; });
    globals.Get(&cITSGlobals::GetObjectTable, [this] { return hasObjects ? U(objects.get()) : 0u; });
    globals.Get(&cITSGlobals::GetUIBridge, [this] { return U(bridge.get()); });
    globals.Get(&cITSGlobals::GetSimulator, [this] { return hasSimulator ? U(simulator.get()) : 0u; });
    globals.Get(&cITSGlobals::GetGameStateController, [this] { return hasGameState ? U(gameState.get()) : 0u; });
    globals.Get(&cITSGlobals::GetNeighborhood, [this] { return U(neighborhood.get()); });
    objects.Spy(&ifaces::GscObjectTable::FindObject, "FindObject",
                [this](const uint32_t *) { return objectFound ? U(boundObject.get()) : 0u; });
    bridge.Get(&clothing::cIUIBridgeSelection::GetSelectedPerson,
               [this] { return hasBridgePerson ? U(person.get()) : 0u; });
    simulator.Get(&cITSSimulator::GetFamilyFunds, [this] { return funds; });

    toolbar.Spy(&cITSMainToolbar::PushPause, "PushPause");
    toolbar.Spy(&cITSMainToolbar::PopPause, "PopPause");
    toolbar.Get(&cITSMainToolbar::PanelMode, [] { return 0; });
    toolbar.Get(&cITSMainToolbar::SeasonView, [] { return 0; });
    toolbar.Spy(&cITSMainToolbar::ShowDialog, "ShowDialog", [this](const uint32_t *) { return dialogAnswer; });

    com.Do(3, 3, [this](const uint32_t *a) { // GetClassObject, an overloaded name
        Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        auto &things = products[a[0]];
        if (things.empty()) return Answered<bool>(0); // the answer is the low byte; the declaration says a word
        things.front()->HandOut(a[2]);
        if (things.size() > 1) things.erase(things.begin());
        return Answered<bool>(1);
    });
    com.Do(SlotOf(&cIGZCOM::CreateGuid), 1, [](const uint32_t *a) {
        Log("com.CreateGuid");
        *reinterpret_cast<uint32_t *>(a[0]) = 0x1a2b;
        return Answered<bool>(1);
    });
    messages.Do(SlotOf(&ifaces::cIGZMessageServer::MessageSend), 1, [](const uint32_t *a) {
        auto *message = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
        Log("messages.MessageSend(" + Hex(message->GetType()) + "," + Hex(message->GetData1()) + "," +
            Hex(message->GetData2()) + ")");
        return Answered<bool>(1);
    });
    languages.Get(&cIGZLanguageManager::GetLanguageUtility,
                  [this](const uint32_t *a) { return a[0] == 0 && hasLanguage ? U(language.get()) : 0u; });
    language.Do(SlotOf(&cIGZLanguageUtility::FormatInteger), 3, [](const uint32_t *a) {
        const int64_t value = static_cast<int64_t>(static_cast<uint64_t>(a[1]) << 32 | a[0]);
        reinterpret_cast<cIGZString *>(a[2])->FromChar(("n" + N(value)).c_str()); // short: no allocation
        return Answered<bool>(1);
    });
}

void World::SetWindow()
{
    mainWindow.width = 800;
    mainWindow.height = 601;
    window.faces[cIGZWinProcHost::kIID] = &host;
    controls.Get(&cIGZScriptableControlSet::GetWindowAt, [this](const uint32_t *a) {
        if (a[0] != 0) Log("controls.GetWindowAt(" + Hex(a[0]) + ")");
        return scriptHasWindow ? U(window.get()) : 0u;
    });
    controls.Spy(&cIGZScriptableControlSet::SetOwnsWindows, "SetOwnsWindows");
    HostWindow(host, window, &hostAnswer);
}

void World::SetSim()
{
    names[&model] = "model";
    target.faces[cITSPerson::kIid] = &person;
    boundObject.faces[cITSPerson::kIid] = &person;
    target.Get(&cITSObject::GetArgument, [this](const uint32_t *a) {
        if (a[0] > 1) Log("target.GetArgument(" + Hex(a[0]) + ")");
        return a[0] > 1 ? 0u : uint32_t(uint16_t(arguments[a[0]]));
    });
    target.Spy(&cITSObject::SetArgument, "SetArgument");
    handle.Get(&cITSObjectHandle::GetObjectId, [] { return 0xfffeu; }); // -2
    handle.Get(&ifaces::cTSTreeStackElem::GetLocalCount, [this] { return uint32_t(locals.size()); });
    handle.Get(&ifaces::cTSTreeStackElem::GetLocal, [this](const uint32_t *a) {
        if (a[0] >= locals.size()) Log("handle.GetLocal(" + Hex(a[0]) + ")");
        return a[0] < locals.size() ? uint32_t(uint16_t(locals[a[0]])) : 0u;
    });

    person.Get(&cITSPerson::GetSimObject, [this] { return U(simObject.get()); });
    person.Get(&cITSPerson::GetPersonData, [](const uint32_t *a) {
        if (a[0] != 0x3d || a[1] != 1) Log("person.GetPersonData(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        return 0x3333fff1u; // a family number is a half word
    });
    person.Get(&cITSPerson::GetSimRow, [this] { return simRow; });
    person.Get(&cITSPerson::BodyKind, [this] { return bodyKind; });
    person.Get(&cITSPerson::GetAgeFlag, [this] { return ageFlag; });
    person.Get(&cITSPerson::GetGenderFlag, [this] { return genderFlag; });
    simObject.Spy(&cITSObject::QueryComponent, "QueryComponent", [this](const uint32_t *a) {
        if (!hasModel) return 0u;
        ++model.net;
        Out(a[2], &model);
        return 1u;
    });
    simObject.Get(&cITSObject::GetObjectInfo, [this] { return hasInfo ? U(info.get()) : 0u; });
    info.Get(&cITSObjectSelector::GetGUID, [] { return 0x51d1d5u; });
    info.Get(&cITSObjectSelector::GetSourceFileRef, [this] { return U(fileRef.get()); });
    fileRef.Get(&cITSObjectFileRef::GetGroup, [] { return 0x6e0f11eu; });

    families.Spy(&cITSFamilyManager::GetFamily, "GetFamily",
                 [this](const uint32_t *) { return hasFamily ? U(family.get()) : 0u; });
    family.Do(SlotOf(&cITSFamily::CollectObjectsOfGroup1), 1, [this](const uint32_t *a) {
        auto *list = reinterpret_cast<ServiceRefVector *>(a[0]);
        list->PushBack(nullptr);
        for (ClothesThing *item : clothes) list->PushBack(item->get());
        return 1u;
    });
    family.Do(SlotOf(&cITSFamily::CountOutfitCombinations), 4, [this](const uint32_t *a) {
        const auto *objects4 = reinterpret_cast<const ServiceRefVector *>(a[3]);
        std::string text = "family.CountOutfitCombinations(" + Hex(a[0]) + "," + Hex(a[1]) + "," + Hex(a[2]) + ",{";
        if (objects4 != nullptr)
            for (void **object = objects4->mFirst; object != objects4->mLast; ++object) text += Tag(*object) + " ";
        Log(text + (objects4 != nullptr ? "})" : "none})"));
        if (objects4 == nullptr) return 5u;
        const auto it = combinations.find({a[0], a[1]});
        return it == combinations.end() ? 5u : static_cast<uint32_t>(it->second);
    });
}

void World::SetLot()
{
    gameState.Get(&ifaces::cITSGameStateController::GetNeighborhoodSubInfo, [this] { return U(lot.get()); });
    lot.Get(&ifaces::cITSLotInfo::GetLotNumber, [] { return 0x17; });
    neighborhood.Spy(&cITSNeighborhood::GetLotInventory, "GetLotInventory",
                     [this](const uint32_t *) { return hasInventory ? U(inventory.get()) : 0u; });
    // The two iterators, through a hidden pointer.
    inventory.Do(SlotOf(&cITSInventory::TokensBegin), 1, [this](const uint32_t *a) {
        Out(a[0], tokens.data());
        return a[0];
    });
    inventory.Do(SlotOf(&cITSInventory::TokensEnd), 1, [this](const uint32_t *a) {
        Out(a[0], tokens.data() + tokens.size());
        return a[0];
    });
    inventory.Spy(&cITSInventory::AddToken, "AddToken");
}

void World::SetSkins()
{
    using View = cITSWinSimView;
    using Shape = cITSWinSceneDBShape;
    simView.Get(&View::AsShape, [this] { return U(shape.get()); });
    simView.Spy(&View::SetSim, "SetSim");
    simView.Spy(&View::SetOutfit, "SetOutfit");
    simView.Spy(&View::ApplyBodyMorphs, "ApplyBodyMorphs");
    simView.Get(&View::QueryOutfitInterface, [this](const uint32_t *a) {
        if (!hasTreeNode) return 0u;
        treeNode.HandOut(a[1]);
        return 1u;
    });
    simView.Spy(&View::SetCameraAngle, "SetCameraAngle");
    simView.Spy(&View::SetZoomFactor, "SetZoomFactor");
    shape.Spy(&Shape::SetShapeNodeSimple, "SetShapeNodeSimple");
    shape.Spy(&Shape::SetViewerRotation, "SetViewerRotation");
    shape.Spy(&Shape::LoadLighting, "LoadLighting");
    shape.Spy(&Shape::InitAnimation, "InitAnimation");
    shape.Spy(&Shape::SetRotationControl, "SetRotationControl");

    const auto find = [this](const char *what, const uint32_t *key, uint32_t iid, uint32_t out) {
        Log(std::string(what) + "(" + KeyText(key) + "," + Hex(iid) + ")");
        if (iid == clothing::kOutfitIid) {
            if (outfitLoads) outfit.HandOut(out);
            return outfitLoads;
        }
        const auto it = skins.find(key[2]);
        if (it == skins.end() || it->second->faces.count(iid) == 0) return false;
        it->second->faces[iid]->HandOut(out);
        return true;
    };
    persist.Do(SlotOf(&cITSPersistSystem::GetResource), 5, [find](const uint32_t *a) {
        if (a[3] != 0 || a[4] != 0) Log("persist.GetResource's last two " + Hex(a[3]) + "," + Hex(a[4]));
        // The answer is the low byte; the declaration says a word.
        return Answered<bool>(find("persist.GetResource", reinterpret_cast<const uint32_t *>(a[0]), a[1], a[2]));
    });
    persist.Spy(&cITSPersistSystem::SaveResource, "SaveResource");
    catalog.Do(SlotOf(&nTSCASCore::cITSSkinCatalog::ApplyEntry), 3, [find](const uint32_t *a) {
        return Answered<bool>(find("catalog.ApplyEntry", reinterpret_cast<const uint32_t *>(a[0]), a[1], a[2]));
    });

    using Cas = nTSCASCore::cITSCASSystem;
    cas.SpyWide<22>(&Cas::HasFragments, "HasFragments",
                    [this](const uint32_t *a) { return uint32_t(agesInStock.count(a[0])); });
    cas.SpyWide<23>(&Cas::QueryFragments, "QueryFragments", [this](const uint32_t *a) {
        auto *out = reinterpret_cast<nTSCASCore::CASItemVector *>(a[1]);
        for (SkinThing *skin : offered) {
            nTSCASCore::CASItem item{};
            if (skin != nullptr) item.refs[nTSCASCore::CASItem::kRefBinSkin] = skin->skin.As<cIGZUnknown>();
            out->push_back(item);
        }
        return uint32_t(offered.size());
    });
    cas.Spy(&Cas::LoadResource, "LoadResource", [this](const uint32_t *a) {
        const auto it = skins.find(reinterpret_cast<const uint32_t *>(a[0])[2]);
        if (it == skins.end()) return 0u;
        it->second->skin.HandOut(a[2]);
        return 1u;
    });
    cas.SpyWide<32>(&Cas::FindSkinPart, "FindSkinPart",
                    [this](const uint32_t *) { return fittingHair != nullptr ? U(fittingHair->skin.get()) : 0u; });
}

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

namespace {

std::set<void *> gServiceBlocks;
void *gGameAllocate, *gGameFree;
void *__fastcall ServiceAllocate(void *self, void *, uint32_t bytes)
{
    void *block = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(gGameAllocate)(self, bytes);
    difftest::NotCounted notCounted;
    if (gFakeDepth == 0) gServiceBlocks.insert(block);
    return block;
}
void __fastcall ServiceFree(void *self, void *, void *block)
{
    {
        difftest::NotCounted notCounted;
        gServiceBlocks.erase(block);
    }
    reinterpret_cast<void(__thiscall *)(void *, void *)>(gGameFree)(self, block);
}

float __fastcall StandGetFloat(const cTSUIPropertyTable *, void *, const char *key)
{
    const InFake inFake;
    const auto it = gFloats.find(key);
    return it == gFloats.end() ? 0.0f : it->second;
}
uint32_t __fastcall StandGetNumber(const cTSUIPropertyTable *, void *, const char *key, uint32_t hex)
{
    const InFake inFake;
    const auto it = gNumbers.find(key);
    return it == gNumbers.end() ? 0u : (hex & 0xff) != 0 ? it->second + 0x10000 : it->second; // how it was read shows
}
bool __fastcall StandLoadFromChild(cTSUIPropertyTable *, void *, void *window, uint32_t id)
{
    if (id == 0x3000) return false; // the grid's own; its test covers it
    Log("LoadFromChild(" + Tag(window) + "," + Hex(id) + ")");
    return true;
}
cIGZCOM *StandGZCOM() { return gWorld->com.As<cIGZCOM>(); }

// The script of a dialog hands its controls out; that of a thumbnail makes its window and tells its procedure.
bool __cdecl StandLoadUIScript(uint32_t instance, cIGZUnknown *argument, cIGZWinProc *procedure,
                               cIGZScriptableControlSet **out, bool screenSized)
{
    Log("LoadUIScript(" + Hex(instance) + "," + Tag(argument) + "," + (procedure == nullptr ? "null" : "procedure") + "," +
        N(screenSized) + ")");
    if (procedure == nullptr) {
        const InFake inFake;
        if (gWorld->scriptHasSet) gWorld->controls.HandOut(U(out));
        return gWorld->scriptLoads;
    }
    if (!gWorld->cellLoads) return false;
    WindowThing *cell = nullptr;
    {
        const InFake inFake;
        gWorld->cellProcedure = procedure;
        cell = &gWorld->NewCell(argument == nullptr ? nullptr : WindowAt(argument));
    }
    WindowMessage message{}; // what the thumbnail allocates then is counted
    cc_test::CallSlot<bool>(procedure, 6, cell->get(), &message);
    return true;
}
void StandServiceCallWithHeld(const void *window, uint32_t result)
{
    Log("EndModal(" + Tag(window) + "," + Hex(result) + ")");
}
uint8_t __cdecl StandSetWindowEnabled(Win *window, uint32_t id, uint32_t enabled)
{
    Log("SetWindowEnabled(" + Tag(window) + "," + Hex(id) + "," + Hex(enabled & 0xff) + ")");
    return 1;
}
void __cdecl StandEnableOnlyInRange(void *window, uint32_t first, uint32_t count, uint32_t selected)
{
    Log("EnableOnlyInRange(" + Tag(window) + "," + Hex(first) + "," + Hex(count) + "," + Hex(selected) + ")");
}
bool StandSetChildFlagNotify(Win *window, uint32_t id, uint32_t value, uint32_t notify)
{
    Log("SetChildFlagNotify(" + Tag(window) + "," + Hex(id) + "," + Hex(value & 0xff) + "," + Hex(notify & 0xff) + ")");
    return true;
}
void *__cdecl StandParseGuidText(void *out, const char *text) // the key's first word is the text's first 32 bits
{
    const Key key{static_cast<uint32_t>(std::strtoul(text, nullptr, 16)), static_cast<uint32_t>(std::strlen(text)), 0, 0};
    std::memcpy(out, &key, 16);
    return out;
}
void StandUndoSkins(void *node, uint32_t word) { Log("UndoSkinsWithWord(" + Tag(node) + "," + Hex(word) + ")"); }
cRZString *__cdecl StandMakeMoneyString(int32_t amount)
{
    const InFake inFake;
    static cRZString sText;
    sText.FromChar(("$" + N(amount)).c_str()); // short: no allocation
    return &sText;
}
cRZString *__cdecl StandSprintf(cRZString *self, const char *format, ...)
{
    char text[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    self->mString = text;
    return self;
}
cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t type)
{
    Log("text " + Hex(table & 0xffff) + "," + Hex(entry & 0xffff) + "," + Hex(group) + "," + Hex(type));
    self->ConstructEmpty();
    self->mString.FromChar("a text"); // short: no allocation
    return self;
}

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
int __cdecl GameAtexit(void(__cdecl *)()) { return 0; }

} // namespace

long ServiceBlocks() { return static_cast<long>(gServiceBlocks.size()); }
void ForgetServiceBlocks() { gServiceBlocks.clear(); }

struct Stands::Patches {
    shape::CodePatch newPatch{0x824632u, Code(&GameNew)}, deletePatch{0x824624u, Code(&GameDelete)},
        atexitPatch{0x824cbeu, Code(&GameAtexit)};
    shape::StandIn getFloat{0x744c97, &cTSUIPropertyTable::GetFloat, &StandGetFloat};
    shape::StandIn getNumber{0x744e3c, &cTSUIPropertyTable::GetNumber, &StandGetNumber};
    shape::StandIn loadFromChild{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadFromChild};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadUIScript};
    shape::StandIn endModal{0xb41750, &ServiceCallWithHeld, &StandServiceCallWithHeld};
    shape::StandIn windowEnabled{0x93526f, &SetWindowEnabled, &StandSetWindowEnabled};
    shape::StandIn onlyInRange{0x9350d2, &GZWinEnableOnlyInRange, &StandEnableOnlyInRange};
    shape::StandIn childFlag{0x9352d8, &SetChildFlagNotify, &StandSetChildFlagNotify};
    shape::StandIn parseGuid{0x4f8eb0, &hexparse::ParseGuidText, &StandParseGuidText};
    shape::StandIn undoSkins{0xaea4b0, &nGZSceneGraph::UndoSkinsWithWord, &StandUndoSkins};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMakeMoneyString};
    shape::StandIn sprintf{0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf};
    shape::StandIn tableText{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandTableText};
};

Stands::Stands() : patches(std::make_unique<Patches>())
{
    gFloats.clear();
    gNumbers.clear();
    void **serviceVTable = *static_cast<void ***>(*GameAddress<void *>(0x10c95d4)); // the scope's own copy
    gGameAllocate = std::exchange(serviceVTable[3], reinterpret_cast<void *>(&ServiceAllocate));
    gGameFree = std::exchange(serviceVTable[4], reinterpret_cast<void *>(&ServiceFree));
}
Stands::~Stands()
{
    void **serviceVTable = *static_cast<void ***>(*GameAddress<void *>(0x10c95d4));
    serviceVTable[3] = gGameAllocate;
    serviceVTable[4] = gGameFree;
    gFloats.clear();
    gNumbers.clear();
    gServiceBlocks.clear();
}

void SameLogs(difftest::Context &ctx, const std::string &what, const std::vector<std::string> &original,
              const std::vector<std::string> &ours)
{
    ++ctx.cases;
    for (size_t i = 0; i < original.size() || i < ours.size(); ++i) {
        const char *a = i < original.size() ? original[i].c_str() : "(nothing)";
        const char *b = i < ours.size() ? ours[i].c_str() : "(nothing)";
        if (std::strcmp(a, b) != 0) {
            ctx.Fail("%s: line %zu\n  original: %s\n  ours:     %s\n  after:    %s", what.c_str(), i, a, b,
                     i > 0 ? original[i - 1].c_str() : "(start)");
            return;
        }
    }
}

} // namespace clothing_test
