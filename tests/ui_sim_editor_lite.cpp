// Differential tests for cTSUISimEditorLite (src/ui/cTSUISimEditorLite.h, lane 261223p): the constructors, the destructors,
// the factory, every slot body of its own and the helpers they call. The world is tests/ui_sim_editor_fixture.h.
//
// Each side's object is made by its own constructor and has its own vtables, so the calls the editor makes on itself reach the
// same side's bodies. Each case runs twice: a function entered through its slot, and through its RVA or our hook's adapter.
//
// Narrowings:
//  - 0x5eb16c leaves its Sim's mAllCategories as the block had it (see 0x752e8a in ui_sim_editor_data.cpp: 0x752fa4 is the last
//    store before the flag); the fixture clears it on both sides. The dialogs set it (0x75480a) before anything asks.
//  - 0x5eb58b, 0x5eb529, 0x5eb64d, 0x5eb729, 0x5eb51a, 0x5eba4d and 0x5eb6a6 run with the Sim's outfit there: 0x5eb5ed,
//    0x5eb532, 0x5eb65f, 0x5eb756, 0x5eb51d, 0x5eba6a and 0x5eb6ac read it unchecked. The constructor makes one, and only
//    removing the Sim drops it, after which the dialogs give the editor another.
//  - 0x5eb58b and 0x5eb88f run with a class factory that makes outfits: 0x5eb5d0 and 0x5eb8d0 read the new one unchecked, and
//    its class is registered at start.
//  - 0x5eba4d runs with a body part system: 0x5ebab2 reads the service unchecked, and it is there from the game's start.

#include "ui_sim_editor_fixture.h"

#include "ui/cTSUISimEditorLite.h"

extern "C" const void *const ts2_cTSUISimEditorLite_vftable;
extern "C" const void *const ts2_cTSUISimEditorLite_editor_vftable;

