#pragma once
// Create-a-Sim overlays for the world of tests/ui_clothing_dialogs_fx.h: what the jewelry shop's grid and the overlay
// thumbnails are asked about. Used by tests/ui_winproc_jewelry_grid.cpp and tests/ui_overlay_thumbnails.cpp.

#include "ui_clothing_dialogs_fx.h"

#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "ts/cTSSimDNA.h"

namespace clothing_test {

// An overlay of the catalog and the resources, by the key's instance as a skin's. It is a mesh overlay until it is told
// to be a texture's. fakes: nTSCASCore::cITSMeshOverlayEntry, nTSCASCore::cITSTextureOverlayEntry
struct OverlayThing : SkinThing {
    using Mesh = nTSCASCore::cITSMeshOverlayEntry;
    using Texture = nTSCASCore::cITSTextureOverlayEntry;
    Key family;
    uint32_t bin = 0x32, subtype = 8;
    Thing mesh, texture;

    explicit OverlayThing(uint32_t instance)
        : SkinThing(instance, nTSCASCore::kPartAccessory), family{0x77, 0x5, instance, 0x100},
          mesh("mesh" + N(instance)), texture("texture" + N(instance))
    {
        Tell<Mesh>(mesh);
        Tell<Texture>(texture);
        faces.erase(cITSSkinEntry::kInterfaceId);
        faces[Mesh::kInterfaceId] = &mesh;
    }
    void BeTexture()
    {
        faces.erase(Mesh::kInterfaceId);
        faces[Texture::kInterfaceId] = &texture;
    }

private:
    template <class Entry> void Tell(Thing &entry)
    {
        entry.Get(&Entry::GetSkinEntryBase, [this] { return U(get()); });
        entry.Get(&Entry::GetSubtype, [this] { return subtype; });
        entry.Get(&Entry::GetFamily, [this] { return U(&family); });
        entry.Get(&Entry::GetBin, [this] { return bin; });
        entry.Get(&Entry::GetSkinTone, [this] { return U(&skinTone); });
        entry.Get(&Entry::GetHairTone, [this] { return U(&hairTone); });
        entry.Get(&Entry::GetCategory, [this] { return categories; });
    }
};

inline OverlayThing &NewOverlay(World &world, uint32_t instance)
{
    OverlayThing &made = world.New<OverlayThing>(instance);
    world.Know(made.mesh);
    world.Know(made.texture);
    world.skins[instance] = &made;
    return made;
}

// The text of a resource key: a member of the key in the game, a function of ours.
inline void KeyTextInto(const void *key, GZServiceString *out)
{
    const InFake inFake;
    *out = ("t" + N(static_cast<const Key *>(key)->instance)).c_str(); // short: no allocation
}
inline void __fastcall StandGameKeyText(const void *key, void *, GZServiceString *out) { KeyTextInto(key, out); }
inline void __cdecl StandOurKeyText(const void *key, GZServiceString *out) { KeyTextInto(key, out); }
struct OverlayStands : Stands {
    shape::CodePatch gameKeyText{0x4fdd30u, Code(&StandGameKeyText)};
    shape::CodePatch ourKeyText{const_cast<void *>(Code(&nTSCASCore::SkinKeyToText)), Code(&StandOurKeyText)};
};

} // namespace clothing_test
