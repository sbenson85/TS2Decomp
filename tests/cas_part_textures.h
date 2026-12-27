#pragma once
// The textures the composite materials of a part are made of, for tests/cas_skin_texture_layers.cpp and
// tests/cas_body_part_system_part_materials.cpp: the materials the persist system has, the overlays the skin catalog finds, and the
// layers written out for comparison.
#include "cas/SkinTextureLayers.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "cas_part_mesh_world.h"
#include "sg/cMaterialDefinition.h"

#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace partmesh::textures {

constexpr uint32_t kGlobalGroup = 0x1c0532fa;

inline void LogText(const char *text)
{
    const difftest::NotCounted quiet;
    gLog.push_back(uint32_t(std::strlen(text)));
    gLog.insert(gLog.end(), text, text + std::strlen(text));
}

// ---- The materials ----

struct Material : Fake {
    Key key;
    std::string name;
};
inline std::vector<std::unique_ptr<Material>> gMaterials;

inline const char *__fastcall NameOf(Material *self, void *)
{
    Log({0x19, self->id});
    return self->name.c_str();
}
inline uint8_t __fastcall SetProperty(Material *self, void *, const char *name, const char *value)
{
    Log({0x13, self->id});
    LogText(name);
    LogText(value);
    return 1;
}
inline uint32_t __fastcall GetMaterial(Fake *, void *, const Key *key, uint32_t iid, void **out, uint32_t a4, uint32_t a5)
{
    Log({0x05, iid, uint32_t(*out != nullptr), a4, a5});
    LogKey(*key);
    if (iid != nGZSceneGraph::cIMaterialDefinition::kIid) return 0;
    for (const auto &material : gMaterials) {
        if (std::memcmp(&material->key, key, sizeof(Key)) != 0) continue;
        ++material->refs;
        *out = material.get();
        return 0x101;
    }
    return 0x100; // a bool in al
}

inline constexpr const char *kMaterialNames[] = {"face_txmt", "a face", "", "_txmt", "txmt", "x_TXMT", "ab_txmt", "a longer name of a fur texture~stripes_txmt",
                                                 "face_txmt_txmt", "alpha", "alpha_txmt"};
inline Key SomeKey(Rng &rng)
{
    if (rng() % 10 == 0) return {};
    return {0x49596978, rng() % 2 ? kGlobalGroup : 0x5f000000 + rng() % 2, uint32_t(rng() % 4), uint32_t(rng() % 2)};
}
inline void BuildMaterials(uint32_t seed)
{
    static const Table table = MakeTable({{13, Slot(SetProperty)}, {19, Slot(NameOf)}});
    Rng rng(seed);
    gMaterials.clear();
    for (uint32_t i = rng() % 4 ? 40 : rng() % 20; i > 0; --i) {
        Material &material = *gMaterials.emplace_back(std::make_unique<Material>());
        material.table = table.data();
        material.id = 1000 + i;
        material.key = SomeKey(rng);
        material.name = kMaterialNames[rng() % std::size(kMaterialNames)];
    }
}

// ---- The overlays ----

// What the catalog's entries of every type have in common (cITSSkinEntryBase).
struct Entry : Fake {
    Fake *overlay = nullptr; // its interface of a texture overlay
    uint32_t species, age, gender, parts, coats, flags;
    Key family;
};
template <uint32_t Entry::*kField> uint32_t __fastcall EntryField(Entry *self, void *) { return self->*kField; }
inline const Key *__fastcall EntryFamily(Entry *self, void *) { return &self->family; }
inline const char *__fastcall EntryName(Fake *, void *) { return "an entry"; }
inline uint8_t __fastcall EntryInterface(Entry *self, void *, uint32_t iid, void **out)
{
    if (iid != cITSTextureOverlayEntry::kInterfaceId || self->overlay == nullptr) return 0;
    ++self->overlay->refs;
    *out = self->overlay;
    return 1;
}