namespace simedit {
namespace {

using A = cTSUISimEditorLiteAdapters;
using nTSCASCore::CASItem;

const void *UnknownVTable() { return &ts2_cTSUISimEditorLite_vftable; }
const void *EditorVTable() { return &ts2_cTSUISimEditorLite_editor_vftable; }
const vtpair::Entry kVtPairs[] = {
    {"cTSUISimEditorLite", cTSUISimEditorLite::kOriginalUnknownVTable, &UnknownVTable},
    {"cTSUISimEditorLite (editor)", cTSUISimEditorLite::kOriginalEditorVTable, &EditorVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kEditorFace = 0x8, kSim = 0x38;

// A function of the editor's face: its RVA, its slot and our hook's adapter.
struct Entry {
    uint32_t rva;
    unsigned slot;
    const void *ours;
};
#define LITE_ENTRY(name, rva, slot) const Entry k##name{rva, slot, Code(&A::name)}
LITE_ENTRY(Refresh, 0x5ebad9, 3);
LITE_ENTRY(MergeOutfit, 0x5eb58b, 5);
LITE_ENTRY(SetValidParts, 0x5eba0e, 6);
LITE_ENTRY(WearsPart, 0x5eb529, 12);
LITE_ENTRY(NotifyComponentChange, 0x5ebb25, 18);
LITE_ENTRY(SetOutfit, 0x5eb88f, 20);
LITE_ENTRY(HoldOutfit, 0x5eb98a, 21);
LITE_ENTRY(SetSpecies, 0x5eba1b, 27);
LITE_ENTRY(SetHairTone, 0x5eb729, 32);
LITE_ENTRY(GetHairTone, 0x5eb51a, 33);
LITE_ENTRY(GetShownHairTone, 0x5eb512, 34);
LITE_ENTRY(WearPart, 0x5eb64d, 66);
LITE_ENTRY(SetActiveCategory, 0x5eba4d, 67);
LITE_ENTRY(SetWindow, 0x5eba42, 77);
LITE_ENTRY(GetWindow, 0x5eb522, 78);
LITE_ENTRY(ApplyHair, 0x5eb6a6, 81);
LITE_ENTRY(ApplyOverlay, 0x5eb862, 82);
LITE_ENTRY(CreateSim, 0x5eb2f1, 85);
LITE_ENTRY(CopySim, 0x5eb2d2, 86);
LITE_ENTRY(RemoveSim, 0x5eb346, 87);
LITE_ENTRY(RemoveEditedSim, 0x5eb314, 88);
#undef LITE_ENTRY

struct LiteScene : Scene {
    uint8_t *object = nullptr;
    OutfitThing source{"source"}; // an outfit handed to the editor

    LiteScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        Know(source);
        source.skinTone = K(0x105, 1, 2, 3);
        source.hairTone = K(2);
        source.eyeColor = K(0x115, 1, 2, 3);
    }

    SimEditorData &Sim() { return *reinterpret_cast<SimEditorData *>(object + kSim); }
    void *Face() { return object + kEditorFace; }
    OutfitThing &Made(size_t index) { return static_cast<OutfitThing &>(*owned.at(index)); } // by the class factory

    void Construct(uint32_t features)
    {
        object = static_cast<uint8_t *>(::operator new(cTSUISimEditorLite::kSize));
        std::memset(object, 0xa7, cTSUISimEditorLite::kSize);
        void *const answer = Call<void *>(0x5eb16c, Code(&A::Construct), object, features);
        Log(answer == object ? "constructed" : "the constructor answers something else");
        Built();
    }
    // The original leaves the flag as it finds it; no function here reads it before it is set (see SimEditorData.h).
    void Built()
    {
        Sim().mAllCategories = false;
        const auto tables = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(object, 0), tables, cTSUISimEditorLite::kOriginalUnknownVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(object, kEditorFace), tables, cTSUISimEditorLite::kOriginalEditorVTable)));
    }
    // An editor at work: it edits a Sim of the neighbourhood that wears `outfit`.
    void Begin(uint32_t features = kFeatureBodyParts, bool withSim = true)
    {
        Construct(features);
        Slot<bool>(83); // Init
        Sim().mOutfit = outfit.As<Outfit>();
        if (withSim) {
            Sim().mNeighbor = neighbor.As<cITSNeighbor>();
            Sim().mDNA = dna.As<nTSGenetics::cITSSimDNA>();
        }
        Slot<void>(11); // ClearChanged
        Log("begins");
    }
    void Dump(const char *when)
    {
        const auto word = [this](uint32_t at) { return shape::Word(object, at); };
        const auto tag = [&](uint32_t at) { return Tag(reinterpret_cast<void *>(uintptr_t(word(at)))); };
        Log(std::string(when) + ": count=" + Hex(word(4)) + " cas=" + tag(0xc) + " body=" + tag(0x10) + " species=" +
            Hex(word(0x14)) + " changes=" + Hex(word(0x18)) + " features=" + Hex(word(0x1c)) + " merged=" + tag(0x310) +
            " parts=" + Hex(word(0x314)) + " window=" + tag(0x318) + " category=" + Hex(word(0x31c) & 0xffff));
        DumpSim(Sim(), when);
    }
    void Finish()
    {
        if (object) {
            Dump("end");
            Call<void>(0x5eb234, Code(&A::Destroy), object);
            ::operator delete(object);
        }
        fragments.clear(); // the scene's own references
    }

    // A slot of the editor's face, whoever's body is there.
    template <class R, class... Args> R Slot(unsigned slot, Args... args)
    {
        const auto fn = reinterpret_cast<R(__thiscall *)(void *, Args...)>(shape::VTableAt(object, kEditorFace)[slot]);
        return Counted([&] { return fn(Face(), args...); });
    }
    template <class R, class... Args> R Do(const Entry &entry, Args... args)
    {
        return direct ? Call<R>(entry.rva, entry.ours, Face(), args...) : Slot<R>(entry.slot, args...);
    }
    // A slot of the primary face.
    template <class R, class... Args> R Unknown(unsigned slot, uint32_t rva, const void *ours, Args... args)
    {
        if (direct) return Call<R>(rva, ours, object, args...);
        const auto fn = reinterpret_cast<R(__thiscall *)(void *, Args...)>(shape::VTableAt(object, 0)[slot]);
        return Counted([&] { return fn(object, args...); });
    }
    std::string Shown(const void *p)
    {
        if (p == object) return "the editor";
        return p == Face() ? "the editor's face" : Tag(p);
    }
    void Fragment(SkinThing *skin)
    {
        CASItem item{};
        if (skin) item.refs[CASItem::kRefBinSkin] = skin->As<cIGZUnknown>();
        fragments.push_back(item);
    }
};

