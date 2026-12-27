#pragma once
// The world of the sim editor's tests (tests/ui_sim_editor_data.cpp, _base.cpp, _lite.cpp; lane 261223p): recording fakes
// for what the editors reach: the CAS system, the body part system, the genetics and neighbour managers, the persist system,
// the class factory, neighbours with their persons and genes, outfits that keep what is set on them, skins and a window.
//
// A fake's slot is named by the interface member it stands for (Thing::On(&cITSSimOutfitData::SetSkinTone, ...)): the slot
// number and the argument count come from the member pointer. The calls that change something are logged; getters are not,
// so neither their number nor their order is compared. A slot nobody gave an answer aborts the run by name.
// fakes: cITSSimOutfitData, cITSCASSystem, cITSCASBodyPartSystem, cITSNeighbor, cITSSimDNA, cITSGeneticsManager

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinEntry.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/PadSlots.h"
#include "gz/cIGZWin.h"
#include "ifaces/NbrOwnerInfo.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters.h"
#include "rz/cRZRandom.h"
#include "sg/SGUtilities.h"
#include "ts/NeighborQueries.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalogResource.h"
#include "ts/cTSGeneticsManager.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimDNA.h"
#include "ui/NeighborLookup.h"
#include "ui/SimEditorData.h"
#include "ui/cTSWinProcVanityDialogHelpers.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace simedit {

using cc_test::cfx::Dispatch;
using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using Key = cGZPersistResourceKey;
using Outfit = nTSCASCore::cITSSimOutfitData;
using Names = nTSCASCore::OutfitNameVector;
using CoatLayers = nTSCASCore::CoatLayerVector;

// ---- small helpers ----

inline uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
inline uint32_t Al(bool value) { return 0x7e57ab00u | (value ? 1u : 0u); }    // a bool answer: only al means anything
inline uint32_t Ax(uint32_t value) { return 0x7e570000u | (value & 0xffff); } // a 16-bit answer: only ax does
inline void Out(uint32_t address, const void *value) { std::memcpy(reinterpret_cast<void *>(address), &value, 4); }
inline std::string N(int32_t v) { return std::to_string(v); }
inline Key K(uint32_t type, uint32_t group = 0, uint32_t instance = 0, uint32_t resource = 0)
{
    Key key;
    const uint32_t words[4] = {type, group, instance, resource};
    std::memcpy(&key, words, 16);
    return key;
}
inline std::string KeyText(const void *key)
{
    if (key == nullptr) return "null";
    uint32_t w[4];
    std::memcpy(w, key, 16);
    return Hex(w[0]) + "/" + Hex(w[1]) + "/" + Hex(w[2]) + "/" + Hex(w[3]);
}
inline std::string FloatText(float v)
{
    uint32_t word;
    std::memcpy(&word, &v, 4);
    return Hex(word);
}
template <class List> std::string NamesText(const List &names)
{
    std::string text = "{";
    for (const auto &name : names) text += std::string(name.mString.c_str()) + " ";
    return text + "}";
}
inline std::string LayersText(const CoatLayers &layers)
{
    std::string text = "{";
    for (const auto &layer : layers)
        text += std::string(layer.mTexture.mString.c_str()) + "," + layer.mMask.mString.c_str() + "," +
                Hex(layer.mMaskAmount) + " ";
    return text + "}";
}
inline std::string ShapeText(const cRZString &name, float amount)
{
    return std::string(name.mString.c_str()) + "*" + FloatText(amount);
}
// Fills a caller's string; short, so that nothing is allocated.
inline void SetText(uint32_t string, const std::string &text)
{
    if (text.size() > 15) std::abort();
    static_cast<cIGZString *>(reinterpret_cast<void *>(uintptr_t(string)))->FromChar(text.c_str());
}
inline void Log(const std::string &line)
{
    difftest::NotCounted notCounted;
    gLog.push_back(line);
}
// What preparing a case logs is not compared.
inline void ClearLog()
{
    difftest::NotCounted notCounted;
    gLog.clear();
}

// ---- fakes ----

struct Scene;
inline Scene *gScene = nullptr;
std::string Tag(const void *p);

template <size_t> using Word = uint32_t;
template <int Slot, class Seq> struct Wide;
template <int Slot, size_t... I> struct Wide<Slot, std::index_sequence<I...>> {
    static uint32_t __fastcall Call(void *self, void *, Word<I>... args)
    {
        const uint32_t words[] = {args...};
        return Dispatch(self, Slot, words);
    }
};

// The slot and the stack words of an interface's member.
template <class M> int SlotNumber(M member)
{
    uint32_t offset = 0;
    if (!shape::VcallThunkOffset(shape::MemberCodeWord(member), &offset)) std::abort();
    return static_cast<int>(offset / 4);
}
template <class M> struct Member;
template <class R, class C, class... A> struct Member<R (C::*)(A...)> {
    // A reference is a pointer; a returned struct is written through a hidden first argument.
    template <class T> using Passed = std::conditional_t<std::is_reference_v<T>, void *, T>;
    static constexpr int kArity = int(shape::Words<Passed<A>...>()) + (std::is_class_v<R> ? 1 : 0);
};

// A counted fake: the net count of what was taken and not given back.
struct Thing : Fake {
    using Body = std::function<uint32_t(const uint32_t *)>;
    int net = 0;

    explicit Thing(const std::string &name) : Fake(name.c_str())
    {
        Do(1, 0, [this](const uint32_t *) { return ++net, 2u; });
        Do(2, 0, [this](const uint32_t *) { return --net, 1u; });
    }
    Thing(const Thing &) = delete;
    Thing &operator=(const Thing &) = delete;

