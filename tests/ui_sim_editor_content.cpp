// Differential test for what cTSUISimEditor does when a player's content is deleted while Sims of the family wear it
// (src/ui/cTSUISimEditorContent.size.cpp, lane 261226zb). The world: tests/ui_sim_editor_full_fixture.h.
//
// Narrowings:
//  - A Sim is edited (0x5e62ab reads it unchecked), and every Sim has its model (0x5e6324): the lot has them all while the
//    editor is open.
#include "ui_sim_editor_full_fixture.h"

#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinToneEntry.h"
#include "cas/cTSTextureOverlayEntry.h"

namespace simedit {
namespace {

using namespace nTSCASCore;

constexpr uint32_t kSim = 0x31, kOther = 0x42, kThird = 0x17;
constexpr uint32_t kMeshOverlay = 0x0c1fe246, kTextureOverlay = 0x2c1fd8a1, kSkinTone = 0x4c158081, kSkin = 0xebcf3e27;
constexpr uint32_t kHair = 1; // of an outfit's parts
const Key kFamily = K(0x15, 6, 7, 8); // an eye colour of the fixture's outfits
const Key kDeletedSkin = K(kSkin, 2, 3, 4);

struct ContentScene : FullScene {
    Thing resource{"resource"}, mesh{"mesh"}, texture{"texture"}, tone{"tone"};
    SkinThing skin{"skin", kDeletedSkin};
    Key family = kFamily, hairTone = K(3);
    uint32_t subtype = 3, parts = kHair, categories = 1, ages = 8, genders = 2;
    bool resourceLoads = true, hasEntry = true, faceOverlay = false, applied = false;