void EachSide(difftest::Context &ctx, const std::string &what, const std::function<void(LiteScene &)> &body)
{
    Both<LiteScene>(ctx, what, body);
}

} // namespace

// ---- life ----

DIFF_TEST(SimEditorLite_Life, 0x5eb16c) // with 0x5eb234, 0x5eb2b0, 0x5eb4cb and 0x5eb60f
{
    Stands stands;
    for (const uint32_t features : {0u, 1u, 2u, 3u}) {
        EachSide(ctx, "features " + Hex(features), [&](LiteScene &s) {
            s.Construct(features);
            s.Dump("new");
            s.Slot<bool>(83);
            s.Dump("started");
            // What the destructor gives back.
            s.Do<void>(kSetWindow, s.window.get());
            s.Do<void>(kMergeOutfit, s.source.get());
            s.Sim().mPerson = s.person.As<ifaces::cITSPerson>();
        });
    }
    EachSide(ctx, "interfaces", [](LiteScene &s) {
        s.Construct(0);
        for (const uint32_t riid : {1u, cITSUISimEditor::kIid, cITSUISimEditor::kIid + 1, 0u}) {
            for (const bool editorFace : {false, true}) {
                void *out = &s;
                const bool has = editorFace ? s.Slot<bool>(0, riid, &out)
                                            : s.Unknown<bool>(0, 0x5eb60f, Code(&A::QueryInterface), riid, &out);
                Log("asked for " + Hex(riid) + " " + N(has) + (has ? " " + s.Shown(out) : out == &s ? " untouched" : " cleared"));
                s.Dump("asked");
            }
        }
        Log("counts " + N(s.Slot<uint32_t>(1)) + " " + N(s.Slot<uint32_t>(2)));
        s.Dump("counted");
    });
    for (const uint32_t flags : {0u, 1u, 2u, 0x101u, 0x100u}) {
        EachSide(ctx, "deleted " + Hex(flags), [&](LiteScene &s) {
            s.Construct(0);
            s.Do<void>(kSetWindow, s.window.get());
            void *const answer = s.Unknown<void *>(3, 0x5eb2b0, Code(&A::DeletingDestructor), flags);
            Log(answer == s.object ? "answers the object" : "answers something else");
            if (!(flags & 1)) ::operator delete(s.object);
            else ++s.blocks; // the block was the test's
            s.object = nullptr;
        });
    }
    EachSide(ctx, "the factory", [](LiteScene &s) {
        using Create = cITSUISimEditor *(__cdecl *)();
        const Create create = s.side == 0 ? s.ctx.Original<Create>(0x5eb4cb) : &cTSUISimEditorLite::Create;
        void *const face = s.Counted([&] { return static_cast<void *>(create()); });
        s.object = static_cast<uint8_t *>(face) - kEditorFace;
        s.Built();
        s.Dump("made");
        // Its only reference taken and given back deletes it.
        Log("first " + N(s.Slot<uint32_t>(1)));
        s.Slot<uint32_t>(2);
        s.object = nullptr;
    });
}

// ---- the window ----