inline uint32_t SomeCoats(Rng &rng) { return Pick(rng, {0, 1, 2, 3, 4, 0x80000000}); }
inline Key SomeTone(Rng &rng)
{
    return rng() % 3 ? Key{uint32_t(rng() % 3 ? 1 : 5 - rng() % 4), 0, 0, 0} : Key{};
}
inline void FillEntry(Rng &rng, Entry &entry, uint32_t id)
{
    static const Table table = MakeTable({{0, Slot(EntryInterface)},
                                          {13, Slot(EntryName)},
                                          {17, Slot(EntryFamily)},
                                          {19, Slot(EntryField<&Entry::age>)},
                                          {20, Slot(EntryField<&Entry::gender>)},
                                          {21, Slot(EntryField<&Entry::species>)},
                                          {22, Slot(EntryField<&Entry::parts>)},
                                          {23, Slot(EntryField<&Entry::coats>)},
                                          {25, Slot(EntryField<&Entry::flags>)}});
    entry.table = table.data();
    entry.id = id;
    entry.age = rng() % 8 ? 0x7f : rng() % 0x80;
    entry.gender = rng() % 8 ? 3 : rng() % 4;
    entry.species = rng() % 8 ? 0xf : 1u << rng() % 4;
    entry.parts = Pick(rng, {0, 2, 8, 0x80, 0x200, 0x100, 0x40, 1, 0x20});
    entry.coats = SomeCoats(rng);
    entry.flags = rng() % 4 ? 0 : 8;
    const uint32_t family = rng() % 3;
    entry.family = {family == 0 ? 2u : 3u, 0, 0, family == 2 ? 0xau : 0u};
}

struct Overlay : Fake {
    Entry entry; // its shared face
    uint32_t subtype, layer, bin, coatColor;
    Key material, mask;
    Key tones[2]; // of the skin and the hair
};
inline std::vector<std::unique_ptr<Overlay>> gOverlays;

inline Fake *__fastcall OverlayEntryBase(Overlay *self, void *) { return Log({0x43, self->id}), &self->entry; }
// Not logged: what the original asks for twice, or before it looks up the persist system.
inline uint32_t __fastcall OverlaySubtype(Overlay *self, void *) { return self->subtype; }
inline uint32_t __fastcall OverlayLayer(Overlay *self, void *) { return self->layer; }
inline uint32_t __fastcall OverlayBin(Overlay *self, void *) { return self->bin; }
inline uint32_t __fastcall OverlayCoatColor(Overlay *self, void *) { return self->coatColor; }
template <int kTone> const Key *__fastcall OverlayTone(Overlay *self, void *) { return &self->tones[kTone]; }
inline Key *__fastcall OverlayMaterial(Overlay *self, void *, Key *out) { return *out = self->material, out; }
inline Key *__fastcall OverlayMask(Overlay *self, void *, Key *out) { return *out = self->mask, out; }

inline void BuildOverlays(uint32_t seed)
{
    static const Table table =
        MakeTable({{3, Slot(OverlayEntryBase)}, {4, Slot(OverlaySubtype)}, {6, Slot(OverlayLayer)}, {7, Slot(OverlayBin)},
                   {8, Slot(OverlayTone<0>)}, {9, Slot(OverlayTone<1>)}, {10, Slot(OverlayCoatColor)}, {11, Slot(OverlayMaterial)},
                   {12, Slot(OverlayMask)}});
    Rng rng(seed);
    gOverlays.clear();
    for (uint32_t i = 0; i < 8; ++i) {
        Overlay &overlay = *gOverlays.emplace_back(std::make_unique<Overlay>());
        overlay.table = table.data();
        overlay.id = 100 + i;
        FillEntry(rng, overlay.entry, 200 + i);
        overlay.entry.overlay = rng() % 20 ? &overlay : nullptr;
        overlay.subtype = Pick(rng, {0, 1, 2, 3, 0xd});
        for (Key &tone : overlay.tones) tone = SomeTone(rng);
        overlay.layer = Pick(rng, {0, 1, 1, 2, 0xffffffff});
        overlay.bin = rng() % 4;
        overlay.coatColor = i % 3 - 1;
        overlay.material = SomeKey(rng);
        overlay.mask = SomeKey(rng);
    }
}

// What the catalog finds, by the query's number: some of the overlays.
inline std::vector<std::vector<uint32_t>> gFinds;
inline size_t gQueries;
inline void BuildFinds(Rng &rng)
{
    gFinds.assign(1 + rng() % 7, {});
    for (auto &find : gFinds)
        for (uint32_t i = rng() % 5; i > 0; --i) find.push_back(rng() % 8);
}
inline void Found(SkinPtrVector *out, size_t most = 5)
{
    const std::vector<uint32_t> &find = gFinds[gQueries++ % gFinds.size()];
    for (size_t i = 0; i < find.size() && i < most; ++i) out->push_back(static_cast<cITSTextureOverlayEntry *>(static_cast<void *>(gOverlays[find[i]].get())));
}
inline void __fastcall FindOverlays(Fake *, void *, SkinPtrVector *out, uint8_t ages, uint8_t genders, uint8_t species, const SkinKey *skinTone,
                                    const SkinKey *hairTone, const SkinKey *family, uint16_t parts, uint16_t category)
{
    Log({0x125, uint32_t(out->size()), ages, genders, species, skinTone != nullptr, hairTone != nullptr, parts, category});
    LogKey(*reinterpret_cast<const Key *>(family));
    Found(out);
}