    void Do(int slot, int arity, Body body)
    {
        obj.table[size_t(slot)] = cc_test::cfx::Tramp(arity, slot);
        obj.handlers[size_t(slot)] = [body = std::move(body)](void *, const uint32_t *args) {
            difftest::NotCounted notCounted;
            return body(args);
        };
    }
    template <class M> void On(M member, Body body)
    {
        static_assert(Member<M>::kArity <= 5, "use OnWide");
        Do(SlotNumber(member), Member<M>::kArity, std::move(body));
    }
    template <int Slot, class M> void OnWide(M member, Body body)
    {
        if (SlotNumber(member) != Slot) std::abort();
        Do(Slot, 0, std::move(body));
        obj.table[Slot] = reinterpret_cast<void *>(&Wide<Slot, std::make_index_sequence<Member<M>::kArity>>::Call);
    }
    template <class M> void Answer(M member, std::function<uint32_t()> value)
    {
        On(member, [value = std::move(value)](const uint32_t *) { return value(); });
    }
    // Logs the call. `kinds`: a letter for each argument: x a word, h its low half, b its low byte, k a key, p a pointer to
    // something known, t a text, s a string, n a list of names.
    std::string Text(const char *name, const char *kinds, const uint32_t *a) const;
    template <class M> void Says(M member, const char *name, const char *kinds, uint32_t answer = 1)
    {
        if (int(std::strlen(kinds)) != Member<M>::kArity) std::abort();
        On(member, [=, this](const uint32_t *a) {
            Log(Text(name, kinds, a));
            return answer;
        });
    }
    void HandOut(uint32_t address)
    {
        ++net;
        Out(address, get());
    }
    template <class T> T *As() { return static_cast<T *>(get()); }
};

inline std::string Thing::Text(const char *name, const char *kinds, const uint32_t *a) const
{
    std::string line = obj.label + "." + name + "(";
    for (; *kinds != 0; ++kinds, ++a) {
        const void *const p = reinterpret_cast<const void *>(uintptr_t(*a));
        switch (*kinds) {
        case 'x': line += Hex(*a); break;
        case 'h': line += Hex(*a & 0xffff); break;
        case 'b': line += Hex(*a & 0xff); break;
        case 'k': line += KeyText(p); break;
        case 'p': line += Tag(p); break;
        case 't': line += static_cast<const char *>(p); break;
        case 's': line += static_cast<const cIGZString *>(p)->ToChar(); break;
        case 'n': line += NamesText(*static_cast<const Names *>(p)); break;
        default: std::abort();
        }
        line += ",";
    }
    return line + ")";
}

// An outfit: what is set on it is what it answers.
struct OutfitThing : Thing {
    Key key = K(0xac598eac, 0x77, 1, 0), skinTone = K(5, 6, 7, 8), hairTone = K(3), eyeColor = K(0x15, 6, 7, 8),
        altEyeColor = K(0x25, 6, 7, 8), skeleton = K(0x55, 6, 7, 8), petOptions[2] = {K(0x35, 6, 7, 8), K(0x45, 6, 7, 8)};
    uint32_t ages = 8, genders = 2, species = 1, allowedParts = 0x123, coatFlags = 0x33, validParts = 0x7ff, fitness = 1;
    CoatLayers coatLayers;
    Names psdNames, pbdNames, paccNames;
    nTSCASCore::CoatShapeMod coatShape;
    std::map<std::pair<uint32_t, uint32_t>, nTSCASCore::ResourceKeyVector> partKeys; // by (part, category bit)
    bool meshOverlays = true, keepsSkins = true;
    bool logsFinds = false; // for the function that only looks