DIFF_TEST(SimEditorLite_Window, 0x5ebad9) // with 0x5ebb25, 0x5eba42 and 0x5eb522
{
    Stands stands;
    for (const bool window : {true, false}) {
        EachSide(ctx, "window " + N(window), [&](LiteScene &s) {
            s.Begin();
            Log("window " + Tag(s.Do<void *>(kGetWindow)));
            if (window) {
                s.Do<void>(kSetWindow, s.window.get());
                s.Do<void>(kSetWindow, s.window.get());
            }
            Log("window " + Tag(s.Do<void *>(kGetWindow)) + " " + s.Counts());
            for (const uint32_t rebuild : {0u, 1u, 0xff00u}) {
                for (const uint32_t repaint : {0u, 1u, 0xff00u}) {
                    for (const int32_t change : {0, 1, 0x20, -1}) {
                        s.Slot<void>(11);
                        s.Slot<void>(10, change);
                        s.Do<void>(kRefresh, rebuild, repaint);
                        s.Dump("refreshed");
                    }
                }
            }
            for (const uint32_t what : {0u, 1u, 0x80000001u}) s.Do<void>(kNotifyComponentChange, what);
            s.Do<void>(kSetWindow, static_cast<void *>(nullptr));
            Log("window " + Tag(s.Do<void *>(kGetWindow)) + " " + s.Counts());
        });
    }
}

// ---- the outfit ----

DIFF_TEST(SimEditorLite_MergeOutfit, 0x5eb58b) // with 0x5eba0e
{
    Stands stands;
    EachSide(ctx, "merges", [](LiteScene &s) {
        s.Begin();
        s.Do<void>(kMergeOutfit, static_cast<void *>(nullptr));
        s.Dump("nothing");
        s.Do<void>(kMergeOutfit, s.source.get());
        s.Dump("one");
        s.Slot<void>(11);
        s.Do<void>(kSetValidParts, 0x1234u);
        s.Do<void>(kMergeOutfit, s.stored.get());
        s.Dump("another");
    });
}

DIFF_TEST(SimEditorLite_SetOutfit, 0x5eb88f) // with 0x5eb98a and 0x5eb6db
{
    Stands stands;
    for (const uint32_t features : {0u, 1u}) {
        for (const uint32_t species : {1u, 2u, 4u, 8u}) {
            for (const uint32_t ages : {1u, 8u, 0x10u, 0x40u}) {
                for (const uint32_t hair : {0u, 1u, 2u}) {
                    const uint32_t genders = 1 + (ages & 1);
                    EachSide(ctx,
                             "features " + Hex(features) + " species " + Hex(species) + " ages " + Hex(ages) + " hair " + Hex(hair),
                             [&](LiteScene &s) {
                                 s.Begin(features);
                                 s.source.species = species;
                                 s.source.ages = ages;
                                 s.source.genders = genders;
                                 // Hair for the first category, the last, and one with an empty list between them.
                                 if (hair != 0) {
                                     s.source.Wear(1, 0x1, hair);
                                     s.source.Wear(1, 0x4, 0);
                                     s.source.Wear(1, 0x40, 1);
                                     s.source.Wear(1, 0x1000, hair);
                                     s.source.Wear(1, 0x80000000, hair);
                                     s.source.Wear(2, 0x2, 1); // not hair
                                 }
                                 s.Do<void>(kSetOutfit, static_cast<void *>(nullptr));
                                 s.Do<void>(kHoldOutfit, static_cast<void *>(nullptr));
                                 s.Dump("nothing");
                                 s.Do<void>(kSetOutfit, s.source.get());
                                 s.Dump("copied");
                                 s.Slot<void>(11);
                                 s.Do<void>(kHoldOutfit, s.source.get());
                                 s.Dump("held");
                             });
                }
            }
        }
    }
    for (const uint32_t features : {0u, 1u}) {
        EachSide(ctx, "held by a new editor, features " + Hex(features), [&](LiteScene &s) {
            s.Begin(features);
            s.source.species = 2;
            s.source.ages = 0x10;
            s.source.genders = 1;
            s.source.Wear(1, 0x4, 2);
            s.Do<void>(kHoldOutfit, s.source.get());
            s.Dump("held");
        });
    }
    EachSide(ctx, "worn hair", [](LiteScene &s) {
        s.Begin();
        for (uint32_t category = 0; category < 32; ++category) {
            s.source.Wear(1, 1u << category, category % 3);
        }
        s.Call<void>(0x5eb6db, Code(&A::LoadWornHair), s.object, s.source.get());
    });
}