// For tests that count the blocks each side leaves.
inline void ForgetTextures()
{
    decltype(gMaterials)().swap(gMaterials);
    decltype(gOverlays)().swap(gOverlays);
    decltype(gFinds)().swap(gFinds);
}

// ---- The layers ----

// The original's lists: counted strings, null for no mask.
using NameList = std::vector<cIGZString *, GZServiceAllocator<cIGZString *>>;
using AmountList = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;
struct Lists {
    NameList names, masks;
    AmountList amounts;

    explicit Lists(const TextureLayers &start)
    {
        for (const TextureLayer &layer : start) {
            names.push_back(Copy(layer.mMaterial));
            masks.push_back(layer.mMask ? Copy(*layer.mMask) : nullptr);
            amounts.push_back(layer.mAmount);
        }
    }
    Lists(const Lists &) = delete;
    ~Lists()
    {
        for (const auto *list : {&names, &masks})
            for (cIGZString *const text : *list)
                if (text != nullptr) text->Release();
    }

private:
    static cIGZString *Copy(const cRZString &text)
    {
        auto *const copy = new cRZString(text);
        copy->AddRef();
        return copy->AsInterface();
    }
};

inline void AddLayer(Dump &dump, const char *name, const char *mask, uint32_t amount)
{
    std::vector<uint32_t> &words = dump.Part("a layer");
    words = {amount, uint32_t(std::strlen(name)), mask == nullptr};
    words.insert(words.end(), name, name + std::strlen(name));
    if (mask != nullptr) words.insert(words.end(), mask, mask + std::strlen(mask));
}
inline void AddLayers(Dump &dump, const Lists &lists)
{
    const difftest::NotCounted quiet;
    dump.Part("layers") = {uint32_t(lists.names.size()), uint32_t(lists.masks.size()), uint32_t(lists.amounts.size())};
    for (size_t i = 0; i < lists.names.size(); ++i)
        AddLayer(dump, lists.names[i]->ToChar(), lists.masks.at(i) ? lists.masks[i]->ToChar() : nullptr, lists.amounts.at(i));
}
inline void AddLayers(Dump &dump, const TextureLayers &layers)
{
    const difftest::NotCounted quiet;
    dump.Part("layers").assign(3, uint32_t(layers.size()));
    for (const TextureLayer &layer : layers) AddLayer(dump, layer.mMaterial.ToChar(), layer.mMask ? layer.mMask->ToChar() : nullptr, layer.mAmount);
}

inline TextureLayers SomeLayers(Rng &rng)
{
    TextureLayers layers(rng() % 3);
    for (TextureLayer &layer : layers) {
        layer.mMaterial.mString = kMaterialNames[rng() % std::size(kMaterialNames)];
        if (rng() % 2) layer.mMask.emplace("a mask");
        layer.mAmount = rng() % 256;
    }
    return layers;
}

// A world whose persist system has the materials and whose catalog finds the overlays.
struct TextureWorld : World {
    TextureWorld() : World(1)
    {
        static const Table persistTable = MakeTable({{5, Slot(GetMaterial)}});
        static const Table catalogTable = MakeTable({{25, Slot(FindOverlays)}});
        persist.table = persistTable.data();
        catalog.table = catalogTable.data();
    }
    void Build(Rng &rng)
    {
        BuildMaterials(rng());
        BuildOverlays(rng());
        BuildFinds(rng);
        cached = rng() % 4 != 0;
        catalogCached = rng() % 4 != 0;
    }
};

// Run() with the blocks left allocated, not those on the way (the original's lists come from the service, our layers do not), and the
// references left on the materials and overlays.
template <class Call> void RunTextures(World &world, Dump &dump, Call &&call)
{
    gQueries = 0;
    for (const auto &material : gMaterials) material->refs = 0;
    for (const auto &overlay : gOverlays) overlay->refs = overlay->entry.refs = 0;
    world.persist.refs = world.catalog.refs = world.framework.refs = 0;
    const size_t before = LoggedAllocator::live.size();
    Run(world, dump, std::forward<Call>(call));
    for (auto &[name, words] : dump.parts)
        if (name == "service blocks") words = {uint32_t(LoggedAllocator::live.size() - before)};
    std::vector<uint32_t> &refs = dump.Part("the textures' references");
    for (const auto &material : gMaterials) refs.push_back(uint32_t(material->refs));
    for (const auto &overlay : gOverlays) refs.push_back(uint32_t(overlay->refs)), refs.push_back(uint32_t(overlay->entry.refs));
}

} // namespace partmesh::textures