    explicit OutfitThing(const std::string &name) : Thing(name)
    {
        On(&cIGZPersistResource::GetKey, [this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &key, 16);
            return a[0];
        });
        Answer(&Outfit::GetAges, [this] { return ages; });
        Answer(&Outfit::GetGenders, [this] { return genders; });
        Answer(&Outfit::GetSpecies, [this] { return species; });
        Answer(&Outfit::GetAllowedParts, [this] { return allowedParts; });
        Answer(&Outfit::GetActiveCategory, [] { return 1u; }); // 0x5eb6ae drops the answer
        Answer(&Outfit::GetCoatFlags, [this] { return coatFlags; });
        Answer(&Outfit::GetCoatLayers, [this] { return U(&coatLayers); });
        Answer(&Outfit::GetPsdNames, [this] { return U(&psdNames); });
        Answer(&Outfit::GetPbdNames, [this] { return U(&pbdNames); });
        Answer(&Outfit::GetPaccNames, [this] { return U(&paccNames); });
        Answer(&Outfit::GetCoatShapeMod, [this] { return U(&coatShape); });
        On(&Outfit::GetPetBodyOption, [this](const uint32_t *a) {
            if (a[0] > 1) Log(obj.label + ".GetPetBodyOption(" + Hex(a[0]) + ")");
            return U(&petOptions[a[0] & 1]);
        });
        Keeps(&Outfit::GetSkinTone, &Outfit::SetSkinTone, "SetSkinTone", skinTone);
        Keeps(&Outfit::GetHairTone, &Outfit::SetHairTone, "SetHairTone", hairTone);
        Keeps(&Outfit::GetEyeColor, &Outfit::SetEyeColor, "SetEyeColor", eyeColor);
        Keeps(&Outfit::GetAltEyeColor, &Outfit::SetAltEyeColor, "SetAltEyeColor", altEyeColor);
        Stores(&Outfit::SetAges, "SetAges", ages);
        Stores(&Outfit::SetGenders, "SetGenders", genders);
        Stores(&Outfit::SetSpecies, "SetSpecies", species);
        Stores(&Outfit::SetCoatFlags, "SetCoatFlags", coatFlags);
        On(&Outfit::SetPetBodyOption, [this](const uint32_t *a) {
            Log(Text("SetPetBodyOption", "xk", a));
            std::memcpy(&petOptions[a[0] & 1], reinterpret_cast<void *>(uintptr_t(a[1])), 16);
            return 1u;
        });
        StoresNames(&Outfit::SetPsdNames, "SetPsdNames", psdNames);
        StoresNames(&Outfit::SetPbdNames, "SetPbdNames", pbdNames);
        StoresNames(&Outfit::SetPaccNames, "SetPaccNames", paccNames);
        On(&Outfit::SetCoatLayers, [this](const uint32_t *a) {
            const auto &layers = *reinterpret_cast<const CoatLayers *>(uintptr_t(a[0]));
            Log(obj.label + ".SetCoatLayers(" + LayersText(layers) + ")");
            if (&layers != &coatLayers) coatLayers = CoatLayers(layers);
            return 1u;
        });
        On(&Outfit::SetCoatShapeMod, [this](const uint32_t *a) {
            const auto &mod = *reinterpret_cast<const nTSCASCore::CoatShapeMod *>(uintptr_t(a[0]));
            Log(obj.label + ".SetCoatShapeMod(" + ShapeText(mod.mName, mod.mAmount) + ")");
            coatShape.mName.mString = mod.mName.mString;
            coatShape.mAmount = mod.mAmount;
            return 1u;
        });
        On(&Outfit::FindPartKeys, [this](const uint32_t *a) {
            if (logsFinds) Log(Text("FindPartKeys", "xx", a));
            const auto it = partKeys.find({a[0], a[1]});
            return it == partKeys.end() ? 0u : U(&it->second);
        });
        On(&Outfit::HasPartKeys, [this](const uint32_t *a) {
            if ((a[2] & 0xff) != 0) Log(Text("HasPartKeys", "xxb", a));
            return Al(partKeys.count({a[0], a[1]}) != 0);
        });
        On(&Outfit::ApplyMeshOverlays, [this](const uint32_t *a) {
            Log(Text("ApplyMeshOverlays", "x", a));
            return Al(meshOverlays);
        });
        Says(&Outfit::CopyFrom, "CopyFrom", "px");
        Says(&Outfit::MergeFrom, "MergeFrom", "p", Al(true));
        Says(&Outfit::SetValidParts, "SetValidParts", "x");
        Says(&Outfit::SetPartKey, "SetPartKey", "xxk");
        Says(&Outfit::AddPartKey, "AddPartKey", "xxk");
        Says(&Outfit::ClearPartKeys, "ClearPartKeys", "xx");
        Says(&Outfit::SelectDefaultSkeleton, "SelectDefaultSkeleton", "");
        Says(&Outfit::SetActiveCategory, "SetActiveCategory", "x");
        Says(&Outfit::CopyCategoriesFrom, "CopyCategoriesFrom", "pxxb");
        Says(&Outfit::SetFitness, "SetFitness", "x");
        Says(&Outfit::RandomizeMissing, "RandomizeMissing", "xx");
        Says(&Outfit::ClearCategory, "ClearCategory", "x");
        Says(&Outfit::ClearAllPartKeys, "ClearAllPartKeys", "");
        Says(&Outfit::SelectSkinToneParts, "SelectSkinToneParts", "");
        Says(&Outfit::RemovePartKey, "RemovePartKey", "xxk", Al(true));
        Answer(&Outfit::GetSkeletonKey, [this] { return U(&skeleton); });
        Says(&Outfit::SetSkeletonKey, "SetSkeletonKey", "k");
        Answer(&Outfit::GetFitness, [this] { return fitness; });
        Answer(&Outfit::GetKeptSkinsModel, [this] { return keepsSkins ? U(this) : 0u; });
        OnWide<97>(&Outfit::AttachSkin, [this](const uint32_t *a) { return Log(Text("AttachSkin", "pppxtb", a)), 1u; });
        Answer(&Outfit::GetValidParts, [this] { return validParts; });
    }
    template <class Get, class Set> void Keeps(Get get, Set set, const char *name, Key &value)
    {
        Answer(get, [&value] { return U(&value); });
        On(set, [this, name, &value](const uint32_t *a) {
            Log(Text(name, "k", a));
            std::memcpy(&value, reinterpret_cast<void *>(uintptr_t(a[0])), 16);
            return 1u;
        });
    }
    template <class Set> void Stores(Set set, const char *name, uint32_t &value)
    {
        On(set, [this, name, &value](const uint32_t *a) {
            Log(Text(name, "x", a));
            value = a[0];
            return 1u;
        });
    }
    template <class Set> void StoresNames(Set set, const char *name, Names &value)
    {
        On(set, [this, name, &value](const uint32_t *a) {
            Log(Text(name, "n", a));
            const auto &names = *reinterpret_cast<const Names *>(uintptr_t(a[0]));
            if (&names != &value) value = Names(names);
            return 1u;
        });
    }
    void Wear(uint32_t part, uint32_t categoryBit, uint32_t count)
    {
        difftest::NotCounted notCounted;
        auto &keys = partKeys[{part, categoryBit}];
        for (uint32_t i = 0; i < count; ++i) keys.push_back(K(part, categoryBit, i, 0x100 + i));
    }
};

// A skin of the catalog.
struct SkinThing : Thing {
    Thing base;
    Key key;
    SkinThing(const std::string &name, const Key &skinKey) : Thing(name), base(name + ".base"), key(skinKey)
    {
        Answer(&nTSCASCore::cITSSkinEntry::GetSkinEntryBase, [this] { return U(base.get()); });
        base.On(&nTSCASCore::cITSSkinEntryBase::GetKey, [this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &key, 16);
            return a[0];
        });
    }
};