DIFF_TEST(SimEditorLite_WearsPart, 0x5eb529)
{
    Stands stands;
    EachSide(ctx, "worn", [](LiteScene &s) {
        s.Begin();
        s.outfit.Wear(4, 0x2, 3);
        s.outfit.Wear(8, 0x2, 0);
        for (const uint32_t part : {4u, 8u, 0x10u}) {
            for (const uint32_t category : {1u, 2u}) {
                for (const Key &key : {K(4, 2, 0, 0x100), K(4, 2, 2, 0x102), K(5, 2, 2, 0x102), K(4, 3, 2, 0x102),
                                       K(4, 2, 1, 0x102),
                                       K(4, 2, 2, 0x103), K(0)})
                    Log("wears " + KeyText(&key) + " " + N(s.Do<bool>(kWearsPart, &key, part, category)));
            }
        }
    });
}

DIFF_TEST(SimEditorLite_WearPart, 0x5eb64d) // with 0x5eb3cd
{
    Stands stands;
    const Key piece = K(0x71, 2, 3, 4);
    for (const uint32_t part : {1u, 4u, 8u, 0x10u, 0xcu}) {
        for (const int found : {0, 1, 2, 3}) { // nothing, an item without a skin, one after such, two skins
            for (const uint32_t dressed : {0u, 4u, 8u}) {
                EachSide(ctx, "part " + Hex(part) + " found " + N(found) + " dressed " + Hex(dressed), [&](LiteScene &s) {
                    s.Begin();
                    if (dressed) s.outfit.Wear(dressed, 0x2, 1);
                    if (found == 1 || found == 2) s.Fragment(nullptr);
                    if (found >= 2) s.Fragment(&s.loadedSkin);
                    if (found == 3) s.Fragment(&s.fittingSkin);
                    s.Do<void>(kWearPart, &piece, 0x2u, part);
                });
            }
        }
    }
    for (const bool has : {true, false}) {
        EachSide(ctx, "missing part, has it " + N(has), [&](LiteScene &s) {
            if (has) s.outfit.Wear(0x10, 0x4, 1);
            s.Fragment(&s.fittingSkin);
            using Fill = void(__cdecl *)(void *, uint32_t, uint32_t);
            const Fill fill = s.side == 0 ? s.ctx.Original<Fill>(0x5eb3cd) : reinterpret_cast<Fill>(&FillMissingPart);
            s.Counted([&] { fill(s.outfit.get(), 0x4, 0x10); });
        });
    }
}

DIFF_TEST(SimEditorLite_SetActiveCategory, 0x5eba4d)
{
    Stands stands;
    for (const uint32_t features : {0u, 1u}) {
        for (const bool overlays : {true, false}) {
            for (const uint32_t category : {1u, 2u, 0x80u, 0x10001u, 0u}) {
                const std::string what = "features " + Hex(features) + " overlays " + N(overlays) + " category " + Hex(category);
                EachSide(ctx, what, [&](LiteScene &s) {
                    s.Begin(features);
                    s.outfit.meshOverlays = overlays;
                    s.Do<void>(kSetActiveCategory, category);
                    s.Dump("set");
                    s.Slot<void>(11);
                    s.Do<void>(kSetActiveCategory, category);
                });
            }
        }
    }
}

// ---- species, hair and overlays ----

DIFF_TEST(SimEditorLite_SetSpecies, 0x5eba1b)
{
    Stands stands;
    for (const uint32_t features : {0u, 1u}) {
        for (const uint32_t first : {0u, 1u, 2u, 3u}) {
            for (const uint32_t second : {0u, 1u, 2u, 3u}) {
                for (const bool changed : {true, false}) {
                    EachSide(ctx,
                             "species " + Hex(first) + " then " + Hex(second) + " features " + Hex(features) + " changed " + N(changed),
                             [&](LiteScene &s) {
                                 s.Begin(features);
                                 s.Do<void>(kSetSpecies, first);
                                 s.Dump("first");
                                 if (!changed) s.Slot<void>(11);
                                 s.outfit.species = 0x40; // so that a call that sets it shows
                                 s.Do<void>(kSetSpecies, second);
                                 s.Dump("second");
                             });
                }
            }
        }
    }
}