    ContentScene(difftest::Context &context, int whichSide, bool directRoute) : FullScene(context, whichSide, directRoute)
    {
        for (Thing *thing : std::initializer_list<Thing *>{&resource, &mesh, &texture, &tone, &skin, &skin.base}) Know(*thing);
        persist.On(&cITSPersistSystem::GetResource, [this](const uint32_t *a) {
            Log("persist.GetResource(" + KeyText(reinterpret_cast<void *>(uintptr_t(a[0]))) + "," + Hex(a[1]) + "," + Hex(a[3]) + "," +
                Hex(a[4]) + ")");
            Thing &found = a[1] == 0x456b8f1d ? resource : stored;
            if (!resourceLoads) return Al(false);
            found.HandOut(a[2]);
            return Al(true);
        });
        resource.On(&cIGZUnknown::QueryInterface, [this](const uint32_t *a) {
            Log("resource.QueryInterface(" + Hex(a[0]) + ")");
            Thing *const face = a[0] == cITSMeshOverlayEntry::kInterfaceId      ? &mesh
                                : a[0] == cITSTextureOverlayEntry::kInterfaceId ? &texture
                                : a[0] == cITSSkinToneEntry::kInterfaceId       ? &tone
                                : a[0] == cITSSkinEntry::kInterfaceId           ? &skin
                                                                                : nullptr;
            if (!face || !hasEntry) return Al(false);
            face->HandOut(a[1]);
            return Al(true);
        });
        mesh.Answer(&cITSMeshOverlayEntry::GetSubtype, [this] { return subtype; });
        mesh.Answer(&cITSMeshOverlayEntry::GetFamily, [this] { return U(&family); });
        texture.Answer(&cITSTextureOverlayEntry::GetSubtype, [this] { return subtype; });
        texture.Answer(&cITSTextureOverlayEntry::GetFamily, [this] { return U(&family); });
        tone.Answer(&cITSSkinToneEntry::GetFamily, [this] { return U(&family); });
        skin.Answer(&cITSSkinEntry::GetHairTone, [this] { return U(&hairTone); });
        skin.Answer(&cITSSkinEntry::GetCategory, [this] { return Ax(categories); });
        skin.base.Answer(&cITSSkinEntryBase::GetParts, [this] { return parts; });
        skin.base.Answer(&cITSSkinEntryBase::GetAge, [this] { return ages; });
        skin.base.Answer(&cITSSkinEntryBase::GetGender, [this] { return genders; });
        cas.On(&cITSCASSystem::FindFaceOverlay, [this](const uint32_t *a) { return Log(cas.Text("FindFaceOverlay", "px", a)), Al(faceOverlay); });
        body.Says(&cITSCASBodyPartSystem::RebuildPartMaterials, "RebuildPartMaterials", "xxxb", Al(true));
        body.On(&cITSCASBodyPartSystem::IsGuidApplied, [this](const uint32_t *a) {
            Log(body.Text("IsGuidApplied", "xxt", a));
            return applied ? 0x100u : 0u;
        });
    }
    // Three Sims, each with an undo step, as 0x5e4c5c makes them.
    void SetSims()
    {
        for (const uint32_t id : {kSim, kOther, kThird}) {
            HoldModel(AddSim(id), model);
            AddStep(id, 1, 0x10000 + id).mDNA = dna.As<nTSGenetics::cITSSimDNA>();
        }
        Access::SelectedSim(*e) = kSim;
        e->SetChangesTo(0);
        ClearLog();
    }
    // Both the Sim's and its outfit for the age and gender have the skin.
    void Dress(uint32_t id, uint32_t category, const Key &key)
    {
        difftest::NotCounted notCounted;
        Of(id).outfit.partKeys[{parts, category}].push_back(key);
    }
    void Delete(uint32_t type)
    {
        const Key key = K(type, 2, 3, 4);
        Slot(0x5e5660, [](Full &editor, const Key *which) { editor.Full::OnContentDeleted(which); }, &key);
    }
};

void EachContent(difftest::Context &ctx, const std::string &what, const std::function<void(ContentScene &)> &body)
{
    const auto whole = [&body](ContentScene &s) {
        s.Counted([&] {
            s.SetSims();
            body(s);
            s.Dump("end");
        });
    };
    Both<ContentScene>(ctx, what, whole, true);
}

} // namespace

DIFF_TEST(SimEditorContent_Overlay, 0x5e5660)
{
    FullStands stands;
    for (const uint32_t type : {kMeshOverlay, kTextureOverlay})
        for (const uint32_t subtype : {1u, 3u, 4u})
            for (int worn = 0; worn < 4; ++worn)
                for (int kind = 0; kind < 4; ++kind)
                    EachContent(ctx, "overlay " + Hex(type) + " of " + Hex(subtype) + " worn " + N(worn) + " kind " + N(kind), [&](ContentScene &s) {
                        s.subtype = subtype;
                        s.applied = (worn & 1) != 0;
                        s.faceOverlay = (worn & 2) != 0;
                        if (worn == 1) s.Of(kOther).outfit.eyeColor = K(0x16, 6, 7, 8); // the only one that keeps its eyes
                        if (worn == 2) s.family = K(0x99);
                        if (kind == 1) s.resourceLoads = false;
                        if (kind == 2) s.hasEntry = false;
                        if (kind == 3) Access::Histories(*s.e)[int32_t(kOther)].mRedo.push_back(Access::Histories(*s.e)[int32_t(kOther)].mUndo.front());
                        s.Delete(type);
                    });
}

DIFF_TEST(SimEditorContent_SkinTone, 0x5e5660)
{
    FullStands stands;
    for (int kind = 0; kind < 6; ++kind)
        EachContent(ctx, "kind " + N(kind), [&](ContentScene &s) {
            s.family = K(5, 6, 7, 8); // the fixture's outfits have it
            if (kind == 1) s.Of(kOther).outfit.skinTone = K(6, 6, 7, 8);
            if (kind == 2) s.Of(kSim).outfit.skinTone = K(6, 6, 7, 8);
            if (kind == 3) s.family = K(5, 6, 7, 99);
            if (kind == 4) s.hasEntry = false;
            if (kind == 5) s.stored.skinTone = s.Of(kSim).outfit.skinTone = s.Of(kOther).outfit.skinTone = K(6, 6, 7, 8);
            s.Delete(kSkinTone);
        });
    EachContent(ctx, "something else", [](ContentScene &s) { s.Delete(0xac598eac); });
}

DIFF_TEST(SimEditorContent_Skin, 0x5e5660)
{
    FullStands stands;
    for (const uint32_t parts : {1u, 2u, 0x10u, 5u})
        for (const uint32_t categories : {0u, 1u, 0x12u})
            for (int kind = 0; kind < 7; ++kind)
                EachContent(ctx, "parts " + Hex(parts) + " categories " + Hex(categories) + " kind " + N(kind), [&](ContentScene &s) {
                    s.parts = parts;
                    s.categories = categories;
                    s.Dress(kSim, 1, K(1, 1, 1, 1));
                    s.Dress(kSim, 1, kDeletedSkin);
                    s.Dress(kOther, 2, K(kSkin, 2, 3, 99));
                    s.Dress(kThird, 2, K(kSkin, 2, 9, 4));
                    if (kind == 1) s.ages = 4;                                       // for none of them
                    if (kind == 2) s.genders = 1;
                    if (kind == 3) s.skinFits = false;                               // no black hair of the style
                    if (kind == 4) s.hairTone = K(7), s.Of(kThird).outfit.hairTone = K(7);
                    if (kind == 5) s.hasEntry = false;
                    if (kind == 6) {
                        difftest::NotCounted notCounted;
                        s.fragments.resize(2);
                        s.fragments[0].refs[CASItem::kRefBinSkin] = s.fittingSkin.As<cIGZUnknown>();
                        s.fragments[1].refs[CASItem::kRefBinSkin] = s.loadedSkin.As<cIGZUnknown>();
                    }
                    s.Delete(kSkin);
                    difftest::NotCounted notCounted;
                    s.fragments.clear();
                });
    // Black hair comes in place of the hair the Sim had every day.
    for (const uint32_t parts : {1u, 5u})
        for (int kind = 0; kind < 3; ++kind)
            EachContent(ctx, "everyday hair of parts " + Hex(parts) + " kind " + N(kind), [&](ContentScene &s) {
                s.parts = parts;
                SimEditorData &other = Access::Sims(*s.e).at(kOther);
                other.OutfitFor(other.mAge, other.mGender, true);
                {
                    difftest::NotCounted notCounted;
                    for (const auto &thing : s.owned) {
                        if (!thing->obj.label.starts_with("made")) continue;
                        auto &keys = static_cast<OutfitThing &>(*thing).partKeys[{parts, kind == 2 ? 2u : 1u}];
                        if (kind != 1) keys.push_back(K(kSkin, 7, 7, 1));
                        if (kind != 1) keys.push_back(K(kSkin, 7, 7, 2));
                    }
                }
                ClearLog();
                s.Delete(kSkin);
            });
    // The outfits for the other ages and genders.
    for (const uint32_t ages : {1u, 4u, 8u, 0x10u})
        for (const uint32_t genders : {1u, 2u, 3u})
            EachContent(ctx, "outfits of ages " + Hex(ages) + " genders " + Hex(genders), [&](ContentScene &s) {
                s.parts = 2;
                s.ages = ages;
                s.genders = genders;
                SimEditorData &other = Access::Sims(*s.e).at(kOther);
                for (uint32_t age = 0; age < 5; ++age)
                    for (uint32_t gender = 0; gender < 2; ++gender) {
                        if ((age + gender) % 3 == 0) continue;
                        other.OutfitFor(age, gender, true);
                    }
                {
                    difftest::NotCounted notCounted;
                    for (const auto &thing : s.owned)
                        if (thing->obj.label.starts_with("made"))
                            static_cast<OutfitThing &>(*thing).partKeys[{2u, 1u}].push_back(kDeletedSkin);
                }
                ClearLog();
                s.Delete(kSkin);
            });
}

} // namespace simedit