// The model of a person (cISimEditorPersonModel, ui/SimEditorData.h): it is counted through its first virtual base and a
// scene node through the second, so the fake is a real class of the same shape. The scene helpers are stood in for.
class ModelAggregate : public cIGZUnknown {};
class ModelParent : public padslots::PadAfter<cIGZUnknown, 31> {
public:
    virtual void *GetParent() = 0; // slot 34
};
class ModelLoader : public padslots::PadAfter<ModelParent, 43> {
public:
    virtual bool LoadModel(const char *name, uint32_t reload) = 0; // slot 78
};
class ModelNode : public padslots::PadAfter<ModelLoader, 4> {
public:
    virtual void UpdateLayerTags() = 0; // slot 83
};
class ModelShape : public virtual ModelAggregate, public virtual ModelNode {
public:
    virtual void Unused0() = 0;
    virtual void Unused1() = 0;
    virtual void Unused2() = 0;
    virtual void Unused3() = 0;
    virtual void Unused4() = 0;
    virtual void Unused5() = 0;
    virtual void Unused6() = 0;
    virtual void Unused7() = 0;
    virtual void ApplyAgeAndOutfit(int32_t kind, uint32_t hasPacked, uint32_t packed, uint32_t parts, uint32_t flag) = 0;
    virtual void ApplyMorphs() = 0;
};
class Model : public ModelShape {
public:
    int net = 0;
    void *parent = nullptr; // the node that holds it
    bool QueryInterface(uint32_t, void **) override { return false; }
    void *GetParent() override { return parent; }
    bool LoadModel(const char *name, uint32_t reload) override
    {
        Log(std::string("model.LoadModel(") + (name ? name : "null") + "," + Hex(reload & 0xff) + ")");
        return true;
    }
    void UpdateLayerTags() override { Log("model.UpdateLayerTags()"); }
    void ApplyMorphs() override { Log("model.ApplyMorphs()"); }
    uint32_t AddRef() override { return ++net, 2; }
    uint32_t Release() override { return --net, 1; }
    void Unused0() override { std::abort(); }
    void Unused1() override { std::abort(); }
    void Unused2() override { std::abort(); }
    void Unused3() override { std::abort(); }
    void Unused4() override { std::abort(); }
    void Unused5() override { std::abort(); }
    void Unused6() override { std::abort(); }
    void Unused7() override { std::abort(); }
    void ApplyAgeAndOutfit(int32_t kind, uint32_t hasPacked, uint32_t packed, uint32_t parts, uint32_t flag) override
    {
        Log("model.ApplyAgeAndOutfit(" + Hex(uint32_t(kind)) + "," + Hex(hasPacked) + "," + Hex(packed) + "," + Hex(parts) + "," +
            Hex(flag) + ")");
    }
};

// A neighbour with its person data and the file that came from.
struct NeighborThing : Thing {
    Thing personData, file, catalog;
    std::map<int32_t, uint32_t> attributes;
    uint32_t id, lifeStage = 5, ages = 8, genders = 1;
    bool gender0 = false, hasPersonData = true, hasFile = true, hasCatalog = true;
    uint32_t species = 1; // a mask
    std::string fileName = "N001", description; // the character file's name, and the text in its catalog resource
    uint32_t personDataId = 0x51d1d5;

    NeighborThing(const std::string &name, uint32_t neighborId)
        : Thing(name), personData(name + ".personData"), file(name + ".file"), catalog(name + ".catalog"),
          id(neighborId)
    {
        Answer(&cITSNeighbor::GetId, [this] { return Ax(id); });
        Answer(&cITSNeighbor::GetPersonData, [this] { return hasPersonData ? U(personData.get()) : 0u; });
        Answer(&cITSNeighbor::GetPersonDataId, [this] { return personDataId; });
        On(&cITSNeighbor::GetAttribute, [this](const uint32_t *a) { return Ax(attributes[int32_t(a[0])]); });
        On(&cITSNeighbor::SetAttribute, [this](const uint32_t *a) {
            Log(Text("SetAttribute", "xh", a));
            attributes[int32_t(a[0])] = a[1] & 0xffff;
            return 1u;
        });
        Answer(&cITSNeighbor::GetGenderMask, [this] { return genders; });
        Answer(&cITSNeighbor::GetAgeMask, [this] { return ages; });
        Answer(&cITSNeighbor::IsGender0, [this] { return Al(gender0); });
        Answer(&cITSNeighbor::GetLifeStage, [this] { return lifeStage; });
        personData.Answer(&ifaces::cITSObjectSelector::GetGUID, [this] { return personDataId; });
        personData.Answer(&ifaces::cITSObjectSelector::GetSourceFileRef, [this] { return hasFile ? U(file.get()) : 0u; });
        file.Answer(&ifaces::NbrOwnerInfo::GetValue, [] { return 0x6e0f11eu; });
        Answer(&cITSNeighbor::GetSpeciesMask, [this] { return species; });
        personData.On(&ifaces::cITSObjectSelector::GetDisplayName, [this](const uint32_t *a) {
            SetText(a[0], fileName);
            return 1u;
        });
        personData.Says(&ifaces::cITSObjectSelector::SetNameText, "SetNameText", "t");
        personData.Answer(&ifaces::cITSObjectSelector::GetCatalogResource, [this] { return hasCatalog ? U(catalog.get()) : 0u; });
        catalog.On(&cITSCatalogResource::CopyDescription, [this](const uint32_t *a) {
            SetText(a[0], description);
            return Al(true);
        });
        catalog.Says(&cITSCatalogResource::SetName, "SetName", "s");
        catalog.Says(&cITSCatalogResource::SetFamilyName, "SetFamilyName", "s");
        catalog.Says(&cITSCatalogResource::SetDescription, "SetDescription", "s");
    }
};

// ---- the scene ----

constexpr uint32_t kCellFramework = 0x10c9378, kCellGlobals = 0x10cc288, kCellBody = 0x10faf70, kCellCAS = 0x10cc8ec,
                   kCellPersist = 0x10faf6c;

struct Scene {
    difftest::Context &ctx;
    const int side;    // 0 the original, 1 ours
    const bool direct; // a virtual function entered through its RVA (our hook's adapter), not through the vtable
    uiworld::Cells cells;
    std::map<const void *, std::string> names;
    std::vector<Thing *> all;
    std::vector<std::unique_ptr<Thing>> owned;
    long blocks = 0; // heap blocks taken and not given back