DIFF_TEST(SimEditorLite_HairTone, 0x5eb729) // with 0x5eb51a, 0x5eb512 and 0x5eb569
{
    Stands stands;
    const auto standard = ctx.Original<bool(__cdecl *)(const Key *)>(0x5eb569);
    std::vector<Key> tones = {K(1, 1), K(1, 0, 1), K(1, 0, 0, 1), K(5, 0x80000000), K(0x80000001)};
    for (uint32_t type = 0; type < 8; ++type) tones.push_back(K(type));
    for (const Key &tone : tones) {
        ++ctx.cases;
        if (standard(&tone) != IsStandardHairTone(&tone)) ctx.Fail("IsStandardHairTone(%s)", KeyText(&tone).c_str());
        for (const int lacks : {0, 1, 2}) {
            EachSide(ctx, "tone " + KeyText(&tone) + " lacks " + N(lacks), [&](LiteScene &s) {
                s.Begin();
                s.skinLoads = lacks != 1;
                s.skinFits = lacks != 2;
                const Key hair = K(0x61, 2, 3, 4);
                s.Slot<void>(65, 1u); // SetAllCategories
                s.Counted([&] { return s.Sim().SetHairKey(0, &hair, 3); });
                s.Slot<void>(23, 2u); // SetAgeCode
                s.Do<void>(kSetHairTone, &tone);
                Log("tone " + KeyText(s.Do<const void *>(kGetHairTone)));
                Log("shown " + KeyText(s.Do<const void *>(kGetShownHairTone)));
            });
        }
    }
}

DIFF_TEST(SimEditorLite_ApplyHairAndOverlay, 0x5eb6a6) // with 0x5eb862
{
    Stands stands;
    const Key key = K(0x61, 2, 3, 4);
    EachSide(ctx, "hair", [&](LiteScene &s) {
        s.Begin();
        s.Do<void>(kApplyHair, &key, 0x40u);
        s.Dump("applied");
        s.Do<void>(kApplyHair, static_cast<const Key *>(nullptr), 0x1u);
    });
    EachSide(ctx, "overlay", [&](LiteScene &s) {
        s.Begin();
        s.Do<void>(kApplyOverlay, key, 0x40u, 0x9u);
    });
}

// ---- making and removing the Sim ----

DIFF_TEST(SimEditorLite_CreateSim, 0x5eb2f1) // with 0x5eb2d2
{
    Stands stands;
    for (const uint32_t features : {0u, 1u}) {
        for (const int32_t id : {0x22, 0, -1}) {
            EachSide(ctx, "makes " + N(id) + " features " + Hex(features), [&](LiteScene &s) {
                s.Begin(features);
                s.createdId = id;
                Log("made " + N(s.Do<int32_t>(kCreateSim, 2u, 1u)));
                s.Dump("made");
            });
            EachSide(ctx, "copies to " + N(id) + " features " + Hex(features), [&](LiteScene &s) {
                s.Begin(features);
                s.createdId = id;
                Log("made " + N(s.Do<int32_t>(kCopySim, 0x11)));
                s.Dump("made");
            });
        }
    }
}

DIFF_TEST(SimEditorLite_RemoveSim, 0x5eb346) // with 0x5eb314
{
    Stands stands;
    for (const int lacks : {0, 1, 2, 3}) {
        const auto begin = [lacks](LiteScene &s) {
            s.Begin(kFeatureBodyParts, lacks != 1);
            s.hasNeighbors = lacks != 2;
            if (lacks == 3) s.cells.Set(kCellGlobals, nullptr);
        };
        const std::string without = " lacks " + N(lacks);
        for (const int32_t id : {0x11, 0x22, 0x33}) {
            for (const uint32_t dataId : {0x11u, 0x22u, 0x51d1d5u}) {
                EachSide(ctx, "removes " + N(id) + " data id " + Hex(dataId) + without, [&](LiteScene &s) {
                    begin(s);
                    s.neighbor.personDataId = dataId;
                    s.Do<void>(kRemoveSim, id);
                });
            }
        }
        EachSide(ctx, "removes the edited Sim" + without, [&](LiteScene &s) {
            begin(s);
            s.Do<void>(kRemoveEditedSim);
        });
    }
}

} // namespace simedit