    Thing framework{"framework"}, timer{"timer"}, globals{"globals"}, genetics{"genetics"}, neighbors{"neighbors"},
        persist{"persist"}, resources{"resources"}, cas{"cas"}, body{"body"}, com{"com"}, dna{"dna"},
        newDNA{"newDNA"}, window{"window"};
    OutfitThing outfit{"outfit"}, stored{"stored"}; // the Sim's, and what the persist system has for the neighbour
    NeighborThing neighbor{"neighbor", 0x11}, created{"created", 0x22};
    Thing person{"person"}, simObject{"simObject"};
    SkinThing loadedSkin{"loadedSkin", K(0x81, 1, 2, 3)}, fittingSkin{"fittingSkin", K(0x91, 1, 2, 3)};
    Model model;
    std::map<int32_t, NeighborThing *> byId{{0x11, &neighbor}, {0x22, &created}};
    cRZString geneTexts[2];
    std::vector<nTSCASCore::CASItem> fragments;
    Names collected[3]; // what the body part system has: psd, pbd, pacc

    bool hasTimer = true, hasGenetics = true, hasNeighbors = true, hasPerson = true, hasModel = true, storedLoads = true,
         storesOutfit = true, skinLoads = true, skinFits = true;
    int32_t createdId = 0x22;
    int made = 0; // outfits the class factory made

    Scene(difftest::Context &context, int whichSide, bool directRoute)
        : ctx(context), side(whichSide), direct(directRoute), cells(context)
    {
        gScene = this;
        for (Thing *t : std::initializer_list<Thing *>{
                 &framework, &timer, &globals, &genetics, &neighbors, &persist, &resources, &cas, &body, &com, &dna, &newDNA, &window,
                 &outfit, &stored, &neighbor, &neighbor.personData, &neighbor.file, &neighbor.catalog, &created, &created.personData,
                 &created.file, &created.catalog,
                 &person, &simObject, &loadedSkin, &loadedSkin.base, &fittingSkin, &fittingSkin.base})
            Know(*t);
        names[static_cast<ModelShape *>(&model)] = "model";
        names[static_cast<ModelNode *>(&model)] = "model node";
        created.personDataId = 0x222;
        stored.ages = 4;
        SetServices();
        SetSim();
        SetBody();
        SetCAS();
        cells.Set(kCellFramework, framework.get());
        cells.Set(kCellGlobals, globals.get());
        cells.Set(kCellBody, body.get());
        cells.Set(kCellCAS, cas.get());
        cells.Set(kCellPersist, persist.get());
    }
    ~Scene() { gScene = nullptr; }
    Scene(const Scene &) = delete;
    Scene &operator=(const Scene &) = delete;

    void Know(Thing &thing)
    {
        names[thing.get()] = thing.obj.label;
        all.push_back(&thing);
    }

    uint32_t MakeOutfit(const uint32_t *a)
    {
        auto thing = std::make_unique<OutfitThing>("made" + N(++made));
        thing->ages = thing->genders = 0; // a new outfit is nobody's yet (0xb923bc, 0xb923c3)
        Know(*thing);
        Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ") = " + thing->obj.label);
        thing->HandOut(a[2]);
        owned.push_back(std::move(thing));
        return 1u;
    }
    void SetServices()
    {
        framework.Do(5, 3, [this](const uint32_t *a) { // GetSystemService
            if (a[0] != cGZTimerService::kServiceId || a[1] != cIGZTimerService::kIid)
                Log("framework.GetSystemService(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            else if (hasTimer) return timer.HandOut(a[2]), Al(true);
            return Al(false);
        });
        timer.Answer(&cIGZTimerService::GetTime, [] { return 0x12345u; });
        globals.Answer(&cITSGlobals::GetGeneticsManager, [this] { return hasGenetics ? U(genetics.get()) : 0u; });
        globals.Answer(&cITSGlobals::GetNeighborManager, [this] { return hasNeighbors ? U(neighbors.get()) : 0u; });
        neighbors.Says(&ifaces::cITSNeighborManager::RemoveNeighbor, "RemoveNeighbor", "p");
        genetics.On(&nTSGenetics::cITSGeneticsManager::GetDNA, [this](const uint32_t *a) {
            Log("genetics.GetDNA(" + Hex(a[0] & 0xffff) + ")");
            dna.HandOut(a[1]);
            return Al(true);
        });
        genetics.On(&nTSGenetics::cITSGeneticsManager::CreateDNA, [this](const uint32_t *a) {
            Log("genetics.CreateDNA()");
            newDNA.HandOut(a[0]);
            return Al(true);
        });
        genetics.Says(&nTSGenetics::cITSGeneticsManager::RandomizePersonality, "RandomizePersonality", "h", Al(true));
        genetics.Says(&nTSGenetics::cITSGeneticsManager::RandomizeFacialFeatures, "RandomizeFacialFeatures", "h", Al(true));
        com.Do(3, 3, [this](const uint32_t *a) { return MakeOutfit(a); }); // GetClassObject (a name with two members)
        persist.Answer(&cITSPersistSystem::GetResourceManager, [this] { return U(resources.get()); });
        persist.On(&cITSPersistSystem::GetResource, [this](const uint32_t *a) {
            Log("persist.GetResource(" + KeyText(reinterpret_cast<void *>(uintptr_t(a[0]))) + "," + Hex(a[1]) + "," + Hex(a[3]) +
                "," + Hex(a[4]) + ")");
            if (!storedLoads) return Al(false);
            stored.HandOut(a[2]);
            return Al(true);
        });
        resources.Says(&cIGZPersistResourceManager::ForgetResource, "ForgetResource", "k");
        window.Do(3, 1, [](const uint32_t *a) { // DoMessage
            Log("window.DoMessage(" + KeyText(reinterpret_cast<const void *>(uintptr_t(a[0]))) + ")"); // four words, like a key
            return 1u;
        });
    }

    void SetSim()
    {
        person.Answer(&ifaces::cITSPerson::GetPersonObject, [this] { return U(simObject.get()); });
        person.Says(&ifaces::cITSPerson::SetPersonData, "SetPersonData", "xxx");
        simObject.On(&ifaces::cTSObject::FindModelInterface, [this](const uint32_t *a) {
            Log("simObject.FindModelInterface(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (!hasModel) return Al(false);
            ++model.net;
            Out(a[2], static_cast<ModelShape *>(&model));
            return Al(true);
        });
        dna.On(&nTSGenetics::cITSSimDNA::GetGene, [this](const uint32_t *a) {
            Log("dna.GetGene(" + Hex(a[1]) + ")");
            // Two texts, counted for the caller.
            auto *const pair = static_cast<cIGZString **>(reinterpret_cast<void *>(uintptr_t(a[0])));
            for (int i = 0; i < 2; ++i) {
                geneTexts[i].AddRef();
                pair[i] = &geneTexts[i];
            }
            return a[0];
        });
        dna.On(&nTSGenetics::cITSSimDNA::SetGene, [](const uint32_t *a) {
            auto *const pair = static_cast<cIGZString *const *>(reinterpret_cast<const void *>(uintptr_t(a[1])));
            Log("dna.SetGene(" + Hex(a[0]) + "," + pair[0]->ToChar() + "," + pair[1]->ToChar() +
                (pair[0] == pair[1] ? ", one text)" : ")"));
            return Al(false);
        });
        newDNA.Says(&nTSGenetics::cITSSimDNA::CopyFrom, "CopyFrom", "p", Al(true));
        dna.Says(&nTSGenetics::cITSSimDNA::CopyFrom, "CopyFrom", "p", Al(true));
        dna.Says(&nTSGenetics::cITSSimDNA::CaptureAppearance, "CaptureAppearance", "px");
        dna.Says(&nTSGenetics::cITSSimDNA::SetStringGenes, "SetStringGenes", "nb");
        dna.Says(&nTSGenetics::cITSSimDNA::SetAdditionalStringGenes, "SetAdditionalStringGenes", "nb");
        geneTexts[0].AddRef(); // the scene's own
        geneTexts[1].AddRef();
    }

    template <class M> void Collects(M member, const char *name, const Names &have)
    {
        body.On(member, [this, name, &have](const uint32_t *a) {
            auto &out = *reinterpret_cast<nTSCASCore::NameVector *>(uintptr_t(a[0]));
            Log("body." + std::string(name) + "(" + N(int32_t(out.size())) + ")");
            for (const cRZString &each : have) {
                out.push_back(each);
                // The caller gives the text back; a fake's own blocks are not counted (NotCounted).
                if (out.back().mString.capacity() > 15) ++blocks;
            }
            return 1u;
        });
    }
    void SetBody()
    {
        using Body = nTSCASCore::cITSCASBodyPartSystem;
        body.Says(&Body::ClearData, "ClearData", "x");
        body.Says(&Body::ClearStacks, "ClearStacks", "");
        body.Says(&Body::SetAge, "SetAge", "x");
        body.Says(&Body::StoreBlockC8, "StoreBlockC8", "k");
        body.Says(&Body::StoreBlockB8, "StoreBlockB8", "k");
        body.Says(&Body::StoreBlockD8, "StoreBlockD8", "k");
        body.Says(&Body::StoreDword108, "StoreDword108", "x");
        body.Says(&Body::ApplyAllPasses, "ApplyAllPasses", "xxxx");
        body.Says(&Body::VisitIds, "VisitIds", "xx");
        body.Says(&Body::ApplyToChildren, "ApplyToChildren", "xxp");
        body.Says(&Body::SaveSnapshot, "SaveSnapshot", "x");
        body.Says(&Body::RestoreSnapshot, "RestoreSnapshot", "x");
        body.Says(&Body::ApplyGuidText, "ApplyGuidText", "txx");
        body.Says(&Body::ApplyModifierTexts, "ApplyModifierTexts", "n");
        body.Says(&Body::ApplyNamesValue0B, "ApplyNamesValue0B", "n");
        body.Says(&Body::ApplyNamesValue5, "ApplyNamesValue5", "n");
        body.Says(&Body::StoreKey, "StoreKey", "xk");
        body.OnWide<22>(&Body::ApplyAll, [this](const uint32_t *a) { return Log(body.Text("ApplyAll", "xxxxxx", a)), 1u; });
        body.OnWide<29>(&Body::CopyFrom, [this](const uint32_t *a) { return Log(body.Text("CopyFrom", "pbbbbbb", a)), 1u; });
        body.On(&Body::PushKind5, [](const uint32_t *a) {
            Log("body.PushKind5(" + LayersText(*reinterpret_cast<const CoatLayers *>(uintptr_t(a[0]))) + ")");
            return 1u;
        });
        body.On(&Body::PushKind6, [](const uint32_t *a) {
            const auto &mod = *reinterpret_cast<const nTSCASCore::NamedWeight *>(uintptr_t(a[0]));
            Log("body.PushKind6(" + ShapeText(mod.mName, mod.mWeight) + ")");
            return 1u;
        });
        Collects(&Body::ExportModifierTexts, "ExportModifierTexts", collected[0]);
        Collects(&Body::CollectNamesValue0B, "CollectNamesValue0B", collected[1]);
        Collects(&Body::CollectNamesValue5, "CollectNamesValue5", collected[2]);
    }

    void SetCAS()
    {
        using CAS = nTSCASCore::cITSCASSystem;
        cas.OnWide<5>(&CAS::CreateSim, [this](const uint32_t *a) {
            Log(cas.Text("CreateSim", "xxxxxxpx", a));
            return uint32_t(createdId);
        });
        cas.On(&CAS::RunOutfitJob, [this](const uint32_t *a) {
            Log(cas.Text("RunOutfitJob", "xxkkb", a));
            return Al(storesOutfit);
        });
        cas.On(&CAS::LoadResource, [this](const uint32_t *a) {
            Log("cas.LoadResource(" + KeyText(reinterpret_cast<void *>(uintptr_t(a[0]))) + "," + Hex(a[1]) + ")");
            if (!skinLoads) return Al(false);
            loadedSkin.HandOut(a[2]);
            return Al(true);
        });
        cas.OnWide<32>(&CAS::FindSkinPart, [this](const uint32_t *a) {
            Log(cas.Text("FindSkinPart", "xpxxkkx", a));
            return skinFits ? U(fittingSkin.get()) : 0u;
        });
        cas.On(&CAS::ApplyParts, [this](const uint32_t *a) { return Log(cas.Text("ApplyParts", "pkx", a)), Al(true); });
        cas.On(&CAS::ApplyMeshOverlay, [this](const uint32_t *a) {
            return Log(cas.Text("ApplyMeshOverlay", "pkxx", a)), Al(true);
        });
        cas.OnWide<23>(&CAS::QueryFragments, [this](const uint32_t *a) {
            const uint32_t shown[] = {a[0], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9]}; // 0x5039b0 never reads a[10]
            Log(cas.Text("QueryFragments", "pxxkkxxxx", shown));
            auto &out = *reinterpret_cast<nTSCASCore::CASItemVector *>(uintptr_t(a[1]));
            for (const nTSCASCore::CASItem &item : fragments) out.push_back(item);
            return uint32_t(fragments.size());
        });
    }

    // ---- calls

    // `rva` on the original's side, `ours` on ours.
    template <class R, class... Args> R Call(uint32_t rva, const void *ours, void *self, Args... args)
    {
        using Fn = R(__thiscall *)(void *, Args...);
        const Fn fn = side == 0 ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(const_cast<void *>(ours));
        return Counted([&] { return fn(self, args...); });
    }
    // The heap blocks the call leaves are counted.
    template <class Fn> auto Counted(Fn fn)
    {
        difftest::AllocationCounter counter;
        if constexpr (std::is_void_v<decltype(fn())>) {
            fn();
            blocks += long(counter.Blocks());
        } else {
            const auto result = fn();
            blocks += long(counter.Blocks());
            return result;
        }
    }

    std::string Counts() const
    {
        std::string counts = "counts ";
        for (const Thing *thing : all)
            if (thing->net != 0) counts += thing->obj.label + ":" + N(thing->net) + " ";
        return counts + "model:" + N(model.net);
    }
};

inline std::string Tag(const void *p)
{
    if (p == nullptr) return "null";
    const auto it = gScene->names.find(p);
    return it == gScene->names.end() ? "<unknown>" : it->second;
}

// ---- a Sim's data, whichever side made it ----

inline std::string KeysText(const SimOverlayKeys &keys)
{
    std::string text = "{";
    for (const auto &[layer, key] : keys) text += Hex(layer) + "=" + KeyText(&key) + " ";
    return text + "}";
}
// The model's holder has the model's own face, which is not its cIGZUnknown.
inline const void *ModelOf(const SimEditorData &d)
{
    const void *model;
    std::memcpy(&model, &d.mModel, sizeof model);
    return model;
}
inline void DumpSim(const SimEditorData &d, const char *when, bool allCategoriesSet = true)
{
    difftest::NotCounted notCounted;
    const std::string at = std::string(when) + ": ";
    Log(at + "person=" + Tag(d.mPerson.Get()) + " model=" + Tag(ModelOf(d)) + " neighbor=" + Tag(d.mNeighbor.Get()) +
        " dna=" + Tag(d.mDNA.Get()) + " outfit=" + Tag(d.mOutfit.Get()));
    uint32_t sum = 0;
    for (const uint16_t field : d.mPersonData) sum = sum * 31 + field;
    Log(at + "ids=" + Hex(d.mPersonDataId) + "," + Hex(uint32_t(d.mChanges)) + "," + Hex(d.mSimId) + " age=" + Hex(d.mAge) +
        " gender=" + Hex(d.mGender) + " category=" + Hex(d.mCategory) + (allCategoriesSet ? N(d.mAllCategories) : "") +
        " personData=" + Hex(sum) + " texts=" + d.mDescription.mString.c_str() + "," +
        d.mFirstName.mString.c_str() + "," + d.mLastName.mString.c_str() + " none=" + KeyText(&d.mNoKey) + KeysText(d.mNoOverlays));
    for (int g = 0; g < 2; ++g) {
        for (const auto &[category, key] : d.mHairKeys[g]) Log(at + "hair " + N(g) + "/" + Hex(category) + " " + KeyText(&key));
        for (const auto &[category, keys] : d.mOverlayKeys[g])
            Log(at + "overlays " + N(g) + "/" + Hex(category) + " " + KeysText(keys));
    }
    std::string outfits;
    for (const auto &byGender : d.mOutfits)
        for (const auto &each : byGender) outfits += Tag(each.Get()) + " ";
    Log(at + "outfits " + outfits);
}
inline void HoldModel(SimEditorData &d, Model &model)
{
    void *const shape = static_cast<ModelShape *>(&model);
    std::memcpy(static_cast<void *>(&d.mModel), &shape, sizeof shape);
    ++model.net;
}

// ---- stand-ins, both sides ----

inline cIGZCOM *StandGZCOM() { return gScene->com.As<cIGZCOM>(); }
inline cITSNeighbor *__cdecl StandNeighborById(int32_t id)
{
    const auto it = gScene->byId.find(id);
    if (it != gScene->byId.end()) return it->second->As<cITSNeighbor>();
    Log("NeighborById(" + N(id) + ") = null");
    return nullptr;
}
inline ifaces::cITSPerson *__cdecl StandPersonOfNeighbor(cITSNeighbor *neighbor)
{
    Log("PersonOfNeighbor(" + Tag(neighbor) + ")");
    return gScene->hasPerson ? gScene->person.As<ifaces::cITSPerson>() : nullptr;
}
inline nTSCASCore::SkinKey *__cdecl StandHairColorKey(nTSCASCore::SkinKey *out, uint32_t ages, uint32_t genders,
                                                      const nTSCASCore::SkinKey *key)
{
    Log("HairColorKey(" + Hex(ages) + "," + Hex(genders) + "," + KeyText(key) + ")");
    uint32_t words[4];
    std::memcpy(words, key, 16);
    words[1] = 0xc0100000u | ages << 8 | genders;
    std::memcpy(static_cast<void *>(out), words, 16);
    return out;
}
// Short, so that neither side's text allocates.
inline void StandSkinKeyToText(const void *key, GZServiceString *out)
{
    difftest::NotCounted notCounted;
    uint32_t w[4];
    std::memcpy(w, key, 16);
    *out = ("f" + Hex(((w[0] * 31 + w[1]) * 31 + w[2]) * 31 + w[3])).c_str();
}
inline void __fastcall StandSkinKeyToTextImage(const void *key, void *, GZServiceString *out) { StandSkinKeyToText(key, out); }
inline void __fastcall StandKeyToTextImage(const void *key, void *, cIGZString *out)
{
    GZServiceString text;
    StandSkinKeyToText(key, &text);
    out->FromChar(text.c_str());
}
inline void __cdecl StandKeyToText(const uint32_t *key, cIGZString *out) { StandKeyToTextImage(key, nullptr, out); }
inline void StandUndoAllSkins(void *node) { Log("UndoAllSkins(" + Tag(node) + ")"); }
inline void StandSetLayersByFlag(void *node, uint32_t bit, const char *add, const char *remove, int32_t skip)
{
    Log("SetLayersByFlag(" + Tag(node) + "," + Hex(bit) + "," + add + "," + (remove ? remove : "null") + "," + N(skip) + ")");
}
inline void *__cdecl GameNew(size_t size) { return ::operator new(size); }
inline void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
inline int __cdecl GameAtexit(void(__cdecl *)()) { return 0; }
inline long __cdecl ImageClock() { return 12345; }
constexpr uint32_t kClockSeed = 0x5eed1234;
inline uint32_t ClockSeed(int, uint32_t) { return kClockSeed; }
// A UINT32_MAX seed is the clock's: one value for both sides.
inline void __fastcall StandSeed(cRZRandom *self, void *, uint32_t seed)
{
    self->mIntegerSeed = seed == UINT32_MAX ? kClockSeed : seed;
    self->mRealSeed = int32_t(self->mIntegerSeed);
}

template <class Fn> const void *Code(Fn fn) { return reinterpret_cast<const void *>(fn); }

struct Stands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch newPatch{0x824632u, Code(&GameNew)}, deletePatch{0x824624u, Code(&GameDelete)},
        atexitPatch{0x824cbeu, Code(&GameAtexit)};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn neighborById{0x549fb0, &NeighborById, &StandNeighborById};
    shape::StandIn personOf{0x54ac40, &PersonOfNeighbor, &StandPersonOfNeighbor};
    shape::StandIn hairColor{0xb5cce0, &nTSCASCore::HairColorKey, &StandHairColorKey};
    shape::CodePatch keyTextImage{0x4fdd30u, Code(&StandSkinKeyToTextImage)};
    shape::CodePatch keyTextOurs{shape::CodeOf(&nTSCASCore::SkinKeyToText), Code(&StandSkinKeyToText)};
    shape::CodePatch keyToTextImage{0x4fdcf0u, Code(&StandKeyToTextImage)}; // the same text, into a string
    shape::CodePatch keyToTextOurs{shape::CodeOf(&nTSCASCore::SkinKeyToGZString), Code(&StandKeyToText)};
    shape::StandIn undoSkins{0xaea5c0, &nGZSceneGraph::UndoAllSkins, &StandUndoAllSkins};
    shape::StandIn layers{0xaeb0e0, &nGZSceneGraph::SetLayersByFlag, &StandSetLayersByFlag};
    shape::CodePatch clock{0x1ba00bu, Code(&ImageClock)};
    shape::StandIn seed{0x1b8ecb, &cRZRandom::Seed, &StandSeed};
    decltype(gRZRandomClockSeedOverride) savedClock = gRZRandomClockSeedOverride;

    Stands() { gRZRandomClockSeedOverride = &ClockSeed; }
    ~Stands() { gRZRandomClockSeedOverride = savedClock; }
};

// ---- comparing ----

inline void SameLogs(difftest::Context &ctx, const std::string &what, const std::vector<std::string> &original,
                     const std::vector<std::string> &ours)
{
    ++ctx.cases;
    for (size_t i = 0; i < original.size() || i < ours.size(); ++i) {
        const char *a = i < original.size() ? original[i].c_str() : "(nothing)";
        const char *b = i < ours.size() ? ours[i].c_str() : "(nothing)";
        if (std::strcmp(a, b) == 0) continue;
        ctx.Fail("%s: line %zu\n  original: %s\n  ours:     %s\n  after:    %s", what.c_str(), i, a, b,
                 i > 0 ? original[i - 1].c_str() : "(start)");
        return;
    }
}

// Runs `body` on a fresh scene of each side and compares the logs. S (a Scene) destroys the object it holds in Finish(),
// after which nothing may be left on the heap.
template <class S, class Body> void Both(difftest::Context &ctx, const std::string &what, Body body, bool oneRoute = false)
{
    for (const bool direct : {false, true}) {
        if (oneRoute && !direct) continue;
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            S scene(ctx, side, direct);
            body(scene);
            scene.Finish();
            Log(scene.Counts() + " blocks " + N(int32_t(scene.blocks)));
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, what + (direct ? " (direct)" : " (slot)"), logs[0], logs[1]);
        if (logs[1].back() != "counts model:0 blocks 0") ctx.Fail("%s: ours leaves %s", what.c_str(), logs[1].back().c_str());
    }
}

} // namespace simedit
